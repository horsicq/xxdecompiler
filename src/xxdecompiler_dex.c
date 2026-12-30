/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include "xxdecompiler_java_flow.h"
#include "xxdecompiler_java_handlers.h"
#include "xxdecompiler_java_initializer.h"
#include <xxbyte/xxbyte_dex.h>
#include <inttypes.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define JD_STATE_BYTES (32U * 1024U * 1024U)
#define JD_INSTRUCTION_LIMIT 262144U
#define JD_TYPE_LIMIT 4096U
enum {
    JD_UNSET,
    JD_CONFLICT,
    JD_BITS, /* const may be read as int or float */
    JD_INT,
    JD_FLOAT,
    JD_WIDE, /* const-wide may be read as long or double */
    JD_LONG,
    JD_DOUBLE,
    JD_HIGH,
    JD_ZERO,
    JD_NULL,
    JD_OBJECT,
    JD_THIS /* Only the incoming receiver and its proven register copies. */
};
typedef struct jd_instruction {
    xxbyte_instruction decoded;
    xxdecompiler_symbol symbol;
    uint32_t target, payload;
    uint16_t value_type;
    const struct jd_instruction *allocation;
    bool array_literal;
    unsigned leader, reached, queued, resolved, block;
} jd_instruction;
typedef struct jd_context {
    const xxdecompiler_method *method;
    const xxdecompiler_options *options;
    xxdecompiler_result *result;
    jd_instruction *instructions;
    size_t count, capacity, blocks, work;
    uint32_t *map, *queue;
    uint16_t *states, *scratch;
    xxdecompiler_type types[JD_TYPE_LIMIT];
    size_t type_count;
    unsigned control_flow, calls;
    bool has_wide;
    java_handlers handlers;
    xdc_buffer output, initializer;
    const jd_instruction *chain;
} jd_context;

static xxdecompiler_status jd_error(jd_context *c, xxdecompiler_status status, uint32_t pc, const char *text)
{
    return xdc_fail(c->result, status, pc, "%s", text);
}
static int jd_int_type(xxdecompiler_type type)
{
    return type.kind == XXDECOMPILER_TYPE_BOOL || type.kind == XXDECOMPILER_TYPE_I1 || type.kind == XXDECOMPILER_TYPE_I2 || type.kind == XXDECOMPILER_TYPE_U2 ||
           type.kind == XXDECOMPILER_TYPE_I4;
}
static bool jd_pair(uint16_t type)
{
    return type == JD_LONG || type == JD_DOUBLE || type == JD_WIDE;
}
static bool jd_wide(xxdecompiler_type type)
{
    return type.kind == XXDECOMPILER_TYPE_I8 || type.kind == XXDECOMPILER_TYPE_F8;
}
static bool jd_numeric(xxdecompiler_type type)
{
    return jd_int_type(type) || jd_wide(type) || type.kind == XXDECOMPILER_TYPE_F4;
}
static int jd_reference_type(xxdecompiler_type type)
{
    return type.kind == XXDECOMPILER_TYPE_STRING || type.kind == XXDECOMPILER_TYPE_OBJECT || type.kind == XXDECOMPILER_TYPE_ARRAY;
}
static const char *jd_type_text(xxdecompiler_type type)
{
    return type.kind == XXDECOMPILER_TYPE_STRING ? "java.lang.String" : type.name;
}
static uint16_t jd_type(jd_context *c, xxdecompiler_type type)
{
    size_t i;
    if (jd_int_type(type)) return JD_INT;
    if (type.kind == XXDECOMPILER_TYPE_I8) return JD_LONG;
    if (type.kind == XXDECOMPILER_TYPE_F4) return JD_FLOAT;
    if (type.kind == XXDECOMPILER_TYPE_F8) return JD_DOUBLE;
    if (!jd_reference_type(type)) return JD_UNSET;
    for (i = JD_OBJECT; i < c->type_count; ++i) {
        if (i == JD_THIS) continue;
        const char *a = jd_type_text(c->types[i]), *b = jd_type_text(type);
        if (a && b && !strcmp(a, b)) return (uint16_t)i;
    }
    if (c->type_count == JD_TYPE_LIMIT) return JD_UNSET;
    c->types[c->type_count] = type;
    return (uint16_t)c->type_count++;
}
static int jd_is_reference(uint16_t type)
{
    return type == JD_ZERO || type == JD_NULL || type >= JD_OBJECT;
}
static int jd_is_int(uint16_t type)
{
    return type == JD_INT || type == JD_ZERO || type == JD_BITS;
}
static int jd_assignable(uint16_t source, xxdecompiler_type destination)
{
    if (jd_int_type(destination)) return jd_is_int(source);
    if (destination.kind == XXDECOMPILER_TYPE_I8) return source == JD_LONG || source == JD_WIDE;
    if (destination.kind == XXDECOMPILER_TYPE_F8) return source == JD_DOUBLE || source == JD_WIDE;
    if (destination.kind == XXDECOMPILER_TYPE_F4) return source == JD_FLOAT || source == JD_BITS || source == JD_ZERO;
    /* The hierarchy may live outside this DEX. Reference registers are
       backed by Object and jd_expression casts to the declared type. */
    return jd_reference_type(destination) && jd_is_reference(source);
}
static int jd_resolve(jd_context *c, jd_instruction *instruction, xxdecompiler_symbol_kind kind, uint32_t index)
{
    if (instruction->resolved) return 1;
    memset(&instruction->symbol, 0, sizeof(instruction->symbol));
    if (!c->method->resolve || !c->method->resolve(c->method->resolve_context, kind, index, &instruction->symbol)) {
        jd_error(c, XXDECOMPILER_UNSUPPORTED, (uint32_t)instruction->decoded.address, "metadata symbol cannot be resolved");
        return 0;
    }
    instruction->resolved = 1;
    return 1;
}
static uint32_t jd_target(jd_context *c, int64_t address, int payload)
{
    uint32_t index;
    if (address < 0 || (uint64_t)address >= c->method->code_size || (address & 1)) return UINT32_MAX;
    index = c->map[(size_t)address / 2];
    if (index == UINT32_MAX || !!(c->instructions[index].decoded.group & XXBYTE_GROUP_PAYLOAD) != !!payload) return UINT32_MAX;
    return index;
}
static int jd_mark_target(jd_context *c, jd_instruction *instruction, int64_t target)
{
    uint32_t index = jd_target(c, target, 0);
    if (index == UINT32_MAX) {
        jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)instruction->decoded.address, "branch target is not an executable instruction boundary");
        return 0;
    }
    if (!index && (c->method->flags & XXDECOMPILER_METHOD_CONSTRUCTOR) && !java_static_block(c->method)) {
        jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)instruction->decoded.address, "DEX branch re-enters constructor invocation");
        return 0;
    }
    c->instructions[index].leader = 1;
    return 1;
}
static int jd_decode(jd_context *c)
{
    size_t pc = 0, i, j;
    c->map = (uint32_t *)malloc(c->method->code_size / 2 * sizeof(*c->map));
    if (!c->map) {
        jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, 0, "cannot allocate instruction map");
        return 0;
    }
    memset(c->map, 0xff, c->method->code_size / 2 * sizeof(*c->map));
    while (pc < c->method->code_size) {
        jd_instruction *instruction;
        if (c->count >= c->options->max_instructions || c->count >= JD_INSTRUCTION_LIMIT) {
            jd_error(c, XXDECOMPILER_LIMIT_REACHED, (uint32_t)pc, "DEX instruction limit reached");
            return 0;
        }
        if (c->count == c->capacity) {
            size_t capacity = c->capacity ? c->capacity * 2 : 64;
            jd_instruction *grown;
            if (capacity > JD_INSTRUCTION_LIMIT) capacity = JD_INSTRUCTION_LIMIT;
            grown = (jd_instruction *)realloc(c->instructions, capacity * sizeof(*grown));
            if (!grown) {
                jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, (uint32_t)pc, "cannot allocate decoded instructions");
                return 0;
            }
            c->instructions = grown;
            c->capacity = capacity;
        }
        instruction = &c->instructions[c->count];
        memset(instruction, 0, sizeof(*instruction));
        instruction->target = instruction->payload = UINT32_MAX;
        if (xxbyte_decode_ex(XXBYTE_FAMILY_DEX, c->method->mode, c->method->decode_context, c->method->code + pc, c->method->code_size - pc, pc, &instruction->decoded) !=
                XXBYTE_STATUS_OK ||
            !instruction->decoded.size) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)pc, "invalid DEX encoding");
            return 0;
        }
        for (j = 0; j < instruction->decoded.operand_count; ++j) {
            const xxbyte_operand *operand = &instruction->decoded.operands[j];
            if ((operand->type == XXBYTE_OPERAND_REGISTER && (operand->value < 0 || (uint64_t)operand->value >= c->method->registers_size)) ||
                (operand->type == XXBYTE_OPERAND_REGISTER_RANGE &&
                 (operand->value < 0 || (uint64_t)operand->value > c->method->registers_size || operand->extra > c->method->registers_size - (uint64_t)operand->value))) {
                jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)pc, "register operand exceeds register file");
                return 0;
            }
        }
        c->map[pc / 2] = (uint32_t)c->count++;
        pc += instruction->decoded.size;
    }
    xxdecompiler_status eh = java_handlers_init(&c->handlers, c->method, c->instructions, sizeof(*c->instructions), c->count, c->map, true);
    if (eh != XXDECOMPILER_OK) {
        jd_error(c, eh, 0, "Invalid or unsupported DEX exception table");
        return 0;
    }
    for (i = 0; i < c->handlers.count; ++i) {
        java_clause *t = c->handlers.clauses + i;
        if ((c->instructions[t->first].decoded.group | c->instructions[t->handler].decoded.group) & XXBYTE_GROUP_PAYLOAD) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, 0, "DEX protected range or handler starts in payload data");
            return 0;
        }
        if (java_exception_edges(&c->handlers)) c->instructions[t->handler].leader = 1;
    }
    if (c->handlers.kind == JAVA_DISPATCH) c->control_flow = 1;
    c->instructions[0].leader = 1;
    if (c->instructions[0].decoded.group & XXBYTE_GROUP_PAYLOAD) {
        jd_error(c, XXDECOMPILER_INVALID_IMAGE, 0, "method starts in a payload");
        return 0;
    }
    for (i = 0; i < c->count; ++i) {
        jd_instruction *instruction = &c->instructions[i];
        uint32_t op = instruction->decoded.opcode;
        if (instruction->decoded.group & XXBYTE_GROUP_PAYLOAD) continue;
        for (j = 0; j < instruction->decoded.operand_count; ++j) {
            const xxbyte_operand *operand = &instruction->decoded.operands[j];
            if (operand->type == XXBYTE_OPERAND_BRANCH) {
                if (!jd_mark_target(c, instruction, operand->value)) return 0;
                instruction->target = jd_target(c, operand->value, 0);
                c->control_flow = 1;
            }
        }
        if (op == 0x26) {
            int64_t address = instruction->decoded.operands[1].value;
            instruction->payload = jd_target(c, address, 1);
            if ((address & 3) || instruction->payload == UINT32_MAX ||
                c->instructions[instruction->payload].decoded.opcode != XXBYTE_DEX_FILL_ARRAY_DATA_PAYLOAD) {
                jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)instruction->decoded.address, "invalid fill-array-data payload target");
                return 0;
            }
        }
        if (op == 0x2b || op == 0x2c) {
            jd_instruction *payload;
            int64_t address = instruction->decoded.operands[1].value;
            instruction->payload = jd_target(c, address, 1);
            if (instruction->payload == UINT32_MAX) {
                jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)instruction->decoded.address, "switch payload target is invalid");
                return 0;
            }
            payload = &c->instructions[instruction->payload];
            if ((address & 3) || payload->decoded.opcode != (op == 0x2b ? 0x100U : 0x200U)) {
                jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)instruction->decoded.address, "wrong switch payload kind or alignment");
                return 0;
            }
            for (j = 0; j < payload->decoded.table_count; ++j) {
                int64_t key, target;
                if (++c->work > 4U * 1024U * 1024U) {
                    jd_error(c, XXDECOMPILER_LIMIT_REACHED, (uint32_t)instruction->decoded.address, "DEX switch-edge work limit reached");
                    return 0;
                }
                if (xxbyte_switch_entry(&payload->decoded, (uint32_t)j, &key, &target) != XXBYTE_STATUS_OK ||
                    !jd_mark_target(c, instruction, (int64_t)instruction->decoded.address + target))
                    return 0;
                if (key < INT32_MIN || key > INT32_MAX) {
                    jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)instruction->decoded.address, "switch key exceeds int32");
                    return 0;
                }
                if (j) {
                    int64_t previous, ignored;
                    xxbyte_switch_entry(&payload->decoded, (uint32_t)j - 1, &previous, &ignored);
                    if (key <= previous) {
                        jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)instruction->decoded.address, "switch keys are not strictly increasing");
                        return 0;
                    }
                }
            }
            c->control_flow = 1;
        }
        if ((instruction->decoded.group & (XXBYTE_GROUP_JUMP | XXBYTE_GROUP_CONDITIONAL | XXBYTE_GROUP_RETURN | XXBYTE_GROUP_THROW | XXBYTE_GROUP_SWITCH)) &&
            i + 1 < c->count && !(c->instructions[i + 1].decoded.group & XXBYTE_GROUP_PAYLOAD))
            c->instructions[i + 1].leader = 1;
    }
    for (i = 0; i < c->count; ++i)
        if (c->instructions[i].leader && ++c->blocks > c->options->max_blocks) {
            jd_error(c, XXDECOMPILER_LIMIT_REACHED, (uint32_t)c->instructions[i].decoded.address, "DEX basic-block limit reached");
            return 0;
        }
    return 1;
}

