/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"

#include <string.h>

#define OP(n) XXBYTE_PYTHON_ID_##n
static bool expression_op(uint32_t id)
{
    switch (id)
    {
#define M(n) case OP(n):
    M(LOAD_CONST) M(LOAD_FAST) M(LOAD_FAST_CHECK) M(LOAD_DEREF) M(LOAD_GLOBAL) M(LOAD_NAME)
    M(LOAD_ATTR) M(PUSH_NULL) M(CALL) M(CALL_KW) M(CALL_FUNCTION_EX) M(PRECALL) M(KW_NAMES)
    M(LOAD_METHOD) M(CALL_FUNCTION) M(CALL_FUNCTION_KW) M(CALL_METHOD)
    M(BINARY_OP) M(BINARY_SUBSCR) M(BINARY_SLICE) M(BUILD_SLICE) M(UNARY_NEGATIVE) M(UNARY_NOT)
    M(UNARY_INVERT) M(COMPARE_OP) M(IS_OP) M(CONTAINS_OP) M(TO_BOOL)
    M(BUILD_TUPLE) M(BUILD_LIST) M(BUILD_SET) M(BUILD_MAP) M(BUILD_CONST_KEY_MAP)
    M(FORMAT_VALUE) M(FORMAT_SIMPLE) M(FORMAT_WITH_SPEC) M(BUILD_STRING) M(CONVERT_VALUE)
        return true;
#undef M
    default: return false;
    }
}

static py_expr *boolean(py_source *s, py_expr *left, py_expr *right, const char *text)
{
    py_expr *e = py_new_expr(s, PE_BOOL);
    if (e)
    {
        e->a = left; e->b = right; e->text = text;
        e->first_op = left->first_op;
    }
    return e;
}
static bool term(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_loop *loop, unsigned depth, py_expr **value)
{
    py_code part = *c;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
    if (!stack || !py_recover_range(s, &part, index, first, end, stack, &top, loop, depth + 1)
        || part.first || top != 1) return false;
    *value = stack[0];
    return true;
}
static bool loop_header(const py_code *c, uint32_t pc)
{
    if (pc >= c->norm.count) return false;
    size_t b = c->block_at[pc];
    return c->loops[b * c->block_count + b] != 0;
}
/* Lift only single-entry expression paths. Tests with a shared false edge
 * represent conjunction, including nested source ifs with identical bytecode.
 * Opposite tests around an explicit join represent (a and b) or c. */
