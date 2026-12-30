/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_k97.h" /* K97 */
#include <string.h>
#include <stdio.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define UNPROVEN (UINT32_MAX - 1u)

typedef struct table_proof
{
    py_source *s;
    py_code *c;
    xdc_arena *temporary;
    py_exception *entries;
    size_t count;
    uint32_t *owner, *seen, *queue;
    uint32_t *raw_first, *raw_end;
    uint8_t *leaders, *empty;
} table_proof;
static bool table_integer(const uint8_t *bytes, size_t size, size_t *at, uint32_t *value)
{
    uint32_t out = 0;
    uint8_t byte;
    unsigned count = 0;
    do
    {
        if (*at >= size || ++count > 6 || out > (UINT32_MAX >> 6)) return false;
        byte = bytes[(*at)++]; out = (out << 6) | (byte & 63);
    } while (byte & 64);
    *value = out;
    return true;
}
static bool raw_boundaries(table_proof *t)
{
    size_t at = 0, bytes = t->c->view.exception_table_size;
    const uint8_t *data = t->c->view.exception_table;
    if (t->count > SIZE_MAX / sizeof(uint32_t)) return false;
    t->raw_first = xdc_arena_alloc(t->temporary, t->count * sizeof(*t->raw_first));
    t->raw_end = xdc_arena_alloc(t->temporary, t->count * sizeof(*t->raw_end));
    if (!t->raw_first || !t->raw_end) return false;
    for (size_t i = 0; i < t->count; i++)
    {
        uint32_t start, length, target, dl;
        if (!t->s->work) return false;
        --t->s->work;
        if (!table_integer(data, bytes, &at, &start) || !table_integer(data, bytes, &at, &length)
            || !table_integer(data, bytes, &at, &target) || !table_integer(data, bytes, &at, &dl)
            || start > UINT32_MAX / 2 || length > UINT32_MAX / 2 - start) return false;
        t->raw_first[i] = start * 2; t->raw_end[i] = (start + length) * 2;
    }
    return at == bytes;
}

static bool spend(table_proof *t)
{
    if (!t->s->work) return false;
    --t->s->work;
    return true;
}
static bool reject(table_proof *t, uint32_t pc, const char *reason)
{
    py_reason(t->c->result, pc < t->c->norm.count ? t->c->norm.ops + pc : NULL, reason);
    return false;
}
static bool same(const py_exception *a, const py_exception *b)
{
    return a->target == b->target && a->depth == b->depth && a->lasti == b->lasti;
}
static bool equal_owner(const table_proof *t, uint32_t a, uint32_t b)
{
    return (a == b && a != UNPROVEN) || (a < t->count && b < t->count && same(t->entries + a, t->entries + b));
}
static bool owner_mismatch(table_proof *t, uint32_t pc, uint32_t actual, uint32_t expected, uint32_t kind)
{
    char input[64], source[64], reason[240];
    if (actual < t->count)
        snprintf(input, sizeof(input), "%u/%u/%u", t->entries[actual].target, t->entries[actual].depth, t->entries[actual].lasti);
    else snprintf(input, sizeof(input), "none");
    if (expected < t->count)
        snprintf(source, sizeof(source), "%u/%u/%u", t->entries[expected].target, t->entries[expected].depth, t->entries[expected].lasti);
    else snprintf(source, sizeof(source), "%s", expected == PY_NO_INDEX ? "none" : "unproven");
    snprintf(reason, sizeof(reason), "exception table differs from the recovered source protection stack (input %s, source %s, node %u)", input, source, kind);
    return reject(t, pc, reason);
}
static bool wrapper(const table_proof *t, uint32_t owner)
{
    if (owner >= t->count) return false;
    const py_exception *e = t->entries + owner;
    const py_op *target = t->c->norm.ops + e->target;
    return t->c->norm.generator && t->c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)
        && target->raw.id == OP(CALL_INTRINSIC_1) && target->raw_arg == 3 && !e->depth && e->lasti;
}
static bool pop_test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)
        || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
/* The block optimizer drops an exception edge only when the entire block is
 * made of these release-specific non-raising edges. A silent instruction
 * inside a block containing an effect keeps that block's exact handler. */
