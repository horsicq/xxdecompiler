/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_TYPES_H
#define XXDECOMPILER_PSEUDOC_TYPES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint32_t xdc_type_id;
#define XDC_TYPE_NONE UINT32_MAX
#define XDC_TYPE_OFFSET_AUTO UINT64_MAX
typedef enum xdc_type_kind {
    XDC_TYPE_VOID,
    XDC_TYPE_BOOL,
    XDC_TYPE_INTEGER,
    XDC_TYPE_FLOAT,
    XDC_TYPE_POINTER,
    XDC_TYPE_ARRAY,
    XDC_TYPE_STRUCT,
    XDC_TYPE_UNION,
    XDC_TYPE_ENUM,
    XDC_TYPE_FUNCTION,
    XDC_TYPE_ALIAS
} xdc_type_kind;
typedef enum xdc_float_format {
    XDC_FLOAT_NONE,
    XDC_FLOAT_BINARY16,
    XDC_FLOAT_BINARY32,
    XDC_FLOAT_BINARY64,
    XDC_FLOAT_X87_80,
    XDC_FLOAT_BINARY128
} xdc_float_format;
typedef struct xdc_type_target {
    unsigned pointer_bytes, pointer_alignment;
    bool little_endian;
    uint64_t max_object_size;
    unsigned max_alignment;
} xdc_type_target;
/* Input descriptors are copied. Explicit field alignment raises the alignment
 * after the aggregate pack cap, matching packed+aligned field semantics.
 * Explicit offsets must satisfy that alignment and cannot overlap in structs;
 * union fields always start at zero. Bitfields/flexible arrays are unsupported. */
typedef struct xdc_type_field {
    const char *name;
    xdc_type_id type;
    uint64_t offset;
    unsigned alignment;
    unsigned bit_width;  /* Nonzero for a bitfield. */
    unsigned bit_offset; /* Layout output: bit inside the unit at offset. */
} xdc_type_field;
typedef struct xdc_type_record_layout {
    unsigned pack;      /* 0: natural alignment; otherwise power-of-two cap. */
    unsigned alignment; /* 0: inferred; otherwise raises record alignment. */
    uint64_t size;      /* 0: inferred; otherwise explicit aligned tail size. */
} xdc_type_record_layout;
typedef struct xdc_type_enumerator {
    const char *name;
    uint64_t value; /* Canonical underlying-width bit pattern, not host long. */
} xdc_type_enumerator;
typedef struct xdc_type_node {
    xdc_type_kind kind;
    char *name; /* Owned optional identity; identities are never flattened. */
    unsigned value_bits;
    bool is_signed, defined, sized;
    xdc_float_format float_format;
    uint64_t size;
    unsigned alignment;
    xdc_type_id element; /* Pointee, array element, enum base, alias or result. */
    uint64_t count;
    xdc_type_field *fields; /* Owned names; final offsets/effective alignments. */
    size_t field_count;
    xdc_type_enumerator *enumerators;
    size_t enumerator_count;
    xdc_type_id *parameters;
    size_t parameter_count;
    bool variadic;
    xdc_type_record_layout record;
    unsigned char layout_state;
    /* POINTER only: a relative pointer (Ghidra "pointer setting"): it points
     * relative_offset bytes into its element record, the parent. */
    bool relative;
    uint64_t relative_offset;
} xdc_type_node;
typedef struct xdc_type_graph {
    xdc_type_target target;
    xdc_type_node *nodes;
    size_t count, capacity, type_limit, member_limit, members;
    bool finalized;
    const char *error; /* Sticky static diagnostic. No partial success. */
} xdc_type_graph;

bool xdc_type_graph_init(xdc_type_graph *, xdc_type_target, size_t type_limit, size_t member_limit);
void xdc_type_graph_free(xdc_type_graph *);
xdc_type_id xdc_type_void(xdc_type_graph *, const char *name);
/* Explicit target storage/alignment; no host sizeof or long-double assumption.
 * Integer value widths are 1..64. Bool has one value bit; storage is explicit.
 * Float value width comes from format and may be smaller than storage (x87). */
xdc_type_id xdc_type_scalar(xdc_type_graph *, xdc_type_kind, const char *name, unsigned value_bits, bool is_signed, uint64_t bytes, unsigned alignment, xdc_float_format);
xdc_type_id xdc_type_pointer(xdc_type_graph *, const char *name, xdc_type_id pointee);
/* A named pointer to offset bytes inside the parent record. */
xdc_type_id xdc_type_relative_pointer(xdc_type_graph *, const char *name, xdc_type_id parent, uint64_t offset);
xdc_type_id xdc_type_array(xdc_type_graph *, const char *name, xdc_type_id element, uint64_t count);
xdc_type_id xdc_type_alias(xdc_type_graph *, const char *name, xdc_type_id);
/* Forward declarations enable recursive pointers. An undeclared-size record
 * may remain incomplete, but cannot be used by value in a complete object. */
xdc_type_id xdc_type_declare_record(xdc_type_graph *, xdc_type_kind, const char *name);
bool xdc_type_define_record(xdc_type_graph *, xdc_type_id, const xdc_type_field *, size_t, xdc_type_record_layout);
xdc_type_id xdc_type_enum(xdc_type_graph *, const char *name, xdc_type_id underlying, const xdc_type_enumerator *, size_t count);
xdc_type_id xdc_type_function(xdc_type_graph *, const char *name, xdc_type_id result, const xdc_type_id *parameters, size_t count, bool variadic);
/* Checked by-value layout DFS; pointers stop size recursion. Function types
 * preserve ABI-neutral signatures and have no object size. */
bool xdc_type_finalize(xdc_type_graph *, size_t work_limit);
const xdc_type_node *xdc_type_get(const xdc_type_graph *, xdc_type_id);
xdc_type_id xdc_type_find(const xdc_type_graph *, const char *identity);
/* Alias resolution preserves identity in the graph; returns NONE for cycles. */
xdc_type_id xdc_type_unalias(const xdc_type_graph *, xdc_type_id);
#endif
