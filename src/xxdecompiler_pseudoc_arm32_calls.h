/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ARM32_CALLS_H
#define XXDECOMPILER_PSEUDOC_ARM32_CALLS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Caller-side AAPCS32 prototype recovery for a direct callee whose declaration
 * is unavailable: an explicit opt-in presentation model, never a proof of the
 * callee's real signature (the ARM32 counterpart of xdc_a64_call_prototype).
 *
 * Arguments are the longest R0..R3 prefix ending at the last register written
 * in the call's own straight-line segment. The result is the first R0 read
 * after the call before any overwrite in that segment, or the caller's own
 * result when the call is followed by a return (including a callreturn flow
 * override or a tail branch). Sites merge by maximum.
 *
 * ARM32 differs from AArch64 in two ways this interface must respect: the
 * instructions are two or four bytes, not one aligned word, so the scan is
 * keyed by halfword with IT state carried along fallthrough as the lifter
 * carries it; and every instruction can be conditional, so an argument
 * register written under a predicate is only maybe prepared -- such a site
 * has no decidable prefix and the inference fails rather than counting it. */
typedef struct xdc_a32_call_prototype {
    unsigned integer_count; /* R0.. prefix length, at most 4. */
    unsigned return_bits;   /* 0 for no observed result (32 when observed). */
    bool caller_result;     /* The result is (only) handed back as the caller's own. */
    unsigned sites;
} xdc_a32_call_prototype;

/* Distinct targets of reachable direct BL/BLX instructions, and of direct B
 * instructions at callreturn override addresses or branching out of the
 * supplied code (tail calls), in address order of first site. */
bool xdc_a32_direct_call_targets(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint32_t address, unsigned mode, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error);
bool xdc_a32_infer_call_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint32_t address, unsigned mode, const uint64_t *call_returns,
                                  size_t call_return_count, uint64_t target, unsigned caller_return_bits, xdc_a32_call_prototype *out, const char **error);
#endif
