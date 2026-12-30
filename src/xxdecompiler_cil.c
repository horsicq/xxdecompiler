/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <xxbyte/xxbyte_dotnet.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* CIL evaluation types differ from storage types. Values are materialized
 * exactly once, and each edge copies them into typed block-entry slots. This
 * avoids moving calls, field accesses, checked arithmetic, or exceptions past
 * another instruction when reconstructing source expressions. */
typedef enum cil_kind {
    CIL_NONE,
    CIL_I4,
    CIL_I8,
    CIL_F4,
    CIL_F,
    CIL_O,
    CIL_ADDRESS
} cil_kind;
typedef struct cil_element {
    xxdecompiler_type type;
    const char *canonical;
    uint8_t load, store;
} cil_element;
typedef struct cil_value {
    cil_kind kind;
    char name[64];
    const cil_element *element;
    xxdecompiler_type addressed;
    bool is_type_handle;
    bool is_null, is_nonnull, is_boolean, is_this, is_vector, is_reference_vector, is_exception;
} cil_value;
typedef struct cil_cached_symbol {
    xxdecompiler_symbol value;
    xxdecompiler_symbol_kind kind;
} cil_cached_symbol;
typedef struct cil_ins {
    xxbyte_instruction decoded;
    size_t block;
    bool leader;
    size_t source_start, source_end, expression_start, expression_end, stack_before;
    cil_kind expression_kind;
    cil_cached_symbol *symbol;
} cil_ins;
typedef struct cil_cfg_edge {
    size_t target, copies_start, copies_end;
    bool leave;
} cil_cfg_edge;
typedef struct cil_block {
    size_t first, end, depth;
    cil_kind *entry;
    bool reached;
    xdc_buffer body;
    size_t source_start, source_end, condition_start, condition_end, edge_count;
    bool condition_effects;
    cil_cfg_edge edges[2];
} cil_block;
typedef struct cil_eh_group {
    uint32_t start, end, span_end;
    size_t *clauses, count;
} cil_eh_group;
typedef struct cil_context {
    const xxdecompiler_method *method;
    const xxdecompiler_options *options;
    xxdecompiler_result *result;
    cil_ins *instructions;
    size_t instruction_count, block_count, state_cells, body_bytes;
    uint32_t *offset_map;
    cil_block *blocks;
    cil_value *stack;
    size_t depth;
    size_t *queue, queued;
    xdc_buffer declarations;
    xdc_buffer *body;
    size_t current;
    uint32_t pc;
    xxdecompiler_status status;
    cil_eh_group *eh_groups;
    size_t eh_group_count;
    bool compact;
    bool compact_cache_failed;
    bool address_operands;
    size_t symbol_bytes;
} cil_context;

static bool cil_error(cil_context *c, xxdecompiler_status status, const char *message)
{
    if (!c->status) {
        c->status = status;
        const xxbyte_instruction *ins = c->instructions && c->current < c->instruction_count ? &c->instructions[c->current].decoded : NULL;
        if (status == XXDECOMPILER_UNSUPPORTED && ins && ins->address == c->pc) {
            const char *mnemonic = xxbyte_dotnet_mnemonic(ins->id);
            xdc_fail(c->result, status, c->pc, "CIL %s (0x%02" PRIx32 ") - %s", mnemonic ? mnemonic : "instruction", ins->opcode, message);
        } else xdc_fail(c->result, status, c->pc, "%s", message);
    }
    return false;
}
static bool cil_buffers(cil_context *c)
{
    if (c->declarations.status) return cil_error(c, c->declarations.status, "CIL source declaration limit exceeded");
    if (c->body && c->body->status) return cil_error(c, c->body->status, "CIL source output limit exceeded");
    if (c->body_bytes > c->options->max_output_bytes || c->declarations.size > c->options->max_output_bytes - c->body_bytes ||
        (c->body && c->body->size > c->options->max_output_bytes - c->body_bytes - c->declarations.size))
        return cil_error(c, XXDECOMPILER_LIMIT_REACHED, "CIL source output limit exceeded");
    return true;
}
static cil_kind cil_type_kind(xxdecompiler_type type)
{
    switch (type.kind) {
        case XXDECOMPILER_TYPE_ENUM_I4:
        case XXDECOMPILER_TYPE_BOOL:
        case XXDECOMPILER_TYPE_I1:
        case XXDECOMPILER_TYPE_U1:
        case XXDECOMPILER_TYPE_I2:
        case XXDECOMPILER_TYPE_U2:
        case XXDECOMPILER_TYPE_I4:
        case XXDECOMPILER_TYPE_U4: return CIL_I4;
        case XXDECOMPILER_TYPE_ENUM_I8:
        case XXDECOMPILER_TYPE_I8:
        case XXDECOMPILER_TYPE_U8: return CIL_I8;
        case XXDECOMPILER_TYPE_F4: return CIL_F4;
        case XXDECOMPILER_TYPE_F8: return CIL_F;
        case XXDECOMPILER_TYPE_STRING:
        case XXDECOMPILER_TYPE_OBJECT:
        case XXDECOMPILER_TYPE_ARRAY: return CIL_O;
        default: return CIL_NONE;
    }
}
static const char *cil_kind_name(cil_kind kind)
{
    switch (kind) {
        case CIL_I4: return "int";
        case CIL_I8: return "long";
        case CIL_F4: return "float";
        case CIL_F: return "double";
        case CIL_O: return "object";
        default: return "void";
    }
}
static bool cil_integer(cil_kind kind)
{
    return kind == CIL_I4 || kind == CIL_I8;
}
static bool cil_floating(cil_kind kind)
{
    return kind == CIL_F4 || kind == CIL_F;
}
static bool cil_compatible(cil_kind a, cil_kind b)
{
    /* CLI uses one evaluation category F, but C# operations must retain
       single precision when both inputs are Single. */
    return a == b || (cil_floating(a) && cil_floating(b));
}
static bool cil_numeric(cil_kind kind)
{
    return cil_integer(kind) || cil_floating(kind);
}
/* Keep storage width and signedness even though all narrow loads are I4.
 * Only pointers into this table may survive a metadata resolver callback. */
static const cil_element cil_elements[] = {
    {{XXDECOMPILER_TYPE_BOOL, "bool"}, "System.Boolean", 0x91, 0x9c},
    {{XXDECOMPILER_TYPE_I1, "sbyte"}, "System.SByte", 0x90, 0x9c},
    {{XXDECOMPILER_TYPE_U1, "byte"}, "System.Byte", 0x91, 0x9c},
    {{XXDECOMPILER_TYPE_I2, "short"}, "System.Int16", 0x92, 0x9d},
    {{XXDECOMPILER_TYPE_U2, "ushort"}, "System.UInt16", 0x93, 0x9d},
    {{XXDECOMPILER_TYPE_U2, "char"}, "System.Char", 0x93, 0x9d},
    {{XXDECOMPILER_TYPE_I4, "int"}, "System.Int32", 0x94, 0x9e},
    {{XXDECOMPILER_TYPE_U4, "uint"}, "System.UInt32", 0x95, 0x9e},
    {{XXDECOMPILER_TYPE_I8, "long"}, "System.Int64", 0x96, 0x9f},
    {{XXDECOMPILER_TYPE_U8, "ulong"}, "System.UInt64", 0x96, 0x9f},
    {{XXDECOMPILER_TYPE_F4, "float"}, "System.Single", 0x98, 0xa0},
    {{XXDECOMPILER_TYPE_F8, "double"}, "System.Double", 0x99, 0xa1},
};
static const cil_element *cil_element_type(const char *name, size_t length)
{
    size_t i;
    for (i = 0; i < sizeof(cil_elements) / sizeof(*cil_elements); ++i) {
        const cil_element *e = &cil_elements[i];
        if ((strlen(e->type.name) == length && !memcmp(name, e->type.name, length)) ||
            (strlen(e->canonical) == length && !memcmp(name, e->canonical, length))) return e;
    }
    return NULL;
}
static void cil_reference_shape(cil_value *value, xxdecompiler_type type)
{
    size_t length;
    if (type.kind == XXDECOMPILER_TYPE_OBJECT && type.name && !strcmp(type.name, "System.Exception")) value->is_exception = true;
    if (type.kind != XXDECOMPILER_TYPE_ARRAY || !type.name) return;
    length = strlen(type.name);
    if (length < 3 || strcmp(type.name + length - 2, "[]")) return;
    value->element = cil_element_type(type.name, length - 2);
    value->is_vector = true;
    value->is_reference_vector = !value->element;
}
static bool cil_pop(cil_context *c, cil_value *value)
{
    if (!c->depth) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL evaluation stack underflow");
    *value = c->stack[--c->depth];
    return true;
}
static bool cil_push(cil_context *c, cil_value value)
{
    if (c->depth >= c->method->max_stack) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL evaluation stack exceeds max_stack");
    c->stack[c->depth++] = value;
    return true;
}
static bool cil_expect(cil_context *c, cil_value value, cil_kind kind)
{
    if (kind == CIL_NONE) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL storage type");
    if (!cil_compatible(value.kind, kind)) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL evaluation type mismatch");
    return true;
}
static bool cil_begin_value(cil_context *c, cil_kind kind, cil_value *value)
{
    memset(value, 0, sizeof(*value));
    value->kind = kind;
    (void)snprintf(value->name, sizeof(value->name), "__xdc_t%zu", c->current);
    xdc_printf(&c->declarations, "    %s %s = %s;\n", cil_kind_name(kind), value->name, kind == CIL_O ? "null" : "0");
    xdc_printf(c->body, "    %s = ", value->name);
    c->instructions[c->current].expression_start = c->body->size;
    c->instructions[c->current].expression_kind = kind;
    return cil_buffers(c);
}
static bool cil_end_value(cil_context *c, cil_value value)
{
    c->instructions[c->current].expression_end = c->body->size;
    xdc_append(c->body, ";\n");
    return cil_buffers(c) && cil_push(c, value);
}
/* Convert evaluation representation to the exact declared storage type. */
static bool cil_storage(cil_context *c, xxdecompiler_type type, const char *value)
{
    char *name;
    if (!cil_type_kind(type)) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL storage type");
    if (type.kind == XXDECOMPILER_TYPE_BOOL) xdc_printf(c->body, "(%s != 0)", value);
    else {
        name = xdc_type_name(type, XXDECOMPILER_CSHARP);
        if (!name) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate C# type name");
        xdc_printf(c->body, "unchecked((%s)%s)", name, value);
        free(name);
    }
    return cil_buffers(c);
}
static bool cil_store_value(cil_context *c, xxdecompiler_type type, cil_value value)
{
    if (type.kind == XXDECOMPILER_TYPE_BOOL && !value.is_boolean)
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL boolean boundary requires a value proven to be zero or one");
    return cil_storage(c, type, value.name);
}
/* CLI bool locals occupy an unsigned byte. Retaining their byte value is
 * necessary: stloc(bool,258); ldloc; ret(int) returns 2, not 1. */
