/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_BRANCHES_H
#define XDC_PYTHON_BRANCHES_H
#include "xxdecompiler_python_source.h"
/* Reduce a single-entry, two-exit decision graph without duplicating tests.
 * Zero leaves the existing recovery untouched; negative refuses the body. */
int py_branches_condition(py_source *, py_code *, size_t, uint32_t, uint32_t,
    uint32_t *, uint32_t *, py_expr **, py_loop *, unsigned);
/* Acyclic alternatives may terminate instead of reaching the shared join. */
bool py_branches_join(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
/* A forward truth edge skips one linear terminal/break arm in a proven loop. */
bool py_branches_loop_guard(py_source *, const py_code *, uint32_t, uint32_t, uint32_t, const py_loop *);
/* A final positive for-body condition may branch directly to the loop latch. */
int py_branches_loop_if(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr *, py_loop *, unsigned);
const char *py_branches_reason(const py_code *, const py_op *, const py_loop *, size_t);
bool py_branches_loop_tail(py_source *, const py_code *, const py_code *, uint32_t, uint32_t);
#endif
