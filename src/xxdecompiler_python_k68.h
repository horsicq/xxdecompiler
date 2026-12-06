/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K68_H
#define XDC_PYTHON_K68_H
#include "xxdecompiler_python_compose.h"
/* Retain original handler-exit provenance for a later transactional source
 * allocation retry. This does not admit a code view or rewrite instructions. */
bool py_k68_handler_exit(py_source *, py_code *, py_handler *, const exception_handler *);
/* Recover an explicit handler exit before moving an unprotected else suite
 * outside a try. Original admission and the full source-table proof decide. */
bool py_k68_table_order(py_source *, py_code *);
/* Late folded integer/repetition operands, with an exact mathematical value
 * and complete source table visitation, on the original admitted 3.14 view. */
bool py_k68_fold_tables(py_source *, py_code *, bool (*)(py_source *, py_code *, bool, bool));
/* Independent two-phase allocation ledger for scalar fold histories. */
typedef struct py_k68_pool py_k68_pool;
bool py_k68_pool_begin(py_source *, py_code *, const uint8_t *, py_k68_pool **);
bool py_k68_pool_record(py_k68_pool *, uint32_t, bool);
bool py_k68_pool_wrapped(py_k68_pool *, const py_expr *);
bool py_k68_pool_finish(py_k68_pool *);
/* Check 3.14 source facts that allocation retries do not prove. */
bool py_k68_source_facts(py_source *, py_code *);
#endif
