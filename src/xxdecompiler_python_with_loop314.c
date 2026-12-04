/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A 3.14 implicit manager latch has two interruptible jumps to the loop
 * header. An explicit continue instead has an uninterruptible suppression
 * jump to the normal interruptible latch. Preserve that distinction. */
#include "xxdecompiler_python_with_loop314.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_compose.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py314_with_loop_prepare(py_source *s, py_code *c, struct py_cleanup_region *r, uint32_t normal, uint32_t suppressed)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !r->with || r->asynchronous
        || normal >= c->norm.count || suppressed >= c->norm.count || !py_input_proof(s, c)) return false;
    const py_op *a = c->norm.ops + normal, *b = c->norm.ops + suppressed;
    if (a->id != OP(JUMP_BACKWARD) || a->raw.id != OP(JUMP_BACKWARD) || a->target >= r->first
        || (a->flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || (b->flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || !py_cleanup_shared_backedge(s, c, r->first, normal, suppressed)) return false;
    const py_op *head = c->norm.ops + a->target;
    if (head->id != OP(NOP) && head->id != OP(FOR_ITER))
    {
        bool tested = false;
        for (uint32_t pc = a->target; pc < r->first && pc - a->target < 32; pc++)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *test = c->norm.ops + pc;
            if (!(test->flags & PY_JUMP)) continue;
            if (test->id != OP(POP_JUMP_IF_FALSE) || !py_proof_test(c, pc)
                || test->target >= c->norm.count || !c->block_at || !c->loops
                || c->loops[(size_t)c->block_at[a->target] * c->block_count + c->block_at[test->target]]) return false;
            tested = true;
            break;
        }
        if (!tested) return false;
    }
    uint8_t mode;
    if (b->raw.id == OP(JUMP_BACKWARD) && b->target == a->target) mode = 1;
    else if (b->raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT) && b->target == normal) mode = 2;
    else return false;
    r->loop_mode314 = mode;
    return true;
}
bool py314_with_loop_finish(py_source *s, py_code *c, struct py_cleanup_region *r, py_stmt *st, const py_loop *loop, uint32_t end)
{
    if (!r->loop_mode314) return true;
    uint32_t pc = r->after;
    if (!loop || pc >= end || pc >= c->norm.count || c->norm.ops[pc].raw.id != OP(JUMP_BACKWARD)
        || c->norm.ops[pc].target != loop->header) return false;
    if (r->loop_mode314 == 2)
    {
        py_stmt *next = py_add_stmt(s, c, PS_CONTINUE, NULL, NULL);
        if (!next) return false;
        c->owners[pc] = next->identity;
    }
    else c->owners[pc] = st->identity;
    c->edges[pc] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    c->exc_skip[pc] = 1;
    ++r->after;
    return true;
}

/* 3.14 can keep a single top test instead of cloning it at the latch when
 * the body contains an exception region. The ordinary body recovery owns
 * all protected protocols; this proof owns only the two loop edges. */
int py314_top_while(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *parent, unsigned depth, uint32_t *after)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->norm.generator || depth >= 64
        || !test || test->first_op == PY_NO_INDEX || pc >= end || end > c->norm.count
        || c->norm.ops[pc].id != OP(POP_JUMP_IF_FALSE) || !py_proof_test(c, pc)) return 0;
    uint32_t first = test->first_op, exit = c->norm.ops[pc].target;
    if (first && c->norm.ops[first - 1].id == OP(PUSH_NULL)) --first;
    if (first > pc || exit <= pc + 1 || exit > end || !c->block_at || !c->dominators || !c->loops) return 0;
    uint32_t latch = exit - 1;
    bool manager_body = false;
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (!r->with || r->asynchronous || !r->loop_mode314 || r->normal_tail != latch
            || r->first <= pc || r->first >= latch) continue;
        bool straight = true;
        for (uint32_t i = pc + 1; i < r->first; i++)
        {
            if (!s->work) return -1;
            --s->work;
            if (c->norm.ops[i].flags & (PY_JUMP | PY_STOP)) straight = false;
        }
        if (straight) manager_body = true;
    }
    if (!manager_body) return 0;
    const py_op *back = c->norm.ops + latch;
    if (back->id != OP(JUMP_BACKWARD) || back->raw.id != OP(JUMP_BACKWARD) || back->target != first
        || (back->flags & (PY_JUMP | PY_COND)) != PY_JUMP) return 0;
    uint32_t head_block = c->block_at[first], tail_block = c->block_at[latch];
    if (!c->dominators[(size_t)tail_block * c->block_count + head_block]
        || !c->loops[(size_t)head_block * c->block_count + tail_block] || !py_input_proof(s, c)) return 0;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = c->norm.ops + i;
        if ((p->flags & PY_JUMP) && p->target > first && p->target <= pc && (i < first || i > pc)) return 0;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return -1;
        --s->work;
        if (c->exceptions[i].target >= first && c->exceptions[i].target <= pc) return 0;
    }
    py_loop child = {first, exit, exit, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, parent};
    py_code body = *c;
    body.first = body.last = NULL; body.return_value = NULL; body.seen_return = false;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!stack) return -1;
    /* Include the latch so a manager can consume it and select an explicit
     * continue. A plain body sees it as the implicit edge, not a statement. */
    if (!c->exc_skip) return 0;
    c->exc_skip[latch] = 1;
    c->owners[latch] = PY_NO_INDEX;
    if (!py_recover_range(s, &body, index, pc + 1, exit, stack, &top, &child, depth + 1) || top) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_WHILE, test, NULL);
    if (!st) return -1;
    st->body = body.first;
    c->owners[pc] = st->identity;
    if (c->owners[latch] == PY_NO_INDEX) c->owners[latch] = st->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, first, st->identity};
    *after = exit;
    return 1;
}
