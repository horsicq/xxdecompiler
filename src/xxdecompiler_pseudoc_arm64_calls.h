/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ARM64_CALLS_H
#define XXDECOMPILER_PSEUDOC_ARM64_CALLS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Caller-side AAPCS64 prototype recovery for a direct callee whose declaration
 * is unavailable: an explicit opt-in presentation model, never a proof of the
 * callee's real signature (the A64 counterpart of xdc_x64_call_prototype).
 *
 * Integer arguments are the longest X0..X7 prefix ending at the last register
 * written in the call's own straight-line segment; a W write is 32 bits. The
 * result is the first X0/W0 read after the call before any overwrite in that
 * segment, or the caller's own result width when the call is followed by a
 * return (including a callreturn flow override). Sites merge by maximum. */
typedef struct xdc_a64_call_prototype {
    unsigned integer_count;   /* X0.. prefix length, at most 8. */
    unsigned integer_bits[8]; /* 32 or 64 per position. */
    unsigned return_bits;     /* 0 for no observed result. */
    bool caller_result;       /* The result is (only) handed back as the caller's own. */
    bool fallthrough_result;  /* X0 still holds the result at a fall-through return after a conditional. */
    unsigned sites;
    bool integer_pointer[8]; /* An address in the caller's frame. */
} xdc_a64_call_prototype;

/* Distinct targets of reachable direct BL instructions, and of direct B
 * instructions at callreturn override addresses, in address order of first
 * site. Undecodable words end a path. */
bool xdc_a64_direct_call_targets(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error);
bool xdc_a64_infer_call_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint8_t *original,
                                  const uint64_t *call_returns, size_t call_return_count, uint64_t target, unsigned caller_return_bits,
                                  xdc_a64_call_prototype *out, const char **error);
/* The addresses of reachable BLR instructions, in address order. */
bool xdc_a64_indirect_call_sites(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *sites, size_t capacity, size_t *count, const char **error);
/* The same presentation model for one indirect call site: the BLR at `site`,
 * read on its own because an indirect target has no other sites to merge
 * with. `sites` is 0 when that address holds no reachable BLR. */
bool xdc_a64_infer_site_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                  size_t call_return_count, uint64_t site, unsigned caller_return_bits, xdc_a64_call_prototype *out, const char **error);
#endif