static bool empty_op(const py_code *c, const py_op *p)
{
    if (p->flags & PY_GEN_SKIP)
        return (p->flags & PY314_FAST_PATH) && p->raw.id == OP(JUMP_BACKWARD);
    if (p->id == OP(NOP)) return true;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) return false;
    if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP) return true;
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && pop_test(p);
}
static bool unwind(const table_proof *t, uint32_t pc)
{
    const py_norm *n = &t->c->norm;
    return pc + 2 < n->count && n->ops[pc].id == OP(COPY) && n->ops[pc].arg == 3
        && n->ops[pc + 1].id == OP(POP_EXCEPT) && n->ops[pc + 2].id == OP(RERAISE)
        && n->ops[pc + 2].arg == 1 && n->ops[pc].raw.id == OP(COPY) && n->ops[pc].raw_arg == 3
        && n->ops[pc + 1].raw.id == OP(POP_EXCEPT) && !n->ops[pc + 1].raw_arg
        && n->ops[pc + 2].raw.id == OP(RERAISE) && n->ops[pc + 2].raw_arg == 1;
}
static bool raw_branch(const py_code *c, const py_op *p, uint32_t *target)
{
    if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) return false;
    uint64_t offset = p->raw.operands[0].value;
    *target = offset % 2 || offset / 2 >= c->norm.units ? UNPROVEN : c->norm.offsets[offset / 2];
    return true;
}
static bool raw_jump(const py_op *p)
{
    return p->raw.id == OP(JUMP_FORWARD) || p->raw.id == OP(JUMP_BACKWARD)
        || p->raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT) || p->raw.id == OP(JUMP_ABSOLUTE);
}
static bool raw_stop(const py_op *p)
{
    return p->raw.id == OP(RETURN_VALUE) || p->raw.id == OP(RETURN_CONST)
        || p->raw.id == OP(RERAISE) || p->raw.id == OP(RAISE_VARARGS);
}
static bool clear_name(const py_norm *n, uint32_t pop)
{
    if (pop + 3 >= n->count || n->ops[pop].raw.id != OP(POP_EXCEPT) || n->ops[pop + 1].raw.id != OP(LOAD_CONST)) return false;
    uint32_t store = n->ops[pop + 2].raw.id, del = n->ops[pop + 3].raw.id;
    return n->ops[pop + 2].raw_arg == n->ops[pop + 3].raw_arg
        && ((store == OP(STORE_FAST) && del == OP(DELETE_FAST)) || (store == OP(STORE_NAME) && del == OP(DELETE_NAME))
            || (store == OP(STORE_DEREF) && del == OP(DELETE_DEREF)) || (store == OP(STORE_GLOBAL) && del == OP(DELETE_GLOBAL)));
}
static bool nested(table_proof *t, uint32_t actual, uint32_t expected)
{
    for (unsigned depth = 0; actual != PY_NO_INDEX && depth < 64; depth++)
    {
        if (!spend(t)) return false;
        if (equal_owner(t, actual, expected)) return true;
        uint32_t target = t->entries[actual].target;
        if (target >= t->c->norm.count) return false;
        uint32_t next = t->owner[target];
        if (equal_owner(t, next, actual)) return false;
        actual = next;
    }
    return false;
}
static uint32_t restored_jump_owner(table_proof *t, const py_op *jump, uint32_t outer)
{
    if (t->c->view.mode < XXBYTE_PYTHON_MODE(3, 13) || jump->raw.id != OP(JUMP_BACKWARD_NO_INTERRUPT)
        || outer >= t->count || t->entries[outer].lasti) return outer;
    for (const struct py_cleanup_region *r = t->c->cleanups; r; r = r->next)
    {
        if (!spend(t)) return UNPROVEN;
        if (!r->with && r->dispatch == t->entries[outer].target) return outer;
    }
    uint32_t target;
    if (!raw_branch(t->c, jump, &target) || target >= t->c->norm.count) return UNPROVEN;
    while (target + 1 < t->c->norm.count && t->c->norm.ops[target].raw.id == OP(NOP))
    { if (!spend(t)) return UNPROVEN; ++target; }
    return equal_owner(t, t->owner[target], outer) || nested(t, t->owner[target], outer) ? outer : PY_NO_INDEX;
}
static bool handlers(table_proof *t)
{
    const py_norm *n = &t->c->norm;
    for (uint32_t start = 0; start < n->count; start++)
    {
        if (n->ops[start].id != OP(PUSH_EXC_INFO)) continue;
        /* The group collector has its own exact interval proof in star.c. */
        if (py_star_dispatch(t->c, start)) continue;
        uint32_t expected = t->owner[start];
        if (expected == PY_NO_INDEX || !t->entries[expected].lasti || !unwind(t, t->entries[expected].target))
            return reject(t, start, "exception table handler has no exact restoration target");
        uint32_t cleanup = t->entries[expected].target, outer = t->owner[cleanup];
        for (uint32_t pc = cleanup; pc < cleanup + 3; pc++)
            if (!equal_owner(t, outer, t->owner[pc]))
                return reject(t, pc, "exception table splits a restoration epilogue");
        size_t head = 0, queue_tail = 0;
        t->queue[queue_tail++] = start;
        t->seen[start] = start + 1;
        while (head < queue_tail)
        {
            uint32_t pc = t->queue[head++];
            const py_op *p = n->ops + pc;
            if (!spend(t)) return false;
            uint32_t actual = t->owner[pc];
            bool pop = p->raw.id == OP(POP_EXCEPT);
            if (pop)
            {
                if (!equal_owner(t, actual, outer))
                    return reject(t, pc, "exception table retains a popped handler on its exit");
                uint32_t tail = pc + 1;
                if (clear_name(n, pc))
                {
                    for (unsigned j = 0; j < 3; j++)
                        if (!equal_owner(t, t->owner[tail + j], outer))
                            return reject(t, tail + j, "exception table changes protection while clearing the handled exception name");
                    tail += 3;
                }
                if (tail < n->count && (n->ops[tail].id == OP(JUMP_BACKWARD_NO_INTERRUPT)
                        || (n->ops[tail].id == OP(JUMP_BACKWARD) && t->c->view.mode == XXBYTE_PYTHON_MODE(3, 12)))
                    && outer != PY_NO_INDEX && (t->entries[outer].lasti || n->ops[tail].raw_arg < 256)
                    && !equal_owner(t, t->owner[tail], restored_jump_owner(t, n->ops + tail, outer)))
                    return reject(t, tail, "exception table differs on a restored clause-end jump");
            }
            else if (!equal_owner(t, actual, expected)
                && !(actual == PY_NO_INDEX && t->empty[pc]) && !nested(t, actual, expected))
                return reject(t, pc, "exception table differs from the active handler restoration stack");
            if (pop || raw_stop(p)) continue;
            uint32_t successors[2] = {pc + 1, PY_NO_INDEX};
            uint32_t target;
            if (raw_branch(t->c, p, &target))
            {
                if (target >= n->count) return reject(t, pc, "handler proof raw jump target is out of bounds");
                successors[1] = target;
                if (raw_jump(p)) successors[0] = PY_NO_INDEX;
            }
            for (unsigned i = 0; i < 2; i++)
            {
                uint32_t next = successors[i];
                if (next >= n->count || t->seen[next] == start + 1) continue;
                if (queue_tail >= n->count) return false;
                t->seen[next] = start + 1;
                t->queue[queue_tail++] = next;
            }
        }
    }
    return true;
}
static bool managers(table_proof *t)
{
    for (const struct py_cleanup_region *r = t->c->cleanups; r; r = r->next)
    {
        for (const cleanup_copy *copy = r->copies; copy; copy = copy->next)
        {
            if (copy->pending != EXIT_NORMAL || copy->end > t->c->norm.count) continue;
            for (uint32_t pc = copy->first; pc < copy->end; pc++)
            {
                if (!spend(t)) return false;
                const py_op *p = t->c->norm.ops + pc;
                if ((p->flags & (PY_JUMP | PY_COND)) != (PY_JUMP | PY_COND)) continue;
                uint64_t raw = p->raw.operands[0].value;
                if (raw % 2 || raw / 2 >= t->c->norm.units) continue;
                uint32_t target = t->c->norm.offsets[raw / 2];
                if (target < t->c->norm.count && (target == copy->end || target + 1 == copy->end) && t->c->norm.ops[target].id == OP(NOP))
                    return reject(t, pc, "finally-copy branch enters its terminal source marker");
            }
        }
        if (!r->with || r->asynchronous || r->first >= t->c->norm.count) continue;
        uint32_t expected = t->owner[r->first];
        for (const cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (m->pending == EXIT_EXCEPTION) continue;
            uint32_t finish;
            if (!py_cleanup_with_copy(t->s, t->c, r, m->first, &finish)) continue;
            uint32_t first = m->first + (t->c->norm.ops[m->first].id == OP(NOP));
            for (uint32_t pc = first; pc < finish; pc++)
            {
                if (!spend(t)) return false;
                if (!equal_owner(t, expected, t->owner[pc]))
                    return reject(t, pc, "exception table changes protection inside the manager exit call");
            }
        }
    }
    for (const py_try_region *r = t->c->tries; r; r = r->next)
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!h->name || h->end >= h->next || h->next > t->c->norm.count) continue;
            for (uint32_t pc = h->end; pc < h->next; pc++)
            {
                if (!spend(t)) return false;
                uint32_t at = t->owner[pc];
                if (at == PY_NO_INDEX || t->entries[at].target != r->cleanup
                    || t->entries[at].depth != r->depth + 1 || !t->entries[at].lasti)
                    return reject(t, pc, "exception table changes the named-handler restoration target");
            }
        }
    return true;
}
static bool input_table(py_source *s, py_code *c, table_proof *out, xdc_arena *temporary)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !c->view.exception_table_size) return true;
    table_proof t;
    memset(&t, 0, sizeof(t));
    t.s = s; t.c = c; t.temporary = temporary;
    const py_norm *n = &c->norm;
    if (!n->count || n->count > PY_MAX_OPS || n->count > SIZE_MAX / sizeof(uint32_t)) goto limit;
    if (!py_exception_entries(&c->view, n, temporary, &t.entries, &t.count, c->result)) return false;
    if (!raw_boundaries(&t)) goto limit;
    t.owner = xdc_arena_alloc(temporary, n->count * sizeof(*t.owner));
    t.seen = xdc_arena_alloc(temporary, n->count * sizeof(*t.seen));
    t.queue = xdc_arena_alloc(temporary, n->count * sizeof(*t.queue));
    t.leaders = xdc_arena_alloc(temporary, n->count + 1);
    t.empty = xdc_arena_alloc(temporary, n->count);
    if (!t.owner || !t.seen || !t.queue || !t.leaders || !t.empty) goto limit;
    memset(t.seen, 0, n->count * sizeof(*t.seen));
    memset(t.leaders, 0, n->count + 1);
    memset(t.empty, 0, n->count);
    for (size_t pc = 0; pc < n->count; pc++) t.owner[pc] = PY_NO_INDEX;
    for (size_t i = 0; i < t.count; i++)
    {
        const py_exception *e = t.entries + i;
        /* 3.14 normalizes NOT_TAKEN to its successor. A marker on
         * entry to a try cannot already belong to the try whose setup
         * NOP follows it, even when that entry normalizes to zero ops. */
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && e->first == e->end && e->first < n->count
            && n->ops[e->first].id == OP(NOP) && i + 1 < t.count && t.entries[i + 1].first == e->first + 1
            && !e->lasti && same(e, t.entries + i + 1))
            return reject(&t, e->first, "exception table protects the branch marker before try setup");
        if (i && e->first < t.entries[i - 1].end)
            return reject(&t, e->first, "exception table entries overlap or are unordered");
        if (i && t.raw_first[i] == t.raw_end[i - 1] && same(e, t.entries + i - 1))
            return reject(&t, e->first, "exception table splits adjacent identical handler entries");
        for (uint32_t pc = e->first; pc < e->end; pc++)
        {
            if (!spend(&t)) goto limit;
            t.owner[pc] = (uint32_t)i;
            if (n->ops[pc].raw.id == OP(RETURN_VALUE) && !wrapper(&t, (uint32_t)i))
                return reject(&t, pc, "exception table covers a return after the compiler pops protection");
        }
    }
    t.leaders[0] = t.leaders[n->count] = 1;
    for (size_t pc = 0; pc < n->count; pc++)
    {
        const py_op *p = n->ops + pc;
        if (!spend(&t)) goto limit;
        uint32_t original_target = UNPROVEN;
        if (raw_branch(c, p, &original_target))
        {
            if (original_target >= n->count) return reject(&t, (uint32_t)pc, "exception table proof raw jump target is out of bounds");
            t.leaders[original_target] = t.leaders[pc + 1] = 1;
        }
        if (raw_stop(p)) t.leaders[pc + 1] = 1;
        /* Suspension erasure must preserve the original lexical interval.
         * Starting with 3.12 only YIELD_VALUE has a separate CLEANUP_THROW
         * edge; SEND, RESUME, the backward edge and its exit retain the
         * evaluating expression's handler. */
        if (p->raw.id == OP(SEND) && pc >= 2
            && (n->ops[pc - 2].raw.id == OP(GET_AWAITABLE) || n->ops[pc - 2].raw.id == OP(GET_YIELD_FROM_ITER)
                || n->ops[pc - 2].raw.id == OP(GET_ANEXT)))
        {
            if (!equal_owner(&t, t.owner[pc], t.owner[pc - 1]) || !equal_owner(&t, t.owner[pc], t.owner[pc - 2]))
                return reject(&t, (uint32_t)pc, "exception table splits the original SEND acquisition interval");
            if (original_target >= n->count || ((n->ops[original_target].raw.id == OP(END_SEND)
                    || n->ops[original_target].raw.id == OP(CLEANUP_THROW))
                && !equal_owner(&t, t.owner[pc], t.owner[original_target])))
                return reject(&t, (uint32_t)pc, "exception table changes protection at the original SEND exit");
        }
        if (p->raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT) && pc >= 2
            && n->ops[pc - 1].raw.id == OP(RESUME) && n->ops[pc - 2].raw.id == OP(YIELD_VALUE))
        {
            uint32_t send;
            if (!raw_branch(c, p, &send) || send >= n->count || n->ops[send].raw.id != OP(SEND)
                || !equal_owner(&t, t.owner[pc], t.owner[send]) || !equal_owner(&t, t.owner[pc - 1], t.owner[send])
                || (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && !equal_owner(&t, t.owner[pc - 2], t.owner[send])))
                return reject(&t, (uint32_t)pc, "exception table splits the original SEND suspension interval");
        }
        if (p->raw.id == OP(RESUME) && pc && n->ops[pc - 1].raw.id == OP(YIELD_VALUE)
            && !(pc + 1 < n->count && n->ops[pc + 1].raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT))
            && !equal_owner(&t, t.owner[pc], t.owner[pc - 1]))
            return reject(&t, (uint32_t)pc, "exception table splits a suspended yield from its resume");
        if ((p->flags & PY314_FAST_PATH) && p->raw.id == OP(JUMP_BACKWARD) && pc
            && (n->ops[pc - 1].raw.id == OP(POP_JUMP_IF_TRUE) || n->ops[pc - 1].raw.id == OP(POP_JUMP_IF_FALSE))
            && t.owner[pc] != PY_NO_INDEX)
            return reject(&t, (uint32_t)pc, "exception table covers the empty truth-test latch of an inlined builtin");
        if (p->flags & PY_JUMP)
            for (const py_try_region *r = c->tries; r; r = r->next)
            {
                if (!spend(&t)) goto limit;
                uint64_t raw_target = p->raw.operands[0].value;
                if (pc >= r->first || raw_target / 2 >= n->units || raw_target % 2) continue;
                uint32_t target = n->offsets[raw_target / 2];
                if (target >= n->count || (n->ops[target].flags & (PY_JUMP | PY_COND)) != PY_JUMP) continue;
                bool exit = target == r->protected_end;
                for (const exception_handler *h = r->handlers; h; h = h->following)
                {
                    if (!spend(&t)) goto limit;
                    exit |= target == h->tail;
                }
                if (exit) return reject(&t, (uint32_t)pc, "outside jump enters the exit jump of a recovered try");
            }
        if ((p->flags & PY_GEN_SKIP) && (p->raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT) || p->raw.id == OP(JUMP_BACKWARD))
            && pc && n->ops[pc - 1].raw.id == OP(CLEANUP_THROW) && t.owner[pc] != PY_NO_INDEX)
            return reject(&t, (uint32_t)pc, "exception table covers the detached suspension cleanup jump");
        if (p->flags & PY_JUMP)
        {
            if (p->target >= n->count) return reject(&t, (uint32_t)pc, "exception table proof jump target is out of bounds");
            t.leaders[p->target] = 1;
        }
        if (p->flags & (PY_STOP | PY_JUMP)) t.leaders[pc + 1] = 1;
        if (p->id == OP(POP_EXCEPT)) t.leaders[pc] = 1;
        if (p->id == OP(PUSH_EXC_INFO) || p->id == OP(BEFORE_WITH)
            || p->id == OP(BEFORE_ASYNC_WITH) || unwind(&t, (uint32_t)pc)) t.leaders[pc] = t.leaders[pc + 1] = 1;
        /* A NOP at a protected entry is a distinct source/SETUP marker. */
        if (p->id == OP(NOP)) t.leaders[pc] = t.leaders[pc + 1] = 1;
        if (p->raw.id == OP(END_FOR) && pc + 1 < n->count && n->ops[pc + 1].raw.id == OP(POP_TOP)
            && !equal_owner(&t, t.owner[pc], t.owner[pc + 1]))
            return reject(&t, (uint32_t)pc + 1, "exception table splits the iterator exhaustion cleanup");
    }
    for (uint32_t pc = 0; pc < n->count; pc++)
    {
        uint32_t target;
        if (!spend(&t)) goto limit;
        if (raw_branch(c, n->ops + pc, &target) && !raw_jump(n->ops + pc)) t.leaders[target] |= 2;
    }
    for (uint32_t first = 0, end; first < n->count; first = end)
    {
        bool empty = true;
        for (end = first + 1; end < n->count && !t.leaders[end]; end++) {}
        for (uint32_t pc = first; pc < end; pc++) empty &= empty_op(c, n->ops + pc);
        if (empty)
            for (uint32_t pc = first; pc < end; pc++)
            {
                t.empty[pc] = 1;
            }
    }
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11))
        for (uint32_t pc = 0; pc < n->count; pc++)
        {
            if (n->ops[pc].id != OP(NOP) || (n->ops[pc].flags & PY_GEN_SKIP) || t.owner[pc] == PY_NO_INDEX) continue;
            bool loop = c->block_at && c->loops && c->block_at[pc] < c->block_count
                && c->loops[(size_t)c->block_at[pc] * c->block_count + c->block_at[pc]];
            /* A try/finally marker precedes its protected suite. Moving
             * the start onto this NOP would force the emitter to add a
             * pass in the body and duplicate the marker on recompilation. */
            for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
            {
                if (!spend(&t)) goto limit;
                if (!r->with && r->first == pc && r->body_first == pc && t.entries[t.owner[pc]].target == r->dispatch)
                    return reject(&t, pc, "exception table covers the setup marker of a recovered finally");
            }
            if (loop) continue;
            for (const py_try_region *r = c->tries; r; r = r->next)
            {
                if (!spend(&t)) goto limit;
                if ((r->first == pc || r->first == pc + 1)
                    && !(r->first == pc && pc && t.owner[pc - 1] == PY_NO_INDEX && py_k97_forever_marker(s, c, pc))) /* K97 */
                    return reject(&t, pc, "exception table covers the setup marker of a recovered try");
            }
        }
    /* A threaded pop-test can be detached from its raising producer into
     * the otherwise empty predecessor of a jump-only block. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13))
        for (size_t pc = 0; pc + 1 < n->count; pc++)
            if (pop_test(n->ops + pc) && n->ops[pc + 1].id == OP(JUMP_BACKWARD)
                && n->ops[pc + 1].target <= pc && n->ops[pc].target > pc) t.empty[pc] |= 2;
    if (!handlers(&t))
    {
        if (!s->work) goto limit;
        return false;
    }
    *out = t;
    return true;
limit:
    py_reason(c->result, NULL, "exception table proof node/allocation/work limit");
    return false;
}
bool py_table_proof(py_source *s, py_code *c)
{
    table_proof table;
    xdc_arena temporary;
    xdc_arena_init(&temporary, s->arena.used <= s->arena.limit ? s->arena.limit - s->arena.used : 0);
    bool accepted = input_table(s, c, &table, &temporary);
    xdc_arena_free(&temporary);
    return accepted;
}

static bool return_context(py_source *s, const py_stmt *st, const py_expr *e, bool protected, unsigned depth, bool *found)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_RETURN && st->a == e) *found |= protected;
        /* K86: a for body unwinds its iterator before a literal return value
         * (POP_TOP, LOAD_CONST) but behind any other value (load, ROT_TWO/SWAP). */
        bool block = st->kind == PS_TRY || st->kind == PS_FINALLY || st->kind == PS_WITH || st->kind == PS_FOR;
        if (!return_context(s, st->body, e, protected || block, depth + 1, found)
            || !return_context(s, st->orelse, e, protected || st->kind == PS_FINALLY, depth + 1, found)
            || !return_context(s, st->finalbody, e, true, depth + 1, found)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!return_context(s, h->body, e, true, depth + 1, found)) return false;
    }
    return true;
}
bool py_table_literal_bridge(py_source *s, py_code *c, const py_expr *e)
{
    bool found = false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 11)) return true;
    if (!return_context(s, c->first, e, false, 0, &found)) return false;
    bool returned = false;
    if (!return_context(s, c->first, e, true, 0, &returned)) return false;
    if (returned)
        for (uint32_t pc = 1; pc + 1 < c->norm.count; pc++)
        {
            if (!s->work) return false;
            --s->work;
            if (c->norm.ops[pc].id != OP(LOAD_CONST) || c->norm.ops[pc + 1].id != OP(RETURN_VALUE)) continue;
            if (c->norm.ops[pc - 1].id != OP(POP_EXCEPT) && c->norm.ops[pc - 1].id != OP(POP_BLOCK)
                && !(pc >= 4 && clear_name(&c->norm, pc - 4))) continue;
            xxbyte_python_object object;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) != XXBYTE_STATUS_OK) return false;
            found |= object == e->object;
        }
    if (found) py_reason(c->result, NULL, "retained scalar spelling would move a literal return across protection");
    return !found;
}

