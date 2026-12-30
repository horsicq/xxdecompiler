/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_intrinsic.h"
#include <stddef.h>

#define POINTER8 "(volatile char *)"
#define POINTER16 "(volatile short *)"
#define POINTER32 "(volatile long *)"
#define POINTER64 "(volatile long long *)"
#define WIDTHS(base, name, note)                                                                                                                                               \
    [base] = {name "8", POINTER8, note "8 bits"}, [base + 1] = {name "16", POINTER16, note "16 bits"}, [base + 2] = {name, POINTER32, note "32 bits"}, [base + 3] = {name "64", POINTER64, note "64 bits"}
#define SEGMENT(base, name)                                                                                                                                                    \
    [base] = {name "byte", NULL, "<intrin.h>"}, [base + 1] = {name "word", NULL, "<intrin.h>"}, [base + 2] = {name "dword", NULL, "<intrin.h>"}, [base + 3] = {name "qword", NULL, "<intrin.h>"}
#define HIGHEST "the number of x's highest set bit, 0 for x = 0; "
#define LOWEST "the number of x's lowest set bit, 0 for x = 0; "
#define GCC "<intrin.h>; elsewhere "

static const struct {
    const char *name, *pointer, *note;
} intrinsics[XDC_INTRINSIC_COUNT] = {
    WIDTHS(XDC_INTRINSIC_ADD8, "_InterlockedExchangeAdd", GCC "__sync_fetch_and_add of "),
    WIDTHS(XDC_INTRINSIC_OR8, "_InterlockedOr", GCC "__sync_fetch_and_or of "),
    WIDTHS(XDC_INTRINSIC_AND8, "_InterlockedAnd", GCC "__sync_fetch_and_and of "),
    WIDTHS(XDC_INTRINSIC_XOR8, "_InterlockedXor", GCC "__sync_fetch_and_xor of "),
    WIDTHS(XDC_INTRINSIC_SWAP8, "_InterlockedExchange", GCC "__atomic_exchange_n of "),
    WIDTHS(XDC_INTRINSIC_COMPARE_SWAP8, "_InterlockedCompareExchange", GCC "__sync_val_compare_and_swap(p, comparand, exchange) of "),
    SEGMENT(XDC_INTRINSIC_READ_FS8, "__readfs"),
    SEGMENT(XDC_INTRINSIC_READ_GS8, "__readgs"),
    SEGMENT(XDC_INTRINSIC_WRITE_FS8, "__writefs"),
    SEGMENT(XDC_INTRINSIC_WRITE_GS8, "__writegs"),
    [XDC_INTRINSIC_INCREMENT32] = {"_InterlockedIncrement", POINTER32, GCC "__sync_add_and_fetch(p, 1) of 32 bits"},
    [XDC_INTRINSIC_INCREMENT64] = {"_InterlockedIncrement64", POINTER64, GCC "__sync_add_and_fetch(p, 1) of 64 bits"},
    [XDC_INTRINSIC_DECREMENT32] = {"_InterlockedDecrement", POINTER32, GCC "__sync_sub_and_fetch(p, 1) of 32 bits"},
    [XDC_INTRINSIC_DECREMENT64] = {"_InterlockedDecrement64", POINTER64, GCC "__sync_sub_and_fetch(p, 1) of 64 bits"},
    [XDC_INTRINSIC_BIT_SET32] = {"_interlockedbittestandset", POINTER32, "<intrin.h>"},
    [XDC_INTRINSIC_BIT_SET64] = {"_interlockedbittestandset64", POINTER64, "<intrin.h>"},
    [XDC_INTRINSIC_BIT_RESET32] = {"_interlockedbittestandreset", POINTER32, "<intrin.h>"},
    [XDC_INTRINSIC_BIT_RESET64] = {"_interlockedbittestandreset64", POINTER64, "<intrin.h>"},
    [XDC_INTRINSIC_HIGHEST_BIT32] = {"HIGHEST_BIT", NULL, HIGHEST "_BitScanReverse, 31 - __builtin_clz(x)"},
    [XDC_INTRINSIC_HIGHEST_BIT64] = {"HIGHEST_BIT64", NULL, HIGHEST "_BitScanReverse64, 63 - __builtin_clzll(x)"},
    [XDC_INTRINSIC_LOWEST_BIT32] = {"LOWEST_BIT", NULL, LOWEST "_BitScanForward, __builtin_ctz(x)"},
    [XDC_INTRINSIC_LOWEST_BIT64] = {"LOWEST_BIT64", NULL, LOWEST "_BitScanForward64, __builtin_ctzll(x)"},
    [XDC_INTRINSIC_FENCE] = {"_mm_mfence", NULL, "<emmintrin.h>"},
    [XDC_INTRINSIC_LOAD_FENCE] = {"_mm_lfence", NULL, "<emmintrin.h>"},
    [XDC_INTRINSIC_STORE_FENCE] = {"_mm_sfence", NULL, "<xmmintrin.h>"},
    [XDC_INTRINSIC_PAUSE] = {"_mm_pause", NULL, "<emmintrin.h>"},
    [XDC_INTRINSIC_TIME_STAMP] = {"__rdtsc", NULL, "<intrin.h>, <x86intrin.h>"},
    [XDC_INTRINSIC_CPUID] = {"CPUID_REGISTER", NULL, "register r (0 EAX, 1 EBX, 2 ECX, 3 EDX) of CPUID for EAX = leaf, ECX = subleaf; __cpuidex"},
    [XDC_INTRINSIC_XGETBV] = {"_xgetbv", NULL, "<immintrin.h>"},
    [XDC_INTRINSIC_FASTFAIL] = {"__fastfail", NULL, "<intrin.h>; int 0x29, does not return"},
    [XDC_INTRINSIC_IN8] = {"inportb", NULL, "read one byte from the I/O port"},
    [XDC_INTRINSIC_IN16] = {"inport", NULL, "read one word from the I/O port"},
    [XDC_INTRINSIC_OUT8] = {"outportb", NULL, "write one byte to the I/O port"},
    [XDC_INTRINSIC_OUT16] = {"outport", NULL, "write one word to the I/O port"},
    [XDC_INTRINSIC_CLI] = {"disable", NULL, "disable maskable interrupts"},
    [XDC_INTRINSIC_FULL_BARRIER] = {"__sync_synchronize", NULL, "full memory barrier"},
    [XDC_INTRINSIC_LONGJMP] = {"longjmp", NULL, "resumes at the saved context"},
    [XDC_INTRINSIC_SETJMP] = {"setjmp", NULL, "returns again after longjmp"},
    [XDC_INTRINSIC_ALLOCA_WIN64] = {"_alloca", NULL, "dynamic stack storage including 32 bytes for outgoing arguments"},
    [XDC_INTRINSIC_FAR16] = {"FAR16", NULL, "host pointer for a segment and 16-bit offset"},
    [XDC_INTRINSIC_ALLOCA] = {"__builtin_alloca", NULL, "aligned dynamic stack storage"},
    [XDC_INTRINSIC_STI] = {"enable", NULL, "enable maskable interrupts"},
};

const char *xdc_intrinsic_name(unsigned id)
{
    return id < XDC_INTRINSIC_COUNT ? intrinsics[id].name : NULL;
}
const char *xdc_intrinsic_pointer(unsigned id)
{
    return id < XDC_INTRINSIC_COUNT ? intrinsics[id].pointer : NULL;
}
const char *xdc_intrinsic_note(unsigned id)
{
    return id < XDC_INTRINSIC_COUNT ? intrinsics[id].note : NULL;
}
