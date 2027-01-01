/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_arm32_c.h"
#include <xxdecompiler/xxdecompiler_source.h>
#include "xxdecompiler_internal.h"
#include "xxdecompiler_pseudoc_ordered.h"
#include <cdisasm/cdisasm_arm.h>
#include <cdisasm/cdisasm_format.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { C32_NONE = -1, C32_LINE = 64 };
typedef enum c32_role {
    C32_PLAIN,  /* Unconditional, or a conditional jump alone. */
    C32_SELECT, /* Begins a run of conditional instructions that only compute values. */
    C32_BRANCH, /* Begins one with other effects: its two sides are blocks. */
    C32_MEMBER  /* Of such a run. */
} c32_role;
typedef struct c32_op {
    xdc_a32_op o;
    int next, before; /* The instruction run on into, and the one run on from. */
    uint8_t role, update;
    unsigned run;     /* Members, from the first. */
    int table;
    bool targeted;    /* Reached by a jump. */
    bool zero_test;   /* LSR #5 of a count of leading zeros. */
    uint32_t block, body;
} c32_op;
typedef struct c32_switch {
    int at;
    xdc_ir_id selector;
    xdc_arm64_table table;
    uint32_t helpers[XDC_ARM64_CASES];
} c32_switch;
typedef struct c32 {
    const xdc_arm32c_input *input;
    xdc_ir_graph *g;
    xxdecompiler_result *diagnostic;
    c32_op *ops;
    int count;
    int *map; /* By halfword. */
    size_t halves;
    c32_switch **switches;
    int switch_count;
    const c32_op *at;
    const c32_op *head; /* The instruction whose block a run is computed in. */
    uint32_t sequence;
    const char *why;
    /* A run of conditional values being computed. */
    bool saving;
    uint64_t touched;
    xdc_ir_id saved[XDC_A32C_VARIABLES];
    /* D registers used as such, those whose upper single is used, and those
     * that only hold singles: each half has its own variable then, the upper
     * one that of D16 and up, which nothing else uses. */
    uint32_t whole, upper, split;
} c32;

static xdc_ir_type c32_type(unsigned bits)
{
    xdc_ir_type t = {0};
    t.bits = bits;
    return t;
}
static xdc_ir_type c32_signed(unsigned bits)
{
    xdc_ir_type t = c32_type(bits);
    t.is_signed = true;
    return t;
}
static xdc_ir_type c32_float(unsigned bits)
{
    xdc_ir_type t = c32_type(bits);
    t.kind = XDC_IR_FLOAT;
    return t;
}
static xdc_ir_type c32_state(void)
{
    xdc_ir_type t = {0};
    t.kind = XDC_IR_MEMORY;
    return t;
}
static bool c32_error(c32 *l, xxdecompiler_status status, const char *category, const char *message, uint32_t address)
{
    xxdecompiler_result *r = l->diagnostic;
    xdc_fail(r, status, address - l->input->address, "ARM32: %s", message);
    if (r) {
        snprintf(r->detail.phase, sizeof(r->detail.phase), "arm32-lifting");
        snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
        r->detail.has_instruction = true;
        r->detail.instruction_address = address;
        const xdc_arm32_code *code = l->input->code;
        const xdc_arm64_code *image = &code->image;
        if (address >= image->address && address - image->address < image->size) {
            const size_t at = (size_t)(address - image->address);
            cdisasm_arm_instruction insn;
            if (cdisasm_arm_decode(CDISASM_ARM_CPU_ANY, code->thumb ? CDISASM_ARM_MODE_T32 : CDISASM_ARM_MODE_A32,
                                  image->code + at, image->size - at, address, NULL, &insn) && !insn.last_error_id) {
                r->detail.has_opcode = true;
                r->detail.opcode_id = insn.name_id;
                cdisasm_arm_format(&insn, 0, r->detail.opcode, sizeof(r->detail.opcode));
            }
        }
    }
    return false;
}
static xdc_ir_origin c32_origin(c32 *l)
{
    const c32_op *at = l->head ? l->head : l->at;
    const xdc_ir_origin origin = {at ? at->o.address : l->input->address, l->sequence++, 0};
    return origin;
}
static xdc_ir_id c32_make(c32 *l, xdc_ir_op op, xdc_ir_type type, const xdc_ir_id *in, size_t count, uint64_t immediate)
{
    for (size_t i = 0; i < count; i++)
        if (in[i] == XDC_IR_NONE) return XDC_IR_NONE;
    return xdc_ir_make(l->g, op, type, in, count, immediate, c32_origin(l));
}
static xdc_ir_id c32_const(c32 *l, unsigned bits, uint64_t value)
{
    return xdc_ir_constant(l->g, bits, value & xdc_pc_width_mask(bits));
}
static xdc_ir_id c32_two(c32 *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    const xdc_ir_id in[] = {a, b};
    return c32_make(l, op, c32_type(bits), in, 2, 0);
}
static xdc_ir_id c32_by(c32 *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, uint64_t constant)
{
    if (!constant && (op == XDC_IR_SHL || op == XDC_IR_LSHR || op == XDC_IR_ASHR || op == XDC_IR_ADD)) return a;
    return c32_two(l, op, bits, a, c32_const(l, bits, constant));
}
static xdc_ir_id c32_one(c32 *l, xdc_ir_op op, unsigned bits, xdc_ir_id a)
{
    return c32_make(l, op, c32_type(bits), &a, 1, 0);
}
static xdc_ir_id c32_flip(c32 *l, xdc_ir_id a)
{
    return c32_by(l, XDC_IR_XOR, 1, a, 1);
}
static xdc_ir_id c32_choose(c32 *l, unsigned bits, xdc_ir_id condition, xdc_ir_id yes, xdc_ir_id no)
{
    const xdc_ir_id in[] = {condition, yes, no};
    return c32_make(l, XDC_IR_SELECT, c32_type(bits), in, 3, 0);
}
static xdc_ir_id c32_undefined(c32 *l, unsigned bits, const xdc_ir_id *prior)
{
    return c32_make(l, XDC_IR_UNDEFINED, c32_type(bits), prior, prior ? 1 : 0, 0);
}
static bool c32_put(c32 *l, unsigned variable, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    if (l->saving && !(l->touched >> variable & 1)) {
        l->touched |= UINT64_C(1) << variable;
        l->saved[variable] = xdc_ir_read(l->g, variable);
    }
    return xdc_ir_write(l->g, variable, value);
}
static uint32_t c32_pc(const c32 *l)
{
    return l->at->o.address + (l->input->code->thumb ? 4 : 8);
}
static xdc_ir_id c32_get(c32 *l, unsigned reg)
{
    return reg == 15 ? c32_const(l, 32, c32_pc(l)) : xdc_ir_read(l->g, reg);
}
static bool c32_set(c32 *l, unsigned reg, xdc_ir_id value)
{
    return reg < 15 && c32_put(l, reg, value);
}
static xdc_ir_id c32_join(c32 *l, xdc_ir_id low, xdc_ir_id high)
{
    return c32_two(l, XDC_IR_OR, 64, c32_by(l, XDC_IR_SHL, 64, c32_one(l, XDC_IR_ZEXT, 64, high), 32), c32_one(l, XDC_IR_ZEXT, 64, low));
}
static bool c32_split(c32 *l, unsigned low, unsigned high, xdc_ir_id value)
{
    return c32_set(l, low, c32_one(l, XDC_IR_TRUNC, 32, value)) && c32_set(l, high, c32_make(l, XDC_IR_EXTRACT, c32_type(32), &value, 1, 32));
}

/* ---- Flags -------------------------------------------------------------- */

static xdc_ir_id c32_condition(c32 *l, unsigned condition)
{
    const xdc_ir_id n = xdc_ir_read(l->g, XDC_A32_N), z = xdc_ir_read(l->g, XDC_A32_Z), c = xdc_ir_read(l->g, XDC_A32_C), v = xdc_ir_read(l->g, XDC_A32_V);
    xdc_ir_id result;
    switch (condition >> 1) {
        case 0: result = z; break;
        case 1: result = c; break;
        case 2: result = n; break;
        case 3: result = v; break;
        case 4: result = c32_two(l, XDC_IR_AND, 1, c, c32_flip(l, z)); break;
        case 5: result = c32_two(l, XDC_IR_EQ, 1, n, v); break;
        case 6: result = c32_two(l, XDC_IR_AND, 1, c32_flip(l, z), c32_two(l, XDC_IR_EQ, 1, n, v)); break;
        default: return c32_const(l, 1, 1);
    }
    return condition & 1 ? c32_flip(l, result) : result;
}
static xdc_ir_id c32_bit(c32 *l, xdc_ir_id value, unsigned bit)
{
    return c32_make(l, XDC_IR_EXTRACT, c32_type(1), &value, 1, bit);
}
static bool c32_sign_zero(c32 *l, xdc_ir_id value)
{
    return c32_put(l, XDC_A32_N, c32_bit(l, value, 31)) && c32_put(l, XDC_A32_Z, c32_two(l, XDC_IR_EQ, 1, value, c32_const(l, 32, 0)));
}
static bool c32_flags(c32 *l, xdc_ir_id left, xdc_ir_id right, xdc_ir_id value, bool minus)
{
    xdc_ir_id carry = c32_two(l, minus ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, 1, left, right);
    if (minus) carry = c32_flip(l, carry);
    return c32_put(l, XDC_A32_N, c32_bit(l, value, 31)) && c32_put(l, XDC_A32_Z, minus ? c32_two(l, XDC_IR_EQ, 1, left, right) : c32_two(l, XDC_IR_EQ, 1, value, c32_const(l, 32, 0))) &&
           c32_put(l, XDC_A32_C, carry) && c32_put(l, XDC_A32_V, c32_two(l, minus ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW, 1, left, right));
}
/* ADC and SBC. */
static bool c32_with_carry(c32 *l, unsigned rd, xdc_ir_id left, xdc_ir_id right, bool minus, bool flags)
{
    xdc_ir_id in = xdc_ir_read(l->g, XDC_A32_C);
    if (minus) in = c32_flip(l, in);
    in = c32_one(l, XDC_IR_ZEXT, 32, in);
    const xdc_ir_op op = minus ? XDC_IR_SUB : XDC_IR_ADD, out = minus ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY;
    const xdc_ir_id part = c32_two(l, op, 32, left, right), value = c32_two(l, op, 32, part, in);
    if (rd != 15 && !c32_set(l, rd, value)) return false;
    if (!flags) return value != XDC_IR_NONE;
    xdc_ir_id carry = c32_two(l, XDC_IR_OR, 1, c32_two(l, out, 1, left, right), c32_two(l, out, 1, part, in));
    if (minus) carry = c32_flip(l, carry);
    /* The signs differ from the result's where they may, and do. */
    xdc_ir_id over = c32_two(l, XDC_IR_AND, 32, c32_two(l, XDC_IR_XOR, 32, left, value), minus ? c32_two(l, XDC_IR_XOR, 32, left, right) : c32_two(l, XDC_IR_XOR, 32, right, value));
    return c32_sign_zero(l, value) && c32_put(l, XDC_A32_C, carry) && c32_put(l, XDC_A32_V, c32_bit(l, over, 31));
}

/* ---- Integer instructions ----------------------------------------------- */

/* A shift whose count comes from a register: its low byte counts, and more
 * than the width leaves nothing. */
