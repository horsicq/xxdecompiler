/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_X86_CALLEE_H
#define XXDECOMPILER_PSEUDOC_X86_CALLEE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <cdisasm/cdisasm.h>
#include "xxdecompiler_pseudoc_x86_cache.h"

/* What a callee's own instructions take from its caller and leave behind.
 *
 * A call site shows only the registers it writes. A value the caller received
 * and hands on untouched is invisible there, so a prototype read from the site
 * alone drops that argument. The body shows it: a register read before it is
 * written is an input. Every path from the entry is followed; a register is an
 * input when some path reads more of it than that path has written. Direct
 * calls and tail jumps contribute the inputs of their own targets.
 *
 * `complete` is false when a path could not be followed (an indirect jump,
 * bytes outside the image, an instruction the scan does not describe). The
 * inputs found are then still inputs, but others may exist. */
typedef struct xdc_x86_callee_contract {
    bool complete;
    unsigned gpr_bits[16];  /* Widest read of the incoming value; 0 for none. */
    uint32_t fresh_gpr;     /* Bit r: read where no part of it was written yet, so not for the leftover upper half of a narrow value, and not by a push, which may only make room. */
    uint32_t firm_gpr;      /* Bit r: read by more than calls of variadic bodies, which store every argument register whatever they were passed. */
    bool home_only[16];     /* Only ever stored to its own home slot (Microsoft x64). */
    unsigned xmm_bits[16];  /* 32, 64, or 128 for a whole-register read. */
    unsigned stack_slots;   /* Incoming slots read: 4 bytes on x86-32, 8 on x64 past the home area. */
    unsigned stack_pop;     /* Bytes the return removes beyond the return address. */
    bool stack_pop_known;
    uint8_t a64_stack[64]; /* Size at each incoming byte offset, including packed Darwin arguments. */
    unsigned stack_bits[16]; /* Widest read of each incoming slot. */
    uint64_t room[8];        /* x86-32: pushes before any branch of a register that holds nothing. */
    unsigned room_count;
    uint64_t saved_push[4];  /* Watcom x86-32: first PUSH preserving each register in saved. */
    unsigned room_output;    /* Bit i: room[i] reserves a word an output parameter fills. */
    unsigned room_eax;       /* Bit i: room[i] pushes (R)AX under a convention that passes nothing in it. */
    uint32_t gpr_changed;   /* x86-32 Watcom, EAX to EBX: written, or perhaps written, on a path that has not saved it to give it back before every return. */
    uint32_t gpr_written, xmm_written; /* Registers any path writes; complete only when `complete`. */
    unsigned float_slots, integer_slots; /* Bit i: slot i is read as a scalar IEEE value / otherwise. */
    unsigned x87_slots;     /* System V x64: FLD reads 80 bits from a 16-byte aligned slot pair. */
    bool indexed_arguments; /* SysV x64: the stack displacement alone does not bound an indexed incoming access. */
    unsigned stack_spanned;  /* Bit i: an access that starts in a slot before it reaches into slot i. */
    unsigned wide_slots;     /* Bit i: 8-byte access at slot i (on x86-16, only floating loads). */
    unsigned integer_pairs;  /* Bit i: FILD or an integer helper reads a signed qword at slot i. */
    bool frame_address;      /* The address of the incoming area is taken (a variadic body). */
    unsigned char home_address; /* Windows on x64, bit i: that of home slot i is, by a variadic body or not. */
    bool effects_known;      /* `complete`, or it would be but for the address of the incoming area: the registers written are all known. */
    unsigned variable_slot;  /* 1 + the lowest stack slot (x64: past the home slots) whose address is; 0: none. */
    bool cut;               /* A call back into a body still being read was left out, and with it what that body writes. */
    uint32_t open_gpr;      /* Bit r: something the scan did not see (a call it cannot follow, a lost path) may read the incoming value of r. */
    bool stack_open;        /* So may something the incoming stack slots: a lost path, or an access at an unknown depth. */
    bool stack_stored;      /* stack_open, but only since it stores at an unknown depth: it takes no argument there. */
    uint32_t gpr_seen;      /* AArch64, AArch32: the registers an instruction that was read writes, */
    bool guessed;           /* AArch64, AArch32: gpr_written holds what a body that was not read might write. */
    uint32_t read_gpr;      /* AArch64, AArch32: bit r of gpr_bits is a read by this body or one it calls, not only what a call through a pointer may find there. */
    bool calls_away;        /* x86-32, x64, AArch64, AArch32: some path calls, or ends in a jump to, a function through a pointer that is not followed: every volatile register is lost there. */
    bool path_lost;         /* A path could not be followed (rather than an effect described). */
    bool refused_instruction; /* A decoded instruction had no supported semantics in this body. */
    bool stores_through_x8; /* AArch64: a store through the incoming indirect result register. */
    bool copy_result_ambiguous; /* MIPS o32: v0 holds a copied word without a demonstrated caller read. */
    bool jumps_on;          /* AArch64, RISC-V, MIPS: a path ends in a jump through a pointer, which takes the arguments along, the ones on the stack too. */
    bool returns;           /* Some path returns. */
    bool unread;            /* A path met bytes that are no instruction, or ends in a function not read. */
    /* A result left for the caller: on every return the register holds a value
     * this body computed, and on some return nothing in the body has used it.
     * A value also stored counts as left; one compared or addressed through
     * does not. */
    unsigned result_bits;   /* RAX: 32 or 64 (on x86-32, 64 is EDX:EAX); 0 for none. */
    unsigned char result_fresh; /* Returned register last written after its other uses. Bits 0-2 are AX, XMM0, DX. */
    bool computed_eax;      /* Some x86-32 return leaves a fresh full-width value in EAX. */
    bool result_made;       /* x86-32: every return leaves in EAX what the body put there; none leaves it as it came. */
    bool second_float; /* AArch64: some return leaves in V1 what the body computed and nothing has read: a class of two or more floating members. */
    bool open_left;   /* 32-bit RISC: some return hands back what a call through a pointer left: perhaps two registers. */
    bool half_result; /* x86-32, and the same for AArch32: some return leaves a 64-bit result in EDX:EAX, another what a call through a pointer left in EAX. */
    bool no_result;         /* Some return surely leaves nothing computed: there is none. */
    bool two_results; /* x64: some return leaves RAX as one call left it and XMM0 as a later one did. */
    unsigned float_beside;  /* What float_bits would be without result_bits. */
    unsigned float_bits;    /* x64 XMM0: 32 or 64; 0 for none. */
    bool stepped_result;    /* AArch64: it leaves X0 as it came or with something added to it, and has no loop in which that would be a step along memory. */
    bool float_spent;       /* AArch32: the body has also used that value (stored it, say) on some path. */
    unsigned x87_result;    /* 1 when every return leaves exactly one x87 value. */
    bool x87_input;         /* An x87 instruction reads a value already present at entry. */
    bool x87_unknown;       /* The x87 stack effect is not that: a helper taking ST0, say. */
    bool indirect_frame16;  /* Real mode: a call or memory operand could observe a stack byte outside the directly addressed slots. */
    bool far_return;        /* Real mode: the body returns with RETF, so its arguments start 4 bytes up. */
    bool far_mixed;         /* Real mode: some returns are far and some near. */
    bool high_popped;       /* EDX is popped from the upper word of a result pair. */
    bool signed_pair;       /* The popped high word accumulated a sign extension. */
    bool result_unsure;     /* No return shows a result, but some hands on what the call of unsure_call left, which lies too deep to be read. */
    bool tail_unknown;      /* That call is a stated tail call. */
    uint64_t unsure_call;   /* UINT64_MAX: more than one. */
    bool restored_dx;       /* Real mode: DX is popped from its saved slot on return. */
    uint32_t saved;         /* x86-32 Watcom: registers every path hands back as it got them. */
    bool passes_variable;   /* It ends in a function of variable arguments, which may take more of the caller's than shows. */
    unsigned stack_written; /* Bit i: the body writes its incoming stack slot i (a parameter it changes in place). */
    bool upper_zero;        /* x64, ARM64: every return leaves the upper half of RAX (X0) zero, as the 32-bit instruction that wrote EAX (W0) last did. */
    bool ambiguous_loop_result; /* Both scalar result registers are also loop variables. */
    bool wide_result;       /* SPARC: a return leaves a computed value nothing read in a register after the result's: a structure in registers. */
    bool second_left;       /* x86-32, x64, AArch64, AArch32: some return leaves in the register after the result's (RDX, X1) what the body
                               computed and nothing read, or what a call left that may do the same: half of a structure or of a wide integer. */
    uint32_t patched;       /* AH..BH of these registers is written over the incoming value, whose other bytes stay. */
} xdc_x86_callee_contract;

