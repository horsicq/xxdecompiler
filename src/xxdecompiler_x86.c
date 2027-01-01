/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <cdisasm/cdisasm_x86.h>
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* Native decompilation deliberately retains architectural state. Helpers in
 * the emitted pseudo C are semantic intrinsics, not host C implementations. */
typedef struct xn_ins {
    cdisasm_instruction d;
    unsigned block;
} xn_ins;
typedef struct xn_context {
    const xxdecompiler_method *m;
    const xxdecompiler_options *o;
    xxdecompiler_result *r;
    xn_ins *ins;
    uint32_t *map;
    size_t count;
    uint32_t pc, mode;
    bool listing;
    xdc_buffer out;
} xn_context;
static bool xn_error(xn_context *c, xxdecompiler_status status, const char *message)
{
    xdc_fail(c->r, status, c->pc, "%s", message);
    return false;
}
static const char *xn_reg(cdisasm_x86_reg_id reg)
{
    static const char *const names[] = {"",    "al",   "cl",   "dl",   "bl",   "ah",   "ch",   "dh",   "bh",   "spl",  "bpl",  "sil", "dil", "r8b",
                                        "r9b", "r10b", "r11b", "r12b", "r13b", "r14b", "r15b", "ax",   "cx",   "dx",   "bx",   "sp",  "bp",  "si",
                                        "di",  "r8w",  "r9w",  "r10w", "r11w", "r12w", "r13w", "r14w", "r15w", "eax",  "ecx",  "edx", "ebx", "esp",
                                        "ebp", "esi",  "edi",  "r8d",  "r9d",  "r10d", "r11d", "r12d", "r13d", "r14d", "r15d", "rax", "rcx", "rdx",
                                        "rbx", "rsp",  "rbp",  "rsi",  "rdi",  "r8",   "r9",   "r10",  "r11",  "r12",  "r13",  "r14", "r15"};
    return reg > CDISASM_X86_REG_NONE && reg <= CDISASM_X86_REG_R15 ? names[reg] : NULL;
}
static bool xn_read_reg(xn_context *c, cdisasm_x86_reg_id reg)
{
    const char *name = xn_reg(reg);
    if (!name) return xn_error(c, XXDECOMPILER_UNSUPPORTED, "non-general-purpose x86 register");
    return reg >= CDISASM_X86_REG_RAX ? xdc_printf(&c->out, "cpu->%s", name) : xdc_printf(&c->out, "x86_read_%s(cpu)", name);
}
static unsigned xn_address_bits(const xn_context *c, const cdisasm_instruction *d)
{
    if (!(d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) return c->mode;
    return c->mode == 16 ? 32 : c->mode == 32 ? 16 : 32;
}
static unsigned xn_stack_bits(const xn_context *c, const cdisasm_instruction *d)
{
    unsigned bits = c->mode;
    if (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) bits = c->mode == 16 ? 32 : 16;
    return bits;
}
static bool xn_address(xn_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, bool linear)
{
    unsigned bits = xn_address_bits(c, d);
    const char *segment = "ds";
    if (p->segment_reg) {
        static const char *const segments[] = {"es", "cs", "ss", "ds", "fs", "gs"};
        if (p->segment_reg < CDISASM_X86_REG_ES || p->segment_reg > CDISASM_X86_REG_GS) return xn_error(c, XXDECOMPILER_UNSUPPORTED, "invalid x86 segment register");
        segment = segments[p->segment_reg - CDISASM_X86_REG_ES];
    } else if (p->base_reg == CDISASM_X86_REG_BP || p->base_reg == CDISASM_X86_REG_SP || p->base_reg == CDISASM_X86_REG_EBP || p->base_reg == CDISASM_X86_REG_ESP ||
               p->base_reg == CDISASM_X86_REG_RBP || p->base_reg == CDISASM_X86_REG_RSP)
        segment = "ss";
    if (linear && !xdc_printf(&c->out, "x86_linear_address(cpu, %u, X86_%s, ", c->mode, segment)) return false;
    if (!xdc_printf(&c->out, "(uint%u_t)(", bits)) return false;
    if (p->base_reg == CDISASM_X86_REG_RIP || p->base_reg == CDISASM_X86_REG_EIP || p->base_reg == CDISASM_X86_REG_IP) {
        if (!xdc_printf(&c->out, "UINT64_C(0x%" PRIx64 ")", d->address + d->opcode_size)) return false;
    } else if (p->base_reg) {
        if (!xn_read_reg(c, p->base_reg)) return false;
    } else if (!xdc_append(&c->out, "UINT64_C(0)")) return false;
    if (p->index_reg) {
        if (!xdc_append(&c->out, " + ") || !xn_read_reg(c, p->index_reg) || !xdc_printf(&c->out, " * %u", p->scale)) return false;
    }
    if (p->imm && !xdc_printf(&c->out, " + UINT64_C(0x%" PRIx64 ")", p->imm)) return false;
    return xdc_append(&c->out, linear ? "))" : ")");
}
static bool xn_scalar(xn_context *c, const cdisasm_opcode *p)
{
    if (p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8) return xn_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported x86 scalar operand width");
    return true;
}
static bool xn_read(xn_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p)
{
    /* Implicit shift-by-one has no encoded immediate byte and size == 0. */
    if (p->type == CDISASM_OPERAND_IMMEDIATE && p->size == 0 && (p->flags & CDISASM_OPERAND_FLAG_IMPLICIT)) return xdc_printf(&c->out, "UINT64_C(0x%" PRIx64 ")", p->imm);
    if (!xn_scalar(c, p)) return false;
    if (p->type == CDISASM_OPERAND_REGISTER) return xn_read_reg(c, p->reg);
    if (p->type == CDISASM_OPERAND_IMMEDIATE) return xdc_printf(&c->out, "UINT64_C(0x%" PRIx64 ")", p->imm);
    if (p->type == CDISASM_OPERAND_MEMORY) return xdc_printf(&c->out, "x86_load_u%u(cpu, ", p->size * 8u) && xn_address(c, d, p, true) && xdc_append(&c->out, ")");
    return xn_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported x86 operand");
}
static bool xn_write(xn_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, const char *value)
{
    if (!xn_scalar(c, p)) return false;
    if (p->type == CDISASM_OPERAND_REGISTER) {
        const char *name = xn_reg(p->reg);
        if (!name) return xn_error(c, XXDECOMPILER_UNSUPPORTED, "non-general-purpose x86 destination");
        return xdc_printf(&c->out, "    x86_write_%s(cpu, %s);\n", name, value);
    }
    if (p->type == CDISASM_OPERAND_MEMORY)
        return xdc_printf(&c->out, "    x86_store_u%u(cpu, ", p->size * 8u) && xn_address(c, d, p, true) && xdc_printf(&c->out, ", %s);\n", value);
    return xn_error(c, XXDECOMPILER_UNSUPPORTED, "invalid x86 destination operand");
}
static const char *xn_condition(cdisasm_x86_name_id name)
{
    switch (name) {
        case CDISASM_X86_NAME_JA: return "!cpu->cf && !cpu->zf";
        case CDISASM_X86_NAME_JAE: return "!cpu->cf";
        case CDISASM_X86_NAME_JB: return "cpu->cf";
        case CDISASM_X86_NAME_JBE: return "cpu->cf || cpu->zf";
        case CDISASM_X86_NAME_JE: return "cpu->zf";
        case CDISASM_X86_NAME_JNE: return "!cpu->zf";
        case CDISASM_X86_NAME_JG: return "!cpu->zf && cpu->sf == cpu->of";
        case CDISASM_X86_NAME_JGE: return "cpu->sf == cpu->of";
        case CDISASM_X86_NAME_JL: return "cpu->sf != cpu->of";
        case CDISASM_X86_NAME_JLE: return "cpu->zf || cpu->sf != cpu->of";
        case CDISASM_X86_NAME_JNO: return "!cpu->of";
        case CDISASM_X86_NAME_JNP: return "!cpu->pf";
        case CDISASM_X86_NAME_JNS: return "!cpu->sf";
        case CDISASM_X86_NAME_JO: return "cpu->of";
        case CDISASM_X86_NAME_JP: return "cpu->pf";
        case CDISASM_X86_NAME_JS: return "cpu->sf";
        case CDISASM_X86_NAME_JCXZ: return "x86_read_cx(cpu) == 0";
        case CDISASM_X86_NAME_JECXZ: return "x86_read_ecx(cpu) == 0";
        case CDISASM_X86_NAME_JRCXZ: return "cpu->rcx == 0";
        default: return NULL;
    }
}
static bool xn_direct(const cdisasm_instruction *d)
{
    return d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE && (d->opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) != 0;
}
static uint64_t xn_target(const xn_context *c, const cdisasm_instruction *d)
{
    unsigned bits = c->mode;
    /* cdisasm resolves relative arithmetic in uint64_t. Legacy near forms
     * truncate IP to their operand width; short forms retain code-mode IP. */
    if (bits != 64 && d->opcode[0].size != 1) bits = d->opcode[0].size * 8u;
    return bits == 16 ? (uint16_t)d->opcode[0].imm : bits == 32 ? (uint32_t)d->opcode[0].imm : d->opcode[0].imm;
}
static bool xn_decode(xn_context *c)
{
    size_t off = 0, capacity = 0, i, blocks = 0;
    if (c->m->code_size > 16u * 1024u * 1024u) return xn_error(c, XXDECOMPILER_LIMIT_REACHED, "x86 code size limit exceeded");
    if (c->mode == 16 && c->m->code_size > 65536u) return xn_error(c, XXDECOMPILER_LIMIT_REACHED, "x86-16 code exceeds its IP address space");
    c->map = (uint32_t *)malloc((c->m->code_size + 1) * sizeof(*c->map));
    if (!c->map) return xn_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate x86 instruction map");
    for (i = 0; i <= c->m->code_size; ++i) c->map[i] = UINT32_MAX;
    while (off < c->m->code_size) {
        cdisasm_instruction d;
        uint32_t length;
        c->pc = (uint32_t)off;
        if (c->count == c->o->max_instructions) return xn_error(c, XXDECOMPILER_LIMIT_REACHED, "x86 instruction limit exceeded");
        length = cdisasm_x86_decode(CDISASM_CPU_X86, c->mode, c->m->code + off, c->m->code_size - off, off, NULL, &d);
        if (!length || d.last_error_id || !d.opcode_size || d.opcode_size != length || length > c->m->code_size - off)
            return xn_error(c, d.last_error_id == CDISASM_STATUS_UNSUPPORTED_INSTRUCTION ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_INVALID_IMAGE,
                            "invalid, truncated, or unsupported x86 instruction");
        if (c->count == capacity) {
            size_t next = capacity ? capacity * 2 : 64;
            xn_ins *grown;
            if (next > c->o->max_instructions) next = c->o->max_instructions;
            grown = (xn_ins *)realloc(c->ins, next * sizeof(*grown));
            if (!grown) return xn_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate x86 instructions");
            c->ins = grown;
            capacity = next;
        }
        c->ins[c->count].d = d;
        c->ins[c->count].block = c->count == 0;
        c->map[off] = (uint32_t)c->count++;
        off += length;
    }
    for (i = 0; i < c->count; ++i) {
        cdisasm_instruction *d = &c->ins[i].d;
        c->pc = (uint32_t)d->address;
        if (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) {
            if (i + 1 < c->count) c->ins[i + 1].block = 1;
            if (xn_direct(d) && xn_target(c, d) < c->m->code_size) {
                uint32_t target = c->map[(size_t)xn_target(c, d)];
                if (target == UINT32_MAX) return xn_error(c, XXDECOMPILER_INVALID_IMAGE, "x86 branch target is not an instruction boundary");
                c->ins[target].block = 1;
            }
        }
    }
    for (i = 0; i < c->count; ++i)
        if (c->ins[i].block && ++blocks > c->o->max_blocks) {
            c->pc = (uint32_t)c->ins[i].d.address;
            return xn_error(c, XXDECOMPILER_LIMIT_REACHED, "x86 block limit exceeded");
        }
    return true;
}
static size_t xn_find(const xn_context *c, uint64_t target)
{
    size_t lo = 0, hi = c->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (c->ins[mid].d.address < target) lo = mid + 1;
        else hi = mid;
    }
    return lo < c->count && c->ins[lo].d.address == target ? lo : SIZE_MAX;
}
static bool xn_interior(const xn_context *c, uint64_t target)
{
    size_t lo = 0, hi = c->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (c->ins[mid].d.address <= target) lo = mid + 1;
        else hi = mid;
    }
    return lo && target > c->ins[lo - 1].d.address && target - c->ins[lo - 1].d.address < c->ins[lo - 1].d.opcode_size;
}
static bool xn_transfer(xn_context *c, const cdisasm_instruction *d, bool call)
{
    unsigned width = xn_stack_bits(c, d);
    if (xn_direct(d)) {
        uint64_t target = xn_target(c, d);
        if (call && c->listing && !xdc_call_annotation(&c->out, c->o, target, false)) return false;
        if (call)
            return xdc_printf(&c->out, "    x86_call(cpu, UINT64_C(0x%" PRIx64 "), UINT64_C(0x%" PRIx64 "), %u, %u);\n", target, d->address + d->opcode_size, c->mode,
                              width);
        if (c->listing ? xn_find(c, target) != SIZE_MAX : target < c->m->code_size) return xdc_printf(&c->out, "    goto L_%04" PRIx64 ";\n", target);
        return xdc_printf(&c->out, "    x86_branch(cpu, UINT64_C(0x%" PRIx64 "), %u);\n    return;\n", target, c->mode);
    }
    if (d->operand_count != 1 || (d->opcode[0].type != CDISASM_OPERAND_REGISTER && d->opcode[0].type != CDISASM_OPERAND_MEMORY))
        return xn_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported x86 control transfer");
    const cdisasm_opcode *p = d->opcode;
    if (c->listing && p->type == CDISASM_OPERAND_MEMORY && !p->segment_reg && !p->index_reg &&
        (!p->base_reg || p->base_reg == CDISASM_X86_REG_RIP || p->base_reg == CDISASM_X86_REG_EIP)) {
        uint64_t slot = p->imm + (p->base_reg ? d->address + d->opcode_size : 0);
        unsigned bits = xn_address_bits(c, d);
        if (bits < 64) slot &= (UINT64_C(1) << bits) - 1;
        if (!xdc_call_annotation(&c->out, c->o, slot, true)) return false;
    }
    if (!xdc_append(&c->out, "    t = ") || !xn_read(c, d, d->opcode) || !xdc_append(&c->out, ";\n")) return false;
    return call ? xdc_printf(&c->out, "    x86_call(cpu, t, UINT64_C(0x%" PRIx64 "), %u, %u);\n", d->address + d->opcode_size, c->mode, width)
                : xdc_printf(&c->out, "    x86_branch(cpu, t, %u);\n    return;\n", c->mode);
}
static bool xn_variable_names(xn_context *c, const cdisasm_instruction *d)
{
    if ((!c->o->local_name && !c->o->global_name) || (d->opcode_groups & (CDISASM_GROUP_CALL | CDISASM_GROUP_JUMP))) return true;
    for (unsigned i = 0; i < d->operand_count; ++i) {
        const cdisasm_opcode *p = d->opcode + i;
        if (p->type != CDISASM_OPERAND_MEMORY || p->index_reg || p->segment_reg) continue;
        const char *base = NULL;
        switch (p->base_reg) {
            case CDISASM_X86_REG_SP: case CDISASM_X86_REG_BP:
            case CDISASM_X86_REG_ESP: case CDISASM_X86_REG_EBP:
            case CDISASM_X86_REG_RSP: case CDISASM_X86_REG_RBP: base = xn_reg(p->base_reg); break;
            default: if (!(p->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS)) continue;
        }
        unsigned bits = xn_address_bits(c, d);
        int64_t delta = bits == 16 ? (int16_t)p->imm : bits == 32 ? (int32_t)p->imm : (int64_t)p->imm;
        if (!xdc_variable_annotation(&c->out, c->o, c->ins[0].d.address, d->address, base, delta, p->address)) return false;
    }
    return true;
}