static xdc_ir_id c32_shifted(c32 *l, unsigned kind, unsigned bits, xdc_ir_id value, xdc_ir_id by)
{
    const xdc_ir_op op = kind == 0 ? XDC_IR_SHL : kind == 1 ? XDC_IR_LSHR : XDC_IR_ASHR;
    const xdc_ir_id inside = c32_by(l, XDC_IR_AND, 32, by, bits - 1);
    if (kind == 3)
        return c32_two(l, XDC_IR_OR, bits, c32_two(l, XDC_IR_LSHR, bits, value, inside),
                       c32_two(l, XDC_IR_SHL, bits, value, c32_by(l, XDC_IR_AND, 32, c32_two(l, XDC_IR_SUB, 32, c32_const(l, 32, 0), by), bits - 1)));
    const xdc_ir_id count = c32_by(l, XDC_IR_AND, 32, by, 255);
    return c32_choose(l, bits, c32_two(l, XDC_IR_ULT, 1, count, c32_const(l, 32, bits)), c32_two(l, op, bits, value, inside),
                      kind == 2 ? c32_by(l, XDC_IR_ASHR, bits, value, bits - 1) : c32_const(l, bits, 0));
}
/* Operand 2, and the carry it gives an instruction that sets the flags. */
static xdc_ir_id c32_operand(c32 *l, xdc_ir_id *carry)
{
    const xdc_a32_op *o = &l->at->o;
    if (carry) *carry = XDC_IR_NONE;
    if (o->immediate) {
        if (carry && o->carry) *carry = c32_const(l, 1, o->carry == 2);
        return c32_const(l, 32, (uint32_t)o->imm);
    }
    const xdc_ir_id value = c32_get(l, o->rm);
    if (o->by_register) {
        if (carry) *carry = c32_undefined(l, 1, NULL);
        return c32_shifted(l, o->shift, 32, value, c32_get(l, o->rs));
    }
    if (o->shift == 4) {
        if (carry) *carry = c32_bit(l, value, 0);
        return c32_two(l, XDC_IR_OR, 32, c32_by(l, XDC_IR_LSHR, 32, value, 1), c32_by(l, XDC_IR_SHL, 32, c32_one(l, XDC_IR_ZEXT, 32, xdc_ir_read(l->g, XDC_A32_C)), 31));
    }
    if (!o->amount) return value;
    if (carry) *carry = c32_bit(l, value, o->shift == 0 ? 32u - o->amount : o->amount - 1u);
    if (o->shift == 3) return c32_two(l, XDC_IR_OR, 32, c32_by(l, XDC_IR_LSHR, 32, value, o->amount), c32_by(l, XDC_IR_SHL, 32, value, 32u - o->amount));
    if (o->amount == 32) return o->shift == 2 ? c32_by(l, XDC_IR_ASHR, 32, value, 31) : c32_const(l, 32, 0);
    return c32_by(l, o->shift == 0 ? XDC_IR_SHL : o->shift == 1 ? XDC_IR_LSHR : XDC_IR_ASHR, 32, value, o->amount);
}
static bool c32_data(c32 *l)
{
    const xdc_a32_op *o = &l->at->o;
    xdc_ir_id carry, right, left = XDC_IR_NONE, value;
    if (l->at->zero_test) {
        value = c32_one(l, XDC_IR_ZEXT, 32, c32_two(l, XDC_IR_EQ, 1, xdc_ir_read(l->g, XDC_A32C_COUNTED), c32_const(l, 32, 0)));
        return c32_set(l, o->rd, value) && (!o->flags || (c32_sign_zero(l, value) && c32_put(l, XDC_A32_C, c32_undefined(l, 1, NULL))));
    }
    right = c32_operand(l, &carry);
    if (o->op != XDC_A32_MOV && o->op != XDC_A32_MVN) left = c32_get(l, o->rn);
    switch (o->op) {
        case XDC_A32_RSB:
        case XDC_A32_RSC:
            value = left;
            left = right, right = value;
            break;
        default: break;
    }
    switch (o->op) {
        case XDC_A32_ADD:
        case XDC_A32_CMN:
        case XDC_A32_SUB:
        case XDC_A32_RSB:
        case XDC_A32_CMP: {
            const bool minus = o->op != XDC_A32_ADD && o->op != XDC_A32_CMN;
            value = c32_two(l, minus ? XDC_IR_SUB : XDC_IR_ADD, 32, left, right);
            if (o->rd != 15 && !c32_set(l, o->rd, value)) return false;
            return !o->flags || c32_flags(l, left, right, value, minus);
        }
        case XDC_A32_ADC:
        case XDC_A32_SBC:
        case XDC_A32_RSC: return c32_with_carry(l, o->rd, left, right, o->op != XDC_A32_ADC, o->flags);
        case XDC_A32_AND:
        case XDC_A32_TST: value = c32_two(l, XDC_IR_AND, 32, left, right); break;
        case XDC_A32_EOR:
        case XDC_A32_TEQ: value = c32_two(l, XDC_IR_XOR, 32, left, right); break;
        case XDC_A32_ORR: value = c32_two(l, XDC_IR_OR, 32, left, right); break;
        case XDC_A32_MOV: value = right; break;
        case XDC_A32_BIC: value = c32_two(l, XDC_IR_AND, 32, left, c32_by(l, XDC_IR_XOR, 32, right, UINT32_MAX)); break;
        case XDC_A32_MVN: value = c32_by(l, XDC_IR_XOR, 32, right, UINT32_MAX); break;
        case XDC_A32_ORN: value = c32_two(l, XDC_IR_OR, 32, left, c32_by(l, XDC_IR_XOR, 32, right, UINT32_MAX)); break;
        default: return false;
    }
    if (o->rd != 15 && !c32_set(l, o->rd, value)) return false;
    return !o->flags || (c32_sign_zero(l, value) && (carry == XDC_IR_NONE || c32_put(l, XDC_A32_C, carry)));
}
static xdc_ir_id c32_zeros(c32 *l, xdc_ir_id value)
{
    return c32_one(l, XDC_IR_CLZ, 32, value);
}
static xdc_ir_id c32_part(c32 *l, xdc_ir_id value, unsigned at, unsigned bits, bool sign)
{
    return c32_make(l, sign ? XDC_IR_SEXT : XDC_IR_ZEXT, c32_type(32), (xdc_ir_id[]){c32_make(l, XDC_IR_EXTRACT, c32_type(bits), &value, 1, at)}, 1, 0);
}
static bool c32_integer(c32 *l)
{
    const xdc_a32_op *o = &l->at->o;
    xdc_ir_id a, b, value;
    switch (o->kind) {
        case XDC_A32_NOTHING: return true;
        case XDC_A32_DATA: return o->rd != 15 || (o->op >= XDC_A32_TST && o->op <= XDC_A32_CMN) ? c32_data(l) : false;
        case XDC_A32_THREAD: return c32_set(l, o->rd, c32_make(l, XDC_IR_UNDEFINED, c32_type(32), NULL, 0, 1));
        case XDC_A32_TOP:
            value = c32_by(l, XDC_IR_AND, 32, c32_get(l, o->rd), 0xffff);
            return c32_set(l, o->rd, c32_by(l, XDC_IR_OR, 32, value, (uint64_t)(uint32_t)o->imm << 16));
        case XDC_A32_MULTIPLY:
            value = c32_two(l, XDC_IR_MUL, 32, c32_get(l, o->rn), c32_get(l, o->rm));
            if (o->ra != 15) value = c32_two(l, o->minus ? XDC_IR_SUB : XDC_IR_ADD, 32, c32_get(l, o->ra), value);
            else if (o->minus) return false;
            return c32_set(l, o->rd, value) && (!o->flags || c32_sign_zero(l, value));
        case XDC_A32_MULTIPLY_LONG: {
            const xdc_ir_op widen = o->sign ? XDC_IR_SEXT : XDC_IR_ZEXT;
            if (o->rd == o->ra || o->flags) return false;
            value = c32_two(l, XDC_IR_MUL, 64, c32_one(l, widen, 64, c32_get(l, o->rn)), c32_one(l, widen, 64, c32_get(l, o->rm)));
            if (o->more) value = c32_two(l, XDC_IR_ADD, 64, c32_join(l, c32_get(l, o->rd), c32_get(l, o->ra)), value);
            return c32_split(l, o->rd, o->ra, value);
        }
        case XDC_A32_MULTIPLY_HALF:
            a = c32_part(l, c32_get(l, o->rn), o->op & 1 ? 16 : 0, 16, true);
            b = c32_part(l, c32_get(l, o->rm), o->op & 2 ? 16 : 0, 16, true);
            value = c32_two(l, XDC_IR_MUL, 32, a, b);
            if (o->ra != 15) value = c32_two(l, XDC_IR_ADD, 32, value, c32_get(l, o->ra));
            return c32_set(l, o->rd, value);
        case XDC_A32_MULTIPLY_HIGH:
            value = c32_two(l, XDC_IR_MUL, 64, c32_one(l, XDC_IR_SEXT, 64, c32_get(l, o->rn)), c32_one(l, XDC_IR_SEXT, 64, c32_get(l, o->rm)));
            if (o->op) return false;
            if (o->ra != 15 && o->minus) value = c32_two(l, XDC_IR_SUB, 64, c32_by(l, XDC_IR_SHL, 64, c32_one(l, XDC_IR_ZEXT, 64, c32_get(l, o->ra)), 32), value);
            else if (o->minus) return false;
            value = c32_make(l, XDC_IR_EXTRACT, c32_type(32), &value, 1, 32);
            if (o->ra != 15 && !o->minus) value = c32_two(l, XDC_IR_ADD, 32, value, c32_get(l, o->ra));
            return c32_set(l, o->rd, value);
        case XDC_A32_DIVIDE: {
            const xdc_ir_id in[] = {c32_get(l, o->rn), c32_get(l, o->rm)};
            return c32_set(l, o->rd, c32_make(l, o->sign ? XDC_IR_SDIV : XDC_IR_UDIV, c32_type(32), in, 2, o->sign));
        }
        case XDC_A32_EXTEND:
            value = c32_get(l, o->rm);
            if (o->amount + o->bytes * 8u > 32) return false;
            value = c32_part(l, value, o->amount, o->bytes * 8u, o->sign);
            if (o->rn != 15) value = c32_two(l, XDC_IR_ADD, 32, c32_get(l, o->rn), value);
            return c32_set(l, o->rd, value);
        case XDC_A32_FIELD:
            value = c32_get(l, o->rn);
            if (o->amount + o->bits > 32) return false;
            if (o->bits == 8 || o->bits == 16) value = c32_part(l, value, o->amount, o->bits, o->sign);
            else if (o->sign) value = c32_by(l, XDC_IR_ASHR, 32, c32_by(l, XDC_IR_SHL, 32, value, 32u - o->amount - o->bits), 32u - o->bits);
            else value = o->bits == 32 ? value : c32_by(l, XDC_IR_AND, 32, c32_by(l, XDC_IR_LSHR, 32, value, o->amount), (UINT64_C(1) << o->bits) - 1);
            return c32_set(l, o->rd, value);
        case XDC_A32_INSERT: {
            const uint32_t mask = (uint32_t)(((UINT64_C(1) << o->bits) - 1) << o->amount);
            value = mask == UINT32_MAX ? c32_const(l, 32, 0) : c32_by(l, XDC_IR_AND, 32, c32_get(l, o->rd), ~mask);
            if (o->rn != 15) value = c32_two(l, XDC_IR_OR, 32, value, c32_by(l, XDC_IR_AND, 32, c32_by(l, XDC_IR_SHL, 32, c32_get(l, o->rn), o->amount), mask));
            return c32_set(l, o->rd, value);
        }
        case XDC_A32_REVERSE: {
            const xdc_ir_id in = c32_get(l, o->rm), bytes[4] = {in, in, in, in};
            if (o->op == 2) return c32_set(l, o->rd, c32_one(l, XDC_IR_RBIT, 32, in));
            if (o->op == 3) value = c32_one(l, XDC_IR_SEXT, 32, c32_make(l, XDC_IR_BYTE_JOIN, c32_type(16), bytes, 2, 1));
            else value = c32_make(l, XDC_IR_BYTE_JOIN, c32_type(32), bytes, 4, o->op ? 1 | 0 << 3 | 3 << 6 | 2 << 9 : 3 | 2 << 3 | 1 << 6 | 0 << 9);
            return c32_set(l, o->rd, value);
        }
        case XDC_A32_ZEROS:
            value = c32_get(l, o->rm);
            return c32_put(l, XDC_A32C_COUNTED, value) && c32_set(l, o->rd, c32_zeros(l, value));
        case XDC_A32_SATURATE: {
            /* The input comparison is signed even when the result is unsigned. */
            const uint32_t limit = UINT32_C(1) << (o->bits - o->sign);
            const xdc_ir_id low = c32_const(l, 32, o->sign ? 0u - limit : 0), high = c32_const(l, 32, limit - 1);
            value = c32_get(l, o->rm);
            if (o->amount) value = c32_by(l, o->shift ? XDC_IR_ASHR : XDC_IR_SHL, 32, value, o->amount == 32 ? 31 : o->amount);
            const xdc_ir_id upper[] = {c32_two(l, XDC_IR_SLT, 1, high, value), high, value};
            const xdc_ir_id lower[] = {c32_two(l, XDC_IR_SLT, 1, value, low), low, c32_make(l, XDC_IR_SELECT, c32_signed(32), upper, 3, 0)};
            return c32_set(l, o->rd, c32_make(l, XDC_IR_SELECT, c32_signed(32), lower, 3, 0));
        }
        case XDC_A32_PACK:
            a = c32_get(l, o->rn), b = c32_get(l, o->rm);
            if (o->op) value = c32_two(l, XDC_IR_OR, 32, c32_by(l, XDC_IR_AND, 32, a, 0xffff0000u), c32_by(l, XDC_IR_AND, 32, c32_by(l, XDC_IR_ASHR, 32, b, o->amount == 32 ? 31 : o->amount), 0xffff));
            else value = c32_two(l, XDC_IR_OR, 32, c32_by(l, XDC_IR_AND, 32, a, 0xffff), c32_by(l, XDC_IR_AND, 32, c32_by(l, XDC_IR_SHL, 32, b, o->amount), 0xffff0000u));
            return c32_set(l, o->rd, value);
        default: return false;
    }
}

