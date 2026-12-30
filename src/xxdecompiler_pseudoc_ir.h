/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_IR_H
#define XXDECOMPILER_PSEUDOC_IR_H
#include <stdbool.h>
#include <stdint.h>
/* Immediate of an undefined value that a function leaves in (R)AX as the last
 * thing before it returns: stack room given back, never a result. */
#define XDC_X64_NO_RESULT UINT64_C(0x4e4f524553)
/* The upper half of RAX behind a function of another file whose prototype says 32 bits. */
#define XDC_X64_DECLARED_HALF UINT64_C(0x4445434c)

/* Architecture-independent scalar facts. A defined bit has a valid runtime
 * value; a known bit additionally has a proven compile-time value. Unknown
 * defined bits are never treated as zero. Known bits are always defined.
 * This is the migrated scalar fact domain, not a complete CFG/SSA IR yet. */
typedef struct xdc_pc_bitvector {
    unsigned width; /* 1..64; zero denotes invalid/incompatible facts. */
    uint64_t defined;
    uint64_t known;
    uint64_t value;
} xdc_pc_bitvector;

uint64_t xdc_pc_width_mask(unsigned width);
xdc_pc_bitvector xdc_pc_bits(unsigned width, uint64_t defined, uint64_t known, uint64_t value);
bool xdc_pc_bits_constant(xdc_pc_bitvector value);
/* Signed quotient toward zero. Zero divisors and MIN/-1 remain undefined. */
xdc_pc_bitvector xdc_pc_bits_sdiv(xdc_pc_bitvector left, xdc_pc_bitvector right);
xdc_pc_bitvector xdc_pc_bits_wide_unsigned(const xdc_pc_bitvector *inputs, unsigned count);
/* The quotient of a divide that raises instead of returning an undefined one. */
xdc_pc_bitvector xdc_pc_bits_checked_div(xdc_pc_bitvector left, xdc_pc_bitvector right, bool is_signed);
/* Assemble one selected source byte per destination byte, little endian.
 * Offsets are packed 3-bit byte indices; count must be width/8, at most8.
 * Invalid widths, offsets or unused immediate bits return invalid facts. */
xdc_pc_bitvector xdc_pc_bits_byte_join(unsigned width, const xdc_pc_bitvector *inputs, unsigned count, uint64_t byte_offsets);
/* Raw x86 scalar SSE DIV result facts, conditional on successful completion.
 * Fully defined operands give a defined result. Exact zero/zero yields the
 * x86 negative indefinite NaN; exact normal finite nonzero/zero yields signed
 * infinity. All other values stay unknown across dynamic MXCSR settings.
 * This never models/removes the FP event, exception status, or traps. */
xdc_pc_bitvector xdc_pc_bits_x86_fp_div(xdc_pc_bitvector numerator, xdc_pc_bitvector denominator);
/* Meet at a CFG join: every retained fact must hold on both incoming edges. */
xdc_pc_bitvector xdc_pc_bits_join(xdc_pc_bitvector left, xdc_pc_bitvector right);
/* Bitwise &/|/^; invalid widths/operators return invalid facts, never guesses. */
xdc_pc_bitvector xdc_pc_bits_logic(xdc_pc_bitvector left, xdc_pc_bitvector right, char operation);
#endif
