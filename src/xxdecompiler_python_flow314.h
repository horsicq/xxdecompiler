/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_FLOW314_H
#define XXDECOMPILER_PYTHON_FLOW314_H
#include "xxdecompiler_python_source.h"
typedef struct py314_value_join
{
    struct py314_value_join *next;
    uint32_t identity, first, copy;
} py314_value_join;
/* Release admission for existing unprotected expression/decision proofs.
 * All raw Boolean producers are checked before any private graph view. */
bool py314_unprotected_input(py_source *, py_code *);
bool py314_positive_pair(py_source *, py_code *, uint32_t, const py_expr *);
int py314_while_or(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr *, py_loop *, unsigned, uint32_t *);
/* Preserve the pre-duplication join proved by py_plain_value_tail. */
bool py314_value_join_record(py_source *, py_code *, const py_expr *, uint32_t, uint32_t, uint32_t);
bool py314_read_lines(py_source *, py_code *);
/* A detached body inside a printed module retains that module's real import. */
bool py314_live_import(py_source *, py_code *, const py_expr *);
bool py314_neutral_anchor(py_source *, py_code *, const py_expr *);
#endif
