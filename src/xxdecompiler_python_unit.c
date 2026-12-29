/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_input.h"
#include "xxdecompiler_support.h"
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_loadable.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
size_t xdc_python_unit_count(const void *context) { return context ? 1 : 0; }
xxdecompiler_status xdc_python_get_unit(const void *context, size_t index, xxdecompiler_unit_info *info)
{
    const xxdecompiler_method *m = xdc_python_method(context, 0);
    if (index || !info || !m)
        return XXDECOMPILER_INVALID_ARGUMENT;
    info->kind = XXDECOMPILER_UNIT_MODULE;
    info->qualified_name = m->owner;
    info->release = m->mode;
    info->dialect = "cpython";
    info->code_object_count = xxbyte_python_parsed_code_count(xdc_python_reader(context));
    return XXDECOMPILER_OK;
}
static char *unit_copy(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p)
        memcpy(p, s, n);
    return p;
}
typedef struct unit_resolver
{
    const xxbyte_python_file *file;
    const xxbyte_python_code_view *view;
    size_t max_literal;
} unit_resolver;
static size_t resolve_operand(void *opaque, const xxbyte_instruction *instruction, uint32_t operand, char *buffer, size_t cap)
{
    unit_resolver *r = (unit_resolver *)opaque;
    xxbyte_python_object table = 0, object;
    xxbyte_python_object_desc d;
    const xxbyte_operand *op;
    const uint8_t *text;
    size_t n;
    uint32_t index;
    if (!cap || operand >= instruction->operand_count)
        return 0;
    buffer[0] = 0;
    op = instruction->operands + operand;
    if (op->type != XXBYTE_OPERAND_INDEX || op->value < 0 || (uint64_t)op->value > UINT32_MAX)
        return 0;
    index = (uint32_t)op->value;
    if (op->kind == XXBYTE_INDEX_CONSTANT)
        table = r->view->members[XXBYTE_PYTHON_CODE_CONSTS];
    else if (op->kind == XXBYTE_INDEX_NAME)
        table = r->view->members[XXBYTE_PYTHON_CODE_NAMES];
    else if (op->kind == XXBYTE_INDEX_LOCAL || op->kind == XXBYTE_INDEX_FREE)
        table =
            r->view
                ->members[r->view->mode >= XXBYTE_PYTHON_MODE(3, 11) ? XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES : XXBYTE_PYTHON_CODE_VARNAMES];
    if (op->kind == XXBYTE_INDEX_FREE && r->view->mode < XXBYTE_PYTHON_MODE(3, 11))
    {
        table = r->view->members[XXBYTE_PYTHON_CODE_CELLVARS];
        if (xxbyte_python_object_info(r->file, table, &d) != XXBYTE_STATUS_OK)
            return 0;
        if (index >= d.count)
        {
            index -= d.count;
            table = r->view->members[XXBYTE_PYTHON_CODE_FREEVARS];
        }
    }
    if (!table || xxbyte_python_object_child(r->file, table, index, &object) != XXBYTE_STATUS_OK ||
        xxbyte_python_object_info(r->file, object, &d) != XXBYTE_STATUS_OK)
        return 0;
    if (r->max_literal && op->kind == XXBYTE_INDEX_CONSTANT && d.payload.size > r->max_literal &&
        (d.kind == XXBYTE_PYTHON_OBJECT_STR || d.kind == XXBYTE_PYTHON_OBJECT_BYTES || d.kind == XXBYTE_PYTHON_OBJECT_LONG))
    {
        snprintf(buffer, cap, "<literal omitted: %u bytes>", d.payload.size);
        return strlen(buffer);
    }
    if (d.kind == XXBYTE_PYTHON_OBJECT_STR || d.kind == XXBYTE_PYTHON_OBJECT_BYTES)
    {
        n = d.count;
        if (n > cap - 1)
            n = cap - 1;
        if (xxbyte_python_string_bytes(r->file, object, 0, n, &text) != XXBYTE_STATUS_OK)
            return 0;
        /* A comment annotation, with a visible marker for truncation/NUL. */
        memcpy(buffer, text, n);
        if (r->view->mode == XXBYTE_PYTHON_MODE(2, 7))
            for (size_t j = 0; j < n; j++) if ((unsigned char)buffer[j] >= 127) buffer[j] = '?';
        buffer[n] = 0;
        if (memchr(buffer, 0, n))
            snprintf(buffer, cap, "<text with NUL; %u bytes>", d.count);
        else if (n < d.count && cap > 4)
        {
            memcpy(buffer + cap - 4, "...", 4);
        }
    }
    else if (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
        snprintf(buffer, cap, "%" PRId64, d.int64_value);
    else if (d.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT)
        return py_format_float(buffer, cap, d.real);
    else if (d.kind == XXBYTE_PYTHON_OBJECT_NONE)
        snprintf(buffer, cap, "None");
    else if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE || d.kind == XXBYTE_PYTHON_OBJECT_FALSE)
        snprintf(buffer, cap, "%s", d.kind == XXBYTE_PYTHON_OBJECT_TRUE ? "True" : "False");
    else
        snprintf(buffer, cap, "<marshal kind %u, count %u>", (unsigned)d.kind, d.count);
    return strlen(buffer);
}
static void signature(xdc_writer *w, const xxbyte_python_code_view *v, size_t index, const char *name)
{
    char text[128];
    uint32_t i, n = (uint32_t)v->metadata.argcount, kw = (uint32_t)v->metadata.kwonlyargcount;
    bool comma = false;
    /* Arbitrary Unicode/keyword/duplicate metadata is not asserted as a valid
     * identifier. Stable placeholders are explicit in every fallback. */
    xdc_writer_comment(w, name);
    xdc_writer_comment(w, "fallback: creation site unknown; defaults, annotations, decorators and class/function kind unknown; parameter "
                          "names are placeholders");
    snprintf(text, sizeof(text), "def _code_%zu(", index);
    xdc_writer_write(w, text);
    if (v->mode == XXBYTE_PYTHON_MODE(2, 7) && n > 255) {
        xdc_writer_write(w, "*args, **kwargs):\n");
        return;
    }
    for (i = 0; i < n; ++i)
    {
        snprintf(text, sizeof(text), "%sp%u", comma ? ", " : "", i);
        xdc_writer_write(w, text);
        comma = true;
        if (v->mode >= XXBYTE_PYTHON_MODE(3, 8) && i + 1 == (uint32_t)v->metadata.posonlyargcount)
            xdc_writer_write(w, ", /");
    }
    if (v->metadata.flags & 4u)
    {
        xdc_writer_write(w, comma ? ", *args" : "*args");
        comma = true;
    }
    else if (kw)
    {
        xdc_writer_write(w, comma ? ", *" : "*");
        comma = true;
    }
    for (i = 0; i < kw; ++i)
    {
        snprintf(text, sizeof(text), "%sk%u", comma ? ", " : "", i);
        xdc_writer_write(w, text);
        comma = true;
    }
    if (v->metadata.flags & 8u)
        xdc_writer_write(w, comma ? ", **kwargs" : "**kwargs");
    xdc_writer_write(w, "):\n");
}
static void disassemble_limited(xdc_writer *w, const xxbyte_python_file *file, const xxbyte_python_code_view *v, size_t *budget, size_t max_literal, bool compact);
void py_disassemble(xdc_writer *w, const xxbyte_python_file *file, const xxbyte_python_code_view *v, size_t *budget)
{
    disassemble_limited(w, file, v, budget, 0, false);
}

