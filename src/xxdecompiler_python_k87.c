/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k87.h"
#include "xxdecompiler_python_k92.h" /* K92 */
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_k69.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}

/* Block machinery and exception-match spellings never belong to a decision. */
static bool machinery(const py_op *op)
{
    switch (op->raw.id)
    {
    case OP(SETUP_LOOP): case OP(SETUP_EXCEPT): case OP(SETUP_FINALLY): case OP(SETUP_WITH):
    case OP(SETUP_ASYNC_WITH): case OP(SETUP_ANNOTATIONS): case OP(POP_BLOCK): case OP(POP_EXCEPT):
    case OP(END_FINALLY): case OP(BEGIN_FINALLY): case OP(CALL_FINALLY): case OP(POP_FINALLY):
    case OP(WITH_CLEANUP_START): case OP(WITH_CLEANUP_FINISH): case OP(WITH_EXCEPT_START): case OP(RERAISE):
    case OP(JUMP_IF_NOT_EXC_MATCH): case OP(BUILD_TUPLE_UNPACK_WITH_CALL):
        return true;
    case OP(COMPARE_OP):
        return op->raw_arg >= 10;
    default:
        return false;
    }
}

bool py_k87_legacy_decision(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    const py_exception *transfer = NULL;
    if (!s || !c || !legacy(c) || first >= end || end > c->norm.count) return false;
    /* The peephole pass threads every conditional jump aimed at an
     * unconditional jump to that jump's target. A code object that still has
     * such an edge anywhere is not plain compiler output; its decisions keep
     * the older refusal (other statements of it are recovered on that
     * assumption once a decision is). */
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *op = c->norm.ops + pc;
        if (!s->work) return false;
        --s->work;
        if ((op->flags & (PY_JUMP | PY_COND)) == (PY_JUMP | PY_COND) && op->target < c->norm.count
            && (c->norm.ops[op->target].raw.id == OP(JUMP_FORWARD) || c->norm.ops[op->target].raw.id == OP(JUMP_ABSOLUTE)))
            return false;
    }
    for (uint32_t pc = first; pc < end; pc++)
    {
        const py_exception *entry = NULL;
        const py_op *op = c->norm.ops + pc;
        if (!s->work) return false;
        --s->work;
        if ((op->flags & (PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP | PY_LEGACY_DEAD)) || (c->exc_skip && c->exc_skip[pc])
            || machinery(op)) return false;
        /* Pre-3.8 jump threading can retain an EXTENDED_ARG layout history
         * (as py_legacy_protected_uniform); no spelling proof for it here. */
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 7) && op->raw.size != 2) return false;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (e->first <= pc && pc < e->end)
            {
                if (entry) return false;
                entry = e;
            }
            /* A handler entering the span is an alternate entry. */
            if (e->target >= first && e->target < end) return false;
        }
        if (pc == first) transfer = entry;
        else if ((entry == NULL) != (transfer == NULL)
            || (entry && (entry->target != transfer->target || entry->depth != transfer->depth
                || entry->lasti != transfer->lasti || entry->handler_items != transfer->handler_items))) return false;
    }
    return true;
}

bool py_k87_jump_not(const py_code *c, uint32_t test, bool leaf, bool invert_none)
{
    if (!c || !c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 7) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9))
        return false;
    if (!leaf) return true;
    if (test >= c->norm.count || !test || invert_none) return false;
    const py_op *p = c->norm.ops + test, *value = p - 1;
    if (p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) return false;
    if (p->raw.id != p->id) return false;
    if (value->id == OP(IS_OP) || value->id == OP(CONTAINS_OP) || value->id == OP(UNARY_NOT)) return false;
    if (value->id == OP(COMPARE_OP) && value->raw.id == OP(COMPARE_OP) && value->raw_arg >= 6) return false;
    return true;
}

/* The handler of a try/except block setup, or PY_NO_INDEX. */
static uint32_t except_handler(const py_code *c, const py_op *p)
{
    if (!(p->flags & (PY_JUMP | PY_SETUP)) || p->target >= c->norm.count) return PY_NO_INDEX;
    if (p->raw.id == OP(SETUP_EXCEPT) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 7)) return p->target;
    if (p->raw.id == OP(SETUP_FINALLY) && (c->view.mode == XXBYTE_PYTHON_MODE(3, 8) || py_k92_graph39(c)) /* K92: 3.9 */
        && (c->norm.ops[p->target].raw.id == OP(DUP_TOP) || c->norm.ops[p->target].raw.id == OP(POP_TOP))) return p->target;
    return PY_NO_INDEX;
}

/* Every exception entry that meets [first, join] either covers all of it or
 * lies inside it with its handler; the span keeps plain two-byte spellings
 * (pre-3.8 EXTENDED_ARG layout history has no proof here). */