/* An incomplete scan can leave the integer result undecided. */
static inline bool xdc_x86_ax_unknown(const xdc_x86_callee_contract *c)
{
    return !c->complete && !c->no_result && !c->result_bits && !c->x87_result;
}

typedef struct xdc_x86_jump_edge {
    uint64_t from, to;
} xdc_x86_jump_edge;
/* A call whose next instruction is at offset next: nothing but the padding of a
 * function's end follows (valid as in xdc_x86_image), so it does not return. */
/* A jump table as a compiler writes it, read from the code in front of the
 * jump: the index compared with a bound, the word loaded, the base added. A
 * case is base plus its word. */
typedef struct xdc_x86_switch {
    uint64_t table, base;
    uint64_t load, bounded; /* Instructions reading the entry and proving its index in range. */
    uint32_t count;
    unsigned width; /* Of a word, in bytes; of 4 bytes with a base they are signed. */
} xdc_x86_switch;
/* Whether the walk has met an instruction there, and which. */
typedef bool (*xdc_x86_met)(const void *user, uint64_t address, cdisasm_instruction *);
/* low and high: the code the walk may have met, and where every case lies. */
bool xdc_x86_switch_at(const struct xxdecompiler_code_cache *, unsigned mode, const cdisasm_instruction *jump, uint64_t low, uint64_t high, xdc_x86_met met, const void *user, xdc_x86_switch *);
bool xdc_x86_switch_case(const struct xxdecompiler_code_cache *, const xdc_x86_switch *, uint32_t i, uint64_t *to);
bool xdc_x86_call_ends(const uint8_t *code, const uint8_t *valid, size_t size, size_t next);
typedef struct xdc_x86_image {
    /* valid: nonzero per readable byte, or NULL. Real mode: 2 for a byte of a
     * word the loader relocates. x64: 3 for the last byte of a function, by the
     * file's own tables. */
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address;
    unsigned mode; /* 64, 32, or 16 (real mode; see segment). */
    bool saves; /* Watcom: a body preserves ECX, EDX and EBX it takes no argument in. */
    bool eax_free; /* The calling convention passes nothing in (R)AX. */
    bool sysv; /* x64: RSI, RDI and every XMM register are volatile, and there is no home area. */
    /* Real mode: the linear address of the code segment the bodies run in
     * (xdc_x86_decode_real). There a slot is 2 bytes, BX is as free as AX, CX
     * and DX, and a result is AL (8), AX (16) or DX:AX (32). */
    uint64_t segment;
    bool fastcall; /* x86-32 __fastcall: ECX read back from the slot it was pushed to is an argument. */
    xdc_x86_cache *cache; /* Or NULL. */
    /* Where proven jump tables go, or NULL: an indirect jump without an entry
     * here loses its paths. */
    const xdc_x86_jump_edge *edges;
    size_t edge_count;
    /* Calls through pointers whose prototype is stated: their results. */
    const struct xxdecompiler_source_indirect_call *sites;
    size_t site_count;
    bool site_reads; /* x64: a call stated in `sites` reads what it is stated to take, and nothing else (C++). */
    bool plain_cookie; /* The stack cookie need not be XORed with the frame: cl 14.00.40310 for x64 and Clang before 5 store it as it is (C++, so far). */
    bool site_pairs; /* x86-32: a result of 64 bits stated there is one, in EDX:EAX (C++, where the virtual functions say so). */
    bool cookie_import; /* Windows x64 COFF: the check is a call to an imported __security_check_cookie, not a body in the image. */
    uint64_t cookie_target; /* The address of that imported check (its stand-in), or 0. */
    /* Direct jumps stated to be calls whose result the body returns: what
     * they reach is another function, not more of this body. */
    const struct xxdecompiler_source_dest_override *dests; /* Where a tail in `tails` through a slot goes. */
    size_t dest_count;
    const struct xxdecompiler_source_flow_override *tails;
    size_t tail_count;
    /* x86-32 direct imports whose body may be an untyped placeholder. */
    const struct xxdecompiler_source_callee *callees;
    size_t callee_count;
    bool dos_fp_emulator;
    bool handler_results; /* Resolved direct calls in a flattened x86 C++ function. */
} xdc_x86_image;