static uint16_t jd_merge(uint16_t a, uint16_t b)
{
    if (a == b) return a;
    if (a == JD_UNSET || b == JD_UNSET) return JD_UNSET;
    if (jd_is_int(a) && jd_is_int(b)) return a == JD_INT || b == JD_INT ? JD_INT : JD_BITS;
    if ((a == JD_FLOAT && (b == JD_ZERO || b == JD_BITS)) || (b == JD_FLOAT && (a == JD_ZERO || a == JD_BITS))) return JD_FLOAT;
    if (a == JD_WIDE && jd_pair(b)) return b;
    if (b == JD_WIDE && jd_pair(a)) return a;
    if ((a == JD_ZERO && b == JD_NULL) || (a == JD_NULL && b == JD_ZERO)) return JD_NULL;
    if ((a == JD_ZERO || a == JD_NULL) && jd_is_reference(b)) return b;
    if ((b == JD_ZERO || b == JD_NULL) && jd_is_reference(a)) return a;
    if (a >= JD_OBJECT && b >= JD_OBJECT) return JD_OBJECT;
    /* D8 reuses dead registers for unrelated values on different edges.
       A conflict is neither integer nor reference until a write replaces it. */
    return JD_CONFLICT;
}
static int jd_edge(jd_context *c, uint32_t target, const uint16_t *state, size_t *tail, size_t *pending, bool exceptional)
{
    jd_instruction *instruction;
    uint16_t *destination;
    size_t r;
    int changed = 0;
    if (target >= c->count || (c->instructions[target].decoded.group & XXBYTE_GROUP_PAYLOAD)) {
        jd_error(c, XXDECOMPILER_INVALID_IMAGE, target < c->count ? (uint32_t)c->instructions[target].decoded.address : 0,
                 "control flow enters payload or falls off method");
        return 0;
    }
    instruction = &c->instructions[target];
    if (!exceptional && instruction->decoded.opcode == 0x0d) {
        jd_error(c, XXDECOMPILER_INVALID_IMAGE, (uint32_t)instruction->decoded.address, "move-exception requires a handler edge");
        return 0;
    }
    destination = c->states + (size_t)target * c->method->registers_size;
    if (!instruction->reached) {
        memcpy(destination, state, c->method->registers_size * sizeof(*state));
        instruction->reached = 1;
        changed = 1;
    } else
        for (r = 0; r < c->method->registers_size; ++r) {
            uint16_t merged = jd_merge(destination[r], state[r]);
            if (merged != destination[r]) {
                destination[r] = merged;
                changed = 1;
            }
        }
    if (changed && !instruction->queued) {
        c->queue[*tail] = target;
        *tail = (*tail + 1) % c->count;
        ++*pending;
        instruction->queued = 1;
    }
    return 1;
}

static int jd_need_int(jd_context *c, uint16_t type, uint32_t pc)
{
    if (jd_is_int(type)) return 1;
    jd_error(c, type == JD_UNSET ? XXDECOMPILER_INVALID_IMAGE : XXDECOMPILER_UNSUPPORTED, pc,
             type == JD_UNSET ? "read of uninitialized DEX register" : "register is not proven to contain an int32 value");
    return 0;
}
static int jd_need_ref(jd_context *c, uint16_t type, uint32_t pc)
{
    if (jd_is_reference(type)) return 1;
    jd_error(c, type == JD_UNSET ? XXDECOMPILER_INVALID_IMAGE : XXDECOMPILER_UNSUPPORTED, pc,
             type == JD_UNSET ? "read of uninitialized DEX register" : "register is not proven to contain an object reference");
    return 0;
}
/* A wide value always owns the next word. A write to either word
 * breaks the proof on the next read. Check sources before writing to
 * permit move-wide v1,v0 and other overlapping pairs. */
static int jd_pair_ok(jd_context *c, const uint16_t *state, uint32_t reg, uint32_t pc)
{
    if (reg + 1 < c->method->registers_size && jd_pair(state[reg]) && state[reg + 1] == JD_HIGH) return 1;
    jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "DEX wide operand requires an intact register pair");
    return 0;
}
static int jd_put(jd_context *c, uint16_t *state, uint32_t reg, uint16_t type, uint32_t pc)
{
    if (jd_pair(type)) {
        if (reg + 1 >= c->method->registers_size) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "DEX wide result exceeds the register file");
            return 0;
        }
        c->has_wide = true;
        state[reg + 1] = JD_HIGH;
    }
    state[reg] = type;
    if (type) return 1;
    jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "unsupported DEX register type");
    return 0;
}
static int jd_expected(jd_context *c, const uint16_t *state, uint32_t reg, xxdecompiler_type wanted, uint32_t pc)
{
    uint16_t type = state[reg];
    if (jd_wide(wanted) && !jd_pair_ok(c, state, reg, pc)) return 0;
    if (jd_assignable(type, wanted)) return 1;
    jd_error(c, type == JD_UNSET ? XXDECOMPILER_INVALID_IMAGE : XXDECOMPILER_UNSUPPORTED, pc, "register type cannot be proven assignable to the required source type");
    return 0;
}
static int jd_field_opcode(uint32_t op, xxdecompiler_type type)
{
    unsigned kind = (op - 0x52) % 7;
    if (kind == 0) return type.kind == XXDECOMPILER_TYPE_I4 || type.kind == XXDECOMPILER_TYPE_F4;
    if (kind == 1) return jd_wide(type);
    if (kind == 2) return jd_reference_type(type);
    return kind == 3   ? type.kind == XXDECOMPILER_TYPE_BOOL
           : kind == 4 ? type.kind == XXDECOMPILER_TYPE_I1
           : kind == 5 ? type.kind == XXDECOMPILER_TYPE_U2
           : kind == 6 ? type.kind == XXDECOMPILER_TYPE_I2
                       : 0;
}
static size_t jd_call_count(const xxbyte_instruction *instruction)
{
    if (instruction->operand_count && instruction->operands[0].type == XXBYTE_OPERAND_REGISTER_RANGE) return (size_t)instruction->operands[0].extra;
    return instruction->operand_count ? instruction->operand_count - 1 : 0;
}
static uint32_t jd_call_register(const xxbyte_instruction *instruction, size_t index)
{
    return instruction->operands[0].type == XXBYTE_OPERAND_REGISTER_RANGE ? (uint32_t)instruction->operands[0].value + (uint32_t)index
                                                                          : (uint32_t)instruction->operands[index].value;
}
/* Incoming arguments occupy the high registers. Resolve a straight-line
 * prefix of argument copies and constants without moving any side effects
 * before the call. Keep those register writes for subsequent body uses. */
