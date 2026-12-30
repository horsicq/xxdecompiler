/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_Z80SDCC_H
#define XXDECOMPILER_PSEUDOC_Z80SDCC_H
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_pseudoc_x86_callee.h"

/* Z80 code of SDCC 4.x for the source pipeline.
 *
 * As with the 8080 and the AVR (xxdecompiler_pseudoc_i8080.h, _avr.h), the
 * lifter builds the graph the x86-32 lifter builds:
 *
 *   variable  0  1  2  3  5  6
 *   register DE BC HL  A IX IY
 *
 * each as its 16 (A: 8) bits extended with zeros, and the flags C, Z, S in
 * CF, ZF, SF. P/V is OF where an addition or a subtraction set it; where a
 * logical operation or a shift set it (parity) a jump on it is refused. H and
 * N have no variable (DAA is refused). The second register set is not
 * modeled. LD A,I sets P/V from IFF2, including across SDCC's PUSH/POP AF
 * around a critical section. Ports and interrupt controls are volatile.
 *
 * Memory. The program has 64 KB and its pointers are 16-bit numbers: the byte
 * at the program's address a is the byte at XDC_ZS_MEMORY + a, and a function
 * has the address XDC_ZS_MEMORY + its own.
 *
 * Arguments (__sdcccall(1), the convention of SDCC 4.2 and later). The first
 * is in A (8 bits), HL (16) or HL:DE (32); a second of 8 bits after one in A
 * is in L, a second of 16 bits after one in A or HL is in DE; the rest is on
 * the stack, the first lowest, a char as one byte. The result is A, DE or
 * HL:DE. A register says nothing of the type in it, so the source's
 * parameters are what the body reads before it writes it: A, HL and DE, those
 * of them it reads and in this order, then the incoming stack as 16-bit cells
 * (the bytes at 2 + 2k from the stack pointer), up to the last one read. Each
 * is an x86 stack argument, which is where the lifter makes them come from;
 * xdc_zs_signature says which is which, and the source carries that as a
 * comment. The result is returned as 32 bits when it is A or DE (extended
 * with zeros) and as 64 bits when it is HL:DE.
 *
 * The stack. The stack pointer and every address made from it (LD HL,n;
 * ADD HL,SP; the frame pointer IX) are followed through the instructions, so
 * each access of the frame is a cell at a fixed distance from the incoming
 * stack pointer. A frame address is no number of the program
 * as long as every use of it is such an access. A function that uses one as a
 * value (passes it, stores it, walks it through an array of the frame) is
 * lifted again with its frame in memory: the frame is then an object at
 * the stack pointer of the graph, its bytes are read and written there, and
 * its address is a 16-bit number like any other. A function may remove its
 * arguments itself (POP HL; POP AF; JP (HL)): the return address is followed
 * as such.
 *
 * Calls. A callee is followed through its instructions, with the functions
 * it calls: the registers and the stack bytes it reads before it writes them
 * are its arguments, the bytes it removes from the stack are known, and of
 * the registers it writes those the caller goes on to read are its result
 * (A, DE or HL:DE; anything else is refused).
 *
 * A call through a register. Nobody knows what the function called takes, so
 * it is given every place an argument may be in, as the machine has it there,
 * after the target itself, and its result is as wide as one can be. Only the
 * function itself may have such a call; a callee that has one is refused.
 * What was pushed right before it and is not read again may be arguments too
 * and is given as well. */
#define XDC_ZS_MEMORY UINT32_C(0x21000000)
#define XDC_ZS_PORT UINT32_C(0x21020000)
#define XDC_ZS_IFF UINT32_C(0x21030000)
#define XDC_ZS_I UINT32_C(0x21030001)
#define XDC_ZS_RETI UINT32_C(0x21030002)
typedef struct xdc_zs_image {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address; /* XDC_ZS_MEMORY + the program's address of code[0]. */
} xdc_zs_image;
/* Where a parameter is. */
enum { XDC_ZS_IN_A, XDC_ZS_IN_HL, XDC_ZS_IN_DE, XDC_ZS_IN_BC, XDC_ZS_IN_IY, XDC_ZS_IN_STACK /* the next cell of the stack */ };
typedef struct xdc_zs_signature {
    unsigned count;
    uint8_t where[16];
    unsigned result; /* 0, 8 (A), 16 (DE), 32 (HL:DE), or where the body does not say which: 24 (DE or A) or 40 (HL:DE or A). */
    bool complete;
} xdc_zs_signature;
/* The target of a call through a pair: this and the address of the instruction, beyond all memory. */
#define XDC_ZS_INDIRECT 0x100000u
/* A function the body calls, as the caller sees it. */
typedef struct xdc_zs_call {
    uint64_t target;
    uint16_t inputs, written; /* By register: B C D E H L F A IXH IXL IYH IYL. */
    unsigned stack_bytes;     /* Bytes above its return address that it reads. */
    int pop;                  /* Bytes it removes beyond the return address. */
    bool returns;
    unsigned result_bits;     /* What the callers read of it: 0, 8, 16 or 32; 64: HL:DE, and A from bit 32. */
    bool indirect;            /* Through a pair, its first argument, which is the address of the function called. */
    unsigned count;
    uint8_t where[16], bits[16]; /* Each argument: where it is, and 8 or 16 bits. */
} xdc_zs_call;
typedef struct xdc_zs_input {
    xdc_x64_input base; /* x86_32 must be set. Stack parameters only. */
    xdc_zs_image image; /* The whole program. */
} xdc_zs_input;
/* The bytes of the frame are variables of the graph, one each, from
 * XDC_ZS_FRAME0 on, where no address of the frame is a value, so nothing else
 * reaches them; else they are bytes of memory. A frame deeper than XDC_ZS_FRAME_LOW is refused. */
enum { XDC_ZS_FRAME_LOW = -1024, XDC_ZS_FRAME0 = XDC_X64_VARIABLES };
bool xdc_zs_lift(const xdc_zs_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
uint64_t xdc_zs_preserved(void);
extern const char *const xdc_zs_register_names[16];
/* What the body says of itself. What cannot be followed is left for the
 * lifter to refuse, with its reason. False only on allocation failure. */
bool xdc_zs_own_scan(const xdc_zs_image *program, const xdc_zs_image *body, xdc_x86_callee_contract *own, xdc_zs_signature *signature);
/* Every function the body calls. False with a problem, or on allocation
 * failure with none. */
bool xdc_zs_calls(const xdc_zs_image *program, const xdc_zs_image *body, xdc_zs_call *calls, size_t capacity, size_t *count, const char **problem);
#endif
