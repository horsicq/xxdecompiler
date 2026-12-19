/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k53.h"
#include "xxdecompiler_python_compose.h"
#include <string.h>
#include "xxdecompiler_python_k98.h" /* K98 */
#define OP(n) XXBYTE_PYTHON_ID_##n

bool py_k53_body_join(const py_code *c, uint32_t j, uint32_t body, uint32_t tail)
{
    if (!c || body >= tail || tail > c->norm.count || j < body || j >= tail) return false;
    const py_op *p = c->norm.ops + j;
    return (p->flags & PY_JUMP) && p->target == tail && j < p->target;
}

/* Every path of the suite ends in continue or break (an if needs an else
 * that does the same). */
static bool loop_exit_suite(py_source *s, const py_stmt *st, unsigned depth)
{
    if (!st || depth >= 64) return false;
    for (; st->next; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
    }
    if (st->kind == PS_CONTINUE || st->kind == PS_BREAK) return true;
    return st->kind == PS_IF && st->orelse && loop_exit_suite(s, st->body, depth + 1)
        && loop_exit_suite(s, st->orelse, depth + 1);
}

bool py_k53_loop_exit_entry(py_source *s, const py_code *c, const py_stmt *prior,
    uint32_t first, uint32_t pc, uint32_t join)
{
    if (!s || !c || !prior || c->exception_count || c->cleanups || c->norm.generator
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || prior->kind != PS_IF || prior->orelse || !loop_exit_suite(s, prior->body, 0)
        || first > pc || pc >= join || join >= c->norm.count) return false;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if ((p->flags & PY_JUMP) && (j < first || j >= join) && p->target > first && p->target <= join) return false;
    }
    return true;
}

bool py_k53_with_none_mode(const py_code *c)
{
    return c && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14);
}

/* ---- try/except/else spelling for table order (3.11-3.14) ---- */
#define K53_TRY_CAP 32
#define K53_ATTEMPT_CAP 64

/* Every path of the suite leaves it: return, raise, continue or break, or an
 * if whose body and else both leave. */
static bool leaves(py_source *s, const py_stmt *st, unsigned depth)
{
    if (!st || depth >= 64) return false;
    for (; st->next; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
    }
    if (st->kind == PS_RETURN || st->kind == PS_RAISE || st->kind == PS_CONTINUE || st->kind == PS_BREAK) return true;
    return st->kind == PS_IF && st->orelse && leaves(s, st->body, depth + 1) && leaves(s, st->orelse, depth + 1);
}

static bool none_return(py_source *s, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    return st && st->kind == PS_RETURN && st->a && st->a->kind == PE_CONST
        && xxbyte_python_object_info(s->file, st->a->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}

static bool k53_none_exit(py_source *s, const py_code *c, uint32_t at)
{
    if (at + 1 >= c->norm.count || c->norm.ops[at].id != OP(LOAD_CONST)
        || c->norm.ops[at + 1].id != OP(RETURN_VALUE)) return false;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[at].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
/* No exception-table producer: an await/yield (3.12+ SEND cleanup), an
 * inline comprehension (3.12+) or a nested protected statement would be laid
 * out among the handlers differently in the two spellings. */
static bool plain_expr(py_source *s, const py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth >= 64 || !s->work) return false;
    --s->work;
    if (e->kind == PE_COMPREHENSION || e->kind == PE_AWAIT || e->kind == PE_YIELD || e->kind == PE_YIELD_FROM
        || e->kind == PE_GEN_INPUT || e->kind == PE_GEN_FOR || e->kind == PE_GEN_IF) return false;
    if (!plain_expr(s, e->a, depth + 1) || !plain_expr(s, e->b, depth + 1) || !plain_expr(s, e->c, depth + 1)) return false;
    if (e->items)
        for (size_t i = 0; i < e->count; i++)
            if (!plain_expr(s, e->items[i], depth + 1)) return false;
    for (const py_comp_clause *k = e->clauses; k; k = k->next)
        if (!plain_expr(s, k->target, depth + 1) || !plain_expr(s, k->value, depth + 1)) return false;
    return true;
}

static bool plain_suite(py_source *s, const py_stmt *st, unsigned depth)
{
    if (depth >= 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        switch (st->kind)
        {
        case PS_EXPR: case PS_ASSIGN: case PS_DELETE: case PS_RAISE: case PS_ASSERT: case PS_IMPORT:
        case PS_PASS: case PS_IF: case PS_WHILE: case PS_BREAK: case PS_CONTINUE:
            break;
        case PS_RETURN:
            if (none_return(s, st)) return false; /* line-dependent implicit exit copies */
            break;
        case PS_FOR:
            if (st->flags & 1) return false; /* async for */
            break;
        default:
            return false;
        }
        if (!plain_expr(s, st->a, depth + 1) || !plain_expr(s, st->b, depth + 1) || !plain_expr(s, st->c, depth + 1)
            || !plain_suite(s, st->body, depth + 1) || !plain_suite(s, st->orelse, depth + 1)) return false;
    }
    return true;
}

static bool collect(py_source *s, py_stmt *st, unsigned depth, py_stmt **found, unsigned *count)
{
    if (depth >= 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_TRY && !(st->flags & 2) && !st->orelse && !st->finalbody && st->handlers && st->next)
        {
            bool all = true;
            for (py_handler *h = st->handlers; h && all; h = h->next) all = leaves(s, h->body, 0);
            if (all && *count < K53_TRY_CAP) found[(*count)++] = st;
        }
        if (!collect(s, st->body, depth + 1, found, count) || !collect(s, st->orelse, depth + 1, found, count)
            || !collect(s, st->finalbody, depth + 1, found, count)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!collect(s, h->body, depth + 1, found, count)) return false;
    }
    return true;
}

