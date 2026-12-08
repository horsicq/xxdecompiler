/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k82.h"
#include "xxdecompiler_python_legacy_while.h"
#include "xxdecompiler_python_legacy_latch.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

bool py_k82_empty_arm_loop(const py_code *c, const py_loop *loop, uint32_t pc, uint32_t jump, uint32_t join)
{
    if (!loop) return c && !c->expression_base;
    /* Only enclosing for loops keep their iterator below the statement. */
    unsigned iterators = 0, depth = 0;
    for (const py_loop *l = loop; l; l = l->parent)
    {
        if (++depth > 64) return false;
        if (l->form == 1) ++iterators;
    }
    if (!c || c->expression_base != iterators) return false;
    if (!c || c->view.mode < PY(6) || c->view.mode > PY(9) || loop->latch == PY_NO_INDEX
        || loop->latch >= c->norm.count || loop->header >= pc || jump <= pc || join <= jump
        || join >= loop->latch) return false;
    const py_op *latch = c->norm.ops + loop->latch;
    /* The latch is the plain backward jump to the loop header. */
    return (latch->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && latch->target < pc;
}
/* A break spelled by its release: BREAK_LOOP (3.6/3.7, normalized to a
 * PY_LEGACY_LOOP forward jump to the loop exit) or a plain JUMP_ABSOLUTE
 * (3.8/3.9). */
static bool break_spelling(const py_code *c, const py_op *p)
{
    if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP) return false;
    if (c->view.mode <= PY(7))
        return p->raw.id == OP(BREAK_LOOP) && (p->flags & PY_LEGACY_LOOP) && p->id == OP(JUMP_FORWARD);
    return p->raw.id == OP(JUMP_ABSOLUTE);
}
/* 3.6/3.7: the loop's normalized POP_BLOCK; BREAK_LOOP leaves to the
 * SETUP_LOOP target right behind it. */
static bool block_close(const py_code *c, uint32_t at)
{
    return at < c->norm.count && c->norm.ops[at].raw.id == OP(POP_BLOCK) && c->norm.ops[at].id == OP(NOP)
        && (c->norm.ops[at].flags & PY_LEGACY_LOOP);
}
/* A break of a loop nested in the branch region: forward, not to the join,
 * spelled BREAK_LOOP (3.6/3.7) or JUMP_ABSOLUTE landing right behind that
 * inner loop's backward latch (3.8/3.9). */
