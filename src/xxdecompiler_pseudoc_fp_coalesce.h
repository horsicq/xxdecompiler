/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_FP_COALESCE_H
#define XXDECOMPILER_PSEUDOC_FP_COALESCE_H
#include "xxdecompiler_pseudoc_ast.h"
/* Optional source-storage coalescing; graph operations and effects are intact.
 * Only acyclic graphs and identity groups for candidates are considered.
 * A FLOAT-backed PHI can share a same-format incoming FP operation's local
 * after complete AST-use liveness proves noninterference. New representatives
 * are PHIs, selected in stable node order. Integer-backed executable PHIs do
 * not participate. All arrays are node_count sized; groups is mutable.
 * At most128 candidates/8192 blocks and default1M work. Bounds/allocation
 * refusal is a successful no-op before mutation; invalid input or AST/flow
 * errors fail. Existing AST/flow objects must belong to this immutable graph. */
bool xdc_fp_coalesce(const xdc_ir_graph *, xdc_ast *, xdc_flow *, const unsigned char *needed, const xdc_ir_type *locals, xdc_ir_id *groups, size_t work_limit,
                     const char **error);
#endif
