/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include <stdio.h>
#include <string.h>

static bool node(py_source *, xdc_writer *, size_t, unsigned, bool);
static bool value(py_source *s, xdc_writer *w, const py_code *c, unsigned depth)
{
    if (depth > 64 || !s->print_work) return false;
    --s->print_work;
    if (c->detached_first >= s->count) return xdc_writer_write(w, "None");
    if (!xdc_writer_write(w, "(\n") || !xdc_writer_indent(w, 1)) return false;
    for (size_t i = c->detached_first; i < s->count; i = s->codes[i].detached_next)
        if (!node(s, w, i, depth + 1, true) || !xdc_writer_write(w, ",\n")) return false;
    return xdc_writer_indent(w, -1) && xdc_writer_write(w, ")");
}
/* No placeholder owns a recovered body or creation site. Recursing through
 * its code children reserves every ordinal, including children of lambdas. */
static bool node(py_source *s, xdc_writer *w, size_t index, unsigned depth, bool expression)
{
    if (depth > 64 || index >= s->count || !s->print_work) return false;
    --s->print_work;
    py_code *c = s->codes + index;
    const char *original = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    bool lambda = original && !strcmp(original, "<lambda>");
    bool list = original && !strcmp(original, "<listcomp>");
    bool set = original && !strcmp(original, "<setcomp>");
    bool dict = original && !strcmp(original, "<dictcomp>");
    bool gen = original && !strcmp(original, "<genexpr>");
    bool anonymous = lambda || list || set || dict || gen;
    char name[48];
    snprintf(name, sizeof(name), "_code_%zu", index);
    if (expression || anonymous)
    {
        if (!xdc_writer_write(w, "(\n") || !xdc_writer_indent(w, 1)
            || !xdc_writer_comment(w, "FALLBACK code-child placeholder; body and creation site unknown")
            || (original && !xdc_writer_comment(w, original))) return false;
        if (lambda || !anonymous)
        {
            if (!xdc_writer_write(w, "(lambda: ") || !value(s, w, c, depth) || !xdc_writer_write(w, ")")) return false;
        }
        else
        {
            if (!xdc_writer_write(w, list ? "[" : gen ? "(" : "{")) return false;
            if (dict && !xdc_writer_write(w, "None: ")) return false;
            if (!value(s, w, c, depth) || !xdc_writer_write(w, " for ") || !xdc_writer_write(w, name)
                || !xdc_writer_write(w, " in ()") || !xdc_writer_write(w, list ? "]" : gen ? ")" : "}")) return false;
        }
        if (!xdc_writer_write(w, "\n") || !xdc_writer_indent(w, -1) || !xdc_writer_write(w, ")")
            || (!expression && !xdc_writer_write(w, "\n"))) return false;
    }
    else
    {
        bool klass = !(c->view.metadata.flags & 1u);
        if (!xdc_writer_comment(w, "FALLBACK code-child placeholder; body and creation site unknown")
            || (original && !xdc_writer_comment(w, original))
            || !xdc_writer_write(w, klass ? "class " : c->view.metadata.flags & (0x80u | 0x200u) ? "async def " : "def ")
            || !xdc_writer_write(w, original && py_identifier(original) ? original : name)
            || !xdc_writer_write(w, klass ? ":\n" : "():\n") || !xdc_writer_indent(w, 1)
            || !xdc_writer_write(w, "...\n")) return false;
        for (size_t i = c->detached_first; i < s->count; i = s->codes[i].detached_next)
            if (!node(s, w, i, depth + 1, false)) return false;
        if (!xdc_writer_indent(w, -1)) return false;
    }
    c->detached = 1;
    c->published = 1;
    py_reason(c->result, NULL, "opaque code-child placeholder preserves sibling position; creation site unknown");
    return true;
}
bool py_legacy_detached_placeholder(py_source *s, xdc_writer *w, size_t index)
{
    if (index >= s->count) return false;
    const py_code *c = s->codes + index;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9) || c->parent >= s->count) return false;
    return node(s, w, index, 0, false);
}
