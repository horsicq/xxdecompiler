/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_X64_H
#define XXDECOMPILER_PSEUDOC_X64_H
#include "xxdecompiler_pseudoc_graph.h"
#include "xxdecompiler_pseudoc_stack.h"
#include <xxdecompiler/xxdecompiler_source.h>

enum {
    XDC_X64_SP = 4,
    XDC_X64_BP = 5,
    XDC_X64_CF = 16,
    XDC_X64_ZF = 17,
    XDC_X64_SF = 18,
    XDC_X64_OF = 19,
    XDC_X64_PF = 20,
    XDC_X64_MEMORY = 21,
    XDC_X64_XMM0 = 22,
    XDC_X64_FP_STATE = 38,
    /* Upper 64 bits of XMM0..15: exact after 128-bit moves and zeroing
     * writes, opaque (UNDEFINED) after any other low-half write. */
    XDC_X64_XMM_HIGH0 = 39,
    XDC_X64_VARIABLES = 55,
    /* x87 stack slots, counted from the bottom, where values meet at a join
     * (only a graph that has such a join; C of x86-32). */
    XDC_X64_X87_SLOT0 = 55
};
typedef struct xdc_x64_parameter {
    unsigned reg; /* GPRs 0..15 as RAX,RCX,RDX,RBX,RSP,RBP,RSI,RDI,R8..R15.
                   * FLOAT32/64 parameters use XMM low-lane variables22..37. */
    xdc_ir_type type;
    const char *name;
    bool unread; /* By the callee's body: an undefined register is passed as 0. */
    uint16_t structure16_bytes;
} xdc_x64_parameter;
typedef struct xdc_x64_callee {
    uint64_t address;
    const char *name;
    const xdc_x64_parameter *parameters;
    size_t parameter_count;
    xdc_ir_type return_type;
    uint32_t clobbered_registers;
    unsigned memory_effects;
    bool does_not_return;
    bool variadic; /* Fixed parameters above; each site adds the further
                    * canonical GPR arguments that its own block writes. */
    /* Optional inline body (Ghidra `option inline`), inline_size bytes at
     * address. A call is replaced by the body: the call's return-address
     * push becomes SP - 8 (the slot is not written) and each RET pops it and
     * continues after the call. A straight-line body ending in one RET is
     * cloned at every site (Ghidra's EZ model, origins at the call). Any
     * other body keeps its own addresses, so only the first site in decode
     * order is spliced; later sites, and calls of the analyzed function
     * itself, remain calls and are reported as refused sites. */
    const uint8_t *inline_code, *inline_valid;
    size_t inline_size;
    /* Nonzero: the integer result is stored at the callee's incoming SP +
     * offset (the caller's SP + offset - 8 at the call); RAX is clobbered. */
    uint32_t return_stack_offset;
    /* Nonzero: a call fixup (Ghidra guard_dispatch_icall). A call to this
     * callee transfers to the address in variable dispatch_register - 1: a
     * proven constant callee, else the indirect prototype of that site. */
    unsigned dispatch_register;
    /* x86-32: bytes the callee's RET removes beyond the return address. */
    uint32_t stack_pop;
    uint32_t preserved_xmm; /* Bit n: the callee never writes XMMn. */
    unsigned runtime_helper; /* Win64: 1 __umodti3, 2 setjmp, 5 __security_check_cookie. x86-32 shift of EDX:EAX by CL: 1 left, 2 logical, 3 arithmetic right. */
    bool xmm_result; /* x86-32 __vectorcall: a floating result is in XMM0, not ST0. */
    bool upper_zero; /* x64: a 32-bit result leaves the upper half of RAX zero. */
    bool imported; /* A function of another file. */
    bool by_format; /* With variadic: a call passes what xdc_x64_input.call_sites
                     * states for it, else the fixed parameters alone. */
} xdc_x64_callee;
/* Optional per-node storage report for a raw p-code dump: the architectural
 * register a value was written to, as the lifter wrote it. variable indexes
 * the graph's register variables, bits is the written width and shift the bit
 * offset inside the register (8 for AH..BH). valid is false for every node
 * that was never written to a register. */