static bool balanced(py_source *s, const py_code *c, uint32_t first, uint32_t join)
{
    if (join - first > 4096 || c->exception_count > 256) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->first > join || e->end <= first) continue;
        if (e->first <= first && e->end > join) continue;
        if (e->first <= first || e->end > join || e->target <= first || e->target >= join) return false;
    }
    for (uint32_t pc = first; pc <= join; pc++)
    {
        const py_op *p = c->norm.ops + pc;
        if (!s->work) return false;
        --s->work;
        /* Dead compiler epilogues (PY_LEGACY_DEAD, the arm's exit jump behind
         * a dispatch END_FINALLY among them) are left to their own proofs. */
        if (p->flags & (PY_GEN_SKIP | PY_GEN_EXPR)) return false;
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 7) && p->raw.size != 2) return false;
    }
    return true;
}

uint32_t py_k87_threaded_target(py_source *s, const py_code *c, uint32_t pc, uint32_t end)
{
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8)
        || !c->exception_count || c->genexpr || c->norm.generator || pc >= end || end >= c->norm.count)
        return PY_NO_INDEX;
    const py_op *p = c->norm.ops + pc, *skip = c->norm.ops + end;
    if ((p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) || p->raw.id != p->id) return PY_NO_INDEX;
    if ((skip->flags & (PY_JUMP | PY_COND)) != PY_JUMP || (skip->flags & (PY_GEN_SKIP | PY_SETUP))
        || (skip->raw.id != OP(JUMP_FORWARD) && skip->raw.id != OP(JUMP_ABSOLUTE))) return PY_NO_INDEX;
    /* The pass threads the test one hop: it names exactly what the arm's exit
     * jump names, a continuation behind that jump. */
    if (skip->target <= end || skip->target >= c->norm.count || p->target != skip->target
        || !balanced(s, c, pc, end)) return PY_NO_INDEX;
    return end;
}

bool py_k87_protected_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool reached = false;
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || (c->view.mode > XXBYTE_PYTHON_MODE(3, 8) && !py_k92_graph39(c)) /* K92 */
        || !c->exception_count || first >= end || end > c->norm.count || join >= c->norm.count || !c->block_count
        || c->block_count > XDC_GRAPH_MAX_BLOCKS || !c->block_at || !c->block_first) return false;
    queue[tail++] = c->block_at[first];
    seen[queue[0]] = 1;
    while (head < tail)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t block = queue[head++];
        uint32_t start = c->block_first[block];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!next || next > c->norm.count || start >= next) return false;
        if (join >= start && join < next)
        {
            reached = true;
            continue;
        }
        uint32_t successors[3] = {PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX};
        /* A block setup inside the block adds its handler. */
        for (uint32_t pc = start; pc < next; pc++)
        {
            if (!s->work) return false;
            --s->work;
            uint32_t handler = except_handler(c, c->norm.ops + pc);
            if (handler == PY_NO_INDEX) continue;
            if (successors[2] != PY_NO_INDEX) return false;
            successors[2] = handler;
        }
        const py_op *op = c->norm.ops + next - 1;
        /* The compiler's view of END_FINALLY: it falls through. */
        if (op->raw.id == OP(END_FINALLY) || (py_k92_graph39(c) && py_k92_binding_reraise(c, next - 1))) /* K92: 3.9 RERAISE */
            successors[0] = next;
        else if (op->flags & PY_STOP)
        {
            if (op->id != OP(RETURN_VALUE) && op->id != OP(RAISE_VARARGS)) return false;
        }
        else
        {
            successors[0] = next;
            if ((op->flags & PY_JUMP) && !(op->flags & PY_SETUP))
            {
                successors[0] = op->target;
                if (op->flags & PY_COND) successors[1] = next;
            }
        }
        for (unsigned i = 0; i < 3; i++)
        {
            uint32_t pc = successors[i];
            if (pc == PY_NO_INDEX) continue;
            if (pc == join) { reached = true; continue; }
            if (pc < first || pc >= end) return false;
            uint32_t target = c->block_at[pc];
            if (!seen[target])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[target] = 1;
                queue[tail++] = target;
            }
        }
    }
    return reached;
}

