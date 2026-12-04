/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_namespace.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
/* A class closure read searches its namespace before its closure. Printing a
 * name in the same class scope retains that compiler operation only while the
 * class does not bind, delete, annotate or declare the name: a class-local
 * binding turns the printed name into a namespace lookup. That condition is
 * proved for the whole body by py_proof_class_bindings before publication.
 * Function-scope LOAD_DEREF is deliberately separate. */
int py_class_namespace_op(py_source *s, py_code *c, uint32_t pc, py_expr **stack, size_t *top)
{
    const py_op *p = c->norm.ops + pc;
    if (!c->class_body || c->type_class || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return 0;
    if (p->id == OP(LOAD_LOCALS)) {
        if (pc + 1 >= c->norm.count || c->norm.ops[pc + 1].id != OP(LOAD_FROM_DICT_OR_DEREF)) return 0;
        if (*top >= PY_MAX_STACK) return -1;
        py_expr *e = py_new_expr(s, PE_TYPE_DEFAULT);
        if (!e) return -1;
        e->flags = 2;
        stack[(*top)++] = e;
        c->owners[pc] = e->identity;
        return 1;
    }
    if (p->id != OP(LOAD_CLASSDEREF) && p->id != OP(LOAD_FROM_DICT_OR_DEREF)) return 0;
    if (p->arg >= c->view.metadata.fast_count || !(c->kinds[p->arg] & 128)) return -1;
    py_expr *e = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, p->arg);
    if (!e) return -1;
    if (p->id == OP(LOAD_FROM_DICT_OR_DEREF)) {
        if (!pc || c->norm.ops[pc - 1].id != OP(LOAD_LOCALS) || !*top
            || stack[*top - 1]->kind != PE_TYPE_DEFAULT || stack[*top - 1]->flags != 2) return -1;
        stack[*top - 1] = e;
    } else {
        if (*top >= PY_MAX_STACK) return -1;
        stack[(*top)++] = e;
    }
    e->first_op = pc;
    c->owners[pc] = e->identity;
    return 1;
}
