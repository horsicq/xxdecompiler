/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <xxbyte/xxbyte_ebpf.h>
#include <xxbyte/xxbyte_wasm.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* C uses unsigned storage so integer overflow remains defined. VM operations
 * with trap behavior emit explicit guards. No guest instruction is executed. */
typedef struct xm_ins {
    xxbyte_instruction d;
    uint16_t in, reads, writes, clobbers;
    int reached;
} xm_ins;
typedef struct xm_ctx {
    const xxdecompiler_method *m;
    const xxdecompiler_options *o;
    xxdecompiler_result *r;
    xm_ins *ins;
    uint32_t *map;
    size_t count;
    uint32_t pc;
    bool bpf_stack, bpf_helpers, wasm_memory, wasm_globals;
    xdc_buffer out;
} xm_ctx;
static bool xm_error(xm_ctx *c, xxdecompiler_status status, const char *message)
{
    xdc_fail(c->r, status, c->pc, "%s", message);
    return false;
}
static bool xm_decode(xm_ctx *c)
{
    size_t off = 0, capacity = 0, i;
    if (c->m->code_size > 16u * 1024u * 1024u) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "machine code size limit exceeded");
    c->map = (uint32_t *)malloc((c->m->code_size + 1) * sizeof(*c->map));
    if (!c->map) return xm_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate instruction map");
    for (i = 0; i <= c->m->code_size; ++i) c->map[i] = UINT32_MAX;
    while (off < c->m->code_size) {
        xxbyte_instruction d;
        xxbyte_status status;
        c->pc = (uint32_t)off;
        if (c->count == c->o->max_instructions) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "instruction limit exceeded");
        status = xxbyte_decode_ex((xxbyte_family)c->m->family, c->m->mode, c->m->decode_context, c->m->code + off, c->m->code_size - off, off, &d);
        if (status != XXBYTE_STATUS_OK || !d.size || d.size > c->m->code_size - off)
            return xm_error(c, status == XXBYTE_STATUS_UNSUPPORTED_MODE ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_INVALID_IMAGE,
                            "invalid or truncated machine instruction");
        if (c->count == capacity) {
            size_t next = capacity ? capacity * 2 : 64;
            xm_ins *list;
            if (next > c->o->max_instructions) next = c->o->max_instructions;
            list = (xm_ins *)realloc(c->ins, next * sizeof(*list));
            if (!list) return xm_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate decoded instructions");
            c->ins = list;
            capacity = next;
        }
        memset(c->ins + c->count, 0, sizeof(*c->ins));
        c->ins[c->count].d = d;
        c->map[off] = (uint32_t)c->count++;
        off += d.size;
    }
    for (i = 0; i < c->count; ++i) {
        uint32_t j;
        c->pc = (uint32_t)c->ins[i].d.address;
        for (j = 0; j < c->ins[i].d.operand_count; ++j) {
            xxbyte_operand *p = c->ins[i].d.operands + j;
            if (p->type == XXBYTE_OPERAND_BRANCH && (p->value < 0 || (uint64_t)p->value >= c->m->code_size || c->map[(size_t)p->value] == UINT32_MAX))
                return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "branch target is not an instruction boundary");
        }
    }
    return true;
}
static unsigned xm_width(xxdecompiler_type type)
{
    return type.kind == XXDECOMPILER_TYPE_I4 || type.kind == XXDECOMPILER_TYPE_U4 ? 32 : type.kind == XXDECOMPILER_TYPE_I8 || type.kind == XXDECOMPILER_TYPE_U8 ? 64 : 0;
}
static const char *xm_type(xxdecompiler_type type)
{
    switch (type.kind) {
        case XXDECOMPILER_TYPE_I4: return "int32_t";
        case XXDECOMPILER_TYPE_U4: return "uint32_t";
        case XXDECOMPILER_TYPE_I8: return "int64_t";
        case XXDECOMPILER_TYPE_U8: return "uint64_t";
        case XXDECOMPILER_TYPE_VOID: return "void";
        default: return NULL;
    }
}
static bool xm_declaration(xm_ctx *c)
{
    char *name = xdc_identifier(c->m->name, XXDECOMPILER_C);
    size_t i;
    const char *ret = xm_type(c->m->return_type);
    if (!ret || !name) {
        free(name);
        return xm_error(c, XXDECOMPILER_UNSUPPORTED, "only 32/64-bit integer C signatures are supported");
    }
    xdc_append(&c->out, "#include <stdint.h>\n#include <stdlib.h>\n#include <string.h>\n");
    xdc_printf(&c->out, "%s %s(", ret, name);
    free(name);
    for (i = 0; i < c->m->parameter_count; ++i) {
        const char *type = xm_type(c->m->parameters[i].type);
        if (!type || !xm_width(c->m->parameters[i].type)) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported C parameter type");
        xdc_printf(&c->out, "%s%s arg%zu", i ? ", " : "", type, i);
    }
    if (c->wasm_memory)
        xdc_printf(&c->out, "%suint8_t *memory, size_t memory_size", c->m->parameter_count ? ", " : "");
    if (c->wasm_globals)
        xdc_printf(&c->out, "%suint64_t *globals, size_t global_count", c->m->parameter_count || c->wasm_memory ? ", " : "");
    return xdc_append(&c->out, c->m->parameter_count || c->wasm_memory || c->wasm_globals ? ") {\n" : "void) {\n");
}
static bool xm_return(xm_ctx *c, const char *value)
{
    const char *type = xm_type(c->m->return_type);
    if (!type) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported C return type");
    if (c->m->return_type.kind == XXDECOMPILER_TYPE_VOID) return xdc_append(&c->out, "    return;\n");
    if (c->m->return_type.kind == XXDECOMPILER_TYPE_I4 || c->m->return_type.kind == XXDECOMPILER_TYPE_I8)
        return xdc_printf(&c->out, "    { uint%u_t bits=(uint%u_t)(%s); %s value; memcpy(&value,&bits,sizeof(value)); return value; }\n", xm_width(c->m->return_type),
                          xm_width(c->m->return_type), value, type);
    return xdc_printf(&c->out, "    return (%s)(%s);\n", type, value);
}
typedef struct xm_label {
    size_t base, id;
    unsigned op, result;
    bool entered, alternate, then_live, targeted;
} xm_label;

static bool xm_wasm_unsupported(xm_ctx *c, const xxbyte_instruction *d, const char *why)
{
    xdc_fail(c->r, XXDECOMPILER_UNSUPPORTED, c->pc, "WASM %s %s", d->mnemonic, why);
    return false;
}

/* Standalone code may have no global declarations. In this case the
 * caller supplies integer globals as zero-extended raw words, and a
 * typed consumer supplies the width. Known widths must always match. */
static bool xm_wasm_matches(unsigned actual, unsigned required)
{
    return !actual || !required || actual == required;
}

/* A loop label denotes its next iteration. All other labels denote
 * the continuation after the block, carrying its optional result. */
static bool xm_wasm_branch(xm_ctx *c, xm_label *target, const uint8_t *stack, size_t depth, size_t base)
{
    if (target->op != 3 && target->result) {
        if (depth <= base || !xm_wasm_matches(stack[depth - 1], target->result))
            return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM branch result type mismatch");
        if (target->base != depth - 1) xdc_printf(&c->out, "        s[%zu] = s[%zu];\n", target->base, depth - 1);
    }
    target->targeted = true;
    return xdc_printf(&c->out, "        goto wasm_label_%zu;\n", target->id);
}

