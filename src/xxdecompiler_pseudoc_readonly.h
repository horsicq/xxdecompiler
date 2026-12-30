/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_READONLY_H
#define XXDECOMPILER_PSEUDOC_READONLY_H
#include "xxdecompiler_pseudoc_graph.h"
#include <xxdecompiler/xxdecompiler.h>

/* Validate borrowed immutable target bytes independently of the host address
 * width. All regions must be nonempty, disjoint and non-wrapping. */
bool xdc_readonly_validate(const xxdecompiler_pseudoc_readonly *, size_t, unsigned address_bits, const char **error);
/* Get all ten bytes of a nonvolatile x87 load from validated immutable
 * regions. These values cannot be stored in a 64-bit IR immediate. */
bool xdc_readonly_x87(const xdc_ir_graph *, xdc_ir_id, const xxdecompiler_pseudoc_readonly *, size_t, uint8_t bytes[10]);
/* Fold complete nonvolatile little-endian LOADs with proven addresses. The
 * graph must already be finalized/analyzed. Node origins and identities stay
 * stable; folded LOADs become constants, and scalar facts are propagated again.
 * Known writes overlapping immutable bytes fail. Unknown addresses remain
 * dynamic. On failure the caller must discard the graph, including partial
 * changes; no output may be emitted from it. */
bool xdc_readonly_apply(xdc_ir_graph *, const xxdecompiler_pseudoc_readonly *, size_t, unsigned address_bits, size_t work_limit, const char **error);
typedef bool (*xdc_function_slot)(const void *context, uint64_t address, uint64_t *target);
bool xdc_readonly_apply_slots(xdc_ir_graph *, const xxdecompiler_pseudoc_readonly *, size_t, unsigned address_bits, size_t work_limit,
                              xdc_function_slot, const void *context, const char **error);
#endif
