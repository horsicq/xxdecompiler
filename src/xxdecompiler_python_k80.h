/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K80_H
#define XDC_PYTHON_K80_H
#include "xxdecompiler_python_compose.h"
/* A following try prologue, with a terminal bare handler on the first try. */
bool py_k80_next_try(py_source *, py_code *, const py_try_region *, uint32_t);
bool py_k80_nop_try_marker(py_source *, py_code *, const py_try_region *, uint32_t);
/* A line-marked NOP that starts a nested try at the head of an else suite. */
bool py_k80_nested_try_marker(py_source *, py_code *, const py_try_region *, uint32_t);
/* A line-marked NOP before a simple return shared by a bare handler's continuation. */
bool py_k80_return_tail_marker(py_source *, py_code *, const py_try_region *, uint32_t);
/* A raw value return immediately following its protected call evaluation. */
bool py_k80_return_end(py_source *, py_code *, uint32_t, uint32_t);
/* Ordinary conditional continuations outside every active protected region. */
bool py_k80_plain_candidate(const py_code *);
bool py_k80_plain_tail(py_source *, py_code *, uint32_t, uint32_t, const py_loop *);
/* Recover a protected, duplicated conditional-call return continuation. */
int py_k80_value_tail(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
/* Round 2: a deferred shared suffix of a nested try that ends an else suite. */
bool py_k80_else_tail(py_source *, const py_code *, const py_code *, uint32_t, uint32_t, uint32_t, uint32_t *, uint32_t *, uint32_t *);
/* Round 2: an if statement ending its range forwards an arm's deferred suffix. */
void py_k80_branch_deferred(py_source *, py_code *, const py_code *, const py_code *, uint32_t, uint32_t);
/* Round 2: a 3.10/3.11 decision's later false-edge copy of the arm's terminal exit. */
uint32_t py_k80_crossed_exit(py_source *, py_code *, uint32_t, uint32_t);
/* Round 2: a bare return inside a with suite left as an empty if arm. */
int py_k80_with_return_arm(py_source *, py_code *, py_code *, size_t, uint32_t, uint32_t, py_loop *, unsigned);
/* Round 2: a 3.10 with-exit copy has exactly one entering edge. */
bool py_k80_legacy_exit_entries(py_source *, py_code *);
#endif
