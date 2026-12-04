/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_VALUES_H
#define XXDECOMPILER_PSEUDOC_VALUES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Ghidra's serialized p-code opcode numbers, not decoder instruction IDs. */
enum {
    XDC_VALUE_COPY = 1,
    XDC_VALUE_LOAD = 2,
    XDC_VALUE_STORE = 3,
    XDC_VALUE_BRANCH = 4,
    XDC_VALUE_CBRANCH = 5,
    XDC_VALUE_BRANCHIND = 6,
    XDC_VALUE_CALL = 7,
    XDC_VALUE_CALLIND = 8,
    XDC_VALUE_CALLOTHER = 9,
    XDC_VALUE_RETURN = 10,
    XDC_VALUE_INT_EQUAL = 11,
    XDC_VALUE_INT_NOTEQUAL = 12,
    XDC_VALUE_INT_SLESS = 13,
    XDC_VALUE_INT_SLESSEQUAL = 14,
    XDC_VALUE_INT_LESS = 15,
    XDC_VALUE_INT_LESSEQUAL = 16,
    XDC_VALUE_INT_ZEXT = 17,
    XDC_VALUE_INT_SEXT = 18,
    XDC_VALUE_INT_ADD = 19,
    XDC_VALUE_INT_SUB = 20,
    XDC_VALUE_INT_LEFT = 29,
    XDC_VALUE_INT_MULT = 32,
    XDC_VALUE_MULTIEQUAL = 60,
    XDC_VALUE_SUBPIECE = 63,
    XDC_VALUE_CAST = 64,
    XDC_VALUE_PTRADD = 65,
    XDC_VALUE_PTRSUB = 66
};

typedef uint32_t xdc_value_id;
#define XDC_VALUE_NONE UINT32_MAX

typedef struct xdc_value {
    unsigned size_bytes; /* 1..255; constant values currently limited to 8. */
    bool is_constant;
    uint64_t constant;            /* Unsigned bit pattern, normalized to size_bytes. */
    bool incomplete_neighborhood; /* Some defining or consuming ops are omitted. */
} xdc_value;

typedef struct xdc_value_operation {
    uint64_t address;
    uint32_t sequence; /* Unique p-code creation time; candidate order. */
    uint32_t order;    /* P-code execution order; descendant edge order. */
    unsigned opcode;
    const xdc_value_id *inputs;
    size_t input_count;
    xdc_value_id output; /* NONE for an operation without an output. */
} xdc_value_operation;

/* Immutable graph for ONE p-code analysis stage, in ONE code address space.
 * Include live operations; omit dead operations. Values on an omitted boundary
 * must set incomplete_neighborhood. Any traversal of that value then fails.
 * Distinct constant occurrences must have distinct IDs, even with equal bits.
 * complete certifies the candidate universe at the queried address: all live
 * operations with the requested translated opcode and slot are represented.
 * The lifter must establish this independently of the selector's CRC/value.
 * Unrelated instruction addresses and disconnected neighborhoods may be omitted.
 * Hashes cannot establish coverage or justify inventing graph operations.
 */
typedef struct xdc_value_graph {
    const xdc_value *values;
    size_t value_count;
    const xdc_value_operation *operations;
    size_t operation_count;
    unsigned address_bytes; /* 1..8; independent of target endianness. */
    bool complete;
} xdc_value_graph;

typedef enum xdc_value_status {
    XDC_VALUE_OK,
    XDC_VALUE_NOT_FOUND,
    XDC_VALUE_INCOMPLETE_GRAPH,
    XDC_VALUE_INVALID_GRAPH,
    XDC_VALUE_UNSUPPORTED_HASH,
    XDC_VALUE_RESOURCE_LIMIT
} xdc_value_status;

typedef struct xdc_value_identity {
    xdc_value_id value;
    xdc_value_id operation;
    int input_slot; /* -1 denotes operation output. */
    uint64_t address;
    uint64_t hash; /* Calculated neighborhood hash; no collision fields. */
} xdc_value_identity;

/* Methods 0..3 hash varnodes. Methods 4..6 identify operations and are rejected.
 * Failed calls clear result; no result from an earlier attempt survives. */
xdc_value_status xdc_value_hash(const xdc_value_graph *, xdc_value_id, unsigned method, xdc_value_identity *result);
xdc_value_status xdc_value_resolve(const xdc_value_graph *, uint64_t address, uint64_t hash, xdc_value_identity *result);

#endif
