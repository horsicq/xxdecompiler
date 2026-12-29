/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define JD_STATE_BYTES (32U * 1024U * 1024U)
#define JD_INSTRUCTION_LIMIT 262144U
#define JD_TYPE_LIMIT 4096U
enum {
    JD_UNSET,
    JD_CONFLICT,
    JD_INT,
    JD_ZERO,
    JD_NULL,
    JD_OBJECT
};
typedef struct jd_instruction {
    xxbyte_instruction decoded;
    xxdecompiler_symbol symbol;
    uint32_t target, payload;
    uint16_t value_type;
    unsigned leader, reached, queued, resolved;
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
    xdc_buffer output;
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
    if (!jd_reference_type(type)) return JD_UNSET;
    for (i = JD_OBJECT; i < c->type_count; ++i) {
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
    return type == JD_INT || type == JD_ZERO;
}
static int jd_assignable(uint16_t source, xxdecompiler_type destination)
{
    if (jd_int_type(destination)) return jd_is_int(source);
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
    if ((a == JD_ZERO && b == JD_INT) || (a == JD_INT && b == JD_ZERO)) return JD_INT;
    if ((a == JD_ZERO && b == JD_NULL) || (a == JD_NULL && b == JD_ZERO)) return JD_NULL;
    if ((a == JD_ZERO || a == JD_NULL) && jd_is_reference(b)) return b;
    if ((b == JD_ZERO || b == JD_NULL) && jd_is_reference(a)) return a;
    if (a >= JD_OBJECT && b >= JD_OBJECT) return JD_OBJECT;
    /* D8 reuses dead registers for unrelated values on different edges.
       A conflict is neither integer nor reference until a write replaces it. */
    return JD_CONFLICT;
}
static int jd_edge(jd_context *c, uint32_t target, const uint16_t *state, size_t *tail, size_t *pending)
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
static int jd_expected(jd_context *c, uint16_t type, xxdecompiler_type wanted, uint32_t pc)
{
    if (jd_assignable(type, wanted)) return 1;
    jd_error(c, type == JD_UNSET ? XXDECOMPILER_INVALID_IMAGE : XXDECOMPILER_UNSUPPORTED, pc, "register type cannot be proven assignable to the required source type");
    return 0;
}
static int jd_field_opcode(uint32_t op, xxdecompiler_type type)
{
    unsigned kind = (op - 0x52) % 7;
    if (kind == 0) return type.kind == XXDECOMPILER_TYPE_I4;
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
    return kind == 0   ? element.kind == XXDECOMPILER_TYPE_I4
           : kind == 2 ? jd_reference_type(element)
           : kind == 3 ? element.kind == XXDECOMPILER_TYPE_BOOL
           : kind == 4 ? element.kind == XXDECOMPILER_TYPE_I1
           : kind == 5 ? element.kind == XXDECOMPILER_TYPE_U2
           : kind == 6 ? element.kind == XXDECOMPILER_TYPE_I2
                       : 0;
}
static int jd_transfer(jd_context *c, size_t index, uint16_t *state)
{
    jd_instruction *in = &c->instructions[index];
    xxbyte_instruction *d = &in->decoded;
    uint32_t op = d->opcode, pc = (uint32_t)d->address;
    uint32_t a = d->operand_count ? (uint32_t)d->operands[0].value : 0;
    uint32_t b = d->operand_count > 1 ? (uint32_t)d->operands[1].value : 0;
    uint32_t r = d->operand_count > 2 ? (uint32_t)d->operands[2].value : 0;
    if (op == 0x00 || (op >= 0x28 && op <= 0x2a)) return 1;
    if (op >= 0x01 && op <= 0x03) {
        if (!jd_need_int(c, state[b], pc)) return 0;
        state[a] = state[b];
        return 1;
    }
    if (op >= 0x07 && op <= 0x09) {
        if (!jd_need_ref(c, state[b], pc)) return 0;
        state[a] = state[b] == JD_ZERO ? JD_NULL : state[b];
        return 1;
    }
    if (op == 0x0a || op == 0x0c) {
        if (!index || in->leader || !c->instructions[index - 1].value_type || !(c->instructions[index - 1].decoded.group & XXBYTE_GROUP_CALL)) {
            jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "move-result is not immediately after a supported invocation");
            return 0;
        }
        in->value_type = c->instructions[index - 1].value_type;
        if (op == 0x0a ? !jd_need_int(c, in->value_type, pc) : !jd_need_ref(c, in->value_type, pc)) return 0;
        state[a] = in->value_type;
        return 1;
    }
    if (op == 0x0e) {
        if (c->method->return_type.kind == XXDECOMPILER_TYPE_VOID) return 1;
        jd_error(c, XXDECOMPILER_INVALID_IMAGE, pc, "return-void disagrees with method return type");
        return 0;
    }
    if (op == 0x0f || op == 0x11) {
        if (op == 0x0f ? !jd_need_int(c, state[a], pc) : !jd_need_ref(c, state[a], pc)) return 0;
        return jd_expected(c, state[a], c->method->return_type, pc);
    }
    if (op >= 0x12 && op <= 0x15) {
        state[a] = d->operands[1].value ? JD_INT : JD_ZERO;
        return 1;
    }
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
        if (op >= 0x4b) return jd_expected(c, state[a], element, pc);
        state[a] = jd_type(c, element);
        return state[a] != JD_UNSET;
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
        if (!is_static && !jd_expected(c, state[b], owner, pc)) return 0;
        if (store) return jd_expected(c, state[a], in->symbol.type, pc);
        state[a] = jd_type(c, in->symbol.type);
        return state[a] != JD_UNSET;
    }
    if (op == 0x6e || op == 0x71 || op == 0x72 || op == 0x74 || op == 0x77 || op == 0x78) {
        size_t count = jd_call_count(d), p;
        int is_static = op == 0x71 || op == 0x77;
        uint32_t token = (uint32_t)d->operands[d->operand_count - 1].value;
        xxdecompiler_type owner;
        if (!jd_resolve(c, in, XXDECOMPILER_SYMBOL_METHOD, token)) return 0;
        if (!in->symbol.owner || !in->symbol.name || (in->symbol.flags & (XXDECOMPILER_METHOD_CONSTRUCTOR | XXDECOMPILER_METHOD_UNSUPPORTED)) ||
            in->symbol.parameter_count > count || count != in->symbol.parameter_count + (is_static ? 0u : 1u) || (in->symbol.parameter_count && !in->symbol.parameters)) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "invocation has an unsupported signature or argument word count");
            return 0;
        }
        owner.kind = XXDECOMPILER_TYPE_OBJECT;
        owner.name = in->symbol.owner;
        if (!is_static && !jd_expected(c, state[jd_call_register(d, 0)], owner, pc)) return 0;
        for (p = 0; p < in->symbol.parameter_count; ++p)
            if (!jd_expected(c, state[jd_call_register(d, p + (is_static ? 0u : 1u))], in->symbol.parameters[p], pc)) return 0;
        in->value_type = in->symbol.type.kind == XXDECOMPILER_TYPE_VOID ? JD_UNSET : jd_type(c, in->symbol.type);
        if (in->symbol.type.kind != XXDECOMPILER_TYPE_VOID && !in->value_type) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, pc, "invocation return type is unsupported");
            return 0;
        }
        c->calls = 1;
        return 1;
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
    c->states = (uint16_t *)calloc(c->count * words ? c->count * words : 1, sizeof(*c->states));
    c->scratch = (uint16_t *)calloc(words ? words : 1, sizeof(*c->scratch));
    c->queue = (uint32_t *)malloc(c->count * sizeof(*c->queue));
    if (!c->states || !c->scratch || !c->queue) {
        jd_error(c, XXDECOMPILER_OUT_OF_MEMORY, 0, "cannot allocate DEX register-flow states");
        return 0;
    }
    c->type_count = JD_OBJECT + 1;
    c->types[JD_OBJECT].kind = XXDECOMPILER_TYPE_OBJECT;
    c->types[JD_OBJECT].name = "java.lang.Object";
    c->work = 0;
    initial = c->scratch;
    r = words - c->method->ins_size;
    if (!(c->method->flags & XXDECOMPILER_METHOD_STATIC)) {
        xxdecompiler_type owner;
        owner.kind = XXDECOMPILER_TYPE_OBJECT;
        owner.name = c->method->owner;
        initial[r++] = jd_type(c, owner);
    }
    for (i = 0; i < c->method->parameter_count; ++i) {
        uint16_t type = jd_type(c, c->method->parameters[i].type);
        if (!type) {
            jd_error(c, XXDECOMPILER_UNSUPPORTED, 0, "wide/floating or unknown parameter type is unsupported");
            return 0;
        }
        initial[r++] = type;
    }
    if (!jd_edge(c, 0, initial, &tail, &pending)) return 0;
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
        if (!jd_transfer(c, index, c->scratch)) return 0;
        if (op == 0x0e || op == 0x0f || op == 0x11) continue;
        if (op >= 0x28 && op <= 0x2a) {
            if (!jd_edge(c, in->target, c->scratch, &tail, &pending)) return 0;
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
                if (!jd_edge(c, destination, c->scratch, &tail, &pending)) return 0;
            }
        } else if (op >= 0x32 && op <= 0x3d) {
            if (!jd_edge(c, in->target, c->scratch, &tail, &pending)) return 0;
        }
        if (!jd_edge(c, index + 1, c->scratch, &tail, &pending)) return 0;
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
static int jd_load_prefix(jd_context *c, uint32_t destination, xxdecompiler_type type)
{
    return xdc_printf(&c->output, "        __xdc_%c%u = ", jd_reference_type(type) ? 'o' : 'v', destination) &&
           (type.kind != XXDECOMPILER_TYPE_BOOL || xdc_append(&c->output, "("));
}
static int jd_load_suffix(jd_context *c, xxdecompiler_type type)
{
    return (type.kind != XXDECOMPILER_TYPE_BOOL || xdc_append(&c->output, " ? 1 : 0)")) && xdc_append(&c->output, ";\n");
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
        xdc_printf(&c->output, "__xdc_%sResult = %s", jd_reference_type(in->symbol.type) ? "object" : "int", in->symbol.type.kind == XXDECOMPILER_TYPE_BOOL ? "(" : "");
    owner.kind = XXDECOMPILER_TYPE_OBJECT;
    owner.name = in->symbol.owner;
    if (is_static) jd_source_type(c, owner);
    else {
        uint32_t reg = jd_call_register(d, 0);
        jd_receiver(c, state[reg], reg, in->symbol.owner);
    }
    xdc_printf(&c->output, ".%s(", name);
    free(name);
    for (p = 0; p < in->symbol.parameter_count; ++p) {
        uint32_t reg = jd_call_register(d, p + (is_static ? 0u : 1u));
        if (p) xdc_append(&c->output, ", ");
        if (!jd_expression(c, state[reg], reg, in->symbol.parameters[p])) return 0;
    }
    xdc_append(&c->output, ")");
    if (in->symbol.type.kind == XXDECOMPILER_TYPE_BOOL) xdc_append(&c->output, " ? 1 : 0)");
    return xdc_append(&c->output, ";\n");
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
    if (is_static) jd_source_type(c, owner);
    else jd_receiver(c, state[b], b, in->symbol.owner);
    xdc_printf(&c->output, ".%s", name);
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
static int jd_emit_instruction(jd_context *c, size_t index)
{
    jd_instruction *in = &c->instructions[index];
    xxbyte_instruction *d = &in->decoded;
    const uint16_t *state = c->states + index * c->method->registers_size;
    uint32_t op = d->opcode, a = d->operand_count ? (uint32_t)d->operands[0].value : 0;
    uint32_t b = d->operand_count > 1 ? (uint32_t)d->operands[1].value : 0;
    uint32_t r = d->operand_count > 2 ? (uint32_t)d->operands[2].value : 0;
    if (op == 0) return 1;
    if (op >= 1 && op <= 3) {
        xdc_printf(&c->output, "        __xdc_v%u = __xdc_v%u;\n", a, b);
        return state[b] != JD_ZERO || xdc_printf(&c->output, "        __xdc_o%u = null;\n", a);
    }
    if (op >= 7 && op <= 9) {
        if (state[b] == JD_ZERO || state[b] == JD_NULL) return xdc_printf(&c->output, "        __xdc_o%u = null;\n", a);
        return xdc_printf(&c->output, "        __xdc_o%u = __xdc_o%u;\n", a, b);
    }
    if (op == 0x0a || op == 0x0c) return xdc_printf(&c->output, "        __xdc_%c%u = __xdc_%sResult;\n", op == 0x0a ? 'v' : 'o', a, op == 0x0a ? "int" : "object");
    if (op == 0x0e) return xdc_append(&c->output, "        return;\n");
    if (op == 0x0f || op == 0x11)
        return xdc_append(&c->output, "        return ") && jd_expression(c, state[a], a, c->method->return_type) && xdc_append(&c->output, ";\n");
    if (op >= 0x12 && op <= 0x15) {
        uint32_t bits = (uint32_t)d->operands[1].value;
        xdc_printf(&c->output, "        __xdc_v%u = 0x%08x;\n", a, bits);
        return bits != 0 || xdc_printf(&c->output, "        __xdc_o%u = null;\n", a);
    }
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
static int jd_emit_condition(jd_context *c, size_t index)
{
    jd_instruction *in = &c->instructions[index];
    xxbyte_instruction *d = &in->decoded;
    const uint16_t *state = c->states + index * c->method->registers_size;
    uint32_t op = d->opcode, a = (uint32_t)d->operands[0].value;
    unsigned comparison = op >= 0x38 ? op - 0x38 : op - 0x32;
    static const char *const operators[] = {"==", "!=", "<", ">=", ">", "<="};
    int reference = !jd_is_int(state[a]);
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
    if (op == 0x0e || op == 0x0f || op == 0x11) return 1;
    if (op >= 0x28 && op <= 0x2a) return xdc_printf(&c->output, "        __xdc_pc = %u; continue;\n", (uint32_t)c->instructions[in->target].decoded.address);
    if (op >= 0x32 && op <= 0x3d) {
        xdc_append(&c->output, "        __xdc_pc = (");
        jd_emit_condition(c, index);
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
static int jd_emit(jd_context *c)
{
    size_t r, p, i;
    int open = 0;
    if (!jd_check_type_name(c, c->method->return_type)) return 0;
    for (p = 0; p < c->method->parameter_count; ++p)
        if (!jd_check_type_name(c, c->method->parameters[p].type)) return 0;
    if (!xdc_method_declaration(&c->output, c->method)) return 0;
    xdc_append(&c->output, " {\n");
    for (r = 0; r < c->method->registers_size; ++r) xdc_printf(&c->output, "    int __xdc_v%zu = 0; Object __xdc_o%zu = null;\n", r, r);
    xdc_append(&c->output, "    int __xdc_literal = 0;\n");
    if (c->calls) xdc_append(&c->output, "    int __xdc_intResult = 0; Object __xdc_objectResult = null;\n");
    r = c->method->registers_size - c->method->ins_size;
    if (!(c->method->flags & XXDECOMPILER_METHOD_STATIC)) xdc_printf(&c->output, "    __xdc_o%zu = this;\n", r++);
    for (p = 0; p < c->method->parameter_count; ++p, ++r) {
        xxdecompiler_type type = c->method->parameters[p].type;
        xdc_printf(&c->output, "    __xdc_%c%zu = arg%zu%s;\n", jd_reference_type(type) ? 'o' : 'v', r, p, type.kind == XXDECOMPILER_TYPE_BOOL ? " ? 1 : 0" : "");
    }
    if (c->control_flow) xdc_append(&c->output, "    int __xdc_pc = 0;\n    while (true) {\n      switch (__xdc_pc) {\n");
    for (i = 0; i < c->count; ++i) {
        uint32_t op;
        int terminal;
        if (!c->instructions[i].reached) continue;
        if (c->control_flow && (!open || c->instructions[i].leader)) {
            xdc_printf(&c->output, "      case %u: {\n", (uint32_t)c->instructions[i].decoded.address);
            open = 1;
        }
        if (!jd_emit_instruction(c, i)) return 0;
        op = c->instructions[i].decoded.opcode;
        terminal = op == 0x0e || op == 0x0f || op == 0x11 || (op >= 0x28 && op <= 0x2c) || (op >= 0x32 && op <= 0x3d);
        if (c->control_flow && (terminal || i + 1 == c->count || c->instructions[i + 1].leader)) {
            if (!jd_emit_flow(c, i)) return 0;
            xdc_append(&c->output, "      }\n");
            open = 0;
        }
    }
    if (c->control_flow) xdc_append(&c->output, "      default: throw new AssertionError(\"invalid decompiled control state\");\n      }\n    }\n");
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
    if (!method->code || !method->code_size || (method->code_size & 1) || method->code_size > 16U * 1024U * 1024U || method->ins_size > method->registers_size ||
        (method->parameter_count && !method->parameters) || method->parameter_count > UINT16_MAX ||
        (!(method->flags & XXDECOMPILER_METHOD_STATIC) && (!method->owner || !*method->owner))) {
        status = jd_error(&c, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid DEX method view");
        goto done;
    }
    if ((method->flags & (XXDECOMPILER_METHOD_EXCEPTION_HANDLERS | XXDECOMPILER_METHOD_CONSTRUCTOR | XXDECOMPILER_METHOD_UNSUPPORTED)) ||
        (!jd_int_type(method->return_type) && !jd_reference_type(method->return_type) && method->return_type.kind != XXDECOMPILER_TYPE_VOID)) {
        status = jd_error(&c, XXDECOMPILER_UNSUPPORTED, 0, "DEX constructors, exception handlers, native or wide/floating return types are unsupported");
        goto done;
    }
    words = method->flags & XXDECOMPILER_METHOD_STATIC ? 0 : 1;
    for (i = 0; i < method->parameter_count; ++i) {
        xxdecompiler_type type = method->parameters[i].type;
        if (!jd_int_type(type) && !jd_reference_type(type)) {
            status = jd_error(&c, XXDECOMPILER_UNSUPPORTED, 0, "wide/floating or unknown parameter types are unsupported");
            goto done;
        }
        ++words;
    }
    if (words != method->ins_size) {
        status = jd_error(&c, XXDECOMPILER_INVALID_IMAGE, 0, "DEX incoming register words disagree with the signature");
        goto done;
    }
    if (!jd_decode(&c) || !jd_analyze(&c) || !jd_emit(&c)) {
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
    free(c.instructions);
    free(c.map);
    free(c.queue);
    free(c.states);
    free(c.scratch);
    xdc_buffer_free(&c.output);
    return status;
}
