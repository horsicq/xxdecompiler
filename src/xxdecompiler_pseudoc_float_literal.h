/* Copyright (c) 2026 hors<horsicq@gmail.com> */

#ifndef XXDECOMPILER_PSEUDOC_FLOAT_LITERAL_H
#define XXDECOMPILER_PSEUDOC_FLOAT_LITERAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Target-typed DISPLAY spelling, not a portable executable C constant.
 * Finite IEEE binary32/64 values use the first %g precision (1..9/17) that
 * round-trips to the exact target bits under FE_TONEAREST. The spelling is
 * intentionally unsuffixed. Negative zero and nonfinite raw bits are retained;
 * the latter use FLOAT4_BITS/FLOAT8_BITS, including signaling NaN payloads.
 *
 * Returns false for an unsupported host format, non-C decimal separator,
 * invalid width/high bits, failed environment operations or insufficient space.
 * On failure, a nonempty valid output buffer is set to the empty string.
 * The caller's floating environment (rounding, flags and control state) and
 * errno are restored. No locale is changed; as with other locale-sensitive C
 * operations, the caller must not concurrently mutate the process locale.
 */
bool xdc_float_literal(uint64_t bits, unsigned width, char *out, size_t capacity);

/* Exact C99 hexadecimal literal from a little-endian x87 encoding. No host
 * floating-point conversion. Preserve special encodings as FLOAT10_BITS. */
bool xdc_float_literal_x87(const uint8_t bytes[10], char *out, size_t capacity);

#endif
