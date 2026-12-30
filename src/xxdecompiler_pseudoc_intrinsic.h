/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_INTRINSIC_H
#define XXDECOMPILER_PSEUDOC_INTRINSIC_H
#include <stdint.h>

/* Machine instructions C states only through the name its compilers give them
 * (an atomic update, a fence, a word of the thread's block). In the graph each
 * is a CALL with one of these numbers in `intrinsic`: a statement of its own
 * at its place, which no memory access moves across. */
typedef enum xdc_intrinsic {
    XDC_INTRINSIC_NONE = 0,
    /* Widths of 8, 16, 32 and 64 bits in a row. */
    XDC_INTRINSIC_ADD8,
    XDC_INTRINSIC_ADD16,
    XDC_INTRINSIC_ADD32,
    XDC_INTRINSIC_ADD64,
    XDC_INTRINSIC_OR8,
    XDC_INTRINSIC_OR16,
    XDC_INTRINSIC_OR32,
    XDC_INTRINSIC_OR64,
    XDC_INTRINSIC_AND8,
    XDC_INTRINSIC_AND16,
    XDC_INTRINSIC_AND32,
    XDC_INTRINSIC_AND64,
    XDC_INTRINSIC_XOR8,
    XDC_INTRINSIC_XOR16,
    XDC_INTRINSIC_XOR32,
    XDC_INTRINSIC_XOR64,
    XDC_INTRINSIC_SWAP8,
    XDC_INTRINSIC_SWAP16,
    XDC_INTRINSIC_SWAP32,
    XDC_INTRINSIC_SWAP64,
    XDC_INTRINSIC_COMPARE_SWAP8,
    XDC_INTRINSIC_COMPARE_SWAP16,
    XDC_INTRINSIC_COMPARE_SWAP32,
    XDC_INTRINSIC_COMPARE_SWAP64,
    XDC_INTRINSIC_READ_FS8,
    XDC_INTRINSIC_READ_FS16,
    XDC_INTRINSIC_READ_FS32,
    XDC_INTRINSIC_READ_FS64,
    XDC_INTRINSIC_READ_GS8,
    XDC_INTRINSIC_READ_GS16,
    XDC_INTRINSIC_READ_GS32,
    XDC_INTRINSIC_READ_GS64,
    XDC_INTRINSIC_WRITE_FS8,
    XDC_INTRINSIC_WRITE_FS16,
    XDC_INTRINSIC_WRITE_FS32,
    XDC_INTRINSIC_WRITE_FS64,
    XDC_INTRINSIC_WRITE_GS8,
    XDC_INTRINSIC_WRITE_GS16,
    XDC_INTRINSIC_WRITE_GS32,
    XDC_INTRINSIC_WRITE_GS64,
    /* 32 and 64 bits. */
    XDC_INTRINSIC_INCREMENT32,
    XDC_INTRINSIC_INCREMENT64,
    XDC_INTRINSIC_DECREMENT32,
    XDC_INTRINSIC_DECREMENT64,
    XDC_INTRINSIC_BIT_SET32,
    XDC_INTRINSIC_BIT_SET64,
    XDC_INTRINSIC_BIT_RESET32,
    XDC_INTRINSIC_BIT_RESET64,
    XDC_INTRINSIC_HIGHEST_BIT32,
    XDC_INTRINSIC_HIGHEST_BIT64,
    XDC_INTRINSIC_LOWEST_BIT32,
    XDC_INTRINSIC_LOWEST_BIT64,
    XDC_INTRINSIC_FENCE,
    XDC_INTRINSIC_LOAD_FENCE,
    XDC_INTRINSIC_STORE_FENCE,
    XDC_INTRINSIC_PAUSE,
    XDC_INTRINSIC_TIME_STAMP,
    XDC_INTRINSIC_CPUID,
    XDC_INTRINSIC_XGETBV,
    XDC_INTRINSIC_FASTFAIL,
    XDC_INTRINSIC_IN8,
    XDC_INTRINSIC_IN16,
    XDC_INTRINSIC_OUT8,
    XDC_INTRINSIC_OUT16,
    XDC_INTRINSIC_CLI,
    XDC_INTRINSIC_STI,
    XDC_INTRINSIC_FULL_BARRIER,
    XDC_INTRINSIC_ALLOCA,
    XDC_INTRINSIC_ALLOCA_WIN64,
    XDC_INTRINSIC_FAR16,
    XDC_INTRINSIC_SETJMP,
    XDC_INTRINSIC_LONGJMP,
    XDC_INTRINSIC_COUNT
} xdc_intrinsic;
/* The CALL's target: no address of a program, one for each. */
#define XDC_INTRINSIC_ADDRESS UINT64_C(0xffffffffffff0000)

/* The function's name; NULL for a number that names none. */
const char *xdc_intrinsic_name(unsigned);
/* The type its first argument, an address, is cast to; NULL where it takes none. */
const char *xdc_intrinsic_pointer(unsigned);
/* What the reader of the C needs to know of it: a comment's text. */
const char *xdc_intrinsic_note(unsigned);
#endif