static xxdecompiler_type cil_local_type(xxdecompiler_type type)
{
    if (type.kind == XXDECOMPILER_TYPE_BOOL) {
        type.kind = XXDECOMPILER_TYPE_U1;
        type.name = NULL;
    }
    return type;
}
/* Convert a typed storage expression to its CIL evaluation representation. */
static bool cil_load_expression(cil_context *c, xxdecompiler_type type, const char *expression)
{
    cil_value value;
    cil_kind kind = cil_type_kind(type);
    if (!kind) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL load type");
    if (!cil_begin_value(c, kind, &value)) return false;
    value.is_boolean = type.kind == XXDECOMPILER_TYPE_BOOL;
    cil_reference_shape(&value, type);
    if (type.kind == XXDECOMPILER_TYPE_BOOL) xdc_printf(c->body, "(%s ? 1 : 0)", expression);
    else xdc_printf(c->body, "unchecked((%s)(%s))", cil_kind_name(kind), expression);
    return cil_end_value(c, value);
}
static bool cil_argument(cil_context *c, size_t slot, xxdecompiler_type *type, char *name, size_t size)
{
    if (!(c->method->flags & XXDECOMPILER_METHOD_STATIC)) {
        if (!slot) {
            type->kind = XXDECOMPILER_TYPE_OBJECT;
            type->name = c->method->owner;
            (void)snprintf(name, size, "this");
            return true;
        }
        --slot;
    }
    if (slot >= c->method->parameter_count) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL argument index out of range");
    *type = c->method->parameters[slot].type;
    {
        char *identifier = xdc_parameter_name(c->method, slot);
        if (!identifier) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate C# parameter name");
        if (strlen(identifier) >= size) {
            free(identifier);
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "C# parameter name exceeds the expression limit");
        }
        memcpy(name, identifier, strlen(identifier) + 1);
        free(identifier);
    }
    return true;
}
static bool cil_branch(uint32_t opcode)
{
    return opcode >= 0x2b && opcode <= 0x44;
}
static unsigned cil_branch_kind(uint32_t opcode)
{
    return opcode <= 0x37 ? opcode - 0x2b : opcode - 0x38;
}
static bool cil_terminal(uint32_t opcode)
{
    return opcode == 0x2a || opcode == 0x7a || opcode == 0x27 || opcode == 0xdc || opcode == 0xdd || opcode == 0xde || opcode == 0xfe11 || opcode == 0xfe1a;
}
static bool cil_target(cil_context *c, int64_t offset, size_t *instruction)
{
    if (offset < 0 || (uint64_t)offset >= c->method->code_size || c->offset_map[(size_t)offset] == UINT32_MAX)
        return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL branch target is not an instruction boundary");
    *instruction = c->offset_map[(size_t)offset];
    return true;
}
static bool cil_merge(cil_context *c, size_t destination)
{
    cil_block *block = &c->blocks[destination];
    size_t i;
    for (i = 0; i < c->depth; ++i)
        if (c->stack[i].kind == CIL_ADDRESS)
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Managed address crosses a CIL block boundary");
    if (block->reached) {
        if (block->depth != c->depth) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL stack heights differ at control-flow merge");
        for (i = 0; i < c->depth; ++i) {
            if (!cil_compatible(block->entry[i], c->stack[i].kind))
                return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL stack types differ at control-flow merge");
            if (block->entry[i] == CIL_F4 && c->stack[i].kind == CIL_F) {
                if (block->body.size) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL stack precision changes after block emission");
                block->entry[i] = CIL_F;
            }
        }
        return true;
    }
    if (c->depth > 1048576u - c->state_cells) return cil_error(c, XXDECOMPILER_LIMIT_REACHED, "CIL control-flow stack state limit exceeded");
    block->entry = (cil_kind *)malloc((c->depth ? c->depth : 1) * sizeof(*block->entry));
    if (!block->entry) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate CIL block stack");
    block->depth = c->depth;
    block->reached = true;
    c->state_cells += c->depth;
    for (i = 0; i < c->depth; ++i) block->entry[i] = c->stack[i].kind;
    c->queue[c->queued++] = destination;
    return true;
}
static bool cil_in_range(uint32_t pc, uint32_t start, uint32_t length)
{
    return pc >= start && pc - start < length;
}
/* Ordinary branches cannot cross a protected boundary. Fallthrough may enter
 * the first instruction of a try; leave may exit try/catch scopes and clears
 * the CLI stack. C# itself then performs the required finally unwind. */
static bool cil_protected_edge(cil_context *c, uint32_t target, bool leave, bool fallthrough, bool *enters_try)
{
    size_t i;
    *enters_try = false;
    for (i = 0; i < c->method->exception_handler_count; ++i) {
        const xxdecompiler_exception_handler *h = c->method->exception_handlers + i;
        unsigned region;
        for (region = 0; region < (h->flags == 1 ? 3u : 2u); ++region) {
            uint32_t start = region == 0 ? h->try_offset : region == 1 ? h->handler_offset : h->class_token_or_filter_offset;
            uint32_t length = region == 0 ? h->try_length : region == 1 ? h->handler_length : h->handler_offset - start;
            bool from = cil_in_range(c->pc, start, length), to = cil_in_range(target, start, length);
            if (leave && from && ((region == 1 && (h->flags == 2 || h->flags == 4)) || region == 2))
                return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL leave is invalid inside a finally, fault or filter");
            if (from == to) continue;
            if (leave && from && !to) continue;
            if (!leave && fallthrough && !from && to && !region && target == start) {
                *enters_try = true;
                continue;
            }
            return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL control flow crosses an exception-region boundary");
        }
    }
    return true;
}
static bool cil_control_edge(cil_context *c, size_t instruction, const char *indent, bool leave, bool fallthrough)
{
    size_t destination = c->instructions[instruction].block, i;
    size_t copies_start = c->body->size;
    bool enters_try;
    if (!cil_protected_edge(c, (uint32_t)c->instructions[instruction].decoded.address, leave, fallthrough, &enters_try)) return false;
    if (enters_try && c->depth) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL try entry requires an empty evaluation stack");
    if (!cil_merge(c, destination)) return false;
    for (i = 0; i < c->depth; ++i) xdc_printf(c->body, "%s__xdc_b%zu_s%zu = %s;\n", indent, destination, i, c->stack[i].name);
    if (c->options->syntax == XXDECOMPILER_SYNTAX_ILSPY) {
        cil_block *from = c->blocks + c->instructions[c->current].block;
        if (from->edge_count < 2) {
            cil_cfg_edge *edge = from->edges + from->edge_count;
            edge->target = destination;
            edge->copies_start = copies_start;
            edge->copies_end = c->body->size;
            edge->leave = leave;
        }
        ++from->edge_count;
    }
    /* The lexical try must be entered by fallthrough, since C# forbids a goto
     * into a protected scope. Physical IL order is retained when rendering. */
    if (!enters_try) xdc_printf(c->body, "%sgoto __xdc_IL_%04x;\n", indent, (unsigned)c->instructions[c->blocks[destination].first].decoded.address);
    return cil_buffers(c);
}
static bool cil_edge(cil_context *c, size_t instruction, const char *indent)
{
    return cil_control_edge(c, instruction, indent, false, false);
}
static bool cil_fallthrough(cil_context *c, size_t next, const char *indent)
{
    if (next >= c->instruction_count) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL execution falls past method body");
    return cil_control_edge(c, next, indent, false, true);
}
static void cil_cached_symbol_free(cil_cached_symbol *cache)
{
    size_t i;
    if (!cache) return;
    free((char *)cache->value.owner);
    free((char *)cache->value.name);
    free((char *)cache->value.type.name);
    free((char *)cache->value.property_name);
    free((char *)cache->value.text);
    if (cache->value.parameters) {
        for (i = 0; i < cache->value.parameter_count; ++i) free((char *)cache->value.parameters[i].name);
        free((xxdecompiler_type *)cache->value.parameters);
    }
    free(cache);
}
static char *cil_cached_bytes(cil_context *c, const char *source, size_t size)
{
    char *copy;
    if (!source) return NULL;
    if (size >= c->options->max_output_bytes || c->symbol_bytes > c->options->max_output_bytes - size - 1) {
        c->compact_cache_failed = true;
        return NULL;
    }
    copy = (char *)malloc(size + 1);
    if (!copy) {
        c->compact_cache_failed = true;
        return NULL;
    }
    memcpy(copy, source, size);
    copy[size] = 0;
    c->symbol_bytes += size + 1;
    return copy;
}
static char *cil_cached_string(cil_context *c, const char *source)
{
    size_t length = 0;
    if (!source) return NULL;
    while (length < c->options->max_output_bytes && source[length]) ++length;
    return cil_cached_bytes(c, source, length);
}
/* Resolver results are borrowed only for the callback's immediate use. Take
 * an owned snapshot during validation so an optional presentation pass never
 * invokes a stateful callback again or trusts a changed signature. Snapshot
 * allocation is bounded and optional: failure retains the original renderer. */
