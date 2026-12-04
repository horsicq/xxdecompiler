/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_abi.h"
static bool full_integer_object(const xdc_type_graph *g, xdc_type_id id, unsigned depth)
{
    if (depth > 32) return false;
    const xdc_type_node *n = xdc_type_get(g, xdc_type_unalias(g, id));
    if (!n || !n->sized || !n->size || n->size > 8) return false;
    if (n->kind == XDC_TYPE_ENUM) return full_integer_object(g, n->element, depth + 1);
    if (n->kind == XDC_TYPE_INTEGER) return (n->size == 1 || n->size == 2 || n->size == 4 || n->size == 8) && n->value_bits == n->size * 8 && n->alignment == n->size;
    if (n->kind == XDC_TYPE_ARRAY) {
        const xdc_type_node *element = xdc_type_get(g, xdc_type_unalias(g, n->element));
        return n->count && element && element->size && n->size / element->size == n->count && n->size % element->size == 0 && n->alignment == element->alignment &&
               full_integer_object(g, n->element, depth + 1);
    }
    if (n->kind != XDC_TYPE_STRUCT || !n->field_count || n->record.pack) return false;
    uint64_t covered = 0;
    unsigned alignment = 1;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *field = n->fields + i;
        const xdc_type_node *child = xdc_type_get(g, xdc_type_unalias(g, field->type));
        if (!child || field->offset != covered || field->alignment != child->alignment || !child->alignment || field->offset % child->alignment ||
            child->size > n->size - covered || !full_integer_object(g, field->type, depth + 1))
            return false;
        covered += child->size;
        if (child->alignment > alignment) alignment = child->alignment;
    }
    return covered == n->size && n->alignment == alignment;
}
bool xdc_x64_sysv_integer8_result(const xdc_type_graph *g, xdc_type_id id)
{
    if (!g || !g->finalized || g->error || !g->target.little_endian || g->target.pointer_bytes != 8 || g->target.pointer_alignment != 8) return false;
    const xdc_type_node *n = xdc_type_get(g, xdc_type_unalias(g, id));
    return n && n->kind == XDC_TYPE_STRUCT && n->size == 8 && full_integer_object(g, id, 0);
}

/* The numeric ordering implements SysV's INTEGER-dominates-SSE merge only for
 * a single fully covered eightbyte. No MEMORY/SSEUP/X87/stack class is inferred. */
typedef enum argument_class {
    ARGUMENT_INVALID,
    ARGUMENT_SSE,
    ARGUMENT_INTEGER
} argument_class;
static argument_class full_argument_object(const xdc_type_graph *g, xdc_type_id id, unsigned depth)
{
    if (depth > 32) return ARGUMENT_INVALID;
    const xdc_type_node *n = xdc_type_get(g, xdc_type_unalias(g, id));
    if (!n || !n->sized || !n->size || n->size > 8) return ARGUMENT_INVALID;
    if (n->kind == XDC_TYPE_ENUM) return full_argument_object(g, n->element, depth + 1);
    if (n->kind == XDC_TYPE_INTEGER)
        return (n->size == 1 || n->size == 2 || n->size == 4 || n->size == 8) && n->value_bits == n->size * 8 && n->alignment == n->size ? ARGUMENT_INTEGER
                                                                                                                                         : ARGUMENT_INVALID;
    if (n->kind == XDC_TYPE_POINTER) return n->size == 8 && n->alignment == 8 ? ARGUMENT_INTEGER : ARGUMENT_INVALID;
    if (n->kind == XDC_TYPE_FLOAT)
        return n->alignment == n->size && ((n->float_format == XDC_FLOAT_BINARY32 && n->size == 4 && n->value_bits == 32) ||
                                           (n->float_format == XDC_FLOAT_BINARY64 && n->size == 8 && n->value_bits == 64))
                   ? ARGUMENT_SSE
                   : ARGUMENT_INVALID;
    if (n->kind == XDC_TYPE_ARRAY) {
        const xdc_type_node *element = xdc_type_get(g, xdc_type_unalias(g, n->element));
        if (!n->count || !element || !element->size || n->size / element->size != n->count || n->size % element->size || n->alignment != element->alignment)
            return ARGUMENT_INVALID;
        return full_argument_object(g, n->element, depth + 1);
    }
    if ((n->kind != XDC_TYPE_STRUCT && n->kind != XDC_TYPE_UNION) || !n->field_count || n->record.pack) return ARGUMENT_INVALID;
    uint64_t covered = 0;
    unsigned alignment = 1;
    argument_class result = ARGUMENT_SSE;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *field = n->fields + i;
        const xdc_type_node *child = xdc_type_get(g, xdc_type_unalias(g, field->type));
        bool is_union = n->kind == XDC_TYPE_UNION;
        if (!child || field->offset != (is_union ? 0 : covered) || !child->alignment || field->alignment != child->alignment || field->offset % child->alignment ||
            field->offset > n->size || child->size > n->size - field->offset)
            return ARGUMENT_INVALID;
        argument_class next = full_argument_object(g, field->type, depth + 1);
        if (next == ARGUMENT_INVALID) return ARGUMENT_INVALID;
        if (next > result) result = next;
        /* Union padding beyond a smaller member is NO_CLASS in the merge. */
        covered = is_union ? (child->size > covered ? child->size : covered) : covered + child->size;
        if (child->alignment > alignment) alignment = child->alignment;
    }
    return covered == n->size && n->alignment == alignment ? result : ARGUMENT_INVALID;
}
bool xdc_x64_sysv_integer8_parameter(const xdc_type_graph *g, xdc_type_id id)
{
    if (!g || !g->finalized || g->error || !g->target.little_endian || g->target.pointer_bytes != 8 || g->target.pointer_alignment != 8) return false;
    const xdc_type_node *n = xdc_type_get(g, xdc_type_unalias(g, id));
    return n && (n->kind == XDC_TYPE_STRUCT || n->kind == XDC_TYPE_UNION) && n->size == 8 && full_argument_object(g, id, 0) == ARGUMENT_INTEGER;
}

/* Microsoft x86-32: an 8-byte padding-free INTEGER record result in EDX:EAX. */
bool xdc_x86_msvc_integer8_result(const xdc_type_graph *g, xdc_type_id id)
{
    if (!g || !g->finalized || g->error || !g->target.little_endian || g->target.pointer_bytes != 4) return false;
    const xdc_type_node *n = xdc_type_get(g, xdc_type_unalias(g, id));
    return n && n->kind == XDC_TYPE_STRUCT && n->size == 8 && full_integer_object(g, id, 0);
}
