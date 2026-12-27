/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_SOURCE_CPP_H
#define XXDECOMPILER_SOURCE_CPP_H
#include "xxdecompiler/xxdecompiler_source.h"

/* Calls of virtual functions in one C++ function, and what they pass.
 *
 * A call is one when the function's address comes from a table whose address
 * comes from an object that is passed as `this`. Its prototype is not in the
 * code of the call; the program's own tables of virtual functions
 * (xxdecompiler_source_function.virtual_functions) have functions in that
 * place, and their bodies say what they take. Where those differ and the call
 * does not decide between them, nothing is stated. */
enum { XDC_CPP_SITES = 64, XDC_CPP_PARAMETERS = 16 };
typedef struct xdc_cpp_sites {
    size_t count, flow_count;
    xxdecompiler_source_indirect_call calls[XDC_CPP_SITES];
    xxdecompiler_source_parameter parameters[XDC_CPP_SITES][XDC_CPP_PARAMETERS];
    xxdecompiler_source_flow_override flows[XDC_CPP_SITES]; /* Tail calls: jumps through a table. */
    const char *problem; /* Not NULL: a call was understood, and C has no text for it. */
    uint64_t problem_address;
} xdc_cpp_sites;
/* x86-32: whether the function hands back the pointer it was passed first, on
 * the stack or in ECX: a class it returns lies there. A function that returns
 * nothing may leave the same in EAX, which the text then says needlessly.
 * False only without memory; so with the next one. */
bool xdc_source_cpp_returns_pointer(const xxdecompiler_source_function *function, bool *yes);
/* System V x64: at some return XMM0 (1) or XMM1 (2) holds what the function
 * computed and nothing read. */
bool xdc_source_cpp_floats_left(const xxdecompiler_source_function *function, unsigned *left);
bool xdc_source_cpp_sites(const xxdecompiler_source_function *function, xdc_cpp_sites *sites);
#endif