typedef struct xdc_x64_node_storage {
    unsigned char variable, shift, valid;
    unsigned short bits;
} xdc_x64_node_storage;
typedef struct xdc_x64_table_tail {
    uint64_t address, base;
    unsigned count;
} xdc_x64_table_tail;
typedef struct xdc_x64_input {
    const uint8_t *code, *code_valid;
    size_t code_size;
    uint64_t address;
    const xdc_x64_parameter *parameters;
    size_t parameter_count;
    const xdc_x64_callee *callees;
    size_t callee_count;
    xdc_ir_type return_type;
    const xxdecompiler_pseudoc_readonly *readonly_regions;
    size_t readonly_count;
    /* Immutable image metadata used only by checked table recovery. It does
     * not authorize ordinary scalar/vector LOAD folding. Conflicting overlap
     * with readonly_regions is rejected; identical bytes may overlap. */
    const xxdecompiler_pseudoc_readonly *table_regions;
    size_t table_count; /* At most64. */
    /* Optional transactional output. Bit i means table_regions[i] contributed
     * at least one byte to a final proved table interval, not that its whole
     * descriptor was consumed. Zero on entry or any lifting failure. */
    uint64_t *table_used_mask;
    /* Non-emitting signature-demand discovery only. This relaxes selector
     * definedness for table discovery, never its guard/dominance/range proof.
     * Callers must infer demanded inputs then relift with false before output. */
    bool signature_probe;
    bool c_object_model; /* Sets xdc_ir_graph.external_objects for every built graph. */
    /* Flow overrides: each address holds a direct CALL or JMP that is a call
     * followed by a return of its result. Every address must be decoded. */
    const uint64_t *call_returns;
    size_t call_return_count; /* At most 64. */
    uint64_t optional_returns; /* Bit i: call_returns[i] may lie where no path leads. */
    /* Microsoft x64 calls: XMM6..15 survive a call; a callee parameter with
     * register 64+k is the stack argument at the call's SP + 8k; variadic
     * arguments follow RCX, RDX, R8, R9 by position. */
    bool microsoft_abi;
    /* 32-bit protected mode (x86-32): EAX..EDI are the whole GPR variables
     * 0..7 (32 bits), addresses and SP are 32 bits, a callee parameter with
     * register 64+k is the stack argument at the call's SP + 4k, and a 64-bit
     * integer result travels in EDX:EAX. */
    bool x86_32;
    /* Real mode (x86-16), with x86_32 clear: AX..DI are the whole GPR
     * variables 0..7 (16 bits), an address is a 16-bit offset in the data
     * segment (SS = DS), SP is 16 bits, a stack argument is at the call's
     * SP + 2k and a 32-bit integer result travels in DX:AX. Code addresses
     * are linear; segment_base is the linear address of the code segment. */
    bool x86_16;
    bool dos_fp_emulator;
    uint64_t segment_base;
    bool has_data_segment; /* The data segment is at data_segment in the image. */
    uint64_t data_segment;
    /* The image around the function, or NULL: a compiler that shares equal
     * ends between functions branches into another one's. */
    const uint8_t *image_code, *image_valid;
    size_t image_size;
    uint64_t image_address;
    /* Prototypes of indirect CALL sites (callee address = the CALL's own
     * address, name unused): the call keeps its computed target as its last
     * input. With opaque_indirect, every other indirect site becomes such a
     * call with no arguments and conservative effects (discovery only). */
    const xdc_x64_callee *indirect_calls;
    size_t indirect_call_count; /* At most 64. */
    bool opaque_indirect;
    /* Destination overrides at distinct decoded addresses. */
    const xxdecompiler_source_dest_override *dest_overrides;
    size_t dest_override_count;
    /* Optional: on success receives an owned array of node_storage_count
     * entries, indexed by node id, reporting the register each value was
     * written to. The caller frees it with free(). */
    xdc_x64_node_storage **node_storage;
    size_t *node_storage_count;
    /* Optional inline outputs: bit i when callees[i] was inlined, and the
     * call sites of inline callees left as calls (at most 64). */
    uint64_t *inlined_callees;
    uint64_t *refused_inline_sites;
    size_t *refused_inline_count;
    /* C semantics of a compiler's own output: a divide's faulting inputs are
     * the ones the source leaves undefined. */
    bool c_division;
    bool linux_tls; /* Linux x86-64 C, where FS points at the thread control block. */
    bool windows_thread; /* A Windows program: FS (x86-32) or GS (x64) leads to the thread's block. */
    bool xmm_result; /* x86-32 __vectorcall, as in xdc_x64_callee. */
    const uint64_t *room; /* x86-32 pushes that only make room for a local. */
    size_t room_count;
    uint64_t *cookie_store; /* Out, may be NULL: the instruction that stores the cookie in the frame. */
    uint32_t undefined_registers; /* GPRs that carry nothing at entry, by the ABI and the body. */
    /* Those among the first 16 that are proved to come back as they were and
     * to be read for nothing else (xdc_x86_callee_contract.saved): any value
     * does, and they hold 0. Only once the signature is known. */
    uint32_t saved_registers;
    /* The compiler's stack cookie: its variable, and the function that checks
     * it. A value loaded from the variable is never used for anything but the
     * check, so both are lifted as nothing. When the check is a call of
     * an imported symbol, cookie_address stays 0 and the lifter names the
     * cookie by the 64-bit RIP-relative load before its XOR (COFF). */
    uint64_t cookie_address, cookie_check;
    bool *cookie_preserves_result; /* Out: prologue/epilogue deliberately keeps the integer result. */
    bool linux_guard; /* Linux C stack protector: MOV r, fs:[0x28] (x64) / MOV r, gs:[0x14] (x86-32) is a guard load. */
    bool plain_cookie; /* It may be stored as it is, not XORed with the frame. */
    struct xxdecompiler_code_cache *cache; /* Or NULL (xxdecompiler_pseudoc_x86_cache.h). */
    /* Out, may be NULL: the edges of the jump tables proven. The caller frees them. */
    struct xdc_x86_jump_edge **jump_edges;
    size_t *jump_edge_count;
    /* Direct calls of variadic callees with every argument they pass, by the
     * address of the instruction: each a copy of its callee's record. */
    const xdc_x64_callee *call_sites;
    size_t call_site_count;
    /* Import slots by address. A jump through a register that holds what one
     * of them has is a tail call: refused, its address and target in tail. */
    const struct xxdecompiler_source_import_slot *import_slots;
    size_t import_slot_count;
    uint64_t *tail;
    /* Out: a bounded absolute table with targets outside the body. */
    xdc_x64_table_tail *table_tail;
    /* Or NULL, x86-32: what the callee of a tail jump removes of this
     * function's own stack arguments, plus one; UINT32_MAX when two of them
     * remove different amounts. */
    uint32_t *tail_pop;
    bool zero_unread; /* xxdecompiler_source_function.zero_unread */
    bool shared_fallthrough; /* A complete 16-bit body can reach its return past a symbol boundary. */
    uint64_t local_cases_end; /* x86 C display only: upper limit for local case labels when the compiler omitted the guard. */
} xdc_x64_input;

