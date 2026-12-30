/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k76.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_k80.h"

#define K76_MAX_POSITIONS (1024u * 1024u)
#define OP(n) XXBYTE_PYTHON_ID_##n
/* Calibrated by the strict standard-library sweeps: which loop endings always keep the 3.12 marker. */
#define K76_LOOP_END(statement, loop) ((statement)->orelse != NULL)

typedef struct k76_order
{
    py_source *s;
    py_code *c;
    uint32_t cursor; /* Last ordered handler block, or PY_NO_INDEX before the first. */
    uint32_t low, high; /* Blocks of the statement being collected. */
    bool failed; /* Work or depth limit. */
} k76_order;

/* Collect the cleanup blocks of the inlined comprehensions of one statement
 * header. Their mutual order is evaluation order, which this walk does not
 * model; only the range is kept. */
static bool k76_expr(k76_order *o, const py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || !o->s->work) { o->failed = true; return false; }
    --o->s->work;
    if (e->kind == PE_COMPREHENSION && !(e->flags & 1))
    {
        uint32_t block = PY_NO_INDEX;
        if (py_table_comprehension_handler(o->s, o->c, e, &block) && block < o->c->norm.count)
        {
            if (o->low == PY_NO_INDEX || block < o->low) o->low = block;
            if (o->high == PY_NO_INDEX || block > o->high) o->high = block;
        }
        else if (!o->s->work) { o->failed = true; return false; }
    }
    if (!k76_expr(o, e->a, depth + 1) || !k76_expr(o, e->b, depth + 1) || !k76_expr(o, e->c, depth + 1)) return false;
    for (size_t i = 0; e->items && i < e->count; i++)
        if (!k76_expr(o, e->items[i], depth + 1)) return false;
    for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
        if (!k76_expr(o, cl->target, depth + 1) || !k76_expr(o, cl->value, depth + 1)) return false;
    /* R8: type parameters and deferred annotations are walked too. */
    if (!k76_expr(o, e->type_params, depth + 1) || !k76_expr(o, e->deferred_annotations, depth + 1)) return false;
    return true;
}
static bool k76_place(k76_order *o, uint32_t low, uint32_t high)
{
    if (low == PY_NO_INDEX) return true;
    if (o->cursor != PY_NO_INDEX && low <= o->cursor)
    {
        py_reason(o->c->result, o->c->norm.ops + low,
            "exception handler block precedes an earlier source block: else suite or continuation ownership is not proven");
        return false;
    }
    o->cursor = high;
    return true;
}
static bool k76_header(k76_order *o, const py_expr *a, const py_expr *b, const py_expr *c)
{
    o->low = o->high = PY_NO_INDEX;
    if (!k76_expr(o, a, 0) || !k76_expr(o, b, 0) || !k76_expr(o, c, 0)) return false;
    return k76_place(o, o->low, o->high);
}
/* I11b: whether an if statement that ends a handler holds a statement that
 * leaves the handler with its own jump (continue, break, return, raise),
 * which can be the exit read behind the first POP_EXCEPT. An if without one
 * only falls through, and its exit has the fall-through jump kind. Nested
 * compound statements other than if count as leaving. */
static bool k76_if_leaves(k76_order *o, const py_stmt *st, unsigned depth)
{
    if (depth > 64) { o->failed = true; return true; }
    for (; st; st = st->next)
    {
        if (!o->s->work) { o->failed = true; return true; }
        --o->s->work;
        if (st->kind == PS_IF)
        {
            if (k76_if_leaves(o, st->body, depth + 1) || k76_if_leaves(o, st->orelse, depth + 1)) return true;
        }
        else if (st->kind != PS_EXPR && st->kind != PS_ASSIGN && st->kind != PS_PASS) return true;
    }
    return false;
}
static bool k76_suite(k76_order *o, const py_stmt *st, unsigned depth);
/* R8: suites of a try statement whose own blocks have other emission rules
 * (finally copies, except*), walked in emission order: protected suite,
 * else suite, handler type headers and suites. A PS_FINALLY keeps its
 * finally suite in orelse.
 * I12 (R8 review): the finally suite is walked too. It is emitted more than
 * once, so its blocks are ordered among themselves only (own cursor), not
 * against the rest of the statement. */
