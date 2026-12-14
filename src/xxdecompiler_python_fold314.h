/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_FOLD314_H
#define XXDECOMPILER_PYTHON_FOLD314_H
#include "xxdecompiler_python_source.h"
bool py314_fold_prepare(py_source *s, py_code *c);
py_expr *py314_fold_load(py_source *s, py_code *c, uint32_t pc, xxbyte_python_object object);
py_expr *py314_fold_small(py_source *s, py_code *c, uint32_t pc, uint32_t value);
bool py314_module_terminal_pair(py_source *s, const py_code *c, uint32_t first, uint32_t second, uint32_t end);
#endif
