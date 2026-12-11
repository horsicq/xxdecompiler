/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_while.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_placement.h"
#include "xxdecompiler_python_k75.h"
#include "xxdecompiler_python_k77.h"
#include "xxdecompiler_python_k82.h"
#include "xxdecompiler_python_k93.h" /* K93 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
/* Marks a statement recovered by this file (py_stmt.flags of PS_WHILE). */
#define LEGACY_INFINITE UINT32_C(0x10000)
static bool plain_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && !c->exception_count && !c->genexpr;
}
bool py_legacy_infinite_anchor(const py_code *c, uint32_t pop)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 7)
        || pop < 2 || pop + 1 > c->norm.count || ops[pop].raw.id != OP(POP_BLOCK)) return false;
    const py_op *latch = ops + pop - 1;
    /* K75: `while 1: pass` returns to the latch itself. */
    if (!plain_jump(latch) || latch->target > pop - 1 || !latch->target) return false;
    const py_op *setup = ops + latch->target - 1;
    return setup->raw.id == OP(SETUP_LOOP)
        && (setup->target == pop + 1 || py_k82_threaded_end(&c->norm, latch->target - 1, pop)); /* K82 */
}
int py_legacy_infinite_loop(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    struct py_loop *outer, unsigned depth, uint32_t *after)
{
    if ((!legacy(c) && !py_k77_infinite_scope(c) && !py_k93_infinite_scope(c)) || pc >= end || end > c->norm.count || depth >= 64) return 0; /* K77, K93 */
    const py_op *ops = c->norm.ops;
    uint32_t header, latch, exit;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8))
    {
        if (ops[pc].raw.id != OP(SETUP_LOOP)) return 0;
        uint32_t nesting = 1, pop = PY_NO_INDEX;
        for (uint32_t j = pc + 1; j < end && nesting; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            if (ops[j].raw.id == OP(SETUP_LOOP)) ++nesting;
            if (ops[j].raw.id == OP(POP_BLOCK) && !--nesting) pop = j;
        }
        if (c->exception_count) pop = py_k77_loop_pop(s, c, pc, end); /* K77: other blocks close inside the body */
        if (pop == PY_NO_INDEX || pop < pc + 2 || (!(ops[pop].flags & PY_LEGACY_DEAD) && !c->exception_count)
            || !py_legacy_infinite_anchor(c, pop) || ops[pop - 1].target != pc + 1 || pop + 1 > end) return 0;
        header = pc + 1; latch = pop - 1; exit = pop + 1;
    }
    else
    {
        if (!c->loops || !c->block_at || (outer && outer->header == pc) || ops[pc].id == OP(FOR_ITER)
            || (!c->loops[(size_t)c->block_at[pc] * c->block_count + c->block_at[pc]]
                && !py_k75_dead_header(s, c, pc, end))) return 0; /* K75 */
        header = pc; latch = PY_NO_INDEX;
        if (plain_jump(ops + pc) && ops[pc].target == pc) latch = pc; /* K75: `while True: pass` */
        for (uint32_t j = pc + 1; j < end && latch != pc; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            /* After a final break the latch itself is inaccessible. */
            if (plain_jump(ops + j) && ops[j].target == header
                && (c->loops[(size_t)c->block_at[header] * c->block_count + c->block_at[j]]
                    || (ops[j].flags & PY_LEGACY_DEAD) || py_k93_dead_latch(s, c, header, j))) latch = j; /* K93 */
        }
        if (latch == PY_NO_INDEX) return 0;
        if (py_k93_infinite_scope(c) && !py_k93_infinite_body(s, c, outer, header, latch)) return 0; /* K93 */
        exit = latch + 1;
        /* A conditional edge that leaves the body is a tested loop, a
         * threaded break or a comprehension; none is this shape. */
        for (uint32_t j = header; j < latch; ++j)
            if ((ops[j].flags & PY_COND) && (ops[j].target > latch || ops[j].target < header)) return 0;
    }
    /* Every unconditional edge that leaves the body is a break to the one
     * instruction behind the loop. */
    for (uint32_t j = header; j < latch; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!plain_jump(ops + j) || (ops[j].target <= latch && ops[j].target >= header)) continue;
        if (ops[j].target != exit) return 0;
        /* A break is BREAK_LOOP before 3.8 and JUMP_ABSOLUTE from 3.8 on. Any
         * other jump to the same place is the end of an if suite whose
         * source spelling differs. */
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8) ? ops[j].raw.id != OP(BREAK_LOOP) : ops[j].raw.id != OP(JUMP_ABSOLUTE)) return 0;
    }
    struct py_loop child = {header, exit, exit, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, outer};
    py_code body = *c;
    body.first = body.last = NULL;
    body.seen_return = false;
    body.return_value = NULL;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!stack) return -1;
    if (header < latch && (!py_recover_range(s, &body, index, header, latch, stack, &top, &child, depth + 1) || top))
    {
        py_reason(c->result, ops + pc, "legacy constant-test loop body is not a recovered suite");
        return -1;
    }
    py_expr *test = NULL;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8))
        for (uint32_t slot = 0; slot < c->view.metadata.const_count && !test; slot++)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!s->work) return -1;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return -1;
            if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE && !(test = py_constant(s, object))) return -1;
        }
    if (!test)
    {
        if (!(test = py_new_expr(s, PE_NAME))) return -1;
        test->text = c->view.mode < XXBYTE_PYTHON_MODE(3, 8) ? "1" : "True";
        test->flags = 1;
    }
    if (!body.first && !py_add_stmt(s, &body, PS_PASS, NULL, NULL)) return -1;
    py_stmt *loop = py_add_stmt(s, c, PS_WHILE, test, NULL);
    if (!loop) return -1;
    loop->body = body.first;
    loop->flags |= LEGACY_INFINITE;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8)) c->owners[pc] = PY_NO_INDEX;
    c->owners[latch] = loop->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, header, loop->identity};
    /* Inaccessible jumps around such a loop are placed by the suite proof
     * whatever the number of tests. */
    c->norm.ops[0].flags |= c->exception_count ? PY_LEGACY_RECOVERED : PY_LEGACY_RECOVERED | PY_LEGACY_MULTI; /* K77: K63 owns protected dead code */
    *after = exit;
    return 1;
}
bool py_legacy_test_parents(const py_code *c, const struct py_loop *loop)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9) || c->exception_count) return false;
    for (unsigned depth = 0; loop; loop = loop->parent)
        if (loop->form != 2 || ++depth > 64) return false;
    return true;
}
static bool breaks(py_source *s, const py_stmt *st, unsigned depth)
{
    for (; st; st = st->next)
    {
        if (depth > 64 || !s->work) return true;
        --s->work;
        if (st->kind == PS_BREAK) return true;
        /* A break in a nested loop leaves that loop; its else suite is ours. */
        if (st->kind == PS_WHILE || st->kind == PS_FOR)
        {
            if (breaks(s, st->orelse, depth + 1)) return true;
            continue;
        }
        if (breaks(s, st->body, depth + 1) || breaks(s, st->orelse, depth + 1) || breaks(s, st->finalbody, depth + 1)) return true;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (breaks(s, h->body, depth + 1)) return true;
    }
    return false;
}
uint32_t py_legacy_infinite_end(py_source *s, const py_code *c, const py_stmt *st)
{
    if (!st || st->kind != PS_WHILE || !(st->flags & LEGACY_INFINITE) || st->orelse || breaks(s, st->body, 0)) return PY_NO_INDEX;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        if (c->owners[pc] != st->identity || !plain_jump(c->norm.ops + pc)) continue;
        /* The inaccessible POP_BLOCK of 3.6/3.7 belongs to the statement. */
        return pc + 1 < c->norm.count && (c->norm.ops[pc + 1].flags & PY_LEGACY_DEAD)
            && c->norm.ops[pc + 1].raw.id == OP(POP_BLOCK) ? pc + 1 : pc;
    }
    return PY_NO_INDEX;
}
