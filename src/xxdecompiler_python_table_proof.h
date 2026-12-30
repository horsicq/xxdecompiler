/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_TABLE_PROOF_H
#define XDC_PYTHON_TABLE_PROOF_H
#include "xxdecompiler_python_source.h"
/* Compiler exception-stack and table-boundary checks on the complete input
 * view, including handler-side entries omitted by protocol graph views. */
bool py_table_proof(py_source *, py_code *);
/* Record the protected source node without adding state to recursive code
 * views. A merged finally retains the inner try's own handler identity. */
bool py_table_region_try(py_source *, const py_code *, const py_stmt *, const struct py_try_region *, const struct py_cleanup_region *);
typedef struct py_table_star_layout
{
    uint32_t first, end, dispatch, cleanup, after, depth, pop, alternate;
} py_table_star_layout;
bool py_table_region_star(py_source *, const py_code *, const py_stmt *, const py_table_star_layout *);
bool py_table_region_star_handler(py_source *, const py_code *, const py_stmt *, uint32_t, uint32_t, uint32_t);
bool py_table_region_cleanup(py_source *, const py_code *, const py_stmt *, const struct py_cleanup_region *, const py_stmt *);
bool py_table_region_comprehension(py_source *, const py_code *, const py_expr *, uint32_t, uint32_t,
    uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
bool py_table_tree_proof(py_source *, py_code *);
/* Retaining an unused scalar through a conditional changes a literal return
 * into an evaluated return. That spelling must retain protection ownership. */
bool py_table_literal_bridge(py_source *, py_code *, const py_expr *);
/* K76: the plain try region recorded for a recovered statement (NULL for
 * finally/with/star records and for releases without records), and the
 * cleanup-handler block of a recorded inlined comprehension. */
const struct py_try_region *py_table_statement_try(py_source *, const py_code *, const py_stmt *);
bool py_table_comprehension_handler(py_source *, const py_code *, const py_expr *, uint32_t *handler);
#endif
