/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_SOURCE_SMALL8_H
#define XXDECOMPILER_SOURCE_SMALL8_H
#include "xxdecompiler_source_machine.h"
#include "xxdecompiler_pseudoc_avr.h"
#include "xxdecompiler_pseudoc_z80sdcc.h"
#include "xxdecompiler_pseudoc_m65cc.h"
#include "xxdecompiler_pseudoc_s51.h"

/* The 8-bit processors whose C compilers have modes: AVR (GCC), Z80 and 8051
 * (SDCC), 6502 (cc65). Each goes through the x86-32 source pipeline as the
 * 8080 does; xdc_source_machine.kind is XDC_SOURCE_MACHINE_SMALL8 and .small8
 * points at this record. */
enum { XDC_SMALL8_AVR = 1, XDC_SMALL8_Z80, XDC_SMALL8_M65, XDC_SMALL8_S51 };
typedef struct xdc_small8_machine {
    unsigned cpu; /* XDC_SMALL8_* */
    xdc_avr_image avr; /* AVR: program memory. */
    xdc_zs_image zs;   /* Z80: the 64 KB. */
    xdc_m65_program m65; /* 6502: the 64 KB, the runtime's zero page and the C functions. */
    xdc_s51_image s51;   /* 8051: the program (its __code). */
} xdc_small8_machine;
/* A function of one of these families. */
xxdecompiler_status xdc_source_small8_decompile(const xxdecompiler_source_function *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_source_avr_decompile(const xxdecompiler_source_function *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_source_z80sdcc_decompile(const xxdecompiler_source_function *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_source_m65cc_decompile(const xxdecompiler_source_function *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_source_s51_decompile(const xxdecompiler_source_function *, const xxdecompiler_options *, xxdecompiler_result *);
/* The parts of xdc_source_machine_* for a function whose machine is one of these. */
bool xdc_small8_own(const xxdecompiler_source_function *, xdc_x86_callee_contract *own);
bool xdc_small8_lift(const xxdecompiler_source_function *, const xdc_x64_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
uint64_t xdc_small8_preserved(const xxdecompiler_source_function *);
const char *const *xdc_small8_registers(const xxdecompiler_source_function *, size_t *count);
#endif
