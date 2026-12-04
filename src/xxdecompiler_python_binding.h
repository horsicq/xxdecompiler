/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_BINDING_H
#define XDC_PYTHON_BINDING_H
#include "xxdecompiler_python_source.h"
/* Private expression flags. Set only after detached context validation. */
#define PY_BIND_PLAIN_CALL 0x10000u
#define PY_BIND_SUPER_BASE 0x20000u
#define PY_BIND_SOURCE_CALL 0x40000u
bool py_binding_context(py_source *, py_code *);
bool py_binding_creation_expression(py_source *, py_code *, py_expr *);
bool py_binding_module_import(py_source *, py_code *, const py_expr *);
bool py_binding_preserved_import(py_source *, py_code *, const py_expr *);
bool py_binding_emit_import_prefix(py_source *, xdc_writer *);
bool py_binding_import_retained(py_source *, py_code *, const py_expr *);
/* Print a call's target or an attribute's receiver. 0 means ordinary printing,
 * 1 means printed, -1 means failure. Never emits an enclosing statement. */
int py_binding_call_target(py_source *, xdc_writer *, py_expr *, unsigned);
int py_binding_attribute_base(py_source *, xdc_writer *, py_expr *, unsigned);
bool py_detached_history(py_source *, py_code *);
#endif
