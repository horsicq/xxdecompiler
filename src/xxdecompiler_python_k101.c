/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k101.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_f1.h"
#include "xxdecompiler_python_k72.h"
#include "xxdecompiler_python_k91.h"
#include "xxdecompiler_python_k94.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define TEST_CAP 32u

bool py_k101_inverted_test(py_source *s, py_code *c, uint32_t pc, const py_expr *value)
{
    (void)s;
    if (!c->release314 || !pc || pc >= c->norm.count || !value || value->kind != PE_COMPARE || !value->text
        || c->norm.ops[pc].id != OP(POP_JUMP_IF_TRUE) || c->norm.ops[pc].raw.id != OP(POP_JUMP_IF_TRUE)) return false;
    const py_op *p = c->norm.ops + pc - 1;
    if (p->arg > 1 || p->raw_arg != p->arg || p->raw.id != p->id) return false;
    const char *text = p->id == OP(IS_OP) ? (p->arg ? "is not" : "is")
        : p->id == OP(CONTAINS_OP) ? (p->arg ? "not in" : "in") : NULL;
    return text && !strcmp(text, value->text);
}

py_expr *py_k101_not(py_source *s, py_expr *value)
{
    py_expr *negated = value ? py_new_expr(s, PE_UNARY) : NULL;
    if (!negated) return NULL;
    negated->a = value; negated->text = "not "; negated->first_op = value->first_op;
    return negated;
}

/* ---- K101: top-tested while with an inverted final exit decision -------- */

