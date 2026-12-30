/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define XS_REGS 512u
#define XS_STACK 256u
#define XS_CODE (16u * 1024u * 1024u)
#define XS_NODES 100000u

typedef struct xs_node {
    xxbyte_instruction ins;
    uint32_t offset, target;
    int need, delta, height;
    unsigned jump, conditional, terminal, incoming;
} xs_node;
typedef struct xs_state {
    const xxdecompiler_method *method;
    const xxdecompiler_options *options;
    xxdecompiler_result *result;
    xs_node *nodes;
    size_t count, registers, max_height;
    uint32_t mode;
    xxdecompiler_family family;
    xxdecompiler_language language;
} xs_state;

static xxdecompiler_status xs_error(xs_state *s, const xs_node *n, xxdecompiler_status status, const char *why)
{
    return xdc_fail(s->result, status, n == NULL ? 0 : n->offset, "%s: %s%s%s%s", xxbyte_family_name((xxbyte_family)s->family), why, n == NULL ? "" : " (",
                    n == NULL ? "" : n->ins.mnemonic, n == NULL ? "" : ")");
}
static uint32_t xs_find(const xs_state *s, int64_t address)
{
    size_t lo = 0, hi = s->count;
    if (address < 0) return UINT32_MAX;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (s->nodes[mid].ins.address < (uint64_t)address) lo = mid + 1;
        else hi = mid;
    }
    return lo < s->count && s->nodes[lo].ins.address == (uint64_t)address ? (uint32_t)lo : UINT32_MAX;
}
static int xs_register(xs_state *s, int64_t value)
{
    if (value < 0 || (uint64_t)value >= XS_REGS) return 0;
    if ((size_t)value + 1 > s->registers) s->registers = (size_t)value + 1;
    return 1;
}
static int xs_resolve(const xs_state *s, xxdecompiler_symbol_kind kind, int64_t index, xxdecompiler_symbol *symbol)
{
    memset(symbol, 0, sizeof(*symbol));
    return index >= 0 && (uint64_t)index <= UINT32_MAX && s->method->resolve != NULL && s->method->resolve(s->method->resolve_context, kind, (uint32_t)index, symbol) &&
           !(symbol->flags & XXDECOMPILER_METHOD_UNSUPPORTED);
}
/* Always injective, safe in every supported scripting language, and immune to
 * keywords, Ruby constants, NSIS interpolation and compiler-generated names. */
static char *xs_name(const char *name)
{
    static const char hex[] = "0123456789abcdef";
    size_t i, size = name == NULL ? 0 : strlen(name);
    char *out;
    if (size > 4096) return NULL;
    out = (char *)malloc(size * 2 + 5);
    if (out == NULL) return NULL;
    memcpy(out, "xdc_", 4);
    for (i = 0; i < size; ++i) {
        unsigned c = (unsigned char)name[i];
        out[4 + i * 2] = hex[c >> 4];
        out[5 + i * 2] = hex[c & 15];
    }
    out[4 + size * 2] = 0;
    return out;
}
static int xs_string(xdc_buffer *b, const char *text, size_t size, xxdecompiler_language language)
{
    size_t i;
    if (text == NULL && size != 0) return 0;
    if (language == XXDECOMPILER_PASCAL) {
        if (!xdc_append(b, "'")) return 0;
        for (i = 0; i < size; ++i) {
            unsigned c = (unsigned char)text[i];
            if (c == '\'') xdc_append(b, "''");
            else if (c >= 32 && c < 127) xdc_append_n(b, text + i, 1);
            else xdc_printf(b, "'#%u'", c);
        }
        return xdc_append(b, "'");
    }
    xdc_append(b, "\"");
    for (i = 0; i < size; ++i) {
        unsigned c = (unsigned char)text[i];
        if (language == XXDECOMPILER_NSIS) {
            if (c == '$') xdc_append(b, "$$");
            else if (c == '"') xdc_append(b, "$\\\"");
            else if (c == '\n') xdc_append(b, "$\\n");
            else if (c == '\r') xdc_append(b, "$\\r");
            else if (c == '\t') xdc_append(b, "$\\t");
            else if (c < 32 || c >= 127) return 0;
            else xdc_append_n(b, text + i, 1);
        } else if (c == '"' || c == '\\' || (language == XXDECOMPILER_RUBY && c == '#')) {
            xdc_append(b, "\\");
            xdc_append_n(b, text + i, 1);
        } else if (c < 32 || c >= 127) {
            if (language == XXDECOMPILER_LUA) xdc_printf(b, "\\%03u", c);
            else if (language == XXDECOMPILER_RUBY) xdc_printf(b, "\\x%02x", c);
            else if (c < 128) xdc_printf(b, "\\x%02x", c);
            else return 0;
        } else xdc_append_n(b, text + i, 1);
    }
    return xdc_append(b, "\"");
}
static int xs_literal(xs_state *s, xdc_buffer *b, const xxdecompiler_symbol *symbol)
{
    uint64_t bits = symbol->value_bits;
    xxdecompiler_type_kind type = symbol->type.kind;
    if (type == XXDECOMPILER_TYPE_STRING) return xs_string(b, symbol->text, symbol->text_size, s->language);
    if (type == XXDECOMPILER_TYPE_OBJECT && symbol->name == NULL) return xdc_append(b, s->language == XXDECOMPILER_ACTIONSCRIPT ? "null" : "nil");
    if (type == XXDECOMPILER_TYPE_BOOL) return xdc_append(b, bits ? "true" : "false");
    if (type >= XXDECOMPILER_TYPE_I1 && type <= XXDECOMPILER_TYPE_U8) {
        unsigned width = type == XXDECOMPILER_TYPE_I1 || type == XXDECOMPILER_TYPE_U1   ? 8u
                         : type == XXDECOMPILER_TYPE_I2 || type == XXDECOMPILER_TYPE_U2 ? 16u
                         : type == XXDECOMPILER_TYPE_I4 || type == XXDECOMPILER_TYPE_U4 ? 32u
                                                                                        : 64u;
        int is_unsigned = type == XXDECOMPILER_TYPE_U1 || type == XXDECOMPILER_TYPE_U2 || type == XXDECOMPILER_TYPE_U4 || type == XXDECOMPILER_TYPE_U8;
        uint64_t magnitude;
        if (width < 64) {
            uint64_t mask = (UINT64_C(1) << width) - 1;
            bits &= mask;
            if (!is_unsigned && (bits & (UINT64_C(1) << (width - 1)))) bits |= ~mask;
        }
        magnitude = is_unsigned ? bits : (bits & UINT64_C(0x8000000000000000)) ? (~bits + 1) : bits;
        if ((s->family == XXDECOMPILER_FAMILY_LUAJIT || (s->family == XXDECOMPILER_FAMILY_LUA && XXBYTE_LUA_MODE_MINOR(s->mode) < 3)) &&
            magnitude > UINT64_C(9007199254740992))
            return 0;
        if (s->family == XXDECOMPILER_FAMILY_LUA && XXBYTE_LUA_MODE_MINOR(s->mode) >= 3) {
            if (is_unsigned && bits > INT64_MAX) return 0;
            /* Lua parses the positive decimal token before unary minus. 2^63
             * would be a float, so form INT64_MIN using integer operands. */
            if (type == XXDECOMPILER_TYPE_I8 && bits == (uint64_t)INT64_MIN)
                return xdc_append(b, "(-9223372036854775807 - 1)");
        }
        if (s->family == XXDECOMPILER_FAMILY_AVM2 && magnitude > UINT64_C(9007199254740992)) return 0;
        return is_unsigned ? xdc_printf(b, "%" PRIu64, bits) : xdc_printf(b, "%" PRId64, (int64_t)bits);
    }
    if (type == XXDECOMPILER_TYPE_F4 || type == XXDECOMPILER_TYPE_F8) {
        double value;
        if (type == XXDECOMPILER_TYPE_F4) {
            uint32_t low = (uint32_t)bits;
            float f;
            memcpy(&f, &low, 4);
            value = f;
        } else memcpy(&value, &bits, 8);
        if (!isfinite(value)) return 0;
        /* Hexadecimal float syntax differs across these languages. Decimal
         * 17 digits round-trips binary64; append .0 to retain Lua float type. */
        {
            char number[64];
            int length = snprintf(number, sizeof(number), "%.17g", value);
            if (length <= 0 || (size_t)length >= sizeof(number)) return 0;
            for (size_t k = 0; k < (size_t)length; ++k)
                if (number[k] == ',') number[k] = '.';
            xdc_append_n(b, number, (size_t)length);
            if (strchr(number, '.') == NULL && strchr(number, 'e') == NULL && strchr(number, 'E') == NULL) xdc_append(b, ".0");
            return b->status == XXDECOMPILER_OK;
        }
    }
    return 0;
}
static int xs_value(xs_state *s, xdc_buffer *b, const xxbyte_operand *operand)
{
    xxdecompiler_symbol symbol;
    if (operand->type == XXBYTE_OPERAND_REGISTER) return xs_register(s, operand->value) && xdc_printf(b, "__xdc_r%" PRId64, operand->value);
    if (operand->type == XXBYTE_OPERAND_IMMEDIATE) return xdc_printf(b, "%" PRId64, operand->value);
    if (operand->type == XXBYTE_OPERAND_INDEX && xs_resolve(s, XXDECOMPILER_SYMBOL_CONSTANT, operand->value, &symbol)) return xs_literal(s, b, &symbol);
    return 0;
}

