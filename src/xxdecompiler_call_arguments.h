/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_CALL_ARGUMENTS_H
#define XXDECOMPILER_CALL_ARGUMENTS_H
#include "xxdecompiler_pseudoc_graph.h"
#include <xxdecompiler/xxdecompiler_prototypes.h>
/* The arguments of calls of variadic functions, one by one.
 *
 * What a call passes past the fixed parameters shows neither in the callee nor
 * reliably at the call: a register that holds an argument looks like one that
 * holds a leftover. The format does say it, and it is a proof where it is a
 * constant: a C function reads exactly the arguments its format names, so
 * these are all that the call can depend on. */
enum { XDC_CALL_ARGUMENTS = 30 };
typedef struct xdc_call_arguments {
    xxdecompiler_source_call_arguments sites[64];
    xxdecompiler_source_parameter parameters[64][XDC_CALL_ARGUMENTS];
    size_t count; /* The function's own call_arguments first. */
} xdc_call_arguments;
bool xdc_bind_static_formats(xdc_ir_graph *graph, const xxdecompiler_source_function *function);
/* Finds the calls whose arguments the function does not state yet. False: one
 * of them cannot be read, *problem says why and *address where. Unless last,
 * a format whose value is not known yet is passed over. */
bool xdc_call_arguments_find(const xdc_ir_graph *graph, const xxdecompiler_source_function *function, bool last, xdc_call_arguments *found, const char **problem,
                             uint64_t *address);
/* The import a call through a pointer reaches: every value the pointer may
 * have was loaded from its slots, which only the loader writes. 0: not known. */
/* Decompiles with the prototypes of options->prototypes applied. */
xxdecompiler_status xdc_decompile_with_prototypes(const xxdecompiler_source_function *function, const xxdecompiler_options *options, xxdecompiler_result *result);
uint64_t xdc_import_called(const xdc_ir_graph *graph, xdc_ir_id pointer, const xxdecompiler_source_import_slot *slots, size_t count);
#endif
