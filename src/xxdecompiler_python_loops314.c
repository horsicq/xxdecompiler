/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A 3.14 ordinary while has one top decision and an interruptible backedge,
 * rather than the cloned bottom decision used by earlier releases. */
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_f1.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_k72.h"
#include "xxdecompiler_python_k91.h"
#include "xxdecompiler_python_k94.h"
#include "xxdecompiler_python_k101.h" /* K101 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define TEST_CAP 32u

/* Ordinary 3.14 source conditions have an explicit Boolean producer. A None
 * branch instead keeps the unconverted value. Compiler-only guards belong to
 * their own protocols and are not ordinary loop/conditional expressions. */
bool py314_test_input(const py_code *c, uint32_t pc)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return true;
    if (pc >= c->norm.count || !py_proof_test(c, pc)) return false;
    const py_op *p = c->norm.ops + pc;
    if (p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) return true;
    if (!pc) return false;
    const py_op *value = p - 1;
    return value->id == OP(TO_BOOL) || value->id == OP(IS_OP) || value->id == OP(CONTAINS_OP)
        || value->id == OP(MATCH_MAPPING) || value->id == OP(MATCH_SEQUENCE)
        || (value->id == OP(COMPARE_OP) && (value->flags & PY_BOOL));
}
static bool expression(const py_op *p)
{
    if (p->flags & (PY_JUMP | PY_STOP)) return false;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK):
    case OP(LOAD_DEREF): case OP(LOAD_GLOBAL): case OP(LOAD_NAME): case OP(LOAD_ATTR):
    case OP(PUSH_NULL): case OP(CALL): case OP(CALL_KW): case OP(BINARY_OP): case OP(BINARY_SUBSCR):
    case OP(BINARY_SLICE): case OP(BUILD_SLICE): /* K95: slices in a cloned decision */
    case OP(COMPARE_OP): case OP(IS_OP): case OP(CONTAINS_OP): case OP(TO_BOOL):
    case OP(UNARY_NOT): case OP(UNARY_NEGATIVE): case OP(UNARY_POSITIVE): case OP(UNARY_INVERT):
        return true;
    default: return false;
    }
}
static bool false_test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE)
        || p->id == OP(POP_JUMP_IF_TRUE); /* K101: a negated test exits on true */
}
static py_expr *predicate(py_source *s, const py_op *p, py_expr *value)
{
    if (p->id == OP(POP_JUMP_IF_FALSE)) return value;
    if (p->id == OP(POP_JUMP_IF_TRUE)) return py_k101_not(s, value); /* K101 */
    py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
    if (!none || !e) return NULL;
    none->text = "None"; none->flags = 1;
    e->a = value; e->b = none; e->first_op = value->first_op;
    e->text = p->id == OP(POP_JUMP_IF_NONE) ? "is not" : "is";
    return e;
}
int py314_plain_while(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *parent, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)
        || (c->norm.generator && !py_k91_generator_wrapper(c)) || depth >= 64 || !test || test->first_op == PY_NO_INDEX
        || pc >= end || end > c->norm.count || !false_test(ops + pc)
        || !c->block_at || !c->loops || !c->dominators || !c->block_count) return 0;
    uint32_t first = test->first_op, exit = ops[pc].target;
    if (first && ops[first - 1].id == OP(PUSH_NULL) && c->block_at[first - 1] == c->block_at[first]) --first;
    if (first > pc || exit <= pc + 1 || exit > end || !py_input_proof(s, c)) return 0;
    uint32_t latch = exit - 1, copies = 0;
    /* At the end of a function CPython may give each false edge its
     * own implicit return, in reverse test order. Only merge identical
     * None returns and require one matching test for every copy. */
    if (!c->exception_count && latch > pc + 2 && ops[latch].id == OP(RETURN_VALUE)
        && end - exit == 2 && end == c->norm.count && ops[exit].id == OP(LOAD_CONST) && ops[exit + 1].id == OP(RETURN_VALUE))
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[exit].arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return 0;
        while (copies + 1 < TEST_CAP && latch > pc + 2 && ops[latch].id == OP(RETURN_VALUE)
            && ops[latch - 1].id == OP(LOAD_CONST) && ops[latch - 1].arg == ops[exit].arg)
        {
            latch -= 2;
            ++copies;
        }
    }
    if (ops[latch].id != OP(JUMP_BACKWARD) || ops[latch].raw.id != OP(JUMP_BACKWARD)
        || (ops[latch].flags & (PY_JUMP | PY_COND)) != PY_JUMP || ops[latch].target != first) return 0;
    if ((c->exception_count || c->view.exception_table_size) && !py_k91_generator_loop(c, first, latch) /* K91 */
        && !py_k72_protected_loop(s, c, first, latch) && !py_k94_loop_tries(s, c, first, pc + 1, latch, exit)) return 0; /* K94 */
    uint32_t header = c->block_at[first], tail = c->block_at[latch];
    if (!c->dominators[(size_t)tail * c->block_count + header]
        || !c->loops[(size_t)header * c->block_count + tail]) return 0;
    if (!py314_test_input(c, pc))
    {
        py_reason(c->result, ops + pc, "3.14 top-tested loop condition lacks a proven Boolean producer");
        return -1;
    }
    uint32_t tests[TEST_CAP], starts[TEST_CAP], count = 1, body = pc + 1;
    tests[0] = pc; starts[0] = first;
    test = predicate(s, ops + pc, test);
    if (!test) return -1;
    /* A chain of false exits is a conjunction. Other decisions stay with the
     * existing branch proofs. Scan before recovering any further operands. */
    while (count < TEST_CAP && body < latch)
    {
        uint32_t next = body;
        while (next < latch && expression(ops + next))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == body || next == latch || !false_test(ops + next)
            || (copies && count > copies) || ops[next].target != exit - (copies ? 2 * count : 0)) break;
        starts[count] = body; tests[count++] = next; body = next + 1;
    }
    if (copies && count != copies + 1) return 0;
    for (uint32_t j = first; j < body; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & (PY_JUMP | PY_STOP))) continue;
        bool known = false;
        for (uint32_t k = 0; k < count; k++) if (tests[k] == j && py314_test_input(c, j)) known = true;
        if (!known) return 0;
    }
    /* Only the first condition operation can be re-entered. No outside edge
     * may enter the body, and a break has one common continuation. */
    uint32_t finish = exit;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP)) continue;
        if (j >= first && j < exit && !py314_test_input(c, j)) return 0;
        if (copies && p->target > latch)
        {
            if (p->target > exit || (exit - p->target) % 2 || tests[(exit - p->target) / 2] != j) return 0;
        }
        if (p->target > first && p->target < body)
        {
            bool known = false;
            for (uint32_t k = 0; k + 1 < count; k++) if (j == tests[k] && p->target == starts[k + 1]) known = true;
            if (!known) return 0;
        }
        if ((j < first || j >= exit) && p->target >= body && p->target < exit
            && !py_k94_loop_entry(c, body, latch, j, p->target)) return 0; /* K94 */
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
    for (uint32_t k = 1; k < count; k++)
    {
        size_t top = 0;
        if (!py_recover_range(s, part, index, starts[k], tests[k], stack, &top, parent, depth + 1)
            || top != 1 || part->first) return -1;
        py_expr *joined = py_new_expr(s, PE_BOOL);
        if (!joined) return -1;
        joined->a = test; joined->b = predicate(s, ops + tests[k], stack[0]);
        if (!joined->b) return -1;
        joined->text = "and"; joined->first_op = first;
        test = joined;
    }
    py_loop child = {first, finish, exit, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, parent};
    size_t top = 0;
    if (!py_recover_range(s, part, index, body, latch, stack, &top, &child, depth + 1) || top
        || !py_recover_range(s, otherwise, index, exit, finish, stack, &top, parent, depth + 1) || top) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_WHILE, test, NULL);
    if (!st) return -1;
    st->body = part->first; st->orelse = otherwise->first;
    for (uint32_t k = 0; k < count; k++) c->owners[tests[k]] = st->identity;
    for (uint32_t j = latch + 1; j < exit; ++j)
    {
        c->owners[j] = st->identity;
        c->edges[j] = (py_edge_annotation){PY_EDGE_CLONED_EXIT, exit + (j - latch - 1) % 2, st->identity};
    }
    c->owners[latch] = st->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, first, st->identity};
    if (py_f1_while_continue(s, c, part, st, latch) < 0) return -1; /* F1 */
    if (copies)
    {
        c->owners[exit] = c->owners[exit + 1] = st->identity;
        finish = end;
    }
    *after = finish;
    return 1;
}


