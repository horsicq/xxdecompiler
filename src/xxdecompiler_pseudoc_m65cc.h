/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_M65CC_H
#define XXDECOMPILER_PSEUDOC_M65CC_H
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_pseudoc_x86_callee.h"

/* 6502 code of cc65 for the source pipeline.
 *
 * As with the Z80 and the AVR (xxdecompiler_pseudoc_z80sdcc.h, _avr.h), the
 * lifter builds the graph the x86-32 lifter builds:
 *
 *   variable  1  2  3
 *   register  X  Y  A
 *
 * each as its 8 bits extended with zeros, and the flags C, Z, N, V in CF, ZF,
 * SF, OF (C as the 6502 has it: set where a subtraction did not borrow).
 * Decimal mode, interrupts and the undocumented instructions are refused.
 *
 * Memory. The program has 64 KB and its pointers are 16-bit numbers: the byte
 * at the program's address a is the byte at XDC_M65_MEMORY + a, and a function
 * has the address XDC_M65_MEMORY + its own.
 *
 * The runtime's zero page. cc65 keeps 26 bytes there, in this order: the C
 * stack pointer (2), sreg (2), regsave (4), ptr1..ptr4 (8), tmp1..tmp4 (4)
 * and regbank (6). xdc_m65_program.zp is the address of the first. The
 * 24 after the stack pointer are variables of the graph, one each: a caller
 * reads none of them but sreg (the high half of a long result), and regbank
 * comes back as it was, which the walk proves.
 *
 * The C stack. The stack pointer is two bytes of memory and the code adds to
 * them a byte at a time, with the carry in a flag and a branch. The walk
 * follows the pointer as the pointer on entry plus a constant: the low byte
 * on entry is unknown, so it keeps the set of values that byte may have on
 * the path at hand (256 bits), a branch on a carry of the pointer's
 * arithmetic divides the set, and the high byte is the high byte of entry + k
 * where every value left in the set agrees. Both ways of such a branch must
 * do nothing but that arithmetic until they meet, and one of them is lifted.
 * So each access (c_sp),Y with a known Y is a byte at a fixed distance from
 * the incoming pointer, and those bytes are variables of the graph. A
 * function that uses an address of the C stack as a value (passes it, stores
 * it, indexes it with a value that is not constant) is lifted again with that
 * stack in memory, at the stack pointer of the graph.
 *
 * The runtime. cc65's code calls its runtime for nearly everything (pushax,
 * ldaxysp, tosaddax, incsp4, ...). The routines are not described here by
 * name: each is followed through its own instructions, call by call, as if
 * its code stood in the function, which is exact whatever the library's
 * version is. The C functions the program names (xdc_m65_program.functions)
 * are not followed into: a call of one is a call.
 *
 * Arguments (cc65's fastcall). The arguments are pushed on the C stack, the
 * first highest, a char as one byte; the last is in A (8 bits), A/X (16) or
 * A/X with sreg (32). The callee removes them. The result is A/X, with sreg
 * for 32 bits. Nothing in the code says which of these a function has, so the
 * source's parameters are: the bytes the function removes from the C stack as
 * 16-bit cells from the highest down (an odd byte last), then A/X where the
 * body reads either before writing it, then sreg likewise. Each is an x86
 * stack argument, which is where the lifter makes them come from;
 * xdc_m65_signature says which is which, and the source carries that as a
 * comment. The result is A/X (returned as 32 bits, extended with zeros) where
 * every return leaves numbers there and some return one the body made; with
 * sreg (64 bits) where some return leaves there what the body wrote and has
 * not read since.
 *
 * Calls. A C function that is called is followed through its instructions
 * the same way: the bytes of the C stack it removes are its arguments, with
 * A/X and sreg where it reads them, and its result is what its own returns
 * leave. A call through a pointer (JSR jmpvec, the JMP whose operand the code
 * has written) is given all that was pushed after the pointer, A/X and
 * sreg: nobody knows what the function called takes. */
#define XDC_M65_MEMORY UINT32_C(0x21000000)
typedef struct xdc_m65_image {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address; /* XDC_M65_MEMORY + the program's address of code[0]. */
} xdc_m65_image;
typedef struct xdc_m65_program {
    xdc_m65_image image;       /* The whole program. */
    unsigned zp;               /* Where the runtime's zero page starts: the C stack pointer. */
    const uint64_t *functions; /* XDC_M65_MEMORY + the address of each C function. */
    size_t function_count;
} xdc_m65_program;
/* Where a parameter is. */
enum { XDC_M65_IN_STACK /* the next cell of the C stack, downwards */, XDC_M65_IN_AX, XDC_M65_IN_SREG, XDC_M65_IN_VECTOR /* the word of memory a call through a pointer jumps by */ };
/* The target of such a call: XDC_M65_MEMORY, this and the address of the instruction, beyond all memory. */
#define XDC_M65_INDIRECT 0x100000u
typedef struct xdc_m65_signature {
    unsigned count;
    uint8_t where[40];
    unsigned stack_bytes; /* What the function removes from the C stack. */
    unsigned result;      /* 0, 16 (A/X) or 32 (sreg:A/X). */
    bool complete;
} xdc_m65_signature;
/* A function the body calls, as the caller sees it. */
typedef struct xdc_m65_call {
    uint64_t target;
    unsigned stack_bytes; /* Bytes of the C stack it takes and removes. */
    bool ax, sreg;        /* It reads A/X, sreg. */
    bool returns, keeps;  /* keeps: regbank comes back as it was. */
    bool indirect;        /* Through a pointer, its first argument. */
    uint16_t vector;      /* Where in memory that is. */
    unsigned result_bits; /* 0, 16 or 32. */
    unsigned count;
    uint8_t where[40], bits[40]; /* Each argument: where it is, and 8 or 16 bits. */
} xdc_m65_call;
typedef struct xdc_m65_input {
    xdc_x64_input base; /* x86_32 must be set. Stack parameters only. */
    xdc_m65_program program;
} xdc_m65_input;
/* The runtime's zero page after the stack pointer, the hardware stack and the
 * bytes of the C stack are variables of the graph, from XDC_M65_ZP0 on. A
 * frame deeper than XDC_M65_FRAME_LOW is refused. */
enum { XDC_M65_FRAME_LOW = -1024, XDC_M65_ZP0 = XDC_X64_VARIABLES, XDC_M65_HW0 = XDC_M65_ZP0 + 24, XDC_M65_FRAME0 = XDC_M65_HW0 + 12 };
bool xdc_m65_lift(const xdc_m65_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
uint64_t xdc_m65_preserved(void);
extern const char *const xdc_m65_register_names[16];
/* What the body says of itself. What cannot be followed is left for the
 * lifter to refuse, with its reason. False only on allocation failure. */
bool xdc_m65_own_scan(const xdc_m65_program *program, const xdc_m65_image *body, xdc_x86_callee_contract *own, xdc_m65_signature *signature);
/* Every C function the body calls. False with a problem, or on allocation
 * failure with none. */
bool xdc_m65_calls(const xdc_m65_program *program, const xdc_m65_image *body, xdc_m65_call *calls, size_t capacity, size_t *count, const char **problem);
#endif
