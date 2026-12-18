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
/* 3.7-3.9 `if a or 8 <= b < 10: suite`: the first true test jumps to the
 * suite; the fallthrough holds one chained comparison whose true exit jumps
 * to that same suite and whose false exit is the continuation. */
static int legacy_or_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **value, uint32_t *body, uint32_t *target, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 7) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || c->exception_count || c->norm.generator || depth >= 64 || !*value
        || pc + 2 >= end || end > c->norm.count) return 0;
    const py_op *p = ops + pc;
    if (p->id != OP(POP_JUMP_IF_TRUE) || p->raw.id != OP(POP_JUMP_IF_TRUE)
        || !(p->flags & PY_COND) || *target != p->target) return 0;
    uint32_t branch_body = p->target;
    if (branch_body <= pc + 2 || branch_body >= end) return 0;
    uint32_t start = pc + 1, rot = PY_NO_INDEX, first_test = PY_NO_INDEX;
    for (uint32_t j = start + 1; j + 1 < branch_body; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)) return 0;
        if (ops[j].raw.id == OP(ROT_THREE) && ops[j - 1].raw.id == OP(DUP_TOP)
            && j + 2 < branch_body && ops[j + 1].raw.id == OP(COMPARE_OP)
            && ops[j + 1].raw_arg <= (c->view.mode == XXBYTE_PYTHON_MODE(3, 9) ? 5u : 9u)
            && ops[j + 2].id == OP(POP_JUMP_IF_FALSE) && ops[j + 2].raw.id == OP(POP_JUMP_IF_FALSE))
        {
            rot = j;
            first_test = j + 2;
            break;
        }
    }
    if (rot == PY_NO_INDEX) return 0;
    uint32_t cleanup = ops[first_test].target;
    if (cleanup <= first_test + 2 || cleanup + 2 >= end || cleanup + 2 != branch_body
        || ops[cleanup].id != OP(POP_TOP) || !plain_jump(ops + cleanup + 1)) return 0;
    uint32_t failure = ops[cleanup + 1].target;
    if (failure <= branch_body || failure > end) return 0;
    uint32_t starts[TEST_CAP], tests[TEST_CAP], at = first_test + 1, final = PY_NO_INDEX;
    unsigned count = 0;
    while (at < cleanup && count < TEST_CAP - 1)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == cleanup || ops[next].id != OP(POP_JUMP_IF_FALSE)
            || ops[next].raw.id != OP(POP_JUMP_IF_FALSE)) return 0;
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
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & (PY_JUMP | PY_SETUP)) || ops[j].target <= start
            || ops[j].target >= cleanup + 2) continue;
        bool known = j == first_test && ops[j].target == cleanup;
        for (unsigned k = 0; k + 1 < count; ++k)
            if (j == tests[k] && ops[j].target == cleanup) known = true;
        if (!known) return 0;
    }
    py_expr **values = py_items(s, PY_MAX_STACK);
    if (!values) return -1;
    py_code part = *c;
    part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
    size_t vt = 0;
    if (!py_recover_range(s, &part, index, start, first_test, values, &vt, loop, depth + 1)
        || part.first || vt != 2 || !values[0] || !values[1] || values[1]->kind != PE_COMPARE
        || values[1]->b != values[0]) return -1;
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN);
    if (!chain || !(chain->items = py_items(s, count + 1))) return -1;
    chain->items[chain->count++] = values[1];
    chain->first_op = values[1]->first_op;
    values[0] = values[1]->b;
    vt = 1;
    for (unsigned k = 0; k < count; ++k)
    {
        py_expr *middle = values[0];
        part = *c;
        part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
        if (!py_recover_range(s, &part, index, starts[k], tests[k], values, &vt, loop, depth + 1)
            || part.first || !vt || values[vt - 1]->kind != PE_COMPARE
            || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        if (k + 1 == count)
        {
            if (vt) return -1;
        }
        else if (vt != 1 || values[0] != comparison->b) return -1;
    }
    py_expr *combined = py_new_expr(s, PE_BOOL);
    if (!combined) return -1;
    combined->a = *value; combined->b = chain; combined->text = "or";
    combined->first_op = (*value)->first_op;
    c->owners[first_test] = chain->identity;
    for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = chain->identity;
    c->owners[final + 1] = c->owners[cleanup] = c->owners[cleanup + 1] = chain->identity;
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    *value = combined;
    *body = cleanup + 2;
    *target = failure;
    return 2;
}
/* Parse one further positive chained comparison of a conjunction/assertion
 * starting at expression `start`. 1 = regular chain whose true edge is the
 * next body/condition, 2 = the final assertion chain whose true edge skips
 * the shared failure block. */
