/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ARM64_H
#define XXDECOMPILER_PSEUDOC_ARM64_H
#include "xxdecompiler_pseudoc_graph.h"
#include <xxdecompiler/xxdecompiler.h>

/* Physical A64 storage, independent of x86's public register enumeration. */
enum {
    XDC_A64_SP = 31,
    XDC_A64_N = 32,
    XDC_A64_Z = 33,
    XDC_A64_C = 34,
    XDC_A64_V = 35,
    XDC_A64_MEMORY = 36,
    XDC_A64_V0 = 37,       /* Bits 0..63 of V0..V31. */
    XDC_A64_HIGH0 = 69,    /* Bits 64..127. */
    XDC_A64_FP_STATE = 101,
    XDC_A64_SELECTOR = 102, /* What a switch's guard compared. */
    XDC_A64_VARIABLES = 103,
    XDC_A64_STACK = 128 /* No variable: a callee's argument in the 8 bytes at SP + 8n. */
};
typedef struct xdc_arm64_parameter {
    unsigned reg; /* X0..X30, or XDC_A64_V0 + n for a floating value. Narrow scalar parameters define only their low bits. */
    xdc_ir_type type;
    const char *name;
} xdc_arm64_parameter;
struct xdc_summary;
typedef struct xdc_arm64_callee {
    uint64_t address;
    const char *name;
    const xdc_arm64_parameter *parameters;
    size_t parameter_count;
    xdc_ir_type return_type;      /* bits=0 means void, not an inferred signature. */
    uint32_t clobbered_registers; /* Physical X register mask; SP cannot be clobbered. */
    unsigned memory_effects;
    bool does_not_return;
    const struct xdc_summary *summary; /* Checked owned body proof, borrowed. */
    uint32_t preserved_vectors; /* V registers the body is known not to change. */
    bool upper_zero; /* A 32-bit result leaves the upper half of X0 zero. */
    bool imported;   /* A function of another file. */
} xdc_arm64_callee;
typedef enum xdc_arm64_flow_kind {
    XDC_A64_CALL_RETURN = 1
} xdc_arm64_flow_kind;
typedef struct xdc_arm64_flow_override {
    uint64_t address;
    xdc_arm64_flow_kind kind;
    bool optional; /* Says nothing about a jump that is not reached. */
} xdc_arm64_flow_override;
typedef struct xdc_arm64_input {
    const uint8_t *code;
    const uint8_t *code_valid;
    size_t code_size;
    uint64_t address;
    const xdc_arm64_parameter *parameters;
    size_t parameter_count;
    const xdc_arm64_callee *callees;
    size_t callee_count;
    const xdc_arm64_flow_override *flow_overrides;
    size_t flow_override_count;
    xdc_ir_type return_type; /* bits=0 means a declared void return. */
    /* Prototypes of indirect call sites: the callee's address is the BLR's own
     * address and its name is unused, as on x64. The call keeps its computed
     * target as its last input. A BLR with no prototype here is refused, so a
     * call that passes arguments is never printed as one that passes none.
     * Last in this struct so the positional initialisers that build it are
     * unaffected; they leave these zero. */
    const xdc_arm64_callee *indirect_calls;
    size_t indirect_call_count; /* At most 64. */
    /* The function was compiled from C: a quotient is written as a division,
     * whose zero divisor C leaves undefined (the instruction gives zero). */
    bool c_division;
    /* The whole image and its constants, for switch tables; may be absent. */
    const struct xdc_arm64_code *image;
    /* Direct calls of variadic callees with every argument they pass, by the
     * address of the instruction: each a copy of its callee's record. */
    const xdc_arm64_callee *call_sites;
    size_t call_site_count;
    /* BLR and BR instructions whose destination is known: address, target. */
    const uint64_t (*direct_sites)[2];
    size_t direct_site_count;
    bool packed_stack; /* Darwin: stack arguments use natural size and alignment. */
} xdc_arm64_input;

/* Decode reachable instructions, validate targets and overrides, then lift to
 * the common graph. Unknown calls remain explicit UNKNOWN effect nodes, never
 * invented prototypes. The caller owns/frees graph even after failure and runs
 * shared finalize/analyze/render passes after a successful lift. */
bool xdc_arm64_lift(const xdc_arm64_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *diagnostic);
/* Same semantics, with a separate atomic-instruction block for every reachable
 * instruction. Used by stack-allocation proof so writeback lifetimes cannot be
 * confused with unrelated earlier/later instructions in a basic block. */
bool xdc_arm64_lift_instructions(const xdc_arm64_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *diagnostic);
#endif