static bool xm_wasm_memory(xm_ctx *c, const xxbyte_instruction *d, uint8_t *stack, size_t *depth, size_t base)
{
    unsigned op = d->opcode;
    if (d->operands[0].value != 0) return xm_wasm_unsupported(c, d, "requires a non-default memory");
    if (op == 0x3f) {
        if (*depth == 4096) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "WASM stack limit exceeded");
        stack[*depth] = 32;
        return xdc_printf(&c->out, "    s[%zu] = (uint32_t)(memory_size / 65536);\n", (*depth)++);
    }
    if (op == 0x2a || op == 0x2b || op == 0x38 || op == 0x39) return xm_wasm_unsupported(c, d, "requires floating-point storage");
    const xxbyte_operand *mem = &d->operands[1];
    if ((uint64_t)mem->value > UINT32_MAX) return xm_wasm_unsupported(c, d, "requires memory64 offsets");
    const unsigned size = mem->size;
    if (mem->extra > 3 || (1u << mem->extra) > size)
        return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM memory alignment exceeds the natural width");
    bool store = op >= 0x36;
    unsigned width = (op == 0x29 || (op >= 0x30 && op <= 0x35) || op == 0x37 || op >= 0x3c) ? 64 : 32;
    size_t count = store ? 2 : 1;
    if (*depth < base + count || !xm_wasm_matches(stack[*depth - count], 32) || (store && !xm_wasm_matches(stack[*depth - 1], width)))
        return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM memory operand type/stack mismatch");
    size_t addr = *depth - count;
    xdc_printf(&c->out, "    { uint64_t address = s[%zu] + UINT64_C(%" PRIu32 ");\n"
                        "      if (!memory || address > memory_size || %u > memory_size - address) abort();\n",
               addr, (uint32_t)mem->value, size);
    if (store) {
        xdc_printf(&c->out, "      for (unsigned i = 0; i < %u; ++i) memory[address+i] = (uint8_t)(s[%zu] >> (8*i));\n", size, addr + 1);
        *depth -= 2;
    } else {
        xdc_printf(&c->out, "      uint64_t value = 0;\n      for (unsigned i = 0; i < %u; ++i) value |= (uint64_t)memory[address+i] << (8*i);\n", size);
        if (op >= 0x2c && !(op & 1)) {
            unsigned sign = size * 8 - 1;
            xdc_printf(&c->out, "      value = (value ^ (UINT64_C(1)<<%u)) - (UINT64_C(1)<<%u);\n", sign, sign);
        }
        xdc_printf(&c->out, "      s[%zu] = (uint%u_t)value;\n", addr, width);
        stack[addr] = (uint8_t)width;
    }
    return xdc_append(&c->out, "    }\n");
}

static bool xm_wasm_call(xm_ctx *c, const xxbyte_instruction *d, uint8_t *stack, size_t *depth, size_t base)
{
    xxdecompiler_symbol symbol = {0};
    if (!c->m->resolve || !c->m->resolve(c->m->resolve_context, XXDECOMPILER_SYMBOL_METHOD, (uint32_t)d->operands[0].value, &symbol) ||
        !symbol.name || !*symbol.name || !xm_type(symbol.type) || (symbol.parameter_count && !symbol.parameters) ||
        (symbol.flags & XXDECOMPILER_METHOD_UNSUPPORTED))
        return xm_wasm_unsupported(c, d, "needs a resolved integer function signature");
    if (symbol.parameter_count > *depth - base) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM call argument stack underflow");
    size_t start = *depth - symbol.parameter_count;
    unsigned result = xm_width(symbol.type);
    if (result && start == 4096) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "WASM stack limit exceeded");
    for (size_t i = 0; i < symbol.parameter_count; ++i) {
        if (!xm_width(symbol.parameters[i])) return xm_wasm_unsupported(c, d, "requires an integer parameter signature");
        if (!xm_wasm_matches(stack[start + i], xm_width(symbol.parameters[i]))) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM call operand type mismatch");
    }
    char *name = xdc_identifier(symbol.name, XXDECOMPILER_C);
    if (!name) return xm_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate WASM function name");
    xdc_printf(&c->out, "    { extern %s %s(", xm_type(symbol.type), name);
    for (size_t i = 0; i < symbol.parameter_count; ++i) xdc_printf(&c->out, "%s%s", i ? ", " : "", xm_type(symbol.parameters[i]));
    bool memory = (symbol.flags & XDC_WASM_MEMORY) != 0, globals = (symbol.flags & XDC_WASM_GLOBALS) != 0;
    if (memory) xdc_printf(&c->out, "%suint8_t *, size_t", symbol.parameter_count ? ", " : "");
    if (globals) xdc_printf(&c->out, "%suint64_t *, size_t", symbol.parameter_count || memory ? ", " : "");
    xdc_append(&c->out, symbol.parameter_count || memory || globals ? ");\n" : "void);\n");
    for (size_t i = 0; i < symbol.parameter_count; ++i) {
        const xxdecompiler_type type = symbol.parameters[i];
        xdc_printf(&c->out, "      %s value%zu; uint%u_t bits%zu = (uint%u_t)s[%zu]; memcpy(&value%zu, &bits%zu, sizeof(value%zu));\n",
                   xm_type(type), i, xm_width(type), i, xm_width(type), start + i, i, i, i);
    }
    xdc_append(&c->out, "      ");
    if (result) xdc_printf(&c->out, "s[%zu] = (uint%u_t)", start, result);
    xdc_printf(&c->out, "%s(", name);
    free(name);
    for (size_t i = 0; i < symbol.parameter_count; ++i) xdc_printf(&c->out, "%svalue%zu", i ? ", " : "", i);
    if (memory) xdc_printf(&c->out, "%smemory, memory_size", symbol.parameter_count ? ", " : "");
    if (globals) xdc_printf(&c->out, "%sglobals, global_count", symbol.parameter_count || memory ? ", " : "");
    *depth = start;
    if (result) stack[(*depth)++] = (uint8_t)result;
    return xdc_append(&c->out, ");\n    }\n");
}
static bool xm_wasm_flush(xm_ctx *c, xdc_buffer *output, size_t indent)
{
    if (c->out.status) return false;
    for (size_t pos = 0; pos < c->out.size;) {
        const char *line = c->out.data + pos;
        const char *end = memchr(line, '\n', c->out.size - pos);
        size_t length = end ? (size_t)(end - line + 1) : c->out.size - pos;
        if (indent && !xdc_printf(output, "%*s", (int)(indent * 4), "")) return false;
        if (!xdc_append_n(output, line, length)) return false;
        pos += length;
    }
    c->out.size = 0;
    if (c->out.data) c->out.data[0] = 0;
    return true;
}

