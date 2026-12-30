/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_S51_H
#define XXDECOMPILER_PSEUDOC_S51_H
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_pseudoc_x86_callee.h"

/* 8051 code of SDCC 4.x (-mmcs51, the small and the large model, functions
 * that are not reentrant) for the source pipeline.
 *
 * As with the other 8-bit processors, the lifter builds the graph the x86-32
 * lifter builds. Every register is a variable of 8 bits of its own (R0..R7 of
 * bank 0, A, B, DPL, DPH), CY is CF and OV is OF; F0 and F1 have variables
 * too. AC and P have none: DA A, XCHD and a jump on P are refused, as are
 * SP other than for the arguments of a call, PSW as a byte, and MOVX through
 * R0 or R1, which needs the port P2. Peripheral registers and their directly
 * addressable bits are volatile and distinct from indirect internal RAM.
 *
 * Memory. The 8051 has three address spaces, and the source has them one
 * after the other: the byte at the address a of the program (__code) is at
 * XDC_S51_CODE + a, of external memory (__xdata) at XDC_S51_XDATA + a, of
 * internal memory (__data, __idata) at XDC_S51_DATA + a. A function has the
 * address XDC_S51_CODE + its own.
 *
 * What is no memory of the source: the registers, though they are the bytes 0
 * to 7 of internal memory, and the stack, which is in internal memory too.
 * What the function pushes is a variable for each byte, and a pointer of the
 * program is taken not to lead to either (no pointer of a C program does).
 *
 * Arguments. SDCC passes the first in DPL, DPH, B and A (as many bytes as it
 * has, in this order; one of eight bytes has its upper half in R4..R7, which
 * is a second parameter here) and writes the others to variables of the called
 * function before the call: those are memory here like any other, written by
 * the caller and read by the function. So a function has one parameter or
 * none: the bytes of DPL, DPH, B, A that came in and are read (not only kept
 * and put back) where what is read reaches something, or are returned, up to
 * the last of them. The result is in the same registers: those the body has
 * written whole (put back as it was, too) and not consumed since, at every
 * return, from DPL on. JB and JNB can inspect a result bit without consuming
 * the byte. A byte of the result which rests on a register no caller
 * sets is left out. If both B and A hold fresh bytes above an unchanged
 * DPTR, the result includes that incoming low word. A function returning
 * its entire argument unchanged still has no result here.
 *
 * Calls. A called function is followed through its instructions, with the
 * functions it calls: the registers it reads before it writes them are its
 * argument, and what it writes is its result where the caller goes on to
 * read it. A register it writes on some ways only is given to it as well
 * where the caller reads it afterwards (what it leaves rests on what was
 * there); one it never changes, or puts back, is the caller's as before. A
 * function that reads a register or a flag other than DPL, DPH, B, A as its
 * caller left it is refused.
 *
 * SDCC's floating-point library takes its second operand from the stack. The
 * bytes a caller pushed and throws away right after a call, unread, are given
 * to the called function as parameters; a function that reads the stack
 * pointer and is called without any is refused. How far below its return
 * address a function reads is followed where it takes the address the way
 * that library does, so a function that calls the library has no arguments on
 * the stack itself. The library's one look at PSW as a byte (do F0 and F1
 * differ?) is known by its bytes.
 *
 * SDCC's __gptrget and __gptrput (a read or a write through a pointer that
 * says in B which memory it points to) are known by their bytes: they leave
 * DPH as it was, or 0 where B names the internal or the paged memory.
 *
 * A switch is the table of jumps SDCC writes after MOV DPTR,#table and
 * JMP @A+DPTR (LJMP or SJMP for each case), or two tables of the low and the
 * high bytes of the addresses, read by MOVC A,@A+PC: the cases are compared one
 * by one and the last one takes what is left, which holds where the compiler
 * checked the bound before the jump, as SDCC's code does. Any other jump
 * through a register is refused.
 *
 * A call through a pointer is a call of a place that pushes the two bytes of
 * the pointer and returns to them. Nobody knows what the function called
 * takes: it is given DPL, DPH, B, A and R4..R7 as the machine has them, after
 * the target itself, and its result is as many of them as are read. Only the
 * function itself may have such a call; a callee that has one is refused. */
#define XDC_S51_CODE UINT32_C(0x21000000)
#define XDC_S51_XDATA UINT32_C(0x21010000)
#define XDC_S51_DATA UINT32_C(0x21020000)
/* 0x2103xxxx is used for synthetic entry blocks. */
#define XDC_S51_SFR UINT32_C(0x21040000)
#define XDC_S51_SFR_BIT UINT32_C(0x21050000)
typedef struct xdc_s51_image {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address; /* XDC_S51_CODE + the program's address of code[0]. */
} xdc_s51_image;
typedef struct xdc_s51_signature {
    unsigned parameter; /* Bytes of DPL, DPH, B, A, R4..R7 the body takes: 0 to 8. More than four are two parameters. */
    unsigned result;    /* Bytes of them it returns: 0 to 4, or 8. */
    bool complete;
} xdc_s51_signature;
/* The target of a call through a pointer: XDC_S51_CODE, this and the address of the instruction, beyond all memory. */
#define XDC_S51_INDIRECT 0x100000u
/* A function the body calls, as the caller sees it. */
typedef struct xdc_s51_call {
    uint64_t target;
    unsigned parameter;    /* Bytes of DPL, DPH, B, A, R4..R7 it takes. */
    unsigned result;       /* Bytes of them the callers read of it. */
    uint16_t may, must;    /* By register: R0..R7, A, B, DPL, DPH, CY, OV, F0, F1. */
    bool returns;
    unsigned stacked;      /* Bytes it is given on the stack: a parameter for every four, after those of the registers. */
    bool indirect;         /* Through a pointer, which is its first argument, before all others. */
} xdc_s51_call;
/* So many bytes as parameters of up to four each, and the size of one. */
static inline unsigned xdc_s51_slots(unsigned bytes)
{
    return (bytes + 3) / 4;
}
static inline unsigned xdc_s51_slot_bits(unsigned bytes)
{
    return bytes == 1 ? 8 : bytes == 2 ? 16 : 32;
}
typedef struct xdc_s51_input {
    xdc_x64_input base;  /* x86_32 must be set. */
    xdc_s51_image image; /* The whole program. */
} xdc_s51_input;
/* The registers, the two flags the processor leaves to the program and the
 * bytes the function pushes are variables of the graph, from XDC_S51_REG0 on.
 * A function that pushes more than XDC_S51_STACK_CELLS bytes is refused. */
enum { XDC_S51_REG0 = XDC_X64_VARIABLES, XDC_S51_F0 = XDC_S51_REG0 + 12, XDC_S51_F1, XDC_S51_STACK0, XDC_S51_STACK_CELLS = 48 };
bool xdc_s51_lift(const xdc_s51_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
uint64_t xdc_s51_preserved(void);
extern const char *const xdc_s51_register_names[16];
/* What the body says of itself. What cannot be followed is left for the
 * lifter to refuse, with its reason. False only on allocation failure. */
bool xdc_s51_own_scan(const xdc_s51_image *program, const xdc_s51_image *body, xdc_x86_callee_contract *own, xdc_s51_signature *signature);
/* Every function the body calls. False with a problem, or on allocation
 * failure with none. */
bool xdc_s51_calls(const xdc_s51_image *program, const xdc_s51_image *body, xdc_s51_call *calls, size_t capacity, size_t *count, const char **problem);
#endif
