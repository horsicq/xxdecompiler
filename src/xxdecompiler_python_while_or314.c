/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Ordinary top-tested disjunctions and negative tests. The condition, natural
 * latch, alternate entries and both loop continuations are one proof. */
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_f1.h"
#include "xxdecompiler_python_k72.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define TEST_CAP 32u

static bool expression(const py_op *p)
{
    if (p->flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)) return false;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK): case OP(LOAD_DEREF):
    case OP(LOAD_GLOBAL): case OP(LOAD_NAME): case OP(LOAD_ATTR): case OP(PUSH_NULL): case OP(CALL): case OP(CALL_KW):
    case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(COMPARE_OP): case OP(IS_OP): case OP(CONTAINS_OP):
    case OP(TO_BOOL): case OP(UNARY_NOT): case OP(UNARY_NEGATIVE): case OP(UNARY_POSITIVE): case OP(UNARY_INVERT):
        return true;
    default: return false;
    }
}
static bool true_test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
static bool false_test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
static py_expr *predicate(py_source *s, const py_op *p, py_expr *value, bool taken)
{
    if (p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(POP_JUMP_IF_FALSE)) return value;
    py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
    if (!none || !e) return NULL;
    none->text = "None"; none->flags = 1;
    e->a = value; e->b = none; e->first_op = value->first_op;
    e->text = (p->id == OP(POP_JUMP_IF_NONE)) == taken ? "is" : "is not";
    return e;
}
int py314_while_or(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *value, py_loop *parent, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || depth >= 60 || !value || value->first_op == PY_NO_INDEX
        || pc >= end || end > c->norm.count || !true_test(ops + pc)
        || !(py_k72_loop_candidate(c) || py314_unprotected_input(s, c))) return 0;
    uint32_t first = value->first_op;
    if (first && ops[first - 1].id == OP(PUSH_NULL) && c->block_at[first - 1] == c->block_at[first]) --first;
    if (first > pc) return 0;
    for (uint32_t j = first; j < pc; j++) if (!expression(ops + j)) return 0;
    uint32_t body = pc + 1, exit = ops[pc].target;
    if (exit <= body || exit > end) return 0;
    bool negative = ops[pc].id == OP(POP_JUMP_IF_TRUE) && ops[exit - 1].id == OP(JUMP_BACKWARD)
        && ops[exit - 1].target == first;
    uint32_t *tests = (uint32_t *)xdc_arena_alloc(&s->arena, TEST_CAP * sizeof(uint32_t));
    uint32_t *starts = (uint32_t *)xdc_arena_alloc(&s->arena, TEST_CAP * sizeof(uint32_t));
    if (!tests || !starts) return -1;
    unsigned count = 1;
    tests[0] = pc; starts[0] = first;
    if (negative)
    {
        if (value->kind == PE_COMPARE && value->text && (!strcmp(value->text, "is") || !strcmp(value->text, "is not")
            || !strcmp(value->text, "in") || !strcmp(value->text, "not in"))) return 0;
        py_expr *test = py_new_expr(s, PE_UNARY);
        if (!test) return -1;
        test->a = value; test->text = "not "; test->first_op = first; value = test;
    }
    else
    {
        uint32_t entry = exit, at = pc + 1;
        value = predicate(s, ops + pc, value, true);
        if (!value) return -1;
        for (;;)
        {
            if (count == TEST_CAP || at >= entry) return 0;
            uint32_t next = at;
            while (next < entry && expression(ops + next))
            {
                if (!s->work) return -1;
                --s->work; ++next;
            }
            if (next == at || next >= entry || next >= end) return 0;
            starts[count] = at; tests[count++] = next;
            if (next + 1 == entry && false_test(ops + next) && ops[next].target > entry)
            {
                body = entry; exit = ops[next].target;
                break;
            }
            if (!true_test(ops + next) || ops[next].target != entry) return 0;
            at = next + 1;
        }
    }
    if (exit <= body || exit > end) return 0;
    uint32_t latch = exit - 1, header = c->block_at[first], tail = c->block_at[latch];
    if (c->exception_count && !py_k72_protected_loop(s, c, first, latch)) return 0;
    if (ops[latch].id != OP(JUMP_BACKWARD) || ops[latch].raw.id != OP(JUMP_BACKWARD)
        || (ops[latch].flags & (PY_JUMP | PY_COND)) != PY_JUMP || ops[latch].target != first
        || !c->dominators[(size_t)tail * c->block_count + header]
        || !c->loops[(size_t)header * c->block_count + tail]) return 0;
    uint32_t finish = exit;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP)) continue;
        if (p->target > first && p->target < body)
        {
            bool known = false;
            for (unsigned k = 0; k + 1 < count; k++) if (tests[k] == j && p->target == starts[k + 1]) known = true;
            if (!known) return 0;
        }
        if ((j < first || j >= exit) && p->target >= body && p->target < exit) return 0;
        if (j >= body && j < latch && p->target > exit)
        {
            if ((p->flags & (PY_JUMP | PY_COND)) != PY_JUMP || p->id != OP(JUMP_FORWARD)
                || p->target > end || (finish != exit && finish != p->target)) return 0;
            finish = p->target;
        }
    }
    py_expr **stack = py_items(s, PY_MAX_STACK);
    py_code *part = py_part_code(s, c), *otherwise = py_part_code(s, c);
    if (!stack || !part || !otherwise) return -1;
    for (unsigned k = 1; k < count; k++)
    {
        size_t top = 0;
        if (!py_recover_range(s, part, index, starts[k], tests[k], stack, &top, parent, depth + 1)
            || top != 1 || part->first) return -1;
        py_expr *term = predicate(s, ops + tests[k], stack[0], k + 1 != count), *joined = py_new_expr(s, PE_BOOL);
        if (!term || !joined) return -1;
        joined->a = value; joined->b = term; joined->text = "or"; joined->first_op = first; value = joined;
    }
    py_loop child = {first, finish, exit, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, parent};
    size_t top = 0;
    if (!py_recover_range(s, part, index, body, latch, stack, &top, &child, depth + 1) || top
        || !py_recover_range(s, otherwise, index, exit, finish, stack, &top, parent, depth + 1) || top) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_WHILE, value, NULL);
    if (!st) return -1;
    st->body = part->first; st->orelse = otherwise->first;
    for (unsigned k = 0; k < count; k++) c->owners[tests[k]] = st->identity;
    c->owners[latch] = st->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, first, st->identity};
    if (py_f1_while_continue(s, c, part, st, latch) < 0) return -1; /* F1 */
    *after = finish;
    return 1;
}