static bool xm_wasm_body(xm_ctx *c, xdc_buffer *output)
{
    uint8_t stack[4096];
    xm_label labels[4096];
    size_t level = 0, blocks = 0, indent = 0;
    size_t depth = 0, i, total = c->m->parameter_count + c->m->local_count;
    bool live = true, ended = false;
    c->wasm_memory = (c->m->flags & XDC_WASM_MEMORY) != 0;
    c->wasm_globals = (c->m->flags & XDC_WASM_GLOBALS) != 0;
    labels[0] = (xm_label){.result = xm_width(c->m->return_type), .entered = true};
    for (i = 0; i < c->count; ++i) {
        uint32_t op = c->ins[i].d.opcode;
        if (op >= 0x28 && op <= 0x3f) c->wasm_memory = true;
        if (op == 0x23 || op == 0x24) c->wasm_globals = true;
    }
    if (total > 65536) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "WASM local count limit exceeded");
    if (c->m->local_count && !c->m->locals) return xm_error(c, XXDECOMPILER_INVALID_ARGUMENT, "WASM local types are required");
    if (!xm_declaration(c)) return false;
    xdc_printf(&c->out, "    uint64_t s[4096] = {0}, l[%zu] = {0};\n", total ? total : 1);
    for (i = 0; i < total; ++i) {
        xxdecompiler_type type = i < c->m->parameter_count ? c->m->parameters[i].type : c->m->locals[i - c->m->parameter_count];
        if (!xm_width(type)) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "WASM integer locals are required");
        if (i < c->m->parameter_count) xdc_printf(&c->out, "    l[%zu] = (uint%u_t)arg%zu;\n", i, xm_width(type), i);
    }
    for (i = 0; i < c->count; ++i) {
        xxbyte_instruction *d = &c->ins[i].d;
        uint32_t op = d->opcode;
        unsigned width = 0;
        size_t index;
        c->pc = (uint32_t)d->address;
        if (ended) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "bytes follow the WASM function end");
        if (!xm_wasm_flush(c, output, indent)) return false;
        indent = level && (op == 5 || op == 0x0b) ? level - 1 : level;
        xm_label *frame = labels + level;
        size_t base = frame->base;
        if (op >= 2 && op <= 4) {
            if (++blocks > c->o->max_blocks || level + 1 >= 4096)
                return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "WASM block limit exceeded");
            const xxbyte_operand *type = d->operands;
            if (type->kind != XXBYTE_WASM_INDEX_VALTYPE || (type->value != XXBYTE_WASM_TYPE_EMPTY &&
                    type->value != XXBYTE_WASM_TYPE_I32 && type->value != XXBYTE_WASM_TYPE_I64))
                return xm_wasm_unsupported(c, d, "needs an empty or single integer block type");
            unsigned result = type->value == XXBYTE_WASM_TYPE_EMPTY ? 0 : type->value == XXBYTE_WASM_TYPE_I32 ? 32 : 64;
            if (live && op == 4) {
                if (depth <= base || !xm_wasm_matches(stack[depth - 1], 32)) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM if needs an i32 condition");
                xdc_printf(&c->out, "    if (s[%zu]) {\n", --depth);
            } else if (live) xdc_append(&c->out, op == 3 ? "    for (;;) {\n" : "    {\n");
            labels[++level] = (xm_label){.base = depth, .id = i + 1, .op = op, .result = result, .entered = live};
            continue;
        }
        if (op == 5 || op == 0x0b) {
            if (live && (depth != base + !!frame->result || (frame->result && !xm_wasm_matches(stack[base], frame->result))))
                return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM block result type/stack mismatch");
            if (op == 5) {
                if (frame->op != 4 || frame->alternate) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM else has no matching if");
                frame->then_live = live;
                frame->alternate = true;
                depth = base;
                live = frame->entered;
                if (live) xdc_append(&c->out, "    } else {\n");
                continue;
            }
            if (frame->op == 4 && !frame->alternate && frame->result)
                return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM result-producing if requires an else");
            if (frame->entered && frame->op == 3) {
                if (live) xdc_append(&c->out, "        break;\n");
                if (frame->targeted) xdc_printf(&c->out, "    wasm_label_%zu: continue;\n", frame->id);
            }
            if (frame->entered && level) xdc_append(&c->out, "    }\n");
            if (frame->op != 3 && frame->targeted) {
                xdc_printf(&c->out, "    wasm_label_%zu: ;\n", frame->id);
                live = true;
            }
            live = live || frame->then_live || (frame->op == 4 && !frame->alternate && frame->entered);
            if (!level) {
                if (live && !xm_return(c, "s[0]")) return false;
                ended = true;
            } else {
                --level;
                depth = base;
                if (live && frame->result) {
                    if (depth == 4096) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "WASM stack limit exceeded");
                    stack[depth++] = (uint8_t)frame->result;
                }
            }
            continue;
        }
        if (op == 1) continue;
        if (op == 0x0f && live) {
            char value[32] = "0";
            if (labels[0].result) {
                if (depth <= base || !xm_wasm_matches(stack[depth - 1], labels[0].result))
                    return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM return operand type mismatch");
                snprintf(value, sizeof(value), "s[%zu]", depth - 1);
            }
            if (!xm_return(c, value)) return false;
            live = false;
            continue;
        }
        if (op >= 0x0c && op <= 0x0e) {
            if (live && (op == 0x0d || op == 0x0e)) {
                if (depth <= base || !xm_wasm_matches(stack[depth - 1], 32)) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM branch condition requires an i32");
                xdc_printf(&c->out, op == 0x0d ? "    if (s[%zu]) {\n" : "    switch (s[%zu]) {\n", --depth);
            }
            unsigned expected = 0;
            uint32_t cursor = d->table_offset, count = op == 0x0e ? d->table_count : 0;
            for (uint32_t k = 0; k <= count; ++k) {
                uint32_t distance = (uint32_t)d->operands[0].value;
                if (k < count && xxbyte_wasm_br_table_next(d, &cursor, &distance) != XXBYTE_STATUS_OK)
                    return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "invalid WASM br_table label vector");
                if (distance > level) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM branch label exceeds control depth");
                xm_label *target = labels + (level - distance);
                unsigned result = target->op == 3 ? 0 : target->result;
                if (k && result != expected) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM br_table labels disagree on result type");
                expected = result;
                if (live) {
                    if (k < count) xdc_printf(&c->out, "    case %u:\n", k);
                    else if (op == 0x0e) xdc_append(&c->out, "    default:\n");
                    if (!xm_wasm_branch(c, target, stack, depth, base)) return false;
                }
            }
            if (live && (op == 0x0d || op == 0x0e)) xdc_append(&c->out, "    }\n");
            if (op != 0x0d) live = false;
            continue;
        }
        if (!live) continue;
        if (op == 0x10) {
            if (!xm_wasm_call(c, d, stack, &depth, base)) return false;
            continue;
        }
        if (op == 0x23 || op == 0x24) {
            uint32_t global = (uint32_t)d->operands[0].value;
            xxdecompiler_symbol symbol = {0};
            if (c->m->resolve && c->m->resolve(c->m->resolve_context, XXDECOMPILER_SYMBOL_FIELD, global, &symbol)) {
                width = xm_width(symbol.type);
                if (!width) return xm_wasm_unsupported(c, d, "requires an integer global");
            }
            xdc_printf(&c->out, "    if (!globals || global_count <= %" PRIu32 "U) abort();\n", global);
            if (op == 0x23) {
                if (depth == 4096) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "WASM stack limit exceeded");
                stack[depth] = (uint8_t)width;
                xdc_printf(&c->out, "    s[%zu] = %sglobals[%" PRIu32 "U];\n", depth++, width == 32 ? "(uint32_t)" : "", global);
            } else {
                if (depth <= base || !xm_wasm_matches(stack[depth - 1], width))
                    return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM global store type/stack mismatch");
                xdc_printf(&c->out, "    globals[%" PRIu32 "U] = s[%zu];\n", global, --depth);
            }
            continue;
        }
        if (op >= 0x28 && op <= 0x3f) {
            if (!xm_wasm_memory(c, d, stack, &depth, base)) return false;
            continue;
        }
        if ((op >= 0x67 && op <= 0x69) || (op >= 0x79 && op <= 0x7b)) {
            width = op <= 0x69 ? 32 : 64;
            unsigned n = op - (width == 32 ? 0x67 : 0x79);
            if (depth <= base || !xm_wasm_matches(stack[depth - 1], width)) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM bit count operand type mismatch");
            xdc_printf(&c->out, "    { uint64_t x = s[%zu]; unsigned n = 0;\n", depth - 1);
            stack[depth - 1] = (uint8_t)width;
            if (n == 2) xdc_append(&c->out, "      while (x) { x &= x - 1; ++n; }\n");
            else if (n == 1) xdc_printf(&c->out, "      while (n < %u && !((x >> n) & 1)) ++n;\n", width);
            else xdc_printf(&c->out, "      while (n < %u && !((x >> (%u - n)) & 1)) ++n;\n", width, width - 1);
            xdc_printf(&c->out, "      s[%zu] = n; }\n", depth - 1);
            continue;
        }
        if (op >= 0xc0 && op <= 0xc4) {
            width = op < 0xc2 ? 32 : 64;
            unsigned source = op == 0xc4 ? 32 : (op & 1) ? 16 : 8;
            if (depth <= base || !xm_wasm_matches(stack[depth - 1], width)) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM sign extension operand type mismatch");
            stack[depth - 1] = (uint8_t)width;
            xdc_printf(&c->out, "    s[%zu] = (uint%u_t)(((uint%u_t)s[%zu] ^ (UINT64_C(1)<<%u)) - (UINT64_C(1)<<%u));\n",
                       depth - 1, width, source, depth - 1, source - 1, source - 1);
            continue;
        }
        if (op == 0x41 || op == 0x42) {
            if (depth == 4096) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "WASM stack limit exceeded");
            width = op == 0x41 ? 32 : 64;
            stack[depth] = (uint8_t)width;
            xdc_printf(&c->out, "    s[%zu] = (uint%u_t)UINT64_C(0x%016" PRIx64 ");\n", depth++, width, (uint64_t)d->operands[0].value);
            continue;
        }
        if (op >= 0x20 && op <= 0x22) {
            index = (size_t)d->operands[0].value;
            if (index >= total) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM local index is out of range");
            width = xm_width(index < c->m->parameter_count ? c->m->parameters[index].type : c->m->locals[index - c->m->parameter_count]);
            if (op == 0x20) {
                if (depth == 4096) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "WASM stack limit exceeded");
                stack[depth] = (uint8_t)width;
                xdc_printf(&c->out, "    s[%zu] = l[%zu];\n", depth++, index);
            } else {
                if (depth <= base || !xm_wasm_matches(stack[depth - 1], width)) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM local store type/stack mismatch");
                xdc_printf(&c->out, "    l[%zu] = s[%zu];\n", index, depth - 1);
                if (op == 0x21) --depth;
                else stack[depth - 1] = (uint8_t)width;
            }
            continue;
        }
        if (op == 0x1a) {
            if (depth <= base) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM drop underflow");
            --depth;
            continue;
        }
        if (op == 0x1b) {
            if (depth < base + 3 || !xm_wasm_matches(stack[depth - 1], 32) || !xm_wasm_matches(stack[depth - 2], stack[depth - 3]))
                return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM select type/stack mismatch");
            xdc_printf(&c->out, "    s[%zu] = s[%zu] ? s[%zu] : s[%zu];\n", depth - 3, depth - 1, depth - 3, depth - 2);
            if (!stack[depth - 3]) stack[depth - 3] = stack[depth - 2];
            depth -= 2;
            continue;
        }
        if (op == 0xa7 || op == 0xac || op == 0xad) {
            width = op == 0xa7 ? 64 : 32;
            if (depth <= base || !xm_wasm_matches(stack[depth - 1], width)) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM conversion stack/type mismatch");
            if (op == 0xa7) xdc_printf(&c->out, "    s[%zu] = (uint32_t)s[%zu];\n", depth - 1, depth - 1);
            else if (op == 0xac) xdc_printf(&c->out, "    s[%zu] = (s[%zu] ^ UINT64_C(0x80000000)) - UINT64_C(0x80000000);\n", depth - 1, depth - 1);
            stack[depth - 1] = (uint8_t)(op == 0xa7 ? 32 : 64);
            continue;
        }
        if (op == 0x45 || op == 0x50) {
            width = op == 0x45 ? 32 : 64;
            if (depth <= base || !xm_wasm_matches(stack[depth - 1], width)) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM eqz type/stack mismatch");
            xdc_printf(&c->out, "    s[%zu] = s[%zu] == 0;\n", depth - 1, depth - 1);
            stack[depth - 1] = 32;
            continue;
        }
        if ((op >= 0x46 && op <= 0x4f) || (op >= 0x51 && op <= 0x5a)) {
            static const char *const compare[] = {"==", "!=", "<", "<", ">", ">", "<=", "<=", ">=", ">="};
            unsigned n;
            width = op <= 0x4f ? 32 : 64;
            n = op - (width == 32 ? 0x46u : 0x51u);
            if (depth < base + 2 || !xm_wasm_matches(stack[depth - 1], width) || !xm_wasm_matches(stack[depth - 2], width))
                return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM comparison type/stack mismatch");
            if (n >= 2 && !(n & 1))
                xdc_printf(&c->out, "    s[%zu] = (s[%zu] ^ UINT64_C(0x%016" PRIx64 ")) %s (s[%zu] ^ UINT64_C(0x%016" PRIx64 "));\n", depth - 2, depth - 2,
                           width == 32 ? UINT64_C(0x80000000) : UINT64_C(0x8000000000000000), compare[n], depth - 1,
                           width == 32 ? UINT64_C(0x80000000) : UINT64_C(0x8000000000000000));
            else xdc_printf(&c->out, "    s[%zu] = s[%zu] %s s[%zu];\n", depth - 2, depth - 2, compare[n], depth - 1);
            --depth;
            stack[depth - 1] = 32;
            continue;
        }
        if ((op >= 0x6a && op <= 0x78) || (op >= 0x7c && op <= 0x8a)) {
            unsigned n;
            const char *symbol = NULL;
            width = op <= 0x78 ? 32 : 64;
            n = op - (width == 32 ? 0x6au : 0x7cu);
            if (depth < base + 2 || !xm_wasm_matches(stack[depth - 1], width) || !xm_wasm_matches(stack[depth - 2], width))
                return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM arithmetic type/stack mismatch");
            if (n < 3) symbol = n == 0 ? "+" : n == 1 ? "-" : "*";
            else if (n == 7) symbol = "&";
            else if (n == 8) symbol = "|";
            else if (n == 9) symbol = "^";
            if (symbol) xdc_printf(&c->out, "    s[%zu] = (uint%u_t)(s[%zu] %s s[%zu]);\n", depth - 2, width, depth - 2, symbol, depth - 1);
            else if (n == 4 || n == 6)
                xdc_printf(&c->out, "    if (!s[%zu]) abort();\n    s[%zu] = s[%zu] %s s[%zu];\n", depth - 1, depth - 2, depth - 2, n == 4 ? "/" : "%", depth - 1);
            else if (n == 3 || n == 5) {
                xdc_printf(&c->out, "    { uint%u_t ua=(uint%u_t)s[%zu], ub=(uint%u_t)s[%zu]; int%u_t a,b; memcpy(&a,&ua,sizeof(a)); memcpy(&b,&ub,sizeof(b));\n", width,
                           width, depth - 2, width, depth - 1, width);
                xdc_printf(&c->out, "      if (!b) abort();\n      if (a == INT%u_MIN && b == -1) ", width);
                if (n == 3) xdc_append(&c->out, "abort();\n");
                else xdc_printf(&c->out, "s[%zu] = 0;\n", depth - 2);
                xdc_printf(&c->out, "      else s[%zu] = (uint%u_t)(a %s b); }\n", depth - 2, width, n == 3 ? "/" : "%");
                /* Remainder's overflow corner returns zero in the current slot. */
                if (n == 5) xdc_printf(&c->out, "    /* signed remainder minimum/-1 */\n");
            } else if (n == 10 || n == 12)
                xdc_printf(&c->out, "    s[%zu] = (uint%u_t)((uint%u_t)s[%zu] %s (s[%zu] & %u));\n", depth - 2, width, width, depth - 2, n == 10 ? "<<" : ">>", depth - 1,
                           width - 1);
            else if (n == 11)
                xdc_printf(&c->out,
                           "    { unsigned n=(unsigned)s[%zu]&%u; uint%u_t a=(uint%u_t)s[%zu]; s[%zu] = n ? (uint%u_t)((a>>n) | ((a>>( %u)) ? ((uint%u_t)~(uint%u_t)0 << "
                           "(%u-n)) : 0)) : a; }\n",
                           depth - 1, width - 1, width, width, depth - 2, depth - 2, width, width - 1, width, width, width);
            else if (n == 13 || n == 14)
                xdc_printf(&c->out, "    { unsigned n=(unsigned)s[%zu]&%u; uint%u_t a=(uint%u_t)s[%zu]; s[%zu]=(uint%u_t)((a %s n)|(a %s ((0u-n)&%u))); }\n", depth - 1,
                           width - 1, width, width, depth - 2, depth - 2, width, n == 13 ? "<<" : ">>", n == 13 ? ">>" : "<<", width - 1);
            else return xm_wasm_unsupported(c, d, "requires additional arithmetic lowering");
            --depth;
            stack[depth - 1] = (uint8_t)width;
            continue;
        }
        if (op == 0x00) {
            xdc_append(&c->out, "    abort();\n");
            live = false;
            continue;
        }
        return xm_wasm_unsupported(c, d, "is outside the integer lowering subset");
    }
    if (!ended) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM function has no final end");
    return xm_wasm_flush(c, output, indent) && xdc_append(output, "}\n");
}