bool py_k53_try_else(py_source *s, py_code *c)
{
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !(c->view.metadata.flags & 1u) || c->class_body
        || c->result->reason[0] || !s->work || s->arena.status != XXDECOMPILER_OK) return false;
    size_t available = s->work, cap = available / 4 < 262144u ? available / 4 : 262144u;
    if (!cap) return false;
    s->work = cap;
    py_stmt *found[K53_TRY_CAP];
    unsigned count = 0, attempts = 0;
    bool ok = false;
    if (collect(s, c->first, 0, found, &count))
        for (unsigned i = 0; i < count && !ok && s->work; i++)
        {
            py_stmt *st = found[i], *rest = st->next;
            unsigned n = 0;
            for (py_stmt *x = rest; x; x = x->next) ++n;
            for (unsigned k = n; k && !ok && attempts < K53_ATTEMPT_CAP && s->work; k--)
            {
                py_stmt *last = rest;
                for (unsigned j = 1; j < k; j++) last = last->next;
                /* Only statements without their own protected layout move. */
                bool movable = true;
                for (py_stmt *x = rest; movable && x != last->next; x = x->next)
                {
                    py_stmt *saved = x->next;
                    x->next = NULL;
                    movable = plain_suite(s, x, 0);
                    x->next = saved;
                }
                if (!movable) continue;
                ++attempts;
                py_stmt *after = last->next;
                st->orelse = rest; st->next = after; last->next = NULL;
                ok = py_scope_order(s, c) && !c->result->reason[0];
                if (!ok)
                {
                    last->next = after; st->next = rest; st->orelse = NULL;
                    if (c->result->reason[0] || s->arena.status != XXDECOMPILER_OK) break;
                }
            }
            if (c->result->reason[0] || s->arena.status != XXDECOMPILER_OK) break;
        }
    s->work = available - (cap - s->work);
    return ok;
}

bool py_k53_handler_none_mode(const py_code *c)
{
    return c && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14)
        && (c->view.metadata.flags & 1u) && !c->class_body;
}

bool py_k53_folded_return(const py_code *c, const py_stmt *st)
{
    if (!c || !st || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || st->kind != PS_RETURN) return false;
    if (!st->a) return true;
    if (st->a->kind == PE_NAME) return (st->a->flags & 1) != 0;
    return st->a->kind == PE_CONST && !(st->a->flags & 0x800);
}

bool py_k53_last_not(const py_code *c, uint32_t test, uint32_t target, uint32_t end)
{
    bool shape = c && !c->exception_count && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14) /* K98: 3.14 */
        && test < c->norm.count && end <= c->norm.count && c->norm.ops[test].id == OP(POP_JUMP_IF_TRUE)
        && target > test + 1 && target <= end;
    if (shape && py_k98_last_not_assert(c, test, target)) return false; /* K98 */
    if (shape && test && c->norm.ops[test - 1].id == OP(UNARY_NOT))
    {
        py_reason(c->result, c->norm.ops + test - 1, "negated last decision term contains an explicit UNARY_NOT that source compilation removes");
        return false;
    }
    return shape;
}

/* ---- positive chained comparison with a terminal true suite ---- */
#define K53_CHAIN_CAP 64
#define K53_COPY_CAP 8