/* A suite whose last statement falls through to its end. */
static bool k87_falls(const py_stmt *suite)
{
    const py_stmt *last = suite;
    if (!last) return false;
    while (last->next) last = last->next;
    return last->kind != PS_RETURN && last->kind != PS_RAISE && last->kind != PS_BREAK && last->kind != PS_CONTINUE;
}
static bool k87_finally_else(py_source *s, const py_stmt *first, unsigned depth)
{
    if (depth > 64) return false;
    for (const py_stmt *st = first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_TRY && st->orelse)
        {
            /* The try suite jumps to the else suite and every handler jumps
             * behind it: both exits are present, they place the suite. */
            if (st->finalbody || !st->handlers || !k87_falls(st->body) || !k87_falls(st->orelse)) return false;
            for (const py_handler *h = st->handlers; h; h = h->next)
                if (!k87_falls(h->body)) return false;
        }
        if (!k87_finally_else(s, st->body, depth + 1) || !k87_finally_else(s, st->orelse, depth + 1)
            || !k87_finally_else(s, st->finalbody, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!k87_finally_else(s, h->body, depth + 1)) return false;
    }
    return true;
}
bool py_k87_finally_else(py_source *s, const py_code *c, const py_stmt *first)
{
    bool mode = (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 8))
        || c->view.mode == XXBYTE_PYTHON_MODE(3, 10);
    return mode && k87_finally_else(s, first, 0);
}

/* The handler range [first, end) meets a legacy cleanup region only as a part
 * of its finally suite (between the dispatch and the closing END_FINALLY), or
 * in the ways py_k69_overlap already accepts. A handler of a try statement
 * that the finally suite contains is ordinary code of that suite: it has no
 * pending exit of its own as long as no edge leaves the finally suite and it
 * does not return. */
/* 3.9: the cleanup regions of the 3.10-3.13 overlap test; true when the
 * range meets none of their bodies, dispatches or copies. */
static bool k87_disjoint39(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 9) || first >= end || end > c->norm.count) return false;
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if ((r->first < end && first < r->body_end) || (r->dispatch < end && first < r->handler_end)
            || (r->cleanup_first < r->cleanup_end && r->cleanup_first < end && first < r->cleanup_end)) return false;
        for (const cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (!s->work) return false;
            --s->work;
            if (m->first < end && first < m->end) return false;
        }
    }
    return true;
}
bool py_k87_finally_handler(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 9)) return k87_disjoint39(s, c, first, end);
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8) || py_legacy_cleanup_erased(&c->norm)
        || first >= end || end > c->norm.count) return false;
    unsigned count = 0;
    bool inside = false;
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(&c->norm); r; r = r->next)
    {
        if (!s->work || ++count > 64 || r->first >= r->body_end || r->body_end > r->dispatch || r->dispatch > r->end
            || r->end >= c->norm.count) return false;
        --s->work;
        if (end <= r->first || first > r->end) continue;
        if (first > r->first && end <= r->body_end) continue;
        if (first <= r->first && end > r->end) continue;
        if (r->with || first <= r->dispatch || end > r->end || c->norm.ops[r->end].raw.id != OP(END_FINALLY)) return false;
        for (uint32_t pc = first; pc < end; ++pc)
        {
            const py_op *op = c->norm.ops + pc;
            if (!s->work) return false;
            --s->work;
            if (op->raw.id == OP(RETURN_VALUE) || op->raw.id == OP(YIELD_VALUE) || op->raw.id == OP(YIELD_FROM)) return false;
            if ((op->flags & (PY_JUMP | PY_SETUP)) && (op->target <= r->dispatch || op->target > r->end)) return false;
        }
        inside = true;
    }
    return inside;
}

/* The cleanup planner claims the finally suite after its recovery and erases
 * its source owners; the unreachable-block provenance proof needs them. */
void py_k87_keep_owners(py_source *s, py_code *c, uint32_t first, uint32_t end)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    if (!f || !c->owners || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8)
        || first >= end || end > c->norm.count) return;
    if (!f->k87_owners)
    {
        f->k87_owners = (uint32_t *)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(uint32_t));
        if (!f->k87_owners) return;
        for (uint32_t pc = 0; pc < c->norm.count; ++pc) f->k87_owners[pc] = PY_NO_INDEX;
    }
    for (uint32_t pc = first; pc < end; ++pc)
        if (c->owners[pc] && c->owners[pc] != PY_NO_INDEX) f->k87_owners[pc] = c->owners[pc];
}
uint32_t py_k87_owner(const py_code *c, uint32_t pc)
{
    uint32_t owner = c->owners[pc];
    if (owner && owner != PY_NO_INDEX) return owner;
    const py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    return f && f->k87_owners && pc < c->norm.count && f->k87_owners[pc] != PY_NO_INDEX ? f->k87_owners[pc] : owner;
}

/* 3.9/3.10: the suite of a with statement ends in `return <constant>`; the
 * constant is loaded behind the exit call at `finish`. Suppression resumes at
 * `tail`, the statement behind the with, which the epilogue alone enters:
 * nothing of the manager's suite and no handler reaches it. */