static void cil_cache_symbol(cil_context *c, xxdecompiler_symbol_kind kind, const xxdecompiler_symbol *symbol)
{
    cil_cached_symbol *cache;
    xxdecompiler_type *parameters = NULL;
    size_t i;
    if (c->compact_cache_failed) return;
    if ((kind == XXDECOMPILER_SYMBOL_METHOD &&
         (symbol->parameter_count > 65535 || symbol->parameter_count > c->depth || (symbol->parameter_count && !symbol->parameters))) ||
        (kind == XXDECOMPILER_SYMBOL_STRING && (symbol->text_size > c->options->max_output_bytes || (symbol->text_size && !symbol->text))) ||
        sizeof(*cache) > c->options->max_output_bytes || c->symbol_bytes > c->options->max_output_bytes - sizeof(*cache)) {
        c->compact_cache_failed = true;
        return;
    }
    cache = (cil_cached_symbol *)calloc(1, sizeof(*cache));
    if (!cache) {
        c->compact_cache_failed = true;
        return;
    }
    c->symbol_bytes += sizeof(*cache);
    cache->kind = kind;
    cache->value = *symbol;
    cache->value.owner = cache->value.name = cache->value.type.name = cache->value.property_name = cache->value.text = NULL;
    cache->value.parameters = NULL;
    cache->value.parameter_metadata = NULL;
    cache->value.parameter_count = 0;
    if (kind == XXDECOMPILER_SYMBOL_METHOD || kind == XXDECOMPILER_SYMBOL_FIELD) {
        cache->value.owner = cil_cached_string(c, symbol->owner);
        cache->value.name = cil_cached_string(c, symbol->name);
    }
    if (kind == XXDECOMPILER_SYMBOL_METHOD || kind == XXDECOMPILER_SYMBOL_FIELD || kind == XXDECOMPILER_SYMBOL_TYPE)
        cache->value.type.name = cil_cached_string(c, symbol->type.name);
    if (kind == XXDECOMPILER_SYMBOL_METHOD && (symbol->flags & (XXDECOMPILER_SYMBOL_PROPERTY_GET | XXDECOMPILER_SYMBOL_PROPERTY_SET)))
        cache->value.property_name = cil_cached_string(c, symbol->property_name);
    if (kind == XXDECOMPILER_SYMBOL_STRING) cache->value.text = cil_cached_bytes(c, symbol->text, symbol->text_size);
    if (kind == XXDECOMPILER_SYMBOL_METHOD && symbol->parameter_count) {
        size_t bytes = symbol->parameter_count * sizeof(*parameters);
        if (bytes > c->options->max_output_bytes || c->symbol_bytes > c->options->max_output_bytes - bytes) c->compact_cache_failed = true;
        else parameters = (xxdecompiler_type *)calloc(symbol->parameter_count, sizeof(*parameters));
        if (!parameters) c->compact_cache_failed = true;
        else {
            c->symbol_bytes += bytes;
            cache->value.parameters = parameters;
            cache->value.parameter_count = symbol->parameter_count;
            for (i = 0; i < symbol->parameter_count; ++i) {
                parameters[i].kind = symbol->parameters[i].kind;
                parameters[i].name = cil_cached_string(c, symbol->parameters[i].name);
            }
        }
    }
    if (c->compact_cache_failed) cil_cached_symbol_free(cache);
    else c->instructions[c->current].symbol = cache;
}
static bool cil_resolve(cil_context *c, xxdecompiler_symbol_kind kind, xxdecompiler_symbol *symbol)
{
    const cil_cached_symbol *cache = c->instructions[c->current].symbol;
    memset(symbol, 0, sizeof(*symbol));
    if (c->options->syntax == XXDECOMPILER_SYNTAX_ILSPY && cache && cache->kind == kind) {
        *symbol = cache->value;
        return true;
    }
    if (c->compact) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL compact rendering requires the validated symbol snapshot");
    if (!c->method->resolve || !c->method->resolve(c->method->resolve_context, kind, (uint32_t)c->instructions[c->current].decoded.operands[0].value, symbol))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL metadata token cannot be resolved");
    /* C# disallows explicit calls to the built-in string.Length getter.
     * Record the accessor before caching it for the compact renderer. */
    if (kind == XXDECOMPILER_SYMBOL_METHOD && !(symbol->flags & XXDECOMPILER_METHOD_STATIC) &&
        !symbol->parameter_count && symbol->type.kind == XXDECOMPILER_TYPE_I4 && symbol->owner && symbol->name &&
        !strcmp(symbol->owner, "string") && !strcmp(symbol->name, "get_Length")) {
        symbol->flags |= XXDECOMPILER_SYMBOL_PROPERTY_GET;
        symbol->property_name = "Length";
    }
    if (c->options->syntax == XXDECOMPILER_SYNTAX_ILSPY) cil_cache_symbol(c, kind, symbol);
    return true;
}
static char *cil_owner(cil_context *c, const char *owner)
{
    xxdecompiler_type type;
    char *result;
    if (!owner || !*owner) {
        cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL member has no declaring type");
        return NULL;
    }
    type.kind = XXDECOMPILER_TYPE_OBJECT;
    type.name = owner;
    result = xdc_type_name(type, XXDECOMPILER_CSHARP);
    if (!result) cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate C# declaring type");
    return result;
}
static bool cil_binary(cil_context *c, uint32_t op)
{
    cil_value a, b, value;
    const char *operator_text = NULL;
    bool is_unsigned = false, checked = false, shift = false;
    if (!cil_pop(c, &b) || !cil_pop(c, &a)) return false;
    switch (op) {
        case 0x58: operator_text = "+"; break;
        case 0x59: operator_text = "-"; break;
        case 0x5a: operator_text = "*"; break;
        case 0x5b: operator_text = "/"; break;
        case 0x5c:
            operator_text = "/";
            is_unsigned = true;
            break;
        case 0x5d: operator_text = "%"; break;
        case 0x5e:
            operator_text = "%";
            is_unsigned = true;
            break;
        case 0x5f: operator_text = "&"; break;
        case 0x60: operator_text = "|"; break;
        case 0x61: operator_text = "^"; break;
        case 0x62:
            operator_text = "<<";
            shift = true;
            break;
        case 0x63:
            operator_text = ">>";
            shift = true;
            break;
        case 0x64:
            operator_text = ">>";
            shift = true;
            is_unsigned = true;
            break;
        case 0xd6:
            operator_text = "+";
            checked = true;
            break;
        case 0xd7:
            operator_text = "+";
            checked = is_unsigned = true;
            break;
        case 0xd8:
            operator_text = "*";
            checked = true;
            break;
        case 0xd9:
            operator_text = "*";
            checked = is_unsigned = true;
            break;
        case 0xda:
            operator_text = "-";
            checked = true;
            break;
        case 0xdb:
            operator_text = "-";
            checked = is_unsigned = true;
            break;
        default: return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL arithmetic instruction");
    }
    if (shift) {
        if (!cil_integer(a.kind) || b.kind != CIL_I4) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL shift operands");
    } else if (!cil_compatible(a.kind, b.kind) || !cil_numeric(a.kind)) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL binary operands");
    if ((is_unsigned || checked || (op >= 0x5f && op <= 0x61)) && !cil_integer(a.kind))
        return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL integer arithmetic requires integer operands");
    if (!cil_begin_value(c, b.kind == CIL_F ? CIL_F : a.kind, &value)) return false;
    value.is_boolean = op >= 0x5f && op <= 0x61 && a.is_boolean && b.is_boolean;
    if (is_unsigned) {
        const char *utype = a.kind == CIL_I4 ? "uint" : "ulong";
        xdc_printf(c->body, "unchecked((%s)%s(((%s)%s) %s ", cil_kind_name(a.kind), checked ? "checked" : "unchecked", utype, a.name, operator_text);
        if (shift) xdc_printf(c->body, "%s", b.name);
        else xdc_printf(c->body, "((%s)%s)", utype, b.name);
        xdc_append(c->body, "))");
    } else if (value.kind == CIL_F4) xdc_printf(c->body, "(float)(%s %s %s)", a.name, operator_text, b.name);
    else xdc_printf(c->body, "%s(%s %s %s)", checked ? "checked" : "unchecked", a.name, operator_text, b.name);
    return cil_end_value(c, value);
}
static bool cil_compare_expression(cil_context *c, cil_value a, cil_value b, unsigned comparison)
{
    /* 0 equality; 1..4 >= > <= <; 5 !=; 6..9 unsigned/unordered >= > <= <. */
    static const char *const operators[] = {"==", ">=", ">", "<=", "<", "!=", ">=", ">", "<=", "<"};
    if (!cil_compatible(a.kind, b.kind) || comparison > 9) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL comparison operands");
    if (a.kind == CIL_O) {
        if (comparison == 0 || comparison == 5) {
            xdc_printf(c->body, "%sSystem.Object.ReferenceEquals(%s, %s)", comparison == 5 ? "!" : "", a.name, b.name);
        } else if (comparison == 7 && b.is_null) xdc_printf(c->body, "(%s != null)", a.name);
        else return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL object address ordering is unsupported");
    } else if (!cil_numeric(a.kind)) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL comparison type");
    else if (comparison >= 6 && cil_integer(a.kind)) {
        const char *utype = a.kind == CIL_I4 ? "uint" : "ulong";
        xdc_printf(c->body, "(unchecked((%s)%s) %s unchecked((%s)%s))", utype, a.name, operators[comparison], utype, b.name);
    } else if (comparison >= 6 && cil_floating(a.kind)) {
        static const char *const inverse[] = {"<", "<=", ">", ">="};
        xdc_printf(c->body, "!(%s %s %s)", a.name, inverse[comparison - 6], b.name);
    } else xdc_printf(c->body, "(%s %s %s)", a.name, operators[comparison], b.name);
    return cil_buffers(c);
}
static bool cil_conversion(cil_context *c, uint32_t op)
{
    const char *target = NULL;
    cil_kind kind = CIL_I4;
    bool checked = false, source_unsigned = false;
    cil_value input, output;
    switch (op) {
        case 0x67: target = "sbyte"; break;
        case 0x68: target = "short"; break;
        case 0x69: target = "int"; break;
        case 0x6a:
            target = "long";
            kind = CIL_I8;
            break;
        case 0x6b:
            target = "float";
            kind = CIL_F4;
            break;
        case 0x6c:
            target = "double";
            kind = CIL_F;
            break;
        case 0x6d: target = "uint"; break;
        case 0x6e:
            target = "ulong";
            kind = CIL_I8;
            break;
        case 0xd1: target = "ushort"; break;
        case 0xd2: target = "byte"; break;
        case 0x76:
            target = "double";
            kind = CIL_F;
            source_unsigned = true;
            break;
        case 0x82:
            target = "sbyte";
            checked = source_unsigned = true;
            break;
        case 0x83:
            target = "short";
            checked = source_unsigned = true;
            break;
        case 0x84:
            target = "int";
            checked = source_unsigned = true;
            break;
        case 0x85:
            target = "long";
            kind = CIL_I8;
            checked = source_unsigned = true;
            break;
        case 0x86:
            target = "byte";
            checked = source_unsigned = true;
            break;
        case 0x87:
            target = "ushort";
            checked = source_unsigned = true;
            break;
        case 0x88:
            target = "uint";
            checked = source_unsigned = true;
            break;
        case 0x89:
            target = "ulong";
            kind = CIL_I8;
            checked = source_unsigned = true;
            break;
        case 0xb3:
            target = "sbyte";
            checked = true;
            break;
        case 0xb4:
            target = "byte";
            checked = true;
            break;
        case 0xb5:
            target = "short";
            checked = true;
            break;
        case 0xb6:
            target = "ushort";
            checked = true;
            break;
        case 0xb7:
            target = "int";
            checked = true;
            break;
        case 0xb8:
            target = "uint";
            checked = true;
            break;
        case 0xb9:
            target = "long";
            kind = CIL_I8;
            checked = true;
            break;
        case 0xba:
            target = "ulong";
            kind = CIL_I8;
            checked = true;
            break;
        default: return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Native integer or unsupported CIL conversion");
    }
    if (!cil_pop(c, &input)) return false;
    if (!cil_numeric(input.kind) || (op == 0x76 && !cil_integer(input.kind))) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL conversion operand");
    if (!cil_begin_value(c, kind, &output)) return false;
    /* Outer normalization reinterprets unsigned results without overflow.
     * Inner checked casts implement only the CLI's requested range check. */
    xdc_printf(c->body, "unchecked((%s)%s((%s)", cil_kind_name(kind), checked ? "checked" : "unchecked", target);
    if ((source_unsigned && cil_integer(input.kind)) || (op == 0x6e && input.kind == CIL_I4))
        xdc_printf(c->body, "unchecked((%s)%s)", input.kind == CIL_I4 ? "uint" : "ulong", input.name);
    else xdc_printf(c->body, "%s", input.name);
    xdc_append(c->body, "))");
    return cil_end_value(c, output);
}
static bool cil_same_type(xxdecompiler_type a, xxdecompiler_type b);
static bool cil_call(cil_context *c, uint32_t op)
{
    xxdecompiler_symbol symbol;
    cil_value receiver = {0}, result = {0};
    size_t base, i;
    char *owner = NULL, *name = NULL;
    bool is_static, has_result, property_get, property_set, indexer, base_call = false;
    if (!cil_resolve(c, XXDECOMPILER_SYMBOL_METHOD, &symbol)) return false;
    if (!symbol.name || !strcmp(symbol.name, ".ctor") || !strcmp(symbol.name, ".cctor"))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL constructor calls are unsupported");
    if (symbol.parameter_count > 65535 || (symbol.parameter_count && !symbol.parameters))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Invalid or excessive CIL call signature");
    /* ldtoken and this exact static call form one typeof expression. Never
     * expose the temporary as a reference to any other consumer. */
    if (c->depth && c->stack[c->depth - 1].is_type_handle) {
        if (op != 0x28 || !(symbol.flags & XXDECOMPILER_METHOD_STATIC) || !symbol.owner || strcmp(symbol.owner, "System.Type") ||
            strcmp(symbol.name, "GetTypeFromHandle") || symbol.parameter_count != 1 || !symbol.parameters[0].name ||
            strcmp(symbol.parameters[0].name, "System.RuntimeTypeHandle") || symbol.type.kind != XXDECOMPILER_TYPE_OBJECT ||
            !symbol.type.name || strcmp(symbol.type.name, "System.Type"))
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Expected System.Type.GetTypeFromHandle after ldtoken");
        c->stack[c->depth - 1].is_type_handle = false;
        return true;
    }
    if (symbol.flags & XXDECOMPILER_METHOD_UNSUPPORTED) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL call signature");
    is_static = (symbol.flags & XXDECOMPILER_METHOD_STATIC) != 0;
    if (op == 0x6f && is_static) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "callvirt targets a static method");
    if (symbol.parameter_count + (is_static ? 0u : 1u) > c->depth) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL call evaluation stack underflow");
    base = c->depth - symbol.parameter_count;
    for (i = 0; i < symbol.parameter_count; ++i) {
        if (symbol.parameter_metadata && (symbol.parameter_metadata[i].attributes & XXDECOMPILER_PARAMETER_BYREF)) {
            const cil_value *value = &c->stack[base + i];
            if (value->kind != CIL_ADDRESS || !cil_same_type(value->addressed, symbol.parameters[i]))
                return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL ref/out operand does not match the parameter type");
            continue;
        }
        if (!cil_expect(c, c->stack[base + i], cil_type_kind(symbol.parameters[i]))) return false;
        if (symbol.parameters[i].kind == XXDECOMPILER_TYPE_BOOL && !c->stack[base + i].is_boolean)
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL boolean call argument is not proven to be zero or one");
    }
    if (!is_static) {
        receiver = c->stack[base - 1];
        if (receiver.kind == CIL_ADDRESS && op == 0x28 && receiver.addressed.name && symbol.owner &&
            !strcmp(receiver.addressed.name, symbol.owner)) receiver.is_nonnull = true;
        else if (!cil_expect(c, receiver, CIL_O)) return false;
        base_call = op == 0x28 && receiver.is_this && (symbol.flags & XXDECOMPILER_SYMBOL_BASE_MEMBER);
        if (op == 0x28 && !base_call &&
            (!(symbol.flags & XXDECOMPILER_SYMBOL_DISPATCH_KNOWN) || ((symbol.flags & XXDECOMPILER_SYMBOL_VIRTUAL) && !(symbol.flags & XXDECOMPILER_SYMBOL_FINAL))))
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Nonvirtual CIL call cannot be expressed safely for this target");
        if (op == 0x28 && !receiver.is_nonnull)
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL instance call with a potentially null receiver has no equivalent C# invocation");
    }
    has_result = symbol.type.kind != XXDECOMPILER_TYPE_VOID;
    property_get = (symbol.flags & XXDECOMPILER_SYMBOL_PROPERTY_GET) &&
                   (base_call || c->options->syntax == XXDECOMPILER_SYNTAX_ILSPY || (symbol.flags & XXDECOMPILER_SYMBOL_FRAMEWORK_PROPERTY) ||
                    (symbol.owner && !strcmp(symbol.owner, "string")));
    property_set = (base_call || c->options->syntax == XXDECOMPILER_SYNTAX_ILSPY) && (symbol.flags & XXDECOMPILER_SYMBOL_PROPERTY_SET) != 0;
    indexer = (base_call || c->options->syntax == XXDECOMPILER_SYNTAX_ILSPY) && (symbol.flags & XXDECOMPILER_SYMBOL_INDEXER) != 0;
    if ((property_get && property_set) ||
        ((property_get || property_set) &&
         (!symbol.property_name || !*symbol.property_name || (property_get && !has_result) || (property_set && (has_result || !symbol.parameter_count)))) ||
        (indexer && (is_static || !(property_get || property_set) || symbol.parameter_count <= (property_set ? 1u : 0u))))
        return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL property accessor symbol");
    if (has_result && !cil_type_kind(symbol.type)) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL call return type");
    owner = cil_owner(c, symbol.owner);
    if (!owner) return false;
    name = xdc_identifier(property_get || property_set ? symbol.property_name : symbol.name, XXDECOMPILER_CSHARP);
    if (!name) {
        free(owner);
        return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate C# method name");
    }
    if (has_result && !cil_begin_value(c, cil_type_kind(symbol.type), &result)) {
        free(owner);
        free(name);
        return false;
    }
    if (has_result) result.is_boolean = symbol.type.kind == XXDECOMPILER_TYPE_BOOL;
    if (has_result) cil_reference_shape(&result, symbol.type);
    if (!has_result) xdc_append(c->body, "    ");
    if (has_result) {
        if (symbol.type.kind == XXDECOMPILER_TYPE_BOOL) xdc_append(c->body, "(");
        else xdc_printf(c->body, "unchecked((%s)(", cil_kind_name(cil_type_kind(symbol.type)));
    }
    if (is_static) xdc_printf(c->body, "%s.%s", owner, name);
    else if (base_call) xdc_printf(c->body, "base%s%s", indexer ? "" : ".", indexer ? "" : name);
    else if (receiver.kind == CIL_ADDRESS) xdc_printf(c->body, "%s%s%s", receiver.name, indexer ? "" : ".", indexer ? "" : name);
    else if (indexer) xdc_printf(c->body, "((%s)%s)", owner, receiver.name);
    else xdc_printf(c->body, "((%s)%s).%s", owner, receiver.name, name);
    if (indexer) xdc_append(c->body, "[");
    else if (!(property_get || property_set)) xdc_append(c->body, "(");
    for (i = 0; i < symbol.parameter_count - (property_set ? 1u : 0u); ++i) {
        if (i) xdc_append(c->body, ", ");
        if (symbol.parameter_metadata && (symbol.parameter_metadata[i].attributes & XXDECOMPILER_PARAMETER_BYREF)) {
            const char *modifier = (symbol.parameter_metadata[i].attributes & 3u) == 2 ? "out" : "ref";
            xdc_printf(c->body, "%s %s", modifier, c->stack[base + i].name);
        } else if (!cil_store_value(c, symbol.parameters[i], c->stack[base + i])) {
            free(owner);
            free(name);
            return false;
        }
    }
    if (indexer) xdc_append(c->body, "]");
    else if (!(property_get || property_set)) xdc_append(c->body, ")");
    if (property_set) {
        xdc_append(c->body, " = ");
        if (!cil_store_value(c, symbol.parameters[i], c->stack[base + i])) {
            free(owner);
            free(name);
            return false;
        }
    }
    if (has_result) xdc_append(c->body, symbol.type.kind == XXDECOMPILER_TYPE_BOOL ? " ? 1 : 0)" : "))");
    free(owner);
    free(name);
    c->depth = base - (is_static ? 0u : 1u);
    if (has_result) return cil_end_value(c, result);
    xdc_append(c->body, ";\n");
    return cil_buffers(c);
}
static bool cil_new_object(cil_context *c)
{
    xxdecompiler_symbol symbol;
    cil_value value;
    size_t base, i;
    char *owner;
    if (!cil_resolve(c, XXDECOMPILER_SYMBOL_METHOD, &symbol)) return false;
    if (!symbol.name || strcmp(symbol.name, ".ctor") || (symbol.flags & (XXDECOMPILER_METHOD_STATIC | XXDECOMPILER_METHOD_UNSUPPORTED)) ||
        symbol.type.kind != XXDECOMPILER_TYPE_VOID || symbol.parameter_count > 65535 || (symbol.parameter_count && !symbol.parameters))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL object constructor signature");
    if (symbol.parameter_count > c->depth) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL newobj evaluation stack underflow");
    base = c->depth - symbol.parameter_count;
    for (i = 0; i < symbol.parameter_count; ++i)
        if (!cil_expect(c, c->stack[base + i], cil_type_kind(symbol.parameters[i]))) return false;
    owner = cil_owner(c, symbol.owner);
    if (!owner) return false;
    if (!cil_begin_value(c, CIL_O, &value)) {
        free(owner);
        return false;
    }
    value.is_nonnull = true;
    value.is_exception = symbol.owner && !strcmp(symbol.owner, "System.Exception");
    xdc_printf(c->body, "new %s(", owner);
    free(owner);
    for (i = 0; i < symbol.parameter_count; ++i) {
        if (i) xdc_append(c->body, ", ");
        if (!cil_store_value(c, symbol.parameters[i], c->stack[base + i])) return false;
    }
    xdc_append(c->body, ")");
    c->depth = base;
    return cil_end_value(c, value);
}
static bool cil_reference_type(cil_context *c, bool test)
{
    xxdecompiler_symbol symbol;
    cil_value input, output;
    char *name;
    if (!cil_resolve(c, XXDECOMPILER_SYMBOL_TYPE, &symbol) || !cil_pop(c, &input) || !cil_expect(c, input, CIL_O)) return false;
    if (cil_type_kind(symbol.type) != CIL_O) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL reference cast requires a reference type");
    name = xdc_type_name(symbol.type, XXDECOMPILER_CSHARP);
    if (!name) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate CIL cast type");
    if (!cil_begin_value(c, CIL_O, &output)) {
        free(name);
        return false;
    }
    cil_reference_shape(&output, symbol.type);
    if (test) xdc_printf(c->body, "(%s as %s)", input.name, name);
    else xdc_printf(c->body, "((%s)%s)", name, input.name);
    free(name);
    return cil_end_value(c, output);
}
static bool cil_typed_operation(cil_context *c, uint32_t op)
{
    xxdecompiler_symbol symbol;
    cil_value input, result;
    cil_kind kind;
    char *name;
    if (!cil_resolve(c, XXDECOMPILER_SYMBOL_TYPE, &symbol)) return false;
    kind = cil_type_kind(symbol.type);
    if (!kind && !(op == 0xd0 && symbol.type.kind == XXDECOMPILER_TYPE_VOID))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL type token");
    if (op == 0xd0) {
        if (c->current + 1 >= c->instruction_count || c->instructions[c->current + 1].leader || c->instructions[c->current + 1].decoded.opcode != 0x28)
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Only type handles immediately consumed by GetTypeFromHandle are supported");
    } else {
        if (!cil_pop(c, &input) || !cil_expect(c, input, op == 0x8d ? CIL_I4 : op == 0x8c ? kind : CIL_O)) return false;
        if (op == 0x8c && kind == CIL_O) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Boxing requires a known value type");
    }
    if (!cil_begin_value(c, op == 0xa5 ? kind : CIL_O, &result)) return false;
    if (op == 0x8c) {
        result.is_nonnull = true;
        xdc_append(c->body, "(object)");
        if (!cil_store_value(c, symbol.type, input)) return false;
        return cil_end_value(c, result);
    }
    name = xdc_type_name(symbol.type, XXDECOMPILER_CSHARP);
    if (!name) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate C# type name");
    if (op == 0x8d) {
        char *rank = strchr(name, '[');
        result.is_nonnull = result.is_vector = true;
        result.is_reference_vector = kind == CIL_O;
        if (!result.is_reference_vector) result.element = cil_element_type(name, strlen(name));
        if (rank) *rank = 0;
        xdc_printf(c->body, "new %s[%s]", name, input.name);
        if (rank) {
            *rank = '[';
            xdc_append(c->body, rank);
        }
    } else if (op == 0xd0) {
        result.is_nonnull = result.is_type_handle = true;
        xdc_printf(c->body, "typeof(%s)", name);
    } else {
        /* Cast from object to the exact boxed type before extending to
         * evaluation width. This retains invalid-cast and null exceptions. */
        cil_reference_shape(&result, symbol.type);
        result.is_boolean = symbol.type.kind == XXDECOMPILER_TYPE_BOOL;
        if (result.is_boolean) xdc_printf(c->body, "((bool)%s ? 1 : 0)", input.name);
        else xdc_printf(c->body, "unchecked((%s)(%s)%s)", cil_kind_name(kind), name, input.name);
    }
    free(name);
    return cil_end_value(c, result);
}
static bool cil_array(cil_context *c, uint32_t op)
{
    const bool store = (op >= 0x9b && op <= 0xa2) || op == 0xa4;
    cil_value array, index, input;
    xxdecompiler_type type = {XXDECOMPILER_TYPE_OBJECT, "object"};
    char access[160];
    if (store && !cil_pop(c, &input)) return false;
    if (op != 0x8e && (!cil_pop(c, &index) || !cil_expect(c, index, CIL_I4))) return false;
    if (!cil_pop(c, &array) || !cil_expect(c, array, CIL_O)) return false;
    if (!array.is_vector) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL array operation requires a proven compatible vector type");
    if (op == 0x8e) {
        type.kind = XXDECOMPILER_TYPE_I4;
        (void)snprintf(access, sizeof(access), "((System.Array)%s).Length", array.name);
        return cil_load_expression(c, type, access);
    }
    if (array.element) type = array.element->type;
    if (op == 0xa3 || op == 0xa4) {
        xxdecompiler_symbol symbol;
        if (!cil_resolve(c, XXDECOMPILER_SYMBOL_TYPE, &symbol)) return false;
        if (!array.element || symbol.type.kind != type.kind ||
            (type.kind == XXDECOMPILER_TYPE_U2 && symbol.type.name && cil_element_type(symbol.type.name, strlen(symbol.type.name)) != array.element))
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unproven CIL array element token");
    } else if (array.element ? op != (store ? array.element->store : array.element->load) : (!array.is_reference_vector || (op != 0x9a && op != 0xa2)))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL array opcode does not match the vector element type");
    /* Object[] indexing retains the CLR covariance check on stelem.ref. */
    (void)snprintf(access, sizeof(access), "((%s[])%s)[%s]", type.name, array.name, index.name);
    if (!store) return cil_load_expression(c, type, access);
    if (!cil_expect(c, input, cil_type_kind(type))) return false;
    xdc_printf(c->body, "    %s = ", access);
    if (!cil_store_value(c, type, input)) return false;
    xdc_append(c->body, ";\n");
    return cil_buffers(c);
}
static bool cil_field(cil_context *c, uint32_t op)
{
    xxdecompiler_symbol symbol;
    cil_value receiver = {0}, input = {0}, output = {0};
    bool store = op == 0x7d || op == 0x80;
    bool is_static = op == 0x7e || op == 0x80;
    char *owner, *name;
    if (!cil_resolve(c, XXDECOMPILER_SYMBOL_FIELD, &symbol)) return false;
    if (!symbol.name || !*symbol.name || (symbol.flags & XXDECOMPILER_METHOD_UNSUPPORTED))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL field metadata");
    if (!cil_type_kind(symbol.type)) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL field type");
    if (((symbol.flags & XXDECOMPILER_METHOD_STATIC) != 0) != is_static) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL field opcode and static metadata differ");
    if (store && (!cil_pop(c, &input) || !cil_expect(c, input, cil_type_kind(symbol.type)))) return false;
    if (!is_static) {
        if (!cil_pop(c, &receiver)) return false;
        if (receiver.kind == CIL_ADDRESS) {
            if (!receiver.addressed.name || !symbol.owner || strcmp(receiver.addressed.name, symbol.owner))
                return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL field address and owner differ");
        } else if (!cil_expect(c, receiver, CIL_O)) return false;
    }
    owner = cil_owner(c, symbol.owner);
    if (!owner) return false;
    name = xdc_identifier(symbol.name, XXDECOMPILER_CSHARP);
    if (!name) {
        free(owner);
        return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate C# field name");
    }
    if (store) xdc_append(c->body, "    ");
    else if (!cil_begin_value(c, cil_type_kind(symbol.type), &output)) {
        free(owner);
        free(name);
        return false;
    }
    if (!store) output.is_boolean = symbol.type.kind == XXDECOMPILER_TYPE_BOOL;
    if (!store) cil_reference_shape(&output, symbol.type);
    if (!store) {
        if (symbol.type.kind == XXDECOMPILER_TYPE_BOOL) xdc_append(c->body, "(");
        else xdc_printf(c->body, "unchecked((%s)(", cil_kind_name(cil_type_kind(symbol.type)));
    }
    if (is_static) xdc_printf(c->body, "%s.%s", owner, name);
    else if (receiver.kind == CIL_ADDRESS) xdc_printf(c->body, "%s.%s", receiver.name, name);
    else if ((store || c->options->syntax == XXDECOMPILER_SYNTAX_ILSPY) && receiver.is_this && symbol.owner && c->method->owner && !strcmp(symbol.owner, c->method->owner))
        xdc_printf(c->body, "this.%s", name);
    else xdc_printf(c->body, "((%s)%s).%s", owner, receiver.name, name);
    if (store) {
        xdc_append(c->body, " = ");
        if (!cil_store_value(c, symbol.type, input)) {
            free(owner);
            free(name);
            return false;
        }
    } else xdc_append(c->body, symbol.type.kind == XXDECOMPILER_TYPE_BOOL ? " ? 1 : 0)" : "))");
    free(owner);
    free(name);
    if (!store) return cil_end_value(c, output);
    xdc_append(c->body, ";\n");
    return cil_buffers(c);
}
static size_t cil_active_handler(const cil_context *c, unsigned kind)
{
    size_t i, found = SIZE_MAX;
    uint32_t length = UINT32_MAX;
    for (i = 0; i < c->method->exception_handler_count; ++i) {
        const xxdecompiler_exception_handler *h = c->method->exception_handlers + i;
        uint32_t start = kind == 3 ? h->class_token_or_filter_offset : h->handler_offset;
        uint32_t size = kind == 3 && h->flags == 1 ? h->handler_offset - start : h->handler_length;
        bool eligible = kind == 3 ? h->flags == 1 : kind == 2 ? h->flags == 2 : h->flags == 0 || h->flags == 1;
        if (eligible && size < length && cil_in_range(c->pc, start, size)) {
            found = i;
            length = size;
        }
    }
    return found;
}
static bool cil_handler_terminal(cil_context *c, size_t handler, bool filter)
{
    const xxdecompiler_exception_handler *active = c->method->exception_handlers + handler;
    uint32_t start = filter ? active->class_token_or_filter_offset : active->handler_offset;
    uint32_t end = filter ? active->handler_offset : active->handler_offset + active->handler_length;
    size_t i;
    for (i = 0; i < c->method->exception_handler_count; ++i) {
        const xxdecompiler_exception_handler *h = c->method->exception_handlers + i;
        unsigned region;
        for (region = 0; region < (h->flags == 1 ? 3u : 2u); ++region) {
            uint32_t nested_start = region == 0 ? h->try_offset : region == 1 ? h->handler_offset : h->class_token_or_filter_offset;
            uint32_t nested_end = region == 0 ? h->try_offset + h->try_length : region == 1 ? h->handler_offset + h->handler_length : h->handler_offset;
            if (nested_start >= start && nested_end <= end && (nested_start != start || nested_end != end) &&
                cil_in_range(c->pc, nested_start, nested_end - nested_start))
                return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL handler terminator crosses a nested protected boundary");
        }
    }
    return true;
}
static bool cil_byref_argument(const xxdecompiler_method *method, size_t index)
{
    size_t first = method->flags & XXDECOMPILER_METHOD_STATIC ? 0u : 1u;
    return index >= first && index - first < method->parameter_count && method->parameter_metadata &&
           (method->parameter_metadata[index - first].attributes & XXDECOMPILER_PARAMETER_BYREF);
}

