/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_syntax.h"
#include "xxdecompiler_python_damaged.h"
#include "xxdecompiler_python_def_layout.h"
#include "xxdecompiler_python_signature314.h"
#include <string.h>
static bool wr(xdc_writer *w, const char *text)
{
    return xdc_writer_write(w, text);
}
static py_expr *tuple_at(py_source *s, py_expr *e, size_t index)
{
    xxbyte_python_object child;
    if (!e)
        return NULL;
    if (e->kind == PE_TUPLE)
        return index < e->count ? e->items[index] : NULL;
    if (e->kind == PE_CONST && xxbyte_python_object_child(s->file, e->object, (uint32_t)index, &child) == XXBYTE_STATUS_OK)
        return py_constant(s, child);
    return NULL;
}
static size_t tuple_count(py_source *s, py_expr *e)
{
    xxbyte_python_object_desc d;
    if (!e)
        return 0;
    if (e->kind == PE_TUPLE)
        return e->count;
    if (e->kind == PE_CONST && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_TUPLE)
        return d.count;
    return SIZE_MAX;
}
static py_expr *annotation(py_source *s, py_expr *annotations, const char *name)
{
    size_t n = tuple_count(s, annotations);
    if (n == SIZE_MAX || n % 2)
        return NULL;
    for (size_t i = 0; i < n; i += 2)
    {
        py_expr *key = tuple_at(s, annotations, i);
        const char *text = key && key->kind == PE_CONST ? py_text(s, key->object, false) : NULL;
        if (text && !strcmp(text, name))
            return tuple_at(s, annotations, i + 1);
    }
    return NULL;
}
/* Python 3.8 shifted the compiler's future flags four bits left. */
bool py_future_annotations(const py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 7)) return false;
    uint32_t mask = c->view.mode == XXBYTE_PYTHON_MODE(3, 7) ? UINT32_C(0x100000) : UINT32_C(0x1000000);
    return (c->view.metadata.flags & mask) != 0;
}
static bool print_annotation(py_source *s, xdc_writer *w, py_expr *value, bool future, unsigned depth)
{
    if (!future)
        return py_print_expr(s, w, value, depth + 1);
    value = py314_future_annotation(s, value);
    /* Future annotations retain expression spelling, not a quoted value.
     * Accept only an identifier until a release-correct expression parser exists. */
    const char *text = value && value->kind == PE_CONST ? py_text(s, value->object, true) : NULL;
    /* K48: or a canonical unparsed expression text (py_k48_annotation_text). */
    if (!text && value && value->kind == PE_CONST)
    {
        text = py_text(s, value->object, false);
        if (!py_k48_annotation_text(text)) text = NULL;
    }
    return text && wr(w, text);
}
bool py_print_parameters(py_source *s, xdc_writer *w, py_expr *fn, bool lambda, unsigned depth)
{
    py_code *c = s->codes + fn->code;
    const xxbyte_python_code_object *m = &c->view.metadata;
    size_t defaults = tuple_count(s, fn->a), args = (size_t)m->argcount, kw = (size_t)m->kwonlyargcount;
    bool comma = false, future = py_future_annotations(c);
    if (!py_syntax_parameters(s, c) || !py_damaged_signature(s, fn, lambda) || defaults == SIZE_MAX || defaults > args || depth > 64)
        return false;
    const uint8_t *breaks = NULL;
    if (!py_def_layout_plan(s, fn, lambda, &breaks, &s->print_work))
        return false;
    for (size_t i = 0; i < args + kw + ((m->flags & 4) ? 1 : 0) + ((m->flags & 8) ? 1 : 0); i++)
    {
        size_t slot = i;
        const char *prefix = "";
        /* co_varnames stores keyword-only names before variadic parameters. */
        if (i == args && (m->flags & 4))
        {
            slot = args + kw;
            prefix = "*";
        }
        else if (i >= args)
        {
            slot = i - ((m->flags & 4) ? 1 : 0);
            if (slot >= args + kw)
            {
                slot = args + kw + ((m->flags & 4) ? 1 : 0);
                prefix = "**";
            }
        }
        if (i == args && kw && !(m->flags & 4))
        {
            if (comma && !wr(w, ", "))
                return false;
            if (!wr(w, "*"))
                return false;
            comma = true;
        }
        py_expr *name = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, (uint32_t)slot);
        if (!name || (comma && !wr(w, ", ")) || (breaks && breaks[i] && !wr(w, "\n")) || !wr(w, prefix) || !wr(w, name->text))
            return false;
        comma = true;
        py_expr *ann = annotation(s, fn->c, name->text);
        if (ann && (lambda || !wr(w, ": ") || !print_annotation(s, w, ann, future, depth + 1)))
            return false;
        py_expr *value = NULL;
        if (i < args && i >= args - defaults)
            value = tuple_at(s, fn->a, i - args + defaults);
        else if (!*prefix && fn->b)
        {
            if (fn->b->kind != PE_DICT)
                return false;
            for (size_t j = 0; j < fn->b->count; j += 2)
            {
                py_expr *key = fn->b->items[j];
                const char *text = key && key->kind == PE_CONST ? py_text(s, key->object, false) : NULL;
                if (text && !strcmp(text, name->text))
                    value = fn->b->items[j + 1];
            }
        }
        if (value && (!wr(w, "=") || !py_print_expr(s, w, value, depth + 1)))
            return false;
        if (i + 1 == (size_t)m->posonlyargcount && !wr(w, ", /"))
            return false;
    }
    if (breaks && breaks[args + kw + ((m->flags & 4) ? 1 : 0) + ((m->flags & 8) ? 1 : 0)] && !wr(w, "\n"))
        return false;
    return true;
}
bool py_print_def(py_source *s, xdc_writer *w, const char *name, py_expr *e, unsigned depth)
{
    if (!py_identifier(name) || depth > 64 || !py_damaged_def_name(s, name, e))
        return false;
    if (e->kind == PE_CLASS && s->codes[e->code].view.mode >= XXBYTE_PYTHON_MODE(3, 13)
        && s->codes[e->code].state == 2)
    {
        py_code *body = s->codes + e->code;
        for (;;)
        {
            if (s->line_writer != w || s->counted_bytes > w->text.size)
                s->counted_bytes = s->counted_lines = 0, s->line_writer = w;
            while (s->counted_bytes < w->text.size)
            {
                if (!s->print_work)
                    return false;
                --s->print_work;
                s->counted_lines += w->text.data[s->counted_bytes++] == '\n';
            }
            /* Preserve existing slot sharing when the original class line
             * is reachable. Bound padding on sparse or synthetic inputs. */
            if (body->shared_class_line)
            {
                int64_t gap = (int64_t)body->view.metadata.first_line - (int64_t)s->counted_lines - 1;
                if (gap > 0 && gap <= 4096)
                {
                    if (!wr(w, "\n")) return false;
                    continue;
                }
                break;
            }
            bool collision = false;
            for (uint32_t i = 0; i < body->view.metadata.const_count; i++)
            {
                xxbyte_python_object object;
                xxbyte_python_object_desc value;
                if (!s->print_work)
                    return false;
                --s->print_work;
                if (xxbyte_python_object_child(s->file, body->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, object, &value) != XXBYTE_STATUS_OK)
                    return false;
                if ((value.kind == XXBYTE_PYTHON_OBJECT_INT || value.kind == XXBYTE_PYTHON_OBJECT_LONG)
                    && (value.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
                    && value.int64_value != body->view.metadata.first_line
                    && (value.int64_value == (int64_t)s->counted_lines + 1 || value.int64_value == (int64_t)s->counted_lines + 2))
                    collision = true;
            }
            if (!collision)
                break;
            /* Prevent the compiler metadata integer from sharing a user
             * constant slot. Account for the partial-module banner as well. */
            if (!wr(w, "\n"))
                return false;
        }
    }
    /* Decorators are stored outermost first in their evaluation order. */
    for (size_t j = e->count; j > 0; j--)
        if (!py_syntax_decorator(s, e->items[j - 1]) || !wr(w, "@") || !py_print_expr(s, w, e->items[j - 1], depth + 1) || !wr(w, "\n"))
            return false;
    if (e->kind == PE_CLASS)
    {
        if (!wr(w, "class ") || !wr(w, name) || !py_type_parameters_print(s, w, e, depth + 1))
            return false;
        py_expr *call = e->a;
        if (call->count > 2)
        {
            if (!wr(w, "("))
                return false;
            xxbyte_python_object_desc kd = { 0 };
            if (call->object && xxbyte_python_object_info(s->file, call->object, &kd) != XXBYTE_STATUS_OK)
                return false;
            for (size_t i = 2; i < call->count; i++)
            {
                if (i > 2 && !wr(w, ", "))
                    return false;
                if (i >= call->count - kd.count)
                {
                    xxbyte_python_object key;
                    const char *text;
                    if (xxbyte_python_object_child(s->file, call->object, (uint32_t)(i - call->count + kd.count), &key) != XXBYTE_STATUS_OK
                        || (text = py_text(s, key, true)) == NULL || !wr(w, text) || !wr(w, "="))
                        return false;
                }
                if (!py_print_expr(s, w, call->items[i], depth + 1))
                    return false;
            }
            if (!wr(w, ")"))
                return false;
        }
    }
    else
    {
        const char *original = py_text(s, s->codes[e->code].view.members[XXBYTE_PYTHON_CODE_NAME], true);
        if (!original || strcmp(name, original)
            || !wr(w, (s->codes[e->code].view.metadata.flags & (0x80u | 0x200u)) ? "async def " : "def ")
            || !wr(w, name) || !py_type_parameters_print(s, w, e, depth + 1) || !wr(w, "(")
            || !py_print_parameters(s, w, e, false, depth + 1) || !wr(w, ")"))
            return false;
        py_expr *ret = annotation(s, e->c, "return");
        if (ret
            && (!wr(w, " -> ")
                || !print_annotation(s, w, ret, py_future_annotations(s->codes + e->code), depth + 1)))
            return false;
    }
    if (!wr(w, ":\n") || !xdc_writer_indent(w, 1) || !py_print_code(s, w, e->code, depth + 1) || !xdc_writer_indent(w, -1))
        return false;
    return true;
}
