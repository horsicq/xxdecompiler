/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_X86_CALLEE_H
#define XXDECOMPILER_PSEUDOC_X86_CALLEE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <cdisasm/cdisasm.h>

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
    bool home_only[16];     /* Only ever stored to its own home slot (Microsoft x64). */
    unsigned xmm_bits[16];  /* 32, 64, or 128 for a whole-register read. */
    unsigned stack_slots;   /* Incoming slots read: 4 bytes on x86-32, 8 on x64 past the home area. */
    unsigned stack_pop;     /* Bytes the return removes beyond the return address. */
    bool stack_pop_known;
    unsigned stack_bits[16]; /* Widest read of each incoming slot. */
    uint64_t room[8];        /* x86-32: pushes before any branch of a register that holds nothing. */
    unsigned room_count;
    unsigned room_eax;       /* Bit i: room[i] pushes (R)AX under a convention that passes nothing in it. */
    uint32_t gpr_written, xmm_written; /* Registers any path writes; complete only when `complete`. */
    unsigned float_slots, integer_slots; /* Bit i: slot i is read as a scalar IEEE value / otherwise. */
    unsigned wide_slots;     /* Bit i: an 8-byte access starts at slot i (x86-32). */
    bool frame_address;      /* The address of the incoming area is taken (a variadic body). */
    bool path_lost;         /* A path could not be followed (rather than an effect described). */
    bool returns;           /* Some path returns. */
    /* A result left for the caller: on every return the register holds a value
     * this body computed, and on some return nothing in the body has used it.
     * A value also stored counts as left; one compared or addressed through
     * does not. */
    unsigned result_bits;   /* RAX: 32 or 64 (on x86-32, 64 is EDX:EAX); 0 for none. */
    unsigned float_bits;    /* x64 XMM0: 32 or 64; 0 for none. */
    unsigned x87_result;    /* 1 when every return leaves exactly one x87 value. */
    bool x87_unknown;       /* The x87 stack effect is not that: a helper taking ST0, say. */
    bool far_return;        /* Real mode: the body returns with RETF, so its arguments start 4 bytes up. */
    bool far_mixed;         /* Real mode: some returns are far and some near. */
    unsigned stack_written; /* Bit i: the body writes its incoming stack slot i (a parameter it changes in place). */
} xdc_x86_callee_contract;

typedef struct xdc_x86_image {
    const uint8_t *code, *valid; /* valid: nonzero per readable byte, or NULL. Real mode: 2 for a byte of a word the loader relocates. */
    size_t size;
    uint64_t address;
    unsigned mode; /* 64, 32, or 16 (real mode; see segment). */
    bool saves; /* Watcom: a body preserves ECX, EDX and EBX it takes no argument in. */
    bool eax_free; /* The calling convention passes nothing in (R)AX. */
    bool sysv; /* x64: RSI, RDI and every XMM register are volatile, and there is no home area. */
    /* Real mode: the linear address of the code segment the bodies run in
     * (xdc_x86_decode_real). There a slot is 2 bytes, BX is as free as AX, CX
     * and DX, and a result is AX (16) or DX:AX (32). */
    uint64_t segment;
} xdc_x86_image;

/* The 64-bit shift helpers of the 32-bit Microsoft C runtime (EDX:EAX shifted
 * by CL, zero or sign for counts of 64 and more), recognized by their exact
 * bytes: 1 __allshl, 2 __aullshr, 3 __allshr, 0 anything else.
 * 4 is __RTC_CheckEsp (/RTC1): it returns with nothing changed unless a call
 * left the stack pointer wrong, which the stack proof excludes. */
unsigned xdc_x86_runtime_helper(const xdc_x86_image *, uint64_t address);
/* Real mode (image mode 16): the long-arithmetic routines of the 16-bit
 * compilers' libraries, recognized by their exact bytes as well. The low byte
 * is the operation; bits 8..15 are the registers (variables 0..7) it leaves
 * undefined besides its result.
 *   MUL        DX:AX = DX:AX * CX:BX
 *   SHL, LSHR, ASHR  DX:AX shifted by CL
 *   SDIV, UDIV, SREM, UREM  DX:AX = the long at SP + 0 by the long at SP + 4,
 *              both removed by the routine
 *   MUL_STACK  DX:AX = the product of those two
 *   SDIV_REG, UDIV_REG  DX:AX = DX:AX / CX:BX and CX:BX = the remainder */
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
    /* A shift whose count is the whole of CX, not CL (Turbo C 1.0). */
    XDC_X86_HELPER16_COUNT_CX = 0x10000
};
/* Real mode: the stack probe of Lattice C 2 at this address, decoded as its
 * CMP SP, [limit] with the length of the whole probe; 0 when there is none
 * (xxdecompiler_pseudoc_x86_real.c). */
uint32_t xdc_x86_real_probe(const xdc_x86_image *, uint64_t address, cdisasm_instruction *);
/* One instruction of the image; 0 when it cannot be decoded. */
uint32_t xdc_x86_decode_at(const xdc_x86_image *, uint64_t address, cdisasm_instruction *);
/* The size of Watcom's stack check at a body's start (push size; call __CHK),
 * which changes no register, or 0. */
unsigned xdc_x86_stack_check(const xdc_x86_image *, uint64_t entry);
/* False only on allocation failure. */
bool xdc_x86_callee_scan(const xdc_x86_image *, uint64_t target, xdc_x86_callee_contract *);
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
} xdc_x86_leftovers;
bool xdc_x86_leftovers_at(const xdc_x86_image *, uint64_t entry, uint64_t site, xdc_x86_leftovers *);
#endif
