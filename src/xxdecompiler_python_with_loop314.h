/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_WITH_LOOP314_H
#define XXDECOMPILER_PYTHON_WITH_LOOP314_H
#include "xxdecompiler_python_cleanup.h"
bool py314_with_loop_prepare(py_source *s, py_code *c, struct py_cleanup_region *r, uint32_t normal, uint32_t suppressed);
bool py314_with_loop_finish(py_source *s, py_code *c, struct py_cleanup_region *r, py_stmt *st, const py_loop *loop, uint32_t end);
int py314_top_while(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *parent, unsigned depth, uint32_t *after);
#endif
