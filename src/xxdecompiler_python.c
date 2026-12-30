/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define PY_STACK_LIMIT 1024u
#define PY_MASK_WORDS (PY_STACK_LIMIT / 64u)
#define PY_ID(name) XXBYTE_PYTHON_ID_##name
typedef struct py_instruction {
    uint32_t offset, size, id, target;
    uint64_t raw;
    int64_t arg, second;
    const char *name;
    int need, delta, branch_delta;
    unsigned flow; /* 0 next,1 unconditional,2 conditional,3 return */
} py_instruction;
typedef struct py_backend {
    const xxdecompiler_method *method;
    xxdecompiler_options options;
    uint32_t mode;
    py_instruction *instructions;
    size_t count;
    uint32_t *boundaries, *queue;
    uint16_t *depths;
    uint64_t *masks;
    size_t mask_words, stack_limit;
    xxdecompiler_result *result;
    xdc_buffer output;
} py_backend;

static bool py_literal(xdc_buffer *output, const char *text, size_t size)
{
    size_t i = 0;
    if ((!text && size) || size > 65536) return false;
    xdc_append(output, "'");
    while (i < size) {
        unsigned char c = (unsigned char)text[i++];
        unsigned extra = 0, j;
        uint32_t cp = c;
        if (c == '\'' || c == '\\') {
            xdc_printf(output, "\\%c", c);
            continue;
        }
        if (c < 32 || c == 127) {
            xdc_printf(output, "\\x%02x", c);
            continue;
        }
        if (c < 128) {
            xdc_printf(output, "%c", c);
            continue;
        }
        if (c >= 0xc2 && c <= 0xdf) {
            extra = 1;
            cp = c & 31;
        } else if (c >= 0xe0 && c <= 0xef) {
            extra = 2;
            cp = c & 15;
        } else if (c >= 0xf0 && c <= 0xf4) {
            extra = 3;
            cp = c & 7;
        } else return false;
        if (extra > size - i) return false;
        for (j = 0; j < extra; ++j) {
            unsigned char next = (unsigned char)text[i++];
            if ((next & 0xc0) != 0x80) return false;
            cp = cp << 6 | (next & 63);
        }
        if ((extra == 1 && cp < 0x80) || (extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000) || cp > 0x10ffff) return false;
        xdc_printf(output, cp <= 0xffff ? "\\u%04x" : "\\U%08x", (unsigned)cp);
    }
    return xdc_append(output, "'");
}
static bool py_symbol(py_backend *backend, xxdecompiler_symbol_kind kind, int64_t index, xxdecompiler_symbol *symbol)
{
    memset(symbol, 0, sizeof(*symbol));
    return index >= 0 && (uint64_t)index <= UINT32_MAX && backend->method->resolve &&
           backend->method->resolve(backend->method->resolve_context, kind, (uint32_t)index, symbol);
}
static bool py_constant(py_backend *backend, int64_t index)
{
    xxdecompiler_symbol symbol;
    unsigned i;
    if (!py_symbol(backend, XXDECOMPILER_SYMBOL_CONSTANT, index, &symbol)) return false;
    switch (symbol.type.kind) {
        case XXDECOMPILER_TYPE_OBJECT: return !symbol.type.name && xdc_append(&backend->output, "None");
        case XXDECOMPILER_TYPE_BOOL: return xdc_append(&backend->output, symbol.value_bits ? "True" : "False");
        case XXDECOMPILER_TYPE_I1:
        case XXDECOMPILER_TYPE_I2:
        case XXDECOMPILER_TYPE_I4: return xdc_printf(&backend->output, "%lld", (long long)(int32_t)symbol.value_bits);
        case XXDECOMPILER_TYPE_U1:
        case XXDECOMPILER_TYPE_U2:
        case XXDECOMPILER_TYPE_U4: return xdc_printf(&backend->output, "%llu", (unsigned long long)(uint32_t)symbol.value_bits);
        case XXDECOMPILER_TYPE_I8: return xdc_printf(&backend->output, "%lld", (long long)(int64_t)symbol.value_bits);
        case XXDECOMPILER_TYPE_U8: return xdc_printf(&backend->output, "%llu", (unsigned long long)symbol.value_bits);
        case XXDECOMPILER_TYPE_F4:
        case XXDECOMPILER_TYPE_F8:
            xdc_printf(&backend->output, "_xdc_struct.unpack('<%c', b'", symbol.type.kind == XXDECOMPILER_TYPE_F4 ? 'f' : 'd');
            for (i = 0; i < (symbol.type.kind == XXDECOMPILER_TYPE_F4 ? 4u : 8u); ++i)
                xdc_printf(&backend->output, "\\x%02x", (unsigned)(symbol.value_bits >> (i * 8)) & 255);
            return xdc_append(&backend->output, "')[0]");
        case XXDECOMPILER_TYPE_STRING: return py_literal(&backend->output, symbol.text, symbol.text_size);
        default: return false;
    }
}
static bool py_name(py_backend *backend, int64_t index)
{
    xxdecompiler_symbol symbol;
    if (!py_symbol(backend, XXDECOMPILER_SYMBOL_NAME, index, &symbol)) return false;
    return symbol.text ? py_literal(&backend->output, symbol.text, symbol.text_size) : symbol.name && py_literal(&backend->output, symbol.name, strlen(symbol.name));
}
static const char *py_binary(py_instruction *instruction, bool *inplace)
{
    static const char *const modern[] = {"+", "&", "//", "<<", "@", "*", "%", "|", "**", ">>", "-", "/", "^"};
    *inplace = false;
    if (instruction->id == PY_ID(BINARY_OP)) {
        if (instruction->arg < 0 || instruction->arg > 25) return NULL;
        *inplace = instruction->arg >= 13;
        return modern[instruction->arg % 13];
    }
    switch (instruction->id) {
        case PY_ID(INPLACE_ADD): *inplace = true; /* fall through */
        case PY_ID(BINARY_ADD): return "+";
        case PY_ID(INPLACE_SUBTRACT): *inplace = true; /* fall through */
        case PY_ID(BINARY_SUBTRACT): return "-";
        case PY_ID(INPLACE_MULTIPLY): *inplace = true; /* fall through */
        case PY_ID(BINARY_MULTIPLY): return "*";
        case PY_ID(INPLACE_TRUE_DIVIDE): *inplace = true; /* fall through */
        case PY_ID(BINARY_TRUE_DIVIDE): return "/";
        case PY_ID(INPLACE_FLOOR_DIVIDE): *inplace = true; /* fall through */
        case PY_ID(BINARY_FLOOR_DIVIDE): return "//";
        case PY_ID(INPLACE_MODULO): *inplace = true; /* fall through */
        case PY_ID(BINARY_MODULO): return "%";
        case PY_ID(INPLACE_POWER): *inplace = true; /* fall through */
        case PY_ID(BINARY_POWER): return "**";
        case PY_ID(INPLACE_LSHIFT): *inplace = true; /* fall through */
        case PY_ID(BINARY_LSHIFT): return "<<";
        case PY_ID(INPLACE_RSHIFT): *inplace = true; /* fall through */
        case PY_ID(BINARY_RSHIFT): return ">>";
        case PY_ID(INPLACE_AND): *inplace = true; /* fall through */
        case PY_ID(BINARY_AND): return "&";
        case PY_ID(INPLACE_XOR): *inplace = true; /* fall through */
        case PY_ID(BINARY_XOR): return "^";
        case PY_ID(INPLACE_OR): *inplace = true; /* fall through */
        case PY_ID(BINARY_OR): return "|";
        case PY_ID(INPLACE_MATRIX_MULTIPLY): *inplace = true; /* fall through */
        case PY_ID(BINARY_MATRIX_MULTIPLY): return "@";
        default: return NULL;
    }
}
static const char *py_inplace_name(const char *op)
{
    if (!strcmp(op, "+")) return "iadd";
    if (!strcmp(op, "-")) return "isub";
    if (!strcmp(op, "*")) return "imul";
    if (!strcmp(op, "/")) return "itruediv";
    if (!strcmp(op, "//")) return "ifloordiv";
    if (!strcmp(op, "%")) return "imod";
    if (!strcmp(op, "**")) return "ipow";
    if (!strcmp(op, "<<")) return "ilshift";
    if (!strcmp(op, ">>")) return "irshift";
    if (!strcmp(op, "&")) return "iand";
    if (!strcmp(op, "|")) return "ior";
    if (!strcmp(op, "^")) return "ixor";
    return "imatmul";
}
static bool py_jump_false(uint32_t id)
{
    return id == PY_ID(POP_JUMP_IF_FALSE) || id == PY_ID(POP_JUMP_FORWARD_IF_FALSE) || id == PY_ID(POP_JUMP_BACKWARD_IF_FALSE);
}
static bool py_jump_true(uint32_t id)
{
    return id == PY_ID(POP_JUMP_IF_TRUE) || id == PY_ID(POP_JUMP_FORWARD_IF_TRUE) || id == PY_ID(POP_JUMP_BACKWARD_IF_TRUE);
}
static bool py_jump_none(uint32_t id)
{
    return id == PY_ID(POP_JUMP_IF_NONE) || id == PY_ID(POP_JUMP_FORWARD_IF_NONE) || id == PY_ID(POP_JUMP_BACKWARD_IF_NONE);
}
static bool py_jump_not_none(uint32_t id)
{
    return id == PY_ID(POP_JUMP_IF_NOT_NONE) || id == PY_ID(POP_JUMP_FORWARD_IF_NOT_NONE) || id == PY_ID(POP_JUMP_BACKWARD_IF_NOT_NONE);
}
static bool py_effect(py_backend *backend, py_instruction *instruction)
{
    bool inplace;
    uint32_t id = instruction->id;
    instruction->need = 0;
    instruction->delta = 0;
    if (py_binary(instruction, &inplace)) {
        instruction->need = 2;
        instruction->delta = -1;
        return true;
    }
    if (py_jump_false(id) || py_jump_true(id) || py_jump_none(id) || py_jump_not_none(id)) {
        instruction->need = 1;
        instruction->delta = -1;
        instruction->flow = 2;
        instruction->branch_delta = -1;
        return true;
    }
    switch (id) {
        case PY_ID(NOP):
        case PY_ID(RESUME):
        case PY_ID(NOT_TAKEN):
        case PY_ID(PRECALL): return true;
        case PY_ID(PUSH_NULL): instruction->delta = 1; return true;
        case PY_ID(LOAD_CONST):
        case PY_ID(LOAD_SMALL_INT):
        case PY_ID(LOAD_FAST):
        case PY_ID(LOAD_FAST_CHECK):
        case PY_ID(LOAD_FAST_BORROW): instruction->delta = 1; return true;
        case PY_ID(LOAD_FAST_LOAD_FAST):
        case PY_ID(LOAD_FAST_BORROW_LOAD_FAST_BORROW): instruction->delta = 2; return true;
        case PY_ID(STORE_FAST):
        case PY_ID(STORE_GLOBAL):
        case PY_ID(POP_TOP):
        case PY_ID(POP_ITER):
            instruction->need = 1;
            instruction->delta = -1;
            return true;
        case PY_ID(STORE_FAST_LOAD_FAST): instruction->need = 1; return true;
        case PY_ID(STORE_FAST_STORE_FAST):
            instruction->need = 2;
            instruction->delta = -2;
            return true;
        case PY_ID(LOAD_GLOBAL): instruction->delta = backend->mode >= XXBYTE_PYTHON_MODE(3, 11) && (instruction->raw & 1) ? 2 : 1; return true;
        case PY_ID(LOAD_METHOD):
            instruction->need = 1;
            instruction->delta = 1;
            return true;
        case PY_ID(LOAD_ATTR):
            instruction->need = 1;
            instruction->delta = backend->mode >= XXBYTE_PYTHON_MODE(3, 12) && (instruction->raw & 1) ? 1 : 0;
            return true;
        case PY_ID(STORE_ATTR):
            instruction->need = 2;
            instruction->delta = -2;
            return true;
        case PY_ID(UNARY_POSITIVE):
        case PY_ID(UNARY_NEGATIVE):
        case PY_ID(UNARY_NOT):
        case PY_ID(UNARY_INVERT):
        case PY_ID(TO_BOOL):
        case PY_ID(GET_ITER): instruction->need = 1; return true;
        case PY_ID(BINARY_SUBSCR):
        case PY_ID(COMPARE_OP):
        case PY_ID(IS_OP):
        case PY_ID(CONTAINS_OP):
            instruction->need = 2;
            instruction->delta = -1;
            return true;
        case PY_ID(STORE_SUBSCR):
            instruction->need = 3;
            instruction->delta = -3;
            return true;
        case PY_ID(BUILD_TUPLE):
        case PY_ID(BUILD_LIST):
        case PY_ID(BUILD_SET):
            if (instruction->arg < 0 || instruction->arg > PY_STACK_LIMIT) return false;
            instruction->need = (int)instruction->arg;
            instruction->delta = 1 - instruction->need;
            return true;
        case PY_ID(BUILD_SLICE):
            if (instruction->arg != 2 && instruction->arg != 3) return false;
            instruction->need = (int)instruction->arg;
            instruction->delta = 1 - instruction->need;
            return true;
        case PY_ID(CALL_FUNCTION):
            if (backend->mode < XXBYTE_PYTHON_MODE(3, 6) && instruction->arg > 255) return false;
            if (instruction->arg < 0 || instruction->arg >= PY_STACK_LIMIT || backend->mode > XXBYTE_PYTHON_MODE(3, 10)) return false;
            instruction->need = (int)instruction->arg + 1;
            instruction->delta = 1 - instruction->need;
            return true;
        case PY_ID(CALL_METHOD):
        case PY_ID(CALL):
            if (instruction->arg < 0 || instruction->arg >= PY_STACK_LIMIT - 1) return false;
            instruction->need = (int)instruction->arg + 2;
            instruction->delta = 1 - instruction->need;
            return true;
        case PY_ID(RETURN_VALUE):
            instruction->need = 1;
            instruction->flow = 3;
            return true;
        case PY_ID(RETURN_CONST): instruction->flow = 3; return true;
        case PY_ID(JUMP_FORWARD):
        case PY_ID(JUMP_ABSOLUTE):
        case PY_ID(JUMP_BACKWARD):
        case PY_ID(JUMP_BACKWARD_NO_INTERRUPT): instruction->flow = 1; return true;
        case PY_ID(JUMP_IF_FALSE_OR_POP):
        case PY_ID(JUMP_IF_TRUE_OR_POP):
            instruction->need = 1;
            instruction->delta = -1;
            instruction->flow = 2;
            instruction->branch_delta = 0;
            return true;
        case PY_ID(FOR_ITER):
            instruction->need = 1;
            instruction->delta = 1;
            instruction->flow = 2;
            instruction->branch_delta = backend->mode >= XXBYTE_PYTHON_MODE(3, 14) ? 0 : -1;
            return true;
        case PY_ID(END_FOR):
            instruction->need = backend->mode == XXBYTE_PYTHON_MODE(3, 12) ? 2 : 1;
            instruction->delta = -instruction->need;
            return true;
        case PY_ID(DUP_TOP):
            instruction->need = 1;
            instruction->delta = 1;
            return true;
        case PY_ID(COPY):
            if (instruction->arg < 1 || instruction->arg > PY_STACK_LIMIT) return false;
            instruction->need = (int)instruction->arg;
            instruction->delta = 1;
            return true;
        case PY_ID(SWAP):
            if (instruction->arg < 1 || instruction->arg > PY_STACK_LIMIT) return false;
            instruction->need = (int)instruction->arg;
            return true;
        case PY_ID(ROT_TWO): instruction->need = 2; return true;
        case PY_ID(ROT_THREE): instruction->need = 3; return true;
        case PY_ID(ROT_FOUR): instruction->need = 4; return true;
        default: return false;
    }
}
static bool py_bit(const uint64_t *mask, size_t slot)
{
    return (mask[slot / 64] & (UINT64_C(1) << (slot % 64))) != 0;
}
static void py_set(uint64_t *mask, size_t slot, bool value)
{
    uint64_t bit = UINT64_C(1) << (slot % 64);
    if (value) mask[slot / 64] |= bit;
    else mask[slot / 64] &= ~bit;
}
static bool py_merge(py_backend *backend, size_t target, int depth, const uint64_t *mask, size_t *tail, uint32_t source)
{
    uint64_t *destination;
    if (target >= backend->count || depth < 0 || (size_t)depth > backend->stack_limit) {
        xdc_fail(backend->result, XXDECOMPILER_INVALID_IMAGE, source, "Python stack or control-flow boundary is invalid");
        return false;
    }
    destination = backend->masks + target * backend->mask_words;
    if (backend->depths[target] == UINT16_MAX) {
        backend->depths[target] = (uint16_t)depth;
        memcpy(destination, mask, backend->mask_words * sizeof(*mask));
        backend->queue[(*tail)++] = (uint32_t)target;
    } else if (backend->depths[target] != (uint16_t)depth || memcmp(destination, mask, backend->mask_words * sizeof(*mask))) {
        xdc_fail(backend->result, XXDECOMPILER_INVALID_IMAGE, source, "Python stack shapes differ at a control-flow join");
        return false;
    }
    return true;
}
static bool py_analyze(py_backend *backend)
{
    size_t head = 0, tail = 0, i;
    uint64_t empty[PY_MASK_WORDS] = {0};
    if (!py_merge(backend, 0, 0, empty, &tail, 0)) return false;
    while (head < tail) {
        size_t index = backend->queue[head++];
        py_instruction *instruction = backend->instructions + index;
        int depth = backend->depths[index], next_depth;
        uint64_t mask[PY_MASK_WORDS] = {0}, branch[PY_MASK_WORDS] = {0};
        bool pair = instruction->id == PY_ID(LOAD_METHOD) || (instruction->id == PY_ID(LOAD_ATTR) && instruction->delta == 1) ||
                    (instruction->id == PY_ID(LOAD_GLOBAL) && instruction->delta == 2);
        memcpy(mask, backend->masks + index * backend->mask_words, backend->mask_words * sizeof(*mask));
        if (depth < instruction->need) {
            xdc_fail(backend->result, XXDECOMPILER_INVALID_IMAGE, instruction->offset, "Python operand stack underflow");
            return false;
        }
        if (instruction->id == PY_ID(CALL) || instruction->id == PY_ID(CALL_METHOD)) {
            size_t marker = (size_t)(depth - instruction->need) + (backend->mode >= XXBYTE_PYTHON_MODE(3, 13) ? 1u : 0u);
            if (!py_bit(mask, marker)) {
                xdc_fail(backend->result, XXDECOMPILER_INVALID_IMAGE, instruction->offset, "Python call lacks its NULL protocol marker");
                return false;
            }
            py_set(mask, marker, false);
        }
        if (instruction->id != PY_ID(COPY) && instruction->id != PY_ID(SWAP) && instruction->id != PY_ID(DUP_TOP) && instruction->id != PY_ID(ROT_TWO) &&
            instruction->id != PY_ID(ROT_THREE) && instruction->id != PY_ID(ROT_FOUR)) {
            for (i = (size_t)(depth - instruction->need); i < (size_t)depth; ++i)
                if (py_bit(mask, i)) {
                    xdc_fail(backend->result, XXDECOMPILER_INVALID_IMAGE, instruction->offset, "Python internal NULL consumed as a value");
                    return false;
                }
        }
        memcpy(branch, mask, sizeof(branch));
        next_depth = depth + instruction->delta;
        if (next_depth < 0 || (size_t)next_depth > backend->stack_limit) {
            xdc_fail(backend->result, XXDECOMPILER_INVALID_IMAGE, instruction->offset, "Python stack exceeds code object's stacksize");
            return false;
        }
        if (instruction->id == PY_ID(COPY) || instruction->id == PY_ID(DUP_TOP)) py_set(mask, (size_t)depth, py_bit(mask, (size_t)(depth - instruction->need)));
        else if (instruction->id == PY_ID(SWAP) || instruction->id == PY_ID(ROT_TWO) || instruction->id == PY_ID(ROT_THREE) || instruction->id == PY_ID(ROT_FOUR)) {
            int count = instruction->need;
            bool top = py_bit(mask, (size_t)depth - 1);
            if (instruction->id == PY_ID(SWAP)) {
                py_set(mask, (size_t)depth - 1, py_bit(mask, (size_t)(depth - count)));
                py_set(mask, (size_t)(depth - count), top);
            } else {
                int j;
                for (j = depth - 1; j > depth - count; --j) py_set(mask, (size_t)j, py_bit(mask, (size_t)j - 1));
                py_set(mask, (size_t)(depth - count), top);
            }
        } else {
            for (i = (size_t)(depth - instruction->need); i < backend->stack_limit && i < (size_t)(next_depth > depth ? next_depth : depth); ++i) py_set(mask, i, false);
            if (instruction->id == PY_ID(PUSH_NULL)) py_set(mask, (size_t)depth, true);
            if (pair) py_set(mask, (size_t)(next_depth - 2) + (backend->mode >= XXBYTE_PYTHON_MODE(3, 13) ? 1u : 0u), true);
        }
        if (instruction->flow == 3) continue;
        if (instruction->flow == 1 || instruction->flow == 2) {
            int branch_depth = depth + (instruction->flow == 1 ? instruction->delta : instruction->branch_delta);
            for (i = (size_t)(branch_depth < depth ? branch_depth : depth); i < (size_t)(branch_depth > depth ? branch_depth : depth); ++i) py_set(branch, i, false);
            if (!py_merge(backend, backend->boundaries[instruction->target], branch_depth, branch, &tail, instruction->offset)) return false;
            if (instruction->flow == 1) continue;
        }
        if (!py_merge(backend, index + 1, next_depth, mask, &tail, instruction->offset)) return false;
    }
    return true;
}

