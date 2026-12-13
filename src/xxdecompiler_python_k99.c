/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k99.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

bool py_k99_values_supported(const py_code *c)
{
    return !c->exception_count && !c->norm.generator
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}

bool py_k99_values_chain(const py_code *c, uint32_t pc, uint32_t end)
{
    if (!py_k99_values_supported(c) || pc >= end || end > c->norm.count) return false;
    const py_op *p = c->norm.ops + pc;
    /* Normalization spells DUP_TOP as COPY 1 and ROT_TWO as SWAP 2. */
    if (p->id == OP(COPY))
        return p->raw.id == OP(DUP_TOP) && pc + 2 < end && p[1].id == OP(ROT_THREE) && p[2].id == OP(COMPARE_OP);
    if (p->id == OP(ROT_THREE))
        return pc > 0 && p[-1].raw.id == OP(DUP_TOP) && pc + 1 < end && p[1].id == OP(COMPARE_OP);
    if (p->id == OP(SWAP)) return p->raw.id == OP(ROT_TWO) && pc + 1 < end && p[1].id == OP(POP_TOP);
    if (p->id == OP(POP_TOP)) return pc > 0 && p[-1].raw.id == OP(ROT_TWO);
    return false;
}

bool py_k99_negated_and(const py_code *c, uint32_t pc)
{
    /* 3.6 spells `not a` as UNARY_NOT; 3.7-3.9 jump on the true value. */
    return !c->exception_count && c->view.mode >= XXBYTE_PYTHON_MODE(3, 7) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && pc < c->norm.count && c->norm.ops[pc].raw.id == OP(POP_JUMP_IF_TRUE);
}
bool py_k99_identity(const py_code *c, uint32_t test)
{
    /* 3.7 and 3.8 spell is/is not/in/not in as COMPARE_OP 6..9 (3.9 as
     * IS_OP/CONTAINS_OP, which K48 already checks). */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || !test || test >= c->norm.count) return false;
    const py_op *p = c->norm.ops + test - 1;
    return p->raw.id == OP(COMPARE_OP) && p->raw_arg >= 6 && p->raw_arg <= 9;
}
uint32_t py_k99_chain_thread(py_source *s, const py_code *c, uint32_t exit, uint32_t end)
{
    if (!s || !c || c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || end >= c->norm.count || exit <= end || exit >= c->norm.count) return PY_NO_INDEX;
    const py_op *skip = c->norm.ops + end;
    if ((skip->flags & (PY_JUMP | PY_COND)) != PY_JUMP || (skip->flags & (PY_GEN_SKIP | PY_SETUP))
        || (skip->raw.id != OP(JUMP_FORWARD) && skip->raw.id != OP(JUMP_ABSOLUTE)) || skip->target != exit) return PY_NO_INDEX;
    return end;
}
bool py_k99_chain_cleanup(py_source *s, const py_code *c, uint32_t pc, uint32_t end)
{
    if (!c || pc >= end || end > c->norm.count) return false;
    const py_op *p = c->norm.ops + pc;
    /* Normalization spells a forward JUMP_ABSOLUTE as JUMP_FORWARD. */
    return p->raw.id == OP(JUMP_ABSOLUTE) && (p->id == OP(JUMP_ABSOLUTE) || p->id == OP(JUMP_FORWARD)) && p->raw_arg > p->offset
        && (p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) == PY_JUMP
        && py_k99_chain_thread(s, c, p->target, end) == end;
}
bool py_k99_chain_skip(const py_code *c, uint32_t skip, uint32_t next)
{
    if (!c || c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 7) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || skip >= next || next >= c->norm.count) return false;
    const py_op *a = c->norm.ops + skip, *b = c->norm.ops + next;
    return (a->raw.id == OP(JUMP_FORWARD) || a->raw.id == OP(JUMP_ABSOLUTE))
        && (b->raw.id == OP(JUMP_FORWARD) || b->raw.id == OP(JUMP_ABSOLUTE))
        && (a->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) == PY_JUMP
        && (b->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) == PY_JUMP
        && a->target == b->target && a->target != next && a->target < c->norm.count;
}

bool py_k99_unthreaded(const py_code *c, uint32_t j)
{
    if (!py_k99_values_supported(c) || j >= c->norm.count) return false;
    const py_op *p = c->norm.ops + j;
    if (p->raw.id != OP(JUMP_IF_TRUE_OR_POP) && p->raw.id != OP(JUMP_IF_FALSE_OR_POP)) return false;
    if (p->target >= c->norm.count) return false;
    uint32_t t = c->norm.ops[p->target].raw.id;
    return t == OP(JUMP_IF_TRUE_OR_POP) || t == OP(JUMP_IF_FALSE_OR_POP)
        || t == OP(POP_JUMP_IF_TRUE) || t == OP(POP_JUMP_IF_FALSE);
}

bool py_k99_values_prescan(py_source *s, const py_code *c, uint32_t pc, uint32_t end)
{
    if (!py_k99_values_supported(c)) return true;
    uint32_t leaves = 0;
    for (uint32_t j = pc; j < end && j < c->norm.count && j - pc < 4096u; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if (p->id == OP(RETURN_VALUE) || (p->id == OP(RAISE_VARARGS) && p->arg == 1))
        {
            if (p->raw.id != p->id) return false;
            if (++leaves == 2) return true;
            continue;
        }
        if ((p->flags & PY_JUMP) && (p->target <= j || p->target >= end)) return false;
    }
    return false;
}

bool py_k99_negated_body(const py_code *c, uint32_t target)
{
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 10)) return true;
    if (!target || target > c->norm.count) return false;
    const py_op *p = c->norm.ops + target - 1;
    return !((p->flags & PY_COND) && p->target == target);
}
