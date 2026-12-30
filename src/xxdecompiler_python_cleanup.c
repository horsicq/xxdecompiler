/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_protected.h"
#include "xxdecompiler_python_exception_tail.h"
#include "xxdecompiler_python_protected_flow.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_k70.h"
#include "xxdecompiler_python_with_loop314.h"
#include "xxdecompiler_python_k52.h"
#include "xxdecompiler_python_k58.h"
#include "xxdecompiler_python_k66.h"
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_f1.h" /* F1 */
#include "xxdecompiler_python_k87.h" /* K87 */
#include "xxdecompiler_python_k86.h" /* K86 */
#include "xxdecompiler_python_k92.h" /* K92 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool spend(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool none_at(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return pc < c->norm.count && c->norm.ops[pc].id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
static void claim(py_code *c, uint32_t first, uint32_t end)
{
    for (uint32_t pc = first; pc < end; pc++)
        c->exc_skip[pc] = 1, c->owners[pc] = PY_NO_INDEX;
}
static bool record(py_source *s, py_code *c, struct py_cleanup_region *r,
    uint32_t first, uint32_t end, uint32_t source, pending_exit pending)
{
    for (cleanup_copy *prior = r->copies; prior; prior = prior->next)
    {
        if (!spend(s)) return false;
        if (prior->first == first && prior->end == end && prior->source == source) return true;
    }
    cleanup_copy *m = (cleanup_copy *)xdc_arena_alloc(&s->arena, sizeof(*m));
    if (!m || first >= end || end > c->norm.count) return false;
    *m = (cleanup_copy){first, end, source, pending, r->copies};
    r->copies = m;
    return true;
}
static bool copy(py_source *s, py_code *c, struct py_cleanup_region *r,
    uint32_t first, uint32_t end, uint32_t source, pending_exit pending)
{
    if (!record(s, c, r, first, end, source, pending)) return false;
    claim(c, first, end);
    return true;
}
static bool same(const py_op *a, const py_op *b)
{
    return py_cleanup_effect_equal(a, b);
}
static bool continuation_same(const py_op *a, const py_op *b)
{
    if (same(a, b)) return true;
    return a->id == b->id && a->flags == b->flags && a->arg == b->arg
        && jump(a) && jump(b) && a->target == b->target;
}
bool py_cleanup_target(const py_code *c, uint32_t target)
{
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        if (r->dispatch == target) return true;
    return false;
}
bool py_cleanup_finish(py_source *s, const py_code *c)
{
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!spend(s)) return false;
        if (r->graph_source && !r->recovered)
        {
            py_reason(c->result, c->norm.ops + r->first, "branching cleanup entry has no source region ownership");
            return false;
        }
    }
    return true;
}
bool py_cleanup_continuation(const py_code *c, uint32_t target)
{
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        if (r->active && !r->with)
            for (cleanup_copy *m = r->copies; m; m = m->next) if (m->first == target) return true;
    return false;
}
bool py_cleanup_out_of_line(const py_code *c, uint32_t first, uint32_t end)
{
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        if (first >= r->dispatch && end <= r->handler_end) return true;
    return false;
}
bool py_cleanup_spans(const py_code *c, uint32_t first, uint32_t boundary)
{
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        if (r->with && r->first >= first && r->first < boundary && r->body_end > boundary) return true;
    return false;
}
bool py_cleanup_cloned_exit(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        if (r->with && r->active)
            for (const cleanup_copy *m = r->copies; m; m = m->next)
            {
                if (!spend(s)) return false;
                if (m->pending == EXIT_NORMAL && m->source == r->normal_tail && m->first >= first && m->end <= end
                    && m->first < m->end && c->norm.ops[m->end - 1].id == OP(RETURN_VALUE)) return true;
            }
    return false;
}
bool py_cleanup_branch_tail(const py_code *c, uint32_t first, uint32_t end, uint32_t *tail)
{
    const struct py_cleanup_region *outer = NULL;
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        if (!r->active && r->first >= first && r->handler_end == end && r->normal_tail < c->norm.count
            && jump(c->norm.ops + r->normal_tail) && (!outer || r->first < outer->first)) outer = r;
    if (!outer) return false;
    *tail = outer->normal_tail;
    return true;
}
static struct py_cleanup_region *region(py_source *s, py_code *c)
{
    unsigned count = 0;
    for (struct py_cleanup_region *r = c->cleanups; r; r = r->next) ++count;
    if (count >= 64) return NULL;
    struct py_cleanup_region *r = (struct py_cleanup_region *)xdc_arena_alloc(&s->arena, sizeof(*r));
    if (!r) return NULL;
    memset(r, 0, sizeof(*r));
    r->cleanup_return = PY_NO_INDEX;
    r->next = c->cleanups;
    c->cleanups = r;
    return r;
}
static bool nesting(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11)) return true;
    for (unsigned pass = 0; pass < 64; pass++)
    {
        bool changed = false;
        for (struct py_cleanup_region *outer = c->cleanups; outer; outer = outer->next)
            for (struct py_cleanup_region *inner = c->cleanups; inner; inner = inner->next)
            {
                if (!spend(s)) return false;
                if (outer->with || inner->with || inner == outer || !inner->unwind
                    || inner->dispatch >= outer->dispatch || inner->first >= outer->body_first) continue;
                bool covered = false;
                for (size_t i = 0; i < c->exception_count; i++)
                {
                    if (!spend(s)) return false;
                    const py_exception *e = c->exceptions + i;
                    if (e->target == outer->dispatch && !e->lasti && e->depth == outer->depth
                        && e->first <= inner->unwind && e->end >= inner->unwind + 3) covered = true;
                }
                if (!covered) continue;
                for (cleanup_copy *m = inner->copies; m; m = m->next)
                    if (m->pending != EXIT_EXCEPTION)
                        for (uint32_t pc = m->first; pc < m->end; pc++)
                        {
                            if (!spend(s)) return false;
                            if (c->norm.ops[pc].id == OP(NOP) || (c->norm.ops[pc].flags & PY_GEN_SKIP)) continue;
                            bool protected = false;
                            for (size_t i = 0; i < c->exception_count; i++)
                            {
                                if (!spend(s)) return false;
                                const py_exception *e = c->exceptions + i;
                                if (e->target == outer->dispatch && !e->lasti && pc >= e->first && pc < e->end) protected = true;
                            }
                            if (!protected) return false;
                        }
                outer->body_first = inner->first;
                outer->first = inner->first;
                if (outer->first && c->norm.ops[outer->first - 1].id == OP(NOP)) --outer->first;
                changed = true;
            }
        if (!changed) return true;
    }
    py_reason(c->result, NULL, "cleanup nesting exceeds 64-region limit");
    return false;
}
static bool prologues(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || !c->cleanups) return true;
    for (uint32_t first = 0; first < c->norm.count; first++)
    {
        if (!spend(s)) return false;
        if (c->norm.ops[first].id != OP(NOP) || (c->norm.ops[first].flags & PY_GEN_SKIP)) continue;
        uint32_t end = first;
        while (end < c->norm.count && c->norm.ops[end].id == OP(NOP) && !(c->norm.ops[end].flags & PY_GEN_SKIP))
        {
            if (!spend(s)) return false;
            ++end;
        }
        unsigned count = 0;
        bool owned_first = false, handler = false;
        for (struct py_cleanup_region *r = c->cleanups; r; r = r->next)
            if (!r->with && r->first >= first && r->first < end) ++count, owned_first |= r->first == first;
        if (count && !owned_first && end - first == count + 1)
        {
            /* One marker belongs to the nested try/except, and exactly one
             * to each enclosing cleanup. Keep all of those source headers. */
            for (size_t i = 0; i < c->exception_count; i++)
            {
                if (!spend(s)) return false;
                const py_exception *e = c->exceptions + i;
                if (e->first == end && !e->lasti && c->norm.ops[e->target].id == OP(PUSH_EXC_INFO)
                    && !py_cleanup_target(c, e->target)) handler = true;
            }
            if (handler)
                for (struct py_cleanup_region *r = c->cleanups; r; r = r->next)
                    if (!r->with && r->first > first && r->first < end)
                    {
                        --r->first;
                        if (r->body_first > first && r->body_first <= end) --r->body_first;
                    }
        }
        first = end - 1;
    }
    return true;
}
/* A modern with whose suite always raises has no normal exit copy. The
 * only non-exception path is the suppression epilogue, which resumes at the
 * proven continuation after the handler. */
static bool with_terminal_raise(const py_source *s, const py_code *c, const struct py_cleanup_region *r,
    uint32_t h, uint32_t body_first)
{
    (void)s;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || !r->with || r->asynchronous || r->copies
        || body_first >= h || h > c->norm.count || c->norm.ops[h - 1].id != XXBYTE_PYTHON_ID_RAISE_VARARGS)
        return false;
    bool covered = false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target == h && e->depth == r->depth && e->lasti && e->first == body_first && e->end == h) covered = true;
    }
    if (!covered) return false;
    for (uint32_t pc = body_first; pc < h; pc++)
    {
        const py_op *op = c->norm.ops + pc;
        if (op->flags & (PY_JUMP | PY_COND | PY_SETUP)) return false;
        if (pc + 1 < h && (op->flags & PY_STOP)) return false;
    }
    return true;
}
static bool with_none_tail(py_source *s, const py_code *c, uint32_t resume)
{
    if (resume >= c->norm.count || c->norm.count - resume < 2) return false;
    for (uint32_t pc = resume; pc + 2 < c->norm.count; pc++)
    {
        const py_op *op = c->norm.ops + pc;
        if (op->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_STOP)) return false;
    }
    return c->norm.ops[c->norm.count - 1].id == XXBYTE_PYTHON_ID_RETURN_VALUE
        && c->norm.ops[c->norm.count - 2].id == XXBYTE_PYTHON_ID_LOAD_CONST
        && none_at(s, c, (uint32_t)(c->norm.count - 2));
}

/* The full call, suppression branch, saved exception restoration and unwind
 * epilogue must agree. Nothing is inferred from a WITH opcode in isolation. */
