/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ARM32_H
#define XXDECOMPILER_PSEUDOC_ARM32_H
#include "xxdecompiler_pseudoc_graph.h"
#include <xxdecompiler/xxdecompiler.h>

enum {
    XDC_A32_SP = 13,
    XDC_A32_LR = 14,
    XDC_A32_PC = 15,
    XDC_A32_N = 16,
    XDC_A32_Z = 17,
    XDC_A32_C = 18,
    XDC_A32_V = 19,
    XDC_A32_MEMORY = 20,
    XDC_A32_VARIABLES = 21
};
typedef struct xdc_arm32_parameter {
    unsigned reg; /* Physical R0..R12 or R14; never an x86 register ID. */
    xdc_ir_type type;
    const char *name;
} xdc_arm32_parameter;
typedef struct xdc_arm32_callee {
    uint32_t address;
    const char *name;
    const xdc_arm32_parameter *parameters;
    size_t parameter_count;
    xdc_ir_type return_type;
    uint16_t clobbered_registers;
    unsigned memory_effects;
    bool does_not_return;
} xdc_arm32_callee;
typedef struct xdc_arm32_input {
    const uint8_t *code, *code_valid;
    size_t code_size;
    uint32_t address;
    unsigned mode; /* XXDECOMPILER_ARM_32 or XXDECOMPILER_ARM_THUMB; little endian. */
    const xdc_arm32_parameter *parameters;
    size_t parameter_count;
    const xdc_arm32_callee *callees;
    size_t callee_count;
    xdc_ir_type return_type; /* bits=0 means explicitly void. */
} xdc_arm32_input;

/* IT state is derived along reachable instruction paths. Conflicting contexts,
 * invalid control flow into a Thumb halfword, and unresolved indirect transfers
 * fail explicitly. Predicated effects are gated by CFG edges. Synthetic blocks
 * use bit32 of their address; node origins retain the actual 32-bit PC.
 * Caller owns graph even on failure and performs shared finalization/analysis. */
bool xdc_arm32_lift(const xdc_arm32_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
#endif
