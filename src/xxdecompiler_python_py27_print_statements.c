/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_py27_print.h"

static bool begin(py_source *s, xdc_writer *w, unsigned depth)
{
    if (!s || !w || !s->codes || s->current_code >= s->count || depth > 64 || !s->print_work
        || s->codes[s->current_code].view.mode != XXBYTE_PYTHON_MODE(2, 7)) return false;
    --s->print_work;
    return true;
}
static bool expression(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    return e && xdc_writer_write(w, "(") && py_print_expr(s, w, e, depth + 1) && xdc_writer_write(w, ")");
}
bool py27_print_print(py_source *s, xdc_writer *w, py_expr *destination,
    py_expr *const *items, size_t count, bool newline, unsigned depth)
{
    if (!begin(s, w, depth) || (s->codes[s->current_code].view.metadata.flags & 0x10000u)
        || count > 65536 || (count && !items) || (!count && !newline) || !xdc_writer_write(w, "print")) return false;
    if (destination && (!xdc_writer_write(w, " >>") || !expression(s, w, destination, depth + 1))) return false;
    for (size_t i = 0; i < count; ++i)
        if (!xdc_writer_write(w, (i || destination) ? ", " : " ") || !expression(s, w, items[i], depth + 1)) return false;
    return (newline || xdc_writer_write(w, ",")) && xdc_writer_write(w, "\n");
}
bool py27_print_exec(py_source *s, xdc_writer *w, py_expr *body, py_expr *globals, py_expr *locals, unsigned depth)
{
    if (!begin(s, w, depth) || !body || (locals && !globals) || !xdc_writer_write(w, "exec ")
        || !expression(s, w, body, depth + 1)) return false;
    return (!globals || (xdc_writer_write(w, " in ") && expression(s, w, globals, depth + 1)))
        && (!locals || (xdc_writer_write(w, ", ") && expression(s, w, locals, depth + 1))) && xdc_writer_write(w, "\n");
}
bool py27_print_backquote(py_source *s, xdc_writer *w, py_expr *value, unsigned depth)
{
    return begin(s, w, depth) && xdc_writer_write(w, "`") && expression(s, w, value, depth + 1) && xdc_writer_write(w, "`");
}
bool py27_print_raise(py_source *s, xdc_writer *w, py_expr *type, py_expr *value, py_expr *traceback, unsigned depth)
{
    if (!begin(s, w, depth) || (value && !type) || (traceback && !value) || !xdc_writer_write(w, "raise")) return false;
    return (!type || (xdc_writer_write(w, " ") && expression(s, w, type, depth + 1)))
        && (!value || (xdc_writer_write(w, ", ") && expression(s, w, value, depth + 1)))
        && (!traceback || (xdc_writer_write(w, ", ") && expression(s, w, traceback, depth + 1))) && xdc_writer_write(w, "\n");
}
bool py27_print_except(py_source *s, xdc_writer *w, py_expr *type, py_expr *name, unsigned depth)
{
    if (!begin(s, w, depth) || (name && (!type || name->kind != PE_NAME
            || !py27_identifier(name->text, s->codes[s->current_code].view.metadata.flags))) || !xdc_writer_write(w, "except")) return false;
    return (!type || (xdc_writer_write(w, " ") && expression(s, w, type, depth + 1)))
        && (!name || (xdc_writer_write(w, ", ") && xdc_writer_write(w, name->text))) && xdc_writer_write(w, ":");
}
bool py27_print_parameter(py_source *s, xdc_writer *w, py_expr *node, unsigned depth)
{
    if (!begin(s, w, depth) || !node) return false;
    if (node->kind == PE_NAME)
        return py27_identifier(node->text, s->codes[s->current_code].view.metadata.flags) && xdc_writer_write(w, node->text);
    if (node->kind != PE_TUPLE || !node->count || node->count > 1024 || !node->items || !xdc_writer_write(w, "(")) return false;
    for (size_t i = 0; i < node->count; ++i)
        if ((i && !xdc_writer_write(w, ", ")) || !py27_print_parameter(s, w, node->items[i], depth + 1)) return false;
    return (node->count != 1 || xdc_writer_write(w, ",")) && xdc_writer_write(w, ")");
}
bool py27_print_future(xdc_writer *w, uint32_t flags)
{
    static const struct { uint32_t flag; const char *name; } features[] = {
        { 0x2000u, "division" }, { 0x4000u, "absolute_import" }, { 0x8000u, "with_statement" },
        { 0x10000u, "print_function" }, { 0x20000u, "unicode_literals" }
    };
    if (!w || (flags & 0xfffc0010u)) return false;
    for (size_t i = 0; i < sizeof(features) / sizeof(*features); ++i)
        if ((flags & features[i].flag) && (!xdc_writer_write(w, "from __future__ import ")
                || !xdc_writer_write(w, features[i].name) || !xdc_writer_write(w, "\n"))) return false;
    return true;
}
