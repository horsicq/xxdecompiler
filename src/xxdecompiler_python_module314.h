/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_MODULE314_H
#define XXDECOMPILER_PYTHON_MODULE314_H
#include "xxdecompiler_python_source.h"
bool py314_module_prepare(py_source *s, py_code *c, size_t index, unsigned depth);
/* 1 consumes proven machinery, 0 leaves ordinary recovery, -1 refuses. */
int py314_module_step(py_source *s, py_code *c, uint32_t *pc, uint32_t end, size_t top);
bool py314_module_tables(const py_code *c, uint32_t *child, uint32_t *none);
#endif
