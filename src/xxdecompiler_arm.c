/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <cdisasm/cdisasm_arm.h>
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* This lowering describes architectural state. Helpers name operations whose
 * memory, flag, and interworking semantics cannot be expressed as plain C.
 * Unsupported instructions fail the entire method, including unreachable ones. */
typedef struct xa_arm {
    const xxdecompiler_method *m;
    const xxdecompiler_options *o;
    xxdecompiler_result *r;
    cdisasm_arm_instruction *ins;
    uint32_t *map;
    unsigned char *leaders;
    size_t count;
    uint32_t pc;
    unsigned mode;
    bool listing;
    xdc_buffer out;
} xa_arm;

static bool aa_error(xa_arm *c, xxdecompiler_status status, const char *text)
{
    xdc_fail(c->r, status, c->pc, "%s", text);
    return false;
}

static bool aa_decode(xa_arm *c)
{
    size_t offset = 0, capacity = 0, i, blocks = 0;
    cdisasm_arm_mode mode = c->mode == 64 ? CDISASM_ARM_MODE_A64 : c->mode == 16 ? CDISASM_ARM_MODE_T32 : CDISASM_ARM_MODE_A32;
    if (c->m->code_size > 16u * 1024u * 1024u) return aa_error(c, XXDECOMPILER_LIMIT_REACHED, "ARM code size limit exceeded");
    c->map = (uint32_t *)malloc((c->m->code_size + 1) * sizeof(*c->map));
    if (!c->map) return aa_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate ARM instruction map");
    for (i = 0; i <= c->m->code_size; ++i) c->map[i] = UINT32_MAX;
    while (offset < c->m->code_size) {
        cdisasm_arm_instruction d;
        uint32_t size;
        c->pc = (uint32_t)offset;
        if (c->count == c->o->max_instructions) return aa_error(c, XXDECOMPILER_LIMIT_REACHED, "ARM instruction limit exceeded");
        memset(&d, 0, sizeof(d));
        size = cdisasm_arm_decode(CDISASM_ARM_CPU_ANY, mode, c->m->code + offset, c->m->code_size - offset, offset, NULL, &d);
        if (!size || size > c->m->code_size - offset)
            return aa_error(c, d.last_error_id == CDISASM_STATUS_UNSUPPORTED_INSTRUCTION ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_INVALID_IMAGE,
                            "invalid, truncated, or unsupported ARM instruction");
        if (d.instruction_flags & (CDISASM_ARM_INSTRUCTION_FLAG_ILLEGAL | CDISASM_ARM_INSTRUCTION_FLAG_OPERANDS_OPAQUE))
            return aa_error(c, XXDECOMPILER_INVALID_IMAGE, "illegal ARM instruction");
        if (c->count == capacity) {
            size_t next = capacity ? capacity * 2 : 64;
            cdisasm_arm_instruction *list;
            if (next > c->o->max_instructions) next = c->o->max_instructions;
            list = (cdisasm_arm_instruction *)realloc(c->ins, next * sizeof(*list));
            if (!list) return aa_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate ARM instructions");
            c->ins = list;
            capacity = next;
        }
        c->map[offset] = (uint32_t)c->count;
        c->ins[c->count++] = d;
        offset += size;
    }
    c->leaders = (unsigned char *)calloc(c->count ? c->count : 1, 1);
    if (!c->leaders) return aa_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate ARM block map");
    if (c->count) c->leaders[0] = 1;
    for (i = 0; i < c->count; ++i) {
        const cdisasm_arm_instruction *d = c->ins + i;
        c->pc = (uint32_t)d->address;
        if (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) {
            if (i + 1 < c->count) c->leaders[i + 1] = 1;
            if ((d->opcode_groups & CDISASM_GROUP_RELATIVE_BRANCH) && d->branch_target < c->m->code_size) {
                if (c->map[(size_t)d->branch_target] == UINT32_MAX) return aa_error(c, XXDECOMPILER_INVALID_IMAGE, "ARM branch target is not an instruction boundary");
                c->leaders[c->map[(size_t)d->branch_target]] = 1;
            }
        }
    }
    for (i = 0; i < c->count; ++i) {
        if (c->leaders[i] && ++blocks > c->o->max_blocks) return aa_error(c, XXDECOMPILER_LIMIT_REACHED, "ARM block limit exceeded");
    }
    return true;
}

static unsigned aa_width(cdisasm_arm_reg_id reg)
{
    return (reg >= CDISASM_ARM_REG_X0 && reg <= CDISASM_ARM_REG_XZR) ? 64 : 32;
}

