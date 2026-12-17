/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_protected.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool jump(const py_op *op)
{
    return (op->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
static bool same_op(const py_op *a, const py_op *b)
{
    return a->id == b->id && a->arg == b->arg && a->flags == b->flags && !(a->flags & PY_JUMP);
}
/* 3.10 copies a short terminal return expression into a handler that falls
 * through to the continuation after an enclosing branch. Match the copy to
 * the jump target outside the try; it proves the skipped else suite. */
static uint32_t cloned_return_target(py_source *s, const py_code *c, const py_try_region *r,
    const exception_handler *h, uint32_t first, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || h->tail == PY_NO_INDEX || h->tail == PY_NO_INDEX - 1
        || h->end <= h->tail || h->end > c->norm.count || h->end - h->tail > 8 || h->end - h->tail < 2
        || h->pop == PY_NO_INDEX || h->pop == PY_NO_INDEX - 1 || h->tail != h->pop + 1) return 0;
    uint32_t length = h->end - h->tail;
    if (ops[h->end - 1].id != OP(RETURN_VALUE)) return 0;
    int depth = 0;
    for (uint32_t j = 0; j < length; j++)
    {
        if (!s->work) return 0;
        --s->work;
        const py_op *p = ops + h->tail + j;
        if (p->id == OP(RETURN_VALUE))
        {
            if (j + 1 != length || depth != 1) return 0;
            --depth;
            continue;
        }
        if (p->flags & (PY_JUMP | PY_SETUP | PY_COND | PY_STOP | PY_GEN_SKIP | PY_GEN_EXPR)) return 0;
        switch (p->id)
        {
        case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK): case OP(LOAD_CONST): case OP(LOAD_NAME):
        case OP(LOAD_GLOBAL): case OP(LOAD_DEREF):
            if (j + 1 == length || ++depth > 2) return 0;
            break;
        default:
            return 0;
        }
    }
    if (depth) return 0;
    uint32_t target = 0;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return 0;
        --s->work;
        const py_op *q = ops + j;
        if (!(q->flags & PY_JUMP) || q->target <= first || q->target + length > c->norm.count) continue;
        uint32_t t = q->target;
        if (t >= h->first && t < h->end) continue;
        if (t >= r->first && t < r->dispatch) continue;
        bool same = true;
        for (uint32_t k = 0; k < length; k++)
        {
            if (!s->work) return 0;
            --s->work;
            if (!same_op(ops + t + k, ops + h->tail + k)) { same = false; break; }
        }
        if (!same) continue;
        if (target && target != t) return 0;
        target = t;
    }
    (void)end;
    return target;
}

uint32_t py_protected_legacy_else(py_source *s, const py_code *c,
    const py_try_region *r, uint32_t first, uint32_t end)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || first < r->after
        || first >= end || end > c->norm.count) return 0;
    uint32_t join = 0;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!s->work) return 0;
        --s->work;
        if (h->end <= h->first || h->end > c->norm.count) return 0;
        const py_op *tail = c->norm.ops + h->end - 1;
        if (jump(tail))
        {
            /* POP_EXCEPT and alias deletion have already been validated.
             * Only a final jump may bypass the success-only else suite. */
            if (h->tail + 1 != h->end || tail->target <= first || tail->target > end
                || (join && join != tail->target)) return 0;
            join = tail->target;
        }
        else if (tail->id == OP(RETURN_VALUE))
        {
            uint32_t cloned = cloned_return_target(s, c, r, h, first, end);
            if (cloned)
            {
                if (join && join != cloned) return 0;
                join = cloned;
            }
        }
        else if (tail->id != OP(RAISE_VARARGS)) return 0;
    }
    return join;
}

bool py_protected_manager_gap(py_source *s, py_code *c,
    const struct py_cleanup_region *r, uint32_t pc)
{
    if (r->with && !r->asynchronous && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) && pc < c->norm.count
        && c->norm.ops[pc].id == OP(FOR_ITER) && (c->norm.ops[pc].flags & PY_ASYNC_FOR))
    {
        /* An async-for header inside a with body keeps its own loop
         * handler; the compiler starts the context-manager lasti range at
         * the following loop body instead of covering GET_ANEXT itself. */
        bool before = false, after = false;
        for (size_t i = 0; i < c->exception_count; ++i)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (e->target == r->dispatch && e->lasti && e->end == pc && e->first < pc) before = true;
            if (e->target == r->dispatch && e->lasti && e->first > pc && e->first < r->body_end) after = true;
        }
        if (before && after) return true;
    }
    if (!r->with || c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || !pc
        || pc + 1 >= c->norm.count || !c->block_at || !c->loops || !c->dominators
        || c->block_count > XDC_GRAPH_MAX_BLOCKS) return false;
    const py_op *ops = c->norm.ops;
    uint32_t branch = jump(ops + pc) ? pc - 1 : pc;
    uint32_t latch = branch + 1, body = branch + 2;
    if (body >= r->body_end || !(ops[branch].flags & PY_POP) || ops[branch].target != body
        || !jump(ops + latch) || ops[latch].target < r->body_first
        || ops[latch].target >= branch || ops[ops[latch].target].id != OP(FOR_ITER)) return false;
    uint32_t head = c->block_at[ops[latch].target], tail = c->block_at[latch];
    if (head >= c->block_count || tail >= c->block_count
        || !c->dominators[(size_t)tail * c->block_count + head]
        || !c->loops[(size_t)head * c->block_count + tail]) return false;
    for (size_t i = 1; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *a = c->exceptions + i - 1, *b = c->exceptions + i;
        if (a->target == r->dispatch && b->target == r->dispatch && a->lasti && b->lasti
            && a->depth == b->depth && (a->end == branch || a->end == latch) && b->first == body)
        {
            c->norm.ops[latch].cleanup_gap = true;
            return true;
        }
    }
    return false;
}

bool py_protected_cleanup_body(py_source *s, const py_code *c,
    uint32_t first, uint32_t end, uint32_t dispatch)
{
    /* A class suite also needs publication and private-name context proof.
     * Leave that scope to its existing cleanup/creation-site protocols. */
    if (c->class_body || first >= end || end > c->norm.count) return false;
    for (uint32_t pc = first; pc < end; pc++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *op = c->norm.ops + pc;
        /* Suspensions carry a separate saved exception/return protocol. A
         * common ordinary continuation alone does not establish that state. */
        if (op->flags & (PY_GEN_EXPR | PY_GEN_SKIP)) return false;
        if ((op->flags & PY_JUMP) && (op->target < first || op->target > end)) return false;
        if ((op->flags & PY_STOP) && op->id != OP(RAISE_VARARGS)) return false;
        bool covered = false;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (e->target == dispatch && !e->lasti && e->first <= pc && pc < e->end) covered = true;
        }
        if (!covered && op->id != OP(NOP)
            && !(op->id == OP(POP_BLOCK) && pc + 1 == end)) return false;
    }
    return true;
}
