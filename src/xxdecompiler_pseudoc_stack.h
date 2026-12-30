/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_STACK_H
#define XXDECOMPILER_PSEUDOC_STACK_H
#include "xxdecompiler_pseudoc_memory.h"

typedef struct xdc_stack_contract {
    unsigned sp_variable, memory_variable, address_bits;
    uint64_t physical_address_mask; /* UINT32_MAX strips A32 synthetic bit32. */
    uint64_t max_frame_bytes;       /* Zero selects 1 MiB, not unlimited allocation. */
    size_t work_limit;
    /* Required. The caller/lifter guarantees each block represents at most
     * one decoded instruction and SP allocation/writeback is atomic with its
     * memory effects. Synthetic guard/body blocks may share a physical PC.
     * This analysis checks origins but cannot infer that guarantee from bytes.
     * The ABI must use a downward-growing stack whose SP decrement reserves
     * exclusive callee storage. */
    bool atomic_instruction_blocks;
    /* Explicit x64 ABI reservation below active SP; zero preserves the default
     * no-red-zone contract. At most 128 bytes, only with 64-bit addresses.
     * Any use requires the whole reachable function to contain no CALL. */
    uint64_t redzone_bytes;
    /* C object model: declared frame objects (offsets from incoming SP). An
     * address formed as object-interior offset plus a non-stack index may
     * address only that object; such accesses are recorded as indexed. */
    const xdc_ir_object *objects;
    size_t object_count;
    /* Also record object-relative dynamic accesses outside objects[] with
     * object_size zero; the caller must resolve or reject each before use. */
    bool defer_indexed;
    /* Microsoft x64 home area: the home_bytes above the return address
     * (incoming SP + 8 ...) belong to this function as private storage that
     * no callee reaches; the proven frame then extends through it. */
    uint64_t home_bytes;
    /* Presentation only (DISPLAY): a RETURN may leave SP below its incoming
     * value. The frame is abandoned there, as Ghidra presents such bodies;
     * the return continuation itself is not modelled. */
    bool unbalanced_returns;
    /* Storage may be released and allocated again (x86-32 argument pushes),
     * also by a call whose callee removes its arguments. Every read of bytes
     * released earlier must then follow a write on every path since. */
    bool reuse_storage;
    /* A call with nothing allocated right before a return is a tail call: no
     * part of the frame has to outlive it. */
    bool tail_calls;
    /* PowerPC64: a function with calls writes below SP what it allocates
     * after (its saved registers); redzone_bytes may then be up to 512. Every
     * such byte must lie in the frame that each call finds allocated. */
    bool redzone_calls;
    /* Incoming SP holds a return PC on x86. Diagnose unmodeled reads. */
    bool return_address;
    xdc_ir_id dynamic_sp, dynamic_base; /* One allocation and its fixed-frame anchor, zero if absent. */
} xdc_stack_contract;
bool xdc_stack_alloca(xdc_ir_graph *graph, xdc_stack_contract *contract);
typedef struct xdc_stack_access {
    bool allocated;
    uint64_t offset; /* Modular byte offset from incoming STACK_ADDRESS. */
    unsigned bytes;
    uint64_t active_bytes; /* Actual SP allocation, excluding the red zone. */
    bool indexed;          /* Not allocated: dynamic access within object_offset/object_size. */
    uint64_t object_offset, object_size;
    bool addressed_scalar; /* A full-width local slot that may be chosen by an indirect access. */
} xdc_stack_access;
typedef struct xdc_stack_proof {
    const xdc_ir_graph *graph; /* Borrowed immutable finalized/analyzed graph. */
    xdc_ir_id root;
    unsigned address_bits;
    uint64_t peak_bytes;    /* Maximum actual SP displacement, excluding red zone. */
    uint64_t redzone_bytes; /* Validated explicit reservation, even if unused. */
    bool uses_redzone;
    /* The interval allocated at EVERY call. With no calls this is the peak
     * actual allocation plus redzone_bytes when red-zone storage is used.
     * frame.size, not peak_bytes, covers all proven storage in that case.
     * Pass only this interval to the memory module for call preservation.
     * Escape/alias proofs are separate; this module assumes neither. */
    xdc_memory_frame frame;
    bool has_frame;
    size_t call_count;
    xdc_stack_access *accesses;         /* One slot per graph node; owned. */
    uint64_t *entry_bytes, *exit_bytes; /* One slot per block; owned. */
    const char *error;
} xdc_stack_proof;

/* Fixed lifetime: allocation may grow monotonically, then shrink monotonically.
 * Any path that allocates after releasing frame bytes is rejected, including
 * loop reallocation, because the memory graph does not encode lifetime epochs.
 * Dynamic/positive SP, inconsistent SP joins, stack accesses outside currently
 * allocated storage (including an explicitly reserved leaf red zone), and
 * unbalanced returning paths fail conservatively. The red zone never covers
 * the incoming SP/return slot, and does not imply initialized or unescaped
 * storage. max_frame_bytes also bounds any red-zone extension.
 * On failure all owned arrays/derived proofs are cleared; error is retained. */
bool xdc_stack_analyze(const xdc_ir_graph *, xdc_stack_contract, xdc_stack_proof *);
/* A PHI whose inputs all hold the same displacement from the incoming SP (by
 * induction around loops) resolves to an input that states it as arithmetic on
 * that SP alone. Finalized, analyzed graphs only; returns the PHIs resolved. */
size_t xdc_stack_fold_phis(xdc_ir_graph *, unsigned sp_variable, unsigned address_bits);
void xdc_stack_free(xdc_stack_proof *);
const xdc_stack_access *xdc_stack_get_access(const xdc_stack_proof *, xdc_ir_id);
#endif
