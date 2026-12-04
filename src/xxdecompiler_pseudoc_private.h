/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_PRIVATE_H
#define XXDECOMPILER_PSEUDOC_PRIVATE_H
#include "xxdecompiler_pseudoc_stack.h"
/* A promoted exact stack slot. value retains the original LOAD ID/origin
 * and becomes a scalar PHI. stores[i] identifies its exact last full-width
 * writer on predecessor i; NONE marks only an unreachable predecessor. No
 * source-language name or type is inferred from an arbitrary return value. */
typedef struct xdc_private_phi_slot {
    xdc_ir_id value, root;
    uint64_t offset;
    unsigned bits;
    xdc_ir_id *stores; /* Owned; order matches the PHI inputs/predecessors. */
    size_t incoming_count;
} xdc_private_phi_slot;
typedef struct xdc_private_lowering {
    unsigned char *private_store; /* Owned node-indexed rendering suppression. */
    size_t node_count, loads_lowered;
    bool stack_escaped;
    const char *error;
    xdc_private_phi_slot *phis; /* Owned, exact surviving slot identities. */
    size_t phi_count;
} xdc_private_lowering;
/* Consume an independently established stack proof for this immutable graph.
 * All memory/alias/forwarding queries and allocations finish before mutation.
 * Proven private LOADs become COPY, EXTRACT, BYTE_JOIN, CONSTANT, or an exact
 * own-entry-memory-join PHI, with stable IDs and
 * origins. STORE memory versions are retained. Suppression requires an
 * unescaped allocated frame and no remaining possibly aliasing load; volatile
 * effects remain observable. Scalar facts are rebuilt after lowering, including
 * formerly fully-defined loads of undefined saved ABI values. On any failure
 * the caller must discard the whole graph/output; result arrays are cleared.
 * Existing stack/flow/memory proof objects must not be queried after mutation. */
bool xdc_private_lower(xdc_ir_graph *, const xdc_stack_proof *, const xdc_memory_binding *, size_t, xdc_private_lowering *);
/* Optional borrowed node_count-byte mask. Nonzero entries must select reachable
 * private LOADs whose complete scalar bits are independently proven initialized;
 * the mask supplies no definedness/alias promise. Those nodes retain their LOAD
 * operation, ID and origin. Private STOREs are suppressed only when disjoint from
 * EVERY remaining possibly aliasing read, including retained loads. Undefined
 * ABI saves may still be forwarded normally when not selected by the mask.
 * Invalid masks or unproven retained values fail before graph mutation. */
bool xdc_private_lower_retaining(xdc_ir_graph *, const xdc_stack_proof *, const xdc_memory_binding *, size_t, const unsigned char *retain_loads, xdc_private_lowering *);
void xdc_private_lowering_free(xdc_private_lowering *);
#endif
