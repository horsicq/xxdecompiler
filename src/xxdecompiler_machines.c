/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* C uses unsigned storage so integer overflow remains defined. VM operations
 * with trap behavior emit explicit guards. No guest instruction is executed. */
typedef struct xm_ins {
    xxbyte_instruction d;
    uint16_t in, reads, writes;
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
    return xdc_append(&c->out, c->m->parameter_count ? ") {\n" : "void) {\n");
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
static bool xm_wasm(xm_ctx *c)
{
    uint8_t stack[4096];
    size_t depth = 0, i, j, total = c->m->parameter_count + c->m->local_count;
    bool returned = false, ended = false;
    unsigned return_width = xm_width(c->m->return_type);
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
        if (returned && op != 0x0b) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "WASM unreachable tail needs structural lowering");
        if (op == 0x01) continue;
        if (op == 0x0b || op == 0x0f) {
            if (!returned) {
                if (return_width) {
                    if (depth != 1 || stack[0] != return_width) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM return stack/type mismatch");
                    if (!xm_return(c, "s[0]")) return false;
                } else {
                    if (depth) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM void return stack is nonempty");
                    if (!xm_return(c, "0")) return false;
                }
            }
            returned = true;
            if (op == 0x0b) ended = true;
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
                if (!depth || stack[depth - 1] != width) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM local store type/stack mismatch");
                xdc_printf(&c->out, "    l[%zu] = s[%zu];\n", index, depth - 1);
                if (op == 0x21) --depth;
            }
            continue;
        }
        if (op == 0x1a) {
            if (!depth) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM drop underflow");
            --depth;
            continue;
        }
        if (op == 0x1b) {
            if (depth < 3 || stack[depth - 1] != 32 || stack[depth - 2] != stack[depth - 3])
                return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM select type/stack mismatch");
            xdc_printf(&c->out, "    s[%zu] = s[%zu] ? s[%zu] : s[%zu];\n", depth - 3, depth - 1, depth - 3, depth - 2);
            depth -= 2;
            continue;
        }
        if (op == 0xa7 || op == 0xac || op == 0xad) {
            width = op == 0xa7 ? 64 : 32;
            if (!depth || stack[depth - 1] != width) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM conversion stack/type mismatch");
            if (op == 0xa7) xdc_printf(&c->out, "    s[%zu] = (uint32_t)s[%zu];\n", depth - 1, depth - 1);
            else if (op == 0xac) xdc_printf(&c->out, "    s[%zu] = (s[%zu] ^ UINT64_C(0x80000000)) - UINT64_C(0x80000000);\n", depth - 1, depth - 1);
            stack[depth - 1] = (uint8_t)(op == 0xa7 ? 32 : 64);
            continue;
        }
        if (op == 0x45 || op == 0x50) {
            width = op == 0x45 ? 32 : 64;
            if (!depth || stack[depth - 1] != width) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM eqz type/stack mismatch");
            xdc_printf(&c->out, "    s[%zu] = s[%zu] == 0;\n", depth - 1, depth - 1);
            stack[depth - 1] = 32;
            continue;
        }
        if ((op >= 0x46 && op <= 0x4f) || (op >= 0x51 && op <= 0x5a)) {
            static const char *const compare[] = {"==", "!=", "<", "<", ">", ">", "<=", "<=", ">=", ">="};
            unsigned n;
            width = op <= 0x4f ? 32 : 64;
            n = op - (width == 32 ? 0x46u : 0x51u);
            if (depth < 2 || stack[depth - 1] != width || stack[depth - 2] != width)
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
            if (depth < 2 || stack[depth - 1] != width || stack[depth - 2] != width)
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
            else return xm_error(c, XXDECOMPILER_UNSUPPORTED, "WASM arithmetic opcode needs additional lowering");
            --depth;
            continue;
        }
        if (op == 0x00) {
            xdc_append(&c->out, "    abort();\n");
            returned = true;
            continue;
        }
        (void)j;
        return xm_error(c, XXDECOMPILER_UNSUPPORTED, "WASM instruction requires structured control, floating, memory or runtime metadata lowering");
    }
    if (!ended) return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "WASM function has no final end");
    return xdc_append(&c->out, "}\n");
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
        if (cls != 4 && cls != 7) return xm_error(c, XXDECOMPILER_UNSUPPORTED, "eBPF memory, atomics, pseudo loads or calls need additional lowering");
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
static bool xm_registers(xm_ctx *c, bool bpf)
{
    size_t i, j, work = 0, blocks = 1;
    bool changed = true;
    uint16_t initial = 0;
    if (c->m->parameter_count > (bpf ? 5u : 0u))
        return xm_error(c, XXDECOMPILER_UNSUPPORTED, bpf ? "eBPF supports at most five register arguments" : "EBC ABI stack arguments require additional metadata");
    for (i = 0; i < c->m->parameter_count; ++i) initial |= (uint16_t)(1u << (i + 1));
    for (i = 0; i < c->count; ++i) {
        if (!xm_register_shape(c, i, bpf)) return false;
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
                uint16_t out = (uint16_t)(in->in | in->writes);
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
            c->pc = (uint32_t)c->ins[i].d.address;
            return xm_error(c, XXDECOMPILER_INVALID_IMAGE, "register is read before assignment on a control-flow path");
        }
    if (!xm_declaration(c)) return false;
    xdc_printf(&c->out, "    uint64_t r[%u] = {0};\n", bpf ? 11 : 8);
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
