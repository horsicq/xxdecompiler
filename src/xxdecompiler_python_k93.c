/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k93.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_k69.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool spend(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}
/* `pc` follows a return/raise/re-raise or an unconditional jump and no jump,
 * setup or exception entry names it: the compiler kept it, nothing reaches it. */
static bool inaccessible(py_source *s, const py_code *c, uint32_t pc)
{
    if (!pc || pc >= c->norm.count) return false;
    const py_op *before = c->norm.ops + pc - 1;
    if (!(before->flags & PY_STOP) && (before->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        if (c->exceptions[i].target == pc) return false;
    }
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!spend(s)) return false;
        if ((c->norm.ops[j].flags & (PY_JUMP | PY_SETUP)) && c->norm.ops[j].target == pc) return false;
    }
    return true;
}
/* The last instruction of [.., latch] whose protection matters: an
 * inaccessible latch (PY_LEGACY_DEAD) never runs, and the block stack
 * simulation gives it no exception entry. */
static uint32_t live_end(py_source *s, const py_code *c, uint32_t latch)
{
    return latch && ((c->norm.ops[latch].flags & PY_LEGACY_DEAD) || inaccessible(s, c, latch)) ? latch - 1 : latch;
}
/* The latch, or an inaccessible one (PY_LEGACY_DEAD: every path of the body
 * leaves through a continue, break, return or raise, so the jump the test
 * names is not reached by the body itself). */
static bool latch_any(const py_code *c, const struct py_loop *loop)
{
    if (!loop || (loop->form != 1 && loop->form != 2) || loop->latch == PY_NO_INDEX || loop->latch >= c->norm.count) return false;
    const py_op *l = c->norm.ops + loop->latch;
    return (l->flags & (PY_JUMP | PY_COND)) == PY_JUMP && !(l->flags & (PY_GEN_SKIP | PY_SETUP))
        && l->raw.id == OP(JUMP_ABSOLUTE) && l->target == loop->header;
}
/* K87's balance (as in K89): every exception entry meeting [first, last]
 * covers it or lies inside it with its handler; no hidden generator
 * machinery (a yield expression is an ordinary instruction); two-byte
 * spellings before 3.8. */
static bool balanced(py_source *s, const py_code *c, uint32_t first, uint32_t last)
{
    if (last < first || last - first > 4096 || c->exception_count > 256 || last >= c->norm.count) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        const py_exception *e = c->exceptions + i;
        if (e->first > last || e->end <= first) continue;
        if (e->first <= first && e->end > last) continue;
        if (e->first <= first || e->end > last || e->target <= first || e->target >= last) return false;
    }
    for (uint32_t pc = first; pc <= last; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if (p->flags & PY_GEN_SKIP) return false;
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 7) && p->raw.size != 2) return false;
    }
    return true;
}
/* The exception entries covering `a` and `b` name the same handlers (as
 * multisets): one block stack, also when a return/raise path inside the
 * range pops and leaves (3.8 return inside with splits the entry). */
static bool same_protection(py_source *s, const py_code *c, uint32_t a, uint32_t b)
{
    if (c->exception_count > 256) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        bool in_a = e->first <= a && a < e->end, in_b = e->first <= b && b < e->end;
        if (!in_a && !in_b) continue;
        size_t count_a = 0, count_b = 0;
        for (size_t j = 0; j < c->exception_count; j++)
        {
            if (!spend(s)) return false;
            const py_exception *f = c->exceptions + j;
            if (f->target != e->target) continue;
            count_a += f->first <= a && a < f->end;
            count_b += f->first <= b && b < f->end;
        }
        if (count_a != count_b) return false;
    }
    return true;
}
/* No hidden generator machinery in [first, last] (a yield expression is an
 * ordinary instruction of the suite); two-byte spellings before 3.8. */
static bool plain_range(py_source *s, const py_code *c, uint32_t first, uint32_t last)
{
    if (last < first || last - first > 4096 || last >= c->norm.count) return false;
    for (uint32_t pc = first; pc <= last; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if (p->flags & PY_GEN_SKIP) return false;
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 7) && p->raw.size != 2) return false;
    }
    return true;
}
/* The peephole pass (3.6-3.9) retargets every POP_JUMP_IF_FALSE/TRUE that
 * names a plain JUMP_FORWARD/JUMP_ABSOLUTE to that jump's target (unless the
 * line table stops the pass): a test that still names one is not the spelling
 * this proof describes. */