static bool k101_false_test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
static bool k101_latch(const py_op *p, uint32_t first)
{
    return p->id == OP(JUMP_BACKWARD) && p->raw.id == OP(JUMP_BACKWARD) && p->target == first
        && (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
/* The condition under which the test jumps: the jump's own sense. */
static py_expr *k101_jump_condition(py_source *s, const py_op *p, py_expr *value)
{
    if (p->id == OP(POP_JUMP_IF_TRUE)) return value;
    if (p->id == OP(POP_JUMP_IF_FALSE))
    {
        py_expr *negated = py_new_expr(s, PE_UNARY);
        if (!negated) return NULL;
        negated->a = value; negated->text = "not "; negated->first_op = value->first_op;
        return negated;
    }
    py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
    if (!none || !e) return NULL;
    none->text = "None"; none->flags = 1;
    e->a = value; e->b = none; e->first_op = value->first_op;
    e->text = p->id == OP(POP_JUMP_IF_NONE) ? "is" : "is not";
    return e;
}
static py_expr *k101_while_condition(py_source *s, const py_op *p, py_expr *value)
{
    if (p->id == OP(POP_JUMP_IF_FALSE)) return value;
    if (p->id == OP(POP_JUMP_IF_TRUE))
    {
        py_expr *negated = py_new_expr(s, PE_UNARY);
        if (!negated) return NULL;
        negated->a = value; negated->text = "not "; negated->first_op = value->first_op;
        return negated;
    }
    py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
    if (!none || !e) return NULL;
    none->text = "None"; none->flags = 1;
    e->a = value; e->b = none; e->first_op = value->first_op;
    e->text = p->id == OP(POP_JUMP_IF_NONE) ? "is not" : "is";
    return e;
}
static bool k101_expression(const py_op *p)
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
int py_k101_tail_while(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *parent, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (!c->release314 || c->view.mode != XXBYTE_PYTHON_MODE(3, 14)
        || (c->norm.generator && !py_k91_generator_wrapper(c)) || depth >= 64 || !test || test->first_op == PY_NO_INDEX
        || pc >= end || end > c->norm.count || !k101_false_test(ops + pc)
        || !c->block_at || !c->loops || !c->dominators || !c->block_count) return 0;
    uint32_t first = test->first_op, exit = ops[pc].target;
    if (first && ops[first - 1].id == OP(PUSH_NULL) && c->block_at[first - 1] == c->block_at[first]) --first;
    if (first > pc || exit <= pc + 3 || exit > end || k101_latch(ops + exit - 1, first)) return 0;
    /* The latch: the last backedge to the header inside the loop range. */
    uint32_t latch = PY_NO_INDEX;
    for (uint32_t j = pc + 1; j < exit; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (k101_latch(ops + j, first)) latch = j;
    }
    if (latch == PY_NO_INDEX || latch + 1 >= exit || latch < pc + 2) return 0;
    uint32_t tail = latch + 1, t = latch - 1;
    const py_op *jt = ops + t;
    if ((jt->id != OP(POP_JUMP_IF_TRUE) && jt->id != OP(POP_JUMP_IF_FALSE) && jt->id != OP(POP_JUMP_IF_NONE)
            && jt->id != OP(POP_JUMP_IF_NOT_NONE))
        || jt->raw.id != jt->id || jt->target != tail || !(jt->flags & PY_COND)
        || !py314_test_input(c, t) || !py314_test_input(c, pc)) return 0;
    /* A conjunction of positive false-exit tests shares the loop exit. */
    uint32_t hstarts[TEST_CAP], htests[TEST_CAP], body_begin = pc + 1;
    unsigned hcount = 1;
    hstarts[0] = first; htests[0] = pc;
    while (hcount < TEST_CAP && body_begin < t)
    {
        uint32_t next = body_begin;
        while (next < t && k101_expression(ops + next))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == body_begin || next >= t || ops[next].id != OP(POP_JUMP_IF_FALSE)
            || ops[next].raw.id != OP(POP_JUMP_IF_FALSE) || ops[next].target != exit
            || !py314_test_input(c, next)) break;
        hstarts[hcount] = body_begin; htests[hcount++] = next; body_begin = next + 1;
    }
    if ((c->exception_count || c->view.exception_table_size) && !py_k91_generator_loop(c, first, latch)
        && !py_k72_protected_loop(s, c, first, latch) && !py_k94_loop_tries(s, c, first, pc + 1, latch, exit)) return 0;
    uint32_t header = c->block_at[first], back = c->block_at[latch];
    if (!c->dominators[(size_t)back * c->block_count + header]
        || !c->loops[(size_t)header * c->block_count + back]) return 0;
    /* The exit suite S: straight-line or forward-branching code without a
     * loop, ending in a frame exit or falling into the loop exit. */
    bool falls = !(ops[exit - 1].flags & PY_STOP);
    /* A fall-through suite ends in the break's own line marker: a NOP. */
    if (falls && ((ops[exit - 1].flags & PY_JUMP) || ops[exit - 1].id != OP(NOP) || ops[exit - 1].raw.id != OP(NOP))) return 0;
    for (uint32_t j = tail; j < exit; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (p->id == OP(FOR_ITER)) return 0;
        if ((p->flags & PY_JUMP) && (p->target <= j || p->target >= exit)) return 0;
    }
    /* Header condition: one proven test, entered only at its first
     * operation. Single entry into the body and into S; body jumps past the
     * exit share one continuation. */
    uint32_t finish = exit;
    for (uint32_t j = first; j < pc; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].flags & (PY_JUMP | PY_STOP)) return 0;
    }
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP)) continue;
        if (j >= first && j < exit && !py314_test_input(c, j)) return 0;
        if (p->target > first && p->target <= pc) return 0;
        if ((j < first || j >= exit) && p->target > pc && p->target < exit) return 0;
        if (p->target >= tail && p->target < exit && j != t && (j < tail || j >= exit)) return 0;
        if (j > pc && j < latch && p->target > exit)
        {
            if ((p->flags & (PY_JUMP | PY_COND)) != PY_JUMP || p->id != OP(JUMP_FORWARD)
                || p->target > end || (finish != exit && finish != p->target)) return 0;
            finish = p->target;
        }
        if (j > pc && j < latch && j != t && p->target >= tail && p->target <= exit && p->target != exit) return 0;
    }
    if (finish != exit && falls) return 0;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    py_code *part = py_part_code(s, c), *exit_part = py_part_code(s, c), *otherwise = py_part_code(s, c);
    if (!stack || !part || !exit_part || !otherwise) return -1;
    py_expr *loop_test = k101_while_condition(s, ops + pc, test);
    if (!loop_test) return -1;
    for (unsigned k = 1; k < hcount; k++)
    {
        py_code *term = py_part_code(s, c);
        size_t htop = 0;
        if (!term || !py_recover_range(s, term, index, hstarts[k], htests[k], stack, &htop, parent, depth + 1)
            || htop != 1 || term->first) return -1;
        py_expr *term_expr = k101_while_condition(s, ops + htests[k], stack[0]);
        py_expr *joined = py_new_expr(s, PE_BOOL);
        if (!term_expr || !joined) return -1;
        joined->a = loop_test; joined->b = term_expr; joined->text = "and"; joined->first_op = first;
        loop_test = joined;
    }
    py_loop child = {first, finish, exit, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, parent};
    size_t top = 0;
    /* The body up to the final test leaves exactly its condition value. */
    if (!py_recover_range(s, part, index, body_begin, t, stack, &top, &child, depth + 1) || top != 1) return -1;
    py_expr *condition = k101_jump_condition(s, jt, stack[0]);
    if (!condition) return -1;
    top = 0;
    if (!py_recover_range(s, exit_part, index, tail, exit, stack, &top, &child, depth + 1) || top) return -1;
    if (!falls && (!exit_part->last || (exit_part->last->kind != PS_RETURN && exit_part->last->kind != PS_RAISE))) return -1;
    if (falls)
    {
        /* The break's own line marker recovers as a pass: it is the break. */
        py_stmt *marker = exit_part->last;
        if (marker && marker->kind == PS_PASS && ops[exit - 1].id == OP(NOP) && c->owners[exit - 1] == marker->identity)
        {
            py_stmt *prev = NULL;
            for (py_stmt *x = exit_part->first; x && x != marker; x = x->next) prev = x;
            if (prev) prev->next = NULL; else exit_part->first = NULL;
            exit_part->last = prev;
            for (uint32_t j = tail; j < exit; j++) if (c->owners[j] == marker->identity) c->owners[j] = 0;
        }
        py_stmt *brk = py_add_stmt(s, exit_part, PS_BREAK, NULL, NULL);
        if (!brk) return -1;
        /* Line markers of the break itself, which no statement claims. */
        for (uint32_t j = exit; j > tail && ops[j - 1].id == OP(NOP); j--)
            if (!c->owners[j - 1] || c->owners[j - 1] == PY_NO_INDEX) c->owners[j - 1] = brk->identity;
    }
    py_stmt *branch = py_add_stmt(s, part, PS_IF, condition, NULL);
    if (!branch) return -1;
    branch->body = exit_part->first;
    c->owners[t] = branch->identity;
    if (!py_recover_range(s, otherwise, index, exit, finish, stack, &top, parent, depth + 1) || top) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_WHILE, loop_test, NULL);
    if (!st) return -1;
    st->body = part->first; st->orelse = otherwise->first;
    for (unsigned k = 0; k < hcount; k++) c->owners[htests[k]] = st->identity;
    c->owners[latch] = st->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, first, st->identity};
    if (py_f1_while_continue(s, c, part, st, latch) < 0) return -1; /* F1 */
    *after = finish;
    return 1;
}