bool py_k87_with_constant_resume(py_source *s, const py_code *c, uint32_t first, uint32_t handler, uint32_t finish, uint32_t tail)
{
    const py_op *ops = c->norm.ops;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 9) || c->view.mode > XXBYTE_PYTHON_MODE(3, 10) || first >= handler
        || finish + 1 >= handler || tail <= handler || tail >= c->norm.count || c->exc_skip[tail]) return false;
    if (ops[finish].id != OP(LOAD_CONST) || ops[finish + 1].id != OP(RETURN_VALUE)
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[finish].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind == XXBYTE_PYTHON_OBJECT_NONE) return false;
    const py_op *t = ops + tail;
    if ((t->flags & (PY_GEN_SKIP | PY_GEN_EXPR | PY_SETUP | PY_ASYNC_FOR)) || t->gen_gap || t->cleanup_gap || t->cleanup_copy_gap) return false;
    for (uint32_t pc = first; pc < handler; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP)) && ops[pc].target == tail) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
        if (c->exceptions[i].target == tail) return false;
    return true;
}

/* 3.10: the suite of a with statement ends in a raise and the compiler
 * removed the unreachable normal exit, so the manager has no normal cleanup
 * copy. Every edge of the suite stays inside it, its last instruction raises
 * and suppression resumes at `tail`, which only the epilogue enters. */
bool py_k87_with_terminal(py_source *s, const py_code *c, uint32_t first, uint32_t body_first, uint32_t handler, uint32_t tail)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || first >= body_first || body_first >= handler || tail <= handler
        || tail >= c->norm.count || c->exc_skip[tail] || ops[handler - 1].raw.id != OP(RAISE_VARARGS)) return false;
    const py_op *t = ops + tail;
    if ((t->flags & (PY_GEN_SKIP | PY_GEN_EXPR | PY_SETUP | PY_ASYNC_FOR)) || t->gen_gap || t->cleanup_gap || t->cleanup_copy_gap) return false;
    for (uint32_t pc = first; pc < handler; pc++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *op = ops + pc;
        if (op->raw.id == OP(RETURN_VALUE) || op->raw.id == OP(YIELD_VALUE) || op->raw.id == OP(YIELD_FROM)) return false;
        if ((op->flags & (PY_JUMP | PY_SETUP)) && pc >= body_first && (op->target < body_first || op->target > handler)) return false;
        if ((op->flags & (PY_JUMP | PY_SETUP)) && op->target == tail) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target == tail) return false;
        if (e->first >= body_first && e->first < handler && (e->target < body_first || e->target > handler)) return false;
    }
    return true;
}

/* 3.6-3.10: a block setup inside the protected suite [first, end) runs under
 * the block that protects the instruction in front of it (its own block is
 * pushed behind it): it is protected when that instruction is and its own
 * handler lies inside the suite. */
bool py_k87_setup_in_suite(py_source *s, const py_code *c, uint32_t pc, uint32_t first, uint32_t end)
{
    const py_op *p = c->norm.ops + pc;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 10) || pc <= first || pc >= end
        || end > c->norm.count || !(p->flags & PY_SETUP) || p->target <= pc || p->target >= end
        || (p->raw.id != OP(SETUP_WITH) && p->raw.id != OP(SETUP_FINALLY) && p->raw.id != OP(SETUP_ASYNC_WITH)
            && p->raw.id != OP(SETUP_EXCEPT))) return false;
    for (size_t e = 0; e < c->exception_count; e++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *x = c->exceptions + e;
        if (x->first <= pc - 1 && pc - 1 < x->end && (x->target < first || x->target >= end)) return true;
    }
    return false;
}

/* 3.11/3.12: a try statement with a bare handler inside a while loop (no
 * FOR_ITER header). The try suite falls through to `join`, the instruction
 * behind its protected range and in front of the handler, which lies inside
 * every loop enclosing the try: the loop latch (3.12 places it inline) or the
 * repeated loop test. A handler exit jumping to `join` leaves the try
 * statement exactly as its suite does. Returns `join` or PY_NO_INDEX. */