/* Source fallback comments must not introduce a 255-line parent delta:
 * legacy CPython would then skip the parent's entire peephole pass. Retain
 * every annotation on one bounded comment line. DIS/raw formatting is kept. */
void py_disassemble_source(xdc_writer *w, const xxbyte_python_file *file, const xxbyte_python_code_view *v, size_t *budget)
{
    disassemble_limited(w, file, v, budget, 0,
        v->mode >= XXBYTE_PYTHON_MODE(3, 6) && v->mode <= XXBYTE_PYTHON_MODE(3, 9));
}
static void disassemble_limited(xdc_writer *w, const xxbyte_python_file *file, const xxbyte_python_code_view *v, size_t *budget, size_t max_literal, bool compact)
{
    uint32_t offset = 0;
    char line[1024], text[768];
    unit_resolver resolver = {file, v, max_literal};
    snprintf(line, sizeof(line), "CPython %u.%u, first line %d; %u code bytes", (unsigned)(v->mode >> 8), (unsigned)(v->mode & 255),
             v->metadata.first_line, v->metadata.code_size);
    xdc_writer_comment(w, line);
    while (offset < v->metadata.code_size && w->text.status == XXDECOMPILER_OK)
    {
        xxbyte_instruction insn;
        if (!*budget)
        {
            w->text.status = XXDECOMPILER_LIMIT_REACHED;
            return;
        }
        --*budget;
        if (xxbyte_decode(XXBYTE_FAMILY_PYTHON, v->mode, v->code + offset, v->metadata.code_size - offset, offset, &insn) !=
                XXBYTE_STATUS_OK ||
            !insn.size || insn.size > v->metadata.code_size - offset)
        {
            w->text.status = XXDECOMPILER_INVALID_IMAGE;
            return;
        }
        xxbyte_format_ex(&insn, 0, resolve_operand, &resolver, text, sizeof(text));
        snprintf(line, sizeof(line), "%06u  %s", offset, text);
        if (compact)
        {
            if (!offset) xdc_writer_write(w, "# ");
            xdc_writer_comment_text(w, line);
            xdc_writer_write(w, " | ");
        }
        else xdc_writer_comment(w, line);
        offset += insn.size;
    }
    if (compact) xdc_writer_write(w, "\n");
    if (v->exception_table_size)
    {
        snprintf(line, sizeof(line), "exception table: %zu encoded bytes (validated)", v->exception_table_size);
        xdc_writer_comment(w, line);
        for (size_t at = 0; at < v->exception_table_size && w->text.status == XXDECOMPILER_OK; at += 16)
        {
            size_t count = v->exception_table_size - at, used;
            if (count > 16)
                count = 16;
            if (!*budget)
            {
                w->text.status = XXDECOMPILER_LIMIT_REACHED;
                return;
            }
            --*budget;
            used = (size_t)snprintf(line, sizeof(line), "exception bytes +%zu:", at);
            for (size_t j = 0; j < count; ++j)
                used += (size_t)snprintf(line + used, sizeof(line) - used, " %02x", v->exception_table[at + j]);
            xdc_writer_comment(w, line);
        }
    }
}
xxdecompiler_status xdc_python_decompile_unit(const void *context, size_t index, const xxdecompiler_unit_options *options,
                                              xxdecompiler_unit_result *result)
{
    const xxbyte_python_file *file = xdc_python_reader(context);
    const xxdecompiler_python_presentation *presentation = xdc_python_presentation(context);
    xxdecompiler_unit_info info;
    xxbyte_python_validation_diagnostic diagnostic;
    xxdecompiler_unit_syntax syntax = options ? options->syntax : XXDECOMPILER_UNIT_SOURCE;
    bool omit = false;
    size_t max_literal = presentation ? presentation->max_literal_bytes : 0;
    size_t i, n, cap = options && options->max_output_bytes ? options->max_output_bytes : 16u * 1024u * 1024u;
    size_t budget = options && options->max_instructions ? options->max_instructions : 8u * 1024u * 1024u;
    size_t validation_budget = 64u * 1024u * 1024u;
    uint32_t ends[65];
    size_t depth = 0;
    bool bodies[65];
    xdc_writer w;
    xdc_arena arena;
    xxdecompiler_status failure = XXDECOMPILER_OK;
    if (xdc_python_get_unit(context, index, &info) != XXDECOMPILER_OK || (unsigned)syntax > XXDECOMPILER_UNIT_DIS)
    {
        result->status = XXDECOMPILER_INVALID_ARGUMENT;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "invalid unit or syntax");
        return result->status;
    }
    if (cap > 256u * 1024u * 1024u || budget > 64u * 1024u * 1024u)
    {
        result->status = XXDECOMPILER_LIMIT_REACHED;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "unit output or work cap exceeded");
        return result->status;
    }
    if (xxbyte_python_validate_file(file, 1, &diagnostic) != XXBYTE_PYTHON_VALID)
    {
        result->status = XXDECOMPILER_INVALID_IMAGE;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "file validation %u: %s", (unsigned)diagnostic.status, diagnostic.message);
        return result->status;
    }
    if (syntax == XXDECOMPILER_UNIT_SOURCE && !xdc_python_module_root(context))
    {
        xxbyte_python_object root;
        xxdecompiler_unit_code_result check = {0};
        /* Preserve existing malformed-object diagnostics. A valid detached
         * function/class code object has no module creation site to recover. */
        if (xxbyte_python_root_object(file, &root) == XXBYTE_STATUS_OK && xdc_python_validate(file, root, &check) == XXDECOMPILER_OK)
        {
            result->status = XXDECOMPILER_UNSUPPORTED;
            snprintf(result->diagnostic, sizeof(result->diagnostic), "SOURCE requires a module root; detached function/class code needs a creation site");
            return result->status;
        }
    }
    n = info.code_object_count;
    result->code_objects = (xxdecompiler_unit_code_result *)calloc(n, sizeof(*result->code_objects));
    if (n && !result->code_objects)
    {
        result->status = XXDECOMPILER_OUT_OF_MEMORY;
        return result->status;
    }
    result->code_object_count = n;
    xdc_writer_init(&w, cap);
    xdc_arena_init(&arena, 1024u * 1024u);
    if (max_literal) {
        failure = xdc_python_literal_limit(file, max_literal, &omit);
        if (failure != XXDECOMPILER_OK) goto generated;
    }
    if (omit && syntax == XXDECOMPILER_UNIT_RAW) syntax = XXDECOMPILER_UNIT_DIS;
    if (syntax == XXDECOMPILER_UNIT_SOURCE)
    {
        for (i = 0; i < n; ++i)
        {
            const xxdecompiler_method *m = xdc_python_method(context, i);
            if (!m || !(result->code_objects[i].qualified_name = unit_copy(m->selector)))
            {
                failure = XXDECOMPILER_OUT_OF_MEMORY;
                break;
            }
        }
        if (!omit && failure == XXDECOMPILER_OK && n && (!xdc_python_loadable(file, result->code_objects[0].reason, sizeof(result->code_objects[0].reason)) ||
                                                       !xdc_python_compiler_headers(file, result->code_objects[0].reason, sizeof(result->code_objects[0].reason))))
            for (i = 1; i < n; ++i) /* K27: CPython refuses the file or it is not compiler output: every object falls back with this reason. */
                memcpy(result->code_objects[i].reason, result->code_objects[0].reason, sizeof(result->code_objects[i].reason));
        else if (!omit && failure == XXDECOMPILER_OK && py_source_module(context, options, result, &w))
            goto generated;
    }
    if (syntax != XXDECOMPILER_UNIT_DIS || omit)
        xdc_writer_comment(&w, "INCOMPLETE Python module; fallback output is not recovered source");
    for (i = 0; i < n && w.text.status == XXDECOMPILER_OK; ++i)
    {
        xxbyte_python_object object = xdc_python_method_object(context, i);
        xxbyte_python_code_view view;
        xxbyte_python_object_desc desc;
        const xxdecompiler_method *method = xdc_python_method(context, i);
        xxdecompiler_unit_code_result *entry = result->code_objects + i;
        char *name;
        if (!method || xxbyte_python_object_code_view(file, object, &view) != XXBYTE_STATUS_OK ||
            xxbyte_python_object_info(file, object, &desc) != XXBYTE_STATUS_OK)
        {
            failure = XXDECOMPILER_INVALID_IMAGE;
            break;
        }
        if (view.metadata.code_size > validation_budget)
        {
            failure = XXDECOMPILER_LIMIT_REACHED;
            break;
        }
        validation_budget -= view.metadata.code_size;
        if (!entry->qualified_name)
            entry->qualified_name = unit_copy(method->selector);
        if (!entry->qualified_name)
        {
            failure = XXDECOMPILER_OUT_OF_MEMORY;
            break;
        }
        if (syntax == XXDECOMPILER_UNIT_SOURCE)
        {
            while (depth && desc.span.offset >= ends[depth - 1])
            {
                if (bodies[depth - 1])
                    xdc_writer_indent(&w, -1);
                --depth;
            }
            if (depth >= 65)
            {
                failure = XXDECOMPILER_LIMIT_REACHED;
                break;
            }
        }
        if (xdc_python_validate(file, object, entry) != XXDECOMPILER_OK || entry->outcome == XXDECOMPILER_CODE_FAILED)
        {
            entry->outcome = XXDECOMPILER_CODE_FAILED;
            ++result->failed_count;
            xdc_writer_comment(&w, entry->qualified_name);
            xdc_writer_comment(&w, entry->reason);
            /* Still track failed parents, retaining descendants inside an
             * explicitly unknown scope without claiming a failed definition. */
            if (syntax == XXDECOMPILER_UNIT_SOURCE)
            {
                ends[depth] = desc.span.offset + desc.span.size;
                bodies[depth++] = false;
            }
            continue;
        }
        /* A requested listing is complete when every object validates and
         * renders. A listing substituted for omitted output is a fallback. */
        if (syntax == XXDECOMPILER_UNIT_DIS && !omit)
        {
            entry->outcome = XXDECOMPILER_CODE_DISASSEMBLED;
            xdc_writer_comment(&w, entry->qualified_name);
            disassemble_limited(&w, file, &view, &budget, max_literal, false);
            continue;
        }
        entry->outcome = XXDECOMPILER_CODE_FALLBACK;
        ++result->fallback_count;
        if (omit)
            snprintf(entry->reason, sizeof(entry->reason), "literal omitted by max-literal budget; module is incomplete");
        if (!entry->reason[0])
            snprintf(entry->reason, sizeof(entry->reason), "disassembly/raw syntax is not structured source");
        if (syntax == XXDECOMPILER_UNIT_RAW)
        {
            xxdecompiler_result raw = {0};
            xxdecompiler_options raw_options = {0};
            size_t cost = (size_t)view.metadata.code_size / 2;
            if (cost > budget)
            {
                failure = XXDECOMPILER_LIMIT_REACHED;
                break;
            }
            raw_options.max_output_bytes = cap;
            /* The unit budget spans all methods. Each call also has its own ceiling. */
            raw_options.max_instructions = budget < XDC_METHOD_MAX_INSTRUCTIONS ? budget : XDC_METHOD_MAX_INSTRUCTIONS;
            budget -= cost;
            if (xxdecompiler_decompile_method(method, &raw_options, &raw) == XXDECOMPILER_OK)
                xdc_writer_write(&w, raw.source);
            else
            {
                snprintf(entry->reason, sizeof(entry->reason), "%s", raw.diagnostic);
                entry->offset = raw.byte_offset;
                xdc_writer_comment(&w, entry->qualified_name);
                xdc_writer_comment(&w, entry->reason);
            }
            xxdecompiler_result_free(&raw);
        }
        else
        {
            bool body = syntax == XXDECOMPILER_UNIT_SOURCE && i != 0;
            if (body)
            {
                name = (char *)xdc_arena_alloc(&arena, strlen(entry->qualified_name) + 1);
                if (!name)
                {
                    failure = arena.status;
                    break;
                }
                strcpy(name, entry->qualified_name);
                signature(&w, &view, i, name);
                xdc_writer_indent(&w, 1);
            }
            else
                xdc_writer_comment(&w, entry->qualified_name);
            xdc_writer_comment(&w, entry->reason);
            if (syntax == XXDECOMPILER_UNIT_SOURCE)
                xdc_writer_write(&w, view.mode == XXBYTE_PYTHON_MODE(2, 7) ? "pass\n" : "...\n");
            disassemble_limited(&w, file, &view, &budget, max_literal, false);
            if (syntax == XXDECOMPILER_UNIT_SOURCE)
            {
                ends[depth] = desc.span.offset + desc.span.size;
                bodies[depth++] = body;
            }
        }
    }