/* ---- Memory ------------------------------------------------------------- */

static xdc_ir_id c32_load(c32 *l, xdc_ir_id address, unsigned bits)
{
    const xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_A32_MEMORY), address};
    const xdc_ir_id value = c32_make(l, XDC_IR_LOAD, c32_type(bits), in, 2, 0);
    if (value != XDC_IR_NONE) l->g->nodes[value].effects = XDC_IR_EFFECT_READ;
    return value;
}
static bool c32_store(c32 *l, xdc_ir_id address, xdc_ir_id value)
{
    const xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_A32_MEMORY), address, value};
    const xdc_ir_id token = c32_make(l, XDC_IR_STORE, c32_state(), in, 3, 0);
    if (token == XDC_IR_NONE) return false;
    l->g->nodes[token].effects = XDC_IR_EFFECT_WRITE;
    return xdc_ir_write(l->g, XDC_A32_MEMORY, token);
}
static bool c32_transfer(c32 *l)
{
    const xdc_a32_op *o = &l->at->o;
    if (o->kind == XDC_A32_MANY) {
        unsigned count = 0;
        xdc_ir_id values[16];
        for (unsigned i = 0; i < 16; i++) count += o->list >> i & 1;
        const uint32_t whole = o->minus ? 0u - count * 4 : count * 4, first = o->minus ? 0u - count * 4 + (o->before ? 0 : 4) : o->before ? 4 : 0;
        const xdc_ir_id base = c32_get(l, o->rn);
        unsigned k = 0;
        for (unsigned i = 0; i < 16; i++) {
            if (!(o->list >> i & 1)) continue;
            const xdc_ir_id at = c32_by(l, XDC_IR_ADD, 32, base, first + 4 * k++);
            if (o->load) values[i] = c32_load(l, at, 32);
            else if (!c32_store(l, at, c32_get(l, i))) return false;
            if (o->load && values[i] == XDC_IR_NONE) return false;
        }
        if (!o->load && o->back && o->list >> o->rn & 1 && o->list & ((1u << o->rn) - 1)) return false; /* What is stored is unknown. */
        if (o->back && !c32_set(l, o->rn, c32_by(l, XDC_IR_ADD, 32, base, whole))) return false;
        for (unsigned i = 0; o->load && i < 16; i++)
            if (o->list >> i & 1 && !c32_set(l, i == 15 ? 14 : i, values[i])) return false; /* PC: the return link. */
        return true;
    }
    const unsigned bits = o->bytes * 8u, count = o->kind == XDC_A32_PAIR ? 2 : 1;
    if (o->rn == 15 && o->immediate && o->load) { /* The literal pool. */
        for (unsigned i = 0; i < count; i++) {
            uint64_t value;
            const uint32_t at = (c32_pc(l) & ~3u) + (uint32_t)o->imm + i * 4;
            const xdc_arm32_code *code = l->input->code;
            if (!xdc_a32_literal(code, at, o->bytes, &value)) return false;
            for (size_t j = 0; j < code->tls_count; j++)
                if (code->tls[j].literal == at) {
                    if (bits != 32 || count != 1) return false;
                    /* Keep the layout address separate from the unknown offset.
                     * Only a matching memory access can use the address. */
                    const xdc_ir_id object = c32_const(l, 32, code->tls[j].object);
                    return object != XDC_IR_NONE && c32_set(l, o->rd, c32_make(l, XDC_IR_UNDEFINED, c32_type(32), NULL, 0, 2 + (uint64_t)object));
                }
            if (o->sign && value >> (bits - 1) & 1) value |= ~xdc_pc_width_mask(bits);
            if (!c32_set(l, i ? o->ra : o->rd, c32_const(l, 32, value))) return false;
        }
        return true;
    }
    const xdc_ir_id base = o->rn == 15 ? c32_const(l, 32, c32_pc(l) & ~3u) : c32_get(l, o->rn);
    const xdc_ir_id moved = o->immediate ? c32_by(l, XDC_IR_ADD, 32, base, (uint32_t)o->imm) : c32_two(l, o->minus ? XDC_IR_SUB : XDC_IR_ADD, 32, base, c32_operand(l, NULL));
    const xdc_ir_id address = o->before ? moved : base;
    xdc_ir_id values[2];
    for (unsigned i = 0; i < count; i++) {
        const xdc_ir_id at = c32_by(l, XDC_IR_ADD, 32, address, i * 4);
        const unsigned reg = i ? o->ra : o->rd;
        if (o->load) {
            values[i] = c32_load(l, at, bits);
            if (values[i] == XDC_IR_NONE) return false;
        } else {
            if (reg == 15) return false;
            const xdc_ir_id value = c32_get(l, reg);
            if (!c32_store(l, at, bits == 32 ? value : c32_one(l, XDC_IR_TRUNC, bits, value))) return false;
        }
    }
    if (o->back && !c32_set(l, o->rn, moved)) return false;
    for (unsigned i = 0; o->load && i < count; i++) {
        const unsigned reg = i ? o->ra : o->rd;
        if (!c32_set(l, reg == 15 ? 14 : reg, bits == 32 ? values[i] : c32_one(l, o->sign ? XDC_IR_SEXT : XDC_IR_ZEXT, 32, values[i]))) return false;
    }
    return true;
}

/* ---- Floating point and vectors ----------------------------------------- */

static xdc_ir_id c32_cast(c32 *l, xdc_ir_id value, xdc_ir_type type)
{
    return c32_make(l, XDC_IR_BITCAST, type, &value, 1, 0);
}
static xdc_ir_id c32_raw(c32 *l, unsigned reg, bool dbl)
{
    if (dbl) l->whole |= UINT32_C(1) << reg;
    else {
        if (reg & 1) l->upper |= UINT32_C(1) << reg / 2;
        if (l->split >> reg / 2 & 1) return c32_one(l, XDC_IR_TRUNC, 32, xdc_ir_read(l->g, XDC_A32C_D0 + reg / 2 + (reg & 1) * 16));
    }
    const xdc_ir_id whole = xdc_ir_read(l->g, XDC_A32C_D0 + (dbl ? reg : reg / 2));
    if (dbl) return whole;
    return reg & 1 ? c32_make(l, XDC_IR_EXTRACT, c32_type(32), &whole, 1, 32) : c32_one(l, XDC_IR_TRUNC, 32, whole);
}
static xdc_ir_id c32_real(c32 *l, unsigned reg, bool dbl)
{
    return c32_cast(l, c32_raw(l, reg, dbl), c32_float(dbl ? 64 : 32));
}
static bool c32_set_real(c32 *l, unsigned reg, bool dbl, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    if (l->g->nodes[value].type.kind == XDC_IR_FLOAT) value = c32_cast(l, value, c32_type(dbl ? 64 : 32));
    if (dbl) l->whole |= UINT32_C(1) << reg;
    else {
        if (reg & 1) l->upper |= UINT32_C(1) << reg / 2;
        if (l->split >> reg / 2 & 1) return c32_put(l, XDC_A32C_D0 + reg / 2 + (reg & 1) * 16, c32_one(l, XDC_IR_ZEXT, 64, value));
        const xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_A32C_D0 + reg / 2), value};
        value = c32_make(l, XDC_IR_INSERT, c32_type(64), in, 2, reg & 1 ? 32 : 0);
    }
    return c32_put(l, XDC_A32C_D0 + (dbl ? reg : reg / 2), value);
}
/* One operation of the floating environment. */
static xdc_ir_id c32_fp(c32 *l, xdc_ir_op op, xdc_ir_type type, const xdc_ir_id *values, size_t count, uint64_t immediate)
{
    xdc_ir_id in[4] = {xdc_ir_read(l->g, XDC_A32C_FP_STATE)};
    for (size_t i = 0; i < count; i++) in[i + 1] = values[i];
    const xdc_ir_id result = c32_make(l, op, type, in, count + 1, immediate);
    const xdc_ir_id after[] = {in[0], result};
    return result != XDC_IR_NONE && xdc_ir_write(l->g, XDC_A32C_FP_STATE, c32_make(l, XDC_IR_FP_STATE_AFTER, c32_state(), after, 2, 0)) ? result : XDC_IR_NONE;
}
static xdc_ir_id c32_fp_two(c32 *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    const xdc_ir_id in[] = {a, b};
    return c32_fp(l, op, c32_float(bits), in, 2, 0);
}
/* VCVT: what the integer has no room for gives its nearest value, and what is
 * no number 0. C leaves both undefined, so the value is brought into range
 * first, as a double, which holds every limit. */
