/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k89.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_k87.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY38 XXBYTE_PYTHON_MODE(3, 8)

static bool spend(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
/* A 3.8 try/except setup: SETUP_FINALLY into a handler dispatch. */
static bool except_setup(const py_code *c, uint32_t pc)
{
    const py_norm *n = &c->norm;
    if (pc >= n->count) return false;
    const py_op *p = n->ops + pc;
    return p->raw.id == OP(SETUP_FINALLY) && (p->flags & PY_SETUP) && p->target > pc + 1 && p->target < n->count
        && (n->ops[p->target].id == OP(COPY) || n->ops[p->target].id == OP(POP_TOP));
}
bool py_k89_suite_try(const py_code *c, uint32_t pc, unsigned *open)
{
    if (c->view.mode != PY38 || pc >= c->norm.count) return false;
    if (except_setup(c, pc) && *open < 16u)
    {
        ++*open;
        return true;
    }
    if (c->norm.ops[pc].raw.id == OP(END_FINALLY) && *open)
    {
        --*open;
        return true;
    }
    return false;
}
bool py_k89_async_for(const py_code *c, uint32_t pc)
{
    const py_norm *n = &c->norm;
    /* gen.c (K83) proved the protocol: the setup is hidden machinery and
     * GET_ANEXT became the loop's FOR_ITER whose exit is the END_ASYNC_FOR. */
    return c->view.mode == PY38 && pc + 1 < n->count && n->ops[pc].raw.id == OP(SETUP_FINALLY)
        && n->ops[pc].flags == PY_GEN_SKIP && n->ops[pc + 1].raw.id == OP(GET_ANEXT) && (n->ops[pc + 1].flags & PY_ASYNC_FOR)
        && n->ops[pc + 1].target == n->ops[pc].target && n->ops[pc].target > pc + 2 && n->ops[pc].target < n->count
        && py_k89_async_latch(n, pc + 1)
        && n->ops[n->ops[pc].target].raw.id == OP(END_ASYNC_FOR);
}
bool py_k89_async_latch(const py_norm *n, uint32_t get)
{
    if (get < 1 || get >= n->count || !(n->ops[get].flags & PY_ASYNC_FOR) || n->ops[get].raw.id != OP(GET_ANEXT)) return false;
    uint32_t exit = n->ops[get].target;
    if (exit <= get + 1 || exit >= n->count || n->ops[exit].raw.id != OP(END_ASYNC_FOR)) return false;
    /* The loop's latch in front of END_ASYNC_FOR: the compiler always emits
     * it, even behind a body that cannot complete. gen.c moved jumps to the
     * hidden setup onto GET_ANEXT. */
    const py_op *latch = n->ops + exit - 1;
    return (latch->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) == PY_JUMP && latch->raw.id == OP(JUMP_ABSOLUTE)
        && (latch->target == get || latch->target == get - 1);
}
bool py_k89_call_shape(const py_code *c, uint32_t pc)
{
    const py_norm *n = &c->norm;
    return c->view.mode == PY38 && pc >= 2 && pc + 1 < n->count && n->ops[pc].raw.id == OP(CALL_FINALLY)
        && n->ops[pc - 1].raw.id == OP(POP_BLOCK) && (n->ops[pc].flags & PY_JUMP) && !(n->ops[pc].flags & PY_SETUP)
        && n->ops[pc].target > pc + 1 && n->ops[pc].target < n->count;
}
static bool terminal_call(const py_code *c, uint32_t h, uint32_t *call)
{
    const py_norm *n = &c->norm;
    if (c->view.mode != PY38 || h < 4 || h >= n->count || n->ops[h - 1].raw.id != OP(RETURN_VALUE)) return false;
    uint32_t j = h - 2;
    while (j > 0 && n->ops[j].raw.id == OP(POP_BLOCK)) --j;
    if (!py_k89_call_shape(c, j) || n->ops[j].target != h) return false;
    for (uint32_t k = j + 1; k + 1 < h; ++k)
        if (n->ops[k].raw.id != OP(POP_BLOCK)) return false;
    *call = j;
    return true;
}
bool py_k89_terminal_body(const py_code *c, uint32_t h)
{
    uint32_t call;
    return terminal_call(c, h, &call);
}
/* The END_FINALLY that closes the handlers of the try/except whose dispatch
 * is `t` (nested try/except statements and planned cleanup regions skipped). */
static uint32_t except_end(py_source *s, const py_code *c, uint32_t t, uint32_t limit)
{
    const py_norm *n = &c->norm;
    unsigned open = 0;
    for (uint32_t k = t; k < limit && k < n->count;)
    {
        if (!spend(s)) return PY_NO_INDEX;
        const py_legacy_cleanup *q = py_legacy_cleanup_setup(n, k);
        if (q) { k = q->end + 1; continue; }
        if (except_setup(c, k)) { if (++open > 16u) return PY_NO_INDEX; ++k; continue; }
        if (n->ops[k].raw.id == OP(END_FINALLY))
        {
            if (!open) return k;
            --open;
        }
        ++k;
    }
    return PY_NO_INDEX;
}
/* Every block opened in (first, pop) is closed before `pop`. */
static bool closed(py_source *s, const py_code *c, uint32_t first, uint32_t pop)
{
    const py_norm *n = &c->norm;
    for (uint32_t k = first + 1; k < pop; ++k)
    {
        if (!spend(s)) return false;
        const py_op *p = n->ops + k;
        if (p->raw.id == OP(FOR_ITER) && p->target > pop) return false;
        if (p->raw.id == OP(SETUP_ASYNC_WITH) || p->raw.id == OP(GET_AITER)) return false;
        if (!(p->flags & PY_SETUP)) continue;
        const py_legacy_cleanup *q = py_legacy_cleanup_setup(n, k);
        if (q)
        {
            if (q->first != k || q->end >= pop) return false;
            continue;
        }
        if (!except_setup(c, k)) return false;
        uint32_t end = except_end(s, c, p->target, pop);
        if (end == PY_NO_INDEX || end >= pop) return false;
    }
    return true;
}
bool py_k89_calls(py_source *s, py_code *c, py_legacy_cleanup_facts *facts, uint8_t hidden)
{
    py_norm *n = &c->norm;
    if (c->view.mode != PY38 || !facts) return true;
    for (uint32_t j = 0; j < n->count; ++j)
    {
        if (!spend(s)) return false;
        if (n->ops[j].raw.id != OP(CALL_FINALLY) || !py_k89_call_shape(c, j) || !facts->roles) continue;
        uint32_t h = n->ops[j].target;
        const py_legacy_cleanup *r = NULL;
        for (const py_legacy_cleanup *q = facts->regions; q; q = q->next)
            if (!q->with && q->dispatch == h) r = q;
        if (!r || r->first >= j - 1 || j + 1 >= h) continue;
        uint32_t ret = j + 1;
        while (ret < n->count && n->ops[ret].raw.id == OP(POP_BLOCK)) ++ret;
        if (ret >= n->count || n->ops[ret].raw.id != OP(RETURN_VALUE)) continue;
        bool entered = false;
        for (uint32_t k = 0; k < n->count && !entered; ++k)
        {
            if (!spend(s)) return false;
            const py_op *q = n->ops + k;
            if ((q->flags & (PY_JUMP | PY_SETUP)) && k != j && (q->target == j || q->target == j + 1)) entered = true;
        }
        if (entered || !closed(s, c, r->first, j - 1)) continue;
        facts->roles[j] = hidden;
        n->ops[j].flags &= ~(PY_JUMP | PY_COND); /* CALL_FINALLY: a call, normalized as a conditional jump */
    }
    return true;
}
bool py_k89_copies(py_source *s, py_code *c, const py_legacy_cleanup *p, struct py_cleanup_region *r)
{
    py_norm *n = &c->norm;
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    if (c->view.mode != PY38 || p->with || !facts || !facts->roles) return true;
    for (uint32_t j = p->first + 2; j + 1 < p->dispatch; ++j)
    {
        if (!spend(s)) return false;
        /* I16: only calls py_k89_calls proved (role 1, legacy_cleanup.c HIDDEN);
         * a call K92's finally chain claimed (its roles 4-6) keeps K92's route. */
        if (n->ops[j].raw.id != OP(CALL_FINALLY) || facts->roles[j] != 1u || n->ops[j].target != p->dispatch) continue;
        cleanup_copy *m = (cleanup_copy *)xdc_arena_alloc(&s->arena, sizeof(*m));
        if (!m) return false;
        *m = (cleanup_copy){j - 1, j + 1, r->cleanup_first, EXIT_RETURN, r->copies};
        r->copies = m;
        c->exc_skip[j - 1] = c->exc_skip[j] = 1;
        c->owners[j - 1] = c->owners[j] = PY_NO_INDEX;
    }
    return true;
}
static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}
static bool plain_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && !(p->flags & (PY_GEN_SKIP | PY_SETUP | PY_LEGACY_DEAD))
        && (p->raw.id == OP(JUMP_ABSOLUTE) || p->raw.id == OP(JUMP_FORWARD));
}
/* The latch L of a for/while body: `JUMP_ABSOLUTE header`. */
static bool latch_ok(const py_code *c, const struct py_loop *loop)
{
    if (!loop || (loop->form != 1 && loop->form != 2) || loop->latch == PY_NO_INDEX || loop->latch >= c->norm.count) return false;
    const py_op *l = c->norm.ops + loop->latch;
    return plain_jump(l) && l->raw.id == OP(JUMP_ABSOLUTE) && l->target == loop->header;
}
/* K87's balance: every exception entry meeting [first, last] covers it or
 * lies inside it with its handler; no generator machinery; two-byte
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
        if (p->flags & (PY_GEN_SKIP | PY_GEN_EXPR)) return false;
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 7) && p->raw.size != 2) return false;
    }
    return true;
}
bool py_k89_else_latch(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t body, uint32_t tail,
    uint32_t target, uint32_t end)
{
    if (!s || !c || !legacy(c) || c->genexpr || c->norm.generator || !latch_ok(c, loop)
        || body >= tail || tail + 1 != target || loop->latch <= target || loop->latch > end) return false;
    const py_op *skip = c->norm.ops + tail;
    if (!plain_jump(skip) || skip->target != loop->header) return false;
    bool seen = false;
    for (uint32_t pc = body; pc < tail && !seen; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        seen = (plain_jump(p) || ((p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)) && p->raw.id == p->id))
            && p->target == loop->latch;
    }
    return seen && balanced(s, c, body, loop->latch);
}
bool py_k89_latch_join(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t tail, uint32_t end)
{
    if (!s || !c || !legacy(c) || c->genexpr || c->norm.generator || !latch_ok(c, loop)
        || tail >= end || end >= loop->latch || tail >= c->norm.count) return false;
    const py_op *p = c->norm.ops + tail, *exit = c->norm.ops + end;
    if (!spend(s) || !plain_jump(p) || p->target != loop->latch || !plain_jump(exit) || exit->target != loop->header) return false;
    return balanced(s, c, tail, loop->latch);
}
bool py_k89_loop_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const struct py_loop *loop)
{
    if (!s || !c || !legacy(c) || c->genexpr || c->norm.generator || !c->exception_count || !latch_ok(c, loop)
        || join != loop->latch || first >= end || end > c->norm.count || join > end || end - first > 4096) return false;
    size_t count = end - first, head = 0, tail = 0;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    uint32_t *queue = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*queue));
    if (!seen || !queue) return false;
    memset(seen, 0, count);
    queue[tail++] = first;
    seen[0] = 1;
    bool reached = false;
    while (head < tail)
    {
        if (!spend(s)) return false;
        uint32_t at = queue[head++];
        const py_op *p = c->norm.ops + at;
        if (p->flags & (PY_GEN_SKIP | PY_GEN_EXPR)) return false;
        if (p->flags & PY_STOP)
        {
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS)
                && !(p->id == OP(RERAISE) && p->raw.id == OP(END_FINALLY))) return false;
            continue;
        }
        uint32_t next[2] = {at + 1, PY_NO_INDEX};
        if (p->flags & PY_SETUP)
        {
            bool except = c->view.mode <= XXBYTE_PYTHON_MODE(3, 7) ? p->raw.id == OP(SETUP_EXCEPT) : except_setup(c, at);
            if (!except) return false;
            next[1] = p->target;
        }
        else if (p->flags & PY_JUMP)
        {
            if (p->raw.id == OP(CONTINUE_LOOP) || p->raw.id == OP(BREAK_LOOP)) return false;
            next[0] = p->target;
            if (p->flags & PY_COND) next[1] = at + 1;
        }
        else if (p->raw.id == OP(BREAK_LOOP)) return false;
        for (size_t edge = 0; edge < 2; edge++)
        {
            uint32_t to = next[edge];
            if (to == PY_NO_INDEX) continue;
            if (to == join) { reached = true; continue; }
            if (to == loop->header && (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && to < at) continue;
            if (to <= at || to < first || to >= end) return false;
            if (!seen[to - first])
            {
                if (tail == count) return false;
                seen[to - first] = 1;
                queue[tail++] = to;
            }
        }
    }
    return reached;
}
bool py_k89_dead_resume(const py_code *c, uint32_t pc)
{
    const py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    if (!f || !f->k87_marks || !f->k87_source || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8)
        || !pc || pc >= c->norm.count || c->norm.generator || (c->owners && c->owners[pc])) return false;
    /* The 3.6-3.8 peephole pass removes everything behind RETURN_VALUE up to
     * the next block start; only a raise keeps the statements behind it.
     * A finally copy that consumes a terminal protected suite (its END_FINALLY
     * is already claimed as cleanup machinery) also stops the pass, leaving
     * the following source statement in place. */
    const py_op *before = c->norm.ops + pc - 1;
    if (!py_k87_dead_source(c, pc) || !f->k87_marks[pc]) return false;
    if (before->raw.id == OP(END_FINALLY) && c->exc_skip && c->exc_skip[pc - 1]) return true;
    return !py_k87_dead_source(c, pc - 1) && before->raw.id == OP(RAISE_VARARGS);
}
uint32_t py_k89_threaded_latch(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end)
{
    if (!s || !c || !legacy(c) || !c->exception_count || c->genexpr || c->norm.generator || !latch_ok(c, loop)
        || pc >= end || end >= loop->latch) return PY_NO_INDEX;
    const py_op *p = c->norm.ops + pc, *exit = c->norm.ops + end;
    if ((p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) || p->raw.id != p->id || p->target != loop->latch
        || !plain_jump(exit) || exit->target != loop->header || !spend(s) || !balanced(s, c, pc, loop->latch)) return PY_NO_INDEX;
    return end;
}