static bool k76_unordered_try(k76_order *o, const py_stmt *st, unsigned depth)
{
    if (!k76_suite(o, st->body, depth + 1)) return false;
    if (st->kind != PS_FINALLY)
    {
        if (!k76_suite(o, st->orelse, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!k76_header(o, h->type, NULL, NULL) || !k76_suite(o, h->body, depth + 1)) return false;
    }
    const py_stmt *final_suite = st->kind == PS_FINALLY ? st->orelse : st->finalbody;
    if (final_suite)
    {
        uint32_t cursor = o->cursor;
        o->cursor = PY_NO_INDEX;
        bool ordered = k76_suite(o, final_suite, depth + 1);
        o->cursor = cursor;
        if (!ordered) return false;
    }
    return true;
}
static bool k76_suite(k76_order *o, const py_stmt *st, unsigned depth)
{
    if (depth > 64) { o->failed = true; return false; }
    for (; st; st = st->next)
    {
        if (!o->s->work) { o->failed = true; return false; }
        --o->s->work;
        if (st->kind == PS_FINALLY || (st->kind == PS_TRY && st->finalbody))
        {
            /* R8: the copied finally suite is not ordered; the protected suites are. */
            if (!k76_unordered_try(o, st, depth)) return false;
            continue;
        }
        if (st->kind == PS_TRY)
        {
            const struct py_try_region *r = py_table_statement_try(o->s, o->c, st);
            if (!o->s->work) { o->failed = true; return false; }
            if (!r)
            {
                /* except* or an unrecorded protocol: its own dispatch is not ordered (R8: its suites are). */
                if (!k76_unordered_try(o, st, depth)) return false;
                continue;
            }
            if (!k76_suite(o, st->body, depth + 1) || !k76_suite(o, st->orelse, depth + 1)) return false;
            if (r->dispatch >= o->c->norm.count) { o->failed = true; return false; }
            if (!k76_place(o, r->dispatch, r->dispatch)) return false;
            const exception_handler *raw = r->handlers;
            for (const py_handler *h = st->handlers; h; h = h->next)
            {
                if (raw && o->c->view.mode == XXBYTE_PYTHON_MODE(3, 12) && raw->tail < o->c->norm.count)
                {
                    const py_op *exit = o->c->norm.ops + raw->tail;
                    if (exit->raw.id == OP(JUMP_BACKWARD) && exit->target < raw->tail
                        && o->c->norm.ops[exit->target].id == OP(POP_TOP)
                        && o->c->edges[exit->target + 1].kind == PY_EDGE_CLONED_EXIT)
                    {
                        py_reason(o->c->result, exit, "handler jumps to an iterator pop and cloned return instead of its own exit copy");
                        return false;
                    }
                    /* An empty nested handler must reach the explicit
                     * continue shared with the outer handler. A direct
                     * jump to the loop header bypasses that statement. */
                    if (raw->first == raw->pop && r->protected_end < r->dispatch && !st->next
                        && exit->raw.id == OP(JUMP_BACKWARD) && o->c->edges[raw->tail].kind == PY_EDGE_LATCH
                        && o->c->edges[r->protected_end].kind == PY_EDGE_CONTINUE
                        && exit->target == o->c->norm.ops[r->protected_end].target)
                        for (const py_try_region *outer = o->c->tries; outer; outer = outer->next)
                        {
                            if (!o->s->work) { o->failed = true; return false; }
                            --o->s->work;
                            const exception_handler *handler = outer->handlers;
                            if (outer->first == r->first && outer->protected_end == r->after && handler
                                && handler->tail < o->c->norm.count && o->c->norm.ops[handler->tail].target == r->protected_end)
                            {
                                py_reason(o->c->result, exit, "nested handler bypasses the shared continue after its enclosing try");
                                return false;
                            }
                        }
                }
                /* 3.13, 3.14 (3.12 uses the interruptible jump): a handler suite that falls through leaves its
                 * block with the uninterruptible clause-end jump. An
                 * interruptible backward jump there is a source continue or
                 * break (K61 checks the opposite pairing). */
                if (raw && o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && raw->tail < o->c->norm.count)
                {
                    const py_stmt *last = h->body;
                    while (last && last->next)
                    {
                        if (!o->s->work) { o->failed = true; return false; }
                        --o->s->work;
                        last = last->next;
                    }
                    const py_op *exit = o->c->norm.ops + raw->tail;
                    bool loop_latch = false;
                    if (o->c->block_count && o->c->block_at && o->c->loops && exit->target < o->c->norm.count
                        && exit->target < raw->tail)
                    {
                        size_t hb = o->c->block_at[exit->target];
                        loop_latch = o->c->loops[hb * o->c->block_count + hb]
                            || o->c->norm.ops[exit->target].id == OP(FOR_ITER)
                            || (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && o->c->edges
                                && o->c->edges[raw->tail].kind == PY_EDGE_LATCH
                                && o->c->edges[raw->tail].target == exit->target);
                    }
                    /* In a forever loop a continuation entered only from
                     * handlers is laid out with the handlers. A backward
                     * break to ordinary code after the latch also needs a
                     * reachable exit from the ordinary path. */
                    if (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && exit->raw.id == OP(JUMP_BACKWARD)
                        && last && last->kind == PS_BREAK && exit->target > r->protected_end && exit->target < r->dispatch
                        && o->c->norm.ops[exit->target - 1].raw.id == OP(JUMP_BACKWARD)
                        && o->c->norm.ops[exit->target - 1].target < r->first)
                    {
                        uint32_t first = o->c->norm.ops[exit->target - 1].target;
                        bool entered = false;
                        for (uint32_t j = 0; j < exit->target; ++j)
                        {
                            if (!o->s->work) { o->failed = true; return false; }
                            --o->s->work;
                            const py_op *p = o->c->norm.ops + j;
                            if ((p->flags & PY_JUMP) && p->target == exit->target) { entered = true; break; }
                        }
                        if (!entered && first && o->c->norm.ops[first - 1].id == OP(NOP))
                        {
                            py_reason(o->c->result, exit, "handler break targets an ordinary continuation that only handlers enter");
                            return false;
                        }
                    }
                    if (exit->raw.id == OP(JUMP_BACKWARD) && (exit->flags & (PY_JUMP | PY_COND)) == PY_JUMP
                        && !loop_latch
                        && (!last || (last->kind != PS_CONTINUE && last->kind != PS_BREAK && last->kind != PS_RETURN
                                && last->kind != PS_RAISE && last->kind != PS_TRY
                                && last->kind != PS_WITH && last->kind != PS_FINALLY && last->kind != PS_MATCH
                                && last->kind != PS_FOR && last->kind != PS_WHILE
                                && (last->kind != PS_IF || (!k76_if_leaves(o, last->body, 0)
                                        && !k76_if_leaves(o, last->orelse, 0))))))
                    {
                        py_reason(o->c->result, exit, "handler falls through but its exit jump is an interruptible loop transfer");
                        return false;
                    }
                }
                if (o->failed) return false;
                if (!k76_header(o, h->type, NULL, NULL) || !k76_suite(o, h->body, depth + 1)) return false;
                if (raw) raw = raw->following;
            }
            continue;
        }
        if (!k76_header(o, st->a, st->b, st->c)) return false;
        if (!k76_suite(o, st->body, depth + 1) || !k76_suite(o, st->orelse, depth + 1)) return false;
    }
    return true;
}
bool py_k76_block_order(py_source *s, py_code *c)
{
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !c->exception_count || !c->first) return true;
    /* Ordinary code never jumps into a handler block: the block of a plain
     * try is entered through the exception table at its dispatch and left
     * by its own jumps. A jump from outside to an instruction inside it has
     * no source spelling the compiler would lay out that way. */
    for (const struct py_try_region *r = c->tries; r; r = r->next)
    {
        if (r->dispatch >= r->after || r->after > c->norm.count) continue;
        if (s->work < c->norm.count) { py_reason(c->result, NULL, "handler block order proof node/work limit"); return false; }
        s->work -= c->norm.count;
        for (uint32_t pc = 0; pc < c->norm.count; pc++)
        {
            const py_op *p = c->norm.ops + pc;
            if (pc >= r->dispatch && pc < r->after) continue;
            if ((p->flags & PY_JUMP) && !(p->flags & PY_SETUP) && p->target >= r->dispatch && p->target < r->after)
            {
                py_reason(c->result, p, "ordinary jump enters an exception handler block");
                return false;
            }
        }
    }
    k76_order o = {s, c, PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX, false};
    if (k76_suite(&o, c->first, 0)) return true;
    if (o.failed) py_reason(c->result, NULL, "handler block order proof node/work limit");
    return false;
}

