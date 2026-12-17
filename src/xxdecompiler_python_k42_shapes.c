/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_k53.h"
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_plain.h"
#include "xxdecompiler_python_flow314.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool supported(const py_code *c)
{
    return !c->exception_count && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) && c->loops && c->dominators && c->block_at && c->block_first
        && c->block_count && c->block_count <= XDC_GRAPH_MAX_BLOCKS;
}
static bool member(const py_code *c, uint32_t header, uint32_t pc)
{
    return header < c->norm.count && pc < c->norm.count
        && c->loops[(size_t)c->block_at[header] * c->block_count + c->block_at[pc]];
}
int py_k42_terminal_suite(py_source *s, const py_code *c, uint32_t first, uint32_t end, const py_loop *loop)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS];
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool admitted = supported(c) || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !c->exception_count
        && c->loops && c->dominators && c->block_at && c->block_first && c->block_count
        && c->block_count <= XDC_GRAPH_MAX_BLOCKS);
    if (!admitted || !loop || loop->form != 1 || first >= end || end > c->norm.count || loop->header >= first
        || loop->latch == PY_NO_INDEX || end != loop->latch + 1) return 0;
    memset(seen, 0, sizeof(seen));
    /* The suite must start a block: nothing may run into it except its test. */
    if (c->block_first[c->block_at[first]] != first) return 0;
    queue[tail++] = c->block_at[first];
    seen[queue[0]] = 1;
    while (head < tail)
    {
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!s->work) return -1;
        --s->work;
        if (!next || next > end) return 0;
        const py_op *p = c->norm.ops + next - 1;
        if (!py314_test_input(c, next - 1)) return 0;
        if (p->flags & PY_STOP)
        {
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS) && p->id != OP(RERAISE)) return 0;
            continue;
        }
        uint32_t edges[2] = {next, PY_NO_INDEX};
        bool unconditional = false;
        if (p->flags & PY_JUMP)
        {
            if (p->id == OP(JUMP_BACKWARD_NO_INTERRUPT) || p->id == OP(FOR_ITER)) return 0;
            edges[0] = p->target;
            if (p->flags & PY_COND) edges[1] = next;
            else unconditional = true;
        }
        for (unsigned i = 0; i < 2; ++i)
        {
            uint32_t to = edges[i];
            if (to == PY_NO_INDEX) continue;
            /* Falling into the range end would continue past the suite. */
            if (to == end) return 0;
            /* continue, or a break / inlined exit copy past the loop body. */
            if (unconditional && (to == loop->header || to > end)) continue;
            if (to < first || to > end) return 0;
            uint32_t dest = c->block_at[to];
            if (to < next && (!member(c, to, next - 1)
                    || !c->dominators[(size_t)block * c->block_count + dest])) return 0;
            if (!seen[dest])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return 0;
                seen[dest] = 1;
                queue[tail++] = dest;
            }
        }
    }
    return 1;
}
uint32_t py_k42_threaded_join(py_source *s, const py_code *c, uint32_t pc, uint32_t body, uint32_t target,
    uint32_t end, uint32_t *jumps, unsigned *count, unsigned cap)
{
    const py_op *ops = c->norm.ops;
    uint32_t join = PY_NO_INDEX;
    *count = 0;
    if ((!supported(c) && !py314_unprotected_input(s, (py_code *)c)) || pc >= body || body >= target
        || target >= end || end > c->norm.count || !cap) return PY_NO_INDEX;
    /* The arm must not run into the alternative. */
    if (!(ops[target - 1].flags & PY_STOP)) return PY_NO_INDEX;
    for (uint32_t j = body; j < target; j++)
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & (PY_JUMP | PY_SETUP)) || p->target <= target) continue;
        if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) != (PY_JUMP | PY_COND) || !(p->flags & PY_POP)
            || p->target > end || (join != PY_NO_INDEX && p->target != join) || *count == cap)
        {
            *count = 0;
            return PY_NO_INDEX;
        }
        join = p->target;
        jumps[(*count)++] = j;
    }
    if (join == PY_NO_INDEX) return PY_NO_INDEX;
    /* A terminal block that repeats the code at the join is a compiler copy
     * of the shared continuation (the arm falls through in source), not an
     * arm-local exit; that history is not modelled here. */
    {
        uint32_t length = 0;
        while (join + length < c->norm.count && length < 16 && !(ops[join + length].flags & (PY_JUMP | PY_STOP))) ++length;
        if (join + length < c->norm.count && (ops[join + length].flags & PY_STOP)) ++length;
        else length = 0;
        uint32_t tail = target - length;
        bool copy = length && length <= target - body;
        for (uint32_t k = 0; copy && k < length; k++)
        {
            const py_op *x = ops + tail + k, *y = ops + join + k;
            if (x->id != y->id || x->arg != y->arg || x->raw_opcode != y->raw_opcode || x->raw_arg != y->raw_arg) copy = false;
        }
        if (copy)
        {
            *count = 0;
            return PY_NO_INDEX;
        }
    }
    /* The alternative reaches the join by falling through its last op. */
    const py_op *last = ops + join - 1;
    /* K48: or it ends in a frame exit and its own edges reach the join. */
    if (((last->flags & PY_STOP) && !py_k48_alternative_join(s, c, target, join))
        || ((last->flags & PY_JUMP) && !(last->flags & PY_COND)) || join <= target)
    {
        *count = 0;
        return PY_NO_INDEX;
    }
    /* No other edge enters the arm or the alternative from outside. */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) { *count = 0; return PY_NO_INDEX; }
        --s->work;
        const py_op *p = ops + j;
        if ((j >= pc && j < join) || !(p->flags & (PY_JUMP | PY_SETUP))) continue;
        if (p->target > pc && p->target < join)
        {
            *count = 0;
            return PY_NO_INDEX;
        }
    }
    return join;
}
void py_k42_retarget(py_code *c, const uint32_t *jumps, unsigned count, uint32_t target, bool restore)
{
    for (unsigned i = 0; i < count; i++)
    {
        c->norm.ops[jumps[i]].target = target;
        if (restore && c->edges && c->edges[jumps[i]].kind != PY_EDGE_NONE) c->edges[jumps[i]].target = target;
    }
}
unsigned py_k42_return_pops(const py_code *c, uint32_t pc, uint32_t end, const py_loop *loop)
{
    unsigned iterators = 0, pairs = 0;
    if (c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return 0;
    for (const py_loop *l = loop; l && iterators < 64; l = l->parent) iterators += l->form == 1;
    if (!iterators || c->expression_base != iterators) return 0;
    uint32_t at = pc;
    while (pairs < iterators && at + 1 < end && c->norm.ops[at].id == OP(SWAP) && c->norm.ops[at].arg == 2
        && c->norm.ops[at + 1].id == OP(POP_TOP))
    {
        ++pairs;
        at += 2;
    }
    if (pairs != iterators || at >= end || c->norm.ops[at].id != OP(RETURN_VALUE)) return 0;
    return pairs;
}
int py_k42_late_tuple_start(py_source *s, const py_code *c)
{
    uint32_t count;
    if (!s || !c) return 0;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !c->view.metadata.const_count || c->view.metadata.const_count > 4096) return (int)c->view.metadata.const_count;
    count = c->view.metadata.const_count;
    {
        /* The suffix can be non-empty only when the final constant itself is
         * a flat scalar tuple. Avoid scanning the instruction stream for the
         * common non-tuple case on every pool preflight. */
        xxbyte_python_object last;
        xxbyte_python_object_desc ld;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], count - 1, &last) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, last, &ld) != XXBYTE_STATUS_OK
            || ld.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return (int)count;
        for (uint32_t i = 0; i < ld.count; ++i)
        {
            xxbyte_python_object child;
            xxbyte_python_object_desc cd;
            if (xxbyte_python_object_child(s->file, last, i, &child) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, child, &cd) != XXBYTE_STATUS_OK) return -1;
            switch (cd.kind)
            {
            case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG: case XXBYTE_PYTHON_OBJECT_FLOAT:
            case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES: case XXBYTE_PYTHON_OBJECT_NONE:
            case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
                break;
            default: return (int)count;
            }
        }
    }
    uint32_t start = count;
    while (start)
    {
        uint32_t candidate = start - 1;
        bool generated = false;
        for (size_t pc = 0; pc < c->norm.count && !generated; ++pc)
        {
            const py_op *op = c->norm.ops + pc;
            if (op->id == OP(KW_NAMES) && op->arg == candidate) generated = true;
            else if (op->id == OP(LOAD_CONST) && op->arg == candidate && pc + 1 < c->norm.count)
            {
                uint32_t next_id = c->norm.ops[pc + 1].raw.id;
                generated = next_id == OP(CALL_FUNCTION_KW) || next_id == OP(BUILD_CONST_KEY_MAP)
                    || next_id == OP(IMPORT_NAME) || next_id == OP(CALL_KW)
                    || next_id == OP(MATCH_CLASS);
            }
        }
        if (generated) break;
        if (!s->work) return -1;
        --s->work;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], candidate, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE)
            break;
        bool flat = true;
        for (uint32_t i = 0; flat && i < d.count; i++)
        {
            if (!s->work) return -1;
            --s->work;
            xxbyte_python_object child;
            xxbyte_python_object_desc cd;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, child, &cd) != XXBYTE_STATUS_OK) return -1;
            switch (cd.kind)
            {
            case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG: case XXBYTE_PYTHON_OBJECT_FLOAT:
            case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES: case XXBYTE_PYTHON_OBJECT_NONE:
            case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
                break;
            default: flat = false; break;
            }
        }
        if (!flat) break;
        --start;
    }
    return (int)start;
}
int py_k42_late_empty_tuple(py_source *s, const py_code *c, const py_expr *e, size_t index,
    uint8_t *constants, const uint8_t *late_tuples, uint32_t *late_next)
{
    xxbyte_python_object_desc d;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || !e || e->kind != PE_CALL
        || !(e->flags & 4) || index || e->count != 2 || e->creation_op >= c->norm.count
        || c->norm.ops[e->creation_op].id != OP(CALL_FUNCTION_EX) || !e->items[0] || e->items[0]->kind != PE_STAR
        || !e->items[0]->a || e->items[0]->a->kind != PE_CONST || !c->view.metadata.const_count || c->table_seeds) return 0;
    xxbyte_python_object empty = e->items[0]->a->object, found = 0;
    uint32_t slot = 0;
    bool multiple = false;
    for (uint32_t i = 0; i < c->view.metadata.const_count; ++i)
    {
        xxbyte_python_object value;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK) return -1;
        if (value == empty)
        {
            if (found) multiple = true;
            found = value; slot = i;
        }
    }
    if (!found || multiple || xxbyte_python_object_info(s->file, empty, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count) return 0;
    if (late_tuples)
    {
        if (slot >= c->view.metadata.const_count || !late_tuples[slot]) return 0;
        if (constants && constants[slot]) return 1;
        if (!constants || !late_next || slot != *late_next) return 0;
        constants[slot] = 1;
        *late_next = slot + 1;
        return 1;
    }
    if (slot != c->view.metadata.const_count - 1) return 0;
    if (constants) constants[slot] = 1;
    return 1;
}
bool py_k42_none_origin(const py_code *c)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 11)
        || (!c->exception_count && (c->view.mode == XXBYTE_PYTHON_MODE(3, 12) || c->view.mode == XXBYTE_PYTHON_MODE(3, 13)));
}
#define CHAIN_CAP 64
static bool plain_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->id != OP(JUMP_BACKWARD_NO_INTERRUPT);
}
static bool same_op(const py_op *a, const py_op *b)
{
    return a->id == b->id && a->arg == b->arg && a->flags == b->flags && a->raw_opcode == b->raw_opcode && a->raw_arg == b->raw_arg;
}
static void part_of(py_code *p, const py_code *c)
{
    *p = *c; p->first = p->last = NULL; p->seen_return = false; p->return_value = NULL;
}
int py_k42_negated_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (c->exception_count || c->norm.generator || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || (c->view.mode > XXBYTE_PYTHON_MODE(3, 13) && !py314_unprotected_input(s, c))
        || depth >= 64 || *top != 2 || pc >= end || end > c->norm.count || ops[pc].id != OP(POP_JUMP_IF_FALSE)
        || stack[1]->kind != PE_COMPARE || stack[0] != stack[1]->b) return 0;
    uint32_t cleanup = ops[pc].target;
    if (cleanup <= pc + 2 || cleanup + 1 >= end || ops[cleanup].id != OP(POP_TOP)) return 0;
    uint32_t at = pc + 1, final = PY_NO_INDEX, *tests = (uint32_t *)xdc_arena_alloc(&s->arena, CHAIN_CAP * sizeof(uint32_t));
    if (!tests) return -1;
    unsigned count = 0;
    /* Scan the test layout before recovering any operand. */
    while (at < cleanup && count < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == cleanup) return 0;
        tests[count++] = next;
        if (ops[next].id == OP(POP_JUMP_IF_TRUE)) { final = next; break; }
        if (ops[next].id != OP(POP_JUMP_IF_FALSE) || ops[next].target != cleanup) return 0;
        at = next + 1;
    }
    if (final == PY_NO_INDEX || final + 1 >= cleanup) return 0;
    uint32_t success = ops[final].target, suite, suite_end = success;
    bool stub = false;
    if (success <= cleanup + 1 || success > end) return 0;
    if (final + 2 == cleanup && plain_jump(ops + final + 1) && ops[final + 1].target == cleanup + 1)
    {
        stub = true;
        suite = cleanup + 1;
    }
    else
    {
        /* A small terminal suite copied to both failure edges. */
        uint32_t length = cleanup - (final + 1);
        if (length != success - (cleanup + 1) || !length || length > 64
            || (ops[cleanup - 1].id != OP(RETURN_VALUE) && ops[cleanup - 1].id != OP(RAISE_VARARGS))) return 0;
        for (uint32_t k = 0; k < length; k++)
        {
            if (!s->work) return -1;
            --s->work;
            const py_op *x = ops + final + 1 + k, *y = ops + cleanup + 1 + k;
            if ((x->flags & (PY_JUMP | PY_SETUP)) || !same_op(x, y)) return 0;
        }
        suite = final + 1;
        suite_end = cleanup;
    }
    /* No loop in the suite and no entry into the region except the tests. */
    for (uint32_t j = suite; j < suite_end; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].id == OP(FOR_ITER) || ((ops[j].flags & PY_JUMP) && ops[j].target <= j)) return 0;
    }
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & (PY_JUMP | PY_SETUP)) || ops[j].target <= pc || ops[j].target >= success) continue;
        bool known = j == pc || (stub && j == final + 1) || (j >= suite && j < suite_end && ops[j].target < suite_end);
        for (unsigned i = 0; i + 1 < count; i++) known |= j == tests[i];
        if (!known) return 0;
    }
    /* Operands. */
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), **values = py_items(s, PY_MAX_STACK);
    if (!chain || !values || !(chain->items = py_items(s, CHAIN_CAP + 1))) return -1;
    chain->items[chain->count++] = stack[1];
    chain->first_op = stack[1]->first_op;
    values[0] = stack[0];
    size_t vt = 1;
    at = pc + 1;
    for (unsigned i = 0; i < count; i++)
    {
        py_expr *middle = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, at, tests[i], values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        if (tests[i] == final)
        {
            if (vt) return -1;
            break;
        }
        if (vt != 1 || values[0] != comparison->b) return -1;
        at = tests[i] + 1;
    }
    py_stmt *st;
    if (ops[suite].id == OP(LOAD_ASSERTION_ERROR))
    {
        /* assert chain[, message]: the suite is exactly the assertion raise. */
        uint32_t raise = suite_end - 1;
        py_expr *message = NULL;
        if (ops[raise].id != OP(RAISE_VARARGS) || ops[raise].arg != 1) return -1;
        if (raise > suite + 1)
        {
            py_code term;
            part_of(&term, c);
            values[0] = py_new_expr(s, PE_ASSERT_ERROR);
            if (!values[0]) return -1;
            vt = 1;
            if (!py_recover_range(s, &term, index, suite + 1, raise, values, &vt, loop, depth + 1) || term.first || vt != 1
                || values[0]->kind != PE_CALL || !values[0]->a || values[0]->a->kind != PE_ASSERT_ERROR || values[0]->count != 1)
                return -1;
            message = values[0]->items[0];
        }
        st = py_add_stmt(s, c, PS_ASSERT, chain, message);
        if (!st) return -1;
        c->owners[suite] = c->owners[raise] = st->identity;
    }
    else
    {
        py_expr *negated = py_new_expr(s, PE_UNARY);
        py_code inner;
        part_of(&inner, c);
        vt = 0;
        if (!negated || !py_recover_range(s, &inner, index, suite, suite_end, values, &vt, loop, depth + 1) || vt || !inner.first)
            return -1;
        negated->a = chain;
        negated->text = "not ";
        negated->first_op = chain->first_op;
        st = py_add_stmt(s, c, PS_IF, negated, NULL);
        if (!st) return -1;
        st->body = inner.first;
    }
    c->owners[pc] = c->owners[cleanup] = c->owners[final] = st->identity;
    for (unsigned i = 0; i < count; i++) c->owners[tests[i]] = st->identity;
    if (stub) c->owners[final + 1] = st->identity;
    else
        for (uint32_t j = cleanup + 1; j < success; j++) c->owners[j] = st->identity;
    *top = 0;
    *after = success;
    return 1;
}
bool py_k42_yes_arm(py_source *s, py_code *yes, size_t index, uint32_t pc, uint32_t body, uint32_t target,
    uint32_t yes_end, uint32_t end, bool eligible, py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *join)
{
    uint32_t *threads = NULL;
    unsigned count = 0;
    if (eligible && (threads = (uint32_t *)xdc_arena_alloc(&s->arena, 16 * sizeof(uint32_t))) != NULL)
    {
        uint32_t threaded = py_k42_threaded_join(s, yes, pc, body, target, end, threads, &count, 16);
        if (threaded != PY_NO_INDEX) *join = threaded;
    }
    py_k42_retarget(yes, threads, count, target, false);
    bool ok = py_recover_range(s, yes, index, body, yes_end, stack, top, loop, depth);
    py_k42_retarget(yes, threads, count, *join, true);
    return ok;
}
bool py_k42_return_claim(py_code *c, uint32_t pc, uint32_t end, const py_loop *loop)
{
    if (!loop || pc >= loop->normal_exit || !c->dominators || loop->header >= c->norm.count || pc >= c->norm.count
        || !c->dominators[(size_t)c->block_at[pc] * c->block_count + c->block_at[loop->header]]) return false;
    unsigned pops = py_k42_return_pops(c, pc, end, loop);
    if (!pops || pops != c->expression_base) return false;
    for (unsigned j = 0; j < 2 * pops; j++) c->owners[pc + j] = PY_NO_INDEX;
    return true;
}
static int assert_raise_block(const py_code *c, uint32_t start, uint32_t limit, uint32_t *end)
{
    if (!c || start >= limit || limit > c->norm.count) return 0;
    uint32_t at = start;
    while (at < limit && c->norm.ops[at].id == OP(NOP) && !(c->norm.ops[at].flags & (PY_JUMP | PY_SETUP))) ++at;
    if (at + 1 >= limit || c->norm.ops[at].id != OP(LOAD_ASSERTION_ERROR)
        || c->norm.ops[at + 1].id != OP(RAISE_VARARGS) || c->norm.ops[at + 1].arg != 1) return 0;
    *end = at + 2;
    return 1;
}
static int failure_block(const py_code *c, uint32_t first, uint32_t limit, uint32_t *raise_start)
{
    if (first >= limit || limit > c->norm.count) return 0;
    uint32_t end = 0;
    if (plain_jump(c->norm.ops + first))
    {
        if (first + 1 != limit || c->norm.ops[first].target >= c->norm.count) return 0;
        if (!assert_raise_block(c, c->norm.ops[first].target, c->norm.count, &end)) return 0;
        *raise_start = c->norm.ops[first].target;
        return 1;
    }
    if (!assert_raise_block(c, first, limit, &end) || end != limit) return 0;
    *raise_start = first;
    return 1;
}
static int cleanup_block(const py_code *c, uint32_t pop, uint32_t limit, uint32_t *raise_start)
{
    if (pop >= limit || limit > c->norm.count || c->norm.ops[pop].id != OP(POP_TOP)) return 0;
    return failure_block(c, pop + 1, limit, raise_start);
}
/* assert (a < b < c and d < e < f): two chained comparisons joined by the
 * compiler's shared assertion failure. Each chain keeps its own intermediate
 * POP_TOP cleanup; the final failure blocks either raise inline or jump to
 * the shared LOAD_ASSERTION_ERROR/RAISE_VARARGS block. */
