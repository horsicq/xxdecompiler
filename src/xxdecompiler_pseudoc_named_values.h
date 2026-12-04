/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_NAMED_VALUES_H
#define XXDECOMPILER_PSEUDOC_NAMED_VALUES_H
#include "xxdecompiler_pseudoc_stack.h"
#include "xxdecompiler_pseudoc_values.h"
typedef struct xdc_named_value_identity {
    xdc_ir_id load;
    xdc_value_identity identity;
    unsigned width_bits;
} xdc_named_value_identity;
/* Immutable pre-lowering graph. The caller must independently verify that the
 * queried PC is one plain x64 MOV register64, memory64 instruction, whose whole
 * reachable graph contains exactly one LOAD at that PC. The resolver checks
 * the latter again. This is the bounded early private-storage refinement
 * stage: all overlapping stack read/write boundaries define the partitions;
 * the admitted partition is exactly 4+4, and each part must have complete
 * contiguous stored-byte provenance. A PIECE joins these parts, followed by
 * the original MOV's COPY. Other partitions remain unsupported because the
 * heritage refinement cleanup can change their early operation identities.
 * No hash bit chooses
 * a partition, source, operation, or graph edge. Only method0 attached PIECE
 * outputs are admitted. Other operations/neighborhoods are not claimed.
 * Call before private_lower. The returned LOAD ID/origin must survive as the
 * same BYTE_JOIN before it may be supplied to the named-root renderer. */
bool xdc_named_value_resolve(const xdc_ir_graph *, const xdc_stack_proof *, const xdc_memory_binding *, size_t, uint64_t address, uint64_t hash,
                             xdc_named_value_identity *, const char **error);
#endif
