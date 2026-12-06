/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K69_H
#define XDC_PYTHON_K69_H
#include "xxdecompiler_python_compose.h"
/* Unknown or crossing ownership retains the caller's pending-state refusal. */
bool py_k69_overlap(py_source *, const py_code *, uint32_t, uint32_t);
/* Release-local binding-block close followed by the clause's continuation. */
bool py_k69_binding(py_source *, const py_code *, uint32_t, uint32_t, const py_expr *);
/* Pre-peephole label, PY_NO_INDEX when absent, PY_NO_INDEX-1 for an
 * unthreaded relative exit the compiler would have changed to absolute. */
uint32_t py_k69_label(py_source *, const py_code *, const py_try_region *, uint32_t);
bool py_k69_same_label(const py_code *, uint32_t, uint32_t);
/* A bare clause ends after its own dead unmatched reraiser. */
uint32_t py_k69_handler_bound(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
bool py_k69_bare_loop(py_source *, const py_code *, const py_try_region *, const struct exception_handler *);
bool py_k69_bare_restore(const py_code *, uint32_t, uint32_t);
uint32_t py_k69_else(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
/* Discard a recovered body which the existing opaque-closure guard refuses,
 * before its already admitted implicit children are prepared for publication. */
bool py_k69_creation_prepare(py_source *);
#endif