/* Retain a managed address as its C# lvalue. Only a typed indirect
 * load/store or a matching ref/out call may consume it as an address. */
static bool cil_address(cil_context *c, xxdecompiler_type type, const char *name)
{
    cil_value value = {0};
    value.kind = CIL_ADDRESS;
    value.addressed = type;
    snprintf(value.name, sizeof(value.name), "%s", name);
    c->address_operands = true;
    return cil_push(c, value);
}

static bool cil_indirect(cil_context *c, uint32_t op)
{
    bool store = op >= 0x51;
    cil_value address = {0}, value = {0};
    if ((store && !cil_pop(c, &value)) || !cil_pop(c, &address)) return false;
    if (address.kind != CIL_ADDRESS) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Indirect CIL access requires a managed address");
    xxdecompiler_type type = address.addressed;
    const cil_element *element = NULL;
    for (size_t i = 0; i < sizeof(cil_elements) / sizeof(*cil_elements); ++i)
        if (cil_same_type(type, cil_elements[i].type)) { element = &cil_elements[i]; break; }
    /* Scalar ldind/stind and ldelem/stelem have parallel width rows. */
    if (element ? (store ? element->store : element->load) != op + 0x4a
                : cil_type_kind(type) != CIL_O || op != (store ? 0x51u : 0x50u))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL indirect access width does not match the address type");
    if (!store) return cil_load_expression(c, type, address.name);
    if (!cil_expect(c, value, cil_type_kind(type))) return false;
    xdc_printf(c->body, "    %s = ", address.name);
    if (!cil_store_value(c, type, value)) return false;
    xdc_append(c->body, ";\n");
    return cil_buffers(c);
}

