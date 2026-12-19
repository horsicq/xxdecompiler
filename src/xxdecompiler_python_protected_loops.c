/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_protected_loops.h"
#include "xxdecompiler_python_k79.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool modern(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 11)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
        && c->exception_count && !c->norm.generator && !c->cleanups && !c->stars;
}
static bool back(const py_op *p, uint32_t header)
{
    return p->id == OP(JUMP_BACKWARD) && (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && p->target == header;
}
bool py_protected_loop_for(py_source *s, const py_code *c, uint32_t header)
{
    if (!modern(c) || header >= c->norm.count) return false;
    const py_op *ops = c->norm.ops;
    uint32_t end = ops[header].target;
    if (ops[header].id != OP(FOR_ITER) || (ops[header].flags & PY_ASYNC_FOR)
        || end <= header + 1 || end >= c->norm.count || end - header > 2048) return false;
    bool latch = false, k79 = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->first <= header || r->first >= end) continue;
        bool dead = false;
        if (r->depth != 1 && r->depth > 1 && r->handlers)
        {
            dead = true;
            for (size_t i = 0; i < c->exception_count; i++)
            {
                if (!s->work) return false;
                --s->work;
                if (c->exceptions[i].target == r->dispatch && !c->exceptions[i].lasti) { dead = false; break; }
            }
        }
        if ((r->depth != 1 && !dead) || r->protected_end > end || r->first >= r->protected_end
            || r->dispatch >= c->norm.count || r->after > c->norm.count || r->dispatch < r->protected_end
            || (r->dispatch == r->protected_end && !dead && !(ops[r->dispatch - 1].flags & PY_STOP))
            || (r->dispatch < end && r->after > end)) return false;
        if (dead)
        {
            for (const exception_handler *h = r->handlers; h; h = h->following)
            {
                if (!s->work) return false;
                --s->work;
                if (h->tail < c->norm.count && back(ops + h->tail, header)) latch = true;
            }
            continue;
        }
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!s->work) return false;
            --s->work;
            if (h->tail >= c->norm.count || h->tail + 1 != h->end || h->pop >= h->tail
                || h->effectful_tail) return false;
            bool back_to_header = back(ops + h->tail, header);
            bool forward = (ops[h->tail].flags & (PY_JUMP | PY_COND)) == PY_JUMP
                && ops[h->tail].target > h->tail && ops[h->tail].target >= r->after
                && ops[h->tail].target < end;
            if (!back_to_header && !forward) return false;
            latch |= back_to_header;
        }
    }
    if (!latch) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->first <= header || r->first >= end || r->dispatch >= end) continue;
        if (!(ops[r->dispatch - 1].flags & PY_STOP))
        {
            if (!py_k79_for_break(s, c, header, r->dispatch - 1)) return false; /* K79 */
            k79 = true;
        }
        for (uint32_t pc = 0; pc < c->norm.count; pc++)
        {
            if (!s->work) return false;
            --s->work;
            if (pc >= r->dispatch && pc < r->after) continue;
            if ((ops[pc].flags & PY_JUMP) && ops[pc].target >= r->dispatch && ops[pc].target < r->after) return false;
        }
    }
    /* The normal suite is a forward DAG ending in return/raise. Its only
     * cycling routes are the restored handler tails above. Full input,
     * stack, table and handler proofs ran before region recovery. */
    uint8_t *good = (uint8_t *)xdc_arena_alloc(&s->arena, end - header);
    if (!good) return false;
    memset(good, 0, end - header);
    for (uint32_t pc = end; pc-- > header + 1;)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = ops + pc;
        bool island = false;
        for (const py_try_region *r = c->tries; r; r = r->next)
        {
            if (!s->work) return false;
            --s->work;
            if (r->first > header && r->first < end && pc >= r->dispatch && pc < r->after) island = true;
        }
        if (island) { good[pc - header] = 1; continue; }
        bool exit = p->id == OP(RETURN_VALUE) || p->id == OP(RAISE_VARARGS);
        if (p->id == OP(FOR_ITER) || p->id == OP(YIELD_VALUE) || (p->flags & PY_SETUP)) return false;
        if (p->flags & PY_JUMP)
        {
            if (p->target >= end && py_k79_for_break(s, c, header, pc)) { good[pc - header] = 1; k79 = true; continue; } /* K79: break */
            if (p->target <= pc || p->target >= end || !good[p->target - header]) return false;
            exit = !(p->flags & PY_COND) || (pc + 1 < end && good[pc + 1 - header]);
        }
        else if (!exit) exit = pc + 1 < end && good[pc + 1 - header];
        good[pc - header] = (uint8_t)exit;
    }
    /* A handler may fall forward to the next statement of the loop body
     * (a sequential try statement) instead of continuing the loop. */
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (r->first <= header || r->first >= end) continue;
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!s->work) return false;
            --s->work;
            if (back(ops + h->tail, header)) continue;
            uint32_t target = ops[h->tail].target;
            if (target <= header || target >= end || !good[target - header]) return false;
            for (const py_try_region *other = c->tries; other; other = other->next)
            {
                if (!s->work) return false;
                --s->work;
                if (target >= other->dispatch && target < other->after) return false;
            }
        }
    }
    return good[1] != 0 && (!k79 || py_k79_admit(s, c));
}
bool py_bare_handler_return_tail(py_source *s, const py_code *c, const py_try_region *r, const exception_handler *h)
{
    const py_op *ops = c->norm.ops;
    if (!r || !h || !h->bare || !c->exception_count || c->norm.generator
        || h->tail == PY_NO_INDEX || h->tail == PY_NO_INDEX - 1 || h->end > c->norm.count
        || h->tail + 3 != h->end || h->pop == PY_NO_INDEX || h->pop == PY_NO_INDEX - 1
        || h->tail != h->pop + 1) return false;
    const py_op *tail = ops + h->tail;
    if (tail[0].id != OP(SWAP) || tail[0].arg != 2 || tail[1].id != OP(POP_TOP)
        || tail[2].id != OP(RETURN_VALUE) || !(tail[2].flags & PY_STOP)
        || (tail[0].flags & (PY_JUMP | PY_COND | PY_SETUP)) || (tail[1].flags & (PY_JUMP | PY_COND | PY_SETUP))) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if ((e->first < h->end && e->end > h->tail) || (e->target >= h->tail && e->target < h->end)) return false;
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *q = ops + pc;
        if ((q->flags & (PY_JUMP | PY_SETUP)) && q->target >= h->tail && q->target < h->end) return false;
    }
    return true;
}
bool py_protected_loop_return(py_source *s, const py_code *c, const py_loop *loop, uint32_t pc, uint32_t end)
{
    if (!modern(c) || !loop || loop->form != 1 || loop->parent || c->expression_base != 1
        || pc >= end || end > c->norm.count || end - pc < 3 || pc + 3 > loop->normal_exit
        || !py_protected_loop_for(s, c, loop->header)) return false;
    const py_op *ops = c->norm.ops;
    if (ops[pc].id != OP(SWAP) || ops[pc].arg != 2 || ops[pc + 1].id != OP(POP_TOP)
        || ops[pc + 2].id != OP(RETURN_VALUE)) return false;
    bool boundary = false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->first < pc + 3 && e->end > pc) return false;
        if (e->end == pc && e->first > loop->header && e->depth == 1 && !e->lasti
            && e->target >= pc + 3) boundary = true;
        if (e->target >= pc && e->target < pc + 3) return false;
    }
    for (uint32_t at = 0; at < c->norm.count; at++)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[at].flags & PY_JUMP) && ops[at].target >= pc && ops[at].target < pc + 3) return false;
    }
    return boundary;
}
bool py_protected_loop_handler(py_source *s, const py_code *c, const py_loop *loop, uint32_t pc)
{
    if (!loop || loop->form != 1 || loop->parent || pc >= c->norm.count
        || !back(c->norm.ops + pc, loop->header)
        || !py_protected_loop_for(s, c, loop->header)) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->active && r->first > loop->header && r->protected_end <= loop->normal_exit)
            for (const exception_handler *h = r->handlers; h; h = h->following)
            {
                if (!s->work) return false;
                --s->work;
                if (h->tail == pc && pc + 1 == h->end) return true;
            }
    }
    return false;
}

