/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K71_H
#define XXDECOMPILER_PYTHON_K71_H
#include "xxdecompiler_python_compose.h"
/* Compiler statement cleanup opcodes have a zero unused wordcode operand. */
bool py_k71_input_op(py_code *, uint32_t);
bool py_k71_terminal_normal(py_source *, const py_code *, uint32_t, uint32_t);

/* A terminal else and a restored handler continuation occupy different spans.
 * This proof admits factoring the latter without shortening the former. */
bool py_k71_separate_tail(py_source *, py_code *, const py_try_region *,
    const exception_handler *, uint32_t, uint32_t);
/* A value return in a natural for loop after leaving a prepared try. */
bool py_k71_for_return(py_source *, py_code *, const py_loop *, uint32_t, uint32_t);
/* Zero preserves another shape; negative refuses an inexact marker proof. */
int py_k71_for_marker(py_source *, py_code *, const py_loop *, uint32_t, uint32_t, const py_code *);
#endif