int py_k53_chain_terminal(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (c->exception_count || c->norm.generator || c->cleanups
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14) /* K98: 3.14 */
        || depth >= 64 || *top != 2 || pc >= end || end > c->norm.count
        || ops[pc].id != OP(POP_JUMP_IF_FALSE) || !stack[1] || stack[1]->kind != PE_COMPARE
        || stack[0] != stack[1]->b) return 0;
    uint32_t cleanup = ops[pc].target;
    if (cleanup <= pc + 2 || cleanup + 1 >= end || ops[cleanup].id != OP(POP_TOP)) return 0;
    /* Every operand comparison but the last jumps to the cleanup pop; the last
     * one, with an empty stack, leaves to the continuation. */
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), **values = py_items(s, PY_MAX_STACK);
    uint32_t *tests = (uint32_t *)xdc_arena_alloc(&s->arena, K53_CHAIN_CAP * sizeof(uint32_t));
    if (!chain || !values || !tests || !(chain->items = py_items(s, K53_CHAIN_CAP))) return -1;
    chain->items[chain->count++] = stack[1]; chain->first_op = stack[1]->first_op;
    values[0] = stack[0];
    size_t vt = 1;
    uint32_t at = pc + 1, final = PY_NO_INDEX;
    unsigned count = 0;
    while (at < cleanup && chain->count < K53_CHAIN_CAP)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == cleanup || ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
        py_expr *middle = values[0];
        py_code *term = py_part_code(s, c);
        if (!term) return -1;
        if (!py_recover_range(s, term, index, at, next, values, &vt, loop, depth + 1) || term->first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        tests[count++] = next;
        if (!vt) { final = next; break; }
        if (vt != 1 || values[0] != comparison->b || ops[next].target != cleanup) return 0;
        at = next + 1;
    }
    if (final == PY_NO_INDEX || final + 1 >= cleanup) return 0;
    uint32_t body = final + 1, failure = ops[final].target;
    /* 3.13 keeps the decision's line marker as a NOP before the suite. */
    bool marker = c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && ops[body].id == OP(NOP) /* K98: and 3.14 */ && body + 1 < cleanup;
    /* Without it the suite shares the decision's line, which the printer
     * cannot spell. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && !marker) return 0; /* K98: and 3.14 */
    if (marker) ++body;
    /* The true suite follows the last test and ends in a frame exit. Its
     * edges stay inside it and it has no loop. */
    bool at_or_beyond = failure >= end && failure + 2 <= c->norm.count
        && k53_none_exit(s, c, cleanup + 1) && k53_none_exit(s, c, failure)
        && (failure == end || (failure == end + 2 && k53_none_exit(s, c, end)));
    uint32_t limit = at_or_beyond ? c->norm.count : end;
    if (!(ops[cleanup - 1].flags & PY_STOP) || failure <= cleanup || failure >= limit) return 0;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) /* K98: 3.14 has no RETURN_CONST */
        && cleanup >= 2 && ops[cleanup - 1].id == OP(RETURN_VALUE)
        && ops[cleanup - 2].id == OP(LOAD_CONST) && ops[cleanup - 1].raw.id != OP(RETURN_CONST))
    {
        py_reason(c->result, ops + cleanup - 2, "terminal comparison suite has a late-folded raw constant return instead of RETURN_CONST");
        return -1;
    }
    /* A module or class body cannot spell the return of a copied exit. */
    if (!(c->view.metadata.flags & 1u) && ops[cleanup - 1].id != OP(RAISE_VARARGS)) return 0;
    for (uint32_t j = body; j < cleanup; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].id == OP(FOR_ITER) || ((ops[j].flags & PY_JUMP) && (ops[j].target <= j || ops[j].target >= cleanup)))
            return 0;
    }
    /* If S ends like a frame exit of the continuation, S may end in the
     * compiler's copy of a shared exit, which is the if/else layout with a
     * join ("if C: X else: Y" then "return r"). That spelling is not this
     * proof's; leave it to the others. */
    if (cleanup - body < 2 || !(ops[cleanup - 1].flags & PY_STOP)) return 0;
    for (uint32_t q = cleanup + 2; q < end; ++q)
    {
        if (!s->work) return -1;
        --s->work;
        if ((ops[q].flags & PY_STOP) && ops[q - 1].id == ops[cleanup - 2].id && ops[q - 1].arg == ops[cleanup - 2].arg
            && ops[q - 1].flags == ops[cleanup - 2].flags && ops[q - 1].raw_opcode == ops[cleanup - 2].raw_opcode
            && ops[q].id == ops[cleanup - 1].id && ops[q].arg == ops[cleanup - 1].arg
            && ops[q].raw_opcode == ops[cleanup - 1].raw_opcode) return 0;
    }
    /* The last test leaves to the continuation after the cleanup pop, or to
     * an identical copy of its small frame-leaving start that nothing else
     * enters and nothing falls into. */
    uint32_t length = 0, origin = cleanup + 1;
    if (failure == origin && py_k98_copied_exit(s, c, origin)) return 0; /* K98: 3.14 copies a small exit into the jump */
    if (failure != origin)
    {
        while (failure + length < limit && length < K53_COPY_CAP && !(ops[failure + length].flags & PY_STOP)) ++length;
        if (failure + length >= limit || length >= K53_COPY_CAP) return 0;
        ++length;
        if (origin + length > failure || !(ops[failure - 1].flags & PY_STOP)) return 0;
        for (uint32_t j = 0; j < length; ++j)
        {
            const py_op *a = ops + origin + j, *b = ops + failure + j;
            if ((a->flags & PY_JUMP) || a->id != b->id || a->arg != b->arg || a->flags != b->flags
                || a->raw_opcode != b->raw_opcode || a->raw_arg != b->raw_arg) return 0;
        }
    }
    /* Single entry: only the tests enter the decision, the cleanup and the
     * copy; nothing enters the true suite from outside. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        uint32_t t = ops[j].target;
        bool test = j == pc || j == final;
        for (unsigned k = 0; k < count; ++k) test |= j == tests[k];
        if (t > pc && t <= cleanup && !(test && t == cleanup) && !(j >= body && j < cleanup && t >= body && t < cleanup)) return 0;
        if (length && t >= failure && t < failure + length && !(j == final && t == failure)
            && !(at_or_beyond && j < pc && t == failure)) return 0;
    }
    py_code *inner = py_part_code(s, c);
    if (!inner) return -1;
    vt = 0;
    if (!py_recover_range(s, inner, index, body, cleanup, values, &vt, loop, depth + 1) || vt || !inner->first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, chain, NULL);
    if (!st) return -1;
    st->body = inner->first;
    c->owners[pc] = c->owners[cleanup] = st->identity;
    if (marker) c->owners[final + 1] = st->identity;
    for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = st->identity;
    for (uint32_t j = 0; j < length; ++j) c->owners[failure + j] = st->identity;
    *top = 0;
    *after = origin;
    return 1;
}

bool py_k53_handler_unwinds(py_source *s, const py_code *c, const py_stmt *st, unsigned depth, unsigned loop)
{
    if (!py_k53_handler_none_mode(c) || !st) return false;
    if (st->kind == PS_BREAK || st->kind == PS_CONTINUE) return loop != 0;
    if (st->kind != PS_RETURN || !depth) return false;
    /* CPython copies the implicit "return None" exit per predecessor; a None
     * return inside a handler is not proven to be a source statement. */
    if ((!st->a || none_return(s, st)
            || (st->a->kind == PE_NAME && st->a->text && !strcmp(st->a->text, "None")))) return false;
    return true;
}