static int legacy_chain_term(py_source *s, py_code *c, size_t index, uint32_t start, uint32_t end,
    uint32_t failure, py_expr **out, uint32_t *true_target, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (start + 3 >= end || end > c->norm.count) return 0;
    uint32_t rot = PY_NO_INDEX, first_test = PY_NO_INDEX;
    for (uint32_t j = start + 1; j + 2 < end; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)) return 0;
        if (ops[j].raw.id == OP(ROT_THREE) && ops[j - 1].raw.id == OP(DUP_TOP)
            && ops[j + 1].raw.id == OP(COMPARE_OP)
            && ops[j + 1].raw_arg <= (c->view.mode == XXBYTE_PYTHON_MODE(3, 9) ? 5u : 9u)
            && ops[j + 2].id == OP(POP_JUMP_IF_FALSE) && ops[j + 2].raw.id == OP(POP_JUMP_IF_FALSE))
        {
            rot = j; first_test = j + 2; break;
        }
    }
    if (rot == PY_NO_INDEX) return 0;
    uint32_t cleanup = ops[first_test].target;
    if (cleanup <= first_test + 2 || cleanup >= end || ops[cleanup].id != OP(POP_TOP)) return 0;
    int kind;
    if (failure == cleanup + 1) kind = 2;
    else if (failure > cleanup + 2) kind = 1;
    else return 0;
    uint32_t starts[TEST_CAP], tests[TEST_CAP], at = first_test + 1, final = PY_NO_INDEX;
    unsigned count = 0;
    if (kind == 1 && (!plain_jump(ops + cleanup + 1) || ops[cleanup + 1].target != failure)) return 0;
    while (at < cleanup && count < TEST_CAP - 1)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == cleanup || (ops[next].id != OP(POP_JUMP_IF_FALSE) && ops[next].id != OP(POP_JUMP_IF_TRUE)))
            return 0;
        starts[count] = at; tests[count++] = next;
        if (kind == 1)
        {
            if (ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
            if (next + 2 == cleanup)
            {
                if (ops[next].target != failure || !plain_jump(ops + next + 1)
                    || ops[next + 1].target != cleanup + 2) return 0;
                final = next; *true_target = cleanup + 2; break;
            }
            if (ops[next].target != cleanup) return 0;
        }
        else
        {
            if (ops[next].id == OP(POP_JUMP_IF_TRUE))
            {
                if (next + 2 != cleanup || !plain_jump(ops + next + 1)
                    || ops[next + 1].target != failure || ops[next].target <= cleanup + 1
                    || ops[next].target > end) return 0;
                final = next; *true_target = ops[next].target; break;
            }
            if (ops[next].target != cleanup) return 0;
        }
        at = next + 1;
    }
    if (final == PY_NO_INDEX) return 0;
    uint32_t limit = kind == 1 ? cleanup + 2 : cleanup + 1;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & (PY_JUMP | PY_SETUP)) || ops[j].target <= start || ops[j].target >= limit) continue;
        bool known = j == first_test && ops[j].target == cleanup;
        for (unsigned k = 0; k < count && ops[j].target == cleanup; ++k)
            if (j == tests[k]) known = true;
        if (!known) return 0;
    }
    py_expr **values = py_items(s, PY_MAX_STACK);
    if (!values) return -1;
    py_code part = *c;
    part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
    size_t vt = 0;
    if (!py_recover_range(s, &part, index, start, first_test, values, &vt, loop, depth + 1)
        || part.first || vt != 2 || !values[0] || !values[1] || values[1]->kind != PE_COMPARE
        || values[1]->b != values[0]) return -1;
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN);
    if (!chain || !(chain->items = py_items(s, count + 1))) return -1;
    chain->items[chain->count++] = values[1];
    chain->first_op = values[1]->first_op;
    values[0] = values[1]->b;
    vt = 1;
    for (unsigned k = 0; k < count; ++k)
    {
        py_expr *middle = values[0];
        part = *c;
        part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
        if (!py_recover_range(s, &part, index, starts[k], tests[k], values, &vt, loop, depth + 1)
            || part.first || !vt || values[vt - 1]->kind != PE_COMPARE
            || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        if (k + 1 == count)
        {
            if (vt) return -1;
        }
        else if (vt != 1 || values[0] != comparison->b) return -1;
    }
    c->owners[first_test] = chain->identity;
    for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = chain->identity;
    c->owners[final + 1] = c->owners[cleanup] = chain->identity;
    if (kind == 1) c->owners[cleanup + 1] = chain->identity;
    *out = chain;
    return kind;
}

