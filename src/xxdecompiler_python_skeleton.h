/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_SKELETON_H
#define XDC_PYTHON_SKELETON_H
#include "xxdecompiler_python_source.h"
/* Optional unprotected CPython 3.10-3.13 edge proofs. */
bool py_skeleton_join(py_source *, const py_code *, uint32_t, uint32_t, uint32_t, const py_loop *);
bool py_skeleton_guard(py_source *, const py_code *, uint32_t, uint32_t, uint32_t, const py_loop *);
int py_skeleton_positive(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr *, py_loop *, unsigned);
uint32_t py_skeleton_condition_first(const py_code *, const py_expr *);
#endif
