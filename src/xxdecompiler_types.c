/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_types_internal.h"
#include <stdlib.h>
#include <string.h>

struct xxdecompiler_type_graph {
    xdc_type_graph graph;
};
/* The wrapper shares the private kind/format values; it performs no layout. */
typedef char same_kind_values[(int)XDC_TYPE_ALIAS == (int)XXDECOMPILER_TYPE_NODE_ALIAS && (int)XDC_TYPE_FUNCTION == (int)XXDECOMPILER_TYPE_NODE_FUNCTION &&
                                      (int)XDC_TYPE_POINTER == (int)XXDECOMPILER_TYPE_NODE_POINTER
                                  ? 1
                                  : -1];
typedef char same_float_values[(int)XDC_FLOAT_BINARY128 == (int)XXDECOMPILER_FLOAT_BINARY128 && (int)XDC_FLOAT_X87_80 == (int)XXDECOMPILER_FLOAT_X87_80 ? 1 : -1];
static xxdecompiler_type_ref public_ref(xdc_type_id id)
{
    return id == XDC_TYPE_NONE ? 0 : id + 1;
}
static xdc_type_id private_ref(const xxdecompiler_type_graph *g, xxdecompiler_type_ref ref)
{
    return g && ref && (uint64_t)ref <= g->graph.count ? ref - 1 : XDC_TYPE_NONE;
}
static bool wrapper_error(xxdecompiler_type_graph *g, const char *text)
{
    if (g && !g->graph.error) g->graph.error = text;
    return false;
}
static bool editable(xxdecompiler_type_graph *g)
{
    return g && !g->graph.error && (!g->graph.finalized || wrapper_error(g, "type graph is finalized"));
}
static bool room(xxdecompiler_type_graph *g, size_t count, size_t size)
{
    if (!editable(g)) return false;
    return (count <= g->graph.member_limit - g->graph.members && count <= SIZE_MAX / size) || wrapper_error(g, "type graph member limit exceeded");
}
xxdecompiler_type_graph *xxdecompiler_types_create(const xxdecompiler_type_target *target, size_t types, size_t members)
{
    xxdecompiler_type_graph *g = (xxdecompiler_type_graph *)calloc(1, sizeof(*g));
    if (!g) return NULL;
    xdc_type_target t = {0};
    if (target) t = (xdc_type_target){target->pointer_bytes, target->pointer_alignment, target->little_endian, target->max_object_size, target->max_alignment};
    xdc_type_graph_init(&g->graph, t, types, members);
    return g;
}
void xxdecompiler_types_free(xxdecompiler_type_graph *g)
{
    if (g) {
        xdc_type_graph_free(&g->graph);
        free(g);
    }
}
const char *xxdecompiler_types_error(const xxdecompiler_type_graph *g)
{
    return g ? g->graph.error : "missing type graph";
}
bool xxdecompiler_types_is_finalized(const xxdecompiler_type_graph *g)
{
    return g && g->graph.finalized && !g->graph.error;
}
size_t xxdecompiler_types_count(const xxdecompiler_type_graph *g)
{
    return g ? g->graph.count : 0;
}
bool xxdecompiler_types_get_target(const xxdecompiler_type_graph *g, xxdecompiler_type_target *out)
{
    if (out) memset(out, 0, sizeof(*out));
    if (!g || !out || g->graph.error) return false;
    const xdc_type_target *t = &g->graph.target;
    *out = (xxdecompiler_type_target){t->pointer_bytes, t->pointer_alignment, t->little_endian, t->max_object_size, t->max_alignment};
    return true;
}
xxdecompiler_type_ref xxdecompiler_types_find(const xxdecompiler_type_graph *g, const char *name)
{
    return g ? public_ref(xdc_type_find(&g->graph, name)) : 0;
}
xxdecompiler_type_ref xxdecompiler_types_add_void(xxdecompiler_type_graph *g, const char *name)
{
    return editable(g) ? public_ref(xdc_type_void(&g->graph, name)) : 0;
}
xxdecompiler_type_ref xxdecompiler_types_add_scalar(xxdecompiler_type_graph *g, const char *name, xxdecompiler_type_scalar s)
{
    return editable(g)
               ? public_ref(xdc_type_scalar(&g->graph, (xdc_type_kind)s.kind, name, s.value_bits, s.is_signed, s.bytes, s.alignment, (xdc_float_format)s.float_format))
               : 0;
}
xxdecompiler_type_ref xxdecompiler_types_add_pointer(xxdecompiler_type_graph *g, const char *name, xxdecompiler_type_ref element)
{
    return editable(g) ? public_ref(xdc_type_pointer(&g->graph, name, private_ref(g, element))) : 0;
}
xxdecompiler_type_ref xxdecompiler_types_add_relative_pointer(xxdecompiler_type_graph *g, const char *name, xxdecompiler_type_ref parent, uint64_t offset)
{
    return editable(g) ? public_ref(xdc_type_relative_pointer(&g->graph, name, private_ref(g, parent), offset)) : 0;
}
xxdecompiler_type_ref xxdecompiler_types_add_array(xxdecompiler_type_graph *g, const char *name, xxdecompiler_type_ref element, uint64_t count)
{
    return editable(g) ? public_ref(xdc_type_array(&g->graph, name, private_ref(g, element), count)) : 0;
}
xxdecompiler_type_ref xxdecompiler_types_add_alias(xxdecompiler_type_graph *g, const char *name, xxdecompiler_type_ref element)
{
    return editable(g) ? public_ref(xdc_type_alias(&g->graph, name, private_ref(g, element))) : 0;
}
xxdecompiler_type_ref xxdecompiler_types_declare_record(xxdecompiler_type_graph *g, xxdecompiler_type_node_kind kind, const char *name)
{
    return editable(g) ? public_ref(xdc_type_declare_record(&g->graph, (xdc_type_kind)kind, name)) : 0;
}
bool xxdecompiler_types_define_record(xxdecompiler_type_graph *g, xxdecompiler_type_ref ref, const xxdecompiler_type_field *fields, size_t count,
                                      xxdecompiler_type_record_layout layout)
{
    if (!room(g, count, sizeof(xdc_type_field))) return false;
    if (!count || !fields) return wrapper_error(g, "missing record fields");
    xdc_type_field *copy = (xdc_type_field *)calloc(count, sizeof(*copy));
    if (!copy) return wrapper_error(g, "type wrapper allocation failed");
    for (size_t i = 0; i < count; i++)
        copy[i] = (xdc_type_field){fields[i].name, private_ref(g, fields[i].type), fields[i].offset, fields[i].alignment, fields[i].bit_width, 0};
    bool ok = xdc_type_define_record(&g->graph, private_ref(g, ref), copy, count, (xdc_type_record_layout){layout.pack, layout.alignment, layout.size});
    free(copy);
    return ok;
}
xxdecompiler_type_ref xxdecompiler_types_add_enum(xxdecompiler_type_graph *g, const char *name, xxdecompiler_type_ref underlying,
                                                  const xxdecompiler_type_enumerator *items, size_t count)
{
    if (!room(g, count, sizeof(xdc_type_enumerator))) return 0;
    if (!count || !items) {
        wrapper_error(g, "missing enum values");
        return 0;
    }
    xdc_type_enumerator *copy = (xdc_type_enumerator *)calloc(count, sizeof(*copy));
    if (!copy) {
        wrapper_error(g, "type wrapper allocation failed");
        return 0;
    }
    for (size_t i = 0; i < count; i++) copy[i] = (xdc_type_enumerator){items[i].name, items[i].value};
    xdc_type_id id = xdc_type_enum(&g->graph, name, private_ref(g, underlying), copy, count);
    free(copy);
    return public_ref(id);
}
xxdecompiler_type_ref xxdecompiler_types_add_function(xxdecompiler_type_graph *g, const char *name, xxdecompiler_type_ref result, const xxdecompiler_type_ref *parameters,
                                                      size_t count, bool variadic)
{
    if (!room(g, count, sizeof(xdc_type_id))) return 0;
    if (count && !parameters) {
        wrapper_error(g, "missing function parameters");
        return 0;
    }
    xdc_type_id *copy = count ? (xdc_type_id *)malloc(count * sizeof(*copy)) : NULL;
    if (count && !copy) {
        wrapper_error(g, "type wrapper allocation failed");
        return 0;
    }
    for (size_t i = 0; i < count; i++) copy[i] = private_ref(g, parameters[i]);
    xdc_type_id id = xdc_type_function(&g->graph, name, private_ref(g, result), copy, count, variadic);
    free(copy);
    return public_ref(id);
}
bool xxdecompiler_types_finalize(xxdecompiler_type_graph *g, size_t limit)
{
    return g && xdc_type_finalize(&g->graph, limit);
}
const xdc_type_graph *xdc_type_graph_from_public(const xxdecompiler_type_graph *g)
{
    return xxdecompiler_types_is_finalized(g) ? &g->graph : NULL;
}
xdc_type_id xdc_type_id_from_public(const xxdecompiler_type_graph *g, xxdecompiler_type_ref ref)
{
    return xxdecompiler_types_is_finalized(g) ? private_ref(g, ref) : XDC_TYPE_NONE;
}
static const xdc_type_node *query_node(const xxdecompiler_type_graph *g, xxdecompiler_type_ref ref)
{
    return xxdecompiler_types_is_finalized(g) ? xdc_type_get(&g->graph, private_ref(g, ref)) : NULL;
}
bool xxdecompiler_types_get_info(const xxdecompiler_type_graph *g, xxdecompiler_type_ref ref, xxdecompiler_type_info *out)
{
    if (out) memset(out, 0, sizeof(*out));
    if (!out) return false;
    const xdc_type_node *n = query_node(g, ref);
    if (!n) return false;
    out->kind = (xxdecompiler_type_node_kind)n->kind;
    out->name = n->name;
    out->defined = n->defined;
    out->sized = n->sized;
    out->is_signed = n->is_signed;
    out->value_bits = n->value_bits;
    out->float_format = (xxdecompiler_float_format)n->float_format;
    out->bytes = n->size;
    out->alignment = n->alignment;
    out->element = public_ref(n->element);
    out->count = n->count;
    out->field_count = n->field_count;
    out->enumerator_count = n->enumerator_count;
    out->parameter_count = n->parameter_count;
    out->variadic = n->variadic;
    out->record_layout = (xxdecompiler_type_record_layout){n->record.pack, n->record.alignment, n->record.size};
    return true;
}
bool xxdecompiler_types_get_field(const xxdecompiler_type_graph *g, xxdecompiler_type_ref ref, size_t index, xxdecompiler_type_field *out)
{
    if (out) memset(out, 0, sizeof(*out));
    if (!out) return false;
    const xdc_type_node *n = query_node(g, ref);
    if (!n || index >= n->field_count) return false;
    const xdc_type_field *f = n->fields + index;
    *out = (xxdecompiler_type_field){f->name, public_ref(f->type), f->offset, f->alignment, f->bit_width, f->bit_offset};
    return true;
}
bool xxdecompiler_types_get_enumerator(const xxdecompiler_type_graph *g, xxdecompiler_type_ref ref, size_t index, xxdecompiler_type_enumerator *out)
{
    if (out) memset(out, 0, sizeof(*out));
    if (!out) return false;
    const xdc_type_node *n = query_node(g, ref);
    if (!n || index >= n->enumerator_count) return false;
    const xdc_type_enumerator *item = n->enumerators + index;
    *out = (xxdecompiler_type_enumerator){item->name, item->value};
    return true;
}
bool xxdecompiler_types_get_parameter(const xxdecompiler_type_graph *g, xxdecompiler_type_ref ref, size_t index, xxdecompiler_type_ref *out)
{
    if (out) *out = 0;
    if (!out) return false;
    const xdc_type_node *n = query_node(g, ref);
    if (!n || index >= n->parameter_count) return false;
    *out = public_ref(n->parameters[index]);
    return true;
}