uint32_t py_k87_bare_while_join(py_source *s, const py_code *c, const py_try_region *r)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !c->block_count || !c->loops
        || !c->block_first || r->first >= r->protected_end || r->protected_end >= r->dispatch || r->dispatch > c->norm.count) return PY_NO_INDEX;
    uint32_t join = r->protected_end;
    const py_op *last = ops + join - 1;
    if ((last->flags & (PY_STOP | PY_JUMP | PY_COND | PY_SETUP)) || (ops[join].flags & (PY_GEN_SKIP | PY_GEN_EXPR | PY_SETUP))) return PY_NO_INDEX;
    bool enclosing = false;
    for (size_t header = 0; header < c->block_count; header++)
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        if (!c->loops[header * c->block_count + c->block_at[r->first]]) continue;
        enclosing = true;
        if (ops[c->block_first[header]].id == OP(FOR_ITER) || !c->loops[header * c->block_count + c->block_at[join]]) return PY_NO_INDEX;
    }
    if (!enclosing) return PY_NO_INDEX;
    /* The try statement ends the loop body: from the join (through forward
     * jumps) the next backward edge is reached without a statement (a
     * POP_TOP or a store) in between. */
    for (uint32_t pc = join, steps = 0; ; ++steps)
    {
        if (!s->work || steps > c->norm.count || pc >= c->norm.count) return PY_NO_INDEX;
        --s->work;
        const py_op *p = ops + pc;
        if (p->id == OP(POP_TOP) || p->id == OP(STORE_FAST) || p->id == OP(STORE_NAME) || p->id == OP(STORE_GLOBAL)
            || p->id == OP(STORE_DEREF) || p->id == OP(STORE_ATTR) || p->id == OP(STORE_SUBSCR) || (p->flags & (PY_STOP | PY_SETUP)))
            return PY_NO_INDEX;
        if (p->flags & PY_JUMP)
        {
            if (p->target <= pc)
            {
                /* Only a backward opcode closes the loop (a forward opcode
                 * aimed backward is not compiler output). */
                uint32_t id = p->raw.id;
                if (id != OP(JUMP_BACKWARD) && id != OP(JUMP_BACKWARD_NO_INTERRUPT) && id != OP(POP_JUMP_BACKWARD_IF_TRUE)
                    && id != OP(POP_JUMP_BACKWARD_IF_FALSE) && id != OP(POP_JUMP_BACKWARD_IF_NONE)
                    && id != OP(POP_JUMP_BACKWARD_IF_NOT_NONE)
                    && !(c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && (id == OP(JUMP_ABSOLUTE)
                        || id == OP(POP_JUMP_IF_TRUE) || id == OP(POP_JUMP_IF_FALSE)
                        || id == OP(POP_JUMP_IF_NONE) || id == OP(POP_JUMP_IF_NOT_NONE)))) return PY_NO_INDEX;
                /* The edge returns into the loop body: no loop test between
                 * its target and the try leaves the loop (3.11/3.12 test a
                 * while condition again at the bottom). */
                for (uint32_t q = p->target; q < r->first; ++q)
                {
                    if (!s->work) return PY_NO_INDEX;
                    --s->work;
                    if ((ops[q].flags & PY_COND) && ops[q].target > pc) return PY_NO_INDEX;
                }
                break;
            }
            if (p->flags & PY_COND) { ++pc; continue; } /* a loop test: its exit leaves the loop */
            pc = p->target;
            continue;
        }
        ++pc;
    }
    /* Nothing between the join and the handler is protected by the try. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        /* 3.10 uses a legacy SETUP_FINALLY model where the protected range
         * is already closed by the block join; the modern table coverage
         * check applies only to the block-handler releases. */
        if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10)
            && e->target == r->dispatch && e->first < r->dispatch && e->end > join) return PY_NO_INDEX;
    }
    return join;
}

/* 3.10-3.12 module code: the final `return None` at `pc` (its LOAD_CONST in
 * front) is reached by at least two edges. The compiler copies an exit block
 * without a line number into each predecessor, so a shared exit carries the
 * line of a source statement: the module ends with `pass`. Only handler
 * code may follow the exit. */
bool py_k87_root_shared_exit(py_source *s, const py_code *c, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || pc < 2 || pc >= c->norm.count
        || ops[pc].id != OP(RETURN_VALUE) || ops[pc - 1].id != OP(LOAD_CONST)) return false;
    /* Only handler code (entered through the exception table) follows. */
    bool handler = pc + 1 == c->norm.count;
    for (size_t i = 0; !handler && i < c->exception_count; i++) handler = c->exceptions[i].target == pc + 1;
    if (!handler) return false;
    for (uint32_t at = 0; at <= pc; ++at)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[at].flags & (PY_JUMP | PY_SETUP)) && ops[at].target > pc) return false;
    }
    uint32_t load = pc - 1, edges = 0;
    const py_op *previous = ops + load - 1;
    if (!(previous->flags & PY_STOP) && (previous->flags & (PY_JUMP | PY_COND)) != PY_JUMP) ++edges;
    for (uint32_t at = 0; at < c->norm.count; ++at)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[at].flags & PY_JUMP) && !(ops[at].flags & PY_SETUP) && ops[at].target == load) ++edges;
    }
    for (size_t i = 0; i < c->exception_count; i++)
        if (c->exceptions[i].target == load) return false;
    return edges >= 2;
}