static bool aa_reg(xa_arm *c, cdisasm_arm_reg_id reg)
{
    if (reg >= CDISASM_ARM_REG_R0 && reg <= CDISASM_ARM_REG_R14) return xdc_printf(&c->out, "cpu->r[%u]", (unsigned)(reg - CDISASM_ARM_REG_R0));
    if (reg == CDISASM_ARM_REG_PC) return xdc_printf(&c->out, "UINT32_C(0x%x)", c->pc + (c->mode == 16 ? 4u : 8u));
    if (reg >= CDISASM_ARM_REG_W0 && reg <= CDISASM_ARM_REG_W30) return xdc_printf(&c->out, "(uint32_t)cpu->x[%u]", (unsigned)(reg - CDISASM_ARM_REG_W0));
    if (reg >= CDISASM_ARM_REG_X0 && reg <= CDISASM_ARM_REG_X30) return xdc_printf(&c->out, "cpu->x[%u]", (unsigned)(reg - CDISASM_ARM_REG_X0));
    if (reg == CDISASM_ARM_REG_WSP) return xdc_append(&c->out, "(uint32_t)cpu->sp");
    if (reg == CDISASM_ARM_REG_SP) return xdc_append(&c->out, "cpu->sp");
    if (reg == CDISASM_ARM_REG_WZR || reg == CDISASM_ARM_REG_XZR) return xdc_append(&c->out, "0");
    return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM register");
}

static bool aa_write(xa_arm *c, cdisasm_arm_reg_id reg, const char *value)
{
    if (reg == CDISASM_ARM_REG_PC) return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM program-counter write");
    if (reg == CDISASM_ARM_REG_WZR || reg == CDISASM_ARM_REG_XZR) return xdc_printf(&c->out, "        (void)(%s);\n", value);
    xdc_append(&c->out, "        ");
    if (reg >= CDISASM_ARM_REG_W0 && reg <= CDISASM_ARM_REG_W30) xdc_printf(&c->out, "cpu->x[%u]", (unsigned)(reg - CDISASM_ARM_REG_W0));
    else if (reg == CDISASM_ARM_REG_WSP) xdc_append(&c->out, "cpu->sp");
    else if (!aa_reg(c, reg)) return false;
    return xdc_printf(&c->out, " = (uint%u_t)(%s);\n", aa_width(reg), value);
}

static bool aa_value(xa_arm *c, const cdisasm_arm_operand *p, unsigned width)
{
    bool transform = p->type == CDISASM_OPERAND_REGISTER && (p->shift_type || p->extend_type);
    if (transform) xdc_append(&c->out, "arm_shift_extend(");
    if (p->type == CDISASM_OPERAND_REGISTER) {
        if (!aa_reg(c, p->reg)) return false;
    } else if (p->type == CDISASM_OPERAND_IMMEDIATE) {
        /* The decoder has already expanded/rotated/shifted immediates. */
        xdc_printf(&c->out, "UINT64_C(0x%" PRIx64 ")", p->imm);
    } else return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM scalar operand");
    if (transform) {
        if (p->shift_type > CDISASM_ARM_SHIFT_RRX || p->extend_type > CDISASM_ARM_EXTEND_SXTX)
            return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM shift or extension");
        xdc_printf(&c->out, ", %u, %u, %u, %u, cpu->c, &carry)", p->shift_type, p->shift_amount, p->extend_type, width);
    }
    return c->out.status == XXDECOMPILER_OK;
}

static bool aa_set_value(xa_arm *c, const char *name, const cdisasm_arm_operand *p, unsigned width)
{
    xdc_printf(&c->out, "        %s = ", name);
    if (!aa_value(c, p, width)) return false;
    xdc_append(&c->out, ";\n");
    if (c->mode != 64 && p->type == CDISASM_OPERAND_IMMEDIATE && p->shift_type == CDISASM_ARM_SHIFT_ROR && p->shift_amount)
        xdc_printf(&c->out, "        carry = (unsigned)((%s >> 31) & 1);\n", name);
    return true;
}

static size_t aa_find(const xa_arm *c, uint64_t target)
{
    size_t lo = 0, hi = c->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (c->ins[mid].address < target) lo = mid + 1;
        else hi = mid;
    }
    return lo < c->count && c->ins[lo].address == target ? lo : SIZE_MAX;
}
static bool aa_interior(const xa_arm *c, uint64_t target)
{
    size_t lo = 0, hi = c->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (c->ins[mid].address <= target) lo = mid + 1;
        else hi = mid;
    }
    return lo && target > c->ins[lo - 1].address && target - c->ins[lo - 1].address < c->ins[lo - 1].opcode_size;
}
static bool aa_target(xa_arm *c, uint64_t target)
{
    if (c->listing ? aa_find(c, target) != SIZE_MAX : target < c->m->code_size) return xdc_printf(&c->out, "        goto L_%08" PRIx64 ";\n", target);
    return xdc_printf(&c->out, "        arm_tail_branch(cpu, UINT64_C(0x%" PRIx64 "), %u);\n        return;\n", target, c->mode);
}

