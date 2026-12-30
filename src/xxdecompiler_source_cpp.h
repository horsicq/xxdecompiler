/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_SOURCE_CPP_H
#define XXDECOMPILER_SOURCE_CPP_H
#include "xxdecompiler/xxdecompiler_source.h"
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_x86_callee.h"
#endif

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
    bool assumed[XDC_CPP_SITES]; /* Missing, incomplete or incompatible local evidence. */
    xxdecompiler_source_parameter parameters[XDC_CPP_SITES][XDC_CPP_PARAMETERS];
    xxdecompiler_source_flow_override flows[XDC_CPP_SITES]; /* Tail calls: jumps through a table. */
    const char *problem; /* Not NULL: a call was understood, and C has no text for it. */
    uint64_t problem_address;
    bool place_only; /* The problem is a class that a call through a pointer may return, not what a virtual function takes. */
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
/* AArch64: the floating arguments a callee only hands on to virtual functions, their widths. `unknown` as below. */
bool xdc_source_cpp_floats_handed_on(const xxdecompiler_source_function *function, uint64_t address, unsigned bits[8], bool *unknown);
#if XXDECOMPILER_ENABLE_X86
/* x64: what a callee takes, with what its own virtual calls take of it. `unknown`: of one of them that is not known. */
bool xdc_source_cpp_callee(const xxdecompiler_source_function *function, uint64_t address, xdc_x86_callee_contract *contract, bool *unknown);
#endif
#endif
