/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_ASSERT_LITERAL_H
#define XDC_PYTHON_ASSERT_LITERAL_H
#include "xxdecompiler_python_source.h"
/* False assertions use an existing None slot before 3.12, or an omitted test.
 * Return 1 with test/message, 0 for no match, -1 on allocation failure. */
int py_assert_literal(py_source *, py_code *, const py_op *, py_expr *, py_expr *, py_expr **, py_expr **);
#endif