static bool inner_break(const py_code *c, const py_op *p, uint32_t at, uint32_t to, uint32_t join)
{
    if (to <= at || to == join) return false;
    if (c->view.mode <= PY(7)) return p->raw.id == OP(BREAK_LOOP);
    const py_op *latch = c->norm.ops + to - 1;
    return p->raw.id == OP(JUMP_ABSOLUTE) && latch->raw.id == OP(JUMP_ABSOLUTE)
        && (latch->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && latch->target <= at;
}
bool py_k82_break_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const py_loop *loop)
{
    if (!s || !c || !loop || c->view.mode < PY(6) || c->view.mode > PY(9) || c->exception_count
        || !c->loops || !c->block_at || first >= end || end > c->norm.count || join > end || join <= first
        || loop->header >= c->norm.count || loop->exit >= c->norm.count || loop->exit <= join
        || !c->loops[(size_t)c->block_at[loop->header] * c->block_count + c->block_at[first]]) return false;
    /* The loop keeps its own plain backward latch to the header behind the
     * statement (the compiler emits it even when unreachable). */
    if (loop->latch >= c->norm.count || loop->latch < join || c->norm.ops[loop->latch].raw.id != OP(JUMP_ABSOLUTE)
        || (c->norm.ops[loop->latch].flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP
        || c->norm.ops[loop->latch].target > first) return false;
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
        const py_op *p = c->norm.ops + at;
        if (p->flags & PY_STOP)
        {
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS)) return false;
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
            /* The only new edge: a break of this loop, never a conditional exit. */
            if (edge == 0 && break_spelling(c, p) && (to == loop->exit || (c->view.mode <= PY(7)
                    && to == loop->exit + 1 && block_close(c, loop->exit)))) { left = true; continue; }
            /* Any other unconditional jump keeps the compiler's spelling: a
             * continue is an absolute backward jump, a suite end a relative
             * forward one. */
            if (edge == 0 && (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
                && p->raw.id != (uint32_t)(to <= at ? OP(JUMP_ABSOLUTE) : OP(JUMP_FORWARD)) && !inner_break(c, p, at, to, join))
                return false;
            if (to == join) { reached = true; continue; }
            if (to == loop->header || to == loop->latch) continue;
            if (to <= at || to < first || to >= end) return false;
            if (!seen[to - first])
            {
                if (tail == count) return false;
                seen[to - first] = 1;
                queue[tail++] = to;
            }
        }
    }
    /* Without a break this is py_shape_loop_join, which does not take
     * generators; a 3.6-3.9 generator body has the same plain graph. */
    return reached && (left || c->norm.generator);
}
bool py_k82_threaded_end(const py_norm *n, uint32_t setup, uint32_t pop)
{
    if (!n || !n->ops || setup >= pop || pop + 1u >= n->count) return false;
    const py_op *s = n->ops + setup, *j = n->ops + pop + 1u;
    if (s->raw.id != OP(SETUP_LOOP) || n->ops[pop].raw.id != OP(POP_BLOCK)) return false;
    /* The jump is the compiler's own end-of-suite jump: relative forward or
     * absolute, plain, past itself, and the SETUP_LOOP target equals its
     * target (the peephole pass retargets a setup aimed at an unconditional
     * jump to that jump's destination). */
    return (j->raw.id == OP(JUMP_FORWARD) || j->raw.id == OP(JUMP_ABSOLUTE))
        && (j->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && j->target > pop + 1u
        && j->target < n->count && s->target == j->target;
}
uint32_t py_k82_threaded_pop(py_source *s, const py_code *c, uint32_t setup, uint32_t end)
{
    if (!s || !c || c->view.mode < PY(6) || c->view.mode > PY(7) || setup + 3u >= c->norm.count
        || end > c->norm.count) return PY_NO_INDEX;
    const py_op *ops = c->norm.ops;
    if (ops[setup].raw.id != OP(SETUP_LOOP) || ops[setup].target <= setup + 3u) return PY_NO_INDEX;
    uint32_t pop = PY_NO_INDEX;
    for (uint32_t j = setup + 2u; j < end && j < ops[setup].target; ++j)
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        const py_op *latch = ops + j - 1;
        if (ops[j].raw.id == OP(POP_BLOCK) && latch->raw.id == OP(JUMP_ABSOLUTE)
            && (latch->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && latch->target == setup + 1u
            && py_k82_threaded_end(&c->norm, setup, j))
        {
            if (pop != PY_NO_INDEX) return PY_NO_INDEX;
            pop = j;
        }
    }
    /* The arm (or suite) that holds the loop ends with the threaded jump. */
    if (pop == PY_NO_INDEX || pop + 1u > end) return PY_NO_INDEX;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        /* Nothing reaches the inaccessible POP_BLOCK or the threaded jump. */
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP)) && pc != setup
            && (ops[pc].target == pop || ops[pc].target == pop + 1u)) return PY_NO_INDEX;
    }
    return pop;
}
static bool header_jump(const py_op *p, uint32_t header)
{
    return p->raw.id == OP(JUMP_ABSOLUTE) && (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
        && p->target == header;
}
/* 0 when refused, otherwise the continuation (the plain jump to the loop
 * header that follows the try statement). `with_else` selects the shape. */
/* An inaccessible unconditional jump (behind a return, raise or another
 * unconditional jump, and named by no jump or setup) is threaded by the
 * peephole pass only one step: a dead `if` suite end aimed at an outer suite
 * end jump keeps the outer jump's original target (3.6/3.7 bdb.effective).
 * Its target has no runtime effect; the comparator still checks it. */
static bool dead_jump(py_source *s, const py_code *c, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (!pc || pc >= c->norm.count || (ops[pc].flags & (PY_COND | PY_SETUP)) || !(ops[pc].flags & PY_JUMP)) return false;
    const py_op *prev = ops + pc - 1u;
    if (!(prev->flags & PY_STOP) && (!(prev->flags & PY_JUMP) || (prev->flags & (PY_COND | PY_SETUP)))) return false;
    for (uint32_t at = 0; at < c->norm.count; ++at)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[at].flags & (PY_JUMP | PY_SETUP)) && ops[at].target == pc) return false;
    }
    return true;
}
static uint32_t threaded_try(py_source *s, const py_code *c, const py_try_region *r, const py_loop *loop, uint32_t end,
    bool with_else)
{
    if (!s || !c || !r || !loop || c->view.mode < PY(6) || c->view.mode > PY(7) || c->norm.generator
        || (loop->form != 1 && loop->form != 2) || !r->dispatch || !r->handlers || loop->latch >= c->norm.count
        || loop->header >= r->first || r->dispatch >= r->after || r->after > end || end > loop->latch + 1u
        || end >= c->norm.count) return 0;
    const py_op *ops = c->norm.ops, *normal = ops + r->dispatch - 1;
    /* The statement after the try (or the latch) is the jump to the header. */
    uint32_t cont = end == loop->latch + 1u ? loop->latch : end;
    if (!header_jump(ops + cont, loop->header) || r->after > cont) return 0;
    if (!with_else)
    {
        /* No else suite: the try statement is directly followed by that jump. */
        if (r->after != cont || !header_jump(normal, loop->header)) return 0;
    }
    else if (r->after == cont || normal->raw.id != OP(JUMP_FORWARD)
        || (normal->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || normal->target != r->after
        || !py_legacy_threaded_join(s, c, r->after, cont)) return 0;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!s->work) return 0;
        --s->work;
        /* A handler without POP_EXCEPT never completes normally. */
        if (!h->name && h->pop == PY_NO_INDEX && h->tail == PY_NO_INDEX) continue;
        if (h->tail == PY_NO_INDEX || h->pop == PY_NO_INDEX || h->tail >= h->end || h->end > r->after
            || !h->pop || h->pop >= h->tail || ops[h->pop].raw.id != OP(POP_EXCEPT)
            || !header_jump(ops + h->tail, loop->header)) return 0;
        /* Unnamed: POP_EXCEPT, jump. Named: 3.6 POP_EXCEPT, the name cleanup
         * ending with END_FINALLY, jump; 3.7 the cleanup, POP_EXCEPT, jump. */
        if (h->name ? (c->view.mode == PY(6) ? ops[h->tail - 1].raw.id != OP(END_FINALLY)
                : h->pop + 1u != h->tail || ops[h->pop - 1].raw.id != OP(END_FINALLY))
            : h->pop + 1u != h->tail) return 0;
        /* Live exit, or the compiler's dead epilogue behind a raise/return. */
        bool live = h->tail + 1u == h->end && ops[h->pop].restore_target == r->dispatch;
        bool dead = !h->name && (ops[h->pop - 1].flags & PY_STOP) && (ops[h->pop - 1].id == OP(RAISE_VARARGS)
            || ops[h->pop - 1].id == OP(RETURN_VALUE));
        if (!live && !dead) return 0;
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return 0;
        --s->work;
        /* An explicit protected continue keeps its own proofs (CONTINUE_LOOP). */
        if (pc >= r->first && pc < cont && ops[pc].raw.id == OP(CONTINUE_LOOP)) return 0;
        /* The peephole pass threads every jump aimed at the continuation's
         * unconditional jump; a jump that still names it is not compiler
         * output of a try statement ending there. */
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP)) && ops[pc].target == cont && !dead_jump(s, c, pc)) return 0;
        /* Only the normal exit enters the else suite. */
        if (with_else && (pc < r->after || pc >= cont) && pc != r->dispatch - 1u
            && (ops[pc].flags & (PY_JUMP | PY_SETUP)) && ops[pc].target >= r->after && ops[pc].target < cont) return 0;
    }
    return cont;
}
bool py_k82_threaded_try(py_source *s, const py_code *c, const py_try_region *r, const py_loop *loop, uint32_t end)
{
    return threaded_try(s, c, r, loop, end, false) || threaded_try(s, c, r, loop, end, true);
}
uint32_t py_k82_protected_else(py_source *s, const py_code *c, const py_try_region *r, const py_loop *loop, uint32_t end)
{
    return threaded_try(s, c, r, loop, end, true);
}
/* Literal operand classes for the 3.7-3.9 AST optimizer model. */
enum { K82_UNKNOWN, K82_NUMBER, K82_FLOAT, K82_TEXT, K82_TUPLE, K82_OTHER };
static int literal_class(py_source *s, const py_expr *e, xxbyte_python_object_desc *d)
{
    memset(d, 0, sizeof(*d));
    if (e->kind == PE_NAME && (e->flags & 1u) && e->text)
    {
        if (!strcmp(e->text, "True")) return d->kind = XXBYTE_PYTHON_OBJECT_TRUE, K82_NUMBER;
        if (!strcmp(e->text, "False")) return d->kind = XXBYTE_PYTHON_OBJECT_FALSE, K82_NUMBER;
        return !strcmp(e->text, "None") || !strcmp(e->text, "...") || !strcmp(e->text, "Ellipsis") ? K82_OTHER : K82_UNKNOWN;
    }
    if (e->kind != PE_CONST || xxbyte_python_object_info(s->file, e->object, d) != XXBYTE_STATUS_OK) return K82_UNKNOWN;
    switch (d->kind)
    {
    case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE: case XXBYTE_PYTHON_OBJECT_INT:
    case XXBYTE_PYTHON_OBJECT_LONG: return K82_NUMBER;
    case XXBYTE_PYTHON_OBJECT_FLOAT: case XXBYTE_PYTHON_OBJECT_FLOAT_TEXT: case XXBYTE_PYTHON_OBJECT_COMPLEX:
    case XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT: return K82_FLOAT;
    case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES: return K82_TEXT;
    case XXBYTE_PYTHON_OBJECT_TUPLE: return K82_TUPLE;
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_ELLIPSIS: return K82_OTHER;
    default: return K82_UNKNOWN;
    }
}
static bool literal_zero(int kind, const xxbyte_python_object_desc *d)
{
    if (d->kind == XXBYTE_PYTHON_OBJECT_FALSE) return true;
    if (kind == K82_NUMBER) return (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && !d->int64_value;
    return kind == K82_FLOAT && (d->flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && d->real == 0.0 && d->imag == 0.0;
}
static bool small_int(int kind, const xxbyte_python_object_desc *d, int64_t *value)
{
    if (kind != K82_NUMBER) return false;
    if (d->kind == XXBYTE_PYTHON_OBJECT_TRUE || d->kind == XXBYTE_PYTHON_OBJECT_FALSE)
        return *value = d->kind == XXBYTE_PYTHON_OBJECT_TRUE, true;
    if (!(d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)) return false;
    *value = d->int64_value;
    return true;
}
/* true when the folding pass leaves this operation of two literals as code:
 * the operation raises (ZeroDivisionError, TypeError, ValueError) or its
 * result exceeds the pass's limits. 3.7-3.9 AST optimizer: string
 * formatting is never folded, MAX_STR_SIZE 4096, MAX_COLLECTION_SIZE 256,
 * MAX_INT_SIZE 128 bits. 3.6 peephole pass (`peephole`): a sized result
 * longer than 20 is discarded, integers have no limit. Anything not proven
 * kept counts as folded (refused). */
static bool binary_kept(py_source *s, const py_expr *e, bool peephole)
{
    xxbyte_python_object_desc da, db;
    int ka = literal_class(s, e->a, &da), kb = literal_class(s, e->b, &db);
    if (ka == K82_UNKNOWN || kb == K82_UNKNOWN) return false;
    uint32_t op = e->arg; /* NB_* order, as BINARY_OP */
    int64_t ia = 0, ib = 0;
    if (op == 4u || ka == K82_OTHER || kb == K82_OTHER) return true; /* @, None, Ellipsis */
    if (op == 6u && ka == K82_TEXT) return !peephole; /* string formatting */
    if ((op == 2u || op == 6u || op == 11u) && (kb == K82_NUMBER || kb == K82_FLOAT) && literal_zero(kb, &db))
        return true;
    bool numbers = (ka == K82_NUMBER || ka == K82_FLOAT) && (kb == K82_NUMBER || kb == K82_FLOAT);
    if (numbers)
    {
        if ((op == 1u || op == 3u || op == 7u || op == 9u || op == 12u) && (ka == K82_FLOAT || kb == K82_FLOAT)) return true;
        if ((op == 3u || op == 9u) && small_int(kb, &db, &ib) && ib < 0) return true;
        if (!peephole && (op == 3u || op == 5u || op == 8u))
        {
            /* Integer size limits: decided only for 64-bit values. */
            if (ka != K82_NUMBER || kb != K82_NUMBER) return false;
            if (!small_int(ka, &da, &ia) || !small_int(kb, &db, &ib)) return false;
            unsigned bits_a = 0, bits_b = 0;
            for (uint64_t v = ia < 0 ? (uint64_t)0 - (uint64_t)ia : (uint64_t)ia; v; v >>= 1) ++bits_a;
            for (uint64_t v = ib < 0 ? (uint64_t)0 - (uint64_t)ib : (uint64_t)ib; v; v >>= 1) ++bits_b;
            if (op == 5u) return bits_a && bits_b && bits_a + bits_b > 128u;
            if (op == 8u) return ib > 0 && bits_a > 1u && (uint64_t)bits_a * (uint64_t)ib > 128u;
            return ia && (ib > 128 || (int64_t)bits_a > 128 - ib);
        }
        return false;
    }
    bool text_a = ka == K82_TEXT || ka == K82_TUPLE, text_b = kb == K82_TEXT || kb == K82_TUPLE;
    if (op == 5u && (text_a != text_b))
    {
        /* sequence * int: the result size limit. */
        const xxbyte_python_object_desc *seq = text_a ? &da : &db;
        int number = text_a ? kb : ka;
        int64_t n = 0;
        if (!small_int(number, text_a ? &db : &da, &n)) return number == K82_FLOAT;
        bool tuple = seq->kind == XXBYTE_PYTHON_OBJECT_TUPLE;
        if (!tuple && seq->kind == XXBYTE_PYTHON_OBJECT_STR && !(seq->flags & XXBYTE_PYTHON_OBJECT_ASCII)) return false;
        uint64_t limit = peephole ? 20u : tuple ? 256u : 4096u;
        return n > 0 && seq->count && (uint64_t)n > limit / seq->count;
    }
    if (op == 0u && ka == kb && da.kind == db.kind) /* concatenation */
    {
        if (!peephole) return false;
        if (da.kind == XXBYTE_PYTHON_OBJECT_STR && !((da.flags & db.flags) & XXBYTE_PYTHON_OBJECT_ASCII)) return false;
        return (uint64_t)da.count + db.count > 20u;
    }
    return true; /* a sequence with a number or another sequence type: TypeError */
}
/* 1 when CPython 3.7-3.9's AST optimizer (or, with `peephole`, the 3.6
 * peephole pass) folds the expression into one constant, 0 when it stays
 * code, -1 on the work/depth limit. Folding is bottom-up: an operand that
 * stays code keeps its parent. The 3.6 pass folds -, + and ~ but not `not`
 * (whose jump form the 3.6 not-test proofs own). */
static int ast_folds(py_source *s, const py_expr *e, unsigned depth, bool peephole)
{
    if (!e || depth >= 64 || !s->work) return -1;
    --s->work;
    if (e->kind == PE_CONST || (e->kind == PE_NAME && (e->flags & 1u))) return 1;
    if (e->kind == PE_TUPLE)
    {
        /* 3.6 keeps BUILD_TUPLE 0 (`()`); the AST optimizer folds it. */
        if ((e->count && !e->items) || (peephole && !e->count)) return 0;
        for (size_t j = 0; j < e->count; ++j)
        {
            int r = ast_folds(s, e->items[j], depth + 1, peephole);
            if (r <= 0) return r;
        }
        return 1;
    }
    if (e->kind == PE_UNARY && e->a && e->text)
    {
        int r = ast_folds(s, e->a, depth + 1, peephole);
        if (r <= 0) return r;
        if (!strcmp(e->text, "not ")) return !peephole;
        xxbyte_python_object_desc d;
        int k = literal_class(s, e->a, &d);
        /* -x, +x, ~x raise on text, tuples, None and Ellipsis; ~ on floats. */
        return k == K82_TEXT || k == K82_TUPLE || k == K82_OTHER || (k == K82_FLOAT && !strcmp(e->text, "~")) ? 0 : 1;
    }
    if (e->kind == PE_BINARY && e->a && e->b)
    {
        int r = ast_folds(s, e->a, depth + 1, peephole);
        if (r > 0) r = ast_folds(s, e->b, depth + 1, peephole);
        if (r <= 0) return r;
        return binary_kept(s, e, peephole) ? 0 : 1;
    }
    return 0;
}
/* 1 when a while test from bytecode cannot be the compiler's spelling, 0
 * when it can, -1 on the work/depth limit. 3.6: a literal the compiler
 * drops itself (expr_constant: a number, string, bytes, None/True/False or
 * Ellipsis literal; a constant the peephole pass produced, -1 or a tuple,
 * keeps its LOAD_CONST test), or a compound of literals that the peephole
 * pass would have folded into one LOAD_CONST (when it ran). 3.7-3.9: any
 * expression the AST optimizer folds into a constant (ast_folds). */
static int dropped_test(py_source *s, const py_code *c, const py_expr *e, bool peephole)
{
    if (c->view.mode >= PY(7)) return ast_folds(s, e, 0, false);
    if (e->kind == PE_NAME && (e->flags & 1u)) return 1;
    /* A 3.6 compound of literals is spelled as code only where the
     * peephole pass could not fold it (or did not run). */
    if (e->kind != PE_CONST)
    {
        /* One LOAD_CONST before the test jump is the peephole pass's own
         * result (the 3.6 folding proofs rebuild its source expression). */
        const py_op *ops = c->norm.ops;
        if (!peephole || e->first_op + 1u >= c->norm.count
            || (ops[e->first_op].raw.id == OP(LOAD_CONST) && (ops[e->first_op + 1u].flags & PY_COND))) return 0;
        return ast_folds(s, e, 0, true);
    }
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return 0;
    switch (d.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS: case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
        return 1;
    case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG:
        return !(d.flags & XXBYTE_PYTHON_OBJECT_NEGATIVE);
    case XXBYTE_PYTHON_OBJECT_FLOAT: case XXBYTE_PYTHON_OBJECT_FLOAT_TEXT:
        return (d.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && !(d.real_bits >> 63);
    case XXBYTE_PYTHON_OBJECT_COMPLEX: case XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT:
        /* An imaginary literal: +0.0 real part, non-negative imaginary. */
        return (d.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && !d.real_bits && !(d.imag_bits >> 63);
    default:
        return 0;
    }
}
/* 1 when no while test is dropped by the compiler, 0 when one is, -1 on the
 * work/depth limit. */
static int constant_whiles(py_source *s, const py_code *c, const py_stmt *st, bool peephole, unsigned depth)
{
    if (depth > 64) return -1;
    for (; st; st = st->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (st->kind == PS_WHILE && st->a && st->a->first_op != PY_NO_INDEX)
        {
            int dropped = dropped_test(s, c, st->a, peephole);
            if (dropped) return dropped > 0 ? 0 : -1;
        }
        int r = constant_whiles(s, c, st->body, peephole, depth + 1);
        if (r > 0) r = constant_whiles(s, c, st->orelse, peephole, depth + 1);
        if (r > 0) r = constant_whiles(s, c, st->finalbody, peephole, depth + 1);
        for (const py_handler *h = st->handlers; r > 0 && h; h = h->next)
            r = constant_whiles(s, c, h->body, peephole, depth + 1);
        if (r <= 0) return r;
    }
    return 1;
}
/* 0 when an expression from bytecode is a tuple display of literals built
 * by a raw BUILD_TUPLE: 3.6-3.9 fold it into one constant, so BUILD_TUPLE over
 * constant loads is not their output. A tuple the recovery expands from a
 * folded constant (LOAD_CONST of a tuple, e.g. the positional tuple of
 * `f(1, **kw)`) is the compiler's own folding and is not checked. Spellings
 * with EXTENDED_ARG (a constant index or item count above 255) are not
 * judged. 1 otherwise, -1 on the work/depth limit. */
static int literal_tuples(py_source *s, const py_code *c, const py_expr *e, unsigned depth)
{
    if (!e) return 1;
    if (depth > 64 || !s->work) return -1;
    --s->work;
    if (e->kind == PE_TUPLE && e->count && e->count <= 255 && e->items && e->count < c->norm.count
        && e->first_op < c->norm.count - e->count && c->norm.ops[e->first_op + e->count].raw.id == OP(BUILD_TUPLE)
        && c->norm.ops[e->first_op + e->count].raw_arg == e->count && c->norm.ops[e->first_op + e->count].raw.size == 2)
    {
        /* One plain constant load per item, directly followed by BUILD_TUPLE. */
        bool literal = true;
        for (size_t j = 0; literal && j < e->count; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            const py_op *load = c->norm.ops + e->first_op + j;
            literal = e->items[j] && e->items[j]->first_op == e->first_op + j
                && load->raw.id == OP(LOAD_CONST) && load->raw.size == 2 && (e->items[j]->kind == PE_CONST
                || (e->items[j]->kind == PE_NAME && (e->items[j]->flags & 1u)));
        }
        if (literal) return 0;
    }
    int r = literal_tuples(s, c, e->a, depth + 1);
    if (r > 0) r = literal_tuples(s, c, e->b, depth + 1);
    if (r > 0) r = literal_tuples(s, c, e->c, depth + 1);
    for (size_t j = 0; r > 0 && e->items && j < e->count; ++j)
        r = literal_tuples(s, c, e->items[j], depth + 1);
    return r;
}
static int statement_tuples(py_source *s, const py_code *c, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return -1;
    for (; st; st = st->next)
    {
        if (!s->work) return -1;
        --s->work;
        int r = literal_tuples(s, c, st->a, 0);
        if (r > 0) r = literal_tuples(s, c, st->b, 0);
        if (r > 0) r = literal_tuples(s, c, st->c, 0);
        if (r > 0) r = statement_tuples(s, c, st->body, depth + 1);
        if (r > 0) r = statement_tuples(s, c, st->orelse, depth + 1);
        if (r > 0) r = statement_tuples(s, c, st->finalbody, depth + 1);
        for (const py_handler *h = st->handlers; r > 0 && h; h = h->next)
        {
            r = literal_tuples(s, c, h->type, 0);
            if (r > 0) r = statement_tuples(s, c, h->body, depth + 1);
        }
        if (r <= 0) return r;
    }
    return 1;
}
bool py_k82_constant_whiles(py_source *s, py_code *c)
{
    if (!s || !c || c->view.mode < PY(6) || c->view.mode > PY(9)) return true;
    /* The peephole pass is skipped for a code object whose line table
     * holds a 255 byte. It is the only folding of 3.6 compound tests and of
     * compiler-built tuples (defaults, call arguments) on every release. */
    bool unoptimized = false;
    int r = 1;
    for (size_t i = 0; !unoptimized && i < c->view.line_table_size; ++i)
    {
        if (!s->work) { r = -1; break; }
        --s->work;
        unoptimized = c->view.line_table[i] == 255;
    }
    if (r > 0) r = constant_whiles(s, c, c->first, !unoptimized && c->view.mode == PY(6), 0);
    if (!r)
    {
        py_reason(c->result, NULL, "legacy while test from bytecode would be constant-folded by the compiler");
        return false;
    }
    if (r > 0 && !unoptimized)
    {
        r = statement_tuples(s, c, c->first, 0);
        if (!r)
        {
            py_reason(c->result, NULL, "legacy tuple of literals from bytecode would be constant-folded by the compiler");
            return false;
        }
    }
    if (r < 0)
    {
        py_reason(c->result, NULL, "K82 folded-literal check exceeded its work/depth limit");
        return false;
    }
    return true;
}
bool py_k82_infinite_arm(py_source *s, const py_code *c, const py_code *arm)
{
    if (!s || !c || !arm || c->view.mode < PY(6) || c->view.mode > PY(9) || !arm->last) return false;
    /* py_legacy_infinite_end: a recovered constant-test loop (K40/K78
     * marker), no else suite, no break of its own, and its latch owned. */
    return py_legacy_infinite_end(s, c, arm->last) != PY_NO_INDEX;
}
