/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_SYNTAX_H
#define XDC_PYTHON_SYNTAX_H
#include "xxdecompiler_python_source.h"
bool py_syntax_require(py_source *, uint32_t, const char *);
bool py_syntax_expression(py_source *, const py_expr *);
bool py_syntax_statement(py_source *, const py_stmt *);
bool py_syntax_parameters(py_source *, const py_code *);
bool py_syntax_decorator(py_source *, const py_expr *);
bool py_syntax_async_comprehension(py_source *, size_t);
bool py_syntax_assignment(py_source *, xdc_writer *, py_expr *, py_expr *);
bool py_syntax_starred_tuple(const py_source *, const py_expr *);
bool py_syntax_tuple_items(py_source *, xdc_writer *, const py_expr *, unsigned);
bool py_syntax_empty_arguments(const py_source *, const py_expr *);
#endif