static bool aa_branch(xa_arm *c, const cdisasm_arm_instruction *d)
{
    const cdisasm_arm_operand *p = d->operand;
    bool call = d->name_id == CDISASM_ARM_NAME_BL || d->name_id == CDISASM_ARM_NAME_BLX || d->name_id == CDISASM_ARM_NAME_BLR;
    bool ret = d->name_id == CDISASM_ARM_NAME_RET || (d->opcode_groups & CDISASM_GROUP_RETURN) != 0;
    if (d->name_id == CDISASM_ARM_NAME_CBZ || d->name_id == CDISASM_ARM_NAME_CBNZ || d->name_id == CDISASM_ARM_NAME_TBZ || d->name_id == CDISASM_ARM_NAME_TBNZ) {
        if (d->operand_count < 2 || !aa_set_value(c, "a", p, aa_width(p->reg))) return false;
        if (d->name_id == CDISASM_ARM_NAME_TBZ || d->name_id == CDISASM_ARM_NAME_TBNZ) {
            if (d->operand_count != 3 || p[1].type != CDISASM_OPERAND_IMMEDIATE || p[1].imm >= aa_width(p->reg))
                return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM bit-test branch operands");
            xdc_printf(&c->out, "        if (((a >> %u) & 1) %s 0) {\n", (unsigned)p[1].imm, d->name_id == CDISASM_ARM_NAME_TBZ ? "==" : "!=");
        } else xdc_printf(&c->out, "        if (a %s 0) {\n", d->name_id == CDISASM_ARM_NAME_CBZ ? "==" : "!=");
        if (!aa_target(c, d->branch_target)) return false;
        return xdc_append(&c->out, "        }\n");
    }
    if (d->name_id == CDISASM_ARM_NAME_B) return aa_target(c, d->branch_target);
    if (d->operand_count != 1 || !aa_set_value(c, "a", p, c->mode == 64 ? 64 : 32)) return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM branch operands");
    if (call) {
        if (c->listing && p->type == CDISASM_OPERAND_IMMEDIATE && !xdc_call_annotation(&c->out, c->o, d->branch_target, false)) return false;
        uint64_t next = d->address + d->opcode_size;
        if (c->mode == 16) next |= 1;
        xdc_printf(&c->out, "        %s = UINT64_C(0x%" PRIx64 ");\n", c->mode == 64 ? "cpu->x[30]" : "cpu->r[14]", next);
        return xdc_printf(&c->out, "        arm_call(cpu, a, %u, %s);\n", c->mode, d->name_id == CDISASM_ARM_NAME_BLX ? "1" : "0");
    }
    xdc_printf(&c->out, "        %s(cpu, a, %u);\n        return;\n", ret ? "arm_return" : "arm_tail_branch", c->mode);
    return true;
}

static bool aa_memory(xa_arm *c, const cdisasm_arm_instruction *d, bool load, bool pair)
{
    const cdisasm_arm_operand *p = d->operand;
    const cdisasm_arm_operand *mem = p + (pair ? 2 : 1);
    unsigned width, i, n = pair ? 2 : 1;
    bool wb = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_WRITEBACK) != 0;
    if (d->operand_count != (pair ? 3 : 2) || mem->type != CDISASM_OPERAND_MEMORY || (mem->size != 1 && mem->size != 2 && mem->size != 4 && mem->size != 8))
        return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM memory operands");
    width = c->mode == 64 ? 64 : 32;
    for (i = 0; i < n; ++i) {
        if (p[i].type != CDISASM_OPERAND_REGISTER || (wb && p[i].reg == mem->base_reg))
            return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported overlapping ARM writeback");
    }
    xdc_append(&c->out, "        address = ");
    if (mem->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) xdc_printf(&c->out, "UINT64_C(0x%" PRIx64 ")", mem->address);
    else if (!aa_reg(c, mem->base_reg)) return false;
    xdc_append(&c->out, ";\n        b = ");
    if (mem->index_reg) {
        cdisasm_arm_operand index = *mem;
        index.type = CDISASM_OPERAND_REGISTER;
        index.reg = mem->index_reg;
        if ((mem->flags & CDISASM_OPERAND_FLAG_SIGNED) && c->mode != 64) xdc_append(&c->out, "0 - ");
        if (!aa_value(c, &index, width)) return false;
    } else xdc_printf(&c->out, "UINT64_C(0x%" PRIx64 ")", mem->imm);
    xdc_append(&c->out, ";\n");
    if (!(d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_POST_INDEX) && !(mem->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS))
        xdc_printf(&c->out, "        address = (uint%u_t)(address + b);\n", width);
    if (load) {
        /* Save values before writeback so a base or paired destination never
         * changes the address used by the remaining transfer. */
        for (i = 0; i < n; ++i) {
            xdc_printf(&c->out, "        %s = arm_load%u_le(cpu, (uint%u_t)(address + %u));\n", i ? "a" : "value", mem->size * 8u, width, i * mem->size);
        }
    } else {
        for (i = 0; i < n; ++i) {
            xdc_printf(&c->out, "        arm_store%u_le(cpu, (uint%u_t)(address + %u), ", mem->size * 8u, width, i * mem->size);
            if (!aa_reg(c, p[i].reg)) return false;
            xdc_append(&c->out, ");\n");
        }
    }
    if (wb) {
        if (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_POST_INDEX) xdc_append(&c->out, "        address += b;\n");
        if (!aa_write(c, mem->base_reg, "address")) return false;
    }
    if (load) {
        for (i = 0; i < n; ++i) {
            if (p[i].reg == CDISASM_ARM_REG_PC) {
                xdc_append(&c->out, "        arm_tail_branch(cpu, value, ");
                xdc_printf(&c->out, "%u);\n        return;\n", c->mode);
            } else if (!aa_write(c, p[i].reg, i ? "a" : "value")) return false;
        }
    }
    return true;
}