typedef struct table_star_handler
{
    uint32_t first, end, cleanup;
    struct table_star_handler *next;
} table_star_handler;
typedef struct py_table_region
{
    const py_stmt *statement;
    const py_expr *comprehension;
    const py_op *ops;
    const py_try_region *try_region;
    const py_try_region *try_copy;
    const struct py_cleanup_region *cleanup_region;
    py_table_star_layout star;
    table_star_handler *star_handlers;
    uint32_t parent_label;
    uint32_t try_parent_label;
    uint32_t exit_label;
    bool exit_set;
    uint32_t comp_acquire, comp_first, comp_end, comp_restore, comp_restore_end, comp_handler, comp_handler_end, comp_depth;
    uint8_t *try_members, *try_copy_members, *cleanup_members;
    unsigned source_depth;
    size_t proof_serial;
    struct py_table_region *next;
} py_table_region;
static py_table_region *region_find(py_source *s, const py_code *c, const py_stmt *st)
{
    if (!st) return NULL;
    for (py_table_region *r = s->table_regions; r; r = r->next)
    {
        if (!s->work) return NULL;
        --s->work;
        if (r->ops == c->norm.ops && r->statement == st) return r;
    }
    return NULL;
}
static py_table_region *region_new(py_source *s, const py_code *c, const py_stmt *st)
{
    py_table_region *r = xdc_arena_alloc(&s->arena, sizeof(*r));
    if (!r) return NULL;
    memset(r, 0, sizeof(*r));
    r->statement = st; r->ops = c->norm.ops;
    r->next = s->table_regions; s->table_regions = r;
    return r;
}
bool py_table_region_try(py_source *s, const py_code *c, const py_stmt *st, const py_try_region *region,
    const struct py_cleanup_region *cleanup)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11)) return true;
    py_table_region *r = region_new(s, c, st);
    if (!r) return false;
    r->try_region = region;
    r->cleanup_region = cleanup;
    return true;
}
bool py_table_region_star(py_source *s, const py_code *c, const py_stmt *st, const py_table_star_layout *layout)
{
    if (layout->first >= layout->end || layout->end > layout->dispatch || layout->dispatch >= layout->cleanup
        || layout->cleanup >= layout->after || layout->after > c->norm.count || layout->depth > PY_MAX_STACK) return false;
    py_table_region *record = region_new(s, c, st);
    if (!record) return false;
    record->star = *layout;
    return true;
}
bool py_table_region_star_handler(py_source *s, const py_code *c, const py_stmt *st, uint32_t first, uint32_t end, uint32_t cleanup)
{
    py_table_region *record = region_find(s, c, st);
    if (!record || first > end || end > cleanup || cleanup >= c->norm.count) return false;
    table_star_handler *h = xdc_arena_alloc(&s->arena, sizeof(*h));
    if (!h) return false;
    h->first = first; h->end = end; h->cleanup = cleanup; h->next = NULL;
    table_star_handler **tail = &record->star_handlers;
    while (*tail) { if (!s->work) return false; --s->work; tail = &(*tail)->next; }
    *tail = h;
    return true;
}
bool py_table_region_cleanup(py_source *s, const py_code *c, const py_stmt *st,
    const struct py_cleanup_region *region, const py_stmt *body)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11)) return true;
    py_table_region *inner = region_find(s, c, body), *r = region_new(s, c, st);
    if (!r) return false;
    r->cleanup_region = region;
    if (inner && body && body->kind == PS_TRY && !body->finalbody && (body->flags & 0x11))
    {
        r->try_region = inner->try_region;
        r->star = inner->star;
        r->star_handlers = inner->star_handlers;
    }
    return true;
}
bool py_table_region_comprehension(py_source *s, const py_code *c, const py_expr *e, uint32_t first, uint32_t end,
    uint32_t restore, uint32_t restore_end, uint32_t handler, uint32_t handler_end, uint32_t depth)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) return true;
    if (first >= end || end > c->norm.count || restore >= restore_end || restore_end > c->norm.count
        || handler >= handler_end || handler_end > c->norm.count || depth > PY_MAX_STACK) return false;
    py_table_region *r = region_new(s, c, NULL);
    if (!r) return false;
    r->comprehension = e;
    uint32_t acquire = first;
    if (acquire && c->norm.ops[acquire - 1].id == OP(SWAP)) --acquire;
    while (acquire && c->norm.ops[acquire - 1].id == OP(LOAD_FAST_AND_CLEAR)) --acquire;
    if (acquire && c->norm.ops[acquire - 1].id == OP(GET_ITER)) --acquire;
    r->comp_acquire = acquire;
    r->comp_first = first; r->comp_end = end; r->comp_restore = restore; r->comp_restore_end = restore_end;
    r->comp_handler = handler; r->comp_handler_end = handler_end; r->comp_depth = depth;
    return true;
}
typedef struct identity_entry { uint32_t identity, label, statement_kind, exit_label, entry_label; bool set, exit_set; } identity_entry;
typedef struct tree_proof
{
    table_proof table;
    identity_entry *identities;
    uint32_t *source_owner;
    size_t mask;
    uint32_t base;
    size_t serial;
    py_table_region **regions;
    size_t region_count;
} tree_proof;
static identity_entry *identity(tree_proof *t, uint32_t id)
{
    if (!id || id == PY_NO_INDEX) return NULL;
    size_t slot = ((uint64_t)id * UINT32_C(2654435761)) & t->mask;
    for (size_t probes = 0; probes <= t->mask; probes++, slot = (slot + 1) & t->mask)
    {
        identity_entry *e = t->identities + slot;
        if (!e->identity || e->identity == id) return e;
    }
    return NULL;
}
static bool mark(tree_proof *t, uint32_t id, uint32_t label)
{
    identity_entry *e = identity(t, id);
    if (!e || !e->identity) return true;
    if (e->set && !equal_owner(&t->table, e->label, label))
        return reject(&t->table, PY_NO_INDEX, "source identity crosses incompatible exception stacks");
    e->label = label; e->set = true;
    return true;
}
static uint32_t label(tree_proof *t, uint32_t target, uint32_t depth, uint32_t lasti)
{
    for (uint32_t i = 0; i < t->table.count; i++)
    {
        if (!spend(&t->table)) return UNPROVEN;
        const py_exception *e = t->table.entries + i;
        if (e->target == target && e->depth == depth && e->lasti == lasti) return i;
    }
    return UNPROVEN;
}
static bool tree_expr(tree_proof *t, const py_expr *e, uint32_t ctx, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || !spend(&t->table)) return false;
    if (e->first_op < t->table.c->norm.count && e->kind != PE_COMPREHENSION)
        t->source_owner[e->first_op] = ctx;
    if (e->kind == PE_COMPREHENSION && !(e->flags & (1u | 16u)))
    {
        py_table_region *record = NULL;
        for (py_table_region *r = t->table.s->table_regions; r; r = r->next)
        {
            if (!spend(&t->table)) return false;
            if (r->ops == t->table.c->norm.ops && r->comprehension == e) { record = r; break; }
        }
        if (!record) return false;
        record->parent_label = ctx; record->proof_serial = t->serial; record->source_depth = depth;
        uint32_t body = label(t, record->comp_handler, record->comp_depth, 0);
        if (!tree_expr(t, e->a, body, depth + 1) || !tree_expr(t, e->b, body, depth + 1)) return false;
        bool first = true;
        for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
        {
            if (!tree_expr(t, cl->target, body, depth + 1)
                || !tree_expr(t, cl->value, first ? ctx : body, depth + 1)) return false;
            first = false;
        }
        return true;
    }
    if (!mark(t, e->identity, ctx)
        || !tree_expr(t, e->a, ctx, depth + 1) || !tree_expr(t, e->b, ctx, depth + 1)
        || !tree_expr(t, e->c, ctx, depth + 1) || !tree_expr(t, e->type_params, ctx, depth + 1)
        || !tree_expr(t, e->deferred_annotations, ctx, depth + 1)) return false;
    for (size_t i = 0; e->items && i < e->count; i++)
        if (!tree_expr(t, e->items[i], ctx, depth + 1)) return false;
    for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
        if (!tree_expr(t, cl->target, ctx, depth + 1) || !tree_expr(t, cl->value, ctx, depth + 1)) return false;
    return true;
}
static uint32_t expression_first(tree_proof *t, const py_expr *e, unsigned depth)
{
    if (!e || depth > 64 || !spend(&t->table)) return PY_NO_INDEX;
    uint32_t first = e->first_op, p;
    const py_expr *children[3] = {e->a, e->b, e->c};
    for (unsigned i = 0; i < 3; i++)
        if ((p = expression_first(t, children[i], depth + 1)) < first) first = p;
    for (size_t i = 0; e->items && i < e->count; i++)
        if ((p = expression_first(t, e->items[i], depth + 1)) < first) first = p;
    return first;
}
static uint32_t suite_first(tree_proof *t, const py_stmt *st, unsigned depth)
{
    uint32_t first = PY_NO_INDEX, p;
    if (depth > 64) return first;
    for (; st; st = st->next)
    {
        if (!spend(&t->table)) return PY_NO_INDEX;
        if ((p = expression_first(t, st->a, depth + 1)) < first) first = p;
        if ((p = expression_first(t, st->b, depth + 1)) < first) first = p;
        if ((p = expression_first(t, st->c, depth + 1)) < first) first = p;
        if ((p = suite_first(t, st->body, depth + 1)) < first) first = p;
        if ((p = suite_first(t, st->orelse, depth + 1)) < first) first = p;
    }
    return first;
}
/* A terminal if in a try without else jumps through the compiler's normal
 * exit block. Jump threading carries that block's popped protection onto
 * the branch-end edge. A try with else reaches the else block directly. */