static int jd_initializer(jd_context *c)
{
    const xxdecompiler_method *m = c->method;
    if (!(m->flags & XXDECOMPILER_METHOD_CONSTRUCTOR) || java_static_block(m)) return 1;
    const size_t self = m->registers_size - m->ins_size;
    const java_init_value *values[255];
    java_init_value converted[255];
    java_init_value *registers = calloc(m->registers_size, sizeof(*registers));
    uint32_t pc = 0;
    if (!registers) {
        jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, 0, "cannot allocate DEX constructor arguments");
        return 0;
    }
    size_t input = self + 1;
    for (size_t p = 0; p < m->parameter_count; ++p) {
        java_init_value *v = registers + input;
        input += jd_wide(m->parameters[p].type) ? 2 : 1;
        v->type = m->parameters[p].type;
        snprintf(v->expression, sizeof(v->expression), "arg%zu", p);
    }
    for (size_t i = 0; i < c->count; ++i) {
        jd_instruction *in = c->instructions + i;
        const xxbyte_instruction *d = &in->decoded;
        const uint32_t op = d->opcode;
        pc = (uint32_t)d->address;
        if (i && in->leader) break;
        if (!op) continue;
        if (op == 0x70 || op == 0x76) {
            size_t count = jd_call_count(d);
            if (!count || count > 255 || jd_call_register(d, 0) != self ||
                !jd_resolve(c, in, XXDECOMPILER_SYMBOL_METHOD, (uint32_t)d->operands[d->operand_count - 1].value)) break;
            size_t k = 1, n = 0;
            while (k < count && n < in->symbol.parameter_count && in->symbol.parameters) {
                uint32_t reg = jd_call_register(d, k++);
                if (jd_wide(in->symbol.parameters[n])) {
                    if (k >= count || jd_call_register(d, k) != reg + 1) break;
                    ++k;
                }
                values[n] = registers + reg;
                xxdecompiler_type type = in->symbol.parameters[n];
                if ((type.kind == XXDECOMPILER_TYPE_F4 && values[n]->type.kind == XXDECOMPILER_TYPE_I4) ||
                    (type.kind == XXDECOMPILER_TYPE_F8 && values[n]->type.kind == XXDECOMPILER_TYPE_I8)) {
                    converted[n] = (java_init_value){.type = type};
                    int size = snprintf(converted[n].expression, sizeof(converted[n].expression), "%s(%s)",
                                        type.kind == XXDECOMPILER_TYPE_F4 ? "Float.intBitsToFloat" : "Double.longBitsToDouble", values[n]->expression);
                    if (size < 0 || (size_t)size >= sizeof(converted[n].expression)) break;
                    values[n] = &converted[n];
                }
                ++n;
            }
            if (k == count && java_initializer_call(&c->initializer, m, &in->symbol, values, n)) c->chain = in;
            break;
        }
        if (d->operand_count < 2 || d->operands[0].type != XXBYTE_OPERAND_REGISTER || (size_t)d->operands[0].value == self) break;
        java_init_value *v = registers + d->operands[0].value;
        const uint32_t source = (uint32_t)d->operands[1].value;
        if (op >= 1 && op <= 9) *v = registers[source];
        else if (op >= 0x12 && op <= 0x15) {
            *v = (java_init_value){.type = {XXDECOMPILER_TYPE_I4, NULL}};
            v->dex_zero = !source;
            snprintf(v->expression, sizeof(v->expression), "%d", (int32_t)source);
        } else if (op >= 0x16 && op <= 0x19) {
            *v = (java_init_value){.type = {XXDECOMPILER_TYPE_I8, NULL}};
            snprintf(v->expression, sizeof(v->expression), "0x%016" PRIx64 "L", (uint64_t)d->operands[1].value);
        } else if (op == 0x1a || op == 0x1b) {
            if (!jd_resolve(c, in, XXDECOMPILER_SYMBOL_STRING, source)) break;
            *v = (java_init_value){.type = in->symbol.type, .literal = in->symbol.text, .length = in->symbol.text_size};
        } else if ((op == 0xd0 || op == 0xd8) && registers[source].type.kind == XXDECOMPILER_TYPE_I4) {
            java_init_value sum = {.type = {XXDECOMPILER_TYPE_I4, NULL}};
            int size = snprintf(sum.expression, sizeof(sum.expression), "(%s + %d)", registers[source].expression, (int32_t)d->operands[2].value);
            if (size < 0 || (size_t)size >= sizeof(sum.expression)) break;
            *v = sum;
        } else break;
    }
    free(registers);
    if (!c->chain) {
        if (!c->result->status)
            jd_error(c, c->initializer.status ? c->initializer.status : XXDECOMPILER_UNSUPPORTED, pc,
                     "DEX constructor requires a direct this(...) or super(...) invocation with representable arguments");
        return 0;
    }
    return 1;
}
static int jd_array_element(jd_context *c, uint16_t type, xxdecompiler_type *element)
{
    const char *name;
    size_t length;
    if (type < JD_OBJECT || c->types[type].kind != XXDECOMPILER_TYPE_ARRAY) return 0;
    name = c->types[type].name;
    if (!name) return 0;
    length = strlen(name);
    memset(element, 0, sizeof(*element));
    element->kind = XXDECOMPILER_TYPE_UNSUPPORTED;
    if (!strcmp(name, "int[]")) element->kind = XXDECOMPILER_TYPE_I4;
    else if (!strcmp(name, "long[]")) element->kind = XXDECOMPILER_TYPE_I8;
    else if (!strcmp(name, "float[]")) element->kind = XXDECOMPILER_TYPE_F4;
    else if (!strcmp(name, "double[]")) element->kind = XXDECOMPILER_TYPE_F8;
    else if (!strcmp(name, "boolean[]")) element->kind = XXDECOMPILER_TYPE_BOOL;
    else if (!strcmp(name, "byte[]")) element->kind = XXDECOMPILER_TYPE_I1;
    else if (!strcmp(name, "char[]")) element->kind = XXDECOMPILER_TYPE_U2;
    else if (!strcmp(name, "short[]")) element->kind = XXDECOMPILER_TYPE_I2;
    else if (!strcmp(name, "java.lang.String[]")) element->kind = XXDECOMPILER_TYPE_STRING;
    else if (!strcmp(name, "java.lang.Object[]")) {
        element->kind = XXDECOMPILER_TYPE_OBJECT;
        element->name = "java.lang.Object";
    }
    /* Other reference vectors require an element name with its own lifetime;
       the method adapter can resolve them through new-array's type symbol. */
    return length >= 2 && element->kind != XXDECOMPILER_TYPE_UNSUPPORTED;
}
static int jd_array_opcode(uint32_t op, xxdecompiler_type element)
{
    unsigned kind = op >= 0x4b ? op - 0x4b : op - 0x44;
    return kind == 0   ? element.kind == XXDECOMPILER_TYPE_I4 || element.kind == XXDECOMPILER_TYPE_F4
           : kind == 1 ? jd_wide(element)
           : kind == 2 ? jd_reference_type(element)
           : kind == 3 ? element.kind == XXDECOMPILER_TYPE_BOOL
           : kind == 4 ? element.kind == XXDECOMPILER_TYPE_I1
           : kind == 5 ? element.kind == XXDECOMPILER_TYPE_U2
           : kind == 6 ? element.kind == XXDECOMPILER_TYPE_I2
                       : 0;
}
/* Only move construction to a matching invoke-direct within the block.
 * Neither a use of the uninitialized reference nor an observable operation
 * may intervene. Constants and independent argument copies are harmless. */
static int jd_allocation(jd_context *c, size_t index, uint32_t reg)
{
    jd_instruction *start = c->instructions + index;
    if (start->symbol.type.kind != XXDECOMPILER_TYPE_OBJECT && start->symbol.type.kind != XXDECOMPILER_TYPE_STRING) return 0;
    for (size_t i = index + 1; i < c->count; ++i) {
        jd_instruction *in = c->instructions + i;
        const xxbyte_instruction *d = &in->decoded;
        const uint32_t op = d->opcode;
        if (in->leader) break;
        if (!op) continue;
        if (op == 0x70 || op == 0x76) {
            if (!jd_call_count(d) || jd_call_register(d, 0) != reg) break;
            in->allocation = start;
            return 1;
        }
        if (!(op >= 0x12 && op <= 0x1b) && !(op >= 1 && op <= 9)) break;
        if (((op >= 4 && op <= 6) || (op >= 0x16 && op <= 0x19)) && (uint32_t)d->operands[0].value + 1 == reg) break;
        if ((uint32_t)d->operands[0].value == reg || (op <= 9 && (uint32_t)d->operands[1].value == reg)) break;
    }
    return 0;
}
static unsigned jd_payload_width(const char *name)
{
    if (!name) return 0;
    if (!strcmp(name, "byte[]") || !strcmp(name, "boolean[]")) return 1;
    if (!strcmp(name, "char[]") || !strcmp(name, "short[]")) return 2;
    if (!strcmp(name, "int[]") || !strcmp(name, "float[]")) return 4;
    if (!strcmp(name, "long[]") || !strcmp(name, "double[]")) return 8;
    return 0;
}
/* The /2addr forms share their type signatures with the three-register
 * instructions. Comparisons consume the same operand type on both sides.
 * A long shift keeps its shift count in a single int word. */
typedef struct jd_math {
    xxdecompiler_type_kind input, right, result;
} jd_math;
static jd_math jd_signature(unsigned op)
{
    const xxdecompiler_type_kind i = XXDECOMPILER_TYPE_I4, j = XXDECOMPILER_TYPE_I8;
    const xxdecompiler_type_kind f = XXDECOMPILER_TYPE_F4, d = XXDECOMPILER_TYPE_F8;
    if (op >= 0x2d && op <= 0x31) {
        xxdecompiler_type_kind type = op <= 0x2e ? f : op <= 0x30 ? d : j;
        return (jd_math){type, type, i};
    }
    if (op >= 0x7d && op <= 0x8c) {
        const xxdecompiler_type_kind from[] = {j,j,f,d, i,i,i, j,j,j, f,f,f, d,d,d};
        const xxdecompiler_type_kind to[] = {j,j,f,d, j,f,d, i,f,d, i,j,d, i,j,f};
        return (jd_math){from[op - 0x7d], XXDECOMPILER_TYPE_VOID, to[op - 0x7d]};
    }
    if (op >= 0xb0 && op <= 0xcf) op -= 0x20;
    if (op >= 0x9b && op <= 0xaf) {
        xxdecompiler_type_kind type = op <= 0xa5 ? j : op <= 0xaa ? f : d;
        return (jd_math){type, op >= 0xa3 && op <= 0xa5 ? i : type, type};
    }
    return (jd_math){0};
}