/* The 64-bit shift helpers of the 32-bit Microsoft C runtime (EDX:EAX shifted
 * by CL, zero or sign for counts of 64 and more), recognized by their exact
 * bytes: 1 __allshl, 2 __aullshr, 3 __allshr, 0 anything else.
 * 4 is __RTC_CheckEsp (/RTC1): it returns with nothing changed unless a call
 * left the stack pointer wrong, which the stack proof excludes.
 * 32-bit Watcom's (XDC_X86_HELPER_WATCOM_*), recognized by their whole bodies:
 *   MUL        EDX:EAX = EDX:EAX * ECX:EBX
 *   UDIV, SDIV EDX:EAX = EDX:EAX / ECX:EBX and ECX:EBX = the remainder
 *   SHL, LSHR, ASHR  EDX:EAX shifted by the low six bits of EBX */
enum {
    XDC_X86_HELPER_WATCOM_MUL = 9, /* Up to 14: clear of the conversions, 5 to 8, and of 16 and 32 on. */
    XDC_X86_HELPER_WATCOM_UDIV,
    XDC_X86_HELPER_WATCOM_SDIV,
    XDC_X86_HELPER_WATCOM_SHL,
    XDC_X86_HELPER_WATCOM_LSHR,
    XDC_X86_HELPER_WATCOM_ASHR
};
unsigned xdc_x86_runtime_helper(const xdc_x86_image *, uint64_t address);
/* The routine that touches the pages of a large frame, by its exact bytes: EAX
 * is the size. It either changes nothing but the flags, and its caller moves
 * the stack pointer, or takes EAX from ESP itself and loses EAX. 0: neither. */