typedef struct k76_marks
{
    py_source *s;
    py_code *c;
    int32_t *lines; /* Source line per instruction, -1 when absent; loaded on first use. */
    bool failed;
} k76_marks;

static bool k76_lines(k76_marks *m)
{
    if (m->lines) return true;
    py_source *s = m->s;
    const py_norm *n = &m->c->norm;
    size_t count = 0;
    if (xxbyte_python_view_positions(&m->c->view, NULL, 0, &count) != XXBYTE_STATUS_OK
        || count > K76_MAX_POSITIONS || count > s->work || n->count > s->work - count) { m->failed = true; return false; }
    s->work -= count + n->count;
    xxbyte_python_position *positions =
        (xxbyte_python_position *)xdc_arena_alloc(&s->arena, (count ? count : 1) * sizeof(*positions));
    int32_t *lines = (int32_t *)xdc_arena_alloc(&s->arena, (n->count ? n->count : 1) * sizeof(*lines));
    if (!positions || !lines
        || xxbyte_python_view_positions(&m->c->view, positions, count, &count) != XXBYTE_STATUS_OK) { m->failed = true; return false; }
    size_t at = 0;
    for (size_t j = 0; j < n->count; j++)
    {
        uint32_t offset = n->ops[j].offset;
        while (at < count && positions[at].end <= offset) ++at;
        lines[j] = at < count && positions[at].start <= offset ? (int32_t)positions[at].line : -1;
    }
    m->lines = lines;
    return true;
}
/* The pass after (after == true) or opening the else suite of the try whose
 * region is r. A source pass is written behind everything it follows. */
