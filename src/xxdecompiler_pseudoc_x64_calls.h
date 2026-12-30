/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_X64_CALLS_H
#define XXDECOMPILER_PSEUDOC_X64_CALLS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "xxdecompiler_pseudoc_x86_cache.h"
#include <xxdecompiler/xxdecompiler_source.h>

/* Caller-side System V AMD64 prototype recovery for a direct callee whose
 * declaration is unavailable. This is an explicit opt-in presentation model:
 * it never proves the callee's real signature, only which argument registers
 * this caller prepares and which result bits it observes.
 *
 * Integer arguments are the longest canonical RDI,RSI,RDX,RCX,R8,R9 prefix
 * ending at the last register written in the call's own basic block. Earlier
 * unwritten registers in that prefix are positional and keep the incoming
 * value (64 bits unless the caller declares that register narrower). Scalar
 * SSE arguments are XMM0..7 written by an explicit binary32/binary64 operation.
 * The result is the widest RAX (or XMM0) read reachable after the call before
 * any overwrite; an observed RET in a value-returning caller reads its width.
 * Every call site of the target is merged by maximum width/count. */
typedef struct xdc_x64_call_prototype {
    unsigned integer_count;   /* Canonical GPR prefix length, at most 6. */
    unsigned integer_bits[6]; /* 8/16/32/64 per canonical position. */
    bool integer_pointer[6];  /* Every site prepared this register with a 64-bit LEA address. */
    unsigned float_count;     /* XMM0.. prefix length, at most 8. */
    unsigned float_bits[8];   /* 32 or 64. */
    unsigned return_bits;     /* 0 for no observed result. */
    bool return_float;        /* XMM0 binary32/binary64 result. */
    unsigned sites;           /* Direct call sites merged. */
    /* Microsoft x64 only (the microsoft argument below). That convention
     * numbers argument *slots* rather than giving the integer and SSE classes
     * sequences of their own: slot i is RCX/RDX/R8/R9 or XMMi, and a floating
     * argument consumes the slot its position names. So the prefix is one
     * sequence of slots, each with its own class, and integer_count and
     * float_count above are left zero. */
    unsigned slot_count;   /* Argument slots prepared, at most 4. */
    unsigned slot_bits[4]; /* 8/16/32/64 per slot. */
    bool slot_float[4];    /* The slot is passed in XMMi. */
    bool slot_pointer[4];  /* Every site prepared it with a 64-bit LEA. */
} xdc_x64_call_prototype;

/* Distinct direct CALL targets in reachable decoded code, in address order of
 * their first call site. Undecodable bytes end a path (for example data after
 * a noreturn call) rather than failing the scan. */
/* call_returns: addresses whose direct CALL/JMP is a call that then returns
 * (flow override); such a JMP is a call site whose result is returned. */
bool xdc_x64_direct_call_targets(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache);
/* Argument registers written in the basic block of the CALL at site_address:
 * gpr_bits[r] is the write width of GPR r (0 if unwritten), xmm_bits[i] the
 * scalar SSE width of XMMi (0 unwritten, UINT_MAX non-scalar). */
bool xdc_x64_call_site_registers(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t site_address, unsigned gpr_bits[16], unsigned xmm_bits[16], const char **error, xdc_x86_cache *cache);
/* caller_return_bits/caller_return_float describe the caller's own result.
 * caller_parameter_bits[r] gives a declared incoming GPR width (0 if none),
 * indexed by xxdecompiler_pseudoc_register order. Allocation and decoder
 * failures set error; zero sites is a successful query. */
/* microsoft selects the Microsoft x64 convention: four positional slots in
 * RCX, RDX, R8, R9 or XMM0..3, as the lifter already reads variadic sites.
 * A slot a site prepares in both its GPR and its SSE register has no decidable
 * class, and a slot whose class differs between sites has no single one, so
 * both fail rather than choosing. */
bool xdc_x64_infer_call_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                  size_t call_return_count, uint64_t target, unsigned caller_return_bits, bool caller_return_float,
                                  const unsigned caller_parameter_bits[16], bool microsoft, const xxdecompiler_source_dest_override *dest_overrides, size_t dest_override_count,
                                  xdc_x64_call_prototype *out, const char **error, xdc_x86_cache *cache);
/* x86-32 (cdecl) counterparts: 32-bit decoding; stack-slot arguments. */
typedef struct xdc_x86_call_prototype {
    unsigned integer_count; /* 4-byte argument slots from the call's ESP, at most 16. */
    unsigned return_bits;   /* 0 for no observed EAX result. */
    unsigned sites;
    bool uncounted; /* At some call the caller does not remove exactly these words afterwards. */
    bool gap; /* Some words written at a call do not follow the others: the callee must tell the count. */
    /* The first of the calls, and the words the caller takes off the stack
     * after each, all it can have passed: 0 where that is not known. */
    struct {
        uint64_t address;
        unsigned words;
    } site[64];
} xdc_x86_call_prototype;
bool xdc_x86_direct_call_targets(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache);
bool xdc_x86_infer_call_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                  size_t call_return_count, uint64_t target, unsigned caller_return_bits, xdc_x86_call_prototype *out, const char **error, xdc_x86_cache *cache);
/* Real mode (x86-16) counterparts: 2-byte slots; `segment` is the linear
 * address of the code segment (xdc_x86_decode_real). */
bool xdc_x86_real_direct_call_targets(uint64_t segment, bool dos_fp_emulator, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                      size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache);
bool xdc_x86_real_infer_call_prototype(uint64_t segment, bool dos_fp_emulator, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                       size_t call_return_count, uint64_t target, unsigned caller_return_bits, xdc_x86_call_prototype *out, const char **error, xdc_x86_cache *cache);
#endif