static bool xm_wasm(xm_ctx *c)
{
    xdc_buffer output;
    xdc_buffer_init(&output, c->o->max_output_bytes);
    bool ok = xm_wasm_body(c, &output);
    if (!output.status) output.status = c->out.status;
    xdc_buffer_free(&c->out);
    c->out = output;
    return ok;
}

static bool xm_bpf_memory(uint32_t id)
{
    return id >= XXBYTE_EBPF_ID_LDXW && id <= XXBYTE_EBPF_ID_STXDW;
}
static bool xm_bpf_memory_shape(xm_ctx *c, xm_ins *in)
{
    const xxbyte_instruction *d = &in->d;
    const bool load = d->id <= XXBYTE_EBPF_ID_LDXSB;
    const xxbyte_operand *mem = &d->operands[load ? 1 : 0], *value = &d->operands[load ? 0 : 1];
    if (d->operand_count != 2 || mem->type != XXBYTE_OPERAND_MEMORY ||
        (mem->size != 1 && mem->size != 2 && mem->size != 4 && mem->size != 8))
        return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "invalid eBPF memory operands");
    if (mem->kind > 10) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF memory access through a stack argument needs ABI metadata");
    if (mem->kind == 10 && (mem->value < -512 || mem->value + mem->size > 0))
        return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "eBPF access outside the stack frame");
    in->reads = (uint16_t)(1u << mem->kind);
    if (value->type == XXBYTE_OPERAND_REGISTER) {
        if (load && value->value == 10) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "eBPF load overwrites the frame pointer");
        if (load) in->writes = (uint16_t)(1u << (unsigned)value->value);
        else in->reads |= (uint16_t)(1u << (unsigned)value->value);
    } else if (load || value->type != XXBYTE_OPERAND_IMMEDIATE)
        return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "invalid eBPF memory value");
    return true;
}
static bool xm_register_shape(xm_ctx *c, size_t i, bool bpf)
{
    xm_ins *in = c->ins + i;
    xxbyte_instruction *d = &in->d;
    uint32_t op = d->opcode;
    unsigned dst, src, j;
    uint16_t reads = 0, writes = 0;
    c->pc = (uint32_t)d->address;
    if (bpf) {
        unsigned cls = op & 7, alu = op & 0xf0;
        for (j = 0; j < d->operand_count; ++j)
            if (d->operands[j].type == XXBYTE_OPERAND_REGISTER && (uint64_t)d->operands[j].value > 10)
                return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF stack argument register needs ABI metadata");
        if (d->group & XXBYTE_GROUP_CALL) {
            if (d->id != XXBYTE_EBPF_ID_CALL || d->operand_count != 1 || d->operands[0].type != XXBYTE_OPERAND_INDEX ||
                d->operands[0].kind != XXBYTE_EBPF_INDEX_HELPER)
                return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF call is not a numbered helper");
            in->clobbers = 0x3e; /* R1 through R5 are caller-saved. */
            writes = 1;
            c->bpf_helpers = true;
            goto done;
        }
        if (xm_bpf_memory(d->id)) return xm_bpf_memory_shape(c, in);
        if (d->id >= XXBYTE_EBPF_ID_AADD && d->id <= XXBYTE_EBPF_ID_ACMP32)
            return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF atomic operation needs additional lowering");
        if (op == 0x95) {
            reads = 1;
            goto done;
        }
        if (cls == 5 || cls == 6) {
            if (alu == 0) {
                if (d->operand_count != 1 || d->operands[0].type != XXBYTE_OPERAND_BRANCH)
                    return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF dynamic jumps need additional lowering");
                goto done;
            }
            if (alu == 0x80 || alu == 0x90) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF calls or conditional exit require runtime metadata");
            if (d->operand_count < 3) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "invalid eBPF branch operands");
            dst = (unsigned)d->operands[0].value;
            reads = (uint16_t)(1u << dst);
            if (d->operands[1].type == XXBYTE_OPERAND_REGISTER) reads |= (uint16_t)(1u << (unsigned)d->operands[1].value);
            goto done;
        }
        if (op == 0x18 && d->operand_count == 2 && d->operands[1].type == XXBYTE_OPERAND_IMMEDIATE) {
            writes = (uint16_t)(1u << (unsigned)d->operands[0].value);
            goto done;
        }
        if (op == 0x18) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF pseudo load requires relocation metadata");
        if (cls != 4 && cls != 7) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported eBPF memory access mode");
        if (d->code[2] || d->code[3])
            return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF signed division, sign extension or extended arithmetic modifier needs additional lowering");
        if (alu == 0xd0) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF endian conversion needs additional lowering");
        if (d->operand_count < 1 || d->operands[0].type != XXBYTE_OPERAND_REGISTER) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "invalid eBPF register operand");
        dst = (unsigned)d->operands[0].value;
        writes = (uint16_t)(1u << dst);
        if (alu != 0xb0) reads = writes;
        for (j = 1; j < d->operand_count; ++j) {
            if (d->operands[j].type == XXBYTE_OPERAND_REGISTER) reads |= (uint16_t)(1u << (unsigned)d->operands[j].value);
            else if (d->operands[j].type != XXBYTE_OPERAND_IMMEDIATE) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported eBPF arithmetic operand");
        }
        if (d->operand_count > 2) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF extended arithmetic needs additional lowering");
    } else {
        unsigned base = op & 0x3f;
        if (base == 4) {
            reads = (uint16_t)(1u << 7);
            goto done;
        }
        if (base == 1 || base == 2) {
            if (d->group & XXBYTE_GROUP_CONDITIONAL) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC condition flags need additional lowering");
            if (d->operand_count != 1 || d->operands[0].type != XXBYTE_OPERAND_BRANCH)
                return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC dynamic jumps need additional lowering");
            goto done;
        }
        if (d->operand_count < 2 || d->operands[0].type != XXBYTE_OPERAND_REGISTER)
            return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC memory or stack instructions need additional lowering");
        dst = (unsigned)d->operands[0].value;
        if (dst >= 8 || d->operands[0].kind != 0) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC dedicated registers are unsupported");
        writes = (uint16_t)(1u << dst);
        if (base == 0x37) {
            if (d->operand_count != 2 || d->operands[1].type != XXBYTE_OPERAND_IMMEDIATE)
                return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC indexed immediate requires additional lowering");
            goto done;
        }
        if (!((base >= 0xa && base <= 0x1c) || (base >= 0x1d && base <= 0x24) || base == 0x28))
            return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC instruction requires additional lowering");
        if (d->operands[1].type != XXBYTE_OPERAND_REGISTER || d->operands[1].kind != 0) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC memory operand is unsupported");
        src = (unsigned)d->operands[1].value;
        reads = (uint16_t)(1u << src);
        if (base >= 0xc && base <= 0x19) reads |= writes;
        if (d->operand_count > 2) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC indexed source is unsupported");
    }
