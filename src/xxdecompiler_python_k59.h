/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K59_H
#define XDC_PYTHON_K59_H
#include "xxdecompiler_python_source.h"
/* Retry source-allocation order for terminal ordinary 3.14 branches.
 * Original admission and a complete table traversal remain mandatory. */
bool py_k59_allocation(py_source *, py_code *, bool (*)(py_source *, py_code *, bool, bool));
/* Chained comparisons with two compiler-threaded false latches (3.12/3.13). */
int py_k59_loop_chain(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
#define PY_K59_FOLDED UINT32_C(0x10000000)
bool py_k59_fold_tables(py_source *, py_code *, bool (*)(py_source *, py_code *, bool, bool));
bool py_k59_constants(py_source *, py_code *);
bool py_k59_original(py_source *, const py_code *);
#endif