bool py_protected_loop_continuation(py_source *s, const py_code *c, const py_try_region *r,
    const py_loop *loop, uint32_t bound, uint32_t end)
{
    if (!modern(c) || !loop || loop->parent || loop->form != 3 || c->expression_base
        || !end || end > c->norm.count || loop->latch + 1 != end || r->dispatch != end
        || r->first <= loop->header || bound <= r->first || bound > loop->latch || r->depth
        || !r->handlers) return false;
    const py_op *ops = c->norm.ops;
    uint32_t target = ops[end - 1].target;
    if (ops[end - 1].id != OP(JUMP_BACKWARD)
        || (ops[end - 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || (target != loop->header && (target != loop->header + 1 || ops[loop->header].id != OP(NOP)))) return false;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!s->work) return false;
        --s->work;
        if (h->end <= h->first || h->effectful_tail
            || (ops[h->end - 1].id != OP(RETURN_VALUE) && ops[h->end - 1].id != OP(RAISE_VARARGS))) return false;
    }
    /* The normal suffix is outside every protected entry. It stays after
     * the try in the loop; handlers cannot fall through into that suffix. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if ((e->first < end && e->end > bound) || (e->target >= bound && e->target < end)) return false;
    }
    for (uint32_t pc = bound; pc < end - 1; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[pc].flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)) return false;
    }
    return true;
}

bool py_protected_loop_island(py_source *s, const py_code *c, uint32_t header, uint32_t pc)
{
    if (!py_protected_loop_for(s, c, header)) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->first > header && r->first < c->norm.ops[header].target
            && pc >= r->dispatch && pc < r->after) return true;
    }
    return false;
}
