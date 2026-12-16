/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_TABLES_H
#define XDC_PYTHON_TABLES_H
#include "xxdecompiler_python_source.h"
/* Private source-allocation visitor. Constants passed here occupy atomic
 * compiler pool slots, including tuple keys and implicit None operands. */
typedef struct py_table_visitor
{
    void *context;
    bool (*expression)(void *, py_expr *, unsigned);
    bool (*constant)(void *, xxbyte_python_object, unsigned);
} py_table_visitor;
/* A candidate may pass the physical-order preflight only when an actual
 * instruction or a validated normalized protocol accounts for its slot.
 * The complete recovered source traversal must still prove table order. */
#define PY_TABLE_FOLD UINT32_C(0x40000000)
bool py_tables_call(py_source *, py_code *, py_expr *);
bool py_tables_finish(py_source *, py_code *);
void py_tables_diagnostic(py_code *);
bool py_tables_referenced(py_source *, py_code *, uint32_t, bool);
bool py_tables_constant(py_source *, py_code *, uint32_t, uint32_t);
bool py_tables_unused(py_source *, py_code *, uint32_t);
bool py_tables_constant_loop_literal(py_source *, const py_code *, uint32_t);
bool py_tables_preflight_done(py_source *, py_code *);
bool py_tables_bridge(py_source *, py_code *, py_expr *, const uint8_t *);
bool py_tables_complete(py_source *, const py_code *, const uint8_t *);
/* -1: failed, 0: ordinary visitor, 1: complete specialized visitation. */
int py_tables_expression(py_source *, const py_code *, py_expr *, unsigned, const py_table_visitor *);
bool py_tables_annotation(py_source *, const py_code *, const py_stmt *, unsigned, const py_table_visitor *);
/* Spell a late optimizer-folded constant without changing RETURN_VALUE into
 * RETURN_CONST on 3.12/3.13. Returns NULL on allocation/work failure. */
py_expr *py_tables_folded_return(py_source *, py_code *, py_expr *);
/* Preserve an actual constant LOAD_CONST/POP_TOP statement through compiler
 * expression-statement elision, without allocating a new condition literal. */
py_expr *py_tables_discarded_constant(py_source *, py_code *, py_expr *);
#endif