enum { XDC_X86_PROBE_KEEPS = 1, XDC_X86_PROBE_MOVES };
unsigned xdc_x86_stack_probe(const xdc_x86_image *, uint64_t address);
/* Microsoft's report of a failed /GS check on x86-32: it writes every register
 * to a context record of its own and ends the program. What it reads is no
 * argument, whatever its caller has there. 1: called without arguments;
 * 2: the inner one, which takes a code on the stack. 0: no such report. */
unsigned xdc_x86_security_report(const xdc_x86_image *, uint64_t address);
unsigned xdc_x86_watcom_helper(const xdc_x86_image *, uint64_t address);
/* 32-bit Watcom: the register pushed just before `at`, `before` bytes under
 * the return address, is popped back from that slot on every path to every
 * return, unchanged from there on, and nothing else reads or writes the slot.
 * Without `removes` a body that calls anything has no such proof. */
bool xdc_x86_watcom_saved(const xdc_x86_image *, uint64_t at, int r, int32_t before, unsigned (*removes)(const xdc_x86_image *, uint64_t callee));
uint32_t xdc_x86_watcom_live(const xdc_x86_image *, uint64_t at); /* Bit r + 8: r is used as an address or a counter. */
/* A MOV AL / PUSH AX argument whose high byte is provably unused. */
bool xdc_x86_byte_argument16(const xdc_x86_image *, uint64_t at, uint64_t target);
/* Real mode (image mode 16): the long-arithmetic routines of the 16-bit
 * compilers' libraries, recognized by their exact bytes as well. The low byte
 * is the operation; bits 8..15 are the registers (variables 0..7) it leaves
 * undefined besides its result.
 *   MUL        DX:AX = DX:AX * CX:BX
 *   SHL, LSHR, ASHR  DX:AX shifted by CL
 *   SDIV, UDIV, SREM, UREM  DX:AX = the long at SP + 0 by the long at SP + 4,
 *              both removed by the routine
 *   MUL_STACK  DX:AX = the product of those two
 *   SDIV_REG, UDIV_REG  DX:AX = DX:AX / CX:BX and CX:BX = the remainder
 *              unless the code calls CX or BX lost
 *   SREM_REG, UREM_REG  DX:AX = the remainder
 *   COPY       Borland's SCOPY@: CX bytes from the far pointer at SP + 0 to
 *              the one at SP + 4, both removed by the routine
 *   PUSH       Borland's SPUSH@: SP -= CX, then CX bytes from DX:AX to SS:SP,
 *              which the routine leaves there for the caller to remove */