done:
    if (bpf && (writes & (1u << 10))) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "eBPF frame pointer is read-only");
    in->reads = reads;
    in->writes = writes;
    return true;
}
static size_t xm_target(xm_ctx *c, xxbyte_instruction *d)
{
    uint32_t j;
    for (j = 0; j < d->operand_count; ++j)
        if (d->operands[j].type == XXBYTE_OPERAND_BRANCH) return c->map[(size_t)d->operands[j].value];
    return SIZE_MAX;
}
/* Byte accesses keep unaligned transfers defined and use the target's
 * byte order, independently of the C compiler running the generated code. */
static void xm_bpf_transfer(xm_ctx *c, const xxbyte_instruction *d)
{
    const bool load = d->id <= XXBYTE_EBPF_ID_LDXSB;
    const bool big = (c->m->mode & XXBYTE_EBPF_MODE_BIG_ENDIAN) != 0;
    const xxbyte_operand *mem = &d->operands[load ? 1 : 0], *value = &d->operands[load ? 0 : 1];
    const unsigned size = mem->size;
    xdc_printf(&c->out, "    { %sunsigned char *p = (%sunsigned char *)(uintptr_t)(r[%u] %c %" PRIu64 ");\n",
               load ? "const " : "", load ? "const " : "", (unsigned)mem->kind, mem->value < 0 ? '-' : '+',
               (uint64_t)(mem->value < 0 ? -mem->value : mem->value));
    if (load) {
        xdc_append(&c->out, "      uint64_t v = ");
        for (unsigned k = 0; k < size; k++)
            xdc_printf(&c->out, "%s((uint64_t)p[%u] << %u)", k ? " | " : "", k, 8 * (big ? size - k - 1 : k));
        xdc_append(&c->out, ";\n");
        if (d->id >= XXBYTE_EBPF_ID_LDXSW) {
            const unsigned sign = size * 8 - 1;
            xdc_printf(&c->out, "      v = (v ^ (UINT64_C(1) << %u)) - (UINT64_C(1) << %u);\n", sign, sign);
        }
        xdc_printf(&c->out, "      r[%" PRId64 "] = v;\n", value->value);
    } else {
        if (value->type == XXBYTE_OPERAND_REGISTER) xdc_printf(&c->out, "      uint64_t v = r[%" PRId64 "];\n", value->value);
        else xdc_printf(&c->out, "      uint64_t v = UINT64_C(0x%016" PRIx64 ");\n", (uint64_t)value->value);
        for (unsigned k = 0; k < size; k++) xdc_printf(&c->out, "      p[%u] = (unsigned char)(v >> %u);\n", k, 8 * (big ? size - k - 1 : k));
    }
    xdc_append(&c->out, "    }\n");
}
static bool xm_register_flow(xm_ctx *c, bool bpf, size_t *inputs)
{
    size_t i, j, work = 0, blocks = 1;
    bool changed = true;
    uint16_t initial = bpf ? (1u << 10) : 0;
    if (c->m->parameter_count > (bpf ? 5u : 0u))
        return xm_error(c, XXDECOMPILER_UNSUPPORTED, bpf ? "eBPF supports at most five register arguments" : "EBC ABI stack arguments require additional metadata");
    for (i = 0; i < c->m->parameter_count; ++i) initial |= (uint16_t)(1u << (i + 1));
    for (i = 0; i < c->count; ++i) {
        if (!xm_register_shape(c, i, bpf)) return false;
        if (bpf && (c->ins[i].reads & (1u << 10))) c->bpf_stack = true;
        if (c->ins[i].d.group & (XXBYTE_GROUP_JUMP | XXBYTE_GROUP_CONDITIONAL)) ++blocks;
    }
    if (blocks > c->o->max_blocks) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "control-flow block limit exceeded");
    c->ins[0].reached = 1;
    c->ins[0].in = initial;
    while (changed) {
        changed = false;
        for (i = 0; i < c->count; ++i)
            if (c->ins[i].reached) {
                xm_ins *in = c->ins + i;
                uint16_t out = (uint16_t)((in->in & ~in->clobbers) | in->writes);
                size_t edges[2], n = 0, target = xm_target(c, &in->d);
                c->pc = (uint32_t)in->d.address;
                if (++work > c->o->max_instructions * 32u) return xm_error(c, XXDECOMPILER_LIMIT_REACHED, "register-flow work limit exceeded");
                if (target != SIZE_MAX) edges[n++] = target;
                if (!(in->d.group & XXBYTE_GROUP_STOP)) {
                    if (i + 1 == c->count) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "register bytecode falls past its body");
                    edges[n++] = i + 1;
                }
                for (j = 0; j < n; ++j) {
                    xm_ins *to = c->ins + edges[j];
                    uint16_t merged = to->reached ? (uint16_t)(to->in & out) : out;
                    if (!to->reached || merged != to->in) {
                        to->in = merged;
                        to->reached = 1;
                        changed = true;
                    }
                }
            }
    }
    for (i = 0; i < c->count; ++i)
        if (c->ins[i].reached && (c->ins[i].reads & ~c->ins[i].in)) {
            unsigned missing = c->ins[i].reads & ~c->ins[i].in;
            if (inputs && !(missing & ~0x3eu)) {
                for (unsigned k = 1; k <= 5; ++k)
                    if ((missing & (1u << k)) && k > *inputs) *inputs = k;
                continue;
            }
            c->pc = (uint32_t)c->ins[i].d.address;
            return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "register is read before assignment on a control-flow path");
        }
    return true;
}