static xxdecompiler_status xs_decode(xs_state *s)
{
    size_t pos = 0, capacity = 0;
    uint64_t address = 0;
    while (pos < s->method->code_size) {
        xs_node *n;
        xxbyte_status status;
        if (s->count >= s->options->max_instructions || s->count >= XS_NODES) return xs_error(s, NULL, XXDECOMPILER_LIMIT_REACHED, "instruction limit");
        if (s->count == capacity) {
            size_t next = capacity == 0 ? 32 : capacity * 2;
            xs_node *nodes = (xs_node *)realloc(s->nodes, next * sizeof(*nodes));
            if (nodes == NULL) return xs_error(s, NULL, XXDECOMPILER_OUT_OF_MEMORY, "instruction storage");
            s->nodes = nodes;
            capacity = next;
        }
        n = &s->nodes[s->count];
        memset(n, 0, sizeof(*n));
        n->offset = (uint32_t)pos;
        n->height = -1;
        n->target = UINT32_MAX;
        if (s->family == XXDECOMPILER_FAMILY_YARV && s->method->decode_context != NULL) address = ((const xxbyte_yarv_context *)s->method->decode_context)->base + pos;
        status = xxbyte_decode_ex((xxbyte_family)s->family, s->mode, s->method->decode_context, s->method->code + pos, s->method->code_size - pos, address, &n->ins);
        if (status != XXBYTE_STATUS_OK || n->ins.size == 0 || n->ins.size > s->method->code_size - pos)
            return xdc_fail(s->result, status == XXBYTE_STATUS_UNSUPPORTED_MODE ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_INVALID_IMAGE, (uint32_t)pos, "%s decoder: %s",
                            xxbyte_family_name((xxbyte_family)s->family), xxbyte_status_string(status));
        ++s->count;
        pos += n->ins.size;
        if (s->family == XXDECOMPILER_FAMILY_YARV && (s->mode & 0xffffu) >= XXBYTE_YARV_MODE(2, 7) && s->method->decode_context == NULL)
            address += xxbyte_yarv_insn_len(s->mode, n->ins.opcode);
        else address += n->ins.size;
    }
    {
        size_t i, blocks = 1;
        for (i = 0; i < s->count; ++i) {
            xs_node *n = &s->nodes[i];
            uint32_t j;
            for (j = 0; j < n->ins.operand_count; ++j)
                if (n->ins.operands[j].type == XXBYTE_OPERAND_BRANCH) {
                    uint32_t target = xs_find(s, n->ins.operands[j].value);
                    if (target == UINT32_MAX) return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "branch does not target an instruction");
                    n->target = target;
                    ++s->nodes[target].incoming;
                    ++blocks;
                }
            if (n->ins.group & XXBYTE_GROUP_SWITCH) {
                if (n->ins.table_count > s->options->max_instructions || n->ins.table_count > XS_NODES) return xs_error(s, n, XXDECOMPILER_LIMIT_REACHED, "switch limit");
                for (j = 0; j < n->ins.table_count; ++j) {
                    int64_t key, target;
                    if (xxbyte_switch_entry(&n->ins, j, &key, &target) != XXBYTE_STATUS_OK || xs_find(s, target) == UINT32_MAX)
                        return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "invalid switch target");
                }
                blocks += n->ins.table_count;
            }
            if (blocks > s->options->max_blocks) return xs_error(s, n, XXDECOMPILER_LIMIT_REACHED, "block limit");
        }
    }
    return XXDECOMPILER_OK;
}
static const char *xs_lua_binary(uint32_t id)
{
    switch (id) {
        case XXBYTE_LUA_ID_ADD: return "+";
        case XXBYTE_LUA_ID_SUB: return "-";
        case XXBYTE_LUA_ID_MUL: return "*";
        case XXBYTE_LUA_ID_DIV: return "/";
        case XXBYTE_LUA_ID_POW: return "^";
        case XXBYTE_LUA_ID_MOD: return "%";
        case XXBYTE_LUA_ID_IDIV: return "//";
        case XXBYTE_LUA_ID_BAND: return "&";
        case XXBYTE_LUA_ID_BOR: return "|";
        case XXBYTE_LUA_ID_BXOR: return "~";
        case XXBYTE_LUA_ID_SHL: return "<<";
        case XXBYTE_LUA_ID_SHR: return ">>";
        default: return NULL;
    }
}
static const char *xs_jit_binary(uint32_t id)
{
    if (id >= XXBYTE_LUAJIT_ID_ADDVN && id <= XXBYTE_LUAJIT_ID_MODVV) {
        static const char *ops[] = {"+", "-", "*", "/", "%"};
        return ops[(id - XXBYTE_LUAJIT_ID_ADDVN) % 5];
    }
    return id == XXBYTE_LUAJIT_ID_POW ? "^" : NULL;
}
static const char *xs_ruby_binary(uint32_t id)
{
    switch (id) {
        case XXBYTE_YARV_ID_OPT_PLUS: return "+";
        case XXBYTE_YARV_ID_OPT_MINUS: return "-";
        case XXBYTE_YARV_ID_OPT_MULT: return "*";
        case XXBYTE_YARV_ID_OPT_DIV: return "/";
        case XXBYTE_YARV_ID_OPT_MOD: return "%";
        case XXBYTE_YARV_ID_OPT_EQ: return "==";
        case XXBYTE_YARV_ID_OPT_LT: return "<";
        case XXBYTE_YARV_ID_OPT_LE: return "<=";
        case XXBYTE_YARV_ID_OPT_GT: return ">";
        case XXBYTE_YARV_ID_OPT_GE: return ">=";
        case XXBYTE_YARV_ID_OPT_LTLT: return "<<";
        case XXBYTE_YARV_ID_OPT_AND: return "&";
        case XXBYTE_YARV_ID_OPT_OR: return "|";
        default: return NULL;
    }
}
static const char *xs_avm_binary(uint32_t opcode)
{
    switch (opcode) {
        case 0xa0:
        case 0xc5: return "+";
        case 0xa1:
        case 0xc6: return "-";
        case 0xa2:
        case 0xc7: return "*";
        case 0xa3: return "/";
        case 0xa4: return "%";
        case 0xa5: return "<<";
        case 0xa6: return ">>";
        case 0xa7: return ">>>";
        case 0xa8: return "&";
        case 0xa9: return "|";
        case 0xaa: return "^";
        case 0xab: return "==";
        case 0xac: return "===";
        case 0xad: return "<";
        case 0xae: return "<=";
        case 0xaf: return ">";
        case 0xb0: return ">=";
        default: return NULL;
    }
}
static const char *xs_vb_binary(uint32_t id, int *width)
{
    *width = 4;
    switch (id) {
        case XXBYTE_VB_ID_ADDI2: *width = 2; return "+";
        case XXBYTE_VB_ID_SUBI2: *width = 2; return "-";
        case XXBYTE_VB_ID_MULI2: *width = 2; return "*";
        case XXBYTE_VB_ID_ADDI4: return "+";
        case XXBYTE_VB_ID_SUBI4: return "-";
        case XXBYTE_VB_ID_MULI4: return "*";
        /* Integer divide and Mod have VB6-specific overflow behavior; they need
         * a separate proof, so this initial lowering deliberately excludes them. */
        default: return NULL;
    }
}
static int xs_ifps_slot(const xs_state *s, const xxbyte_operand *o)
{
    if (o->type != XXBYTE_OPERAND_INDEX) return -1;
    if (o->kind == XXBYTE_INDEX_ARGUMENT && o->value == -1 && s->method->parameter_count == 0 && s->method->return_type.kind == XXDECOMPILER_TYPE_I4) return 0;
    if (o->kind == XXBYTE_INDEX_LOCAL && o->value >= 1 && (uint64_t)o->value <= s->method->local_count) return (int)o->value;
    return -1;
}
static int xs_yarv_local(const xs_state *s, const xxbyte_operand *o)
{
    size_t total = s->method->parameter_count + s->method->local_count;
    /* Ruby VM environment header occupies three VALUEs. The local table's
     * first parameter has index local_table_size + 2, its last entry 3. */
    if (o->type != XXBYTE_OPERAND_INDEX || o->kind != XXBYTE_INDEX_LOCAL || o->extra != 0 || o->value < 3 || (uint64_t)o->value > total + 2) return -1;
    return (int)(total + 2 - (size_t)o->value);
}
static xxdecompiler_status xs_classify(xs_state *s)
{
    size_t i;
    for (i = 0; i < s->count; ++i) {
        xs_node *n = &s->nodes[i];
        const xxbyte_instruction *in = &n->ins;
        uint32_t id = in->id, op = in->opcode, k;
        int ok = 0;
        for (k = 0; k < in->operand_count; ++k)
            if (in->operands[k].type == XXBYTE_OPERAND_REGISTER && !xs_register(s, in->operands[k].value))
                return xs_error(s, n, XXDECOMPILER_LIMIT_REACHED, "register index limit");
        switch (s->family) {
            case XXDECOMPILER_FAMILY_LUA:
                if (id == XXBYTE_LUA_ID_MOVE || id == XXBYTE_LUA_ID_LOADK || id == XXBYTE_LUA_ID_LOADI || id == XXBYTE_LUA_ID_LOADF || id == XXBYTE_LUA_ID_LOADFALSE ||
                    id == XXBYTE_LUA_ID_LOADTRUE || id == XXBYTE_LUA_ID_LOADBOOL || id == XXBYTE_LUA_ID_LFALSESKIP || id == XXBYTE_LUA_ID_LOADNIL ||
                    id == XXBYTE_LUA_ID_UNM || id == XXBYTE_LUA_ID_NOT || id == XXBYTE_LUA_ID_LEN || id == XXBYTE_LUA_ID_BNOT)
                    ok = 1;
                else if (id == XXBYTE_LUA_ID_VARARGPREP)
                    /* A fixed-argument body can ignore the prepared vararg
                     * area. A VARARG read still requires explicit support. */
                    ok = i == 0 && in->operand_count == 1 && (uint64_t)in->operands[0].value == s->method->parameter_count;
                else if (id == XXBYTE_LUA_ID_GETGLOBAL || id == XXBYTE_LUA_ID_SETGLOBAL)
                    ok = in->operand_count == 2 && in->operands[1].type == XXBYTE_OPERAND_INDEX;
                else if (id == XXBYTE_LUA_ID_CALL) {
                    const int64_t base = in->operands[0].value, args = in->operands[1].value, results = in->operands[2].value;
                    /* B includes the function and C is one plus the result
                     * count. A zero field refers to a dynamic stack top. */
                    if (!args || !results) return xs_error(s, n, XXDECOMPILER_UNSUPPORTED, "open Lua call argument or result list");
                    if (base + args > 255 || base + results - 1 > 255)
                        return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "Lua call register range");
                    ok = 1;
                } else if (id == XXBYTE_LUA_ID_TEST || id == XXBYTE_LUA_ID_TESTSET) {
                    /* The operand before the implicit skip target is C in
                     * 5.0-5.3 and the single k bit from 5.4 onwards. */
                    if (in->operand_count < 3 || in->operands[in->operand_count - 2].value > 1 ||
                        i + 1 >= s->count || s->nodes[i + 1].ins.id != XXBYTE_LUA_ID_JMP)
                        return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "invalid Lua truth test or following jump");
                    n->conditional = 1;
                    ok = 1;
                } else if (xs_lua_binary(id) != NULL) {
                    ok = 1;
                    if (XXBYTE_LUA_MODE_MINOR(s->mode) >= 4) {
                        uint32_t tm = 0;
                        switch (id) {
                            case XXBYTE_LUA_ID_ADD: tm = 6; break;
                            case XXBYTE_LUA_ID_SUB: tm = 7; break;
                            case XXBYTE_LUA_ID_MUL: tm = 8; break;
                            case XXBYTE_LUA_ID_MOD: tm = 9; break;
                            case XXBYTE_LUA_ID_POW: tm = 10; break;
                            case XXBYTE_LUA_ID_DIV: tm = 11; break;
                            case XXBYTE_LUA_ID_IDIV: tm = 12; break;
                            case XXBYTE_LUA_ID_BAND: tm = 13; break;
                            case XXBYTE_LUA_ID_BOR: tm = 14; break;
                            case XXBYTE_LUA_ID_BXOR: tm = 15; break;
                            case XXBYTE_LUA_ID_SHL: tm = 16; break;
                            case XXBYTE_LUA_ID_SHR: tm = 17; break;
                            default: break;
                        }
                        if (i + 2 >= s->count || s->nodes[i + 1].ins.id != XXBYTE_LUA_ID_MMBIN || s->nodes[i + 1].ins.operand_count != 3 ||
                            s->nodes[i + 1].ins.operands[0].value != in->operands[1].value || s->nodes[i + 1].ins.operands[1].value != in->operands[2].value ||
                            s->nodes[i + 1].ins.operands[2].value != tm)
                            return xs_error(s, n, XXDECOMPILER_UNSUPPORTED, "arithmetic requires matching metamethod fallback");
                        n->jump = 1;
                        n->target = (uint32_t)i + 2;
                    }
                } else if (id == XXBYTE_LUA_ID_MMBIN) {
                    if (i == 0 || !s->nodes[i - 1].jump || s->nodes[i - 1].target != i + 1 || xs_lua_binary(s->nodes[i - 1].ins.id) == NULL) break;
                    /* The preceding source operator includes the fallback, so
                     * this entry is unreachable and may not be a branch target. */
                    if (n->incoming != 0) return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "branch into metamethod fallback");
                    ok = 1;
                } else if (id == XXBYTE_LUA_ID_JMP) {
                    ok = 1;
                    n->jump = 1;
                } else if (id == XXBYTE_LUA_ID_EQ || id == XXBYTE_LUA_ID_LT || id == XXBYTE_LUA_ID_LE) {
                    ok = 1;
                    n->conditional = 1;
                } else if (id == XXBYTE_LUA_ID_RETURN || id == XXBYTE_LUA_ID_RETURN0 || id == XXBYTE_LUA_ID_RETURN1) {
                    if (id == XXBYTE_LUA_ID_RETURN) {
                        if (in->operands[1].value == 0) break;
                        if (XXBYTE_LUA_MODE_MINOR(s->mode) >= 4) {
                            /* C restores the caller's frame after VARARGPREP.
                             * The k bit would also require closing locals. */
                            size_t frame = s->nodes[0].ins.id == XXBYTE_LUA_ID_VARARGPREP ? s->method->parameter_count + 1 : 0;
                            if ((uint64_t)in->operands[2].value != frame || in->operands[3].value != 0) break;
                        }
                    }
                    ok = 1;
                    n->terminal = 1;
                }
                if (ok && (id == XXBYTE_LUA_ID_LOADBOOL || id == XXBYTE_LUA_ID_LFALSESKIP) && n->target != UINT32_MAX) n->jump = 1;
                break;
            case XXDECOMPILER_FAMILY_LUAJIT:
                if (id == XXBYTE_LUAJIT_ID_MOV || id == XXBYTE_LUAJIT_ID_NOT || id == XXBYTE_LUAJIT_ID_UNM || id == XXBYTE_LUAJIT_ID_LEN ||
                    id == XXBYTE_LUAJIT_ID_KSHORT || id == XXBYTE_LUAJIT_ID_KNUM || id == XXBYTE_LUAJIT_ID_KSTR || id == XXBYTE_LUAJIT_ID_KPRI ||
                    id == XXBYTE_LUAJIT_ID_KNIL || xs_jit_binary(id) != NULL)
                    ok = 1;
                else if (id == XXBYTE_LUAJIT_ID_JMP) {
                    ok = 1;
                    n->jump = 1;
                } else if (id >= XXBYTE_LUAJIT_ID_ISLT && id <= XXBYTE_LUAJIT_ID_ISNEV) {
                    if (i + 2 >= s->count || s->nodes[i + 1].ins.id != XXBYTE_LUAJIT_ID_JMP) break;
                    ok = 1;
                    n->conditional = 1;
                    n->target = (uint32_t)i + 2;
                } else if (id == XXBYTE_LUAJIT_ID_RET0 || id == XXBYTE_LUAJIT_ID_RET1 || id == XXBYTE_LUAJIT_ID_RET) {
                    if (id == XXBYTE_LUAJIT_ID_RET && in->operands[1].value == 0) break;
                    ok = 1;
                    n->terminal = 1;
                }
                break;
            case XXDECOMPILER_FAMILY_YARV:
                if (id == XXBYTE_YARV_ID_NOP) ok = 1;
                else if (id == XXBYTE_YARV_ID_PUTNIL || id == XXBYTE_YARV_ID_PUTOBJECT || id == XXBYTE_YARV_ID_PUTSTRING || id == XXBYTE_YARV_ID_PUTOBJECT_INT2FIX_0_ ||
                         id == XXBYTE_YARV_ID_PUTOBJECT_INT2FIX_1_) {
                    ok = 1;
                    n->delta = 1;
                } else if (id == XXBYTE_YARV_ID_GETLOCAL || id == XXBYTE_YARV_ID_GETLOCAL_WC_0) {
                    if (xs_yarv_local(s, &in->operands[0]) < 0 || (id == XXBYTE_YARV_ID_GETLOCAL && in->operands[1].value != 0)) break;
                    ok = 1;
                    n->delta = 1;
                } else if (id == XXBYTE_YARV_ID_SETLOCAL || id == XXBYTE_YARV_ID_SETLOCAL_WC_0) {
                    if (xs_yarv_local(s, &in->operands[0]) < 0 || (id == XXBYTE_YARV_ID_SETLOCAL && in->operands[1].value != 0)) break;
                    ok = 1;
                    n->need = 1;
                    n->delta = -1;
                } else if (xs_ruby_binary(id) != NULL) {
                    ok = 1;
                    n->need = 2;
                    n->delta = -1;
                } else if (id == XXBYTE_YARV_ID_DUP) {
                    ok = 1;
                    n->need = 1;
                    n->delta = 1;
                } else if (id == XXBYTE_YARV_ID_SWAP) {
                    ok = 1;
                    n->need = 2;
                } else if (id == XXBYTE_YARV_ID_POP) {
                    ok = 1;
                    n->need = 1;
                    n->delta = -1;
                } else if (id == XXBYTE_YARV_ID_LEAVE) {
                    ok = 1;
                    n->need = 1;
                    n->delta = -1;
                    n->terminal = 1;
                } else if (id == XXBYTE_YARV_ID_JUMP) {
                    ok = 1;
                    n->jump = 1;
                } else if (id == XXBYTE_YARV_ID_BRANCHIF || id == XXBYTE_YARV_ID_BRANCHUNLESS) {
                    ok = 1;
                    n->conditional = 1;
                    n->need = 1;
                    n->delta = -1;
                }
                break;
            case XXDECOMPILER_FAMILY_AVM2:
                if (op == 0x02 || op == 0x09) ok = 1;
                else if ((op >= 0x20 && op <= 0x21) || (op >= 0x24 && op <= 0x28) || (op >= 0x2c && op <= 0x2f)) {
                    ok = 1;
                    n->delta = 1;
                } else if (op == 0x62 || (op >= 0xd0 && op <= 0xd3)) {
                    int64_t reg = op == 0x62 ? in->operands[0].value : (int64_t)(op - 0xd0);
                    if (!xs_register(s, reg)) break;
                    ok = 1;
                    n->delta = 1;
                } else if (op == 0x63 || (op >= 0xd4 && op <= 0xd7)) {
                    int64_t reg = op == 0x63 ? in->operands[0].value : (int64_t)(op - 0xd4);
                    if (!xs_register(s, reg)) break;
                    ok = 1;
                    n->need = 1;
                    n->delta = -1;
                } else if (xs_avm_binary(op) != NULL) {
                    ok = 1;
                    n->need = 2;
                    n->delta = -1;
                } else if (op == 0x29) {
                    ok = 1;
                    n->need = 1;
                    n->delta = -1;
                } else if (op == 0x2a) {
                    ok = 1;
                    n->need = 1;
                    n->delta = 1;
                } else if (op == 0x2b) {
                    ok = 1;
                    n->need = 2;
                } else if (op == 0x73 || op == 0x74 || op == 0x75 || op == 0x76 || op == 0x90 || op == 0x96 || op == 0x97 || op == 0xc4) {
                    ok = 1;
                    n->need = 1;
                } else if (op == 0x47 || op == 0x48) {
                    ok = 1;
                    n->terminal = 1;
                    n->need = op == 0x48;
                    n->delta = -(int)(op == 0x48);
                } else if (op == 0x10) {
                    ok = 1;
                    n->jump = 1;
                } else if (op >= 0x11 && op <= 0x1a) {
                    ok = 1;
                    n->conditional = 1;
                    n->need = op <= 0x12 ? 1 : 2;
                    n->delta = -n->need;
                }
                break;
            case XXDECOMPILER_FAMILY_VB: {
                int width;
                if (id == XXBYTE_VB_ID_LITI2 || id == XXBYTE_VB_ID_LITI2_BYTE || id == XXBYTE_VB_ID_LITI4) {
                    ok = 1;
                    n->delta = 1;
                } else if (xs_vb_binary(id, &width) != NULL) {
                    ok = 1;
                    n->need = 2;
                    n->delta = -1;
                } else if (id == XXBYTE_VB_ID_EXITPROCI2 || id == XXBYTE_VB_ID_EXITPROC) {
                    ok = 1;
                    n->terminal = 1;
                    n->need = s->method->return_type.kind != XXDECOMPILER_TYPE_VOID;
                    n->delta = -n->need;
                }
                /* Frame byte offsets require layout metadata absent from the raw
                 * method API; guessing offsets would silently misidentify args. */
                break;
            }
            case XXDECOMPILER_FAMILY_IFPS:
                if (id == XXBYTE_IFPS_ID_NOP) ok = 1;
                else if (id == XXBYTE_IFPS_ID_ASSIGN && in->operand_count == 2 && xs_ifps_slot(s, &in->operands[0]) >= 0 &&
                         (xs_ifps_slot(s, &in->operands[1]) >= 0 ||
                          (in->operands[1].type == XXBYTE_OPERAND_IMMEDIATE && in->operands[1].size <= 4 && (in->operands[1].flags & XXBYTE_OPERAND_FLAG_SIGNED))))
                    ok = 1;
                else if (id == XXBYTE_IFPS_ID_CALC && in->operand_count == 3 && in->operands[0].value >= 0 && in->operands[0].value <= 2 &&
                         xs_ifps_slot(s, &in->operands[1]) >= 0 &&
                         (xs_ifps_slot(s, &in->operands[2]) >= 0 ||
                          (in->operands[2].type == XXBYTE_OPERAND_IMMEDIATE && in->operands[2].size <= 4 && (in->operands[2].flags & XXBYTE_OPERAND_FLAG_SIGNED))))
                    ok = 1;
                else if (id == XXBYTE_IFPS_ID_PUSHTYPE && in->operand_count == 1 && (in->operands[0].extra & XXBYTE_IFPS_EXTRA_HAS_TYPE) &&
                         XXBYTE_IFPS_EXTRA_BASE_TYPE(in->operands[0].extra) == XXBYTE_IFPS_BT_S32)
                    ok = 1;
                else if (id == XXBYTE_IFPS_ID_RET) {
                    ok = 1;
                    n->terminal = 1;
                }
                /* Full CALC overflow/coercion behavior depends on the IFPS type
                 * table, including Variant and enum ranges. Not guessed here. */
                break;
            case XXDECOMPILER_FAMILY_NSIS:
                if (s->method->parameter_count != 0 || s->method->return_type.kind != XXDECOMPILER_TYPE_VOID) break;
                if (id == XXBYTE_NSIS_ID_EW_RET) {
                    ok = 1;
                    n->terminal = 1;
                } else if (id == XXBYTE_NSIS_ID_EW_NOP && !(in->group & XXBYTE_GROUP_JUMP)) ok = 1;
                else if (id == XXBYTE_NSIS_ID_EW_INTOP && in->operand_count == 4 && in->operands[3].value >= 0 && in->operands[3].value <= 4 &&
                         in->operands[0].value >= 0 && in->operands[0].value < 20)
                    ok = 1;
                else if (id == XXBYTE_NSIS_ID_EW_ASSIGNVAR && in->operand_count == 4 && in->operands[0].value >= 0 && in->operands[0].value < 20) ok = 1;
                else if (id == XXBYTE_NSIS_ID_EW_PUSHPOP && in->operand_count == 3 && in->operands[2].value == 0) {
                    if (in->operands[1].value == 0) {
                        ok = 1;
                        n->delta = 1;
                    } else if (in->operands[1].value == 1 && in->operands[0].value >= 0 && in->operands[0].value < 20) {
                        ok = 1;
                        n->need = 1;
                        n->delta = -1;
                    }
                }
                break;
            default: break;
        }
        if (!ok) return xs_error(s, n, XXDECOMPILER_UNSUPPORTED, "opcode semantics not supported");
        if ((n->jump || n->conditional) && n->target == UINT32_MAX) return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "missing control-flow target");
        if ((s->family == XXDECOMPILER_FAMILY_LUA || s->family == XXDECOMPILER_FAMILY_LUAJIT) && (n->need != 0 || n->delta != 0))
            return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "unexpected Lua stack effect");
    }
    return XXDECOMPILER_OK;
}
static xxdecompiler_status xs_flow(xs_state *s)
{
    uint32_t *queue = (uint32_t *)malloc(s->count * sizeof(*queue));
    size_t head = 0, tail = 0;
    if (queue == NULL) return xs_error(s, NULL, XXDECOMPILER_OUT_OF_MEMORY, "flow storage");
    s->nodes[0].height = 0;
    queue[tail++] = 0;
    while (head < tail) {
        uint32_t index = queue[head++], succ[2];
        size_t k, count = 0;
        xs_node *n = &s->nodes[index];
        int height = n->height + n->delta;
        if (n->height < n->need) {
            free(queue);
            return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "evaluation-stack underflow");
        }
        if (height < 0 || height > (int)XS_STACK || (s->method->max_stack != 0 && height > s->method->max_stack)) {
            free(queue);
            return xs_error(s, n, XXDECOMPILER_LIMIT_REACHED, "evaluation-stack limit");
        }
        if ((size_t)height > s->max_height) s->max_height = (size_t)height;
        if (n->terminal) {
            if (s->family != XXDECOMPILER_FAMILY_NSIS && height != 0) {
                free(queue);
                return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "return leaves evaluation-stack values");
            }
            continue;
        }
        if (n->jump || n->conditional) succ[count++] = n->target;
        if (!n->jump) {
            if (index + 1 == s->count) {
                free(queue);
                return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "control falls beyond method");
            }
            succ[count++] = index + 1;
        }
        for (k = 0; k < count; ++k) {
            xs_node *to = &s->nodes[succ[k]];
            if (to->height == -1) {
                to->height = height;
                queue[tail++] = succ[k];
            } else if (to->height != height) {
                free(queue);
                return xs_error(s, to, XXDECOMPILER_INVALID_IMAGE, "inconsistent stack height at merge");
            }
        }
    }
    free(queue);
    return XXDECOMPILER_OK;
}
static const char *xs_as_type(xxdecompiler_type type)
{
    switch (type.kind) {
        case XXDECOMPILER_TYPE_VOID: return "void";
        case XXDECOMPILER_TYPE_BOOL: return "Boolean";
        case XXDECOMPILER_TYPE_I4: return "int";
        case XXDECOMPILER_TYPE_U4: return "uint";
        case XXDECOMPILER_TYPE_F8: return "Number";
        case XXDECOMPILER_TYPE_STRING: return "String";
        case XXDECOMPILER_TYPE_OBJECT: return type.name == NULL || strcmp(type.name, "*") == 0 ? "*" : NULL;
        default: return NULL;
    }
}
static int xs_begin(xs_state *s, xdc_buffer *b, const char *name)
{
    size_t i;
    switch (s->language) {
        case XXDECOMPILER_LUA:
            xdc_printf(b, "function %s(", name);
            for (i = 0; i < s->method->parameter_count; ++i) xdc_printf(b, "%sarg%zu", i ? ", " : "", i);
            xdc_append(b, ")\n  local __xdc_r = {}\n");
            for (i = 0; i < s->method->parameter_count; ++i) xdc_printf(b, "  __xdc_r[%zu] = arg%zu\n", i, i);
            xdc_append(b, "  local __xdc_pc = 0\n  while true do\n");
            break;
        case XXDECOMPILER_RUBY:
            xdc_printf(b, "def %s(", name);
            for (i = 0; i < s->method->parameter_count; ++i) xdc_printf(b, "%sarg%zu", i ? ", " : "", i);
            xdc_append(b, ")\n");
            for (i = 0; i < s->method->parameter_count + s->method->local_count; ++i) {
                xdc_printf(b, "  __xdc_l%zu = ", i);
                if (i < s->method->parameter_count) xdc_printf(b, "arg%zu\n", i);
                else xdc_append(b, "nil\n");
            }
            /* Locals first assigned inside a Ruby block are block-local.
             * Declare evaluation slots in the method scope so their values
             * survive each iteration of the generated dispatch loop. */
            for (i = 0; i < s->max_height; ++i) xdc_printf(b, "  __xdc_s%zu = nil\n", i);
            xdc_append(b, "  __xdc_pc = 0\n  loop do\n    case __xdc_pc\n");
            break;
        case XXDECOMPILER_ACTIONSCRIPT: {
            const char *type = xs_as_type(s->method->return_type);
            if (type == NULL) return 0;
            xdc_printf(b, "public %sfunction %s(", (s->method->flags & XXDECOMPILER_METHOD_STATIC) ? "static " : "", name);
            for (i = 0; i < s->method->parameter_count; ++i) {
                const char *p = xs_as_type(s->method->parameters[i].type);
                if (p == NULL || strcmp(p, "void") == 0) return 0;
                xdc_printf(b, "%sarg%zu:%s", i ? ", " : "", i, p);
            }
            xdc_printf(b, "):%s {\n", type);
            for (i = 0; i < s->max_height; ++i) xdc_printf(b, "  var __xdc_s%zu:*;\n", i);
            xdc_append(b, "  var __xdc_tmp:*;\n");
            for (i = 0; i < s->registers; ++i) {
                xdc_printf(b, "  var __xdc_r%zu:*", i);
                if (i > 0 && i <= s->method->parameter_count) xdc_printf(b, " = arg%zu", i - 1);
                else if (i == 0 && !(s->method->flags & XXDECOMPILER_METHOD_STATIC)) xdc_append(b, " = this");
                xdc_append(b, ";\n");
            }
            xdc_append(b, "  var __xdc_pc:int = 0;\n  while (true) {\n    switch (__xdc_pc) {\n");
            break;
        }
        case XXDECOMPILER_VISUAL_BASIC:
            if (s->method->parameter_count != 0) return 0;
            if (s->method->return_type.kind == XXDECOMPILER_TYPE_VOID) xdc_printf(b, "Public Sub %s()\n", name);
            else if (s->method->return_type.kind == XXDECOMPILER_TYPE_I2) xdc_printf(b, "Public Function %s() As Short\n", name);
            else if (s->method->return_type.kind == XXDECOMPILER_TYPE_I4) xdc_printf(b, "Public Function %s() As Integer\n", name);
            else return 0;
            for (i = 0; i < s->max_height; ++i) xdc_printf(b, "  Dim __xdc_s%zu As Long\n", i);
            xdc_append(b, "  Dim __xdc_pc As Integer = 0\n  While True\n    Select Case __xdc_pc\n");
            break;
        case XXDECOMPILER_PASCAL:
            if (s->method->parameter_count != 0) return 0;
            if (s->method->return_type.kind == XXDECOMPILER_TYPE_VOID) xdc_printf(b, "procedure %s;\n", name);
            else if (s->method->return_type.kind == XXDECOMPILER_TYPE_I4) xdc_printf(b, "function %s: LongInt;\n", name);
            else return 0;
            xdc_append(b, "var\n  __xdc_pc: LongInt;\n");
            if (s->method->return_type.kind != XXDECOMPILER_TYPE_VOID) xdc_append(b, "  __xdc_result: LongInt;\n");
            for (i = 0; i < s->method->local_count; ++i) {
                if (s->method->locals[i].kind != XXDECOMPILER_TYPE_I4) return 0;
                xdc_printf(b, "  __xdc_l%zu: LongInt;\n", i + 1);
            }
            xdc_append(b, "begin\n  __xdc_pc := 0;\n");
            if (s->method->return_type.kind != XXDECOMPILER_TYPE_VOID) xdc_append(b, "  __xdc_result := 0;\n");
            for (i = 0; i < s->method->local_count; ++i) xdc_printf(b, "  __xdc_l%zu := 0;\n", i + 1);
            xdc_append(b, "  while True do begin\n    case __xdc_pc of\n");
            break;
        case XXDECOMPILER_NSIS: xdc_printf(b, "Function %s\n", name); break;
        default: return 0;
    }
    return b->status == XXDECOMPILER_OK;
}
static int xs_case(xs_state *s, xdc_buffer *b, size_t index)
{
    switch (s->language) {
        case XXDECOMPILER_LUA: return xdc_printf(b, "    %s __xdc_pc == %zu then\n", index == 0 ? "if" : "elseif", index);
        case XXDECOMPILER_RUBY: return xdc_printf(b, "    when %zu\n", index);
        case XXDECOMPILER_ACTIONSCRIPT: return xdc_printf(b, "    case %zu:\n", index);
        case XXDECOMPILER_VISUAL_BASIC: return xdc_printf(b, "    Case %zu\n", index);
        case XXDECOMPILER_PASCAL: return xdc_printf(b, "    %zu: begin\n", index);
        case XXDECOMPILER_NSIS: return 1;
        default: return 0;
    }
}
static int xs_end_case(xs_state *s, xdc_buffer *b, const xs_node *n, size_t index)
{
    if (!n->terminal && !n->conditional) {
        size_t next = n->jump ? n->target : index + 1;
        switch (s->language) {
            case XXDECOMPILER_LUA:
            case XXDECOMPILER_RUBY: xdc_printf(b, "      __xdc_pc = %zu\n", next); break;
            case XXDECOMPILER_ACTIONSCRIPT: xdc_printf(b, "      __xdc_pc = %zu;\n      break;\n", next); break;
            case XXDECOMPILER_VISUAL_BASIC: xdc_printf(b, "      __xdc_pc = %zu\n", next); break;
            case XXDECOMPILER_PASCAL: xdc_printf(b, "      __xdc_pc := %zu;\n", next); break;
            default: break;
        }
    }
    if (s->language == XXDECOMPILER_PASCAL) xdc_append(b, "    end;\n");
    return b->status == XXDECOMPILER_OK;
}
static int xs_end(xs_state *s, xdc_buffer *b)
{
    switch (s->language) {
        case XXDECOMPILER_LUA: return xdc_append(b, "    else\n      error(\"invalid generated control state\")\n    end\n  end\nend\n");
        case XXDECOMPILER_RUBY: return xdc_append(b, "    else\n      raise \"invalid generated control state\"\n    end\n  end\nend\n");
        case XXDECOMPILER_ACTIONSCRIPT: return xdc_append(b, "    default: throw new Error(\"invalid generated control state\");\n    }\n  }\n}\n");
        case XXDECOMPILER_VISUAL_BASIC:
            xdc_append(b, "    Case Else\n      Throw New System.InvalidOperationException()\n    End Select\n  End While\n");
            return xdc_append(b, s->method->return_type.kind == XXDECOMPILER_TYPE_VOID ? "End Sub\n" : "End Function\n");
        case XXDECOMPILER_PASCAL: return xdc_append(b, "    end;\n  end;\nend;\n");
        case XXDECOMPILER_NSIS: return xdc_append(b, "FunctionEnd\n");
        default: return 0;
    }
}
static int xs_lua_value(xs_state *s, xdc_buffer *b, const xxbyte_operand *o)
{
    if (o->type == XXBYTE_OPERAND_REGISTER) return xs_register(s, o->value) && xdc_printf(b, "__xdc_r[%" PRId64 "]", o->value);
    return xs_value(s, b, o);
}
static int xs_lua_call(xdc_buffer *b, const xxbyte_operand *o)
{
    const int64_t base = o[0].value, args = o[1].value - 1, results = o[2].value - 1;
    /* Evaluate the function and arguments before replacing registers.
     * Lua's parallel assignment adjusts the return list, including nils. */
    xdc_append(b, "      ");
    for (int64_t i = 0; i < results; ++i) xdc_printf(b, "%s__xdc_r[%" PRId64 "]", i ? ", " : "", base + i);
    if (results) xdc_append(b, " = ");
    xdc_printf(b, "__xdc_r[%" PRId64 "](", base);
    for (int64_t i = 0; i < args; ++i) xdc_printf(b, "%s__xdc_r[%" PRId64 "]", i ? ", " : "", base + i + 1);
    return xdc_append(b, ")\n");
}
static int xs_lua_global(xs_state *s, xdc_buffer *b, const xxbyte_operand *o, int store)
{
    xxdecompiler_symbol symbol;
    if (!xs_resolve(s, XXDECOMPILER_SYMBOL_CONSTANT, o[1].value, &symbol) || symbol.type.kind != XXDECOMPILER_TYPE_STRING) return 0;
    /* A quoted key also handles reserved words and names colliding with
     * registers or parameters in the generated function. */
    xdc_append(b, "      ");
    if (!store) xdc_printf(b, "__xdc_r[%" PRId64 "] = ", o[0].value);
    xdc_append(b, "_G[");
    if (!xs_literal(s, b, &symbol)) return 0;
    xdc_append(b, "]");
    if (store) xdc_printf(b, " = __xdc_r[%" PRId64 "]", o[0].value);
    return xdc_append(b, "\n");
}
static int xs_lua_emit(xs_state *s, xdc_buffer *b, const xs_node *n, size_t index)
{
    const xxbyte_instruction *in = &n->ins;
    uint32_t id = in->id;
    const xxbyte_operand *o = in->operands;
    int64_t dst = in->operand_count ? o[0].value : 0;
    const char *binary = xs_lua_binary(id);
    if (id == XXBYTE_LUA_ID_CALL) return xs_lua_call(b, o);
    if (id == XXBYTE_LUA_ID_GETGLOBAL || id == XXBYTE_LUA_ID_SETGLOBAL) return xs_lua_global(s, b, o, id == XXBYTE_LUA_ID_SETGLOBAL);
    if (binary != NULL) {
        xdc_printf(b, "      __xdc_r[%" PRId64 "] = ", dst);
        /* A literal can start with unary minus, which binds less tightly than ^. */
        int group_base = id == XXBYTE_LUA_ID_POW && o[1].type != XXBYTE_OPERAND_REGISTER;
        if (group_base) xdc_append(b, "(");
        if (!xs_lua_value(s, b, &o[1])) return 0;
        if (group_base) xdc_append(b, ")");
        xdc_printf(b, " %s ", binary);
        if (!xs_lua_value(s, b, &o[2])) return 0;
        xdc_append(b, "\n");
    } else if (id == XXBYTE_LUA_ID_MOVE || id == XXBYTE_LUA_ID_LOADK || id == XXBYTE_LUA_ID_LOADI || id == XXBYTE_LUA_ID_LOADF) {
        xdc_printf(b, "      __xdc_r[%" PRId64 "] = ", dst);
        if (!xs_lua_value(s, b, &o[1])) return 0;
        if (id == XXBYTE_LUA_ID_LOADF) xdc_append(b, ".0");
        xdc_append(b, "\n");
    } else if (id == XXBYTE_LUA_ID_LOADFALSE || id == XXBYTE_LUA_ID_LFALSESKIP || id == XXBYTE_LUA_ID_LOADTRUE || id == XXBYTE_LUA_ID_LOADBOOL)
        xdc_printf(b, "      __xdc_r[%" PRId64 "] = %s\n", dst, id == XXBYTE_LUA_ID_LOADTRUE || (id == XXBYTE_LUA_ID_LOADBOOL && o[1].value != 0) ? "true" : "false");
    else if (id == XXBYTE_LUA_ID_LOADNIL) {
        int64_t last = o[1].value;
        if (XXBYTE_LUA_MODE_MINOR(s->mode) >= 2) last += dst;
        if (last < dst || last >= (int64_t)XS_REGS) return 0;
        xdc_printf(b, "      for __xdc_i = %" PRId64 ", %" PRId64 " do __xdc_r[__xdc_i] = nil end\n", dst, last);
    } else if (id == XXBYTE_LUA_ID_UNM || id == XXBYTE_LUA_ID_NOT || id == XXBYTE_LUA_ID_LEN || id == XXBYTE_LUA_ID_BNOT) {
        xdc_printf(b, "      __xdc_r[%" PRId64 "] = %s ", dst, id == XXBYTE_LUA_ID_UNM ? "-" : id == XXBYTE_LUA_ID_NOT ? "not" : id == XXBYTE_LUA_ID_LEN ? "#" : "~");
        if (!xs_lua_value(s, b, &o[1])) return 0;
        xdc_append(b, "\n");
    } else if (id == XXBYTE_LUA_ID_EQ || id == XXBYTE_LUA_ID_LT || id == XXBYTE_LUA_ID_LE) {
        int newer = XXBYTE_LUA_MODE_MINOR(s->mode) >= 4;
        unsigned left = newer ? 0 : 1, right = newer ? 1 : 2, flag = newer ? 2 : 0;
        xdc_append(b, "      if (");
        if (!xs_lua_value(s, b, &o[left])) return 0;
        xdc_append(b, id == XXBYTE_LUA_ID_EQ ? " == " : id == XXBYTE_LUA_ID_LT ? " < " : " <= ");
        if (!xs_lua_value(s, b, &o[right])) return 0;
        xdc_printf(b, ") %s then __xdc_pc = %u else __xdc_pc = %zu end\n", o[flag].value ? "== false" : "== true", n->target, index + 1);
        /* Lua skips the following JMP when comparison != inversion flag. */
    } else if (id == XXBYTE_LUA_ID_TEST || id == XXBYTE_LUA_ID_TESTSET) {
        /* Lua 5.0 TEST also copies the selected value, like later TESTSET. */
        const int copy = id == XXBYTE_LUA_ID_TESTSET || XXBYTE_LUA_MODE_MINOR(s->mode) == 0;
        const int64_t tested = copy ? o[1].value : dst;
        const int sense = o[in->operand_count - 2].value != 0;
        xdc_printf(b, "      if %s__xdc_r[%" PRId64 "] then ", sense ? "" : "not ", tested);
        if (copy) xdc_printf(b, "__xdc_r[%" PRId64 "] = __xdc_r[%" PRId64 "]; ", dst, tested);
        xdc_printf(b, "__xdc_pc = %zu else __xdc_pc = %u end\n", index + 1, n->target);
    } else if (id == XXBYTE_LUA_ID_RETURN || id == XXBYTE_LUA_ID_RETURN0 || id == XXBYTE_LUA_ID_RETURN1) {
        int64_t count = id == XXBYTE_LUA_ID_RETURN0 ? 0 : id == XXBYTE_LUA_ID_RETURN1 ? 1 : o[1].value - 1, k;
        if (count < 0 || count >= (int64_t)XS_REGS || dst < 0 || dst + count > (int64_t)XS_REGS) return 0;
        xdc_append(b, "      return");
        for (k = 0; k < count; ++k) xdc_printf(b, "%s__xdc_r[%" PRId64 "]", k ? ", " : " ", dst + k);
        xdc_append(b, "\n");
    } else if (id != XXBYTE_LUA_ID_JMP && id != XXBYTE_LUA_ID_MMBIN && id != XXBYTE_LUA_ID_VARARGPREP) return 0;
    return b->status == XXDECOMPILER_OK;
}
static int xs_jit_emit(xs_state *s, xdc_buffer *b, const xs_node *n, size_t index)
{
    const xxbyte_instruction *in = &n->ins;
    const xxbyte_operand *o = in->operands;
    uint32_t id = in->id;
    int64_t dst = in->operand_count ? o[0].value : 0;
    const char *binary = xs_jit_binary(id);
    if (binary != NULL) {
        xdc_printf(b, "      __xdc_r[%" PRId64 "] = ", dst);
        /* NV opcodes keep their register B/constant C encoding, but place
         * the number on the left of noncommutative source operators. */
        int nv = id >= XXBYTE_LUAJIT_ID_ADDNV && id <= XXBYTE_LUAJIT_ID_MODNV;
        if (!xs_lua_value(s, b, &o[nv ? 2 : 1])) return 0;
        xdc_printf(b, " %s ", binary);
        if (!xs_lua_value(s, b, &o[nv ? 1 : 2])) return 0;
        xdc_append(b, "\n");
    } else if (id == XXBYTE_LUAJIT_ID_MOV || id == XXBYTE_LUAJIT_ID_KSHORT || id == XXBYTE_LUAJIT_ID_KNUM || id == XXBYTE_LUAJIT_ID_KSTR) {
        xdc_printf(b, "      __xdc_r[%" PRId64 "] = ", dst);
        if (!xs_lua_value(s, b, &o[1])) return 0;
        xdc_append(b, "\n");
    } else if (id == XXBYTE_LUAJIT_ID_KPRI) {
        if (o[1].value < 0 || o[1].value > 2) return 0;
        xdc_printf(b, "      __xdc_r[%" PRId64 "] = %s\n", dst, o[1].value == 0 ? "nil" : o[1].value == 1 ? "false" : "true");
    } else if (id == XXBYTE_LUAJIT_ID_KNIL) {
        if (o[1].value < dst || o[1].value >= (int64_t)XS_REGS) return 0;
        xdc_printf(b, "      for __xdc_i = %" PRId64 ", %" PRId64 " do __xdc_r[__xdc_i] = nil end\n", dst, o[1].value);
    } else if (id == XXBYTE_LUAJIT_ID_NOT || id == XXBYTE_LUAJIT_ID_UNM || id == XXBYTE_LUAJIT_ID_LEN) {
        xdc_printf(b, "      __xdc_r[%" PRId64 "] = %s ", dst, id == XXBYTE_LUAJIT_ID_NOT ? "not" : id == XXBYTE_LUAJIT_ID_UNM ? "-" : "#");
        if (!xs_lua_value(s, b, &o[1])) return 0;
        xdc_append(b, "\n");
    } else if (id >= XXBYTE_LUAJIT_ID_ISLT && id <= XXBYTE_LUAJIT_ID_ISNEV) {
        static const char *ops[] = {"<", "<", "<=", "<=", "==", "~="};
        int invert = id == XXBYTE_LUAJIT_ID_ISGE || id == XXBYTE_LUAJIT_ID_ISGT;
        /* GE/GT are inverted LT/LE bytecodes: rewriting them as >=/> would
         * change unordered NaN and user-defined comparison behavior. */
        xdc_append(b, "      if ");
        if (invert) xdc_append(b, "not (");
        if (!xs_lua_value(s, b, &o[0])) return 0;
        xdc_printf(b, " %s ", ops[id - XXBYTE_LUAJIT_ID_ISLT]);
        if (!xs_lua_value(s, b, &o[1])) return 0;
        if (invert) xdc_append(b, ")");
        xdc_printf(b, " then __xdc_pc = %zu else __xdc_pc = %u end\n", index + 1, n->target);
    } else if (id == XXBYTE_LUAJIT_ID_RET || id == XXBYTE_LUAJIT_ID_RET0 || id == XXBYTE_LUAJIT_ID_RET1) {
        int64_t count = id == XXBYTE_LUAJIT_ID_RET0 ? 0 : id == XXBYTE_LUAJIT_ID_RET1 ? 1 : o[1].value - 1, k;
        if (count < 0 || dst < 0 || dst + count > (int64_t)XS_REGS) return 0;
        xdc_append(b, "      return");
        for (k = 0; k < count; ++k) xdc_printf(b, "%s__xdc_r[%" PRId64 "]", k ? ", " : " ", dst + k);
        xdc_append(b, "\n");
    } else if (id != XXBYTE_LUAJIT_ID_JMP) return 0;
    return b->status == XXDECOMPILER_OK;
}
static int xs_ruby_emit(xs_state *s, xdc_buffer *b, const xs_node *n, size_t index)
{
    const xxbyte_instruction *in = &n->ins;
    const xxbyte_operand *o = in->operands;
    uint32_t id = in->id;
    int h = n->height;
    const char *binary = xs_ruby_binary(id);
    if (binary != NULL) xdc_printf(b, "      __xdc_s%d = __xdc_s%d %s __xdc_s%d\n", h - 2, h - 2, binary, h - 1);
    else if (id == XXBYTE_YARV_ID_PUTNIL) xdc_printf(b, "      __xdc_s%d = nil\n", h);
    else if (id == XXBYTE_YARV_ID_PUTOBJECT_INT2FIX_0_ || id == XXBYTE_YARV_ID_PUTOBJECT_INT2FIX_1_)
        xdc_printf(b, "      __xdc_s%d = %u\n", h, id == XXBYTE_YARV_ID_PUTOBJECT_INT2FIX_1_ ? 1u : 0u);
    else if (id == XXBYTE_YARV_ID_PUTOBJECT || id == XXBYTE_YARV_ID_PUTSTRING) {
        xxdecompiler_symbol symbol;
        if (!xs_resolve(s, XXDECOMPILER_SYMBOL_CONSTANT, o[0].value, &symbol)) return 0;
        /* putobject references a shared heap value; recreating a mutable
         * String would change identity/mutation semantics. putstring copies. */
        if ((id == XXBYTE_YARV_ID_PUTOBJECT && symbol.type.kind == XXDECOMPILER_TYPE_STRING) ||
            (id == XXBYTE_YARV_ID_PUTSTRING && (symbol.type.kind != XXDECOMPILER_TYPE_STRING || symbol.type.name == NULL || strcmp(symbol.type.name, "UTF-8") != 0)))
            return 0;
        xdc_printf(b, "      __xdc_s%d = ", h);
        if (!xs_literal(s, b, &symbol)) return 0;
        xdc_append(b, "\n");
    } else if (id == XXBYTE_YARV_ID_GETLOCAL || id == XXBYTE_YARV_ID_GETLOCAL_WC_0) xdc_printf(b, "      __xdc_s%d = __xdc_l%d\n", h, xs_yarv_local(s, &o[0]));
    else if (id == XXBYTE_YARV_ID_SETLOCAL || id == XXBYTE_YARV_ID_SETLOCAL_WC_0) xdc_printf(b, "      __xdc_l%d = __xdc_s%d\n", xs_yarv_local(s, &o[0]), h - 1);
    else if (id == XXBYTE_YARV_ID_DUP) xdc_printf(b, "      __xdc_s%d = __xdc_s%d\n", h, h - 1);
    else if (id == XXBYTE_YARV_ID_SWAP) xdc_printf(b, "      __xdc_s%d, __xdc_s%d = __xdc_s%d, __xdc_s%d\n", h - 2, h - 1, h - 1, h - 2);
    else if (id == XXBYTE_YARV_ID_LEAVE) xdc_printf(b, "      return __xdc_s%d\n", h - 1);
    else if (id == XXBYTE_YARV_ID_BRANCHIF || id == XXBYTE_YARV_ID_BRANCHUNLESS || id == XXBYTE_YARV_ID_BRANCHNIL) {
        if (id == XXBYTE_YARV_ID_BRANCHNIL) xdc_printf(b, "      __xdc_pc = __xdc_s%d.nil? ? %u : %zu\n", h - 1, n->target, index + 1);
        else
            xdc_printf(b, "      __xdc_pc = __xdc_s%d ? %zu : %zu\n", h - 1, id == XXBYTE_YARV_ID_BRANCHIF ? (size_t)n->target : index + 1,
                       id == XXBYTE_YARV_ID_BRANCHIF ? index + 1 : (size_t)n->target);
    } else if (id != XXBYTE_YARV_ID_JUMP && id != XXBYTE_YARV_ID_NOP && id != XXBYTE_YARV_ID_POP) return 0;
    return b->status == XXDECOMPILER_OK;
}
static int xs_avm_emit(xs_state *s, xdc_buffer *b, const xs_node *n, size_t index)
{
    const xxbyte_instruction *in = &n->ins;
    const xxbyte_operand *o = in->operands;
    uint32_t op = in->opcode;
    int h = n->height;
    const char *binary = xs_avm_binary(op);
    if (binary != NULL) {
        if (op >= 0xc5 && op <= 0xc7) xdc_printf(b, "      __xdc_s%d = int(int(__xdc_s%d) %s int(__xdc_s%d));\n", h - 2, h - 2, binary, h - 1);
        else xdc_printf(b, "      __xdc_s%d = __xdc_s%d %s __xdc_s%d;\n", h - 2, h - 2, binary, h - 1);
    } else if (op == 0x24 || op == 0x25) xdc_printf(b, "      __xdc_s%d = %" PRId64 ";\n", h, o[0].value);
    else if (op == 0x20 || op == 0x21 || op == 0x26 || op == 0x27 || op == 0x28)
        xdc_printf(b, "      __xdc_s%d = %s;\n", h, op == 0x20 ? "null" : op == 0x21 ? "undefined" : op == 0x26 ? "true" : op == 0x27 ? "false" : "NaN");
    else if (op >= 0x2c && op <= 0x2f) {
        xxdecompiler_symbol symbol;
        if (!xs_resolve(s, XXDECOMPILER_SYMBOL_CONSTANT, o[0].value, &symbol)) return 0;
        if ((op == 0x2c && symbol.type.kind != XXDECOMPILER_TYPE_STRING) || (op == 0x2d && symbol.type.kind != XXDECOMPILER_TYPE_I4) ||
            (op == 0x2e && symbol.type.kind != XXDECOMPILER_TYPE_U4) || (op == 0x2f && symbol.type.kind != XXDECOMPILER_TYPE_F8))
            return 0;
        xdc_printf(b, "      __xdc_s%d = %s(", h, op == 0x2c ? "String" : op == 0x2d ? "int" : op == 0x2e ? "uint" : "Number");
        if (!xs_literal(s, b, &symbol)) return 0;
        xdc_append(b, ");\n");
    } else if (op == 0x62 || (op >= 0xd0 && op <= 0xd3)) {
        int64_t reg = op == 0x62 ? o[0].value : (int64_t)(op - 0xd0);
        if (reg == 0 && (s->method->flags & XXDECOMPILER_METHOD_STATIC)) return 0;
        if (reg < 0 || (uint64_t)reg > s->method->parameter_count + s->method->local_count) return 0;
        xdc_printf(b, "      __xdc_s%d = __xdc_r%" PRId64 ";\n", h, reg);
    } else if (op == 0x63 || (op >= 0xd4 && op <= 0xd7)) {
        int64_t reg = op == 0x63 ? o[0].value : (int64_t)(op - 0xd4);
        if (reg < 0 || (uint64_t)reg > s->method->parameter_count + s->method->local_count) return 0;
        xdc_printf(b, "      __xdc_r%" PRId64 " = __xdc_s%d;\n", reg, h - 1);
    } else if (op == 0x2a) xdc_printf(b, "      __xdc_s%d = __xdc_s%d;\n", h, h - 1);
    else if (op == 0x2b) xdc_printf(b, "      __xdc_tmp = __xdc_s%d; __xdc_s%d = __xdc_s%d; __xdc_s%d = __xdc_tmp;\n", h - 2, h - 2, h - 1, h - 1);
    else if (op == 0x73 || op == 0x74 || op == 0x75 || op == 0x76)
        xdc_printf(b, "      __xdc_s%d = %s(__xdc_s%d);\n", h - 1, op == 0x73 ? "int" : op == 0x74 ? "uint" : op == 0x75 ? "Number" : "Boolean", h - 1);
    else if (op == 0x90 || op == 0x96 || op == 0x97 || op == 0xc4) {
        if (op == 0xc4) xdc_printf(b, "      __xdc_s%d = int(-int(__xdc_s%d));\n", h - 1, h - 1);
        else xdc_printf(b, "      __xdc_s%d = %s__xdc_s%d;\n", h - 1, op == 0x90 ? "-" : op == 0x96 ? "!" : "~", h - 1);
    } else if (op == 0x47) {
        if (s->method->return_type.kind != XXDECOMPILER_TYPE_VOID) return 0;
        xdc_append(b, "      return;\n");
    } else if (op == 0x48) {
        if (s->method->return_type.kind == XXDECOMPILER_TYPE_VOID) return 0;
        xdc_printf(b, "      return __xdc_s%d;\n", h - 1);
    } else if (op >= 0x11 && op <= 0x1a) {
        static const char *ops[] = {"==", "!=", "<", "<=", ">", ">=", "===", "!=="};
        xdc_append(b, "      __xdc_pc = (");
        if (op <= 0x12) xdc_printf(b, "%sBoolean(__xdc_s%d)", op == 0x12 ? "!" : "", h - 1);
        else xdc_printf(b, "__xdc_s%d %s __xdc_s%d", h - 2, ops[op - 0x13], h - 1);
        xdc_printf(b, ") ? %u : %zu;\n      break;\n", n->target, index + 1);
    } else if (op != 0x02 && op != 0x09 && op != 0x10 && op != 0x29) return 0;
    return b->status == XXDECOMPILER_OK;
}
static int xs_vb_emit(xs_state *s, xdc_buffer *b, const xs_node *n)
{
    const xxbyte_instruction *in = &n->ins;
    uint32_t id = in->id;
    int h = n->height, width;
    const char *binary = xs_vb_binary(id, &width);
    if (id == XXBYTE_VB_ID_LITI2 || id == XXBYTE_VB_ID_LITI2_BYTE || id == XXBYTE_VB_ID_LITI4)
        xdc_printf(b, "      __xdc_s%d = %" PRId64 "L\n", h, in->operands[0].value);
    else if (binary != NULL) xdc_printf(b, "      __xdc_s%d = %s(__xdc_s%d %s __xdc_s%d)\n", h - 2, width == 2 ? "CShort" : "CInt", h - 2, binary, h - 1);
    else if (id == XXBYTE_VB_ID_EXITPROCI2 || id == XXBYTE_VB_ID_EXITPROC) {
        if (s->method->return_type.kind == XXDECOMPILER_TYPE_VOID) xdc_append(b, "      Return\n");
        else xdc_printf(b, "      Return %s(__xdc_s%d)\n", s->method->return_type.kind == XXDECOMPILER_TYPE_I2 ? "CShort" : "CInt", h - 1);
    } else return 0;
    return b->status == XXDECOMPILER_OK;
}
static int xs_ifps_value(xs_state *s, xdc_buffer *b, const xxbyte_operand *o)
{
    int slot = xs_ifps_slot(s, o);
    if (slot == 0) return xdc_append(b, "__xdc_result");
    if (slot > 0) return xdc_printf(b, "__xdc_l%d", slot);
    return o->type == XXBYTE_OPERAND_IMMEDIATE && o->size <= 4 && (o->flags & XXBYTE_OPERAND_FLAG_SIGNED) && xdc_printf(b, "%" PRId64, o->value);
}
static int xs_ifps_emit(xs_state *s, xdc_buffer *b, const xs_node *n, const char *name)
{
    const xxbyte_instruction *in = &n->ins;
    if (in->id == XXBYTE_IFPS_ID_ASSIGN) {
        xdc_append(b, "      ");
        if (!xs_ifps_value(s, b, &in->operands[0])) return 0;
        xdc_append(b, " := ");
        if (!xs_ifps_value(s, b, &in->operands[1])) return 0;
        xdc_append(b, ";\n");
    } else if (in->id == XXBYTE_IFPS_ID_CALC) {
        static const char *ops[] = {"+", "-", "*"};
        xdc_append(b, "      ");
        if (!xs_ifps_value(s, b, &in->operands[1])) return 0;
        xdc_append(b, " := ");
        if (!xs_ifps_value(s, b, &in->operands[1])) return 0;
        xdc_printf(b, " %s ", ops[in->operands[0].value]);
        if (!xs_ifps_value(s, b, &in->operands[2])) return 0;
        xdc_append(b, ";\n");
    } else if (in->id == XXBYTE_IFPS_ID_RET) {
        if (s->method->return_type.kind != XXDECOMPILER_TYPE_VOID) xdc_printf(b, "      %s := __xdc_result;\n", name);
        xdc_append(b, "      Exit;\n");
    } else if (in->id != XXBYTE_IFPS_ID_NOP && in->id != XXBYTE_IFPS_ID_PUSHTYPE) return 0;
    return b->status == XXDECOMPILER_OK;
}
static int xs_nsis_text(xs_state *s, xdc_buffer *b, const xxbyte_operand *o)
{
    xxdecompiler_symbol symbol;
    if (o->type != XXBYTE_OPERAND_INDEX || o->kind != XXBYTE_INDEX_STRING || !xs_resolve(s, XXDECOMPILER_SYMBOL_STRING, o->value, &symbol) ||
        symbol.type.kind != XXDECOMPILER_TYPE_STRING)
        return 0;
    return xs_string(b, symbol.text, symbol.text_size, XXDECOMPILER_NSIS);
}
static int xs_nsis_var(xdc_buffer *b, int64_t index)
{
    if (index < 0 || index >= 20) return 0;
    return index < 10 ? xdc_printf(b, "$%" PRId64, index) : xdc_printf(b, "$R%" PRId64, index - 10);
}
static int xs_nsis_emit(xs_state *s, xdc_buffer *b, const xs_node *n)
{
    const xxbyte_instruction *in = &n->ins;
    const xxbyte_operand *o = in->operands;
    uint32_t id = in->id;
    if (id == XXBYTE_NSIS_ID_EW_RET) xdc_append(b, "  Return\n");
    else if (id == XXBYTE_NSIS_ID_EW_NOP) xdc_append(b, "  Nop\n");
    else if (id == XXBYTE_NSIS_ID_EW_INTOP) {
        static const char *ops[] = {"+", "-", "*", "/", "|"};
        xdc_append(b, "  IntOp ");
        if (!xs_nsis_var(b, o[0].value)) return 0;
        xdc_append(b, " ");
        if (!xs_nsis_text(s, b, &o[1])) return 0;
        xdc_printf(b, " %s ", ops[o[3].value]);
        if (!xs_nsis_text(s, b, &o[2])) return 0;
        xdc_append(b, "\n");
    } else if (id == XXBYTE_NSIS_ID_EW_ASSIGNVAR) {
        xxdecompiler_symbol length, offset;
        if (!xs_resolve(s, XXDECOMPILER_SYMBOL_STRING, o[2].value, &length) || !xs_resolve(s, XXDECOMPILER_SYMBOL_STRING, o[3].value, &offset) || length.text_size != 0 ||
            offset.text_size != 0)
            return 0;
        xdc_append(b, "  StrCpy ");
        if (!xs_nsis_var(b, o[0].value)) return 0;
        xdc_append(b, " ");
        if (!xs_nsis_text(s, b, &o[1])) return 0;
        xdc_append(b, "\n");
    } else if (id == XXBYTE_NSIS_ID_EW_PUSHPOP) {
        if (o[1].value == 0) {
            xdc_append(b, "  Push ");
            if (!xs_nsis_text(s, b, &o[0])) return 0;
        } else {
            xdc_append(b, "  Pop ");
            if (!xs_nsis_var(b, o[0].value)) return 0;
        }
        xdc_append(b, "\n");
    } else return 0;
    return b->status == XXDECOMPILER_OK;
}
static xxdecompiler_status xs_semantic_checks(xs_state *s)
{
    size_t i, j, callsite = 0, ifps_allocated = 0;
    unsigned char vb_types[XS_STACK] = {0};
    for (i = 0; i < s->count; ++i) {
        xs_node *n = &s->nodes[i];
        const xxbyte_instruction *in = &n->ins;
        uint32_t id = in->id;
        if (s->family == XXDECOMPILER_FAMILY_YARV) {
            for (j = 0; j < in->operand_count; ++j)
                if (in->operands[j].kind == XXBYTE_YARV_INDEX_CALLDATA) {
                    const char *name = xs_ruby_binary(id);
                    xxdecompiler_symbol symbol;
                    if (name == NULL || in->operands[j].extra != 0 || !xs_resolve(s, XXDECOMPILER_SYMBOL_FUNCTION, (int64_t)callsite, &symbol) || symbol.name == NULL ||
                        strcmp(symbol.name, name) != 0 || symbol.parameter_count != 1)
                        return xs_error(s, n, XXDECOMPILER_UNSUPPORTED, "missing or incompatible Ruby call metadata");
                    ++callsite;
                }
        }
        if (n->height < 0) continue;
        if (s->family == XXDECOMPILER_FAMILY_VB) {
            int h = n->height, width;
            const char *binary = xs_vb_binary(id, &width);
            if (id == XXBYTE_VB_ID_LITI2 || id == XXBYTE_VB_ID_LITI2_BYTE) vb_types[h] = 2;
            else if (id == XXBYTE_VB_ID_LITI4) vb_types[h] = 4;
            else if (binary != NULL) {
                if (vb_types[h - 2] != width || vb_types[h - 1] != width) return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "incompatible typed VB stack operands");
                vb_types[h - 2] = (unsigned char)width;
            } else if (n->need) {
                int expected = s->method->return_type.kind == XXDECOMPILER_TYPE_I2 ? 2 : s->method->return_type.kind == XXDECOMPILER_TYPE_I4 ? 4 : 0;
                if (vb_types[h - 1] != expected || (id == XXBYTE_VB_ID_EXITPROCI2 && expected != 2))
                    return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "incompatible VB return value");
            }
        }
        if (s->family == XXDECOMPILER_FAMILY_IFPS) {
            if (id == XXBYTE_IFPS_ID_PUSHTYPE) {
                if (++ifps_allocated > s->method->local_count) return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "IFPS local allocation exceeds metadata");
            }
            for (j = 0; j < in->operand_count; ++j)
                if (in->operands[j].type == XXBYTE_OPERAND_INDEX && in->operands[j].kind == XXBYTE_INDEX_LOCAL &&
                    (in->operands[j].value < 1 || (uint64_t)in->operands[j].value > ifps_allocated))
                    return xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "IFPS local accessed before allocation");
        }
    }
    return XXDECOMPILER_OK;
}
/* AVM2 verifier-like type proof for the supported subset. No casts are
 * invented to hide a typed-stack mismatch. Bitset joins preserve uncertainty
 * until an explicit bytecode conversion establishes an exact type. */
