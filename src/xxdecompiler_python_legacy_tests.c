/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_k99.h" /* K99 */
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_latch.h"
#include "xxdecompiler_python_legacy_control.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define TEST_CAP 64
#define PY_LEGACY_TEST_LINES UINT32_C(0x100000)
void py_legacy_test_lines_norm(const py_norm *n)
{
    if (n && n->ops && n->count) n->ops[0].flags |= PY_LEGACY_TEST_LINES;
}
void py_legacy_test_lines_mark(const py_code *c)
{
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9) && c->norm.count)
        c->norm.ops[0].flags |= PY_LEGACY_TEST_LINES;
}
bool py_legacy_test_lines_used(const py_code *c)
{
    return c->norm.count && (c->norm.ops[0].flags & PY_LEGACY_TEST_LINES) != 0;
}
void py_legacy_test_lines_restore(const py_code *c, bool used)
{
    if (c->norm.count && !used) c->norm.ops[0].flags &= ~PY_LEGACY_TEST_LINES;
}
bool py_legacy_value_tests(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && !c->exception_count && !c->norm.generator;
}
bool py_legacy_test_parameters(py_source *s, const py_code *c, size_t *budget, size_t count)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)) return true;
    for (size_t j = 0; j < count; ++j)
    {
        if (!*budget) return false;
        --*budget;
        const char *name = py_text(s, c->locals[j], false);
        if (!name) return false;
        if (!strcmp(name, "__debug__"))
        {
            if (c->result) py_reason(c->result, NULL, "legacy __debug__ parameter has no compiler spelling");
            return false;
        }
    }
    return true;
}
bool py_legacy_test_names(py_source *s, const py_code *c)
{
    if (!py_legacy_value_tests(c)) return true;
    for (size_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work)
        {
            py_reason(c->result, NULL, "legacy test identifier proof work limit");
            return false;
        }
        --s->work;
        const py_op *p = c->norm.ops + j;
        bool names = p->id == OP(LOAD_NAME) || p->id == OP(LOAD_GLOBAL)
            || p->id == OP(STORE_NAME) || p->id == OP(STORE_GLOBAL)
            || p->id == OP(DELETE_NAME) || p->id == OP(DELETE_GLOBAL);
        bool local = p->id == OP(LOAD_FAST) || p->id == OP(LOAD_DEREF) || p->id == OP(LOAD_CLOSURE)
            || p->id == OP(LOAD_CLASSDEREF) || p->id == OP(STORE_FAST) || p->id == OP(STORE_DEREF)
            || p->id == OP(DELETE_FAST) || p->id == OP(DELETE_DEREF);
        if (!names && !local) continue;
        xxbyte_python_object object;
        if (names)
        {
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], p->arg, &object)
                != XXBYTE_STATUS_OK) return false;
        }
        else
        {
            if (!c->locals || p->arg >= c->view.metadata.fast_count) return false;
            object = c->locals[p->arg];
        }
        const char *name = py_text(s, object, false);
        if (!name) return false;
        if (!strcmp(name, "__debug__"))
        {
            py_reason(c->result, p, "legacy __debug__ variable access has no compiler spelling");
            return false;
        }
    }
    return true;
}
static bool plain_jump(const py_op *p)
{
    return (p->raw.id == OP(JUMP_FORWARD) || p->raw.id == OP(JUMP_ABSOLUTE))
        && (p->raw.id != OP(JUMP_ABSOLUTE) || p->raw_arg <= p->offset)
        && (p->id == OP(JUMP_FORWARD) || p->id == OP(JUMP_ABSOLUTE))
        && (p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) == PY_JUMP;
}
static int folded_test(py_source *s, const py_expr *e, unsigned depth)
{
    if (!e || depth >= 64 || !s->work) return -1;
    --s->work;
    if (e->kind == PE_CONST || (e->kind == PE_NAME && (e->flags & 1u))) return 1;
    if (e->kind == PE_UNARY) return folded_test(s, e->a, depth + 1);
    if (e->kind == PE_BINARY || e->kind == PE_BOOL)
    {
        int left = folded_test(s, e->a, depth + 1), right;
        if (left < 0 || (e->kind == PE_BINARY && !left)) return left;
        right = folded_test(s, e->b, depth + 1);
        if (right < 0) return right;
        return e->kind == PE_BOOL ? left || right : left && right;
    }
    if (e->kind == PE_TUPLE)
    {
        for (size_t j = 0; j < e->count; ++j)
        {
            int item = folded_test(s, e->items[j], depth + 1);
            if (item <= 0) return item;
        }
        return 1;
    }
    return 0;
}
bool py_legacy_test_operand(py_source *s, const py_code *c, const py_expr *e)
{
    if (!e || e->kind == PE_CONDITIONAL) return false;
    if (e->kind == PE_BINARY && (e->flags & PY_INPLACE)) return false;
    if (e->kind == PE_NAME && e->text && !strcmp(e->text, "__debug__")) return false;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 7)
        && (e->kind == PE_BOOL || e->kind == PE_COMPARE_CHAIN
            || (e->kind == PE_UNARY && e->text && !strcmp(e->text, "not ")))) return false;
    return folded_test(s, e, 0) == 0;
}
int py_legacy_chain_test(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_expr **value, uint32_t *body, uint32_t *target, py_loop *loop, unsigned depth)
{
    int alternative = py_legacy_control_chain(s, c, index, pc, end, stack, top, value, body, target, loop, depth);
    if (alternative) return alternative;
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || c->exception_count || c->norm.generator || depth >= 64 || *top != 1 || pc >= end || end > c->norm.count
        || ops[pc].id != OP(POP_JUMP_IF_FALSE) || !*value || (*value)->kind != PE_COMPARE
        || stack[0] != (*value)->b || (*value)->first_op == PY_NO_INDEX) return 0;
    uint32_t cleanup = ops[pc].target;
    if (cleanup <= pc + 2 || cleanup + 2 >= end || ops[cleanup].id != OP(POP_TOP)
        || !(plain_jump(ops + cleanup + 1) || py_k99_chain_cleanup(s, c, cleanup + 1, end))) return 0; /* K99 */
    uint32_t failure = ops[cleanup + 1].target, first = (*value)->first_op;
    if ((failure > end && py_k99_chain_thread(s, c, failure, end) == PY_NO_INDEX) || first > pc) return 0; /* K99 */
    uint32_t tests[TEST_CAP], starts[TEST_CAP], at = pc + 1, final = PY_NO_INDEX;
    unsigned count = 0;
    /* Prove every edge, including the two jumps around the POP_TOP. No
     * expression recovery or ownership changes take place during this scan. */
    while (at < cleanup && count < TEST_CAP - 1)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == cleanup || ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
        starts[count] = at; tests[count++] = next;
        if (next + 2 == cleanup)
        {
            if (ops[next].target != failure || !plain_jump(ops + next + 1)
                || ops[next + 1].target != cleanup + 2) return 0;
            final = next; break;
        }
        if (ops[next].target != cleanup) return 0;
        at = next + 1;
    }
    if (final == PY_NO_INDEX) return 0;
    if (failure > end) failure = end; /* K99: threaded through the arm exit */
    if (failure <= cleanup + 2)
    {
        /* A loop-tail chain has had both false edges threaded to the
         * header. They can end at its latch only if it is the same jump. */
        failure = py_legacy_latch_target(c, loop, final, end);
        if (failure == PY_NO_INDEX || failure <= cleanup + 2) return 0;
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & (PY_JUMP | PY_SETUP)) || ops[j].target <= first || ops[j].target >= cleanup + 2) continue;
        bool known = j == pc && ops[j].target == cleanup;
        for (unsigned k = 0; k + 1 < count; ++k)
            if (j == tests[k] && ops[j].target == cleanup) known = true;
        if (!known) return 0;
    }
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), **values = py_items(s, PY_MAX_STACK);
    if (!chain || !values || !(chain->items = py_items(s, count + 1))) return -1;
    chain->items[chain->count++] = *value; chain->first_op = first;
    values[0] = stack[0]; size_t vt = 1;
    for (unsigned k = 0; k < count; ++k)
    {
        py_code part = *c;
        part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
        py_expr *middle = values[0];
        if (!py_recover_range(s, &part, index, starts[k], tests[k], values, &vt, loop, depth + 1)
            || part.first || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        if (k + 1 == count)
        {
            if (vt) return -1;
        }
        else if (vt != 1 || values[0] != comparison->b) return -1;
    }
    for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = chain->identity;
    c->owners[final + 1] = c->owners[cleanup] = c->owners[cleanup + 1] = chain->identity;
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    *top = 0; *value = chain; *body = cleanup + 2; *target = failure;
    return 1;
}
int py_legacy_while_test(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **value, uint32_t *body, uint32_t *target, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || c->exception_count || c->norm.generator || depth >= 64 || pc >= end || end > c->norm.count
        || ops[pc].id != OP(POP_JUMP_IF_FALSE) || !*value || (*value)->first_op == PY_NO_INDEX) return 0;
    uint32_t first = (*value)->first_op, exit = *target;
    if (first > pc) return 0;
    if (exit <= pc + 2 || exit > end || !plain_jump(ops + exit - 1)) return 0;
    if (ops[exit - 1].target != first)
    {
        /* With one SETUP_LOOP immediately before this test, moving an
         * operand outside a recovered inner while would move the block
         * entry too. A latch that skips that operand has no such spelling. */
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8) && first && ops[first - 1].raw.id == OP(SETUP_LOOP)
            && exit < c->norm.count && ops[exit].raw.id == OP(POP_BLOCK))
        {
            bool nested = false;
            for (uint32_t j = first; j < exit; ++j)
            {
                if (!s->work) return -1;
                --s->work;
                if (ops[j].raw.id == OP(SETUP_LOOP)) nested = true;
            }
            if (!nested)
            {
                py_reason(c->result, ops + exit - 1, "legacy loop latch omits an operand inside its SETUP_LOOP test");
                return -1;
            }
        }
        return 0;
    }
    if (loop && c->view.mode < XXBYTE_PYTHON_MODE(3, 8) && loop->header == first) return 0;
    uint32_t starts[TEST_CAP], tests[TEST_CAP], at = pc + 1;
    unsigned count = 0;
    while (at + 1 < exit && count < TEST_CAP)
    {
        uint32_t next = at;
        while (next + 1 < exit && !(ops[next].flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == at || ops[next].id != OP(POP_JUMP_IF_FALSE) || ops[next].target != ops[pc].target) break;
        starts[count] = at; tests[count++] = next; at = next + 1;
    }
    if (!count || count == TEST_CAP || at + 1 >= exit) return 0;
    if (!py_legacy_test_operand(s, c, *value))
    {
        py_reason(c->result, ops + pc, "legacy compound test operand has no constant/context folding proof");
        return -1;
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if ((ops[j].flags & (PY_JUMP | PY_SETUP)) && ops[j].target > first && ops[j].target < at) return 0;
    }
    py_expr **values = py_items(s, PY_MAX_STACK);
    if (!values) return -1;
    py_expr *test = *value;
    for (unsigned k = 0; k < count; ++k)
    {
        py_code part = *c; size_t vt = 0;
        part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
        if (!py_recover_range(s, &part, index, starts[k], tests[k], values, &vt, loop, depth + 1)
            || part.first || vt != 1) return -1;
        if (!py_legacy_test_operand(s, c, values[0]))
        {
            py_reason(c->result, ops + tests[k], "legacy compound test operand has no constant/context folding proof");
            return -1;
        }
        py_expr *both = py_new_expr(s, PE_BOOL);
        if (!both) return -1;
        both->a = test; both->b = values[0]; both->text = "and"; both->first_op = first; test = both;
        c->owners[tests[k]] = both->identity;
    }
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    *value = test; *body = at; *target = exit;
    return 1;
}
uint32_t py_legacy_while_latch(py_source *s, const py_code *c, const py_stmt *st)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || c->exception_count || c->norm.generator || !st || st->kind != PS_WHILE || !st->a
        || st->a->first_op == PY_NO_INDEX || !c->edges || !c->owners) return PY_NO_INDEX;
    uint32_t first = st->a->first_op;
    if (first >= c->norm.count) return PY_NO_INDEX;
    for (uint32_t j = first + 1; j + 1 < c->norm.count; ++j)
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        if (c->owners[j] != st->identity || c->edges[j].kind != PY_EDGE_LATCH
            || c->edges[j].target != first || !plain_jump(c->norm.ops + j)
            || c->norm.ops[j].target != first) continue;
        const py_op *dead = c->norm.ops + j + 1;
        if (!(dead->flags & PY_LEGACY_DEAD) || !plain_jump(dead) || dead->target >= first) return PY_NO_INDEX;
        /* At least one real false edge must bypass this exact dead latch.
         * No other conditional exit from the header is admitted. */
        unsigned tests = 0;
        for (uint32_t k = first; k < j; ++k)
        {
            if (!s->work) return PY_NO_INDEX;
            --s->work;
            const py_op *p = c->norm.ops + k;
            if (!(p->flags & PY_JUMP)) continue;
            if (p->id != OP(POP_JUMP_IF_FALSE) || p->target != dead->target) break;
            ++tests;
        }
        if (tests) py_legacy_test_lines_mark(c);
        return tests ? j + 1 : PY_NO_INDEX;
    }
    return PY_NO_INDEX;
}
