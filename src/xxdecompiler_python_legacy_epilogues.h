/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_EPILOGUES_H
#define XDC_PYTHON_LEGACY_EPILOGUES_H
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_compose.h"
/* Prove unreachable unmatched cleanup and implicit tails of bare clauses.
 * Called after original graph/dataflow admission, without rewriting ops. */
bool py_legacy_bare_epilogues(py_source *, py_code *, const py_cfg *);
uint32_t py_legacy_bare_suite_end(const py_code *, const exception_handler *);
uint32_t py_legacy_bare_else(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
bool py_legacy_terminal_suite(py_source *, const py_code *, py_code *, const exception_handler *, uint32_t);
#endif
