/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A folded call anchor is borrow-neutral only at an empty statement stack.
 * Restrict this proof to straight-line ordinary functions and a linear
 * receiver. Its added entry/end blocks then carry no borrowed fast reference.
 * No source binding or runtime value is inferred. */
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_binding.h"
#include "xxdecompiler_python_legacy_history.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

static const py_expr *statement_value(const py_stmt *st)
{
    if (st->kind == PS_ASSIGN) return st->b;
    if (st->kind == PS_EXPR || st->kind == PS_RETURN || st->kind == PS_RAISE) return st->a;
    return NULL;
}
static bool root_target(const py_expr *value, const py_expr *target)
{
    if (!value) return false;
    if (value->kind == PE_CALL && value->a == target && target->kind == PE_ATTR) return true;
    const py_expr *attribute = value->kind == PE_CALL ? value->a : value;
    return attribute && attribute->kind == PE_ATTR && attribute->a == target && target->kind == PE_CALL;
}
bool py314_neutral_anchor(py_source *s, py_code *c, const py_expr *target)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->state != 2 || c->class_body || !(c->view.metadata.flags & 1u)
        || c->norm.generator || c->exception_count || c->view.exception_table_size || !target
        || c->norm.count > 4096 || target->first_op == PY_NO_INDEX || target->creation_op >= c->norm.count
        || target->first_op > target->creation_op || target->creation_op - target->first_op > 256
        || !py_input_proof(s, c) || !py_proof_anchor(s, c)) return false;
    bool found = !c->first && root_target(c->return_value, target);
    for (const py_stmt *st = c->first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->body || st->orelse || st->handlers || st->finalbody) return false;
        if (root_target(statement_value(st), target)) found = true;
    }
    if (!found) return false;
    uint32_t first = target->first_op, last = target->creation_op;
    const py_op *ops = c->norm.ops;
    if (first && ops[first - 1].offset == ops[first].offset) return false;
    if (target->kind == PE_ATTR)
    {
        if (ops[last].id != OP(LOAD_ATTR) || (ops[last].flags & PY_METHOD)
            || last + 1 >= c->norm.count || ops[last + 1].id != OP(PUSH_NULL)) return false;
    }
    else if (target->kind != PE_CALL || (ops[last].id != OP(CALL) && ops[last].id != OP(CALL_KW))) return false;
    size_t depth = 0;
    bool entered = false, left = false;
    for (uint32_t j = 0; j < c->norm.count;)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = ops + j;
        if (p->flags & (PY_JUMP | PY_SETUP | PY_GEN_SKIP | PY_LEGACY_DEAD)) return false;
        if ((p->flags & PY_STOP) && j + 1 != c->norm.count) return false;
        if (j == first) { if (depth) return false; entered = true; }
        xxbyte_python_stack_info effect;
        if (xxbyte_python_stack_effect(c->view.mode, &p->raw, 0, &effect) != XXBYTE_STATUS_OK
            || effect.minimum_depth > depth) return false;
        int64_t next = (int64_t)depth + effect.net;
        if (next < 0 || next > PY_MAX_STACK) return false;
        depth = (size_t)next;
        uint32_t end = j + 1;
        while (end < c->norm.count && ops[end].offset == p->offset) ++end;
        if (last >= j && last < end) { if (depth != 1) return false; left = true; }
        j = end;
    }
    /* The decoder's terminal RETURN_VALUE effect retains its single value;
     * it has no outgoing stack edge. */
    return entered && left && depth == 1 && ops[c->norm.count - 1].id == OP(RETURN_VALUE);
}
