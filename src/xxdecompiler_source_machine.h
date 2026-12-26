/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_SOURCE_MACHINE_H
#define XXDECOMPILER_SOURCE_MACHINE_H
#include "xxdecompiler_pseudoc_m68k.h"
#include "xxdecompiler_pseudoc_i8080.h"
#include <xxdecompiler/xxdecompiler_source.h>

/* Processors whose functions go through the x86-32 source pipeline.
 *
 * Their lifters build the graph the x86-32 lifter builds (see
 * xxdecompiler_pseudoc_m68k.h), so the function is handed on as an x86-32
 * one with xxdecompiler_source_function.machine set, and the pipeline asks
 * here for the four things that differ: what the body says about itself, the
 * graph, the registers a function must restore, and their names. */
enum { XDC_SOURCE_MACHINE_M68K = 1, XDC_SOURCE_MACHINE_I8080 = 2, XDC_SOURCE_MACHINE_SMALL8 = 3 /* xxdecompiler_source_small8.h */ };
typedef struct xdc_source_machine {
    unsigned kind;
    unsigned abi;   /* XDC_M68K_ABI_* */
    bool cpu020;
    bool a5_known;
    uint32_t a5;
    xdc_i80_image program; /* I8080: the whole program. */
    bool frame_memory;     /* I8080: xdc_i80_input.frame_memory. */
    xdc_m68k_image image;  /* M68K: the image, when there is one. */
    const void *small8;    /* SMALL8: its xdc_small8_machine. */
} xdc_source_machine;
/* The entry: a function of family M68K or Z80. */
xxdecompiler_status xdc_source_machine_decompile(const xxdecompiler_source_function *, const xxdecompiler_options *, xxdecompiler_result *);
/* The rest take the function as the pipeline holds it (machine set). */
bool xdc_source_machine_own(const xxdecompiler_source_function *, xdc_x86_callee_contract *own);
bool xdc_source_machine_lift(const xxdecompiler_source_function *, const xdc_x64_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
uint64_t xdc_source_machine_preserved(const xxdecompiler_source_function *);
const char *const *xdc_source_machine_registers(const xxdecompiler_source_function *, size_t *count);
/* The program's memory is big-endian: the source says BE16 and BE32. */
bool xdc_source_machine_big_endian(const xxdecompiler_source_function *);
/* The 8080's part of xdc_source_machine_decompile (xxdecompiler_source_i8080.c). */
xxdecompiler_status xdc_source_i8080_decompile(const xxdecompiler_source_function *, const xxdecompiler_options *, xxdecompiler_result *);
#endif