/* Complete packed integer leaf expressions, before splitting XMM lanes. */
struct xxdecompiler_source_function;
bool xdc_x64_vector_body(const struct xxdecompiler_source_function *, const xxdecompiler_options *, xxdecompiler_result *);

/* XMM variables represent only their low 64 raw bits. Supported scalar SSE
 * operations preserve the unused low-lane bits; instructions that could
 * observe or transfer upper 64/128-bit lanes are rejected. A separate opaque
 * FP_STATE version orders MXCSR effects and traps, independently of memory.
 * Calls conservatively invalidate every tracked XMM lane and FP_STATE. This
 * remains safe when an ABI preserves some XMM registers, but loses precision.
 * Bounded scalar x64 migration. Each reachable instruction has an atomic
 * block. Indirect calls are relifted only after a conservative SSA/memory
 * probe proves one constant target with an explicit prototype. The returned
 * graph remains unfinalized, as for the ARM lifters; caller owns it on failure.
 * No legacy emitted text or instruction-fixture recognition is consulted. */
bool xdc_x64_lift(const xdc_x64_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
/* Whether the tests leading to this block exclude zero on every incoming path. */
bool xdc_x86_nonzero_at(const xdc_ir_graph *, xdc_ir_id, uint32_t block);
/* Ordinary RET uses the ABI continuation only after balanced SP, preserved
 * callee-save registers, and proof that all stores stay inside an unescaped
 * allocated frame. This bounded contract excludes explicit return-slot writes
 * and all external stores. Run before private memory lowering. */
/* As xdc_x64_returns_validate with an explicit callee-saved GPR mask. */
bool xdc_x64_returns_validate_abi(const xdc_ir_graph *, const xdc_stack_proof *, uint64_t preserved, xxdecompiler_result *);
bool xdc_x64_returns_validate(const xdc_ir_graph *, const xdc_stack_proof *, xxdecompiler_result *);
#endif
