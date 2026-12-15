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
int py_k42_late_empty_tuple(py_source *s, const py_code *c, const py_expr *e, size_t index, uint8_t *constants)
{
    xxbyte_python_object last;
    xxbyte_python_object_desc d;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || !e || e->kind != PE_CALL
        || !(e->flags & 4) || index || e->count != 2 || e->creation_op >= c->norm.count
        || c->norm.ops[e->creation_op].id != OP(CALL_FUNCTION_EX) || !e->items[0] || e->items[0]->kind != PE_STAR
        || !e->items[0]->a || e->items[0]->a->kind != PE_CONST || !c->view.metadata.const_count || c->table_seeds) return 0;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->view.metadata.const_count - 1, &last)
            != XXBYTE_STATUS_OK) return -1;
    if (last != e->items[0]->a->object || xxbyte_python_object_info(s->file, last, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count) return 0;
    if (constants) constants[c->view.metadata.const_count - 1] = 1;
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
int py_k42_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    int plain = py_plain_chain(s, c, index, pc, end, stack, top, loop, depth, after);
    if (!plain) plain = py_k59_loop_chain(s, c, index, pc, end, stack, top, loop, depth, after);
    if (!plain) plain = py_k53_chain_terminal(s, c, index, pc, end, stack, top, loop, depth, after); /* K53 */
    if (!plain) plain = py_k42_negated_chain(s, c, index, pc, end, stack, top, loop, depth, after);
    return plain ? plain : py_plain_chain_branch(s, c, index, pc, end, stack, top, loop, depth, after);
}
