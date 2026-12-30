/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_M68K_H
#define XXDECOMPILER_PSEUDOC_M68K_H
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_pseudoc_x86_callee.h"

/* Motorola 68000 (and the 68020 instructions a C compiler uses) for the source
 * pipeline.
 *
 * The lifter builds the same graph the x86-32 lifter builds, in the same
 * variable layout, so that the stack proof, signature recovery and printing
 * that follow need no third copy: a 68000 function is one with sixteen 32-bit
 * registers, arguments on the stack above the return address, and a result in
 * D0. The registers stand in the x86 variables as
 *
 *   variable  0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15
 *   register D0 D1 D2 A0 A7 A6 A1 D3 D4 D5 D6 D7 A2 A3 A4 A5
 *
 * (A7 where the x86 stack pointer is, A6 where its frame pointer is), and the
 * flags C, Z, N and V in CF, ZF, SF and OF. X has no variable: every
 * instruction that reads it is refused.
 *
 * Memory is big-endian and the graph's memory is little-endian, so a load is
 * the little-endian load of the same bytes with its bytes reversed
 * (BYTE_JOIN), and a store likewise. The printer shows that as BE16 and BE32.
 *
 * The function's own frame is the exception. Its cells are not objects of the
 * program: nothing but this function reads them, so their byte order is not
 * observable, and they are kept in the little-endian order the stack proof
 * expects (a value pushed is the value a callee takes as its argument). A
 * cell is four bytes, aligned from the incoming stack pointer; an access of n
 * bytes at big-endian offset o of its cell is the access at little-endian
 * offset 4 - o - n. That holds for every cell whose address the function never
 * forms. Where it does form one (LEA of a local, a frame register copied or
 * indexed), a pointer may go down from it to the start of its object as well
 * as up, so all the room the entry made for locals (SUBA from A7 or LINK,
 * after the saved registers) is memory other code may read, big-endian like
 * all other memory; what the function pushes under that room is no object.
 * An address at or above the saved registers (the address of an argument
 * included) is refused: those cells are kept little-endian. Which cell an
 * access names is known from the instructions alone: A7 and each register
 * copied from it are followed through every path. A function for which that
 * fails (a different depth on two paths, an access across two cells) is
 * refused.
 *
 * Calls. A callee without a prototype is followed through its instructions,
 * and so is every function it calls (to a depth, else it is refused). From
 * that come the cells it takes; whether it leaves a result (a call of a
 * function that leaves none does not make one); every register a return
 * leaves with another value than the entry's, which the caller then holds as
 * destroyed whatever the convention promises; and the registers and flags it
 * reads as its caller left them. A prototype of stack cells cannot state the
 * last, so such a callee is refused. A register put away as it came in and
 * taken back from the same cell is neither read nor changed.
 *
 * For a computed JSR there is no body to follow. Infer 32-bit operands from
 * complete long pushes matched to caller cleanup and model a result in D0.
 * For negative A6 vectors, show explicitly prepared D0-D7/A0-A4 operands in
 * register order. This is a calling convention approximation. The library's
 * source prototype and name are unknown.
 *
 * CC68K's callee has its arguments where A0 points, wherever that is; a
 * routine that reads them over its own A7 (the arithmetic helpers) has them
 * at the caller's A7. Which of the two a callee does is read from the
 * register each access goes through; one that does both is refused. A5 is
 * the base of the data in every function, and a function that changes it is
 * refused. */
enum {
    XDC_M68K_ABI_STACK = 0, /* Arguments at 4(A7); D0, D1, A0, A1 are free. */
    /* CC68K (LADsoft): the caller copies A7 to A0 before BSR and the callee
     * reads its arguments from there; D0-D2, A0 and A1 are free. */
    XDC_M68K_ABI_CC68K = 1
};
/* xdc_x64_callee.runtime_helper of a 68000 callee that takes its arguments
 * from A0 (CC68K), where the x86 values mean nothing. */
#define XDC_M68K_CALLEE_A0 0x100u
typedef struct xdc_m68k_input {
    xdc_x64_input base; /* x86_32 must be set. Stack parameters only. */
    unsigned abi;
    bool cpu020;        /* MULS.L, MULU.L, EXTB and scaled indexes are instructions. */
    bool a5_known;      /* A5 holds a5 throughout: the base of the image's data. */
    uint32_t a5;
} xdc_m68k_input;
bool xdc_m68k_lift(const xdc_m68k_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
/* The registers a call destroys and those a function must restore, as masks
 * of variables. */
uint32_t xdc_m68k_volatile(unsigned abi);
uint32_t xdc_m68k_preserved(unsigned abi);
/* Names of the sixteen register variables, for values the source must show
 * as a register's. */
extern const char *const xdc_m68k_register_names[16];

typedef struct xdc_m68k_image {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address;
    unsigned abi;
    bool cpu020;
} xdc_m68k_image;
/* What the body at target takes and leaves, read from its own instructions
 * and those of the functions it calls: stack_slots (the 4-byte argument cells
 * it reads), returns, result_bits (32 when every return follows a write of
 * D0, a call that leaves none not being one), gpr_written and complete. What
 * a prototype of stack cells cannot say leaves it incomplete, with the reason
 * in problem. False only on allocation failure. */
typedef struct xdc_m68k_callee {
    bool a0;          /* CC68K: the arguments are where A0 points, not over A7. */
    bool registers;   /* It reads a register, or the flags, as its caller left them. */
    uint32_t changed; /* Variables a return leaves with another value than the entry's. */
    const char *problem;
} xdc_m68k_callee;
bool xdc_m68k_callee_scan(const xdc_m68k_image *, uint64_t target, xdc_x86_callee_contract *, xdc_m68k_callee *more);
/* The same of the function being decompiled, for its signature. image, which
 * may be NULL, is where its callees are. */
bool xdc_m68k_own_scan(const xdc_m68k_image *image, const xdc_m68k_image *body, xdc_x86_callee_contract *);
/* Every direct BSR/JSR target of the function. False with *problem set when
 * the code cannot be followed. */
bool xdc_m68k_direct_call_targets(const xdc_m68k_image *function, uint64_t *targets, size_t capacity, size_t *count, const char **problem);
#endif
