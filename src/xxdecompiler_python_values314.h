/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_VALUES314_H
#define XXDECOMPILER_PYTHON_VALUES314_H
#include "xxdecompiler_python_source.h"
/* Ordinary original-input admission for the new value proofs. */
bool py314_value_input(py_source *, py_code *);
/* In 3.14 an explicit not keeps the identity/member opcode in a test. */
bool py314_inverted_test(py_source *, py_code *, uint32_t, const py_expr *);
/* Preserve the owned copied-raise input contract before older tail probes. */
bool py314_value_preflight(py_source *, py_code *, uint32_t);
/* A positive result leaves the lifted value and its unchanged live prefix. */
int py314_mixed_value(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
/* A mixed forward decision followed by one ordinary top-tested backedge. */
int py314_decision_while(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr *, py_loop *, unsigned, uint32_t *);
#endif
