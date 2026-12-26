/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_MEMORY_H
#define XXDECOMPILER_PSEUDOC_MEMORY_H
#include "xxdecompiler_pseudoc_graph.h"

/* Borrowed object contracts. Offsets are modular address-width integers. An
 * entry-defined object supplies valid runtime bytes, never constant bytes.
 * Two DIFFERENT objects are disjoint only when both have the SAME nonzero
 * disjoint_group. Distinct parameter/value identifiers alone imply nothing.
 * disjoint_from_private is a separate, explicit caller contract. */
typedef struct xdc_memory_binding {
    xdc_ir_id base;
    uint64_t offset, size;
    bool entry_defined;
    uint32_t disjoint_group;
    bool disjoint_from_private;
} xdc_memory_binding;
/* An independently proven allocation, relative to incoming STACK_ADDRESS.
 * The caller must prove that this interval is exclusively owned by this frame
 * at every memory version/call examined by this context. Merely observing a
 * store below incoming SP does not establish allocation or call preservation. */
typedef struct xdc_memory_frame {
    xdc_ir_id base;
    uint64_t offset, size;
} xdc_memory_frame;
typedef enum xdc_memory_address_kind {
    XDC_MEMORY_UNKNOWN,
    XDC_MEMORY_STACK_RELATIVE,
    XDC_MEMORY_BOUND_OBJECT,
    XDC_MEMORY_ABSOLUTE
} xdc_memory_address_kind;
typedef struct xdc_memory_address {
    xdc_memory_address_kind kind;
    unsigned bits;
    xdc_ir_id base; /* STACK_ADDRESS root; binding base; NONE for absolute. */
    size_t binding; /* SIZE_MAX except BOUND_OBJECT. */
    uint64_t offset;
} xdc_memory_address;
typedef struct xdc_memory_byte_source {
    xdc_ir_id source; /* NONE unless identical provenance reaches every path. */
    unsigned byte_offset;
} xdc_memory_byte_source;
typedef struct xdc_memory_proof {
    xdc_memory_address address;
    xdc_pc_bitvector facts; /* Little-endian scalar bits of the first eight bytes at most. */
    unsigned written_bytes; /* Bit i: a STORE reaches byte i on every path. */
    bool initialized;       /* Every requested bit is defined. */
    bool entry_bound;       /* Entire request lies in an external binding. */
    bool private_frame;     /* Entire request lies in a proven frame interval. */
    bool stack_escaped;     /* Function-wide conservative escape proof. */
    xdc_ir_id forwarded_value;
    unsigned forwarded_bit_offset;
    /* Saved incoming SSA source, including undefined ABI bits. The load may
     * select only a slice: complete restoration additionally requires offset
     * zero and a load width equal to the source width. This does NOT imply
     * initialized source-language data. */
    xdc_ir_id saved_entry_value;
    /* Per requested output byte, preserving stored SSA identity even when
     * several stores contribute. This does not promise initializedness or
     * dominance. Consumers must prove every selected source is available. */
    xdc_memory_byte_source bytes[16]; /* Up to 16-byte (x87 extended) accesses. */
} xdc_memory_proof;
typedef struct xdc_memory {
    const xdc_ir_graph *graph;
    const xdc_memory_binding *bindings;
    size_t binding_count, work_limit;
    const xdc_memory_frame *frames;
    size_t frame_count;
    bool stack_escaped;
    uint64_t exposed_objects; /* Graph objects whose base address reaches a call. */
    bool frame_exposed;       /* C object model: a frame address reached a call; all
                               * allocated frame bytes may change there, while the
                               * return continuation above the frame stays private. */
    const char *error;        /* Sticky error; exhaustion never returns partial facts. */
    struct xdc_memory_cache *cache; /* Owned: answers already given, and storage queries reuse. NULL after a failed init. */
} xdc_memory;

/* Graph must be finalized and analyzed, and remain immutable for this object.
 * Object/frame contracts are borrowed and must remain immutable as well.
 * Zero work_limit selects a bounded default. init() supplies no private frame
 * contract; use init_with_frames() to preserve allocated spills across calls. */
bool xdc_memory_init(xdc_memory *, const xdc_ir_graph *, const xdc_memory_binding *, size_t count, size_t work_limit);
bool xdc_memory_init_with_frames(xdc_memory *, const xdc_ir_graph *, const xdc_memory_binding *, size_t binding_count, const xdc_memory_frame *, size_t frame_count,
                                 size_t work_limit);
void xdc_memory_free(xdc_memory *);
bool xdc_memory_resolve_address(xdc_memory *, xdc_ir_id, xdc_memory_address *);
/* True when a call may observe these bytes: an exposed declared object, or
 * any allocated frame byte once an unbounded frame address reached a call. */
bool xdc_memory_exposed(const xdc_memory *, xdc_memory_address, unsigned bytes);
/* Conservative stack provenance: false only when no path can derive value
 * from the STACK_ADDRESS root, including through loads of saved addresses. */
bool xdc_memory_may_be_stack(xdc_memory *, xdc_ir_id, bool *result);
/* C object model only: true when value addresses the frame object containing
 * anchor (frame address plus integer index terms; frame-allocated anchor). */
bool xdc_memory_frame_anchor(xdc_memory *, xdc_ir_id value, xdc_memory_address *anchor);
/* Whether an address is one another function made or memory held, moved by
 * integers perhaps: under the C object model it designates an object, so
 * nothing written through it reaches the return address. An address this
 * function computes from its own stack pointer is none. */
bool xdc_memory_foreign_pointer(xdc_memory *, xdc_ir_id value);
/* Address as frame root + constant + integer terms (through exactly forwarded
 * loads): the constant part as anchor and the gcd of term coefficients. */
bool xdc_memory_address_stride(xdc_memory *, xdc_ir_id value, xdc_memory_address *anchor, uint64_t *stride);
/* Unknown/uninitialized is a successful query with empty facts. Invalid
 * graphs/contracts, allocation failures and exhausted resources return false,
 * clear the output and set error. Query ranges are 1..8 bytes. */
bool xdc_memory_range(xdc_memory *, xdc_ir_id memory, xdc_ir_id address, unsigned bytes, xdc_memory_proof *);
bool xdc_memory_load(xdc_memory *, xdc_ir_id load, xdc_memory_proof *);
/* Revalidates LOAD dependencies rather than trusting generic scalar LOAD facts.
 * Recursive memory/scalar cycles are conservatively unknown. */
bool xdc_memory_value_facts(xdc_memory *, xdc_ir_id, xdc_pc_bitvector *);
#endif