static bool aa_stack(xa_arm *c, const cdisasm_arm_instruction *d)
{
    unsigned i, count = 0, index = 0;
    uint16_t list;
    bool pop = d->name_id == CDISASM_ARM_NAME_POP;
    if (c->mode == 64 || d->operand_count != 1 || d->operand[0].type != CDISASM_ARM_OPERAND_REGISTER_LIST)
        return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM stack operands");
    list = d->operand[0].register_list;
    if (!list || (list & (1u << 13)) || (!pop && (list & (1u << 15)))) return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM stack register list");
    for (i = 0; i < 16; ++i)
        if (list & (1u << i)) ++count;
    if (!pop) xdc_printf(&c->out, "        cpu->r[13] -= %u;\n", count * 4);
    xdc_append(&c->out, "        address = cpu->r[13];\n");
    for (i = 0; i < 16; ++i) {
        if (!(list & (1u << i))) continue;
        if (pop) {
            if (i == 15) xdc_printf(&c->out, "        value = arm_load32_le(cpu, (uint32_t)(address + %u));\n", index * 4);
            else xdc_printf(&c->out, "        cpu->r[%u] = arm_load32_le(cpu, (uint32_t)(address + %u));\n", i, index * 4);
        } else xdc_printf(&c->out, "        arm_store32_le(cpu, (uint32_t)(address + %u), cpu->r[%u]);\n", index * 4, i);
        ++index;
    }
    if (pop) xdc_printf(&c->out, "        cpu->r[13] += %u;\n", count * 4);
    if (pop && (list & (1u << 15))) xdc_printf(&c->out, "        arm_return(cpu, value, %u);\n        return;\n", c->mode);
    return true;
}

