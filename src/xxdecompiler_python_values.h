/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_VALUES_H
#define XDC_PYTHON_VALUES_H
#include "xxdecompiler_python_source.h"
/* PS_IF: its recovered terminal arm retains explicit None returns. */
#define PY_VALUES_EXPLICIT_RETURN 2u
#define PY_VALUES_ENTRY UINT32_C(0x20000000)
_Static_assert(PY_VALUES_ENTRY != UINT32_C(0x40000000), "value and allocation statement flags differ");
/* Factor identical compiler return continuations in a forward value graph.
 * Zero preserves the existing recovery; negative refuses an admitted shape. */
int py_values_tail(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
/* A value after a terminal statement has no incoming edge to its interior. */
bool py_values_entry(py_source *, py_code *, py_stmt *, uint32_t, uint32_t, uint32_t);
bool py_values_finish(py_source *, py_code *);
/* Reduce compound predicates only while recovering a proven value graph. */
int py_values_condition(py_source *, py_code *, size_t, uint32_t, uint32_t,
    uint32_t *, uint32_t *, py_expr **, py_loop *, unsigned);
#endif
