/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include <string.h>

static bool function_expr(py_source *s, py_expr *e, size_t index, py_expr **found, unsigned depth)
{
    if (!e) return true;
    if (depth > 100 || !s->print_work) return false;
    --s->print_work;
    if (e->kind == PE_FUNCTION && e->code == index)
    {
        if (*found && *found != e) return false;
        *found = e;
    }
    if (!function_expr(s, e->a, index, found, depth + 1)
        || !function_expr(s, e->b, index, found, depth + 1)
        || !function_expr(s, e->c, index, found, depth + 1)) return false;
    for (size_t i = 0; i < e->count; i++)
        if (!e->items || !function_expr(s, e->items[i], index, found, depth + 1)) return false;
    return true;
}

/* Inspect only the parent's recovered suites, never a child's body. Match
 * the code handle through its creation node, not an ambiguous source name. */
static bool definition(py_source *s, py_stmt *first, size_t index, py_stmt **found, py_expr **expr, unsigned depth)
{
    if (depth > 64) return false;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!s->print_work) return false;
        --s->print_work;
        if (st->kind == PS_DEF && st->a && st->a->kind == PE_NAME && st->b
            && (st->b->kind == PE_FUNCTION || st->b->kind == PE_CLASS) && st->b->code == index)
        {
            if (*found) return false;
            *found = st;
        }
        if (!function_expr(s, st->a, index, expr, 0) || !function_expr(s, st->b, index, expr, 0)
            || !function_expr(s, st->c, index, expr, 0)
            || !definition(s, st->body, index, found, expr, depth + 1)
            || !definition(s, st->orelse, index, found, expr, depth + 1)
            || !definition(s, st->finalbody, index, found, expr, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
        {
            if (!s->print_work) return false;
            --s->print_work;
            if (!definition(s, h->body, index, found, expr, depth + 1)) return false;
        }
    }
    return true;
}

static void reset_print(py_source *s, xdc_writer *w)
{
    w->text.size = 0;
    if (w->text.data) w->text.data[0] = 0;
    w->indent = 0;
    w->start = true;
    memset(s->printed, 0, s->printed_count);
    s->print_used = 0;
    s->counted_bytes = s->counted_lines = 0;
    s->line_writer = NULL;
    /* Retained-import state belongs to the discarded output. */
    s->root_import_end = 0;
    for (size_t i = 0; i < s->count; i++)
        s->codes[i].published = s->codes[i].detached = 0;
}

/* Establish which parents actually printed. Recovery state alone is not
 * enough: literal/signature/context printing can still make a body opaque.
 * The probe consumes the same bounded work budget as the selected output. */
bool py_print_selection(py_source *s, xdc_writer *w, size_t index, bool *known)
{
    /* A failed publication proof is not evidence that the parent fell back. */
    *known = true;
    if (!py_print_code(s, w, s->root, 0))
    {
        if (w->text.status != XXDECOMPILER_OK) return false;
        reset_print(s, w);
        if (!py_print_detached_module(s, w)) return false;
    }
    size_t parent = s->codes[index].parent;
    bool actual = parent < s->count && s->codes[parent].published == 2;
    *known = actual;
    size_t outer = index;
    if (actual)
    {
        *known = true;
        /* Retain real enclosing function/class source where lexical names,
         * closure cells or private mangling require it. These context bodies
         * receive no selection credit. Module-level definitions stay small. */
        for (unsigned depth = 0; parent != s->root && parent < s->count; depth++)
        {
            if (depth > 64 || !s->print_work) return false;
            --s->print_work;
            outer = parent;
            parent = s->codes[parent].parent;
        }
    }
    bool outer_known = parent < s->count && s->codes[parent].published == 2;
    if (actual)
    {
        /* Module bindings can affect compiler call specialization. If the
         * existing independence proof needs those facts (or other scope
         * history), retain the already-printed unit as compilation context.
         * Do not turn that proof's conservative reason into a body refusal. */
        for (size_t i = 0; i < s->count; i++)
        {
            size_t ancestor = i;
            for (unsigned depth = 0; ancestor < s->count && ancestor != outer; depth++)
            {
                if (depth > 64 || !s->print_work) return false;
                --s->print_work;
                ancestor = s->codes[ancestor].parent;
            }
            if (ancestor != outer) continue;
            xxdecompiler_unit_code_result saved = *s->codes[i].result;
            bool independent = py_detached_context(s, s->codes + i);
            *s->codes[i].result = saved;
            if (!independent || s->codes[i].detached_binding_rewrite)
            {
                s->codes[index].detached = 1;
                return true;
            }
        }
    }
    /* A detached child may now depend on proven dead bindings in opaque
     * ancestors. Retain the already printed lexical context for selection. */
    if (!actual && s->codes[index].published == 2)
    {
        /* Contextual publication does not prove parent creation facts. */
        *known = false;
        s->codes[index].detached = 1;
        return true;
    }
    reset_print(s, w);
    if (!actual) return false;
    py_stmt *site = NULL;
    py_expr *expr = NULL;
    if (!py_detached_prelude(s, w, s->root)) return false;
    bool ok;
    if (outer_known)
    {
        if (!definition(s, s->codes[parent].first, outer, &site, &expr, 0) || (!site && !expr)) return false;
        size_t previous = s->current_code;
        s->current_code = parent;
        ok = site ? py_print_def(s, w, site->a->text, site->b, 0)
            : py_print_expr(s, w, expr, 0) && xdc_writer_write(w, "\n");
        s->current_code = previous;
    }
    else
        ok = py_detached_printable(s, outer) && py_print_detached(s, w, outer, 0);
    if (!ok) return false;
    /* Publication starts at the selected subtree even when real enclosing
     * definitions were required for compilation. The flag is private and is
     * not a request to emit a detached-definition comment. */
    s->codes[index].detached = 1;
    return true;
}
