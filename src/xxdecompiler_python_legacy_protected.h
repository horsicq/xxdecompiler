/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_PROTECTED_H
#define XDC_PYTHON_LEGACY_PROTECTED_H
#include "xxdecompiler_python_source.h"
/* No protected/block-state boundary may lie inside a redirected test suite. */
bool py_legacy_protected_uniform(const py_code *, uint32_t, uint32_t);
/* Several legacy plain/popping latches must retain one common header. */
bool py_legacy_protected_latches(const py_norm *, const uint32_t *, uint32_t, uint32_t, size_t *);
/* Exact inaccessible clause epilogues; never erase or rewrite input ops. */
bool py_legacy_protected_dead(py_source *, py_code *, const py_cfg *);
/* In 3.7 the AST optimizer folds scalar tuples before compiler stack sizing. */
bool py_legacy_protected_tuple(py_source *, py_code *, uint32_t, xxbyte_python_object);
/* A dead physical latch and the normal try exit prove terminal suite placement. */
bool py_legacy_protected_loop_tail(const py_code *, const py_loop *, uint32_t, uint32_t);
bool py_legacy_protected_else(py_source *, const py_code *, const py_try_region *, const py_loop *, uint32_t);
bool py_legacy_protected_trim(py_source *, const py_code *, py_code *, const py_loop *, const py_try_region *, uint32_t);
bool py_legacy_protected_statements(py_source *, const py_code *);
/* One iterator below a returned value, after an exact saved-triple restore. */
bool py_legacy_protected_return(py_source *, const py_code *, const py_loop *, uint32_t, uint32_t);
#endif
