/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_allocation.h"
#include <stdlib.h>
#include <string.h>

typedef struct pool_key { uint64_t hash; } pool_key;
static uint64_t mix(uint64_t x)
{
    x ^= x >> 30; x *= UINT64_C(0xbf58476d1ce4e5b9);
    x ^= x >> 27; x *= UINT64_C(0x94d049bb133111eb);
    return x ^ (x >> 31);
}
static bool key(py_source *s, xxbyte_python_object object, uint64_t *hash, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    --s->work;
    uint32_t kind = d.kind;
    if (kind == XXBYTE_PYTHON_OBJECT_LONG) kind = XXBYTE_PYTHON_OBJECT_INT;
    if (kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT) kind = XXBYTE_PYTHON_OBJECT_FLOAT;
    if (kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT) kind = XXBYTE_PYTHON_OBJECT_COMPLEX;
    uint64_t h = mix(UINT64_C(0x6a09e667f3bcc909) ^ kind);
    switch (kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE:
    case XXBYTE_PYTHON_OBJECT_FALSE: case XXBYTE_PYTHON_OBJECT_ELLIPSIS:
        break;
    case XXBYTE_PYTHON_OBJECT_INT:
        if (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) h = mix(h ^ (uint64_t)d.int64_value);
        else
        {
            size_t n = d.count, total;
            int negative;
            uint16_t digit;
            /* Canonicalize redundant high zero digits as well as marshal
             * int/long encodings. Each examined digit spends work. */
            while (n)
            {
                if (!s->work) return false;
                --s->work;
                if (xxbyte_python_long_digits(s->file, object, n - 1, &digit, 1, &total, &negative) != XXBYTE_STATUS_OK) return false;
                if (digit) break;
                --n;
            }
            if (!n) { h = mix(h); break; }
            if (n <= 5)
            {
                uint64_t value = 0;
                bool fits = true;
                for (size_t i = n; i; i--)
                {
                    if (!s->work) return false;
                    --s->work;
                    if (xxbyte_python_long_digits(s->file, object, i - 1, &digit, 1, &total, &negative) != XXBYTE_STATUS_OK) return false;
                    if (value > (UINT64_MAX >> 15)) { fits = false; break; }
                    value = (value << 15) | digit;
                }
                bool minus = (d.flags & XXBYTE_PYTHON_OBJECT_NEGATIVE) != 0;
                if (fits && value <= (minus ? (UINT64_C(1) << 63) : (uint64_t)INT64_MAX))
                {
                    h = mix(h ^ (minus ? UINT64_C(0) - value : value));
                    break;
                }
            }
            h = mix(h ^ n ^ ((d.flags & XXBYTE_PYTHON_OBJECT_NEGATIVE) ? UINT64_C(0x8000000000000000) : 0));
            for (size_t i = 0; i < n; i++)
            {
                if (!s->work) return false;
                --s->work;
                if (xxbyte_python_long_digits(s->file, object, i, &digit, 1, &total, &negative) != XXBYTE_STATUS_OK) return false;
                h = mix(h ^ digit);
            }
        }
        break;
    case XXBYTE_PYTHON_OBJECT_FLOAT: case XXBYTE_PYTHON_OBJECT_COMPLEX:
    {
        uint64_t real = d.real_bits, imag = d.imag_bits;
        if (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT || d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT)
        {
            memcpy(&real, &d.real, sizeof(real)); memcpy(&imag, &d.imag, sizeof(imag));
        }
        h = mix(h ^ real);
        if (kind == XXBYTE_PYTHON_OBJECT_COMPLEX) h = mix(h ^ imag);
        break;
    }
    case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        const uint8_t *bytes;
        if (d.count > s->work || xxbyte_python_string_bytes(s->file, object, 0, d.count, &bytes) != XXBYTE_STATUS_OK) return false;
        s->work -= d.count;
        for (uint32_t i = 0; i < d.count; i++)
        {
            uint32_t b = bytes[i];
            if (kind == XXBYTE_PYTHON_OBJECT_STR && (d.flags & XXBYTE_PYTHON_OBJECT_LATIN1) && b >= 128)
            {
                h = (h ^ (0xc0u | (b >> 6))) * UINT64_C(0x100000001b3);
                b = 0x80u | (b & 63u);
            }
            h = (h ^ b) * UINT64_C(0x100000001b3);
        }
        break;
    }
    case XXBYTE_PYTHON_OBJECT_TUPLE: case XXBYTE_PYTHON_OBJECT_FROZENSET:
    {
        uint64_t sum = 0;
        h = mix(h ^ d.count);
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            uint64_t value;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK || !key(s, child, &value, depth + 1)) return false;
            if (kind == XXBYTE_PYTHON_OBJECT_TUPLE) h = mix(h ^ value);
            else sum += mix(value);
        }
        if (kind == XXBYTE_PYTHON_OBJECT_FROZENSET) h = mix(h ^ sum);
        break;
    }
    case XXBYTE_PYTHON_OBJECT_CODE:
        /* Different code objects may be recreated on different source lines.
         * Their ignored positions can prevent compiler interning; only a
         * repeated identical code handle is a duplicate slot here. */
        h = mix(h ^ object);
        break;
    default: return false;
    }
    *hash = h;
    return true;
}
static int compare(const void *a, const void *b)
{
    uint64_t x = ((const pool_key *)a)->hash, y = ((const pool_key *)b)->hash;
    return x < y ? -1 : x > y;
}
bool py_allocation_constants(py_source *s, py_code *c)
{
    uint32_t n = c->view.metadata.const_count;
    if (!n) return true;
    if (n > PY_MAX_OPS) return false;
    size_t count = n;
    if (count > SIZE_MAX / sizeof(pool_key)) return false;
    pool_key *keys = (pool_key *)xdc_arena_alloc(&s->arena, (size_t)n * sizeof(*keys));
    if (!keys) return false;
    for (uint32_t i = 0; i < n; i++)
    {
        xxbyte_python_object object;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
            || !key(s, object, &keys[i].hash, 0))
        {
            py_reason(c->result, NULL, "constant-pool key shape/depth/work limit is not proven");
            return false;
        }
    }
    size_t levels = 0;
    for (uint32_t i = n; i; i >>= 1) ++levels;
    if (levels + 1 > s->work / n) return false;
    s->work -= (size_t)n * (levels + 1);
    qsort(keys, n, sizeof(*keys), compare);
    for (uint32_t i = 1; i < n; i++)
        if (keys[i - 1].hash == keys[i].hash)
        {
            /* A hash collision declines too. No unequal pair is ever merged
             * or accepted on the strength of a fingerprint. */
            py_reason(c->result, NULL, "duplicate/colliding constant-pool value slots have no proven source allocation");
            return false;
        }
    return true;
}