/* 3.11/3.12: a try statement is the last statement of a for loop body and a
 * conditional of its suite reaches a break: the compiler leaves the break
 * (iterator discard and jump to the loop exit) unprotected at `control`
 * behind the protected range, followed only by latches to the loop header.
 * The whole gap up to the handler is the try suite. */
bool py_k87_break_gap(py_source *s, const py_code *c, const struct py_try_region *r, const struct py_loop *loop,
    uint32_t control, uint32_t normal_end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 12) || !loop || loop->form != 1
        || normal_end != r->dispatch || control + 2 >= normal_end || control <= r->first || r->dispatch > c->norm.count) return false;
    const py_op *pop = ops + control, *leave = ops + control + 1;
    if (pop->id != OP(POP_TOP) || (pop->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP))
        || (leave->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || leave->target != loop->exit) return false;
    bool entered = false;
    for (uint32_t pc = r->first; pc < control; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[pc].flags & PY_COND) && ops[pc].target == control) entered = true;
        /* Nothing else enters the gap but the latch. */
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP)) && ops[pc].target > control && ops[pc].target < normal_end
            && ops[pc].target != control + 2) return false;
    }
    if (!entered) return false;
    for (uint32_t pc = control + 2; pc < normal_end; ++pc)
        if ((ops[pc].flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || ops[pc].target != loop->header) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target > control && e->target < normal_end) return false;
        if (e->first < normal_end && e->end > control) return false;
    }
    return true;
}

/* 3.11/3.12: the if statement at `first` inside a for loop joins at `join`,
 * the plain latch to the loop header; its other arm leaves the loop through
 * a break (iterator discard, then a plain jump to the loop exit). Every other
 * edge stays inside [first, end) and moves forward. */
bool py_k87_break_arm_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const struct py_loop *loop)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 12) || !loop || loop->form != 1
        || first >= end || end > c->norm.count || join <= first || join >= end || loop->exit >= c->norm.count
        || (ops[join].flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || ops[join].target != loop->header) return false;
    size_t count = end - first, head = 0, tail = 0;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    uint32_t *queue = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*queue));
    if (!seen || !queue) return false;
    memset(seen, 0, count);
    queue[tail++] = first;
    seen[0] = 1;
    bool reached = false, left = false;
    while (head < tail)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t at = queue[head++];
        const py_op *p = ops + at;
        if (p->flags & (PY_STOP | PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR))
        {
            if (!(p->flags & PY_STOP) || (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS))) return false;
            continue;
        }
        uint32_t next[2] = {at + 1, PY_NO_INDEX};
        if (p->flags & PY_JUMP)
        {
            next[0] = p->target;
            if (p->flags & PY_COND) next[1] = at + 1;
        }
        for (size_t edge = 0; edge < 2; edge++)
        {
            uint32_t to = next[edge];
            if (to == PY_NO_INDEX) continue;
            if (edge == 0 && to == loop->exit && (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && at > first
                && ops[at - 1].id == OP(POP_TOP) && seen[at - 1 - first]) { left = true; continue; }
            if (to == join) { reached = true; continue; }
            if (to <= at || to < first || to >= end) return false;
            if (!seen[to - first])
            {
                if (tail == count) return false;
                seen[to - first] = 1;
                queue[tail++] = to;
            }
        }
    }
    return reached && left;
}

/* ---- K87 dead source (3.6-3.8) ----
 * The compiler of 3.6-3.8 emits statements that follow an exit (a raise, a
 * return, an infinite loop) although nothing reaches them. A compiler
 * epilogue never starts a line, a statement always does: in an unreachable
 * block the instructions from the first line marker on are source and are
 * recovered like reachable code; the instructions in front of it are the
 * epilogue candidates of the provenance proof. */