static bool suite_exit(tree_proof *t, const py_stmt *st, uint32_t ctx, unsigned depth)
{
    if (depth > 64) return false;
    if (!st) return true;
    while (st->next) { if (!spend(&t->table)) return false; st = st->next; }
    identity_entry *e = identity(t, st->identity);
    if (e && e->identity && (st->kind == PS_IF || st->kind == PS_PASS))
    { e->exit_label = ctx; e->exit_set = true; }
    if (st->kind == PS_WITH)
    {
        py_table_region *record = region_find(t->table.s, t->table.c, st);
        if (!record) return false;
        record->exit_label = ctx; record->exit_set = true;
    }
    if (st->kind == PS_IF)
        return suite_exit(t, st->body, ctx, depth + 1) && suite_exit(t, st->orelse, ctx, depth + 1);
    return true;
}
/* A marker outside a manager followed by an explicit continue has a different
 * normal/suppression join from a continue inside its protected body. Merely
 * moving the table's end before that marker must not silently change the
 * printed cleanup jumps, even when both candidate tables happen to agree. */
static bool manager_continue_edges(tree_proof *t, const py_stmt *st, const struct py_cleanup_region *r)
{
    if (!r || !r->with || r->asynchronous || !st->next || st->next->kind != PS_CONTINUE) return true;
    const py_stmt *last = st->body;
    while (last && last->next) { if (!spend(&t->table)) return false; last = last->next; }
    if (!last || last->kind != PS_PASS) return true;
    const py_code *c = t->table.c;
    for (const cleanup_copy *copy = r->copies; copy; copy = copy->next)
    {
        uint32_t finish, target = UNPROVEN;
        if (!spend(&t->table)) return false;
        if (copy->pending != EXIT_NORMAL || copy->first != r->body_end) continue;
        if (!py_cleanup_with_copy(t->table.s, c, r, copy->first, &finish) || finish >= c->norm.count
            || r->handler_end >= c->norm.count) return false;
        const py_op *edge = c->norm.ops + (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) ? finish : r->handler_end);
        uint32_t kind = c->view.mode == XXBYTE_PYTHON_MODE(3, 11) ? OP(JUMP_FORWARD)
            : c->view.mode == XXBYTE_PYTHON_MODE(3, 12) ? OP(JUMP_BACKWARD) : OP(JUMP_BACKWARD_NO_INTERRUPT);
        uint32_t destination = c->view.mode == XXBYTE_PYTHON_MODE(3, 11) ? r->handler_end : finish;
        if (edge->raw.id != kind || !raw_branch(c, edge, &target) || target != destination)
            return reject(&t->table, finish, "manager marker and following continue have different compiler cleanup jumps");
    }
    return true;
}
static bool same_try_copy_body(const py_code *c, const py_try_region *a, const py_try_region *b)
{
    size_t ac = a->handlers ? 1 : 0, bc = b->handlers ? 1 : 0;
    for (const exception_handler *h = a->handlers; h && h->following; h = h->following) ++ac;
    for (const exception_handler *h = b->handlers; h && h->following; h = h->following) ++bc;
    if (ac != bc || (a->handlers && a->handlers->bare) != (b->handlers && b->handlers->bare)) return false;
    for (const exception_handler *ha = a->handlers, *hb = b->handlers; ha && hb; ha = ha->following, hb = hb->following)
        if ((ha->name != NULL) != (hb->name != NULL) || (ha->name && ha->name->kind != hb->name->kind)) return false;
    uint32_t pa = a->first, pb = b->first, n = 0;
    while (pa < a->protected_end || pb < b->protected_end)
    {
        while (pa < a->protected_end && c->norm.ops[pa].id == XXBYTE_PYTHON_ID_NOP) ++pa;
        while (pb < b->protected_end && c->norm.ops[pb].id == XXBYTE_PYTHON_ID_NOP) ++pb;
        if (pa >= a->protected_end || pb >= b->protected_end) return pa >= a->protected_end && pb >= b->protected_end;
        const py_op *x = c->norm.ops + pa, *y = c->norm.ops + pb;
        bool xf = x->id == XXBYTE_PYTHON_ID_LOAD_FAST || x->id == XXBYTE_PYTHON_ID_LOAD_FAST_CHECK;
        bool yf = y->id == XXBYTE_PYTHON_ID_LOAD_FAST || y->id == XXBYTE_PYTHON_ID_LOAD_FAST_CHECK;
        if (xf && yf) { if (x->arg != y->arg) return false; }
        else if (x->id != y->id) return false;
        else if (!(x->flags & (PY_JUMP | PY_COND)) && x->arg != y->arg) return false;
        if (++n > 4096) return false;
        ++pa; ++pb;
    }
    return true;
}
static const py_try_region *copy_try_for(tree_proof *t, const py_table_region *record)
{
    const py_code *c = t->table.c;
    const py_try_region *r = record->try_region;
    if (!r) return NULL;
    for (const struct py_cleanup_region *cr = c->cleanups; cr; cr = cr->next)
    {
        if (!spend(&t->table)) return NULL;
        if (cr->with || !(cr->dispatch <= r->dispatch && r->dispatch < cr->handler_end)) continue;
        for (const cleanup_copy *m = cr->copies; m; m = m->next)
        {
            if (!spend(&t->table)) return NULL;
            if (m->pending != EXIT_NORMAL) continue;
            for (const py_try_region *tr = c->tries; tr; tr = tr->next)
            {
                if (!spend(&t->table)) return NULL;
                if (tr == r || tr->first < m->first || tr->first >= m->end
                    || tr->dispatch < m->end || tr->dispatch >= cr->dispatch
                    || tr->after > cr->dispatch || !same_try_copy_body(c, r, tr)) continue;
                bool used = false;
                for (py_table_region *other = t->table.s->table_regions; other; other = other->next)
                    if (other != record && other->ops == c->norm.ops && other->try_copy == tr) { used = true; break; }
                if (!used) return tr;
            }
        }
    }
    return NULL;
}
static bool tree_suite(tree_proof *t, const py_stmt *st, uint32_t ctx, uint32_t loop, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!spend(&t->table)) return false;
        uint32_t statement = st->kind == PS_RETURN ? t->base
            : st->kind == PS_BREAK || st->kind == PS_CONTINUE ? loop : ctx;
        if (!mark(t, st->identity, statement)) return false;
        identity_entry *source = identity(t, st->identity);
        if (source && source->identity)
        { source->statement_kind = (uint32_t)st->kind + 1; source->entry_label = ctx; }
        py_table_region *record = st->kind == PS_TRY || st->kind == PS_WITH || st->kind == PS_FINALLY
            ? region_find(t->table.s, t->table.c, st) : NULL;
        if (record && (st->kind == PS_TRY || st->kind == PS_WITH || st->kind == PS_FINALLY))
        {
            record->parent_label = ctx;
            record->exit_set = false;
            record->proof_serial = t->serial;
            record->source_depth = depth;
            if (!record->try_copy) record->try_copy = copy_try_for(t, record);
            const py_try_region *r = record->try_region;
            const struct py_cleanup_region *cleanup = record->cleanup_region;
            if (r && st->orelse && t->table.c->view.mode >= XXBYTE_PYTHON_MODE(3, 11))
            {
                uint32_t join = suite_first(t, st->orelse, depth + 1), incoming = 0;
                const py_norm *norm = &t->table.c->norm;
                bool suppressed_join = join >= 3 && join < norm->count && norm->ops[join - 1].id == OP(POP_TOP)
                    && norm->ops[join - 2].id == OP(POP_TOP) && norm->ops[join - 3].id == OP(POP_EXCEPT);
                if (join > r->protected_end && join < r->dispatch && norm->ops[join].id != OP(NOP) && !suppressed_join)
                {
                    bool marker = false;
                    for (uint32_t pc = r->protected_end; pc < join; pc++)
                    {
                        if (!spend(&t->table)) return false;
                        if (t->table.c->norm.ops[pc].id == OP(NOP)) marker = true;
                    }
                    for (uint32_t pc = r->first; pc < r->protected_end; pc++)
                    {
                        if (!spend(&t->table)) return false;
                        const py_op *p = t->table.c->norm.ops + pc;
                        if ((p->flags & PY_JUMP) && p->target == join) ++incoming;
                    }
                    if (incoming == 1 && !marker) return reject(&t->table, join, "exception table creates an else join without its compiler marker");
                }
            }
            uint32_t body = ctx, final = ctx;
            if (cleanup)
            {
                body = label(t, cleanup->dispatch, cleanup->depth, cleanup->with ? 1u : 0u);
                final = label(t, cleanup->unwind, cleanup->depth + 1, 1);
            }
            uint32_t otherwise = body;
            record->try_parent_label = otherwise;
            if (r) body = label(t, r->dispatch, r->depth, 0);
            if (record->star.after) body = label(t, record->star.dispatch, record->star.depth, 0);
            if (!tree_expr(t, st->a, ctx, depth + 1)
                || !tree_expr(t, st->b, st->kind == PS_WITH ? body : ctx, depth + 1)
                || !tree_suite(t, st->body, body, loop, depth + 1)) return false;
            if (!manager_continue_edges(t, st, cleanup)) return false;
            if (r && !st->orelse && !suite_exit(t, st->body, otherwise, depth + 1)) return false;
            const exception_handler *raw = r ? r->handlers : NULL;
            const table_star_handler *group = record->star_handlers;
            for (const py_handler *h = st->handlers; h; h = h->next)
            {
                const py_stmt *last = h->body;
                while (last && last->next) { if (!spend(&t->table)) return false; last = last->next; }
                if (raw && raw->tail < t->table.c->norm.count && last
                    && (last->kind == PS_CONTINUE || last->kind == PS_BREAK)
                    && t->table.c->norm.ops[raw->tail].raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT))
                    return reject(&t->table, raw->tail, "handler clause-end jump cannot spell an explicit loop transfer");
                uint32_t handler = r ? label(t, r->cleanup, r->depth + 1, 1) : ctx;
                uint32_t suite = raw && h->name ? label(t, raw->end, r->depth + 1, 1) : handler;
                if (group)
                {
                    handler = label(t, record->star.cleanup, record->star.depth + 1, 1);
                    suite = label(t, group->cleanup, record->star.depth + 4, 1);
                }
                if (!tree_expr(t, h->type, handler, depth + 1)
                    || !tree_expr(t, h->name, handler, depth + 1)
                    || !tree_suite(t, h->body, suite, loop, depth + 1)) return false;
                if (raw) raw = raw->following;
                if (group) group = group->next;
            }
            if (!tree_suite(t, st->orelse, st->kind == PS_FINALLY ? final : otherwise, loop, depth + 1)
                || !tree_suite(t, st->finalbody, final, loop, depth + 1)) return false;
            continue;
        }
        uint32_t value = st->kind == PS_RETURN && st->a
            && (st->a->kind == PE_CONST || st->a->kind == PE_SMALL_INT) ? t->base : ctx;
        if (st->kind == PS_RETURN && st->a && st->a->kind == PE_CONST
            && t->table.c->view.mode >= XXBYTE_PYTHON_MODE(3, 14))
        {
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_info(t->table.s->file, st->a->object, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX
                || ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
                    && ((d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) ? d.int64_value < 0 : (d.flags & XXBYTE_PYTHON_OBJECT_NEGATIVE) != 0))
                || (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT && (d.real_bits >> 63) && d.real == d.real)) value = ctx;
        }
        if (st->kind == PS_RETURN && st->a && st->a->kind == PE_CONST && ctx != t->base
            && t->table.c->view.mode <= XXBYTE_PYTHON_MODE(3, 11))
        {
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_info(t->table.s->file, st->a->object, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind != XXBYTE_PYTHON_OBJECT_NONE)
                for (py_table_region *m = t->table.s->table_regions; m; m = m->next)
                {
                    if (!spend(&t->table)) return false;
                    const struct py_cleanup_region *r = m->cleanup_region;
                    if (m->ops != t->table.c->norm.ops || m->proof_serial != t->serial || !r || !r->with) continue;
                    for (const cleanup_copy *copy = r->copies; copy; copy = copy->next)
                    {
                        if (!spend(&t->table)) return false;
                        if (copy->pending != EXIT_EXCEPTION && st->a->first_op >= copy->first
                            && st->a->first_op <= copy->end && t->table.c->norm.ops[copy->first].id != OP(NOP)
                            && (!copy->first || t->table.c->norm.ops[copy->first - 1].id != OP(NOP)))
                            return reject(&t->table, st->a->first_op, "literal manager return lacks its protected source marker");
                    }
                }
        }
        uint32_t inner_loop = st->kind == PS_FOR || st->kind == PS_WHILE ? ctx : loop;
        if (!tree_expr(t, st->a, value, depth + 1) || !tree_expr(t, st->b, ctx, depth + 1)
            || !tree_expr(t, st->c, ctx, depth + 1)
            || !tree_suite(t, st->body, ctx, inner_loop, depth + 1)
            || !tree_suite(t, st->orelse, ctx, loop, depth + 1)
            || !tree_suite(t, st->finalbody, ctx, loop, depth + 1)) return false;
    }
    return true;
}
static bool return_plumbing(tree_proof *t, uint32_t pc)
{
    const py_norm *n = &t->table.c->norm;
    for (unsigned steps = 0; pc < n->count && steps < 64; steps++, pc++)
    {
        if (!spend(&t->table)) return false;
        const py_op *p = n->ops + pc;
        if (p->id == OP(RETURN_VALUE)) return true;
        if (p->id != OP(SWAP) && p->id != OP(POP_TOP)
            && p->id != OP(LOAD_CONST) && p->id != OP(LOAD_SMALL_INT)) return false;
    }
    return false;
}
static bool in_span(uint32_t pc, uint32_t first, uint32_t end)
{
    return first <= pc && pc < end;
}
static bool manager_copy_bounds(tree_proof *t, const struct py_cleanup_region *r, const cleanup_copy *copy, uint32_t *first, uint32_t *end)
{
    const py_code *c = t->table.c;
    const py_norm *n = &c->norm;
    *first = copy->first; *end = copy->end;
    if (*first >= *end || *end > n->count) return false;
    if (!py_cleanup_with_copy(t->table.s, c, r, *first, end)) return false;
    if (n->ops[*first].raw.id == OP(NOP)) ++*first;
    if (*first && n->ops[*first - 1].id == OP(SWAP) && n->ops[*first - 1].arg == 2) --*first;
    return *first < *end;
}
/* Compiler machinery belongs to the source region, even though its claim is
 * the sentinel rather than an expression identity. Derive its handler from
 * that region and its pending-exit protocol, not from its input entry. */
