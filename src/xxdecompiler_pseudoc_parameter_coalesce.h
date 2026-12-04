/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_PARAMETER_COALESCE_H
#define XXDECOMPILER_PSEUDOC_PARAMETER_COALESCE_H
#include "xxdecompiler_pseudoc_ast.h"

/* Optional DISPLAY storage-name reuse. Each existing PHI group must already
 * have a valid noninterference proof. An incoming parameter may name the whole
 * group only when its original SSA value has no observable use after any group
 * definition, including back edges and parallel-copy right-hand sides. One
 * group at most uses each parameter. The graph and existing groups are intact.
 *
 * Arrays have node_count elements. locals describes the actual source storage;
 * groups contains canonical representative IDs. inline_load/private_stores are
 * optional renderer proofs: NULL conservatively means materialized loads/all
 * stores observable. The latter may exclude only eliminated private stores.
 * parameter_for_node is initially NONE and receives the parameter ID for EVERY
 * needed member of an accepted group, otherwise NONE. Allocation/work/size
 * refusals leave it entirely unchanged. Invalid input or AST/flow errors fail.
 *
 * Only exact-width INTEGER/FLOAT storage and typed pointers (a known pointee,
 * matching the parameter's pointer view exactly) participate; untyped pointer
 * identities and aggregate types are excluded. Integer signedness may differ
 * only with allow_integer_signedness_view: the caller must retain the original
 * parameter declaration and explicitly render signed/unsigned operations in
 * their required interpretation. This permission never changes bit width.
 * Default work limit1M; at most128 groups/parameters and8192 blocks. */
bool xdc_parameter_coalesce(const xdc_ir_graph *, xdc_ast *, xdc_flow *, const unsigned char *needed, const xdc_ir_type *locals, const xdc_ir_id *groups,
                            const unsigned char *inline_load, const unsigned char *private_stores, bool allow_integer_signedness_view, xdc_ir_id *parameter_for_node,
                            size_t work_limit, const char **error);
#endif
