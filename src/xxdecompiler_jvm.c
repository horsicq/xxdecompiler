/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum jvk {
    JV_NONE,
    JV_I,
    JV_L,
    JV_F,
    JV_D,
    JV_O,
    JV_TOP
} jvk;
typedef struct jvv {
    jvk kind;
    char name[64];
    bool boolean;
} jvv;
typedef struct jvi {
    xxbyte_instruction decoded;
    size_t block;
    bool leader;
} jvi;
typedef struct jvb {
    size_t first, end, depth;
    jvk *stack, *locals;
    bool reached, queued;
    xdc_buffer body;
} jvb;
typedef struct jvc {
    const xxdecompiler_method *method;
    const xxdecompiler_options *options;
    xxdecompiler_result *result;
    jvi *instructions;
    size_t instruction_count, block_count;
    uint32_t *map;
    jvb *blocks;
    jvv *stack;
    size_t depth, words;
    jvk *locals;
    uint8_t *local_used;
    size_t *queue, head, tail, queued, steps, state_cells, body_bytes;
    size_t current;
    uint32_t pc;
    bool emitting;
    xdc_buffer declarations, *body;
    xxdecompiler_status status;
} jvc;
static bool jv_error(jvc *c, xxdecompiler_status status, const char *text)
{
    if (!c->status) {
        c->status = status;
        xdc_fail(c->result, status, c->pc, "%s", text);
    }
    return false;
}
static unsigned jv_width(jvk kind)
{
    return kind == JV_L || kind == JV_D ? 2u : 1u;
}
static const char *jv_name(jvk kind)
{
    switch (kind) {
        case JV_I: return "int";
        case JV_L: return "long";
        case JV_F: return "float";
        case JV_D: return "double";
        case JV_O: return "Object";
        default: return "void";
    }
}
static jvk jv_type(xxdecompiler_type type)
{
    switch (type.kind) {
        case XXDECOMPILER_TYPE_BOOL:
        case XXDECOMPILER_TYPE_I1:
        case XXDECOMPILER_TYPE_U1:
        case XXDECOMPILER_TYPE_I2:
        case XXDECOMPILER_TYPE_U2:
        case XXDECOMPILER_TYPE_I4: return JV_I;
        case XXDECOMPILER_TYPE_I8: return JV_L;
        case XXDECOMPILER_TYPE_F4: return JV_F;
        case XXDECOMPILER_TYPE_F8: return JV_D;
        case XXDECOMPILER_TYPE_STRING:
        case XXDECOMPILER_TYPE_OBJECT:
        case XXDECOMPILER_TYPE_ARRAY: return JV_O;
        default: return JV_NONE;
    }
}
static bool jv_buffers(jvc *c)
{
    if (!c->emitting) return true;
    if (c->declarations.status) return jv_error(c, c->declarations.status, "JVM declaration output limit exceeded");
    if (c->body && c->body->status) return jv_error(c, c->body->status, "JVM source output limit exceeded");
    if (c->body_bytes > c->options->max_output_bytes || c->declarations.size > c->options->max_output_bytes - c->body_bytes ||
        (c->body && c->body->size > c->options->max_output_bytes - c->body_bytes - c->declarations.size)) {
        return jv_error(c, XXDECOMPILER_LIMIT_REACHED, "JVM source output limit exceeded");
    }
    return true;
}
static bool jv_push(jvc *c, jvv value)
{
    unsigned words = jv_width(value.kind);
    if (c->depth >= c->method->max_stack || words > c->method->max_stack - c->words) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM stack exceeds max_stack words");
    c->stack[c->depth++] = value;
    c->words += words;
    return true;
}
static bool jv_pop(jvc *c, jvv *value)
{
    if (!c->depth) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM operand stack underflow");
    *value = c->stack[--c->depth];
    c->words -= jv_width(value->kind);
    return true;
}
static bool jv_expect(jvc *c, jvv value, jvk kind)
{
    return value.kind == kind ? true : jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM operand type mismatch");
}
static bool jv_begin(jvc *c, jvk kind, jvv *value)
{
    memset(value, 0, sizeof(*value));
    value->kind = kind;
    (void)snprintf(value->name, sizeof(value->name), "__xdc_t%zu", c->current);
    if (c->emitting) {
        xdc_printf(&c->declarations, "    %s %s = %s;\n", jv_name(kind), value->name, kind == JV_O ? "null" : "0");
        xdc_printf(c->body, "            %s = ", value->name);
    }
    return jv_buffers(c);
}
static bool jv_end(jvc *c, jvv value)
{
    if (c->emitting) xdc_append(c->body, ";\n");
    return jv_buffers(c) && jv_push(c, value);
}
static bool jv_storage(jvc *c, xxdecompiler_type type, jvv value)
{
    char *name;
    if (!jv_type(type)) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM storage type");
    if (!c->emitting) return true;
    /* JVMS ireturn, putfield and putstatic retain the low bit for boolean.
     * Calls separately require canonical values because Java cannot express
     * a noncanonical int in a boolean parameter slot. */
    if (type.kind == XXDECOMPILER_TYPE_BOOL) xdc_printf(c->body, "((%s & 1) != 0)", value.name);
    else {
        name = xdc_type_name(type, XXDECOMPILER_JAVA);
        if (!name) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate Java type name");
        xdc_printf(c->body, "((%s)%s)", name, value.name);
        free(name);
    }
    return jv_buffers(c);
}
static bool jv_resolve(jvc *c, xxdecompiler_symbol_kind kind, xxdecompiler_symbol *symbol)
{
    memset(symbol, 0, sizeof(*symbol));
    if (!c->method->resolve || !c->method->resolve(c->method->resolve_context, kind, (uint32_t)c->instructions[c->current].decoded.operands[0].value, symbol))
        return jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM constant-pool reference cannot be resolved");
    if (symbol->flags & XXDECOMPILER_METHOD_UNSUPPORTED) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM member signature");
    return true;
}
static char *jv_owner(jvc *c, const char *name)
{
    xxdecompiler_type type = {XXDECOMPILER_TYPE_OBJECT, name};
    char *value;
    if (!name || !*name) {
        jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM member has no declaring class");
        return NULL;
    }
    value = xdc_type_name(type, XXDECOMPILER_JAVA);
    if (!value) jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate Java owner name");
    return value;
}
static bool jv_target(jvc *c, int64_t offset, size_t *target)
{
    if (offset < 0 || (uint64_t)offset >= c->method->code_size || c->map[(size_t)offset] == UINT32_MAX)
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM branch target is not an instruction boundary");
    *target = c->map[(size_t)offset];
    return true;
}
static bool jv_enqueue(jvc *c, size_t block)
{
    if (c->blocks[block].queued) return true;
    if (c->queued == c->block_count) return jv_error(c, XXDECOMPILER_LIMIT_REACHED, "JVM work queue overflow");
    c->queue[c->tail] = block;
    c->tail = (c->tail + 1) % c->block_count;
    ++c->queued;
    c->blocks[block].queued = true;
    return true;
}
static bool jv_merge(jvc *c, size_t target)
{
    jvb *b = &c->blocks[target];
    size_t i;
    bool changed = false;
    if (!b->reached) {
        size_t cells = c->depth + c->method->local_count;
        if (cells > 2097152u - c->state_cells) return jv_error(c, XXDECOMPILER_LIMIT_REACHED, "JVM control-flow state limit exceeded");
        b->stack = (jvk *)malloc((c->depth ? c->depth : 1) * sizeof(*b->stack));
        b->locals = (jvk *)malloc((c->method->local_count ? c->method->local_count : 1) * sizeof(*b->locals));
        if (!b->stack || !b->locals) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM block state");
        b->reached = true;
        b->depth = c->depth;
        c->state_cells += cells;
        for (i = 0; i < c->depth; ++i) b->stack[i] = c->stack[i].kind;
        memcpy(b->locals, c->locals, c->method->local_count * sizeof(*b->locals));
        return jv_enqueue(c, target);
    }
    if (b->depth != c->depth) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM stack heights differ at a control-flow merge");
    for (i = 0; i < c->depth; ++i)
        if (b->stack[i] != c->stack[i].kind) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM stack types differ at a control-flow merge");
    for (i = 0; i < c->method->local_count; ++i)
        if (b->locals[i] != c->locals[i] && b->locals[i] != JV_NONE) {
            b->locals[i] = JV_NONE;
            changed = true;
        }
    for (i = 0; i < c->method->local_count; ++i) {
        if (b->locals[i] == JV_TOP && (!i || jv_width(b->locals[i - 1]) != 2)) {
            b->locals[i] = JV_NONE;
            changed = true;
        } else if (jv_width(b->locals[i]) == 2 && (i + 1 == c->method->local_count || b->locals[i + 1] != JV_TOP)) {
            b->locals[i] = JV_NONE;
            changed = true;
        }
    }
    return !changed || jv_enqueue(c, target);
}
static bool jv_edge(jvc *c, size_t instruction, const char *indent)
{
    size_t target = c->instructions[instruction].block, i;
    if (!c->emitting) return jv_merge(c, target);
    for (i = 0; i < c->depth; ++i) xdc_printf(c->body, "%s__xdc_b%zu_s%zu = %s;\n", indent, target, i, c->stack[i].name);
    xdc_printf(c->body, "%s__xdc_state = %zu;\n%scontinue __xdc_flow;\n", indent, target, indent);
    return jv_buffers(c);
}
static bool jv_next(jvc *c, size_t instruction, const char *indent)
{
    if (instruction >= c->instruction_count) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM execution falls past the method body");
    return jv_edge(c, instruction, indent);
}
static bool jv_load(jvc *c, size_t slot, jvk kind)
{
    jvv value;
    unsigned width = jv_width(kind);
    if (slot >= c->method->local_count || width > c->method->local_count - slot) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM local load index out of range");
    if (c->emitting && (c->locals[slot] != kind || (width == 2 && c->locals[slot + 1] != JV_TOP)))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM local is uninitialized or has an incompatible type");
    if (c->locals[slot] != JV_NONE && c->locals[slot] != kind) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM local load type mismatch");
    if (!jv_begin(c, kind, &value)) return false;
    if (c->emitting) {
        c->local_used[slot] |= (uint8_t)(1u << kind);
        xdc_printf(c->body, "__xdc_l%zu_%u", slot, (unsigned)kind);
    }
    return jv_end(c, value);
}
static bool jv_store(jvc *c, size_t slot, jvk kind)
{
    jvv value;
    unsigned width = jv_width(kind);
    if (slot >= c->method->local_count || width > c->method->local_count - slot) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM local store index out of range");
    if (!jv_pop(c, &value) || !jv_expect(c, value, kind)) return false;
    if (slot && c->locals[slot] == JV_TOP) c->locals[slot - 1] = JV_NONE;
    if (slot + 1 < c->method->local_count && (jv_width(c->locals[slot]) == 2 || c->locals[slot + 1] == JV_TOP)) c->locals[slot + 1] = JV_NONE;
    if (width == 2 && jv_width(c->locals[slot + 1]) == 2 && slot + 2 < c->method->local_count) c->locals[slot + 2] = JV_NONE;
    c->locals[slot] = kind;
    if (width == 2) c->locals[slot + 1] = JV_TOP;
    if (c->emitting) {
        c->local_used[slot] |= (uint8_t)(1u << kind);
        xdc_printf(c->body, "            __xdc_l%zu_%u = %s;\n", slot, (unsigned)kind, value.name);
    }
    return jv_buffers(c);
}
static bool jv_stack_operation(jvc *c, uint32_t op)
{
    jvv a, b, d, e;
    if (!jv_pop(c, &a)) return false;
    if (op == 0x57) return jv_width(a.kind) == 1 ? true : jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM pop requires a category-1 value");
    if (op == 0x58) {
        if (jv_width(a.kind) == 2) return true;
        return jv_pop(c, &b) && (jv_width(b.kind) == 1 ? true : jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM pop2 operands"));
    }
    if (op == 0x59) {
        if (jv_width(a.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM dup requires a category-1 value");
        return jv_push(c, a) && jv_push(c, a);
    }
    if (op == 0x5c && jv_width(a.kind) == 2) return jv_push(c, a) && jv_push(c, a);
    if (!jv_pop(c, &b)) return false;
    if (op == 0x5f) {
        if (jv_width(a.kind) != 1 || jv_width(b.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM swap operands");
        return jv_push(c, a) && jv_push(c, b);
    }
    if (op == 0x5a) {
        if (jv_width(a.kind) != 1 || jv_width(b.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup_x1 operands");
        return jv_push(c, a) && jv_push(c, b) && jv_push(c, a);
    }
    if (op == 0x5b) {
        if (jv_width(a.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup_x2 operands");
        if (jv_width(b.kind) == 2) return jv_push(c, a) && jv_push(c, b) && jv_push(c, a);
        if (!jv_pop(c, &d) || jv_width(d.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup_x2 operands");
        return jv_push(c, a) && jv_push(c, d) && jv_push(c, b) && jv_push(c, a);
    }
    if (op == 0x5c) {
        if (jv_width(a.kind) != 1 || jv_width(b.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup2 operands");
        return jv_push(c, b) && jv_push(c, a) && jv_push(c, b) && jv_push(c, a);
    }
    if (op == 0x5d) {
        if (jv_width(a.kind) == 2) {
            if (jv_width(b.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup2_x1 operands");
            return jv_push(c, a) && jv_push(c, b) && jv_push(c, a);
        }
        if (jv_width(b.kind) != 1 || !jv_pop(c, &d) || jv_width(d.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup2_x1 operands");
        return jv_push(c, b) && jv_push(c, a) && jv_push(c, d) && jv_push(c, b) && jv_push(c, a);
    }
    if (op == 0x5e) {
        if (jv_width(a.kind) == 2) {
            if (jv_width(b.kind) == 2) return jv_push(c, a) && jv_push(c, b) && jv_push(c, a);
            if (!jv_pop(c, &d) || jv_width(d.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup2_x2 operands");
            return jv_push(c, a) && jv_push(c, d) && jv_push(c, b) && jv_push(c, a);
        }
        if (jv_width(b.kind) != 1 || !jv_pop(c, &d)) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup2_x2 operands");
        if (jv_width(d.kind) == 2) return jv_push(c, b) && jv_push(c, a) && jv_push(c, d) && jv_push(c, b) && jv_push(c, a);
        if (!jv_pop(c, &e) || jv_width(e.kind) != 1) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM dup2_x2 operands");
        return jv_push(c, b) && jv_push(c, a) && jv_push(c, e) && jv_push(c, d) && jv_push(c, b) && jv_push(c, a);
    }
    return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM stack permutation");
}
static bool jv_constant(jvc *c, uint32_t op)
{
    jvv value;
    xxdecompiler_symbol symbol = {0};
    jvk kind;
    uint64_t bits;
    if (op == 0x01) {
        if (!jv_begin(c, JV_O, &value)) return false;
        if (c->emitting) xdc_append(c->body, "null");
        return jv_end(c, value);
    }
    if (op >= 0x12 && op <= 0x14) {
        if (!jv_resolve(c, XXDECOMPILER_SYMBOL_CONSTANT, &symbol)) return false;
        kind = jv_type(symbol.type);
        bits = symbol.value_bits;
        if ((op == 0x14) != (kind == JV_L || kind == JV_D)) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM ldc category differs from constant type");
    } else {
        const xxbyte_operand *operand = &c->instructions[c->current].decoded.operands[0];
        bits = (uint64_t)operand->value;
        kind = operand->type == XXBYTE_OPERAND_FLOAT ? (operand->size == 8 ? JV_D : JV_F) : (op == 0x09 || op == 0x0a ? JV_L : JV_I);
    }
    if (!kind) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM constant type");
    if (!jv_begin(c, kind, &value)) return false;
    value.boolean = kind == JV_I && (bits == 0 || bits == 1);
    if (c->emitting) {
        if (kind == JV_I) xdc_printf(c->body, "0x%08" PRIx32, (uint32_t)bits);
        else if (kind == JV_L) xdc_printf(c->body, "0x%016" PRIx64 "L", bits);
        else if (kind == JV_F) xdc_printf(c->body, "Float.intBitsToFloat(0x%08" PRIx32 ")", (uint32_t)bits);
        else if (kind == JV_D) xdc_printf(c->body, "Double.longBitsToDouble(0x%016" PRIx64 "L)", bits);
        else if (symbol.type.kind == XXDECOMPILER_TYPE_STRING) {
            char *literal = xdc_string_literal(symbol.text, symbol.text_size, XXDECOMPILER_JAVA);
            if (!literal) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM string is not representable in Java");
            xdc_append(c->body, literal);
            free(literal);
        } else if (symbol.type.kind == XXDECOMPILER_TYPE_OBJECT && !symbol.type.name) xdc_append(c->body, "null");
        else return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM reference constant");
    }
    return jv_end(c, value);
}
static bool jv_arithmetic(jvc *c, uint32_t op)
{
    jvv a, b, value;
    jvk kind;
    const char *text = NULL;
    if (op >= 0x74 && op <= 0x77) {
        kind = (jvk)(JV_I + op - 0x74);
        if (!jv_pop(c, &a) || !jv_expect(c, a, kind) || !jv_begin(c, kind, &value)) return false;
        if (c->emitting) xdc_printf(c->body, "-%s", a.name);
        return jv_end(c, value);
    }
    if (op >= 0x60 && op <= 0x73) {
        static const char *const operators[] = {"+", "-", "*", "/", "%"};
        kind = (jvk)(JV_I + ((op - 0x60) & 3u));
        text = operators[(op - 0x60) / 4];
        if (!jv_pop(c, &b) || !jv_pop(c, &a) || !jv_expect(c, a, kind) || !jv_expect(c, b, kind) || !jv_begin(c, kind, &value)) return false;
    } else {
        kind = (op & 1u) ? JV_L : JV_I;
        if (op <= 0x7d) {
            text = op <= 0x79 ? "<<" : op <= 0x7b ? ">>" : ">>>";
            if (!jv_pop(c, &b) || !jv_pop(c, &a) || !jv_expect(c, a, kind) || !jv_expect(c, b, JV_I) || !jv_begin(c, kind, &value)) return false;
        } else {
            text = op <= 0x7f ? "&" : op <= 0x81 ? "|" : "^";
            if (!jv_pop(c, &b) || !jv_pop(c, &a) || !jv_expect(c, a, kind) || !jv_expect(c, b, kind) || !jv_begin(c, kind, &value)) return false;
        }
    }
    if (c->emitting) xdc_printf(c->body, "%s %s %s", a.name, text, b.name);
    return jv_end(c, value);
}
static bool jv_conversion(jvc *c, uint32_t op)
{
    static const jvk inputs[] = {JV_I, JV_I, JV_I, JV_L, JV_L, JV_L, JV_F, JV_F, JV_F, JV_D, JV_D, JV_D, JV_I, JV_I, JV_I};
    static const jvk outputs[] = {JV_L, JV_F, JV_D, JV_I, JV_F, JV_D, JV_I, JV_L, JV_D, JV_I, JV_L, JV_F, JV_I, JV_I, JV_I};
    jvv input, value;
    unsigned index = op - 0x85;
    const char *cast;
    if (index >= sizeof(inputs) / sizeof(inputs[0])) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM conversion");
    if (!jv_pop(c, &input) || !jv_expect(c, input, inputs[index]) || !jv_begin(c, outputs[index], &value)) return false;
    cast = op == 0x91 ? "byte" : op == 0x92 ? "char" : op == 0x93 ? "short" : jv_name(outputs[index]);
    if (c->emitting) xdc_printf(c->body, "((%s)%s)", cast, input.name);
    return jv_end(c, value);
}
static bool jv_call(jvc *c, uint32_t op)
{
    xxdecompiler_symbol symbol;
    jvv receiver = {0}, value = {0};
    size_t base, i, words = 1;
    bool is_static = op == 0xb8, has_return;
    char *owner = NULL, *name = NULL;
    if (op == 0xb7) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM invokespecial and constructor dispatch are unsupported");
    if (!jv_resolve(c, XXDECOMPILER_SYMBOL_METHOD, &symbol)) return false;
    if (!symbol.name || !symbol.owner || (symbol.flags & XXDECOMPILER_METHOD_CONSTRUCTOR) || symbol.parameter_count > 255 ||
        (symbol.parameter_count && !symbol.parameters))
        return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM call metadata");
    if ((symbol.flags & XXDECOMPILER_SYMBOL_DISPATCH_KNOWN) && (((symbol.flags & XXDECOMPILER_METHOD_STATIC) != 0) != is_static))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM invocation opcode conflicts with method flags");
    if (symbol.parameter_count + (is_static ? 0u : 1u) > c->depth) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM invocation stack underflow");
    base = c->depth - symbol.parameter_count;
    for (i = 0; i < symbol.parameter_count; ++i) {
        jvk kind = jv_type(symbol.parameters[i]);
        if (!kind) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM invocation argument type");
        if (!jv_expect(c, c->stack[base + i], kind)) return false;
        words += jv_width(kind);
        if (symbol.parameters[i].kind == XXDECOMPILER_TYPE_BOOL && !c->stack[base + i].boolean && c->emitting)
            return jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM boolean invocation argument is not proven canonical");
    }
    if (op == 0xb9 && (uint64_t)c->instructions[c->current].decoded.operands[1].value != words)
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM invokeinterface argument word count is invalid");
    if (!is_static) {
        receiver = c->stack[base - 1];
        if (!jv_expect(c, receiver, JV_O)) return false;
    }
    has_return = symbol.type.kind != XXDECOMPILER_TYPE_VOID;
    if (has_return && !jv_type(symbol.type)) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM invocation return type");
    if (has_return && !jv_begin(c, jv_type(symbol.type), &value)) return false;
    value.boolean = symbol.type.kind == XXDECOMPILER_TYPE_BOOL;
    if (c->emitting) {
        owner = jv_owner(c, symbol.owner);
        name = xdc_identifier(symbol.name, XXDECOMPILER_JAVA);
        if (!owner || !name) {
            free(owner);
            free(name);
            return c->status ? false : jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM invocation name");
        }
        if (!has_return) xdc_append(c->body, "            ");
        if (value.boolean) xdc_append(c->body, "(");
        if (is_static) xdc_printf(c->body, "%s.%s(", owner, name);
        else xdc_printf(c->body, "((%s)%s).%s(", owner, receiver.name, name);
        for (i = 0; i < symbol.parameter_count; ++i) {
            if (i) xdc_append(c->body, ", ");
            if (!jv_storage(c, symbol.parameters[i], c->stack[base + i])) {
                free(owner);
                free(name);
                return false;
            }
        }
        xdc_append(c->body, ")");
        if (value.boolean) xdc_append(c->body, " ? 1 : 0)");
        free(owner);
        free(name);
    }
    for (i = base - (is_static ? 0u : 1u); i < c->depth; ++i) c->words -= jv_width(c->stack[i].kind);
    c->depth = base - (is_static ? 0u : 1u);
    if (has_return) return jv_end(c, value);
    if (c->emitting) xdc_append(c->body, ";\n");
    return jv_buffers(c);
}
static bool jv_field(jvc *c, uint32_t op)
{
    xxdecompiler_symbol symbol;
    jvv receiver = {0}, input = {0}, value = {0};
    bool is_static = op <= 0xb3, store = op == 0xb3 || op == 0xb5;
    char *owner = NULL, *name = NULL;
    jvk kind;
    if (!jv_resolve(c, XXDECOMPILER_SYMBOL_FIELD, &symbol)) return false;
    kind = jv_type(symbol.type);
    if (!kind || !symbol.name) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM field metadata");
    if ((symbol.flags & XXDECOMPILER_SYMBOL_DISPATCH_KNOWN) && (((symbol.flags & XXDECOMPILER_METHOD_STATIC) != 0) != is_static))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM field opcode conflicts with field flags");
    if (store && (!jv_pop(c, &input) || !jv_expect(c, input, kind))) return false;
    if (!is_static && (!jv_pop(c, &receiver) || !jv_expect(c, receiver, JV_O))) return false;
    if (!store && !jv_begin(c, kind, &value)) return false;
    value.boolean = symbol.type.kind == XXDECOMPILER_TYPE_BOOL;
    if (c->emitting) {
        owner = jv_owner(c, symbol.owner);
        name = xdc_identifier(symbol.name, XXDECOMPILER_JAVA);
        if (!owner || !name) {
            free(owner);
            free(name);
            return c->status ? false : jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM field name");
        }
        if (store) xdc_append(c->body, "            ");
        else if (value.boolean) xdc_append(c->body, "(");
        if (is_static) xdc_printf(c->body, "%s.%s", owner, name);
        else xdc_printf(c->body, "((%s)%s).%s", owner, receiver.name, name);
        if (store) {
            xdc_append(c->body, " = ");
            if (!jv_storage(c, symbol.type, input)) {
                free(owner);
                free(name);
                return false;
            }
        } else if (value.boolean) xdc_append(c->body, " ? 1 : 0)");
        free(owner);
        free(name);
    }
    if (!store) return jv_end(c, value);
    if (c->emitting) xdc_append(c->body, ";\n");
    return jv_buffers(c);
}
static bool jv_step(jvc *c, bool *terminal)
{
    const xxbyte_instruction *in = &c->instructions[c->current].decoded;
    uint32_t op = in->opcode;
    size_t slot, target;
    jvv a = {0}, b = {0}, value = {0};
    *terminal = false;
    if ((op >> 8) == 0xc4) op &= 255u;
    if (op == 0) return true;
    if (op <= 0x14) return jv_constant(c, op);
    if ((op >= 0x15 && op <= 0x19) || (op >= 0x1a && op <= 0x2d)) {
        jvk kind;
        if (op <= 0x19) {
            kind = (jvk)(JV_I + op - 0x15);
            slot = (size_t)in->operands[0].value;
        } else {
            kind = (jvk)(JV_I + (op - 0x1a) / 4);
            slot = (op - 0x1a) % 4;
        }
        return jv_load(c, slot, kind);
    }
    if ((op >= 0x36 && op <= 0x3a) || (op >= 0x3b && op <= 0x4e)) {
        jvk kind;
        if (op <= 0x3a) {
            kind = (jvk)(JV_I + op - 0x36);
            slot = (size_t)in->operands[0].value;
        } else {
            kind = (jvk)(JV_I + (op - 0x3b) / 4);
            slot = (op - 0x3b) % 4;
        }
        return jv_store(c, slot, kind);
    }
    if (op >= 0x57 && op <= 0x5f) return jv_stack_operation(c, op);
    if (op >= 0x60 && op <= 0x83) return jv_arithmetic(c, op);
    if (op == 0x84) {
        slot = (size_t)in->operands[0].value;
        if (slot >= c->method->local_count) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM iinc slot out of range");
        if (c->emitting && c->locals[slot] != JV_I) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM iinc requires an initialized int local");
        if (c->locals[slot] != JV_NONE && c->locals[slot] != JV_I) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM iinc local type mismatch");
        if (c->emitting) {
            c->local_used[slot] |= (uint8_t)(1u << JV_I);
            xdc_printf(c->body, "            __xdc_l%zu_%u += %" PRId64 ";\n", slot, (unsigned)JV_I, in->operands[1].value);
        }
        return jv_buffers(c);
    }
    if (op >= 0x85 && op <= 0x93) return jv_conversion(c, op);
    if (op >= 0x94 && op <= 0x98) {
        jvk kind = op == 0x94 ? JV_L : op <= 0x96 ? JV_F : JV_D;
        if (!jv_pop(c, &b) || !jv_pop(c, &a) || !jv_expect(c, a, kind) || !jv_expect(c, b, kind) || !jv_begin(c, JV_I, &value)) return false;
        if (c->emitting) {
            if (kind != JV_L)
                xdc_printf(c->body, "(%s.isNaN(%s) || %s.isNaN(%s)) ? %s : ", kind == JV_F ? "Float" : "Double", a.name, kind == JV_F ? "Float" : "Double", b.name,
                           (op == 0x95 || op == 0x97) ? "-1" : "1");
            xdc_printf(c->body, "(%s > %s ? 1 : (%s == %s ? 0 : -1))", a.name, b.name, a.name, b.name);
        }
        return jv_end(c, value);
    }
    if ((op >= 0x99 && op <= 0xa7) || op == 0xc6 || op == 0xc7 || op == 0xc8) {
        static const char *const compare[] = {"==", "!=", "<", ">=", ">", "<="};
        bool pair = op >= 0x9f && op <= 0xa6;
        unsigned comparison;
        if (!jv_target(c, in->operands[0].value, &target)) return false;
        *terminal = true;
        if (op == 0xa7 || op == 0xc8) return jv_edge(c, target, "            ");
        if (!jv_pop(c, &b)) return false;
        if (pair) {
            if (!jv_pop(c, &a) || !jv_expect(c, a, op >= 0xa5 ? JV_O : JV_I) || !jv_expect(c, b, a.kind)) return false;
            comparison = op >= 0xa5 ? op - 0xa5 : op - 0x9f;
        } else {
            if (!jv_expect(c, b, op >= 0xc6 ? JV_O : JV_I)) return false;
            comparison = op >= 0xc6 ? op - 0xc6 : op - 0x99;
        }
        if (c->emitting) {
            xdc_append(c->body, "            if (");
            if (pair) xdc_printf(c->body, "%s %s %s", a.name, compare[comparison], b.name);
            else xdc_printf(c->body, "%s %s %s", b.name, compare[comparison], op >= 0xc6 ? "null" : "0");
            xdc_append(c->body, ") {\n");
        }
        if (!jv_edge(c, target, "                ")) return false;
        if (c->emitting) xdc_append(c->body, "            }\n");
        return jv_next(c, c->current + 1, "            ");
    }
    if (op == 0xaa || op == 0xab) {
        uint32_t i;
        int64_t previous = INT64_MIN;
        if (!jv_pop(c, &a) || !jv_expect(c, a, JV_I)) return false;
        if (c->emitting) xdc_printf(c->body, "            switch (%s) {\n", a.name);
        for (i = 0; i < in->table_count; ++i) {
            int64_t key, offset;
            if (xxbyte_switch_entry(in, i, &key, &offset) != XXBYTE_STATUS_OK || !jv_target(c, offset, &target))
                return c->status ? false : jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM switch entry");
            if (key <= previous) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM switch keys are not strictly increasing");
            previous = key;
            if (c->emitting) xdc_printf(c->body, "                case %" PRId64 ":\n", key);
            if (!jv_edge(c, target, "                    ")) return false;
        }
        if (c->emitting) xdc_append(c->body, "                default:\n");
        if (!jv_target(c, in->operands[0].value, &target) || !jv_edge(c, target, "                    ")) return false;
        if (c->emitting) xdc_append(c->body, "            }\n");
        *terminal = true;
        return true;
    }
    if (op >= 0xac && op <= 0xb1) {
        jvk expected = op == 0xb1 ? JV_NONE : (jvk)(JV_I + op - 0xac);
        if (expected != jv_type(c->method->return_type) || (op == 0xb1 && c->method->return_type.kind != XXDECOMPILER_TYPE_VOID))
            return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM return opcode conflicts with signature");
        if (op == 0xb1) {
            if (c->emitting) xdc_append(c->body, "            return;\n");
        } else {
            if (!jv_pop(c, &a) || !jv_expect(c, a, expected)) return false;
            if (c->emitting) {
                xdc_append(c->body, "            return ");
                if (!jv_storage(c, c->method->return_type, a)) return false;
                xdc_append(c->body, ";\n");
            }
        }
        *terminal = true;
        return jv_buffers(c);
    }
    if (op >= 0xb2 && op <= 0xb5) return jv_field(c, op);
    if (op >= 0xb6 && op <= 0xb9) return jv_call(c, op);
    return jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM instruction is outside the supported Java lowering subset");
}
static bool jv_decode(jvc *c)
{
    size_t i, offset = 0, capacity = c->method->code_size < c->options->max_instructions ? c->method->code_size : c->options->max_instructions;
    if (c->method->code_size > 65535 || !capacity) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM Code length must be between 1 and 65535");
    c->instructions = (jvi *)calloc(capacity, sizeof(*c->instructions));
    c->map = (uint32_t *)malloc(c->method->code_size * sizeof(*c->map));
    if (!c->instructions || !c->map) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM instruction map");
    memset(c->map, 0xff, c->method->code_size * sizeof(*c->map));
    while (offset < c->method->code_size) {
        jvi *in;
        c->pc = (uint32_t)offset;
        if (c->instruction_count == capacity) return jv_error(c, XXDECOMPILER_LIMIT_REACHED, "JVM instruction count limit exceeded");
        in = &c->instructions[c->instruction_count];
        if (xxbyte_decode_ex(XXBYTE_FAMILY_JAVA, c->method->mode, c->method->decode_context, c->method->code + offset, c->method->code_size - offset, offset,
                             &in->decoded) != XXBYTE_STATUS_OK ||
            !in->decoded.size)
            return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Malformed or truncated JVM instruction");
        c->map[offset] = (uint32_t)c->instruction_count++;
        offset += in->decoded.size;
    }
    c->instructions[0].leader = true;
    for (i = 0; i < c->instruction_count; ++i) {
        const xxbyte_instruction *in = &c->instructions[i].decoded;
        uint32_t op = in->opcode;
        size_t target;
        c->pc = (uint32_t)in->address;
        if ((op >= 0x99 && op <= 0xa8) || op == 0xc6 || op == 0xc7 || op == 0xc8 || op == 0xc9) {
            if (!jv_target(c, in->operands[0].value, &target)) return false;
            c->instructions[target].leader = true;
            if (i + 1 < c->instruction_count) c->instructions[i + 1].leader = true;
        } else if (op == 0xaa || op == 0xab) {
            uint32_t j;
            int64_t previous = INT64_MIN;
            if (!jv_target(c, in->operands[0].value, &target)) return false;
            c->instructions[target].leader = true;
            for (j = 0; j < in->table_count; ++j) {
                int64_t key, destination;
                if (xxbyte_switch_entry(in, j, &key, &destination) != XXBYTE_STATUS_OK || !jv_target(c, destination, &target))
                    return c->status ? false : jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Malformed JVM switch table");
                if (key <= previous) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM switch keys are not strictly increasing");
                previous = key;
                c->instructions[target].leader = true;
            }
            if (i + 1 < c->instruction_count) c->instructions[i + 1].leader = true;
        } else if (((op >= 0xac && op <= 0xb1) || op == 0xbf || op == 0xa9 || op == 0xc4a9) && i + 1 < c->instruction_count) c->instructions[i + 1].leader = true;
    }
    for (i = 0; i < c->instruction_count; ++i)
        if (c->instructions[i].leader) ++c->block_count;
    if (c->block_count > c->options->max_blocks) return jv_error(c, XXDECOMPILER_LIMIT_REACHED, "JVM basic block limit exceeded");
    c->blocks = (jvb *)calloc(c->block_count, sizeof(*c->blocks));
    c->queue = (size_t *)malloc(c->block_count * sizeof(*c->queue));
    c->stack = (jvv *)calloc(c->method->max_stack ? c->method->max_stack : 1, sizeof(*c->stack));
    c->locals = (jvk *)calloc(c->method->local_count ? c->method->local_count : 1, sizeof(*c->locals));
    c->local_used = (uint8_t *)calloc(c->method->local_count ? c->method->local_count : 1, 1);
    if (!c->blocks || !c->queue || !c->stack || !c->locals || !c->local_used) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM control-flow state");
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
static bool jv_initial(jvc *c)
{
    size_t slot = 0, i;
    if (!(c->method->flags & XXDECOMPILER_METHOD_STATIC)) {
        if (!c->method->local_count) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM instance method has no this slot");
        c->locals[slot++] = JV_O;
    }
    for (i = 0; i < c->method->parameter_count; ++i) {
        jvk kind = jv_type(c->method->parameters[i].type);
        unsigned width = jv_width(kind);
        if (!kind) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM parameter type");
        if (slot > c->method->local_count || width > c->method->local_count - slot) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM arguments exceed max_locals");
        c->locals[slot] = kind;
        if (width == 2) c->locals[slot + 1] = JV_TOP;
        slot += width;
    }
    if (slot > 255) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM argument word count exceeds descriptor limit");
    return true;
}
static bool jv_block(jvc *c, size_t index)
{
    jvb *block = &c->blocks[index];
    size_t i;
    bool terminal = false;
    c->depth = block->depth;
    c->words = 0;
    memcpy(c->locals, block->locals, c->method->local_count * sizeof(*c->locals));
    c->body = c->emitting ? &block->body : NULL;
    if (c->emitting) xdc_printf(c->body, "        case %zu: {\n", index);
    for (i = 0; i < block->depth; ++i) {
        jvv *value = &c->stack[i];
        memset(value, 0, sizeof(*value));
        value->kind = block->stack[i];
        c->words += jv_width(value->kind);
        (void)snprintf(value->name, sizeof(value->name), "__xdc_v%zu_s%zu", index, i);
        if (c->emitting) {
            xdc_printf(&c->declarations, "    %s __xdc_b%zu_s%zu = %s;\n    %s %s = %s;\n", jv_name(value->kind), index, i, value->kind == JV_O ? "null" : "0",
                       jv_name(value->kind), value->name, value->kind == JV_O ? "null" : "0");
            xdc_printf(c->body, "            %s = __xdc_b%zu_s%zu;\n", value->name, index, i);
        }
    }
    for (i = block->first; i < block->end; ++i) {
        c->current = i;
        c->pc = (uint32_t)c->instructions[i].decoded.address;
        if (++c->steps > c->options->max_instructions * 128u) return jv_error(c, XXDECOMPILER_LIMIT_REACHED, "JVM analysis work limit exceeded");
        if (!jv_step(c, &terminal)) return false;
        if (terminal && i + 1 != block->end) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM terminator occurs inside a basic block");
    }
    if (!terminal && !jv_next(c, block->end, "            ")) return false;
    if (c->emitting) {
        xdc_append(c->body, "        }\n");
        if (!jv_buffers(c)) return false;
        c->body_bytes += c->body->size;
        c->body = NULL;
    }
    return true;
}
xxdecompiler_status xdc_decompile_jvm(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    jvc c;
    xdc_buffer output;
    size_t i, slot;
    memset(&c, 0, sizeof(c));
    c.method = method;
    c.options = options;
    c.result = result;
    xdc_buffer_init(&c.declarations, options->max_output_bytes);
    xdc_buffer_init(&output, options->max_output_bytes);
    if (method->local_count > 65535) {
        jv_error(&c, XXDECOMPILER_INVALID_IMAGE, "JVM max_locals exceeds u16 range");
        goto done;
    }
    if (!jv_decode(&c) || !jv_initial(&c) || !jv_merge(&c, 0)) goto done;
    while (c.queued) {
        size_t index = c.queue[c.head];
        c.head = (c.head + 1) % c.block_count;
        --c.queued;
        c.blocks[index].queued = false;
        if (!jv_block(&c, index)) goto done;
    }
    c.emitting = true;
    for (i = 0; i < c.block_count; ++i)
        if (c.blocks[i].reached && !jv_block(&c, i)) goto done;
    if (!xdc_method_declaration(&output, method)) {
        jv_error(&c, output.status, "Cannot emit Java method declaration");
        goto done;
    }
    xdc_append(&output, " throws Throwable\n{\n");
    for (i = 0; i < method->local_count; ++i) {
        unsigned kind;
        for (kind = JV_I; kind <= JV_O; ++kind)
            if (c.local_used[i] & (1u << kind)) xdc_printf(&output, "    %s __xdc_l%zu_%u = %s;\n", jv_name((jvk)kind), i, kind, kind == JV_O ? "null" : "0");
    }
    xdc_append_n(&output, c.declarations.data, c.declarations.size);
    slot = 0;
    if (!(method->flags & XXDECOMPILER_METHOD_STATIC)) {
        if (c.local_used[0] & (1u << JV_O)) xdc_printf(&output, "    __xdc_l0_%u = this;\n", (unsigned)JV_O);
        ++slot;
    }
    for (i = 0; i < method->parameter_count; ++i) {
        jvk kind = jv_type(method->parameters[i].type);
        if (c.local_used[slot] & (1u << kind)) {
            xdc_printf(&output, "    __xdc_l%zu_%u = ", slot, (unsigned)kind);
            if (method->parameters[i].type.kind == XXDECOMPILER_TYPE_BOOL) xdc_printf(&output, "arg%zu ? 1 : 0", i);
            else xdc_printf(&output, "arg%zu", i);
            xdc_append(&output, ";\n");
        }
        slot += jv_width(kind);
    }
    xdc_append(&output, "    int __xdc_state = 0;\n    __xdc_flow: while (true) {\n        switch (__xdc_state) {\n");
    for (i = 0; i < c.block_count; ++i)
        if (c.blocks[i].reached) xdc_append_n(&output, c.blocks[i].body.data, c.blocks[i].body.size);
    xdc_append(&output, "        default: throw new IllegalStateException(\"invalid bytecode state\");\n        }\n    }\n}\n");
    if (output.status) {
        jv_error(&c, output.status, "JVM source output limit exceeded");
        goto done;
    }
    result->source = output.data;
    result->source_size = output.size;
    result->status = XXDECOMPILER_OK;
    result->diagnostic[0] = 0;
    result->byte_offset = 0;
    output.data = NULL;
done:
    if (c.blocks)
        for (i = 0; i < c.block_count; ++i) {
            free(c.blocks[i].stack);
            free(c.blocks[i].locals);
            xdc_buffer_free(&c.blocks[i].body);
        }
    free(c.blocks);
    free(c.instructions);
    free(c.map);
    free(c.stack);
    free(c.locals);
    free(c.local_used);
    free(c.queue);
    xdc_buffer_free(&c.declarations);
    xdc_buffer_free(&output);
    return c.status;
}
