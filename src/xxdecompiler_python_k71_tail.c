/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k71.h"
#include "xxdecompiler_python_proof.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
#define TAIL_LIMIT 512u

static bool original_edge(const py_code *c, const py_op *p)
{
    if (p->raw.operand_count != 1 || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH
        || p->raw.operands[0].value > c->view.metadata.code_size || p->target >= c->norm.count) return false;
    uint32_t offset = (uint32_t)p->raw.operands[0].value;
    return !(offset & 1u) && offset / 2 < c->norm.units && c->norm.offsets[offset / 2] == p->target
        && c->norm.ops[p->target].offset == offset;
}
static bool pop_edge(const py_code *c, const py_op *p)
{
    uint32_t raw;
    switch (p->id)
    {
    case OP(POP_JUMP_IF_FALSE): raw = c->view.mode == XXBYTE_PYTHON_MODE(3, 11) ? OP(POP_JUMP_FORWARD_IF_FALSE) : p->id; break;
    case OP(POP_JUMP_IF_TRUE): raw = c->view.mode == XXBYTE_PYTHON_MODE(3, 11) ? OP(POP_JUMP_FORWARD_IF_TRUE) : p->id; break;
    case OP(POP_JUMP_IF_NONE): raw = c->view.mode == XXBYTE_PYTHON_MODE(3, 11) ? OP(POP_JUMP_FORWARD_IF_NONE) : p->id; break;
    case OP(POP_JUMP_IF_NOT_NONE): raw = c->view.mode == XXBYTE_PYTHON_MODE(3, 11) ? OP(POP_JUMP_FORWARD_IF_NOT_NONE) : p->id; break;
    default: return false;
    }
    return p->raw.id == raw && p->flags == (PY_JUMP | PY_COND | PY_POP) && original_edge(c, p);
}

/* All routes in an uncovered normal else end the frame. Therefore the
 * restored handler continuation is not a suffix of this physical span. */
bool py_k71_terminal_normal(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    uint8_t good[TAIL_LIMIT] = {0};
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || first >= end || end > c->norm.count || end - first > TAIL_LIMIT) return false;
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = end; pc-- > first;)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = ops + pc;
        if (p->flags & (PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP) || (c->exc_skip && c->exc_skip[pc])
            || p->cleanup_gap || p->cleanup_copy_gap || p->gen_gap) return false;
        bool done = false;
        if (p->flags & PY_STOP)
        {
            if (p->id == OP(RETURN_VALUE))
                done = (p->raw.id == OP(RETURN_VALUE) && !p->raw_arg && !p->arg)
                    || (p->raw.id == OP(RETURN_CONST) && p->raw_arg == p->arg);
            else if (p->id == OP(RAISE_VARARGS))
                done = p->raw.id == OP(RAISE_VARARGS) && p->raw_arg == p->arg && p->arg <= 2;
            if (!done || p->flags != PY_STOP) return false;
        }
        else if (p->flags & PY_JUMP)
        {
            if (p->target <= pc || p->target >= end || !good[p->target - first]) return false;
            if (p->flags & PY_COND)
            {
                if (!pop_edge(c, p) || !py_proof_test(c, pc)) return false;
                done = pc + 1 < end && good[pc + 1 - first];
            }
            else
            {
                if (p->id != OP(JUMP_FORWARD) || p->raw.id != OP(JUMP_FORWARD)
                    || p->flags != PY_JUMP || !original_edge(c, p)) return false;
                done = true;
            }
        }
        else
        {
            if (p->id == OP(NOP) || p->id == OP(POP_EXCEPT) || p->id == OP(PUSH_EXC_INFO)
                || p->id == OP(POP_BLOCK) || p->id == OP(SWAP) || p->id == OP(COPY)
                || p->id == OP(FOR_ITER) || p->id == OP(YIELD_VALUE) || p->id == OP(END_FOR)) return false;
            done = pc + 1 < end && good[pc + 1 - first];
        }
        good[pc - first] = (uint8_t)done;
    }
    return good[0] != 0;
}