static bool xn_emit(xn_context *c, const cdisasm_instruction *d)
{
    const cdisasm_opcode *a = d->opcode, *b = d->opcode + 1;
    const char *operation = NULL, *condition = xn_condition(d->name_id);
    unsigned count = d->operand_count, bits = count ? a->size * 8u : 0;
    bool unary = false, compare = false;
    if (d->opcode_flags & (CDISASM_PREFIX_EFFECTIVE_LOCK | CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE | CDISASM_PREFIX_HLE_MASK |
                           CDISASM_PREFIX_APX_NDD | CDISASM_PREFIX_APX_NF | CDISASM_PREFIX_APX_ZU | CDISASM_X86_INSTRUCTION_FLAG_OPERANDS_OPAQUE))
        return xn_error(c, XXDECOMPILER_UNSUPPORTED, "x86 atomic, repeat, APX, or opaque semantics are unsupported");
    if (c->mode == 64 && (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) && (d->name_id == CDISASM_X86_NAME_CALL || d->name_id == CDISASM_X86_NAME_RET))
        return xn_error(c, XXDECOMPILER_UNSUPPORTED, "operand-size-overridden long-mode call/return semantics are unsupported");
    if (condition) {
        if (!xn_direct(d)) return xn_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported conditional x86 branch");
        return xdc_printf(&c->out, "    if (%s) {\n", condition) && xn_transfer(c, d, false) && xdc_append(&c->out, "    }\n");
    }
    switch (d->name_id) {
        case CDISASM_X86_NAME_NOP: return xdc_append(&c->out, "    /* nop */\n");
        case CDISASM_X86_NAME_JMP: return xn_transfer(c, d, false);
        case CDISASM_X86_NAME_CALL: return xn_transfer(c, d, true);
        case CDISASM_X86_NAME_RET:
            if (count > 1 || (count && a->type != CDISASM_OPERAND_IMMEDIATE)) break;
            return xdc_printf(&c->out, "    x86_return(cpu, %u, %u, UINT64_C(0x%" PRIx64 "));\n    return;\n", c->mode, xn_stack_bits(c, d),
                              count ? a->imm : UINT64_C(0));
        case CDISASM_X86_NAME_LEAVE: return xdc_printf(&c->out, "    x86_leave(cpu, %u, %u);\n", c->mode, xn_stack_bits(c, d));
        case CDISASM_X86_NAME_PUSH:
            if (count != 1) break;
            return xdc_append(&c->out, "    t = ") && xn_read(c, d, a) && xdc_printf(&c->out, ";\n    x86_push(cpu, t, %u, %u);\n", c->mode, xn_stack_bits(c, d));
        case CDISASM_X86_NAME_POP:
            if (count != 1) break;
            return xdc_printf(&c->out, "    t = x86_pop(cpu, %u, %u);\n", c->mode, xn_stack_bits(c, d)) && xn_write(c, d, a, "t");
        case CDISASM_X86_NAME_LEA:
            if (count != 2 || a->type != CDISASM_OPERAND_REGISTER || b->type != CDISASM_OPERAND_MEMORY) break;
            return xdc_append(&c->out, "    t = ") && xn_address(c, d, b, false) && xdc_append(&c->out, ";\n") && xn_write(c, d, a, "t");
        case CDISASM_X86_NAME_MOV:
        case CDISASM_X86_NAME_MOVABS:
        case CDISASM_X86_NAME_MOVZX:
        case CDISASM_X86_NAME_MOVSX:
        case CDISASM_X86_NAME_MOVSXD:
            if (count != 2) break;
            if (!xdc_append(&c->out, "    t = ")) return false;
            if ((d->name_id == CDISASM_X86_NAME_MOVSX || d->name_id == CDISASM_X86_NAME_MOVSXD) && !xdc_printf(&c->out, "x86_sign_extend(%u, ", b->size * 8u))
                return false;
            if (!xn_read(c, d, b)) return false;
            if ((d->name_id == CDISASM_X86_NAME_MOVSX || d->name_id == CDISASM_X86_NAME_MOVSXD) && !xdc_append(&c->out, ")")) return false;
            return xdc_append(&c->out, ";\n") && xn_write(c, d, a, "t");
        case CDISASM_X86_NAME_ADD: operation = "add"; break;
        case CDISASM_X86_NAME_ADC: operation = "adc"; break;
        case CDISASM_X86_NAME_SUB: operation = "sub"; break;
        case CDISASM_X86_NAME_SBB: operation = "sbb"; break;
        case CDISASM_X86_NAME_AND: operation = "and"; break;
        case CDISASM_X86_NAME_OR: operation = "or"; break;
        case CDISASM_X86_NAME_XOR: operation = "xor"; break;
        case CDISASM_X86_NAME_CMP:
            operation = "sub";
            compare = true;
            break;
        case CDISASM_X86_NAME_TEST:
            operation = "and";
            compare = true;
            break;
        case CDISASM_X86_NAME_INC:
            operation = "inc";
            unary = true;
            break;
        case CDISASM_X86_NAME_DEC:
            operation = "dec";
            unary = true;
            break;
        case CDISASM_X86_NAME_NEG:
            operation = "neg";
            unary = true;
            break;
        case CDISASM_X86_NAME_NOT:
            operation = "not";
            unary = true;
            break;
        case CDISASM_X86_NAME_SHL: operation = "shl"; break;
        case CDISASM_X86_NAME_SHR: operation = "shr"; break;
        case CDISASM_X86_NAME_SAR: operation = "sar"; break;
        default: break;
    }
    if (operation && count == (unary ? 1u : 2u)) {
        if (!xdc_printf(&c->out, "    t = x86_%s%s(cpu, ", operation, d->name_id == CDISASM_X86_NAME_NOT ? "" : "_flags") || !xn_read(c, d, a)) return false;
        if (!unary && (!xdc_append(&c->out, ", ") || !xn_read(c, d, b))) return false;
        if (!xdc_printf(&c->out, ", %u);\n", bits)) return false;
        return compare || xn_write(c, d, a, "t");
    }
    xdc_fail(c->r, XXDECOMPILER_UNSUPPORTED, c->pc, "unsupported x86 instruction semantics (mnemonic id %u)", (unsigned)d->name_id);
    return false;
}
xxdecompiler_status xdc_decompile_x86(const xxdecompiler_method *m, const xxdecompiler_options *o, xxdecompiler_result *r)
{
    xn_context c;
    char *name;
    size_t i;
    bool ok;
    memset(&c, 0, sizeof(c));
    c.m = m;
    c.o = o;
    c.r = r;
    c.mode = m->mode ? m->mode : 64;
    if (c.mode != 16 && c.mode != 32 && c.mode != 64) return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "x86 mode must be 16, 32, or 64");
    if (m->decode_context) return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "x86 decode context is not supported");
    if (m->language != XXDECOMPILER_LANGUAGE_DEFAULT && m->language != XXDECOMPILER_C) return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "x86 output language must be C");
    xdc_buffer_init(&c.out, o->max_output_bytes);
    ok = xn_decode(&c);
    name = ok ? xdc_identifier(m->name, XXDECOMPILER_C) : NULL;
    if (ok && !name) ok = xn_error(&c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate x86 function name");
    if (ok)
        ok = xdc_printf(&c.out,
                        "/* x86-%u pseudo C; addresses are offsets from the input code base.\n"
                        " * x86_state holds overlapping GPR aliases, flags, segments, and guest memory.\n"
                        " * read/write helpers preserve aliases; 32-bit writes zero the upper half in 64-bit mode.\n"
                        " * load/store helpers access little-endian guest memory and retain fault behavior.\n"
                        " * linear_address applies mode, segment bases and checks after address-size wrapping.\n"
                        " * *_flags intrinsics implement exact width-dependent flags, including undefined flags;\n"
                        " * inc/dec preserve CF; shifts mask counts and preserve flags for zero count.\n"
                        " * call pushes the next IP, executes the callee and resumes when it returns;\n"
                        " * branch/return update IP; stack helpers honor guest stack-address size.\n"
                        " * The caller supplies architectural state; this is not a recovered C ABI. */\n"
                        "void %s(x86_state *cpu)\n{\n    uint64_t t;\n",
                        c.mode, name);
    free(name);
    for (i = 0; ok && i < c.count; ++i) {
        cdisasm_instruction *d = &c.ins[i].d;
        c.pc = (uint32_t)d->address;
        if (c.ins[i].block) ok = xdc_printf(&c.out, "L_%04" PRIx64 ":\n", d->address);
        if (ok) ok = xn_variable_names(&c, d) && xn_emit(&c, d);
    }
    if (ok) ok = xdc_printf(&c.out, "    x86_fallthrough(cpu, UINT64_C(0x%zx), %u);\n}\n", m->code_size, c.mode);
    if (!ok && r->status == XXDECOMPILER_OK) xdc_fail(r, c.out.status ? c.out.status : XXDECOMPILER_UNSUPPORTED, c.pc, "cannot emit x86 pseudo C");
    if (ok) {
        r->source = c.out.data;
        r->source_size = c.out.size;
        c.out.data = NULL;
        r->status = XXDECOMPILER_OK;
    }
    xdc_buffer_free(&c.out);
    free(c.map);
    free(c.ins);
    return r->status;
}

