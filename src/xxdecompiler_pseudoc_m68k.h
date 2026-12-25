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
 * indexed), the cells from that address up to the saved registers are an
 * object other code may read through a pointer, and are big-endian like all
 * other memory. Which cell an access names is known from the instructions
 * alone: A7 and each register copied from it are followed through every path.
 * A function for which that fails (a different depth on two paths, an access
 * across two cells) is refused. */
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
/* What the body at target takes and leaves, read from its own instructions:
 * stack_slots (the 4-byte argument cells it reads), frame_address (it forms
 * the address of one), returns, result_bits (32 when every return follows a
 * write of D0), gpr_written and complete. *a0 is set when the body takes its
 * arguments from A0. False only on allocation failure. */
bool xdc_m68k_callee_scan(const xdc_m68k_image *, uint64_t target, xdc_x86_callee_contract *, bool *a0);
/* Every direct BSR/JSR target of the function. False with *problem set when
 * the code cannot be followed. */
bool xdc_m68k_direct_call_targets(const xdc_m68k_image *function, uint64_t *targets, size_t capacity, size_t *count, const char **problem);
#endif
