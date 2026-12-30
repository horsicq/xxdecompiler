/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_RISC_MORE_H
#define XXDECOMPILER_PSEUDOC_RISC_MORE_H

/* Part of xxdecompiler_pseudoc_risc.c, which includes it before r_operation:
 * the operations of processors with condition bits and a carry (PowerPC,
 * SPARC), and of floating registers that hold a single as a double. */

/* The floating value of a register that holds doubles. A single there is the
 * double of the same value, which converts exactly. */
static xdc_ir_id r_more_real(risc_lifter *l, unsigned slot, unsigned bits)
{
    xdc_ir_id value = r_real(l, slot, 64);
    if (bits == 64 || value == XDC_IR_NONE) return value;
    return r_fp(l, XDC_IR_FP_F_TO_F, r_real_type(32), &value, 1, 0);
}
static bool r_more_set_real(risc_lifter *l, unsigned slot, xdc_ir_id value, unsigned bits)
{
    if (value == XDC_IR_NONE) return false;
    if (bits == 32) value = r_fp(l, XDC_IR_FP_F_TO_F, r_real_type(64), &value, 1, 0);
    return r_write(l, slot, value, 64, false);
}
/* Whether a shared operation is one of this file's on a target of doubles. */
static bool r_more_takes(const xdc_rop *p)
{
    if (p->kind == XDC_ROP_LOAD) return p->bytes == 4 && p->rd >= 32 && p->rd < 64;
    if (p->kind == XDC_ROP_STORE) return p->bytes == 4 && p->rt >= 32 && p->rt < 64;
    if (p->kind == XDC_ROP_MOVE) return p->bits == 32;
    return p->kind == XDC_ROP_RESIZE && p->bits == 32;
}
/* The single arguments arrive as doubles. They are converted where the body
 * begins, so nothing may jump back there. */