xxdecompiler_status xdc_decompile_x86_listing(const xxdecompiler_method *m, const xxdecompiler_native_instruction *listing, size_t count, const xxdecompiler_options *o,
                                              xxdecompiler_result *r)
{
    xn_context c;
    size_t i, blocks = 0, opaque = 0;
    char *name = NULL;
    bool ok = true;
    cdisasm_x86_decode_flags decode_flags;
    memset(&c, 0, sizeof(c));
    c.m = m;
    c.o = o;
    c.r = r;
    c.mode = m->mode ? m->mode : 64;
    c.listing = true;
    if (c.mode != 16 && c.mode != 32 && c.mode != 64) return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "x86 mode must be 16, 32, or 64");
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, c.mode, &decode_flags) != CDISASM_STATUS_OK)
        return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "cannot select x86 decoder capabilities");
    if (count > SIZE_MAX / sizeof(*c.ins)) return xdc_fail(r, XXDECOMPILER_LIMIT_REACHED, 0, "x86 listing size overflow");
    c.ins = (xn_ins *)calloc(count, sizeof(*c.ins));
    if (!c.ins) return xdc_fail(r, XXDECOMPILER_OUT_OF_MEMORY, 0, "cannot allocate x86 listing");
    c.count = count;
    xdc_buffer_init(&c.out, o->max_output_bytes);
    for (i = 0; ok && i < count; ++i) {
        cdisasm_instruction *d = &c.ins[i].d;
        uint32_t size;
        c.pc = (uint32_t)i;
        size = cdisasm_x86_decode(CDISASM_CPU_X86, c.mode, listing[i].code, listing[i].code_size, listing[i].address, &decode_flags, d);
        if (!size || d->last_error_id || size != listing[i].code_size || d->opcode_size != size)
            ok = xn_error(&c, XXDECOMPILER_INVALID_IMAGE, "invalid x86 listing instruction");
        c.ins[i].block = !i || (listing[i - 1].address + listing[i - 1].code_size != listing[i].address);
    }
    for (i = 0; ok && i < count; ++i) {
        const cdisasm_instruction *d = &c.ins[i].d;
        c.pc = (uint32_t)i;
        if (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) {
            if (i + 1 < count) c.ins[i + 1].block = 1;
            if (xn_direct(d)) {
                uint64_t target = xn_target(&c, d);
                size_t idx = xn_find(&c, target);
                if (idx != SIZE_MAX) c.ins[idx].block = 1;
                else if (xn_interior(&c, target)) ok = xn_error(&c, XXDECOMPILER_INVALID_IMAGE, "x86 branch enters an instruction interior");
            }
        }
    }
    for (i = 0; ok && i < count; ++i) {
        c.pc = (uint32_t)i;
        if (c.ins[i].block && ++blocks > o->max_blocks) ok = xn_error(&c, XXDECOMPILER_LIMIT_REACHED, "x86 block limit exceeded");
    }
    if (ok) name = xdc_identifier(m->name, XXDECOMPILER_C);
    if (ok && !name) ok = xn_error(&c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate x86 function name");
    if (ok)
        ok = xdc_printf(&c.out,
                        "/* x86-%u architectural pseudo C; original guest virtual addresses.\n"
                        " * x86_state contains overlapping registers, flags, segments and guest memory.\n"
                        " * read/write helpers preserve register aliases and mode-dependent zero extension.\n"
                        " * memory helpers preserve little-endian access, segment checks and guest faults.\n"
                        " * *_flags intrinsics model width-dependent flags; calls push the next IP and resume.\n"
                        " * branch/return/fallthrough leave this function. unsupported is an opaque semantic\n"
                        " * placeholder taking original instruction hex bytes; it updates architectural state\n"
                        " * and returns only for instructions that continue at the next IP.\n"
                        " * This is not a recovered source ABI. */\n"
                        "void %s(x86_state *cpu)\n{\n    uint64_t t;\n",
                        c.mode, name);
    free(name);
    for (i = 0; ok && i < count; ++i) {
        const cdisasm_instruction *d = &c.ins[i].d;
        size_t saved, j;
        c.pc = (uint32_t)i;
        if (c.ins[i].block) ok = xdc_printf(&c.out, "L_%04" PRIx64 ":;\n", d->address);
        if (!ok || !(ok = xn_variable_names(&c, d))) break;
        saved = c.out.size;
        ok = xn_emit(&c, d);
        if (!ok && c.out.status == XXDECOMPILER_OK && r->status == XXDECOMPILER_UNSUPPORTED) {
            c.out.size = saved;
            c.out.data[saved] = 0;
            r->status = XXDECOMPILER_OK;
            r->diagnostic[0] = 0;
            ++opaque;
            ok = xdc_printf(&c.out, "    x86_unsupported(cpu, UINT64_C(0x%" PRIx64 "), \"", d->address);
            for (j = 0; ok && j < listing[i].code_size; ++j) ok = xdc_printf(&c.out, "%02x", listing[i].code[j]);
            if (ok) ok = xdc_printf(&c.out, "\", %zu, %u);\n", listing[i].code_size, c.mode);
        }
        if (ok && (i + 1 == count || d->address + d->opcode_size != listing[i + 1].address))
            ok = xdc_printf(&c.out, "    x86_fallthrough(cpu, UINT64_C(0x%" PRIx64 "), %u);\n    return;\n", d->address + d->opcode_size, c.mode);
    }
    if (ok) ok = xdc_append(&c.out, "}\n");
    if (!ok && r->status == XXDECOMPILER_OK) xdc_fail(r, c.out.status ? c.out.status : XXDECOMPILER_UNSUPPORTED, c.pc, "cannot emit x86 listing");
    if (ok) {
        r->source = c.out.data;
        r->source_size = c.out.size;
        c.out.data = NULL;
        r->status = XXDECOMPILER_OK;
        if (opaque) (void)snprintf(r->diagnostic, sizeof(r->diagnostic), "%zu x86 instructions use opaque semantic placeholders", opaque);
    }
    xdc_buffer_free(&c.out);
    free(c.ins);
    return r->status;
}
size_t xxdecompiler_x86_resolve_pic(uint8_t *code, const uint8_t *valid, size_t size, uint64_t address)
{
    size_t replaced = 0;
    for (size_t at = 0; code && at + 6 <= size; at++) {
        bool readable = true;
        unsigned reg;
        if (code[at] != 0xe8) continue;
        for (size_t i = 0; valid && i < 6; i++) readable = readable && valid[at + i];
        if (!readable) continue;
        const uint32_t away = code[at + 1] | (uint32_t)code[at + 2] << 8 | (uint32_t)code[at + 3] << 16 | (uint32_t)code[at + 4] << 24;
        const uint32_t next = (uint32_t)address + (uint32_t)at + 5;
        const size_t target = (size_t)(uint32_t)(next + away - (uint32_t)address);
        if (!away && code[at + 5] >= 0x58 && code[at + 5] <= 0x5f && code[at + 5] != 0x5c) {
            reg = code[at + 5] - 0x58u;
            code[at + 5] = 0x90;
        } else if (target < size && size - target >= 4 && code[target] == 0x8b && (code[target + 1] & 0xc7) == 0x04 && code[target + 2] == 0x24 && code[target + 3] == 0xc3 &&
                   (!valid || (valid[target] && valid[target + 1] && valid[target + 2] && valid[target + 3]))) {
            reg = code[target + 1] >> 3 & 7u;
            if (reg == 4) continue;
        } else continue;
        code[at] = (uint8_t)(0xb8u + reg);
        for (unsigned i = 0; i < 4; i++) code[at + 1 + i] = (uint8_t)(next >> 8 * i);
        replaced++;
        at += 4;
    }
    return replaced;
}