static int py_k42_assert_and_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (c->exception_count || c->norm.generator || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || depth >= 64 || *top != 2 || pc >= end
        || end > c->norm.count || ops[pc].id != OP(POP_JUMP_IF_FALSE) || !stack[1]
        || stack[1]->kind != PE_COMPARE || stack[0] != stack[1]->b) return 0;
    uint32_t cleanupA = ops[pc].target;
    if (cleanupA <= pc + 2 || cleanupA + 1 >= end || cleanupA >= c->norm.count
        || ops[cleanupA].id != OP(POP_TOP)) return 0;
    uint32_t testsA[CHAIN_CAP], testsB[CHAIN_CAP];
    unsigned countA = 0, countB = 0;
    uint32_t finalA = PY_NO_INDEX, at = pc + 1;
    while (at < cleanupA && countA < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanupA && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == cleanupA || next >= cleanupA || ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
        testsA[countA++] = next;
        if (ops[next].target == cleanupA)
        {
            at = next + 1;
            continue;
        }
        finalA = next;
        break;
    }
    if (finalA == PY_NO_INDEX || cleanupA != finalA + 2 || finalA + 1 >= end
        || !plain_jump(ops + finalA + 1)) return 0;
    uint32_t startB = ops[finalA + 1].target;
    if (startB <= cleanupA || startB >= end) return 0;
    uint32_t failA = ops[finalA].target, failAEnd = 0, raiseA = 0, raiseB = 0, raiseFinalB = 0;
    if (failA >= c->norm.count || !assert_raise_block(c, failA, c->norm.count, &failAEnd)) return 0;
    if (!cleanup_block(c, cleanupA, startB, &raiseA)) return 0;
    uint32_t tB0 = startB;
    while (tB0 < end && !(ops[tB0].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work;
        ++tB0;
    }
    if (tB0 <= startB || tB0 >= end || ops[tB0].id != OP(POP_JUMP_IF_FALSE)) return 0;
    uint32_t cleanupB = ops[tB0].target;
    if (cleanupB <= tB0 + 2 || cleanupB >= end || ops[cleanupB].id != OP(POP_TOP)) return 0;
    uint32_t finalB = PY_NO_INDEX;
    at = tB0 + 1;
    while (at < cleanupB && countB < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanupB && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == cleanupB || next >= cleanupB) return 0;
        testsB[countB++] = next;
        if (ops[next].id == OP(POP_JUMP_IF_TRUE)) { finalB = next; break; }
        if (ops[next].id != OP(POP_JUMP_IF_FALSE) || ops[next].target != cleanupB) return 0;
        at = next + 1;
    }
    if (finalB == PY_NO_INDEX || finalB + 1 >= cleanupB || finalB + 2 > cleanupB) return 0;
    uint32_t success = ops[finalB].target;
    if (success <= cleanupB || success >= end) return 0;
    if (!failure_block(c, finalB + 1, cleanupB, &raiseFinalB)) return 0;
    if (!cleanup_block(c, cleanupB, success, &raiseB)) return 0;
    /* No outside entry; every internal edge must be one of the proven chain or
     * failure edges. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & (PY_JUMP | PY_SETUP))) continue;
        uint32_t t = p->target;
        if (t > pc && t < success)
        {
            if (j < pc || j >= success) return 0;
            if (p->flags & PY_SETUP) return 0;
            bool known = false;
            if (j == pc) known = t == cleanupA;
            for (unsigned k = 0; k < countA; ++k) if (j == testsA[k]) known = t == (testsA[k] == finalA ? failA : cleanupA);
            if (j == finalA + 1) known = t == startB;
            if (j >= cleanupA && j < startB) known = true;
            if (j == tB0) known = t == cleanupB;
            for (unsigned k = 0; k < countB; ++k) if (j == testsB[k]) known = t == (testsB[k] == finalB ? success : cleanupB);
            if (j >= finalB + 1 && j < success) known = true;
            if (!known) return 0;
        }
        else if ((t <= pc || t >= success) && j >= pc && j < success) continue;
        else if (j >= pc && j < success && (p->flags & PY_SETUP)) return 0;
    }
    py_expr *chainA = py_new_expr(s, PE_COMPARE_CHAIN), *chainB = py_new_expr(s, PE_COMPARE_CHAIN);
    py_expr **values = py_items(s, PY_MAX_STACK), **setup = py_items(s, PY_MAX_STACK);
    if (!chainA || !chainB || !values || !setup || !(chainA->items = py_items(s, CHAIN_CAP + 1))
        || !(chainB->items = py_items(s, CHAIN_CAP + 1))) return -1;
    chainA->items[chainA->count++] = stack[1];
    chainA->first_op = stack[1]->first_op;
    values[0] = stack[0];
    size_t vt = 1;
    uint32_t atA = pc + 1;
    for (unsigned i = 0; i < countA; ++i)
    {
        py_expr *middle = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, atA, testsA[i], values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chainA->items[chainA->count++] = comparison;
        if (testsA[i] == finalA)
        {
            if (vt) return -1;
            break;
        }
        if (vt != 1 || values[0] != comparison->b) return -1;
        atA = testsA[i] + 1;
    }
    py_code setupCode;
    part_of(&setupCode, c);
    size_t setupTop = 0;
    if (!py_recover_range(s, &setupCode, index, startB, tB0, setup, &setupTop, loop, depth + 1)
        || setupCode.first || setupTop != 2 || setup[1]->kind != PE_COMPARE || setup[0] != setup[1]->b)
        return -1;
    chainB->items[chainB->count++] = setup[1];
    chainB->first_op = setup[1]->first_op;
    values[0] = setup[0];
    vt = 1;
    uint32_t atB = tB0 + 1;
    for (unsigned i = 0; i < countB; ++i)
    {
        py_expr *middle = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, atB, testsB[i], values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chainB->items[chainB->count++] = comparison;
        if (testsB[i] == finalB)
        {
            if (vt) return -1;
            break;
        }
        if (vt != 1 || values[0] != comparison->b) return -1;
        atB = testsB[i] + 1;
    }
    py_expr *both = py_new_expr(s, PE_BOOL);
    if (!both) return -1;
    both->a = chainA;
    both->b = chainB;
    both->text = "and";
    both->first_op = chainA->first_op;
    for (uint32_t j = pc; j < success; ++j)
        if (ops[j].id == OP(NOP)) both->flags |= PY_EXPR_ASSERT_AND_LINES;
    py_stmt *st = py_add_stmt(s, c, PS_ASSERT, both, NULL);
    if (!st) return -1;
    uint32_t identity = st->identity;
    c->owners[pc] = identity;
    for (unsigned i = 0; i < countA; ++i) c->owners[testsA[i]] = identity;
    c->owners[finalA] = c->owners[finalA + 1] = identity;
    for (uint32_t j = cleanupA; j < startB; ++j) c->owners[j] = identity;
    c->owners[tB0] = identity;
    for (unsigned i = 0; i < countB; ++i) c->owners[testsB[i]] = identity;
    for (uint32_t j = finalB + 1; j < success; ++j) c->owners[j] = identity;
    for (uint32_t j = failA; j < failAEnd && j < c->norm.count; ++j) c->owners[j] = identity;
    (void)raiseA; (void)raiseB; (void)raiseFinalB;
    *top = 0;
    *after = success;
    return 1;
}
/* assert not (a < b < c) or (d < e < f) or (g < h < i):
 * the first chained comparison is negated, so both its intermediate cleanup
 * and its final false edge reach the assertion's success continuation. The
 * middle chain's failure paths fall into the last positive chain, whose
 * failure blocks raise the assertion. */