static xdc_ir_id c32_to_integer(c32 *l, xdc_ir_id value, bool sign, bool dbl)
{
    const uint64_t low = sign ? UINT64_C(0xc1e0000000000000) : 0, high = sign ? UINT64_C(0x41dfffffffc00000) : UINT64_C(0x41efffffffe00000);
    if (!dbl) value = c32_fp(l, XDC_IR_FP_F_TO_F, c32_float(64), &value, 1, 0);
    const xdc_ir_id under[] = {value, c32_cast(l, c32_const(l, 64, low), c32_float(64))}, over[] = {value, c32_cast(l, c32_const(l, 64, high), c32_float(64))};
    const xdc_ir_id first = c32_fp(l, XDC_IR_FP_COMPARE, c32_type(8), under, 2, 1), second = c32_fp(l, XDC_IR_FP_COMPARE, c32_type(8), over, 2, 1);
    /* The lowest bit of a comparison: less, or not comparable; the next: not comparable. */
    const xdc_ir_id zero = c32_cast(l, c32_const(l, 64, 0), c32_float(64)), least[] = {c32_bit(l, first, 1), zero, under[1]};
    const xdc_ir_id most[] = {c32_bit(l, second, 0), value, over[1]};
    const xdc_ir_id in[] = {c32_bit(l, first, 0), low ? c32_make(l, XDC_IR_SELECT, c32_float(64), least, 3, 0) : zero, c32_make(l, XDC_IR_SELECT, c32_float(64), most, 3, 0)};
    value = c32_make(l, XDC_IR_SELECT, c32_float(64), in, 3, 0);
    value = c32_fp(l, XDC_IR_FP_F_TO_I, c32_signed(sign ? 32 : 64), &value, 1, 1);
    return sign ? value : c32_one(l, XDC_IR_TRUNC, 32, value);
}
static xdc_ir_id c32_negated(c32 *l, xdc_ir_id value, unsigned bits)
{
    return c32_cast(l, c32_by(l, XDC_IR_XOR, bits, c32_cast(l, value, c32_type(bits)), UINT64_C(1) << (bits - 1)), c32_float(bits));
}
static xdc_ir_id c32_from_integer(c32 *l, xdc_ir_id value, bool sign, unsigned bits)
{
    if (!sign) value = c32_one(l, XDC_IR_ZEXT, 64, value);
    value = c32_make(l, XDC_IR_COPY, c32_signed(sign ? 32 : 64), &value, 1, 0);
    return c32_fp(l, XDC_IR_FP_I_TO_F, c32_float(bits), &value, 1, 0);
}
static xdc_ir_id c32_lane(c32 *l, unsigned d, unsigned i, unsigned size)
{
    l->whole |= UINT32_C(1) << (d + i * size / 64);
    const xdc_ir_id whole = xdc_ir_read(l->g, XDC_A32C_D0 + d + i * size / 64);
    return size == 64 ? whole : c32_make(l, XDC_IR_EXTRACT, c32_type(size), &whole, 1, i * size % 64);
}
static bool c32_set_lanes(c32 *l, unsigned d, const xdc_ir_id *lanes, unsigned count, unsigned size)
{
    for (unsigned k = 0; k < count * size / 64; k++) {
        xdc_ir_id whole = size == 64 ? lanes[k] : c32_const(l, 64, 0);
        for (unsigned i = 0; size < 64 && i < 64 / size; i++) {
            const xdc_ir_id in[] = {whole, lanes[k * (64 / size) + i]};
            whole = c32_make(l, XDC_IR_INSERT, c32_type(64), in, 2, i * size);
        }
        l->whole |= UINT32_C(1) << (d + k);
        if (!c32_put(l, XDC_A32C_D0 + d + k, whole)) return false;
    }
    return true;
}
static xdc_ir_id c32_lane_value(c32 *l, unsigned op, unsigned size, bool sign, xdc_ir_id a, xdc_ir_id b, xdc_ir_id d)
{
    const xdc_ir_id ones = c32_const(l, size, UINT64_MAX), none = c32_const(l, size, 0);
    switch (op) {
        case XDC_A32_LSHIFT: { /* VSHL.U32: signed low byte, negative means right. */
            const xdc_ir_id left = c32_by(l, XDC_IR_AND, size, a, 255);
            const xdc_ir_id right = c32_by(l, XDC_IR_AND, size, c32_two(l, XDC_IR_SUB, size, none, left), 255);
            const xdc_ir_id count = c32_const(l, size, size);
            const xdc_ir_id ls = c32_two(l, XDC_IR_SHL, size, b, c32_by(l, XDC_IR_AND, size, left, size - 1));
            const xdc_ir_id rs = c32_two(l, XDC_IR_LSHR, size, b, c32_by(l, XDC_IR_AND, size, right, size - 1));
            return c32_choose(l, size, c32_two(l, XDC_IR_ULT, 1, left, count), ls,
                              c32_choose(l, size, c32_two(l, XDC_IR_ULT, 1, right, count), rs, none));
        }
        case XDC_A32_LPADD:
        case XDC_A32_LADD: return c32_two(l, XDC_IR_ADD, size, a, b);
        case XDC_A32_LSUB: return c32_two(l, XDC_IR_SUB, size, a, b);
        case XDC_A32_LMUL: return c32_two(l, XDC_IR_MUL, size, a, b);
        case XDC_A32_LMLA: return c32_two(l, XDC_IR_ADD, size, d, c32_two(l, XDC_IR_MUL, size, a, b));
        case XDC_A32_LMLS: return c32_two(l, XDC_IR_SUB, size, d, c32_two(l, XDC_IR_MUL, size, a, b));
        case XDC_A32_LEQ: return c32_choose(l, size, c32_two(l, XDC_IR_EQ, 1, a, b), ones, none);
        case XDC_A32_LTST: return c32_choose(l, size, c32_two(l, XDC_IR_NE, 1, c32_two(l, XDC_IR_AND, size, a, b), none), ones, none);
        case XDC_A32_LGT: return c32_choose(l, size, c32_two(l, sign ? XDC_IR_SLT : XDC_IR_ULT, 1, b, a), ones, none);
        case XDC_A32_LGE: return c32_choose(l, size, c32_two(l, sign ? XDC_IR_SLE : XDC_IR_ULE, 1, b, a), ones, none);
        case XDC_A32_LPMAX:
        case XDC_A32_LMAX: return c32_choose(l, size, c32_two(l, sign ? XDC_IR_SLT : XDC_IR_ULT, 1, b, a), a, b);
        case XDC_A32_LPMIN:
        case XDC_A32_LMIN: return c32_choose(l, size, c32_two(l, sign ? XDC_IR_SLT : XDC_IR_ULT, 1, a, b), a, b);
        default: return XDC_IR_NONE;
    }
}
static bool c32_lanes(c32 *l, const xdc_a32_vector *v)
{
    xdc_ir_id out[16];
    const unsigned size = v->kind == XDC_A32_V_BITS || v->kind == XDC_A32_V_PATTERN ? 64 : v->kind == XDC_A32_V_EXTRACT ? 8 : v->size;
    const unsigned count = v->count * 64u / size;
    if (v->kind == XDC_A32_V_EXTRACT && !(v->index & 3)) { /* By words. */
        for (unsigned i = 0; i < v->count * 2u; i++) {
            const unsigned k = i + v->index / 4u;
            out[i] = c32_lane(l, k < v->count * 2u ? v->n : v->m, k % (v->count * 2u), 32);
        }
        return c32_set_lanes(l, v->d, out, v->count * 2u, 32);
    }
    for (unsigned i = 0; i < count; i++) {
        xdc_ir_id a, b, d;
        switch (v->kind) {
            case XDC_A32_V_WIDEN:
                b = c32_lane(l, v->m, i, size / 2);
                b = c32_one(l, v->sign ? XDC_IR_SEXT : XDC_IR_ZEXT, size, b);
                out[i] = v->op ? c32_two(l, XDC_IR_ADD, size, c32_lane(l, v->n, i, size), b) : b;
                break;
            case XDC_A32_V_SAME:
                if (v->op >= XDC_A32_LPADD) {
                    const unsigned from = i < count / 2 ? v->n : v->m, at = i % (count / 2) * 2;
                    a = c32_lane(l, from, at, size), b = c32_lane(l, from, at + 1, size), d = XDC_IR_NONE;
                } else a = c32_lane(l, v->n, i, size), b = c32_lane(l, v->m, i, size), d = v->op == XDC_A32_LMLA || v->op == XDC_A32_LMLS ? c32_lane(l, v->d, i, size) : XDC_IR_NONE;
                out[i] = c32_lane_value(l, v->op, size, v->sign, a, b, d);
                break;
            case XDC_A32_V_BITS: {
                a = c32_lane(l, v->n, i, 64), b = c32_lane(l, v->m, i, 64);
                if (v->op == 4 && v->n == v->m) out[i] = c32_const(l, 64, 0);
                else if (v->op < 5) {
                    if (v->op == 1 || v->op == 3) b = c32_by(l, XDC_IR_XOR, 64, b, UINT64_MAX);
                    out[i] = v->op >= 2 && v->op < 4 && v->n == v->m && v->op == 2 ? a : c32_two(l, v->op < 2 ? XDC_IR_AND : v->op < 4 ? XDC_IR_OR : XDC_IR_XOR, 64, a, b);
                } else { /* BSL, BIT, BIF choose by a mask. */
                    d = c32_lane(l, v->d, i, 64);
                    const xdc_ir_id mask = v->op == 5 ? d : b, yes = v->op == 7 ? d : a, no = v->op == 5 ? b : v->op == 6 ? d : a;
                    out[i] = c32_two(l, XDC_IR_OR, 64, c32_two(l, XDC_IR_AND, 64, yes, mask), c32_two(l, XDC_IR_AND, 64, no, c32_by(l, XDC_IR_XOR, 64, mask, UINT64_MAX)));
                }
                break;
            }
            case XDC_A32_V_PATTERN:
                if (!v->op) out[i] = c32_const(l, 64, v->value);
                else out[i] = c32_by(l, v->op == 1 ? XDC_IR_OR : XDC_IR_AND, 64, c32_lane(l, v->d, i, 64), v->op == 1 ? v->value : ~v->value);
                break;
            case XDC_A32_V_SHIFT:
                a = c32_lane(l, v->m, i, size);
                if (v->op == 2) out[i] = c32_by(l, XDC_IR_SHL, size, a, v->amount);
                else if (v->amount == size) out[i] = v->sign ? c32_by(l, XDC_IR_ASHR, size, a, size - 1) : c32_const(l, size, 0);
                else out[i] = c32_by(l, v->sign ? XDC_IR_ASHR : XDC_IR_LSHR, size, a, v->amount);
                if (v->op == 1) out[i] = c32_two(l, XDC_IR_ADD, size, c32_lane(l, v->d, i, size), out[i]);
                break;
            case XDC_A32_V_EXTRACT: out[i] = c32_lane(l, i + v->index < count ? v->n : v->m, (i + v->index) % count, 8); break;
            case XDC_A32_V_DUP: out[i] = c32_lane(l, v->m, v->index, size); break;
            case XDC_A32_V_CORE_DUP:
                a = c32_get(l, v->rt);
                out[i] = size == 32 ? a : c32_one(l, XDC_IR_TRUNC, size, a);
                break;
            case XDC_A32_V_LANE:
                a = c32_lane(l, v->m, v->op ? i : i ^ (v->amount / size - 1), size);
                if (v->op == 0) out[i] = a;
                else if (v->op == 1) out[i] = c32_by(l, XDC_IR_XOR, size, a, UINT64_MAX);
                else {
                    out[i] = c32_two(l, XDC_IR_SUB, size, c32_const(l, size, 0), a);
                    if (v->op == 3) out[i] = c32_choose(l, size, c32_two(l, XDC_IR_SLT, 1, a, c32_const(l, size, 0)), out[i], a);
                }
                break;
            default: return false;
        }
    }
    return c32_set_lanes(l, v->d, out, count, size);
}
static bool c32_vector_memory(c32 *l, const xdc_a32_vectors *t)
{
    xdc_ir_id values[32];
    const unsigned bytes = t->lane_bytes ? t->lane_bytes : t->single ? 4 : 8;
    if (t->rn == 15) {
        uint64_t value;
        if (!t->load || t->back || !xdc_a32_literal(l->input->code, (c32_pc(l) & ~3u) + (uint32_t)t->offset, bytes, &value)) return false;
        return c32_set_real(l, t->first, !t->single, c32_const(l, bytes * 8, value));
    }
    const xdc_ir_id base = c32_get(l, t->rn);
    for (unsigned i = 0; i < t->count; i++) {
        const xdc_ir_id at = c32_by(l, XDC_IR_ADD, 32, base, (uint32_t)t->offset + i * bytes);
        if (t->load) {
            values[i] = c32_load(l, at, bytes * 8);
            if (values[i] == XDC_IR_NONE) return false;
        } else if (!c32_store(l, at, c32_raw(l, t->first + i, !t->single))) return false;
    }
    if (t->back && !c32_set(l, t->rn, t->rm == 15 ? c32_by(l, XDC_IR_ADD, 32, base, (uint32_t)t->by) : c32_two(l, XDC_IR_ADD, 32, base, c32_get(l, t->rm)))) return false;
    if (t->lane_bytes) {
        const xdc_ir_id in[] = {c32_lane(l, t->first, 0, 64), values[0]};
        return c32_put(l, XDC_A32C_D0 + t->first, c32_make(l, XDC_IR_INSERT, c32_type(64), in, 2, t->lane * bytes * 8));
    }
    for (unsigned i = 0; t->load && i < t->count; i++)
        if (!c32_set_real(l, t->first + i, !t->single, values[i])) return false;
    return true;
}
static bool c32_vector(c32 *l)
{
    xdc_a32_vectors t;
    xdc_a32_vector v;
    if (xdc_a32_vector_memory(l->at->o.word, &t)) return c32_vector_memory(l, &t);
    xdc_a32_vector_decode(l->at->o.word, &v);
    const unsigned bits = v.dbl ? 64 : 32;
    xdc_ir_id a, b, d, value;
    switch (v.kind) {
        case XDC_A32_V_ARITHMETIC:
            a = c32_real(l, v.n, v.dbl), b = c32_real(l, v.m, v.dbl);
            if (v.op == XDC_A32_FADD || v.op == XDC_A32_FSUB || v.op == XDC_A32_FDIV)
                return c32_set_real(l, v.d, v.dbl, c32_fp_two(l, v.op == XDC_A32_FADD ? XDC_IR_FP_ADD : v.op == XDC_A32_FSUB ? XDC_IR_FP_SUB : XDC_IR_FP_DIV, bits, a, b));
            if (v.op >= XDC_A32_FFMA) {
                d = c32_real(l, v.d, v.dbl);
                if (v.op == XDC_A32_FFMS || v.op == XDC_A32_FFNMA) a = c32_negated(l, a, bits);
                if (v.op == XDC_A32_FFNMS || v.op == XDC_A32_FFNMA) d = c32_negated(l, d, bits);
                return c32_set_real(l, v.d, v.dbl, c32_fp(l, XDC_IR_FP_FUSED, c32_float(bits), (xdc_ir_id[]){a, b, d}, 3, 0));
            }
            value = c32_fp_two(l, XDC_IR_FP_MUL, bits, a, b);
            if (v.op == XDC_A32_FNMUL) value = c32_negated(l, value, bits);
            if (v.op >= XDC_A32_FMLA) {
                d = c32_real(l, v.d, v.dbl);
                if (v.op == XDC_A32_FMLA) value = c32_fp_two(l, XDC_IR_FP_ADD, bits, d, value);
                else if (v.op == XDC_A32_FNMLS) value = c32_fp_two(l, XDC_IR_FP_SUB, bits, value, d);
                else value = c32_fp_two(l, XDC_IR_FP_SUB, bits, v.op == XDC_A32_FMLS ? d : c32_negated(l, d, bits), value);
            }
            return c32_set_real(l, v.d, v.dbl, value);
        case XDC_A32_V_UNARY:
            value = c32_raw(l, v.m, v.dbl);
            if (v.op == 1) value = c32_by(l, XDC_IR_AND, bits, value, xdc_pc_width_mask(bits - 1));
            if (v.op == 2) value = c32_by(l, XDC_IR_XOR, bits, value, UINT64_C(1) << (bits - 1));
            return v.op < 3 && c32_set_real(l, v.d, v.dbl, value); /* Nothing here says square root. */
        case XDC_A32_V_CONSTANT: return c32_set_real(l, v.d, v.dbl, c32_const(l, bits, v.value));
        case XDC_A32_V_COMPARE: {
            const xdc_ir_id in[] = {c32_real(l, v.d, v.dbl), v.zero ? c32_cast(l, c32_const(l, bits, 0), c32_float(bits)) : c32_real(l, v.m, v.dbl)};
            value = c32_fp(l, XDC_IR_FP_COMPARE, c32_type(8), in, 2, !v.sign);
            const xdc_ir_id less = c32_bit(l, value, 0), none = c32_bit(l, value, 1), equal = c32_bit(l, value, 2), ordered = c32_flip(l, none);
            return c32_put(l, XDC_A32C_FP_FLAGS, c32_two(l, XDC_IR_AND, 1, less, ordered)) && c32_put(l, XDC_A32C_FP_FLAGS + 1, c32_two(l, XDC_IR_AND, 1, equal, ordered)) &&
                   c32_put(l, XDC_A32C_FP_FLAGS + 2, c32_two(l, XDC_IR_OR, 1, c32_flip(l, less), none)) && c32_put(l, XDC_A32C_FP_FLAGS + 3, none);
        }
        case XDC_A32_V_FLAGS:
            for (unsigned i = 0; i < 4; i++)
                if (!c32_put(l, XDC_A32_N + i, xdc_ir_read(l->g, XDC_A32C_FP_FLAGS + i))) return false;
            return true;
        case XDC_A32_V_RESIZE:
            a = c32_real(l, v.m, v.dbl);
            return c32_set_real(l, v.d, !v.dbl, c32_fp(l, XDC_IR_FP_F_TO_F, c32_float(96 - bits), &a, 1, 0));
        case XDC_A32_V_FROM_INTEGER: return c32_set_real(l, v.d, v.dbl, c32_from_integer(l, c32_raw(l, v.m, false), v.sign, bits));
        case XDC_A32_V_FROM_FIXED: /* Scaling by a power of two is exact. */
            value = c32_from_integer(l, c32_raw(l, v.dbl ? v.d * 2u : v.d, false), v.sign, bits);
            a = c32_const(l, bits, v.dbl ? (uint64_t)(1023 - v.amount) << 52 : (uint64_t)(127 - v.amount) << 23);
            return !(v.dbl && v.d > 15) && c32_set_real(l, v.d, v.dbl, c32_fp_two(l, XDC_IR_FP_MUL, bits, value, c32_cast(l, a, c32_float(bits))));
        case XDC_A32_V_TO_INTEGER: return c32_set_real(l, v.d, false, c32_to_integer(l, c32_real(l, v.m, v.dbl), v.sign, v.dbl));
        case XDC_A32_V_CORE: return v.load ? c32_set(l, v.rt, c32_raw(l, v.d, false)) : c32_set_real(l, v.d, false, c32_get(l, v.rt));
        case XDC_A32_V_CORE_PAIR:
            if (v.dbl) {
                if (v.load) return v.rt != v.rt2 && c32_split(l, v.rt, v.rt2, c32_raw(l, v.d, true));
                return c32_set_real(l, v.d, true, c32_join(l, c32_get(l, v.rt), c32_get(l, v.rt2)));
            }
            a = v.load ? c32_raw(l, v.d, false) : c32_get(l, v.rt), b = v.load ? c32_raw(l, v.d + 1u, false) : c32_get(l, v.rt2);
            if (v.load) return v.rt != v.rt2 && c32_set(l, v.rt, a) && c32_set(l, v.rt2, b);
            return c32_set_real(l, v.d, false, a) && c32_set_real(l, v.d + 1u, false, b);
        case XDC_A32_V_CORE_LANE:
            if (v.load) {
                value = c32_lane(l, v.d, v.index, v.size);
                return c32_set(l, v.rt, v.size == 32 ? value : c32_one(l, v.sign ? XDC_IR_SEXT : XDC_IR_ZEXT, 32, value));
            }
            l->whole |= UINT32_C(1) << v.d;
            value = c32_get(l, v.rt);
            if (v.size < 32) value = c32_one(l, XDC_IR_TRUNC, v.size, value);
            return c32_put(l, XDC_A32C_D0 + v.d, c32_make(l, XDC_IR_INSERT, c32_type(64), (xdc_ir_id[]){xdc_ir_read(l->g, XDC_A32C_D0 + v.d), value}, 2, v.index * v.size));
        case XDC_A32_V_UNKNOWN: return false;
        default: return c32_lanes(l, &v);
    }
}

