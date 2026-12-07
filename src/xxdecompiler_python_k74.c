/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k74.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_r8.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

/* Frame blocks of the 3.6/3.7 compiler and the runtime blocks they own.
 *
 *   compiler frame block           runtime block at an exit inside it
 *   LOOP (for/while body)          SETUP_LOOP block
 *   EXCEPT (try body)              SETUP_EXCEPT block
 *   FINALLY_TRY (handler body)     EXCEPT_HANDLER block of that SETUP_EXCEPT
 *   FINALLY_TRY (bound handler)    SETUP_FINALLY name cleanup inside it
 *   FINALLY_TRY (try/finally body) SETUP_FINALLY block
 *   FINALLY_TRY (with body)        SETUP_WITH / SETUP_ASYNC_WITH block
 *   FINALLY_END (finally suite)    none on normal entry, EXCEPT_HANDLER on
 *                                  exceptional entry: never one static state
 *
 * `continue` is JUMP_ABSOLUTE when the innermost frame block is the loop and
 * CONTINUE_LOOP otherwise; it is a syntax error below a finally suite.
 * `break` is always BREAK_LOOP. Both leave every block above the loop block
 * to the interpreter: there is no POP_BLOCK, POP_EXCEPT or cleanup call in
 * the instruction stream, so the proof has to replay the runtime unwind. */
enum { K74_EXCEPT = 1, K74_HANDLER, K74_FINALLY, K74_WITH, K74_FINALLY_END };
enum { K74_UNSEEN = 0, K74_OPEN, K74_DONE };
typedef struct k74_record
{
    uint32_t pc, loop, count, drop;
    uint8_t state, matched;
    uint32_t setup[PY_K74_CHAIN];
    uint8_t kind[PY_K74_CHAIN];
} k74_record;
typedef struct py_k74_facts
{
    const uint32_t *scope, *pop;
    uint32_t *slot; /* Per operation: 1-based exit record. */
    k74_record *exits;
    uint32_t count;
    bool used; /* Some exit or block close has no older proof. */
} py_k74_facts;

