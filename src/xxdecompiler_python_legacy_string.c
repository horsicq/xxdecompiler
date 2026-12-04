/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_releases.h"
#include <string.h>

/* Before PEP 701, a replacement expression cannot contain a backslash, even
 * inside its string tokens. Choose a literal delimiter without escaping its
 * contents. Values requiring an escape remain unrepresentable in this context. */
bool py_legacy_string(py_source *s, xdc_writer *w, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    const uint8_t *bytes;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || xxbyte_python_string_bytes(s->file, object, 0, d.count, &bytes) != XXBYTE_STATUS_OK) return false;
    bool binary = d.kind == XXBYTE_PYTHON_OBJECT_BYTES;
    const char *quote = NULL;
    const char *choices[] = {"'", "\"", "'''", "\"\"\""};
    for (size_t q = 0; q < 4 && !quote; ++q)
    {
        size_t width = strlen(choices[q]);
        bool valid = !(width == 3 && d.count && bytes[d.count - 1] == (uint8_t)choices[q][0]);
        for (size_t i = 0; valid && i < d.count; ++i)
        {
            if (!s->print_work) return false;
            --s->print_work;
            uint8_t c = bytes[i];
            /* K27: raw source text must be UTF-8; a Latin-1 marshal string
             * or an encoded surrogate has no unescaped spelling. */
            if (c == '\\' || c < 32 || c == 127 || (binary && c >= 128)
                || (!binary && c >= 128 && (d.flags & XXBYTE_PYTHON_OBJECT_LATIN1))
                || (!binary && c == 0xedu && i + 1 < d.count && bytes[i + 1] >= 0xa0u && bytes[i + 1] <= 0xbfu)
                || (width <= d.count - i && !memcmp(bytes + i, choices[q], width))) valid = false;
        }
        if (valid) quote = choices[q];
    }
    if (!quote || (binary && !xdc_writer_write(w, "b")) || !xdc_writer_write(w, quote)) return false;
    for (size_t i = 0; i < d.count; ++i)
    {
        char text[2] = {(char)bytes[i], 0};
        if (!s->print_work) return false;
        --s->print_work;
        if (!xdc_writer_write(w, text)) return false;
    }
    return xdc_writer_write(w, quote);
}