/* ---- Calls -------------------------------------------------------------- */

static xdc_ir_id c32_result(c32 *l)
{
    const xdc_ir_type type = l->input->return_type;
    if (type.kind == XDC_IR_FLOAT) return c32_real(l, 0, type.bits == 64);
    const xdc_ir_id low = c32_get(l, 0);
    if (type.bits == 64) return c32_join(l, low, c32_get(l, 1));
    return type.bits < 32 ? c32_one(l, XDC_IR_TRUNC, type.bits, low) : low;
}
static bool c32_return(c32 *l)
{
    if (!l->input->return_type.bits) return xdc_ir_return(l->g, XDC_IR_NONE);
    const xdc_ir_id value = c32_result(l);
    return value != XDC_IR_NONE && xdc_ir_return(l->g, value);
}
static bool c32_forget(c32 *l, uint32_t registers)
{
    const xdc_ir_id link = c32_get(l, 14);
    for (unsigned i = 0; i < 15; i++)
        if (registers >> i & 1) {
            const xdc_ir_id left = c32_undefined(l, 32, i == 14 ? &link : NULL);
            if (left != XDC_IR_NONE) l->g->nodes[left].origin.operand = (uint16_t)i;
            if (!c32_put(l, i, left)) return false;
        }
    for (unsigned i = 0; i < 4; i++)
        if (!c32_put(l, XDC_A32_N + i, c32_undefined(l, 1, NULL))) return false;
    return true;
}
static const xdc_arm32c_callee *c32_callee(const c32 *l, uint32_t target)
{
    for (size_t i = 0; i < l->input->callee_count; i++)
        if (l->input->callees[i].address == target) return l->input->callees + i;
    return NULL;
}
static const xdc_arm32c_callee *c32_site(const c32 *l, uint32_t address)
{
    for (size_t i = 0; i < l->input->indirect_call_count; i++)
        if (l->input->indirect_calls[i].address == address) return l->input->indirect_calls + i;
    return NULL;
}
static bool c32_helper(c32 *l, xdc_a32_helper helper)
{
    const xdc_ir_id r0 = c32_get(l, 0), r1 = c32_get(l, 1), sp = c32_get(l, 13);
    const bool sign = helper == XDC_A32_HELPER_SDIV || helper == XDC_A32_HELPER_SDIV_SWAPPED || helper == XDC_A32_HELPER_SDIV64 || helper == XDC_A32_HELPER_SDIV64_SWAPPED;
    const xdc_ir_op divide = sign ? XDC_IR_SDIV : XDC_IR_UDIV;
    switch (helper) {
        case XDC_A32_HELPER_READ_TP:
            /* Same opaque base as TPIDRURO. Only TLS relocations can bind it. */
            return c32_forget(l, 0x5000) && c32_set(l, 0, c32_make(l, XDC_IR_UNDEFINED, c32_type(32), NULL, 0, 1));
        case XDC_A32_HELPER_COOKIE_PUSH: /* What it keeps in its slot only the other one reads. */
            return c32_forget(l, 0x5000) && c32_set(l, 13, c32_by(l, XDC_IR_ADD, 32, sp, UINT64_C(0xfffffffc)));
        case XDC_A32_HELPER_COOKIE_POP: return c32_forget(l, 0x5008) && c32_set(l, 13, c32_by(l, XDC_IR_ADD, 32, sp, 4));
        case XDC_A32_HELPER_SDIV:
        case XDC_A32_HELPER_UDIV:
        case XDC_A32_HELPER_SDIV_SWAPPED:
        case XDC_A32_HELPER_UDIV_SWAPPED: {
            const bool swapped = helper >= XDC_A32_HELPER_SDIV_SWAPPED;
            const xdc_ir_id a = swapped ? r1 : r0, b = swapped ? r0 : r1, in[] = {a, b};
            const xdc_ir_id quotient = c32_make(l, divide, c32_type(32), in, 2, sign);
            return c32_forget(l, 0x500f) && c32_set(l, 0, quotient) && c32_set(l, 1, c32_two(l, XDC_IR_SUB, 32, a, c32_two(l, XDC_IR_MUL, 32, quotient, b)));
        }
        case XDC_A32_HELPER_SDIV64:
        case XDC_A32_HELPER_UDIV64:
        case XDC_A32_HELPER_SDIV64_SWAPPED:
        case XDC_A32_HELPER_UDIV64_SWAPPED: {
            const bool swapped = helper >= XDC_A32_HELPER_SDIV64_SWAPPED;
            const xdc_ir_id first = c32_join(l, r0, r1), second = c32_join(l, c32_get(l, 2), c32_get(l, 3));
            const xdc_ir_id a = swapped ? second : first, b = swapped ? first : second, in[] = {a, b};
            const xdc_ir_id quotient = c32_make(l, divide, c32_type(64), in, 2, sign);
            return c32_forget(l, 0x500f) && c32_split(l, 0, 1, quotient) && c32_split(l, 2, 3, c32_two(l, XDC_IR_SUB, 64, a, c32_two(l, XDC_IR_MUL, 64, quotient, b)));
        }
        case XDC_A32_HELPER_LSL64:
        case XDC_A32_HELPER_LSR64:
        case XDC_A32_HELPER_ASR64: {
            const xdc_ir_id value = c32_shifted(l, helper == XDC_A32_HELPER_LSL64 ? 0 : helper == XDC_A32_HELPER_LSR64 ? 1 : 2, 64, c32_join(l, r0, r1), c32_get(l, 2));
            return c32_forget(l, 0x500f) && c32_split(l, 0, 1, value);
        }
        default: return false;
    }
}
static bool c32_call(c32 *l, const xdc_arm32c_callee *callee, uint32_t target, xdc_ir_id indirect, bool tail)
{
    if (!callee) {
        l->why = "a call without a prototype";
        return false;
    }
    for (size_t i = 0; indirect == XDC_IR_NONE && i < l->input->call_site_count; i++)
        if (l->input->call_sites[i].address == c32_origin(l).address) callee = l->input->call_sites + i;
    const xdc_ir_id memory = xdc_ir_read(l->g, XDC_A32_MEMORY);
    xdc_ir_id in[34] = {memory};
    size_t count = 1;
    for (size_t i = 0; i < callee->parameter_count; i++) {
        const xdc_arm32_parameter *p = callee->parameters + i;
        xdc_ir_id value;
        if (p->reg >= XDC_A32C_STACK) value = c32_load(l, c32_by(l, XDC_IR_ADD, 32, c32_get(l, 13), 4 * (p->reg - XDC_A32C_STACK)), 32);
        else if (p->reg >= XDC_A32C_S0) value = c32_raw(l, p->type.bits == 64 ? (p->reg - XDC_A32C_S0) / 2 : p->reg - XDC_A32C_S0, p->type.bits == 64);
        else value = c32_get(l, p->reg);
        if (p->type.kind != XDC_IR_FLOAT && p->type.bits < 32) value = c32_one(l, XDC_IR_TRUNC, p->type.bits, value);
        in[count++] = c32_make(l, p->type.kind == XDC_IR_FLOAT ? XDC_IR_BITCAST : XDC_IR_COPY, p->type, &value, 1, 0);
    }
    if (indirect != XDC_IR_NONE) in[count++] = indirect;
    const xdc_ir_type type = callee->return_type.bits ? callee->return_type : c32_state();
    const xdc_ir_id call = c32_make(l, XDC_IR_CALL, type, in, count, indirect != XDC_IR_NONE ? 0 : target);
    if (call == XDC_IR_NONE) return false;
    l->g->nodes[call].effects = callee->memory_effects;
    l->g->nodes[call].indirect_call = indirect != XDC_IR_NONE;
    l->g->nodes[call].does_not_return = callee->does_not_return;
    if (!xdc_ir_name(l->g, call, indirect != XDC_IR_NONE ? "indirect" : callee->name)) return false;
    if (callee->memory_effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        const xdc_ir_id after[] = {memory, call};
        const xdc_ir_id next = c32_make(l, XDC_IR_MEMORY_CLOBBER, c32_state(), after, 2, 0);
        if (next == XDC_IR_NONE || !xdc_ir_write(l->g, XDC_A32_MEMORY, next)) return false;
    }
    if (!c32_forget(l, tail ? callee->clobbered_registers & 0xbfffu : callee->clobbered_registers)) return false; /* It returns by the link. */
    for (unsigned i = 0; i < 4; i++)
        if (!c32_put(l, XDC_A32C_FP_FLAGS + i, c32_undefined(l, 1, NULL))) return false;
    for (unsigned i = 0; i < 32; i++) /* D8..D15 are the caller's. */
        if (l->split >> i % 16 & 1 ? !(callee->preserved_singles >> (i % 16 * 2 + i / 16) & 1) && !c32_put(l, XDC_A32C_D0 + i, c32_undefined(l, 64, NULL))
                                   : (i > 15 || (i < 8 && (callee->preserved_singles >> i * 2 & 3) != 3)) && !c32_put(l, XDC_A32C_D0 + i, c32_undefined(l, 64, NULL))) return false;
    {
        const xdc_ir_id after[] = {xdc_ir_read(l->g, XDC_A32C_FP_STATE), call};
        if (!xdc_ir_write(l->g, XDC_A32C_FP_STATE, c32_make(l, XDC_IR_FP_STATE_CLOBBER, c32_state(), after, 2, 0))) return false;
    }
    if (type.kind == XDC_IR_FLOAT) {
        if (!c32_set_real(l, 0, type.bits == 64, call)) return false;
    } else if (type.kind != XDC_IR_MEMORY) {
        if (type.bits == 64) {
            if (!c32_split(l, 0, 1, call)) return false;
        } else {
            xdc_ir_id value = call;
            if (type.bits < 32) { /* Only its declared bits are defined. */
                const xdc_ir_id parts[] = {c32_undefined(l, 32, NULL), type.bits == 1 ? c32_one(l, XDC_IR_ZEXT, 8, call) : call};
                value = c32_make(l, XDC_IR_INSERT, c32_type(32), parts, 2, 0);
            }
            if (!c32_set(l, 0, value)) return false;
        }
    }
    if (callee->does_not_return) return xdc_ir_noreturn(l->g);
    return !tail || c32_return(l);
}