static py_k74_facts *facts(const py_norm *n)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    return f ? f->k74 : NULL;
}
static k74_record *exit_at(const py_norm *n, uint32_t pc)
{
    py_k74_facts *f = facts(n);
    return f && pc < n->count && f->slot[pc] ? f->exits + f->slot[pc] - 1 : NULL;
}
bool py_k74_recorded(const py_norm *n)
{
    return facts(n) != NULL;
}
bool py_k74_used(const py_norm *n)
{
    const py_k74_facts *f = facts(n);
    return f && f->used;
}
unsigned py_k74_exit(const py_norm *n, uint32_t pc)
{
    if (pc >= n->count) return 0;
    const py_op *p = n->ops + pc;
    if (!(p->flags & PY_LEGACY_LOOP)) return 0;
    if (p->raw.id == OP(CONTINUE_LOOP)) return p->id == OP(JUMP_ABSOLUTE) ? 1u : 0u;
    if (p->raw.id != OP(BREAK_LOOP)) return 0;
    if ((p->id == OP(POP_TOP) || p->id == OP(NOP)) && pc + 1 < n->count
        && n->ops[pc + 1].raw.id == OP(BREAK_LOOP) && n->ops[pc + 1].offset == p->offset) return 2;
    return p->id == OP(JUMP_FORWARD) ? 3u : 0u;
}
uint32_t py_k74_loop(const py_norm *n, uint32_t pc)
{
    const k74_record *e = exit_at(n, pc);
    return e ? e->loop : PY_NO_INDEX;
}
bool py_k74_unpopped(const py_norm *n, uint32_t setup, uint32_t pc)
{
    if (setup >= pc || pc >= n->count) return false;
    const py_op *p = n->ops + setup;
    return p->target == pc && pc >= setup + 2 && p->raw.size == 2
        && (p->raw.id == OP(SETUP_EXCEPT) || p->raw.id == OP(SETUP_FINALLY) || p->raw.id == OP(SETUP_WITH)
            || p->raw.id == OP(SETUP_ASYNC_WITH))
        && n->ops[pc - 1].raw.id == OP(RETURN_VALUE);
}
bool py_k74_continue(const py_norm *n, const uint32_t *scope, const uint32_t *pop, uint32_t loop, uint32_t pc, size_t *work)
{
    if (loop == PY_NO_INDEX || loop >= pc || pc >= n->count || scope[pc] != loop || pop[loop] == PY_NO_INDEX
        || pop[loop] <= pc || pop[loop] >= n->count || n->ops[loop].raw.id != OP(SETUP_LOOP)) return false;
    uint32_t header = loop + 1, iterators = 0;
    for (uint32_t i = loop + 1; i < pop[loop]; ++i)
    {
        if (!*work) return false;
        --*work;
        if (scope[i] != loop || n->ops[i].raw.id != OP(FOR_ITER) || n->ops[i].target != pop[loop]) continue;
        header = i;
        ++iterators;
    }
    if (iterators > 1 || (iterators && (header < loop + 2 || n->ops[header - 1].raw.id != OP(GET_ITER)))) return false;
    /* The peephole pass retargets CONTINUE_LOOP through an unconditional
     * jump; a header that is one has no single compiler spelling here. */
    const py_op *target = n->ops + header;
    if (target->raw.id == OP(JUMP_ABSOLUTE) || target->raw.id == OP(JUMP_FORWARD)) return false;
    /* The operand is the header's absolute address in its minimal width: a
     * wider prefix would record instructions the peephole pass deleted. */
    uint32_t arg = n->ops[pc].raw_arg;
    uint32_t size = arg > 0xffffffu ? 8u : arg > 0xffffu ? 6u : arg > 0xffu ? 4u : 2u;
    return n->ops[pc].raw.id == OP(CONTINUE_LOOP) && n->ops[pc].target == header && n->ops[pc].raw.size == size
        && arg == n->ops[header].offset;
}
bool py_k74_note(py_norm *n, xdc_arena *arena, const uint32_t *scope, const uint32_t *pop, bool used)
{
    py_legacy_cleanup_facts *shared = py_legacy_cleanup_facts_at(n);
    if (!shared) return false;
    uint32_t count = 0;
    for (uint32_t pc = 0; pc < n->count; ++pc)
        if (py_k74_exit(n, pc) == 1 || py_k74_exit(n, pc) == 2) ++count;
    shared->k74 = NULL;
    if (!count && !used) return true;
    py_k74_facts *f = (py_k74_facts *)xdc_arena_alloc(arena, sizeof(*f));
    if (!f) return false;
    f->scope = scope;
    f->pop = pop;
    f->count = count;
    f->used = used;
    f->slot = (uint32_t *)xdc_arena_alloc(arena, n->count * sizeof(uint32_t));
    f->exits = (k74_record *)xdc_arena_alloc(arena, (count + 1) * sizeof(*f->exits));
    if (!f->slot || !f->exits) return false;
    memset(f->slot, 0, n->count * sizeof(uint32_t));
    memset(f->exits, 0, count * sizeof(*f->exits));
    count = 0;
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        unsigned kind = py_k74_exit(n, pc);
        if (kind != 1 && kind != 2) continue;
        f->exits[count].pc = pc;
        f->exits[count].loop = scope[pc];
        f->slot[pc] = ++count;
        if (kind == 2) f->slot[pc + 1] = count;
    }
    shared->k74 = f;
    return true;
}
uint32_t py_k74_drop(const py_norm *n, uint32_t pc)
{
    const k74_record *e = exit_at(n, pc);
    return e && e->pc == pc && e->state == K74_DONE ? e->drop : 0;
}
bool py_k74_begin(const py_norm *n, uint32_t pc)
{
    k74_record *e = exit_at(n, pc);
    if (!e || e->pc != pc) return false;
    e->count = 0;
    e->drop = 0;
    e->state = K74_OPEN;
    e->matched = 0;
    return true;
}
bool py_k74_cross(const py_norm *n, uint32_t pc, uint32_t setup, bool handler, uint32_t level, int64_t depth)
{
    k74_record *e = exit_at(n, pc);
    if (!e || e->state != K74_OPEN || e->count == PY_K74_CHAIN || setup >= n->count || setup <= e->loop
        || setup >= pc || (e->count && setup >= e->setup[e->count - 1])) return false;
    const py_op *p = n->ops + setup;
    unsigned kind = 0;
    if (!(p->flags & PY_SETUP) || p->raw.size != 2) return false;
    /* The interpreter pops an EXCEPT_HANDLER block down to its saved
     * exception triple and restores it; other blocks pop to their level. */
    if (p->raw.id == OP(SETUP_EXCEPT)) kind = handler ? K74_HANDLER : K74_EXCEPT;
    else
    {
        /* A pending break/continue runs the finally suite or the manager
         * exit and resumes the unwind at END_FINALLY. Only a proven shared
         * cleanup protocol, entered here as its protected body, has that
         * single continuation; a bound handler name cleanup is not replayed. */
        const py_legacy_cleanup *shared = py_legacy_cleanup_setup(n, setup);
        if (handler || !shared || shared->binding || shared->terminal || pc <= shared->first || pc >= shared->body_end) return false;
        kind = shared->with ? K74_WITH : K74_FINALLY;
    }
    if (depth < (int64_t)level + (handler ? 3 : 0)) return false;
    e->drop += (uint32_t)(depth - (int64_t)level);
    e->setup[e->count] = setup;
    e->kind[e->count++] = (uint8_t)kind;
    return true;
}
bool py_k74_arrive(const py_norm *n, uint32_t pc, int64_t loop_depth, int64_t depth)
{
    k74_record *e = exit_at(n, pc);
    if (!e || e->state != K74_OPEN || loop_depth < 0) return false;
    unsigned kind = py_k74_exit(n, pc);
    /* CONTINUE_LOOP exists only below a frame block other than the loop.
     * BREAK_LOOP pops the loop block too: a for loop keeps exactly its
     * iterator above that level, a while loop nothing. */
    if (kind == 1 ? !e->count : depth != loop_depth + (n->ops[pc].id == OP(POP_TOP) ? 1 : 0)) return false;
    e->state = K74_DONE;
    return true;
}

