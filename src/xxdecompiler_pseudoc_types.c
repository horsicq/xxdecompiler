/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_types.h"
#include <stdlib.h>
#include <string.h>

static bool type_error(xdc_type_graph *g, const char *message)
{
    if (g && !g->error) g->error = message;
    return false;
}
static xdc_type_id type_none(xdc_type_graph *g, const char *message)
{
    type_error(g, message);
    return XDC_TYPE_NONE;
}
static bool power_two(unsigned n)
{
    return n && !(n & (n - 1));
}
static bool valid_alignment(const xdc_type_graph *g, unsigned n)
{
    return power_two(n) && n <= g->target.max_alignment;
}
static bool type_mutable(xdc_type_graph *g)
{
    return g && !g->error && (!g->finalized || type_error(g, "type graph is finalized"));
}
static bool valid_name(const char *name)
{
    if (!name) return true;
    size_t n = 0;
    while (n <= 256 && name[n]) n++;
    return n && n <= 256;
}
static char *copy_name(const char *name)
{
    if (!name) return NULL;
    size_t size = strlen(name) + 1;
    char *copy = (char *)malloc(size);
    if (copy) memcpy(copy, name, size);
    return copy;
}
static bool type_id_valid(const xdc_type_graph *g, xdc_type_id id)
{
    return id < g->count;
}
static bool member_room(xdc_type_graph *g, size_t count)
{
    if (count > g->member_limit - g->members) return type_error(g, "type graph member limit exceeded");
    return true;
}
const xdc_type_node *xdc_type_get(const xdc_type_graph *g, xdc_type_id id)
{
    return g && id < g->count ? g->nodes + id : NULL;
}
xdc_type_id xdc_type_find(const xdc_type_graph *g, const char *name)
{
    if (!g || !name) return XDC_TYPE_NONE;
    for (size_t i = 0; i < g->count; i++)
        if (g->nodes[i].name && !strcmp(g->nodes[i].name, name)) return (xdc_type_id)i;
    return XDC_TYPE_NONE;
}
xdc_type_id xdc_type_unalias(const xdc_type_graph *g, xdc_type_id id)
{
    if (!g) return XDC_TYPE_NONE;
    for (size_t seen = 0; seen < g->count; seen++) {
        if (id >= g->count) return XDC_TYPE_NONE;
        if (g->nodes[id].kind != XDC_TYPE_ALIAS) return id;
        id = g->nodes[id].element;
    }
    return XDC_TYPE_NONE;
}
static xdc_type_id type_add(xdc_type_graph *g, xdc_type_kind kind, const char *name)
{
    if (!type_mutable(g)) return XDC_TYPE_NONE;
    if (!valid_name(name)) return type_none(g, "invalid type identity");
    if (name && xdc_type_find(g, name) != XDC_TYPE_NONE) return type_none(g, "duplicate type identity");
    if (g->count >= g->type_limit || g->count >= UINT32_MAX) return type_none(g, "type graph node limit exceeded");
    char *owned = copy_name(name);
    if (name && !owned) return type_none(g, "type graph allocation failed");
    if (g->count == g->capacity) {
        size_t capacity = g->capacity ? g->capacity * 2 : 16;
        if (capacity > g->type_limit) capacity = g->type_limit;
        if (capacity < g->count + 1 || capacity > SIZE_MAX / sizeof(*g->nodes)) {
            free(owned);
            return type_none(g, "type graph allocation overflow");
        }
        xdc_type_node *nodes = (xdc_type_node *)realloc(g->nodes, capacity * sizeof(*nodes));
        if (!nodes) {
            free(owned);
            return type_none(g, "type graph allocation failed");
        }
        g->nodes = nodes;
        g->capacity = capacity;
    }
    xdc_type_id id = (xdc_type_id)g->count++;
    xdc_type_node *n = g->nodes + id;
    memset(n, 0, sizeof(*n));
    n->kind = kind;
    n->name = owned;
    n->element = XDC_TYPE_NONE;
    return id;
}
bool xdc_type_graph_init(xdc_type_graph *g, xdc_type_target target, size_t types, size_t members)
{
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    g->target = target;
    g->type_limit = types ? types : 4096;
    g->member_limit = members ? members : 65536;
    if (!target.pointer_bytes || target.pointer_bytes > 8 || !power_two(target.max_alignment) || !valid_alignment(g, target.pointer_alignment) ||
        target.pointer_bytes % target.pointer_alignment || target.max_object_size < target.pointer_bytes || g->type_limit > UINT32_MAX ||
        g->type_limit > SIZE_MAX / sizeof(xdc_type_node))
        return type_error(g, "invalid target type layout contract");
    return true;
}
static void free_fields(xdc_type_field *fields, size_t count)
{
    if (fields)
        for (size_t i = 0; i < count; i++) free((void *)fields[i].name);
    free(fields);
}
static void free_enumerators(xdc_type_enumerator *items, size_t count)
{
    if (items)
        for (size_t i = 0; i < count; i++) free((void *)items[i].name);
    free(items);
}
void xdc_type_graph_free(xdc_type_graph *g)
{
    if (!g) return;
    for (size_t i = 0; i < g->count; i++) {
        xdc_type_node *n = g->nodes + i;
        free(n->name);
        free_fields(n->fields, n->field_count);
        free_enumerators(n->enumerators, n->enumerator_count);
        free(n->parameters);
    }
    free(g->nodes);
    memset(g, 0, sizeof(*g));
}
xdc_type_id xdc_type_void(xdc_type_graph *g, const char *name)
{
    xdc_type_id id = type_add(g, XDC_TYPE_VOID, name);
    if (id != XDC_TYPE_NONE) g->nodes[id].defined = true;
    return id;
}
static unsigned float_bits(xdc_float_format format)
{
    switch (format) {
        case XDC_FLOAT_BINARY16: return 16;
        case XDC_FLOAT_BINARY32: return 32;
        case XDC_FLOAT_BINARY64: return 64;
        case XDC_FLOAT_X87_80: return 80;
        case XDC_FLOAT_BINARY128: return 128;
        default: return 0;
    }
}
xdc_type_id xdc_type_scalar(xdc_type_graph *g, xdc_type_kind kind, const char *name, unsigned bits, bool sign, uint64_t bytes, unsigned alignment,
                            xdc_float_format format)
{
    if (!type_mutable(g)) return XDC_TYPE_NONE;
    if (!bytes || bytes > g->target.max_object_size || !valid_alignment(g, alignment) || bytes % alignment || !bits || (uint64_t)(bits / 8 + (bits % 8 != 0)) > bytes)
        return type_none(g, "invalid scalar storage layout");
    if (kind == XDC_TYPE_INTEGER) {
        if (bits > 64 || format != XDC_FLOAT_NONE) return type_none(g, "invalid integer type");
    } else if (kind == XDC_TYPE_BOOL) {
        if (bits != 1 || sign || format != XDC_FLOAT_NONE) return type_none(g, "invalid boolean type");
    } else if (kind == XDC_TYPE_FLOAT) {
        if (sign || bits != float_bits(format)) return type_none(g, "invalid floating point format");
    } else return type_none(g, "invalid scalar kind");
    xdc_type_id id = type_add(g, kind, name);
    if (id == XDC_TYPE_NONE) return id;
    xdc_type_node *n = g->nodes + id;
    n->value_bits = bits;
    n->is_signed = sign;
    n->float_format = format;
    n->size = bytes;
    n->alignment = alignment;
    n->defined = n->sized = true;
    return id;
}
static xdc_type_id type_edge(xdc_type_graph *g, xdc_type_kind kind, const char *name, xdc_type_id element)
{
    if (!type_mutable(g)) return XDC_TYPE_NONE;
    if (!type_id_valid(g, element)) return type_none(g, "invalid referenced type");
    xdc_type_id id = type_add(g, kind, name);
    if (id != XDC_TYPE_NONE) {
        g->nodes[id].element = element;
        g->nodes[id].defined = true;
    }
    return id;
}
xdc_type_id xdc_type_pointer(xdc_type_graph *g, const char *name, xdc_type_id pointee)
{
    xdc_type_id id = type_edge(g, XDC_TYPE_POINTER, name, pointee);
    if (id != XDC_TYPE_NONE) {
        xdc_type_node *n = g->nodes + id;
        n->size = g->target.pointer_bytes;
        n->alignment = g->target.pointer_alignment;
        n->value_bits = g->target.pointer_bytes * 8;
        n->sized = true;
    }
    return id;
}
xdc_type_id xdc_type_relative_pointer(xdc_type_graph *g, const char *name, xdc_type_id parent, uint64_t offset)
{
    if (!name || !*name) return type_none(g, "a relative pointer requires a name");
    xdc_type_id id = xdc_type_pointer(g, name, parent);
    if (id != XDC_TYPE_NONE) {
        g->nodes[id].relative = true;
        g->nodes[id].relative_offset = offset;
    }
    return id;
}
xdc_type_id xdc_type_array(xdc_type_graph *g, const char *name, xdc_type_id element, uint64_t count)
{
    if (!count) return type_none(g, "zero-length and flexible arrays require an explicit extension");
    xdc_type_id id = type_edge(g, XDC_TYPE_ARRAY, name, element);
    if (id != XDC_TYPE_NONE) g->nodes[id].count = count;
    return id;
}
xdc_type_id xdc_type_alias(xdc_type_graph *g, const char *name, xdc_type_id element)
{
    return type_edge(g, XDC_TYPE_ALIAS, name, element);
}
xdc_type_id xdc_type_declare_record(xdc_type_graph *g, xdc_type_kind kind, const char *name)
{
    if (kind != XDC_TYPE_STRUCT && kind != XDC_TYPE_UNION) return type_none(g, "invalid record kind");
    return type_add(g, kind, name);
}
bool xdc_type_define_record(xdc_type_graph *g, xdc_type_id id, const xdc_type_field *fields, size_t count, xdc_type_record_layout layout)
{
    if (!type_mutable(g)) return false;
    if (!type_id_valid(g, id) || (g->nodes[id].kind != XDC_TYPE_STRUCT && g->nodes[id].kind != XDC_TYPE_UNION) || g->nodes[id].defined)
        return type_error(g, "record is invalid or already defined");
    if (!count || !fields || count > SIZE_MAX / sizeof(*fields) || (layout.pack && !valid_alignment(g, layout.pack)) ||
        (layout.alignment && !valid_alignment(g, layout.alignment)) || layout.size > g->target.max_object_size)
        return type_error(g, "invalid record layout contract");
    if (!member_room(g, count)) return false;
    for (size_t i = 0; i < count; i++) {
        const xdc_type_field *f = fields + i;
        if (!type_id_valid(g, f->type) || !valid_name(f->name) || (f->alignment && !valid_alignment(g, f->alignment))) return type_error(g, "invalid record field");
        xdc_type_id underlying = xdc_type_unalias(g, f->type);
        if (!f->name && (underlying == XDC_TYPE_NONE || (g->nodes[underlying].kind != XDC_TYPE_STRUCT && g->nodes[underlying].kind != XDC_TYPE_UNION)))
            return type_error(g, "only record fields can be anonymous");
        if (f->bit_width && (!f->name || f->offset != XDC_TYPE_OFFSET_AUTO || f->bit_width > 64))
            return type_error(g, "bitfields require a name, AUTO offset and at most 64 bits");
        for (size_t j = 0; j < i; j++)
            if (f->name && fields[j].name && !strcmp(f->name, fields[j].name)) return type_error(g, "duplicate record field identity");
    }
    xdc_type_field *copy = (xdc_type_field *)calloc(count, sizeof(*copy));
    if (!copy) return type_error(g, "type graph allocation failed");
    for (size_t i = 0; i < count; i++) {
        copy[i] = fields[i];
        copy[i].name = copy_name(fields[i].name);
        if (fields[i].name && !copy[i].name) {
            free_fields(copy, count);
            return type_error(g, "type graph allocation failed");
        }
    }
    xdc_type_node *n = g->nodes + id;
    n->fields = copy;
    n->field_count = count;
    n->record = layout;
    n->defined = true;
    g->members += count;
    return true;
}
xdc_type_id xdc_type_enum(xdc_type_graph *g, const char *name, xdc_type_id underlying, const xdc_type_enumerator *items, size_t count)
{
    if (!type_mutable(g)) return XDC_TYPE_NONE;
    xdc_type_id base = xdc_type_unalias(g, underlying);
    if (base == XDC_TYPE_NONE || g->nodes[base].kind != XDC_TYPE_INTEGER || !count || !items || count > SIZE_MAX / sizeof(*items))
        return type_none(g, "invalid enum underlying type or values");
    if (!member_room(g, count)) return XDC_TYPE_NONE;
    unsigned bits = g->nodes[base].value_bits;
    uint64_t mask = bits == 64 ? UINT64_MAX : (UINT64_C(1) << bits) - 1;
    for (size_t i = 0; i < count; i++) {
        if (!items[i].name || !valid_name(items[i].name) || (items[i].value & ~mask)) return type_none(g, "invalid enum value representation");
        for (size_t j = 0; j < i; j++)
            if (!strcmp(items[i].name, items[j].name)) return type_none(g, "duplicate enum value identity");
    }
    xdc_type_enumerator *copy = (xdc_type_enumerator *)calloc(count, sizeof(*copy));
    if (!copy) return type_none(g, "type graph allocation failed");
    for (size_t i = 0; i < count; i++) {
        copy[i].name = copy_name(items[i].name);
        copy[i].value = items[i].value;
        if (!copy[i].name) {
            free_enumerators(copy, count);
            return type_none(g, "type graph allocation failed");
        }
    }
    xdc_type_id id = type_edge(g, XDC_TYPE_ENUM, name, underlying);
    if (id == XDC_TYPE_NONE) {
        free_enumerators(copy, count);
        return id;
    }
    g->nodes[id].enumerators = copy;
    g->nodes[id].enumerator_count = count;
    g->members += count;
    return id;
}
xdc_type_id xdc_type_function(xdc_type_graph *g, const char *name, xdc_type_id result, const xdc_type_id *parameters, size_t count, bool variadic)
{
    if (!type_mutable(g)) return XDC_TYPE_NONE;
    if (!type_id_valid(g, result) || (count && !parameters) || count > SIZE_MAX / sizeof(*parameters)) return type_none(g, "invalid function signature");
    if (!member_room(g, count)) return XDC_TYPE_NONE;
    for (size_t i = 0; i < count; i++)
        if (!type_id_valid(g, parameters[i])) return type_none(g, "invalid function parameter type");
    xdc_type_id *copy = count ? (xdc_type_id *)malloc(count * sizeof(*copy)) : NULL;
    if (count && !copy) return type_none(g, "type graph allocation failed");
    if (count) memcpy(copy, parameters, count * sizeof(*copy));
    xdc_type_id id = type_edge(g, XDC_TYPE_FUNCTION, name, result);
    if (id == XDC_TYPE_NONE) {
        free(copy);
        return id;
    }
    xdc_type_node *n = g->nodes + id;
    n->parameters = copy;
    n->parameter_count = count;
    n->variadic = variadic;
    g->members += count;
    return id;
}
static bool layout_add(xdc_type_graph *g, uint64_t a, uint64_t b, uint64_t *out)
{
    if (a > g->target.max_object_size || b > g->target.max_object_size - a) return type_error(g, "target object size overflow");
    *out = a + b;
    return true;
}
static bool layout_align(xdc_type_graph *g, uint64_t value, unsigned alignment, uint64_t *out)
{
    uint64_t padding = (0 - value) & (alignment - 1);
    return layout_add(g, value, padding, out);
}
static bool layout_type(xdc_type_graph *g, xdc_type_id id, size_t *remaining, unsigned depth)
{
    if (!*remaining) return type_error(g, "type layout work limit exceeded");
    (*remaining)--;
    if (depth >= 256) return type_error(g, "type layout recursion limit exceeded");
    xdc_type_node *n = g->nodes + id;
    if (n->layout_state == 2) return true;
    if (n->layout_state == 1) return type_error(g, "invalid direct-size type cycle");
    n->layout_state = 1;
    if (!n->defined) {
        n->sized = false;
        n->layout_state = 2;
        return true;
    }
    if (n->kind == XDC_TYPE_ARRAY || n->kind == XDC_TYPE_ALIAS || n->kind == XDC_TYPE_ENUM) {
        if (!layout_type(g, n->element, remaining, depth + 1)) return false;
        const xdc_type_node *element = g->nodes + n->element;
        if (n->kind == XDC_TYPE_ARRAY) {
            if (!element->sized) return type_error(g, "array element has no complete object size");
            if (n->count > g->target.max_object_size / element->size) return type_error(g, "target array size overflow");
            n->size = element->size * n->count;
            n->alignment = element->alignment;
            n->sized = true;
        } else {
            n->size = element->size;
            n->alignment = element->alignment;
            n->sized = element->sized;
            n->value_bits = element->value_bits;
            n->is_signed = element->is_signed;
            n->float_format = element->float_format;
        }
    } else if (n->kind == XDC_TYPE_STRUCT || n->kind == XDC_TYPE_UNION) {
        uint64_t extent = 0, bits = 0;
        unsigned aggregate_alignment = 1;
        for (size_t i = 0; i < n->field_count; i++) {
            if (!*remaining) return type_error(g, "type layout work limit exceeded");
            (*remaining)--;
            xdc_type_field *field = n->fields + i;
            if (!layout_type(g, field->type, remaining, depth + 1)) return false;
            const xdc_type_node *member = g->nodes + field->type;
            if (!member->sized) return type_error(g, "record field has no complete object size");
            if (field->bit_width) {
                /* SysV/GCC: place at the bit cursor unless the field would
                 * straddle an aligned unit of its declared type. */
                xdc_type_id base = xdc_type_unalias(g, field->type);
                const xdc_type_node *scalar = g->nodes + base;
                if (scalar->kind == XDC_TYPE_ENUM) scalar = g->nodes + xdc_type_unalias(g, scalar->element);
                if ((scalar->kind != XDC_TYPE_INTEGER && scalar->kind != XDC_TYPE_BOOL) || field->bit_width > member->size * 8 ||
                    (scalar->kind == XDC_TYPE_BOOL && field->bit_width > 1) || member->size > 8)
                    return type_error(g, "invalid bitfield width or type");
                uint64_t unit = member->size * 8, at = n->kind == XDC_TYPE_UNION ? 0 : bits;
                if (at % unit + field->bit_width > unit) at = (at / unit + 1) * unit;
                field->offset = (at / unit) * member->size;
                field->bit_offset = (unsigned)(at % unit);
                field->alignment = member->alignment;
                if (member->alignment > aggregate_alignment) aggregate_alignment = member->alignment;
                uint64_t end_bits = at + field->bit_width;
                if (n->kind == XDC_TYPE_UNION) {
                    if ((end_bits + 7) / 8 > extent) extent = (end_bits + 7) / 8;
                } else {
                    bits = end_bits;
                    if ((bits + 7) / 8 > extent) extent = (bits + 7) / 8;
                }
                continue;
            }
            if (n->kind == XDC_TYPE_STRUCT && bits > extent * 8) extent = (bits + 7) / 8;
            unsigned alignment = member->alignment;
            if (n->record.pack && alignment > n->record.pack) alignment = n->record.pack;
            if (field->alignment > alignment) alignment = field->alignment;
            if (alignment > aggregate_alignment) aggregate_alignment = alignment;
            uint64_t at = field->offset, end;
            if (n->kind == XDC_TYPE_UNION) {
                if (at != XDC_TYPE_OFFSET_AUTO && at != 0) return type_error(g, "union fields must have offset zero");
                at = 0;
            } else if (at == XDC_TYPE_OFFSET_AUTO) {
                if (!layout_align(g, extent, alignment, &at)) return false;
            } else if (at < extent || (at & (alignment - 1))) return type_error(g, "invalid or overlapping explicit field offset");
            if (!layout_add(g, at, member->size, &end)) return false;
            if (end > extent) extent = end;
            field->offset = at;
            field->alignment = alignment;
            field->bit_offset = 0;
            if (n->kind == XDC_TYPE_STRUCT) bits = extent * 8;
        }
        if (n->record.alignment > aggregate_alignment) aggregate_alignment = n->record.alignment;
        if (!layout_align(g, extent, aggregate_alignment, &extent)) return false;
        if (n->record.size) {
            if (n->record.size < extent || (n->record.size & (aggregate_alignment - 1))) return type_error(g, "invalid explicit record tail size");
            extent = n->record.size;
        }
        n->size = extent;
        n->alignment = aggregate_alignment;
        n->sized = true;
    } else if (n->kind == XDC_TYPE_FUNCTION) {
        xdc_type_id result = xdc_type_unalias(g, n->element);
        if (result == XDC_TYPE_NONE || g->nodes[result].kind == XDC_TYPE_ARRAY || g->nodes[result].kind == XDC_TYPE_FUNCTION)
            return type_error(g, "invalid function result type");
        for (size_t i = 0; i < n->parameter_count; i++) {
            if (!*remaining) return type_error(g, "type layout work limit exceeded");
            (*remaining)--;
            xdc_type_id p = xdc_type_unalias(g, n->parameters[i]);
            if (p == XDC_TYPE_NONE || g->nodes[p].kind == XDC_TYPE_VOID || g->nodes[p].kind == XDC_TYPE_ARRAY || g->nodes[p].kind == XDC_TYPE_FUNCTION)
                return type_error(g, "function parameters require explicit object or adjusted pointer types");
        }
    }
    n->layout_state = 2;
    return true;
}
bool xdc_type_finalize(xdc_type_graph *g, size_t limit)
{
    if (!g || g->error) return false;
    if (g->finalized) return true;
    if (!limit) {
        if (g->count > (SIZE_MAX - 64) / 4 || g->members > (SIZE_MAX - 64 - g->count * 4) / 2) return type_error(g, "type layout work bound overflow");
        limit = g->count * 4 + g->members * 2 + 64;
    }
    for (size_t i = 0; i < g->count; i++)
        if (!layout_type(g, (xdc_type_id)i, &limit, 0)) {
            /* An error leaves identity/definitions inspectable, but no derived
             * object layout may be mistaken for a successful finalized graph. */
            for (size_t j = 0; j < g->count; j++)
                if (g->nodes[j].kind == XDC_TYPE_STRUCT || g->nodes[j].kind == XDC_TYPE_UNION || g->nodes[j].kind == XDC_TYPE_ARRAY ||
                    g->nodes[j].kind == XDC_TYPE_ALIAS || g->nodes[j].kind == XDC_TYPE_ENUM) {
                    g->nodes[j].sized = false;
                    g->nodes[j].size = 0;
                    g->nodes[j].alignment = 0;
                }
            return false;
        }
    for (size_t i = 0; i < g->count; i++)
        if (g->nodes[i].kind == XDC_TYPE_POINTER && g->nodes[i].relative) {
            xdc_type_id parent = g->nodes[i].element;
            for (unsigned steps = 0; steps < 64 && parent < g->count && g->nodes[parent].kind == XDC_TYPE_ALIAS; steps++) parent = g->nodes[parent].element;
            const xdc_type_node *p = parent < g->count ? g->nodes + parent : NULL;
            if (!p || (p->kind != XDC_TYPE_STRUCT && p->kind != XDC_TYPE_UNION) || !p->sized || g->nodes[i].relative_offset >= p->size)
                return type_error(g, "relative pointer offset lies outside its parent record");
        }
    g->finalized = true;
    return true;
}
