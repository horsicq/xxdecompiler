/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_PROTECTED_H
#define XDC_PYTHON_PROTECTED_H
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_cleanup.h"
/* A legacy normal edge reaches an else suite after the handler island;
 * restored handler exits bypass it to one common enclosing continuation. */
uint32_t py_protected_legacy_else(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
/* Preserve an uncovered conditional/latch pair inside a manager until source
 * recovery establishes its positive loop guard and implicit latch ownership. */
bool py_protected_manager_gap(py_source *, py_code *, const struct py_cleanup_region *, uint32_t);
/* A single normal cleanup copy cannot account an earlier return, loop exit
 * or unprotected copy between fragments of the protected body. */
bool py_protected_cleanup_body(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
#endif
