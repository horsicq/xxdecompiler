/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_py27_print.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static bool context(const py_source *s)
{
    return s && s->codes && s->current_code < s->count
        && s->codes[s->current_code].view.mode == XXBYTE_PYTHON_MODE(2, 7);
}
bool py27_identifier(const char *text, uint32_t flags)
{
    static const char *const keywords[] = { "None", "and", "as", "assert", "break", "class", "continue",
        "def", "del", "elif", "else", "except", "exec", "finally", "for", "from", "global", "if",
        "import", "in", "is", "lambda", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield" };
    if (!text || !*text || !((*text >= 'a' && *text <= 'z') || (*text >= 'A' && *text <= 'Z') || *text == '_'))
        return false;
    size_t length = 1;
    for (const char *p = text + 1; *p; ++p)
        if (++length > 1048576 || !((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')
                || (*p >= '0' && *p <= '9') || *p == '_')) return false;
    if (!(flags & 0x10000u) && !strcmp(text, "print")) return false;
    for (size_t i = 0; i < sizeof(keywords) / sizeof(*keywords); ++i)
        if (!strcmp(text, keywords[i])) return false;
    return true;
}
const char *py27_text(py_source *s, xxbyte_python_object object, bool identifier)
{
    xxbyte_python_object_desc d;
    const uint8_t *bytes;
    if (!context(s) || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_BYTES && d.kind != XXBYTE_PYTHON_OBJECT_STR)
        || d.count > 1048576 || xxbyte_python_string_bytes(s->file, object, 0, d.count, &bytes) != XXBYTE_STATUS_OK
        || (d.count && memchr(bytes, 0, d.count))) return NULL;
    char *text = (char *)xdc_arena_alloc(&s->arena, (size_t)d.count + 1);
    if (!text) return NULL;
    if (d.count) memcpy(text, bytes, d.count);
    text[d.count] = 0;
    return !identifier || py27_identifier(text, s->codes[s->current_code].view.metadata.flags) ? text : NULL;
}
static bool long_literal(py_source *s, xdc_writer *w, xxbyte_python_object object, const xxbyte_python_object_desc *d)
{
    if (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
    {
        char text[40];
        snprintf(text, sizeof(text), "%" PRId64 "L", d->int64_value);
        return xdc_writer_write(w, text);
    }
    if (d->count > 65536 || d->count > s->print_work) return false;
    s->print_work -= d->count;
    size_t count = 0;
    int negative = 0;
    uint16_t *digits = (uint16_t *)xdc_arena_alloc(&s->arena, ((size_t)d->count + 1) * sizeof(*digits));
    size_t capacity = ((size_t)d->count * 15 + 3) / 4 + 1;
    char *hex = (char *)xdc_arena_alloc(&s->arena, capacity);
    if (!digits || !hex || xxbyte_python_long_digits(s->file, object, 0, digits, d->count, &count, &negative) != XXBYTE_STATUS_OK
        || count != d->count) return false;
    uint64_t bits = 0;
    unsigned available = 0;
    size_t out = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (digits[i] > 32767) return false;
        bits |= (uint64_t)digits[i] << available;
        available += 15;
        while (available >= 4)
        {
            if (out >= capacity) return false;
            hex[out++] = "0123456789abcdef"[bits & 15];
            bits >>= 4;
            available -= 4;
        }
    }
    if (available) hex[out++] = "0123456789abcdef"[bits & 15];
    while (out > 1 && hex[out - 1] == '0') --out;
    if (!out) hex[out++] = '0';
    if ((negative && !xdc_writer_write(w, "-")) || !xdc_writer_write(w, "0x")) return false;
    while (out)
    {
        char text[2] = { hex[--out], 0 };
        if (!xdc_writer_write(w, text)) return false;
    }
    return xdc_writer_write(w, "L");
}
bool py27_print_literal(py_source *s, xdc_writer *w, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (!w || !context(s) || depth > 64 || !s->print_work
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    --s->print_work;
    if (d.kind == XXBYTE_PYTHON_OBJECT_LONG) return long_literal(s, w, object, &d);
    if (d.kind == XXBYTE_PYTHON_OBJECT_INT)
    {
        /* CPython 2.7 Windows uses a 32-bit C long even in its x64 build. */
        if (!(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || d.int64_value < INT32_MIN || d.int64_value > INT32_MAX) return false;
        char text[32];
        snprintf(text, sizeof(text), "%" PRId64, d.int64_value);
        return xdc_writer_write(w, text);
    }
    if ((d.kind != XXBYTE_PYTHON_OBJECT_BYTES && d.kind != XXBYTE_PYTHON_OBJECT_STR) || d.count > 1048576) return false;
    const uint8_t *bytes;
    if (xxbyte_python_string_bytes(s->file, object, 0, d.count, &bytes) != XXBYTE_STATUS_OK) return false;
    bool binary = d.kind == XXBYTE_PYTHON_OBJECT_BYTES;
    const char *prefix = binary ? ((s->codes[s->current_code].view.metadata.flags & 0x20000u) ? "b'" : "'") : "u'";
    if (!xdc_writer_write(w, prefix)) return false;
    for (size_t i = 0; i < d.count; ++i)
    {
        if (!s->print_work) return false;
        --s->print_work;
        uint32_t value = bytes[i];
        char text[16];
        if (value == '\'' || value == '\\') snprintf(text, sizeof(text), "\\%c", (int)value);
        else if (value < 32 || value == 127 || (binary && value >= 128)) snprintf(text, sizeof(text), "\\x%02x", (unsigned)value);
        else if (value < 128) { text[0] = (char)value; text[1] = 0; }
        else
        {
            unsigned more;
            uint32_t minimum;
            if (value >= 0xc2 && value <= 0xdf) { more = 1; minimum = 0x80; value &= 31; }
            else if (value >= 0xe0 && value <= 0xef) { more = 2; minimum = 0x800; value &= 15; }
            else if (value >= 0xf0 && value <= 0xf4) { more = 3; minimum = 0x10000; value &= 7; }
            else return false;
            if (more > d.count - i - 1) return false;
            for (unsigned j = 0; j < more; ++j)
            {
                uint8_t next = bytes[++i];
                if ((next & 0xc0) != 0x80) return false;
                value = (value << 6) | (next & 63);
            }
            if (value < minimum || value > 0x10ffff) return false;
            /* Lone surrogates have a faithful escaped spelling too. */
            snprintf(text, sizeof(text), value <= 0xffff ? "\\u%04x" : "\\U%08x", (unsigned)value);
        }
        if (!xdc_writer_write(w, text)) return false;
    }
    return xdc_writer_write(w, "'");
}