static bool py_emit_local_load(py_backend *backend, int64_t index)
{
    if (index < 0 || (uint64_t)index >= backend->method->local_count) return false;
    xdc_printf(&backend->output,
               "            if _xdc_l[%lld] is _xdc_unbound:\n                raise _xdc_b.UnboundLocalError('local variable referenced before assignment')\n            "
               "_xdc_s.append(_xdc_l[%lld])\n",
               (long long)index, (long long)index);
    return true;
}
static bool py_emit_instruction(py_backend *backend, py_instruction *instruction)
{
    xdc_buffer *output = &backend->output;
    bool inplace;
    const char *binary = py_binary(instruction, &inplace);
    uint32_t id = instruction->id;
    int64_t arg = instruction->arg;
    if (binary) {
        xdc_append(output, "            _xdc_r = _xdc_s.pop()\n            _xdc_a = _xdc_s.pop()\n");
        if (inplace) xdc_printf(output, "            _xdc_s.append(_xdc_op.%s(_xdc_a, _xdc_r))\n", py_inplace_name(binary));
        else xdc_printf(output, "            _xdc_s.append(_xdc_a %s _xdc_r)\n", binary);
    } else if (py_jump_false(id) || py_jump_true(id) || py_jump_none(id) || py_jump_not_none(id)) {
        const char *condition = py_jump_false(id) ? "not _xdc_v" : py_jump_true(id) ? "_xdc_v" : py_jump_none(id) ? "_xdc_v is None" : "_xdc_v is not None";
        xdc_printf(output, "            _xdc_v = _xdc_s.pop()\n            _xdc_pc = %u if %s else %u\n            continue\n", instruction->target, condition,
                   instruction->offset + instruction->size);
        return true;
    } else switch (id) {
            case PY_ID(NOP):
            case PY_ID(RESUME):
            case PY_ID(NOT_TAKEN):
            case PY_ID(PRECALL): break;
            case PY_ID(PUSH_NULL): xdc_append(output, "            _xdc_s.append(_xdc_null)\n"); break;
            case PY_ID(LOAD_SMALL_INT): xdc_printf(output, "            _xdc_s.append(%lld)\n", (long long)arg); break;
            case PY_ID(LOAD_CONST):
            case PY_ID(RETURN_CONST):
                xdc_append(output, id == PY_ID(RETURN_CONST) ? "            return " : "            _xdc_s.append(");
                if (!py_constant(backend, arg)) return false;
                xdc_append(output, id == PY_ID(RETURN_CONST) ? "\n" : ")\n");
                if (id == PY_ID(RETURN_CONST)) return true;
                break;
            case PY_ID(LOAD_FAST):
            case PY_ID(LOAD_FAST_CHECK):
            case PY_ID(LOAD_FAST_BORROW):
                if (!py_emit_local_load(backend, arg)) return false;
                break;
            case PY_ID(LOAD_FAST_LOAD_FAST):
            case PY_ID(LOAD_FAST_BORROW_LOAD_FAST_BORROW):
                if (!py_emit_local_load(backend, arg) || !py_emit_local_load(backend, instruction->second)) return false;
                break;
            case PY_ID(STORE_FAST):
            case PY_ID(STORE_FAST_LOAD_FAST):
            case PY_ID(STORE_FAST_STORE_FAST):
                if (arg < 0 || (uint64_t)arg >= backend->method->local_count) return false;
                xdc_printf(output, "            _xdc_l[%lld] = _xdc_s.pop()\n", (long long)arg);
                if (id == PY_ID(STORE_FAST_LOAD_FAST)) {
                    if (!py_emit_local_load(backend, instruction->second)) return false;
                } else if (id == PY_ID(STORE_FAST_STORE_FAST)) {
                    if (instruction->second < 0 || (uint64_t)instruction->second >= backend->method->local_count) return false;
                    xdc_printf(output, "            _xdc_l[%lld] = _xdc_s.pop()\n", (long long)instruction->second);
                }
                break;
            case PY_ID(POP_TOP):
            case PY_ID(POP_ITER): xdc_append(output, "            _xdc_s.pop()\n"); break;
            case PY_ID(END_FOR):
                xdc_append(output, "            _xdc_s.pop()\n");
                if (instruction->need == 2) xdc_append(output, "            _xdc_s.pop()\n");
                break;
            case PY_ID(LOAD_GLOBAL): {
                bool pair = instruction->delta == 2;
                if (pair && backend->mode < XXBYTE_PYTHON_MODE(3, 13)) xdc_append(output, "            _xdc_s.append(_xdc_null)\n");
                xdc_append(output, "            _xdc_s.append(_xdc_global(");
                if (!py_name(backend, arg)) return false;
                xdc_append(output, "))\n");
                if (pair && backend->mode >= XXBYTE_PYTHON_MODE(3, 13)) xdc_append(output, "            _xdc_s.append(_xdc_null)\n");
                break;
            }
            case PY_ID(STORE_GLOBAL):
                xdc_append(output, "            _xdc_g[");
                if (!py_name(backend, arg)) return false;
                xdc_append(output, "] = _xdc_s.pop()\n");
                break;
            case PY_ID(LOAD_ATTR):
            case PY_ID(LOAD_METHOD): {
                bool pair = id == PY_ID(LOAD_METHOD) || instruction->delta == 1;
                xdc_append(output, "            _xdc_o = _xdc_s.pop()\n");
                if (pair && backend->mode < XXBYTE_PYTHON_MODE(3, 13)) xdc_append(output, "            _xdc_s.append(_xdc_null)\n");
                xdc_append(output, "            _xdc_s.append(_xdc_b.getattr(_xdc_o, ");
                if (!py_name(backend, arg)) return false;
                xdc_append(output, "))\n");
                if (pair && backend->mode >= XXBYTE_PYTHON_MODE(3, 13)) xdc_append(output, "            _xdc_s.append(_xdc_null)\n");
                break;
            }
            case PY_ID(STORE_ATTR):
                xdc_append(output, "            _xdc_o = _xdc_s.pop()\n            _xdc_v = _xdc_s.pop()\n            _xdc_b.setattr(_xdc_o, ");
                if (!py_name(backend, arg)) return false;
                xdc_append(output, ", _xdc_v)\n");
                break;
            case PY_ID(UNARY_POSITIVE):
            case PY_ID(UNARY_NEGATIVE):
            case PY_ID(UNARY_NOT):
            case PY_ID(UNARY_INVERT):
                xdc_printf(output, "            _xdc_s.append(%s_xdc_s.pop())\n",
                           id == PY_ID(UNARY_POSITIVE)   ? "+"
                           : id == PY_ID(UNARY_NEGATIVE) ? "-"
                           : id == PY_ID(UNARY_NOT)      ? "not "
                                                         : "~");
                break;
            case PY_ID(TO_BOOL): xdc_append(output, "            _xdc_s.append(_xdc_b.bool(_xdc_s.pop()))\n"); break;
            case PY_ID(GET_ITER): xdc_append(output, "            _xdc_s.append(_xdc_b.iter(_xdc_s.pop()))\n"); break;
            case PY_ID(BINARY_SUBSCR): xdc_append(output, "            _xdc_r = _xdc_s.pop()\n            _xdc_s.append(_xdc_s.pop()[_xdc_r])\n"); break;
            case PY_ID(STORE_SUBSCR):
                xdc_append(output, "            _xdc_r = _xdc_s.pop()\n            _xdc_o = _xdc_s.pop()\n            _xdc_o[_xdc_r] = _xdc_s.pop()\n");
                break;
            case PY_ID(COMPARE_OP):
            case PY_ID(IS_OP):
            case PY_ID(CONTAINS_OP): {
                static const char *const comparisons[] = {"<", "<=", "==", "!=", ">", ">=", "in", "not in", "is", "is not"};
                const char *comparison;
                bool force_bool = false;
                if (id == PY_ID(COMPARE_OP)) {
                    int64_t compare = arg;
                    if (backend->mode >= XXBYTE_PYTHON_MODE(3, 13)) {
                        compare >>= 5;
                        force_bool = (instruction->raw & 16) != 0;
                    } else if (backend->mode >= XXBYTE_PYTHON_MODE(3, 12)) compare >>= 4;
                    if (compare < 0 || compare >= 10) return false;
                    comparison = comparisons[compare];
                } else {
                    if (arg != 0 && arg != 1) return false;
                    comparison = id == PY_ID(IS_OP) ? (arg ? "is not" : "is") : (arg ? "not in" : "in");
                }
                xdc_append(output, "            _xdc_r = _xdc_s.pop()\n            _xdc_a = _xdc_s.pop()\n");
                xdc_printf(output, "            _xdc_s.append(%s_xdc_a %s _xdc_r%s)\n", force_bool ? "_xdc_b.bool(" : "", comparison, force_bool ? ")" : "");
                break;
            }
            case PY_ID(BUILD_LIST):
            case PY_ID(BUILD_TUPLE):
            case PY_ID(BUILD_SET):
            case PY_ID(BUILD_SLICE):
                if (arg) xdc_printf(output, "            _xdc_a = _xdc_s[-%lld:]\n            del _xdc_s[-%lld:]\n", (long long)arg, (long long)arg);
                else xdc_append(output, "            _xdc_a = []\n");
                xdc_printf(output, "            _xdc_s.append(_xdc_b.%s(%s_xdc_a))\n",
                           id == PY_ID(BUILD_TUPLE)   ? "tuple"
                           : id == PY_ID(BUILD_SET)   ? "set"
                           : id == PY_ID(BUILD_SLICE) ? "slice"
                                                      : "list",
                           id == PY_ID(BUILD_SLICE) ? "*" : "");
                break;
            case PY_ID(CALL_FUNCTION):
            case PY_ID(CALL_METHOD):
            case PY_ID(CALL):
                if (arg) xdc_printf(output, "            _xdc_a = _xdc_s[-%lld:]\n            del _xdc_s[-%lld:]\n", (long long)arg, (long long)arg);
                else xdc_append(output, "            _xdc_a = []\n");
                if (id != PY_ID(CALL_FUNCTION) && backend->mode >= XXBYTE_PYTHON_MODE(3, 13)) xdc_append(output, "            _xdc_s.pop()\n");
                xdc_append(output, "            _xdc_f = _xdc_s.pop()\n");
                if (id != PY_ID(CALL_FUNCTION) && backend->mode < XXBYTE_PYTHON_MODE(3, 13)) xdc_append(output, "            _xdc_s.pop()\n");
                xdc_append(output, "            _xdc_s.append(_xdc_f(*_xdc_a))\n");
                break;
            case PY_ID(RETURN_VALUE): xdc_append(output, "            return _xdc_s.pop()\n"); return true;
            case PY_ID(JUMP_ABSOLUTE):
            case PY_ID(JUMP_FORWARD):
            case PY_ID(JUMP_BACKWARD):
            case PY_ID(JUMP_BACKWARD_NO_INTERRUPT): xdc_printf(output, "            _xdc_pc = %u\n            continue\n", instruction->target); return true;
            case PY_ID(JUMP_IF_FALSE_OR_POP):
            case PY_ID(JUMP_IF_TRUE_OR_POP):
                xdc_printf(output,
                           "            if %s_xdc_s[-1]:\n                _xdc_pc = %u\n            else:\n                _xdc_s.pop()\n                _xdc_pc = %u\n  "
                           "          continue\n",
                           id == PY_ID(JUMP_IF_FALSE_OR_POP) ? "not " : "", instruction->target, instruction->offset + instruction->size);
                return true;
            case PY_ID(FOR_ITER):
                xdc_append(output, "            try:\n                _xdc_v = _xdc_b.next(_xdc_s[-1])\n            except _xdc_b.StopIteration:\n");
                if (instruction->branch_delta == -1) xdc_append(output, "                _xdc_s.pop()\n");
                xdc_printf(output,
                           "                _xdc_pc = %u\n            else:\n                _xdc_s.append(_xdc_v)\n                _xdc_pc = %u\n            continue\n",
                           instruction->target, instruction->offset + instruction->size);
                return true;
            case PY_ID(DUP_TOP): xdc_append(output, "            _xdc_s.append(_xdc_s[-1])\n"); break;
            case PY_ID(COPY): xdc_printf(output, "            _xdc_s.append(_xdc_s[-%lld])\n", (long long)arg); break;
            case PY_ID(SWAP): xdc_printf(output, "            _xdc_s[-1], _xdc_s[-%lld] = _xdc_s[-%lld], _xdc_s[-1]\n", (long long)arg, (long long)arg); break;
            case PY_ID(ROT_TWO):
            case PY_ID(ROT_THREE):
            case PY_ID(ROT_FOUR): xdc_printf(output, "            _xdc_s.insert(_xdc_b.len(_xdc_s) - %d, _xdc_s.pop())\n", instruction->need); break;
            default: return false;
        }
    xdc_printf(output, "            _xdc_pc = %u\n            continue\n", instruction->offset + instruction->size);
    return true;
}