static bool with_region(py_source *s, py_code *c, uint32_t enter)
{
    const py_op *ops = c->norm.ops;
    bool legacy = c->view.mode < XXBYTE_PYTHON_MODE(3, 11);
    struct py_cleanup_region *r = region(s, c);
    if (!r) return false;
    r->with = true;
    r->first = enter;
    r->body_first = enter + 1;
    r->dispatch = PY_NO_INDEX;
    r->asynchronous = ops[enter].id == OP(BEFORE_ASYNC_WITH);
    if (r->asynchronous)
    {
        uint32_t pc = enter + 1;
        if (pc >= c->norm.count || ops[pc].id != OP(GET_AWAITABLE) || (!legacy && ops[pc].arg != 1) || !(ops[pc].flags & PY_GEN_EXPR)) return false;
        ++pc;
        while (pc < c->norm.count && (ops[pc].flags & PY_GEN_SKIP)) ++pc;
        r->body_first = pc;
        if (legacy)
        {
            if (ops[pc].id != OP(SETUP_ASYNC_WITH)) return false;
            r->dispatch = ops[pc].target;
            claim(c, pc, pc + 1);
            ++r->body_first;
        }
    }
    if (legacy && !r->asynchronous) r->dispatch = ops[enter].target;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->first == r->body_first && (legacy || e->lasti))
            r->dispatch = e->target, r->depth = e->depth;
    }
    uint32_t h = r->dispatch;
    if (h >= c->norm.count) return false;
    uint32_t pc = h;
    if (!legacy && ops[pc++].id != OP(PUSH_EXC_INFO)) return false;
    if (pc >= c->norm.count || ops[pc++].id != OP(WITH_EXCEPT_START)) return false;
    if (r->asynchronous)
    {
        if (pc >= c->norm.count || ops[pc].id != OP(GET_AWAITABLE) || (!legacy && ops[pc].arg != 2) || !(ops[pc].flags & PY_GEN_EXPR)) return false;
        ++pc;
        while (pc < c->norm.count && (ops[pc].flags & PY_GEN_SKIP)) ++pc;
    }
    if (pc < c->norm.count && ops[pc].id == OP(TO_BOOL)) ++pc;
    if (pc + 1 >= c->norm.count || ops[pc].id != OP(POP_JUMP_IF_TRUE)
        || ops[pc + 1].id != OP(RERAISE)
        || ops[pc + 1].arg != (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) ? 0u : legacy ? 1u : 2u)) return false;
    uint32_t suppress = ops[pc].target;
    r->unwind = 0;
    if (!legacy)
    {
        for (size_t i = 0; i < c->exception_count; i++)
        {
            const py_exception *e = c->exceptions + i;
            if (e->first <= h && e->end > h && e->depth == r->depth + 2 && e->lasti) r->unwind = e->target;
        }
        if (!r->unwind || r->unwind + 3 > c->norm.count || ops[r->unwind].id != OP(COPY) || ops[r->unwind].arg != 3
            || ops[r->unwind + 1].id != OP(POP_EXCEPT) || ops[r->unwind + 2].id != OP(RERAISE)
            || ops[r->unwind + 2].arg != 1) return false;
        claim(c, r->unwind, r->unwind + 3);
    }
    uint32_t tail = suppress;
    const uint32_t modern_pop[] = {OP(POP_TOP), OP(POP_EXCEPT), OP(POP_TOP), OP(POP_TOP), OP(POP_TOP)};
    const uint32_t legacy_pop[] = {OP(POP_TOP), OP(POP_TOP), OP(POP_TOP), OP(POP_EXCEPT), OP(POP_TOP)};
    unsigned pops = legacy ? 5 : py314_with_pops(c);
    for (unsigned i = 0; i < pops; i++)
        if (tail >= c->norm.count || ops[tail++].id != (legacy ? legacy_pop[i] : modern_pop[i])) return false;
    uint32_t marker = PY_NO_INDEX;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && tail < c->norm.count && ops[tail].id == OP(NOP))
        marker = tail;
    claim(c, h, pc + 2);
    claim(c, suppress, tail);
    r->handler_end = r->unwind ? r->unwind + 3 : tail;
    if (tail > r->handler_end) r->handler_end = tail;
    r->body_end = 0;
    uint32_t final_cleanup_end = 0;
    bool terminal_raise = false;
    uint32_t terminal_resume = PY_NO_INDEX;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        const py_exception *e = c->exceptions + i;
        /* In 3.11 the suppression path falls through to the next statement.
         * A NOP introducing a new protected suite is its try header. Claiming
         * it as cleanup would force the suite onto the same line as try. */
        if (marker != PY_NO_INDEX && e->first == marker + 1 && !e->lasti
            && e->target < c->norm.count && ops[e->target].id == OP(PUSH_EXC_INFO)) marker = PY_NO_INDEX;
        if (e->target != h || e->depth != r->depth || e->lasti != (legacy ? 0u : 1u)) continue;
        if (e->first < r->body_first || e->end > h) return false;
        c->exception_claimed[i] = 1;
        uint32_t begin = e->end, finish = begin;
        if (legacy)
        {
            if (begin && ops[begin - 1].id == OP(POP_BLOCK)) --begin, --finish;
            if (ops[finish].id != OP(POP_BLOCK)) continue;
            ++finish;
        }
        else if (ops[finish].id == OP(NOP)) ++begin, ++finish;
        finish += py314_with_swaps(c, finish, (uint32_t)c->norm.count);
        if (!none_at(s, c, finish)) continue;
        if (legacy)
        {
            if (finish + 4 >= c->norm.count || ops[finish + 1].id != OP(COPY) || ops[finish + 1].arg != 1
                || ops[finish + 2].id != OP(COPY) || ops[finish + 2].arg != 1 || ops[finish + 3].raw.id != OP(CALL_FUNCTION)
                || ops[finish + 3].raw_arg != 3) continue;
            finish += 4;
        }
        else
        {
            if (!none_at(s, c, finish + 1) || !none_at(s, c, finish + 2)) continue;
            finish += 3;
            if (ops[finish].id == OP(PRECALL) && ops[finish].arg == 2) ++finish;
            if (finish >= c->norm.count || ops[finish].id != OP(CALL) || ops[finish].arg != py314_with_exit_arg(c)) continue;
            ++finish;
        }
        if (r->asynchronous)
        {
            if (ops[finish].id != OP(GET_AWAITABLE) || (!legacy && ops[finish].arg != 2) || !(ops[finish].flags & PY_GEN_EXPR)) return false;
            ++finish;
            while (finish < c->norm.count && (ops[finish].flags & PY_GEN_SKIP)) ++finish;
        }
        if (finish >= c->norm.count || ops[finish++].id != OP(POP_TOP)) continue;
        if (!copy(s, c, r, begin, finish, enter, EXIT_NORMAL)) return false;
        if (begin > r->body_end) r->body_end = begin, final_cleanup_end = finish;
    }
    if (marker != PY_NO_INDEX) claim(c, marker, marker + 1);
    /* A protected branch can reach an empty source arm after protection
     * ended. Discover that copy from the edge, never from spelling alone. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target != h || e->depth != r->depth || e->lasti != (legacy ? 0u : 1u)) continue;
        for (uint32_t edge = e->first; edge < e->end; edge++)
        {
            if (!spend(s)) return false;
            if (!(ops[edge].flags & PY_COND) || (ops[edge].flags & PY_GEN_SKIP)) continue;
            uint32_t begin = ops[edge].target, finish;
            if (begin < r->body_first || begin >= h) continue;
            bool covered = false;
            for (size_t j = 0; j < c->exception_count; j++)
            {
                if (!spend(s)) return false;
                const py_exception *x = c->exceptions + j;
                if (x->target == h && begin >= x->first && begin < x->end) covered = true;
            }
            for (cleanup_copy *m = r->copies; m; m = m->next)
            {
                if (!spend(s)) return false;
                if (begin >= m->first && begin < m->end) covered = true;
            }
            if (covered || !py_cleanup_with_copy(s, c, r, begin, &finish)) continue;
            if (!copy(s, c, r, begin, finish, enter, EXIT_NORMAL)) return false;
            if (begin > r->body_end) r->body_end = begin, final_cleanup_end = finish;
        }
    }
    /* K52: a try that ends the suite hides the normal exit from the manager's own entries. */
    for (size_t cursor = 0; !legacy;)
    {
        uint32_t dispatch, begin = py_k52_with_nested_exit(s, c, r->body_first, h, r->depth, &cursor, &dispatch), finish;
        if (begin == PY_NO_INDEX) break;
        bool covered = false;
        /* An established copy starts behind the marker this walk starts at. */
        uint32_t call = begin < h && ops[begin].id == OP(NOP) ? begin + 1 : begin;
        for (cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (!spend(s)) return false;
            if ((begin >= m->first && begin < m->end) || (call >= m->first && call < m->end)) covered = true;
        }
        if (covered || !py_cleanup_with_copy(s, c, r, begin, &finish)) continue;
        /* R3: a constant other than None returned behind the exit call is a
         * return statement of the suite; its line marker precedes the call. */
        if (ops[begin].id != OP(NOP) && finish + 1 < c->norm.count
            && (ops[finish].id == OP(LOAD_CONST) || ops[finish].id == OP(LOAD_SMALL_INT)) && !none_at(s, c, finish)
            && ops[finish + 1].id == OP(RETURN_VALUE)) continue;
        if (!copy(s, c, r, begin, finish, enter, EXIT_NORMAL)) return false;
        if (begin > r->body_end || py_k52_with_final_exit(s, c, begin, dispatch, h, r->depth))
            r->body_end = begin, final_cleanup_end = finish;
    }
    if (!r->body_end && with_terminal_raise(s, c, r, h, r->body_first))
    {
        uint32_t resume = jump(c->norm.ops + tail) ? c->norm.ops[tail].target : tail;
        if (with_none_tail(s, c, resume))
        {
            r->body_end = h;
            final_cleanup_end = tail;
            terminal_raise = true;
            terminal_resume = resume;
        }
    }
    bool k87_terminal = !r->body_end && !r->copies && py_k87_with_terminal(s, c, r->first, r->body_first, h, tail); /* K87 */
    if (k87_terminal) r->body_end = h, final_cleanup_end = tail;
    if (!r->body_end) return false;
    /* K66: a constant returned behind an earlier 3.10 copy is a return inside the suite. */
    for (cleanup_copy *m = r->copies; legacy && m; m = m->next)
        if (m->source == enter && m->end < r->body_end && !py_k66_with_return_marker(s, c, m->first, m->end)) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!legacy && e->target == r->unwind && e->depth == r->depth + 2 && e->lasti
            && e->first >= h && e->end <= tail) c->exception_claimed[i] = 1;
    }
    r->normal_tail = final_cleanup_end;
    r->after = final_cleanup_end;
    if (!py_k58_return_copy(c, final_cleanup_end, tail))
    {
        py_reason(c->result, ops + final_cleanup_end, "context-manager return copies have different raw return spelling");
        return false;
    }
    if (legacy)
        for (cleanup_copy *m = r->copies; m; m = m->next)
            if (m->first && ops[m->first - 1].id == OP(NOP) && m->end + 1 < c->norm.count
                && ops[m->end].id == OP(POP_BLOCK) && jump(ops + m->end + 1)
                && ops[m->end + 1].target < r->first) claim(c, m->first - 1, m->first);
    for (cleanup_copy *m = r->copies; m; m = m->next)
        if (m->source == enter && m->end < r->body_end && m->first && ops[m->first - 1].id == OP(NOP)
            && m->end + 1 < c->norm.count && (ops[m->end].id == OP(LOAD_CONST) || ops[m->end].id == OP(LOAD_SMALL_INT))
            && ops[m->end + 1].id == OP(RETURN_VALUE))
            claim(c, m->first - 1, m->first);
    if (none_at(s, c, final_cleanup_end) && final_cleanup_end + 1 < c->norm.count
        && ops[final_cleanup_end + 1].id == OP(RETURN_VALUE))
        for (cleanup_copy *m = r->copies; m; m = m->next)
            if (m->source == enter && m->end < r->body_end && none_at(s, c, m->end)
                && m->end + 1 < c->norm.count && ops[m->end + 1].id == OP(RETURN_VALUE))
            {
                if (m->first && ops[m->first - 1].id == OP(NOP)) claim(c, m->first - 1, m->first);
                else claim(c, m->end, m->end + 2);
            }
    /* 3.14 distinguishes "with ...: body" at a loop end (suppression jumps
     * straight to the loop head) from a trailing "continue" (suppression
     * jumps to the continue); 3.13 compiled both alike and the loop
     * recovery cannot yet tell them apart. Only the direct jump to a for
     * loop's FOR_ITER is proven; other loop backedges are refused. */
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && jump(ops + tail)
        && (ops[tail].target >= r->first || ops[ops[tail].target].id != OP(FOR_ITER))
        && py_cleanup_loop_resume(c, r->first, tail) != PY_NO_INDEX
        && !py314_with_loop_prepare(s, c, r, final_cleanup_end, tail))
    {
        py_reason(c->result, ops + tail, "3.14 with suppression shares a loop backedge");
        return false;
    }
    if (k87_terminal) {} /* K87: suppression resumes at tail, already r->after */
    else if (terminal_raise)
    {
        if (jump(ops + tail)) claim(c, tail, tail + 1);
        r->normal_tail = tail;
        r->after = terminal_resume;
    }
    else if (py_cleanup_shared_backedge(s, c, r->first, final_cleanup_end, tail))
    {
        for (cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (!spend(s)) return false;
            if (m->source == enter && m->end < r->body_end && m->first
                && ops[m->first - 1].id == OP(NOP)
                && (py_cleanup_completed_backedge(s, c, r, m->end)
                    || py_cleanup_cloned_loop_return(s, c, r, m->end)
                    || (jump(ops + m->end) && ops[m->end].target > r->body_end)
                    || (m->end + 1 < c->norm.count && ops[m->end].id == OP(POP_TOP) && jump(ops + m->end + 1))
                    || (m->end + 2 < c->norm.count && ops[m->end].id == OP(POP_TOP)
                        && none_at(s, c, m->end + 1) && ops[m->end + 2].id == OP(RETURN_VALUE))))
                claim(c, m->first - 1, m->first);
        }
        r->after = py_cleanup_loop_resume(c, r->first, final_cleanup_end);
        if (tail != r->after) claim(c, tail, tail + 1);
        if (final_cleanup_end != r->after) claim(c, final_cleanup_end, final_cleanup_end + 1);
    }
    else if (py_cleanup_parent_return(s, c, r, final_cleanup_end, tail, &r->normal_tail, &r->after))
    {
        r->parent_return = true;
        uint32_t resume = jump(ops + tail) ? ops[tail].target : tail;
        r->group_parent = resume == r->after;
        if (resume < r->after) claim(c, resume, r->after);
        if (jump(ops + tail)) claim(c, tail, tail + 1);
    }
    else if (jump(ops + final_cleanup_end))
    {
        r->after = ops[final_cleanup_end].target;
        if (r->after < tail || r->after > c->norm.count || !jump(ops + tail) || ops[tail].target != r->after)
        {
            /* 3.11 falls through the suppression epilogue to the join. */
            if (tail != r->after)
            {
                uint32_t a = r->after, b = tail;
                while (a < c->norm.count && b < r->after && same(ops + a, ops + b))
                {
                    if (!spend(s)) return false;
                    bool stop = (ops[a].flags & PY_STOP) != 0;
                    ++a; ++b;
                    if (stop) break;
                }
                if (a == r->after || !(ops[a - 1].flags & PY_STOP)) return false;
                if (legacy && ops[tail].id == OP(POP_BLOCK) && a >= 2 && none_at(s, c, a - 2)
                    && ops[a - 1].id == OP(RETURN_VALUE))
                {
                    bool ordinary_parent = false, branched = false;
                    for (size_t i = 0; i < c->exception_count; i++)
                    {
                        if (!spend(s)) return false;
                        const py_exception *e = c->exceptions + i;
                        if (tail >= e->first && tail < e->end && (ops[e->target].id == OP(COPY)
                            || ops[e->target].id == OP(POP_TOP))) ordinary_parent = true;
                    }
                    for (uint32_t pc = 0; pc < r->first; pc++)
                    {
                        if (!spend(s)) return false;
                        if ((ops[pc].flags & PY_COND) && ops[pc].target > r->after) branched = true;
                    }
                    if (ordinary_parent && branched)
                    {
                        py_reason(c->result, ops + tail, "legacy branched context exit shares a cloned terminal continuation with an enclosing try");
                        return false;
                    }
                }
                if (!copy(s, c, r, tail, b, r->after, EXIT_NORMAL)) return false;
            }
        }
        else claim(c, tail, tail + 1);
        claim(c, final_cleanup_end, final_cleanup_end + 1);
    }
    else if (ops[final_cleanup_end].id == OP(RETURN_VALUE))
    {
        /* A saved return value is consumed in the protected source suite.
         * Suppression resumes after the with and must return None. */
        /* K52: or at any statement the suppression epilogue runs into. */
        if ((!none_at(s, c, tail) || tail + 1 >= c->norm.count || ops[tail + 1].id != OP(RETURN_VALUE))
            && !py_k52_with_return_resume(s, c, r->first, h, tail)) return false;
        r->after = tail;
        if (!legacy && jump(ops + tail) && ops[tail].target >= r->handler_end && ops[tail].target <= c->norm.count)
        {
            /* The epilogue jumps over the unwind island to that statement. */
            if (!py_k52_with_resume_jump(s, c, tail, ops[tail].target)) return false;
            claim(c, tail, tail + 1);
            r->after = ops[tail].target;
        }
    }
    else if (py_k70_with_none_return(s, c, r, final_cleanup_end, tail))
    {
        r->return_constant = true;
        r->after = tail;
    }
    else if (none_at(s, c, tail) && tail + 1 < c->norm.count && ops[tail + 1].id == OP(RETURN_VALUE)
        && (ops[final_cleanup_end].id == OP(LOAD_CONST) || ops[final_cleanup_end].id == OP(LOAD_SMALL_INT)) && !none_at(s, c, final_cleanup_end)
        && final_cleanup_end + 1 < h && ops[final_cleanup_end + 1].id == OP(RETURN_VALUE))
    {
        if (legacy && !py_k66_with_return_marker(s, c, r->body_end, final_cleanup_end)) return false;
        r->return_constant = true;
        r->after = tail;
        if (r->body_end && ops[r->body_end - 1].id == OP(NOP)) claim(c, r->body_end - 1, r->body_end);
    }
    else if (r->with && !legacy && !r->asynchronous
        && (ops[final_cleanup_end].id == OP(LOAD_CONST) || ops[final_cleanup_end].id == OP(LOAD_SMALL_INT)) && !none_at(s, c, final_cleanup_end)
        && final_cleanup_end + 1 < h && ops[final_cleanup_end + 1].id == OP(RETURN_VALUE)
        && (terminal_resume = jump(ops + tail) ? ops[tail].target : tail) >= tail
        && with_none_tail(s, c, terminal_resume))
    {
        if (jump(ops + tail)) claim(c, tail, tail + 1);
        r->return_constant = true;
        r->after = terminal_resume;
        if (r->body_end && ops[r->body_end - 1].id == OP(NOP)) claim(c, r->body_end - 1, r->body_end);
    }
    else if (py_k87_with_constant_resume(s, c, r->first, h, final_cleanup_end, tail)
        && (!legacy || py_k87_with_marker_ok(s, c, r->body_end, final_cleanup_end))) /* K87 */
    {
        r->return_constant = true;
        r->after = tail;
        if (r->body_end && ops[r->body_end - 1].id == OP(NOP)) claim(c, r->body_end - 1, r->body_end);
    }
    else if (r->body_end && ops[r->body_end - 1].id == OP(NOP)
        && !(ops[r->body_end - 1].flags & PY_GEN_SKIP) && none_at(s, c, final_cleanup_end)
        && final_cleanup_end + 1 < c->norm.count && ops[final_cleanup_end + 1].id == OP(RETURN_VALUE)
        && none_at(s, c, tail) && tail + 1 < c->norm.count && ops[tail + 1].id == OP(RETURN_VALUE))
    {
        bool protected_nop = false;
        for (size_t i = 0; i < c->exception_count; i++)
            if (c->exceptions[i].target == h && r->body_end - 1 >= c->exceptions[i].first
                && r->body_end - 1 < c->exceptions[i].end) protected_nop = true;
        if (protected_nop)
        {
            r->return_constant = true;
            r->after = tail;
            claim(c, r->body_end - 1, r->body_end);
        }
        else
        {
            for (size_t i = 0; i < c->exception_count; i++)
                if (!c->exceptions[i].lasti)
                {
                    py_reason(c->result, ops + r->body_end - 1, "terminal context-manager marker shares an unproven protected continuation");
                    return false;
                }
            if (!copy(s, c, r, tail, tail + 2, final_cleanup_end, EXIT_NORMAL)) return false;
        }
    }
    else if (jump(ops + tail) && ops[tail].target == final_cleanup_end)
    {
        claim(c, tail, tail + 1);
    }
    else
    {
        /* A nested manager has no own continuation after its protected
         * body: its normal cleanup flows directly into the enclosing
         * manager's already-proved cleanup copy. */
        bool enclosing_cleanup = false;
        for (struct py_cleanup_region *outer = c->cleanups; outer && !enclosing_cleanup; outer = outer->next)
        {
            if (outer == r) continue;
            for (const cleanup_copy *m = outer->copies; m; m = m->next)
                if (m->pending != EXIT_EXCEPTION && final_cleanup_end >= m->first && final_cleanup_end <= m->end)
                {
                    enclosing_cleanup = true;
                    break;
                }
        }
        if (enclosing_cleanup)
        {
            r->after = final_cleanup_end;
        }
        else
        {
        /* A terminal continuation is present on normal and suppressed paths.
         * Keep its exact copy map rather than discarding an arbitrary suffix. */
        uint32_t a = final_cleanup_end, b = tail;
        while (a < h && b < c->norm.count && continuation_same(ops + a, ops + b))
        {
            if (!spend(s)) return false;
            bool stop = (ops[a].flags & PY_STOP) != 0
                || (jump(ops + a) && (ops[a].target < enter || ops[a].target >= h));
            ++a; ++b;
            if (stop) break;
        }
        if (a == final_cleanup_end || !((ops[a - 1].flags & PY_STOP)
            || (jump(ops + a - 1) && (ops[a - 1].target < enter || ops[a - 1].target >= h)))) return false;
        bool shared = false;
        for (uint32_t origin = 0; origin < enter; origin++)
        {
            if (!spend(s)) return false;
            const py_op *edge = ops + origin;
            if (!(edge->flags & PY_JUMP) || edge->target < tail || edge->target >= b) continue;
            if (edge->target != tail) return false;
            shared = true;
        }
        /* A branch outside the manager also reaches this continuation.
         * Keep that join as source and claim the normal-path clone instead.
         * Claiming the shared join would move its return inside the branch. */
        if (shared)
        {
            if (!copy(s, c, r, final_cleanup_end, a, tail, EXIT_NORMAL)) return false;
            r->after = tail;
        }
        else if (!copy(s, c, r, tail, b, final_cleanup_end, EXIT_NORMAL)) return false;
        uint32_t count = a - final_cleanup_end;
        for (cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (m->source != enter || m->end >= r->body_end || count > r->body_end - m->end) continue;
            bool matched = true;
            for (uint32_t j = 0; matched && j < count; j++)
            {
                if (!spend(s)) return false;
                matched = same(ops + m->end + j, ops + final_cleanup_end + j);
            }
            if (matched && !copy(s, c, r, m->end, m->end + count, final_cleanup_end, EXIT_NORMAL)) return false;
        }
        }
    }
    for (pc = r->body_first; pc < r->body_end; pc++)
    {
        if (!spend(s)) return false;
        if (!(ops[pc].flags & PY_JUMP) || (ops[pc].flags & PY_GEN_SKIP) || c->exc_skip[pc]) continue;
        /* The suspension pass already proved the iterator's exception
         * target and its SEND sequence. GET_ANEXT therefore has its own
         * handler inside the manager instead of a manager branch edge. */
        if ((ops[pc].flags & PY_ASYNC_FOR) && ops[pc].raw.id == OP(GET_ANEXT)
            && ops[pc].target > pc && ops[pc].target < r->body_end
            && ops[ops[pc].target].raw.id == OP(END_ASYNC_FOR)) continue;
        bool protected = false;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!spend(s)) return false;
            const py_exception *e = c->exceptions + i;
            if (pc >= e->first && pc < e->end) protected = true;
        }
        if (!protected && !py_cleanup_completed_backedge(s, c, r, pc)
            && !py_protected_manager_gap(s, c, r, pc)
            && !py_protected_flow_manager(s, c, r, pc))
        {
            /* An earlier try can place its handler inside this physical
             * interval although its source scope precedes the with. */
            bool outside = false;
            for (size_t i = 0; i < c->exception_count; i++)
            {
                const py_exception *e = c->exceptions + i;
                if (!spend(s)) return false;
                if (e->lasti || e->first >= r->body_first || e->target > pc
                    || ops[e->target].id != OP(PUSH_EXC_INFO)) continue;
                for (size_t j = 0; j < c->exception_count; j++)
                {
                    const py_exception *h = c->exceptions + j;
                    if (!spend(s)) return false;
                    if (h->lasti && h->first <= e->target && h->end > e->target
                        && h->target + 3 > pc && ops[h->target].id == OP(COPY)) outside = true;
                }
            }
            if (outside) continue;
            py_reason(c->result, ops + pc, "context-manager branch has line-dependent exception-table gaps");
            return false;
        }
    }
    return record(s, c, r, h, tail, enter, EXIT_EXCEPTION);
}
static bool finally_region(py_source *s, py_code *c, uint32_t dispatch, uint32_t setup)
{
    int graph = py_cleanup_graph_prepare(s, c, dispatch);
    if (graph) return graph > 0;
    const py_op *ops = c->norm.ops;
    bool legacy = c->view.mode < XXBYTE_PYTHON_MODE(3, 11);
    uint32_t clean = dispatch + (legacy ? 0u : 1u), stop = clean, unwind = 0;
    bool terminal_raise = false;
    if (clean >= c->norm.count || ops[clean].id == OP(POP_TOP) || ops[clean].id == OP(COPY)) return true;
    if (legacy && ops[clean].id == OP(RERAISE) && !ops[clean].arg)
    {
        uint32_t body_first = setup + 1, protected_last = 0, depth = PY_NO_INDEX;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!spend(s)) return false;
            const py_exception *e = c->exceptions + i;
            if (e->target != dispatch || e->lasti) continue;
            if (depth != PY_NO_INDEX && depth != e->depth) return false;
            depth = e->depth;
            if (e->first < body_first) body_first = e->first;
            if (e->end > protected_last) protected_last = e->end;
        }
        uint32_t nesting = 1, block_end = setup + 1;
        for (; block_end < dispatch; ++block_end)
        {
            if (!spend(s)) return false;
            if (ops[block_end].flags & PY_SETUP) ++nesting;
            else if (ops[block_end].id == OP(POP_BLOCK) && !--nesting) break;
        }
        if (depth == PY_NO_INDEX || block_end >= dispatch || ops[block_end].id != OP(POP_BLOCK)
            || block_end < body_first) return false;
        bool body_return = false, empty_pass = false;
        if (block_end == body_first)
        {
            uint32_t at = block_end + 1;
            body_return = at + 2 == dispatch && ops[at].id == OP(LOAD_CONST) && ops[at + 1].id == OP(RETURN_VALUE);
            empty_pass = !body_return && at < dispatch && ops[at].id == OP(NOP);
            if (!body_return && !empty_pass) return false;
        }
        struct py_cleanup_region *r = region(s, c);
        if (!r) return false;
        r->dispatch = dispatch;
        r->unwind = 0;
        r->handler_end = dispatch + 1;
        r->cleanup_first = r->cleanup_end = clean;
        r->body_first = body_first;
        r->body_end = body_return ? dispatch : block_end;
        r->depth = depth;
        r->first = setup;
        r->empty_finally = true;
        claim(c, setup, setup + 1);
        claim(c, block_end, block_end + 1);
        uint32_t at = block_end + 1;
        while (at < dispatch && ops[at].id == OP(POP_BLOCK))
        {
            claim(c, at, at + 1);
            ++at;
        }
        if (body_return)
        {
            r->normal_tail = dispatch;
            r->after = dispatch;
        }
        else if (empty_pass)
        {
            r->normal_tail = dispatch;
            r->after = at;
        }
        else if (at < c->norm.count && ops[at].id == OP(RETURN_VALUE))
        {
            r->normal_tail = at;
            r->after = at + 1;
        }
        else
        {
            if (at < c->norm.count && ops[at].id == OP(NOP))
            {
                claim(c, at, at + 1);
                ++at;
            }
            if (at < c->norm.count && jump(ops + at) && ops[at].target > at
                && ops[at].target <= c->norm.count)
            {
                claim(c, at, at + 1);
                r->after = ops[at].target;
            }
            else r->after = at;
            r->normal_tail = protected_last;
        }
        claim(c, dispatch, dispatch + 1);
        for (size_t i = 0; i < c->exception_count; i++)
        {
            const py_exception *e = c->exceptions + i;
            if (e->target == dispatch && !e->lasti) c->exception_claimed[i] = 1;
        }
        return true;
    }
    if (!legacy && ops[clean].id == OP(RERAISE) && !ops[clean].arg)
    {
        uint32_t body_first = PY_NO_INDEX, protected_last = 0, depth = PY_NO_INDEX;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!spend(s)) return false;
            const py_exception *e = c->exceptions + i;
            if (e->first <= dispatch && e->end > dispatch && e->lasti) unwind = e->target;
            if (e->target == dispatch && !e->lasti)
            {
                if (depth != PY_NO_INDEX && depth != e->depth) return false;
                depth = e->depth;
                if (e->first < body_first) body_first = e->first;
                if (e->end > protected_last) protected_last = e->end;
            }
        }
        if (!unwind || unwind != clean + 1 || unwind + 3 > c->norm.count
            || ops[unwind].id != OP(COPY) || ops[unwind].arg != 3
            || ops[unwind + 1].id != OP(POP_EXCEPT) || ops[unwind + 2].id != OP(RERAISE)
            || ops[unwind + 2].arg != 1 || body_first == PY_NO_INDEX || depth == PY_NO_INDEX
            || protected_last < body_first) return false;
        struct py_cleanup_region *r = region(s, c);
        if (!r) return false;
        r->dispatch = dispatch;
        r->unwind = unwind;
        r->handler_end = unwind + 3;
        r->cleanup_first = r->cleanup_end = clean;
        r->body_first = body_first;
        r->body_end = protected_last;
        r->depth = depth;
        r->first = body_first;
        if (body_first && ops[body_first - 1].id == OP(NOP)) --r->first;
        r->empty_finally = true;
        r->normal_tail = protected_last;
        r->after = protected_last;
        if (protected_last < c->norm.count)
        {
            if (ops[protected_last].id == OP(RETURN_VALUE))
                r->normal_tail = protected_last;
            else if (jump(ops + protected_last) && ops[protected_last].target > protected_last
                && ops[protected_last].target <= c->norm.count)
            {
                r->normal_tail = protected_last;
                r->after = ops[protected_last].target;
                claim(c, protected_last, protected_last + 1);
            }
            else if (ops[protected_last].id == OP(NOP))
            {
                r->normal_tail = protected_last;
                r->after = protected_last + 1;
                claim(c, protected_last, protected_last + 1);
            }
        }
        claim(c, dispatch, unwind);
        claim(c, unwind, unwind + 3);
        for (size_t i = 0; i < c->exception_count; i++)
        {
            const py_exception *e = c->exceptions + i;
            if ((e->target == dispatch && !e->lasti) || (e->target == unwind && e->lasti))
                c->exception_claimed[i] = 1;
        }
        return true;
    }
    /* An ordinary typed handler has a match header. A finally suite has an
     * unconditional exceptional copy ending in re-raise. Branching cleanup
     * is deliberately refused until its own effect graph can be proved. */
    while (stop < c->norm.count && !py_cleanup_effect_boundary(ops + stop))
    {
        if (!spend(s)) return false;
        if (ops[stop].id == OP(CHECK_EXC_MATCH)) return true;
        ++stop;
    }
    uint32_t terminal = stop;
    bool override = false;
    if (!legacy && stop >= clean + 5 && stop < c->norm.count && ops[stop].id == OP(RETURN_VALUE)
        && ops[stop - 4].id == OP(SWAP) && ops[stop - 4].arg == 2 && ops[stop - 3].id == OP(POP_TOP)
        && ops[stop - 2].id == OP(SWAP) && ops[stop - 2].arg == 2 && ops[stop - 1].id == OP(POP_EXCEPT))
        stop -= 4, override = true;
    if (legacy && stop >= clean + 7 && stop < c->norm.count && ops[stop].id == OP(RETURN_VALUE)
        && ops[stop - 6].id == OP(ROT_FOUR) && ops[stop - 5].id == OP(POP_TOP) && ops[stop - 4].id == OP(POP_TOP)
        && ops[stop - 3].id == OP(POP_TOP) && ops[stop - 2].id == OP(ROT_FOUR) && ops[stop - 1].id == OP(POP_EXCEPT))
        stop -= 6, override = true;
    terminal_raise = !override && stop < c->norm.count && ops[stop].id == OP(RAISE_VARARGS);
    if (!override && (stop >= c->norm.count || ((ops[stop].id != OP(RERAISE) || ops[stop].arg) && !terminal_raise) || stop == clean)) return true;
    if (!legacy)
    {
        for (size_t i = 0; i < c->exception_count; i++)
        {
            const py_exception *e = c->exceptions + i;
            if (e->first <= dispatch && e->end > dispatch && e->lasti) unwind = e->target;
        }
        if (!unwind || unwind + 3 > c->norm.count || ops[unwind].id != OP(COPY) || ops[unwind].arg != 3
            || ops[unwind + 1].id != OP(POP_EXCEPT) || ops[unwind + 2].id != OP(RERAISE) || ops[unwind + 2].arg != 1) return false;
    }
    struct py_cleanup_region *r = region(s, c);
    if (!r) return false;
    r->dispatch = dispatch;
    r->unwind = unwind;
    r->handler_end = legacy ? terminal + 1 : unwind + 3;
    r->cleanup_first = clean;
    r->cleanup_end = terminal_raise ? stop + 1 : stop;
    if (override) r->cleanup_return = terminal;
    r->body_first = PY_NO_INDEX;
    uint32_t protected_last = 0;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target != dispatch || e->lasti) continue;
        if (e->first >= dispatch || e->end > dispatch)
        {
            py_reason(c->result, ops + dispatch, "finally protection is not a forward compiler region");
            return false;
        }
        if (e->first < r->body_first) r->body_first = e->first;
        if (e->end > protected_last) protected_last = e->end;
        r->depth = e->depth;
    }
    if (r->body_first == PY_NO_INDEX) return false;
    if (legacy) r->body_first = setup + 1;
    if (!legacy)
        for (size_t i = 0; i < c->exception_count; i++)
        {
            const py_exception *outer = c->exceptions + i;
            if (outer->target != dispatch || outer->lasti) continue;
            for (size_t j = 0; j < c->exception_count; j++)
            {
                if (!spend(s)) return false;
                const py_exception *handler = c->exceptions + j;
                if (!handler->lasti || handler->target < outer->first || handler->target + 3 > outer->end
                    || ops[handler->target].id != OP(COPY) || ops[handler->target].arg != 3) continue;
                for (size_t k = 0; k < c->exception_count; k++)
                {
                    if (!spend(s)) return false;
                    const py_exception *body = c->exceptions + k;
                    if (!body->lasti && body->target == handler->first && ops[body->target].id == OP(PUSH_EXC_INFO)
                        && body->first < r->body_first) r->body_first = body->first;
                }
            }
        }
    r->first = legacy ? setup : r->body_first;
    if (!legacy && r->first && ops[r->first - 1].id == OP(NOP)) --r->first;
    if (py_cleanup_terminal_raise(s, c, r->body_first, protected_last))
    {
        r->exception_only = true;
        r->body_end = protected_last;
        r->normal_tail = protected_last;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target != dispatch || e->lasti || e->depth != r->depth) continue;
        c->exception_claimed[i] = 1;
        if (r->exception_only) continue;
        if (py_cleanup_suspension_only(s, c, e->first, e->end) || py_cleanup_protected_resume(s, c, r, e->end)) continue;
        if (py_protected_flow_internal(s, c, e, e->end)) continue;
        uint32_t begin = e->end, candidate = begin;
        if (!legacy && begin == dispatch && begin >= 3 && ops[begin - 3].id == OP(COPY) && ops[begin - 3].arg == 3
            && ops[begin - 2].id == OP(POP_EXCEPT) && ops[begin - 1].id == OP(RERAISE) && ops[begin - 1].arg == 1) continue;
        if (begin && jump(ops + begin - 1) && ops[begin - 1].target >= r->body_first && ops[begin - 1].target < dispatch)
        {
            uint32_t target = ops[begin - 1].target, probe = target, ignored;
            if (ops[probe].id == OP(NOP)) ++probe;
            if (legacy && probe < dispatch && ops[probe].id == OP(POP_BLOCK)) ++probe;
            /* A loop latch also ends a protected interval. Redirect only
             * when its destination is itself a proven cleanup copy. */
            if (py_cleanup_match_suite(s, c, clean, r->cleanup_end, probe, dispatch, &ignored))
                begin = candidate = target;
        }
        if (legacy)
        {
            if (begin && ops[begin - 1].id == OP(POP_BLOCK)) --begin, --candidate;
            if (ops[candidate].id != OP(POP_BLOCK))
            {
                /* 3.10 splits a finally's protection around a named handler's
                 * binding cleanup. The gap before that SETUP_FINALLY is not
                 * a normal exit copy; it carries no source continuation. */
                const py_op *gap = ops + candidate;
                uint32_t restore = gap->target;
                bool binding = c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && candidate < c->norm.count
                    && gap->id == OP(SETUP_FINALLY) && restore + 3 < c->norm.count && none_at(s, c, restore)
                    && ops[restore + 3].id == OP(RERAISE) && ops[restore + 3].arg == 1
                    && ((ops[restore + 1].id == OP(STORE_FAST) && ops[restore + 2].id == OP(DELETE_FAST))
                        || (ops[restore + 1].id == OP(STORE_NAME) && ops[restore + 2].id == OP(DELETE_NAME))
                        || (ops[restore + 1].id == OP(STORE_GLOBAL) && ops[restore + 2].id == OP(DELETE_GLOBAL))
                        || (ops[restore + 1].id == OP(STORE_DEREF) && ops[restore + 2].id == OP(DELETE_DEREF)))
                    && ops[restore + 1].arg == ops[restore + 2].arg;
                if (binding) continue;
                return false;
            }
            ++candidate;
        }
        else if (ops[candidate].id == OP(NOP) && ops[clean].id != OP(NOP)) ++candidate;
        uint32_t tail;
        if (!py_cleanup_match_suite(s, c, clean, r->cleanup_end, candidate, dispatch, &tail))
        {
            /* K52: no copy follows where a nested try keeps the suite protected. */
            if (py_k52_finally_resume(s, c, r, e->end)) continue;
            return false;
        }
        if (override)
        {
            if (ops[tail].id != OP(RETURN_VALUE)) return false;
            ++tail;
        }
        pending_exit pending = ops[tail].id == OP(RETURN_VALUE) ? EXIT_RETURN
            : jump(ops + tail) ? (ops[tail].target < r->first ? EXIT_CONTINUE : EXIT_BREAK) : EXIT_NORMAL;
        if (!copy(s, c, r, begin, tail, clean, pending)) return false;
        if (begin > r->body_end) r->body_end = begin, r->normal_tail = tail;
    }
    /* K52: when every handler of a nested try leaves the suite, the table has
     * no entry of this finally in front of the normal cleanup copy. The copy
     * then follows the nested try's own protected range. */
    for (size_t i = 0; !legacy && !override && !r->body_end && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
        && i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!spend(s)) return false;
        if (e->target == dispatch || !py_cleanup_nested_protection(s, c, r, e)) continue;
        uint32_t candidate = e->end, tail;
        if (candidate < dispatch && ops[candidate].id == OP(NOP)) ++candidate;
        if (!py_cleanup_match_suite(s, c, clean, r->cleanup_end, candidate, dispatch, &tail) || tail >= dispatch
            || ops[tail].id == OP(RETURN_VALUE) || jump(ops + tail)) continue;
        if (!copy(s, c, r, e->end, tail, clean, EXIT_NORMAL)) return false;
        r->body_end = e->end, r->normal_tail = tail;
    }
    if (!r->body_end) return false;
    if (!r->exception_only && r->normal_tail > r->body_end && stop > clean && py_k92_none_tail(s, c, r->normal_tail)) /* K92 */
    {
        py_reason(c->result, ops + r->normal_tail, "3.9 finally copy ends in an explicit return None of the protected body");
        return false;
    }
    /* Optimized empty paths can leave a protected conditional directly for
     * another cleanup copy. Prove that entrance from the branch itself;
     * spelling equality alone is never enough to discover a copy. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target != dispatch || e->lasti || e->depth != r->depth) continue;
        for (uint32_t pc = e->first; pc < e->end; pc++)
        {
            if (!spend(s)) return false;
            if (!(ops[pc].flags & PY_JUMP) || ops[pc].target < r->body_first || ops[pc].target >= dispatch) continue;
            uint32_t begin = ops[pc].target, candidate = begin;
            bool covered = false;
            for (size_t j = 0; j < c->exception_count; j++)
                if (c->exceptions[j].target == dispatch && begin >= c->exceptions[j].first && begin < c->exceptions[j].end) covered = true;
            for (cleanup_copy *m = r->copies; m; m = m->next) if (begin >= m->first && begin < m->end) covered = true;
            if (covered) continue;
            if (ops[candidate].id == OP(NOP)) ++candidate;
            uint32_t tail;
            if (override || !py_cleanup_match_suite(s, c, clean, r->cleanup_end, candidate, dispatch, &tail)) return false;
            if (!copy(s, c, r, begin, tail, clean, EXIT_NORMAL)) return false;
            if (begin > r->body_end) r->body_end = begin, r->normal_tail = tail;
        }
    }
    /* A return from an inner handler region can bypass the outer table's
     * protected ranges. Its unwind epilogue must be covered by this finally
     * before its exit is allowed to supply another cleanup copy. */
    for (size_t i = 0; !override && i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target == dispatch || !py_cleanup_nested_protection(s, c, r, e)) continue;
        uint32_t begin = e->end, candidate = begin, tail;
        if (candidate < dispatch && ops[candidate].id == OP(NOP)) ++candidate;
        if (!py_cleanup_match_suite(s, c, clean, r->cleanup_end, candidate, dispatch, &tail)
            || tail >= dispatch || ops[tail].id != OP(RETURN_VALUE)) continue;
        if (!copy(s, c, r, begin, tail, clean, EXIT_RETURN)) return false;
        if (begin > r->body_end) r->body_end = begin, r->normal_tail = tail;
    }
    for (uint32_t pc = r->body_first; pc < r->body_end; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = ops + pc;
        if (c->exc_skip[pc] || (p->flags & (PY_GEN_SKIP | PY_JUMP)) || p->id == OP(NOP)
            || p->id == OP(LOAD_CONST) || p->id == OP(RETURN_VALUE) || (p->flags & PY_SETUP)
            || p->id == OP(POP_BLOCK) || p->id == OP(POP_EXCEPT) || p->id == OP(RERAISE)
            || p->id == OP(POP_TOP) || p->id == OP(SWAP) || p->id == OP(COPY)) continue;
        bool protected = false;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!spend(s)) return false;
            if (pc >= c->exceptions[i].first && pc < c->exceptions[i].end) protected = true;
        }
        if (!protected)
        {
            py_reason(c->result, p, "finally suite crosses an unprotected effectful continuation");
            return false;
        }
    }
    if (!legacy && !py_k86_unwind_marker(s, c, r)) return false; /* K86 */
    r->after = r->exception_only ? (r->body_end < dispatch ? r->body_end : r->handler_end) : r->normal_tail;
    if (r->body_end < c->norm.count && ops[r->body_end].id == OP(NOP)
        && r->normal_tail + 1 < c->norm.count && ops[r->normal_tail].id == OP(LOAD_CONST)
        && !none_at(s, c, r->normal_tail) && ops[r->normal_tail + 1].id == OP(RETURN_VALUE))
        r->return_constant = true, r->after = r->normal_tail + 2;
    if (!py_k86_copy_return(s, c, r)) return false; /* K86 */
    if (!r->exception_only && r->after < c->norm.count && jump(ops + r->after) && ops[r->after].target > dispatch)
    {
        claim(c, r->after, r->after + 1);
        r->after = ops[r->after].target;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!legacy && e->target == unwind && e->depth == r->depth + 1 && e->lasti
            && e->first >= dispatch
            && (e->end <= terminal + 1 || (e->first >= terminal && e->end <= unwind))) c->exception_claimed[i] = 1;
    }
    claim(c, dispatch, clean);
    for (uint32_t pc = clean; pc < stop; pc++) c->owners[pc] = PY_NO_INDEX;
    if (terminal_raise) c->owners[stop] = PY_NO_INDEX;
    else claim(c, stop, terminal + 1);
    if (!legacy) claim(c, unwind, unwind + 3);
    if (legacy) claim(c, setup, setup + 1);
    return record(s, c, r, clean, terminal_raise ? stop + 1 : stop, clean, EXIT_EXCEPTION);
}
bool py_cleanup_graph_register(py_source *s, py_code *c, uint32_t body_first, uint32_t normal,
    uint32_t normal_end, uint32_t dispatch, uint32_t unwind)
{
    struct py_cleanup_region *r = region(s, c);
    if (!r) return false;
    bool legacy = c->view.mode == XXBYTE_PYTHON_MODE(3, 10) || py_k92_graph39(c); /* K92 */
    r->first = body_first;
    if (legacy) --r->first;
    else if (body_first && c->norm.ops[body_first - 1].id == OP(NOP)) --r->first;
    r->body_first = body_first; r->body_end = normal;
    if (legacy) --r->body_end;
    r->dispatch = dispatch; r->unwind = legacy ? 0 : unwind; r->handler_end = legacy ? unwind : unwind + 3;
    r->cleanup_first = normal; r->cleanup_end = normal_end;
    r->normal_tail = r->after = normal_end;
    if (normal_end < c->norm.count && jump(c->norm.ops + normal_end)
        && c->norm.ops[normal_end].target == r->handler_end)
    {
        r->after = r->handler_end;
        claim(c, normal_end, normal_end + 1);
    }
    r->graph_source = true;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target == dispatch && !e->lasti) r->depth = e->depth, c->exception_claimed[i] = 1;
        if (e->target == unwind && e->lasti && e->first >= dispatch && e->end <= unwind) c->exception_claimed[i] = 1;
    }
    claim(c, normal, normal_end);
    claim(c, dispatch, r->handler_end);
    if (legacy) claim(c, r->first, r->first + 1), claim(c, r->body_end, normal);
    return record(s, c, r, normal, normal_end, normal, EXIT_NORMAL)
        && record(s, c, r, dispatch + (legacy ? 0u : 1u), unwind, normal, EXIT_EXCEPTION);
}