static int jd_transfer(jd_context *c, size_t index, uint16_t *state)
{
    jd_instruction *in = &c->instructions[index];
    xxbyte_instruction *d = &in->decoded;
    uint32_t op = d->opcode, pc = (uint32_t)d->address;
    uint32_t a = d->operand_count ? (uint32_t)d->operands[0].value : 0;
    uint32_t b = d->operand_count > 1 ? (uint32_t)d->operands[1].value : 0;
    uint32_t r = d->operand_count > 2 ? (uint32_t)d->operands[2].value : 0;
    if (in == c->chain) {
        size_t word = 1;
        if (state[jd_call_register(d, 0)] != JD_THIS) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "DEX constructor receiver was overwritten");
            return 0;
        }
        for (size_t p = 0; p < in->symbol.parameter_count; ++p) {
            xxdecompiler_type type = in->symbol.parameters[p];
            if (!jd_expected(c, state, jd_call_register(d, word), type, pc)) return 0;
            word += jd_wide(type) ? 2 : 1;
        }
        return 1;
    }
    if (op == 0x00 || (op >= 0x28 && op <= 0x2a)) return 1;
    if (op == 0x0d) return jd_put(c, state, a, JD_OBJECT, pc);
    if (op == 0x1d || op == 0x1e) {
        if (c->handlers.kind != JAVA_SYNCHRONIZED || index != (op == 0x1d ? c->handlers.enter : c->handlers.leave)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "DEX monitor requires a matched lexical cleanup");
            return 0;
        }
        return jd_need_ref(c, state[a], pc);
    }
    if (op >= 0x01 && op <= 0x03) {
        if (state[b] != JD_FLOAT && !jd_need_int(c, state[b], pc)) return 0;
        state[a] = state[b];
        return 1;
    }
    if (op >= 0x04 && op <= 0x06) return jd_pair_ok(c, state, b, pc) && jd_put(c, state, a, state[b], pc);
    if (op >= 0x07 && op <= 0x09) {
        if (!jd_need_ref(c, state[b], pc)) return 0;
        state[a] = state[b] == JD_ZERO ? JD_NULL : state[b];
        return 1;
    }
    if (op >= 0x0a && op <= 0x0c) {
        const xxbyte_instruction *prev = index ? &c->instructions[index - 1].decoded : NULL;
        if (!prev || in->leader || !c->instructions[index - 1].value_type ||
            (!(prev->group & XXBYTE_GROUP_CALL) && prev->opcode != 0x24 && prev->opcode != 0x25)) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "move-result is not immediately after a supported invocation");
            return 0;
        }
        in->value_type = c->instructions[index - 1].value_type;
        if ((op == 0x0b) != jd_pair(in->value_type) || (op == 0x0c) != (in->value_type >= JD_OBJECT)) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "DEX move-result opcode disagrees with invocation result");
            return 0;
        }
        return jd_put(c, state, a, in->value_type, pc);
    }
    if (op == 0x0e) {
        if (c->method->return_type.kind == XXDECOMPILER_TYPE_VOID) return 1;
        jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "return-void disagrees with method return type");
        return 0;
    }
    if (op >= 0x0f && op <= 0x11) {
        if ((op == 0x10) != jd_wide(c->method->return_type) || (op == 0x11) != jd_reference_type(c->method->return_type)) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "DEX return opcode disagrees with method return type");
            return 0;
        }
        return jd_expected(c, state, a, c->method->return_type, pc);
    }
    if (op >= 0x12 && op <= 0x15) {
        state[a] = d->operands[1].value ? JD_BITS : JD_ZERO;
        return 1;
    }
    if (op >= 0x16 && op <= 0x19) return jd_put(c, state, a, JD_WIDE, pc);
    if (op == 0x1a || op == 0x1b) {
        xxdecompiler_type string_type;
        string_type.kind = XXDECOMPILER_TYPE_STRING;
        string_type.name = "java.lang.String";
        if (!jd_resolve(c, in, XXDECOMPILER_SYMBOL_STRING, b)) return 0;
        if (!in->symbol.text && in->symbol.text_size) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "string symbol has no bytes");
            return 0;
        }
        state[a] = jd_type(c, string_type);
        return state[a] != JD_UNSET;
    }
    if (op == 0x1c || op == 0x22) {
        if (!jd_resolve(c, in, XXDECOMPILER_SYMBOL_TYPE, b)) return 0;
        if (op == 0x1c) {
            state[a] = jd_type(c, (xxdecompiler_type){XXDECOMPILER_TYPE_OBJECT, "java.lang.Class"});
            return state[a] != JD_UNSET;
        }
        if (!jd_allocation(c, index, a)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "DEX new-instance requires a matching direct constructor in the same block");
            return 0;
        }
        state[a] = JD_UNSET; /* Only the matching constructor defines the reference. */
        return 1;
    }
    if (op == 0x24 || op == 0x25) {
        xxdecompiler_type element;
        if (!jd_resolve(c, in, XXDECOMPILER_SYMBOL_TYPE, (uint32_t)d->operands[d->operand_count - 1].value)) return 0;
        in->value_type = jd_type(c, in->symbol.type);
        if (!jd_array_element(c, in->value_type, &element) || jd_wide(element)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "unsupported filled-new-array element type");
            return 0;
        }
        for (size_t i = 0; i < jd_call_count(d); ++i)
            if (!jd_expected(c, state, jd_call_register(d, i), element, pc)) return 0;
        c->calls = 1;
        return 1;
    }
    if (op == 0x26) {
        const xxbyte_instruction *payload = &c->instructions[in->payload].decoded;
        unsigned width = state[a] >= JD_OBJECT && c->types[state[a]].kind == XXDECOMPILER_TYPE_ARRAY ? jd_payload_width(c->types[state[a]].name) : 0;
        if (!width || payload->operands[0].value != width || payload->size < 8 || payload->table_count > (payload->size - 8) / width) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "fill-array-data width or count disagrees with the destination array");
            return 0;
        }
        /* Fuse a fresh vector only when the allocation has the exact
         * payload length. Other destinations may have aliases or a tail. */
        if (index >= 2 && !in->leader && !c->instructions[index - 1].leader) {
            const xxbyte_instruction *length = &c->instructions[index - 2].decoded, *array = &c->instructions[index - 1].decoded;
            if (array->opcode == 0x23 && array->operands[0].value == a && length->opcode >= 0x12 && length->opcode <= 0x15 &&
                length->operands[0].value == array->operands[1].value && length->operands[1].value == payload->table_count)
                c->instructions[index - 1].array_literal = in->array_literal = true;
        }
        return 1;
    }
    if (op == 0x27) return jd_need_ref(c, state[a], pc);
    if (op == 0x1f || op == 0x20 || op == 0x23) {
        uint32_t token = op == 0x1f ? b : r;
        if (!jd_resolve(c, in, XXDECOMPILER_SYMBOL_TYPE, token)) return 0;
        if (!jd_reference_type(in->symbol.type)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "type opcode requires a proven reference type");
            return 0;
        }
        if (op == 0x1f) {
            if (!jd_need_ref(c, state[a], pc)) return 0;
            state[a] = jd_type(c, in->symbol.type);
        } else if (op == 0x20) {
            if (!jd_need_ref(c, state[b], pc)) return 0;
            state[a] = JD_INT;
        } else {
            if (in->symbol.type.kind != XXDECOMPILER_TYPE_ARRAY) {
                jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "new-array symbol is not a vector type");
                return 0;
            }
            if (!jd_need_int(c, state[b], pc)) return 0;
            state[a] = jd_type(c, in->symbol.type);
        }
        if (state[a] == JD_UNSET) {
            jd_error(c, XXDECOMPILER_LIMIT_REACHED, pc, "source type limit reached");
            return 0;
        }
        return 1;
    }
    if (op == 0x21) {
        if (!jd_need_ref(c, state[b], pc)) return 0;
        if (state[b] < JD_OBJECT || c->types[state[b]].kind != XXDECOMPILER_TYPE_ARRAY) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "array-length operand has no proven array type");
            return 0;
        }
        state[a] = JD_INT;
        return 1;
    }
    if (op == 0x2b || op == 0x2c) return jd_need_int(c, state[a], pc);
    if (op >= 0x32 && op <= 0x37) {
        if (jd_is_int(state[a]) && jd_is_int(state[b])) return 1;
        if (op <= 0x33 && jd_is_reference(state[a]) && jd_is_reference(state[b])) return 1;
        jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "conditional operands have incompatible or unproven types");
        return 0;
    }
    if (op >= 0x38 && op <= 0x3d) {
        if (jd_is_int(state[a]) || (op <= 0x39 && jd_is_reference(state[a]))) return 1;
        jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "zero comparison has an unproven operand type");
        return 0;
    }
    if (op >= 0x44 && op <= 0x51) {
        xxdecompiler_type element;
        if (!jd_need_int(c, state[r], pc) || !jd_need_ref(c, state[b], pc)) return 0;
        if (!jd_array_element(c, state[b], &element) || !jd_array_opcode(op, element)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "array element type cannot be proven for this opcode");
            return 0;
        }
        if (op >= 0x4b) return jd_expected(c, state, a, element, pc);
        return jd_put(c, state, a, jd_type(c, element), pc);
    }
    if (op >= 0x52 && op <= 0x6d) {
        int is_static = op >= 0x60, store = (op >= 0x59 && op <= 0x5f) || op >= 0x67;
        xxdecompiler_type owner;
        if (!jd_resolve(c, in, XXDECOMPILER_SYMBOL_FIELD, is_static ? b : r)) return 0;
        if (!jd_field_opcode(op, in->symbol.type) || !in->symbol.owner || !in->symbol.name ||
            (!(in->symbol.flags & XXDECOMPILER_METHOD_REFERENCE) && !!(in->symbol.flags & XXDECOMPILER_METHOD_STATIC) != !!is_static)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "field opcode or staticness disagrees with resolved field type");
            return 0;
        }
        owner.kind = XXDECOMPILER_TYPE_OBJECT;
        owner.name = in->symbol.owner;
        if (!is_static && !jd_expected(c, state, b, owner, pc)) return 0;
        if (store) return jd_expected(c, state, a, in->symbol.type, pc);
        return jd_put(c, state, a, jd_type(c, in->symbol.type), pc);
    }
    if ((op >= 0x6e && op <= 0x72) || (op >= 0x74 && op <= 0x78)) {
        size_t count = jd_call_count(d), p;
        int is_static = op == 0x71 || op == 0x77;
        uint32_t token = (uint32_t)d->operands[d->operand_count - 1].value;
        xxdecompiler_type owner;
        if (!jd_resolve(c, in, XXDECOMPILER_SYMBOL_METHOD, token)) return 0;
        if (!in->symbol.owner || !in->symbol.name || (in->symbol.flags & XXDECOMPILER_METHOD_UNSUPPORTED) ||
            in->symbol.parameter_count > count || (!is_static && in->symbol.parameter_count == count) || (in->symbol.parameter_count && !in->symbol.parameters)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "invocation has an unsupported signature or argument word count");
            return 0;
        }
        owner.kind = XXDECOMPILER_TYPE_OBJECT;
        owner.name = in->symbol.owner;
        if (in->allocation) {
            const char *name = jd_type_text(in->allocation->symbol.type);
            if (!name || strcmp(name, owner.name) || strcmp(in->symbol.name, "<init>") || in->symbol.type.kind != XXDECOMPILER_TYPE_VOID ||
                (in->symbol.flags & XXDECOMPILER_METHOD_STATIC)) {
                jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "DEX constructor does not match new-instance");
                return 0;
            }
        } else {
            if ((in->symbol.flags & XXDECOMPILER_METHOD_CONSTRUCTOR) || in->symbol.name[0] == '<' || (!is_static && (in->symbol.flags & XXDECOMPILER_METHOD_STATIC)) ||
                ((op == 0x70 || op == 0x76) && (!c->method->owner || strcmp(owner.name, c->method->owner)))) {
                jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "invoke-direct is not a private call or a matched constructor");
                return 0;
            }
            if ((op == 0x6f || op == 0x75) && (state[jd_call_register(d, 0)] != JD_THIS || !c->method->java_superclass ||
                strcmp(c->method->java_superclass, owner.name))) {
                jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "invoke-super requires this and the direct superclass");
                return 0;
            }
            if (!is_static && !jd_expected(c, state, jd_call_register(d, 0), owner, pc)) return 0;
        }
        size_t word = is_static ? 0 : 1;
        for (p = 0; p < in->symbol.parameter_count; ++p) {
            if (word >= count) break;
            uint32_t reg = jd_call_register(d, word++);
            if (!jd_expected(c, state, reg, in->symbol.parameters[p], pc)) return 0;
            if (jd_wide(in->symbol.parameters[p])) {
                if (word >= count || jd_call_register(d, word) != reg + 1) {
                    jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "DEX wide call argument needs two consecutive words");
                    return 0;
                }
                ++word;
            }
        }
        if (p != in->symbol.parameter_count || word != count) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "DEX argument word count disagrees with invocation signature");
            return 0;
        }
        if (in->allocation) {
            uint32_t reg = jd_call_register(d, 0);
            state[reg] = jd_type(c, in->allocation->symbol.type);
            return state[reg] != JD_UNSET;
        }
        in->value_type = in->symbol.type.kind == XXDECOMPILER_TYPE_VOID ? JD_UNSET : jd_type(c, in->symbol.type);
        if (in->symbol.type.kind != XXDECOMPILER_TYPE_VOID && !in->value_type) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "invocation return type is unsupported");
            return 0;
        }
        c->calls = 1;
        return 1;
    }
    jd_math math = jd_signature(op);
    if (math.result) {
        uint32_t left = op >= 0xb0 ? a : b, right = op >= 0xb0 ? b : r;
        if (!jd_expected(c, state, left, (xxdecompiler_type){math.input, NULL}, pc) ||
            (math.right && !jd_expected(c, state, right, (xxdecompiler_type){math.right, NULL}, pc))) return 0;
        return jd_put(c, state, a, jd_type(c, (xxdecompiler_type){math.result, NULL}), pc);
    }
    if (op == 0x7b || op == 0x7c || (op >= 0x8d && op <= 0x8f)) {
        if (!jd_need_int(c, state[b], pc)) return 0;
        state[a] = JD_INT;
        return 1;
    }
    if ((op >= 0x90 && op <= 0x9a) || (op >= 0xb0 && op <= 0xba) || (op >= 0xd0 && op <= 0xe2)) {
        uint32_t left = op >= 0xb0 && op <= 0xba ? a : b;
        if (!jd_need_int(c, state[left], pc) || (op < 0xd0 && !jd_need_int(c, state[op >= 0xb0 ? b : r], pc))) return 0;
        state[a] = JD_INT;
        return 1;
    }
    xdc_fail(c->result, XXDECOMPILER_UNSUPPORTED, pc, "unsupported DEX instruction %s (0x%x)", d->mnemonic, op);
    return 0;
}