static bool cil_instruction(cil_context *c, bool *terminated)
{
    const xxbyte_instruction *instruction = &c->instructions[c->current].decoded;
    uint32_t op = instruction->opcode;
    cil_value a = {0}, b = {0}, value = {0};
    size_t index, target;
    xxdecompiler_type type;
    char name[64];
    *terminated = false;
    if (op == 0x00) return true;
    if (op >= 0x46 && op <= 0x57) return cil_indirect(c, op);
    if (op == 0xfe15 || op == 0x71 || op == 0x81) { /* initobj, ldobj, stobj */
        xxdecompiler_symbol symbol;
        if (!cil_resolve(c, XXDECOMPILER_SYMBOL_TYPE, &symbol) || (op == 0x81 && !cil_pop(c, &b)) || !cil_pop(c, &a)) return false;
        if (a.kind != CIL_ADDRESS || !cil_same_type(a.addressed, symbol.type))
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL object address and type token differ");
        if (op == 0x71) return cil_load_expression(c, a.addressed, a.name);
        xdc_printf(c->body, "    %s = ", a.name);
        if (op == 0xfe15) {
            char *declared = xdc_type_name(a.addressed, XXDECOMPILER_CSHARP);
            if (!declared) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot render CIL default value");
            xdc_printf(c->body, "default(%s)", declared);
            free(declared);
        } else if (!cil_expect(c, b, cil_type_kind(a.addressed)) || !cil_store_value(c, a.addressed, b)) return false;
        xdc_append(c->body, ";\n");
        return cil_buffers(c);
    }
    if (op == 0x12 || op == 0xfe0d) {
        index = (size_t)instruction->operands[0].value;
        if (index >= c->method->local_count) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL local address out of range");
        snprintf(name, sizeof(name), "__xdc_l%zu", index);
        return cil_address(c, cil_local_type(c->method->locals[index]), name);
    }
    if ((op >= 0x02 && op <= 0x05) || op == 0x0e || op == 0xfe09 || op == 0x0f || op == 0xfe0a) {
        index = op <= 0x05 ? op - 0x02 : (size_t)instruction->operands[0].value;
        if (!cil_argument(c, index, &type, name, sizeof(name))) return false;
        bool byref = cil_byref_argument(c->method, index);
        if (op == 0x0f || op == 0xfe0a) {
            if (byref || (!index && !(c->method->flags & XXDECOMPILER_METHOD_STATIC)))
                return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL address of this or a managed address");
            return cil_address(c, type, name);
        }
        if (byref) return cil_address(c, type, name);
        if (!cil_load_expression(c, type, name)) return false;
        if (!index && !(c->method->flags & XXDECOMPILER_METHOD_STATIC)) {
            c->stack[c->depth - 1].is_nonnull = true;
            c->stack[c->depth - 1].is_this = true;
        }
        return true;
    }
    if ((op >= 0x06 && op <= 0x09) || op == 0x11 || op == 0xfe0c) {
        index = op <= 0x09 ? op - 0x06 : (size_t)instruction->operands[0].value;
        if (index >= c->method->local_count) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL local index out of range");
        (void)snprintf(name, sizeof(name), "__xdc_l%zu", index);
        return cil_load_expression(c, cil_local_type(c->method->locals[index]), name);
    }
    if ((op >= 0x0a && op <= 0x0d) || op == 0x13 || op == 0xfe0e || op == 0x10 || op == 0xfe0b) {
        if (!cil_pop(c, &a)) return false;
        if (op == 0x10 || op == 0xfe0b) {
            index = (size_t)instruction->operands[0].value;
            if (!(c->method->flags & XXDECOMPILER_METHOD_STATIC) && !index)
                return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Reassignment of the CIL this argument is unsupported");
            if (cil_byref_argument(c->method, index))
                return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Reassignment of a CIL managed address is unsupported");
            if (!cil_argument(c, index, &type, name, sizeof(name))) return false;
        } else {
            index = op <= 0x0d ? op - 0x0a : (size_t)instruction->operands[0].value;
            if (index >= c->method->local_count) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL local index out of range");
            type = cil_local_type(c->method->locals[index]);
            (void)snprintf(name, sizeof(name), "__xdc_l%zu", index);
        }
        if (!cil_expect(c, a, cil_type_kind(type))) return false;
        xdc_printf(c->body, "    %s = ", name);
        if (!cil_store_value(c, type, a)) return false;
        xdc_append(c->body, ";\n");
        return cil_buffers(c);
    }
    if (op == 0x14) {
        if (!cil_begin_value(c, CIL_O, &value)) return false;
        value.is_null = true;
        xdc_append(c->body, "null");
        return cil_end_value(c, value);
    }
    if (op >= 0x15 && op <= 0x20) {
        int64_t immediate = op <= 0x1e ? (int64_t)op - 0x16 : instruction->operands[0].value;
        if (!cil_begin_value(c, CIL_I4, &value)) return false;
        value.is_boolean = immediate == 0 || immediate == 1;
        xdc_printf(c->body, "unchecked((int)0x%08" PRIx32 "u)", (uint32_t)immediate);
        return cil_end_value(c, value);
    }
    if (op == 0x21) {
        if (!cil_begin_value(c, CIL_I8, &value)) return false;
        xdc_printf(c->body, "unchecked((long)0x%016" PRIx64 "UL)", (uint64_t)instruction->operands[0].value);
        return cil_end_value(c, value);
    }
    if (op == 0x22 || op == 0x23) {
        if (!cil_begin_value(c, op == 0x22 ? CIL_F4 : CIL_F, &value)) return false;
        if (op == 0x22)
            xdc_printf(c->body, "System.BitConverter.ToSingle(System.BitConverter.GetBytes(unchecked((int)0x%08" PRIx32 "u)), 0)",
                       (uint32_t)instruction->operands[0].value);
        else xdc_printf(c->body, "System.BitConverter.Int64BitsToDouble(unchecked((long)0x%016" PRIx64 "UL))", (uint64_t)instruction->operands[0].value);
        return cil_end_value(c, value);
    }
    if (op == 0x25) {
        if (!c->depth) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL dup evaluation stack underflow");
        return cil_push(c, c->stack[c->depth - 1]);
    }
    if (op == 0x26) return cil_pop(c, &a);
    if (op == 0x28 || op == 0x6f) return cil_call(c, op);
    if (c->options->syntax != XXDECOMPILER_SYNTAX_ILSPY &&
        (op == 0x73 || op == 0x74 || op == 0x75 || op == 0x7a || op == 0xdc || op == 0xdd || op == 0xde || op == 0xfe11 || op == 0xfe1a))
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL instruction requires ILSpy syntax");
    if (op == 0x73) return cil_new_object(c);
    if (op == 0x74 || op == 0x75) return cil_reference_type(c, op == 0x75);
    if (op == 0x8c || op == 0x8d || op == 0xa5 || op == 0xd0) return cil_typed_operation(c, op);
    if (op == 0x8e || (op >= 0x90 && op <= 0xa4)) return cil_array(c, op);
    if (op == 0x2a) {
        bool enters_try;
        if (!cil_protected_edge(c, (uint32_t)c->method->code_size, false, false, &enters_try)) return false;
        if (c->method->return_type.kind == XXDECOMPILER_TYPE_VOID) {
            if (c->depth) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL void return has a nonempty stack");
            xdc_append(c->body, "    return;\n");
        } else {
            if (c->depth != 1 || !cil_pop(c, &a) || !cil_expect(c, a, cil_type_kind(c->method->return_type)))
                return c->status ? false : cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL return requires exactly one value");
            xdc_append(c->body, "    return ");
            if (!cil_store_value(c, c->method->return_type, a)) return false;
            xdc_append(c->body, ";\n");
        }
        *terminated = true;
        return cil_buffers(c);
    }
    if (op == 0xdd || op == 0xde) {
        if (!cil_target(c, instruction->operands[0].value, &target)) return false;
        c->depth = 0;
        *terminated = true;
        return cil_control_edge(c, target, "    ", true, false);
    }
    if (op == 0xdc) {
        size_t handler = cil_active_handler(c, 2);
        if (c->depth || handler == SIZE_MAX) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL endfinally requires an empty finally stack");
        if (!cil_handler_terminal(c, handler, false)) return false;
        xdc_printf(c->body, "    goto __xdc_EH_end%zu;\n", handler);
        *terminated = true;
        return cil_buffers(c);
    }
    if (op == 0xfe11) {
        size_t handler = cil_active_handler(c, 3);
        if (handler == SIZE_MAX || c->depth != 1 || !cil_pop(c, &a) || !cil_expect(c, a, CIL_I4))
            return c->status ? false : cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL endfilter requires a single integer filter result");
        if (!cil_handler_terminal(c, handler, true)) return false;
        xdc_printf(c->body, "    return %s != 0;\n", a.name);
        *terminated = true;
        return cil_buffers(c);
    }
    if (op == 0x7a) {
        if (c->depth != 1 || !cil_pop(c, &a) || !cil_expect(c, a, CIL_O))
            return c->status ? false : cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL throw requires one exception reference");
        /* CLI also admits non-Exception objects, with assembly-dependent
         * RuntimeWrappedException behavior. An unchecked C# cast would change
         * that exception into InvalidCastException. Only a proven Exception
         * reference (or null, which throws NullReferenceException) is safe. */
        if (!a.is_null && !a.is_exception) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL throw requires a reference proven compatible with System.Exception");
        xdc_printf(c->body, "    throw (System.Exception)%s;\n", a.name);
        *terminated = true;
        return cil_buffers(c);
    }
    if (op == 0xfe1a) {
        if (c->depth || cil_active_handler(c, 0) == SIZE_MAX) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL rethrow requires an empty catch-handler stack");
        xdc_append(c->body, "    throw;\n");
        *terminated = true;
        return cil_buffers(c);
    }
    if (cil_branch(op)) {
        unsigned branch = cil_branch_kind(op);
        if (!cil_target(c, instruction->operands[0].value, &target)) return false;
        *terminated = true;
        if (!branch) return cil_edge(c, target, "    ");
        if (!cil_pop(c, &b)) return false;
        if (branch >= 3 && !cil_pop(c, &a)) return false;
        xdc_append(c->body, "    if (");
        c->blocks[c->instructions[c->current].block].condition_start = c->body->size;
        if (branch == 1 || branch == 2) {
            if (!cil_integer(b.kind) && b.kind != CIL_O) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL conditional branch requires integer or reference");
            xdc_printf(c->body, "%s %s %s", b.name, branch == 1 ? "==" : "!=", b.kind == CIL_O ? "null" : "0");
        } else if (!cil_compare_expression(c, a, b, branch == 3 ? 0 : branch - 3)) return false;
        c->blocks[c->instructions[c->current].block].condition_end = c->body->size;
        xdc_append(c->body, ")\n    {\n");
        if (!cil_edge(c, target, "        ")) return false;
        xdc_append(c->body, "    }\n");
        return cil_fallthrough(c, c->current + 1, "    ");
    }
    if (op == 0x45) {
        uint32_t j;
        if (!cil_pop(c, &a) || !cil_expect(c, a, CIL_I4)) return false;
        xdc_printf(c->body, "    switch (%s)\n    {\n", a.name);
        for (j = 0; j < instruction->table_count; ++j) {
            int64_t key, offset;
            if (xxbyte_switch_entry(instruction, j, &key, &offset) != XXBYTE_STATUS_OK || !cil_target(c, offset, &target))
                return c->status ? false : cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL switch table");
            xdc_printf(c->body, "        case %" PRId64 ":\n", key);
            if (!cil_edge(c, target, "            ")) return false;
        }
        xdc_append(c->body, "    }\n");
        *terminated = true;
        return cil_fallthrough(c, c->current + 1, "    ");
    }
    if ((op >= 0x58 && op <= 0x64) || (op >= 0xd6 && op <= 0xdb)) return cil_binary(c, op);
    if (op == 0x65 || op == 0x66) {
        if (!cil_pop(c, &a)) return false;
        if (!cil_numeric(a.kind) || (op == 0x66 && !cil_integer(a.kind))) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL unary operand");
        if (!cil_begin_value(c, a.kind, &value)) return false;
        xdc_printf(c->body, "unchecked(%s%s)", op == 0x65 ? "-" : "~", a.name);
        return cil_end_value(c, value);
    }
    if ((op >= 0x67 && op <= 0x6e) || op == 0x76 || (op >= 0x82 && op <= 0x8b) || (op >= 0xb3 && op <= 0xba) || (op >= 0xd1 && op <= 0xd5) || op == 0xe0)
        return cil_conversion(c, op);
    if (op == 0x72) {
        xxdecompiler_symbol symbol;
        char *literal;
        if (!cil_resolve(c, XXDECOMPILER_SYMBOL_STRING, &symbol)) return false;
        if ((!symbol.text && symbol.text_size) || symbol.text_size > c->options->max_output_bytes)
            return cil_error(c, XXDECOMPILER_LIMIT_REACHED, "CIL string literal exceeds output limit");
        literal = xdc_string_literal(symbol.text, symbol.text_size, XXDECOMPILER_CSHARP);
        if (!literal) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL string cannot be represented in C#");
        if (!cil_begin_value(c, CIL_O, &value)) {
            free(literal);
            return false;
        }
        value.is_nonnull = true;
        xdc_append(c->body, literal);
        free(literal);
        return cil_end_value(c, value);
    }
    if (op == 0x7b || op == 0x7d || op == 0x7e || op == 0x80) return cil_field(c, op);
    if (op >= 0xfe01 && op <= 0xfe05) {
        unsigned comparison = op == 0xfe01 ? 0 : op == 0xfe02 ? 2 : op == 0xfe03 ? 7 : op == 0xfe04 ? 4 : 9;
        if (!cil_pop(c, &b) || !cil_pop(c, &a) || !cil_begin_value(c, CIL_I4, &value)) return false;
        value.is_boolean = true;
        if (!cil_compare_expression(c, a, b, comparison)) return false;
        xdc_append(c->body, " ? 1 : 0");
        return cil_end_value(c, value);
    }
    if (op == 0xfe06 || op == 0xfe07)
        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "Delegate construction requires a complete method group or lambda factory");
    return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL instruction is outside the supported C# lowering subset");
}
static bool cil_eh_boundary(cil_context *c, uint32_t offset, bool end)
{
    if (end && offset == c->method->code_size) return true;
    if (offset >= c->method->code_size || c->offset_map[offset] == UINT32_MAX)
        return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL exception boundary is not an instruction boundary");
    c->instructions[c->offset_map[offset]].leader = true;
    return true;
}
static bool cil_eh_prepare(cil_context *c)
{
    size_t i, j, k, count = c->method->exception_handler_count;
    if (!count) return true;
    if (count > 4096) return cil_error(c, XXDECOMPILER_LIMIT_REACHED, "CIL exception clause count limit exceeded");
    c->eh_groups = (cil_eh_group *)calloc(count, sizeof(*c->eh_groups));
    if (!c->eh_groups) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate CIL exception groups");
    for (i = 0; i < count; ++i) {
        const xxdecompiler_exception_handler *h = c->method->exception_handlers + i;
        cil_eh_group *g;
        if (h->flags == 4) return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL fault handlers require a C# fault emulation");
        if (h->flags > 2 || !h->try_length || !h->handler_length || h->try_offset >= c->method->code_size || h->try_length > c->method->code_size - h->try_offset ||
            h->handler_offset >= c->method->code_size || h->handler_length > c->method->code_size - h->handler_offset ||
            (h->flags == 1 && h->class_token_or_filter_offset >= h->handler_offset))
            return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid CIL exception clause range");
        if (!cil_eh_boundary(c, h->try_offset, false) || !cil_eh_boundary(c, h->try_offset + h->try_length, true) || !cil_eh_boundary(c, h->handler_offset, false) ||
            !cil_eh_boundary(c, h->handler_offset + h->handler_length, true) || (h->flags == 1 && !cil_eh_boundary(c, h->class_token_or_filter_offset, false)))
            return false;
        for (j = 0; j < c->eh_group_count; ++j)
            if (c->eh_groups[j].start == h->try_offset && c->eh_groups[j].end == h->try_offset + h->try_length) break;
        if (j == c->eh_group_count) {
            g = c->eh_groups + c->eh_group_count++;
            g->start = h->try_offset;
            g->end = h->try_offset + h->try_length;
            g->span_end = g->end;
        }
        g = c->eh_groups + j;
        if ((h->flags == 1 ? h->class_token_or_filter_offset : h->handler_offset) < g->span_end)
            return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL exception handler ranges overlap their try or a preceding handler");
        /* The common CLR lexical layout has contiguous, metadata-ordered
         * handler ranges. Other layouts must not silently lose intervening IL. */
        if ((h->flags == 1 ? h->class_token_or_filter_offset : h->handler_offset) != g->span_end)
            return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL exception handlers require a contiguous lexical layout");
        if (g->count && c->method->exception_handlers[g->clauses[g->count - 1]].flags == 2)
            return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL finally must be the final clause of its try");
        {
            size_t *clauses = (size_t *)realloc(g->clauses, (g->count + 1) * sizeof(*clauses));
            if (!clauses) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate CIL exception clauses");
            g->clauses = clauses;
        }
        g->clauses[g->count++] = i;
        g->span_end = h->handler_offset + h->handler_length;
    }
    /* Every nested EH group must fit wholly inside one lexical try or
     * handler, never across a sibling boundary. This is also the recursion
     * invariant used by the source emitter. */
    for (i = 0; i < c->eh_group_count; ++i) {
        const cil_eh_group *a = c->eh_groups + i;
        for (j = 0; j < c->eh_group_count; ++j) {
            const cil_eh_group *b = c->eh_groups + j;
            bool contained = false;
            if (i == j || a->span_end <= b->start || b->span_end <= a->start) continue;
            if (a->start == b->start && a->span_end == b->span_end) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL exception groups have ambiguous equal extents");
            if (a->start >= b->start && a->span_end <= b->end) contained = true;
            for (k = 0; !contained && k < b->count; ++k) {
                const xxdecompiler_exception_handler *h = c->method->exception_handlers + b->clauses[k];
                if (a->start >= h->handler_offset && a->span_end <= h->handler_offset + h->handler_length) contained = true;
                if (h->flags == 1 && a->start >= h->class_token_or_filter_offset && a->span_end <= h->handler_offset) contained = true;
            }
            if (!contained && !(b->start >= a->start && b->span_end <= a->span_end))
                return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL exception groups overlap without lexical nesting");
        }
    }
    return true;
}
static bool cil_decode(cil_context *c)
{
    size_t offset = 0, capacity, i;
    if (c->method->code_size > 16u * 1024u * 1024u || c->method->code_size > UINT32_MAX) return cil_error(c, XXDECOMPILER_LIMIT_REACHED, "CIL code size limit exceeded");
    capacity = c->method->code_size < c->options->max_instructions ? c->method->code_size : c->options->max_instructions;
    if (!capacity || capacity > SIZE_MAX / sizeof(*c->instructions)) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL method has no instructions");
    c->instructions = (cil_ins *)calloc(capacity, sizeof(*c->instructions));
    c->offset_map = (uint32_t *)malloc(c->method->code_size * sizeof(*c->offset_map));
    if (!c->instructions || !c->offset_map) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate CIL instruction map");
    memset(c->offset_map, 0xff, c->method->code_size * sizeof(*c->offset_map));
    while (offset < c->method->code_size) {
        cil_ins *instruction;
        c->pc = (uint32_t)offset;
        if (c->instruction_count == capacity) return cil_error(c, XXDECOMPILER_LIMIT_REACHED, "CIL instruction count limit exceeded");
        instruction = &c->instructions[c->instruction_count];
        if (xxbyte_decode_ex(XXBYTE_FAMILY_DOTNET, c->method->mode, c->method->decode_context, c->method->code + offset, c->method->code_size - offset, offset,
                             &instruction->decoded) != XXBYTE_STATUS_OK ||
            !instruction->decoded.size)
            return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Malformed or truncated CIL instruction");
        c->offset_map[offset] = (uint32_t)c->instruction_count++;
        offset += instruction->decoded.size;
    }
    c->instructions[0].leader = true;
    for (i = 0; i < c->instruction_count; ++i) {
        const xxbyte_instruction *instruction = &c->instructions[i].decoded;
        size_t target;
        c->pc = (uint32_t)instruction->address;
        if (cil_branch(instruction->opcode) || instruction->opcode == 0xdd || instruction->opcode == 0xde) {
            if (!cil_target(c, instruction->operands[0].value, &target)) return false;
            c->instructions[target].leader = true;
            if (i + 1 < c->instruction_count) c->instructions[i + 1].leader = true;
        } else if (instruction->opcode == 0x45) {
            uint32_t j;
            for (j = 0; j < instruction->table_count; ++j) {
                int64_t key, destination;
                if (xxbyte_switch_entry(instruction, j, &key, &destination) != XXBYTE_STATUS_OK || !cil_target(c, destination, &target))
                    return c->status ? false : cil_error(c, XXDECOMPILER_INVALID_IMAGE, "Malformed CIL switch table");
                c->instructions[target].leader = true;
            }
            if (i + 1 < c->instruction_count) c->instructions[i + 1].leader = true;
        } else if (cil_terminal(instruction->opcode) && i + 1 < c->instruction_count) c->instructions[i + 1].leader = true;
    }
    if (!cil_eh_prepare(c)) return false;
    for (i = 0; i < c->instruction_count; ++i)
        if (c->instructions[i].leader) ++c->block_count;
    if (c->block_count > c->options->max_blocks || c->block_count > SIZE_MAX / sizeof(*c->blocks))
        return cil_error(c, XXDECOMPILER_LIMIT_REACHED, "CIL basic block limit exceeded");
    c->blocks = (cil_block *)calloc(c->block_count, sizeof(*c->blocks));
    c->queue = (size_t *)malloc(c->block_count * sizeof(*c->queue));
    c->stack = (cil_value *)calloc(c->method->max_stack ? c->method->max_stack : 1, sizeof(*c->stack));
    if (!c->blocks || !c->queue || !c->stack) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate CIL control-flow state");
    {
        size_t block = 0;
        for (i = 0; i < c->instruction_count; ++i) {
            if (c->instructions[i].leader) {
                if (i) {
                    c->blocks[block].end = i;
                    ++block;
                }
                c->blocks[block].first = i;
                xdc_buffer_init(&c->blocks[block].body, c->options->max_output_bytes);
            }
            c->instructions[i].block = block;
        }
        c->blocks[block].end = c->instruction_count;
    }
    return true;
}
static bool cil_flat(const cil_context *c)
{
    /* A single return block has no incoming branch or stack merge. A
     * one-block infinite backedge still needs its label. */
    return !c->method->exception_handler_count && c->block_count == 1 && c->instructions[c->instruction_count - 1].decoded.opcode == 0x2a;
}
static bool cil_lower(cil_context *c)
{
    size_t read, i;
    if (!cil_merge(c, 0)) return false;
    for (i = 0; i < c->method->exception_handler_count; ++i) {
        const xxdecompiler_exception_handler *h = c->method->exception_handlers + i;
        c->depth = h->flags == 2 ? 0 : 1;
        if (c->depth > c->method->max_stack) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL handler entry exceeds max_stack");
        if (c->depth) {
            memset(c->stack, 0, sizeof(*c->stack));
            c->stack[0].kind = CIL_O;
        }
        if (!cil_merge(c, c->instructions[c->offset_map[h->handler_offset]].block)) return false;
        if (h->flags == 1 && !cil_merge(c, c->instructions[c->offset_map[h->class_token_or_filter_offset]].block)) return false;
    }
    for (read = 0; read < c->queued; ++read) {
        size_t block_index = c->queue[read];
        cil_block *block = &c->blocks[block_index];
        bool terminated = false;
        c->body = &block->body;
        c->depth = block->depth;
        if (!cil_flat(c)) xdc_printf(c->body, "__xdc_IL_%04x:\n", (unsigned)c->instructions[block->first].decoded.address);
        block->source_start = c->body->size;
        for (i = 0; i < block->depth; ++i) {
            cil_value *value = &c->stack[i];
            memset(value, 0, sizeof(*value));
            value->kind = block->entry[i];
            (void)snprintf(value->name, sizeof(value->name), "__xdc_v%zu_s%zu", block_index, i);
            xdc_printf(&c->declarations, "    %s __xdc_b%zu_s%zu = %s;\n    %s %s = %s;\n", cil_kind_name(value->kind), block_index, i,
                       value->kind == CIL_O ? "null" : "0", cil_kind_name(value->kind), value->name, value->kind == CIL_O ? "null" : "0");
            xdc_printf(c->body, "    %s = __xdc_b%zu_s%zu;\n", value->name, block_index, i);
        }
        for (i = block->first; i < block->end; ++i) {
            c->current = i;
            c->pc = (uint32_t)c->instructions[i].decoded.address;
            c->instructions[i].source_start = c->body->size;
            c->instructions[i].stack_before = c->depth;
            if (!cil_instruction(c, &terminated)) return false;
            c->instructions[i].source_end = c->body->size;
            block->source_end = terminated && (cil_branch(c->instructions[i].decoded.opcode) || c->instructions[i].decoded.opcode == 0x45 ||
                                               c->instructions[i].decoded.opcode == 0xdd || c->instructions[i].decoded.opcode == 0xde)
                                    ? c->instructions[i].source_start
                                    : c->body->size;
            if (terminated && i + 1 != block->end) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL terminator occurs inside a basic block");
        }
        if (!terminated && !cil_fallthrough(c, block->end, "    ")) return false;
        if (!cil_buffers(c)) return false;
        c->body_bytes += c->body->size;
        c->body = NULL;
    }
    return true;
}
#include "xxdecompiler_cil_flow.inc"
static bool cil_eh_emit_range(cil_context *c, xdc_buffer *output, uint32_t start, uint32_t end, size_t excluded, unsigned depth)
{
    uint32_t cursor = start;
    if (depth > 128) return cil_error(c, XXDECOMPILER_LIMIT_REACHED, "CIL exception nesting limit exceeded");
    while (cursor < end) {
        size_t i, group = SIZE_MAX;
        for (i = 0; i < c->eh_group_count; ++i) {
            const cil_eh_group *g = c->eh_groups + i;
            if (i != excluded && g->start == cursor && g->span_end <= end && (group == SIZE_MAX || g->span_end > c->eh_groups[group].span_end)) group = i;
        }
        if (group != SIZE_MAX) {
            const cil_eh_group *g = c->eh_groups + group;
            xdc_append(output, "    try\n    {\n");
            if (!cil_eh_emit_range(c, output, g->start, g->end, group, depth + 1)) return false;
            xdc_append(output, "    }\n");
            for (i = 0; i < g->count; ++i) {
                size_t clause = g->clauses[i];
                const xxdecompiler_exception_handler *h = c->method->exception_handlers + clause;
                size_t block = c->instructions[c->offset_map[h->handler_offset]].block;
                if (h->flags == 2) xdc_append(output, "    finally\n    {\n");
                else if (h->flags == 1) {
                    xdc_printf(output, "    catch (System.Exception __xdc_ex%zu) when (__xdc_filter%zu(__xdc_ex%zu))\n    {\n", clause, clause, clause);
                } else {
                    xxdecompiler_symbol symbol;
                    char *name;
                    memset(&symbol, 0, sizeof(symbol));
                    if (!c->method->resolve || !c->method->resolve(c->method->resolve_context, XXDECOMPILER_SYMBOL_TYPE, h->class_token_or_filter_offset, &symbol) ||
                        cil_type_kind(symbol.type) != CIL_O)
                        return cil_error(c, XXDECOMPILER_UNSUPPORTED, "CIL exception catch type cannot be resolved");
                    name = xdc_type_name(symbol.type, XXDECOMPILER_CSHARP);
                    if (!name) return cil_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate CIL exception type");
                    xdc_printf(output, "    catch (%s __xdc_ex%zu)\n    {\n", name, clause);
                    free(name);
                }
                if (h->flags != 2) xdc_printf(output, "    __xdc_b%zu_s0 = __xdc_ex%zu;\n", block, clause);
                if (!cil_eh_emit_range(c, output, h->handler_offset, h->handler_offset + h->handler_length, group, depth + 1)) return false;
                if (h->flags == 2) xdc_printf(output, "__xdc_EH_end%zu: ;\n", clause);
                xdc_append(output, "    }\n");
            }
            cursor = g->span_end;
        } else {
            size_t block = c->instructions[c->offset_map[cursor]].block;
            const cil_block *b = c->blocks + block;
            uint32_t next = b->end == c->instruction_count ? (uint32_t)c->method->code_size : (uint32_t)c->instructions[b->end].decoded.address;
            if (next > end || next <= cursor) return cil_error(c, XXDECOMPILER_INVALID_IMAGE, "CIL exception scope does not match basic-block boundaries");
            if (b->reached) xdc_append_n(output, b->body.data, b->body.size);
            cursor = next;
        }
        if (output->status) return cil_error(c, output->status, "CIL exception source output limit exceeded");
    }
    return true;
}
static bool cil_eh_emit(cil_context *c, xdc_buffer *output)
{
    size_t i;
    /* Filters run during the CLR's search pass, before any finally unwind.
     * A captured helper retains the exact IL filter CFG and writes to shared
     * method locals. C# when treats a helper exception as a false filter. */
    for (i = 0; i < c->method->exception_handler_count; ++i) {
        const xxdecompiler_exception_handler *h = c->method->exception_handlers + i;
        if (h->flags == 1) {
            size_t block = c->instructions[c->offset_map[h->class_token_or_filter_offset]].block;
            xdc_printf(output, "    bool __xdc_filter%zu(object __xdc_exception)\n    {\n    __xdc_b%zu_s0 = __xdc_exception;\n", i, block);
            if (!cil_eh_emit_range(c, output, h->class_token_or_filter_offset, h->handler_offset, SIZE_MAX, 0)) return false;
            xdc_append(output, "    }\n");
        }
    }
    return cil_eh_emit_range(c, output, 0, (uint32_t)c->method->code_size, SIZE_MAX, 0);
}
/* A deliberately small, typed expression pass. The regular lowering above
 * validates every instruction first. Only a single block made entirely of
 * nonthrowing, side-effect-free operations is eligible for substitution.
 * Calls, fields, dup, argument writes, checked arithmetic, division and floating
 * point operations keep the materialized lowering, including evaluation order.
 * Locals hold immutable expression snapshots, so later writes cannot change an
 * earlier load. An output budget also prevents repeated locals expanding into
 * exponentially large source. */