/* ---- Control flow ------------------------------------------------------- */

static int c32_find(const c32 *l, uint32_t address)
{
    if (address < l->input->address || address - l->input->address >= l->input->size || address & 1) return C32_NONE;
    return l->map[(address - l->input->address) / 2];
}
static uint32_t c32_block(const c32 *l, uint32_t address)
{
    const int i = c32_find(l, address);
    return i < 0 ? XDC_IR_NONE : l->ops[i].block;
}
static bool c32_local(const c32 *l, uint32_t address)
{
    return address >= l->input->address && address - l->input->address < l->input->size;
}
static bool c32_is_return(const xdc_a32_op *o)
{
    if (o->kind == XDC_A32_JUMP_REGISTER) return o->rm == 14;
    if (o->kind == XDC_A32_MANY) return o->load && o->list >> 15 && o->rn == 13 && o->back;
    return o->kind == XDC_A32_ONE && o->rd == 15 && o->rn == 13 && o->back;
}
static bool c32_is_jump(const xdc_a32_op *o)
{
    return !c32_is_return(o) && (o->kind == XDC_A32_JUMP_REGISTER || o->kind == XDC_A32_TABLE || (o->kind == XDC_A32_ONE && o->rd == 15));
}
/* Whether nothing runs on behind it (when it runs at all). */
static bool c32_ends(const c32 *l, const xdc_a32_op *o)
{
    if (c32_is_return(o) || c32_is_jump(o) || o->kind == XDC_A32_TRAP || o->kind == XDC_A32_JUMP) return true;
    if (o->kind != XDC_A32_CALL) return false;
    const xdc_arm32c_callee *callee = c32_callee(l, o->target);
    return callee && callee->does_not_return;
}
/* Values only: nothing that may not happen twice, or not at all. */
static bool c32_simple(const xdc_a32_op *o)
{
    if (o->kind == XDC_A32_VECTOR) {
        xdc_a32_vectors t;
        xdc_a32_vector v;
        if (xdc_a32_vector_memory(o->word, &t)) return false;
        xdc_a32_vector_decode(o->word, &v);
        return v.kind == XDC_A32_V_CORE || v.kind == XDC_A32_V_CONSTANT || (v.kind == XDC_A32_V_UNARY && v.op < 3);
    }
    return (o->kind == XDC_A32_DATA && o->rd != 13) || (o->kind == XDC_A32_DATA && o->op >= XDC_A32_TST && o->op <= XDC_A32_CMN) || o->kind == XDC_A32_NOTHING || o->kind == XDC_A32_TOP ||
           (o->kind >= XDC_A32_MULTIPLY && o->kind <= XDC_A32_MULTIPLY_HIGH) || (o->kind >= XDC_A32_EXTEND && o->kind <= XDC_A32_PACK);
}
static bool c32_sets_flags(const xdc_a32_op *o)
{
    if (o->flags || o->kind == XDC_A32_CALL || o->kind == XDC_A32_CALL_REGISTER) return true;
    if (o->kind != XDC_A32_VECTOR) return false;
    xdc_a32_vector v;
    xdc_a32_vector_decode(o->word, &v);
    return v.kind == XDC_A32_V_FLAGS;
}
static bool c32_case(c32 *l, c32_switch *s, unsigned k)
{
    const uint32_t yes = c32_block(l, (uint32_t)s->table.targets[k]);
    const bool last = k + 1 == s->table.count;
    if (last && s->table.fallback == UINT64_MAX) return yes != XDC_IR_NONE && xdc_ir_jump(l->g, yes);
    const uint32_t no = last ? c32_block(l, (uint32_t)s->table.fallback) : s->helpers[k + 1];
    return yes != XDC_IR_NONE && no != XDC_IR_NONE && s->selector != XDC_IR_NONE && xdc_ir_branch(l->g, c32_two(l, XDC_IR_EQ, 1, s->selector, c32_const(l, 32, k)), yes, no);
}
/* One instruction, its condition apart. */
static bool c32_execute(c32 *l)
{
    const c32_op *at = l->at;
    const xdc_a32_op *o = &at->o;
    for (int i = 0; i < l->switch_count; i++)
        if (l->switches[i]->table.compare == o->address) {
            if (!xdc_ir_write(l->g, XDC_A32C_SELECTOR, c32_get(l, o->rn))) return false;
            break;
        }
    if (at->table >= 0) {
        c32_switch *s = l->switches[at->table];
        s->selector = xdc_ir_read(l->g, XDC_A32C_SELECTOR);
        return c32_case(l, s, 0);
    }
    if (c32_is_return(o)) return (o->kind == XDC_A32_JUMP_REGISTER || c32_transfer(l)) && c32_return(l);
    switch (o->kind) {
        case XDC_A32_JUMP: {
            const uint32_t block = c32_block(l, o->target);
            if (block != XDC_IR_NONE) return xdc_ir_jump(l->g, block);
            const xdc_a32_helper helper = xdc_a32_find_helper(l->input->code, o->target);
            if (helper && helper != XDC_A32_HELPER_D2ULZ) {
                const xdc_ir_id link = c32_get(l, 14);
                return c32_helper(l, helper) && c32_set(l, 14, link) && c32_return(l);
            }
            return c32_call(l, c32_callee(l, o->target), o->target, XDC_IR_NONE, true);
        }
        case XDC_A32_JUMP_ZERO: {
            const uint32_t yes = c32_block(l, o->target), no = c32_block(l, o->address + o->size);
            return yes != XDC_IR_NONE && no != XDC_IR_NONE && xdc_ir_branch(l->g, c32_two(l, o->minus ? XDC_IR_NE : XDC_IR_EQ, 1, c32_get(l, o->rn), c32_const(l, 32, 0)), yes, no);
        }
        case XDC_A32_CALL: {
            const xdc_a32_helper helper = xdc_a32_find_helper(l->input->code, o->target);
            return helper && helper != XDC_A32_HELPER_D2ULZ ? c32_helper(l, helper) : c32_call(l, c32_callee(l, o->target), o->target, XDC_IR_NONE, false);
        }
        case XDC_A32_CALL_REGISTER:
        case XDC_A32_JUMP_REGISTER: return c32_call(l, c32_site(l, o->address), 0, c32_get(l, o->rm), o->kind == XDC_A32_JUMP_REGISTER);
        case XDC_A32_TRAP: return xdc_ir_trap(l->g); /* The compiler's test for a zero divisor. */
        case XDC_A32_ONE:
            if (o->rd == 15) {
                const xdc_ir_id link = c32_get(l, 14);
                if (o->back || !c32_transfer(l)) return false;
                const xdc_ir_id target = c32_get(l, 14);
                return c32_set(l, 14, link) && c32_call(l, c32_site(l, o->address), 0, target, true);
            }
            return c32_transfer(l);
        case XDC_A32_PAIR:
        case XDC_A32_MANY: return !(o->load && o->list >> 15) && c32_transfer(l);
        case XDC_A32_BARRIER:
            return xdc_ordered_update(l->g, XDC_A32_MEMORY, XDC_INTRINSIC_FULL_BARRIER, 0,
                                      XDC_IR_NONE, XDC_IR_NONE, c32_origin(l)) != XDC_IR_NONE;
        case XDC_A32_EXCLUSIVE: {
            if (!l->at->update) return false;
            if (!o->load) return c32_set(l, o->rd, c32_const(l, 32, 0));
            const xdc_ir_id src = o->immediate ? c32_const(l, 32, (uint32_t)o->imm) : c32_get(l, o->rm);
            return c32_set(l, o->rd, xdc_ordered_update(l->g, XDC_A32_MEMORY, l->at->update, 32,
                                                       c32_get(l, o->rn), src, c32_origin(l)));
        }
        case XDC_A32_VECTOR: return c32_vector(l);
        default: return c32_integer(l);
    }
}
static bool c32_refused(c32 *l)
{
    char text[96];
    snprintf(text, sizeof(text), "instruction semantics (kind %u, %0*x)", l->at->o.kind, l->at->o.size * 2, (unsigned)l->at->o.word);
    return c32_error(l, l->g->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, l->g->error ? "resource-limit" : "unsupported-semantics",
                     l->g->error ? l->g->error : l->why ? l->why : text, l->at->o.address);
}
/* The members of a run on one side of its condition. */
static bool c32_side(const c32 *l, int head, int i, unsigned side)
{
    return (unsigned)(l->ops[i].o.condition ^ l->ops[head].o.condition) == side;
}
static bool c32_select(c32 *l, int head)
{
    const xdc_ir_id condition = c32_condition(l, l->ops[head].o.condition);
    xdc_ir_id values[2][XDC_A32C_VARIABLES];
    uint64_t changed[2];
    l->head = l->ops + head;
    for (unsigned side = 0; side < 2; side++) {
        l->saving = true;
        l->touched = 0;
        int i = head;
        for (unsigned k = 0; k < l->ops[head].run; k++, i = l->ops[i].next) {
            if (!c32_side(l, head, i, side)) continue;
            l->at = l->ops + i;
            if (!c32_execute(l)) return c32_refused(l);
        }
        l->saving = false;
        changed[side] = l->touched;
        for (unsigned v = 0; v < XDC_A32C_VARIABLES; v++) {
            if (!(l->touched >> v & 1)) continue;
            values[side][v] = xdc_ir_read(l->g, v);
            if (!xdc_ir_write(l->g, v, l->saved[v])) return c32_refused(l);
        }
    }
    l->at = l->ops + head;
    for (unsigned v = 0; v < XDC_A32C_VARIABLES; v++) {
        if (!((changed[0] | changed[1]) >> v & 1)) continue;
        const xdc_ir_id old = xdc_ir_read(l->g, v), yes = changed[0] >> v & 1 ? values[0][v] : old, no = changed[1] >> v & 1 ? values[1][v] : old;
        if (!xdc_ir_write(l->g, v, c32_choose(l, l->g->variable_bits[v], condition, yes, no))) return c32_refused(l);
    }
    return true;
}
static uint32_t c32_after(const c32 *l, int head)
{
    int i = head;
    for (unsigned k = 1; k < l->ops[head].run; k++) i = l->ops[i].next;
    return l->ops[i].next < 0 ? XDC_IR_NONE : l->ops[l->ops[i].next].block;
}
static uint32_t c32_first(const c32 *l, int head, unsigned side)
{
    int i = head;
    for (unsigned k = 0; k < l->ops[head].run; k++, i = l->ops[i].next)
        if (c32_side(l, head, i, side)) return l->ops[i].body;
    return c32_after(l, head);
}
static bool c32_lift_op(c32 *l, int index)
{
    c32_op *at = l->ops + index;
    l->at = at;
    l->sequence = 0;
    l->why = NULL;
    if (at->role == C32_MEMBER) return true;
    if (!xdc_ir_begin_block(l->g, at->block)) return c32_refused(l);
    if (at->role == C32_SELECT) {
        const uint32_t next = c32_after(l, index);
        if (!c32_select(l, index)) return false;
        l->head = NULL;
        return next != XDC_IR_NONE && xdc_ir_jump(l->g, next) ? true : c32_refused(l);
    }
    if (at->role == C32_BRANCH) {
        const uint32_t yes = c32_first(l, index, 0), no = c32_first(l, index, 1);
        if (yes == XDC_IR_NONE || no == XDC_IR_NONE || !xdc_ir_branch(l->g, c32_condition(l, at->o.condition), yes, no)) return c32_refused(l);
        int i = index;
        for (unsigned k = 0; k < at->run; k++, i = l->ops[i].next) {
            l->at = l->ops + i;
            l->sequence = 0;
            if (!xdc_ir_begin_block(l->g, l->at->body) || !c32_execute(l)) return c32_refused(l);
            if (l->g->blocks[l->at->body].terminator != XDC_IR_OPEN) continue;
            uint32_t to = c32_after(l, index);
            int j = l->ops[i].next;
            for (unsigned q = k + 1; q < at->run; q++, j = l->ops[j].next)
                if (l->ops[j].o.condition == l->at->o.condition) {
                    to = l->ops[j].body;
                    break;
                }
            if (to == XDC_IR_NONE || !xdc_ir_jump(l->g, to)) return c32_refused(l);
        }
        return true;
    }
    if (at->o.condition != 14) { /* A jump. */
        const uint32_t yes = c32_block(l, at->o.target), no = at->next < 0 ? XDC_IR_NONE : l->ops[at->next].block;
        return yes != XDC_IR_NONE && no != XDC_IR_NONE && xdc_ir_branch(l->g, c32_condition(l, at->o.condition), yes, no) ? true : c32_refused(l);
    }
    if (!c32_execute(l)) return c32_refused(l);
    if (l->g->blocks[at->block].terminator != XDC_IR_OPEN) return true;
    return at->next >= 0 && xdc_ir_jump(l->g, l->ops[at->next].block) ? true : c32_refused(l);
}