static bool aa_alu(xa_arm *c, const cdisasm_arm_instruction *d)
{
    const cdisasm_arm_operand *p = d->operand;
    unsigned width = p[0].type == CDISASM_OPERAND_REGISTER ? aa_width(p[0].reg) : 32;
    bool test = false, unary = false, flags = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_SETS_FLAGS) != 0;
    unsigned shift = 0;
    const char *op = NULL, *flagop = NULL;
    switch (d->name_id) {
        case CDISASM_ARM_NAME_MOV:
        case CDISASM_ARM_NAME_MOVS:
        case CDISASM_ARM_NAME_MOVZ:
        case CDISASM_ARM_NAME_MOVW:
            unary = true;
            op = "b";
            break;
        case CDISASM_ARM_NAME_MVN:
        case CDISASM_ARM_NAME_MVNS:
        case CDISASM_ARM_NAME_MOVN:
            unary = true;
            op = "~b";
            break;
        case CDISASM_ARM_NAME_MOVK:
            unary = true;
            op = "movk";
            break;
        case CDISASM_ARM_NAME_MOVT:
            unary = true;
            op = "movt";
            break;
        case CDISASM_ARM_NAME_NEG:
        case CDISASM_ARM_NAME_NEGS:
            unary = true;
            op = "0 - b";
            flagop = "sub";
            break;
        case CDISASM_ARM_NAME_ADR:
        case CDISASM_ARM_NAME_ADRP:
            unary = true;
            op = "b";
            break;
        case CDISASM_ARM_NAME_ADD:
        case CDISASM_ARM_NAME_ADDS:
            op = "a + b";
            flagop = "add";
            break;
        case CDISASM_ARM_NAME_SUB:
        case CDISASM_ARM_NAME_SUBS:
            op = "a - b";
            flagop = "sub";
            break;
        case CDISASM_ARM_NAME_ADC:
        case CDISASM_ARM_NAME_ADCS:
            op = "a + b + cpu->c";
            flagop = "adc";
            break;
        case CDISASM_ARM_NAME_SBC:
        case CDISASM_ARM_NAME_SBCS:
            op = "a - b - (1 - cpu->c)";
            flagop = "sbc";
            break;
        case CDISASM_ARM_NAME_RSB:
        case CDISASM_ARM_NAME_RSBS:
            op = "b - a";
            flagop = "rsb";
            break;
        case CDISASM_ARM_NAME_AND:
        case CDISASM_ARM_NAME_ANDS: op = "a & b"; break;
        case CDISASM_ARM_NAME_ORR:
        case CDISASM_ARM_NAME_ORRS: op = "a | b"; break;
        case CDISASM_ARM_NAME_EOR:
        case CDISASM_ARM_NAME_EORS: op = "a ^ b"; break;
        case CDISASM_ARM_NAME_BIC:
        case CDISASM_ARM_NAME_BICS: op = "a & ~b"; break;
        case CDISASM_ARM_NAME_MUL: op = "a * b"; break;
        case CDISASM_ARM_NAME_LSL:
        case CDISASM_ARM_NAME_LSLS:
            shift = CDISASM_ARM_SHIFT_LSL;
            op = "shift";
            break;
        case CDISASM_ARM_NAME_LSR:
        case CDISASM_ARM_NAME_LSRS:
            shift = CDISASM_ARM_SHIFT_LSR;
            op = "shift";
            break;
        case CDISASM_ARM_NAME_ASR:
        case CDISASM_ARM_NAME_ASRS:
            shift = CDISASM_ARM_SHIFT_ASR;
            op = "shift";
            break;
        case CDISASM_ARM_NAME_ROR:
        case CDISASM_ARM_NAME_RORS:
            shift = CDISASM_ARM_SHIFT_ROR;
            op = "shift";
            break;
        case CDISASM_ARM_NAME_CMP:
            test = flags = true;
            op = "a - b";
            flagop = "sub";
            break;
        case CDISASM_ARM_NAME_CMN:
            test = flags = true;
            op = "a + b";
            flagop = "add";
            break;
        case CDISASM_ARM_NAME_TST:
            test = flags = true;
            op = "a & b";
            break;
        case CDISASM_ARM_NAME_TEQ:
            test = flags = true;
            op = "a ^ b";
            break;
        default: return aa_error(c, XXDECOMPILER_UNSUPPORTED, "ARM opcode semantics are not supported");
    }
    if ((unary || test) ? d->operand_count != 2 : (d->operand_count != 2 && d->operand_count != 3))
        return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM ALU operand layout");
    if (p[0].type != CDISASM_OPERAND_REGISTER) return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM destination");
    if (!unary && !aa_set_value(c, "a", test || d->operand_count == 2 ? p : p + 1, width)) return false;
    if (!aa_set_value(c, "b", p + d->operand_count - 1, width)) return false;
    if (shift) {
        bool register_amount = p[d->operand_count - 1].type == CDISASM_OPERAND_REGISTER;
        xdc_printf(&c->out, "        value = arm_shift_extend(a, %u, (unsigned)b%s, 0, %u, cpu->c, &carry);\n", shift,
                   register_amount ? (c->mode == 64 ? (width == 64 ? " & 63" : " & 31") : " & 255") : "", width);
    } else if (strcmp(op, "movt") == 0) {
        xdc_append(&c->out, "        value = (");
        if (!aa_reg(c, p[0].reg)) return false;
        xdc_append(&c->out, " & UINT32_C(0xffff)) | (b << 16);\n");
    } else if (strcmp(op, "movk") == 0) {
        unsigned halfword_shift = p[1].shift_amount;
        if (p[1].type != CDISASM_OPERAND_IMMEDIATE || halfword_shift >= width || halfword_shift % 16)
            return aa_error(c, XXDECOMPILER_UNSUPPORTED, "unsupported ARM MOVK immediate");
        xdc_append(&c->out, "        value = (");
        if (!aa_reg(c, p[0].reg)) return false;
        xdc_printf(&c->out, " & ~UINT64_C(0x%" PRIx64 ")) | b;\n", UINT64_C(0xffff) << halfword_shift);
    } else xdc_printf(&c->out, "        value = (uint%u_t)(%s);\n", width, op);
    if (p[0].reg == CDISASM_ARM_REG_PC && !test) {
        if (flags) return aa_error(c, XXDECOMPILER_UNSUPPORTED, "ARM exception-return flag restoration is unsupported");
        xdc_printf(&c->out, "        %s(cpu, value, %u);\n        return;\n", d->opcode_groups & CDISASM_GROUP_RETURN ? "arm_return" : "arm_tail_branch", c->mode);
    } else if (!test && !aa_write(c, p[0].reg, "value")) return false;
    if (flags) {
        if (flagop) xdc_printf(&c->out, "        arm_flags_%s(cpu, a, b, value, %u);\n", flagop, width);
        else xdc_printf(&c->out, "        arm_flags_logic(cpu, value, %u, carry, %u);\n", width, c->mode);
    }
    return true;
}

static bool aa_variable_names(xa_arm *c, const cdisasm_arm_instruction *d)
{
    if (!c->o->local_name && !c->o->global_name) return true;
    for (unsigned i = 0; i < d->operand_count; ++i) {
        const cdisasm_arm_operand *p = d->operand + i;
        if (p->type != CDISASM_OPERAND_MEMORY || p->index_reg) continue;
        const char *base = NULL;
        switch (p->base_reg) {
            case CDISASM_ARM_REG_SP: case CDISASM_ARM_REG_R13: base = "sp"; break;
            case CDISASM_ARM_REG_R7: base = "r7"; break;
            case CDISASM_ARM_REG_R11: base = "r11"; break;
            case CDISASM_ARM_REG_X29: base = "x29"; break;
            default: if (!(p->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS)) continue;
        }
        int64_t delta = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_POST_INDEX) ? 0 : (int64_t)p->imm;
        if (!xdc_variable_annotation(&c->out, c->o, c->ins[0].address, d->address, base, delta, p->address)) return false;
    }
    return true;
}