generated:
    if (presentation && presentation->lines && w.text.status == XXDECOMPILER_OK)
    {
        xdc_writer annotated;
        xdc_writer_init(&annotated, cap);
        failure = xdc_python_line_comments(context, &annotated, &budget);
        if (w.text.data) xdc_writer_write(&annotated, w.text.data);
        xdc_writer_free(&w);
        w = annotated;
    }
    xdc_arena_free(&arena);
    if (failure == XXDECOMPILER_OK)
        failure = w.text.status;
    if (failure != XXDECOMPILER_OK)
    {
        xdc_writer_free(&w);
        xxdecompiler_unit_result_free(result);
        result->struct_size = sizeof(*result);
        result->version = XXDECOMPILER_UNIT_VERSION;
        result->status = failure;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "unit generation failed: %s", xxdecompiler_status_string(failure));
        return failure;
    }
    result->source = w.text.data;
    result->source_size = w.text.size;
    w.text.data = NULL;
    xdc_writer_free(&w);
    result->complete = !result->fallback_count && !result->failed_count
        && (result->structured_count == n || (syntax == XXDECOMPILER_UNIT_DIS && !omit));
    result->status = XXDECOMPILER_OK;
    return XXDECOMPILER_OK;
}
/* Decompile one code object of the module as structured source (detached
 * rules) or a marked fallback. code_index follows the unit code-object order. */
