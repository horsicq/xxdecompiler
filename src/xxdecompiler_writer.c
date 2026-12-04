/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_support.h"
#include <string.h>
#include <stdio.h>
void xdc_writer_init(xdc_writer *w, size_t cap)
{
    memset(w, 0, sizeof(*w));
    xdc_buffer_init(&w->text, cap);
    w->start = true;
}
bool xdc_writer_indent(xdc_writer *w, int delta)
{
    if (delta < 0 && (unsigned)(-(int64_t)delta) > w->indent)
        w->text.status = XXDECOMPILER_INVALID_ARGUMENT;
    else if (delta > 0 && (unsigned)delta > 64u - w->indent)
        w->text.status = XXDECOMPILER_LIMIT_REACHED;
    else
        w->indent = (unsigned)((int64_t)w->indent + delta);
    return w->text.status == XXDECOMPILER_OK;
}
bool xdc_writer_write(xdc_writer *w, const char *s)
{
    while (*s && w->text.status == XXDECOMPILER_OK)
    {
        const char *end;
        unsigned i;
        if (w->start)
        {
            for (i = 0; i < w->indent; ++i)
                xdc_append(&w->text, "    ");
            w->start = false;
        }
        end = strchr(s, '\n');
        if (!end)
            return xdc_append(&w->text, s);
        xdc_append_n(&w->text, s, (size_t)(end - s) + 1);
        s = end + 1;
        w->start = true;
    }
    return w->text.status == XXDECOMPILER_OK;
}
bool xdc_writer_comment_text(xdc_writer *w, const char *s)
{
    for (; *s && w->text.status == XXDECOMPILER_OK; ++s)
    {
        unsigned char c = (unsigned char)*s;
        char escaped[5];
        if (c < 32 || c >= 127 || c == '\\')
        {
            snprintf(escaped, sizeof(escaped), "\\x%02x", c);
            xdc_writer_write(w, escaped);
        }
        else
        {
            escaped[0] = (char)c;
            escaped[1] = 0;
            xdc_writer_write(w, escaped);
        }
    }
    return w->text.status == XXDECOMPILER_OK;
}
bool xdc_writer_comment(xdc_writer *w, const char *s)
{
    return xdc_writer_write(w, "# ") && xdc_writer_comment_text(w, s) && xdc_writer_write(w, "\n");
}
void xdc_writer_free(xdc_writer *w)
{
    xdc_buffer_free(&w->text);
    memset(w, 0, sizeof(*w));
}