static bool aa_emit(xa_arm *c, const cdisasm_arm_instruction *d)
{
    switch (d->name_id) {
        case CDISASM_ARM_NAME_NOP: return xdc_append(&c->out, "        /* nop */\n");
        case CDISASM_ARM_NAME_B:
        case CDISASM_ARM_NAME_BL:
        case CDISASM_ARM_NAME_BLX:
        case CDISASM_ARM_NAME_BLR:
        case CDISASM_ARM_NAME_BR:
        case CDISASM_ARM_NAME_BX:
        case CDISASM_ARM_NAME_RET:
        case CDISASM_ARM_NAME_CBZ:
        case CDISASM_ARM_NAME_CBNZ:
        case CDISASM_ARM_NAME_TBZ:
        case CDISASM_ARM_NAME_TBNZ: return aa_branch(c, d);
        case CDISASM_ARM_NAME_LDR:
        case CDISASM_ARM_NAME_LDRB:
        case CDISASM_ARM_NAME_LDRH:
        case CDISASM_ARM_NAME_LDUR:
        case CDISASM_ARM_NAME_LDURB:
        case CDISASM_ARM_NAME_LDURH: return aa_memory(c, d, true, false);
        case CDISASM_ARM_NAME_STR:
        case CDISASM_ARM_NAME_STRB:
        case CDISASM_ARM_NAME_STRH:
        case CDISASM_ARM_NAME_STUR:
        case CDISASM_ARM_NAME_STURB:
        case CDISASM_ARM_NAME_STURH: return aa_memory(c, d, false, false);
        case CDISASM_ARM_NAME_LDP: return aa_memory(c, d, true, true);
        case CDISASM_ARM_NAME_STP: return aa_memory(c, d, false, true);
        case CDISASM_ARM_NAME_PUSH:
        case CDISASM_ARM_NAME_POP: return aa_stack(c, d);
        default: return aa_alu(c, d);
    }
}

static bool aa_declaration(xa_arm *c)
{
    char *name = xdc_identifier(c->m->name, XXDECOMPILER_C);
    unsigned width;
    const char *flags[] = {"add", "sub", "adc", "sbc", "rsb"};
    size_t i;
    if (!name) return aa_error(c, XXDECOMPILER_OUT_OF_MEMORY, "cannot allocate ARM method name");
    xdc_append(&c->out, "#include <stdint.h>\n");
    xdc_append(&c->out, c->listing ? "/* Architectural pseudo-C. Addresses are original guest virtual addresses.\n"
                                   : "/* Architectural pseudo-C. Addresses are relative to the supplied code.\n");
    xdc_append(&c->out,
               " * arm_* intrinsics model guest memory, NZCV, and control transfer;\n"
               " * they do not dereference host addresses. Conditions use ARM encodings.\n"
               " * Shift IDs: 0 none, 1 LSL, 2 LSR, 3 ASR, 4 ROR, 5 RRX; extension\n"
               " * IDs: 0 none, 1..4 UXTB/H/W/X, 5..8 SXTB/H/W/X. The shift helper\n"
               " * returns the shifted/extended value and shifter carry via its pointer.\n"
               " * Arithmetic flag helpers preserve old C until calculating NZCV; logic\n"
               " * updates NZC and preserves V in A32/T32, clears C/V in A64.\n"
               " * Calls return to the following instruction; tail branches and return\n"
               " * intrinsics leave this code region and preserve ARM interworking. */\n"
               "typedef struct arm_state { uint32_t r[16]; uint64_t x[31], sp; unsigned n, z, c, v; } arm_state;\n"
               "extern unsigned arm_condition(const arm_state *, unsigned);\n"
               "extern uint64_t arm_shift_extend(uint64_t, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned *);\n"
               "extern void arm_flags_logic(arm_state *, uint64_t, unsigned, unsigned, unsigned);\n"
               "extern void arm_call(arm_state *, uint64_t, unsigned, unsigned);\n"
               "extern void arm_tail_branch(arm_state *, uint64_t, unsigned);\n"
               "extern void arm_return(arm_state *, uint64_t, unsigned);\n");
    for (i = 0; i < sizeof(flags) / sizeof(flags[0]); ++i)
        xdc_printf(&c->out, "extern void arm_flags_%s(arm_state *, uint64_t, uint64_t, uint64_t, unsigned);\n", flags[i]);
    for (width = 8; width <= 64; width *= 2) {
        xdc_printf(&c->out, "extern uint%u_t arm_load%u_le(arm_state *, uint64_t);\n", width, width);
        xdc_printf(&c->out, "extern void arm_store%u_le(arm_state *, uint64_t, uint%u_t);\n", width, width);
    }
    xdc_printf(&c->out, "\nvoid %s(arm_state *cpu) {\n", name);
    free(name);
    return c->out.status == XXDECOMPILER_OK;
}

