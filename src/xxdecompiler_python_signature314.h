/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_SIGNATURE314_H
#define XXDECOMPILER_PYTHON_SIGNATURE314_H
#include "xxdecompiler_python_source.h"

/* A detached body can retain a separately proven annotation creation site.
 * Return 0 when unrelated, 1 when printed/skipped, -1 on a declined attempt. */
int py314_detached_signature(py_source *, xdc_writer *, size_t, unsigned);
bool py314_annotation_published(const py_source *, const py_code *);
/* Exact function-helper interface, format guard and ordinary value tests. */
bool py314_annotation_input(py_source *, py_code *);
/* Preserve the canonical text of a proved future-annotation string. */
py_expr *py314_future_annotation(const py_source *, py_expr *);
#endif
