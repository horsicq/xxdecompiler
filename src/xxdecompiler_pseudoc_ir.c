/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_ir.h"

uint64_t xdc_pc_width_mask(unsigned width)
{
    if (!width || width > 64) return 0;
    return width == 64 ? UINT64_MAX : (UINT64_C(1) << width) - 1;
}

xdc_pc_bitvector xdc_pc_bits(unsigned width, uint64_t defined, uint64_t known, uint64_t value)
{
    xdc_pc_bitvector result = {0};
    uint64_t mask = xdc_pc_width_mask(width);
    if (!mask) return result;
    result.width = width;
    result.defined = defined & mask;
    result.known = known & result.defined;
    result.value = value & result.known;
    return result;
}

bool xdc_pc_bits_constant(xdc_pc_bitvector value)
{
    return value.width && value.width <= 64 && value.known == xdc_pc_width_mask(value.width);
}

xdc_pc_bitvector xdc_pc_bits_join(xdc_pc_bitvector left, xdc_pc_bitvector right)
{
    if (left.width != right.width) return (xdc_pc_bitvector){0};
    return xdc_pc_bits(left.width, left.defined & right.defined, left.known & right.known & ~(left.value ^ right.value), left.value);
}

xdc_pc_bitvector xdc_pc_bits_logic(xdc_pc_bitvector left, xdc_pc_bitvector right, char operation)
{
    uint64_t defined, known, value;
    if (left.width != right.width) return (xdc_pc_bitvector){0};
    defined = left.defined & right.defined;
    known = left.known & right.known;
    switch (operation) {
        case '&': {
            uint64_t zero = (left.known & ~left.value) | (right.known & ~right.value);
            defined |= zero;
            known |= zero;
            value = left.value & right.value;
            break;
        }
        case '|': {
            uint64_t one = (left.known & left.value) | (right.known & right.value);
            defined |= one;
            known |= one;
            value = left.value | right.value;
            break;
        }
        case '^': value = left.value ^ right.value; break;
        default: return (xdc_pc_bitvector){0};
    }
    return xdc_pc_bits(left.width, defined, known, value);
}

/* Compute magnitudes in the unsigned domain, including the signed minimum. */
xdc_pc_bitvector xdc_pc_bits_sdiv(xdc_pc_bitvector left, xdc_pc_bitvector right)
{
    unsigned width = left.width;
    uint64_t mask = xdc_pc_width_mask(width);
    if (!width || width > 64 || right.width != width) return xdc_pc_bits(width, 0, 0, 0);
    uint64_t sign = UINT64_C(1) << (width - 1);
    bool full = left.defined == mask && right.defined == mask;
    bool nonzero = (right.value & right.known) != 0;
    bool excludes_overflow = ((right.value ^ mask) & right.known) != 0 || ((left.value ^ sign) & left.known) != 0;
    if (!full || !nonzero || !excludes_overflow) return xdc_pc_bits(width, 0, 0, 0);
    if (!xdc_pc_bits_constant(left) || !xdc_pc_bits_constant(right)) return xdc_pc_bits(width, mask, 0, 0);
    uint64_t x = left.value, y = right.value, a = x & sign ? (UINT64_C(0) - x) & mask : x, b = y & sign ? (UINT64_C(0) - y) & mask : y;
    uint64_t value = a / b;
    if ((x ^ y) & sign) value = UINT64_C(0) - value;
    return xdc_pc_bits(width, mask, mask, value);
}

xdc_pc_bitvector xdc_pc_bits_checked_div(xdc_pc_bitvector left, xdc_pc_bitvector right, bool is_signed)
{
    uint64_t mask = xdc_pc_width_mask(left.width);
    if (!left.width || left.width > 64 || right.width != left.width || left.defined != mask || right.defined != mask) return xdc_pc_bits(left.width, 0, 0, 0);
    if (is_signed) {
        xdc_pc_bitvector exact = xdc_pc_bits_sdiv(left, right);
        if (exact.defined == mask) return exact;
    } else if (xdc_pc_bits_constant(left) && xdc_pc_bits_constant(right) && right.value) return xdc_pc_bits(left.width, mask, mask, left.value / right.value);
    return xdc_pc_bits(left.width, mask, 0, 0);
}

/* Both words depend on the complete operands. As with checked division
 * the result describes only a normally completed operation. */
xdc_pc_bitvector xdc_pc_bits_wide_unsigned(const xdc_pc_bitvector *a, unsigned count)
{
    if (!a || (count != 2 && count != 4)) return xdc_pc_bits(64, 0, 0, 0);
    for (unsigned i = 0; i < count; i++)
        if (a[i].width != 64 || a[i].defined != UINT64_MAX) return xdc_pc_bits(64, 0, 0, 0);
    return xdc_pc_bits(64, UINT64_MAX, 0, 0);
}

/* Exact bit provenance: no unselected source bit becomes defined or known. */
xdc_pc_bitvector xdc_pc_bits_byte_join(unsigned width, const xdc_pc_bitvector *a, unsigned count, uint64_t offsets)
{
    if (!a || (width != 8 && width != 16 && width != 32 && width != 64) || count != width / 8 || (offsets >> (count * 3))) return (xdc_pc_bitvector){0};
    uint64_t defined = 0, known = 0, value = 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned shift = (unsigned)((offsets >> (i * 3)) & 7) * 8;
        if (a[i].width < 8 || a[i].width > 64 || shift > a[i].width - 8) return (xdc_pc_bitvector){0};
        defined |= ((a[i].defined >> shift) & 255) << (i * 8);
        known |= ((a[i].known >> shift) & 255) << (i * 8);
        value |= ((a[i].value >> shift) & 255) << (i * 8);
    }
    return xdc_pc_bits(width, defined, known, value);
}

xdc_pc_bitvector xdc_pc_bits_x86_fp_div(xdc_pc_bitvector numerator, xdc_pc_bitvector denominator)
{
    unsigned width = numerator.width;
    if ((width != 32 && width != 64) || denominator.width != width) return xdc_pc_bits(0, 0, 0, 0);
    uint64_t mask = xdc_pc_width_mask(width);
    if (numerator.defined != mask || denominator.defined != mask) return xdc_pc_bits(width, 0, 0, 0);
    if (!xdc_pc_bits_constant(numerator) || !xdc_pc_bits_constant(denominator)) return xdc_pc_bits(width, mask, 0, 0);
    uint64_t sign = UINT64_C(1) << (width - 1), exponent = width == 32 ? UINT64_C(0x7f800000) : UINT64_C(0x7ff0000000000000);
    uint64_t left = numerator.value & ~sign, right = denominator.value & ~sign;
    if (!right) {
        if (!left) return xdc_pc_bits(width, mask, mask, width == 32 ? UINT64_C(0xffc00000) : UINT64_C(0xfff8000000000000));
        uint64_t e = left & exponent;
        if (e && e != exponent) return xdc_pc_bits(width, mask, mask, exponent | ((numerator.value ^ denominator.value) & sign));
    }
    return xdc_pc_bits(width, mask, 0, 0);
}
