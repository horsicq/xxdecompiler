/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_X64_RUNTIME_H
#define XXDECOMPILER_X64_RUNTIME_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum xxdecompiler_x64_exit_kind {
    XXDECOMPILER_X64_NONE = 0,
    XXDECOMPILER_X64_TRANSFER = 1,
    XXDECOMPILER_X64_FAULT = 2,
    XXDECOMPILER_X64_REJECTED = 3
} xxdecompiler_x64_exit_kind;
typedef struct xxdecompiler_x64_exit {
    xxdecompiler_x64_exit_kind kind;
    uint32_t fault_code; /* Runtime-defined architectural fault description. */
    uint64_t address;    /* Faulting instruction RIP, or RET RIP on transfer. */
    uint64_t target;     /* Completed transfer target; otherwise runtime detail. */
} xxdecompiler_x64_exit;
typedef struct xxdecompiler_x64_span {
    uint64_t address;
    const uint8_t *bytes;
    size_t size;
} xxdecompiler_x64_span;
typedef struct xxdecompiler_x64_image {
    uint32_t model; /* 1: this version of the complete context contract. */
    xxdecompiler_x64_span code;
    const xxdecompiler_x64_span *readonly_regions;
    size_t readonly_count;
} xxdecompiler_x64_image;
struct xxdecompiler_x64_runtime;
typedef struct xxdecompiler_x64_context {
    /* x86 encoding order: RAX,RCX,RDX,RBX,RSP,RBP,RSI,RDI,R8..R15. */
    uint64_t gpr[16];
    uint64_t rflags;
    uint64_t xmm[16][2]; /* Little-endian low64,high64, including untouched bits. */
    uint64_t rip;
    uint32_t mxcsr;
    const struct xxdecompiler_x64_runtime *runtime;
    void *user;
    xxdecompiler_x64_exit event;
} xxdecompiler_x64_context;
typedef struct xxdecompiler_x64_runtime {
    bool (*begin)(xxdecompiler_x64_context *, const xxdecompiler_x64_image *);
    bool (*load)(xxdecompiler_x64_context *, uint64_t address, unsigned bytes, uint64_t *bits);
    bool (*store)(xxdecompiler_x64_context *, uint64_t address, unsigned bytes, uint64_t bits);
    bool (*divide)(xxdecompiler_x64_context *, unsigned bits, uint64_t numerator, uint64_t denominator, uint64_t *result);
    xxdecompiler_x64_exit (*ret)(xxdecompiler_x64_context *);
} xxdecompiler_x64_runtime;

/* Runtime obligations for generated executable runners:
 * - All callbacks and the context belong to one sequential guest execution.
 *   The runtime pointer, callbacks and user pointer remain stable during it.
 *   Callbacks never recursively invoke the runner or mutate unrelated context
 *   registers. Code/readonly spans are borrowed for begin only.
 * - begin validates model, exact entry RIP, canonical legal 64-bit CPU state,
 *   readable/executable exact code bytes, exact readable readonly bytes, and
 *   immutable mappings for the duration. All guest addresses share one memory
 *   space. Writes into immutable mappings fault. Unsupported environments
 *   (including single-step/debug effects, CET, asynchronous events, non-flat
 *   segments, unsupported SSE configuration or concurrent mutation) reject.
 *   It changes no architectural state. On failure it sets a REJECTED event.
 * - load/store implement little-endian accesses of 1,2,4 or 8 bytes, including
 *   canonicality, permission and boundary checks. Faults set a FAULT event with
 *   the current RIP and return false before any store mutation. Successful
 *   callbacks alter only guest memory/output, never architectural registers.
 *   Addresses and unsigned register arithmetic use 64-bit modular semantics;
 *   an access crossing the architectural address limit faults.
 * - divide implements legacy x86 scalar SSE DIVSS/DIVSD on raw IEEE bits.
 *   It honors MXCSR rounding, DAZ/FTZ, masks, status, signaling encodings and
 *   exception priority. Only MXCSR and output/event may change. On an unmasked
 *   exception it updates architectural status, sets a FAULT event, and returns
 *   false without a destination-register write. Returning false stops the
 *   runner before any later instruction. Host FP alone is not this contract.
 * - Each generated instruction starts with rip at its original address. All
 *   register results commit only after its memory/FP helpers succeed. Thus
 *   faults retain that instruction's original register state, except MXCSR
 *   status changes required by SSE. Earlier instructions remain committed.
 * - ret receives the complete pre-RET context. It performs architectural near
 *   RET, including the stack read, target checks and exact exception/commit
 *   ordering. A completed transfer updates RIP/RSP and returns TRANSFER with
 *   the actual target. A canonical target without executable mapping is still
 *   a completed RET transfer: instruction fetch belongs to the dispatcher.
 *   A fault returns FAULT with precise architectural state.
 *   It must not replace an altered target with an assumed host return. The
 *   caller dispatches the returned complete state. Runtime event is set to
 *   the returned event. Ret never executes original function instructions.
 *
 * These declarations specify a runtime boundary, not a bundled emulator or a
 * claim that arbitrary callback implementations satisfy the x86 architecture.
 */
#ifdef __cplusplus
}
#endif
#endif