/* A try else suite or handler body that ends in "return None" (3.10-3.13). */
static bool cloned_none(py_source *s, const py_stmt *st, unsigned depth)
{
    if (depth >= 64) return true;
    for (; st; st = st->next)
    {
        if (!s->work) return true;
        --s->work;
        if (st->kind == PS_TRY)
        {
            const py_stmt *last = st->orelse;
            while (last && last->next) last = last->next;
            if (last && none_return(s, last)) return true;
            for (const py_handler *h = st->handlers; h; h = h->next)
            {
                last = h->body;
                while (last && last->next) last = last->next;
                if (last && none_return(s, last)) return true;
                if (cloned_none(s, h->body, depth + 1)) return true;
            }
        }
        if (cloned_none(s, st->body, depth + 1) || cloned_none(s, st->orelse, depth + 1)
            || cloned_none(s, st->finalbody, depth + 1)) return true;
    }
    return false;
}

bool py_k53_handler_model(py_source *s, const py_code *c)
{
    bool scope = py_k53_handler_none_mode(c);
    if (!scope && s && s->root < s->count && c == s->codes + s->root && !c->class_body
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13))
        scope = true;
    return scope && !cloned_none(s, c->first, 0);
}

bool py_k53_tail_op(py_source *s, const py_code *c, const py_op *p, uint32_t length)
{
    if (!s || !c || !p || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return false;
    if (length == 1 && p->id == OP(LOAD_CONST) && p[1].id == OP(RETURN_VALUE))
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        bool none = xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) == XXBYTE_STATUS_OK
            && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
        if (none && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && p->raw.id != OP(RETURN_CONST))
        {
            py_reason(c->result, p, "copied expression tail has a raw None return instead of RETURN_CONST");
            return false;
        }
        return none;
    }
    return length == 2 && p->id == OP(POP_TOP) && p[1].id == OP(LOAD_CONST) && p[2].id == OP(RETURN_VALUE);
}