static bool dead_finally_seq(const py_op *ops, uint32_t a, uint32_t b, uint32_t len)
{
    for (uint32_t k = 0; k < len; k++)
    {
        const py_op *x = ops + a + k, *y = ops + b + k;
        if (x->id != y->id || x->arg != y->arg
            || (x->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_STOP | PY_GEN_SKIP | PY_GEN_EXPR))) return false;
    }
    return true;
}
/* 3.11-3.13: a try suite whose bytecode cannot raise has no exception table
 * entry targeting its handler copy. The copy is still emitted in front of
 * the unwind block. Recover the cleanup region from the handler copy and
 * the compiler's normal-path copy of the same final suite. */
static bool dead_finally_region(py_source *s, py_code *c, uint32_t dispatch)
{
    const py_op *ops = c->norm.ops;
    uint32_t clean = dispatch + 1, terminal = PY_NO_INDEX;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || clean >= c->norm.count || py_cleanup_target(c, dispatch) || py_star_dispatch(c, dispatch)) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!e->lasti && e->target == dispatch) return false;
    }
    if (ops[clean].id == OP(POP_TOP)) return false;
    for (uint32_t t = clean; t < c->norm.count; t++)
    {
        if (!spend(s)) return false;
        const py_op *q = ops + t;
        if (q->id == OP(RERAISE) && !q->arg) { terminal = t; break; }
        if (q->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_STOP | PY_GEN_SKIP | PY_GEN_EXPR)) return false;
        if (q->id == OP(PUSH_EXC_INFO) || q->id == OP(CHECK_EXC_MATCH) || q->id == OP(POP_EXCEPT)
            || q->id == OP(COPY) || q->id == OP(RERAISE)) return false;
        if (t - clean > 256) return false;
    }
    if (terminal == PY_NO_INDEX) return false;
    uint32_t unwind = PY_NO_INDEX, hdepth = PY_NO_INDEX;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!spend(s)) return false;
        if (!e->lasti || e->first != dispatch || e->depth == 0) continue;
        if (!(e->end == terminal || e->end == e->target)) continue;
        uint32_t t = e->target;
        if (t + 3 > c->norm.count || ops[t].id != OP(COPY) || ops[t].arg != 3
            || ops[t + 1].id != OP(POP_EXCEPT) || ops[t + 2].id != OP(RERAISE) || ops[t + 2].arg != 1) continue;
        unwind = t;
        hdepth = e->depth - 1;
        break;
    }
    if (unwind == PY_NO_INDEX) return false;
    uint32_t start = 0;
    while (start < dispatch && (ops[start].id == OP(RESUME) || ops[start].id == OP(MAKE_CELL)
        || ops[start].id == OP(COPY_FREE_VARS))) ++start;
    if (start >= dispatch || ops[start].id != OP(NOP)) return false;
    uint32_t first = start, body_first = start + 1;
    uint32_t body_end = PY_NO_INDEX, normal_tail = PY_NO_INDEX, after = PY_NO_INDEX;
    uint32_t copy_start = PY_NO_INDEX;
    bool return_constant = false;
    uint32_t len = terminal - clean;
    if (len)
    {
        for (uint32_t cand = dispatch; cand-- > body_first;)
        {
            if (!spend(s)) return false;
            if (cand + len > dispatch) continue;
            if (!dead_finally_seq(ops, cand, clean, len)) continue;
            uint32_t tail = cand + len;
            if (tail >= c->norm.count) continue;
            bool valid = false;
            if (jump(ops + tail) && ops[tail].target > dispatch && ops[tail].target <= c->norm.count) valid = true;
            else if (tail + 1 < c->norm.count && ops[tail + 1].id == OP(RETURN_VALUE)
                && (ops[tail].id == OP(LOAD_CONST) || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && ops[tail].id == OP(LOAD_SMALL_INT))
                    || ops[tail].id == OP(LOAD_FAST))) valid = true;
            else if (ops[tail].id == OP(RETURN_VALUE) || ops[tail].id == OP(RETURN_CONST)) valid = true;
            if (!valid) continue;
            copy_start = cand;
            break;
        }
        if (copy_start == PY_NO_INDEX) return false;
        normal_tail = copy_start + len;
        body_end = copy_start;
        if (ops[normal_tail].id == OP(RETURN_CONST))
        {
                return_constant = true;
            after = normal_tail + 1;
        }
        else if (normal_tail + 1 < c->norm.count && ops[normal_tail + 1].id == OP(RETURN_VALUE)
            && (ops[normal_tail].id == OP(LOAD_CONST) || ops[normal_tail].id == OP(LOAD_SMALL_INT) || ops[normal_tail].id == OP(LOAD_FAST)))
        {
            return_constant = (ops[normal_tail].id == OP(LOAD_CONST) || ops[normal_tail].id == OP(LOAD_SMALL_INT)) && !none_at(s, c, normal_tail);
            after = return_constant ? normal_tail + 2 : normal_tail;
            if (return_constant && body_end > body_first && ops[body_end - 1].id == OP(NOP)) --body_end;
        }
        else if (jump(ops + normal_tail) && ops[normal_tail].target > dispatch)
        {
            after = ops[normal_tail].target;
        }
        else
        {
            after = normal_tail;
        }
    }
    else
    {
        body_end = body_first + 1;
        if (body_end > dispatch || ops[body_first].id != OP(NOP)) return false;
        normal_tail = body_end;
        if (normal_tail >= dispatch) return false;
        if (normal_tail + 1 < c->norm.count && ops[normal_tail + 1].id == OP(RETURN_VALUE)
            && (ops[normal_tail].id == OP(LOAD_CONST) || ops[normal_tail].id == OP(LOAD_SMALL_INT))
            && !none_at(s, c, normal_tail))
        {
            return_constant = true;
            body_end = body_first;
            after = normal_tail + 2;
        }
        else if (ops[normal_tail].raw.id == OP(RETURN_CONST) && normal_tail + 1 < c->norm.count
            && ops[normal_tail].id == OP(LOAD_CONST) && ops[normal_tail + 1].id == OP(RETURN_VALUE))
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[normal_tail].arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind != XXBYTE_PYTHON_OBJECT_NONE)
            {
                return_constant = true;
                body_end = body_first;
            }
            after = normal_tail + 2; /* consume the implicit return None after an empty finally */
        }
        else if (jump(ops + normal_tail) && ops[normal_tail].target > dispatch && ops[normal_tail].target <= c->norm.count)
            after = ops[normal_tail].target;
        else
            after = normal_tail;
    }
    if (after == PY_NO_INDEX || after > c->norm.count) return false;
    struct py_cleanup_region *r = region(s, c);
    if (!r) return false;
    r->first = first;
    r->body_first = body_first;
    r->body_end = body_end;
    r->dispatch = dispatch;
    r->unwind = unwind;
    r->handler_end = unwind + 3;
    r->cleanup_first = clean;
    r->cleanup_end = terminal;
    r->depth = hdepth;
    r->normal_tail = normal_tail;
    r->after = after;
    r->return_constant = return_constant;
    r->empty_finally = len == 0;
    if (len && !copy(s, c, r, copy_start, normal_tail, clean, EXIT_NORMAL)) return false;
    claim(c, dispatch, clean);
    for (uint32_t pc = clean; pc < terminal; pc++) c->owners[pc] = PY_NO_INDEX;
    claim(c, terminal, terminal + 1);
    claim(c, unwind, unwind + 3);
    if (jump(ops + normal_tail) && ops[normal_tail].target > dispatch) claim(c, normal_tail, normal_tail + 1);
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target == unwind && e->depth == r->depth + 1 && e->lasti
            && e->first >= dispatch && e->end <= unwind) c->exception_claimed[i] = 1;
    }
    return true;
}
bool py_cleanup_prepare(py_source *s, py_code *c)
{
    if (!py_legacy_cleanup_prepare(s, c)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return false;
        uint32_t id = c->norm.ops[pc].id;
        if (py_legacy_cleanup_setup(&c->norm, pc)) continue;
        if ((id == OP(BEFORE_WITH) || id == OP(SETUP_WITH) || id == OP(BEFORE_ASYNC_WITH)) && !with_region(s, c, pc))
        {
            py_reason(c->result, c->norm.ops + pc, "context manager acquisition, suppression or cleanup copies are not proven");
            return false;
        }
    }
    for (struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        if (r->with)
            for (uint32_t pc = 1; pc + 2 < c->norm.count; pc++)
                if (c->norm.ops[pc].id == OP(RETURN_VALUE) && none_at(s, c, pc - 1)
                    && none_at(s, c, pc + 1) && c->norm.ops[pc + 2].id == OP(RETURN_VALUE)
                    && !py_cleanup_ordinary_returns(s, c, pc))
                {
                    py_reason(c->result, c->norm.ops + pc, "adjacent context-manager return copies require additional exit provenance");
                    return false;
                }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!spend(s)) return false;
        if (e->lasti || py_cleanup_target(c, e->target) || py_legacy_cleanup_target(&c->norm, e->target)) continue;
        uint32_t setup = PY_NO_INDEX;
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11))
        {
            for (uint32_t pc = 0; pc < e->first; pc++)
                if (c->norm.ops[pc].id == OP(SETUP_FINALLY) && c->norm.ops[pc].target == e->target) setup = pc;
            if (setup == PY_NO_INDEX) continue;
            if (py_k92_binding_entry(s, c, setup, e->target)) continue; /* K92 */
        }
        else if (c->norm.ops[e->target].id != OP(PUSH_EXC_INFO)) continue;
        if (!finally_region(s, c, e->target, setup))
        {
            py_reason(c->result, c->norm.ops + e->target, "finally copy effects, execution count or pending exit are not proven");
            return false;
        }
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return false;
        if (c->norm.ops[pc].id != OP(PUSH_EXC_INFO)) continue;
        if (dead_finally_region(s, c, pc)) continue;
    }
    return nesting(s, c) && prologues(s, c);
}
static void part(py_code *out, const py_code *in)
{
    *out = *in;
    out->first = out->last = NULL;
    out->seen_return = false;
    out->return_value = NULL;
}
static bool trim_normal_return(py_source *s, py_code *c, py_stmt **first, uint32_t origin)
{
    py_stmt **link = first;
    while (*link && (*link)->next)
    {
        if (!spend(s)) return false;
        link = &(*link)->next;
    }
    py_stmt *tail = *link;
    if (tail && tail->kind == PS_RETURN && tail->a && tail->a->kind == PE_CONST
        && tail->a->first_op == origin && none_at(s, c, origin)) *link = NULL;
    return true;
}
static bool legacy_else(py_source *s, py_stmt *first, unsigned depth)
{
    if (depth > 64) return true;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!spend(s)) return true;
        if (st->kind == PS_TRY)
            for (py_stmt *node = st->orelse; node; node = node->next)
            {
                xxbyte_python_object_desc d;
                if (!spend(s) || node->kind != PS_RETURN || !node->a || node->a->kind != PE_CONST
                    || xxbyte_python_object_info(s->file, node->a->object, &d) != XXBYTE_STATUS_OK
                    || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return true;
            }
        if (legacy_else(s, st->body, depth + 1) || legacy_else(s, st->orelse, depth + 1)) return true;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (legacy_else(s, h->body, depth + 1)) return true;
    }
    return false;
}
int py_cleanup_region(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_expr **outer, size_t *outer_top, py_loop *loop, unsigned depth, uint32_t *after)
{
    struct py_cleanup_region *r;
    for (r = c->cleanups; r && (r->active || r->first != first); r = r->next) {}
    if (!r) return 0;
    if (depth > 64 || *outer_top != (r->with ? 1u : 0u) || r->body_end > end) goto refuse;
    if (r->graph_pending && !r->graph_tail)
    {
        py_reason(c->result, c->norm.ops + first, "pending-return finally graph is not a forward conditional cleanup suite");
        goto refuse;
    }
    r->active = true;
    py_expr *manager = r->with ? outer[0] : NULL, *binding = r->with ? py_new_expr(s, PE_UNPACK) : NULL;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    py_code body;
    size_t top = r->with ? 1 : 0;
    if ((r->with && !binding) || !stack) goto refuse;
    part(&body, c);
    /* A fused 3.14 acquisition retains both __exit__ and its receiver
     * below the suite. Include both slots in nested unwind depths. */
    if (r->with) body.expression_base += py314_with_fused(c->norm.ops + r->first) ? 2u : 1u;
    ++body.suspension_level;
    if (r->with) stack[0] = binding;
    uint32_t begin = r->body_first;
    if (begin > r->first && c->norm.ops[r->first].id == OP(NOP))
    {
        bool region_try = false;
        for (const py_try_region *tr = c->tries; tr; tr = tr->next)
            if (tr->first == r->first) { region_try = true; break; }
        if (region_try) begin = r->first;
    }
    if (r->with && c->norm.ops[begin].id == OP(POP_TOP))
    {
        claim(c, begin, begin + 1);
        ++begin;
        top = 0;
        binding = NULL;
    }
    if (r->with && loop && loop->form == 1)
        for (const cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (!spend(s)) goto refuse;
            const py_op *ops = c->norm.ops;
            if (m->first && m->first > begin && ops[m->first - 1].id == OP(NOP)
                && m->end + 2 < r->body_end && ops[m->end].id == OP(POP_TOP)
                && none_at(s, c, m->end + 1) && ops[m->end + 2].id == OP(RETURN_VALUE))
            {
                /* The compiler's pending exit already emits this marker.
                 * Printing it as pass adds a second protected NOP. The
                 * original return remains explicit; an optimized terminal
                 * break has the same compiler stream at this point. */
                claim(c, m->first - 1, m->first);
            }
        }
    if (!py_recover_range(s, &body, index, begin, r->body_end, stack, &top, loop, depth + 1)) goto refuse;
    if (r->with && loop && body.first && body.first == body.last && body.first->kind == PS_PASS
        && begin + 1 == r->body_end && c->norm.ops[begin].id == OP(NOP)
        && py_cleanup_shared_backedge(s, c, r->first, r->normal_tail, r->after))
    {
        bool protected_marker = false;
        for (size_t i = 0; i < c->exception_count; ++i)
        {
            if (!spend(s)) goto refuse;
            const py_exception *e = c->exceptions + i;
            if (e->target == r->dispatch && e->first <= begin && begin < e->end) protected_marker = true;
        }
        if (protected_marker) body.first->kind = PS_CONTINUE;
    }
    /* F1: the 3.10 compiler ends the normal exit of a with statement with a
     * relative jump to the join. A normal exit that jumps back to the loop
     * header itself is the unwinding of a `continue` that ends the body; the
     * NOP before the exit is that statement's line marker, not a pass. */
    else if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && r->with && !r->asynchronous && loop && body.last
        && body.last != body.first && body.last->kind == PS_PASS && r->body_end > begin + 1
        && c->norm.ops[r->body_end - 1].id == OP(NOP) && r->normal_tail < c->norm.count
        && (c->norm.ops[r->normal_tail].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
        && c->norm.ops[r->normal_tail].target == loop->header && r->normal_tail > loop->header
        && py_cleanup_shared_backedge(s, c, r->first, r->normal_tail, r->after))
    {
        bool protected_marker = false;
        for (size_t i = 0; i < c->exception_count; ++i)
        {
            if (!spend(s)) goto refuse;
            const py_exception *e = c->exceptions + i;
            if (e->target == r->dispatch && e->first <= r->body_end - 1 && r->body_end - 1 < e->end) protected_marker = true;
        }
        if (protected_marker) body.last->kind = PS_CONTINUE;
    }
    /* F1 finish: from 3.11 a jump of a with body that leaves the body
     * jumps to the marker that ends it (the trailing statement's line
     * marker) when there is one: a jump that skips an unprotected marker
     * nothing enters, straight to the with exit, is not compiler output.
     * Printed, the marker lands inside the jumping statement and the code
     * differs. (Lines alone cannot tell: `with a as obj.value: pass` and the
     * exit marker of a loop that ends the body are unprotected and entered by
     * nothing in compiler output.) */
    if (r->with && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && r->body_end > begin + 1 && r->body_end <= c->norm.count
        && c->norm.ops[r->body_end - 1].id == OP(NOP) && !(c->norm.ops[r->body_end - 1].flags & PY_GEN_SKIP)
        && r->dispatch < c->norm.count)
    {
        uint32_t marker = r->body_end - 1;
        const py_op *before = c->norm.ops + marker - 1;
        bool covered = false, entered = false, skipped = false;
        for (size_t i = 0; i < c->exception_count && !covered; ++i)
        {
            if (!spend(s)) goto refuse;
            const py_exception *e = c->exceptions + i;
            covered = e->target == r->dispatch && e->first <= marker && marker < e->end;
        }
        for (uint32_t j = 0; !covered && !entered && j < c->norm.count; ++j)
        {
            const py_op *q = c->norm.ops + j;
            if (!(q->flags & (PY_JUMP | PY_SETUP))) continue;
            if (!spend(s)) goto refuse;
            entered = q->target == marker;
            if (j >= begin && j < marker && q->target == r->body_end) skipped = true;
        }
        if (!covered && !entered && skipped && !(before->flags & PY_STOP)
            && (before->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP)
        {
            py_reason(c->result, c->norm.ops + marker, "with body ends in an unprotected line marker that no jump enters");
            goto refuse;
        }
    }
    /* F1: from 3.11 a statement without code that ends a try/finally body
     * (`pass`, or a `continue` whose unwinding is the finally copy that
     * follows) leaves its line marker between the protected range and the
     * normal finally copy. A `pass` that starts the finally suite also starts
     * the handler copy, so that form is left to the existing rules. */
    if (!r->with && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && !r->return_constant && !r->graph_pending && !top
        && r->body_end > begin && r->body_end < r->normal_tail && r->normal_tail < c->norm.count
        && c->norm.ops[r->body_end].id == OP(NOP) && !(c->norm.ops[r->body_end].flags & PY_GEN_SKIP)
        && r->dispatch < c->norm.count)
    {
        uint32_t copy = r->dispatch;
        bool marker = true;
        if (c->norm.ops[copy].id == OP(PUSH_EXC_INFO) && copy + 1 < c->norm.count) ++copy;
        if (c->norm.ops[copy].id == OP(NOP)) marker = false;
        /* F1 finish: a body that is one try statement without finally is
         * printed fused with this finally. A marker on a later line there
         * is the exit of that try (its line edited, or a one-line `try:`
         * followed by `pass`, which compiles to the same code); a printed
         * pass would split the statement and add the inner try's marker. */
        if (body.first && body.first == body.last && body.first->kind == PS_TRY && !body.first->finalbody
            && (body.first->flags & 1)) marker = false;
        for (size_t i = 0; marker && i < c->exception_count; ++i)
        {
            if (!spend(s)) goto refuse;
            const py_exception *e = c->exceptions + i;
            if (e->target == r->dispatch && e->first <= r->body_end && r->body_end < e->end) marker = false;
        }
        if (marker)
        {
            int later = py_f1_later_line(s, c, begin, r->body_end);
            /* F1 finish: a return or break of the body leaves its finally
             * copy inside the range; those lines are not body lines. */
            if (!later) later = py_f1_later_body_line(s, c, begin, r->body_end, copy);
            /* K86: the compiler keeps no line-less POP_BLOCK; the structure tells a statement where lines cannot. */
            if (!later) later = py_k86_marker_pass(s, c, begin, r->body_end, body.last);
            uint32_t exit_jump = PY_NO_INDEX;
            if (later > 0 && loop && r->after < r->dispatch)
                for (uint32_t pc = r->after; pc < r->dispatch; pc++)
                {
                    if (!spend(s)) goto refuse;
                    const py_op *q = c->norm.ops + pc;
                    if ((q->flags & (PY_JUMP | PY_COND)) != PY_JUMP || q->id != OP(JUMP_FORWARD)
                        || q->target != loop->exit || pc <= r->after) continue;
                    bool cleanup_only = true;
                    for (uint32_t j = r->after; j < pc && cleanup_only; j++)
                    {
                        if (!spend(s)) goto refuse;
                        cleanup_only = c->exc_skip[j] != 0;
                    }
                    if (cleanup_only) { exit_jump = pc; break; }
                }
            if (later < 0) goto refuse;
            if (later)
            {
                if (exit_jump != PY_NO_INDEX)
                {
                    if (!py_add_stmt(s, &body, PS_BREAK, NULL, NULL)) goto refuse;
                    c->exc_skip[exit_jump] = 1;
                    c->owners[exit_jump] = body.last->identity;
                    c->edges[exit_jump] = (py_edge_annotation){PY_EDGE_NONE, PY_NO_INDEX, PY_NO_INDEX};
                }
                else if (!py_add_stmt(s, &body, PS_PASS, NULL, NULL)) goto refuse;
            }
        }
    }
    /* F1: the same marker inside the protected range is not compiler output
     * (the compiler ends the range before it); printing it as pass would
     * move it out of the range. */
    else if (!r->with && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && body.last && body.last != body.first
        && body.last->kind == PS_PASS && r->body_end > begin + 1 && c->norm.ops[r->body_end - 1].id == OP(NOP)
        && !(c->norm.ops[r->body_end - 1].flags & PY_GEN_SKIP))
    {
        bool inside = false;
        for (size_t i = 0; i < c->exception_count; ++i)
        {
            if (!spend(s)) goto refuse;
            const py_exception *e = c->exceptions + i;
            if (e->target == r->dispatch && e->first <= r->body_end - 1 && r->body_end - 1 < e->end) inside = true;
        }
        int later = inside ? py_f1_later_line(s, c, begin, r->body_end - 1) : 0;
        if (later < 0) goto refuse;
        if (later)
        {
            py_reason(c->result, c->norm.ops + r->body_end - 1, "try/finally body ends in a protected line marker the compiler leaves unprotected");
            goto refuse;
        }
    }
    if (!r->with && c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && !r->return_constant && !r->graph_pending && !top
        && !(body.last && body.last->kind == PS_PASS))
    {
        int marker = py_f1_finally_pass(s, c, begin, r->body_end, r->dispatch); /* F1: a pass that joins the arms before the finally copy */
        if (!marker) marker = py_k86_finally_join310(s, c, begin, r->body_end); /* K86 */
        if (marker == 2) py_reason(c->result, c->norm.ops + first, "try/finally body has no line to tell a trailing pass at its join");
        if (marker < 0 || marker == 2 || (marker && !py_add_stmt(s, &body, PS_PASS, NULL, NULL))) goto refuse;
    }
    if (r->return_constant)
    {
        if (top || !py_recover_range(s, &body, index, r->normal_tail, r->normal_tail + 2, stack, &top, loop, depth + 1) || top) goto refuse;
    }
    if (r->graph_pending && top != 1) goto refuse;
    if (top)
    {
        if (r->graph_pending) c->exc_skip[r->normal_tail] = 0;
        uint32_t return_at = r->normal_tail;
        if (!r->graph_pending && return_at < c->norm.count && c->norm.ops[return_at].id != OP(RETURN_VALUE))
        {
            for (const struct py_cleanup_region *outer = c->cleanups; outer; outer = outer->next)
            {
                if (outer == r) continue;
                for (const cleanup_copy *m = outer->copies; m; m = m->next)
                    if (m->first == return_at && m->end < c->norm.count
                        && c->norm.ops[m->end].id == OP(RETURN_VALUE))
                        return_at = m->end;
            }
        }
        if (top != 1 || c->norm.ops[return_at].id != OP(RETURN_VALUE)
            || !py_recover_range(s, &body, index, return_at, return_at + 1, stack, &top, loop, depth + 1) || top) goto refuse;
        if (!r->with) r->after = r->graph_pending ? r->handler_end : return_at + 1;
        else if (r->async_return_copy) r->after = return_at + 1;
    }
    if (!r->with && !r->exception_only && loop && py_exception_loop_latch(c, loop, r->normal_tail)) r->after = r->normal_tail + 1;
    if (!r->with && !r->exception_only && body.first && body.first->kind == PS_TRY && none_at(s, c, r->normal_tail))
    {
        for (cleanup_copy *m = r->copies; m; m = m->next)
            if (m->pending != EXIT_EXCEPTION && none_at(s, c, m->end))
                if (!trim_normal_return(s, c, &body.first->orelse, m->end)
                    || !trim_normal_return(s, c, &body.first, m->end)) goto refuse;
        if (!trim_normal_return(s, c, &body.first->orelse, r->normal_tail)
            || !trim_normal_return(s, c, &body.first, r->normal_tail)) goto refuse;
        body.last = NULL;
        for (py_stmt *node = body.first; node; node = node->next) body.last = node;
        body.seen_return = false;
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) && body.first && body.first->orelse)
        {
            py_reason(c->result, c->norm.ops + first, "legacy else/finally continuation requires additional exit provenance");
            goto refuse;
        }
    }
    if (!r->with && c->view.mode < XXBYTE_PYTHON_MODE(3, 11) && legacy_else(s, body.first, 0)
        && !py_k87_finally_else(s, c, body.first)) /* K87 */
    {
        py_reason(c->result, c->norm.ops + first, "legacy else/finally continuation requires additional exit provenance");
        goto refuse;
    }
    if (binding && !binding->a) goto refuse;
    py_stmt *st = (py_stmt *)xdc_arena_alloc(&s->arena, sizeof(*st));
    if (!st) goto refuse;
    memset(st, 0, sizeof(*st));
    st->kind = r->with ? PS_WITH : PS_FINALLY;
    st->identity = ++s->next_value;
    st->a = manager;
    st->b = binding;
    st->body = body.first;
    if (!py_table_region_cleanup(s, c, st, r, body.first)) goto refuse;
    if (!r->with)
    {
        /* A nested protected suite in the normal copy of this finally is
         * emitted a second time in the exceptional copy, which supplies the
         * source AST. Its normal-path handler and unwind are duplicate
         * compiler machinery of the same statement. */
        for (const py_try_region *tr = c->tries; tr; tr = tr->next)
            if (tr->dispatch >= r->body_end && tr->dispatch < r->dispatch && tr->after <= r->dispatch
                && tr->first >= r->body_end && tr->first < r->normal_tail)
                for (uint32_t pc = tr->dispatch; pc < tr->after; pc++)
                {
                    if (!spend(s)) goto refuse;
                    c->exc_skip[pc] = 1;
                    c->owners[pc] = st->identity;
                }
    }
    if (!r->with)
    {
        py_code cleanup;
        part(&cleanup, c);
        cleanup.expression_base = c->expression_base + 1;
        ++cleanup.suspension_level;
        top = 0;
        if (r->graph_source)
            for (uint32_t pc = r->cleanup_first; pc < r->cleanup_end; pc++) c->exc_skip[pc] = 0;
        if (r->graph_tail)
        {
            if (!py_tail_cleanup_suite(s, &cleanup, index, r->cleanup_first, r->cleanup_end, loop, depth + 1)) goto refuse;
        }
        else if (!py_recover_range(s, &cleanup, index, r->cleanup_first, r->cleanup_end, stack, &top, loop, depth + 1)) goto refuse;
        if (r->graph_source && !py_cleanup_graph_trim(s, c, &cleanup.first, 0, false)) goto refuse;
        if (r->cleanup_return != PY_NO_INDEX)
        {
            c->exc_skip[r->cleanup_return] = 0;
            if (!py_recover_range(s, &cleanup, index, r->cleanup_return, r->cleanup_return + 1, stack, &top, loop, depth + 1)) goto refuse;
            c->exc_skip[r->cleanup_return] = 1;
            c->seen_return = true;
        }
        if (top) goto refuse;
        st->orelse = cleanup.first;
        if (body.first && body.first == body.last && body.first->kind == PS_TRY && !body.first->finalbody
            && cleanup.first /* K87: an empty final suite (finally: pass) keeps its own try statement */
            && (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || (body.first->flags & 0x11)))
        {
            st->kind = PS_TRY;
            st->flags = body.first->flags & 2u;
            st->body = body.first->body;
            st->handlers = body.first->handlers;
            st->orelse = body.first->orelse;
            st->finalbody = cleanup.first;
        }
        py_k87_keep_owners(s, c, r->cleanup_first, r->cleanup_end); /* K87 */
        for (uint32_t pc = r->cleanup_first; pc < r->cleanup_end; pc++) c->exc_skip[pc] = 1;
        for (cleanup_copy *m = r->copies; m; m = m->next)
            for (uint32_t pc = m->first; pc < m->end; pc++)
                if (m->pending == EXIT_EXCEPTION)
                {
                    if (!c->owners[pc] || c->owners[pc] == PY_NO_INDEX) c->owners[pc] = st->identity;
                }
                else c->owners[pc] = st->identity;
    }
    st->flags |= r->with ? (r->asynchronous ? 1u : 0u)
        : (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && r->first == r->body_first
            && c->norm.ops[r->first].id != OP(NOP) ? 1u : 0u);
    if (!r->with && r->return_constant) st->flags |= PY_DEFERRED_RETURN_CONST;
    if (!py_cleanup_group_header(s, c, r, st)) goto refuse;
    if (c->last) c->last->next = st;
    else c->first = st;
    c->last = st;
    bool enclosing_active = false;
    if (r->with)
        for (const struct py_cleanup_region *outer = c->cleanups; outer; outer = outer->next)
            if (outer != r && outer->active && r->first >= outer->body_first && r->first < outer->body_end)
                enclosing_active = true;
    if (body.seen_return && (!r->with || enclosing_active)) c->seen_return = true;
    if (!r->with && !r->exception_only && body.seen_return && r->after == r->normal_tail && none_at(s, c, r->normal_tail)
        && r->normal_tail + 1 < c->norm.count && c->norm.ops[r->normal_tail + 1].id == OP(RETURN_VALUE))
    {
        claim(c, r->normal_tail, r->normal_tail + 2);
        r->after += 2;
    }
    c->owners[first] = st->identity;
    for (uint32_t pc = first; pc < r->body_first; pc++) c->owners[pc] = st->identity;
    if (r->return_constant && r->body_end < c->norm.count && c->norm.ops[r->body_end].id == OP(NOP))
        c->owners[r->body_end] = st->identity;
    if (r->empty_finally && r->normal_tail < c->norm.count && c->norm.ops[r->normal_tail].id == OP(NOP))
        c->owners[r->normal_tail] = st->identity;
    if (r->empty_finally && r->after == r->normal_tail + 2 && r->normal_tail + 1 < c->norm.count
        && c->norm.ops[r->normal_tail].raw.id == OP(RETURN_CONST))
    {
        c->owners[r->normal_tail] = st->identity;
        c->owners[r->normal_tail + 1] = st->identity;
    }
    if (r->asynchronous) claim(c, first + 1, r->body_first);
    /* In 3.9 the normal manager exit and suppression can both be the
     * enclosing for-loop latch. The suppression edge is implicit too: an
     * explicit continue would leave a second unreachable compiler latch. */
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 9) && r->with && loop && r->after < end
        && c->norm.ops[r->after].raw.id == OP(JUMP_ABSOLUTE) && c->norm.ops[r->after].target == loop->header
        && py_cleanup_shared_backedge(s, c, r->first, r->normal_tail, r->after))
    {
        c->owners[r->after] = st->identity;
        c->edges[r->after] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
        c->exc_skip[r->after] = 1;
        ++r->after;
    }
    if (!py314_with_loop_finish(s, c, r, st, loop, end)) goto refuse;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && !r->with && r->empty_finally
        && r->normal_tail < c->norm.count && r->after + 1 < c->norm.count
        && c->norm.ops[r->normal_tail].id == OP(JUMP_FORWARD)
        && c->norm.ops[r->normal_tail].target == r->after && none_at(s, c, r->after)
        && c->norm.ops[r->after + 1].id == OP(RETURN_VALUE))
    {
        /* A trailing `pass` after an empty finally keeps the compiler's jump
         * over the dead handler; without it the return is emitted directly. */
        if (!py_add_stmt(s, c, PS_PASS, NULL, NULL)) goto refuse;
        c->last->flags |= 4u;
        c->owners[r->normal_tail] = c->last->identity;
        c->edges[r->normal_tail] = (py_edge_annotation){PY_EDGE_NONE, PY_NO_INDEX, PY_NO_INDEX};
    }
    *outer_top = 0;
    *after = r->after;
    r->recovered = true;
    r->active = false;
    return 1;
refuse:
    r->active = false;
    py_reason(c->result, c->norm.ops + first, "cleanup suite or pending exit is not representable");
    return -1;
}