int py_tail_condition(py_source *s, py_code *c, size_t index, uint32_t pc,
    uint32_t *body, uint32_t *target, uint32_t end, py_expr **value, py_loop *loop, unsigned depth)
{
    uint32_t at = pc + 1;
    const py_op *p = c->norm.ops;
    /* H12: the region tables exist only for a reducible graph (source.c);
     * without them no loop or dominator fact can be checked, so do not fold. */
    if (!c->block_at || !c->loops || !c->dominators || !c->block_count) return 0;
    for (unsigned terms = 0; terms < 64; terms++)
    {
        uint32_t test = at;
        while (test < *target && !(p[test].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            if (!expression_op(p[test].id)) return 0;
            --s->work; ++test;
        }
        if (test == *target || !(p[test].flags & PY_POP) || p[test].target != *target) break;
        /* Leave the final assertion test to its dedicated protocol. Folding
         * it into a statement condition would orphan LOAD_ASSERTION_ERROR. */
        if (test + 1 < end && p[test + 1].id == OP(LOAD_ASSERTION_ERROR)) return 0;
        /* An enclosing if and an inner while can share their false target.
         * The loop must keep its own reevaluated test and body entry. */
        if (loop_header(c, at) || loop_header(c, test + 1)) return 0;
        /* The first test must dominate every lifted term. */
        if (!c->dominators[(size_t)c->block_at[test] * c->block_count + c->block_at[pc]]) return -1;
        py_expr *right;
        if (!term(s, c, index, at, test, loop, depth, &right)) return -1;
        right = py_branch_condition(s, p + test, right);
        if (!right) return -1;
        *value = boolean(s, *value, right, "and");
        if (!*value) return -1;
        c->owners[test] = (*value)->identity;
        at = test + 1; *body = at;
    }
    uint32_t join = *target;
    if (join <= at || join >= end || p[join - 1].id != OP(POP_JUMP_IF_TRUE)
        || p[join - 1].target <= join || p[join - 1].target >= end) return 0;
    uint32_t body_first = p[join - 1].target, last = body_first - 1;
    if (loop_header(c, body_first) || loop_header(c, at)) return 0;
    if (p[last].id != OP(POP_JUMP_IF_FALSE) || p[last].target <= body_first || p[last].target > end) return 0;
    /* No hidden statement, alternate entry, loop or branch is folded. */
    for (uint32_t i = at; i < last; i++)
    {
        if (!s->work) return -1;
        --s->work;
        if (i != join - 1 && p[i].flags & (PY_JUMP | PY_STOP)) return 0;
        if (i != join - 1 && !expression_op(p[i].id)) return 0;
        if (!c->dominators[(size_t)c->block_at[i] * c->block_count + c->block_at[pc]]) return -1;
    }
    py_expr *middle, *right;
    if (!term(s, c, index, at, join - 1, loop, depth, &middle)
        || !term(s, c, index, join, last, loop, depth, &right)) return -1;
    py_expr *left = boolean(s, *value, middle, "and");
    if (!left || !(*value = boolean(s, left, right, "or"))) return -1;
    c->owners[join - 1] = c->owners[last] = (*value)->identity;
    *body = body_first; *target = p[last].target;
    return 1;
}
int py_tail_return(py_source *s, py_code *c, size_t index, uint32_t pc,
    uint32_t target, uint32_t end, py_expr *test, unsigned depth)
{
    const py_op *p = c->norm.ops;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name) return -1;
    /* A lambda has no statement suite: only its expression can carry the
     * two terminal arm returns. Ordinary functions keep their recovered
     * if/return spelling so the 3.14 borrow proof can choose when needed. */
    if (strcmp(name, "<lambda>")) return 0;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || c->view.mode == XXBYTE_PYTHON_MODE(3, 11)
        || target <= pc + 2 || target + 1 >= end
        || pc >= c->norm.count || end > c->norm.count
        || (p[target - 1].raw.id != OP(RETURN_VALUE) && p[target - 1].raw.id != OP(RAISE_VARARGS))
        || p[target - 1].raw.id != p[end - 1].raw.id || p[target - 1].raw_arg != p[end - 1].raw_arg
        || (p[target - 1].raw.id == OP(RAISE_VARARGS) && p[target - 1].raw_arg != 1)) return 0;
    /* Two terminal expression arms of a conditional return: source `a if t
     * else b` compiles to the test, the true arm and a return, the false arm
     * and the same return. No joined continuation or nested statement path is
     * contracted here. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *q = p + j;
        if (j == pc)
        {
            if (q->target != target) return 0;
            continue;
        }
        if (j > pc && j < end)
        {
            if (j == target - 1 || j == end - 1) continue;
            if (q->flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)) return 0;
            if (!expression_op(q->id) && q->id != OP(LOAD_SMALL_INT) && q->id != OP(LOAD_FAST_BORROW)
                && q->id != OP(LOAD_COMMON_CONSTANT)) return 0;
            continue;
        }
        if ((q->flags & (PY_JUMP | PY_SETUP)) && q->target > pc && q->target < end) return 0;
    }
    py_expr *yes, *no;
    if (!term(s, c, index, pc + 1, target - 1, NULL, depth, &yes)
        || !term(s, c, index, target, end - 1, NULL, depth, &no)) return -1;
    if (p[pc].id == OP(POP_JUMP_IF_NONE) || p[pc].id == OP(POP_JUMP_IF_NOT_NONE))
    {
        py_expr *value = py_new_expr(s, PE_NAME), *comparison = py_new_expr(s, PE_COMPARE);
        if (!value || !comparison) return -1;
        value->text = "None"; value->flags = 1;
        comparison->a = test; comparison->b = value;
        comparison->text = p[pc].id == OP(POP_JUMP_IF_NONE) ? "is not" : "is";
        test = comparison;
    }
    if (p[pc].id == OP(POP_JUMP_IF_TRUE))
    {
        /* The taken target is the source else arm; negate the test so the
         * conditional expression keeps the compiler's jump polarity. */
        py_expr *inverse = py_new_expr(s, PE_UNARY);
        if (!inverse) return -1;
        inverse->a = test;
        inverse->text = "not ";
        inverse->first_op = test->first_op;
        test = inverse;
    }
    py_expr *e = py_new_expr(s, PE_CONDITIONAL);
    if (!e) return -1;
    e->a = test; e->b = yes; e->c = no;
    c->owners[target - 1] = c->owners[end - 1] = e->identity;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && c->release314
        && c->release314->conditional_return_count < 64)
        c->release314->conditional_returns[c->release314->conditional_return_count++] = end - 1;
    c->seen_return = true; c->return_value = e;
    return 1;
}
bool py_tail_fallthrough(py_source *s, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_RETURN || st->kind == PS_RAISE || st->kind == PS_BREAK || st->kind == PS_CONTINUE
            || st->kind == PS_TRY || st->kind == PS_FOR || st->kind == PS_WHILE || st->kind == PS_MATCH
            || st->kind == PS_WITH || st->kind == PS_FINALLY) return false;
        if (st->kind == PS_IF && (!py_tail_fallthrough(s, st->body, depth + 1)
                || !py_tail_fallthrough(s, st->orelse, depth + 1))) return false;
    }
    return true;
}