xxdecompiler_status xdc_python_decompile_code(const void *context, size_t code_index, const xxdecompiler_unit_options *options,
                                              xxdecompiler_unit_result *result)
{
    if (code_index == 0)
        return xdc_python_decompile_unit(context, 0, options, result);
    const xxbyte_python_file *file = xdc_python_reader(context);
    xxdecompiler_unit_info info;
    xxbyte_python_validation_diagnostic diagnostic;
    size_t n, i;
    size_t cap = options && options->max_output_bytes ? options->max_output_bytes : 16u * 1024u * 1024u;
    xdc_writer w;
    if (xdc_python_get_unit(context, 0, &info) != XXDECOMPILER_OK)
    {
        result->status = XXDECOMPILER_INVALID_ARGUMENT;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "invalid unit");
        return result->status;
    }
    if (cap > 256u * 1024u * 1024u)
    {
        result->status = XXDECOMPILER_LIMIT_REACHED;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "unit output cap exceeded");
        return result->status;
    }
    if (xxbyte_python_validate_file(file, 1, &diagnostic) != XXBYTE_PYTHON_VALID)
    {
        result->status = XXDECOMPILER_INVALID_IMAGE;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "file validation %u: %s", (unsigned)diagnostic.status, diagnostic.message);
        return result->status;
    }
    if (!xdc_python_loadable(file, result->diagnostic, sizeof(result->diagnostic)) ||
        !xdc_python_compiler_headers(file, result->diagnostic, sizeof(result->diagnostic)))
    {
        result->status = XXDECOMPILER_UNSUPPORTED; /* K27: no structured claim for a file CPython refuses. */
        return result->status;
    }
    n = info.code_object_count;
    if (code_index >= n)
    {
        result->status = XXDECOMPILER_INVALID_ARGUMENT;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "code object index out of range");
        return result->status;
    }
    result->code_objects = (xxdecompiler_unit_code_result *)calloc(n, sizeof(*result->code_objects));
    if (n && !result->code_objects)
    {
        result->status = XXDECOMPILER_OUT_OF_MEMORY;
        return result->status;
    }
    result->code_object_count = n;
    for (i = 0; i < n; ++i)
    {
        const xxdecompiler_method *method = xdc_python_method(context, i);
        if (!method || !(result->code_objects[i].qualified_name = unit_copy(method->selector)))
        {
            xxdecompiler_unit_result_free(result);
            result->struct_size = sizeof(*result);
            result->version = XXDECOMPILER_UNIT_VERSION;
            result->status = XXDECOMPILER_OUT_OF_MEMORY;
            return result->status;
        }
    }
    xdc_writer_init(&w, cap);
    if (!py_source_code(context, options, code_index, result, &w) || w.text.status != XXDECOMPILER_OK)
    {
        xdc_writer_free(&w);
        xxdecompiler_unit_result_free(result);
        result->struct_size = sizeof(*result);
        result->version = XXDECOMPILER_UNIT_VERSION;
        result->status = XXDECOMPILER_UNSUPPORTED;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "code object source is not available");
        return result->status;
    }
    result->source = w.text.data;
    result->source_size = w.text.size;
    w.text.data = NULL;
    xdc_writer_free(&w);
    result->complete = false;
    result->status = XXDECOMPILER_OK;
    return XXDECOMPILER_OK;
}

