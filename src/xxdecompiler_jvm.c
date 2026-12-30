/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include "xxdecompiler_java_flow.h"
#include "xxdecompiler_java_handlers.h"
#include "xxdecompiler_jvm_dynamic.h"
#include "xxdecompiler_java_initializer.h"
#include <xxbyte/xxbyte_java.h>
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
    const struct jvi *allocation; /* Uninitialized reference identified by its NEW. */
} jvv;
typedef struct jvi {
    xxbyte_instruction decoded;
    size_t block;
    bool leader;
    const char *allocated_type;
} jvi;
typedef struct jvb {
    size_t first, end, depth;
    struct jv_slot {
        jvk kind;
        const jvi *allocation;
    } *stack;
    jvk *locals;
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
    bool emitting, this_reassigned, lambda_body;
    const char *prefix;
    uint8_t argument[256]; /* Unmodified, full-width primitive parameter slots, one-based. */
    java_block *flow;
    java_handlers handlers;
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
    if (value.allocation) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Use of an uninitialized JVM reference");
    return value.kind == kind ? true : jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM operand type mismatch");
}
static bool jv_begin(jvc *c, jvk kind, jvv *value)
{
    memset(value, 0, sizeof(*value));
    value->kind = kind;
    (void)snprintf(value->name, sizeof(value->name), "%st%zu", c->prefix, c->current);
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
    if (!offset && (c->method->flags & XXDECOMPILER_METHOD_CONSTRUCTOR) && !java_static_block(c->method))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM branch re-enters constructor invocation");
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
        b->stack = (struct jv_slot *)malloc((c->depth ? c->depth : 1) * sizeof(*b->stack));
        b->locals = (jvk *)malloc((c->method->local_count ? c->method->local_count : 1) * sizeof(*b->locals));
        if (!b->stack || !b->locals) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM block state");
        b->reached = true;
        b->depth = c->depth;
        c->state_cells += cells;
        for (i = 0; i < c->depth; ++i) b->stack[i] = (struct jv_slot){c->stack[i].kind, c->stack[i].allocation};
        memcpy(b->locals, c->locals, c->method->local_count * sizeof(*b->locals));
        return jv_enqueue(c, target);
    }
    if (b->depth != c->depth) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM stack heights differ at a control-flow merge");
    for (i = 0; i < c->depth; ++i)
        if (b->stack[i].kind != c->stack[i].kind || b->stack[i].allocation != c->stack[i].allocation)
            return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM stack types differ at a control-flow merge");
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
    for (i = 0; i < c->depth; ++i)
        if (!c->stack[i].allocation) xdc_printf(c->body, "%s%sb%zu_s%zu = %s;\n", indent, c->prefix, target, i, c->stack[i].name);
    if (!c->flow) xdc_printf(c->body, "%s%sstate = %zu;\n%scontinue %sflow;\n", indent, c->prefix, target, indent, c->prefix);
    return jv_buffers(c);
}
static bool jv_next(jvc *c, size_t instruction, const char *indent)
{
    if (instruction >= c->instruction_count) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM execution falls past the method body");
    return jv_edge(c, instruction, indent);
}
/* A primitive loaded immediately before its consumer needs no snapshot.
 * For a binary operation the other operand can also be one simple load.
 * Do not pass an increment, store, call or stack manipulation. */