static uint32_t restore_label(tree_proof *t, uint32_t value)
{
    for (size_t i = 0; i < t->region_count; i++)
    {
        if (!spend(&t->table)) return UNPROVEN;
        const py_table_region *record = t->regions[i];
        const py_try_region *r = record->try_region;
        if (!r || value >= t->table.count) continue;
        if (t->table.entries[value].target == r->cleanup) return record->try_parent_label;
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!spend(&t->table)) return UNPROVEN;
            /* A named handler's exception-edge epilogue (its validated
             * LOAD_CONST/STORE/DELETE/RERAISE restoration block) is the
             * cleanup target of the handler suite label. Popping that
             * handler returns to the try statement's parent context. */
            if (h->name && h->end + 4 == h->next && t->table.entries[value].target == h->end
                && t->table.entries[value].lasti && t->table.entries[value].depth == r->depth + 1)
                return record->try_parent_label;
        }
    }
    return UNPROVEN;
}
static bool region_owner(tree_proof *t, const py_table_region *record, uint32_t pc, uint32_t *owner, unsigned *role)
{
    const py_code *c = t->table.c;
    const py_norm *n = &c->norm;
    const struct py_cleanup_region *cleanup = record->cleanup_region;
    const py_try_region *r = record->try_region;
    bool found = false;
    *role = 1;
    uint32_t value = record->parent_label;
    if (record->star.after)
    {
        const py_table_star_layout *star = &record->star;
        if (in_span(pc, star->first, star->end)) value = label(t, star->dispatch, star->depth, 0), found = true;
        if (in_span(pc, star->dispatch, star->pop))
        {
            value = label(t, star->cleanup, star->depth + 1, 1); found = true; *role = 3;
            for (const table_star_handler *h = record->star_handlers; h; h = h->next)
            {
                if (!spend(&t->table)) return false;
                if (in_span(pc, h->first, h->end)) value = label(t, h->cleanup, star->depth + 4, 1);
            }
        }
        if (in_span(pc, star->pop, star->after)) value = record->try_parent_label, found = true, *role = 3;
    }
    if (record->comprehension)
    {
        if (in_span(pc, record->comp_acquire, record->comp_first)) value = record->parent_label, found = true;
        if (in_span(pc, record->comp_first, record->comp_end))
        {
            value = label(t, record->comp_handler, record->comp_depth, 0); found = true;
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && n->ops[pc].id == OP(JUMP_BACKWARD) && t->table.empty[pc]) value = PY_NO_INDEX;
            if ((record->comprehension->flags & 8u) && c->view.mode >= XXBYTE_PYTHON_MODE(3, 13)
                && pop_test(n->ops + pc)) value = PY_NO_INDEX;
        }
        if (in_span(pc, record->comp_restore, record->comp_restore_end)
            || in_span(pc, record->comp_handler, record->comp_handler_end)) value = record->parent_label, found = true;
        if (pc >= record->comp_restore_end && pc < record->comp_handler && n->ops[pc].id == OP(JUMP_BACKWARD)
            && n->ops[pc].target >= record->comp_first && n->ops[pc].target < record->comp_end
            && t->table.owner[pc] != PY_NO_INDEX)
            value = label(t, record->comp_handler, record->comp_depth, 0), found = true;
        if (found) *role = 4;
    }
    if (cleanup)
    {
        if (in_span(pc, cleanup->body_first, cleanup->body_end) && record->cleanup_members[pc])
            value = label(t, cleanup->dispatch, cleanup->depth, cleanup->with ? 1u : 0u), found = true;
        if (in_span(pc, cleanup->dispatch, cleanup->handler_end))
            value = label(t, cleanup->unwind, cleanup->depth + (cleanup->with ? 2u : 1u), 1), found = true, *role = 3;
        if (in_span(pc, cleanup->unwind, cleanup->unwind + 3)) value = record->parent_label, found = true, *role = 3;
        if (cleanup->with && pc >= cleanup->dispatch && pc < cleanup->handler_end)
        {
            uint32_t begin = pc >= cleanup->unwind + 3 ? cleanup->unwind + 3 : cleanup->dispatch;
            for (uint32_t j = begin; j <= pc && !in_span(pc, cleanup->unwind, cleanup->unwind + 3); j++)
            {
                if (!spend(&t->table)) return false;
                if (n->ops[j].id == OP(POP_EXCEPT)) { value = record->parent_label; found = true; break; }
            }
        }
        for (const cleanup_copy *m = cleanup->copies; m; m = m->next)
        {
            if (!spend(&t->table)) return false;
            if (cleanup->with && m->pending == EXIT_EXCEPTION) continue;
            uint32_t first = m->first, end = m->end;
            if (cleanup->with && m->pending != EXIT_EXCEPTION)
            {
                if (!manager_copy_bounds(t, cleanup, m, &first, &end)) continue;
            }
            if (first && n->ops[first - 1].id == OP(SWAP) && n->ops[first - 1].arg == 2) --first;
            if (in_span(pc, first, end))
            {
                value = m->pending == EXIT_EXCEPTION
                    ? label(t, cleanup->unwind, cleanup->depth + (cleanup->with ? 2u : 1u), 1) : record->parent_label;
                found = true; *role = 3;
                if (cleanup->with && m->pending != EXIT_EXCEPTION) *role = 5;
            }
        }
    }
    if (r)
    {
        if (in_span(pc, r->first, r->protected_end) && record->try_members[pc]) value = label(t, r->dispatch, r->depth, 0), found = true;
        if (in_span(pc, r->dispatch, r->cleanup))
        {
            value = label(t, r->cleanup, r->depth + 1, 1); found = true; *role = 3;
            for (const exception_handler *h = r->handlers; h; h = h->following)
            {
                if (!spend(&t->table)) return false;
                if (h->name && in_span(pc, h->first, h->end)) value = label(t, h->end, r->depth + 1, 1);
                if (h->name && n->ops[pc].id == OP(SWAP) && pc + 1 < n->count
                    && n->ops[pc + 1].id == OP(POP_EXCEPT)) value = label(t, r->cleanup, r->depth + 1, 1);
                if (!in_span(pc, h->first, h->next)) continue;
                unsigned pops = 0;
                for (uint32_t j = pc + 1; j-- > h->first;)
                {
                    if (!spend(&t->table)) return false;
                    if (j != pc && (n->ops[j].flags & (PY_JUMP | PY_STOP))) break;
                    if (n->ops[j].id == OP(POP_EXCEPT)) ++pops;
                }
                if (pops)
                {
                    value = record->try_parent_label;
                    while (--pops) value = restore_label(t, value);
                }
            }
        }
        if (in_span(pc, r->cleanup, r->cleanup + 3)) value = record->try_parent_label, found = true, *role = 3;
    }
    const py_try_region *rc = record->try_copy;
    if (rc && t->table.owner[pc] != PY_NO_INDEX)
    {
        if (in_span(pc, rc->first, rc->protected_end) && record->try_copy_members && record->try_copy_members[pc])
            value = label(t, rc->dispatch, rc->depth, 0), found = true, *role = 5;
        if (in_span(pc, rc->dispatch, rc->cleanup))
        {
            value = label(t, rc->cleanup, rc->depth + 1, 1); found = true; *role = 5;
            for (const exception_handler *h = rc->handlers; h; h = h->following)
            {
                if (!spend(&t->table)) return false;
                if (h->name && in_span(pc, h->first, h->end)) value = label(t, h->end, rc->depth + 1, 1);
                if (h->name && n->ops[pc].id == OP(SWAP) && pc + 1 < n->count
                    && n->ops[pc + 1].id == OP(POP_EXCEPT)) value = label(t, rc->cleanup, rc->depth + 1, 1);
                if (!in_span(pc, h->first, h->next)) continue;
                unsigned pops = 0;
                for (uint32_t j = pc + 1; j-- > h->first;)
                {
                    if (!spend(&t->table)) return false;
                    if (j != pc && (n->ops[j].flags & (PY_JUMP | PY_STOP))) break;
                    if (n->ops[j].id == OP(POP_EXCEPT)) ++pops;
                }
                if (pops)
                {
                    value = record->try_parent_label;
                    while (--pops) value = restore_label(t, value);
                }
            }
        }
    }
    if (found) *owner = value;
    return found;
}
static bool machinery_owner(tree_proof *t, uint32_t pc, uint32_t *owner, unsigned *out_role)
{
    bool found = false;
    unsigned depth = 0, selected_role = 0;
    for (size_t i = 0; i < t->region_count; i++)
    {
        if (!spend(&t->table)) return false;
        const py_table_region *r = t->regions[i];
        uint32_t value; unsigned role;
        if (region_owner(t, r, pc, &value, &role) && (!found || (role >= 5 && selected_role < 5)
            || ((role >= 5) == (selected_role >= 5) && (r->source_depth > depth || (r->source_depth == depth && role > selected_role)))))
        { found = true; depth = r->source_depth; selected_role = role; *owner = value; }
    }
    *out_role = selected_role;
    return found;
}
static bool members(tree_proof *t, uint32_t first, uint32_t end, uint8_t **out)
{
    const py_norm *n = &t->table.c->norm;
    uint8_t *map = xdc_arena_alloc(t->table.temporary, n->count);
    if (!map || first > end || end > n->count) return false;
    memset(map, 0, n->count);
    if (first == end) { *out = map; return true; }
    size_t head = 0, tail = 0;
    t->table.queue[tail++] = first; map[first] = 1;
    while (head < tail)
    {
        if (!spend(&t->table)) return false;
        uint32_t pc = t->table.queue[head++];
        const py_op *p = n->ops + pc;
        uint32_t edges[2] = {pc + 1, (p->flags & PY_JUMP) ? p->target : PY_NO_INDEX};
        if ((p->flags & PY_STOP) || (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP) edges[0] = PY_NO_INDEX;
        for (unsigned j = 0; j < 2; j++)
            if (edges[j] >= first && edges[j] < end && !map[edges[j]])
            { map[edges[j]] = 1; t->table.queue[tail++] = edges[j]; }
    }
    *out = map;
    return true;
}
static bool table_tree_proof(py_source *s, py_code *c, xdc_arena *temporary)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !c->view.exception_table_size || !c->owners) return true;
    tree_proof t;
    memset(&t, 0, sizeof(t));
    t.table.s = s; t.table.c = c; t.base = PY_NO_INDEX;
    if (s->table_proof_serial == SIZE_MAX) goto limit;
    t.serial = ++s->table_proof_serial;
    if (!input_table(s, c, &t.table, temporary)) return false;
    /* A failed parent preparation can leave a partial protocol inventory.
     * Input admission checks original bytecode; source admission additionally
     * checks the complete recovered manager and named-handler inventory. */
    if (!managers(&t.table)) return false;
    size_t cap = 1;
    while (cap < c->norm.count * 2) cap <<= 1;
    t.mask = cap - 1;
    t.identities = xdc_arena_alloc(temporary, cap * sizeof(*t.identities));
    t.source_owner = xdc_arena_alloc(temporary, c->norm.count * sizeof(*t.source_owner));
    if (!t.identities || !t.source_owner) goto limit;
    for (size_t pc = 0; pc < c->norm.count; pc++) t.source_owner[pc] = UNPROVEN;
    memset(t.identities, 0, cap * sizeof(*t.identities));
    for (size_t i = 0; i < t.table.count; i++)
        if (wrapper(&t.table, (uint32_t)i)) { t.base = (uint32_t)i; break; }
    for (size_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(&t.table)) goto limit;
        identity_entry *e = identity(&t, c->owners[pc]);
        if (e) e->identity = c->owners[pc];
    }
    if (!tree_suite(&t, c->first, t.base, t.base, 0)
        || (!c->first && !tree_expr(&t, c->return_value, t.base, 0)))
    {
        py_reason(c->result, NULL, "exception table source-stack proof failed");
        return false;
    }
    t.regions = xdc_arena_alloc(temporary, c->norm.count * sizeof(*t.regions));
    if (!t.regions) goto limit;
    for (py_table_region *r = s->table_regions; r; r = r->next)
    {
        if (!spend(&t.table)) goto limit;
        if (r->ops != c->norm.ops || r->proof_serial != t.serial) continue;
        if (t.region_count >= c->norm.count) goto limit;
        if (r->try_region && !members(&t, r->try_region->first, r->try_region->protected_end, &r->try_members)) goto limit;
        if (r->try_copy && !members(&t, r->try_copy->first, r->try_copy->protected_end, &r->try_copy_members)) goto limit;
        if (r->cleanup_region && !members(&t, r->cleanup_region->body_first, r->cleanup_region->body_end, &r->cleanup_members)) goto limit;
        t.regions[t.region_count++] = r;
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(&t.table)) goto limit;
        uint32_t actual = t.table.owner[pc];
        if (c->norm.ops[pc].flags & PY_GEN_SKIP) continue;
        identity_entry *e = identity(&t, c->owners[pc]);
        if (c->norm.ops[pc].id == OP(NOP) && actual != PY_NO_INDEX
            && t.table.entries[actual].end == pc + 1
            && !wrapper(&t.table, actual) && (!e || e->statement_kind != PS_WHILE + 1u))
        {
            bool exit_marker = pc && !(c->norm.ops[pc - 1].flags & PY_STOP);
            for (uint32_t j = 0; j < c->norm.count; j++)
            {
                if (!spend(&t.table)) goto limit;
                if ((c->norm.ops[j].flags & PY_JUMP) && c->norm.ops[j].target == pc) exit_marker = false;
            }
            for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
            {
                if (!spend(&t.table)) goto limit;
                uint32_t finish;
                if (r->with && t.table.entries[actual].target == r->dispatch
                    && py_cleanup_with_copy(s, c, r, pc + 1, &finish)
                    && finish + 1 < c->norm.count && (c->norm.ops[finish].id == OP(RETURN_CONST)
                        || c->norm.ops[finish].id == OP(RETURN_VALUE) || c->norm.ops[finish + 1].id == OP(RETURN_VALUE))) exit_marker = true;
                for (const cleanup_copy *m = r->copies; m; m = m->next)
                {
                    if (m->pending != EXIT_EXCEPTION && m->first == pc + 1 && t.table.entries[actual].target != r->dispatch)
                        return reject(&t.table, pc, "exception table retains a popped inner try on the cleanup marker");
                    if ((m->pending == EXIT_RETURN || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && m->pending != EXIT_EXCEPTION)) && m->first == pc + 1
                        && t.table.entries[actual].target == r->dispatch) exit_marker = true;
                }
            }
            if (!exit_marker) return reject(&t.table, pc, "exception table retains a non-raising terminal marker");
        }
        bool comp_latch = false;
        if (c->norm.ops[pc].id == OP(JUMP_BACKWARD) && t.table.owner[pc] != PY_NO_INDEX)
            for (size_t j = 0; j < t.region_count; j++)
            {
                if (!spend(&t.table)) goto limit;
                const py_table_region *record = t.regions[j];
                const py_expr *ce = record->comprehension;
                if (ce && pc >= record->comp_restore_end && pc < record->comp_handler
                    && c->norm.ops[pc].target >= record->comp_first && c->norm.ops[pc].target < record->comp_end)
                { comp_latch = true; break; }
            }
        uint32_t expected;
        uint32_t machine = t.base;
        unsigned machine_role = 0;
        bool machine_found = machinery_owner(&t, pc, &machine, &machine_role);
        if (!s->work) goto limit;
        if (!e || !e->set)
        {
            expected = machine_found ? machine : t.base;
            if (c->norm.ops[pc].id == OP(RETURN_VALUE)
                || c->norm.ops[pc].raw.id == OP(RETURN_CONST)
                || ((c->norm.ops[pc].id == OP(LOAD_CONST) || c->norm.ops[pc].id == OP(LOAD_SMALL_INT))
                    && pc + 1 < c->norm.count && c->norm.ops[pc + 1].id == OP(RETURN_VALUE))) expected = t.base;
        }
        else expected = e->label;
        if (machine_found && machine_role >= 5) expected = machine;
        if (c->norm.ops[pc].raw.id == OP(RETURN_CONST)) expected = t.base;
        /* 3.12/3.13 pop a loop iterator in front of a constant return or jump;
         * the block optimizer drops the exception edge of the non-raising
         * POP_TOP / RETURN_CONST or POP_TOP / jump terminal block. */
        if (actual == PY_NO_INDEX && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)
            && c->norm.ops[pc].id == OP(POP_TOP) && pc + 1 < c->norm.count
            && (!e || !e->set || e->statement_kind != PS_EXPR + 1u)
            && (c->norm.ops[pc + 1].raw.id == OP(RETURN_CONST) || raw_jump(c->norm.ops + pc + 1)))
            expected = PY_NO_INDEX;
        /* A break drops an iterator after leaving a try inside the
         * loop. A try enclosing the for still protects the pop. */
        if (actual != PY_NO_INDEX && c->edges && pc + 1 < c->norm.count && c->norm.ops[pc].raw.id == OP(POP_TOP)
            && c->edges[pc + 1].kind == PY_EDGE_BREAK && c->norm.ops[pc + 1].raw.id == OP(JUMP_FORWARD))
        {
            const py_exception *entry = t.table.entries + actual;
            for (uint32_t j = 0; j < entry->first; j++)
            {
                if (!spend(&t.table)) goto limit;
                const py_op *head = c->norm.ops + j;
                /* A branch may split the enclosing handler into several
                 * spans. Compare the owner at FOR_ITER, not just the start
                 * of the particular span containing this POP_TOP. */
                if (head->id == OP(FOR_ITER) && head->target > pc + 1 && head->target <= c->norm.ops[pc + 1].target
                    && !equal_owner(&t.table, t.table.owner[j], actual))
                    return reject(&t.table, pc, "exception table of an inner try covers the iterator pop of a break");
            }
        }
        if (c->norm.ops[pc].raw.id == OP(COPY_FREE_VARS) || c->norm.ops[pc].raw.id == OP(MAKE_CELL)) expected = PY_NO_INDEX;
        /* Restoration instructions are compared to their complete COPY /
         * POP_EXCEPT / RERAISE epilogues by the input kernel. The source walk
         * separately proves the enclosing owner at those epilogues. */
        if (c->norm.ops[pc].raw.id == OP(POP_EXCEPT)) expected = actual;
        if (c->norm.ops[pc].raw.id == OP(PUSH_NULL) && pc + 1 < c->norm.count)
        {
            identity_entry *callee = identity(&t, c->owners[pc + 1]);
            if (callee && callee->set) expected = callee->label;
        }
        /* GET_ANEXT's exception edge ends iteration rather than restoring
         * lexical try protection. The suspension recognizer has validated
         * its exact SEND/YIELD/END_SEND protocol against the original table. */
        if (c->norm.ops[pc].flags & PY_ASYNC_FOR)
            expected = label(&t, c->norm.ops[pc].target, c->norm.ops[pc].arg, 0);
        for (size_t j = 0; j < t.region_count; j++)
        {
            if (!spend(&t.table)) goto limit;
            const py_table_region *record = t.regions[j];
            if (record->comprehension && ((record->comprehension->flags & 8u)
                    || (pc + 1 < c->norm.count && c->norm.ops[pc + 1].id == OP(JUMP_BACKWARD) && c->norm.ops[pc + 1].target < pc))
                && c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && pop_test(c->norm.ops + pc)
                && in_span(pc, record->comp_first, record->comp_end)) expected = PY_NO_INDEX;
        }
        if ((!e || !e->set) && pc >= 3 && pc + 1 < c->norm.count && c->norm.ops[pc + 1].id == OP(RETURN_VALUE)
            && c->norm.ops[pc - 1].id == OP(POP_TOP) && c->norm.ops[pc - 2].id == OP(POP_TOP)
            && (c->norm.ops[pc - 3].id == OP(POP_EXCEPT) || (pc >= 4 && c->norm.ops[pc - 3].id == OP(POP_TOP)
                && c->norm.ops[pc - 4].id == OP(POP_EXCEPT)))) expected = t.base;
        if (c->norm.ops[pc].raw.id == OP(END_FOR))
            for (uint32_t j = 0; j < c->norm.count; j++)
            {
                if (!spend(&t.table)) goto limit;
                const py_op *header = c->norm.ops + j;
                if (header->raw.id != OP(FOR_ITER) || header->raw.operands[0].value != c->norm.ops[pc].offset) continue;
                identity_entry *source = identity(&t, c->owners[j]);
                if (source && source->set) expected = source->label;
            }
        if ((!e || !e->set) && t.source_owner[pc] != UNPROVEN && pc + 1 < c->norm.count
            && c->norm.ops[pc + 1].id == OP(RETURN_VALUE)
            && (c->norm.ops[pc].raw.id == OP(LOAD_FAST_CHECK) || c->norm.ops[pc].raw.id == OP(LOAD_FAST)))
            expected = t.source_owner[pc];
        if ((!e || !e->set) && pc && pc + 1 < c->norm.count && c->norm.ops[pc + 1].id == OP(RETURN_VALUE)
            && (c->norm.ops[pc].raw.id == OP(LOAD_FAST) || c->norm.ops[pc].raw.id == OP(LOAD_FAST_CHECK))
            && (c->norm.ops[pc - 1].raw.id == OP(POP_EXCEPT) || (pc >= 4 && clear_name(&c->norm, pc - 4)))) expected = t.base;
        if (c->norm.ops[pc].id == OP(NOP) && (!e || !e->set || !e->statement_kind) && pc + 1 < c->norm.count)
        {
            identity_entry *next = identity(&t, c->owners[pc + 1]);
            if (next && next->set && next->label != t.base) expected = next->label;
        }
        if (c->norm.ops[pc].id == OP(NOP) && e && e->exit_set && e->statement_kind == PS_PASS + 1u) expected = e->exit_label;
        /* An explicit loop transfer's line marker precedes its cleanup.
         * The marker retains the statement's lexical entry stack while the
         * final jump uses the loop destination's already-popped stack. */
        if (c->norm.ops[pc].id == OP(NOP) && e && e->set
            && (e->statement_kind == PS_BREAK + 1u || e->statement_kind == PS_CONTINUE + 1u)) expected = e->entry_label;
        if (c->norm.ops[pc].id == OP(NOP) && e && e->set
            && (e->statement_kind == PS_TRY + 1u || e->statement_kind == PS_FINALLY + 1u)) expected = PY_NO_INDEX;
        /* The 3.12/3.13 block optimizer drops the handler of an empty
         * NOP-only block; a break/continue line marker then has no entry. */
        if (actual == PY_NO_INDEX && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)
            && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
            && c->norm.ops[pc].id == OP(NOP) && t.table.empty[pc] && e && e->set
            && (e->statement_kind == PS_BREAK + 1u || e->statement_kind == PS_CONTINUE + 1u))
            expected = PY_NO_INDEX;
        if (c->norm.ops[pc].id == OP(NOP))
        {
            if ((!e || !e->set || !e->statement_kind) && pc && raw_stop(c->norm.ops + pc - 1)
                && c->norm.ops[pc - 1].raw.id != OP(RETURN_CONST)
                && !(pc >= 2 && c->norm.ops[pc - 1].raw.id == OP(RETURN_VALUE)
                    && (c->norm.ops[pc - 2].raw.id == OP(LOAD_CONST) || c->norm.ops[pc - 2].raw.id == OP(LOAD_SMALL_INT)))
                && (!machine_found || machine_role == 1)) expected = PY_NO_INDEX;
            for (size_t j = 0; j < t.region_count; j++)
            {
                if (!spend(&t.table)) goto limit;
                const py_table_region *record = t.regions[j];
                if ((!e || !e->statement_kind || e->statement_kind == PS_PASS + 1u)
                    && record->try_region && record->try_region->protected_end == pc)
                {
                    const py_stmt *last = record->statement->body;
                    while (last && last->next) { if (!spend(&t.table)) goto limit; last = last->next; }
                    expected = !record->statement->orelse && ((last && last->kind == PS_IF)
                            || (record->cleanup_region && !record->cleanup_region->with))
                        ? record->try_parent_label : PY_NO_INDEX;
                }
                if ((!e || !e->statement_kind || e->statement_kind == PS_PASS + 1u)
                    && record->try_region && !record->statement->orelse && record->cleanup_region
                    && !record->cleanup_region->with && pc + 1 == record->cleanup_region->body_end)
                    expected = record->try_parent_label;
                const struct py_cleanup_region *r = record->cleanup_region;
                if (!r || !r->with) continue;
                for (const cleanup_copy *copy = r->copies; copy; copy = copy->next)
                {
                    if (!spend(&t.table)) goto limit;
                    if (copy->pending == EXIT_NORMAL && ((e && e->statement_kind == PS_PASS + 1u)
                            || (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && pc && raw_jump(c->norm.ops + pc - 1)))
                        && (copy->first == pc || copy->first == pc + 1)) expected = PY_NO_INDEX;
                }
            }
        }
        /* 3.11-3.13 omit a body entry for a non-raising NOP-only suite; the
         * dead handler copy still protects its own unwind island. */
        if (actual == PY_NO_INDEX && c->norm.ops[pc].id == OP(NOP)
            && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13))
            for (size_t j = 0; j < t.region_count; j++)
            {
                if (!spend(&t.table)) goto limit;
                const py_table_region *record = t.regions[j];
                const struct py_cleanup_region *r = record->cleanup_region;
                if (!r || r->with || r->dispatch >= c->norm.count
                    || c->norm.ops[r->dispatch].id != OP(PUSH_EXC_INFO)
                    || pc < r->body_first || pc >= r->body_end) continue;
                if (record->try_region && pc == record->try_region->protected_end && record->statement->body
                    && !record->statement->orelse) continue;
                expected = PY_NO_INDEX;
            }
        if (c->norm.ops[pc].id == OP(POP_TOP) && pc && (c->norm.ops[pc - 1].id == OP(POP_EXCEPT)
            || (pc >= 4 && clear_name(&c->norm, pc - 4))))
        {
            uint32_t pop = c->norm.ops[pc - 1].id == OP(POP_EXCEPT) ? pc - 1 : pc - 4, pentry = 0;
            while (pentry < t.table.count && t.table.entries[pentry].end <= pop) ++pentry;
            expected = pentry < t.table.count && t.table.entries[pentry].first <= pop ? pentry : PY_NO_INDEX;
        }
        const py_op *op = c->norm.ops + pc;
        /* A threaded test followed by a backward edge is a separate, empty
         * block in the compiler CFG. Its evaluating predecessors keep their
         * lexical handlers; these two non-raising edges have no handler. */
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && pop_test(op)
            && ((t.table.empty[pc] & 1) || ((t.table.empty[pc] & 2)
                && (!e || (e->statement_kind != PS_WHILE + 1u && e->statement_kind != PS_FINALLY + 1u))
                && (c->genexpr || (pc + 1 < c->norm.count && (!identity(&t, c->owners[pc + 1])
                    || identity(&t, c->owners[pc + 1])->statement_kind != PS_CONTINUE + 1u)))))) expected = PY_NO_INDEX;
        bool manager_exit_jump = false;
        if ((op->flags & (PY_JUMP | PY_COND)) == PY_JUMP)
            for (size_t j = 0; j < t.region_count; j++)
            {
                if (!spend(&t.table)) goto limit;
                const py_table_region *record = t.regions[j];
                const struct py_cleanup_region *r = record->cleanup_region;
                if (!r || !r->with) continue;
                for (const cleanup_copy *copy = r->copies; copy; copy = copy->next)
                {
                    uint32_t finish;
                    if (!spend(&t.table)) goto limit;
                    if (copy->pending == EXIT_NORMAL && py_cleanup_with_copy(s, c, r, copy->first, &finish)
                        && finish == pc) { expected = record->parent_label; manager_exit_jump = true; }
                }
            }
        if ((op->flags & (PY_JUMP | PY_COND)) == PY_JUMP)
        {
            bool popped_clause = false;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 12))
                for (size_t j = 0; j < t.region_count; j++)
                {
                    if (!spend(&t.table)) goto limit;
                    const py_try_region *r = t.regions[j]->try_region;
                    if (r && pc == r->protected_end && expected < t.table.count
                        && t.table.entries[expected].target != r->dispatch) popped_clause = true;
                }
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && t.table.empty[pc] && e && e->statement_kind == PS_BREAK + 1u
                && pc && c->norm.ops[pc - 1].raw.id == OP(JUMP_FORWARD)) expected = PY_NO_INDEX;
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && e && e->exit_set
                && e->statement_kind == PS_IF + 1u && op->id == OP(JUMP_FORWARD)) expected = e->exit_label;
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && t.table.empty[pc] && !popped_clause
                && !op->comp_filter_jump
                && (op->id == OP(JUMP_FORWARD) || op->id == OP(JUMP_BACKWARD_NO_INTERRUPT)) && !manager_exit_jump
                && (!e || e->statement_kind != PS_IF + 1u)
                && (!e || (e->statement_kind != PS_BREAK + 1u && e->statement_kind != PS_CONTINUE + 1u))
                && !(pc && c->norm.ops[pc - 1].raw.id == OP(POP_EXCEPT))
                && !(pc >= 4 && clear_name(&c->norm, pc - 4))) expected = PY_NO_INDEX;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 12) && op->id == OP(JUMP_BACKWARD) && !comp_latch
                && !op->comp_filter_jump
                && (!e || (e->statement_kind != PS_CONTINUE + 1u && e->statement_kind != PS_BREAK + 1u))
                && t.table.empty[pc] && expected < t.table.count && !wrapper(&t.table, expected))
            {
                bool popped = false, inside = false;
                for (size_t j = 0; j < t.region_count; j++)
                {
                    if (!spend(&t.table)) goto limit;
                    const py_try_region *r = t.regions[j]->try_region;
                    if (!r) continue;
                    popped |= pc == r->protected_end && t.table.entries[expected].target != r->dispatch;
                    inside |= t.table.entries[expected].target == r->dispatch && in_span(op->target, r->first, r->protected_end);
                }
                if (inside && !popped) expected = PY_NO_INDEX;
            }
            if (pc && (!e || (e->statement_kind != PS_BREAK + 1u && e->statement_kind != PS_CONTINUE + 1u))
                && (c->norm.ops[pc - 1].id == OP(POP_EXCEPT)
                || (pc >= 4 && clear_name(&c->norm, pc - 4))))
            {
                uint32_t pop = c->norm.ops[pc - 1].id == OP(POP_EXCEPT) ? pc - 1 : pc - 4;
                expected = restored_jump_owner(&t.table, op, t.table.owner[pop]);
            }
            else if (op->id == OP(JUMP_BACKWARD) && t.table.empty[pc] && !comp_latch
                && !op->comp_filter_jump
                && !popped_clause
                && !(t.table.leaders[pc] & 2)
                && !(pc && c->norm.ops[pc - 1].raw.id == OP(JUMP_FORWARD))
                && !(pc && c->norm.ops[pc - 1].raw.id == OP(RETURN_CONST))
                && !(expected < t.table.count && t.table.entries[expected].lasti && !wrapper(&t.table, expected)
                    && e && e->statement_kind != PS_WHILE + 1u && pc && !pop_test(c->norm.ops + pc - 1))
                && (c->genexpr || !e || (e->statement_kind != PS_CONTINUE + 1u && e->statement_kind != PS_BREAK + 1u))
                && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)) expected = PY_NO_INDEX;
            for (size_t record_index = 0; record_index < t.region_count; record_index++)
            {
                const py_table_region *record = t.regions[record_index];
                if (!spend(&t.table)) goto limit;
                const py_try_region *r = record->try_region;
                if (record->ops != c->norm.ops || record->proof_serial != t.serial || !r || pc < r->first || pc > r->protected_end
                    || op->target <= r->protected_end || op->target >= r->dispatch) continue;
                if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && expected < t.table.count && t.table.entries[expected].target == r->dispatch
                    && record->parent_label < t.table.count && t.table.entries[record->parent_label].lasti)
                    expected = record->parent_label;
            }
        }
        if (machine_found && machine_role == 3)
            for (size_t j = 0; j < t.region_count; j++)
            {
                if (!spend(&t.table)) goto limit;
                const py_table_region *record = t.regions[j];
                if (record->star.after && in_span(pc, record->star.dispatch, record->star.pop)) expected = machine;
            }
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && op->raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT) && pc >= 3
            && c->norm.ops[pc - 1].raw.id == OP(POP_TOP) && c->norm.ops[pc - 2].raw.id == OP(POP_TOP)
            && (c->norm.ops[pc - 3].raw.id == OP(POP_EXCEPT) || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && pc >= 4
                && c->norm.ops[pc - 3].raw.id == OP(POP_TOP) && c->norm.ops[pc - 4].raw.id == OP(POP_EXCEPT))))
            for (size_t j = 0; j < t.region_count; j++)
            {
                if (!spend(&t.table)) goto limit;
                const py_table_region *record = t.regions[j];
                const struct py_cleanup_region *r = record->cleanup_region;
                if (r && r->with && in_span(pc, r->dispatch, r->handler_end))
                    expected = record->exit_set ? record->exit_label : record->parent_label;
            }
        /* CPython leaves the jump from the async else to the shared
         * terminal outside the StopIteration wrapper. */
        if (c->edges && c->edges[pc].kind == PY_EDGE_THREADED && py_async_else_header(c, pc) != PY_NO_INDEX)
            expected = PY_NO_INDEX;
        if (actual == PY_NO_INDEX && c->edges && c->edges[pc].kind == PY_EDGE_CLONED_EXIT)
            expected = PY_NO_INDEX;
        if (op->comp_filter_jump && actual == PY_NO_INDEX) expected = PY_NO_INDEX;
        if (equal_owner(&t.table, actual, expected)) continue;
        if ((c->norm.ops[pc].id == OP(SWAP) || (c->norm.ops[pc].id == OP(POP_TOP)
                && (!e || !e->set || !e->statement_kind || e->statement_kind == PS_BREAK + 1u))) && return_plumbing(&t, pc))
            expected = t.base;
        if (c->norm.ops[pc].id == OP(POP_TOP) && (!e || !e->set || !e->statement_kind))
        {
            uint32_t tail = pc + 1;
            while (tail < c->norm.count && (c->norm.ops[tail].id == OP(POP_TOP) || c->norm.ops[tail].id == OP(SWAP)))
            { if (!spend(&t.table)) goto limit; ++tail; }
            if (tail < c->norm.count && (c->norm.ops[tail].flags & (PY_JUMP | PY_COND)) == PY_JUMP)
            {
                identity_entry *exit = identity(&t, c->owners[tail]);
                if (exit && exit->set && (exit->statement_kind == PS_BREAK + 1u || exit->statement_kind == PS_CONTINUE + 1u)) expected = exit->label;
            }
        }
        if (equal_owner(&t.table, actual, expected)) continue;
        for (size_t record_index = 0; record_index < t.region_count; record_index++)
        {
            const py_table_region *record = t.regions[record_index];
            if (!spend(&t.table)) goto limit;
            const struct py_cleanup_region *r = record->cleanup_region;
            if (record->ops != c->norm.ops || record->proof_serial != t.serial || !r || record->statement->identity != c->owners[pc]) continue;
            if (!r->with && pc == r->body_first && r->first == r->body_first)
                expected = record->try_region ? label(&t, record->try_region->dispatch, record->try_region->depth, 0)
                    : record->star.after ? label(&t, record->star.dispatch, record->star.depth, 0)
                    : label(&t, r->dispatch, r->depth, 0);
            for (const cleanup_copy *m = r->copies; m; m = m->next)
            {
                if (!spend(&t.table)) goto limit;
                if (m->pending == EXIT_EXCEPTION && pc >= m->first && pc < m->end)
                    expected = label(&t, r->unwind, r->depth + 1, 1);
            }
        }
        if (equal_owner(&t.table, actual, expected)) continue;
        return owner_mismatch(&t.table, pc, actual, expected, e ? e->statement_kind : 0);
    }
    if (!s->work) goto limit;
    return true;
limit:
    py_reason(c->result, NULL, "exception table source-stack proof node/allocation/work limit");
    return false;
}
bool py_table_tree_proof(py_source *s, py_code *c)
{
    xdc_arena temporary;
    xdc_arena_init(&temporary, s->arena.used <= s->arena.limit ? s->arena.limit - s->arena.used : 0);
    bool accepted = table_tree_proof(s, c, &temporary);
    xdc_arena_free(&temporary);
    return accepted;
}
/* K76: read-only views of the recorded regions for the handler-block order proof. */
const struct py_try_region *py_table_statement_try(py_source *s, const py_code *c, const py_stmt *st)
{
    py_table_region *r = region_find(s, c, st);
    return r && !r->cleanup_region && !r->star.after && !r->comprehension ? r->try_region : NULL;
}
bool py_table_comprehension_handler(py_source *s, const py_code *c, const py_expr *e, uint32_t *handler)
{
    for (py_table_region *r = s->table_regions; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->ops == c->norm.ops && r->comprehension == e)
        {
            *handler = r->comp_handler;
            return true;
        }
    }
    return false;
}