static uint8_t *k87_marks(py_source *s, const py_code *c)
{
    uint8_t *marks = (uint8_t *)xdc_arena_alloc(&s->arena, c->norm.count ? c->norm.count : 1);
    if (!marks) return NULL;
    memset(marks, 0, c->norm.count ? c->norm.count : 1);
    uint32_t address = 0;
    if (c->view.line_table_size & 1) return NULL;
    for (size_t i = 0; i + 1 < c->view.line_table_size; i += 2)
    {
        if (!s->work) return NULL;
        --s->work;
        address += c->view.line_table[i];
        if (!c->view.line_table[i + 1]) continue;
        if (address / 2 >= c->norm.units) return NULL;
        uint32_t at = address / 2;
        while (at && c->norm.offsets[at] == PY_NO_INDEX) --at;
        if (c->norm.offsets[at] == PY_NO_INDEX || c->norm.offsets[at] >= c->norm.count) return NULL;
        marks[c->norm.offsets[at]] = 1;
    }
    return marks;
}
uint32_t py_k87_dead_split(py_source *s, py_code *c, uint32_t first, uint32_t end)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8) || !f || first >= end
        || end > c->norm.count || c->norm.generator) return end;
    if (!f->k87_marks)
    {
        f->k87_marks = k87_marks(s, c);
        if (!f->k87_marks) return end;
    }
    /* Only statements behind a statement that never completes: a return,
     * a raise or the back edge of a loop. Code behind a forward jump is the
     * other arm of a branch whose edge was moved, not dead source. */
    const py_op *before = first ? c->norm.ops + first - 1 : NULL;
    if (!before || !(before->raw.id == OP(RETURN_VALUE) || before->raw.id == OP(RAISE_VARARGS)
            || ((before->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && before->target < first))) return end;
    /* The peephole pass of 3.6-3.8 threads every conditional jump aimed at
     * an unconditional jump: such an edge is not compiler output, and a loop
     * whose exit was moved that way would leave its tail dead. */
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *op = c->norm.ops + pc;
        if (!s->work) return end;
        --s->work;
        if ((op->raw.id == OP(POP_JUMP_IF_FALSE) || op->raw.id == OP(POP_JUMP_IF_TRUE)) && op->target < c->norm.count
            && (c->norm.ops[op->target].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP) return end;
    }
    uint32_t split = first;
    while (split < end && !f->k87_marks[split]) ++split;
    for (uint32_t pc = split; pc < end; ++pc)
    {
        const py_op *op = c->norm.ops + pc;
        if ((op->flags & (PY_GEN_SKIP | PY_GEN_EXPR | PY_SETUP | PY_LEGACY_DEAD)) || op->raw.id == OP(YIELD_VALUE)
            || op->raw.id == OP(YIELD_FROM) || op->raw.id == OP(SETUP_ANNOTATIONS)) return end;
    }
    return split;
}
void py_k87_dead_source_note(py_source *s, py_code *c, uint32_t first, uint32_t end)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    if (!f || first >= end || end > c->norm.count) return;
    if (!f->k87_source)
    {
        f->k87_source = (uint8_t *)xdc_arena_alloc(&s->arena, c->norm.count);
        if (!f->k87_source) return;
        memset(f->k87_source, 0, c->norm.count);
    }
    memset(f->k87_source + first, 1, end - first);
}
bool py_k87_dead_source(const py_code *c, uint32_t pc)
{
    const py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    return f && f->k87_source && pc < c->norm.count && f->k87_source[pc];
}
/* Every dead source instruction belongs to a recovered statement. */
bool py_k87_dead_source_owned(const py_code *c)
{
    const py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    if (!f || !f->k87_source) return true;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
        if (f->k87_source[pc] && (!c->owners || !c->owners[pc] || c->owners[pc] == PY_NO_INDEX) && !(c->exc_skip && c->exc_skip[pc]))
            return false;
    return true;
}

/* ---- K87 protected for loop with an inaccessible latch (3.6-3.8) ----
 * py_k75_for_latch for bodies with exception-protected code: the only edge
 * back to the FOR_ITER is the inaccessible latch in front of its exit, and
 * every exception entry that starts in the body is handled in the body. */
bool py_k87_for_latch(py_source *s, const py_code *c, uint32_t header)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8) || !c->exception_count
        || c->norm.generator || header >= c->norm.count || ops[header].id != OP(FOR_ITER) || (ops[header].flags & PY_ASYNC_FOR)
        || ops[header].target < header + 3 || ops[header].target > c->norm.count) return false;
    uint32_t end = ops[header].target;
    const py_op *latch = ops + end - 1;
    if ((latch->flags & (PY_JUMP | PY_COND)) != PY_JUMP || latch->raw.id != OP(JUMP_ABSOLUTE) || latch->target != header
        || !(latch->flags & PY_LEGACY_DEAD)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        if (pc != end - 1 && (ops[pc].flags & PY_JUMP) && ops[pc].target == header && pc > header) return false;
    }
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        const py_exception *x = c->exceptions + i;
        bool inside = x->first > header && x->first < end;
        if (inside != (x->end <= end && x->target > header && x->target < end) && (inside || (x->first <= header && x->end > header + 1)))
            return false;
    }
    return true;
}

/* ---- K87 try without POP_BLOCK in front of a loop exit (3.6/3.7) ----
 * A try suite that always leaves (return, raise) has no POP_BLOCK: the
 * SETUP_EXCEPT/SETUP_FINALLY at `at` is closed when its suite (at, target)
 * holds as many POP_BLOCKs as setups of its own nested blocks, and its
 * handler starts before `normal`. */