#define XA_I4 1u
#define XA_U4 2u
#define XA_F8 4u
#define XA_BOOL 8u
#define XA_STR 16u
#define XA_NULL 32u
#define XA_UNDEF 64u
#define XA_OBJECT 127u
static unsigned char xs_avm_type(xxdecompiler_type type)
{
    switch (type.kind) {
        case XXDECOMPILER_TYPE_I4: return XA_I4;
        case XXDECOMPILER_TYPE_U4: return XA_U4;
        case XXDECOMPILER_TYPE_F8: return XA_F8;
        case XXDECOMPILER_TYPE_BOOL: return XA_BOOL;
        case XXDECOMPILER_TYPE_STRING: return XA_STR | XA_NULL;
        case XXDECOMPILER_TYPE_OBJECT: return type.name == NULL || strcmp(type.name, "*") == 0 ? XA_OBJECT : 0;
        default: return 0;
    }
}
static xxdecompiler_status xs_avm_types(xs_state *s)
{
    size_t width = s->registers + s->max_height, head = 0, tail = 0, queued = 0, work = 0, i;
    unsigned char *states = NULL, *seen = NULL, *pending = NULL, row[XS_REGS + XS_STACK];
    uint32_t *queue = NULL;
    xxdecompiler_status status = XXDECOMPILER_OK;
    if (s->family != XXDECOMPILER_FAMILY_AVM2) return status;
    if (width == 0) width = 1;
    if (s->count > 32u * 1024u * 1024u / width) return xs_error(s, NULL, XXDECOMPILER_LIMIT_REACHED, "AVM2 type-state storage limit");
    states = (unsigned char *)calloc(s->count, width);
    seen = (unsigned char *)calloc(s->count, 1);
    pending = (unsigned char *)calloc(s->count, 1);
    queue = (uint32_t *)malloc(s->count * sizeof(*queue));
    if (states == NULL || seen == NULL || pending == NULL || queue == NULL) {
        status = xs_error(s, NULL, XXDECOMPILER_OUT_OF_MEMORY, "AVM2 type-state storage");
        goto done;
    }
    for (i = 0; i < s->registers; ++i) states[i] = XA_UNDEF;
    if (s->registers != 0 && !(s->method->flags & XXDECOMPILER_METHOD_STATIC)) states[0] = XA_OBJECT;
    for (i = 0; i < s->method->parameter_count && i + 1 < s->registers; ++i) {
        states[i + 1] = xs_avm_type(s->method->parameters[i].type);
        if (states[i + 1] == 0) {
            status = xs_error(s, NULL, XXDECOMPILER_UNSUPPORTED, "AVM2 parameter type not proved");
            goto done;
        }
    }
    queue[tail++] = 0;
    if (tail == s->count) tail = 0;
    queued = 1;
    pending[0] = seen[0] = 1;
    while (queued != 0) {
        uint32_t index = queue[head], op;
        xs_node *n = &s->nodes[index];
        int h = n->height;
        unsigned char *stack = row + s->registers, result_type = 0;
        uint32_t successors[2];
        size_t successor_count = 0, k;
        const xxbyte_operand *o = n->ins.operands;
        head = (head + 1) % s->count;
        --queued;
        pending[index] = 0;
        memcpy(row, states + (size_t)index * width, width);
        op = n->ins.opcode;
        if (op == 0x24 || op == 0x25) stack[h] = XA_I4;
        else if (op == 0x20) stack[h] = XA_NULL;
        else if (op == 0x21) stack[h] = XA_UNDEF;
        else if (op == 0x26 || op == 0x27) stack[h] = XA_BOOL;
        else if (op == 0x28) stack[h] = XA_F8;
        else if (op >= 0x2c && op <= 0x2f) stack[h] = op == 0x2c ? XA_STR : op == 0x2d ? XA_I4 : op == 0x2e ? XA_U4 : XA_F8;
        else if (op == 0x62 || (op >= 0xd0 && op <= 0xd3)) {
            int64_t reg = op == 0x62 ? o[0].value : (int64_t)(op - 0xd0);
            if (reg < 0 || (uint64_t)reg >= s->registers) {
                status = xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "invalid AVM2 local");
                goto done;
            }
            stack[h] = row[reg];
        } else if (op == 0x63 || (op >= 0xd4 && op <= 0xd7)) {
            int64_t reg = op == 0x63 ? o[0].value : (int64_t)(op - 0xd4);
            if (reg < 0 || (uint64_t)reg >= s->registers) {
                status = xs_error(s, n, XXDECOMPILER_INVALID_IMAGE, "invalid AVM2 local");
                goto done;
            }
            row[reg] = stack[h - 1];
        } else if (op == 0x2a) stack[h] = stack[h - 1];
        else if (op == 0x2b) {
            unsigned char tmp = stack[h - 1];
            stack[h - 1] = stack[h - 2];
            stack[h - 2] = tmp;
        } else if (op == 0x73) stack[h - 1] = XA_I4;
        else if (op == 0x74) stack[h - 1] = XA_U4;
        else if (op == 0x75 || op == 0x90) stack[h - 1] = XA_F8;
        else if (op == 0x76 || op == 0x96) stack[h - 1] = XA_BOOL;
        else if (op == 0x97) stack[h - 1] = XA_I4;
        else if (op == 0xc4) {
            if (stack[h - 1] != XA_I4) {
                status = xs_error(s, n, XXDECOMPILER_UNSUPPORTED, "AVM2 negate_i requires proved int operand");
                goto done;
            }
            stack[h - 1] = XA_I4;
        } else if (xs_avm_binary(op) != NULL) {
            if (op >= 0xc5 && op <= 0xc7) {
                if (stack[h - 2] != XA_I4 || stack[h - 1] != XA_I4) {
                    status = xs_error(s, n, XXDECOMPILER_UNSUPPORTED, "AVM2 integer arithmetic requires proved int operands");
                    goto done;
                }
                result_type = XA_I4;
            } else if (op == 0xa0) result_type = XA_OBJECT; /* add retains VM coercion and boxing */
            else if (op >= 0xa1 && op <= 0xa4) result_type = XA_F8;
            else if (op == 0xa7) result_type = XA_U4;
            else if (op >= 0xa5 && op <= 0xaa) result_type = XA_I4;
            else result_type = XA_BOOL;
            stack[h - 2] = result_type;
        } else if (op == 0x48) {
            unsigned char expected = xs_avm_type(s->method->return_type);
            if (expected == 0 || (stack[h - 1] & ~expected) != 0) {
                status = xs_error(s, n, XXDECOMPILER_UNSUPPORTED, "AVM2 return type not proved by bytecode");
                goto done;
            }
        }
        if (n->terminal) continue;
        if (n->jump || n->conditional) successors[successor_count++] = n->target;
        if (!n->jump) successors[successor_count++] = index + 1;
        for (k = 0; k < successor_count; ++k) {
            uint32_t to = successors[k];
            unsigned char *dest = states + (size_t)to * width;
            size_t active = s->registers + (size_t)s->nodes[to].height;
            int changed = 0;
            if (work > 16u * 1024u * 1024u - active) {
                status = xs_error(s, n, XXDECOMPILER_LIMIT_REACHED, "AVM2 type-flow work limit");
                goto done;
            }
            work += active;
            if (!seen[to]) {
                memcpy(dest, row, width);
                seen[to] = 1;
                changed = 1;
            } else
                for (i = 0; i < active; ++i) {
                    unsigned char merged = (unsigned char)(dest[i] | row[i]);
                    if (merged != dest[i]) {
                        dest[i] = merged;
                        changed = 1;
                    }
                }
            if (changed && !pending[to]) {
                queue[tail] = to;
                tail = (tail + 1) % s->count;
                ++queued;
                pending[to] = 1;
            }
        }
    }
