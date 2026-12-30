/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_VARIADIC_BODY_H
#define XXDECOMPILER_VARIADIC_BODY_H
#include "xxdecompiler_pseudoc_graph.h"

/* A function that itself takes "...". Where the variable arguments lie one
 * after another in memory, the body reaches them by the address of that area.
 * Here that address becomes one opaque value, SEGMENT_BASE with this
 * immediate, which the printer binds to what va_start gives. */
#define XDC_VARIADIC_AREA 2u    /* The arguments in memory. */
#define XDC_VARIADIC_GENERAL 3u /* System V x64: va_list's reg_save_area. ARM64: its __gr_top. */
#define XDC_VARIADIC_VECTORS 4u /* ARM64: va_list's __vr_top. */
typedef enum xdc_variadic_kind {
    XDC_VARIADIC_ONE_AREA, /* va_list is a pointer. */
    XDC_VARIADIC_X64,      /* System V: registers saved in the frame, RAX says whether the XMM registers are used. */
    XDC_VARIADIC_ARM64     /* AAPCS64: X and Q registers saved in the frame, each kind on its own. */
} xdc_variadic_kind;

typedef struct xdc_variadic {
    unsigned sp_variable, memory_variable, width;
    /* Argument registers the body itself stores next to the arguments in
     * memory, register k at home + k * width / 8 from the incoming stack
     * pointer. 0: every variable argument is in memory already. */
    unsigned registers[8], register_count;
    int64_t home;
    int64_t first; /* The first argument slot in memory. */
    bool named_in_memory; /* x86-32: named arguments share the area, and there has to be one. */
    int32_t stated_area; /* x86-32: explicit offset of the first unnamed argument, or zero. */
    bool shared_home;     /* x64 of Windows: the body may keep its own variables there. */
    unsigned result_variables[3], result_count; /* Registers a caller may read. */
    xdc_variadic_kind kind;
    unsigned first_vector, vector_high, count_variable;
    /* Result. */
    int64_t area;     /* Where the area starts, from the incoming stack pointer. */
    unsigned general, vectors; /* The first general and vector register the body saves. */
    bool aligned;        /* The incoming stack pointer is a multiple of 16. */
    bool result_used;    /* Every return leaves in the result register what the body also used. */
    bool none;           /* The function takes no "...": the graph is as it was. */
    bool result_is_area; /* Some return leaves an address of the area where a result would be. */
} xdc_variadic;

/* A finalized, analyzed graph. False with *problem where the body cannot be
 * shown to reach its arguments that way; the graph is then unusable. */
bool xdc_variadic_apply(xdc_ir_graph *, xdc_variadic *, const char **problem);

#endif