enum {
    XDC_X86_HELPER16_MUL = 16,
    XDC_X86_HELPER16_SHL,
    XDC_X86_HELPER16_LSHR,
    XDC_X86_HELPER16_ASHR,
    XDC_X86_HELPER16_SDIV,
    XDC_X86_HELPER16_UDIV,
    XDC_X86_HELPER16_SREM,
    XDC_X86_HELPER16_UREM,
    XDC_X86_HELPER16_MUL_STACK,
    XDC_X86_HELPER16_SDIV_REG,
    XDC_X86_HELPER16_UDIV_REG,
    XDC_X86_HELPER16_SREM_REG,
    XDC_X86_HELPER16_UREM_REG,
    XDC_X86_HELPER16_COPY,
    XDC_X86_HELPER16_PUSH,
    /* An entry for a near call, which the routine turns into its far one. */
    XDC_X86_HELPER16_NEAR = 0x40000,
    /* The second operand (and the remainder) is in BX:CX, not CX:BX. */
    XDC_X86_HELPER16_PAIR_BC = 0x20000,
    /* A shift whose count is the whole of CX, not CL (Turbo C 1.0). */
    XDC_X86_HELPER16_COUNT_CX = 0x10000
};
/* Real mode: the stack probe of Lattice C 2 at this address, decoded as its
 * CMP SP, [limit] with the length of the whole probe; 0 when there is none
 * (xxdecompiler_pseudoc_x86_real.c). */
uint32_t xdc_x86_real_probe(const xdc_x86_image *, uint64_t address, cdisasm_instruction *);
/* Whether a routine of the 16-bit run-time library that checks the stack, or
 * ends the program when it is full, starts at the address. */
bool xdc_x86_real_check(const xdc_x86_image *, uint64_t address);
/* The length of the start [PUSH AX] MOV AX, N; CALL __STK [POP AX] of a
 * 16-bit Watcom function, or 0. */
unsigned xdc_x86_real_check_entry(const xdc_x86_image *, uint64_t address);
/* The kind of Watcom's __CHP: ST0 truncated to an integer, nothing else. */
#define XDC_X86_HELPER_CHOP 5
/* __ftol: EDX:EAX = ST0 truncated to a signed 64-bit integer, ST0 popped; ECX
 * and the flags are lost. __ftol2_sse: only EAX is stated, a signed 32-bit one. */
#define XDC_X86_HELPER_FTOL 6
#define XDC_X86_HELPER_FTOL32 7
/* __ftol that keeps ECX: Borland's, Pelles', Microsoft's first and LCC's. */
#define XDC_X86_HELPER_FTOL_ECX 8
/* MSVC __dtol3 truncates XMM0 to signed EDX:EAX and leaves ST0 alone. */
#define XDC_X86_HELPER_DTOL3 15
static inline bool xdc_x86_truncation_helper(unsigned kind)
{
    return (kind >= XDC_X86_HELPER_FTOL && kind <= XDC_X86_HELPER_FTOL_ECX) || kind == XDC_X86_HELPER_DTOL3;
}
/* The 64-bit arithmetic routines of the 32-bit compilers that take it in
 * registers, by their exact bytes: kind in bits 0..7, the registers left
 * undefined in bits 8..15, where the second operand is above. EDX:EAX is the
 * first operand and the result. */