/* A terminal positive for suite can have a short-circuit OR decision before
 * its only latch. Preserve identity/membership operands instead of negating
 * the first test or inventing an extra loop edge. */
int py314_for_positive(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->exception_count || c->norm.generator
        || !loop || loop->form != 1 || loop->header >= c->norm.count || depth >= 64 || pc >= end || end > c->norm.count
        || ops[pc].id != OP(POP_JUMP_IF_TRUE) || !test || !py_input_proof(s, c)) return 0;
    uint32_t body = ops[pc].target;
    if (body <= pc + 1 || body >= end || !c->loops || !c->block_at
        || (ops[end - 1].id != OP(RETURN_VALUE) && ops[end - 1].id != OP(RAISE_VARARGS))) return 0;
    uint32_t tests[TEST_CAP], starts[TEST_CAP], count = 1, at = pc + 1;
    tests[0] = pc; starts[0] = test->first_op;
    while (at + 1 < body && count < TEST_CAP)
    {
        uint32_t next = at;
        while (next < body && expression(ops + next))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == at || next >= body || ops[next].id != OP(POP_JUMP_IF_TRUE)
            || ops[next].target != body || !py314_test_input(c, next)) return 0;
        starts[count] = at; tests[count++] = next; at = next + 1;
    }
    if (count < 2 || at + 1 != body || ops[at].id != OP(JUMP_BACKWARD)
        || ops[at].raw.id != OP(JUMP_BACKWARD) || ops[at].target != loop->header
        || (ops[at].flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || !c->loops[(size_t)c->block_at[loop->header] * c->block_count + c->block_at[at]]) return 0;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (j >= pc && j < end && !py314_test_input(c, j)) return 0;
        if (!(ops[j].flags & PY_JUMP) || ops[j].target <= pc || ops[j].target >= end) continue;
        bool known = j >= body && j < end;
        for (uint32_t k = 0; k < count; k++) if (j == tests[k] && ops[j].target == body) known = true;
        if (!known) return 0;
    }
    py_expr **stack = py_items(s, PY_MAX_STACK);
    py_code *part = py_part_code(s, c);
    if (!stack || !part) return -1;
    for (uint32_t k = 1; k < count; k++)
    {
        size_t top = 0;
        if (!py_recover_range(s, part, index, starts[k], tests[k], stack, &top, loop, depth + 1)
            || top != 1 || part->first) return -1;
        py_expr *joined = py_new_expr(s, PE_BOOL);
        if (!joined) return -1;
        joined->a = test; joined->b = stack[0]; joined->text = "or"; joined->first_op = test->first_op;
        test = joined;
    }
    size_t top = 0;
    if (!py_recover_range(s, part, index, body, end, stack, &top, loop, depth + 1)
        || top || !part->first || !part->seen_return) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, test, NULL);
    if (!st) return -1;
    st->body = part->first;
    for (uint32_t k = 0; k < count; k++) c->owners[tests[k]] = st->identity;
    c->owners[at] = st->identity;
    c->edges[at] = (py_edge_annotation){PY_EDGE_CONTINUE, loop->header, st->identity};
    return 1;
}
