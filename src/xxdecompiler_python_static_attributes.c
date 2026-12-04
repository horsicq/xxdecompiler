/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_static_attributes.h"
#include <string.h>
#define STATIC_CAP 4096u
#define STATIC_DEPTH 64u
struct py_static_attributes
{
    py_code *owner;
    const char **names;
    uint8_t *seen;
    uint32_t *log;
    size_t count, used;
};
static bool charge(py_source *s)
{
    if (!s->print_work) return false;
    --s->print_work;
    return true;
}
static bool note(py_source *s, const char *name)
{
    struct py_static_attributes *a = s->static_attributes;
    if (!a) return true;
    if (!name || !charge(s)) return false;
    /* A nested class can be opaque while its methods print detached inside
     * that class. Those stores belong to the nested class, even when its
     * own structured-body transaction was never entered. */
    size_t index = s->current_code;
    bool enclosed = false;
    for (unsigned depth = 0; index < s->count && depth <= STATIC_DEPTH; depth++)
    {
        if (!charge(s)) return false;
        const py_code *scope = s->codes + index;
        if (scope->class_body) { enclosed = scope == a->owner; break; }
        index = scope->parent;
    }
    if (!enclosed) return true;
    size_t low = 0, high = a->count;
    while (low < high)
    {
        if (!charge(s)) return false;
        size_t mid = low + (high - low) / 2;
        if (strcmp(a->names[mid], name) < 0) low = mid + 1;
        else high = mid;
    }
    /* The extra slot records an unexpected name, without failing a method
     * that might subsequently decline for an independent print reason. */
    if (low == a->count || strcmp(a->names[low], name)) low = a->count;
    if (!a->seen[low])
    {
        if (a->used > a->count) return false;
        a->seen[low] = 1;
        a->log[a->used++] = (uint32_t)low;
    }
    return true;
}
bool py_static_begin(py_source *s, py_code *c, py_static_checkpoint *mark)
{
    mark->previous = s->static_attributes;
    mark->used = mark->previous ? mark->previous->used : 0;
    mark->owner = false;
    if (!c->class_body || c->view.mode < XXBYTE_PYTHON_MODE(3, 13)) return true;
    xxbyte_python_object_desc d;
    if (!c->static_attributes || xxbyte_python_object_info(s->file, c->static_attributes, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) goto invalid;
    if (d.count > STATIC_CAP) goto limit;
    struct py_static_attributes *a = (struct py_static_attributes *)xdc_arena_alloc(&s->arena, sizeof(*a));
    if (!a) goto limit;
    memset(a, 0, sizeof(*a));
    a->owner = c;
    a->count = d.count;
    /* All products are bounded by STATIC_CAP before allocation. */
    a->names = (const char **)xdc_arena_alloc(&s->arena, (d.count + 1) * sizeof(*a->names));
    a->seen = (uint8_t *)xdc_arena_alloc(&s->arena, d.count + 1);
    a->log = (uint32_t *)xdc_arena_alloc(&s->arena, (d.count + 1) * sizeof(*a->log));
    if (!a->names || !a->seen || !a->log) goto limit;
    memset(a->seen, 0, d.count + 1);
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object value;
        if (!charge(s)) goto limit;
        if (xxbyte_python_object_child(s->file, c->static_attributes, i, &value) != XXBYTE_STATUS_OK
            || !(a->names[i] = py_text(s, value, true))
            || (i && strcmp(a->names[i - 1], a->names[i]) >= 0)) goto invalid;
    }
    s->static_attributes = a;
    mark->owner = true;
    return true;
invalid:
    py_reason(c->result, NULL, "class __static_attributes__ tuple does not match printed method stores");
    return false;
limit:
    py_reason(c->result, NULL, "class static-attribute proof work/allocation limit");
    return false;
}
bool py_static_end(py_source *s, py_code *c, const py_static_checkpoint *mark, bool ok)
{
    struct py_static_attributes *a = s->static_attributes;
    if (mark->owner)
    {
        if (ok && (!a || a->seen[a->count] || a->used != a->count))
        {
            py_reason(c->result, NULL, "class __static_attributes__ tuple does not match printed method stores");
            ok = false;
        }
        s->static_attributes = mark->previous;
    }
    else if (!ok && a)
        while (a->used > mark->used) a->seen[a->log[--a->used]] = 0;
    return ok;
}
bool py_static_target(py_source *s, const py_expr *e, unsigned depth)
{
    struct py_static_attributes *a = s->static_attributes;
    if (!a || !e || (s->current_code < s->count && s->codes[s->current_code].class_body)) return true;
    if (depth >= STATIC_DEPTH || !charge(s)) return false;
    if (e->kind == PE_ATTR && e->a && e->a->kind == PE_NAME && e->a->text && !strcmp(e->a->text, "self"))
        return e->text && note(s, py_attribute_spelling(s, e->text));
    if (e->kind == PE_STAR || e->kind == PE_UNPACK) return py_static_target(s, e->a, depth + 1);
    if (e->kind == PE_TUPLE || e->kind == PE_LIST || e->kind == PE_CHAIN)
    {
        if (e->count > PY_MAX_OPS || (e->count && !e->items)) return false;
        for (size_t i = 0; i < e->count; i++)
            if (!py_static_target(s, e->items[i], depth + 1)) return false;
    }
    return true;
}
bool py_static_fallback(py_source *s, const char *name)
{
    return note(s, name);
}
