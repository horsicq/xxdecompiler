/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
py_expr *py_branch_condition(py_source *s, const py_op *op, py_expr *value)
{
    /* Return the source predicate for the fallthrough edge. Keeping the
     * None tests as comparisons also retains their no-truth-test semantics. */
    if (op->id == OP(POP_JUMP_IF_NONE) || op->id == OP(POP_JUMP_IF_NOT_NONE))
    {
        py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
        if (!none || !e) return NULL;
        none->text = "None";
        none->flags = 1;
        e->a = value; e->b = none;
        e->text = op->id == OP(POP_JUMP_IF_NONE) ? "is not" : "is";
        e->first_op = value->first_op;
        return e;
    }
    if (op->id == OP(POP_JUMP_IF_FALSE)) return value;
    if (op->id == OP(POP_JUMP_IF_TRUE))
    {
        if (value->kind == PE_COMPARE && value->text && (!strcmp(value->text, "is") || !strcmp(value->text, "is not")
                || !strcmp(value->text, "in") || !strcmp(value->text, "not in"))) return NULL;
        py_expr *e = py_new_expr(s, PE_UNARY);
        if (!e) return NULL;
        e->a = value; e->text = "not "; e->first_op = value->first_op;
        return e;
    }
    return NULL;
}
