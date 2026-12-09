/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_f1.h"
#include "xxdecompiler_python_cleanup.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

/* A jump the compiler's jump threading considers: not a loop iterator, a
 * suspension or a block setup. */
static bool f1_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_SETUP)) == PY_JUMP && p->id != OP(FOR_ITER) && p->id != OP(SEND)
        && !(p->flags & PY_GEN_SKIP);
}
/* The innermost exception-table entry that protects `pc` (index + 1), 0 when
 * none does, SIZE_MAX on the work limit. Entries nest. */
static size_t f1_protection(py_source *s, const py_code *c, uint32_t pc)
{
    size_t best = 0;
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        if (!s->work) return SIZE_MAX;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->first > pc || pc >= e->end) continue;
        if (!best || e->end - e->first < c->exceptions[best - 1].end - c->exceptions[best - 1].first) best = i + 1;
    }
    return best;
}
/* The statement with this identity in a recovered suite. */
static const py_stmt *f1_find(py_source *s, const py_stmt *st, uint32_t identity, unsigned depth)
{
    if (depth > 64) return NULL;
    for (; st; st = st->next)
    {
        if (!s->work) return NULL;
        --s->work;
        if (st->identity == identity) return st;
        const py_stmt *found = f1_find(s, st->body, identity, depth + 1);
        if (!found) found = f1_find(s, st->orelse, identity, depth + 1);
        if (!found) found = f1_find(s, st->finalbody, identity, depth + 1);
        for (const py_handler *h = st->handlers; h && !found; h = h->next)
            found = f1_find(s, h->body, identity, depth + 1);
        if (found) return found;
    }
    return NULL;
}
/* From 3.13 a try statement ends its else suite, and a try/finally its
 * normal finally copy, with JUMP_NO_INTERRUPT. The compiler threads no
 * conditional jump through that jump, so a test at the end of such a suite
 * stays aimed at it (later the latch copy made for that entry) without any
 * continue; behind an explicit continue the jump leaves a NOP instead. True
 * when the conditional jump `pc` may be such a test before the latch
 * `latch`: it lies behind the protected body of a try statement and no
 * handler of that statement exits to code at or before it (which would make
 * that code a following statement, not the else suite), or behind the body
 * of a try/finally. -1 on the work limit. */