/* ---- K101: dead unpack stores (3.14) ------------------------------------- */

bool py_k101_dead_store(py_source *s, py_code *c, uint32_t pc, py_expr **stack, size_t top)
{
    if (!c->release314 || c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !top || pc + 1 >= c->norm.count) return false;
    const py_op *ops = c->norm.ops;
    if (ops[pc].id != OP(POP_TOP) || ops[pc].raw.id != OP(POP_TOP) || ops[pc].raw_arg) return false;
    uint32_t q = pc + 1;
    size_t run = 1;
    while (q < c->norm.count && ops[q].id == OP(POP_TOP) && ops[q].raw.id == OP(POP_TOP) && !ops[q].raw_arg)
    {
        if (!s->work || run >= top) return false;
        --s->work; ++q; ++run;
    }
    if (q >= c->norm.count || run >= top || ops[q].id != OP(STORE_FAST)
        || (ops[q].raw.id != OP(STORE_FAST) && ops[q].raw.id != OP(STORE_FAST_STORE_FAST)
            && ops[q].raw.id != OP(STORE_FAST_LOAD_FAST))) return false;
    /* A superinstruction's first half is its first operation at that offset. */
    if (ops[q].raw.id != OP(STORE_FAST) && q && ops[q - 1].offset == ops[q].offset) return false;
    /* The run and the store consume consecutive unassigned unpack targets. */
    for (size_t k = 0; k <= run; k++)
    {
        const py_expr *leaf = stack[top - 1 - k];
        if (!leaf || leaf->kind != PE_UNPACK || leaf->a) return false;
    }
    if (ops[q].arg >= c->view.metadata.fast_count) return false;
    py_expr *name = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, ops[q].arg);
    if (!name) return false;
    stack[top - 1]->a = name;
    return true;
}

/* ---- K101: return from an unprotected for loop (3.14) -------------------- */

bool py_k101_for_return(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end)
{
    if (!c->release314 || c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !loop || loop->form != 1 || loop->parent
        || !c->exception_count || end > c->norm.count || pc + 2 >= end || pc <= loop->header
        || loop->normal_exit > c->norm.count || pc + 3 > loop->normal_exit) return false;
    const py_op *ops = c->norm.ops, *p = ops + pc;
    if (ops[loop->header].id != OP(FOR_ITER) || ops[loop->header].raw.id != OP(FOR_ITER)
        || p[0].id != OP(SWAP) || p[0].raw.id != OP(SWAP) || p[0].arg != 2 || p[0].raw_arg != 2
        || p[1].id != OP(POP_TOP) || p[1].raw.id != OP(POP_TOP) || p[1].raw_arg
        || p[2].id != OP(RETURN_VALUE) || p[2].raw.id != OP(RETURN_VALUE) || p[2].raw_arg) return false;
    uint32_t lo = loop->header, hi = loop->normal_exit;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->first < hi && e->end > lo) return false;
        if (e->target >= lo && e->target < hi) return false;
    }
    for (uint32_t at = 0; at < c->norm.count; at++)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[at].flags & (PY_JUMP | PY_SETUP)) && ops[at].target >= pc && ops[at].target <= pc + 2) return false;
    }
    return true;
}
