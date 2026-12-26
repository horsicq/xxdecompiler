/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ARM32_C_H
#define XXDECOMPILER_PSEUDOC_ARM32_C_H
#include "xxdecompiler_pseudoc_arm32.h"
#include "xxdecompiler_pseudoc_arm32_code.h"

/* The lowering of 32-bit ARM code a C compiler made: both instruction sets,
 * the floating point registers, the runtime's helpers, switches and calls
 * through pointers. xdc_arm32_lift reads code nothing is known about.
 *
 * R0..LR, the flags and memory keep their XDC_A32_* numbers. */
enum {
    XDC_A32C_D0 = 21, /* D0..D31; an S register is half of one. */
    XDC_A32C_FP_STATE = 53,
    XDC_A32C_SELECTOR = 54,  /* What a switch's range check compared. */
    XDC_A32C_FP_FLAGS = 55,  /* N, Z, C, V of FPSCR. */
    XDC_A32C_COUNTED = 59,   /* What the last CLZ counted. */
    XDC_A32C_VARIABLES = 60,
    /* Places of parameters that are no variables. */
    XDC_A32C_S0 = 64,   /* S0..S15; a double is at its even one. */
    XDC_A32C_STACK = 96 /* Words from the caller's stack pointer. */
};
typedef struct xdc_arm32c_callee {
    uint32_t address;
    const char *name;
    const xdc_arm32_parameter *parameters; /* R0..R3, S0.. and STACK.. */
    size_t parameter_count;
    xdc_ir_type return_type; /* 64 bits: R1:R0. */
    uint16_t clobbered_registers;
    unsigned memory_effects;
    bool does_not_return;
    uint32_t preserved_singles; /* S registers the body is known not to change. */
} xdc_arm32c_callee;
typedef struct xdc_arm32c_input {
    const xdc_arm32_code *code;
    uint32_t address;
    size_t size;
    const xdc_arm32_parameter *parameters; /* Not those on the stack. */
    size_t parameter_count;
    const xdc_arm32c_callee *callees;
    size_t callee_count;
    const xdc_arm32c_callee *indirect_calls; /* By the address of the instruction. */
    size_t indirect_call_count;
    xdc_ir_type return_type;
    uint32_t float_arguments; /* S registers that hold arguments, by the body. */
    const xdc_arm32c_callee *call_sites; /* Direct calls of variadic callees with all they pass, by the address of the instruction. */
    size_t call_site_count;
} xdc_arm32c_input;
/* One block for every instruction, as xdc_arm64_lift_instructions. */
bool xdc_arm32c_lift(const xdc_arm32c_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
#endif
