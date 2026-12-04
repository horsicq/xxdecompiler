/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_R4_H
#define XDC_PYTHON_R4_H
#include "xxdecompiler_python_source.h"
/* Private input and source-site checks for the R4 counterexamples. */
bool py_r4_locals(py_source *, py_code *);
bool py_r4_cleanup(py_source *, py_code *);
bool py_r4_decisions(py_source *, py_code *);
bool py_r4_tables(py_source *, const py_code *);
#endif