static bool k76_pass(k76_marks *m, const struct py_try_region *r, const py_stmt *pass, bool after)
{
    const py_code *c = m->c;
    if (!pass || pass->kind != PS_PASS || !pass->identity || pass->identity == PY_NO_INDEX) return true;
    if (r->first >= r->protected_end || r->protected_end > c->norm.count || r->dispatch > r->after
        || r->after > c->norm.count) { m->failed = true; return false; }
    if (!k76_lines(m)) return false;
    if (m->s->work < 2 * c->norm.count) { m->failed = true; return false; }
    m->s->work -= 2 * c->norm.count;
    int32_t before = -1;
    for (uint32_t pc = r->first; pc < r->protected_end; pc++)
        if (m->lines[pc] > before) before = m->lines[pc];
    for (uint32_t pc = r->dispatch; pc < r->after; pc++)
        if (m->lines[pc] > before) before = m->lines[pc];
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (c->owners[pc] != pass->identity || c->norm.ops[pc].id != OP(NOP)) continue;
        /* Behind inline handlers (3.11) the instruction is the join of the
         * statement. A marker found there belongs to an enclosing construct
         * and merges with a pass on recompilation; it is not ordered here. */
        if (pc >= r->dispatch) continue;
        int32_t limit = before;
        /* Behind the whole statement: the else suite lies between the
         * protected range and this instruction. */
        if (after && pc > r->protected_end)
            for (uint32_t j = r->protected_end; j < pc; j++)
                if (m->lines[j] > limit) limit = m->lines[j];
        /* 3.12: directly behind the END_FOR that ends the protected suite the
         * NOP is the suite's own marker whatever its line says; a source
         * pass there would be a second NOP. */
        bool loop_end = c->view.mode == XXBYTE_PYTHON_MODE(3, 12) && pc == r->protected_end && pc
            && c->norm.ops[pc - 1].id == OP(END_FOR);
        if (pc == r->protected_end && py_k80_return_tail_marker(m->s, m->c, r, pc)) continue;
        if (m->lines[pc] < 0 || limit < 0 || m->lines[pc] <= limit || loop_end)
        {
            py_reason(c->result, c->norm.ops + pc, "try-end line marker would be respelled as a source pass");
            return false;
        }
    }
    return true;
}
/* 3.12: a protected or else suite that ends with a loop and is followed by
 * another statement keeps its end marker. Without that marker the recovered
 * boundary between the try statement and its continuation is not the one
 * the compiler saw. */
