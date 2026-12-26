/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_AVR_H
#define XXDECOMPILER_PSEUDOC_AVR_H
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_pseudoc_x86_callee.h"

/* AVR code of avr-gcc for the source pipeline.
 *
 * As with the 8080 (xxdecompiler_pseudoc_i8080.h), the lifter builds the
 * graph the x86-32 lifter builds. A register pair r(2k):r(2k+1) stands in one
 * x86 variable as its 16 bits extended with zeros (avr-gcc keeps every value
 * of two or more bytes in registers that start at an even one):
 *
 *   variable   0   1   2   3   5   6   7   8   9  10  11  12  13  14  15
 *   pair     r24 r22 r20 r18 r28 r26 r30 r16 r14 r12 r10  r8  r6  r4  r2
 *
 * and r0 and r1 each in a variable of their own after the x86 ones. The flags
 * C, Z, N and V are CF, ZF, SF and OF, and T is PF; S is N xor V where it is
 * read. The half carry and the interrupt flag have no variable: what reads or
 * sets them is refused (but the CLI of the sequence that sets the stack
 * pointer).
 *
 * Memory. The data space is 64 KB and a pointer is a 16-bit number: the byte
 * at the data address a is the byte at XDC_AVR_DATA + a. The registers and the
 * ports, which the processor also shows at the first addresses of that space,
 * are not memory here: a pointer is taken to point at an object of the
 * program. Program memory is held from XDC_AVR_FLASH, and a function has the
 * address XDC_AVR_FLASH + its byte address there. Only the table of a switch
 * is read from it.
 *
 * Arguments. avr-gcc passes them in r25 down to r8, each in as many
 * registers as it has bytes and starting at an even one; the result is r24
 * (one byte), r25:r24, or r25..r22 (four bytes). A register says nothing of
 * the type that travels in it, so the source's parameters are the register
 * pairs the body reads before it writes them, as 16-bit cells, the pair of
 * r24 first: an x86 stack argument each, which is where the lifter makes the
 * pairs come from. A long is two of them, the high half first. The result is
 * returned as 32 bits when it is r25:r24 or r24 (extended with zeros) and as
 * 64 bits when it is the four bytes r25..r22.
 *
 * The stack. The stack pointer, and the frame pointer Y made from it, are
 * followed through the instructions, so each access of the function's frame
 * is a cell at a fixed distance from the incoming stack pointer: a local of
 * the x86 frame. A frame address is no number of the program
 * as long as every use of it is such an access. A function that uses one as a
 * value (passes it, stores it, walks it through an array of the frame) is
 * lifted again with its frame in memory: the frame is then an object at
 * the stack pointer of the graph, its bytes are read and written there, and
 * its address is a 16-bit number like any other. A function that reads an
 * argument from the stack is refused.
 *
 * Calls. A callee is followed through its instructions, with the functions
 * it calls: the registers it reads before it writes them are its arguments
 * (for the routines of libgcc, which keep no convention, whichever they are),
 * and the registers it writes are lost to its caller, except those of the
 * result registers the caller goes on to read: they are its result.
 *
 * A call through a register. Nobody knows what the function called takes, so
 * it is given every place an argument may be in, as the machine has it there,
 * after the target itself, and its result is as wide as one can be. Only the
 * function itself may have such a call; a callee that has one is refused. */
#define XDC_AVR_DATA UINT32_C(0x21000000)
#define XDC_AVR_FLASH UINT32_C(0x21010000)
enum { XDC_AVR_R0 = XDC_X64_VARIABLES, XDC_AVR_R1, XDC_AVR_VARIABLES };
#define XDC_AVR_WHOLE UINT32_C(0x80000000)
typedef struct xdc_avr_image {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address; /* XDC_AVR_FLASH + the byte address of code[0] in program memory. */
    /* Byte addresses of the library's routines that C calls as functions
     * (__addsf3): whatever such a routine reads of r0, r26, r27, r30 or r31
     * before it sets it, it does not take from its caller. avr-libc's float
     * add shifts r31 on a path where it has not set it and ignores the bits.
     * XDC_AVR_WHOLE is set in the address of one that returns eight bytes; what
     * another leaves in r18..r21 is no result. */
    const uint32_t *callable;
    size_t callable_count;
    bool narrow_result; /* The function's own result is taken for 32 bits at most. */
} xdc_avr_image;
/* Whether the name is one of those routines, and whether that one returns eight bytes. */
bool xdc_avr_callable(const char *name);
bool xdc_avr_callable_whole(const char *name);
/* Where a call through a register has its target: this and the byte address of the instruction, beyond all program memory. */
#define XDC_AVR_INDIRECT 0x100000u
/* A function the body calls, as the caller sees it. */
typedef struct xdc_avr_call {
    uint64_t target;
    uint32_t inputs, written; /* By register r0..r31. */
    bool returns, complete;
    const char *problem;
    unsigned result_bits;     /* 0, 8 (r24), 16 (r25:r24), 32 (r25..r22) or 64 (r25..r18). */
    unsigned count;           /* Arguments: a register pair each. */
    uint8_t pair[16];         /* The pair's even register. */
    uint8_t bits[16];         /* 8: only the even register is read. */
    bool indirect;            /* ICALL, IJMP: the first argument (Z) is the word address of the function called. */
} xdc_avr_call;
typedef struct xdc_avr_input {
    xdc_x64_input base; /* x86_32 must be set. Stack parameters only. */
    xdc_avr_image image; /* Program memory. */
} xdc_avr_input;
bool xdc_avr_lift(const xdc_avr_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
uint64_t xdc_avr_preserved(void);
extern const char *const xdc_avr_register_names[16];
/* What the body says of itself: its parameters as stack slots, its result.
 * What cannot be followed is left for the lifter to refuse, with its reason.
 * False only on allocation failure. */
bool xdc_avr_own_scan(const xdc_avr_image *program, const xdc_avr_image *body, xdc_x86_callee_contract *own);
unsigned xdc_avr_own_result(const xdc_avr_image *program, const xdc_avr_image *body);
/* Every function the body calls. False with a problem, or on allocation
 * failure with none. */
bool xdc_avr_calls(const xdc_avr_image *program, const xdc_avr_image *body, xdc_avr_call *calls, size_t capacity, size_t *count, const char **problem);
#endif