typedef struct k74_walk
{
    py_source *s;
    const py_code *c;
    uint8_t kind[64];
    unsigned count, loops;
    bool loop;
} k74_walk;
static bool tick(k74_walk *w)
{
    if (!w->s->work) return false;
    --w->s->work;
    return true;
}
static unsigned loop_depth(const py_k74_facts *f, uint32_t loop)
{
    unsigned depth = 0;
    while (loop != PY_NO_INDEX && depth < 65) { loop = f->scope[loop]; ++depth; }
    return depth;
}
static bool owned(k74_walk *w, const py_stmt *st)
{
    const py_code *c = w->c;
    const py_norm *n = &c->norm;
    const py_k74_facts *f = facts(n);
    bool jump = false;
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        if (!tick(w)) return false;
        if (c->owners[pc] != st->identity) continue;
        const py_op *p = n->ops + pc;
        unsigned kind = py_k74_exit(n, pc);
        if (kind == 2) continue; /* The statement owns the transfer half. */
        if (!kind)
        {
            /* An ordinary jump is the compiler's continue directly in the
             * loop body. No other instruction belongs to these statements. */
            if (st->kind != PS_CONTINUE || p->raw.id != OP(JUMP_ABSOLUTE) || w->count
                || (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP) return false;
            jump = true;
            continue;
        }
        if (!f->slot[pc]) return false;
        k74_record *e = f->exits + f->slot[pc] - 1;
        if ((kind == 1) != (st->kind == PS_CONTINUE) || e->state != K74_DONE || e->matched
            || e->count != w->count || loop_depth(f, e->loop) != w->loops) return false;
        for (unsigned i = 0; i < e->count; ++i)
            if (e->kind[i] != w->kind[w->count - 1 - i]) return false;
        e->matched = 1;
        jump = true;
    }
    return jump || !w->count;
}
static bool walk(k74_walk *w, const py_stmt *first, unsigned depth);
static bool suite(k74_walk *w, const py_stmt *first, unsigned kind, unsigned depth)
{
    if (!first) return true;
    if (!kind) return walk(w, first, depth);
    if (w->count == 64) return false;
    w->kind[w->count++] = (uint8_t)kind;
    bool ok = walk(w, first, depth);
    --w->count;
    return ok;
}
static bool walk(k74_walk *w, const py_stmt *first, unsigned depth)
{
    if (depth > 64) return false;
    for (const py_stmt *st = first; st; st = st->next)
    {
        if (!tick(w)) return false;
        switch (st->kind)
        {
        case PS_BREAK: case PS_CONTINUE:
            if (!w->loop || !owned(w, st)) return false;
            break;
        case PS_FOR: case PS_WHILE:
        {
            k74_walk inner = *w;
            inner.count = 0;
            inner.loop = true;
            ++inner.loops;
            if (!walk(&inner, st->body, depth + 1) || !walk(w, st->orelse, depth + 1)) return false;
            break;
        }
        case PS_TRY:
        {
            unsigned outer = w->count;
            if (st->finalbody)
            {
                if (w->count == 64) return false;
                w->kind[w->count++] = K74_FINALLY;
            }
            bool ok = suite(w, st->body, st->handlers ? K74_EXCEPT : 0, depth + 1) && walk(w, st->orelse, depth + 1);
            for (const py_handler *h = st->handlers; ok && h; h = h->next)
            {
                if (!tick(w) || w->count == 64) return false;
                w->kind[w->count++] = K74_HANDLER;
                ok = suite(w, h->body, h->name ? K74_FINALLY : 0, depth + 1);
                --w->count;
            }
            w->count = outer;
            if (!ok || !suite(w, st->finalbody, K74_FINALLY_END, depth + 1)) return false;
            break;
        }
        case PS_FINALLY:
            if (!suite(w, st->body, K74_FINALLY, depth + 1) || !suite(w, st->orelse, K74_FINALLY_END, depth + 1)) return false;
            break;
        case PS_WITH:
            if (!suite(w, st->body, K74_WITH, depth + 1)) return false;
            break;
        case PS_DEF:
            break;
        default:
            if (!walk(w, st->body, depth + 1) || !walk(w, st->orelse, depth + 1)
                || !suite(w, st->finalbody, K74_FINALLY_END, depth + 1)) return false;
            for (const py_handler *h = st->handlers; h; h = h->next)
                if (!suite(w, h->body, K74_HANDLER, depth + 1)) return false;
            break;
        }
    }
    return true;
}
/* The peephole pass threads a jump to an unconditional jump only when the
 * final address fits the instruction's width, and it deletes the dead
 * epilogue behind every RETURN_VALUE after the widths were chosen. A jump
 * that stayed unthreaded for its width, with a final target so close to the
 * width boundary that the deleted bytes of an `else` behind a return could
 * decide it, has a layout the recovered flat suites need not reproduce.
 * A jump to an unconditional jump whose final address fits is not the
 * pass's one-step output either. Both are refused where the replay is used:
 * only a jump whose final address is clearly beyond its width stays. */