static int jd_analyze(jd_context *c)
{
    size_t words = c->method->registers_size, head = 0, tail = 0, pending = 0, i, r;
    uint16_t *initial;
    if (words && c->count > JD_STATE_BYTES / sizeof(uint16_t) / words) {
        jd_error(c, XXDECOMPILER_LIMIT_REACHED, 0, "DEX register-flow storage limit reached");
        return 0;
    }
    c->states = (uint16_t *)calloc(words ? c->count * words : 1, sizeof(*c->states));
    c->scratch = (uint16_t *)calloc(words ? words : 1, sizeof(*c->scratch));
    c->queue = (uint32_t *)malloc(c->count * sizeof(*c->queue));
    if (!c->states || !c->scratch || !c->queue) {
        jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, 0, "cannot allocate DEX register-flow states");
        return 0;
    }
    c->type_count = JD_THIS + 1;
    c->types[JD_OBJECT].kind = XXDECOMPILER_TYPE_OBJECT;
    c->types[JD_OBJECT].name = "java.lang.Object";
    c->work = 0;
    initial = c->scratch;
    r = words - c->method->ins_size;
    if (!(c->method->flags & XXDECOMPILER_METHOD_STATIC)) {
        xxdecompiler_type owner;
        owner.kind = XXDECOMPILER_TYPE_OBJECT;
        owner.name = c->method->owner;
        c->types[JD_THIS] = owner;
        initial[r++] = JD_THIS;
    }
    for (i = 0; i < c->method->parameter_count; ++i) {
        uint16_t type = jd_type(c, c->method->parameters[i].type);
        if (!type) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, 0, "unknown DEX parameter type");
            return 0;
        }
        initial[r++] = type;
        if (jd_pair(type)) {
            initial[r++] = JD_HIGH;
            c->has_wide = true;
        }
    }
    if (!jd_edge(c, 0, initial, &tail, &pending, false)) return 0;
    while (pending) {
        uint32_t index = c->queue[head];
        jd_instruction *in = &c->instructions[index];
        uint32_t op = in->decoded.opcode;
        head = (head + 1) % c->count;
        --pending;
        in->queued = 0;
        if (++c->work > c->count * 64U + 1024U) {
            jd_error(c, XXDECOMPILER_LIMIT_REACHED, (uint32_t)in->decoded.address, "DEX type-flow iteration limit reached");
            return 0;
        }
        memcpy(c->scratch, c->states + (size_t)index * words, words * sizeof(*c->scratch));
        /* A throwing instruction has not yet written its result. */
        if (java_exception_edges(&c->handlers))
            for (size_t j = 0; j < c->handlers.count; ++j) {
                java_clause *t = c->handlers.clauses + j;
                if (index < t->first || index >= t->end) continue;
                t->reached = true;
                if (!jd_edge(c, (uint32_t)t->handler, c->scratch, &tail, &pending, true)) return 0;
            }
        if (!jd_transfer(c, index, c->scratch)) return 0;
        if ((op >= 0x0e && op <= 0x11) || op == 0x27) continue;
        if (op >= 0x28 && op <= 0x2a) {
            if (!jd_edge(c, in->target, c->scratch, &tail, &pending, false)) return 0;
            continue;
        }
        if (op == 0x2b || op == 0x2c) {
            jd_instruction *payload = &c->instructions[in->payload];
            size_t p;
            for (p = 0; p < payload->decoded.table_count; ++p) {
                int64_t key, target;
                uint32_t destination;
                xxbyte_switch_entry(&payload->decoded, (uint32_t)p, &key, &target);
                destination = jd_target(c, (int64_t)in->decoded.address + target, 0);
                if (!jd_edge(c, destination, c->scratch, &tail, &pending, false)) return 0;
            }
        } else if (op >= 0x32 && op <= 0x3d) {
            if (!jd_edge(c, in->target, c->scratch, &tail, &pending, false)) return 0;
        }
        if (!jd_edge(c, index + 1, c->scratch, &tail, &pending, false)) return 0;
    }
    return 1;
}

/* Distinguish invalid source components from a failed allocation. */
static int jd_check_type_name(jd_context *c, xxdecompiler_type type)
{
    const char *part = type.name;
    if ((type.kind != XXDECOMPILER_TYPE_OBJECT && type.kind != XXDECOMPILER_TYPE_ARRAY) || !part || !*part) return 1;
    for (;;) {
        size_t length = strcspn(part, ".+[]");
        if (!length || length > 65536) break;
        part += length;
        if (*part == '.' || *part == '+') {
            ++part;
            continue;
        }
        while (*part == '[' && part[1] == ']') part += 2;
        if (!*part) return 1;
        break;
    }
    c->output.status = jd_error(c, XXDECOMPILER_UNSUPPORTED, 0, "type has no Java source spelling");
    return 0;
}
static int jd_source_type(jd_context *c, xxdecompiler_type type)
{
    char *name;
    int okay;
    if (!jd_check_type_name(c, type)) return 0;
    name = xdc_type_name(type, XXDECOMPILER_JAVA);
    if (!name) {
        c->output.status = XXDECOMPILER_OUT_OF_MEMORY;
        jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, 0, "cannot allocate Java type name");
        return 0;
    }
    okay = xdc_append(&c->output, name);
    free(name);
    return okay;
}
static int jd_expression(jd_context *c, uint16_t source, uint32_t reg, xxdecompiler_type wanted)
{
    if (wanted.kind == XXDECOMPILER_TYPE_I8) return xdc_printf(&c->output, "__xdc_w%u", reg);
    if (wanted.kind == XXDECOMPILER_TYPE_F4) return xdc_printf(&c->output, "Float.intBitsToFloat(__xdc_v%u)", reg);
    if (wanted.kind == XXDECOMPILER_TYPE_F8) return xdc_printf(&c->output, "Double.longBitsToDouble(__xdc_w%u)", reg);
    if (jd_int_type(wanted)) {
        if (wanted.kind == XXDECOMPILER_TYPE_BOOL) return xdc_printf(&c->output, "(__xdc_v%u != 0)", reg);
        if (wanted.kind != XXDECOMPILER_TYPE_I4) {
            if (!xdc_append(&c->output, "(") || !jd_source_type(c, wanted) || !xdc_append(&c->output, ")")) return 0;
        }
        return xdc_printf(&c->output, "__xdc_v%u", reg);
    }
    /* Null must keep its declared type for overload resolution, and a
       typed receiver must perform its null check at the access itself. */
    if (source == JD_ZERO || source == JD_NULL)
        return xdc_append(&c->output, "((") && jd_source_type(c, wanted) && xdc_append(&c->output, ")null)");
    return xdc_append(&c->output, "((") && jd_source_type(c, wanted) && xdc_printf(&c->output, ")__xdc_o%u)", reg);
}
static int jd_receiver(jd_context *c, uint16_t source, uint32_t reg, const char *owner)
{
    xxdecompiler_type type;
    type.kind = XXDECOMPILER_TYPE_OBJECT;
    type.name = owner;
    return jd_expression(c, source, reg, type);
}
/* DEX constants are untyped bit patterns. Preserve them in int / long
 * storage until the consuming instruction gives them a numeric type. */