enum {
    XDC_X86_HELPER32_MUL = 32,
    XDC_X86_HELPER32_SHL,
    XDC_X86_HELPER32_LSHR,
    XDC_X86_HELPER32_ASHR,
    XDC_X86_HELPER32_UDIV,
    XDC_X86_HELPER32_SDIV,
    XDC_X86_HELPER32_UREM,
    XDC_X86_HELPER32_SREM,
    XDC_X86_HELPER32_STACK = 0x10000,     /* At SP + 0, removed by the routine; else ECX:EBX, or the count CL. */
    XDC_X86_HELPER32_COUNT_BL = 0x20000,  /* The count in BL, taken modulo 64. */
    XDC_X86_HELPER32_REMAINDER = 0x40000, /* ECX:EBX = the remainder. */
    XDC_X86_HELPER32_STACK_PAIR = 0x80000, /* Both operands on the stack, dividend first. */
    XDC_X86_HELPER32_REMAINDER_BC = 0x100000, /* MSVC returns the remainder in EBX:ECX. */
    XDC_X86_HELPER32_CALLER_POP = 0x200000, /* cdecl: the caller removes the operands. */
};
static inline bool xdc_x86_wide_helper(unsigned helper) { return (helper & 0xff) >= XDC_X86_HELPER32_MUL; }
/* A scalar floating memory read, as opposed to a load of integer words. */
bool xdc_x86_real_floating_access(const cdisasm_instruction *);
/* A store to the first empty slot extends the live stack before any pop. */
bool xdc_x86_x87_store_extends(const cdisasm_instruction *, unsigned depth);
/* What an instruction other than CALL adds to the x87 stack depth, or
 * XDC_X86_X87_UNKNOWN. */
#define XDC_X86_X87_UNKNOWN INT32_MIN
int xdc_x86_x87_effect(const cdisasm_instruction *, unsigned depth);
/* One instruction of the image; 0 when it cannot be decoded. */
uint32_t xdc_x86_decode_at(const xdc_x86_image *, uint64_t address, cdisasm_instruction *);
/* The size of Watcom's stack check at a body's start (push size; call __CHK),
 * which changes no register, or 0. */
unsigned xdc_x86_stack_check(const xdc_x86_image *, uint64_t entry);
/* The function at `callee` is that check: it removes its one word and changes
 * nothing else. */
bool xdc_x86_is_stack_check(const xdc_x86_image *, uint64_t callee);
typedef struct xdc_x86_shared_calls {
    uint64_t begin, end; /* Address range reached from the actual entry. */
    uint64_t site[64], target[64];
    size_t count;
    bool overflow;
} xdc_x86_shared_calls;
/* Direct call targets in the code another function shares with the one of
 * `size` bytes at `entry`, which jumps into it: added to targets[]. */
bool xdc_x86_shared_end_calls(const xdc_x86_image *, uint64_t entry, uint64_t size, uint64_t *targets, size_t capacity, size_t *count, xdc_x86_shared_calls *shared);
/* Borland can inline a four-byte copy by pushing the high word
 * first. Require adjacent direct DS operands within one segment. */
static inline bool xdc_x86_word_pair16(const uint8_t *code, size_t at, uint16_t *offset)
{
    if (at < 8) return false;
    const uint8_t *p = code + at - 8;
    if (p[0] != 0xff || p[1] != 0x36 || p[4] != 0xff || p[5] != 0x36) return false;
    const unsigned high = p[2] | (unsigned)p[3] << 8;
    const unsigned low = p[6] | (unsigned)p[7] << 8;
    if (low > 0xfffc || high != low + 2) return false;
    *offset = (uint16_t)low;
    return true;
}
/* Keep the established word signature when a small argument is consumed
 * in full. A read of the last word alone says nothing about holes. */
static inline bool xdc_x86_structure16_needed(const xdc_x86_callee_contract *body, unsigned size, unsigned trailing)
{
    if (body->stack_pop || body->stack_slots > size / 2 + trailing || body->x87_slots) return false;
    if (trailing || body->frame_address || size > 16) return true;
    for (unsigned i = 0; i < size / 2; i++)
        if (!body->stack_bits[i] && !(body->stack_spanned >> i & 1)) return true;
    return false;
}
/* Borland pushes arguments right to left. Keep their declaration order here.
 * Each nonzero entry is a by-value copy, a zero is an ordinary word. */
typedef struct xdc_x86_arguments16 {
    unsigned count;
    uint16_t bytes[8];
} xdc_x86_arguments16;
bool xdc_x86_arguments16_infer(const xdc_x86_image *, uint64_t target, xdc_x86_arguments16 *);
static inline bool xdc_x86_arguments16_needed(const xdc_x86_callee_contract *body, const xdc_x86_arguments16 *args)
{
    if (!args->count) return false;
    unsigned words = 0;
    for (unsigned i = 0; i < args->count; i++) words += args->bytes[i] ? (args->bytes[i] + 1u) / 2 : 1;
    if (args->count == 1) return xdc_x86_structure16_needed(body, args->bytes[0], 0);
    return !body->stack_pop && body->stack_slots <= words && !body->x87_slots;
}
/* False only on allocation failure. */
bool xdc_x86_callee_scan(const xdc_x86_image *, uint64_t target, xdc_x86_callee_contract *);
/* Win64: complete _JUMP_BUFFER save returning zero. */
bool xdc_x64_keeps_context(const xdc_x86_image *, uint64_t target);
/* x86-32: saves the return address and preserved registers into a
 * caller-provided context, as setjmp does. */