bool py_k93_threaded_tests(py_source *s, const py_code *c)
{
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->raw.id != OP(POP_JUMP_IF_FALSE) && p->raw.id != OP(POP_JUMP_IF_TRUE)) || p->target >= c->norm.count) continue;
        const py_op *t = c->norm.ops + p->target;
        if ((t->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && (t->raw.id == OP(JUMP_FORWARD) || t->raw.id == OP(JUMP_ABSOLUTE)))
            return false;
    }
    return true;
}
uint32_t py_k93_latch_target(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end)
{
    if (!s || !c || !legacy(c) || !c->exception_count || c->genexpr || !latch_any(c, loop)
        || pc >= c->norm.count || loop->latch <= pc + 1 || loop->latch > end) return PY_NO_INDEX;
    const py_op *p = c->norm.ops + pc;
    if ((p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) || p->raw.id != p->id
        || p->target != loop->header || p->target > pc || !spend(s)) return PY_NO_INDEX;
    uint32_t last = live_end(s, c, loop->latch);
    if (!plain_range(s, c, pc, last) || (last == loop->latch && !same_protection(s, c, pc, last))
        || !same_protection(s, c, pc, loop->header) || !py_k93_threaded_tests(s, c)) return PY_NO_INDEX;
    return loop->latch;
}
/* A try/except setup: 3.6/3.7 SETUP_EXCEPT, 3.8/3.9 SETUP_FINALLY into a
 * handler dispatch (DUP_TOP of a typed handler, POP_TOP of a bare one). */
static bool except_setup(const py_code *c, uint32_t pc)
{
    const py_op *p = c->norm.ops + pc;
    if (!(p->flags & PY_SETUP) || p->target <= pc + 1 || p->target >= c->norm.count) return false;
    if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 7)) return p->raw.id == OP(SETUP_EXCEPT);
    return p->raw.id == OP(SETUP_FINALLY)
        && (c->norm.ops[p->target].id == OP(COPY) || c->norm.ops[p->target].id == OP(POP_TOP));
}
/* Every path from `first` stays in [first, end) until it reaches `join`, the
 * loop header (a continue), the loop exit (a break), a return/raise or a
 * re-raise. Edges inside the range may go backward (a nested loop). A 3.6-3.8
 * END_FINALLY also falls through. Only try/except setups (both edges). */
static bool arm_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const struct py_loop *loop)
{
    if (first >= end || end > c->norm.count || join > end || end - first > 4096) return false;
    size_t count = end - first, head = 0, tail = 0;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    uint32_t *queue = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*queue));
    if (!seen || !queue) return false;
    memset(seen, 0, count);
    queue[tail++] = first;
    seen[0] = 1;
    while (head < tail)
    {
        if (!spend(s)) return false;
        uint32_t at = queue[head++];
        const py_op *p = c->norm.ops + at;
        if (p->flags & PY_GEN_SKIP) return false;
        uint32_t next[2] = {at + 1, PY_NO_INDEX};
        bool backward_ok = false;
        if (p->flags & PY_STOP)
        {
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS) && p->id != OP(RERAISE)) return false;
            if (!(p->id == OP(RERAISE) && p->raw.id == OP(END_FINALLY))) continue;
        }
        else if (p->flags & PY_SETUP)
        {
            if (!except_setup(c, at)) return false;
            next[1] = p->target;
        }
        else if (p->flags & PY_JUMP)
        {
            if (p->raw.id == OP(CONTINUE_LOOP) || p->raw.id == OP(BREAK_LOOP)) return false;
            next[0] = p->target;
            if (p->flags & PY_COND) next[1] = at + 1;
            backward_ok = true;
        }
        else if (p->raw.id == OP(BREAK_LOOP) || p->raw.id == OP(SETUP_LOOP)) return false;
        for (size_t edge = 0; edge < 2; edge++)
        {
            uint32_t to = next[edge];
            if (to == PY_NO_INDEX) continue;
            if (to == join) continue;
            if (edge == 0 && backward_ok && to == loop->header) continue;
            if (edge == 0 && backward_ok && !(p->flags & PY_COND) && to == loop->exit && loop->exit > join) continue;
            if (to < first || to >= end || (to <= at && !(edge == 0 && backward_ok))) return false;
            if (!seen[to - first])
            {
                if (tail == count) return false;
                seen[to - first] = 1;
                queue[tail++] = to;
            }
        }
    }
    return true;
}
bool py_k93_latch_join(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t test, uint32_t body,
    uint32_t end, uint32_t join)
{
    if (!s || !c || body <= test || body >= join || join > end) return false;
    if (py_k93_latch_target(s, c, loop, test, end) != join) return false;
    return arm_join(s, c, body, join, join, loop);
}
bool py_k93_infinite_scope(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 8) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9) && c->exception_count
        && !c->genexpr;
}
/* No test or jump outside a handler of [first, last] enters it: the
 * handler of an exception entry inside the range spans [target, h) with h
 * the first target behind the handler start of a jump in front of the
 * handler (the exits of the try body; else `last`); only the unwinder
 * enters it. */