xxdecompiler_status xdc_decompile_python(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    py_backend backend;
    size_t offset = 0, capacity, i, blocks = 1;
    xxdecompiler_status status = XXDECOMPILER_OK;
    char *name = NULL;
    memset(&backend, 0, sizeof(backend));
    backend.method = method;
    backend.result = result;
    backend.options = xdc_options(options);
    backend.mode = method->mode ? method->mode : XXBYTE_PYTHON_MODE_DEFAULT;
    if (backend.mode < XXBYTE_PYTHON_MODE(3, 0) || backend.mode > XXBYTE_PYTHON_MODE(3, 14))
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "Python source backend requires CPython 3.0–3.14 bytecode");
    if ((method->flags & (XXDECOMPILER_METHOD_UNSUPPORTED | XXDECOMPILER_METHOD_EXCEPTION_HANDLERS)) || !method->code || !method->code_size)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "Python function metadata contains unsupported closures, arguments or exception handling");
    if (method->code_size > UINT32_MAX || method->local_count < method->parameter_count || method->local_count > 65535)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "Python function code/local bounds are invalid");
    backend.stack_limit = method->max_stack ? method->max_stack : 256;
    if (backend.stack_limit > PY_STACK_LIMIT) return xdc_fail(result, XXDECOMPILER_LIMIT_REACHED, 0, "Python stacksize exceeds1024 supported slots");
    backend.mask_words = (backend.stack_limit + 63) / 64;
    capacity = method->code_size / (backend.mode < XXBYTE_PYTHON_MODE(3, 6) ? 1u : 2u) + 1;
    if (capacity > backend.options.max_instructions) capacity = backend.options.max_instructions;
    if (!capacity || capacity > SIZE_MAX / sizeof(*backend.instructions) || method->code_size > 16u * 1024u * 1024u ||
        (uint64_t)capacity * (sizeof(*backend.instructions) + sizeof(*backend.queue) + sizeof(*backend.depths) + backend.mask_words * sizeof(*backend.masks)) +
                ((uint64_t)method->code_size + 1) * sizeof(*backend.boundaries) >
            UINT64_C(128) * 1024 * 1024)
        return xdc_fail(result, XXDECOMPILER_LIMIT_REACHED, 0, "Python instruction image exceeds resource limits");
    backend.instructions = (py_instruction *)calloc(capacity, sizeof(*backend.instructions));
    backend.boundaries = (uint32_t *)malloc((method->code_size + 1) * sizeof(*backend.boundaries));
    if (!backend.instructions || !backend.boundaries) {
        status = XXDECOMPILER_OUT_OF_MEMORY;
        goto done;
    }
    for (i = 0; i <= method->code_size; ++i) backend.boundaries[i] = UINT32_MAX;
    while (offset < method->code_size) {
        xxbyte_instruction decoded;
        py_instruction *instruction;
        if (backend.count == capacity) {
            status = xdc_fail(result, XXDECOMPILER_LIMIT_REACHED, (uint32_t)offset, "Python instruction count limit reached");
            goto done;
        }
        if (xxbyte_decode_ex(XXBYTE_FAMILY_PYTHON, backend.mode, method->decode_context, method->code + offset, method->code_size - offset, offset, &decoded) !=
            XXBYTE_STATUS_OK) {
            status = xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, (uint32_t)offset, "Malformed Python instruction");
            goto done;
        }
        instruction = backend.instructions + backend.count;
        instruction->offset = (uint32_t)offset;
        instruction->size = decoded.size;
        instruction->id = decoded.id;
        instruction->name = decoded.mnemonic;
        instruction->arg = decoded.operand_count ? decoded.operands[0].value : 0;
        instruction->raw = decoded.operand_count ? decoded.operands[0].extra : 0;
        instruction->second = decoded.operand_count > 1 ? decoded.operands[1].value : 0;
        if (instruction->id == PY_ID(BINARY_OP) && backend.mode >= XXBYTE_PYTHON_MODE(3, 14) && instruction->arg == 26) instruction->id = PY_ID(BINARY_SUBSCR);
        if (!py_effect(&backend, instruction)) {
            status = xdc_fail(result, XXDECOMPILER_UNSUPPORTED, (uint32_t)offset, "Python opcode %s or operand is unsupported", decoded.mnemonic);
            goto done;
        }
        if (instruction->flow == 1 || instruction->flow == 2) {
            if (instruction->arg < 0 || (uint64_t)instruction->arg >= method->code_size) {
                status = xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, (uint32_t)offset, "Python jump is outside the function");
                goto done;
            }
            instruction->target = (uint32_t)instruction->arg;
            blocks += instruction->flow == 2 ? 2 : 1;
        }
        backend.boundaries[offset] = (uint32_t)backend.count++;
        offset += decoded.size;
    }
    if (blocks > backend.options.max_blocks) {
        status = xdc_fail(result, XXDECOMPILER_LIMIT_REACHED, 0, "Python control-flow block limit reached");
        goto done;
    }
    for (i = 0; i < backend.count; ++i) {
        py_instruction *instruction = backend.instructions + i;
        if (instruction->flow == 1 || instruction->flow == 2) {
            uint32_t target = backend.boundaries[instruction->target];
            if (target == UINT32_MAX) {
                status = xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, instruction->offset, "Python jump targets a prefix operand or inline cache");
                goto done;
            }
            if (instruction->id == PY_ID(FOR_ITER) && backend.mode >= XXBYTE_PYTHON_MODE(3, 12)) {
                py_instruction *cleanup = backend.instructions + target;
                uint32_t skip = cleanup->size;
                if (cleanup->id != PY_ID(END_FOR)) {
                    status = xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, instruction->offset, "Python FOR_ITER has no END_FOR cleanup");
                    goto done;
                }
                if (backend.mode == XXBYTE_PYTHON_MODE(3, 13)) {
                    if ((size_t)target + 1 >= backend.count || backend.instructions[target + 1].id != PY_ID(POP_TOP)) {
                        status = xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, instruction->offset, "Python3.13 iterator cleanup is malformed");
                        goto done;
                    }
                    skip += backend.instructions[target + 1].size;
                }
                instruction->target += skip;
                if (instruction->target >= method->code_size || backend.boundaries[instruction->target] == UINT32_MAX) {
                    status = xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, instruction->offset, "Python iterator cleanup exits function");
                    goto done;
                }
            }
        }
    }
    backend.queue = (uint32_t *)malloc(backend.count * sizeof(*backend.queue));
    backend.depths = (uint16_t *)malloc(backend.count * sizeof(*backend.depths));
    backend.masks = (uint64_t *)calloc(backend.count * backend.mask_words, sizeof(*backend.masks));
    if (!backend.queue || !backend.depths || !backend.masks) {
        status = XXDECOMPILER_OUT_OF_MEMORY;
        goto done;
    }
    for (i = 0; i < backend.count; ++i) backend.depths[i] = UINT16_MAX;
    if (!py_analyze(&backend)) {
        status = result->status;
        goto done;
    }
    name = xdc_identifier(method->name, XXDECOMPILER_PYTHON);
    if (!name) {
        status = XXDECOMPILER_OUT_OF_MEMORY;
        goto done;
    }
    xdc_buffer_init(&backend.output, backend.options.max_output_bytes);
    xdc_printf(&backend.output, "def %s(", name);
    for (i = 0; i < method->parameter_count; ++i) xdc_printf(&backend.output, "%sarg%zu", i ? ", " : "", i);
    xdc_append(&backend.output,
               "):\n    import builtins as _xdc_b\n    import operator as _xdc_op\n    import struct as _xdc_struct\n    _xdc_g = _xdc_b.globals()\n    def "
               "_xdc_global(_xdc_n):\n        if _xdc_n in _xdc_g:\n            return _xdc_g[_xdc_n]\n        try:\n            return _xdc_b.getattr(_xdc_b, _xdc_n)\n "
               "       except _xdc_b.AttributeError:\n            raise _xdc_b.NameError(\"name %r is not defined\" % _xdc_n) from None\n    _xdc_unbound = "
               "_xdc_b.object()\n    _xdc_null = _xdc_b.object()\n");
    xdc_printf(&backend.output, "    _xdc_l = [_xdc_unbound] * %zu\n", method->local_count);
    for (i = 0; i < method->parameter_count; ++i) xdc_printf(&backend.output, "    _xdc_l[%zu] = arg%zu\n", i, i);
    xdc_append(&backend.output, "    _xdc_s = []\n    _xdc_pc = 0\n    while True:\n");
    for (i = 0; i < backend.count; ++i) {
        py_instruction *instruction = backend.instructions + i;
        if (backend.depths[i] == UINT16_MAX) continue;
        xdc_printf(&backend.output, "        %s _xdc_pc == %u:\n", i ? "elif" : "if", instruction->offset);
        if (!py_emit_instruction(&backend, instruction)) {
            status = backend.output.status != XXDECOMPILER_OK ? backend.output.status
                                                              : xdc_fail(result, XXDECOMPILER_UNSUPPORTED, instruction->offset,
                                                                         "Python metadata or opcode %s cannot be represented safely", instruction->name);
            goto done;
        }
    }
    xdc_append(&backend.output, "        else:\n            raise _xdc_b.RuntimeError('invalid generated control-flow state')\n");
    if (backend.output.status != XXDECOMPILER_OK) {
        status = backend.output.status;
        goto done;
    }
    result->source = backend.output.data;
    result->source_size = backend.output.size;
    result->status = XXDECOMPILER_OK;
    backend.output.data = NULL;
done:
    free(name);
    free(backend.instructions);
    free(backend.boundaries);
    free(backend.queue);
    free(backend.depths);
    free(backend.masks);
    xdc_buffer_free(&backend.output);
    if (status != XXDECOMPILER_OK && result->status == XXDECOMPILER_OK) xdc_fail(result, status, 0, "Python decompilation failed");
    return status;
}