static bool jv_immediate_operand(const jvc *c, bool literal)
{
    size_t i = c->current + 1, end = c->blocks[c->instructions[c->current].block].end;
    if (i >= end) return false;
    uint32_t op = c->instructions[i].decoded.opcode;
    if ((op >= 0x36 && op <= 0x4a) || (op >= 0xac && op <= 0xaf)) return true;
    if (!literal && op >= 0x99 && op <= 0xa4) return true;
    if ((op >= 0x02 && op <= 0x08) || op == 0x10 || op == 0x11 || (op >= 0x15 && op <= 0x2d)) {
        if (++i >= end) return false;
        op = c->instructions[i].decoded.opcode;
    }
    return (!literal && op >= 0x9f && op <= 0xa4) || (op >= 0x60 && op <= 0x73) || (op >= 0x78 && op <= 0x83);
}
static bool jv_load(jvc *c, size_t slot, jvk kind)
{
    jvv value;
    unsigned width = jv_width(kind);
    if (slot >= c->method->local_count || width > c->method->local_count - slot) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM local load index out of range");
    if (c->emitting && (c->locals[slot] != kind || (width == 2 && c->locals[slot + 1] != JV_TOP)))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM local is uninitialized or has an incompatible type");
    if (c->locals[slot] != JV_NONE && c->locals[slot] != kind) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM local load type mismatch");
    if (!slot && kind == JV_O && c->emitting && !c->this_reassigned && (c->method->flags & XXDECOMPILER_METHOD_CONSTRUCTOR) && !java_static_block(c->method))
        return jv_push(c, (jvv){.kind = JV_O, .name = "this"});
    if (c->emitting && c->flow) {
        jvv direct = {.kind = kind};
        if (slot < sizeof(c->argument) && c->argument[slot]) {
            (void)snprintf(direct.name, sizeof(direct.name), "%sarg%u", c->lambda_body ? c->prefix : "", c->argument[slot] - 1u);
            return jv_push(c, direct);
        }
        if (kind == JV_I && jv_immediate_operand(c, false)) {
            c->local_used[slot] |= (uint8_t)(1u << kind);
            (void)snprintf(direct.name, sizeof(direct.name), "%sl%zu_%u", c->prefix, slot, (unsigned)kind);
            return jv_push(c, direct);
        }
    }
    if (!jv_begin(c, kind, &value)) return false;
    if (c->emitting) {
        c->local_used[slot] |= (uint8_t)(1u << kind);
        xdc_printf(c->body, "%sl%zu_%u", c->prefix, slot, (unsigned)kind);
    }
    return jv_end(c, value);
}
static bool jv_store(jvc *c, size_t slot, jvk kind)
{
    jvv value;
    unsigned width = jv_width(kind);
    if (slot >= c->method->local_count || width > c->method->local_count - slot) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM local store index out of range");
    if (!jv_pop(c, &value) || !jv_expect(c, value, kind)) return false;
    if (!slot) c->this_reassigned = true;
    if (slot < sizeof(c->argument)) c->argument[slot] = 0;
    if (slot && c->locals[slot] == JV_TOP) c->locals[slot - 1] = JV_NONE;
    if (slot + 1 < c->method->local_count && (jv_width(c->locals[slot]) == 2 || c->locals[slot + 1] == JV_TOP)) c->locals[slot + 1] = JV_NONE;
    if (width == 2 && jv_width(c->locals[slot + 1]) == 2 && slot + 2 < c->method->local_count) c->locals[slot + 2] = JV_NONE;
    c->locals[slot] = kind;
    if (width == 2) c->locals[slot + 1] = JV_TOP;
    if (c->emitting) {
        c->local_used[slot] |= (uint8_t)(1u << kind);
        xdc_printf(c->body, "            %sl%zu_%u = %s;\n", c->prefix, slot, (unsigned)kind, value.name);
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
static bool jv_literal(jvc *c, jvk kind, uint64_t bits, xxdecompiler_symbol symbol)
{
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
    else if (symbol.type.name && (symbol.type.kind == XXDECOMPILER_TYPE_OBJECT || symbol.type.kind == XXDECOMPILER_TYPE_ARRAY)) {
        char *name = xdc_type_name(symbol.type, XXDECOMPILER_JAVA);
        if (!name) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate Java literal type name");
        xdc_printf(c->body, "%s.class", name);
        free(name);
    } else return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM reference constant");
    return jv_buffers(c);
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
    if (c->flow && kind == JV_I && jv_immediate_operand(c, true)) {
        jvv direct = {.kind = JV_I};
        (void)snprintf(direct.name, sizeof(direct.name), "%" PRId32, (int32_t)bits);
        return jv_push(c, direct);
    }
    if (!jv_begin(c, kind, &value)) return false;
    value.boolean = kind == JV_I && (bits == 0 || bits == 1);
    if (c->emitting && !jv_literal(c, kind, bits, symbol)) return false;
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
        if (!jv_pop(c, &b) || !jv_pop(c, &a) || !jv_expect(c, a, kind) || !jv_expect(c, b, kind)) return false;
    } else {
        kind = (op & 1u) ? JV_L : JV_I;
        if (op <= 0x7d) {
            text = op <= 0x79 ? "<<" : op <= 0x7b ? ">>" : ">>>";
            if (!jv_pop(c, &b) || !jv_pop(c, &a) || !jv_expect(c, a, kind) || !jv_expect(c, b, JV_I)) return false;
        } else {
            text = op <= 0x7f ? "&" : op <= 0x81 ? "|" : "^";
            if (!jv_pop(c, &b) || !jv_pop(c, &a) || !jv_expect(c, a, kind) || !jv_expect(c, b, kind)) return false;
        }
    }
    /* The operator is the complete RHS of a store or return. Preserve
     * the storage conversion for narrow and boolean return types. */
    if (c->flow && c->current + 1 < c->blocks[c->instructions[c->current].block].end) {
        const uint32_t next = c->instructions[c->current + 1].decoded.opcode;
        const bool returns = next == 0xacu + (unsigned)(kind - JV_I) && (kind != JV_I || c->method->return_type.kind == XXDECOMPILER_TYPE_I4);
        const bool stores = (next >= 0x36 && next <= 0x39) || (next >= 0x3b && next <= 0x4a);
        if (stores || returns) {
            value = (jvv){.kind = kind};
            int size = snprintf(value.name, sizeof(value.name), "%s %s %s", a.name, text, b.name);
            if (size > 0 && (size_t)size < sizeof(value.name)) return jv_push(c, value);
        }
    }
    if (!jv_begin(c, kind, &value)) return false;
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
    if (!jv_resolve(c, XXDECOMPILER_SYMBOL_METHOD, &symbol)) return false;
    const bool initialize = op == 0xb7 && symbol.name && !strcmp(symbol.name, "<init>") && symbol.type.kind == XXDECOMPILER_TYPE_VOID;
    if (op == 0xb7 && !initialize) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM invokespecial dispatch");
    if (!symbol.name || !symbol.owner || (!initialize && (symbol.flags & XXDECOMPILER_METHOD_CONSTRUCTOR)) || symbol.parameter_count > 255 ||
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
        if (initialize) {
            if (!receiver.allocation || strcmp(receiver.allocation->allocated_type, symbol.owner))
                return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM constructor does not match allocation");
            if (!jv_begin(c, JV_O, &value)) return false;
        } else if (!jv_expect(c, receiver, JV_O)) return false;
    }
    has_return = symbol.type.kind != XXDECOMPILER_TYPE_VOID;
    if (has_return && !jv_type(symbol.type)) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM invocation return type");
    if (has_return && !jv_begin(c, jv_type(symbol.type), &value)) return false;
    value.boolean = symbol.type.kind == XXDECOMPILER_TYPE_BOOL;
    if (c->emitting) {
        owner = jv_owner(c, symbol.owner);
        if (!initialize) name = xdc_identifier(symbol.name, XXDECOMPILER_JAVA);
        if (!owner || (!initialize && !name)) {
            free(owner);
            free(name);
            return c->status ? false : jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM invocation name");
        }
        if (!has_return && !initialize) xdc_append(c->body, "            ");
        if (value.boolean) xdc_append(c->body, "(");
        if (initialize) xdc_printf(c->body, "new %s(", owner);
        else if (is_static) xdc_printf(c->body, "%s.%s(", owner, name);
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
    /* A constructor consumes the receiver but changes every outstanding
     * duplicate of this exact NEW into the same usable reference. */
    if (initialize) {
        for (i = 0; i < c->depth; ++i)
            if (c->stack[i].allocation == receiver.allocation) c->stack[i] = value;
    }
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
        if (store && is_static && java_static_block(c->method) && !strcmp(symbol.owner, c->method->owner)) xdc_append(c->body, name);
        else if (is_static) xdc_printf(c->body, "%s.%s", owner, name);
        else if (!strcmp(receiver.name, "this") && !strcmp(symbol.owner, c->method->owner)) xdc_printf(c->body, "this.%s", name);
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
static bool jv_new_array(jvc *c, uint32_t op)
{
    const xxbyte_instruction *in = &c->instructions[c->current].decoded;
    const unsigned dimensions = op == 0xc5 ? (unsigned)in->operands[1].value : 1;
    jvv length, result;
    if (!dimensions || dimensions > 255) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM array dimensions");
    for (unsigned i = 0; i < dimensions; ++i)
        if (!jv_pop(c, &length) || !jv_expect(c, length, JV_I)) return false;
    if (!jv_begin(c, JV_O, &result)) return false;
    if (op == 0xbc) {
        const char *name = xxbyte_java_array_type_name((uint32_t)in->operands[0].value);
        if (!name) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM primitive array type");
        if (c->emitting) xdc_printf(c->body, "new %s[%s]", name, length.name);
    } else {
        xxdecompiler_symbol symbol;
        if (!jv_resolve(c, XXDECOMPILER_SYMBOL_TYPE, &symbol)) return false;
        if (jv_type(symbol.type) != JV_O || !symbol.type.name) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM array component");
        char *type = xdc_type_name(symbol.type, XXDECOMPILER_JAVA);
        if (!type) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate Java array type name");
        /* ANEWARRAY adds one dimension. MULTIANEWARRAY names the complete
         * result and can leave the innermost dimensions unallocated. */
        size_t end = strlen(type), rank = op == 0xbd ? 1 : 0;
        while (end >= 2 && type[end - 2] == '[' && type[end - 1] == ']') end -= 2, ++rank;
        type[end] = 0;
        if (!end || dimensions > rank || rank > 255) {
            free(type);
            return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM array rank");
        }
        if (c->emitting) {
            xdc_printf(c->body, "new %s", type);
            /* The popped slots still hold the sizes in evaluation order. */
            for (unsigned i = 0; i < dimensions; ++i) xdc_printf(c->body, "[%s]", c->stack[c->depth + i].name);
            for (size_t i = dimensions; i < rank; ++i) xdc_append(c->body, "[]");
        }
        free(type);
    }
    return jv_end(c, result);
}
static bool jv_array(jvc *c, uint32_t op)
{
    static const jvk kinds[] = {JV_I, JV_L, JV_F, JV_D, JV_O, JV_I, JV_I, JV_I};
    static const char *const types[] = {"int", "long", "float", "double", "Object", "byte", "char", "short"};
    jvv array, index, value;
    if (op == 0xbe) {
        /* Reference temporaries have type Object, including primitive arrays. */
        if (!jv_pop(c, &array) || !jv_expect(c, array, JV_O) || !jv_begin(c, JV_I, &value)) return false;
        if (c->emitting) xdc_printf(c->body, "java.lang.reflect.Array.getLength(%s)", array.name);
        return jv_end(c, value);
    }
    const bool store = op >= 0x4f;
    const unsigned element = op - (store ? 0x4f : 0x2e);
    if (store && (!jv_pop(c, &value) || !jv_expect(c, value, kinds[element]))) return false;
    if (!jv_pop(c, &index) || !jv_expect(c, index, JV_I) || !jv_pop(c, &array) || !jv_expect(c, array, JV_O)) return false;
    if (!store && !jv_begin(c, kinds[element], &value)) return false;
    if (c->emitting) {
        /* BALOAD and BASTORE also operate on boolean arrays, retaining
         * just bit zero on stores. All arguments have already been evaluated. */
        if (store) xdc_append(c->body, "            ");
        if (element == 5) {
            if (store)
                xdc_printf(c->body, "if (%s instanceof boolean[]) ((boolean[])%s)[%s] = (%s & 1) != 0; else ", array.name, array.name, index.name, value.name);
            else xdc_printf(c->body, "%s instanceof boolean[] ? (((boolean[])%s)[%s] ? 1 : 0) : ", array.name, array.name, index.name);
        }
        xdc_printf(c->body, "((%s[])%s)[%s]", types[element], array.name, index.name);
        if (store) {
            xdc_append(c->body, " = ");
            if (element >= 5) xdc_printf(c->body, "(%s)", types[element]);
            xdc_printf(c->body, "%s;\n", value.name);
        }
    }
    return store ? jv_buffers(c) : jv_end(c, value);
}
static bool jv_reference(jvc *c, uint32_t op)
{
    xxdecompiler_symbol symbol;
    jvv input, result = {0};
    if (!jv_resolve(c, XXDECOMPILER_SYMBOL_TYPE, &symbol)) return false;
    if (!symbol.type.name || jv_type(symbol.type) != JV_O || (op == 0xbb && symbol.type.kind == XXDECOMPILER_TYPE_ARRAY))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM reference type");
    if (op == 0xbb) {
        c->instructions[c->current].allocated_type = symbol.type.name;
        result.kind = JV_O;
        result.allocation = c->instructions + c->current;
        return jv_push(c, result);
    }
    if (!jv_pop(c, &input) || !jv_expect(c, input, JV_O) || !jv_begin(c, op == 0xc0 ? JV_O : JV_I, &result)) return false;
    result.boolean = op == 0xc1;
    if (c->emitting) {
        char *type = xdc_type_name(symbol.type, XXDECOMPILER_JAVA);
        if (!type) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate Java reference type name");
        if (result.boolean) xdc_printf(c->body, "%s instanceof %s ? 1 : 0", input.name, type);
        else xdc_printf(c->body, "(%s)%s", type, input.name);
        free(type);
    }
    return jv_end(c, result);
}
static bool jv_throw(jvc *c)
{
    jvv value;
    if (!jv_pop(c, &value) || !jv_expect(c, value, JV_O)) return false;
    if (!c->emitting) return true;
    if (c->handlers.kind == JAVA_DISPATCH) {
        xdc_printf(c->body, "            throw new __xdc_Throw().pass((java.lang.Throwable)%s);\n", value.name);
        return jv_buffers(c);
    }
    /* Reference slots are Object. Rethrow the original instance under a
     * declared checked type or an unchecked type. Throwing null still
     * raises NullPointerException. */
    if (c->method->declared_exception_count && (!c->method->declared_exceptions || c->method->declared_exception_count > UINT16_MAX))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM declared exceptions");
    for (size_t i = 0; i < c->method->declared_exception_count; ++i) {
        char *type = jv_owner(c, c->method->declared_exceptions[i]);
        if (!type) return false;
        xdc_printf(c->body, "            if (%s instanceof %s) throw (%s)%s;\n", value.name, type, type, value.name);
        free(type);
        if (!jv_buffers(c)) return false;
    }
    xdc_printf(c->body, "            if (%s instanceof java.lang.Error) throw (java.lang.Error)%s;\n", value.name, value.name);
    xdc_printf(c->body, "            throw (java.lang.RuntimeException)%s;\n", value.name);
    return jv_buffers(c);
}
static xxdecompiler_status jv_decompile(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result, bool lambda_body);
/* StringConcatFactory recipes alternate literal runs, argument slots (1)
 * and separately supplied constants (2). Start with a String so a numeric
 * prefix cannot turn into arithmetic. */
static bool jv_concat(jvc *c, const xdc_jvm_site *site, size_t base)
{
    size_t input = 0, constant = 0;
    xxdecompiler_symbol recipe;
    const xxdecompiler_method *m = c->method;
    bool plain = !strcmp(site->bootstrap->name, "makeConcat");
    if (site->call->type.kind != XXDECOMPILER_TYPE_STRING || (plain && site->count) ||
        (!plain && (!site->count || !m->resolve(m->resolve_context, XXDECOMPILER_SYMBOL_STRING, site->arguments[constant++], &recipe))))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM string concatenation bootstrap");
    xdc_append(c->body, "\"\"");
    size_t size = plain ? site->call->parameter_count : recipe.text_size;
    for (size_t pos = 0; pos < size;) {
        unsigned ch = plain ? 1u : (unsigned char)recipe.text[pos];
        ++pos;
        xdc_append(c->body, " + ");
        if (ch == 1) {
            if (input >= site->call->parameter_count) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM string recipe has excess argument slots");
            if (!jv_storage(c, site->call->parameters[input], c->stack[base + input])) return false;
            ++input;
        } else if (ch == 2) {
            xxdecompiler_symbol part;
            if (constant >= site->count) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM string recipe has excess constant slots");
            if (!m->resolve(m->resolve_context, XXDECOMPILER_SYMBOL_CONSTANT, site->arguments[constant++], &part))
                return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM string recipe constant");
            if (!jv_literal(c, jv_type(part.type), part.value_bits, part)) return false;
        } else {
            size_t start = pos - 1;
            while (pos < size && recipe.text[pos] != 1 && recipe.text[pos] != 2) ++pos;
            char *literal = xdc_string_literal(recipe.text + start, pos - start, XXDECOMPILER_JAVA);
            if (!literal) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM string recipe cannot be represented in Java");
            xdc_append(c->body, literal);
            free(literal);
        }
        if (!jv_buffers(c)) return false;
    }
    return (input == site->call->parameter_count && constant == site->count) ||
        jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM string recipe does not consume all arguments");
}

/* Snapshot captures at the call site. A load temporary in the surrounding
 * method may be assigned again on the next loop iteration. */
static bool jv_captures(jvc *c, const xdc_jvm_site *site, size_t base)
{
    for (size_t i = 0; i < site->call->parameter_count; ++i) {
        xxdecompiler_type type = site->call->parameters[i];
        char *name = xdc_type_name(type, XXDECOMPILER_JAVA);
        if (!name) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM capture type");
        xdc_printf(c->body, "            final %s __xdc_capture%zu_%zu = ", name, c->current, i);
        free(name);
        if (!jv_storage(c, type, c->stack[base + i])) return false;
        xdc_append(c->body, ";\n");
    }
    return jv_buffers(c);
}

static bool jv_binding(jvc *c, const xdc_jvm_site *site, size_t index, xxdecompiler_type type)
{
    char *name = xdc_type_name(type, XXDECOMPILER_JAVA);
    if (!name) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM lambda argument type");
    xdc_printf(c->body, "((%s)", name);
    free(name);
    if (index < site->call->parameter_count) xdc_printf(c->body, "__xdc_capture%zu_%zu", c->current, index);
    else {
        index -= site->call->parameter_count;
        /* Raw functional interfaces erase e.g. Function<String, Integer>
         * to Object -> Object. Preserve the instantiated input type check. */
        if (jv_type(site->sam->parameters[index]) == JV_O && jv_type(site->instantiated->parameters[index]) == JV_O) {
            name = xdc_type_name(site->instantiated->parameters[index], XXDECOMPILER_JAVA);
            if (!name) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM lambda parameter type");
            xdc_printf(c->body, "(%s)", name);
            free(name);
        }
        xdc_printf(c->body, "__xdc_p%zu", index);
    }
    xdc_append(c->body, ")");
    return jv_buffers(c);
}

static bool jv_lambda_body(jvc *c, const xdc_jvm_site *site, bool receiver)
{
    const xxdecompiler_method *m = site->synthetic;
    if (!m->code_size || !m->code || (m->flags & (XXDECOMPILER_METHOD_UNSUPPORTED | XXDECOMPILER_METHOD_EXCEPTION_HANDLERS | XXDECOMPILER_METHOD_CONSTRUCTOR)))
        return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM synthetic lambda body");
    if (m->code_size == 1 && m->code[0] == 0xb1 && m->return_type.kind == XXDECOMPILER_TYPE_VOID) {
        xdc_append(c->body, "{}");
        return jv_buffers(c);
    }
    xdc_append(c->body, "{\n");
    if (receiver) {
        xdc_append(c->body, "                Object __xdc_fn_this = ");
        if (!jv_binding(c, site, 0, (xxdecompiler_type){XXDECOMPILER_TYPE_OBJECT, m->owner})) return false;
        xdc_append(c->body, ";\n");
    }
    for (size_t i = 0; i < m->parameter_count; ++i) {
        xxdecompiler_type type = m->parameters[i].type;
        char *name = xdc_type_name(type, XXDECOMPILER_JAVA);
        if (!name) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM lambda argument declaration");
        xdc_printf(c->body, "                %s __xdc_fn_arg%zu = ", name, i);
        free(name);
        if (!jv_binding(c, site, i + receiver, type)) return false;
        xdc_append(c->body, ";\n");
    }
    xxdecompiler_result nested = {0};
    xxdecompiler_status status = jv_decompile(m, c->options, &nested, true);
    if (status) jv_error(c, status, nested.diagnostic);
    else {
        for (const char *line = nested.source; *line && !c->body->status;) {
            const char *end = strchr(line, '\n');
            size_t length = end ? (size_t)(end - line + 1) : strlen(line);
            xdc_append(c->body, "            ");
            xdc_append_n(c->body, line, length);
            line += length;
        }
        xdc_append(c->body, "            }");
    }
    xxdecompiler_result_free(&nested);
    return !status && jv_buffers(c);
}

static bool jv_lambda(jvc *c, const xdc_jvm_site *site)
{
    const xxdecompiler_symbol *impl = site->implementation;
    bool ctor = site->implementation_kind == 8;
    bool receiver = !ctor && site->implementation_kind != 6;
    if (!impl || !impl->name || !impl->owner || site->call->type.kind != XXDECOMPILER_TYPE_OBJECT ||
        site->implementation_kind < 5 || site->implementation_kind > 9 || ctor != !strcmp(impl->name, "<init>") ||
        site->sam->parameter_count != site->instantiated->parameter_count ||
        site->call->parameter_count + site->sam->parameter_count != impl->parameter_count + receiver ||
        ((impl->flags & XXDECOMPILER_SYMBOL_DISPATCH_KNOWN) && ((impl->flags & XXDECOMPILER_METHOD_STATIC) != 0) != (site->implementation_kind == 6)))
        return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "Invalid JVM lambda bootstrap signature");
    if (site->implementation_kind == 7 && (!(impl->flags & XXDECOMPILER_SYMBOL_DISPATCH_KNOWN) || (impl->flags & XXDECOMPILER_SYMBOL_VIRTUAL)))
        return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Unsupported JVM lambda special dispatch");
    char *name = xdc_type_name(site->call->type, XXDECOMPILER_JAVA);
    if (!name) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM functional interface name");
    xdc_printf(c->body, "(%s) (", name);
    free(name);
    for (size_t i = 0; i < site->sam->parameter_count; ++i) xdc_printf(c->body, "%s__xdc_p%zu", i ? ", " : "", i);
    xdc_append(c->body, ") -> ");
    if (site->synthetic) return jv_lambda_body(c, site, receiver);
    if (receiver) {
        if (!jv_binding(c, site, 0, (xxdecompiler_type){XXDECOMPILER_TYPE_OBJECT, impl->owner})) return false;
    } else {
        char *owner = jv_owner(c, impl->owner);
        if (!owner) return false;
        xdc_printf(c->body, "%s%s", ctor ? "new " : "", owner);
        free(owner);
    }
    if (!ctor) {
        name = xdc_identifier(impl->name, XXDECOMPILER_JAVA);
        if (!name) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate JVM method reference name");
        xdc_printf(c->body, ".%s", name);
        free(name);
    }
    xdc_append(c->body, "(");
    for (size_t i = 0; i < impl->parameter_count; ++i) {
        if (i) xdc_append(c->body, ", ");
        if (!jv_binding(c, site, i + receiver, impl->parameters[i])) return false;
    }
    xdc_append(c->body, ")");
    return jv_buffers(c);
}

static bool jv_dynamic(jvc *c)
{
    xdc_jvm_site site;
    jvv value;
    uint32_t index = (uint32_t)c->instructions[c->current].decoded.operands[0].value;
    if (!xdc_jvm_dynamic_site(c->method, index, &site)) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Cannot resolve JVM invokedynamic bootstrap");
    const char *owner = site.bootstrap->owner, *name = site.bootstrap->name;
    bool concat = !strcmp(owner, "java.lang.invoke.StringConcatFactory") && (!strcmp(name, "makeConcatWithConstants") || !strcmp(name, "makeConcat"));
    bool lambda = !strcmp(owner, "java.lang.invoke.LambdaMetafactory") && !strcmp(name, "metafactory");
    if (site.bootstrap_kind != 6 || (!concat && !lambda)) {
        char reason[220];
        snprintf(reason, sizeof(reason), "Unsupported JVM bootstrap %.115s.%.70s", owner, name);
        return jv_error(c, XXDECOMPILER_UNSUPPORTED, reason);
    }
    if (lambda && c->lambda_body) return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Nested JVM lambda body");
    if (site.call->parameter_count > c->depth) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM invokedynamic stack underflow");
    size_t base = c->depth - site.call->parameter_count;
    for (size_t i = 0; i < site.call->parameter_count; ++i)
        if (!jv_expect(c, c->stack[base + i], jv_type(site.call->parameters[i]))) return false;
    if (c->emitting && lambda && !jv_captures(c, &site, base)) return false;
    if (!jv_begin(c, JV_O, &value)) return false;
    if (c->emitting && !(concat ? jv_concat(c, &site, base) : jv_lambda(c, &site))) return false;
    for (size_t i = base; i < c->depth; ++i) c->words -= jv_width(c->stack[i].kind);
    c->depth = base;
    return jv_end(c, value);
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
    if ((op >= 0x2e && op <= 0x35) || (op >= 0x4f && op <= 0x56) || op == 0xbe) return jv_array(c, op);
    if (op == 0xbc || op == 0xbd || op == 0xc5) return jv_new_array(c, op);
    if (op >= 0x57 && op <= 0x5f) return jv_stack_operation(c, op);
    if (op >= 0x60 && op <= 0x83) return jv_arithmetic(c, op);
    if (op == 0x84) {
        slot = (size_t)in->operands[0].value;
        if (slot >= c->method->local_count) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM iinc slot out of range");
        if (c->emitting && c->locals[slot] != JV_I) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM iinc requires an initialized int local");
        if (c->locals[slot] != JV_NONE && c->locals[slot] != JV_I) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM iinc local type mismatch");
        if (slot < sizeof(c->argument)) c->argument[slot] = 0;
        if (c->emitting) {
            c->local_used[slot] |= (uint8_t)(1u << JV_I);
            xdc_printf(c->body, "            %sl%zu_%u += %" PRId64 ";\n", c->prefix, slot, (unsigned)JV_I, in->operands[1].value);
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
        if (c->flow) {
            java_block *block = c->flow + c->instructions[c->current].block;
            block->end = c->body->size;
            xdc_printf(c->body, "%s %s %s", pair ? a.name : b.name, compare[comparison ^ 1u], pair ? b.name : op >= 0xc6 ? "null" : "0");
            block->condition_end = c->body->size;
            return jv_buffers(c);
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
            if (java_static_block(c->method)) {
                if (c->current + 1 != c->instruction_count)
                    return jv_error(c, XXDECOMPILER_UNSUPPORTED, "Java static block has an early return");
            } else if (c->emitting && (!(c->method->flags & XXDECOMPILER_METHOD_CONSTRUCTOR) || !c->flow || c->current + 1 != c->instruction_count))
                xdc_append(c->body, "            return;\n");
        } else {
            if (!jv_pop(c, &a) || !jv_expect(c, a, expected)) return false;
            if (c->emitting) {
                xdc_append(c->body, "            return ");
                if (c->flow && (expected == JV_L || expected == JV_F || expected == JV_D || c->method->return_type.kind == XXDECOMPILER_TYPE_I4))
                    xdc_append(c->body, a.name);
                else if (!jv_storage(c, c->method->return_type, a)) return false;
                xdc_append(c->body, ";\n");
            }
        }
        *terminal = true;
        return jv_buffers(c);
    }
    if (op >= 0xb2 && op <= 0xb5) return jv_field(c, op);
    if (op >= 0xb6 && op <= 0xb9) return jv_call(c, op);
    if (op == 0xba) return jv_dynamic(c);
    if (op == 0xbb || op == 0xc0 || op == 0xc1) return jv_reference(c, op);
    if (op == 0xc2 || op == 0xc3) {
        if (c->handlers.kind != JAVA_SYNCHRONIZED || c->current != (op == 0xc2 ? c->handlers.enter : c->handlers.leave))
            return jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM monitor requires a matched lexical cleanup");
        if (!jv_pop(c, &a) || !jv_expect(c, a, JV_O)) return false;
        if (!c->emitting) return true;
        if (op == 0xc2) xdc_printf(c->body, "        synchronized (%s) {\n", a.name);
        else xdc_append(c->body, "        }\n");
        return jv_buffers(c);
    }
    if (op == 0xbf) {
        *terminal = true;
        return jv_throw(c);
    }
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
    xxdecompiler_status eh = java_handlers_init(&c->handlers, c->method, c->instructions, sizeof(*c->instructions), c->instruction_count, c->map, false);
    if (eh != XXDECOMPILER_OK) return jv_error(c, eh, "Invalid or unsupported JVM exception table");
    if (java_exception_edges(&c->handlers)) {
        if (!c->method->max_stack) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM handler needs a stack slot");
        for (size_t j = 0; j < c->handlers.count; ++j) c->instructions[c->handlers.clauses[j].handler].leader = true;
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
        xxdecompiler_type_kind type = c->method->parameters[i].type.kind;
        if (slot < 255 && (type == XXDECOMPILER_TYPE_I4 || type == XXDECOMPILER_TYPE_I8 || type == XXDECOMPILER_TYPE_F4 || type == XXDECOMPILER_TYPE_F8))
            c->argument[slot] = (uint8_t)(i + 1);
        c->locals[slot] = kind;
        if (width == 2) c->locals[slot + 1] = JV_TOP;
        slot += width;
    }
    if (slot > 255) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM argument word count exceeds descriptor limit");
    return true;
}
/* An uninitialized this is not an ordinary allocated reference. Consume
 * exactly one direct invocation on it in the entry block, before analyzing
 * the initialized body. The prefix cannot write locals or branch. */
static bool jv_initializer(jvc *c, xdc_buffer *out)
{
    const xxdecompiler_method *m = c->method;
    if (!(m->flags & XXDECOMPILER_METHOD_CONSTRUCTOR) || java_static_block(m)) return true;
    java_init_value *stack = calloc(255, sizeof(*stack));
    const java_init_value *values[255];
    size_t count = 0, words = 0;
    bool receiver = false, ok = false;
    if (!stack) return jv_error(c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate constructor argument stack");
    for (size_t i = 0; i < c->blocks[0].end; ++i) {
        const xxbyte_instruction *in = &c->instructions[i].decoded;
        uint32_t op = in->opcode;
        if ((op >> 8) == 0xc4) op &= 255u;
        c->current = i;
        c->pc = (uint32_t)in->address;
        if (!op) continue;
        if (!receiver) {
            if (!(op == 0x2a || (op == 0x19 && !in->operands[0].value)) || !m->max_stack) break;
            receiver = true;
            words = 1;
            continue;
        }
        if (op == 0xb7) {
            xxdecompiler_symbol call;
            if (jv_resolve(c, XXDECOMPILER_SYMBOL_METHOD, &call) && java_initializer_call(out, m, &call, values, count)) {
                c->blocks[0].first = i + 1;
                ok = true;
            }
            break;
        }
        if (op == 0x60 || op == 0x64 || op == 0x68) {
            if (count < 2 || stack[count-1].type.kind != XXDECOMPILER_TYPE_I4 || stack[count-2].type.kind != XXDECOMPILER_TYPE_I4) break;
            char expression[sizeof(stack->expression)];
            int length = snprintf(expression, sizeof(expression), "(%s %c %s)", stack[count-2].expression, op == 0x60 ? '+' : op == 0x64 ? '-' : '*',
                                  stack[count-1].expression);
            if (length < 0 || (size_t)length >= sizeof(expression)) break;
            memcpy(stack[count-2].expression, expression, (size_t)length + 1);
            --count;
            --words;
            continue;
        }
        if (count == 255) break;
        java_init_value *arg = stack + count;
        *arg = (java_init_value){0};
        if (op >= 0x15 && op <= 0x2d) {
            size_t slot = op <= 0x19 ? (size_t)in->operands[0].value : (op - 0x1a) % 4;
            jvk kind = (jvk)(JV_I + (op <= 0x19 ? op - 0x15 : (op - 0x1a) / 4));
            size_t p = 0, at = 1;
            while (p < m->parameter_count && at < slot) at += jv_width(jv_type(m->parameters[p++].type));
            if (at != slot || p == m->parameter_count || jv_type(m->parameters[p].type) != kind) break;
            arg->type = m->parameters[p].type;
            snprintf(arg->expression, sizeof(arg->expression), "arg%zu", p);
        } else if (op == 1) {
            arg->type.kind = XXDECOMPILER_TYPE_OBJECT;
            strcpy(arg->expression, "null");
        } else if (op <= 0x14) {
            uint64_t bits = (uint64_t)in->operands[0].value;
            if (op >= 0x12) {
                xxdecompiler_symbol literal;
                if (!jv_resolve(c, XXDECOMPILER_SYMBOL_CONSTANT, &literal)) break;
                arg->type = literal.type;
                bits = literal.value_bits;
                if ((op == 0x14) != (jv_width(jv_type(arg->type)) == 2)) break;
                if (arg->type.kind == XXDECOMPILER_TYPE_STRING) {
                    arg->literal = literal.text;
                    arg->length = literal.text_size;
                }
            } else arg->type.kind = op == 9 || op == 10 ? XXDECOMPILER_TYPE_I8 : op >= 11 && op <= 13 ? XXDECOMPILER_TYPE_F4 :
                                    op == 14 || op == 15 ? XXDECOMPILER_TYPE_F8 : XXDECOMPILER_TYPE_I4;
            if (arg->type.kind == XXDECOMPILER_TYPE_I4) snprintf(arg->expression, sizeof(arg->expression), "%" PRId32, (int32_t)bits);
            else if (arg->type.kind == XXDECOMPILER_TYPE_I8) snprintf(arg->expression, sizeof(arg->expression), "0x%016" PRIx64 "L", bits);
            else if (arg->type.kind == XXDECOMPILER_TYPE_F4) snprintf(arg->expression, sizeof(arg->expression), "Float.intBitsToFloat(0x%08" PRIx32 ")", (uint32_t)bits);
            else if (arg->type.kind == XXDECOMPILER_TYPE_F8) snprintf(arg->expression, sizeof(arg->expression), "Double.longBitsToDouble(0x%016" PRIx64 "L)", bits);
            else if (!arg->literal) break;
        } else break;
        words += jv_width(jv_type(arg->type));
        if (words > m->max_stack) break;
        values[count++] = arg;
    }
    free(stack);
    return ok || jv_error(c, out->status ? out->status : XXDECOMPILER_UNSUPPORTED, "JVM constructor requires a direct this(...) or super(...) invocation with representable arguments");
}
/* Use the verified graph only. A conditional carrying stack values needs
 * distinct copies on its two edges, so retain dispatch for that case. */
static java_block *jv_regions(const jvc *c)
{
    java_block *flow = calloc(c->block_count, sizeof(*flow));
    if (!flow) return NULL;
    for (size_t i = 0; i < c->block_count; ++i) {
        const jvb *b = c->blocks + i;
        const xxbyte_instruction *in = &c->instructions[b->end - 1].decoded;
        const uint32_t op = in->opcode;
        if (!b->reached || op == 0xaa || op == 0xab) goto fallback;
        flow[i].text = &b->body;
        if ((op >= 0x99 && op <= 0xa7) || op == 0xc6 || op == 0xc7 || op == 0xc8) {
            flow[i].kind = op == 0xa7 || op == 0xc8 ? JAVA_JUMP : JAVA_TEST;
            flow[i].target = c->instructions[c->map[in->operands[0].value]].block;
            if (flow[i].kind == JAVA_TEST && c->blocks[flow[i].target].depth) goto fallback;
        } else if ((op >= 0xac && op <= 0xb1) || op == 0xbf) flow[i].kind = JAVA_STOP;
    }
    if (java_region(flow, 0, c->block_count, SIZE_MAX, 1, 12, NULL)) return flow;
fallback:
    free(flow);
    return NULL;
}
/* An exception transfers the pre-instruction locals and exactly one
 * reference. The normal evaluation stack is discarded, even when the
 * throwing instruction was in the middle of an expression. */
static bool jv_exception_edges(jvc *c, size_t index)
{
    size_t depth = c->depth;
    jvv saved = c->stack[0];
    c->depth = 1;
    c->stack[0] = (jvv){.kind = JV_O};
    for (size_t j = 0; j < c->handlers.count; ++j) {
        java_clause *t = c->handlers.clauses + j;
        if (index < t->first || index >= t->end) continue;
        t->state = c->instructions[t->handler].block;
        t->reached = true;
        if (!jv_merge(c, t->state)) return false;
    }
    c->stack[0] = saved;
    c->depth = depth;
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
    if (c->emitting && !c->flow) xdc_printf(c->body, "        case %zu: {\n", index);
    for (i = 0; i < block->depth; ++i) {
        jvv *value = &c->stack[i];
        memset(value, 0, sizeof(*value));
        value->kind = block->stack[i].kind;
        value->allocation = block->stack[i].allocation;
        c->words += jv_width(value->kind);
        if (value->allocation) continue;
        (void)snprintf(value->name, sizeof(value->name), "%sv%zu_s%zu", c->prefix, index, i);
        if (c->emitting) {
            xdc_printf(&c->declarations, "    %s %sb%zu_s%zu = %s;\n    %s %s = %s;\n", jv_name(value->kind), c->prefix, index, i, value->kind == JV_O ? "null" : "0",
                       jv_name(value->kind), value->name, value->kind == JV_O ? "null" : "0");
            xdc_printf(c->body, "            %s = %sb%zu_s%zu;\n", value->name, c->prefix, index, i);
        }
    }
    for (i = block->first; i < block->end; ++i) {
        c->current = i;
        c->pc = (uint32_t)c->instructions[i].decoded.address;
        if (++c->steps > c->options->max_instructions * 128u) return jv_error(c, XXDECOMPILER_LIMIT_REACHED, "JVM analysis work limit exceeded");
        if (c->flow && i + 2 == block->end && c->flow[index].kind == JAVA_JUMP && !c->depth && (c->instructions[i].decoded.opcode & 255u) == 0x84) {
            c->flow[index].update = c->body->size;
            c->flow[index].has_update = true;
        }
        if (!c->emitting && java_exception_edges(&c->handlers) && !jv_exception_edges(c, i)) return false;
        if (c->handlers.kind == JAVA_FINALLY && c->depth &&
            (i == c->handlers.clauses->first || i == c->handlers.clauses->end || i == c->handlers.cleanup_end))
            return jv_error(c, XXDECOMPILER_UNSUPPORTED, "JVM cleanup crosses an active operand stack");
        if (c->emitting) java_handler_boundary(&c->handlers, c->body, i, i == block->first, false);
        if (!jv_step(c, &terminal)) return false;
        if (terminal && i + 1 != block->end) return jv_error(c, XXDECOMPILER_INVALID_IMAGE, "JVM terminator occurs inside a basic block");
    }
    if (!terminal && !jv_next(c, block->end, "            ")) return false;
    if (c->emitting) {
        if (!c->flow) xdc_append(c->body, "        }\n");
        else if (c->flow[index].kind != JAVA_TEST) c->flow[index].end = c->body->size;
        if (!jv_buffers(c)) return false;
        c->body_bytes += c->body->size;
        c->body = NULL;
    }
    return true;
}
static xxdecompiler_status jv_decompile(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result, bool lambda_body)
{
    jvc c;
    xdc_buffer output, initializer;
    size_t i, slot;
    memset(&c, 0, sizeof(c));
    c.method = method;
    c.lambda_body = lambda_body;
    c.prefix = lambda_body ? "__xdc_fn_" : "__xdc_";
    c.options = options;
    c.result = result;
    xdc_buffer_init(&c.declarations, options->max_output_bytes);
    xdc_buffer_init(&output, options->max_output_bytes);
    xdc_buffer_init(&initializer, options->max_output_bytes);
    if (method->local_count > 65535) {
        jv_error(&c, XXDECOMPILER_INVALID_IMAGE, "JVM max_locals exceeds u16 range");
        goto done;
    }
    if (!jv_decode(&c) || !jv_initial(&c) || !jv_initializer(&c, &initializer) || !jv_merge(&c, 0)) goto done;
    while (c.queued) {
        size_t index = c.queue[c.head];
        c.head = (c.head + 1) % c.block_count;
        --c.queued;
        c.blocks[index].queued = false;
        if (!jv_block(&c, index)) goto done;
    }
    if (c.handlers.kind == JAVA_NO_HANDLERS) c.flow = jv_regions(&c);
    else if (c.handlers.kind != JAVA_DISPATCH) {
        /* Only the straight line and its optional typed arm are emitted.
         * The compiler's duplicate cleanup is replaced by Java syntax. */
        if (c.block_count != 2 || !c.blocks[0].reached || c.blocks[1].reached != (c.handlers.kind == JAVA_CATCH)) {
            jv_error(&c, XXDECOMPILER_UNSUPPORTED, "Unexpected entry into a Java cleanup");
            goto done;
        }
        c.flow = calloc(c.block_count, sizeof(*c.flow));
        if (!c.flow) {
            jv_error(&c, XXDECOMPILER_OUT_OF_MEMORY, "Cannot allocate Java handler blocks");
            goto done;
        }
        for (i = 0; i < c.block_count; ++i) {
            c.flow[i].kind = JAVA_STOP;
            c.flow[i].text = &c.blocks[i].body;
        }
    }
    if (java_static_block(method) && (!c.flow || c.instructions[c.instruction_count - 1].decoded.opcode != 0xb1)) {
        jv_error(&c, XXDECOMPILER_UNSUPPORTED, "Java static block requires structured control and a final return");
        goto done;
    }
    c.emitting = true;
    for (i = 0; i < c.block_count; ++i)
        if (c.blocks[i].reached && !jv_block(&c, i)) goto done;
    if (!lambda_body && !xdc_method_declaration(&output, method)) {
        jv_error(&c, output.status, "Cannot emit Java method declaration");
        goto done;
    }
    if (!lambda_body) xdc_append(&output, "\n{\n");
    xdc_append_n(&output, initializer.data, initializer.size);
    for (i = 0; i < method->local_count; ++i) {
        unsigned kind;
        for (kind = JV_I; kind <= JV_O; ++kind)
            if (c.local_used[i] & (1u << kind)) xdc_printf(&output, "    %s %sl%zu_%u = %s;\n", jv_name((jvk)kind), c.prefix, i, kind, kind == JV_O ? "null" : "0");
    }
    xdc_append_n(&output, c.declarations.data, c.declarations.size);
    slot = 0;
    if (!(method->flags & XXDECOMPILER_METHOD_STATIC)) {
        if (c.local_used[0] & (1u << JV_O)) xdc_printf(&output, "    %sl0_%u = %sthis;\n", c.prefix, (unsigned)JV_O, lambda_body ? c.prefix : "");
        ++slot;
    }
    for (i = 0; i < method->parameter_count; ++i) {
        jvk kind = jv_type(method->parameters[i].type);
        if (c.local_used[slot] & (1u << kind)) {
            xdc_printf(&output, "    %sl%zu_%u = ", c.prefix, slot, (unsigned)kind);
            xdc_printf(&output, "%sarg%zu", lambda_body ? c.prefix : "", i);
            if (method->parameters[i].type.kind == XXDECOMPILER_TYPE_BOOL) xdc_append(&output, " ? 1 : 0");
            xdc_append(&output, ";\n");
        }
        slot += jv_width(kind);
    }
    if (c.handlers.kind == JAVA_CATCH) {
        xdc_append(&output, "    try {\n");
        java_statements(&output, c.flow, 2, 12);
        xdc_printf(&output, "    } catch (%s __xdc_e) {\n        __xdc_b1_s0 = __xdc_e;\n", c.handlers.clauses->type);
        java_statements(&output, c.flow + 1, 2, 12);
        xdc_append(&output, "    }\n");
    } else if (c.handlers.kind == JAVA_FINALLY || c.handlers.kind == JAVA_SYNCHRONIZED) {
        java_lexical_statements(&output, &c.blocks[0].body, &c.handlers, 0, 12);
    } else if (c.flow) {
        java_region(c.flow, 0, c.block_count, SIZE_MAX, 1, 12, &output);
    } else {
        if (c.handlers.kind == JAVA_DISPATCH) java_dispatch_declarations(&output, false);
        xdc_printf(&output, "    int %sstate = 0;\n    %sflow: while (true) {\n", c.prefix, c.prefix);
        if (c.handlers.kind == JAVA_DISPATCH) xdc_append(&output, "        try {\n");
        xdc_printf(&output, "        switch (%sstate) {\n", c.prefix);
        for (i = 0; i < c.block_count; ++i)
            if (c.blocks[i].reached) xdc_append_n(&output, c.blocks[i].body.data, c.blocks[i].body.size);
        xdc_append(&output, "        default: throw new IllegalStateException(\"invalid bytecode state\");\n        }\n");
        if (c.handlers.kind == JAVA_DISPATCH) java_dispatch_catch(&c.handlers, &output, false);
        xdc_append(&output, "    }\n");
    }
    if (!lambda_body) xdc_append(&output, "}\n");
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
    java_handlers_free(&c.handlers);
    free(c.flow);
    free(c.blocks);
    free(c.instructions);
    free(c.map);
    free(c.stack);
    free(c.locals);
    free(c.local_used);
    free(c.queue);
    xdc_buffer_free(&c.declarations);
    xdc_buffer_free(&initializer);
    xdc_buffer_free(&output);
    return c.status;
}

xxdecompiler_status xdc_decompile_jvm(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    return jv_decompile(method, options, result, false);
}