/* ---- Reading the function ----------------------------------------------- */

/* The instructions that run straight to `last`; only those since a jump last
 * came in, when `strict`. */
static int c32_jump(const c32 *l, int last, bool strict, xdc_arm64_table *table)
{
    xdc_a32_op line[C32_LINE];
    int at = C32_LINE;
    for (int i = last; i >= 0 && at; i = l->ops[i].before) {
        line[--at] = l->ops[i].o;
        if (strict && l->ops[i].targeted) break;
    }
    return xdc_arm32_jump(l->input->code, line + at, (size_t)(C32_LINE - at), table);
}
static bool c32_enqueue(c32 *l, uint32_t address, unsigned it, int limit, bool jumped, uint32_t from)
{
    if (!c32_local(l, address) || address & (l->input->code->thumb ? 1 : 3)) return c32_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a path leaves the function", from);
    const int known = c32_find(l, address);
    if (known >= 0) {
        if (l->ops[known].o.it != it) return c32_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a jump into an IT block", from);
        l->ops[known].targeted |= jumped;
        return true;
    }
    if (l->count == limit) return c32_error(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "reachable instruction limit", from);
    c32_op *op = l->ops + l->count;
    memset(op, 0, sizeof(*op));
    if (!xdc_a32_decode(l->input->code, address, it, &op->o)) return c32_error(l, XXDECOMPILER_INVALID_IMAGE, "decode", "unmapped instruction", address);
    op->next = op->before = op->table = C32_NONE;
    op->block = op->body = XDC_IR_NONE;
    op->targeted = jumped;
    op->run = 1;
    l->map[(address - l->input->address) / 2] = l->count++;
    return true;
}
static bool c32_read(c32 *l, int limit)
{
    if (!c32_enqueue(l, l->input->address, 0, limit, true, l->input->address)) return false;
    for (int i = 0; i < l->count; i++) {
        const xdc_a32_op o = l->ops[i].o;
        if (o.kind == XDC_A32_UNKNOWN) {
            l->at = l->ops + i;
            return c32_refused(l);
        }
        if (c32_is_jump(&o)) {
            c32_switch *s = (c32_switch *)calloc(1, sizeof(*s));
            c32_switch **grown = (c32_switch **)realloc(l->switches, (size_t)(l->switch_count + 1) * sizeof(*grown));
            if (grown) l->switches = grown;
            if (!s || !grown) {
                free(s);
                return c32_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "switch allocation", o.address);
            }
            const int kind = c32_jump(l, i, false, &s->table);
            if (kind != 1) free(s);
            if (kind < 0) return c32_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a jump through a register", o.address);
            if (kind == 1) {
                s->at = i;
                l->ops[i].table = l->switch_count;
                l->switches[l->switch_count++] = s;
                for (unsigned k = 0; k < s->table.count; k++)
                    if (!c32_enqueue(l, (uint32_t)s->table.targets[k], 0, limit, true, o.address)) return false;
            }
        }
        if ((o.kind == XDC_A32_JUMP && c32_local(l, o.target)) || o.kind == XDC_A32_JUMP_ZERO)
            if (!c32_enqueue(l, o.target, 0, limit, true, o.address)) return false;
        if (o.condition != 14 || !c32_ends(l, &o)) {
            if (!c32_enqueue(l, o.address + o.size, o.next_it, limit, false, o.address)) return false;
            const int next = c32_find(l, o.address + o.size);
            l->ops[i].next = next;
            l->ops[next].before = i;
        }
    }
    /* The straight line that proves a table must be one: again, from the last
     * place another jump enters it. */
    for (int i = 0; i < l->switch_count; i++) {
        c32_switch *s = l->switches[i];
        xdc_arm64_table *again = (xdc_arm64_table *)calloc(1, sizeof(*again));
        const bool same = again && c32_jump(l, s->at, true, again) == 1 && again->compare == s->table.compare && again->count == s->table.count && again->fallback == s->table.fallback &&
                          !memcmp(again->targets, s->table.targets, again->count * sizeof(again->targets[0]));
        free(again);
        if (!same) return c32_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a switch entered below its range check", l->ops[s->at].o.address);
    }
    return true;
}
/* The printed intrinsic is sequentially consistent. Require the barriers
 * on the straight-line paths into and out of the retry. */
static bool c32_has_barrier(const c32 *l, int at, bool before)
{
    for (unsigned n = 0; at >= 0 && n < 16; n++) {
        const c32_op *op = l->ops + at;
        if (op->o.kind == XDC_A32_BARRIER) return true;
        if (op->o.condition != 14 || op->o.kind != XDC_A32_DATA || (before && op->targeted)) break;
        at = before ? op->before : op->next;
    }
    return false;
}
/* Prove the whole attempt before replacing LDREX with the update. Keep
 * the ADD and CMP so later uses of the sum or flags have their real values.
 * A successful STREX sets the status to zero and falls through the BNE. */
