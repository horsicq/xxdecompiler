/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K70_H
#define XDC_PYTHON_K70_H
#include "xxdecompiler_python_legacy_cleanup.h"
bool py_k70_async_plan(py_source *, py_code *);
bool py_k70_async_only(py_source *, const py_code *);
bool py_k70_finally_first(const py_code *);
bool py_k70_lines(py_source *, py_code *);
bool py_k70_with_none_return(py_source *, const py_code *, const struct py_cleanup_region *, uint32_t, uint32_t);
bool py_k70_final_constant(py_source *, const py_code *, uint32_t, uint32_t);
bool py_k70_async(const py_norm *, const py_legacy_cleanup *);
#endif