xxdecompiler_status xdc_decompile_arm(const xxdecompiler_method *m, const xxdecompiler_options *o, xxdecompiler_result *r)
{
    xa_arm c;
    size_t i;
    bool ok;
    memset(&c, 0, sizeof(c));
    c.m = m;
    c.o = o;
    c.r = r;
    c.mode = m->mode ? m->mode : 32;
    if (c.mode != 16 && c.mode != 32 && c.mode != 64) return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "ARM modes are 16 (Thumb), 32 (A32), and 64 (A64), little endian");
    xdc_buffer_init(&c.out, o->max_output_bytes);
    ok = aa_decode(&c) && aa_declaration(&c);
    for (i = 0; ok && i < c.count; ++i) {
        const cdisasm_arm_instruction *d = c.ins + i;
        c.pc = (uint32_t)d->address;
        if (c.leaders[i]) xdc_printf(&c.out, "L_%08x:;\n", c.pc);
        xdc_printf(&c.out, "    /* 0x%08x: opcode 0x%08x */\n", c.pc, d->raw_instruction);
        if (d->condition < CDISASM_ARM_CONDITION_AL) xdc_printf(&c.out, "    if (arm_condition(cpu, %u)) {\n", d->condition);
        else xdc_append(&c.out, "    {\n");
        xdc_append(&c.out, "        uint64_t a = 0, b = 0, value = 0, address = 0;\n        unsigned carry = cpu->c;\n");
        ok = aa_variable_names(&c, d) && aa_emit(&c, d);
        xdc_append(&c.out, "    }\n");
        if (c.out.status != XXDECOMPILER_OK) ok = false;
    }
    if (ok) xdc_printf(&c.out, "    arm_tail_branch(cpu, UINT64_C(0x%zx), %u); /* fall through */\n}\n", m->code_size, c.mode);
    if (c.out.status != XXDECOMPILER_OK) xdc_fail(r, c.out.status, c.pc, "ARM source output limit or allocation failure");
    else if (!ok && r->status == XXDECOMPILER_OK) xdc_fail(r, XXDECOMPILER_UNSUPPORTED, c.pc, "unsupported ARM operand layout");
    if (ok && c.out.status == XXDECOMPILER_OK) {
        r->source = c.out.data;
        r->source_size = c.out.size;
        r->status = XXDECOMPILER_OK;
        c.out.data = NULL;
    }
    xdc_buffer_free(&c.out);
    free(c.ins);
    free(c.map);
    free(c.leaders);
    return r->status;
}

