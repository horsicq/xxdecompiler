/* Copyright (c) 2026 hors<horsicq@gmail.com> */

#include "xxdecompiler_pseudoc_float_literal.h"

#include <errno.h>
#include <fenv.h>
#include <float.h>
#include <inttypes.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__clang__)
#pragma STDC FENV_ACCESS ON
#endif

bool xdc_float_literal_x87(const uint8_t bytes[10], char *out, size_t capacity)
{
    if (!bytes || !out || !capacity) return false;
    uint64_t significand = 0;
    for (unsigned i = 0; i < 8; ++i) significand |= (uint64_t)bytes[i] << (8 * i);
    const unsigned high = (unsigned)bytes[8] | (unsigned)bytes[9] << 8;
    const unsigned biased = high & 0x7fff;
    const char *sign = high >> 15 ? "-" : "";
    int written;
    if (biased == 0x7fff || (biased && !(significand >> 63))) {
        /* NaN payloads, infinity and unsupported "unnormal" encodings. */
        written = snprintf(out, capacity, "FLOAT10_BITS(0x%04x, 0x%016" PRIx64 "ULL)", high, significand);
    } else if (!significand) written = snprintf(out, capacity, "%s0.0L", sign);
    else {
        /* The integer bit is explicit. Subnormals and pseudo-denormals
         * use the same exponent as the least positive normal number. */
        int exponent = (biased ? (int)biased : 1) - 16383 - 63;
        while (!(significand & 1)) {
            significand >>= 1;
            ++exponent;
        }
        written = snprintf(out, capacity, "%s0x%" PRIx64 "p%+dL", sign, significand, exponent);
    }
    if (written >= 0 && (size_t)written < capacity) return true;
    *out = 0;
    return false;
}

static bool fl_host_format(void)
{
    const float one4 = 1.0f, zero4 = -0.0f;
    const double one8 = 1.0, zero8 = -0.0;
    uint32_t f, zf;
    uint64_t d, zd;
    if (sizeof(float) != 4 || sizeof(double) != 8 || FLT_RADIX != 2 || FLT_MANT_DIG != 24 || FLT_MIN_EXP != -125 || FLT_MAX_EXP != 128 || DBL_MANT_DIG != 53 ||
        DBL_MIN_EXP != -1021 || DBL_MAX_EXP != 1024)
        return false;
    memcpy(&f, &one4, sizeof(f));
    memcpy(&zf, &zero4, sizeof(zf));
    memcpy(&d, &one8, sizeof(d));
    memcpy(&zd, &zero8, sizeof(zd));
    return f == UINT32_C(0x3f800000) && zf == UINT32_C(0x80000000) && d == UINT64_C(0x3ff0000000000000) && zd == UINT64_C(0x8000000000000000);
}

/* printf and strto* must agree in the caller's locale. Normalize only the
 * round-tripped text, without changing the thread or process locale. */
static bool fl_decimal(char *text, int *length, const char *separator)
{
    char *point = strstr(text, separator);
    if (point) {
        size_t bytes = strlen(separator);
        *point = '.';
        if (bytes > 1) {
            memmove(point + 1, point + bytes, strlen(point + bytes) + 1);
            *length -= (int)(bytes - 1);
        }
    }
    const unsigned char *p = (const unsigned char *)text;
    bool digit = false;
    for (; *p; ++p) {
        if (*p >= 0x30 && *p <= 0x39) digit = true;
        else if (*p != 0x2e && *p != 0x2d && *p != 0x2b && *p != 0x65) return false;
    }
    return digit;
}

static bool fl_roundtrips(const char *text, uint64_t bits, unsigned width)
{
    char *end;
    if (width == 32) {
        float value = strtof(text, &end);
        uint32_t parsed;
        memcpy(&parsed, &value, sizeof(parsed));
        return *end == '\0' && parsed == bits;
    } else {
        double value = strtod(text, &end);
        uint64_t parsed;
        memcpy(&parsed, &value, sizeof(parsed));
        return *end == '\0' && parsed == bits;
    }
}

bool xdc_float_literal(uint64_t bits, unsigned width, char *out, size_t capacity)
{
    char text[128];
    int saved_errno = errno, length = -1;
    bool success = false, saved = false;
    fenv_t environment, discarded;
    uint64_t exponent;
    struct lconv *locale;
    double value;
    unsigned precision, limit;
    if (!out || !capacity) return false;
    out[0] = '\0';
    if ((width != 32 && width != 64) || (width == 32 && bits > UINT32_MAX) || '0' != 0x30 || '9' != 0x39 || '.' != 0x2e || '-' != 0x2d || 'e' != 0x65) return false;
    exponent = width == 32 ? UINT64_C(0x7f800000) : UINT64_C(0x7ff0000000000000);
    if ((bits & exponent) == exponent) {
        if (width == 32) length = snprintf(text, sizeof(text), "FLOAT4_BITS(0x%08" PRIx32 ")", (uint32_t)bits);
        else length = snprintf(text, sizeof(text), "FLOAT8_BITS(0x%016" PRIx64 ")", bits);
        goto finish;
    }
    locale = localeconv();
    if (!fl_host_format() || !locale || !locale->decimal_point || !locale->decimal_point[0]) goto finish;
    if (fegetenv(&environment) != 0) goto finish;
    saved = true;
    /* Start with the host default control state, including gradual underflow
     * on supported IEEE hosts. Merely changing the rounding mode could retain
     * caller DAZ/FTZ controls and lose subnormal literal bits. */
    if (fesetenv(FE_DFL_ENV) != 0 || feholdexcept(&discarded) != 0 || fesetround(FE_TONEAREST) != 0) goto finish;
    if (width == 32) {
        uint32_t raw = (uint32_t)bits;
        float scalar;
        memcpy(&scalar, &raw, sizeof(scalar));
        value = scalar;
        limit = 9;
    } else {
        memcpy(&value, &bits, sizeof(value));
        limit = 17;
    }
    for (precision = 1; precision <= limit; ++precision) {
        length = snprintf(text, sizeof(text), "%.*g", (int)precision, value);
        if (length <= 0 || (size_t)length >= sizeof(text)) {
            length = -1;
            break;
        }
        if (fl_roundtrips(text, bits, width) && fl_decimal(text, &length, locale->decimal_point)) {
            /* Fixed notation for 1e-4 <= |x| < 1e16 (Ghidra/shortest repr),
             * keeping exactly the shortest round-trip significant digits. */
            char *e = strchr(text, 'e');
            if (e) {
                int decimal = atoi(e + 1);
                if (decimal >= -4 && decimal < 16) {
                    int places = (int)precision - 1 - decimal;
                    char fixed[128];
                    int n = snprintf(fixed, sizeof(fixed), "%.*f", places > 0 ? places : 0, value);
                    if (n > 0 && (size_t)n < sizeof(fixed) && fl_roundtrips(fixed, bits, width) && fl_decimal(fixed, &n, locale->decimal_point)) {
                        memcpy(text, fixed, (size_t)n + 1);
                        length = n;
                    }
                }
            }
            if (!strchr(text, '.') && !strchr(text, 'e')) {
                if ((size_t)length + 2 >= sizeof(text)) {
                    length = -1;
                    break;
                }
                memcpy(text + length, ".0", 3);
                length += 2;
            }
            break;
        }
        length = -1;
    }
finish:
    if (saved && fesetenv(&environment) != 0) length = -1;
    if (length >= 0 && (size_t)length < sizeof(text) && (size_t)length < capacity) {
        memcpy(out, text, (size_t)length + 1);
        success = true;
    }
    errno = saved_errno;
    return success;
}