int py_legacy_chain_test(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_expr **value, uint32_t *body, uint32_t *target, py_loop *loop, unsigned depth)
{
    int alternative = py_legacy_control_chain(s, c, index, pc, end, stack, top, value, body, target, loop, depth);
    if (alternative) return alternative;
    if (*top == 0)
    {
        int or_chain = legacy_or_chain(s, c, index, pc, end, value, body, target, loop, depth);
        if (or_chain) return or_chain;
    }
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || c->exception_count || depth >= 64 || *top != 1 || pc >= end || end > c->norm.count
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
    bool empty_pass = !loop && c->view.mode >= XXBYTE_PYTHON_MODE(3, 7)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9) && failure == cleanup + 2
        && ops[final].target == failure;
    if (!empty_pass && failure <= cleanup + 2)
    {
        /* A loop-tail chain has had both false edges threaded to the
         * header. They can end at its latch only if it is the same jump. */
        bool genexpr_latch = c->genexpr && loop && c->view.mode >= XXBYTE_PYTHON_MODE(3, 7)
            && (loop->form == 1 || loop->form == 2) && ops[final].id == OP(POP_JUMP_IF_FALSE)
            && ops[final].target == loop->header && loop->latch != PY_NO_INDEX
            && loop->latch < c->norm.count && loop->latch > cleanup + 2 && loop->latch <= end
            && (ops[loop->latch].flags & (PY_JUMP | PY_COND)) == PY_JUMP
            && !(ops[loop->latch].flags & (PY_GEN_SKIP | PY_SETUP)) && ops[loop->latch].target == loop->header;
        if (genexpr_latch) failure = loop->latch;
        else failure = py_legacy_latch_target(c, loop, final, end);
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
    py_expr *root = chain;
    uint32_t final_body = cleanup + 2, final_target = failure;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 7) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && !c->exception_count && !c->norm.generator && failure > cleanup + 2 && cleanup + 2 < end)
    {
        uint64_t leaves[TEST_CAP];
        unsigned leaf_count = 1;
        leaves[0] = chain->identity;
        uint32_t next_start = cleanup + 2, assert_true = PY_NO_INDEX;
        bool assert_final = false;
        for (unsigned terms = 0; terms < TEST_CAP; ++terms)
        {
            py_expr *term = NULL;
            uint32_t true_target = PY_NO_INDEX;
            int kind = legacy_chain_term(s, c, index, next_start, end, failure, &term, &true_target, loop, depth);
            if (kind < 0) return -1;
            if (!kind) break;
            leaves[leaf_count++] = term->identity;
            py_expr *both = py_new_expr(s, PE_BOOL);
            if (!both) return -1;
            both->a = root; both->b = term; both->text = "and";
            both->first_op = root->first_op;
            root = both;
            if (kind == 2)
            {
                assert_final = true;
                assert_true = true_target;
                break;
            }
            next_start = true_target;
            final_body = next_start;
        }
        if (assert_final)
        {
            py_expr *negated = py_new_expr(s, PE_UNARY);
            if (!negated) return -1;
            negated->a = root; negated->text = "not "; negated->first_op = root->first_op;
            root = negated;
            final_body = failure;
            final_target = assert_true;
        }
        if (leaf_count > 1)
            for (size_t j = 0; j < c->norm.count; ++j)
                for (unsigned k = 0; k < leaf_count; ++k)
                    if (c->owners[j] == leaves[k]) { c->owners[j] = root->identity; break; }
    }
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    if (empty_pass)
    {
        *top = 0; *value = root; *body = cleanup + 2; *target = cleanup + 2;
        return 3;
    }
    *top = 0; *value = root; *body = final_body; *target = final_target;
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