xxdecompiler_status xdc_decompile_arm_listing(const xxdecompiler_method *m, const xxdecompiler_native_instruction *listing, size_t count, const xxdecompiler_options *o,
                                              xxdecompiler_result *r)
{
    xa_arm c;
    size_t i, blocks = 0, opaque = 0, emitting = SIZE_MAX;
    bool ok = true;
    cdisasm_arm_mode mode;
    cdisasm_arm_decode_flags decode_flags;
    memset(&c, 0, sizeof(c));
    c.m = m;
    c.o = o;
    c.r = r;
    c.mode = m->mode ? m->mode : 32;
    c.listing = true;
    if (c.mode != 16 && c.mode != 32 && c.mode != 64) return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "ARM modes are 16 (Thumb), 32 (A32), and 64 (A64)");
    mode = c.mode == 64 ? CDISASM_ARM_MODE_A64 : c.mode == 16 ? CDISASM_ARM_MODE_T32 : CDISASM_ARM_MODE_A32;
    if (cdisasm_arm_cpu_decode_flag_mask(CDISASM_ARM_CPU_ANY, mode, &decode_flags) != CDISASM_STATUS_OK)
        return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "cannot select ARM decoder capabilities");
    (void)cdisasm_decode_flags_clear_bit(&decode_flags, CDISASM_ARM_DECODE_BIT_BIG_ENDIAN);
    (void)cdisasm_decode_flags_clear_bit(&decode_flags, CDISASM_ARM_DECODE_BIT_IN_IT_BLOCK);
    if (count > SIZE_MAX / sizeof(*c.ins)) return xdc_fail(r, XXDECOMPILER_LIMIT_REACHED, 0, "ARM listing size overflow");
    c.ins = (cdisasm_arm_instruction *)calloc(count, sizeof(*c.ins));
    c.leaders = (unsigned char *)calloc(count, 1);
    if (!c.ins || !c.leaders) {
        free(c.ins);
        free(c.leaders);
        return xdc_fail(r, XXDECOMPILER_OUT_OF_MEMORY, 0, "cannot allocate ARM listing");
    }
    c.count = count;
    xdc_buffer_init(&c.out, o->max_output_bytes);
    for (i = 0; ok && i < count; ++i) {
        cdisasm_arm_instruction *d = c.ins + i;
        uint32_t size;
        c.pc = (uint32_t)i;
        size = cdisasm_arm_decode(CDISASM_ARM_CPU_ANY, mode, listing[i].code, listing[i].code_size, listing[i].address, &decode_flags, d);
        if (!size || d->last_error_id || size != listing[i].code_size || d->opcode_size != size || (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_ILLEGAL))
            ok = aa_error(&c, XXDECOMPILER_INVALID_IMAGE, "invalid ARM listing instruction");
        c.leaders[i] = !i || (listing[i - 1].address + listing[i - 1].code_size != listing[i].address);
    }
    for (i = 0; ok && i < count; ++i) {
        const cdisasm_arm_instruction *d = c.ins + i;
        c.pc = (uint32_t)i;
        if (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) {
            if (i + 1 < count) c.leaders[i + 1] = 1;
            if (d->opcode_groups & CDISASM_GROUP_RELATIVE_BRANCH) {
                size_t idx = aa_find(&c, d->branch_target);
                if (idx != SIZE_MAX) c.leaders[idx] = 1;
                else if (aa_interior(&c, d->branch_target)) ok = aa_error(&c, XXDECOMPILER_INVALID_IMAGE, "ARM branch enters an instruction interior");
            }
        }
    }
    for (i = 0; ok && i < count; ++i) {
        c.pc = (uint32_t)i;
        if (c.leaders[i] && ++blocks > o->max_blocks) ok = aa_error(&c, XXDECOMPILER_LIMIT_REACHED, "ARM block limit exceeded");
    }
    if (ok)
        ok = xdc_append(&c.out,
                        "/* Original guest virtual addresses; sparse gaps leave this function.\n"
                        " * arm_unsupported takes original hex bytes and is an opaque semantic placeholder;\n"
                        " * it updates architectural state and returns only for instructions that continue. */\n") &&
             aa_declaration(&c);
    for (i = 0; ok && i < count; ++i) {
        const cdisasm_arm_instruction *d = c.ins + i;
        size_t saved, j;
        emitting = i;
        c.pc = (uint32_t)d->address;
        if (c.leaders[i]) xdc_printf(&c.out, "L_%08" PRIx64 ":;\n", d->address);
        xdc_printf(&c.out, "    /* 0x%" PRIx64 ": opcode 0x%08x */\n", d->address, d->raw_instruction);
        if (!(ok = aa_variable_names(&c, d))) break;
        saved = c.out.size;
        if (d->condition < CDISASM_ARM_CONDITION_AL) xdc_printf(&c.out, "    if (arm_condition(cpu, %u)) {\n", d->condition);
        else xdc_append(&c.out, "    {\n");
        xdc_append(&c.out, "        uint64_t a = 0, b = 0, value = 0, address = 0;\n        unsigned carry = cpu->c;\n");
        if (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_OPERANDS_OPAQUE) ok = aa_error(&c, XXDECOMPILER_UNSUPPORTED, "opaque ARM operands");
        else ok = aa_emit(&c, d);
        xdc_append(&c.out, "    }\n");
        if (!ok && c.out.status == XXDECOMPILER_OK && r->status == XXDECOMPILER_UNSUPPORTED) {
            c.out.size = saved;
            c.out.data[saved] = 0;
            r->status = XXDECOMPILER_OK;
            r->diagnostic[0] = 0;
            ++opaque;
            ok = xdc_printf(&c.out, "    arm_unsupported(cpu, UINT64_C(0x%" PRIx64 "), \"", d->address);
            for (j = 0; ok && j < listing[i].code_size; ++j) ok = xdc_printf(&c.out, "%02x", listing[i].code[j]);
            if (ok) ok = xdc_printf(&c.out, "\", %zu, %u);\n", listing[i].code_size, c.mode);
        }
        if (ok && (i + 1 == count || d->address + d->opcode_size != listing[i + 1].address))
            ok = xdc_printf(&c.out, "    arm_tail_branch(cpu, UINT64_C(0x%" PRIx64 "), %u); /* missing fallthrough */\n    return;\n", d->address + d->opcode_size,
                            c.mode);
        if (c.out.status != XXDECOMPILER_OK) ok = false;
    }
    if (ok) ok = xdc_append(&c.out, "}\n");
    if (!ok && r->status == XXDECOMPILER_OK) xdc_fail(r, c.out.status ? c.out.status : XXDECOMPILER_UNSUPPORTED, (uint32_t)i, "cannot emit ARM listing");
    if (ok) {
        r->source = c.out.data;
        r->source_size = c.out.size;
        c.out.data = NULL;
        r->status = XXDECOMPILER_OK;
        if (opaque) (void)snprintf(r->diagnostic, sizeof(r->diagnostic), "%zu ARM instructions use opaque semantic placeholders", opaque);
    }
    if (!ok && emitting != SIZE_MAX) r->byte_offset = (uint32_t)emitting;
    xdc_buffer_free(&c.out);
    free(c.ins);
    free(c.leaders);
    return r->status;
}
