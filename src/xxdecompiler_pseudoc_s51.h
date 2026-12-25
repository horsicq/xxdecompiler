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
 * too. AC and P have none: DA A, XCHD and a jump on P are refused, and so is
 * every special function register but those (ports, timers, SP, PSW as a
 * byte), and MOVX through R0 or R1, which needs the port P2.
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
 * has, in this order) and writes the others to variables of the called
 * function before the call: those are memory here like any other, written by
 * the caller and read by the function. So a function has one parameter or
 * none: the bytes of DPL, DPH, B, A that came in and are read (not only kept
 * and put back) where what is read reaches something, or are returned, up to
 * the last of them. The result is in the same registers: those the body has
 * written whole (put back as it was, too) and not read since, at every
 * return, from DPL on; a byte of that which rests on a register no caller
 * sets is left out. A register never touched is no result: a function that
 * returns its argument as it came has none here, and one that makes an
 * unsigned number wider a shorter one.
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
 * SDCC's __gptrget and __gptrput (a read or a write through a pointer that
 * says in B which memory it points to) are known by their bytes: they leave
 * DPH as it was, or 0 where B names the internal or the paged memory.
 *
 * A switch is the table of jumps SDCC writes after MOV DPTR,#table and
 * JMP @A+DPTR (LJMP or SJMP for each case): the cases are compared with A one
 * by one and the last one takes what is left, which holds where the compiler
 * checked the bound before the jump, as SDCC's code does. Any other jump
 * through a register is refused, and so is a return to an address the
 * function pushed (a call through a pointer). */
#define XDC_S51_CODE UINT32_C(0x21000000)
#define XDC_S51_XDATA UINT32_C(0x21010000)
#define XDC_S51_DATA UINT32_C(0x21020000)
typedef struct xdc_s51_image {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address; /* XDC_S51_CODE + the program's address of code[0]. */
} xdc_s51_image;
typedef struct xdc_s51_signature {
    unsigned parameter; /* Bytes of DPL, DPH, B, A the body takes: 0 to 4. */
    unsigned result;    /* Bytes of them it returns: 0 to 4. */
    bool complete;
} xdc_s51_signature;
/* A function the body calls, as the caller sees it. */
typedef struct xdc_s51_call {
    uint64_t target;
    unsigned parameter;    /* Bytes of DPL, DPH, B, A it takes. */
    unsigned result;       /* Bytes of them the callers read of it. */
    uint16_t may, must;    /* By register: R0..R7, A, B, DPL, DPH, CY, OV, F0, F1. */
    bool returns;
} xdc_s51_call;
typedef struct xdc_s51_input {
    xdc_x64_input base;  /* x86_32 must be set. One stack parameter or none. */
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