static char jd_register(xxdecompiler_type type)
{
    return jd_reference_type(type) ? 'o' : jd_wide(type) ? 'w' : 'v';
}
static const char *jd_pack(xxdecompiler_type type)
{
    if (type.kind == XXDECOMPILER_TYPE_F4) return "Float.floatToRawIntBits(";
    if (type.kind == XXDECOMPILER_TYPE_F8) return "Double.doubleToRawLongBits(";
    return type.kind == XXDECOMPILER_TYPE_BOOL ? "(" : "";
}
static const char *jd_pack_suffix(xxdecompiler_type type)
{
    if (type.kind == XXDECOMPILER_TYPE_BOOL) return " ? 1 : 0)";
    return type.kind == XXDECOMPILER_TYPE_F4 || type.kind == XXDECOMPILER_TYPE_F8 ? ")" : "";
}
static int jd_load_prefix(jd_context *c, uint32_t destination, xxdecompiler_type type)
{
    return xdc_printf(&c->output, "        __xdc_%c%u = %s", jd_register(type), destination, jd_pack(type));
}
static int jd_load_suffix(jd_context *c, xxdecompiler_type type)
{
    return xdc_printf(&c->output, "%s;\n", jd_pack_suffix(type));
}
static int jd_emit_call(jd_context *c, jd_instruction *in, const uint16_t *state)
{
    const xxbyte_instruction *d = &in->decoded;
    size_t p;
    int is_static = d->opcode == 0x71 || d->opcode == 0x77;
    char *name = xdc_identifier(in->symbol.name, XXDECOMPILER_JAVA);
    xxdecompiler_type owner;
    if (!name) {
        jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, (uint32_t)d->address, "cannot allocate method identifier");
        return 0;
    }
    if (!xdc_append(&c->output, "        ")) {
        free(name);
        return 0;
    }
    if (in->value_type)
        xdc_printf(&c->output, "__xdc_%sResult = %s", jd_reference_type(in->symbol.type) ? "object" : jd_wide(in->symbol.type) ? "wide" : "int",
                   jd_pack(in->symbol.type));
    owner.kind = XXDECOMPILER_TYPE_OBJECT;
    owner.name = in->symbol.owner;
    if (in->allocation) {
        xdc_printf(&c->output, "__xdc_o%u = new ", jd_call_register(d, 0));
        jd_source_type(c, owner);
        xdc_append(&c->output, "(");
    } else {
        if (is_static) jd_source_type(c, owner);
        else if (d->opcode == 0x6f || d->opcode == 0x75) xdc_append(&c->output, "super");
        else if ((d->opcode == 0x70 || d->opcode == 0x76) && state[jd_call_register(d, 0)] == JD_THIS) xdc_append(&c->output, "this");
        else {
            uint32_t reg = jd_call_register(d, 0);
            jd_receiver(c, state[reg], reg, in->symbol.owner);
        }
        xdc_printf(&c->output, ".%s(", name);
    }
    free(name);
    size_t word = is_static ? 0 : 1;
    for (p = 0; p < in->symbol.parameter_count; ++p) {
        uint32_t reg = jd_call_register(d, word);
        word += jd_wide(in->symbol.parameters[p]) ? 2 : 1;
        if (p) xdc_append(&c->output, ", ");
        if (!jd_expression(c, state[reg], reg, in->symbol.parameters[p])) return 0;
    }
    xdc_append(&c->output, ")");
    return jd_load_suffix(c, in->symbol.type);
}
static int jd_emit_field(jd_context *c, jd_instruction *in, const uint16_t *state)
{
    const xxbyte_instruction *d = &in->decoded;
    uint32_t op = d->opcode, a = (uint32_t)d->operands[0].value, b = (uint32_t)d->operands[1].value;
    int is_static = op >= 0x60, store = (op >= 0x59 && op <= 0x5f) || op >= 0x67;
    char *name = xdc_identifier(in->symbol.name, XXDECOMPILER_JAVA);
    xxdecompiler_type owner;
    if (!name) {
        jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, (uint32_t)d->address, "cannot allocate field identifier");
        return 0;
    }
    if (store) xdc_append(&c->output, "        ");
    else jd_load_prefix(c, a, in->symbol.type);
    owner.kind = XXDECOMPILER_TYPE_OBJECT;
    owner.name = in->symbol.owner;
    if (is_static && store && java_static_block(c->method) && !strcmp(owner.name, c->method->owner)) xdc_append(&c->output, name);
    else {
        if (is_static) jd_source_type(c, owner);
        else if (state[b] == JD_THIS && !strcmp(owner.name, c->method->owner))
            xdc_append(&c->output, "this");
        else jd_receiver(c, state[b], b, in->symbol.owner);
        xdc_printf(&c->output, ".%s", name);
    }
    free(name);
    if (store) {
        xdc_append(&c->output, " = ");
        jd_expression(c, state[a], a, in->symbol.type);
        return xdc_append(&c->output, ";\n");
    }
    return jd_load_suffix(c, in->symbol.type);
}
static const char *jd_binary_operator(unsigned operation)
{
    static const char *const operations[] = {"+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>", ">>>"};
    return operation < sizeof(operations) / sizeof(operations[0]) ? operations[operation] : NULL;
}
static int jd_emit_array_literal(jd_context *c, jd_instruction *in, const uint16_t *state)
{
    const xxbyte_instruction *d = &in->decoded;
    if (d->opcode != 0x26) {
        xxdecompiler_type element;
        if (!jd_array_element(c, in->value_type, &element)) return 0;
        xdc_append(&c->output, "        __xdc_objectResult = new ");
        if (!jd_source_type(c, in->symbol.type)) return 0;
        xdc_append(&c->output, " {");
        for (size_t i = 0; i < jd_call_count(d); ++i) {
            uint32_t reg = jd_call_register(d, i);
            if (i) xdc_append(&c->output, ", ");
            if (!jd_expression(c, state[reg], reg, element)) return 0;
        }
        return xdc_append(&c->output, "};\n");
    }
    const xxbyte_instruction *payload = &c->instructions[in->payload].decoded;
    const uint32_t reg = (uint32_t)d->operands[0].value;
    const char *name = c->types[state[reg]].name;
    const unsigned width = jd_payload_width(name);
    if (in->array_literal) xdc_printf(&c->output, "        __xdc_o%u = ", reg);
    else xdc_append(&c->output, "        java.lang.System.arraycopy(");
    xdc_printf(&c->output, "new %s {", name);
    for (size_t i = 0; i < payload->table_count && !c->output.status; ++i) {
        uint64_t bits = 0;
        for (unsigned k = 0; k < width; ++k) bits |= (uint64_t)payload->code[8 + i * width + k] << (8 * k);
        if (i) xdc_append(&c->output, ", ");
        if (!strcmp(name, "boolean[]")) xdc_append(&c->output, bits ? "true" : "false");
        else if (!strcmp(name, "float[]")) xdc_printf(&c->output, "Float.intBitsToFloat(0x%08x)", (unsigned)bits);
        else if (!strcmp(name, "double[]")) xdc_printf(&c->output, "Double.longBitsToDouble(0x%016llxL)", (unsigned long long)bits);
        else if (width == 8) xdc_printf(&c->output, "0x%016llxL", (unsigned long long)bits);
        else if (width == 4) xdc_printf(&c->output, "%d", (int32_t)bits);
        else xdc_printf(&c->output, "(%.*s)0x%x", (int)strlen(name) - 2, name, (unsigned)bits);
    }
    if (in->array_literal) return xdc_append(&c->output, "};\n");
    return xdc_printf(&c->output, "}, 0, __xdc_o%u, 0, %u);\n", reg, payload->table_count);
}
static int jd_emit_throw(jd_context *c, uint32_t reg, uint16_t type)
{
    if (type == JD_ZERO || type == JD_NULL) return xdc_append(&c->output, "        throw null;\n");
    if (c->handlers.kind == JAVA_DISPATCH)
        return xdc_printf(&c->output, "        throw new __xdc_Throw().pass((java.lang.Throwable)__xdc_o%u);\n", reg);
    for (size_t i = 0; i < c->method->declared_exception_count; ++i) {
        xxdecompiler_type exception = {XXDECOMPILER_TYPE_OBJECT, c->method->declared_exceptions[i]};
        if (!xdc_printf(&c->output, "        if (__xdc_o%u instanceof ", reg) || !jd_source_type(c, exception) ||
            !xdc_append(&c->output, ") throw (") || !jd_source_type(c, exception) || !xdc_printf(&c->output, ")__xdc_o%u;\n", reg)) return 0;
    }
    xdc_printf(&c->output, "        if (__xdc_o%u instanceof java.lang.Error) throw (java.lang.Error)__xdc_o%u;\n", reg, reg);
    return xdc_printf(&c->output, "        throw (java.lang.RuntimeException)__xdc_o%u;\n", reg);
}
static int jd_emit_math(jd_context *c, jd_math m, unsigned op, uint32_t dst, uint32_t left, uint32_t right)
{
    xxdecompiler_type input = {m.input, NULL}, result = {m.result, NULL};
    if (!jd_load_prefix(c, dst, result)) return 0;
    if (op <= 0x31) {
        /* cmpl chooses -1 for unordered, cmpg chooses +1. Both signs
         * of zero compare equal, unlike Float.compare/Double.compare. */
        bool greater = op == 0x2e || op == 0x30;
        if (!jd_expression(c, 0, left, input) || !xdc_append(&c->output, greater ? " < " : " > ") ||
            !jd_expression(c, 0, right, input) || !xdc_append(&c->output, greater ? " ? -1 : " : " ? 1 : ") ||
            !jd_expression(c, 0, left, input) || !xdc_append(&c->output, " == ") ||
            !jd_expression(c, 0, right, input) || !xdc_append(&c->output, greater ? " ? 0 : 1" : " ? 0 : -1")) return 0;
    } else if (op <= 0x80) {
        if (!xdc_append(&c->output, op == 0x7e ? "~" : "-") || !jd_expression(c, 0, left, input)) return 0;
    } else if (op <= 0x8c) {
        if (!xdc_append(&c->output, "(") || !jd_source_type(c, result) || !xdc_append(&c->output, ")") ||
            !jd_expression(c, 0, left, input)) return 0;
    } else {
        if (op >= 0xb0) op -= 0x20;
        unsigned offset = op <= 0xa5 ? 0x9b : op <= 0xaa ? 0xa6 : 0xab;
        if (!jd_expression(c, 0, left, input) || !xdc_printf(&c->output, " %s ", jd_binary_operator(op - offset)) ||
            !jd_expression(c, 0, right, (xxdecompiler_type){m.right, NULL})) return 0;
    }
    return jd_load_suffix(c, result);
}
static int jd_emit_instruction(jd_context *c, size_t index)
{
    jd_instruction *in = &c->instructions[index];
    xxbyte_instruction *d = &in->decoded;
    const uint16_t *state = c->states + index * c->method->registers_size;
    uint32_t op = d->opcode, a = d->operand_count ? (uint32_t)d->operands[0].value : 0;
    uint32_t b = d->operand_count > 1 ? (uint32_t)d->operands[1].value : 0;
    uint32_t r = d->operand_count > 2 ? (uint32_t)d->operands[2].value : 0;
    if (op == 0 || in == c->chain || op == 0x22 || (op == 0x23 && in->array_literal)) return 1;
    if (op == 0x1c) return xdc_printf(&c->output, "        __xdc_o%u = ", a) && jd_source_type(c, in->symbol.type) && xdc_append(&c->output, ".class;\n");
    if (op >= 0x24 && op <= 0x26) return jd_emit_array_literal(c, in, state);
    if (op == 0x27) return jd_emit_throw(c, a, state[a]);
    if (op == 0x0d) return xdc_printf(&c->output, "        __xdc_o%u = __xdc_caught;\n", a);
    if (op == 0x1d) return xdc_printf(&c->output, "    synchronized (__xdc_o%u) {\n", a);
    if (op == 0x1e) return xdc_append(&c->output, "    }\n");
    if (op == 0x0e && c->chain && !c->control_flow && index + 1 == c->count) return 1;
    if (op == 0x0e && java_static_block(c->method)) {
        if (index + 1 == c->count) return 1;
        jd_error(c, XXDECOMPILER_UNSUPPORTED, (uint32_t)d->address, "Java static block has an early return");
        return 0;
    }
    if (op >= 1 && op <= 3) {
        xdc_printf(&c->output, "        __xdc_v%u = __xdc_v%u;\n", a, b);
        return state[b] != JD_ZERO || xdc_printf(&c->output, "        __xdc_o%u = null;\n", a);
    }
    if (op >= 4 && op <= 6) return xdc_printf(&c->output, "        __xdc_w%u = __xdc_w%u;\n", a, b);
    if (op >= 7 && op <= 9) {
        if (state[b] == JD_ZERO || state[b] == JD_NULL) return xdc_printf(&c->output, "        __xdc_o%u = null;\n", a);
        return xdc_printf(&c->output, "        __xdc_o%u = __xdc_o%u;\n", a, b);
    }
    if (op == 0x0b) return xdc_printf(&c->output, "        __xdc_w%u = __xdc_wideResult;\n", a);
    if (op == 0x0a || op == 0x0c) return xdc_printf(&c->output, "        __xdc_%c%u = __xdc_%sResult;\n", op == 0x0a ? 'v' : 'o', a, op == 0x0a ? "int" : "object");
    if (op == 0x0e) return xdc_append(&c->output, "        return;\n");
    if (op >= 0x0f && op <= 0x11)
        return xdc_append(&c->output, "        return ") && jd_expression(c, state[a], a, c->method->return_type) && xdc_append(&c->output, ";\n");
    if (op >= 0x12 && op <= 0x15) {
        uint32_t bits = (uint32_t)d->operands[1].value;
        xdc_printf(&c->output, "        __xdc_v%u = 0x%08x;\n", a, bits);
        return bits != 0 || xdc_printf(&c->output, "        __xdc_o%u = null;\n", a);
    }
    if (op >= 0x16 && op <= 0x19)
        return xdc_printf(&c->output, "        __xdc_w%u = 0x%016" PRIx64 "L;\n", a, (uint64_t)d->operands[1].value);
    if (op == 0x1a || op == 0x1b) {
        char *literal = xdc_string_literal(in->symbol.text, in->symbol.text_size, XXDECOMPILER_JAVA);
        if (!literal) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, (uint32_t)d->address, "string cannot be represented as a bounded Java literal");
            return 0;
        }
        xdc_printf(&c->output, "        __xdc_o%u = %s;\n", a, literal);
        free(literal);
        return c->output.status == XXDECOMPILER_OK;
    }
    if (op == 0x1f) {
        xdc_printf(&c->output, "        __xdc_o%u = ", a);
        jd_receiver(c, state[a], a, jd_type_text(in->symbol.type));
        return xdc_append(&c->output, ";\n");
    }
    if (op == 0x20) {
        xdc_printf(&c->output, "        __xdc_v%u = (", a);
        if (state[b] == JD_ZERO || state[b] == JD_NULL) xdc_append(&c->output, "null");
        else xdc_printf(&c->output, "__xdc_o%u", b);
        xdc_append(&c->output, " instanceof ");
        jd_source_type(c, in->symbol.type);
        return xdc_append(&c->output, " ? 1 : 0);\n");
    }
    if (op == 0x21) {
        xdc_printf(&c->output, "        __xdc_v%u = ", a);
        jd_expression(c, state[b], b, c->types[state[b]]);
        return xdc_append(&c->output, ".length;\n");
    }
    if (op == 0x23) {
        char *array, *dimension;
        size_t length;
        if (!jd_check_type_name(c, in->symbol.type)) return 0;
        array = xdc_type_name(in->symbol.type, XXDECOMPILER_JAVA);
        if (!array) {
            jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, (uint32_t)d->address, "cannot allocate array type name");
            return 0;
        }
        length = strlen(array);
        if (length < 2 || strcmp(array + length - 2, "[]")) {
            free(array);
            jd_error(c, XXDECOMPILER_UNSUPPORTED, (uint32_t)d->address, "array type has no Java vector spelling");
            return 0;
        }
        dimension = strchr(array, '[');
        if (!dimension || dimension[1] != ']') {
            free(array);
            jd_error(c, XXDECOMPILER_UNSUPPORTED, (uint32_t)d->address, "array type has no Java vector spelling");
            return 0;
        }
        *dimension = 0;
        xdc_printf(&c->output, "        __xdc_o%u = new %s[__xdc_v%u]%s;\n", a, array, b, dimension + 2);
        free(array);
        return c->output.status == XXDECOMPILER_OK;
    }
    if ((op >= 0x28 && op <= 0x2c) || (op >= 0x32 && op <= 0x3d)) return 1; /* emitted by CFG terminator */
    if (op >= 0x44 && op <= 0x51) {
        xxdecompiler_type element;
        int store = op >= 0x4b;
        if (!jd_array_element(c, state[b], &element)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, (uint32_t)d->address, "array type proof was lost before source emission");
            return 0;
        }
        if (store) xdc_append(&c->output, "        ");
        else jd_load_prefix(c, a, element);
        jd_expression(c, state[b], b, c->types[state[b]]);
        xdc_printf(&c->output, "[__xdc_v%u]", r);
        if (store) {
            xdc_append(&c->output, " = ");
            jd_expression(c, state[a], a, element);
            return xdc_append(&c->output, ";\n");
        }
        return jd_load_suffix(c, element);
    }
    if (op >= 0x52 && op <= 0x6d) return jd_emit_field(c, in, state);
    if ((op >= 0x6e && op <= 0x72) || (op >= 0x74 && op <= 0x78)) return jd_emit_call(c, in, state);
    jd_math math = jd_signature(op);
    if (math.result) return jd_emit_math(c, math, op, a, op >= 0xb0 ? a : b, op >= 0xb0 ? b : r);
    if (op == 0x7b || op == 0x7c) return xdc_printf(&c->output, "        __xdc_v%u = %c__xdc_v%u;\n", a, op == 0x7b ? '-' : '~', b);
    if (op >= 0x8d && op <= 0x8f) return xdc_printf(&c->output, "        __xdc_v%u = (%s)__xdc_v%u;\n", a, op == 0x8d ? "byte" : op == 0x8e ? "char" : "short", b);
    if ((op >= 0x90 && op <= 0x9a) || (op >= 0xb0 && op <= 0xba)) {
        unsigned operation = op >= 0xb0 ? op - 0xb0 : op - 0x90;
        return xdc_printf(&c->output, "        __xdc_v%u = __xdc_v%u %s __xdc_v%u;\n", a, op >= 0xb0 ? a : b, jd_binary_operator(operation), op >= 0xb0 ? b : r);
    }
    if (op >= 0xd0 && op <= 0xe2) {
        unsigned operation = op >= 0xd8 ? op - 0xd8 : op - 0xd0;
        uint32_t literal = (uint32_t)d->operands[2].value;
        xdc_printf(&c->output, "        __xdc_literal = 0x%08x;\n", literal);
        if (operation == 1) return xdc_printf(&c->output, "        __xdc_v%u = __xdc_literal - __xdc_v%u;\n", a, b);
        return xdc_printf(&c->output, "        __xdc_v%u = __xdc_v%u %s __xdc_literal;\n", a, b, jd_binary_operator(operation));
    }
    return 0;
}
static int jd_emit_condition(jd_context *c, size_t index, bool invert)
{
    jd_instruction *in = &c->instructions[index];
    xxbyte_instruction *d = &in->decoded;
    const uint16_t *state = c->states + index * c->method->registers_size;
    uint32_t op = d->opcode, a = (uint32_t)d->operands[0].value;
    unsigned comparison = op >= 0x38 ? op - 0x38 : op - 0x32;
    static const char *const operators[] = {"==", "!=", "<", ">=", ">", "<="};
    int reference = !jd_is_int(state[a]);
    if (invert) comparison ^= 1u;
    if (op < 0x38) {
        uint32_t b = (uint32_t)d->operands[1].value;
        reference = !jd_is_int(state[a]) || !jd_is_int(state[b]);
        if (reference && (state[a] == JD_ZERO || state[a] == JD_NULL)) xdc_append(&c->output, "null");
        else xdc_printf(&c->output, "__xdc_%c%u", reference ? 'o' : 'v', a);
        xdc_printf(&c->output, " %s ", operators[comparison]);
        if (reference && (state[b] == JD_ZERO || state[b] == JD_NULL)) return xdc_append(&c->output, "null");
        return xdc_printf(&c->output, "__xdc_%c%u", reference ? 'o' : 'v', b);
    }
    if (reference && (state[a] == JD_NULL || state[a] == JD_ZERO)) xdc_append(&c->output, "null");
    else xdc_printf(&c->output, "__xdc_%c%u", reference ? 'o' : 'v', a);
    return xdc_printf(&c->output, " %s %s", operators[comparison], reference ? "null" : "0");
}
static int jd_emit_flow(jd_context *c, size_t index)
{
    jd_instruction *in = &c->instructions[index];
    uint32_t op = in->decoded.opcode;
    if ((op >= 0x0e && op <= 0x11) || op == 0x27) return 1;
    if (op >= 0x28 && op <= 0x2a) return xdc_printf(&c->output, "        __xdc_pc = %u; continue;\n", (uint32_t)c->instructions[in->target].decoded.address);
    if (op >= 0x32 && op <= 0x3d) {
        xdc_append(&c->output, "        __xdc_pc = (");
        jd_emit_condition(c, index, false);
        return xdc_printf(&c->output, ") ? %u : %u; continue;\n", (uint32_t)c->instructions[in->target].decoded.address,
                          (uint32_t)c->instructions[index + 1].decoded.address);
    }
    if (op == 0x2b || op == 0x2c) {
        jd_instruction *payload = &c->instructions[in->payload];
        size_t p;
        xdc_printf(&c->output, "        switch (__xdc_v%u) {\n", (uint32_t)in->decoded.operands[0].value);
        for (p = 0; p < payload->decoded.table_count; ++p) {
            int64_t key, target;
            xxbyte_switch_entry(&payload->decoded, (uint32_t)p, &key, &target);
            xdc_printf(&c->output, "        case %lld: __xdc_pc = %u; break;\n", (long long)key, (uint32_t)((int64_t)in->decoded.address + target));
        }
        return xdc_printf(&c->output, "        default: __xdc_pc = %u; break;\n        }\n        continue;\n", (uint32_t)c->instructions[index + 1].decoded.address);
    }
    return xdc_printf(&c->output, "        __xdc_pc = %u; continue;\n", (uint32_t)c->instructions[index + 1].decoded.address);
}
static java_block *jd_regions(jd_context *c)
{
    size_t count = 0;
    for (size_t i = 0; i < c->count; ++i) {
        jd_instruction *in = c->instructions + i;
        if (!in->reached || in->decoded.opcode == 0x2b || in->decoded.opcode == 0x2c) return NULL;
        if (in->leader) ++count;
        in->block = (unsigned)(count - 1);
    }
    java_block *flow = calloc(count, sizeof(*flow));
    if (!flow) return NULL;
    for (size_t i = 0; i < c->count; ++i) {
        jd_instruction *in = c->instructions + i;
        java_block *b = flow + in->block;
        uint32_t op = in->decoded.opcode;
        if ((op >= 0x28 && op <= 0x2a) || (op >= 0x32 && op <= 0x3d)) {
            b->kind = op <= 0x2a ? JAVA_JUMP : JAVA_TEST;
            b->target = c->instructions[in->target].block;
        } else if ((op >= 0x0e && op <= 0x11) || op == 0x27) b->kind = JAVA_STOP;
    }
    if (java_region(flow, 0, count, SIZE_MAX, 1, 8, NULL)) return flow;
    free(flow);
    return NULL;
}
static int jd_emit_regions(jd_context *c, java_block *flow)
{
    xdc_buffer out = c->output;
    int ok = 1;
    xdc_buffer_init(&c->output, c->options->max_output_bytes);
    for (size_t i = 0; ok && i < c->count; ++i) {
        const jd_instruction *in = c->instructions + i;
        const xxbyte_instruction *d = &in->decoded;
        java_block *b = flow + in->block;
        b->text = &c->output;
        if (in->leader) b->begin = c->output.size;
        if ((d->opcode == 0xd0 || d->opcode == 0xd8) && d->operands[0].value == d->operands[1].value &&
            b->kind == JAVA_JUMP && i + 1 < c->count && c->instructions[i + 1].block == in->block &&
            c->instructions[i + 1].decoded.opcode >= 0x28 && c->instructions[i + 1].decoded.opcode <= 0x2a) {
            b->update = c->output.size;
            b->has_update = true;
            ok = xdc_printf(&c->output, "        __xdc_v%u += %d;\n", (unsigned)d->operands[0].value, (int)d->operands[2].value);
        } else ok = jd_emit_instruction(c, i);
        b->end = c->output.size;
        if (ok && d->opcode >= 0x32 && d->opcode <= 0x3d) {
            ok = jd_emit_condition(c, i, true);
            b->condition_end = c->output.size;
        }
    }
    if (c->output.status) out.status = c->output.status;
    if (ok && !out.status) java_region(flow, 0, c->blocks, SIZE_MAX, 1, 8, &out);
    xdc_buffer_free(&c->output);
    c->output = out;
    free(flow);
    return ok && xdc_append(&c->output, "}\n");
}
static int jd_emit(jd_context *c)
{
    size_t r, p, i;
    int open = 0;
    if (!jd_check_type_name(c, c->method->return_type)) return 0;
    for (p = 0; p < c->method->parameter_count; ++p)
        if (!jd_check_type_name(c, c->method->parameters[p].type)) return 0;
    if (!xdc_method_declaration(&c->output, c->method)) return 0;
    xdc_append(&c->output, " {\n");
    xdc_append_n(&c->output, c->initializer.data, c->initializer.size);
    if (c->chain && c->count >= 2 && c->chain == c->instructions + c->count - 2 && c->instructions[c->count - 1].decoded.opcode == 0x0e)
        return xdc_append(&c->output, "}\n");
    for (r = 0; r < c->method->registers_size; ++r) xdc_printf(&c->output, "    int __xdc_v%zu = 0; Object __xdc_o%zu = null;\n", r, r);
    if (c->has_wide)
        for (r = 0; r + 1 < c->method->registers_size; ++r) xdc_printf(&c->output, "    long __xdc_w%zu = 0L;\n", r);
    xdc_append(&c->output, "    int __xdc_literal = 0;\n");
    if (c->calls) xdc_append(&c->output, "    int __xdc_intResult = 0; long __xdc_wideResult = 0L; Object __xdc_objectResult = null;\n");
    r = c->method->registers_size - c->method->ins_size;
    if (!(c->method->flags & XXDECOMPILER_METHOD_STATIC)) xdc_printf(&c->output, "    __xdc_o%zu = this;\n", r++);
    for (p = 0; p < c->method->parameter_count; ++p) {
        xxdecompiler_type type = c->method->parameters[p].type;
        xdc_printf(&c->output, "    __xdc_%c%zu = %sarg%zu%s;\n", jd_register(type), r, jd_pack(type), p, jd_pack_suffix(type));
        r += jd_wide(type) ? 2 : 1;
    }
    if (c->control_flow && c->handlers.kind == JAVA_NO_HANDLERS) {
        java_block *flow = jd_regions(c);
        if (flow) return jd_emit_regions(c, flow);
        if (java_static_block(c->method)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, 0, "Java static block requires structured control");
            return 0;
        }
    }
    size_t start = c->output.size;
    if (c->handlers.kind == JAVA_CATCH) xdc_append(&c->output, "    try {\n");
    if (c->handlers.kind == JAVA_DISPATCH) java_dispatch_declarations(&c->output, true);
    if (c->control_flow) {
        xdc_append(&c->output, "    int __xdc_pc = 0;\n    while (true) {\n");
        if (c->handlers.kind == JAVA_DISPATCH) xdc_append(&c->output, "        try {\n");
        xdc_append(&c->output, "      switch (__xdc_pc) {\n");
    }
    for (i = 0; i < c->count; ++i) {
        uint32_t op;
        int terminal;
        if (!c->instructions[i].reached) continue;
        if (c->control_flow && (!open || c->instructions[i].leader)) {
            xdc_printf(&c->output, "      case %u: {\n", (uint32_t)c->instructions[i].decoded.address);
            open = 1;
        }
        if (c->handlers.kind == JAVA_CATCH && i == c->handlers.clauses->handler)
            xdc_printf(&c->output, "    } catch (%s __xdc_caught) {\n", c->handlers.clauses->type);
        java_handler_boundary(&c->handlers, &c->output, i, c->instructions[i].leader != 0, true);
        if (!jd_emit_instruction(c, i)) return 0;
        op = c->instructions[i].decoded.opcode;
        terminal = (op >= 0x0e && op <= 0x11) || op == 0x27 || (op >= 0x28 && op <= 0x2c) || (op >= 0x32 && op <= 0x3d);
        if (c->control_flow && (terminal || i + 1 == c->count || c->instructions[i + 1].leader)) {
            if (!jd_emit_flow(c, i)) return 0;
            xdc_append(&c->output, "      }\n");
            open = 0;
        }
    }
    if (!c->output.status && (c->handlers.kind == JAVA_FINALLY || c->handlers.kind == JAVA_SYNCHRONIZED)) {
        xdc_buffer body = c->output;
        xdc_buffer_init(&c->output, c->options->max_output_bytes);
        xdc_append_n(&c->output, body.data, start);
        java_lexical_statements(&c->output, &body, &c->handlers, start, 8);
        xdc_buffer_free(&body);
    }
    if (c->handlers.kind == JAVA_CATCH) xdc_append(&c->output, "    }\n");
    if (c->control_flow) {
        xdc_append(&c->output, "      default: throw new AssertionError(\"invalid decompiled control state\");\n      }\n");
        if (c->handlers.kind == JAVA_DISPATCH) java_dispatch_catch(&c->handlers, &c->output, true);
        xdc_append(&c->output, "    }\n");
    }
    return xdc_append(&c->output, "}\n");
}