static int py_k42_assert_or_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (c->exception_count || c->norm.generator || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || depth >= 64 || *top != 2 || pc >= end
        || end > c->norm.count || ops[pc].id != OP(POP_JUMP_IF_FALSE) || !stack[1]
        || stack[1]->kind != PE_COMPARE || stack[0] != stack[1]->b) return 0;
    uint32_t cleanupA = ops[pc].target;
    if (cleanupA <= pc + 2 || cleanupA + 1 >= end || cleanupA >= c->norm.count
        || ops[cleanupA].id != OP(POP_TOP)) return 0;
    uint32_t testsA[CHAIN_CAP], testsB[CHAIN_CAP], testsC[CHAIN_CAP];
    unsigned countA = 0, countB = 0, countC = 0;
    uint32_t finalA = PY_NO_INDEX, at = pc + 1;
    while (at < cleanupA && countA < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanupA && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == cleanupA || next >= cleanupA || ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
        testsA[countA++] = next;
        if (ops[next].target == cleanupA) { at = next + 1; continue; }
        finalA = next;
        break;
    }
    if (finalA == PY_NO_INDEX || cleanupA != finalA + 2 || finalA + 1 >= end
        || !plain_jump(ops + finalA + 1)) return 0;
    uint32_t startB = ops[finalA + 1].target;
    uint32_t success = ops[finalA].target;
    bool cleanup_copy = false;
    if (success <= startB || success >= end) return 0;
    if (startB == cleanupA + 2)
    {
        if (!plain_jump(ops + cleanupA + 1) || ops[cleanupA + 1].target != success) return 0;
    }
    else
    {
        /* 3.12 copies the whole terminal continuation after the first chain's
         * POP_TOP instead of jumping to its later copy. */
        if (startB <= cleanupA + 1 || startB >= success) return 0;
        uint32_t tail = startB - (cleanupA + 1);
        if (success + tail != end) return 0;
        for (uint32_t k = 0; k < tail; ++k)
        {
            const py_op *a = ops + cleanupA + 1 + k, *b = ops + success + k;
            if ((a->flags & (PY_JUMP | PY_SETUP)) || !same_op(a, b)) return 0;
        }
        if (!(ops[success + tail - 1].flags & PY_STOP)) return 0;
        cleanup_copy = true;
    }
    uint32_t tB0 = startB;
    while (tB0 < end && !(ops[tB0].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work;
        ++tB0;
    }
    if (tB0 <= startB || tB0 >= success || ops[tB0].id != OP(POP_JUMP_IF_FALSE)) return 0;
    uint32_t cleanupB = ops[tB0].target;
    if (cleanupB <= tB0 + 2 || cleanupB >= success || ops[cleanupB].id != OP(POP_TOP)) return 0;
    uint32_t finalB = PY_NO_INDEX;
    at = tB0 + 1;
    while (at < cleanupB && countB < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanupB && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == cleanupB || next >= cleanupB) return 0;
        testsB[countB++] = next;
        if (ops[next].id == OP(POP_JUMP_IF_TRUE)) { finalB = next; break; }
        if (ops[next].id != OP(POP_JUMP_IF_FALSE) || ops[next].target != cleanupB) return 0;
        at = next + 1;
    }
    if (finalB == PY_NO_INDEX || cleanupB != finalB + 2 || ops[finalB].target != success
        || !plain_jump(ops + finalB + 1)) return 0;
    uint32_t startC = ops[finalB + 1].target;
    if (startC != cleanupB + 1 || startC >= success) return 0;
    uint32_t tC0 = startC;
    while (tC0 < success && !(ops[tC0].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work;
        ++tC0;
    }
    if (tC0 <= startC || tC0 >= success || ops[tC0].id != OP(POP_JUMP_IF_FALSE)) return 0;
    uint32_t cleanupC = ops[tC0].target;
    if (cleanupC <= tC0 + 2 || cleanupC >= success || ops[cleanupC].id != OP(POP_TOP)) return 0;
    uint32_t finalC = PY_NO_INDEX;
    at = tC0 + 1;
    while (at < cleanupC && countC < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanupC && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == cleanupC || next >= cleanupC) return 0;
        testsC[countC++] = next;
        if (ops[next].id == OP(POP_JUMP_IF_TRUE)) { finalC = next; break; }
        if (ops[next].id != OP(POP_JUMP_IF_FALSE) || ops[next].target != cleanupC) return 0;
        at = next + 1;
    }
    if (finalC == PY_NO_INDEX || finalC + 1 >= cleanupC || ops[finalC].target != success) return 0;
    uint32_t fail1 = 0, fail2 = 0;
    if (!failure_block(c, finalC + 1, cleanupC, &fail1)) return 0;
    if (!cleanup_block(c, cleanupC, success, &fail2)) return 0;
    /* No outside entry; every internal jump keeps its proven role. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & (PY_JUMP | PY_SETUP))) continue;
        uint32_t t = p->target;
        if (!(t > pc && t < success)) continue;
        if (j < pc || j >= success) return 0;
        if (p->flags & PY_SETUP) return 0;
        bool known = false;
        if (j == pc) known = t == cleanupA;
        for (unsigned k = 0; k < countA; ++k)
            if (j == testsA[k]) known = t == (testsA[k] == finalA ? success : cleanupA);
        if (j == finalA + 1) known = t == startB;
        if (j >= cleanupA && j < startB) known = t == success;
        if (j == tB0) known = t == cleanupB;
        for (unsigned k = 0; k < countB; ++k)
            if (j == testsB[k]) known = t == (testsB[k] == finalB ? success : cleanupB);
        if (j == finalB + 1) known = t == startC;
        if (j == cleanupB) known = false;
        if (j == tC0) known = t == cleanupC;
        for (unsigned k = 0; k < countC; ++k)
            if (j == testsC[k]) known = t == (testsC[k] == finalC ? success : cleanupC);
        if (j >= finalC + 1 && j < success) known = true;
        if (!known) return 0;
    }
    py_expr *chainA = py_new_expr(s, PE_COMPARE_CHAIN), *chainB = py_new_expr(s, PE_COMPARE_CHAIN);
    py_expr *chainC = py_new_expr(s, PE_COMPARE_CHAIN);
    py_expr **values = py_items(s, PY_MAX_STACK), **setup = py_items(s, PY_MAX_STACK);
    if (!chainA || !chainB || !chainC || !values || !setup
        || !(chainA->items = py_items(s, CHAIN_CAP + 1)) || !(chainB->items = py_items(s, CHAIN_CAP + 1))
        || !(chainC->items = py_items(s, CHAIN_CAP + 1))) return -1;
    chainA->items[chainA->count++] = stack[1];
    chainA->first_op = stack[1]->first_op;
    values[0] = stack[0];
    size_t vt = 1;
    uint32_t atA = pc + 1;
    for (unsigned i = 0; i < countA; ++i)
    {
        py_expr *middle = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, atA, testsA[i], values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chainA->items[chainA->count++] = comparison;
        if (testsA[i] == finalA) { if (vt) return -1; break; }
        if (vt != 1 || values[0] != comparison->b) return -1;
        atA = testsA[i] + 1;
    }
    py_code setupB;
    part_of(&setupB, c);
    size_t topB = 0;
    if (!py_recover_range(s, &setupB, index, startB, tB0, setup, &topB, loop, depth + 1)
        || setupB.first || topB != 2 || setup[1]->kind != PE_COMPARE || setup[0] != setup[1]->b) return -1;
    chainB->items[chainB->count++] = setup[1];
    chainB->first_op = setup[1]->first_op;
    values[0] = setup[0];
    vt = 1;
    uint32_t atB = tB0 + 1;
    for (unsigned i = 0; i < countB; ++i)
    {
        py_expr *middle = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, atB, testsB[i], values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chainB->items[chainB->count++] = comparison;
        if (testsB[i] == finalB) { if (vt) return -1; break; }
        if (vt != 1 || values[0] != comparison->b) return -1;
        atB = testsB[i] + 1;
    }
    py_code setupC;
    part_of(&setupC, c);
    size_t topC = 0;
    if (!py_recover_range(s, &setupC, index, startC, tC0, setup, &topC, loop, depth + 1)
        || setupC.first || topC != 2 || setup[1]->kind != PE_COMPARE || setup[0] != setup[1]->b) return -1;
    chainC->items[chainC->count++] = setup[1];
    chainC->first_op = setup[1]->first_op;
    values[0] = setup[0];
    vt = 1;
    uint32_t atC = tC0 + 1;
    for (unsigned i = 0; i < countC; ++i)
    {
        py_expr *middle = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, atC, testsC[i], values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chainC->items[chainC->count++] = comparison;
        if (testsC[i] == finalC) { if (vt) return -1; break; }
        if (vt != 1 || values[0] != comparison->b) return -1;
        atC = testsC[i] + 1;
    }
    py_expr *notA = py_new_expr(s, PE_UNARY), *orAB = py_new_expr(s, PE_BOOL), *orABC = py_new_expr(s, PE_BOOL);
    if (!notA || !orAB || !orABC) return -1;
    notA->a = chainA; notA->text = "not "; notA->first_op = chainA->first_op;
    orAB->a = notA; orAB->b = chainB; orAB->text = "or"; orAB->first_op = notA->first_op;
    orABC->a = orAB; orABC->b = chainC; orABC->text = "or"; orABC->first_op = orAB->first_op;
    py_stmt *st = py_add_stmt(s, c, PS_ASSERT, orABC, NULL);
    if (!st) return -1;
    uint32_t identity = st->identity;
    c->owners[pc] = identity;
    for (unsigned i = 0; i < countA; ++i) c->owners[testsA[i]] = identity;
    c->owners[finalA] = c->owners[finalA + 1] = identity;
    if (cleanup_copy)
    {
        c->owners[cleanupA] = identity;
        for (uint32_t j = cleanupA + 1; j < startB; ++j) c->owners[j] = PY_NO_INDEX;
    }
    else
        for (uint32_t j = cleanupA; j < startB; ++j) c->owners[j] = identity;
    c->owners[tB0] = identity;
    for (unsigned i = 0; i < countB; ++i) c->owners[testsB[i]] = identity;
    c->owners[finalB] = c->owners[finalB + 1] = identity;
    c->owners[cleanupB] = identity;
    c->owners[tC0] = identity;
    for (unsigned i = 0; i < countC; ++i) c->owners[testsC[i]] = identity;
    c->owners[finalC] = identity;
    for (uint32_t j = finalC + 1; j < success; ++j) c->owners[j] = identity;
    (void)fail1; (void)fail2;
    *top = 0;
    *after = success;
    return 1;
}
int py_k42_or_chain_if(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end, py_expr *value,
    py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (!value || c->exception_count || c->norm.generator || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || depth >= 64 || pc >= end || end > c->norm.count
        || ops[pc].id != OP(POP_JUMP_IF_TRUE)) return 0;
    uint32_t truebody = ops[pc].target;
    if (truebody <= pc + 1 || truebody >= end) return 0;
    uint32_t at = pc + 1, t0 = pc + 1;
    while (t0 < end && !(ops[t0].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work;
        ++t0;
    }
    if (t0 <= at || t0 >= truebody || ops[t0].id != OP(POP_JUMP_IF_FALSE)) return 0;
    uint32_t cleanup = ops[t0].target;
    if (cleanup <= t0 + 2 || cleanup >= truebody || cleanup >= end || ops[cleanup].id != OP(POP_TOP)) return 0;
    uint32_t tests[CHAIN_CAP], final = PY_NO_INDEX;
    unsigned count = 0;
    at = t0 + 1;
    while (at < cleanup && count < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == cleanup || next >= cleanup || ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
        tests[count++] = next;
        if (ops[next].target == cleanup) { at = next + 1; continue; }
        final = next;
        break;
    }
    if (final == PY_NO_INDEX || cleanup != final + 2 || final + 1 >= end
        || !plain_jump(ops + final + 1) || ops[final + 1].target != truebody) return 0;
    uint32_t continuation = ops[final].target;
    if (continuation <= truebody || continuation >= end) return 0;
    bool cleanup_copy = false;
    if (cleanup + 2 == truebody)
    {
        if (!plain_jump(ops + cleanup + 1) || ops[cleanup + 1].target != continuation) return 0;
    }
    else
    {
        if (truebody <= cleanup + 1) return 0;
        uint32_t tail = truebody - (cleanup + 1);
        if (continuation + tail != end) return 0;
        for (uint32_t k = 0; k < tail; ++k)
        {
            const py_op *a = ops + cleanup + 1 + k, *b = ops + continuation + k;
            if ((a->flags & (PY_JUMP | PY_SETUP)) || !same_op(a, b)) return 0;
        }
        if (!(ops[continuation + tail - 1].flags & PY_STOP)) return 0;
        cleanup_copy = true;
    }
    /* No outside edge may enter the condition/cleanup region. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & (PY_JUMP | PY_SETUP))) continue;
        if (p->target <= pc || p->target >= truebody) continue;
        if (j < pc || j >= truebody) return 0;
        if (p->flags & PY_SETUP) return 0;
        bool known = false;
        if (j == pc) known = p->target == truebody;
        if (j == t0) known = p->target == cleanup;
        for (unsigned k = 0; k < count; ++k)
            if (j == tests[k]) known = p->target == (tests[k] == final ? continuation : cleanup);
        if (j == final + 1) known = p->target == truebody;
        if (j == cleanup + 1 && !cleanup_copy) known = p->target == continuation;
        if (!known) return 0;
    }
    py_code setup;
    part_of(&setup, c);
    py_expr **values = py_items(s, PY_MAX_STACK);
    if (!values) return -1;
    size_t vt = 0;
    if (!py_recover_range(s, &setup, index, pc + 1, t0, values, &vt, loop, depth + 1)
        || setup.first || vt != 2 || values[1]->kind != PE_COMPARE || values[0] != values[1]->b) return -1;
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN);
    if (!chain || !(chain->items = py_items(s, CHAIN_CAP + 1))) return -1;
    chain->items[chain->count++] = values[1];
    chain->first_op = values[1]->first_op;
    /* values[0] is the shared chain middle; values[1] the first compare. */
    size_t chain_top = 1;
    uint32_t atc = t0 + 1;
    for (unsigned i = 0; i < count; ++i)
    {
        py_expr *mid = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, atc, tests[i], values, &chain_top, loop, depth + 1)
            || term.first || !chain_top || values[chain_top - 1]->kind != PE_COMPARE
            || values[chain_top - 1]->a != mid) return -1;
        py_expr *comparison = values[--chain_top];
        chain->items[chain->count++] = comparison;
        if (tests[i] == final) { if (chain_top) return -1; break; }
        if (chain_top != 1 || values[0] != comparison->b) return -1;
        atc = tests[i] + 1;
    }
    (void)atc;
    py_expr *cond = py_new_expr(s, PE_BOOL);
    py_code body;
    part_of(&body, c);
    py_expr **body_stack = py_items(s, PY_MAX_STACK);
    if (!cond || !body_stack) return -1;
    cond->a = value;
    cond->b = chain;
    cond->text = "or";
    cond->first_op = value->first_op;
    size_t body_top = 0;
    if (!py_recover_range(s, &body, index, truebody, continuation, body_stack, &body_top, loop, depth + 1)
        || body_top || !body.first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, cond, NULL);
    if (!st) return -1;
    st->body = body.first;
    uint32_t identity = st->identity;
    c->owners[pc] = identity;
    c->owners[t0] = identity;
    for (unsigned i = 0; i < count; ++i) c->owners[tests[i]] = identity;
    c->owners[final] = c->owners[final + 1] = identity;
    if (cleanup_copy)
    {
        c->owners[cleanup] = identity;
        for (uint32_t j = cleanup + 1; j < truebody; ++j) c->owners[j] = PY_NO_INDEX;
    }
    else
    {
        c->owners[cleanup] = c->owners[cleanup + 1] = identity;
    }
    *after = continuation;
    return 1;
}
/* if a == d[i] != 2: return 5   (inside a loop)
 * The final comparison fails through the loop's implicit latch jump while
 * the intermediate cleanup performs the same backedge after POP_TOP. */