/* I11b: the continuation was copied into a handler (CPython inlines a short
 * exit block that ends with a return, for example `x = 1` plus the implicit
 * return, into each predecessor). The copy replaces the jump the 3.12 marker
 * would precede, so the marker is legitimately absent. Seen in the code: a
 * handler leaves POP_EXCEPT into a jump-free sequence ending with a return
 * that is identical to the instructions directly in front of the handler
 * dispatch, the end of the ordinary path. */
#define K76_MAX_COPY 8u
static bool k76_copied_continuation(k76_marks *m, const struct py_try_region *r)
{
    const py_code *c = m->c;
    if (!r || r->dispatch >= r->after || r->after > c->norm.count) return false;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!m->s->work) { m->failed = true; return false; }
        --m->s->work;
        if (h->tail < r->dispatch || h->tail >= r->after) continue;
        uint32_t size = 0;
        for (uint32_t k = h->tail; k < r->after && k - h->tail < K76_MAX_COPY; k++)
        {
            const py_op *p = c->norm.ops + k;
            if (p->flags & (PY_JUMP | PY_SETUP)) break;
            if (p->id == OP(RETURN_VALUE) || p->id == OP(RETURN_CONST)) { size = k - h->tail + 1; break; }
        }
        if (!size || size > r->dispatch) continue;
        bool same = true;
        for (uint32_t i = 0; i < size && same; i++)
        {
            const py_op *x = c->norm.ops + h->tail + i, *y = c->norm.ops + r->dispatch - size + i;
            same = x->id == y->id && x->arg == y->arg && !(y->flags & (PY_JUMP | PY_SETUP));
        }
        if (same) return true;
    }
    return false;
}
static bool k76_loop_end(k76_marks *m, const struct py_try_region *r, const py_stmt *st)
{
    if ((m->c->view.mode != XXBYTE_PYTHON_MODE(3, 12) && m->c->view.mode != XXBYTE_PYTHON_MODE(3, 13)) || !st->next) return true;
    const py_stmt *last = st->orelse ? st->orelse : st->body;
    while (last && last->next)
    {
        if (!m->s->work) { m->failed = true; return false; }
        --m->s->work;
        last = last->next;
    }
    /* 3.13 (3.12 does not keep this marker): an else suite whose last statement is an if without else
     * and with a body that leaves (return, raise, break, continue) joins the
     * end of the try statement through the false edge alone. That join keeps
     * the marker; region recovery reads it as a trailing pass of the suite.
     * Without it the statements were not an else suite of this try. */
    if (m->c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && last && st->orelse && last->kind == PS_IF && !last->orelse && last->body)
    {
        const py_stmt *tail = last->body;
        while (tail->next)
        {
            if (!m->s->work) { m->failed = true; return false; }
            --m->s->work;
            tail = tail->next;
        }
        /* Only when every handler leaves: a handler that falls through
         * joins the same place and the boundary is visible without a marker. */
        bool leaving = tail->kind == PS_RETURN || tail->kind == PS_RAISE || tail->kind == PS_BREAK || tail->kind == PS_CONTINUE;
        for (const py_handler *h = st->handlers; h && leaving; h = h->next)
        {
            const py_stmt *end = h->body;
            while (end && end->next)
            {
                if (!m->s->work) { m->failed = true; return false; }
                --m->s->work;
                end = end->next;
            }
            leaving = end && (end->kind == PS_RETURN || end->kind == PS_RAISE || end->kind == PS_BREAK || end->kind == PS_CONTINUE);
        }
        if (leaving)
        {
            py_reason(m->c->result, NULL, "else suite ends with a leaving branch but has no try-end line marker before its continuation");
            return false;
        }
    }
    if (m->c->view.mode != XXBYTE_PYTHON_MODE(3, 12)) return true;
    if (!last || (last->kind != PS_FOR && last->kind != PS_WHILE) || !K76_LOOP_END(st, last)) return true;
    if (k76_copied_continuation(m, r)) return true;
    if (m->failed) return false;
    py_reason(m->c->result, NULL, "try statement ends with a loop but has no try-end line marker before its continuation");
    return false;
}
static bool k76_marks_suite(k76_marks *m, const py_stmt *st, unsigned depth)
{
    if (depth > 64) { m->failed = true; return false; }
    for (; st; st = st->next)
    {
        if (!m->s->work) { m->failed = true; return false; }
        --m->s->work;
        if (st->kind == PS_TRY && !st->finalbody)
        {
            const struct py_try_region *r = py_table_statement_try(m->s, m->c, st);
            if (!m->s->work) { m->failed = true; return false; }
            if (r && (!k76_pass(m, r, st->orelse, false) || !k76_pass(m, r, st->next, true) || !k76_loop_end(m, r, st))) return false;
        }
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!k76_marks_suite(m, h->body, depth + 1)) return false;
        if (!k76_marks_suite(m, st->body, depth + 1) || !k76_marks_suite(m, st->orelse, depth + 1)
            || !k76_marks_suite(m, st->finalbody, depth + 1)) return false;
    }
    return true;
}
bool py_k76_pass_markers(py_source *s, py_code *c)
{
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !c->exception_count || !c->first || !c->owners) return true;
    k76_marks m = {s, c, NULL, false};
    if (k76_marks_suite(&m, c->first, 0)) return true;
    if (m.failed) py_reason(c->result, NULL, "try-end marker proof line table/node/work limit");
    return false;
}

