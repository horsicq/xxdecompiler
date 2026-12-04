/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_COMP_FILTERS_H
#define XDC_PYTHON_COMP_FILTERS_H
#include "xxdecompiler_python_source.h"
/* Extend an existing implicit loop only with a proven rejection edge.
 * 0 means no match, 1 means complete, -1 means resource failure. */
bool py_comp_filter_clause(py_source *, py_expr *, py_expr *, bool);
int py_comp_latch_filter(py_source *, py_code *, uint32_t, uint32_t, uint32_t,
    py_expr *, py_expr **, uint32_t *);
#endif