done:
    free(queue);
    free(pending);
    free(seen);
    free(states);
    return status;
}
xxdecompiler_status xdc_decompile_scripts(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    xs_state s;
    xxdecompiler_status status;
    char *name = NULL;
    xdc_buffer output;
    size_t i;
    memset(&s, 0, sizeof(s));
    s.method = method;
    s.options = options;
    s.result = result;
    s.family = method->family;
    s.language = method->language;
    s.mode = method->mode == 0 ? xxbyte_default_mode((xxbyte_family)s.family) : method->mode;
    if (method->code == NULL || method->code_size == 0 || method->code_size > XS_CODE || method->code_size > UINT32_MAX)
        return xs_error(&s, NULL, method->code_size > XS_CODE ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_INVALID_ARGUMENT, "invalid method bytecode extent");
    if (method->local_count != 0 && s.family == XXDECOMPILER_FAMILY_IFPS && method->locals == NULL)
        return xs_error(&s, NULL, XXDECOMPILER_INVALID_ARGUMENT, "missing IFPS local types");
    if (method->parameter_count > XS_REGS || method->local_count > XS_REGS || method->parameter_count + method->local_count > XS_REGS)
        return xs_error(&s, NULL, XXDECOMPILER_LIMIT_REACHED, "local/argument limit");
    if (method->flags & (XXDECOMPILER_METHOD_EXCEPTION_HANDLERS | XXDECOMPILER_METHOD_CONSTRUCTOR | XXDECOMPILER_METHOD_UNSUPPORTED))
        return xs_error(&s, NULL, XXDECOMPILER_UNSUPPORTED, "exception handlers, constructors or unavailable bodies");
    status = xs_decode(&s);
    if (status != XXDECOMPILER_OK) goto done;
    status = xs_classify(&s);
    if (status != XXDECOMPILER_OK) goto done;
    status = xs_flow(&s);
    if (status != XXDECOMPILER_OK) goto done;
    status = xs_semantic_checks(&s);
    if (status != XXDECOMPILER_OK) goto done;
    status = xs_avm_types(&s);
    if (status != XXDECOMPILER_OK) goto done;
    name = xs_name(method->name);
    if (name == NULL) {
        status = xs_error(&s, NULL, XXDECOMPILER_OUT_OF_MEMORY, "method identifier");
        goto done;
    }
    xdc_buffer_init(&output, options->max_output_bytes);
    if (!xs_begin(&s, &output, name)) {
        status = xs_error(&s, NULL, output.status != XXDECOMPILER_OK ? output.status : XXDECOMPILER_UNSUPPORTED, "method signature not supported");
        goto output_done;
    }
    for (i = 0; i < s.count; ++i) {
        xs_node *n = &s.nodes[i];
        int ok = 0;
        /* Unreachable entries were decoded, checked and classified above.
         * Omitting them avoids reading an undefined evaluation-stack state. */
        if (n->height < 0) continue;
        xs_case(&s, &output, i);
        switch (s.family) {
            case XXDECOMPILER_FAMILY_LUA: ok = xs_lua_emit(&s, &output, n, i); break;
            case XXDECOMPILER_FAMILY_LUAJIT: ok = xs_jit_emit(&s, &output, n, i); break;
            case XXDECOMPILER_FAMILY_YARV: ok = xs_ruby_emit(&s, &output, n, i); break;
            case XXDECOMPILER_FAMILY_AVM2: ok = xs_avm_emit(&s, &output, n, i); break;
            case XXDECOMPILER_FAMILY_VB: ok = xs_vb_emit(&s, &output, n); break;
            case XXDECOMPILER_FAMILY_IFPS: ok = xs_ifps_emit(&s, &output, n, name); break;
            case XXDECOMPILER_FAMILY_NSIS: ok = xs_nsis_emit(&s, &output, n); break;
            default: break;
        }
        if (!ok) {
            status = xs_error(&s, n, output.status != XXDECOMPILER_OK ? output.status : XXDECOMPILER_UNSUPPORTED, "operand types or metadata not supported");
            goto output_done;
        }
        xs_end_case(&s, &output, n, i);
        if (output.status != XXDECOMPILER_OK) {
            status = xs_error(&s, n, output.status, "source output limit");
            goto output_done;
        }
    }
    xs_end(&s, &output);
    if (output.status != XXDECOMPILER_OK) {
        status = xs_error(&s, NULL, output.status, "source output limit");
        goto output_done;
    }
    result->source = output.data;
    result->source_size = output.size;
    output.data = NULL;
    status = XXDECOMPILER_OK;
    result->status = status;
output_done:
    xdc_buffer_free(&output);
done:
    free(name);
    free(s.nodes);
    return status;
}