bool py_k87_closed_setup(py_source *s, const py_code *c, uint32_t at, uint32_t normal)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 7) || at >= normal
        || normal > c->norm.count) return false;
    const py_op *p = c->norm.ops + at;
    if ((p->raw.id != OP(SETUP_EXCEPT) && p->raw.id != OP(SETUP_FINALLY)) || p->target <= at + 1 || p->target >= normal)
        return false;
    int balance = 0;
    for (uint32_t pc = at + 1; pc < p->target; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t id = c->norm.ops[pc].raw.id;
        if (id == OP(POP_BLOCK)) --balance;
        else if (id == OP(SETUP_LOOP) || id == OP(SETUP_EXCEPT) || id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH)
            || id == OP(SETUP_ASYNC_WITH)) ++balance;
    }
    return balance == 0;
}

/* ---- K87 bare handler that returns in a for loop with an inaccessible latch (3.6/3.7) ----
 * py_k78_handler_bound's return bound for a try suite that always leaves:
 * the handler ends at the inaccessible latch of the innermost for loop
 * (py_k87_for_latch) right behind the handler's RETURN_VALUE. */
uint32_t py_k87_handler_return_end(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 7) || c->norm.generator
        || !(c->view.metadata.flags & 1u) || first < 3 || first >= end || end > c->norm.count || !r->dispatch
        || r->dispatch >= c->norm.count || r->first >= r->dispatch || first <= r->dispatch) return end;
    for (uint32_t j = first - 3; j < first; ++j) if (ops[j].raw.id != OP(POP_TOP)) return end;
    uint32_t last = ops[r->dispatch - 1].raw.id;
    if (last != OP(RETURN_VALUE) && last != OP(RAISE_VARARGS)) return end;
    uint32_t header = PY_NO_INDEX;
    for (uint32_t j = r->first; j--;)
    {
        if (!s->work) return end;
        --s->work;
        if (ops[j].raw.id == OP(FOR_ITER) && ops[j].target > r->dispatch) { header = j; break; }
    }
    if (header == PY_NO_INDEX || !py_k87_for_latch(s, c, header)) return end;
    uint32_t pop = ops[header].target;
    if (pop <= first + 2 || pop - 1 > end || pop >= c->norm.count || ops[pop].raw.id != OP(POP_BLOCK)
        || ops[pop - 2].raw.id != OP(RETURN_VALUE) || ops[pop - 2].restore_target != r->dispatch) return end;
    for (uint32_t j = first; j < pop - 2; ++j)
    {
        if (!s->work) return end;
        --s->work;
        if ((ops[j].flags & (PY_SETUP | PY_STOP)) || ops[j].raw.id == OP(POP_BLOCK) || ops[j].raw.id == OP(POP_EXCEPT)
            || ((ops[j].flags & PY_JUMP) && (ops[j].target < first || ops[j].target >= pop - 1))) return end;
    }
    return py_k69_overlap(s, c, first, pop - 1) ? end : pop - 1;
}
bool py_k87_return_latch(py_source *s, const py_code *c, uint32_t pc)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 7) || !pc || pc >= c->norm.count
        || c->norm.ops[pc - 1].raw.id != OP(RETURN_VALUE) || c->norm.ops[pc].raw.id != OP(JUMP_ABSOLUTE)) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        const exception_handler *h = r->handlers;
        if (!h || !h->bare || h->following || h->name || h->end != pc) continue;
        if (py_k87_handler_return_end(s, c, r, h->first, h->end) == pc) return true;
    }
    return false;
}

/* ---- K87: py_k66_with_return_marker as a pure test ----
 * True when the 3.10 constant return of a with suite keeps the return
 * statement's line marker (a NOP in front of the exit copy; then both
 * py_k66_with_return_marker and R9's with_returns accept);
 * py_k87_with_constant_resume is not used otherwise, so the earlier
 * recoveries stay in charge of such exits. */
bool py_k87_with_marker_ok(py_source *s, const py_code *c, uint32_t first, uint32_t finish)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10)) return true;
    const py_op *ops = c->norm.ops;
    if (finish >= c->norm.count || c->norm.count - finish < 2 || ops[finish].raw.id != OP(LOAD_CONST)
        || ops[finish + 1].raw.id != OP(RETURN_VALUE) || first > c->norm.count) return true;
    /* The return statement inside the suite keeps its line marker on a NOP
     * in front of the exit copy (R9's with_returns proof asks the same);
     * without it the constant return is the statement behind the with. */
    (void)s;
    return first && ops[first - 1].raw.id == OP(NOP);
}