bool xdc_x86_keeps_context(const xdc_x86_image *, uint64_t target);
/* x86-32: the Microsoft library's report of a failed check, which begins by
 * storing every register for the debugger, takes none of them as an argument
 * and ends the program. */
bool xdc_x86_reports_failure(const xdc_x86_image *, uint64_t target);
typedef struct xdc_x64_stack_copies {
    uint64_t next;
    uint32_t valid;
    int64_t offset[16];
} xdc_x64_stack_copies;
void xdc_x64_stack_aliases(xdc_x64_stack_copies *, cdisasm_instruction *);
/* x64 Windows: the calls of `target` in the function of `size` bytes at `entry`
 * and, for each, the words from [RSP + 32] on that some path may have written
 * since the last call: only those can be arguments of it. False on allocation
 * failure; *problem says why the words are not known. */
typedef struct xdc_x64_site_words {
    uint64_t address;
    unsigned words; /* Without a gap, from the first. */
    uint32_t doubles; /* x86-32: low words of explicit floating stores. */
    uint32_t dwords; /* x64: outgoing slots written as 32-bit integers. */
} xdc_x64_site_words;
bool xdc_x64_words_at(const xdc_x86_image *, uint64_t entry, uint64_t size, uint64_t target, const uint64_t *call_returns, size_t call_return_count, xdc_x64_site_words *sites,
                      size_t capacity, size_t *count, const char **problem);
/* x86-32: the same for the words from [ESP] on, pushed or stored there and not
 * yet taken by another call. More than the call passes may be counted, never
 * less. `room`: pushes that only make room. */
bool xdc_x86_words_at(const xdc_x86_image *, uint64_t start, uint64_t base, uint64_t size, uint64_t target, const uint64_t *call_returns, size_t call_return_count, const uint64_t *room, unsigned room_count,
                      xdc_x64_site_words *sites, size_t capacity, size_t *count, const char **problem);
/* The Microsoft stack cookie: a direct callee whose body begins by comparing
 * (R)CX with a variable that this body also loads. Both zero when absent. */
bool xdc_x86_cookie(const xdc_x86_image *, uint64_t entry, uint64_t *variable, uint64_t *check);
/* Bits of each incoming register that every path from `entry` to a direct call
 * of `callee` (or to the CALL instruction at that address) has already overwritten (0: possibly still the incoming value). */
bool xdc_x86_written_before(const xdc_x86_image *, uint64_t entry, uint64_t callee, unsigned gpr_bits[16], unsigned xmm_bits[16]);
/* Registers that on every path from `entry` to the CALL at `site` hold only
 * what an earlier call left in them (bit masks). `complete` is false, and the
 * masks empty, when a path could not be followed. */
typedef struct xdc_x86_leftovers {
    bool complete;
    uint32_t gpr, xmm;
    uint32_t gpr_cycle; /* Registers that every path from the site's own return back to the site leaves as the call left them. */
    uint32_t gpr_own;  /* Registers this body writes on some path to the site, with no call since. */
    uint32_t gpr_entry; /* Registers that on some path still hold what the body's caller left there. */
    uint32_t gpr_some; /* Registers this body puts nothing in on any path to the site, and an earlier call left something in on some path: no argument is there. */
    uint32_t gpr_left; /* Registers an earlier call left something in on some path. */
    uint32_t own_xmm; /* Registers that may still hold what the body's caller put there. */
    bool high_junk;   /* x86-32: EDX holds what a call left there that returns nothing in it. */
    bool second;      /* x86-32: EDX may hold the upper half of what the last call returned. */
} xdc_x86_leftovers;
bool xdc_x86_leftovers_at(const xdc_x86_image *, uint64_t entry, uint64_t site, xdc_x86_leftovers *);
#endif
