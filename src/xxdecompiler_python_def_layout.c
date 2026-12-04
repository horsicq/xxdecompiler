/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Line layout of a def header.
 *
 * CPython 3.10 to 3.13 fold an all-constant positional default tuple, and
 * 3.12/3.13 an all-constant annotation tuple, after code generation. Every
 * folded element leaves a NOP with its own source line; a NOP survives when
 * neither neighbour is on the same line. A header that spans several lines
 * therefore leaves NOPs in front of the folded tuple while the decorators or
 * earlier function attributes are on the stack. Their number depends only on
 * which parameters share the line of the `def` keyword:
 *
 *   defaults:     one NOP per run of defaults on one line; a last run on the
 *                 def line is absorbed by the tuple load.
 *   annotations:  the parameter name is charged to the def line and its
 *                 value to the annotation's line: two NOPs per annotation
 *                 that is not on the def line, minus the first when the
 *                 preceding instruction is on the def line (a default tuple,
 *                 keyword defaults).
 *
 * The recovery records these NOPs, a def statement claims the ones in front
 * of its own folded tuples, and the printer breaks the header where the
 * counts require it. Anything else stays a fallback. */
#include "xxdecompiler_python_def_layout.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define LAYOUT_MAX_PARAMETERS 4096u
static bool modern(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13);
}
static bool tuple_constant(py_source *s, const py_code *c, uint32_t arg, uint32_t *count)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (arg >= c->view.metadata.const_count
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return false;
    *count = (uint32_t)d.count;
    return true;
}
bool py_def_layout_nop(py_source *s, py_code *c, uint32_t pc, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (!modern(c) || !c->layout_nops || c->type_scope || c->type_class || c->genexpr
        || pc >= end || end > c->norm.count || ops[pc].id != OP(NOP)) return false;
    uint32_t load = pc, elements = 0;
    while (load < end && ops[load].id == OP(NOP))
    {
        if (!s->work) return false;
        --s->work;
        ++load;
    }
    /* The run ends at the load of a folded tuple and is never longer than
     * the elements that were folded into it. No jump enters the run. */
    if (load >= end || ops[load].id != OP(LOAD_CONST) || ops[load].raw.id != OP(LOAD_CONST)
        || !tuple_constant(s, c, ops[load].arg, &elements) || !elements) return false;
    uint32_t first = pc;
    while (first && ops[first - 1].id == OP(NOP) && c->layout_nops[first - 1]) --first;
    if (load - first > elements) return false;
    if (c->block_at && (c->block_at[pc] != c->block_at[load] || (pc && c->block_at[pc - 1] != c->block_at[pc]))) return false;
    c->layout_nops[pc] = 1;
    return true;
}
static bool claim(py_source *s, py_code *c, py_expr *value, unsigned *count)
{
    *count = 0;
    if (!value || value->kind != PE_CONST || value->first_op == PY_NO_INDEX || value->first_op >= c->norm.count
        || c->norm.ops[value->first_op].id != OP(LOAD_CONST)) return true;
    for (uint32_t j = value->first_op; j && c->norm.ops[j - 1].id == OP(NOP) && c->layout_nops[j - 1]; --j)
    {
        if (!s->work || *count >= LAYOUT_MAX_PARAMETERS) return false;
        --s->work;
        c->layout_nops[j - 1] = 2;
        ++*count;
    }
    return true;
}
bool py_def_layout_claim(py_source *s, py_code *c, py_expr *function)
{
    unsigned defaults, annotations;
    if (!function || function->kind != PE_FUNCTION) return true;
    function->layout_defaults = function->layout_annotations = 0;
    if (!c->layout_nops) return true;
    if (function->a && function->a == function->c) return false;
    if (!claim(s, c, function->a, &defaults) || !claim(s, c, function->c, &annotations)) return false;
    function->layout_defaults = (uint16_t)defaults;
    function->layout_annotations = (uint16_t)annotations;
    if (defaults || annotations)
    {
        /* Refuse here, with the recovery's own reason, when no header layout
         * reproduces the claimed runs; the printer repeats the same plan. */
        const uint8_t *breaks;
        const char *name = py_text(s, s->codes[function->code].view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!name || !strcmp(name, "<lambda>") || !py_def_layout_plan(s, function, false, &breaks, &s->work))
        {
            py_reason(c->result, c->norm.ops + (defaults ? function->a : function->c)->first_op, "NOP interleaves pending expression effects");
            return false;
        }
    }
    return true;
}
bool py_def_layout_closed(py_source *s, const py_code *c)
{
    if (!c->layout_nops) return true;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->layout_nops[pc] == 1)
        {
            py_reason(c->result, c->norm.ops + pc, "NOP interleaves pending expression effects");
            return false;
        }
    }
    return true;
}
static size_t folded_count(py_source *s, const py_expr *e)
{
    xxbyte_python_object_desc d;
    if (!e || e->kind != PE_CONST || xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return SIZE_MAX;
    return d.count;
}
static bool annotated(py_source *s, const py_expr *annotations, size_t pairs, const char *name, size_t *work)
{
    for (size_t i = 0; i < pairs; i++)
    {
        xxbyte_python_object key;
        const char *text;
        if (!*work) return false;
        --*work;
        if (xxbyte_python_object_child(s->file, annotations->object, (uint32_t)(2 * i), &key) == XXBYTE_STATUS_OK
            && (text = py_text(s, key, false)) != NULL && !strcmp(text, name)) return true;
    }
    return false;
}
bool py_def_layout_plan(py_source *s, py_expr *fn, bool lambda, const uint8_t **out, size_t *work)
{
    *out = NULL;
    if (!fn || fn->kind != PE_FUNCTION) return false;
    unsigned kd = fn->layout_defaults, ka = fn->layout_annotations;
    if (!kd && !ka) return true;
    py_code *c = s->codes + fn->code;
    const xxbyte_python_code_object *m = &c->view.metadata;
    if (lambda || !modern(c)) return false;
    size_t args = (size_t)m->argcount, kw = (size_t)m->kwonlyargcount;
    size_t total = args + kw + ((m->flags & 4) ? 1 : 0) + ((m->flags & 8) ? 1 : 0);
    if (total > LAYOUT_MAX_PARAMETERS) return false;
    size_t defaults = folded_count(s, fn->a), pairs = folded_count(s, fn->c);
    bool folded_defaults = defaults != SIZE_MAX, folded_annotations = pairs != SIZE_MAX;
    if ((kd && (!folded_defaults || !defaults || defaults > args || kd > defaults))
        || (ka && (!folded_annotations || !pairs || pairs % 2 || ka > pairs))) return false;
    if (folded_annotations) pairs /= 2;
    /* Annotation NOPs exist only where the compiler charges an annotation
     * value to its own line: always in 3.12/3.13; in 3.10/3.11 not for the
     * strings a future import makes of every annotation. */
    bool annotation_lines = folded_annotations
        && (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) || !(m->flags & UINT32_C(0x1000000)));
    if (ka && !annotation_lines) return false;
    bool previous_on_def_line = fn->a != NULL || fn->b != NULL;
    unsigned q = 0;
    if (ka)
    {
        if ((ka & 1u) != (previous_on_def_line ? 1u : 0u)) return false;
        q = (ka + (previous_on_def_line ? 1u : 0u)) / 2u;
    }
    uint8_t *breaks = (uint8_t *)xdc_arena_alloc(&s->arena, total + 1);
    uint8_t *has_default = (uint8_t *)xdc_arena_alloc(&s->arena, total + 1);
    uint8_t *has_annotation = (uint8_t *)xdc_arena_alloc(&s->arena, total + 1);
    if (!breaks || !has_default || !has_annotation) return false;
    memset(breaks, 0, total + 1);
    memset(has_default, 0, total + 1);
    memset(has_annotation, 0, total + 1);
    for (size_t i = 0; i < total; i++)
    {
        size_t slot = i;
        if (!*work) return false;
        --*work;
        /* The same order as py_print_parameters: positional, *args,
         * keyword-only, **kwargs. */
        if (i == args && (m->flags & 4)) slot = args + kw;
        else if (i >= args)
        {
            slot = i - ((m->flags & 4) ? 1 : 0);
            if (slot >= args + kw) slot = args + kw + ((m->flags & 4) ? 1 : 0);
        }
        has_default[i] = folded_defaults && i < args && i >= args - defaults;
        if (annotation_lines)
        {
            py_expr *name = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, (uint32_t)slot);
            if (!name || !name->text) return false;
            has_annotation[i] = annotated(s, fn->c, pairs, name->text, work);
        }
    }
    bool returns = annotation_lines && annotated(s, fn->c, pairs, "return", work);
    /* `prefix` parameters stay on the def line; the others follow on later
     * lines, and so does a return annotation behind them. */
    for (size_t prefix = total + 1; prefix-- > 0;)
    {
        unsigned before = 0, after = 0, off_line = 0;
        if (*work < total + 1) return false;
        *work -= total + 1;
        for (size_t i = 0; i < total; i++)
        {
            if (has_default[i]) { if (i < prefix) before = 1; else ++after; }
            if (i >= prefix && has_annotation[i]) ++off_line;
        }
        for (unsigned tail = 0; tail < 2; tail++)
        {
            /* tail: the closing parenthesis and the return annotation start
             * a line of their own although every parameter is on the def line. */
            if (tail && (prefix != total || !returns)) continue;
            unsigned off = off_line + ((returns && (prefix < total || tail)) ? 1u : 0u);
            if (annotation_lines && off != q) continue;
            if (folded_defaults && !(kd == 0 ? after == 0 : (after >= 1 && kd >= before + 1 && kd <= before + after))) continue;
            if (prefix < total) breaks[prefix] = 1;
            if (folded_defaults && kd)
            {
                unsigned runs = kd - before, seen = 0;
                for (size_t i = prefix; i < total; i++)
                    if (has_default[i] && seen++ && seen <= runs) breaks[i] = 1;
            }
            breaks[total] = (uint8_t)tail;
            *out = breaks;
            return true;
        }
    }
    return false;
}