typedef struct cil_pure_value {
    char *text;
    xxdecompiler_type type; /* The actual C# expression type, before CLI loading. */
    bool is_null;
    int boolean_constant; /* -1, or an integer proven to be zero or one. */
    unsigned nesting;
} cil_pure_value;
typedef struct cil_pure_context {
    cil_pure_value *values, **stack, **locals;
    size_t count, capacity, depth, bytes, limit;
} cil_pure_context;
static bool cil_same_type(xxdecompiler_type a, xxdecompiler_type b)
{
    if (a.kind != b.kind) return false;
    /* Primitive names supplied by metadata (System.Int32/System.String) do not
     * change their C# type. U2 is the one exception: it also represents char. */
    if (a.kind == XXDECOMPILER_TYPE_U2) return (a.name && !strcmp(a.name, "char")) == (b.name && !strcmp(b.name, "char"));
    if (a.kind != XXDECOMPILER_TYPE_OBJECT && a.kind != XXDECOMPILER_TYPE_ARRAY &&
        a.kind != XXDECOMPILER_TYPE_ENUM_I4 && a.kind != XXDECOMPILER_TYPE_ENUM_I8) return true;
    return !a.name || !*a.name ? !b.name || !*b.name : b.name && !strcmp(a.name, b.name);
}
static bool cil_pure_reference_implicit(xxdecompiler_type type, const cil_pure_value *value)
{
    return cil_same_type(type, value->type) || value->is_null ||
           (type.kind == XXDECOMPILER_TYPE_OBJECT && (!type.name || !strcmp(type.name, "object") || !strcmp(type.name, "System.Object")));
}
static cil_pure_value *cil_pure_pop(cil_pure_context *p)
{
    return p->depth ? p->stack[--p->depth] : NULL;
}
static cil_pure_value *cil_pure_save(cil_pure_context *p, xdc_buffer *text, xxdecompiler_type type, bool is_null, int boolean_constant, unsigned nesting)
{
    cil_pure_value *value;
    if (text->status || !text->data || p->count == p->capacity || nesting > 128 || text->size >= p->limit - p->bytes) return NULL;
    value = &p->values[p->count++];
    value->text = text->data;
    text->data = NULL;
    value->type = type;
    value->is_null = is_null;
    value->boolean_constant = boolean_constant;
    value->nesting = nesting;
    p->bytes += text->size + 1;
    return value;
}
static void cil_pure_eval(xdc_buffer *text, const cil_pure_value *value)
{
    if (value->type.kind == XXDECOMPILER_TYPE_BOOL) xdc_printf(text, "(%s ? 1 : 0)", value->text);
    else if (value->type.kind == XXDECOMPILER_TYPE_U4 || value->type.kind == XXDECOMPILER_TYPE_U8)
        xdc_printf(text, "unchecked((%s)(%s))", value->type.kind == XXDECOMPILER_TYPE_U4 ? "int" : "long", value->text);
    else xdc_append(text, value->text);
}
static bool cil_pure_storage(xdc_buffer *text, xxdecompiler_type type, const cil_pure_value *value)
{
    cil_kind kind = cil_type_kind(type);
    char *name;
    bool implicit = cil_same_type(type, value->type);
    if (kind == CIL_O && cil_pure_reference_implicit(type, value)) implicit = true;
    if (type.kind == XXDECOMPILER_TYPE_I4 && (value->type.kind == XXDECOMPILER_TYPE_I1 || value->type.kind == XXDECOMPILER_TYPE_U1 ||
                                              value->type.kind == XXDECOMPILER_TYPE_I2 || value->type.kind == XXDECOMPILER_TYPE_U2))
        implicit = true;
    if (implicit) xdc_append(text, value->text);
    else if (type.kind == XXDECOMPILER_TYPE_I4 && value->type.kind == XXDECOMPILER_TYPE_BOOL) cil_pure_eval(text, value);
    else if (type.kind == XXDECOMPILER_TYPE_BOOL) {
        if (value->boolean_constant < 0) return false;
        xdc_append(text, value->boolean_constant ? "true" : "false");
    } else {
        name = xdc_type_name(type, XXDECOMPILER_CSHARP);
        if (!name) return false;
        if (kind == CIL_O) xdc_printf(text, "(%s)(%s)", name, value->text);
        else {
            xdc_printf(text, "unchecked((%s)(", name);
            if (value->type.kind == XXDECOMPILER_TYPE_BOOL) cil_pure_eval(text, value);
            else xdc_append(text, value->text);
            xdc_append(text, "))");
        }
        free(name);
    }
    return text->status == XXDECOMPILER_OK;
}
static bool cil_pure_body(cil_context *c, xdc_buffer *body)
{
    cil_pure_context p;
    size_t i;
    bool success = false;
    xdc_buffer text;
    memset(&p, 0, sizeof(p));
    xdc_buffer_init(&text, c->options->max_output_bytes);
    if (c->method->exception_handler_count || c->block_count != 1 || c->instruction_count > 4096 || c->method->local_count > 4096) return false;
    p.capacity = c->instruction_count + c->method->local_count;
    p.limit = c->options->max_output_bytes;
    p.values = (cil_pure_value *)calloc(p.capacity, sizeof(*p.values));
    p.stack = (cil_pure_value **)calloc(c->method->max_stack ? c->method->max_stack : 1, sizeof(*p.stack));
    p.locals = (cil_pure_value **)calloc(c->method->local_count ? c->method->local_count : 1, sizeof(*p.locals));
    if (!p.values || !p.stack || !p.locals) goto done;
    for (i = 0; i < c->method->local_count; ++i) {
        xxdecompiler_type type = cil_local_type(c->method->locals[i]);
        cil_kind kind = cil_type_kind(type);
        if (cil_floating(kind)) goto done;
        xdc_append(&text, kind == CIL_O                                                                  ? "null"
                          : type.kind == XXDECOMPILER_TYPE_I8                                            ? "0L"
                          : type.kind == XXDECOMPILER_TYPE_U8                                            ? "0UL"
                          : type.kind == XXDECOMPILER_TYPE_U4                                            ? "0u"
                          : type.kind == XXDECOMPILER_TYPE_U2 && type.name && !strcmp(type.name, "char") ? "'\\0'"
                                                                                                         : "0");
        p.locals[i] = cil_pure_save(&p, &text, type, kind == CIL_O, 0, 0);
        xdc_buffer_free(&text);
        xdc_buffer_init(&text, p.limit);
        if (!p.locals[i]) goto done;
    }
    for (i = 0; i < c->instruction_count; ++i) {
        const xxbyte_instruction *ins = &c->instructions[i].decoded;
        uint32_t op = ins->opcode;
        xxdecompiler_type type = {XXDECOMPILER_TYPE_I4, NULL};
        cil_pure_value *a = NULL, *b = NULL, *value;
        int boolean_constant = -1;
        unsigned nesting = 0;
        bool is_null = false;
        size_t index;
        if (!op) continue;
        if ((op >= 0x02 && op <= 0x05) || op == 0x0e || op == 0xfe09) {
            char name[64];
            index = op <= 0x05 ? op - 0x02 : (size_t)ins->operands[0].value;
            if (!cil_argument(c, index, &type, name, sizeof(name)) || cil_floating(cil_type_kind(type))) goto done;
            xdc_append(&text, name);
        } else if ((op >= 0x06 && op <= 0x09) || op == 0x11 || op == 0xfe0c) {
            index = op <= 0x09 ? op - 0x06 : (size_t)ins->operands[0].value;
            if (index >= c->method->local_count || !p.locals[index] || p.depth >= c->method->max_stack) goto done;
            p.stack[p.depth++] = p.locals[index];
            continue;
        } else if ((op >= 0x0a && op <= 0x0d) || op == 0x13 || op == 0xfe0e) {
            index = op <= 0x0d ? op - 0x0a : (size_t)ins->operands[0].value;
            a = cil_pure_pop(&p);
            if (index >= c->method->local_count || !a) goto done;
            type = cil_local_type(c->method->locals[index]);
            if (cil_type_kind(type) == CIL_O && !cil_pure_reference_implicit(type, a)) goto done;
            if (!cil_pure_storage(&text, type, a)) goto done;
            p.locals[index] = cil_pure_save(&p, &text, type, a->is_null, a->boolean_constant, a->nesting + 1);
            xdc_buffer_free(&text);
            xdc_buffer_init(&text, p.limit);
            if (!p.locals[index]) goto done;
            continue;
        } else if (op == 0x14) {
            type.kind = XXDECOMPILER_TYPE_OBJECT;
            is_null = true;
            xdc_append(&text, "null");
        } else if (op >= 0x15 && op <= 0x20) {
            int32_t immediate = op <= 0x1e ? (int32_t)op - 0x16 : (int32_t)ins->operands[0].value;
            xdc_printf(&text, "%" PRId32, immediate);
            if (immediate == 0 || immediate == 1) boolean_constant = immediate;
        } else if (op == 0x21) {
            int64_t immediate = ins->operands[0].value;
            type.kind = XXDECOMPILER_TYPE_I8;
            if (immediate == INT64_MIN) xdc_append(&text, "long.MinValue");
            else xdc_printf(&text, "%" PRId64 "L", immediate);
        } else if (op == 0x72) {
            xxdecompiler_symbol symbol;
            char *literal;
            memset(&symbol, 0, sizeof(symbol));
            if (!c->method->resolve || !c->method->resolve(c->method->resolve_context, XXDECOMPILER_SYMBOL_STRING, (uint32_t)ins->operands[0].value, &symbol)) goto done;
            if ((!symbol.text && symbol.text_size) || symbol.text_size > p.limit) goto done;
            literal = xdc_string_literal(symbol.text, symbol.text_size, XXDECOMPILER_CSHARP);
            if (!literal) goto done;
            xdc_append(&text, literal);
            free(literal);
            type.kind = XXDECOMPILER_TYPE_STRING;
        } else if (op == 0x26) {
            /* Every eligible expression is nonthrowing and pure. */
            if (!cil_pure_pop(&p)) goto done;
            continue;
        } else if ((op >= 0x58 && op <= 0x5a) || (op >= 0x5f && op <= 0x64)) {
            static const char *const arithmetic[] = {"+", "-", "*"};
            static const char *const bits[] = {"&", "|", "^", "<<", ">>", ">>"};
            const char *operator_text = op <= 0x5a ? arithmetic[op - 0x58] : bits[op - 0x5f];
            b = cil_pure_pop(&p);
            a = cil_pure_pop(&p);
            if (!a || !b) goto done;
            if (!cil_integer(cil_type_kind(a->type)) || !cil_integer(cil_type_kind(b->type))) goto done;
            type.kind = cil_type_kind(a->type) == CIL_I8 ? XXDECOMPILER_TYPE_I8 : XXDECOMPILER_TYPE_I4;
            nesting = (a->nesting > b->nesting ? a->nesting : b->nesting) + 1;
            if (op >= 0x5f && op <= 0x61 && a->type.kind == XXDECOMPILER_TYPE_BOOL && b->type.kind == XXDECOMPILER_TYPE_BOOL) {
                type.kind = XXDECOMPILER_TYPE_BOOL;
                xdc_printf(&text, "(%s %s %s)", a->text, operator_text, b->text);
            } else {
                if (op == 0x64)
                    xdc_printf(&text, "unchecked((%s)(((%s)(", type.kind == XXDECOMPILER_TYPE_I8 ? "long" : "int", type.kind == XXDECOMPILER_TYPE_I8 ? "ulong" : "uint");
                else xdc_append(&text, "unchecked(");
                cil_pure_eval(&text, a);
                if (op == 0x64) xdc_append(&text, "))");
                xdc_printf(&text, " %s ", operator_text);
                cil_pure_eval(&text, b);
                xdc_append(&text, op == 0x64 ? "))" : ")");
            }
        } else if (op == 0x65 || op == 0x66) {
            a = cil_pure_pop(&p);
            if (!a) goto done;
            if (!cil_integer(cil_type_kind(a->type))) goto done;
            type.kind = cil_type_kind(a->type) == CIL_I8 ? XXDECOMPILER_TYPE_I8 : XXDECOMPILER_TYPE_I4;
            nesting = a->nesting + 1;
            xdc_printf(&text, "unchecked(%s(", op == 0x65 ? "-" : "~");
            cil_pure_eval(&text, a);
            xdc_append(&text, "))");
        } else if ((op >= 0x67 && op <= 0x6a) || op == 0x6d || op == 0x6e || op == 0xd1 || op == 0xd2) {
            char *name;
            a = cil_pure_pop(&p);
            if (!a) goto done;
            if (!cil_integer(cil_type_kind(a->type))) goto done;
            type.kind = op == 0x67   ? XXDECOMPILER_TYPE_I1
                        : op == 0x68 ? XXDECOMPILER_TYPE_I2
                        : op == 0x69 ? XXDECOMPILER_TYPE_I4
                        : op == 0x6a ? XXDECOMPILER_TYPE_I8
                        : op == 0x6d ? XXDECOMPILER_TYPE_U4
                        : op == 0x6e ? XXDECOMPILER_TYPE_U8
                        : op == 0xd1 ? XXDECOMPILER_TYPE_U2
                                     : XXDECOMPILER_TYPE_U1;
            name = xdc_type_name(type, XXDECOMPILER_CSHARP);
            if (!name) goto done;
            nesting = a->nesting + 1;
            xdc_printf(&text, "unchecked((%s)(", name);
            free(name);
            if (op == 0x6e && cil_type_kind(a->type) == CIL_I4) xdc_append(&text, "unchecked((uint)(");
            cil_pure_eval(&text, a);
            if (op == 0x6e && cil_type_kind(a->type) == CIL_I4) xdc_append(&text, "))");
            xdc_append(&text, "))");
        } else if (op == 0x2a) {
            if (i + 1 != c->instruction_count) goto done;
            if (c->method->return_type.kind == XXDECOMPILER_TYPE_VOID) {
                if (c->options->syntax != XXDECOMPILER_SYNTAX_ILSPY) xdc_append(body, "    return;\n");
            } else {
                a = cil_pure_pop(&p);
                if (!a) goto done;
                xdc_append(body, "    return ");
                if (!cil_pure_storage(body, c->method->return_type, a)) goto done;
                xdc_append(body, ";\n");
            }
            success = body->status == XXDECOMPILER_OK;
            goto done;
        } else goto done;
        value = cil_pure_save(&p, &text, type, is_null, boolean_constant, nesting);
        xdc_buffer_free(&text);
        xdc_buffer_init(&text, p.limit);
        if (!value || p.depth >= c->method->max_stack) goto done;
        p.stack[p.depth++] = value;
    }
done:
    for (i = 0; i < p.count; ++i) free(p.values[i].text);
    free(p.values);
    free(p.stack);
    free(p.locals);
    xdc_buffer_free(&text);
    return success;
}
#include "xxdecompiler_cil_compact.inc"
xxdecompiler_status xdc_decompile_cil(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    cil_context c;
    xdc_buffer output;
    size_t i;
    memset(&c, 0, sizeof(c));
    c.method = method;
    c.options = options;
    c.result = result;
    xdc_buffer_init(&c.declarations, options->max_output_bytes);
    xdc_buffer_init(&output, options->max_output_bytes);
    if (method->local_count && !(method->flags & XXDECOMPILER_METHOD_INIT_LOCALS)) {
        cil_error(&c, XXDECOMPILER_UNSUPPORTED, "CIL locals without initlocals require definite-assignment proof");
        goto done;
    }
    for (i = 0; i < method->local_count; ++i) {
        char *type;
        if (!cil_type_kind(method->locals[i])) {
            cil_error(&c, XXDECOMPILER_UNSUPPORTED, "Unsupported CIL local type");
            goto done;
        }
        type = xdc_type_name(cil_local_type(method->locals[i]), XXDECOMPILER_CSHARP);
        if (!type) {
            cil_error(&c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate C# local type");
            goto done;
        }
        xdc_printf(&c.declarations, "    %s __xdc_l%zu = default(%s);\n", type, i, type);
        free(type);
    }
    if (!cil_decode(&c) || !cil_lower(&c)) goto done;
    if (!xdc_method_declaration(&output, method)) {
        cil_error(&c, output.status, "Cannot emit C# method declaration");
        goto done;
    }
    xdc_append(&output, "\n{\n");
    {
        xdc_buffer pure;
        xdc_buffer_init(&pure, options->max_output_bytes);
        if (!c.address_operands && cil_pure_body(&c, &pure)) xdc_append_n(&output, pure.data, pure.size);
        else {
            xdc_buffer structured;
            xdc_buffer compact;
            bool structured_ok;
            xdc_buffer_init(&structured, options->max_output_bytes);
            xdc_buffer_init(&compact, options->max_output_bytes);
            if (!c.address_operands && cil_compact_body(&c, &compact)) {
                xdc_append_n(&output, compact.data, compact.size);
                xdc_buffer_free(&compact);
                xdc_buffer_free(&structured);
                xdc_buffer_free(&pure);
                goto body_done;
            }
            xdc_buffer_free(&compact);
            structured_ok = cil_structured_body(&c, &structured);
            /* An abandoned candidate may be larger than the validated CFG.
             * Its private buffer never leaks; the final renderer enforces
             * the same output limit on either complete representation. */
            if (structured.status) structured_ok = false;
            xdc_append_n(&output, c.declarations.data, c.declarations.size);
            if (structured_ok) xdc_append_n(&output, structured.data, structured.size);
            else if (method->exception_handler_count) {
                if (!cil_eh_emit(&c, &output)) {
                    xdc_buffer_free(&structured);
                    xdc_buffer_free(&pure);
                    goto done;
                }
            } else {
                if (!cil_flat(&c)) xdc_append(&output, "    goto __xdc_IL_0000;\n");
                for (i = 0; i < c.block_count; ++i)
                    if (c.blocks[i].reached) xdc_append_n(&output, c.blocks[i].body.data, c.blocks[i].body.size);
            }
            xdc_buffer_free(&structured);
        }
        xdc_buffer_free(&pure);
    }
body_done:
    xdc_append(&output, "}\n");
    if (output.status) {
        cil_error(&c, output.status, "CIL source output limit exceeded");
        goto done;
    }
    result->source = output.data;
    result->source_size = output.size;
    output.data = NULL;
    result->status = XXDECOMPILER_OK;
    result->byte_offset = 0;
    result->diagnostic[0] = 0;
done:
    if (c.blocks)
        for (i = 0; i < c.block_count; ++i) {
            free(c.blocks[i].entry);
            xdc_buffer_free(&c.blocks[i].body);
        }
    free(c.blocks);
    if (c.instructions)
        for (i = 0; i < c.instruction_count; ++i) cil_cached_symbol_free(c.instructions[i].symbol);
    free(c.instructions);
    free(c.offset_map);
    free(c.queue);
    free(c.stack);
    for (i = 0; i < c.eh_group_count; ++i) free(c.eh_groups[i].clauses);
    free(c.eh_groups);
    xdc_buffer_free(&c.declarations);
    xdc_buffer_free(&output);
    return c.status;
}