/* Without a BTF prototype only the minimum input register extent is
 * knowable. Reuse the definite-assignment analysis, including branches.
 * A helper's implicit argument count is not encoded in its call. */
bool xdc_ebpf_input_count(const xxdecompiler_method *method, size_t *inputs)
{
    xxdecompiler_result result = {0};
    xxdecompiler_options options = xdc_options(NULL);
    xm_ctx c = {0};
    c.m = method;
    c.o = &options;
    c.r = &result;
    *inputs = 0;
    bool ok = method->code_size && xm_decode(&c) && xm_register_flow(&c, true, inputs) && !c.bpf_helpers;
    free(c.ins);
    free(c.map);
    xxdecompiler_result_free(&result);
    return ok;
}

static bool xm_registers(xm_ctx *c, bool bpf)
{
    size_t i;
    if (!xm_register_flow(c, bpf, NULL)) return false;
    if (!xm_declaration(c)) return false;
    xdc_printf(&c->out, "    uint64_t r[%u] = {0};\n", bpf ? 11 : 8);
    if (c->bpf_stack) xdc_append(&c->out, "    unsigned char frame[512] = {0};\n    r[10] = (uintptr_t)(frame + sizeof frame);\n");
    if (c->bpf_helpers)
        xdc_append(&c->out, "    extern uint64_t xdc_ebpf_helper(uint32_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);\n");
    for (i = 0; i < c->m->parameter_count; ++i) xdc_printf(&c->out, "    r[%zu] = (uint64_t)arg%zu;\n", i + 1, i);
    xdc_append(&c->out, "    goto __xdc_L_0;\n");
    for (i = 0; i < c->count; ++i)
        if (c->ins[i].reached) {
            xxbyte_instruction *d = &c->ins[i].d;
            uint32_t op = d->opcode;
            unsigned dst = 0, width = 64, alu = 0;
            char rhs[96];
            bool move = false;
            size_t target = xm_target(c, d);
            c->pc = (uint32_t)d->address;
            xdc_printf(&c->out, "__xdc_L_%zu:;\n", i);
            if (d->group & XXBYTE_GROUP_RETURN) {
                if (!xm_return(c, bpf ? "r[0]" : "r[7]")) return false;
                continue;
            }
            if (bpf && xm_bpf_memory(d->id)) {
                xm_bpf_transfer(c, d);
                xdc_printf(&c->out, "    goto __xdc_L_%zu;\n", i + 1);
                continue;
            }
            if (bpf && (d->group & XXBYTE_GROUP_CALL)) {
                /* The external dispatcher knows each helper's arity. Only
                 * forward slots with values defined along every path. */
                xdc_printf(&c->out, "    r[0] = xdc_ebpf_helper(%" PRIu32, (uint32_t)d->operands[0].value);
                for (unsigned k = 1; k <= 5; ++k)
                    if (c->ins[i].in & (1u << k)) xdc_printf(&c->out, ", r[%u]", k);
                    else xdc_append(&c->out, ", 0");
                xdc_printf(&c->out, ");\n    goto __xdc_L_%zu;\n", i + 1);
                continue;
            }
            if (target != SIZE_MAX) {
                if (!(d->group & XXBYTE_GROUP_CONDITIONAL)) {
                    xdc_printf(&c->out, "    goto __xdc_L_%zu;\n", target);
                    continue;
                }
                dst = (unsigned)d->operands[0].value;
                width = (op & 7) == 6 ? 32 : 64;
                alu = op & 0xf0;
                if (d->operands[1].type == XXBYTE_OPERAND_REGISTER) (void)snprintf(rhs, sizeof(rhs), "(uint%u_t)r[%u]", width, (unsigned)d->operands[1].value);
                else (void)snprintf(rhs, sizeof(rhs), "(uint%u_t)UINT64_C(0x%016" PRIx64 ")", width, (uint64_t)d->operands[1].value);
                if (alu == 0x40) xdc_printf(&c->out, "    if (((uint%u_t)r[%u] & %s) != 0)", width, dst, rhs);
                else {
                    const char *cmp = alu == 0x10                    ? "=="
                                      : alu == 0x50                  ? "!="
                                      : (alu == 0x20 || alu == 0x60) ? ">"
                                      : (alu == 0x30 || alu == 0x70) ? ">="
                                      : (alu == 0xa0 || alu == 0xc0) ? "<"
                                                                     : "<=";
                    bool sign = alu == 0x60 || alu == 0x70 || alu == 0xc0 || alu == 0xd0;
                    if (sign)
                        xdc_printf(&c->out, "    if (((uint%u_t)r[%u] ^ (UINT64_C(1)<<%u)) %s ((%s) ^ (UINT64_C(1)<<%u)))", width, dst, width - 1, cmp, rhs, width - 1);
                    else xdc_printf(&c->out, "    if ((uint%u_t)r[%u] %s %s)", width, dst, cmp, rhs);
                }
                xdc_printf(&c->out, " goto __xdc_L_%zu;\n    goto __xdc_L_%zu;\n", target, i + 1);
                continue;
            }
            dst = (unsigned)d->operands[0].value;
            if (bpf) {
                width = (op & 7) == 4 ? 32 : 64;
                alu = op & 0xf0;
                move = alu == 0xb0 || op == 0x18;
                if (op == 0x18) alu = 0xb0;
            } else {
                unsigned base = op & 0x3f;
                width = strstr(d->mnemonic, "64") || strstr(d->mnemonic, "MOVq") ? 64 : 32;
                if (base == 0x37) {
                    unsigned w = (d->code[1] >> 4) & 3;
                    width = w == 3 ? 64 : w == 2 ? 32 : w == 1 ? 16 : 8;
                    move = true;
                } else if ((base >= 0x1d && base <= 0x24) || base == 0x28) {
                    char w = d->mnemonic[3];
                    width = w == 'q' ? 64 : w == 'd' ? 32 : w == 'w' ? 16 : 8;
                    move = true;
                } else if (base == 0xc) alu = 0;
                else if (base == 0xd) alu = 0x10;
                else if (base == 0xe || base == 0xf) alu = 0x20;
                else if (base == 0x11) alu = 0x30;
                else if (base == 0x13) alu = 0x90;
                else if (base == 0x14) alu = 0x50;
                else if (base == 0x15) alu = 0x40;
                else if (base == 0x16) alu = 0xa0;
                else if (base == 0x17) alu = 0x60;
                else if (base == 0x18) alu = 0x70;
                else if (base == 0x19) alu = 0xc0;
                else if (base == 0xb) alu = 0x80;
                else if (base == 0xa) alu = 0xe0;
                else return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EBC signed arithmetic or extension needs additional lowering");
            }
            if (d->operand_count > 1 && d->operands[1].type == XXBYTE_OPERAND_REGISTER) (void)snprintf(rhs, sizeof(rhs), "r[%u]", (unsigned)d->operands[1].value);
            else (void)snprintf(rhs, sizeof(rhs), "UINT64_C(0x%016" PRIx64 ")", d->operand_count > 1 ? (uint64_t)d->operands[1].value : UINT64_C(0));
            if (move) xdc_printf(&c->out, "    r[%u] = (uint%u_t)(%s);\n", dst, width, rhs);
            else if (alu == 0x80) {
                if (bpf) xdc_printf(&c->out, "    r[%u] = (uint%u_t)(UINT64_C(0) - r[%u]);\n", dst, width, dst);
                else xdc_printf(&c->out, "    r[%u] = (uint%u_t)(UINT64_C(0) - (%s));\n", dst, width, rhs);
            } else if (alu == 0xe0) xdc_printf(&c->out, "    r[%u] = (uint%u_t)~(%s);\n", dst, width, rhs);
            else if (alu == 0x30 || alu == 0x90) {
                if (!bpf) xdc_printf(&c->out, "    if (!(uint%u_t)(%s)) abort();\n", width, rhs);
                xdc_printf(&c->out, "    r[%u] = (uint%u_t)(%s) ? ((uint%u_t)r[%u] %s (uint%u_t)(%s)) : ", dst, width, rhs, width, dst, alu == 0x30 ? "/" : "%", width,
                           rhs);
                if (alu == 0x30) xdc_append(&c->out, "0;\n");
                else xdc_printf(&c->out, "(uint%u_t)r[%u];\n", width, dst);
                /* MOD by zero retains its own destination, including ALU32 truncation. */
            } else if (alu == 0xc0)
                xdc_printf(
                    &c->out,
                    "    { unsigned n=(unsigned)(%s)&%u; uint%u_t a=(uint%u_t)r[%u]; r[%u]=n?(uint%u_t)((a>>n)|((a>>%u)?((uint%u_t)~(uint%u_t)0<<(%u-n)):0)):a; }\n", rhs,
                    width - 1, width, width, dst, dst, width, width - 1, width, width, width);
            else {
                const char *s = alu == 0      ? "+"
                                : alu == 0x10 ? "-"
                                : alu == 0x20 ? "*"
                                : alu == 0x40 ? "|"
                                : alu == 0x50 ? "&"
                                : alu == 0x60 ? "<<"
                                : alu == 0x70 ? ">>"
                                : alu == 0xa0 ? "^"
                                              : NULL;
                if (!s) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported register arithmetic opcode");
                if (alu == 0x60 || alu == 0x70)
                    xdc_printf(&c->out, "    r[%u] = (uint%u_t)((uint%u_t)r[%u] %s ((%s) & %u));\n", dst, width, width, dst, s, rhs, width - 1);
                else xdc_printf(&c->out, "    r[%u] = (uint%u_t)(r[%u] %s (%s));\n", dst, width, dst, s, rhs);
            }
            xdc_printf(&c->out, "    goto __xdc_L_%zu;\n", i + 1);
        }
    return xdc_append(&c->out, "}\n");
}

