/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_PLAIN_H
#define XDC_PYTHON_PLAIN_H
#include "xxdecompiler_python_source.h"
/* Unprotected normal-flow proofs. Zero preserves existing recovery;
 * positive consumes a proven region; negative refuses the current body. */
int py_plain_value_tail(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
int py_plain_while(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr *, py_loop *, unsigned, uint32_t *);
int py_plain_for_guard(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr *, py_loop *, unsigned);
int py_plain_chain(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
int py_plain_chain_branch(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
bool py_plain_chain_copy(const py_code *, uint32_t, uint32_t, uint32_t, uint32_t);
bool py_plain_value_entry(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
#endif