static int f1_suite_tail(py_source *s, const py_code *c, uint32_t pc, uint32_t latch)
{
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (r->protected_end > pc || r->first >= pc || r->first <= c->norm.ops[latch].target) continue;
        bool following = false;
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!s->work) return -1;
            --s->work;
            if (h->tail >= c->norm.count) continue;
            const py_op *exit = c->norm.ops + h->tail;
            following |= (exit->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && exit->target >= r->protected_end
                && exit->target <= pc;
        }
        if (!following) return 1;
    }
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (!r->with && r->body_end <= pc && r->first < pc && r->first > c->norm.ops[latch].target) return 1;
    }
    return 0;
}
static int f1_entered(py_source *s, const py_code *c, uint32_t pc)
{
    if (!c || pc >= c->norm.count || c->view.mode < PY(10) || c->view.mode > PY(14)) return 0;
    const py_op *latch = c->norm.ops + pc;
    if ((latch->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || latch->target >= pc) return 0;
    bool old = c->view.mode < PY(12);
    /* Another instruction falls through into the latch. */
    bool entered_below = pc && !(latch[-1].flags & PY_STOP) && (latch[-1].flags & (PY_JUMP | PY_COND)) != PY_JUMP;
    size_t home = f1_protection(s, c, pc);
    if (home == SIZE_MAX) return -1;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        const py_op *p = c->norm.ops + j;
        /* The scan is bounded by the op count; only jumps into the latch pay
         * work (F1 finish: a work unit per instruction and latch spent the
         * module's shared budget). */
        if (j == pc || !f1_jump(p) || p->target != pc) continue;
        if (!s->work) return -1;
        --s->work;
        /* A jump that leaves a protected suite aims at the suite's block
         * end (a marker instruction while the compiler threads jumps), so it
         * is never threaded and proves nothing by itself. From 3.13 the
         * compiler gives each entry of a line-less latch its own copy: one
         * latch shared with a fall-through entry has a line. */
        size_t from = f1_protection(s, c, j);
        if (from == SIZE_MAX) return -1;
        if (from != home && !(c->view.mode >= PY(13) && entered_below)) continue;
        if (c->view.mode >= PY(13) && (p->flags & PY_COND) && !entered_below)
        {
            int tail = f1_suite_tail(s, c, j, pc);
            if (tail < 0) return -1;
            if (tail) continue;
        }
        if (old)
        {
            /* A conditional jump, a break and the normal exit of a with
             * statement carry a line: they stay aimed at a line-less latch
             * as well and prove nothing. */
            if ((p->flags & PY_COND) || (c->edges && c->edges[j].kind == PY_EDGE_BREAK)) continue;
            if (c->owners && c->owners[j] && c->owners[j] != PY_NO_INDEX)
            {
                const py_stmt *owner = f1_find(s, c->first, c->owners[j], 0);
                if (!s->work) return -1;
                if (owner && owner->kind == PS_BREAK) continue;
            }
            bool manager = false;
            for (const struct py_cleanup_region *r = c->cleanups; r && !manager; r = r->next)
            {
                if (!s->work) return -1;
                --s->work;
                manager = r->with && j >= r->body_end && (j < r->after || j < r->handler_end);
            }
            if (manager) continue;
            return 1;
        }
        /* 3.12+: a conditional jump over one backward jump to the same header
         * is how the assembler spells a conditional backward jump. Its
         * target is the instruction after that stub by construction. */
        if ((p->flags & PY_COND) && j + 2 == pc && (c->norm.ops[j + 1].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
            && c->norm.ops[j + 1].target == latch->target) continue;
        return 1;
    }
    return 0;
}
int py_f1_entered_latch(py_source *s, const py_code *c, uint32_t pc)
{
    int entered = f1_entered(s, c, pc);
    if (entered <= 0) return entered;
    /* The proof says the latch has a line of its own. A latch that something
     * falls into and that shares the line of that instruction took the line
     * from it: it is the compiler's line-less latch, and the compiler would
     * have threaded the entering jump. Not compiler output (3.12+; a table
     * without lines is judged by the jumps alone). */
    if (c->view.mode < PY(12) || !pc) return 1;
    const py_op *before = c->norm.ops + pc - 1;
    if ((before->flags & PY_STOP) || (before->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP) return 1;
    int same = py_f1_same_line(s, c, pc, pc - 1);
    if (same < 0) return -1;
    return same ? 2 : 1;
}
static int32_t f1_line(const xxbyte_python_position *p, size_t count, uint32_t offset)
{
    size_t lo = 0, hi = count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (offset < p[mid].start) hi = mid;
        else if (offset >= p[mid].end) lo = mid + 1;
        else return p[mid].line;
    }
    return -1;
}
/* The decoded line table of the code object a line question was last asked
 * for. Decoding it for every question spent the module's shared work budget
 * and arena once per question, so large modules lost objects recovered late
 * (F1 finish); the table is decoded once per code object in a row and the
 * buffer is reused. */
struct py_f1_lines
{
    xxbyte_python_code_view view;      /* the code object the table describes (valid when `known`) */
    bool known;
    xxbyte_python_position *buffer;    /* arena-owned, `capacity` entries */
    size_t count, capacity;            /* count 0: no line table for `view` */
};
/* The decoded line table (arena), NULL when unavailable; NULL with the work
 * drained means the work limit. */
static xxbyte_python_position *f1_positions(py_source *s, const py_code *c, size_t *count)
{
    size_t again = 0, need = 0;
    struct py_f1_lines *cache = s->f1_lines;
    *count = 0;
    if (!cache)
    {
        cache = (struct py_f1_lines *)xdc_arena_alloc(&s->arena, sizeof(*cache));
        if (!cache) { s->work = 0; return NULL; }
        cache->known = false;
        cache->buffer = NULL;
        cache->count = cache->capacity = 0;
        s->f1_lines = cache;
    }
    /* Keyed by the view, not by the py_code address: statement collectors
     * on the stack also carry a view and may reuse an address. */
    if (cache->known && cache->view.object == c->view.object && cache->view.mode == c->view.mode
        && cache->view.code == c->view.code && cache->view.line_table == c->view.line_table
        && cache->view.line_table_size == c->view.line_table_size && cache->view.metadata.code_size == c->view.metadata.code_size
        && cache->view.metadata.first_line == c->view.metadata.first_line)
    {
        *count = cache->count;
        return cache->count ? cache->buffer : NULL;
    }
    cache->known = false;
    cache->count = 0;
    if (xxbyte_python_view_positions(&c->view, NULL, 0, &need) != XXBYTE_STATUS_OK || !need || need > PY_MAX_OPS * 4u)
    {
        cache->view = c->view; /* no usable line table: answered the same way until another object asks */
        cache->known = true;
        return NULL;
    }
    if (need > s->work) { s->work = 0; return NULL; }
    s->work -= need;
    if (need > cache->capacity)
    {
        xxbyte_python_position *fresh = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, need * sizeof(*fresh));
        if (!fresh) { s->work = 0; return NULL; }
        cache->buffer = fresh;
        cache->capacity = need;
    }
    if (xxbyte_python_view_positions(&c->view, cache->buffer, need, &again) != XXBYTE_STATUS_OK || again != need)
    {
        cache->view = c->view;
        cache->known = true;
        return NULL;
    }
    cache->view = c->view;
    cache->known = true;
    cache->count = need;
    *count = need;
    return cache->buffer;
}
int py_f1_later_line(py_source *s, const py_code *c, uint32_t begin, uint32_t pc)
{
    if (!c || pc >= c->norm.count || pc <= begin) return 0;
    size_t count = 0;
    xxbyte_python_position *positions = f1_positions(s, c, &count);
    if (!positions) return s->work ? 0 : -1;
    int32_t line = f1_line(positions, count, c->norm.ops[pc].offset);
    if (line < 0) return 0;
    for (uint32_t j = begin; j < pc; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (f1_line(positions, count, c->norm.ops[j].offset) >= line) return 0;
    }
    return 1;
}
int py_f1_later_body_line(py_source *s, const py_code *c, uint32_t begin, uint32_t pc, uint32_t suite)
{
    if (!c || pc >= c->norm.count || suite >= c->norm.count || pc <= begin) return 0;
    size_t count = 0;
    xxbyte_python_position *positions = f1_positions(s, c, &count);
    if (!positions) return s->work ? 0 : -1;
    int32_t line = f1_line(positions, count, c->norm.ops[pc].offset);
    int32_t finally_line = f1_line(positions, count, c->norm.ops[suite].offset);
    if (line < 0 || finally_line < 0 || line >= finally_line) return 0;
    for (uint32_t j = begin; j < pc; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        int32_t other = f1_line(positions, count, c->norm.ops[j].offset);
        if (other >= line && other < finally_line) return 0;
    }
    return 1;
}
int py_f1_same_line(py_source *s, const py_code *c, uint32_t pc, uint32_t other)
{
    if (!c || pc >= c->norm.count || other >= c->norm.count) return 0;
    size_t count = 0;
    xxbyte_python_position *positions = f1_positions(s, c, &count);
    if (!positions) return s->work ? 0 : -1;
    int32_t line = f1_line(positions, count, c->norm.ops[pc].offset);
    return line >= 0 && line == f1_line(positions, count, c->norm.ops[other].offset);
}
int py_f1_finally_pass(py_source *s, const py_code *c, uint32_t begin, uint32_t body_end, uint32_t suite)
{
    if (!c || c->view.mode != PY(10) || body_end >= c->norm.count || body_end <= begin + 1) return 0;
    const py_op *ops = c->norm.ops;
    uint32_t block = ops[body_end].id == OP(POP_BLOCK) ? body_end : ops[body_end - 1].id == OP(POP_BLOCK) ? body_end - 1 : 0;
    if (!block || block <= begin) return 0;
    uint32_t from = 0, entries = 0;
    bool conditional = false;
    for (uint32_t j = begin; j < block; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (f1_jump(ops + j) && ops[j].target == block) from = j + 1, conditional |= (ops[j].flags & PY_COND) != 0, ++entries;
    }
    if (!from) return 0;
    int lined = py_f1_same_line(s, c, block, block);
    if (lined < 0) return -1;
    if (lined)
    {
        int later = py_f1_later_line(s, c, begin, block);
        /* F1 finish: a return of the body leaves its finally copy before the
         * join; those lines are not body lines. Only a join with two entries
         * needs the pass (with one, both forms compile alike and the
         * existing output stays). */
        uint32_t into = entries + (!(ops[block - 1].flags & PY_STOP) && (ops[block - 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP);
        if (!later && suite < c->norm.count && into >= 2) later = py_f1_later_body_line(s, c, begin, block, suite);
        return later;
    }
    /* The compiler's own join carries no line. A body without any line is
     * not compiler output and hides a pass. */
    for (uint32_t j = begin; j < block; ++j)
    {
        lined = py_f1_same_line(s, c, j, j);
        if (lined) return lined < 0 ? -1 : 0;
    }
    if (!conditional) return 0;
    /* F1 finish: the compiler copies the exit block only for a join with
     * more than one entry. A join that only jumps enter once (the arm before
     * it ends in a return or raise) compiles alike with and without the
     * pass, so there is nothing to tell. */
    if (!(ops[block - 1].flags & PY_STOP) && (ops[block - 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP) ++entries;
    if (entries < 2) return 0;
    /* Only where the pass changes the code: the compiler copies a line-less
     * exit block (the finally copy runs straight into a return) for every
     * entry, so a join in front of one has a line. */
    for (uint32_t q = block + 1; q < c->norm.count; ++q)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[q].flags & (PY_JUMP | PY_SETUP)) return 0;
        if (ops[q].flags & PY_STOP) return ops[q].id == OP(RETURN_VALUE) ? 2 : 0;
    }
    return 0;
}
int py_f1_while_continue(py_source *s, py_code *c, py_code *body, py_stmt *loop, uint32_t latch)
{
    if (!c || !body || !loop || c->view.mode != PY(14)) return 0;
    int entered = py_f1_entered_latch(s, body, latch);
    if (entered != 1) return entered < 0 ? -1 : 0;
    py_stmt *st = py_add_stmt(s, body, PS_CONTINUE, NULL, NULL);
    if (!st) return -1;
    loop->body = body->first;
    c->owners[latch] = st->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_CONTINUE, c->norm.ops[latch].target, st->identity};
    return 1;
}
bool py_f1_review(py_source *s, py_code *c)
{
    if (!c || c->genexpr || !c->owners || c->view.mode < PY(10) || c->view.mode > PY(14) || c->norm.count < 2) return true;
    /* One pass marks the instructions another jump aims at; a latch that no
     * jump enters needs no further proof (F1 finish: the per-latch proofs
     * spent the module's shared work budget on every loop). */
    uint8_t *aimed = (uint8_t *)xdc_arena_alloc(&s->arena, c->norm.count);
    if (!aimed) goto limit;
    memset(aimed, 0, c->norm.count);
    bool any = false;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        const py_op *q = c->norm.ops + j;
        if (!(q->flags & PY_JUMP)) continue; /* the scan is bounded by the op count; jumps pay the work */
        if (!s->work) goto limit;
        --s->work;
        if (f1_jump(q) && q->target < c->norm.count && q->target != j) aimed[q->target] = 1;
        any |= (q->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && q->target < j;
    }
    if (!any) return true;
    for (uint32_t pc = 1; pc < c->norm.count; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        if (!aimed[pc] || (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || p->target >= pc || (p->flags & PY_GEN_SKIP)) continue;
        if (c->edges && c->edges[pc].kind == PY_EDGE_CONTINUE) continue; /* a printed continue */
        /* Only the line-less latch kinds: a for statement, or a 3.14
         * top-tested while statement. A comprehension's latch has a line. */
        uint32_t header = c->owners[p->target];
        if (!header || header == PY_NO_INDEX) continue;
        const py_stmt *loop = f1_find(s, c->first, header, 0);
        if (!s->work) goto limit;
        if (!loop || !(loop->kind == PS_FOR ? c->norm.ops[p->target].id == OP(FOR_ITER) || (loop->flags & 1u)
                : loop->kind == PS_WHILE && c->view.mode == PY(14) && c->edges && c->edges[pc].kind != PY_EDGE_NONE
                    && p->raw.id == OP(JUMP_BACKWARD))) continue;
        int entered = py_f1_entered_latch(s, c, pc);
        if (entered < 0) goto limit;
        if (!entered) continue;
        const py_stmt *owner = c->owners[pc] && c->owners[pc] != PY_NO_INDEX ? f1_find(s, c->first, c->owners[pc], 0) : NULL;
        if (!s->work) goto limit;
        /* The pass marker of a joined if/else is a statement of its own either way. */
        if (owner && owner->kind == PS_PASS && (owner->flags & 1u)) continue;
        if (entered == 1 && owner && owner->kind == PS_CONTINUE) continue;
        py_reason(c->result, p, entered == 2 ? "entered loop latch has no line of its own (the compiler threads such a jump to the loop header)"
            : "entered loop latch has a line of its own but no printed continue");
        return false;
    }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