static bool handlers_closed(py_source *s, const py_code *c, uint32_t first, uint32_t last)
{
    if (c->exception_count > 256) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target <= first || e->target > last || e->first < first) continue;
        uint32_t h = last;
        for (uint32_t j = e->first; j < e->target; j++)
        {
            if (!spend(s)) return false;
            const py_op *p = c->norm.ops + j;
            if ((p->flags & PY_JUMP) && !(p->flags & PY_SETUP) && p->target > e->target && p->target < h) h = p->target;
        }
        for (uint32_t j = first; j <= last; j++)
        {
            if (!spend(s)) return false;
            const py_op *p = c->norm.ops + j;
            if (!(p->flags & (PY_JUMP | PY_SETUP)) || (j >= e->target && j < h)) continue;
            if (p->target > e->target && p->target < h) return false;
        }
    }
    return true;
}
bool py_k93_infinite_body(py_source *s, const py_code *c, const struct py_loop *outer, uint32_t header, uint32_t latch)
{
    /* The compiler emits the enclosing body's latch behind the inner loop:
     * the inner loop never ends at the enclosing loop's exit. */
    if (outer && latch + 1 >= outer->exit && outer->header < header) return false;
    return s && c && py_k93_infinite_scope(c) && header < latch && balanced(s, c, header, live_end(s, c, latch))
        && py_k93_threaded_tests(s, c) && handlers_closed(s, c, header, latch);
}
bool py_k93_dead_latch(py_source *s, const py_code *c, uint32_t header, uint32_t pc)
{
    if (!s || !c || !py_k93_infinite_scope(c) || pc <= header || pc >= c->norm.count) return false;
    const py_op *p = c->norm.ops + pc;
    return (p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) == PY_JUMP && p->raw.id == OP(JUMP_ABSOLUTE)
        && p->target == header && inaccessible(s, c, pc);
}
bool py_k93_loop_tail(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t dispatch, uint32_t after)
{
    if (!s || !c || !legacy(c) || !c->norm.generator || c->genexpr || !loop || (loop->form != 1 && loop->form != 2)
        || !dispatch || loop->header >= dispatch || dispatch >= after || after >= c->norm.count || after != loop->latch
        || (loop->form == 1 && (c->norm.ops[loop->header].id != OP(FOR_ITER) || c->norm.ops[loop->header].target != after + 1)))
        return false;
    const py_op *normal = c->norm.ops + dispatch - 1, *latch = c->norm.ops + after;
    return normal->raw.id == OP(JUMP_ABSOLUTE) && (normal->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
        && normal->target == loop->header
        && latch->raw.id == OP(JUMP_ABSOLUTE) && (latch->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
        && latch->target == loop->header && !(latch->flags & PY_GEN_SKIP)
        && latch[-1].id == OP(RERAISE) && latch[-1].raw.id == (c->view.mode <= XXBYTE_PYTHON_MODE(3, 8) ? OP(END_FINALLY) : OP(RERAISE))
        && !latch[-1].arg && (latch[-1].restore_target == dispatch || py_k69_bare_restore(c, dispatch, after))
        && inaccessible(s, c, after);
}
bool py_k93_suspension_except(py_source *s, const py_code *c)
{
    if (!s || !c || c->view.mode != XXBYTE_PYTHON_MODE(3, 9) || !c->norm.generator || !c->exception_count) return false;
    bool except = false, suspends = false;
    for (size_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        uint32_t id = p->raw.id;
        if (id == OP(SETUP_WITH) || id == OP(SETUP_ASYNC_WITH) || id == OP(WITH_EXCEPT_START)) return false;
        if (id == OP(SETUP_FINALLY))
        {
            if (!(p->flags & PY_SETUP) || p->target >= c->norm.count) return false;
            uint32_t first = c->norm.ops[p->target].raw.id;
            if (first != OP(DUP_TOP) && first != OP(POP_TOP)) return false;
            except = true;
        }
        suspends |= id == OP(YIELD_VALUE) || id == OP(YIELD_FROM);
    }
    return except && suspends;
}
