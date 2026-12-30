/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_arm32.h"
#include "xxdecompiler_internal.h"
#include <cdisasm/cdisasm_arm.h>
#include <cdisasm/cdisasm_format.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct a32_instruction {
    cdisasm_arm_instruction decoded;
    uint32_t block, body;
    unsigned char it, condition;
} a32_instruction;
typedef struct a32_lifter {
    const xdc_arm32_input *input;
    xdc_ir_graph *g;
    xxdecompiler_result *result;
    a32_instruction *instructions, *current;
    size_t count, capacity;
    uint32_t *map;
    unsigned char *occupied;
    uint32_t sequence;
} a32_lifter;
static xdc_ir_type a32_type(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static xdc_ir_type a32_memory_type(void)
{
    return (xdc_ir_type){0, XDC_IR_MEMORY, false, 0, false};
}
static bool a32_type_valid(xdc_ir_type t, bool allow_void)
{
    return (t.kind == XDC_IR_INTEGER || t.kind == XDC_IR_POINTER) && t.bits <= 32 && (t.bits || allow_void) && (t.kind != XDC_IR_POINTER || t.bits == 32) &&
           t.pointee_bits <= 64;
}
static bool a32_error(a32_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint32_t address)
{
    xdc_fail(l->result, status, address - l->input->address, "ARM32: %s", message);
    if (l->result) {
        xxdecompiler_diagnostic_detail *detail = &l->result->detail;
        snprintf(detail->phase, sizeof(detail->phase), "arm32-lifting");
        snprintf(detail->category, sizeof(detail->category), "%s", category);
        if (address >= l->input->address && (uint64_t)address - l->input->address < l->input->code_size) {
            detail->has_instruction = true;
            detail->instruction_address = address;
            if (l->current && l->current->decoded.address == address) {
                detail->has_opcode = true;
                detail->opcode_id = l->current->decoded.name_id;
                cdisasm_arm_format(&l->current->decoded, 0, detail->opcode, sizeof(detail->opcode));
            }
        }
    }
    return false;
}
static xdc_ir_origin a32_origin(a32_lifter *l, unsigned operand)
{
    return (xdc_ir_origin){l->current ? l->current->decoded.address : l->input->address, l->sequence++, (uint16_t)operand};
}
static xdc_ir_id a32_make(a32_lifter *l, xdc_ir_op op, unsigned width, const xdc_ir_id *args, size_t count, uint64_t immediate)
{
    return xdc_ir_make(l->g, op, a32_type(width), args, count, immediate, a32_origin(l, 0));
}
static xdc_ir_id a32_constant(a32_lifter *l, unsigned bits, uint64_t value)
{
    return xdc_ir_constant(l->g, bits, value);
}
static xdc_ir_id a32_binary(a32_lifter *l, xdc_ir_op op, unsigned width, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id args[] = {a, b};
    return a32_make(l, op, width, args, 2, 0);
}
static xdc_ir_id a32_not(a32_lifter *l, xdc_ir_id a)
{
    return a32_binary(l, XDC_IR_XOR, 1, a, a32_constant(l, 1, 1));
}
static xdc_ir_id a32_select(a32_lifter *l, unsigned width, xdc_ir_id condition, xdc_ir_id yes, xdc_ir_id no)
{
    xdc_ir_id args[] = {condition, yes, no};
    return a32_make(l, XDC_IR_SELECT, width, args, 3, 0);
}
static xdc_ir_id a32_resize(a32_lifter *l, xdc_ir_id value, unsigned from, unsigned to, bool sign)
{
    return from == to ? value : a32_make(l, from > to ? XDC_IR_TRUNC : sign ? XDC_IR_SEXT : XDC_IR_ZEXT, to, &value, 1, 0);
}
static int a32_storage(unsigned reg)
{
    return reg >= CDISASM_ARM_REG_R0 && reg <= CDISASM_ARM_REG_R15 ? (int)(reg - CDISASM_ARM_REG_R0) : -1;
}
static xdc_ir_id a32_read(a32_lifter *l, unsigned reg)
{
    int storage = a32_storage(reg);
    if (storage < 0) return XDC_IR_NONE;
    if (storage == XDC_A32_PC) {
        uint32_t pc = (uint32_t)l->current->decoded.address + (l->input->mode == XXDECOMPILER_ARM_THUMB ? 4u : 8u);
        return a32_constant(l, 32, pc);
    }
    return xdc_ir_read(l->g, (unsigned)storage);
}
static bool a32_write(a32_lifter *l, unsigned reg, xdc_ir_id value, unsigned bits, bool sign)
{
    int storage = a32_storage(reg);
    if (storage < 0 || storage == XDC_A32_PC) return false;
    value = a32_resize(l, value, bits, 32, sign);
    return value != XDC_IR_NONE && xdc_ir_write(l->g, (unsigned)storage, value);
}
static xdc_ir_id a32_condition(a32_lifter *l, unsigned condition)
{
    xdc_ir_id n = xdc_ir_read(l->g, XDC_A32_N), z = xdc_ir_read(l->g, XDC_A32_Z), c = xdc_ir_read(l->g, XDC_A32_C), v = xdc_ir_read(l->g, XDC_A32_V), value;
    switch (condition / 2) {
        case 0: value = z; break;
        case 1: value = c; break;
        case 2: value = n; break;
        case 3: value = v; break;
        case 4: value = a32_binary(l, XDC_IR_AND, 1, c, a32_not(l, z)); break;
        case 5: value = a32_binary(l, XDC_IR_EQ, 1, n, v); break;
        case 6: value = a32_binary(l, XDC_IR_AND, 1, a32_not(l, z), a32_binary(l, XDC_IR_EQ, 1, n, v)); break;
        case 7: return condition == 14 ? a32_constant(l, 1, 1) : XDC_IR_NONE;
        default: return XDC_IR_NONE;
    }
    return condition & 1 ? a32_not(l, value) : value;
}
static xdc_ir_id a32_bit(a32_lifter *l, xdc_ir_id value, unsigned bit)
{
    return a32_make(l, XDC_IR_EXTRACT, 1, &value, 1, bit);
}
/* Scalar shifter with exact zero/32/greater-than-32 behavior. All graph shift
 * counts are masked below32, even on paths later discarded by SELECT. */
static xdc_ir_id a32_shift(a32_lifter *l, xdc_ir_id value, unsigned kind, xdc_ir_id amount, bool by_register, xdc_ir_id *carry)
{
    xdc_ir_id zero = a32_constant(l, 32, 0), one = a32_constant(l, 32, 1), thirtytwo = a32_constant(l, 32, 32);
    xdc_ir_id old = xdc_ir_read(l->g, XDC_A32_C), count = amount;
    if (by_register) count = a32_binary(l, XDC_IR_AND, 32, count, a32_constant(l, 32, 255));
    if (kind == CDISASM_ARM_SHIFT_NONE) {
        *carry = old;
        return value;
    }
    if (kind == CDISASM_ARM_SHIFT_RRX) {
        xdc_ir_id high = a32_resize(l, old, 1, 32, false);
        high = a32_binary(l, XDC_IR_SHL, 32, high, a32_constant(l, 32, 31));
        *carry = a32_bit(l, value, 0);
        return a32_binary(l, XDC_IR_OR, 32, high, a32_binary(l, XDC_IR_LSHR, 32, value, one));
    }
    if (kind < CDISASM_ARM_SHIFT_LSL || kind > CDISASM_ARM_SHIFT_ROR) return XDC_IR_NONE;
    xdc_ir_id small = a32_binary(l, XDC_IR_AND, 32, count, a32_constant(l, 32, 31));
    xdc_ir_id is_zero = a32_binary(l, XDC_IR_EQ, 1, count, zero), is_32 = a32_binary(l, XDC_IR_EQ, 1, count, thirtytwo);
    xdc_ir_id below32 = a32_binary(l, XDC_IR_ULT, 1, count, thirtytwo), result, shifted;
    xdc_ir_id back = a32_binary(l, XDC_IR_AND, 32, a32_binary(l, XDC_IR_SUB, 32, thirtytwo, small), a32_constant(l, 32, 31));
    if (kind == CDISASM_ARM_SHIFT_ROR) {
        result = a32_binary(l, XDC_IR_OR, 32, a32_binary(l, XDC_IR_LSHR, 32, value, small), a32_binary(l, XDC_IR_SHL, 32, value, back));
        *carry = a32_select(l, 1, is_zero, old, a32_bit(l, result, 31));
        return result;
    }
    if (kind == CDISASM_ARM_SHIFT_LSL) {
        shifted = a32_binary(l, XDC_IR_SHL, 32, value, small);
        result = a32_select(l, 32, below32, shifted, zero);
        xdc_ir_id bit = a32_bit(l, a32_binary(l, XDC_IR_LSHR, 32, value, back), 0);
        *carry = a32_select(l, 1, below32, bit, a32_select(l, 1, is_32, a32_bit(l, value, 0), a32_constant(l, 1, 0)));
    } else {
        shifted = a32_binary(l, kind == CDISASM_ARM_SHIFT_ASR ? XDC_IR_ASHR : XDC_IR_LSHR, 32, value, small);
        xdc_ir_id limit = kind == CDISASM_ARM_SHIFT_ASR ? a32_make(l, XDC_IR_SEXT, 32, (xdc_ir_id[]){a32_bit(l, value, 31)}, 1, 0) : zero;
        result = a32_select(l, 32, below32, shifted, limit);
        xdc_ir_id previous = a32_binary(l, XDC_IR_AND, 32, a32_binary(l, XDC_IR_SUB, 32, count, one), a32_constant(l, 32, 31));
        xdc_ir_id bit = a32_bit(l, a32_binary(l, XDC_IR_LSHR, 32, value, previous), 0);
        xdc_ir_id limit_carry = kind == CDISASM_ARM_SHIFT_ASR ? a32_bit(l, value, 31) : a32_select(l, 1, is_32, a32_bit(l, value, 31), a32_constant(l, 1, 0));
        *carry = a32_select(l, 1, below32, bit, limit_carry);
    }
    *carry = a32_select(l, 1, is_zero, old, *carry);
    return result;
}
static xdc_ir_id a32_operand(a32_lifter *l, const cdisasm_arm_operand *p, xdc_ir_id *carry)
{
    *carry = xdc_ir_read(l->g, XDC_A32_C);
    if (p->type == CDISASM_OPERAND_IMMEDIATE) {
        xdc_ir_id value = a32_constant(l, 32, p->imm);
        if (p->shift_type == CDISASM_ARM_SHIFT_ROR && p->shift_amount) *carry = a32_bit(l, value, 31);
        else if (p->shift_type && p->shift_type != CDISASM_ARM_SHIFT_LSL) return XDC_IR_NONE;
        return value; /* cdisasm already expands encoded immediate rotations. */
    }
    if (p->type != CDISASM_OPERAND_REGISTER || p->extend_type) return XDC_IR_NONE;
    xdc_ir_id value = a32_read(l, p->reg);
    if (value == XDC_IR_NONE) return value;
    return p->shift_type ? a32_shift(l, value, p->shift_type, a32_constant(l, 32, p->shift_amount), false, carry) : value;
}
static bool a32_nz(a32_lifter *l, xdc_ir_id value)
{
    return xdc_ir_write(l->g, XDC_A32_N, a32_bit(l, value, 31)) && xdc_ir_write(l->g, XDC_A32_Z, a32_binary(l, XDC_IR_EQ, 1, value, a32_constant(l, 32, 0)));
}
static bool a32_flags(a32_lifter *l, xdc_ir_id a, xdc_ir_id b, xdc_ir_id value, bool subtract)
{
    xdc_ir_id carry = a32_binary(l, subtract ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, 1, a, b);
    if (subtract) carry = a32_not(l, carry);
    return a32_nz(l, value) && xdc_ir_write(l->g, XDC_A32_C, carry) &&
           xdc_ir_write(l->g, XDC_A32_V, a32_binary(l, subtract ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW, 1, a, b));
}
static const xdc_arm32_callee *a32_callee(a32_lifter *l, uint32_t target)
{
    for (size_t i = 0; i < l->input->callee_count; i++)
        if (l->input->callees[i].address == target) return l->input->callees + i;
    return NULL;
}
static bool a32_return(a32_lifter *l)
{
    unsigned bits = l->input->return_type.bits;
    if (!bits) return xdc_ir_return(l->g, XDC_IR_NONE);
    xdc_ir_id value = a32_resize(l, xdc_ir_read(l->g, 0), 32, bits, false);
    value = xdc_ir_make(l->g, XDC_IR_COPY, l->input->return_type, &value, 1, 0, a32_origin(l, 0));
    return value != XDC_IR_NONE && xdc_ir_return(l->g, value);
}
static bool a32_call(a32_lifter *l, uint32_t target, bool tail)
{
    const xdc_arm32_callee *callee = a32_callee(l, target);
    xdc_ir_id args[17], memory = xdc_ir_read(l->g, XDC_A32_MEMORY);
    size_t count = 1;
    args[0] = memory;
    xdc_ir_id prior_link = xdc_ir_read(l->g, XDC_A32_LR);
    unsigned effects = callee ? callee->memory_effects : XDC_IR_EFFECT_READ | XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN;
    unsigned clobbered = callee ? callee->clobbered_registers : 0x500f;
    if (callee)
        for (size_t i = 0; i < callee->parameter_count; i++) {
            const xdc_arm32_parameter *p = callee->parameters + i;
            xdc_ir_id value = a32_resize(l, xdc_ir_read(l->g, p->reg), 32, p->type.bits, false);
            args[count++] = xdc_ir_make(l->g, XDC_IR_COPY, p->type, &value, 1, 0, a32_origin(l, 0));
        }
    else {
        for (unsigned reg = 0; reg < 4; reg++) args[count++] = xdc_ir_read(l->g, reg);
        args[count++] = xdc_ir_read(l->g, XDC_A32_SP);
    }
    xdc_ir_type result = callee ? callee->return_type : a32_type(32);
    if (!result.bits) result = a32_memory_type();
    xdc_ir_id call = xdc_ir_make(l->g, XDC_IR_CALL, result, args, count, target, a32_origin(l, 0));
    if (call == XDC_IR_NONE) return false;
    l->g->nodes[call].effects = effects;
    if (callee && callee->name && !xdc_ir_name(l->g, call, callee->name)) return false;
    l->g->nodes[call].does_not_return = callee && callee->does_not_return;
    if (effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        xdc_ir_id inputs[] = {memory, call};
        xdc_ir_id next = xdc_ir_make(l->g, XDC_IR_MEMORY_CLOBBER, a32_memory_type(), inputs, 2, 0, a32_origin(l, 0));
        if (!xdc_ir_write(l->g, XDC_A32_MEMORY, next)) return false;
    }
    for (unsigned reg = 0; reg < 15; reg++)
        if (clobbered & (1u << reg)) {
            xdc_ir_id value = xdc_ir_make(l->g, XDC_IR_UNDEFINED, a32_type(32), reg == XDC_A32_LR ? &prior_link : NULL, reg == XDC_A32_LR ? 1 : 0, 0, a32_origin(l, reg));
            if (!xdc_ir_write(l->g, reg, value)) return false;
        }
    for (unsigned flag = XDC_A32_N; flag <= XDC_A32_V; flag++)
        if (!xdc_ir_write(l->g, flag, a32_make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0))) return false;
    if (result.kind != XDC_IR_MEMORY) {
        xdc_ir_id value = call;
        if (result.bits == 1) value = a32_make(l, XDC_IR_ZEXT, 8, &value, 1, 0);
        if (result.bits < 32) {
            xdc_ir_id parts[] = {a32_make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0), value};
            value = a32_make(l, XDC_IR_INSERT, 32, parts, 2, 0);
        }
        if (!xdc_ir_write(l->g, 0, value)) return false;
    }
    if (callee && callee->does_not_return) return xdc_ir_noreturn(l->g);
    return tail ? a32_return(l) : true;
}
static bool a32_memory(a32_lifter *l, bool load, bool sign)
{
    const cdisasm_arm_instruction *d = &l->current->decoded;
    const cdisasm_arm_operand *p = d->operand, *m = p + 1;
    if (d->operand_count != 2 || p->type != CDISASM_OPERAND_REGISTER || m->type != CDISASM_OPERAND_MEMORY || (m->size != 1 && m->size != 2 && m->size != 4) ||
        a32_storage(p->reg) == XDC_A32_PC)
        return false;
    bool writeback = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_WRITEBACK) != 0, post = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_POST_INDEX) != 0;
    bool absolute = (m->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) != 0;
    int base = a32_storage(m->base_reg);
    if (base < 0 || (writeback && (base == XDC_A32_PC || base == a32_storage(p->reg))) || (post && !writeback)) return false;
    xdc_ir_id original = a32_read(l, m->base_reg), offset, carry;
    if (m->index_reg) {
        cdisasm_arm_operand index = *m;
        index.type = CDISASM_OPERAND_REGISTER;
        index.reg = m->index_reg;
        offset = a32_operand(l, &index, &carry);
        if (m->flags & CDISASM_OPERAND_FLAG_SIGNED) offset = a32_binary(l, XDC_IR_SUB, 32, a32_constant(l, 32, 0), offset);
    } else offset = a32_constant(l, 32, m->imm);
    xdc_ir_id adjusted = a32_binary(l, XDC_IR_ADD, 32, original, offset), address = post ? original : adjusted;
    if (absolute) {
        if (m->index_reg || writeback) return false;
        address = a32_constant(l, 32, m->address);
    }
    if (address == XDC_IR_NONE) return false;
    xdc_ir_id memory = xdc_ir_read(l->g, XDC_A32_MEMORY);
    unsigned bits = m->size * 8;
    if (load) {
        xdc_ir_id inputs[] = {memory, address}, value = a32_make(l, XDC_IR_LOAD, bits, inputs, 2, 0);
        if (!a32_write(l, p->reg, value, bits, sign)) return false;
    } else {
        xdc_ir_id value = a32_resize(l, a32_read(l, p->reg), 32, bits, false), inputs[] = {memory, address, value};
        xdc_ir_id store = xdc_ir_make(l->g, XDC_IR_STORE, a32_memory_type(), inputs, 3, 0, a32_origin(l, 0));
        if (!xdc_ir_write(l->g, XDC_A32_MEMORY, store)) return false;
    }
    return !writeback || a32_write(l, m->base_reg, adjusted, 32, false);
}
/* A Thumb leaf can return by loading the saved LR into PC. Prove the
 * stack slot from the entry save and a straight-line register-only body.
 * Other PC loads still need an indirect-flow contract. */
