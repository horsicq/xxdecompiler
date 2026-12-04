/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_DEF_LAYOUT_H
#define XXDECOMPILER_PYTHON_DEF_LAYOUT_H
#include "xxdecompiler_python_source.h"
/* Recovery: a NOP met while values are pending. Accepted (and recorded as
 * unclaimed) only inside a run that ends at the load of a folded tuple. */
bool py_def_layout_nop(py_source *, py_code *, uint32_t pc, uint32_t end);
/* Recovery: a def statement claims the NOP runs in front of its own folded
 * default and annotation tuples and remembers their lengths. */
bool py_def_layout_claim(py_source *, py_code *, py_expr *function);
/* Recovery: refuses the code object when a recorded NOP was not claimed. */
bool py_def_layout_closed(py_source *, const py_code *);
/* Printer: the header layout that reproduces the claimed NOP counts.
 * *out is NULL for the one-line header, else an array with one entry per
 * printed parameter (line break before it) and a final entry for a line
 * break before the closing parenthesis. False: no layout exists. */
bool py_def_layout_plan(py_source *, py_expr *function, bool lambda, const uint8_t **out, size_t *work);
#endif