static bool r_more_entry(risc_lifter *l)
{
    const xdc_arm64_input *input = l->input;
    bool any = false;
    for (size_t i = 0; i < input->parameter_count; i++) any = any || (input->parameters[i].type.kind == XDC_IR_FLOAT && input->parameters[i].type.bits == 32);
    if (!any) return true;
    for (size_t i = 0; i < l->body.count; i++) {
        const xdc_risc_instruction *d = l->body.list + i;
        if ((d->end == XDC_END_JUMP || d->end == XDC_END_BRANCH) && d->target == input->address) return r_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a loop at the entry", d->address);
    }
    for (size_t i = 0; i < l->switch_count; i++)
        for (unsigned k = 0; k < l->switches[i].table.count; k++)
            if (l->switches[i].table.targets[k] == input->address) return r_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a loop at the entry", l->switches[i].address);
    for (size_t i = 0; i < input->parameter_count; i++) {
        const xdc_arm64_parameter *p = input->parameters + i;
        if (p->type.kind != XDC_IR_FLOAT || p->type.bits != 32) continue;
        const xdc_ir_id raw = r_cast(l, r_resize(l, xdc_ir_read(l->graph, p->reg), 64, 32, false), r_real_type(32));
        if (!r_more_set_real(l, 32 + p->reg - XDC_A64_V0, raw, 32)) return false;
    }
    return true;
}
static xdc_ir_id r_more_address(risc_lifter *l, const xdc_rop *p)
{
    const unsigned whole = l->bits;
    xdc_ir_id a = r_read(l, p->rs, whole);
    if (p->imm) a = r_binary(l, XDC_IR_ADD, whole, a, r_constant(l, whole, (uint64_t)p->imm));
    if (p->ru != XDC_ROP_ZERO) a = r_binary(l, XDC_IR_ADD, whole, a, r_read(l, p->ru, whole));
    return a;
}
static bool r_more_store(risc_lifter *l, xdc_ir_id at, xdc_ir_id value)
{
    if (at == XDC_IR_NONE || value == XDC_IR_NONE) return false;
    value = xdc_ir_make(l->graph, XDC_IR_STORE, r_memory_type(), (xdc_ir_id[]){xdc_ir_read(l->graph, XDC_A64_MEMORY), at, value}, 3, 0, r_origin(l, 0));
    if (value == XDC_IR_NONE) return false;
    l->graph->nodes[value].effects = XDC_IR_EFFECT_WRITE;
    return xdc_ir_write(l->graph, XDC_A64_MEMORY, value);
}
static xdc_ir_id r_more_reversed(risc_lifter *l, xdc_ir_id value, unsigned bytes)
{
    xdc_ir_id in[8];
    uint64_t offsets = 0;
    for (unsigned i = 0; i < bytes; i++) {
        in[i] = value;
        offsets |= (uint64_t)(bytes - 1 - i) << (3 * i);
    }
    return value == XDC_IR_NONE ? value : r_make(l, XDC_IR_BYTE_JOIN, bytes * 8, in, bytes, offsets);
}
static xdc_ir_id r_more_unknown(risc_lifter *l, unsigned bits)
{
    return r_make(l, XDC_IR_UNDEFINED, bits, NULL, 0, 0);
}
static bool r_more(risc_lifter *l, const xdc_rop *p)
{
    const unsigned whole = l->bits, bits = p->bits;
    xdc_ir_id a, b, value, carry;
    switch (p->kind) {
        case XDC_ROP_LOAD: /* A single, kept as a double; `constant`: an integer, as it is. */
            a = r_more_address(l, p);
            value = r_make(l, XDC_IR_LOAD, 32, (xdc_ir_id[]){xdc_ir_read(l->graph, XDC_A64_MEMORY), a}, 2, 0);
            if (value == XDC_IR_NONE) return false;
            l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
            if (p->constant) return r_write(l, p->rd, r_resize(l, value, 32, 64, p->sign), 64, false);
            return r_more_set_real(l, p->rd, r_cast(l, value, r_real_type(32)), 32);
        case XDC_ROP_STORE: /* `sign`: the low word, as it is. */
            if (p->sign) return r_more_store(l, r_more_address(l, p), r_read(l, p->rt, 32));
            return r_more_store(l, r_more_address(l, p), r_cast(l, r_more_real(l, p->rt, 32), r_type(32)));
        case XDC_ROP_MOVE: /* The low word between the register files; `sign`: extended with its sign. */
            return r_write(l, p->rd, r_resize(l, r_read(l, p->rs, 32), 32, 64, p->sign), 64, false);
        case XDC_ROP_PACK_SINGLE:
            return r_write(l, p->rd, r_more_real(l, p->rs, 32), 32, false);
        case XDC_ROP_RESIZE: return r_more_set_real(l, p->rd, r_more_real(l, p->rs, 32), 32);
        case XDC_ROP_COUNT:
            if (p->ir == XDC_IR_CLZ) {
                a = r_read(l, p->rs, bits);
                /* Keep the zero-test projection used by PowerPC mask idioms. */
                if (p->sign && !r_write(l, XDC_ROP_SHADOW, r_binary(l, XDC_IR_EQ, 1, a, r_constant(l, bits, 0)), 1, false)) return false;
                return r_write(l, p->rd, r_make(l, XDC_IR_CLZ, bits, &a, 1, 0), bits, false);
            }
            /* popcntw counts both lanes of a 64-bit register independently. */
            a = r_read(l, p->rs, whole);
            value = r_constant(l, whole, 0);
            for (unsigned offset = 0; offset < whole; offset += bits) {
                b = offset ? r_binary(l, XDC_IR_LSHR, whole, a, r_constant(l, whole, offset)) : a;
                b = r_resize(l, b, whole, bits, false);
                b = r_resize(l, r_make(l, XDC_IR_POPCOUNT, bits, &b, 1, 0), bits, whole, false);
                if (offset) b = r_binary(l, XDC_IR_SHL, whole, b, r_constant(l, whole, offset));
                value = r_binary(l, XDC_IR_OR, whole, value, b);
            }
            return r_write(l, p->rd, value, whole, false);
        case XDC_ROP_UNKNOWN:
            if (r_bit(l, p->rd) != XDC_IR_NONE) return r_write(l, p->rd, r_more_unknown(l, 1), 1, false);
            return p->rd < 32 ? r_write(l, p->rd, r_more_unknown(l, whole), whole, false) : r_write(l, p->rd, r_more_unknown(l, 64), 64, false);
        case XDC_ROP_RELATE: {
            xdc_ir_id less, more, equal, last;
            if (r_bit(l, p->rd) == XDC_IR_NONE || r_bit(l, p->rd + 3u) == XDC_IR_NONE) return false;
            if (p->rs >= 32 && p->rs < 64) {
                value = r_fp(l, XDC_IR_FP_COMPARE, r_type(8), (xdc_ir_id[]){r_real(l, p->rs, bits), r_real(l, p->rt, bits)}, 2, p->sign2);
                if (value == XDC_IR_NONE) return false;
                /* COMISD's bits: less or unordered, unordered, equal or unordered. */
                less = r_make(l, XDC_IR_EXTRACT, 1, &value, 1, 0), last = r_make(l, XDC_IR_EXTRACT, 1, &value, 1, 1), equal = r_make(l, XDC_IR_EXTRACT, 1, &value, 1, 2);
                more = r_not(l, r_binary(l, XDC_IR_OR, 1, less, equal));
                less = r_binary(l, XDC_IR_AND, 1, less, r_not(l, last));
                equal = r_binary(l, XDC_IR_AND, 1, equal, r_not(l, last));
            } else {
                a = r_read(l, p->rs, bits);
                b = p->constant ? r_constant(l, bits, (uint64_t)p->imm) : r_read(l, p->rt, bits);
                less = r_binary(l, p->sign ? XDC_IR_SLT : XDC_IR_ULT, 1, a, b);
                more = r_binary(l, p->sign ? XDC_IR_SLT : XDC_IR_ULT, 1, b, a);
                equal = r_binary(l, XDC_IR_EQ, 1, a, b);
                last = r_more_unknown(l, 1);
            }
            return r_write(l, p->rd, less, 1, false) && r_write(l, p->rd + 1u, more, 1, false) && r_write(l, p->rd + 2u, equal, 1, false) && r_write(l, p->rd + 3u, last, 1, false);
        }
        case XDC_ROP_SUM: {
            const xdc_ir_id old = r_read(l, XDC_ROP_CARRY, 1);
            a = r_read(l, p->rs, whole);
            b = p->constant ? r_constant(l, whole, (uint64_t)p->imm) : r_read(l, p->rt, whole);
            if (p->sign && p->bytes == 1) { /* b - a; no borrow is the carry. */
                value = r_binary(l, XDC_IR_SUB, whole, b, a);
                carry = r_binary(l, XDC_IR_ULE, 1, a, b);
            } else if (p->sign && p->bytes == 2 && !p->constant && p->rs == p->rt) { /* All ones plus the carry, which stays. */
                value = r_binary(l, XDC_IR_SUB, whole, r_resize(l, old, 1, whole, false), r_constant(l, whole, 1));
                carry = old;
            } else {
                const xdc_ir_id x = p->sign ? r_binary(l, XDC_IR_XOR, whole, a, r_constant(l, whole, UINT64_MAX)) : a;
                const bool nothing = p->constant && !p->imm;
                value = nothing ? x : r_binary(l, XDC_IR_ADD, whole, x, b);
                carry = nothing ? XDC_IR_NONE : r_binary(l, XDC_IR_ULT, 1, value, x);
                if (!nothing && carry == XDC_IR_NONE) return false;
                if (p->bytes) {
                    const xdc_ir_id first = value;
                    xdc_ir_id second;
                    if (p->bytes == 1) {
                        value = r_binary(l, XDC_IR_ADD, whole, first, r_constant(l, whole, 1));
                        second = r_binary(l, XDC_IR_EQ, 1, value, r_constant(l, whole, 0));
                    } else {
                        value = r_binary(l, XDC_IR_ADD, whole, first, r_resize(l, old, 1, whole, false));
                        second = r_binary(l, XDC_IR_ULT, 1, value, first);
                    }
                    carry = nothing ? second : r_binary(l, XDC_IR_OR, 1, carry, second);
                } else if (nothing) carry = r_constant(l, 1, 0);
            }
            return r_write(l, p->rd, value, whole, false) && r_write(l, XDC_ROP_CARRY, carry, 1, false);
        }
        case XDC_ROP_SHIFT: {
            const bool keeps = p->ir == XDC_IR_ASHR;
            const xdc_ir_id negative = keeps ? r_binary(l, XDC_IR_SLT, 1, r_read(l, p->rs, bits), r_constant(l, bits, 0)) : XDC_IR_NONE;
            a = r_read(l, p->rs, bits);
            if (p->constant) {
                const uint64_t by = (uint64_t)p->imm;
                if (by >= bits) return false;
                value = by ? r_binary(l, (xdc_ir_op)p->ir, bits, a, r_constant(l, bits, by)) : a;
                carry = by ? r_binary(l, XDC_IR_AND, 1, negative, r_binary(l, XDC_IR_NE, 1, r_binary(l, XDC_IR_AND, bits, a, r_constant(l, bits, xdc_pc_width_mask((unsigned)by))), r_constant(l, bits, 0)))
                           : r_constant(l, 1, 0);
            } else {
                b = r_read(l, p->rt, bits);
                const xdc_ir_id far = r_binary(l, XDC_IR_NE, 1, r_binary(l, XDC_IR_AND, bits, b, r_constant(l, bits, bits)), r_constant(l, bits, 0));
                const xdc_ir_id by = r_binary(l, XDC_IR_AND, bits, b, r_constant(l, bits, bits - 1));
                const xdc_ir_id beyond = keeps ? r_binary(l, XDC_IR_ASHR, bits, a, r_constant(l, bits, bits - 1)) : r_constant(l, bits, 0);
                value = r_make(l, XDC_IR_SELECT, bits, (xdc_ir_id[]){far, beyond, r_binary(l, (xdc_ir_op)p->ir, bits, a, by)}, 3, 0);
                const xdc_ir_id lost = r_binary(l, XDC_IR_AND, bits, a, r_binary(l, XDC_IR_SUB, bits, r_binary(l, XDC_IR_SHL, bits, r_constant(l, bits, 1), by), r_constant(l, bits, 1)));
                carry = keeps ? r_binary(l, XDC_IR_AND, 1, negative, r_binary(l, XDC_IR_OR, 1, far, r_binary(l, XDC_IR_NE, 1, lost, r_constant(l, bits, 0)))) : XDC_IR_NONE;
            }
            if (!r_write(l, p->rd, value, bits, keeps)) return false;
            return !keeps || r_write(l, XDC_ROP_CARRY, carry, 1, false);
        }
        case XDC_ROP_MASK: {
            const uint64_t full = xdc_pc_width_mask(bits);
            const bool wrap = bits == 32 && whole == 64 && (uint64_t)p->imm >> 32;
            const uint64_t mask = wrap ? full : (uint64_t)p->imm & full;
            a = r_read(l, p->rs, bits);
            if (p->sign2) {
                const xdc_ir_id low = r_constant(l, bits, bits - 1), by = r_binary(l, XDC_IR_AND, bits, r_read(l, p->rt, bits), low);
                const xdc_ir_id other = r_binary(l, XDC_IR_AND, bits, r_binary(l, XDC_IR_SUB, bits, r_constant(l, bits, 0), by), low);
                value = r_binary(l, XDC_IR_OR, bits, r_binary(l, XDC_IR_SHL, bits, a, by), r_binary(l, XDC_IR_LSHR, bits, a, other));
                if (mask != full) value = r_binary(l, XDC_IR_AND, bits, value, r_constant(l, bits, mask));
            } else {
                const unsigned by = p->bytes;
                if (by >= bits) return false;
                const uint64_t left = full << by & full, right = by ? full >> (bits - by) : 0;
                uint64_t can = full;
                if (!by) value = a;
                else if (!(mask & ~left)) value = r_binary(l, XDC_IR_SHL, bits, a, r_constant(l, bits, by)), can = left;
                else if (!(mask & ~right)) value = r_binary(l, XDC_IR_LSHR, bits, a, r_constant(l, bits, bits - by)), can = right;
                else value = r_binary(l, XDC_IR_OR, bits, r_binary(l, XDC_IR_SHL, bits, a, r_constant(l, bits, by)), r_binary(l, XDC_IR_LSHR, bits, a, r_constant(l, bits, bits - by)));
                if ((mask & can) != can) value = r_binary(l, XDC_IR_AND, bits, value, r_constant(l, bits, mask));
            }
            if (wrap) {
                /* A word rotation replicates into both halves before applying
                 * the wrapping mask, whose upper 32 bits are all selected. */
                value = r_resize(l, value, 32, 64, false);
                const xdc_ir_id high = r_binary(l, XDC_IR_SHL, 64, value, r_constant(l, 64, 32));
                const xdc_ir_id low = r_binary(l, XDC_IR_AND, 64, value, r_constant(l, 64, (uint32_t)p->imm));
                value = r_binary(l, XDC_IR_OR, 64, high, low);
                if (p->sign) {
                    const xdc_ir_id keep = r_binary(l, XDC_IR_AND, 64, r_read(l, p->rd, 64), r_constant(l, 64, ~(uint64_t)p->imm));
                    value = r_binary(l, XDC_IR_OR, 64, keep, value);
                }
                return r_write(l, p->rd, value, 64, false);
            }
            if (!p->sign) return r_write(l, p->rd, value, bits, false);
            value = r_resize(l, value, bits, whole, false);
            return r_write(l, p->rd, r_binary(l, XDC_IR_OR, whole, r_binary(l, XDC_IR_AND, whole, r_read(l, p->rd, whole), r_constant(l, whole, ~mask)), value), whole, false);
        }
        case XDC_ROP_LOGIC: {
            const unsigned width = r_bit(l, p->rd) != XDC_IR_NONE ? 1 : whole;
            const xdc_ir_id ones = r_constant(l, width, UINT64_MAX);
            a = r_read(l, p->rs, width);
            if (p->rs == p->rt && !p->sign2) value = p->ir == XDC_IR_XOR ? r_constant(l, width, 0) : a;
            else {
                b = r_read(l, p->rt, width);
                if (p->sign2) b = r_binary(l, XDC_IR_XOR, width, b, ones);
                value = r_binary(l, (xdc_ir_op)p->ir, width, a, b);
            }
            if (p->sign) value = p->rs == p->rt && !p->sign2 && p->ir == XDC_IR_XOR ? ones : r_binary(l, XDC_IR_XOR, width, value, ones);
            return a != XDC_IR_NONE && r_write(l, p->rd, value, width, false);
        }
        case XDC_ROP_READ_CR:
            /* PowerPC numbers CR bits from the most significant end. */
            value = r_constant(l, 32, 0);
            for (unsigned k = 0; k < 32; k++) {
                if (!((uint64_t)p->imm >> (31 - k) & 1)) continue;
                a = r_read(l, XDC_ROP_FIELD0 + k, 32);
                if (k != 31) a = r_binary(l, XDC_IR_SHL, 32, a, r_constant(l, 32, 31 - k));
                value = r_binary(l, XDC_IR_OR, 32, value, a);
            }
            return r_write(l, p->rd, value, 32, false);
        case XDC_ROP_WRITE_CR:
            value = r_read(l, p->rs, 32);
            for (unsigned k = 0; k < 4; k++) {
                a = p->sign && k == 3 ? r_more_unknown(l, 1) : r_make(l, XDC_IR_EXTRACT, 1, &value, 1, 31 - (unsigned)p->imm * 4 - k);
                if (!r_write(l, p->rd + k, a, 1, false)) return false;
            }
            return true;
        case XDC_ROP_BIT:
            if (r_bit(l, p->rs) == XDC_IR_NONE || (uint64_t)p->imm >= whole) return false;
            value = r_read(l, p->rs, whole);
            if (p->imm) value = r_binary(l, XDC_IR_SHL, whole, value, r_constant(l, whole, (uint64_t)p->imm));
            if (p->sign) value = r_binary(l, XDC_IR_OR, whole, r_binary(l, XDC_IR_AND, whole, r_read(l, p->rd, whole), r_constant(l, whole, ~(UINT64_C(1) << p->imm))), value); /* Put into the rest. */
            return r_write(l, p->rd, value, whole, false);
        case XDC_ROP_TEST_LOW:
            a = r_read(l, p->rs, bits);
            b = p->constant ? r_constant(l, bits, (uint64_t)p->imm) : r_read(l, p->rt, bits);
            return r_write(l, p->rd, r_binary(l, (xdc_ir_op)p->ir, 1, a, b), 1, false);
        case XDC_ROP_PRODUCT:
            a = r_resize(l, r_read(l, p->rs, bits), bits, whole, p->sign);
            b = r_resize(l, r_read(l, p->rt, bits), bits, whole, p->sign);
            return r_write(l, p->rd, r_binary(l, XDC_IR_MUL, whole, a, b), whole, false);
        case XDC_ROP_REVERSE:
            if (p->bytes != 2 && p->bytes != 4 && p->bytes != 8) return false;
            return r_write(l, p->rd, r_more_reversed(l, r_read(l, p->rs, p->bytes * 8u), p->bytes), p->bytes * 8u, false);
        case XDC_ROP_STORE_REVERSED:
            if (p->bytes != 2 && p->bytes != 4 && p->bytes != 8) return false;
            return r_more_store(l, r_more_address(l, p), r_more_reversed(l, r_read(l, p->rt, p->bytes * 8u), p->bytes));
        case XDC_ROP_SINGLE:
            switch (p->ir) {
                case XDC_IR_FP_ADD:
                case XDC_IR_FP_SUB:
                case XDC_IR_FP_MUL:
                case XDC_IR_FP_DIV: return r_more_set_real(l, p->rd, r_fp(l, (xdc_ir_op)p->ir, r_real_type(32), (xdc_ir_id[]){r_more_real(l, p->rs, 32), r_more_real(l, p->rt, 32)}, 2, 0), 32);
                case XDC_IR_FP_FUSED: {
                    xdc_ir_id in[3] = {r_more_real(l, p->rs, 32), r_more_real(l, p->rt, 32), r_more_real(l, p->ru, 32)};
                    if (in[0] == XDC_IR_NONE || in[2] == XDC_IR_NONE) return false;
                    if (p->sign) in[0] = r_negated(l, in[0], 32);
                    if (p->sign2) in[2] = r_negated(l, in[2], 32);
                    return r_more_set_real(l, p->rd, r_fp(l, XDC_IR_FP_FUSED, r_real_type(32), in, 3, 0), 32);
                }
                case XDC_IR_FP_I_TO_F:
                case XDC_IR_FP_U_TO_F:
                    if (p->bytes != 8) return false;
                    value = r_typed(l, r_read(l, p->rs, 64), 64, p->ir == XDC_IR_FP_I_TO_F);
                    return r_more_set_real(l, p->rd, r_fp(l, (xdc_ir_op)p->ir, r_real_type(32), &value, 1, 0), 32);
                default: return false;
            }
        default: return false;
    }
}
#endif