static bool a32_leaf_return(const a32_lifter *l, unsigned regs)
{
    const cdisasm_arm_instruction *save = &l->instructions[0].decoded;
    if (l->input->mode != XXDECOMPILER_ARM_THUMB || l->current != l->instructions + l->count - 1 ||
        l->current->condition != 14 || l->instructions[0].condition != 14 || save->name_id != CDISASM_ARM_NAME_STMDB ||
        save->operand_count != 2 || save->operand[0].reg != CDISASM_ARM_REG_SP_A32 || !(save->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_WRITEBACK) ||
        save->operand[1].register_list != (regs ^ (1u << XDC_A32_LR) ^ (1u << XDC_A32_PC))) return false;
    for (size_t i = 1; i + 1 < l->count; i++) {
        const cdisasm_arm_instruction *d = &l->instructions[i].decoded;
        if (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) return false;
        for (unsigned j = 0; j < d->operand_count; j++) {
            const cdisasm_arm_operand *p = d->operand + j;
            if (p->type == CDISASM_OPERAND_MEMORY || p->type == CDISASM_ARM_OPERAND_REGISTER_LIST ||
                (p->reg == CDISASM_ARM_REG_SP_A32 && (p->access & CDISASM_OPERAND_ACCESS_WRITE))) return false;
        }
    }
    return true;
}
static bool a32_multiple(a32_lifter *l, bool load)
{
    const cdisasm_arm_instruction *d = &l->current->decoded;
    const cdisasm_arm_operand *list = NULL;
    int base = -1;
    bool stack = d->name_id == CDISASM_ARM_NAME_PUSH || d->name_id == CDISASM_ARM_NAME_POP;
    if (stack && d->operand_count == 1) {
        base = XDC_A32_SP;
        list = d->operand;
    } else if (d->operand_count == 2 && d->operand[0].type == CDISASM_OPERAND_REGISTER) {
        base = a32_storage(d->operand[0].reg);
        list = d->operand + 1;
    }
    if (!list || base < 0 || base == XDC_A32_PC || list->type != CDISASM_ARM_OPERAND_REGISTER_LIST || !list->register_list)
        return false;
    const bool returns = (list->register_list & (1u << XDC_A32_PC)) != 0;
    bool writeback = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_WRITEBACK) != 0;
    bool up = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_ADDRESS_INCREMENT) != 0;
    bool down = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_ADDRESS_DECREMENT) != 0;
    bool pre = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_PRE_INDEX) != 0;
    if (up == down || (writeback && (list->register_list & (1u << base)))) return false;
    if (returns && (!load || base != XDC_A32_SP || !writeback || !up || pre ||
                    (list->register_list & (1u << XDC_A32_LR)) || !a32_leaf_return(l, list->register_list))) return false;
    unsigned count = 0;
    for (unsigned reg = 0; reg < 16; reg++) count += (list->register_list >> reg) & 1u;
    xdc_ir_id original = xdc_ir_read(l->g, (unsigned)base), values[16];
    uint32_t displacement = up ? (pre ? 4u : 0u) : (uint32_t)(0u - 4u * count + (pre ? 0u : 4u));
    xdc_ir_id address = a32_binary(l, XDC_IR_ADD, 32, original, a32_constant(l, 32, displacement));
    xdc_ir_id token = xdc_ir_read(l->g, XDC_A32_MEMORY);
    unsigned index = 0;
    for (unsigned reg = 0; reg < 15; reg++)
        if (list->register_list & (1u << reg)) {
            xdc_ir_id at = a32_binary(l, XDC_IR_ADD, 32, address, a32_constant(l, 32, index++ * 4));
            if (load) {
                xdc_ir_id args[] = {token, at};
                values[reg] = a32_make(l, XDC_IR_LOAD, 32, args, 2, 0);
            } else {
                xdc_ir_id args[] = {token, at, xdc_ir_read(l->g, reg)};
                token = xdc_ir_make(l->g, XDC_IR_STORE, a32_memory_type(), args, 3, 0, a32_origin(l, 0));
                if (token == XDC_IR_NONE) return false;
            }
        }
    if (load)
        for (unsigned reg = 0; reg < 15; reg++)
            if (list->register_list & (1u << reg))
                if (!xdc_ir_write(l->g, reg, values[reg])) return false;
    if (!load && !xdc_ir_write(l->g, XDC_A32_MEMORY, token)) return false;
    if (writeback && !xdc_ir_write(l->g, (unsigned)base, a32_binary(l, XDC_IR_ADD, 32, original, a32_constant(l, 32, up ? count * 4 : 0u - count * 4)))) return false;
    return !returns || a32_return(l);
}
static uint32_t a32_target(a32_lifter *l, uint32_t address)
{
    uint64_t offset = (uint64_t)address - l->input->address;
    if (address < l->input->address || offset >= l->input->code_size || (offset & 1) || l->map[offset / 2] == XDC_IR_NONE) return XDC_IR_NONE;
    return l->instructions[l->map[offset / 2]].block;
}
static bool a32_lift_instruction(a32_lifter *l)
{
    const cdisasm_arm_instruction *d = &l->current->decoded;
    const cdisasm_arm_operand *p = d->operand;
    unsigned name = d->name_id;
    if (d->instruction_flags & (CDISASM_ARM_INSTRUCTION_FLAG_ILLEGAL | CDISASM_ARM_INSTRUCTION_FLAG_UNPREDICTABLE | CDISASM_ARM_INSTRUCTION_FLAG_OPERANDS_OPAQUE |
                                CDISASM_ARM_INSTRUCTION_FLAG_SIMD | CDISASM_ARM_INSTRUCTION_FLAG_FLOATING_POINT | CDISASM_ARM_INSTRUCTION_FLAG_USER_REGISTERS |
                                CDISASM_ARM_INSTRUCTION_FLAG_UNPRIVILEGED | CDISASM_ARM_INSTRUCTION_FLAG_ATOMIC))
        return false;
    if (name == CDISASM_ARM_NAME_NOP || name == CDISASM_ARM_NAME_IT) return true;
    if (name == CDISASM_ARM_NAME_BX) return d->operand_count == 1 && p[0].reg == CDISASM_ARM_REG_LR && a32_return(l);
    if ((name == CDISASM_ARM_NAME_MOV || name == CDISASM_ARM_NAME_MOVS) && d->operand_count == 2 && p[0].reg == CDISASM_ARM_REG_PC)
        return name == CDISASM_ARM_NAME_MOV && p[1].reg == CDISASM_ARM_REG_LR && !p[1].shift_type && a32_return(l);
    if (name == CDISASM_ARM_NAME_BL || name == CDISASM_ARM_NAME_BLX) {
        if (d->operand_count != 1 || p[0].type != CDISASM_OPERAND_IMMEDIATE) return false;
        return a32_call(l, (uint32_t)d->branch_target, false);
    }
    if (name == CDISASM_ARM_NAME_B) {
        uint32_t target = a32_target(l, (uint32_t)d->branch_target);
        if (l->current->condition == 14) return target == XDC_IR_NONE ? a32_call(l, (uint32_t)d->branch_target, true) : xdc_ir_jump(l->g, target);
        uint32_t next = a32_target(l, (uint32_t)d->address + d->opcode_size);
        return target != XDC_IR_NONE && next != XDC_IR_NONE && xdc_ir_branch(l->g, a32_condition(l, l->current->condition), target, next);
    }
    if (name == CDISASM_ARM_NAME_CBZ || name == CDISASM_ARM_NAME_CBNZ) {
        if (d->operand_count != 2) return false;
        uint32_t target = a32_target(l, (uint32_t)d->branch_target), next = a32_target(l, (uint32_t)d->address + d->opcode_size);
        xdc_ir_id condition = a32_binary(l, name == CDISASM_ARM_NAME_CBZ ? XDC_IR_EQ : XDC_IR_NE, 1, a32_read(l, p[0].reg), a32_constant(l, 32, 0));
        return target != XDC_IR_NONE && next != XDC_IR_NONE && xdc_ir_branch(l->g, condition, target, next);
    }
    if (name == CDISASM_ARM_NAME_LDR || name == CDISASM_ARM_NAME_LDRB || name == CDISASM_ARM_NAME_LDRH) return a32_memory(l, true, false);
    if (name == CDISASM_ARM_NAME_LDRSB || name == CDISASM_ARM_NAME_LDRSH) return a32_memory(l, true, true);
    if (name == CDISASM_ARM_NAME_STR || name == CDISASM_ARM_NAME_STRB || name == CDISASM_ARM_NAME_STRH) return a32_memory(l, false, false);
    if (name == CDISASM_ARM_NAME_PUSH || name == CDISASM_ARM_NAME_STM || name == CDISASM_ARM_NAME_STMDA || name == CDISASM_ARM_NAME_STMDB || name == CDISASM_ARM_NAME_STMIB) return a32_multiple(l, false);
    if (name == CDISASM_ARM_NAME_POP || name == CDISASM_ARM_NAME_LDM || name == CDISASM_ARM_NAME_LDMDA || name == CDISASM_ARM_NAME_LDMDB ||
        name == CDISASM_ARM_NAME_LDMIB)
        return a32_multiple(l, true);
    bool flags = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_SETS_FLAGS) != 0;
    if (name == CDISASM_ARM_NAME_MOV || name == CDISASM_ARM_NAME_MOVS || name == CDISASM_ARM_NAME_MOVW || name == CDISASM_ARM_NAME_MOVT || name == CDISASM_ARM_NAME_MVN ||
        name == CDISASM_ARM_NAME_MVNS) {
        if (d->operand_count != 2 || p[0].type != CDISASM_OPERAND_REGISTER) return false;
        if (flags && l->input->mode == XXDECOMPILER_ARM_THUMB && d->opcode_size == 4 && p[1].type == CDISASM_OPERAND_IMMEDIATE) return false;
        xdc_ir_id carry, value = a32_operand(l, p + 1, &carry);
        if (name == CDISASM_ARM_NAME_MVN || name == CDISASM_ARM_NAME_MVNS) value = a32_binary(l, XDC_IR_XOR, 32, value, a32_constant(l, 32, UINT32_MAX));
        if (name == CDISASM_ARM_NAME_MOVT) {
            if (p[1].type != CDISASM_OPERAND_IMMEDIATE || p[1].imm > UINT16_MAX) return false;
            xdc_ir_id low = a32_binary(l, XDC_IR_AND, 32, a32_read(l, p[0].reg), a32_constant(l, 32, UINT16_MAX));
            value = a32_binary(l, XDC_IR_OR, 32, low, a32_binary(l, XDC_IR_SHL, 32, value, a32_constant(l, 32, 16)));
        }
        return a32_write(l, p[0].reg, value, 32, false) && (!flags || (a32_nz(l, value) && xdc_ir_write(l->g, XDC_A32_C, carry)));
    }
    bool compare = name == CDISASM_ARM_NAME_CMP || name == CDISASM_ARM_NAME_CMN || name == CDISASM_ARM_NAME_TST || name == CDISASM_ARM_NAME_TEQ;
    bool subtract =
        name == CDISASM_ARM_NAME_SUB || name == CDISASM_ARM_NAME_SUBS || name == CDISASM_ARM_NAME_CMP || name == CDISASM_ARM_NAME_RSB || name == CDISASM_ARM_NAME_RSBS;
    bool reverse = name == CDISASM_ARM_NAME_RSB || name == CDISASM_ARM_NAME_RSBS;
    bool add = name == CDISASM_ARM_NAME_ADD || name == CDISASM_ARM_NAME_ADDS || name == CDISASM_ARM_NAME_CMN;
    xdc_ir_op op = XDC_IR_UNDEFINED;
    if (subtract) op = XDC_IR_SUB;
    else if (add) op = XDC_IR_ADD;
    else if (name == CDISASM_ARM_NAME_AND || name == CDISASM_ARM_NAME_ANDS || name == CDISASM_ARM_NAME_TST || name == CDISASM_ARM_NAME_BIC ||
             name == CDISASM_ARM_NAME_BICS)
        op = XDC_IR_AND;
    else if (name == CDISASM_ARM_NAME_ORR || name == CDISASM_ARM_NAME_ORRS) op = XDC_IR_OR;
    else if (name == CDISASM_ARM_NAME_EOR || name == CDISASM_ARM_NAME_EORS || name == CDISASM_ARM_NAME_TEQ) op = XDC_IR_XOR;
    if (op != XDC_IR_UNDEFINED) {
        if ((compare && d->operand_count != 2) || (!compare && d->operand_count != 2 && d->operand_count != 3)) return false;
        unsigned left = compare || d->operand_count == 2 ? 0 : 1, right = d->operand_count - 1;
        xdc_ir_id carry, a = a32_operand(l, p + left, &carry), b = a32_operand(l, p + right, &carry);
        if (reverse) {
            xdc_ir_id temp = a;
            a = b;
            b = temp;
        }
        if (name == CDISASM_ARM_NAME_BIC || name == CDISASM_ARM_NAME_BICS) b = a32_binary(l, XDC_IR_XOR, 32, b, a32_constant(l, 32, UINT32_MAX));
        if (flags && !add && !subtract && l->input->mode == XXDECOMPILER_ARM_THUMB && d->opcode_size == 4 && p[right].type == CDISASM_OPERAND_IMMEDIATE) return false;
        xdc_ir_id value = a32_binary(l, op, 32, a, b);
        if (!compare && !a32_write(l, p[0].reg, value, 32, false)) return false;
        return !flags || (add || subtract ? a32_flags(l, a, b, value, subtract) : a32_nz(l, value) && xdc_ir_write(l->g, XDC_A32_C, carry));
    }
    unsigned shift = 0;
    if (name == CDISASM_ARM_NAME_LSL || name == CDISASM_ARM_NAME_LSLS) shift = CDISASM_ARM_SHIFT_LSL;
    else if (name == CDISASM_ARM_NAME_LSR || name == CDISASM_ARM_NAME_LSRS) shift = CDISASM_ARM_SHIFT_LSR;
    else if (name == CDISASM_ARM_NAME_ASR || name == CDISASM_ARM_NAME_ASRS) shift = CDISASM_ARM_SHIFT_ASR;
    else if (name == CDISASM_ARM_NAME_ROR || name == CDISASM_ARM_NAME_RORS) shift = CDISASM_ARM_SHIFT_ROR;
    if (shift) {
        if (d->operand_count != 2 && d->operand_count != 3) return false;
        unsigned left = d->operand_count == 2 ? 0 : 1, right = d->operand_count - 1;
        xdc_ir_id carry, a = a32_operand(l, p + left, &carry), count = a32_operand(l, p + right, &carry);
        xdc_ir_id value = a32_shift(l, a, shift, count, p[right].type == CDISASM_OPERAND_REGISTER, &carry);
        return a32_write(l, p[0].reg, value, 32, false) && (!flags || (a32_nz(l, value) && xdc_ir_write(l->g, XDC_A32_C, carry)));
    }
    return false;
}
static bool a32_enqueue(a32_lifter *l, uint32_t address, unsigned state, uint32_t source)
{
    uint64_t offset = (uint64_t)address - l->input->address;
    if (address < l->input->address || offset >= l->input->code_size || (offset & 1) || (l->input->mode == XXDECOMPILER_ARM_32 && (address & 3)))
        return a32_error(l, XXDECOMPILER_INVALID_IMAGE, "cfg-structuring", "missing or unaligned instruction", source);
    size_t half = (size_t)offset / 2;
    if (l->map[half] != XDC_IR_NONE) {
        if (l->instructions[l->map[half]].it != state) return a32_error(l, XXDECOMPILER_UNSUPPORTED, "decode-context", "conflicting IT state at instruction", address);
        return true;
    }
    if (l->occupied[half]) return a32_error(l, XXDECOMPILER_INVALID_IMAGE, "cfg-structuring", "branch into instruction halfword", address);
    if (l->count >= l->capacity) return a32_error(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "reachable instruction limit", source);
    l->map[half] = (uint32_t)l->count;
    a32_instruction *entry = l->instructions + l->count++;
    entry->decoded.address = address;
    entry->it = (unsigned char)state;
    entry->block = entry->body = XDC_IR_NONE;
    return true;
}
static bool a32_decode(a32_lifter *l)
{
    if (!a32_enqueue(l, l->input->address, 0, l->input->address)) return false;
    for (size_t index = 0; index < l->count; index++) {
        a32_instruction *entry = l->instructions + index;
        l->current = entry;
        uint32_t address = (uint32_t)entry->decoded.address;
        size_t offset = (size_t)(address - l->input->address);
        cdisasm_arm_decode_flags flags = CDISASM_ARM_DECODE_FLAGS_NONE_INITIALIZER;
        if (entry->it) flags.bitmap[0] |= CDISASM_ARM_DECODE_OPTION_IN_IT_BLOCK;
        unsigned mode = l->input->mode == XXDECOMPILER_ARM_THUMB ? CDISASM_ARM_MODE_T32 : CDISASM_ARM_MODE_A32;
        cdisasm_arm_instruction *d = &entry->decoded;
        uint32_t size = cdisasm_arm_decode(CDISASM_ARM_CPU_ANY, mode, l->input->code + offset, l->input->code_size - offset, address, &flags, d);
        if (!size || d->last_error_id || (size != 2 && size != 4) || size > l->input->code_size - offset)
            return a32_error(l, XXDECOMPILER_INVALID_IMAGE, "decode", "invalid instruction", address);
        for (unsigned byte = 0; byte < size; byte++)
            if (l->input->code_valid && !l->input->code_valid[offset + byte]) return a32_error(l, XXDECOMPILER_INVALID_IMAGE, "decode", "unmapped instruction", address);
        for (unsigned half = 0; half < size / 2; half++) {
            size_t at = offset / 2 + half;
            if (l->occupied[at] || (half && l->map[at] != XDC_IR_NONE))
                return a32_error(l, XXDECOMPILER_INVALID_IMAGE, "cfg-structuring", "overlapping instruction decode", address);
            l->occupied[at] = 1;
        }
        unsigned condition = entry->it ? entry->it >> 4 : d->condition;
        if (condition == 15 && d->name_id == CDISASM_ARM_NAME_BLX && d->operand_count == 1 && d->operand[0].type == CDISASM_OPERAND_IMMEDIATE) condition = 14;
        if (condition > 14) return a32_error(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "unconditional extension instruction", address);
        entry->condition = (unsigned char)condition;
        unsigned nextstate = entry->it ? (entry->it & 7 ? (entry->it & 0xe0) | ((entry->it << 1) & 0x1f) : 0) : 0;
        if (d->name_id == CDISASM_ARM_NAME_IT) {
            unsigned encoded = d->raw_instruction & 255;
            if (entry->it || mode != CDISASM_ARM_MODE_T32 || !(encoded & 15) || (encoded >> 4) >= 14)
                return a32_error(l, XXDECOMPILER_UNSUPPORTED, "decode-context", "invalid or unsupported IT block", address);
            nextstate = encoded;
        }
        bool direct = d->name_id == CDISASM_ARM_NAME_B || d->name_id == CDISASM_ARM_NAME_CBZ || d->name_id == CDISASM_ARM_NAME_CBNZ;
        bool cbz = d->name_id == CDISASM_ARM_NAME_CBZ || d->name_id == CDISASM_ARM_NAME_CBNZ;
        bool transfer = (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) != 0;
        if (entry->it && (cbz || (transfer && nextstate) || (d->name_id == CDISASM_ARM_NAME_B && d->condition < 14)))
            return a32_error(l, XXDECOMPILER_UNSUPPORTED, "decode-context", "control transfer inside IT block", address);
        bool terminal = (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_RETURN)) != 0;
        if (d->name_id == CDISASM_ARM_NAME_BL || d->name_id == CDISASM_ARM_NAME_BLX) {
            const xdc_arm32_callee *callee = a32_callee(l, (uint32_t)d->branch_target);
            terminal = callee && callee->does_not_return;
        }
        if (direct) {
            uint32_t target = (uint32_t)d->branch_target;
            bool local = target >= l->input->address && (uint64_t)target - l->input->address < l->input->code_size;
            if (local) {
                if (!a32_enqueue(l, target, 0, address)) return false;
            } else if (condition < 14 || cbz) return a32_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "external conditional branch", address);
        }
        if (!terminal || condition < 14 || cbz)
            if (!a32_enqueue(l, address + size, nextstate, address)) return false;
    }
    return true;
}
bool xdc_arm32_lift(const xdc_arm32_input *input, const xxdecompiler_options *options, xdc_ir_graph *graph, xxdecompiler_result *result)
{
    if (result) memset(result, 0, sizeof(*result));
    if (!graph) return false;
    memset(graph, 0, sizeof(*graph));
    if (!input || !input->code || !input->code_size || (input->code_size & 1) || input->code_size > 16u * 1024u * 1024u ||
        (uint64_t)input->address + input->code_size > UINT64_C(0x100000000) || (input->address & 1) ||
        (input->mode != XXDECOMPILER_ARM_32 && input->mode != XXDECOMPILER_ARM_THUMB) ||
        (input->mode == XXDECOMPILER_ARM_32 && ((input->address | input->code_size) & 3)) || input->parameter_count > 14 ||
        (input->parameter_count && !input->parameters) || input->callee_count > 64 || (input->callee_count && !input->callees) ||
        !a32_type_valid(input->return_type, true)) {
        xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "ARM32: invalid function input");
        return false;
    }
    a32_lifter l = {0};
    l.input = input;
    l.g = graph;
    l.result = result;
    size_t limit = options && options->max_instructions ? options->max_instructions : 100000;
    size_t blocks = options && options->max_blocks ? options->max_blocks : 4096;
    if (limit > 1000000 || blocks > 65536) return a32_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid graph limits", input->address);
    unsigned widths[XDC_A32_VARIABLES];
    for (unsigned i = 0; i < XDC_A32_VARIABLES; i++) widths[i] = i < 16 ? 32 : i < 20 ? 1 : 0;
    if (!xdc_ir_graph_init(graph, widths, XDC_A32_VARIABLES, limit * 128 + 128, blocks))
        return a32_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", input->address);
    unsigned bound = 0;
    for (size_t i = 0; i < input->parameter_count; i++) {
        const xdc_arm32_parameter *p = input->parameters + i;
        if (p->reg >= 15 || p->reg == XDC_A32_SP || !a32_type_valid(p->type, false) || !p->name || (bound & (1u << p->reg)))
            return a32_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid parameter binding", input->address);
        bound |= 1u << p->reg;
        xdc_ir_id value = xdc_ir_parameter(graph, p->type, p->name);
        /* AAPCS bool occupies a canonical 0/1 byte; upper storage remains
         * unspecified, as for every other narrow parameter binding. */
        if (p->type.bits == 1) value = a32_make(&l, XDC_IR_ZEXT, 8, &value, 1, 0);
        if (p->type.bits < 32) {
            xdc_ir_id args[] = {graph->initial[p->reg], value};
            value = a32_make(&l, XDC_IR_INSERT, 32, args, 2, 0);
        }
        if (!xdc_ir_set_initial(graph, p->reg, value)) return a32_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "parameter allocation", input->address);
    }
    xdc_ir_type pointer = a32_type(32);
    pointer.kind = XDC_IR_POINTER;
    xdc_ir_id stack = xdc_ir_make(graph, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, a32_origin(&l, 0));
    if (!xdc_ir_set_initial(graph, XDC_A32_SP, stack)) return a32_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "stack allocation", input->address);
    for (size_t i = 0; i < input->callee_count; i++) {
        const xdc_arm32_callee *c = input->callees + i;
        if (c->parameter_count > 14 || (c->parameter_count && !c->parameters) || !a32_type_valid(c->return_type, true) ||
            (c->clobbered_registers & ((1u << XDC_A32_SP) | (1u << XDC_A32_PC))) ||
            (c->memory_effects & ~(XDC_IR_EFFECT_READ | XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE)) ||
            (c->does_not_return && c->return_type.bits))
            return a32_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee contract", input->address);
        bound = 0;
        for (size_t j = 0; j < c->parameter_count; j++) {
            const xdc_arm32_parameter *p = c->parameters + j;
            if (p->type.bits == 1) return a32_error(&l, XXDECOMPILER_UNSUPPORTED, "metadata", "Boolean callee argument canonical-byte proof", input->address);
            if (p->reg >= 15 || p->reg == XDC_A32_SP || !a32_type_valid(p->type, false) || (bound & (1u << p->reg)))
                return a32_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee parameter", input->address);
            bound |= 1u << p->reg;
        }
        for (size_t j = 0; j < i; j++)
            if (input->callees[j].address == c->address) return a32_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "duplicate callee contract", input->address);
    }
    size_t halves = input->code_size / 2;
    l.capacity = halves < limit ? halves : limit;
    l.instructions = calloc(l.capacity, sizeof(*l.instructions));
    l.map = malloc(halves * sizeof(*l.map));
    l.occupied = calloc(halves, 1);
    bool ok = l.instructions && l.map && l.occupied;
    if (!ok) a32_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "instruction allocation", input->address);
    if (ok) {
        for (size_t i = 0; i < halves; i++) l.map[i] = XDC_IR_NONE;
        ok = a32_decode(&l);
    }
    /* Address order makes block0 the entry despite breadth-first discovery. */
    for (size_t i = 0; ok && i < halves; i++)
        if (l.map[i] != XDC_IR_NONE) {
            a32_instruction *instruction = l.instructions + l.map[i];
            instruction->block = xdc_ir_add_block(graph, input->address + i * 2);
            ok = instruction->block != XDC_IR_NONE;
            if (ok && instruction->condition < 14 && instruction->decoded.name_id != CDISASM_ARM_NAME_B) {
                instruction->body = xdc_ir_add_block(graph, UINT64_C(0x100000000) | (input->address + i * 2));
                ok = instruction->body != XDC_IR_NONE;
            }
        }
    for (size_t i = 0; ok && i < l.count; i++) {
        a32_instruction *instruction = l.instructions + i;
        l.current = instruction;
        l.sequence = 0;
        const cdisasm_arm_instruction *d = &instruction->decoded;
        uint32_t next = a32_target(&l, (uint32_t)d->address + d->opcode_size);
        ok = xdc_ir_begin_block(graph, instruction->block);
        if (ok && instruction->body != XDC_IR_NONE)
            ok = next != XDC_IR_NONE && xdc_ir_branch(graph, a32_condition(&l, instruction->condition), instruction->body, next) &&
                 xdc_ir_begin_block(graph, instruction->body);
        if (ok) ok = a32_lift_instruction(&l);
        if (ok && graph->blocks[graph->current_block].terminator == XDC_IR_OPEN) ok = next != XDC_IR_NONE && xdc_ir_jump(graph, next);
        if (!ok)
            a32_error(&l, graph->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, graph->error ? "resource-limit" : "unsupported-semantics",
                      graph->error ? graph->error : "instruction semantics", (uint32_t)d->address);
    }
    if (!ok && result && result->status == XXDECOMPILER_OK)
        a32_error(&l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", graph->error ? graph->error : "graph construction", input->address);
    free(l.instructions);
    free(l.map);
    free(l.occupied);
    return ok;
}