bool py_k76_loop_exit(py_source *s, const py_code *c, uint32_t header, uint32_t target)
{
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || target >= header) return true;
    /* The loop lies in the handler block of a try and returns to the
     * ordinary code behind that try's protected range. */
    for (const struct py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->dispatch <= header && header < r->after && target >= r->protected_end && target < r->dispatch) return true;
    }
    return false;
}

bool py_k76_forever_exit(py_source *s, const py_code *c, uint32_t body_first, uint32_t region_end, uint32_t end,
    uint32_t exit, uint32_t outer_exit)
{
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || exit == region_end) return true;
    if (exit > end && exit != outer_exit && exit != c->region_exit)
    {
        /* I11b: a loop that ends the range (a match case body) may leave to
         * the join of the enclosing statement, which another branch of that
         * statement also names. Anything behind the loop inside the range
         * would be skipped, so it must end the range. */
        bool join = false;
        if (region_end == end && exit <= c->norm.count)
            for (uint32_t j = end; j < exit && !join; j++)
            {
                if (!s->work) return false;
                --s->work;
                join = (c->norm.ops[j].flags & PY_JUMP) && !(c->norm.ops[j].flags & PY_SETUP) && c->norm.ops[j].target == exit;
            }
        if (!join) return false;
    }
    for (const struct py_try_region *r = c->tries; r; r = r->next)
    {
        if (r->first < body_first || r->first >= region_end) continue;
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!s->work) return false;
            --s->work;
            if (h->tail >= h->end || h->tail >= c->norm.count) continue;
            const py_op *p = c->norm.ops + h->tail;
            if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && p->target == region_end) return false;
        }
    }
    return true;
}