static bool widths(py_source *s, const py_code *c, bool replay)
{
    const py_norm *n = &c->norm;
    uint32_t returns = 0;
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        returns += n->ops[pc].raw.id == OP(RETURN_VALUE);
    }
    uint64_t slack = replay ? (uint64_t)returns * 4u + 4u : 0u;
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        const py_op *p = n->ops + pc;
        if (!s->work) return false;
        --s->work;
        if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) continue;
        uint64_t offset = p->raw.operands[0].value;
        if (offset >= c->view.metadata.code_size || (offset & 1u) || n->offsets[offset / 2] == PY_NO_INDEX) return false;
        const py_op *t = n->ops + n->offsets[offset / 2];
        if (t->raw.id != OP(JUMP_FORWARD) && t->raw.id != OP(JUMP_ABSOLUTE)) continue;
        if (t == p) continue; /* I11: a jump to itself (`while True: pass`) is its own threading */
        if (!t->raw.operand_count || t->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) return false;
        uint64_t final = t->raw.operands[0].value, room = p->raw.size >= 8 ? UINT64_C(0xffffffff)
            : p->raw.size >= 6 ? UINT64_C(0xffffff) : p->raw.size >= 4 ? UINT64_C(0xffff) : UINT64_C(0xff);
        /* FOR_ITER is never threaded. A relative setup is threaded only
         * forward, and its operand is the distance. */
        if (p->raw.id == OP(FOR_ITER)) continue;
        if (p->raw.id != OP(JUMP_FORWARD) && p->raw.id != OP(JUMP_ABSOLUTE) && p->raw.id != OP(CONTINUE_LOOP)
            && !(p->flags & PY_COND) && p->raw.id != OP(POP_JUMP_IF_FALSE) && p->raw.id != OP(POP_JUMP_IF_TRUE))
        {
            uint64_t next = (uint64_t)p->offset + p->raw.size;
            if (final < next) continue;
            final -= next;
        }
        if (final > room)
        {
            if (final <= room + slack) return false;
            continue;
        }
        final = t->raw.operands[0].value;
        /* The final address fits, so the pass threaded this jump once. It
         * still names an unconditional jump only when its own first target
         * was another unconditional jump in front of this one: that witness
         * names this target, or was threaded through it to the same end. */
        uint32_t target = n->offsets[offset / 2];
        bool witness = false;
        for (uint32_t j = 0; !witness && j < n->count; ++j)
        {
            const py_op *q = n->ops + j;
            if (!s->work) return false;
            --s->work;
            if (j == pc || j == target || (q->raw.id != OP(JUMP_FORWARD) && q->raw.id != OP(JUMP_ABSOLUTE))
                || !q->raw.operand_count || q->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) continue;
            witness = (uint64_t)q->raw.operands[0].value == offset
                || ((uint64_t)q->raw.operands[0].value == final && py_r8_late_witness(c, pc, target, j, final)); /* R8 */
        }
        if (!witness) return false;
    }
    return true;
}
bool py_k74_threaded(py_source *s, const py_code *c)
{
    if (widths(s, c, false)) return py_r8_width_history(s, c); /* R8 */
    py_reason(c->result, NULL, !s->work ? "legacy loop exit ownership work limit"
        : "legacy jump to an unconditional jump is not threaded although its final address fits");
    return false;
}
bool py_k74_statements(py_source *s, const py_code *c)
{
    py_k74_facts *f = facts(&c->norm);
    if (!f) return false;
    if (f->used && !widths(s, c, true))
    {
        py_reason(c->result, NULL, !s->work ? "legacy loop exit ownership work limit"
            : "legacy unthreaded jump width may retain a deleted epilogue; replayed block exits are not admitted");
        return false;
    }
    k74_walk w;
    memset(&w, 0, sizeof(w));
    w.s = s;
    w.c = c;
    for (uint32_t i = 0; i < f->count; ++i) f->exits[i].matched = 0;
    if (!walk(&w, c->first, 0))
    {
        py_reason(c->result, NULL, !s->work ? "legacy loop exit ownership work limit"
            : "legacy loop exit does not unwind exactly the frame blocks of its source statement");
        return false;
    }
    for (uint32_t i = 0; i < f->count; ++i)
    {
        const k74_record *e = f->exits + i;
        /* A replayed unwind that no break/continue statement owns would be
         * printed as something else, or not at all. */
        if (e->state != K74_UNSEEN && e->count && !e->matched)
        {
            py_reason(c->result, c->norm.ops + e->pc, "legacy runtime loop exit has no break/continue statement owner");
            return false;
        }
    }
    return true;
}