static void c32_retry(c32 *l, c32_op *load)
{
    if (load->next < 0 || load->o.rn == load->o.rd) return;
    c32_op *calc = l->ops + load->next;
    const bool add = calc->o.kind == XDC_A32_DATA && calc->o.op == XDC_A32_ADD;
    if (calc->targeted || calc->next < 0 || calc->o.condition != 14) return;
    c32_op *store = add ? l->ops + calc->next : calc;
    if (store->targeted || store->next < 0 || store->o.kind != XDC_A32_EXCLUSIVE || store->o.load ||
        store->o.rn != load->o.rn || store->o.rd == store->o.rn || store->o.rd == store->o.rm) return;
    c32_op *cmp = l->ops + store->next;
    if (cmp->targeted || cmp->next < 0 || cmp->o.word != (0xe3500000u | (uint32_t)store->o.rd << 16)) return;
    c32_op *branch = l->ops + cmp->next;
    if (branch->targeted || branch->next < 0 || branch->o.kind != XDC_A32_JUMP ||
        branch->o.condition != 1 || branch->o.target != load->o.address) return;
    if (!c32_has_barrier(l, load->before, true) || !c32_has_barrier(l, branch->next, false)) return;
    unsigned src = store->o.rm;
    if (add) {
        const xdc_a32_op *a = &calc->o;
        if (a->flags || a->rd != store->o.rm || a->rd == load->o.rn || a->by_register ||
            (!a->immediate && (a->shift || a->amount)) ||
            (a->rn != load->o.rd && (a->immediate || a->rm != load->o.rd))) return;
        src = a->rn == load->o.rd ? a->rm : a->rn;
    }
    const bool imm = add && calc->o.immediate;
    if (!imm && (src >= 13 || src == load->o.rd || src == store->o.rd || (add && src == calc->o.rd))) return;
    load->update = (uint8_t)(add ? XDC_INTRINSIC_ADD32 : XDC_INTRINSIC_SWAP32);
    load->o.immediate = imm;
    load->o.imm = calc->o.imm;
    load->o.rm = (uint8_t)src;
    store->update = load->update;
    branch->role = C32_MEMBER;
    cmp->next = branch->next;
}
static void c32_plan(c32 *l)
{
    for (size_t h = 0; h < l->halves; h++) {
        const int head = l->map[h];
        if (head < 0) continue;
        c32_op *op = l->ops + head;
        const xdc_a32_op *o = &op->o;
        if (o->kind == XDC_A32_EXCLUSIVE && o->load) c32_retry(l, op);
        if (o->kind == XDC_A32_DATA && o->op == XDC_A32_MOV && !o->immediate && !o->by_register && o->shift == 1 && o->amount == 5) {
            for (int i = head; !l->ops[i].targeted && (i = l->ops[i].before) >= 0;) {
                const xdc_a32_op *p = &l->ops[i].o;
                if (p->kind == XDC_A32_ZEROS) {
                    op->zero_test = p->rd == o->rm && p->condition == 14;
                    break;
                }
                if (p->condition != 14 || c32_ends(l, p) || xdc_a32_changes(l->input->code, p, o->rm)) break;
            }
        }
        if (op->role != C32_PLAIN || o->condition == 14) continue;
        if (o->kind == XDC_A32_JUMP && c32_local(l, o->target)) continue;
        const unsigned condition = o->condition;
        bool simple = true, over[2] = {false, false};
        unsigned run = 0;
        for (int i = head; i >= 0; i = l->ops[i].next) {
            const xdc_a32_op *p = &l->ops[i].o;
            const unsigned side = p->condition ^ condition;
            if (side > 1 || (condition | 1) == 15 || over[side] || (i != head && l->ops[i].targeted)) break;
            run++;
            if (i != head) l->ops[i].role = C32_MEMBER;
            simple = simple && c32_simple(p);
            over[side] = c32_ends(l, p);
            if (c32_sets_flags(p) || p->kind == XDC_A32_JUMP) break;
        }
        op->run = run;
        op->role = simple ? C32_SELECT : C32_BRANCH;
    }
}
static bool c32_place(const xdc_arm32_parameter *p, bool callee)
{
    if (p->type.kind == XDC_IR_FLOAT)
        return p->reg >= XDC_A32C_S0 && p->reg < XDC_A32C_S0 + 16 && (p->type.bits == 32 || (p->type.bits == 64 && !(p->reg & 1)));
    if (!p->type.bits || p->type.bits > 32) return false;
    return p->reg < 4 || (callee && p->reg >= XDC_A32C_STACK && p->reg < XDC_A32C_STACK + 16 && p->type.bits == 32);
}
static bool c32_begin(c32 *l, size_t node_limit, size_t block_limit)
{
    const xdc_arm32c_input *input = l->input;
    unsigned widths[XDC_A32C_VARIABLES];
    for (unsigned i = 0; i < XDC_A32C_VARIABLES; i++)
        widths[i] = i < 16 ? 32 : i < 20 ? 1 : i == XDC_A32_MEMORY || i == XDC_A32C_FP_STATE ? 0 : i < XDC_A32C_FP_STATE ? 64 : i >= XDC_A32C_FP_FLAGS && i < XDC_A32C_COUNTED ? 1 : 32;
    if (!xdc_ir_graph_init(l->g, widths, XDC_A32C_VARIABLES, node_limit, block_limit) ||
        !xdc_ir_set_initial(l->g, XDC_A32C_FP_STATE, xdc_ir_make(l->g, XDC_IR_FP_STATE_ENTRY, c32_state(), NULL, 0, 0, c32_origin(l))))
        return c32_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", input->address);
    uint32_t general = 0, singles = 0;
    for (size_t i = 0; i < input->parameter_count; i++) {
        const xdc_arm32_parameter *p = input->parameters + i;
        const bool real = p->type.kind == XDC_IR_FLOAT;
        const uint32_t bits = real ? (p->type.bits == 64 ? 3u : 1u) << (p->reg - XDC_A32C_S0) : 1u << p->reg;
        if (!c32_place(p, false) || (real ? singles : general) & bits) return c32_error(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid parameter binding", input->address);
        if (real) singles |= bits;
        else general |= bits;
        const unsigned variable = real ? XDC_A32C_D0 + (p->reg - XDC_A32C_S0) / 2 : p->reg;
        xdc_ir_id value = xdc_ir_parameter(l->g, p->type, p->name);
        if (real) value = c32_cast(l, value, c32_type(p->type.bits));
        else if (p->type.bits == 1) value = c32_one(l, XDC_IR_ZEXT, 8, value);
        if (real && l->split >> (p->reg - XDC_A32C_S0) / 2 & 1) value = c32_one(l, XDC_IR_ZEXT, 64, value);
        else if (value != XDC_IR_NONE && p->type.bits < (real ? 64u : 32u)) {
            const xdc_ir_id in[] = {l->g->initial[variable], value};
            value = c32_make(l, XDC_IR_INSERT, c32_type(real ? 64 : 32), in, 2, real && p->reg & 1u ? 32 : 0);
        }
        if (value == XDC_IR_NONE || !xdc_ir_set_initial(l->g, variable, value)) return c32_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "parameter allocation", input->address);
    }
    xdc_ir_type pointer = c32_type(32);
    pointer.kind = XDC_IR_POINTER;
    const xdc_ir_id stack = xdc_ir_make(l->g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, c32_origin(l));
    if (stack == XDC_IR_NONE || !xdc_ir_set_initial(l->g, XDC_A32_SP, stack)) return c32_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "stack origin allocation", input->address);
    for (size_t i = 0; i < input->callee_count + input->indirect_call_count; i++) {
        const xdc_arm32c_callee *callee = i < input->callee_count ? input->callees + i : input->indirect_calls + (i - input->callee_count);
        if (callee->parameter_count > 31) return c32_error(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee contract", input->address);
        for (size_t j = 0; j < callee->parameter_count; j++)
            if (!c32_place(callee->parameters + j, true)) return c32_error(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee parameter", input->address);
    }
    return true;
}
static bool c32_blocks(c32 *l)
{
    for (size_t h = 0; h < l->halves; h++) {
        if (l->map[h] < 0) continue;
        c32_op *op = l->ops + l->map[h];
        if (op->role != C32_MEMBER && (op->block = xdc_ir_add_block(l->g, op->o.address)) == XDC_IR_NONE) return false;
        int i = l->map[h];
        for (unsigned k = 0; op->role == C32_BRANCH && k < op->run; k++, i = l->ops[i].next)
            if ((l->ops[i].body = xdc_ir_add_block(l->g, l->ops[i].o.address | UINT64_C(1) << 32)) == XDC_IR_NONE) return false;
    }
    for (int i = 0; i < l->switch_count; i++) {
        const c32_op *op = l->ops + l->switches[i]->at;
        for (unsigned k = 1; k < l->switches[i]->table.count; k++)
            if ((l->switches[i]->helpers[k] = xdc_ir_add_control_block(l->g, op->body != XDC_IR_NONE ? op->body : op->block)) == XDC_IR_NONE) return false;
    }
    return true;
}
static bool c32_lift(const xdc_arm32c_input *input, const xxdecompiler_options *options, xdc_ir_graph *graph, xxdecompiler_result *diagnostic, uint32_t *split)
{
    if (diagnostic) memset(diagnostic, 0, sizeof(*diagnostic));
    if (!graph) return false;
    memset(graph, 0, sizeof(*graph));
    if (!input || !input->code || !input->size || input->size > 16u * 1024u * 1024u || input->address & (input->code->thumb ? 1 : 3) || input->parameter_count > 31 || input->callee_count > 64 ||
        input->indirect_call_count > 64) {
        xdc_fail(diagnostic, XXDECOMPILER_INVALID_ARGUMENT, 0, "ARM32: invalid function input");
        return false;
    }
    c32 l;
    memset(&l, 0, sizeof(l));
    l.input = input;
    l.g = graph;
    l.diagnostic = diagnostic;
    l.split = *split;
    l.halves = (input->size + 1) / 2;
    size_t limit = options && options->max_instructions ? options->max_instructions : 100000;
    const size_t block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    if (limit > 1000000 || block_limit > 65536) return c32_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid graph limits", input->address);
    if (!c32_begin(&l, limit * 64 + 128, block_limit)) return false;
    if (limit > l.halves) limit = l.halves;
    l.ops = (c32_op *)malloc(limit * sizeof(*l.ops));
    l.map = (int *)malloc(l.halves * sizeof(*l.map));
    bool ok = l.ops && l.map;
    if (!ok) c32_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "instruction map allocation", input->address);
    for (size_t i = 0; ok && i < l.halves; i++) l.map[i] = C32_NONE;
    ok = ok && c32_read(&l, (int)limit);
    if (ok) {
        c32_plan(&l);
        ok = c32_blocks(&l);
    }
    for (size_t h = 0; ok && h < l.halves; h++)
        if (l.map[h] >= 0) ok = c32_lift_op(&l, l.map[h]);
    for (int i = 0; ok && i < l.switch_count; i++) {
        l.at = l.ops + l.switches[i]->at;
        for (unsigned k = 1; ok && k < l.switches[i]->table.count; k++) {
            l.sequence = UINT32_C(0x80000000) + k * 4;
            ok = xdc_ir_begin_block(graph, l.switches[i]->helpers[k]) && c32_case(&l, l.switches[i], k);
        }
    }
    if (!ok && diagnostic && diagnostic->status == XXDECOMPILER_OK)
        c32_error(&l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", graph->error ? graph->error : "graph construction", l.at ? l.at->o.address : input->address);
    for (int i = 0; i < l.switch_count; i++) free(l.switches[i]);
    free(l.switches);
    free(l.ops);
    free(l.map);
    *split = 0;
    for (unsigned i = 0; i < 8; i++) {
        /* An argument in the upper half stays where the callers put it. */
        const bool argument = input->float_arguments >> (i * 2 + 1) & 1;
        if (!argument && !(l.whole >> i & 1) && !(l.upper >> i & l.whole >> (i + 16) & 1)) *split |= UINT32_C(1) << i;
    }
    return ok;
}
bool xdc_arm32c_lift(const xdc_arm32c_input *input, const xxdecompiler_options *options, xdc_ir_graph *graph, xxdecompiler_result *diagnostic)
{
    /* Once to see how the body uses the registers. */
    uint32_t split = 0;
    if (!c32_lift(input, options, graph, diagnostic, &split) || !split) return !graph || !graph->error ? !diagnostic || diagnostic->status == XXDECOMPILER_OK : false;
    xdc_ir_graph_free(graph);
    return c32_lift(input, options, graph, diagnostic, &split);
}
