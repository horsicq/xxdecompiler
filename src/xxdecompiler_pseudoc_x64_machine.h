/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_X64_MACHINE_H
#define XXDECOMPILER_PSEUDOC_X64_MACHINE_H
#include "xxdecompiler_pseudoc_x64.h"

/* Ordinary source variables0..38 retain their existing meanings. Runner-only
 * high halves and full RFLAGS make all architectural storage explicit. */
enum {
    XDC_X64_MACHINE_XMM_HIGH0 = 39,
    XDC_X64_MACHINE_RFLAGS = 55,
    XDC_X64_MACHINE_VARIABLES = 56
};
typedef struct xdc_x64_machine_state {
    xdc_ir_id gpr[16], xmm_low[16], xmm_high[16];
    xdc_ir_id rflags, memory, fp_state;
} xdc_x64_machine_state;
typedef struct xdc_x64_machine_step {
    uint64_t address, next_address;
    uint32_t block;
    size_t node_begin, node_end; /* Instruction nodes; block PHIs precede begin. */
    xdc_x64_machine_state before, after;
    bool returns; /* Explicit runtime near-RET transfer, never an ABI return. */
} xdc_x64_machine_step;
typedef struct xdc_x64_machine_program {
    const xdc_ir_graph *graph; /* Borrowed, must stay immutable while consumed. */
    xdc_x64_machine_state entry;
    xdc_x64_machine_step *steps; /* Owned, instruction order. */
    size_t step_count;
} xdc_x64_machine_program;
typedef struct xdc_x64_machine_input {
    const uint8_t *code, *code_valid;
    size_t code_size;
    uint64_t address;
} xdc_x64_machine_input;

/* Produces a finalized/analyzed graph and a distinct machine program. Entry
 * GPR/RFLAGS/full-XMM bits are defined context values; SP is an INTEGER64
 * input, never private STACK_ADDRESS. No signature, frame, readonly load or
 * ABI return inference is performed. Every memory/FP event remains present.
 * Only one straight-line path through the first unprefixed near RET is
 * supported. Each step's outputs commit only after all that instruction's
 * helpers succeed. RET has an explicit descriptor and a graph NORETURN sink:
 * consume this program only with the machine emitter, not the ABI printer.
 * Context inputs use reserved internal PARAMETER names, not source arguments.
 * Caller owns graph even on failure; free program with the helper below.
 * Runtime code integrity, memory faults, MXCSR and RET transfer are mandatory
 * execution-envelope contracts, not guarantees supplied by this lifter. */
bool xdc_x64_machine_lift(const xdc_x64_machine_input *, const xxdecompiler_options *, xdc_ir_graph *, xdc_x64_machine_program *, xxdecompiler_result *);
void xdc_x64_machine_program_free(xdc_x64_machine_program *);
#endif