static int py_k42_chain_loop_return(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (!loop || c->exception_count || c->norm.generator || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || depth >= 64 || *top != 2 || pc >= end || end > c->norm.count
        || ops[pc].id != OP(POP_JUMP_IF_FALSE) || !stack[1] || stack[1]->kind != PE_COMPARE
        || stack[0] != stack[1]->b) return 0;
    uint32_t cleanup = ops[pc].target;
    if (cleanup <= pc + 2 || cleanup >= end || cleanup >= c->norm.count || ops[cleanup].id != OP(POP_TOP)) return 0;
    uint32_t tests[CHAIN_CAP], final = PY_NO_INDEX, at = pc + 1;
    unsigned count = 0;
    while (at < cleanup && count < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == cleanup || next >= cleanup || ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
        tests[count++] = next;
        if (ops[next].target != cleanup) { final = next; break; }
        at = next + 1;
    }
    if (final == PY_NO_INDEX || final + 1 >= cleanup || ops[final + 1].id != OP(POP_TOP)) return 0;
    uint32_t latch = ops[final].target;
    if (cleanup + 2 >= end || latch != cleanup + 2 || latch >= end
        || !plain_jump(ops + cleanup + 1) || !plain_jump(ops + latch)
        || ops[cleanup + 1].target != loop->header || ops[latch].target != loop->header) return 0;
    for (uint32_t j = pc; j < cleanup; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (p->flags & PY_SETUP) return 0;
        if (!(p->flags & PY_JUMP) || p->flags & PY_COND) continue;
        if (j == final + 1 || j == cleanup + 1) continue;
        return 0;
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & (PY_JUMP | PY_SETUP)) || p->target <= pc || p->target >= final + 1) continue;
        if (j >= pc && j <= final) continue;
        if (j >= final + 2 && j < cleanup) continue;
        return 0;
    }
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), **values = py_items(s, PY_MAX_STACK);
    if (!chain || !values || !(chain->items = py_items(s, CHAIN_CAP + 1))) return -1;
    chain->items[chain->count++] = stack[1];
    chain->first_op = stack[1]->first_op;
    values[0] = stack[0];
    size_t vt = 1;
    uint32_t atc = pc + 1;
    for (unsigned i = 0; i < count; ++i)
    {
        py_expr *middle = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, atc, tests[i], values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        if (tests[i] == final) { if (vt) return -1; break; }
        if (vt != 1 || values[0] != comparison->b) return -1;
        atc = tests[i] + 1;
    }
    py_code body;
    part_of(&body, c);
    py_expr **body_stack = py_items(s, PY_MAX_STACK);
    if (!body_stack) return -1;
    size_t body_top = 0;
    if (!py_recover_range(s, &body, index, final + 2, cleanup, body_stack, &body_top, loop, depth + 1)
        || body_top || !body.first || !body.seen_return) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, chain, NULL);
    if (!st) return -1;
    st->body = body.first;
    uint32_t identity = st->identity;
    c->owners[pc] = identity;
    for (unsigned i = 0; i < count; ++i) c->owners[tests[i]] = identity;
    c->owners[final + 1] = identity;
    c->owners[cleanup] = c->owners[cleanup + 1] = identity;
    *top = 0;
    *after = latch;
    return 1;
}
/* An async generator expression filter with a chained comparison.  The
 * failed tests converge on one cleanup POP_TOP whose jump and the final
 * rejection edge both return to the comprehension loop header/latch. */
