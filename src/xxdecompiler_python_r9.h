/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_R9_H
#define XDC_PYTHON_R9_H
#include "xxdecompiler_python_source.h"
/* Refuse source trees whose compiler spelling changes an input fact. */
bool py_r9_tree(py_source *, py_code *);
/* Check a call after the printer has selected any detached binding spelling. */
bool py_r9_call(py_source *, py_code *, const py_expr *);
/* I13: a 3.6-3.11 expression statement whose string constant load is kept
 * (LOAD_CONST, POP_TOP): only a placeholder-free f-string has that spelling. */
bool py_r9_retained_string(py_source *, const py_code *, const py_stmt *);
/* Recovery cannot consume region facts when graph preparation failed. */
bool py_r9_graph(py_code *);
#endif