/* Straight-line EVM is lowered to Solidity's native Yul operations. Fixed
 * temporaries preserve stack evaluation order, full 256-bit values and the
 * opcode's native memory/storage/call behavior. Dynamic jumps remain explicit. */
static bool xm_evm(xm_ctx *c)
{
    size_t stack[1024], depth = 0, i, j;
    bool terminal = false;
    if (c->m->parameter_count) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EVM bytecode uses calldata, not source parameters");
    xdc_append(&c->out, "fallback() external payable {\n  assembly {\n    // Clear Solidity's allocator initialization to restore entry memory.\n    mstore(0x40, 0)\n");
    for (i = 0; i < c->count; ++i) {
        xxbyte_instruction *d = &c->ins[i].d;
        uint32_t op = d->opcode;
        const char *name = NULL;
        size_t inputs = 0;
        bool output = true;
        c->pc = (uint32_t)d->address;
        if (terminal) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EVM unreachable tail or embedded data needs container/control-flow analysis");
        if (op >= 0x60 && op <= 0x7f) {
            if (depth == 1024) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "EVM stack overflow");
            xdc_printf(&c->out, "    let v%zu := 0x", i);
            for (j = 1; j < d->size; ++j) xdc_printf(&c->out, "%02x", d->code[j]);
            xdc_append(&c->out, "\n");
            stack[depth++] = i;
            continue;
        }
        if (op == 0x5f) {
            if (depth == 1024) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "EVM stack overflow");
            xdc_printf(&c->out, "    let v%zu := 0\n", i);
            stack[depth++] = i;
            continue;
        }
        if (op >= 0x80 && op <= 0x8f) {
            size_t n = op - 0x7f;
            if (depth < n || depth == 1024) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "EVM dup stack bounds");
            stack[depth] = stack[depth - n];
            ++depth;
            continue;
        }
        if (op >= 0x90 && op <= 0x9f) {
            size_t n = op - 0x8f, tmp;
            if (depth <= n) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "EVM swap stack underflow");
            tmp = stack[depth - 1];
            stack[depth - 1] = stack[depth - n - 1];
            stack[depth - n - 1] = tmp;
            continue;
        }
        if (op == 0x50) {
            if (!depth) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "EVM pop stack underflow");
            --depth;
            continue;
        }
        if (op == 0x5b) continue;
        switch (op) {
            case 0x00:
                name = "stop";
                inputs = 0;
                output = false;
                terminal = true;
                break;
            case 0x01:
                name = "add";
                inputs = 2;
                break;
            case 0x02:
                name = "mul";
                inputs = 2;
                break;
            case 0x03:
                name = "sub";
                inputs = 2;
                break;
            case 0x04:
                name = "div";
                inputs = 2;
                break;
            case 0x05:
                name = "sdiv";
                inputs = 2;
                break;
            case 0x06:
                name = "mod";
                inputs = 2;
                break;
            case 0x07:
                name = "smod";
                inputs = 2;
                break;
            case 0x08:
                name = "addmod";
                inputs = 3;
                break;
            case 0x09:
                name = "mulmod";
                inputs = 3;
                break;
            case 0x0a:
                name = "exp";
                inputs = 2;
                break;
            case 0x0b:
                name = "signextend";
                inputs = 2;
                break;
            case 0x10:
                name = "lt";
                inputs = 2;
                break;
            case 0x11:
                name = "gt";
                inputs = 2;
                break;
            case 0x12:
                name = "slt";
                inputs = 2;
                break;
            case 0x13:
                name = "sgt";
                inputs = 2;
                break;
            case 0x14:
                name = "eq";
                inputs = 2;
                break;
            case 0x15:
                name = "iszero";
                inputs = 1;
                break;
            case 0x16:
                name = "and";
                inputs = 2;
                break;
            case 0x17:
                name = "or";
                inputs = 2;
                break;
            case 0x18:
                name = "xor";
                inputs = 2;
                break;
            case 0x19:
                name = "not";
                inputs = 1;
                break;
            case 0x1a:
                name = "byte";
                inputs = 2;
                break;
            case 0x1b:
                name = "shl";
                inputs = 2;
                break;
            case 0x1c:
                name = "shr";
                inputs = 2;
                break;
            case 0x1d:
                name = "sar";
                inputs = 2;
                break;
            case 0x20:
                name = "keccak256";
                inputs = 2;
                break;
            case 0x30: name = "address"; break;
            case 0x31:
                name = "balance";
                inputs = 1;
                break;
            case 0x32: name = "origin"; break;
            case 0x33: name = "caller"; break;
            case 0x34: name = "callvalue"; break;
            case 0x35:
                name = "calldataload";
                inputs = 1;
                break;
            case 0x36: name = "calldatasize"; break;
            case 0x37:
                name = "calldatacopy";
                inputs = 3;
                output = false;
                break;
            case 0x3a: name = "gasprice"; break;
            case 0x3b:
                name = "extcodesize";
                inputs = 1;
                break;
            case 0x3c:
                name = "extcodecopy";
                inputs = 4;
                output = false;
                break;
            case 0x3d: name = "returndatasize"; break;
            case 0x3e:
                name = "returndatacopy";
                inputs = 3;
                output = false;
                break;
            case 0x3f:
                name = "extcodehash";
                inputs = 1;
                break;
            case 0x40:
                name = "blockhash";
                inputs = 1;
                break;
            case 0x41: name = "coinbase"; break;
            case 0x42: name = "timestamp"; break;
            case 0x43: name = "number"; break;
            case 0x44: name = c->m->mode && c->m->mode < 10u ? "difficulty" : "prevrandao"; break;
            case 0x45: name = "gaslimit"; break;
            case 0x46: name = "chainid"; break;
            case 0x47: name = "selfbalance"; break;
            case 0x48: name = "basefee"; break;
            case 0x49:
                name = "blobhash";
                inputs = 1;
                break;
            case 0x4a: name = "blobbasefee"; break;
            case 0x51:
                name = "mload";
                inputs = 1;
                break;
            case 0x52:
                name = "mstore";
                inputs = 2;
                output = false;
                break;
            case 0x53:
                name = "mstore8";
                inputs = 2;
                output = false;
                break;
            case 0x54:
                name = "sload";
                inputs = 1;
                break;
            case 0x55:
                name = "sstore";
                inputs = 2;
                output = false;
                break;
            case 0x5c:
                name = "tload";
                inputs = 1;
                break;
            case 0x5d:
                name = "tstore";
                inputs = 2;
                output = false;
                break;
            case 0x5e:
                name = "mcopy";
                inputs = 3;
                output = false;
                break;
            case 0xa0:
            case 0xa1:
            case 0xa2:
            case 0xa3:
            case 0xa4:
                inputs = 2 + op - 0xa0;
                output = false;
                break;
            case 0xf0:
                name = "create";
                inputs = 3;
                break;
            case 0xf1:
                name = "call";
                inputs = 7;
                break;
            case 0xf2:
                name = "callcode";
                inputs = 7;
                break;
            case 0xf3:
                name = "return";
                inputs = 2;
                output = false;
                terminal = true;
                break;
            case 0xf4:
                name = "delegatecall";
                inputs = 6;
                break;
            case 0xf5:
                name = "create2";
                inputs = 4;
                break;
            case 0xfa:
                name = "staticcall";
                inputs = 6;
                break;
            case 0xfd:
                name = "revert";
                inputs = 2;
                output = false;
                terminal = true;
                break;
            case 0xfe:
                name = "invalid";
                output = false;
                terminal = true;
                break;
            default: return xm_error(c, XXDECOMPILER_UNSUPPORTED, "EVM dynamic jumps, code/gas introspection or this fork opcode need additional lowering");
        }
        if (depth < inputs) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "EVM stack underflow");
        if (depth - inputs + (output ? 1u : 0u) > 1024) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "EVM stack overflow");
        if (output) xdc_printf(&c->out, "    let v%zu := ", i);
        else xdc_append(&c->out, "    ");
        if (op >= 0xa0 && op <= 0xa4) xdc_printf(&c->out, "log%u(", op - 0xa0);
        else xdc_printf(&c->out, "%s(", name);
        for (j = 0; j < inputs; ++j) xdc_printf(&c->out, "%sv%zu", j ? ", " : "", stack[depth - j - 1]);
        xdc_append(&c->out, ")\n");
        depth -= inputs;
        if (output) stack[depth++] = i;
    }
    if (!terminal) xdc_append(&c->out, "    stop()\n");
    return xdc_append(&c->out, "  }\n}\n");
}
xxdecompiler_status xdc_decompile_machines(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    xm_ctx c;
    bool okay = false;
    xxdecompiler_status status;
    memset(&c, 0, sizeof(c));
    c.m = method;
    c.o = options;
    c.r = result;
    xdc_buffer_init(&c.out, options->max_output_bytes);
    if (xm_decode(&c)) {
        switch (method->family) {
            case XXDECOMPILER_FAMILY_WASM: okay = xm_wasm(&c); break;
            case XXDECOMPILER_FAMILY_EBPF: okay = xm_registers(&c, true); break;
            case XXDECOMPILER_FAMILY_EBC: okay = xm_registers(&c, false); break;
            case XXDECOMPILER_FAMILY_EVM: okay = xm_evm(&c); break;
            default: xm_error(&c, XXDECOMPILER_UNSUPPORTED, "unknown machine backend"); break;
        }
    }
    status = result->status;
    if (c.out.status) status = xdc_fail(result, c.out.status, c.pc, "machine source output limit exceeded");
    if (okay && status == XXDECOMPILER_OK) {
        result->source = c.out.data;
        result->source_size = c.out.size;
        c.out.data = NULL;
    } else if (status == XXDECOMPILER_OK) status = xdc_fail(result, XXDECOMPILER_UNSUPPORTED, c.pc, "machine source lowering failed");
    xdc_buffer_free(&c.out);
    free(c.ins);
    free(c.map);
    return status;
}