static int py_k42_chain_loop_filter(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (!loop || !c->genexpr || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || depth >= 64 || *top != 2 || pc >= end
        || end > c->norm.count || ops[pc].id != OP(POP_JUMP_IF_FALSE) || !stack[1]
        || stack[1]->kind != PE_COMPARE || stack[0] != stack[1]->b) return 0;
    uint32_t cleanup = ops[pc].target;
    if (cleanup <= pc + 2 || cleanup >= end || cleanup >= c->norm.count
        || ops[cleanup].id != OP(POP_TOP) || (ops[cleanup + 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP)
        return 0;
    uint32_t tests[CHAIN_CAP], final = PY_NO_INDEX, at = pc + 1;
    unsigned count = 0;
    while (at < cleanup && count < CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next >= cleanup || next == at || !(ops[next].flags & PY_COND)) return 0;
        if (ops[next].target == cleanup)
        {
            if (ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
            tests[count++] = next;
            at = next + 1;
            continue;
        }
        final = next;
        tests[count++] = final;
        break;
    }
    if (final == PY_NO_INDEX || count < 1 || final + 1 >= cleanup) return 0;
    const py_op *q = ops + final;
    uint32_t body_jump, body, reject = PY_NO_INDEX;
    bool threaded = c->view.mode <= XXBYTE_PYTHON_MODE(3, 11)
        || (q->id == OP(POP_JUMP_IF_FALSE) && q->target == loop->latch);
    if (threaded)
    {
        if (q->id != OP(POP_JUMP_IF_FALSE) || (q->target != loop->header && q->target != loop->latch)
            || cleanup != final + 2) return 0;
        body_jump = final + 1;
        if ((ops[body_jump].flags & (PY_JUMP | PY_COND)) != PY_JUMP) return 0;
        body = ops[body_jump].target;
    }
    else
    {
        if (q->id != OP(POP_JUMP_IF_TRUE) || q->target != final + 2 || cleanup != final + 3
            || (ops[final + 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP
            || ops[final + 1].target != loop->header
            || (ops[final + 2].flags & (PY_JUMP | PY_COND)) != PY_JUMP) return 0;
        reject = final + 1;
        body_jump = final + 2;
        body = ops[body_jump].target;
    }
    uint32_t cleanup_target = ops[cleanup + 1].target, latch = loop->latch;
    if (body != cleanup + 2 || latch == PY_NO_INDEX || body >= latch || latch >= end
        || (ops[latch].flags & (PY_JUMP | PY_COND)) != PY_JUMP || ops[latch].target != loop->header
        || (cleanup_target != latch && cleanup_target != loop->header)) return 0;
    for (uint32_t j = pc; j < cleanup; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (p->flags & PY_SETUP) return 0;
        if (!(p->flags & PY_JUMP)) continue;
        if (p->flags & PY_COND)
        {
            bool known = j == pc || j == final;
            for (unsigned i = 0; i < count; i++) known |= j == tests[i];
            if (!known) return 0;
            continue;
        }
        if (j != body_jump && j != cleanup + 1 && j != reject) return 0;
    }
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), **values = py_items(s, PY_MAX_STACK);
    if (!chain || !values || !(chain->items = py_items(s, CHAIN_CAP + 1))) return -1;
    chain->items[chain->count++] = stack[1];
    chain->first_op = stack[1]->first_op;
    values[0] = stack[0];
    size_t vt = 1;
    uint32_t atc = pc + 1;
    for (unsigned i = 0; i < count; ++i)
    {
        py_expr *middle = values[0];
        py_code term;
        part_of(&term, c);
        if (!py_recover_range(s, &term, index, atc, tests[i], values, &vt, loop, depth + 1)
            || term.first || !vt || values[vt - 1]->kind != PE_COMPARE
            || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        if (tests[i] == final) { if (vt) return -1; break; }
        if (vt != 1 || values[0] != comparison->b) return -1;
        atc = tests[i] + 1;
    }
    py_code body_code;
    part_of(&body_code, c);
    py_expr **body_stack = py_items(s, PY_MAX_STACK);
    size_t body_top = 0;
    if (!body_stack || !py_recover_range(s, &body_code, index, body, latch, body_stack, &body_top, loop, depth + 1)
        || body_top || !body_code.first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, chain, NULL);
    if (!st) return -1;
    st->body = body_code.first;
    uint32_t identity = st->identity;
    c->owners[pc] = identity;
    for (unsigned i = 0; i < count; i++) c->owners[tests[i]] = identity;
    c->owners[body_jump] = identity;
    c->owners[cleanup] = c->owners[cleanup + 1] = identity;
    c->norm.ops[body_jump].comp_filter_jump = true;
    c->norm.ops[cleanup + 1].comp_filter_jump = true;
    c->norm.ops[latch].comp_filter_jump = true;
    if (reject != PY_NO_INDEX)
    {
        c->owners[reject] = identity;
        c->edges[reject] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, identity};
        c->norm.ops[reject].comp_filter_jump = true;
    }
    *top = 0;
    *after = latch;
    return 1;
}
int py_k42_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    int plain = py_k42_chain_loop_return(s, c, index, pc, end, stack, top, loop, depth, after);
    if (!plain) plain = py_k42_chain_loop_filter(s, c, index, pc, end, stack, top, loop, depth, after);
    if (!plain) plain = py_k42_assert_or_chain(s, c, index, pc, end, stack, top, loop, depth, after);
    if (!plain) plain = py_k42_assert_and_chain(s, c, index, pc, end, stack, top, loop, depth, after);
    if (!plain) plain = py_plain_chain(s, c, index, pc, end, stack, top, loop, depth, after);
    if (!plain) plain = py_k59_loop_chain(s, c, index, pc, end, stack, top, loop, depth, after);
    if (!plain) plain = py_k53_chain_terminal(s, c, index, pc, end, stack, top, loop, depth, after); /* K53 */
    if (!plain) plain = py_k42_negated_chain(s, c, index, pc, end, stack, top, loop, depth, after);
    return plain ? plain : py_plain_chain_branch(s, c, index, pc, end, stack, top, loop, depth, after);
}
