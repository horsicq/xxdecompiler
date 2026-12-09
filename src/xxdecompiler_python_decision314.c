/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Compose the existing forward decision proof with the 3.14 top-tested
 * natural loop contract. State and private bodies are arena-owned. */
#include "xxdecompiler_python_values314.h"
#include "xxdecompiler_python_branches.h"
#include "xxdecompiler_python_skeleton.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_f1.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)
        || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
static bool expression(const py_op *p)
{
    if (p->flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR)) return false;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(LOAD_FAST): case OP(LOAD_GLOBAL):
    case OP(LOAD_NAME): case OP(LOAD_ATTR): case OP(PUSH_NULL): case OP(CALL): case OP(CALL_KW):
    case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(COMPARE_OP): case OP(IS_OP):
    case OP(CONTAINS_OP): case OP(TO_BOOL): case OP(UNARY_NOT): case OP(UNARY_NEGATIVE):
    case OP(UNARY_POSITIVE): case OP(UNARY_INVERT):
        return true;
    default: return false;
    }
}
int py314_decision_while(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *value, py_loop *parent, unsigned depth, uint32_t *after)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || depth >= 56 || !value
        || pc >= end || end > c->norm.count || !test(c->norm.ops + pc)) return 0;
    const py_op *ops = c->norm.ops;
    uint32_t first = py_skeleton_condition_first(c, value);
    if (first > pc || first >= c->norm.count) return 0;
    uint32_t at = pc + 1, exit = ops[pc].target, tests = 1;
    while (at < end && tests < 32)
    {
        uint32_t next = at;
        while (next < end && expression(ops + next))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == at || next >= end || !test(ops + next)) break;
        if (ops[next].target > exit) exit = ops[next].target;
        ++tests; at = next + 1;
    }
    if (tests < 3 || exit <= at || exit > end || !exit) return 0;
    uint32_t latch = exit - 1;
    if (ops[latch].id != OP(JUMP_BACKWARD) || ops[latch].raw.id != OP(JUMP_BACKWARD)
        || ops[latch].target != first || (ops[latch].flags & (PY_JUMP | PY_COND)) != PY_JUMP) return 0;
    /* Reject non-loop probes before rescanning the entire original input.
     * Every matching candidate still passes admission before graph access. */
    if (!py314_value_input(s, c)
        || !c->dominators[(size_t)c->block_at[latch] * c->block_count + c->block_at[first]]
        || !c->loops[(size_t)c->block_at[first] * c->block_count + c->block_at[latch]]) return 0;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP)) continue;
        if ((j < first || j >= exit) && p->target > first && p->target < exit) return 0;
    }
    /* A declined reducer leaves no ownership or diagnostic changes. Its
     * success is used only if both complete decision exits are this loop's. */
    size_t count = at - pc;
    uint32_t *owners = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*owners));
    py_edge_annotation *edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, count * sizeof(*edges));
    if (!owners || !edges) return -1;
    memcpy(owners, c->owners + pc, count * sizeof(*owners));
    memcpy(edges, c->edges + pc, count * sizeof(*edges));
    xxdecompiler_unit_code_result saved = *c->result;
    uint32_t body = pc + 1, target = ops[pc].target;
    bool active = c->release314->decision_loop;
    c->release314->decision_loop = true;
    int reduced = py_branches_condition(s, c, index, pc, exit, &body, &target, &value, parent, depth);
    c->release314->decision_loop = active;
    if (reduced <= 0 || target != exit || body <= pc || body > at || body >= latch)
    {
        memcpy(c->owners + pc, owners, count * sizeof(*owners));
        memcpy(c->edges + pc, edges, count * sizeof(*edges));
        *c->result = saved;
        return s->work && s->arena.status == XXDECOMPILER_OK ? 0 : -1;
    }
    uint32_t finish = exit;
    for (uint32_t j = body; j < latch; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP) || p->target <= exit) continue;
        if (p->id != OP(JUMP_FORWARD) || p->raw.id != OP(JUMP_FORWARD)
            || (p->flags & (PY_JUMP | PY_COND)) != PY_JUMP || p->target > end
            || (finish != exit && finish != p->target)) return -1;
        finish = p->target;
    }
    py_loop child = {first, finish, exit, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, parent};
    py_code *inside = py_part_code(s, c), *otherwise = py_part_code(s, c);
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!inside || !otherwise || !stack
        || !py_recover_range(s, inside, index, body, latch, stack, &top, &child, depth + 1) || top
        || !py_recover_range(s, otherwise, index, exit, finish, stack, &top, parent, depth + 1) || top) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_WHILE, value, NULL);
    if (!st) return -1;
    st->body = inside->first; st->orelse = otherwise->first;
    c->owners[latch] = st->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, first, st->identity};
    if (py_f1_while_continue(s, c, inside, st, latch) < 0) return -1; /* F1 */
    *after = finish;
    return 1;
}
