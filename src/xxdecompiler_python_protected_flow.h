/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_PROTECTED_FLOW_H
#define XDC_PYTHON_PROTECTED_FLOW_H
#include "xxdecompiler_python_source.h"
/* A source decision may use the ordinary reducer only when every operand and
 * test has the same exceptional transfer, including absence of a transfer.
 * No handler restoration, pending cleanup copy or suspension is crossed. */
bool py_protected_flow_uniform(py_source *, const py_code *, uint32_t, uint32_t);
/* Distinguish an internal silent table gap from a pending cleanup exit. */
bool py_protected_flow_internal(py_source *, const py_code *, const py_exception *, uint32_t);
bool py_protected_flow_manager(py_source *, const py_code *, const struct py_cleanup_region *, uint32_t);
/* Final for-body decisions preserve their exact conditional/latch gaps. */
bool py_protected_flow_loop(py_source *, const py_code *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#endif
