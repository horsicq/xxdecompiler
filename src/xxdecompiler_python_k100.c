/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* K100: real compiled 3.10-3.13 bytecode, unverified stdlib objects. */
#include "xxdecompiler_python_k100.h"
#include "xxdecompiler_python_loops314.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

typedef struct k100_handler
{
    uint32_t target, depth, lasti;
} k100_handler;

static bool k100_release(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13);
}
static bool k100_graph(const py_code *c)
{
    return c->loops && c->dominators && c->block_at && c->block_first && c->block_count
        && c->block_count <= XDC_GRAPH_MAX_BLOCKS;
}
static bool k100_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->id != OP(JUMP_BACKWARD_NO_INTERRUPT);
}
static bool k100_member(const py_code *c, uint32_t header, uint32_t pc)
{
    return header < c->norm.count && pc < c->norm.count
        && c->loops[(size_t)c->block_at[header] * c->block_count + c->block_at[pc]];
}
/* The handler of the entry covering `pc` (3.11+ tables are flat: at most one
 * entry covers an instruction); target PY_NO_INDEX when none does. False
 * when two entries cover it. */
static bool k100_handler_at(py_source *s, const py_code *c, uint32_t pc, k100_handler *h)
{
    bool found = false;
    h->target = PY_NO_INDEX; h->depth = h->lasti = 0;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->first <= pc && pc < e->end)
        {
            if (found) return false;
            found = true;
            h->target = e->target; h->depth = e->depth; h->lasti = e->lasti;
        }
    }
    return true;
}
static bool k100_same(const k100_handler *a, const k100_handler *b)
{
    return a->target == b->target && a->depth == b->depth && a->lasti == b->lasti;
}
/* py_k42_terminal_suite for protected code: every normal path from first
 * ends in a return/raise/reraise, a continue or a jump past the body, and
 * never falls into `end`. Exception edges are not followed. */
static int k100_terminal(py_source *s, const py_code *c, uint32_t first, uint32_t end, const py_loop *loop)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS];
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    if (first >= end || end > c->norm.count || loop->header >= first || loop->latch == PY_NO_INDEX
        || end != loop->latch + 1) return 0;
    memset(seen, 0, sizeof(seen));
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
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RETURN_CONST) && p->id != OP(RAISE_VARARGS)
                && p->id != OP(RERAISE)) return 0;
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
            if (to == end) return 0;
            if (unconditional && (to == loop->header || to > end)) continue;
            if (to < first || to > end) return 0;
            uint32_t dest = c->block_at[to];
            if (to < next && (!k100_member(c, to, next - 1)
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
int py_k100_positive(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end, py_expr *test, py_loop *loop,
    unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (!k100_release(c) || !c->exception_count || !k100_graph(c) || !pc || c->genexpr || !loop || loop->form != 1
        || depth >= 64 || pc + 2 >= end || end > c->norm.count || loop->header >= pc || !test
        || ops[pc - 1].raw.id != ops[pc - 1].id || (ops[pc - 1].flags & (PY_JUMP | PY_STOP | PY_SETUP))
        || ops[pc].id != OP(POP_JUMP_IF_TRUE) || ops[pc].raw.id != OP(POP_JUMP_IF_TRUE) || ops[pc].target != pc + 2
        || !k100_jump(ops + pc + 1) || ops[pc + 1].raw.id != OP(JUMP_BACKWARD) || ops[pc + 1].target != loop->header
        || ops[loop->header].id != OP(FOR_ITER) || !k100_member(c, loop->header, pc + 1)) return 0;
    /* An identity/membership test has no negated spelling. Any other test
     * (its `if not t: continue` spelling prints a continue statement whose
     * jump the compiler would cover) only in the protected layout below. */
    bool identity = (ops[pc - 1].id == OP(IS_OP) || ops[pc - 1].id == OP(CONTAINS_OP))
        && ops[pc - 1].raw_arg == ops[pc - 1].arg && ops[pc - 1].arg <= 1
        && test->kind == PE_COMPARE && test->text
        && !strcmp(test->text, ops[pc - 1].id == OP(IS_OP) ? (ops[pc - 1].arg ? "is not" : "is")
            : (ops[pc - 1].arg ? "not in" : "in"));
    if (!identity && (ops[pc - 1].id == OP(IS_OP) || ops[pc - 1].id == OP(CONTAINS_OP)
            || (test->kind == PE_UNARY && test->text && !strcmp(test->text, "not ")))) return 0;
    uint32_t finish = end, latch_at = PY_NO_INDEX;
    bool latch = end - 1 == loop->latch && k100_jump(ops + end - 1) && ops[end - 1].target == loop->header;
    bool shared_latch = end == loop->latch && end < c->norm.count
        && k100_jump(ops + end) && ops[end].target == loop->header;
    if (latch) latch_at = end - 1;
    else if (shared_latch) latch_at = end;
    else
    {
        int terminal = k100_terminal(s, c, pc + 2, end, loop);
        if (terminal <= 0) return terminal;
    }
    if (latch) --finish;
    if (finish <= pc + 2) return 0;
    /* One exception context for the test, its continue, the loop header and
     * the latch: the statement belongs to the loop body itself. */
    k100_handler h, other;
    if (!k100_handler_at(s, c, loop->header, &h)) return 0;
    if (!k100_handler_at(s, c, pc - 1, &other) || !k100_same(&h, &other)) return 0;
    /* Under a handler the compiler leaves the false path's latch copy at
     * pc + 1 outside the table; 3.12 keeps the test jump covered, 3.13
     * leaves it out too. Only that exact layout is accepted. */
    k100_handler none = {PY_NO_INDEX, 0, 0};
    bool covered = h.target != PY_NO_INDEX;
    if (!identity && !covered) return 0;
    if (!k100_handler_at(s, c, pc, &other)
        || !k100_same(covered && c->view.mode == XXBYTE_PYTHON_MODE(3, 12) ? &h : &none, &other)) return 0;
    if (!k100_handler_at(s, c, pc + 1, &other) || !k100_same(&none, &other)) return 0;
    if (latch_at != PY_NO_INDEX && (!k100_handler_at(s, c, latch_at, &other) || !k100_same(&h, &other))) return 0;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->target >= pc - 1 && e->target <= pc + 2) return 0;
        if (e->end <= pc + 2 || e->first >= finish) continue;
        bool inside = e->first >= pc + 2 && e->end <= finish;
        bool same = e->target == h.target && e->depth == h.depth && e->lasti == h.lasti;
        if (!inside && !same) return 0;
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & (PY_JUMP | PY_SETUP)) || (j >= pc && j < end)) continue;
        if (ops[j].target > pc && ops[j].target < end) return 0;
    }
    py_code body = *c;
    body.first = body.last = NULL; body.seen_return = false; body.return_value = NULL;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!stack || !py_recover_range(s, &body, index, pc + 2, finish, stack, &top, loop, depth + 1)
        || top || !body.first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, test, NULL);
    if (!st) return -1;
    st->body = body.first;
    c->owners[pc] = c->owners[pc + 1] = st->identity;
    /* No continue statement is printed: the jump is the false path's copy of
     * the body's implicit latch (3.12/3.13 may leave it uncovered). */
    c->edges[pc + 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    if (latch)
    {
        c->owners[end - 1] = st->identity;
        c->edges[end - 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    }
    return 1;
}
