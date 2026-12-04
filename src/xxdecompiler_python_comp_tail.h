/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_COMP_TAIL_H
#define XXDECOMPILER_PYTHON_COMP_TAIL_H
#include "xxdecompiler_python_source.h"
uint32_t py_comp_value_join(const py_code *, uint32_t, uint32_t);
int py_comp_or_filter(py_source *, py_code *, size_t, uint32_t, uint32_t,
    uint32_t, py_expr *, py_expr **, uint32_t *, unsigned);
#endif