xxdecompiler_status xdc_decompile_dex(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    jd_context c;
    size_t i, words;
    xxdecompiler_status status;
    memset(&c, 0, sizeof(c));
    c.method = method;
    c.options = options;
    c.result = result;
    xdc_buffer_init(&c.output, options->max_output_bytes);
    xdc_buffer_init(&c.initializer, options->max_output_bytes);
    if (!method->code || !method->code_size || (method->code_size & 1) || method->code_size > 16U * 1024U * 1024U || method->ins_size > method->registers_size ||
        (method->parameter_count && !method->parameters) || method->parameter_count > UINT16_MAX ||
        (!(method->flags & XXDECOMPILER_METHOD_STATIC) && (!method->owner || !*method->owner))) {
        status = jd_error(&c, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid DEX method view");
        goto done;
    }
    if ((method->flags & XXDECOMPILER_METHOD_UNSUPPORTED) ||
        (!jd_numeric(method->return_type) && !jd_reference_type(method->return_type) && method->return_type.kind != XXDECOMPILER_TYPE_VOID)) {
        status = jd_error(&c, XXDECOMPILER_UNSUPPORTED, 0, "unsupported DEX return type");
        goto done;
    }
    words = method->flags & XXDECOMPILER_METHOD_STATIC ? 0 : 1;
    for (i = 0; i < method->parameter_count; ++i) {
        xxdecompiler_type type = method->parameters[i].type;
        if (!jd_numeric(type) && !jd_reference_type(type)) {
            status = xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported DEX parameter %zu type %u", i, (unsigned)type.kind);
            goto done;
        }
        words += jd_wide(type) ? 2 : 1;
    }
    if (words != method->ins_size) {
        status = jd_error(&c, XXDECOMPILER_INVALID_IMAGE, 0, "DEX incoming register words disagree with the signature");
        goto done;
    }
    if (!jd_decode(&c) || !jd_initializer(&c) || !jd_analyze(&c) || !jd_emit(&c)) {
        status = result->status;
        if (status == XXDECOMPILER_OK)
            status = jd_error(&c, c.output.status ? c.output.status : XXDECOMPILER_UNSUPPORTED, result->byte_offset,
                              c.output.status ? "cannot emit Java within output budget" : "DEX source emission is unsupported");
        goto done;
    }
    result->source = c.output.data;
    result->source_size = c.output.size;
    c.output.data = NULL;
    status = XXDECOMPILER_OK;
done:
    java_handlers_free(&c.handlers);
    free(c.instructions);
    free(c.map);
    free(c.queue);
    free(c.states);
    free(c.scratch);
    xdc_buffer_free(&c.initializer);
    xdc_buffer_free(&c.output);
    return status;
}
