/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_arm32_code.h"
#include "xxdecompiler/xxdecompiler_source.h"
#include <stdlib.h>
#include <string.h>

static bool code_bytes(const xdc_arm32_code *c, uint32_t address, unsigned count, uint8_t *out)
{
    const xdc_arm64_code *image = &c->image;
    if (address < image->address || address - image->address > image->size || image->size - (size_t)(address - image->address) < count) return false;
    const size_t at = (size_t)(address - image->address);
    for (unsigned i = 0; i < count; i++) {
        if (image->valid && !image->valid[at + i]) return false;
        out[i] = image->code[at + i];
    }
    return true;
}
static int32_t code_signed(uint32_t value, unsigned bits)
{
    return (int32_t)(value << (32 - bits)) >> (32 - bits);
}
static uint32_t code_turn(uint32_t value, unsigned amount)
{
    return amount ? value >> amount | value << (32 - amount) : value;
}
/* An encoded immediate shift. */
static void code_shift(xdc_a32_op *o, unsigned kind, unsigned amount)
{
    o->shift = (uint8_t)kind;
    o->amount = (uint8_t)amount;
    if (!amount && (kind == 1 || kind == 2)) o->amount = 32;
    if (!amount && kind == 3) o->shift = 4, o->amount = 1;
}
static void code_data(xdc_a32_op *o, unsigned op, unsigned rd, unsigned rn, bool flags)
{
    o->kind = XDC_A32_DATA;
    o->op = (uint8_t)op;
    o->rd = (uint8_t)rd;
    o->rn = (uint8_t)rn;
    o->flags = flags;
}
static void code_constant(xdc_a32_op *o, uint32_t value)
{
    o->immediate = true;
    o->imm = (int32_t)value;
}
static void code_memory(xdc_a32_op *o, bool load, unsigned bytes, bool sign, unsigned rd, unsigned rn)
{
    o->kind = XDC_A32_ONE;
    o->load = load;
    o->bytes = (uint8_t)bytes;
    o->sign = sign;
    o->rd = (uint8_t)rd;
    o->rn = (uint8_t)rn;
    o->before = true;
}
static void code_many(xdc_a32_op *o, bool load, unsigned rn, unsigned list, bool before, bool minus, bool back)
{
    o->kind = XDC_A32_MANY;
    o->load = load;
    o->rn = (uint8_t)rn;
    o->list = (uint16_t)list;
    o->before = before;
    o->minus = minus;
    o->back = back;
}
static void thumb_short(xdc_a32_op *o, uint32_t w)
{
    const bool flags = !(o->it & 15);
    const unsigned rd = w & 7, rn = w >> 3 & 7, rm = w >> 6 & 7;
    switch (w >> 12) {
        case 0:
        case 1:
            if ((w >> 11 & 3) != 3) {
                code_data(o, XDC_A32_MOV, rd, 0, flags);
                o->rm = (uint8_t)rn;
                if (w >> 6 & 63 || w >> 11 & 3) code_shift(o, w >> 11 & 3, w >> 6 & 31);
                return;
            }
            code_data(o, w >> 9 & 1 ? XDC_A32_SUB : XDC_A32_ADD, rd, rn, flags);
            if (w >> 10 & 1) code_constant(o, rm);
            else o->rm = (uint8_t)rm;
            return;
        case 2:
        case 3: {
            static const uint8_t op[] = {XDC_A32_MOV, XDC_A32_CMP, XDC_A32_ADD, XDC_A32_SUB};
            const unsigned which = w >> 11 & 3, reg = w >> 8 & 7;
            code_data(o, op[which], reg, reg, which == 1 || flags);
            code_constant(o, w & 255);
            return;
        }
        case 4:
            if (!(w >> 10 & 3)) {
                static const uint8_t op[] = {XDC_A32_AND, XDC_A32_EOR, XDC_A32_MOV, XDC_A32_MOV, XDC_A32_MOV, XDC_A32_ADC, XDC_A32_SBC, XDC_A32_MOV,
                                             XDC_A32_TST, XDC_A32_RSB, XDC_A32_CMP, XDC_A32_CMN, XDC_A32_ORR, 0,           XDC_A32_BIC, XDC_A32_MVN};
                const unsigned which = w >> 6 & 15;
                if (which == 13) {
                    o->kind = XDC_A32_MULTIPLY;
                    o->rd = o->rm = (uint8_t)rd;
                    o->rn = (uint8_t)rn;
                    o->ra = 15;
                    o->flags = flags;
                    return;
                }
                code_data(o, op[which], rd, rd, flags || which == 8 || which == 10 || which == 11);
                o->rm = (uint8_t)rn;
                if (which == 9) o->rn = (uint8_t)rn, code_constant(o, 0);
                if (op[which] == XDC_A32_MOV) {
                    o->rm = (uint8_t)rd;
                    o->rs = (uint8_t)rn;
                    o->by_register = true;
                    o->shift = which == 2 ? 0 : which == 3 ? 1 : which == 4 ? 2 : 3;
                }
                return;
            }
            if ((w >> 10 & 3) == 1) {
                const unsigned high = (w >> 4 & 8) | rd, other = w >> 3 & 15;
                switch (w >> 8 & 3) {
                    case 0: code_data(o, XDC_A32_ADD, high, high, false); break;
                    case 1: code_data(o, XDC_A32_CMP, high, high, true); break;
                    case 2: code_data(o, XDC_A32_MOV, high, 0, false); break;
                    default: o->kind = w >> 7 & 1 ? XDC_A32_CALL_REGISTER : XDC_A32_JUMP_REGISTER; break;
                }
                o->rm = (uint8_t)other;
                return;
            }
            code_memory(o, true, 4, false, w >> 8 & 7, 15);
            code_constant(o, (w & 255) * 4);
            return;
        case 5: {
            static const uint8_t bytes[] = {4, 2, 1, 1, 4, 2, 1, 2};
            const unsigned which = w >> 9 & 7;
            code_memory(o, which >= 3, bytes[which], which == 3 || which == 7, rd, rn);
            o->rm = (uint8_t)rm;
            return;
        }
        case 6:
        case 7:
        case 8: {
            const unsigned bytes = w >> 12 == 6 ? 4 : w >> 12 == 7 ? 1 : 2;
            code_memory(o, w >> 11 & 1, bytes, false, rd, rn);
            code_constant(o, (w >> 6 & 31) * bytes);
            return;
        }
        case 9:
            code_memory(o, w >> 11 & 1, 4, false, w >> 8 & 7, 13);
            code_constant(o, (w & 255) * 4);
            return;
        case 10:
            if (w >> 11 & 1) code_data(o, XDC_A32_ADD, w >> 8 & 7, 13, false), code_constant(o, (w & 255) * 4);
            else code_data(o, XDC_A32_MOV, w >> 8 & 7, 0, false), code_constant(o, ((o->address + 4) & ~3u) + (w & 255) * 4);
            return;
        case 11:
            if ((w & 0x0f00) == 0) {
                code_data(o, w >> 7 & 1 ? XDC_A32_SUB : XDC_A32_ADD, 13, 13, false);
                code_constant(o, (w & 127) * 4);
            } else if ((w & 0x0500) == 0x0100) {
                o->kind = XDC_A32_JUMP_ZERO;
                o->minus = w >> 11 & 1;
                o->rn = (uint8_t)rd;
                o->target = o->address + 4 + ((w >> 9 & 1) << 6 | (w >> 3 & 31) << 1);
            } else if ((w & 0x0f00) == 0x0200) {
                o->kind = XDC_A32_EXTEND;
                o->rd = (uint8_t)rd, o->rm = (uint8_t)rn, o->rn = 15;
                o->bytes = w >> 6 & 1 ? 1 : 2;
                o->sign = !(w >> 7 & 1);
            } else if ((w & 0x0e00) == 0x0400) code_many(o, false, 13, (w & 255) | (w >> 8 & 1) << 14, true, true, true);
            else if ((w & 0x0e00) == 0x0c00) code_many(o, true, 13, (w & 255) | (w >> 8 & 1) << 15, false, false, true);
            else if ((w & 0x0f00) == 0x0a00 && (w >> 6 & 3) != 2) {
                o->kind = XDC_A32_REVERSE;
                o->op = (uint8_t)(w >> 6 & 3);
                o->rd = (uint8_t)rd, o->rm = (uint8_t)rn;
            } else if ((w & 0x0f00) == 0x0f00) {
                o->kind = XDC_A32_NOTHING;
                if (w & 15) o->next_it = (uint8_t)w;
            } else if ((w & 0x0f00) == 0x0e00) o->kind = XDC_A32_TRAP;
            return;
        case 12: {
            const unsigned base = w >> 8 & 7;
            const bool load = w >> 11 & 1;
            code_many(o, load, base, w & 255, false, false, !load || !(w >> base & 1));
            return;
        }
        case 13:
            if ((w >> 8 & 15) == 14) o->kind = XDC_A32_TRAP;
            else if ((w >> 8 & 15) != 15) {
                o->kind = XDC_A32_JUMP;
                o->condition = w >> 8 & 15;
                o->target = o->address + 4 + (uint32_t)code_signed(w & 255, 8) * 2;
            }
            return;
        case 14:
            if (w >> 11 & 1) return;
            o->kind = XDC_A32_JUMP;
            o->target = o->address + 4 + (uint32_t)code_signed(w & 0x7ff, 11) * 2;
            return;
        default: return;
    }
}
/* Data processing of T32's own order of operations; false for a hole. */
static bool thumb_operation(xdc_a32_op *o, unsigned op, unsigned rd, unsigned rn, bool flags)
{
    static const uint8_t map[] = {XDC_A32_AND, XDC_A32_BIC, XDC_A32_ORR, XDC_A32_ORN, XDC_A32_EOR, 255, 255, 255, XDC_A32_ADD, 255, XDC_A32_ADC, XDC_A32_SBC, 255, XDC_A32_SUB, XDC_A32_RSB, 255};
    unsigned to = map[op];
    if (to == 255) return false;
    if (rd == 15 && flags) {
        to = to == XDC_A32_AND ? XDC_A32_TST : to == XDC_A32_EOR ? XDC_A32_TEQ : to == XDC_A32_ADD ? XDC_A32_CMN : to == XDC_A32_SUB ? XDC_A32_CMP : 255;
        if (to == 255) return false;
    }
    if (rn == 15 && to == XDC_A32_ORR) to = XDC_A32_MOV;
    if (rn == 15 && to == XDC_A32_ORN) to = XDC_A32_MVN;
    code_data(o, to, rd, rn, flags);
    return true;
}
static void thumb_vector(xdc_a32_op *o, uint32_t w)
{
    if ((w >> 24 & 0xef) == 0xef) w = (w & 0x00ffffffu) | 0xf2000000u | (w >> 28 & 1) << 24;
    else if (w >> 24 == 0xf9) w = (w & 0x00ffffffu) | 0xf4000000u;
    o->kind = XDC_A32_VECTOR;
    o->word = w;
}
static void thumb_long(xdc_a32_op *o, uint32_t w)
{
    const unsigned rn = w >> 16 & 15, rd = w >> 8 & 15, rt = w >> 12 & 15, rm = w & 15;
    const bool flags = w >> 20 & 1;
    const unsigned amount = (w >> 10 & 28) | (w >> 6 & 3);
    if ((w & 0xef000000u) == 0xef000000u || (w & 0xff100000u) == 0xf9000000u || ((w & 0xfc000000u) == 0xec000000u && (w >> 9 & 7) == 5)) {
        thumb_vector(o, w);
        return;
    }
    if ((w & 0xfe400000u) == 0xe8000000u) { /* LDM, STM */
        const unsigned mode = w >> 23 & 3;
        if (mode == 0 || mode == 3) return;
        code_many(o, flags, rn, w & 0xffff, mode == 2, mode == 2, w >> 21 & 1);
        return;
    }
    if ((w & 0xfff0ffe0u) == 0xe8d0f000u) { /* TBB, TBH */
        o->kind = XDC_A32_TABLE;
        o->rn = (uint8_t)rn, o->rm = (uint8_t)rm;
        o->bytes = w >> 4 & 1 ? 2 : 1;
        return;
    }
    if ((w & 0xfe400000u) == 0xe8400000u) { /* LDRD, STRD */
        if (!(w >> 24 & 1) && !(w >> 21 & 1)) return; /* Exclusive accesses. */
        code_memory(o, flags, 4, false, rt, rn);
        o->kind = XDC_A32_PAIR;
        o->ra = (uint8_t)rd;
        code_constant(o, (w & 255) * 4);
        if (!(w >> 23 & 1)) o->imm = -o->imm;
        o->before = w >> 24 & 1;
        o->back = w >> 21 & 1;
        return;
    }
    if ((w & 0xfe000000u) == 0xea000000u) { /* Shifted register */
        if ((w >> 21 & 15) == 6) {
            if (flags || w >> 4 & 1) return;
            o->kind = XDC_A32_PACK;
            o->rd = (uint8_t)rd, o->rn = (uint8_t)rn, o->rm = (uint8_t)rm;
            o->op = w >> 5 & 1;
            o->amount = (uint8_t)(o->op && !amount ? 32 : amount);
            return;
        }
        if (!thumb_operation(o, w >> 21 & 15, rd, rn, flags)) return;
        o->rm = (uint8_t)rm;
        if (w >> 4 & 3 || amount) code_shift(o, w >> 4 & 3, amount);
        return;
    }
    if ((w & 0xf8000000u) == 0xf0000000u && !(w >> 15 & 1)) {
        const uint32_t imm12 = (w >> 26 & 1) << 11 | (w >> 12 & 7) << 8 | (w & 255);
        if (!(w >> 25 & 1)) { /* Modified immediate */
            uint32_t value = w & 255;
            if (!thumb_operation(o, w >> 21 & 15, rd, rn, flags)) return;
            if (imm12 >> 10) {
                value = code_turn(128 | (value & 127), imm12 >> 7);
                o->carry = value >> 31 ? 2 : 1;
            } else if (imm12 >> 8 == 1) value |= value << 16;
            else if (imm12 >> 8 == 2) value = value << 8 | value << 24;
            else if (imm12 >> 8 == 3) value *= 0x01010101u;
            code_constant(o, value);
            return;
        }
        switch (w >> 20 & 31) {
            case 0:
            case 10: {
                const bool minus = (w >> 20 & 31) == 10;
                if (rn == 15) code_data(o, XDC_A32_MOV, rd, 0, false), code_constant(o, ((o->address + 4) & ~3u) + (minus ? 0u - imm12 : imm12));
                else code_data(o, minus ? XDC_A32_SUB : XDC_A32_ADD, rd, rn, false), code_constant(o, imm12);
                return;
            }
            case 4:
                code_data(o, XDC_A32_MOV, rd, 0, false);
                code_constant(o, rn << 12 | imm12);
                return;
            case 12:
                o->kind = XDC_A32_TOP;
                o->rd = (uint8_t)rd;
                code_constant(o, rn << 12 | imm12);
                return;
            case 16: case 18: case 24: case 26: { /* SSAT and USAT */
                unsigned amount = (w >> 10 & 28) | (w >> 6 & 3);
                if (w & 32 || rd == 15 || rn == 15 || ((w >> 21 & 1) && !amount)) return; /* SSAT16, USAT16 */
                o->kind = XDC_A32_SATURATE;
                o->rd = (uint8_t)rd, o->rm = (uint8_t)rn;
                o->shift = w >> 21 & 1 ? 2 : 0;
                o->amount = (uint8_t)amount;
                o->sign = !(w >> 23 & 1);
                o->bits = (uint8_t)((w & 31) + o->sign);
                return;
            }
            case 20:
            case 28:
            case 22: {
                const unsigned low = (w >> 10 & 28) | (w >> 6 & 3), last = w & 31;
                o->rd = (uint8_t)rd, o->rn = (uint8_t)rn;
                o->amount = (uint8_t)low;
                if ((w >> 20 & 31) == 22) {
                    if (last < low) return;
                    o->kind = XDC_A32_INSERT;
                    o->bits = (uint8_t)(last - low + 1);
                } else {
                    o->kind = XDC_A32_FIELD;
                    o->sign = (w >> 20 & 31) == 20;
                    o->bits = (uint8_t)(last + 1);
                }
                return;
            }
            default: return;
        }
    }
    if ((w & 0xf8000000u) == 0xf0000000u) { /* Branches and miscellaneous */
        const uint32_t sign = w >> 26 & 1, j1 = w >> 13 & 1, j2 = w >> 11 & 1;
        if ((w & 0xd000u) == 0x8000u) {
            if ((w >> 22 & 15) >= 14) {
                if ((w & 0xfff0ffffu) == 0xf3a08000u) o->kind = XDC_A32_NOTHING; /* NOP.W */
                if ((w & 0xfff0f000u) == 0xf7f0a000u) o->kind = XDC_A32_TRAP;
                return;
            }
            o->kind = XDC_A32_JUMP;
            o->condition = w >> 22 & 15;
            o->target = o->address + 4 + (uint32_t)code_signed(sign << 20 | j2 << 19 | j1 << 18 | (w >> 16 & 63) << 12 | (w & 0x7ff) << 1, 21);
            return;
        }
        if ((w >> 12 & 13) == 12) return; /* BLX to A32 code */
        o->kind = w >> 14 & 1 ? XDC_A32_CALL : XDC_A32_JUMP;
        o->target = o->address + 4 + (uint32_t)code_signed(sign << 24 | (j1 ^ sign ^ 1) << 23 | (j2 ^ sign ^ 1) << 22 | (w >> 16 & 0x3ff) << 12 | (w & 0x7ff) << 1, 25);
        return;
    }
    if ((w & 0xfe000000u) == 0xf8000000u) { /* One register */
        const unsigned size = w >> 21 & 3;
        if (size == 3) return;
        const bool sign = w >> 24 & 1;
        if (sign && (!flags || size == 2)) return;
        if (flags && size < 2 && rt == 15) { /* PLD, PLI */
            o->kind = XDC_A32_NOTHING;
            return;
        }
        code_memory(o, flags, 1u << size, sign, rt, rn);
        if (rn == 15) {
            if (!flags) {
                o->kind = XDC_A32_UNKNOWN;
                return;
            }
            code_constant(o, w & 0xfff);
            if (!(w >> 23 & 1)) o->imm = -o->imm;
        } else if (w >> 23 & 1) code_constant(o, w & 0xfff);
        else if (!(w >> 6 & 63)) {
            o->rm = (uint8_t)rm;
            o->amount = w >> 4 & 3;
        } else if (w >> 11 & 1 && (w >> 8 & 7) != 6 && w >> 8 & 5) { /* Without P and W it is no instruction. */
            code_constant(o, w & 255);
            if (!(w >> 9 & 1)) o->imm = -o->imm;
            o->before = w >> 10 & 1;
            o->back = w >> 8 & 1;
        } else o->kind = XDC_A32_UNKNOWN;
        return;
    }
    if ((w & 0xff80f0f0u) == 0xfa00f000u) { /* Shift by a register */
        code_data(o, XDC_A32_MOV, rd, 0, flags);
        o->rm = (uint8_t)rn, o->rs = (uint8_t)rm;
        o->by_register = true;
        o->shift = w >> 21 & 3;
        return;
    }
    if ((w & 0xff80f0c0u) == 0xfa00f080u) { /* Extensions */
        const unsigned op = w >> 20 & 7;
        if (op == 2 || op == 3 || op > 5) return;
        o->kind = XDC_A32_EXTEND;
        o->rd = (uint8_t)rd, o->rn = (uint8_t)rn, o->rm = (uint8_t)rm;
        o->bytes = op < 2 ? 2 : 1;
        o->sign = !(op & 1);
        o->amount = (uint8_t)((w >> 4 & 3) * 8);
        return;
    }
    if ((w & 0xfff0f0c0u) == 0xfa90f080u) {
        static const uint8_t op[] = {0, 1, 2, 3};
        o->kind = XDC_A32_REVERSE;
        o->op = op[w >> 4 & 3];
        o->rd = (uint8_t)rd, o->rm = (uint8_t)rm;
        return;
    }
    if ((w & 0xfff0f0f0u) == 0xfab0f080u) {
        o->kind = XDC_A32_ZEROS;
        o->rd = (uint8_t)rd, o->rm = (uint8_t)rm;
        return;
    }
    if ((w & 0xff800000u) == 0xfb000000u) {
        const unsigned op = w >> 20 & 7, low = w >> 4 & 15;
        o->rd = (uint8_t)rd, o->rn = (uint8_t)rn, o->rm = (uint8_t)rm, o->ra = (uint8_t)rt;
        if (op == 0 && low < 2) o->kind = XDC_A32_MULTIPLY, o->minus = low;
        else if (op == 1 && low < 4) o->kind = XDC_A32_MULTIPLY_HALF, o->op = (uint8_t)(low >> 1 | (low & 1) << 1);
        else if ((op == 5 || op == 6) && low < 2) o->kind = XDC_A32_MULTIPLY_HIGH, o->minus = op == 6, o->op = (uint8_t)low;
        return;
    }
    if ((w & 0xff800000u) == 0xfb800000u) {
        const unsigned op = w >> 20 & 7, low = w >> 4 & 15;
        o->rd = (uint8_t)rt, o->ra = (uint8_t)rd, o->rn = (uint8_t)rn, o->rm = (uint8_t)rm;
        if ((op == 1 || op == 3) && low == 15) o->kind = XDC_A32_DIVIDE, o->rd = (uint8_t)rd, o->sign = op == 1;
        else if ((op == 0 || op == 2 || op == 4 || op == 6) && low == 0) o->kind = XDC_A32_MULTIPLY_LONG, o->sign = !(op & 2), o->more = op >> 2;
        return;
    }
}
static void arm_word(xdc_a32_op *o, uint32_t w)
{
    const unsigned rn = w >> 16 & 15, rd = w >> 12 & 15, rs = w >> 8 & 15, rm = w & 15, op = w >> 21 & 15;
    const bool flags = w >> 20 & 1;
    o->condition = w >> 28;
    if (o->condition == 15) {
        o->condition = 14;
        if ((w & 0xfe000000u) == 0xf2000000u || (w & 0xff100000u) == 0xf4000000u) o->kind = XDC_A32_VECTOR, o->word = w;
        else if (w == 0xf57ff05bu || w == 0xf57ff05fu) o->kind = XDC_A32_BARRIER;
        else if ((w & 0xfd70f000u) == 0xf550f000u) o->kind = XDC_A32_NOTHING; /* PLD */
        return;
    }
    if (rn < 13 && rd < 13 && ((w & 0xfff00fffu) == 0xe1900f9fu || (rm < 13 && (w & 0xfff00ff0u) == 0xe1800f90u))) {
        o->kind = XDC_A32_EXCLUSIVE;
        o->rn = (uint8_t)rn;
        o->rd = (uint8_t)rd;
        o->rm = (uint8_t)rm;
        o->load = flags;
        return;
    }
    switch (w >> 25 & 7) {
        case 0:
            if ((w & 0x90u) == 0x90u) {
                if ((w & 0x60u) == 0) { /* Multiplications */
                    if (!(w >> 24 & 1)) {
                        o->rd = (uint8_t)rn, o->rn = (uint8_t)rm, o->rm = (uint8_t)rs, o->ra = (uint8_t)rd;
                        o->flags = flags;
                        if (op == 0) o->kind = XDC_A32_MULTIPLY, o->ra = 15;
                        else if (op == 1) o->kind = XDC_A32_MULTIPLY;
                        else if (op == 3) o->kind = XDC_A32_MULTIPLY, o->minus = true;
                        else if (op >= 4) o->kind = XDC_A32_MULTIPLY_LONG, o->rd = (uint8_t)rd, o->ra = (uint8_t)rn, o->sign = op >> 1 & 1, o->more = op & 1;
                    }
                    return;
                }
                const unsigned kind = w >> 5 & 3; /* 1 H, 2 SB or LDRD, 3 SH or STRD */
                const bool before = w >> 24 & 1;
                if (!before && w >> 21 & 1) return;
                if (flags) code_memory(o, true, kind == 2 ? 1 : 2, kind >= 2, rd, rn);
                else if (kind == 1) code_memory(o, false, 2, false, rd, rn);
                else {
                    if (rd & 1) return;
                    code_memory(o, kind == 2, 4, false, rd, rn);
                    o->kind = XDC_A32_PAIR;
                    o->ra = (uint8_t)(rd + 1);
                }
                o->before = before;
                o->back = !before || w >> 21 & 1;
                o->minus = !(w >> 23 & 1);
                if (w >> 22 & 1) {
                    code_constant(o, rs << 4 | rm);
                    if (o->minus) o->imm = -o->imm, o->minus = false;
                } else o->rm = (uint8_t)rm;
                return;
            }
            if ((w & 0x01900000u) == 0x01000000u) { /* Miscellaneous */
                if ((w & 0x0ffffff0u) == 0x012fff10u) o->kind = XDC_A32_JUMP_REGISTER, o->rm = (uint8_t)rm;
                else if ((w & 0x0ffffff0u) == 0x012fff30u) o->kind = XDC_A32_CALL_REGISTER, o->rm = (uint8_t)rm;
                else if ((w & 0x0fff0ff0u) == 0x016f0f10u) o->kind = XDC_A32_ZEROS, o->rd = (uint8_t)rd, o->rm = (uint8_t)rm;
                else if ((w & 0x0ff00090u) == 0x01000080u || (w & 0x0ff0f090u) == 0x01600080u) {
                    o->kind = XDC_A32_MULTIPLY_HALF;
                    o->rd = (uint8_t)rn, o->rn = (uint8_t)rm, o->rm = (uint8_t)rs, o->ra = (uint8_t)(op == 8 ? rd : 15);
                    o->op = (uint8_t)((w >> 5 & 1) | (w >> 6 & 1) << 1);
                }
                return;
            }
            code_data(o, op, rd, rn, flags);
            o->rm = (uint8_t)rm;
            if (w >> 4 & 1) o->by_register = true, o->shift = w >> 5 & 3, o->rs = (uint8_t)rs;
            else if (w >> 5 & 127) code_shift(o, w >> 5 & 3, w >> 7 & 31);
            break;
        case 1:
            if ((w & 0x0ff00000u) == 0x03000000u) {
                code_data(o, XDC_A32_MOV, rd, 0, false);
                code_constant(o, rn << 12 | (w & 0xfff));
                return;
            }
            if ((w & 0x0ff00000u) == 0x03400000u) {
                o->kind = XDC_A32_TOP;
                o->rd = (uint8_t)rd;
                code_constant(o, rn << 12 | (w & 0xfff));
                return;
            }
            if ((w & 0x01900000u) == 0x01000000u) {
                if ((w & 0x0fffff00u) == 0x0320f000u) o->kind = XDC_A32_NOTHING; /* NOP and hints */
                return;
            }
            code_data(o, op, rd, rn, flags);
            code_constant(o, code_turn(w & 255, rs * 2));
            if (rs) o->carry = o->imm < 0 ? 2 : 1;
            break;
        case 2:
        case 3:
            if (w >> 25 & 1 && w >> 4 & 1) { /* Media */
                const unsigned which = w >> 20 & 31;
                o->rd = (uint8_t)rd, o->rn = (uint8_t)rn, o->rm = (uint8_t)rm;
                if (which >= 8 && which <= 15 && (w >> 5 & 7) == 3 && !(w >> 8 & 3) && (which & 3) >= 2) {
                    o->kind = XDC_A32_EXTEND;
                    o->bytes = which & 1 ? 2 : 1;
                    o->sign = !(which >> 2 & 1);
                    o->amount = (uint8_t)((w >> 10 & 3) * 8);
                } else if ((w & 0x0fa00030u) == 0x06a00010u && rd != 15 && rm != 15) {
                    o->kind = XDC_A32_SATURATE;
                    o->shift = w >> 6 & 1 ? 2 : 0;
                    o->amount = (uint8_t)(w >> 7 & 31);
                    if (o->shift && !o->amount) o->amount = 32;
                    o->sign = !(w >> 22 & 1);
                    o->bits = (uint8_t)((w >> 16 & 31) + o->sign);
                } else if (which == 8 && !(w >> 5 & 1)) {
                    o->kind = XDC_A32_PACK;
                    o->op = w >> 6 & 1;
                    o->amount = (uint8_t)(o->op && !(w >> 7 & 31) ? 32 : w >> 7 & 31);
                } else if ((w & 0x0fff0ff0u) == 0x06bf0f30u) o->kind = XDC_A32_REVERSE;
                else if ((w & 0x0fff0ff0u) == 0x06bf0fb0u) o->kind = XDC_A32_REVERSE, o->op = 1;
                else if ((w & 0x0fff0ff0u) == 0x06ff0f30u) o->kind = XDC_A32_REVERSE, o->op = 2;
                else if ((w & 0x0fff0ff0u) == 0x06ff0fb0u) o->kind = XDC_A32_REVERSE, o->op = 3;
                else if ((which == 17 || which == 19) && rd == 15 && (w >> 5 & 7) == 0) o->kind = XDC_A32_DIVIDE, o->rd = (uint8_t)rn, o->rn = (uint8_t)rm, o->rm = (uint8_t)rs, o->sign = which == 17;
                else if (which == 21 && ((w >> 6 & 3) == 0 || (w >> 6 & 3) == 3)) {
                    o->kind = XDC_A32_MULTIPLY_HIGH;
                    o->rd = (uint8_t)rn, o->rn = (uint8_t)rm, o->rm = (uint8_t)rs, o->ra = (uint8_t)rd;
                    o->minus = w >> 6 & 1;
                    o->op = w >> 5 & 1;
                } else if ((which & 0x1a) == 0x1a && (w >> 5 & 3) == 2) {
                    o->kind = XDC_A32_FIELD;
                    o->rn = (uint8_t)rm;
                    o->sign = !(which >> 2 & 1);
                    o->amount = w >> 7 & 31;
                    o->bits = (uint8_t)((w >> 16 & 31) + 1);
                } else if ((which & 0x1e) == 0x1c && (w >> 5 & 3) == 0 && (w >> 16 & 31) >= (w >> 7 & 31)) {
                    o->kind = XDC_A32_INSERT;
                    o->rn = (uint8_t)rm;
                    o->amount = w >> 7 & 31;
                    o->bits = (uint8_t)((w >> 16 & 31) - o->amount + 1);
                } else if ((w & 0x0ff000f0u) == 0x07f000f0u) o->kind = XDC_A32_TRAP;
                return;
            }
            if (!(w >> 24 & 1) && w >> 21 & 1) return; /* Unprivileged */
            code_memory(o, flags, w >> 22 & 1 ? 1 : 4, false, rd, rn);
            o->before = w >> 24 & 1;
            o->back = !o->before || w >> 21 & 1;
            o->minus = !(w >> 23 & 1);
            if (w >> 25 & 1) {
                o->rm = (uint8_t)rm;
                if (w >> 5 & 127) code_shift(o, w >> 5 & 3, w >> 7 & 31);
            } else {
                code_constant(o, w & 0xfff);
                if (o->minus) o->imm = -o->imm, o->minus = false;
            }
            return;
        case 4:
            if (w >> 22 & 1) return;
            code_many(o, flags, rn, w & 0xffff, w >> 24 & 1, !(w >> 23 & 1), w >> 21 & 1);
            return;
        case 5:
            o->kind = w >> 24 & 1 ? XDC_A32_CALL : XDC_A32_JUMP;
            o->target = o->address + 8 + (uint32_t)code_signed(w & 0xffffff, 24) * 4;
            return;
        default:
            if ((w >> 9 & 7) == 5 && (w >> 24 & 15) != 15) o->kind = XDC_A32_VECTOR, o->word = w;
            return;
    }
    if (o->kind == XDC_A32_DATA && (o->op == XDC_A32_MOV || o->op == XDC_A32_MVN)) o->rn = 0;
    /* ADR */
    if (o->kind == XDC_A32_DATA && o->immediate && rn == 15 && !flags && (o->op == XDC_A32_ADD || o->op == XDC_A32_SUB)) {
        const uint32_t to = o->address + 8 + (o->op == XDC_A32_ADD ? (uint32_t)o->imm : 0u - (uint32_t)o->imm);
        code_data(o, XDC_A32_MOV, rd, 0, false);
        code_constant(o, to);
        o->carry = 0;
    }
}
bool xdc_a32_decode(const xdc_arm32_code *c, uint32_t address, unsigned it, xdc_a32_op *o)
{
    uint8_t b[4];
    memset(o, 0, sizeof(*o));
    o->address = address;
    o->condition = 14;
    if (!c->thumb) {
        if (address & 3 || !code_bytes(c, address, 4, b)) return false;
        o->size = 4;
        o->word = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
        arm_word(o, o->word);
    } else {
        if (address & 1 || !code_bytes(c, address, 2, b)) return false;
        uint32_t w = b[0] | (uint32_t)b[1] << 8;
        o->it = (uint8_t)(it & 15 ? it : 0);
        o->next_it = (uint8_t)(it & 7 ? (it & 0xe0) | (it << 1 & 0x1f) : 0);
        o->size = 2;
        if (w >> 11 >= 29) {
            if (!code_bytes(c, address + 2, 2, b)) return false;
            w = w << 16 | b[0] | (uint32_t)b[1] << 8;
            o->size = 4;
        }
        o->word = w;
        if (o->size == 2) thumb_short(o, w);
        else thumb_long(o, w);
        if (o->it) {
            /* Only the last instruction of a block may leave it. */
            if (o->condition != 14 || o->kind == XDC_A32_JUMP_ZERO) o->kind = XDC_A32_UNKNOWN;
            o->condition = o->it >> 4;
        }
    }
    if (c->tls_count && o->size == 4 && !o->it && (o->word & 0xffff0fffu) == 0xee1d0f70u && (o->word >> 12 & 15) < 13) {
        o->kind = XDC_A32_THREAD;
        o->rd = (uint8_t)(o->word >> 12 & 15);
    }
    if (o->kind == XDC_A32_DATA) {
        const bool compares = o->op >= XDC_A32_TST && o->op <= XDC_A32_CMN;
        if (compares && !o->flags) o->kind = XDC_A32_UNKNOWN;
        if (compares) o->rd = 15;
        else if (o->rd == 15) { /* A jump: only the plain forms. */
            if (o->op == XDC_A32_MOV && !o->immediate && !o->amount && !o->by_register && !o->flags) o->kind = XDC_A32_JUMP_REGISTER;
            else if (!c->thumb && o->op == XDC_A32_ADD && !o->flags && !o->immediate && !o->by_register &&
                     !o->shift && !o->amount && o->rn != 15 && o->rm != 15 && o->condition == 14) {
                /* A32 PIC switches load their relative word separately. */
                o->kind = XDC_A32_TABLE;
                o->bytes = 0;
            } else if (o->op != XDC_A32_ADD || o->flags) o->kind = XDC_A32_UNKNOWN;
        }
    }
    if (o->kind == XDC_A32_ONE && ((o->rd == 15 && (!o->load || o->bytes != 4)) || (o->rn == 15 && o->back))) o->kind = XDC_A32_UNKNOWN;
    if (o->kind == XDC_A32_ONE && o->back && o->rd == o->rn) o->kind = XDC_A32_UNKNOWN;
    if (o->kind == XDC_A32_MANY && (o->rn == 15 || !o->list || (o->back && o->load && o->list >> o->rn & 1) || (!o->load && o->list >> 15))) o->kind = XDC_A32_UNKNOWN;
    return true;
}
bool xdc_a32_constant(const xdc_arm32_code *c, uint32_t address, unsigned bytes, uint64_t *value)
{
    const xdc_arm64_code *image = &c->image;
    for (size_t i = 0; i < image->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *r = image->readonly + i;
        if (!r->data || address < r->address || address - r->address > r->size || r->size - (address - r->address) < bytes) continue;
        *value = 0;
        for (unsigned k = 0; k < bytes; k++) *value |= (uint64_t)r->data[(size_t)(address - r->address) + k] << 8 * k;
        return true;
    }
    return false;
}
bool xdc_a32_vector_memory(uint32_t w, xdc_a32_vectors *v)
{
    static const uint8_t registers[] = {4, 4, 4, 4, 3, 3, 3, 1, 2, 2, 2};
    memset(v, 0, sizeof(*v));
    v->rn = w >> 16 & 15;
    v->rm = 15;
    if ((w & 0xff100000u) == 0xf4000000u) { /* VLD1, VST1 of whole registers; the others move elements about. */
        const unsigned type = w >> 8 & 15;
        if (v->rn == 15) return false;
        if (w >> 23 & 1) { /* VLD1 of a single lane. */
            if (!(w >> 21 & 1) || (type != 0 && type != 4 && type != 8)) return false;
            const unsigned size = type >> 2;
            const unsigned field = w >> 4 & 15;
            if ((!size && (field & 1)) || (size == 1 && (field & 2)) ||
                (size == 2 && (field & 7) && (field & 7) != 3)) return false;
            v->lane_bytes = 1u << size;
            v->lane = field >> (size + 1);
            v->count = 1;
        } else {
            if (type != 2 && type != 6 && type != 7 && type != 10) return false;
            v->count = registers[type];
        }
        v->first = (w >> 22 & 1) << 4 | (w >> 12 & 15);
        v->load = w >> 21 & 1;
        v->back = (w & 15) != 15;
        v->by = v->lane_bytes ? (int32_t)v->lane_bytes : (int32_t)v->count * 8;
        if (v->back && (w & 15) != 13) v->rm = w & 15;
        return v->first + v->count <= 32;
    }
    if (w >> 28 == 15 || (w & 0x0e000e00u) != 0x0c000a00u) return false;
    const bool up = w >> 23 & 1, before = w >> 24 & 1, back = w >> 21 & 1;
    const int32_t bytes = (int32_t)(w & 255) * 4;
    v->single = !(w >> 8 & 1);
    v->load = w >> 20 & 1;
    v->first = v->single ? (w >> 12 & 15) << 1 | (w >> 22 & 1) : (w >> 22 & 1) << 4 | (w >> 12 & 15);
    if (before && !back) {
        v->count = 1;
        v->offset = up ? bytes : -bytes;
        return true;
    }
    if (before == up || !bytes || v->rn == 15 || (!v->single && w & 1)) return false; /* Also VMOV of two registers. */
    v->count = (unsigned)bytes / (v->single ? 4 : 8);
    v->back = back;
    v->by = up ? bytes : -bytes;
    v->offset = up ? 0 : -bytes;
    return v->first + v->count <= 32;
}
void xdc_a32_vector_decode(uint32_t w, xdc_a32_vector *v)
{
    const unsigned d = (w >> 22 & 1) << 4 | (w >> 12 & 15), n = (w >> 7 & 1) << 4 | (w >> 16 & 15), m = (w >> 5 & 1) << 4 | (w & 15);
    const unsigned sd = (w >> 12 & 15) << 1 | (w >> 22 & 1), sn = (w >> 16 & 15) << 1 | (w >> 7 & 1), sm = (w & 15) << 1 | (w >> 5 & 1);
    memset(v, 0, sizeof(*v));
    v->count = 1;
    v->dbl = w >> 8 & 1;
    v->rt = w >> 12 & 15;
    v->rt2 = w >> 16 & 15;
    if (w >> 28 != 15 && (w & 0x0f000e10u) == 0x0e000a00u) { /* Data processing */
        const unsigned which = (w >> 23 & 1) << 2 | (w >> 20 & 3), minus = w >> 6 & 1;
        static const uint8_t op[7][2] = {{XDC_A32_FMLA, XDC_A32_FMLS}, {XDC_A32_FNMLS, XDC_A32_FNMLA}, {XDC_A32_FMUL, XDC_A32_FNMUL}, {XDC_A32_FADD, XDC_A32_FSUB},
                                         {XDC_A32_FDIV, 255},          {XDC_A32_FFNMS, XDC_A32_FFNMA}, {XDC_A32_FFMA, XDC_A32_FFMS}};
        v->d = (uint8_t)(v->dbl ? d : sd), v->n = (uint8_t)(v->dbl ? n : sn), v->m = (uint8_t)(v->dbl ? m : sm);
        if (which < 7) {
            if (op[which][minus] == 255) return;
            v->kind = XDC_A32_V_ARITHMETIC;
            v->op = op[which][minus];
            return;
        }
        if (!minus) {
            const uint64_t i = (w >> 16 & 15) << 4 | (w & 15);
            v->kind = XDC_A32_V_CONSTANT;
            v->value = v->dbl ? (i >> 7) << 63 | (i >> 6 & 1 ? UINT64_C(0x3fc0) : UINT64_C(0x4000)) << 48 | (i & 63) << 48
                              : (i >> 7) << 31 | (i >> 6 & 1 ? UINT64_C(0x3e00) : UINT64_C(0x4000)) << 16 | (i & 63) << 19;
            return;
        }
        const unsigned high = w >> 7 & 1;
        switch (w >> 16 & 15) {
            case 0: v->kind = XDC_A32_V_UNARY, v->op = (uint8_t)high; return;
            case 1: v->kind = XDC_A32_V_UNARY, v->op = (uint8_t)(2 + high); return;
            case 4:
            case 5: v->kind = XDC_A32_V_COMPARE, v->sign = high, v->zero = w >> 16 & 1; return;
            case 7:
                if (!high) return;
                v->kind = XDC_A32_V_RESIZE;
                v->d = (uint8_t)(v->dbl ? sd : d);
                return;
            case 8: v->kind = XDC_A32_V_FROM_INTEGER, v->sign = high, v->m = (uint8_t)sm; return;
            case 10:
            case 11:
                if (!high) return; /* Of sixteen bits. */
                v->kind = XDC_A32_V_FROM_FIXED;
                v->sign = !(w >> 16 & 1);
                v->amount = (uint8_t)(32 - ((w & 15) << 1 | (w >> 5 & 1)));
                return;
            case 12:
            case 13:
                if (!high) return;
                v->kind = XDC_A32_V_TO_INTEGER;
                v->sign = w >> 16 & 1;
                v->d = (uint8_t)sd;
                return;
            default: return;
        }
    }
    if (w >> 28 != 15 && (w & 0x0f000e10u) == 0x0e000a10u) { /* One core register */
        const unsigned op = w >> 21 & 7, low = w >> 5 & 3;
        v->load = w >> 20 & 1;
        if (!v->dbl) {
            if (op == 0) v->kind = XDC_A32_V_CORE, v->d = (uint8_t)sn;
            else if (op == 7 && v->load && v->rt == 15 && v->rt2 == 1) v->kind = XDC_A32_V_FLAGS;
            return;
        }
        v->d = (uint8_t)n;
        if (!v->load && op >> 2) {
            if (low & 2 || (w >> 22 & 1 && low & 1)) return;
            v->kind = XDC_A32_V_CORE_DUP;
            v->size = w >> 22 & 1 ? 8 : low & 1 ? 16 : 32;
            v->count = op & 1 ? 2 : 1;
            return;
        }
        v->kind = XDC_A32_V_CORE_LANE;
        v->sign = !(op >> 2);
        if (op & 2) v->size = 8, v->index = (uint8_t)((op & 1) << 2 | low);
        else if (low & 1) v->size = 16, v->index = (uint8_t)((op & 1) << 1 | low >> 1);
        else if (!low && !(op >> 2)) v->size = 32, v->index = op & 1;
        else v->kind = XDC_A32_V_UNKNOWN;
        return;
    }
    if (w >> 28 != 15 && (w & 0x0fe00ed0u) == 0x0c400a10u) { /* Two core registers */
        v->kind = XDC_A32_V_CORE_PAIR;
        v->load = w >> 20 & 1;
        v->d = (uint8_t)(v->dbl ? m : sm);
        if (!v->dbl && v->d == 31) v->kind = XDC_A32_V_UNKNOWN;
        return;
    }
    if ((w & 0xfe000000u) != 0xf2000000u) return;
    const unsigned u = w >> 24 & 1, a = w >> 8 & 15, b = w >> 4 & 1, size = w >> 20 & 3;
    v->d = (uint8_t)d, v->n = (uint8_t)n, v->m = (uint8_t)m;
    v->count = w >> 6 & 1 ? 2 : 1;
    v->size = (uint8_t)(8u << size);
    v->sign = !u;
    if (v->count == 2 && (d & 1)) return;
    if (!(w >> 23 & 1)) { /* Three registers alike */
        if (v->count == 2 && (n & 1 || m & 1)) return;
        if (a == 1 && b) {
            v->kind = XDC_A32_V_BITS;
            v->op = (uint8_t)(u << 2 | size);
            return;
        }
        int op = -1;
        if (a == 4 && !b && u && size == 2) op = XDC_A32_LSHIFT;
        else if (a == 8) op = b ? (u ? XDC_A32_LEQ : XDC_A32_LTST) : u ? XDC_A32_LSUB : XDC_A32_LADD;
        else if (a == 9 && b && !u) op = XDC_A32_LMUL;
        else if (a == 9 && !b) op = u ? XDC_A32_LMLS : XDC_A32_LMLA;
        else if (a == 3) op = b ? XDC_A32_LGE : XDC_A32_LGT;
        else if (a == 6) op = b ? XDC_A32_LMIN : XDC_A32_LMAX;
        else if (a == 11 && b && !u && v->count == 1) op = XDC_A32_LPADD;
        else if (a == 10 && v->count == 1) op = b ? XDC_A32_LPMIN : XDC_A32_LPMAX;
        if (op < 0 || (size == 3 && op != XDC_A32_LADD && op != XDC_A32_LSUB)) return;
        v->kind = XDC_A32_V_SAME;
        v->op = (uint8_t)op;
        return;
    }
    if (!b && a == 1 && size < 3 && !(w & 64) && !(d & 1) && !(n & 1)) { /* VADDW */
        v->kind = XDC_A32_V_WIDEN;
        v->op = 1;
        v->count = 2;
        v->size *= 2;
        return;
    }
    if (b) {
        const unsigned code = (w >> 7 & 1) << 6 | (w >> 16 & 63);
        if (code < 8) { /* A pattern */
            const uint64_t byte = u << 7 | (w >> 16 & 7) << 4 | (w & 15);
            const bool minus = w >> 5 & 1;
            uint64_t p;
            if (a < 12) {
                p = byte << 8 * (a >> 1 & 3);
                if (a & 8) p = (p & 0xffff) | (p & 0xffff) << 16;
                p |= p << 32;
                if (a & 1) v->op = minus ? 2 : 1;
                else if (minus) p = ~p;
            } else if (a == 14 && !minus) p = byte * UINT64_C(0x0101010101010101);
            else if (a == 14) {
                p = 0;
                for (unsigned i = 0; i < 8; i++)
                    if (byte >> i & 1) p |= UINT64_C(255) << 8 * i;
            } else return;
            v->kind = XDC_A32_V_PATTERN;
            v->value = p;
            return;
        }
        v->size = code >> 6 ? 64 : code >> 5 ? 32 : code >> 4 ? 16 : 8;
        if (a == 10 && code == v->size && code <= 32 && !(d & 1) && !(w & 64)) { /* VMOVL */
            v->kind = XDC_A32_V_WIDEN;
            v->count = 2;
            v->size *= 2;
            return;
        }
        if (v->count == 2 && m & 1) return;
        if (a < 2) v->op = (uint8_t)a, v->amount = (uint8_t)(v->size * 2 - code);
        else if (a == 5 && !u) v->op = 2, v->amount = (uint8_t)(code - v->size);
        else return;
        v->kind = XDC_A32_V_SHIFT;
        return;
    }
    if (size != 3) return;
    if (!u) {
        if (v->count == 2 && (n & 1 || m & 1)) return;
        if (v->count == 1 && a > 7) return;
        v->kind = XDC_A32_V_EXTRACT;
        v->index = (uint8_t)a;
        return;
    }
    if ((w & 0xf80u) == 0xc00u) {
        const unsigned lane = w >> 16 & 15;
        v->kind = XDC_A32_V_DUP;
        if (lane & 1) v->size = 8, v->index = (uint8_t)(lane >> 1);
        else if (lane & 2) v->size = 16, v->index = (uint8_t)(lane >> 2);
        else if (lane & 4) v->size = 32, v->index = (uint8_t)(lane >> 3);
        else v->kind = XDC_A32_V_UNKNOWN;
        return;
    }
    if (a & 8) return;
    const unsigned group = w >> 16 & 3, op = w >> 7 & 15;
    if (v->count == 2 && m & 1) return;
    v->size = (uint8_t)(8u << (w >> 18 & 3));
    if (group == 0 && op < 3 && v->size < 64u >> op) v->op = 0, v->amount = (uint8_t)(64 >> op);
    else if (group == 0 && op == 11 && v->size == 8) v->op = 1;
    else if (group == 1 && (op == 6 || op == 7) && v->size < 64) v->op = op == 7 ? 2 : 3;
    else return;
    v->kind = XDC_A32_V_LANE;
}

/* ---- The runtime's helpers ---------------------------------------------- */

/* Goes on from *from bytes, whose hash is `hash`, to `size`. */
static uint64_t helper_hash(const xdc_arm32_code *c, uint32_t address, unsigned *from, uint64_t hash, unsigned size, uint32_t calls[4], unsigned *call_count)
{
    unsigned at = *from;
    while (at < size) {
        uint8_t b[4];
        if (!code_bytes(c, address + at, 2, b)) return 0;
        uint32_t half[2] = {b[0] | (uint32_t)b[1] << 8, 0};
        const unsigned count = half[0] >> 11 >= 29 ? 2 : 1;
        if (count == 2) {
            if (!code_bytes(c, address + at + 2, 2, b)) return 0;
            half[1] = b[0] | (uint32_t)b[1] << 8;
            if ((half[0] & 0xf800) == 0xf000 && (half[1] & 0xd000) == 0xd000) { /* Where BL goes varies. */
                xdc_a32_op o;
                if (*call_count == 4 || !xdc_a32_decode(c, address + at, 0, &o) || o.kind != XDC_A32_CALL) return 0;
                calls[(*call_count)++] = o.target;
                half[0] = 0xf000, half[1] = 0xd000;
            }
        }
        for (unsigned i = 0; i < count; i++) hash = (hash ^ half[i]) * UINT64_C(0x100000001b3);
        at += count * 2;
    }
    *from = at;
    return hash;
}
static bool helper_cookie(const xdc_arm32_code *c, uint32_t address, bool pop)
{
    /* The address of the cookie varies: MOVW, MOVT. */
    static const uint32_t push[][2] = {{0xb081, 0xffff}, {0xf2400c00, 0xfbf08f00}, {0xf2c00c00, 0xfbf08f00}, {0xf8dcc000, ~0u}, {0xebad0c0c, ~0u}, {0xf8cdc000, ~0u}, {0x4770, 0xffff}},
                          check[][2] = {{0xf2400c00, 0xfbf08f00}, {0xf2c00c00, 0xfbf08f00}, {0x9b00, 0xffff}, {0xf8dcc000, ~0u}, {0xebad0303, ~0u}, {0x4563, 0xffff}, {0xd100, 0xff00}, {0xb001, 0xffff}, {0x4770, 0xffff}};
    const unsigned count = pop ? 9 : 7;
    for (unsigned i = 0; i < count; i++) {
        xdc_a32_op o;
        const uint32_t *want = pop ? check[i] : push[i];
        if (!xdc_a32_decode(c, address, 0, &o) || (o.word & want[1]) != want[0] || (o.size == 4) != (want[0] > 0xffff)) return false;
        address += o.size;
    }
    return true;
}
/* Microsoft's memcpy, by all its bytes but the MOVW and MOVT of the variable
 * with the address of its body for large blocks. */
static bool helper_copy(const xdc_arm32_code *c, uint32_t address)
{
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    uint8_t b[2];
    if (!c->windows || !c->thumb || !code_bytes(c, address, 2, b) || b[0] != 0x91 || b[1] != 0xf8) return false;
    for (unsigned at = 0; at < 0x22c; at += 2) {
        if (at >= 0x10a && at < 0x112) continue;
        if (!code_bytes(c, address + at, 2, b)) return false;
        hash = (hash ^ b[0]) * UINT64_C(0x100000001b3);
        hash = (hash ^ b[1]) * UINT64_C(0x100000001b3);
    }
    return hash == UINT64_C(0xfd1998df06e94966);
}
xdc_a32_helper xdc_a32_find_helper(const xdc_arm32_code *c, uint32_t address)
{
    /* divide.asm and rshi64.asm, rshui64.asm of Microsoft's runtime: size,
     * and a hash of the code without the targets of its calls. */
    static const struct {
        unsigned size, calls;
        uint64_t hash;
        xdc_a32_helper helper;
    } known[] = {{0x166, 0, UINT64_C(0xf1f2777ade0c7b32), XDC_A32_HELPER_UDIV_SWAPPED},   {0x166, 0, UINT64_C(0xff4ab1a0ec9aff9d), XDC_A32_HELPER_UDIV_SWAPPED},
                 {0x184, 0, UINT64_C(0xbf8957aa9ebe7f79), XDC_A32_HELPER_SDIV_SWAPPED},   {0x182, 0, UINT64_C(0x838fb364128c0af4), XDC_A32_HELPER_SDIV_SWAPPED},
                 {0x9e, 1, UINT64_C(0x082565d2d47befba), XDC_A32_HELPER_UDIV64_SWAPPED}, {0xca, 1, UINT64_C(0x1f29a02aa7f039c3), XDC_A32_HELPER_SDIV64_SWAPPED},
                 {0x3a, 0, UINT64_C(0xec7440fd03301b98), XDC_A32_HELPER_ASR64},           {0x3a, 0, UINT64_C(0x61c9c32a674653a3), XDC_A32_HELPER_LSR64}};
    for (size_t i = 0; i < c->helper_count; i++)
        if (c->helpers[i].address == address) return (xdc_a32_helper)c->helpers[i].helper;
    if (!c->windows || !c->thumb) return XDC_A32_HELPER_NONE;
    if (helper_cookie(c, address, false)) return XDC_A32_HELPER_COOKIE_PUSH;
    if (helper_cookie(c, address, true)) return XDC_A32_HELPER_COOKIE_POP;
    static const uint8_t by_size[] = {6, 7, 4, 5, 0, 1, 3, 2}; /* One pass over the code gives every hash. */
    uint64_t hashes[8] = {0}, hash = UINT64_C(0xcbf29ce484222325);
    uint32_t calls[4];
    unsigned counts[8] = {0}, count = 0, from = 0;
    for (unsigned k = 0; k < 8 && hash; k++) {
        hash = helper_hash(c, address, &from, hash, known[by_size[k]].size, calls, &count);
        hashes[by_size[k]] = hash;
        counts[by_size[k]] = count;
    }
    for (size_t i = 0; i < sizeof(known) / sizeof(*known); i++) {
        if (hashes[i] != known[i].hash || (count = counts[i]) != known[i].calls) continue;
        if (count && xdc_a32_find_helper(c, calls[0]) != XDC_A32_HELPER_UDIV_SWAPPED) continue;
        return known[i].helper;
    }
    return XDC_A32_HELPER_NONE;
}

/* ---- What one instruction reads and writes ------------------------------ */

static void a32_reads(xdc_risc_effect *e, unsigned reg, unsigned bits, bool stored)
{
    if (e->read_count == 36) return;
    e->read[e->read_count].reg = (uint8_t)reg;
    e->read[e->read_count].bits = (uint8_t)bits;
    e->read[e->read_count++].stored = stored;
}
static void a32_writes(xdc_risc_effect *e, unsigned reg, unsigned bits)
{
    if (e->write_count == 36) return;
    e->write[e->write_count].reg = (uint8_t)reg;
    e->write[e->write_count++].bits = (uint8_t)bits;
}
/* S registers are 32 and up; D16..D31 pass nothing between C functions. */
static void a32_reads_d(xdc_risc_effect *e, unsigned d, bool stored)
{
    if (d >= 16) return;
    a32_reads(e, 32 + d * 2, 64, stored);
    a32_reads(e, 33 + d * 2, 32, stored);
}
static void a32_writes_d(xdc_risc_effect *e, unsigned d)
{
    if (d >= 16) return;
    a32_writes(e, 32 + d * 2, 64);
    a32_writes(e, 33 + d * 2, 0);
}
static void a32_reads_v(xdc_risc_effect *e, unsigned reg, bool dbl)
{
    if (dbl) a32_reads_d(e, reg, false);
    else a32_reads(e, 32 + reg, 32, false);
}
static void a32_writes_v(xdc_risc_effect *e, unsigned reg, bool dbl)
{
    if (dbl) a32_writes_d(e, reg);
    else a32_writes(e, 32 + reg, 32);
}
static bool a32_vector_effect(uint32_t w, xdc_risc_effect *e)
{
    xdc_a32_vectors t;
    xdc_a32_vector v;
    if (xdc_a32_vector_memory(w, &t)) {
        a32_reads(e, t.rn, 32, false);
        if (t.rm != 15) a32_reads(e, t.rm, 32, false);
        e->memory = t.rn != 15, e->load = t.load, e->base = (uint8_t)t.rn, e->offset = t.offset, e->bytes = t.lane_bytes ? t.lane_bytes : t.count * (t.single ? 4 : 8);
        if (t.lane_bytes) a32_reads_d(e, t.first, false);
        for (unsigned i = 0; i < t.count; i++) {
            const unsigned reg = t.first + i;
            if (!t.load) {
                if (t.single) a32_reads(e, 32 + reg, 32, true);
                else a32_reads_d(e, reg, true);
            } else a32_writes_v(e, reg, !t.single);
        }
        if (t.back) {
            a32_writes(e, t.rn, 32);
            if (t.rm == 15) e->moves = true, e->to = e->from = (uint8_t)t.rn, e->by = t.by;
        }
        return true;
    }
    xdc_a32_vector_decode(w, &v);
    switch (v.kind) {
        case XDC_A32_V_ARITHMETIC:
            a32_reads_v(e, v.n, v.dbl);
            a32_reads_v(e, v.m, v.dbl);
            if (v.op >= XDC_A32_FMLA) a32_reads_v(e, v.d, v.dbl);
            a32_writes_v(e, v.d, v.dbl);
            return true;
        case XDC_A32_V_UNARY:
            a32_reads_v(e, v.m, v.dbl);
            a32_writes_v(e, v.d, v.dbl);
            return true;
        case XDC_A32_V_CONSTANT: a32_writes_v(e, v.d, v.dbl); return true;
        case XDC_A32_V_COMPARE:
            a32_reads_v(e, v.d, v.dbl);
            if (!v.zero) a32_reads_v(e, v.m, v.dbl);
            return true;
        case XDC_A32_V_RESIZE:
            a32_reads_v(e, v.m, v.dbl);
            a32_writes_v(e, v.d, !v.dbl);
            return true;
        case XDC_A32_V_FROM_INTEGER:
            a32_reads_v(e, v.m, false);
            a32_writes_v(e, v.d, v.dbl);
            return true;
        case XDC_A32_V_TO_INTEGER:
            a32_reads_v(e, v.m, v.dbl);
            a32_writes_v(e, v.d, false);
            return true;
        case XDC_A32_V_FROM_FIXED:
            if (!v.dbl) a32_reads_v(e, v.d, false);
            else if (v.d < 16) a32_reads_v(e, v.d * 2, false);
            a32_writes_v(e, v.d, v.dbl);
            return true;
        case XDC_A32_V_FLAGS: return true;
        case XDC_A32_V_CORE:
            if (v.load) a32_reads_v(e, v.d, false), a32_writes(e, v.rt, 32);
            else a32_reads(e, v.rt, 32, false), a32_writes_v(e, v.d, false);
            return true;
        case XDC_A32_V_CORE_PAIR:
            if (v.load) {
                if (v.dbl) a32_reads_d(e, v.d, false);
                else a32_reads_v(e, v.d, false), a32_reads_v(e, v.d + 1u, false);
                a32_writes(e, v.rt, 32), a32_writes(e, v.rt2, 32);
            } else {
                a32_reads(e, v.rt, 32, false), a32_reads(e, v.rt2, 32, false);
                if (v.dbl) a32_writes_d(e, v.d);
                else a32_writes_v(e, v.d, false), a32_writes_v(e, v.d + 1u, false);
            }
            return true;
        case XDC_A32_V_CORE_LANE: {
            const unsigned s = v.d * 2u + v.index * v.size / 32u;
            if (v.load) {
                if (s < 32) a32_reads_v(e, s, false);
                a32_writes(e, v.rt, 32);
            } else {
                a32_reads(e, v.rt, 32, false);
                if (s < 32) a32_writes_v(e, s, false);
            }
            return true;
        }
        case XDC_A32_V_CORE_DUP:
            a32_reads(e, v.rt, 32, false);
            for (unsigned i = 0; i < v.count; i++) a32_writes_d(e, v.d + i);
            return true;
        case XDC_A32_V_WIDEN:
            a32_reads_d(e, v.m, false);
            if (v.op) a32_reads_d(e, v.n, false), a32_reads_d(e, v.n + 1, false);
            a32_writes_d(e, v.d);
            a32_writes_d(e, v.d + 1);
            return true;
        case XDC_A32_V_UNKNOWN: return false;
        default: {
            const bool same = v.kind == XDC_A32_V_SAME, bits = v.kind == XDC_A32_V_BITS;
            /* A register combined with itself may be cleared or set. */
            const bool constant = v.n == v.m && ((bits && (v.op == 4 || v.op == 3)) || (same && (v.op == XDC_A32_LSUB || v.op == XDC_A32_LEQ)));
            for (unsigned i = 0; i < v.count && !constant; i++) {
                if (v.kind == XDC_A32_V_DUP) {
                    if (!i) a32_reads_d(e, v.m, false);
                } else if (v.kind != XDC_A32_V_PATTERN) a32_reads_d(e, v.m + i, false);
                if (same || bits || v.kind == XDC_A32_V_EXTRACT) a32_reads_d(e, v.n + i, false);
                if ((same && (v.op == XDC_A32_LMLA || v.op == XDC_A32_LMLS)) || (bits && v.op >= 5) || (v.kind == XDC_A32_V_PATTERN && v.op) || (v.kind == XDC_A32_V_SHIFT && v.op == 1))
                    a32_reads_d(e, v.d + i, false);
            }
            for (unsigned i = 0; i < v.count; i++) a32_writes_d(e, v.d + i);
            return true;
        }
    }
}
static bool a32_helper_effect(const xdc_arm32_code *c, uint32_t target, xdc_risc_effect *e)
{
    const xdc_a32_helper helper = xdc_a32_find_helper(c, target);
    if (helper_copy(c, target)) {
        for (unsigned i = 0; i < 3; i++) a32_reads(e, i, 32, false);
        a32_writes(e, 0, 32);
        for (unsigned i = 1; i < 4; i++) a32_writes(e, i, 0);
        for (unsigned i = 0; i < 16; i++) a32_writes(e, 32 + i, 0);
        a32_writes(e, 12, 0);
        a32_writes(e, 14, 0);
        return true;
    }
    if (!helper) {
        /* No body to scan at an external's stand-in. Account for the words
         * its prototype consumes, even when the caller just passes R0 on. */
        for (size_t i = 0; i < c->image.callee_count; i++) {
            const xxdecompiler_source_callee *f = c->image.callees + i;
            if (f->address != target || f->does_not_return || f->variadic || f->runtime_helper || f->parameter_count > 4) continue;
            if (!f->imported && target - c->image.address < c->image.size) continue;
            const xxdecompiler_type_kind kind = f->return_type.kind;
            if (!f->return_type.is_pointer && (kind == XXDECOMPILER_TYPE_F4 || kind == XXDECOMPILER_TYPE_F8)) return false;
            for (size_t j = 0; j < f->parameter_count; j++)
                if (f->parameters[j].register_index >= 4) return false;
            for (size_t j = 0; j < f->parameter_count; j++)
                a32_reads(e, f->parameters[j].register_index, 32, false);
            const bool pair = !f->return_type.is_pointer && (kind == XXDECOMPILER_TYPE_I8 || kind == XXDECOMPILER_TYPE_U8);
            for (unsigned j = 0; j < 4; j++)
                a32_writes(e, j, j == 0 ? (kind != XXDECOMPILER_TYPE_VOID || f->return_type.is_pointer ? 32 : 0) : j == 1 && pair ? 32 : 0);
            a32_writes(e, 12, 0);
            a32_writes(e, 14, 0);
            return true;
        }
        return false;
    }
    if (helper == XDC_A32_HELPER_READ_TP) {
        a32_writes(e, 0, 32);
    } else if (helper == XDC_A32_HELPER_COOKIE_PUSH || helper == XDC_A32_HELPER_COOKIE_POP) {
        a32_writes(e, 13, 32);
        e->moves = true, e->to = e->from = 13, e->by = helper == XDC_A32_HELPER_COOKIE_PUSH ? -4 : 4;
        if (helper == XDC_A32_HELPER_COOKIE_POP) a32_writes(e, 3, 0);
    } else {
        const bool one = helper <= XDC_A32_HELPER_UDIV_SWAPPED, shift = helper >= XDC_A32_HELPER_ASR64;
        for (unsigned i = 0; i < (one || helper == XDC_A32_HELPER_D2ULZ ? 2u : shift ? 3u : 4u); i++) a32_reads(e, i, 32, false);
        a32_writes(e, 0, 32);
        a32_writes(e, 1, one ? 0 : 32);
        e->rest = one ? 2 : shift ? 0 : 12;
        a32_writes(e, 2, 0);
        a32_writes(e, 3, 0);
    }
    a32_writes(e, 12, 0);
    a32_writes(e, 14, 0);
    return true;
}
static bool a32_effect(const xdc_arm32_code *c, const xdc_a32_op *o, xdc_risc_effect *e)
{
    e->size = o->size;
    e->conditional = o->condition != 14 && o->kind != XDC_A32_JUMP;
    e->condition = o->condition < 14 ? (uint8_t)(o->condition + 1) : 0;
    e->flags = o->flags || o->kind == XDC_A32_CALL || o->kind == XDC_A32_CALL_REGISTER || o->kind == XDC_A32_VECTOR || o->kind == XDC_A32_UNKNOWN;
    switch (o->kind) {
        case XDC_A32_BARRIER:
        case XDC_A32_NOTHING: return true;
        case XDC_A32_EXCLUSIVE:
            a32_reads(e, o->rn, 32, false);
            if (!o->load) a32_reads(e, o->rm, 32, true);
            a32_writes(e, o->rd, 32);
            return true;
        case XDC_A32_DATA:
            if (o->op != XDC_A32_MOV && o->op != XDC_A32_MVN) a32_reads(e, o->rn, 32, false);
            if (!o->immediate) a32_reads(e, o->rm, 32, false);
            if (o->by_register) a32_reads(e, o->rs, 32, false);
            if (o->rd == 15) {
                if (o->op == XDC_A32_ADD) e->kind = XDC_RISC_LOST; /* A computed jump. */
                return true;
            }
            a32_writes(e, o->rd, 32);
            /* LSLS r1, rn, #31 tests bit zero in the flags. Its
             * temporary is not the upper word on the zero path. */
            if (o->rd == 1 && o->op == XDC_A32_MOV && o->flags && !o->immediate && !o->by_register &&
                !o->shift && o->amount == 31 && e->write_count) e->write[0].tested = true;
            e->sign = o->op == XDC_A32_MOV && !o->immediate && !o->by_register && !o->rm && o->rd == 1 && o->shift == 2 && o->amount >= 31;
            e->carries = o->op == XDC_A32_ADC || o->op == XDC_A32_SBC || o->op == XDC_A32_RSC;
            if (o->immediate ? o->op == XDC_A32_ADD || o->op == XDC_A32_SUB : o->op == XDC_A32_MOV && !o->by_register && !o->amount) {
                e->moves = true, e->to = o->rd, e->from = o->op == XDC_A32_MOV ? o->rm : o->rn;
                e->by = o->op == XDC_A32_MOV ? 0 : o->op == XDC_A32_ADD ? (int64_t)(uint32_t)o->imm : -(int64_t)(uint32_t)o->imm;
            }
            return true;
        case XDC_A32_THREAD:
            a32_writes(e, o->rd, 32);
            return true;
        case XDC_A32_TOP:
        case XDC_A32_INSERT:
            a32_reads(e, o->rd, 32, false);
            if (o->kind == XDC_A32_INSERT && o->rn != 15) a32_reads(e, o->rn, 32, false);
            a32_writes(e, o->rd, 32);
            return true;
        case XDC_A32_MULTIPLY:
        case XDC_A32_MULTIPLY_HALF:
        case XDC_A32_MULTIPLY_HIGH:
            a32_reads(e, o->rn, 32, false);
            a32_reads(e, o->rm, 32, false);
            if (o->ra != 15) a32_reads(e, o->ra, 32, false);
            a32_writes(e, o->rd, 32);
            return true;
        case XDC_A32_MULTIPLY_LONG:
            a32_reads(e, o->rn, 32, false);
            a32_reads(e, o->rm, 32, false);
            if (o->more) a32_reads(e, o->rd, 32, false), a32_reads(e, o->ra, 32, false);
            a32_writes(e, o->rd, 32);
            a32_writes(e, o->ra, 32);
            return true;
        case XDC_A32_DIVIDE:
        case XDC_A32_PACK:
        case XDC_A32_EXTEND:
            a32_reads(e, o->rm, 32, false);
            if (o->kind != XDC_A32_EXTEND || o->rn != 15) a32_reads(e, o->rn, 32, false);
            a32_writes(e, o->rd, 32);
            return true;
        case XDC_A32_FIELD:
            a32_reads(e, o->rn, 32, false);
            a32_writes(e, o->rd, 32);
            return true;
        case XDC_A32_REVERSE:
        case XDC_A32_ZEROS:
        case XDC_A32_SATURATE:
            a32_reads(e, o->rm, 32, false);
            a32_writes(e, o->rd, 32);
            return true;
        case XDC_A32_ONE:
        case XDC_A32_PAIR: {
            const unsigned count = o->kind == XDC_A32_PAIR ? 2 : 1;
            const bool jump = count == 1 && o->rd == 15;
            if (o->rn != 15) a32_reads(e, o->rn, 32, false);
            if (!o->immediate) a32_reads(e, o->rm, 32, false);
            e->load = o->load;
            if (o->rn != 15 && (o->immediate || !o->before)) e->memory = true, e->base = o->rn, e->offset = o->before ? o->imm : 0, e->bytes = count * o->bytes;
            for (unsigned i = 0; i < count; i++) {
                const unsigned reg = i ? o->ra : o->rd;
                if (!o->load) a32_reads(e, reg, 32, true);
                else if (reg != 15) a32_writes(e, reg, 32);
            }
            if (o->back) {
                a32_writes(e, o->rn, 32);
                if (o->immediate) e->moves = true, e->to = e->from = o->rn, e->by = o->imm;
            }
            if (jump) e->kind = o->rn == 13 && o->back ? XDC_RISC_RETURN : XDC_RISC_JUMP_REG;
            return true;
        }
        case XDC_A32_MANY: {
            unsigned count = 0;
            for (unsigned i = 0; i < 16; i++) count += o->list >> i & 1;
            const int32_t first = o->minus ? -(int32_t)count * 4 + (o->before ? 0 : 4) : o->before ? 4 : 0;
            const bool saves = o->rn == 13 && o->back;
            a32_reads(e, o->rn, 32, false);
            e->memory = true, e->load = o->load, e->base = o->rn, e->offset = first, e->bytes = count * 4;
            e->homes = saves ? o->list : 0;
            e->restores = saves && o->load;
            for (unsigned i = 0; i < 16; i++) {
                if (!(o->list >> i & 1)) continue;
                if (!o->load && !(saves && i < 15)) a32_reads(e, i, 32, true);
                /* What a pop gives an argument register is room given back. */
                if (o->load && i != 15) a32_writes(e, i, saves && i && i < 4 ? 0 : 32);
            }
            if (o->back) {
                a32_writes(e, o->rn, 32);
                e->moves = true, e->to = e->from = o->rn, e->by = o->minus ? -(int64_t)count * 4 : (int64_t)count * 4;
            }
            if (o->load && o->list >> 15) e->kind = o->rn == 13 ? XDC_RISC_RETURN : XDC_RISC_LOST;
            return true;
        }
        case XDC_A32_JUMP:
            e->kind = o->condition == 14 ? XDC_RISC_JUMP : XDC_RISC_BRANCH;
            e->target = o->target;
            if (o->condition == 14 && a32_helper_effect(c, o->target, e)) e->kind = XDC_RISC_RETURN;
            return true;
        case XDC_A32_JUMP_ZERO:
            a32_reads(e, o->rn, 32, false);
            e->kind = XDC_RISC_BRANCH;
            e->target = o->target;
            return true;
        case XDC_A32_CALL: {
            e->target = o->target;
            if (!a32_helper_effect(c, o->target, e)) e->kind = XDC_RISC_CALL;
            return true;
        }
        case XDC_A32_JUMP_REGISTER:
            if (o->rm == 14) {
                e->kind = XDC_RISC_RETURN;
                return true;
            }
            e->kind = XDC_RISC_JUMP_REG;
            a32_reads(e, o->rm, 32, false);
            return true;
        case XDC_A32_CALL_REGISTER:
            e->kind = XDC_RISC_CALL_REG;
            a32_reads(e, o->rm, 32, false);
            return true;
        case XDC_A32_TABLE:
            e->kind = XDC_RISC_JUMP_REG;
            a32_reads(e, o->rm, 32, false);
            if (o->rn != 15) a32_reads(e, o->rn, 32, false);
            return true;
        case XDC_A32_TRAP: e->kind = XDC_RISC_STOP; return true;
        case XDC_A32_VECTOR:
            if (a32_vector_effect(o->word, e)) return true;
            break;
        case XDC_A32_UNKNOWN:
            /* Not lifted, but it is known which registers they leave alone. */
            if (!c->thumb || o->size != 4) break;
            if ((o->word & 0xffffffc0u) == 0xf3bf8f40u && (o->word >> 4 & 3)) { /* DSB, DMB, ISB */
                e->flags = false;
                return true;
            }
            if ((o->word & 0xffff0fffu) == 0xee1d0f50u && (o->word >> 12 & 15) < 13) { /* MRC p15, 0, Rt, c13, c0, 2: the thread's block. */
                e->flags = false;
                a32_writes(e, o->word >> 12 & 15, 32);
                return true;
            }
            {
                /* Exclusive and ordered loads and stores; in a store `status` is the register that tells whether it was done. */
                const uint32_t w = o->word;
                const unsigned rt = w >> 12 & 15, second = w >> 8 & 15, status = (w & 0xfff00000u) == 0xe8400000u ? second : w & 15;
                const bool word = (w & 0xfff00f00u) == 0xe8500f00u || (w & 0xfff00000u) == 0xe8400000u;
                const bool narrow = (w & 0xffe00fefu) == 0xe8c00f4fu && (w & 0x100000u), pair = (w & 0xfff000ffu) == 0xe8d0007fu;
                const bool narrow_store = (w & 0xfff00fe0u) == 0xe8c00f40u, pair_store = (w & 0xfff000f0u) == 0xe8c00070u;
                const bool ordered = (w & 0xffe00fcfu) == 0xe8c00f8fu && (w >> 4 & 3) != 3;
                if ((!word && !narrow && !pair && !narrow_store && !pair_store && !ordered) || rt > 12 || (w >> 16 & 15) == 11 || (w >> 16 & 15) == 13 || (w >> 16 & 15) == 15) break;
                const bool load = w >> 20 & 1, both = pair || pair_store, tells = !load && !ordered;
                if ((both && second > 12) || (tells && status > 12)) break;
                e->flags = false;
                a32_reads(e, w >> 16 & 15, 32, false);
                for (unsigned i = 0; i <= (unsigned)both; i++) {
                    /* Of an exchange nobody asked the old value of, that is no second result. */
                    const unsigned reg = i ? second : rt;
                    if (!load) a32_reads(e, reg, 32, true);
                    else if (reg) a32_writes(e, reg, 0), e->rest |= (uint16_t)(1u << reg);
                    else a32_writes(e, reg, 32);
                }
                if (tells) a32_writes(e, status, 32);
                return true;
            }
            break;
        default: break;
    }
    e->kind = XDC_RISC_LOST;
    return true;
}

/* ---- The straight line before a jump ------------------------------------ */

/* A value is an unknown plus a constant; unknown 0 is none. */
typedef struct line_value {
    uint32_t unknown, plus;
    bool fixed; /* Loaded from a fixed address. */
} line_value;
typedef struct line_run {
    line_value reg[16];
    uint32_t callback; /* Last BLX target preserved in a nonvolatile register. */
    struct {
        line_value at, value;
    } slot[24];
    unsigned slots;
    uint32_t next;
    uint32_t guard, given; /* An unknown, and its value here; 0 for none. */
    bool compared;
    line_value selector;
    uint32_t compare, limit;
    bool found;
    uint64_t fallback, found_compare;
    line_value found_selector;
    unsigned count;
} line_run;
static line_value line_known(uint32_t value)
{
    const line_value v = {0, value, false};
    return v;
}
static line_value line_fresh(line_run *r, bool fixed)
{
    const line_value v = {++r->next, 0, fixed};
    return r->guard == v.unknown ? line_known(r->given) : v;
}
bool xdc_a32_literal(const xdc_arm32_code *c, uint32_t address, unsigned bytes, uint64_t *value)
{
    uint8_t b[8];
    if (xdc_a32_constant(c, address, bytes, value)) return true;
    if (!code_bytes(c, address, bytes, b)) return false;
    *value = 0;
    for (unsigned i = 0; i < bytes; i++) *value |= (uint64_t)b[i] << 8 * i;
    return true;
}
static line_value line_load(const xdc_arm32_code *c, line_run *r, line_value at, unsigned bytes, bool sign)
{
    uint64_t value;
    if (!at.unknown && xdc_a32_literal(c, at.plus, bytes, &value)) return line_known(sign ? (uint32_t)code_signed((uint32_t)value, bytes * 8) : (uint32_t)value);
    if (bytes != 4 || !at.unknown) return line_fresh(r, !at.unknown);
    for (unsigned i = 0; i < r->slots; i++)
        if (r->slot[i].at.unknown == at.unknown && r->slot[i].at.plus == at.plus) return r->slot[i].value;
    const line_value v = line_fresh(r, false);
    if (r->slots < 24) r->slot[r->slots].at = at, r->slot[r->slots++].value = v;
    return v;
}
static void line_store(line_run *r, line_value at, unsigned bytes, line_value value)
{
    unsigned kept = 0;
    for (unsigned i = 0; i < r->slots; i++) {
        const uint32_t apart = r->slot[i].at.plus - at.plus;
        if (r->slot[i].at.unknown == at.unknown && (int32_t)apart > -4 && (int32_t)apart < (int32_t)bytes) continue;
        if (r->slot[i].at.unknown == at.unknown) r->slot[kept++] = r->slot[i];
    }
    r->slots = kept;
    if (bytes == 4 && at.unknown && r->slots < 24) r->slot[r->slots].at = at, r->slot[r->slots++].value = value;
}
static line_value line_operand(line_run *r, const xdc_a32_op *o, uint32_t pc)
{
    if (o->immediate) return line_known((uint32_t)o->imm);
    line_value v = o->rm == 15 ? line_known(pc) : r->reg[o->rm];
    if (o->by_register || o->shift == 4) return line_fresh(r, false);
    if (!o->amount) return v;
    if (v.unknown) return line_fresh(r, false);
    if (o->amount == 32) return line_known(o->shift == 2 && v.plus >> 31 ? UINT32_MAX : 0);
    return line_known(o->shift == 0 ? v.plus << o->amount : o->shift == 1 ? v.plus >> o->amount : o->shift == 2 ? (uint32_t)((int32_t)v.plus >> o->amount) : code_turn(v.plus, o->amount));
}
static line_value line_sum(line_run *r, line_value a, line_value b, bool minus)
{
    if (b.unknown) {
        if (minus || a.unknown) return line_fresh(r, false);
        const line_value t = a;
        a = b, b = t;
    }
    a.plus += minus ? 0u - b.plus : b.plus;
    a.fixed = false;
    return a;
}
static line_value line_address(line_run *r, const xdc_a32_op *o, uint32_t pc, line_value *moved)
{
    const line_value base = o->rn == 15 ? line_known(pc & ~3u) : r->reg[o->rn];
    *moved = line_sum(r, base, line_operand(r, o, pc), o->minus && !o->immediate);
    return o->before ? *moved : base;
}
/* Whether a general register may hold another value after `o`. */
bool xdc_a32_changes(const xdc_arm32_code *c, const xdc_a32_op *o, unsigned reg)
{
    xdc_risc_effect e;
    memset(&e, 0, sizeof(e));
    if (!a32_effect(c, o, &e) || (e.kind != XDC_RISC_PLAIN && e.kind != XDC_RISC_BRANCH)) return true;
    for (unsigned i = 0; i < e.write_count; i++)
        if (e.write[i].reg == reg) return true;
    return false;
}
/* Whether running on after `o` is possible; its effect on what is known. */
static bool line_step(const xdc_arm32_code *c, line_run *r, const xdc_a32_op *o)
{
    const uint32_t pc = o->address + (c->thumb ? 4 : 8);
    const bool always = o->condition == 14;
    xdc_risc_effect e;
    memset(&e, 0, sizeof(e));
    if (!a32_effect(c, o, &e) || e.kind == XDC_RISC_LOST) return false;
    if (always && e.kind == XDC_RISC_CALL_REG && o->rm >= 4 && o->rm <= 11) {
        /* An epilogue may copy this same pointer to a scratch register
         * before restoring the saved one and ending with BX. BLX destroys
         * the flags, scratch registers, link and tracked memory. */
        const line_value target = r->reg[o->rm];
        if (!target.unknown || target.plus || target.fixed) return false;
        r->callback = target.unknown;
        for (unsigned i = 0; i < 4; ++i) r->reg[i] = line_fresh(r, false);
        r->reg[12] = line_fresh(r, false);
        r->reg[14] = line_fresh(r, false);
        r->slots = 0;
        r->compared = r->found = false;
        return true;
    }
    if (e.kind != XDC_RISC_PLAIN) {
        if (e.kind != XDC_RISC_BRANCH && !(e.conditional && (e.kind == XDC_RISC_RETURN || e.kind == XDC_RISC_JUMP_REG || e.kind == XDC_RISC_STOP))) return false;
        if (r->compared && (o->condition == 8 || o->condition == 2)) {
            r->found = true;
            r->fallback = e.kind == XDC_RISC_BRANCH ? e.target : UINT64_MAX;
            r->found_selector = r->selector;
            r->found_compare = r->compare;
            r->count = r->limit + (o->condition == 8);
        }
        return true;
    }
    if (always && o->kind == XDC_A32_DATA) {
        const line_value b = line_operand(r, o, pc), a = o->rn == 15 ? line_known(pc) : r->reg[o->rn];
        if (o->flags) r->compared = false;
        if (o->op == XDC_A32_CMP && o->immediate) {
            r->compared = true;
            r->selector = a;
            r->compare = o->address;
            r->limit = (uint32_t)o->imm;
        }
        if (o->rd == 15) return true;
        if (o->op == XDC_A32_MOV) r->reg[o->rd] = b;
        else if (o->op == XDC_A32_ADD || o->op == XDC_A32_SUB) r->reg[o->rd] = line_sum(r, a, b, o->op == XDC_A32_SUB);
        else r->reg[o->rd] = line_fresh(r, false);
        return true;
    }
    if (o->flags) r->compared = false;
    if (always && o->kind == XDC_A32_TOP) {
        const line_value a = r->reg[o->rd];
        r->reg[o->rd] = a.unknown ? line_fresh(r, false) : line_known((a.plus & 0xffff) | (uint32_t)o->imm << 16);
        return true;
    }
    if (always && (o->kind == XDC_A32_ONE || o->kind == XDC_A32_PAIR)) {
        line_value moved, at = line_address(r, o, pc, &moved);
        if (o->kind == XDC_A32_PAIR) {
            const line_value next = line_sum(r, at, line_known(4), false);
            if (o->load) {
                const line_value low = line_load(c, r, at, 4, false), high = line_load(c, r, next, 4, false);
                r->reg[o->rd] = low, r->reg[o->ra] = high;
            } else line_store(r, at, 4, r->reg[o->rd]), line_store(r, next, 4, r->reg[o->ra]);
        } else if (o->load) r->reg[o->rd] = line_load(c, r, at, o->bytes, o->sign);
        else line_store(r, at, o->bytes, r->reg[o->rd]);
        if (o->back) r->reg[o->rn] = moved;
        return true;
    }
    if (always && o->kind == XDC_A32_MANY && !o->load) {
        const line_value base = r->reg[o->rn];
        line_value at = line_sum(r, base, line_known((uint32_t)e.offset), false);
        for (unsigned i = 0; i < 15; i++)
            if (o->list >> i & 1) line_store(r, at, 4, r->reg[i]), at.plus += 4;
        if (o->back) r->reg[o->rn] = line_sum(r, base, line_known((uint32_t)e.by), false);
        return true;
    }
    if (e.memory && !e.load) r->slots = 0;
    if (o->kind == XDC_A32_CALL) r->compared = false; /* A helper. */
    if (o->kind == XDC_A32_VECTOR) {
        xdc_a32_vector v;
        xdc_a32_vector_decode(o->word, &v);
        if (v.kind == XDC_A32_V_FLAGS) r->compared = false;
    }
    for (unsigned i = 0; i < e.write_count; i++)
        if (e.write[i].reg < 16) r->reg[e.write[i].reg] = e.moves && e.to == e.write[i].reg && always ? line_sum(r, r->reg[e.from], line_known((uint32_t)e.by), false) : line_fresh(r, false);
    return true;
}
static bool line_walk(const xdc_arm32_code *c, const xdc_a32_op *line, size_t count, line_run *r)
{
    r->next = 16;
    for (unsigned i = 0; i < 16; i++) {
        r->reg[i].unknown = i + 1;
        if (r->guard == i + 1) r->reg[i] = line_known(r->given);
    }
    for (size_t i = 0; i + 1 < count; i++) {
        /* Running on past a conditional jump, nothing under its condition ran. */
        size_t j = i;
        while (line[i].condition != 14 && line[i].kind != XDC_A32_JUMP && j + 1 < count && line[j + 1].condition == line[i].condition && !line[j].flags) j++;
        if (j > i && (line[j].kind == XDC_A32_JUMP || line[j].kind == XDC_A32_JUMP_REGISTER)) i = j;
        if (!line_step(c, r, line + i)) return false;
    }
    return true;
}
/* Where the jump goes in this state. */
static bool line_target(const xdc_arm32_code *c, line_run *r, const xdc_a32_op *o, line_value *to)
{
    const uint32_t pc = o->address + (c->thumb ? 4 : 8);
    if (o->kind == XDC_A32_JUMP_REGISTER) *to = r->reg[o->rm];
    else if (o->kind == XDC_A32_ONE) {
        line_value moved;
        const line_value at = line_address(r, o, pc, &moved);
        *to = line_load(c, r, at, 4, false);
    } else if (o->kind == XDC_A32_TABLE) {
        const line_value base = o->rn == 15 ? line_known(pc) : r->reg[o->rn], index = r->reg[o->rm];
        uint64_t entry;
        if (!o->bytes) {
            if (base.unknown || index.unknown) return false;
            *to = line_known(base.plus + index.plus);
            return true;
        }
        if (base.unknown || index.unknown || !xdc_a32_literal(c, base.plus + index.plus * o->bytes, o->bytes, &entry)) return false;
        *to = line_known(pc + (uint32_t)entry * 2);
        return true;
    } else return false;
    return true;
}
int xdc_arm32_jump(const xdc_arm32_code *c, const xdc_a32_op *line, size_t count, xdc_arm64_table *table)
{
    if (!count) return -1;
    const xdc_a32_op *o = line + count - 1;
    if (o->kind != XDC_A32_JUMP_REGISTER && o->kind != XDC_A32_TABLE && !(o->kind == XDC_A32_ONE && o->rd == 15)) return -1;
    line_run plain = {0};
    line_value to = {0};
    if (!line_walk(c, line, count, &plain)) return -1;
    if (plain.callback) {
        if (o->kind != XDC_A32_JUMP_REGISTER || o->condition != 14 || !line_target(c, &plain, o, &to)) return -1;
        return to.unknown == plain.callback && !to.plus ? 0 : -1;
    }
    if (plain.compared && !plain.found && (o->condition == 9 || o->condition == 3)) { /* LDRLS pc */
        plain.found = true;
        plain.found_selector = plain.selector;
        plain.found_compare = plain.compare;
        plain.fallback = (uint64_t)o->address + o->size;
        plain.count = plain.limit + (o->condition == 9);
    } else if (o->condition != 14 && o->kind == XDC_A32_TABLE) return -1;
    if (plain.found && plain.found_selector.unknown && plain.count && plain.count <= XDC_ARM64_CASES) {
        bool resolved = true;
        table->compare = plain.found_compare;
        table->fallback = plain.fallback;
        table->count = plain.count;
        for (unsigned k = 0; resolved && k < plain.count; k++) {
            line_run r = {0};
            uint8_t b[2];
            r.guard = plain.found_selector.unknown;
            r.given = k - plain.found_selector.plus;
            resolved = line_walk(c, line, count, &r) && line_target(c, &r, o, &to) && !to.unknown;
            if (!resolved) break;
            if (c->thumb && o->kind != XDC_A32_TABLE) resolved = to.plus & 1, to.plus &= ~1u;
            resolved = resolved && !(to.plus & (c->thumb ? 1 : 3)) && code_bytes(c, to.plus, 2, b);
            table->targets[k] = to.plus;
        }
        if (resolved) return 1;
    }
    if (o->kind == XDC_A32_TABLE || !line_target(c, &plain, o, &to) || !to.unknown || to.plus) return -1;
    return to.fixed ? 2 : 0;
}

/* ---- The contract of a body --------------------------------------------- */

enum { WALK_SEEN = 32768, WALK_LINE = 64 };
typedef struct walk_seen {
    uint32_t address; /* Plus one; 0 is free. */
    uint8_t it, before; /* `before`: the size of the instruction that runs on into this one. */
} walk_seen;
typedef struct walk {
    const xdc_arm32_code *code;
    walk_seen *seen;
    size_t used, room; /* room: a power of two, up to WALK_SEEN. */
} walk;
static walk walk_open(const xdc_arm32_code *c)
{
    const walk w = {c, (walk_seen *)calloc(256, sizeof(walk_seen)), 0, 256};
    return w;
}
static walk_seen *walk_find(const walk *w, uint32_t address)
{
    size_t h = (address >> 1) * UINT32_C(0x9e3779b1) >> 17 & (w->room - 1);
    while (w->seen[h].address && w->seen[h].address != address + 1) h = (h + 1) & (w->room - 1);
    return w->seen + h;
}
static bool walk_grow(walk *w)
{
    walk larger = {w->code, (walk_seen *)calloc(w->room * 2, sizeof(walk_seen)), w->used, w->room * 2};
    if (!larger.seen) return false;
    for (size_t i = 0; i < w->room; i++)
        if (w->seen[i].address) *walk_find(&larger, w->seen[i].address - 1) = w->seen[i];
    free(w->seen);
    *w = larger;
    return true;
}
static walk_seen *walk_enter(walk *w, uint32_t address)
{
    walk_seen *s = walk_find(w, address);
    if (!s->address) {
        if (w->used == WALK_SEEN - 1) return NULL;
        if (w->used * 2 >= w->room && w->room < WALK_SEEN) {
            if (!walk_grow(w)) return NULL;
            s = walk_find(w, address);
        }
        w->used++;
        s->address = address + 1;
    }
    return s;
}
static bool walk_effect(const void *context, uint64_t address, xdc_risc_effect *e)
{
    walk *w = (walk *)context;
    xdc_a32_op o;
    if (address > UINT32_MAX) return false;
    walk_seen *s = walk_enter(w, (uint32_t)address);
    if (!s || !xdc_a32_decode(w->code, (uint32_t)address, s->it, &o) || !a32_effect(w->code, &o, e)) return false;
    if (e->conditional || (e->kind != XDC_RISC_JUMP && e->kind != XDC_RISC_RETURN && e->kind != XDC_RISC_JUMP_REG && e->kind != XDC_RISC_STOP && e->kind != XDC_RISC_LOST)) {
        s = walk_enter(w, (uint32_t)address + o.size);
        if (!s) return false;
        s->it = o.next_it;
        s->before = o.size;
    }
    return true;
}
static int walk_targets(const void *context, uint64_t address, uint64_t *targets, size_t capacity, size_t *count)
{
    const walk *w = (const walk *)context;
    xdc_arm64_table *table = (xdc_arm64_table *)malloc(sizeof(*table));
    xdc_a32_op line[WALK_LINE];
    size_t at = WALK_LINE;
    int kind = -1;
    for (uint32_t from = (uint32_t)address; table && at;) {
        const walk_seen *s = walk_find(w, from);
        xdc_risc_effect e;
        memset(&e, 0, sizeof(e));
        if (!s->address || !xdc_a32_decode(w->code, from, s->it, line + at - 1)) break;
        if (at < WALK_LINE && (!a32_effect(w->code, line + at - 1, &e) || (e.kind != XDC_RISC_PLAIN && e.kind != XDC_RISC_BRANCH && !e.conditional) || e.kind == XDC_RISC_LOST)) break;
        at--;
        if (!s->before) break;
        from -= s->before;
    }
    if (table && at < WALK_LINE) kind = xdc_arm32_jump(w->code, line + at, WALK_LINE - at, table);
    if (kind == 1 && table->count <= capacity) memcpy(targets, table->targets, table->count * sizeof(*targets)), *count = table->count;
    free(table);
    return kind;
}
/* The frame register: R11, or R7 in the Thumb code of other systems. */
static unsigned walk_frame(const xdc_arm32_code *c, uint32_t entry)
{
    for (unsigned i = 0, it = 0; c->thumb && i < 12; i++) {
        xdc_a32_op o;
        if (!xdc_a32_decode(c, entry, it, &o)) break;
        if (o.kind == XDC_A32_DATA && o.rd == 7 && ((o.op == XDC_A32_ADD && o.rn == 13) || (o.op == XDC_A32_MOV && !o.immediate && o.rm == 13))) return 7;
        entry += o.size;
        it = o.next_it;
    }
    return 11;
}
static xdc_risc_machine walk_machine(const xdc_arm32_code *c, uint32_t entry)
{
    xdc_risc_machine m = {walk_effect, walk_targets, 32, 13, walk_frame(c, entry), 0, 4, 0, 32, 16, 32, UINT64_C(0x0000ffff0000500f), 4, XDC_RISC_RULES_ARM32, 1};
    if (c->image.this_function_count) m.named = &c->image;
    m.endings = &c->image;
    return m;
}
static void walk_narrow(xdc_x86_callee_contract *contract)
{
    /* Saving a register is no argument; the halves of a double are one. */
    for (unsigned i = 4; i < 16; i++) contract->gpr_bits[i] = 0;
    for (unsigned i = 0; i < 16; i += 2)
        if (contract->xmm_bits[i] == 64) contract->xmm_bits[i + 1] = 0;
}
bool xdc_arm32_callee_scan(const xdc_arm32_code *c, uint32_t entry, xdc_x86_callee_contract *contract)
{
    if (helper_copy(c, entry)) {
        memset(contract, 0, sizeof(*contract));
        contract->complete = contract->returns = contract->stack_pop_known = true;
        contract->result_bits = 32;
        contract->gpr_bits[0] = contract->gpr_bits[1] = contract->gpr_bits[2] = 32;
        contract->read_gpr = 7;
        contract->gpr_written = 0x500f;
        contract->xmm_written = 0xffff;
        return true;
    }
    walk w = walk_open(c);
    const xdc_risc_machine m = walk_machine(c, entry);
    if (!w.seen) return false;
    const bool ok = xdc_risc_callee_scan(&m, &w, entry, contract);
    free(w.seen);
    if (ok) walk_narrow(contract);
    return ok;
}
bool xdc_arm32_site_scan(const xdc_arm32_code *c, uint32_t entry, uint32_t site, xdc_risc_site *found)
{
    walk w = walk_open(c);
    const xdc_risc_machine m = walk_machine(c, entry);
    if (!w.seen) return false;
    const bool ok = xdc_risc_site_scan(&m, &w, entry, site, found);
    free(w.seen);
    return ok;
}

/* Whether `reg`, just made the stack pointer by the instruction before `at`,
 * serves only to store words there before the next call. */
static bool calls_outgoing(const void *w, uint32_t at, unsigned reg)
{
    for (unsigned step = 0; step < 16; step++) {
        xdc_risc_effect e;
        memset(&e, 0, sizeof(e));
        if (!walk_effect(w, at, &e) || e.conditional || !e.size) return false;
        if (e.kind == XDC_RISC_CALL || e.kind == XDC_RISC_CALL_REG) return reg > 3 && !(e.kind == XDC_RISC_CALL_REG && e.read[0].reg == reg);
        if (e.kind != XDC_RISC_PLAIN) return false;
        for (unsigned i = 0; i < e.read_count; i++)
            if (e.read[i].reg == reg && (!e.memory || e.load || e.base != reg || e.read[i].stored)) return false;
        for (unsigned i = 0; i < e.write_count; i++)
            if (e.write[i].reg == reg) return true;
        at += e.size;
    }
    return false;
}
typedef struct calls_place {
    uint32_t address;
    int32_t at[16];
} calls_place;
enum { CALLS_UNKNOWN = INT32_MIN, CALLS_WORDS = 256 };
bool xdc_arm32_find_calls(const xdc_arm32_code *c, uint32_t entry, size_t size, xdc_arm32_calls *calls)
{
    walk w = walk_open(c);
    uint8_t *done = (uint8_t *)calloc(size / 2 + 1, 1);
    size_t capacity = 1024, count = 0;
    calls_place *left = (calls_place *)malloc(capacity * sizeof(*left));
    uint64_t *targets = (uint64_t *)malloc(XDC_ARM64_CASES * sizeof(*targets));
    int32_t (*places)[2] = (int32_t(*)[2])malloc(64 * sizeof(*places)); /* The stack pointer at each call. */
    const unsigned frame = walk_frame(c, entry);
    /* Words of the frame, down from the entry's stack pointer. */
    uint8_t stored[CALLS_WORDS] = {0}, read[CALLS_WORDS] = {0}, pointed[CALLS_WORDS] = {0};
    bool ok = w.seen && done && left && targets && places;
    memset(calls, 0, sizeof(*calls));
    if (ok) {
        left[count].address = entry;
        for (unsigned i = 0; i < 16; i++) left[count].at[i] = i == 13 ? 0 : CALLS_UNKNOWN;
        count++;
    }
    while (ok && count) {
        calls_place p = left[--count];
        while (p.address >= entry && p.address - entry < size && !done[(p.address - entry) / 2]) {
            xdc_risc_effect e;
            size_t more = 0;
            const uint32_t at = p.address;
            memset(&e, 0, sizeof(e));
            done[(at - entry) / 2] = 1;
            if (!walk_effect(&w, at, &e)) break;
            if (e.memory && p.at[e.base] != CALLS_UNKNOWN) {
                int64_t k = p.at[e.base] + e.offset;
                const int64_t end = k + e.bytes;
                for (unsigned reg = 0; k < end; k += 4, reg++) {
                    if (e.homes)
                        while (reg < 16 && !(e.homes >> reg & 1)) reg++;
                    if (k >= 0 || k < -4 * CALLS_WORDS) continue;
                    /* A POP into these only gives the room back. */
                    if (e.restores && (reg < 4 || reg == 12)) continue;
                    /* Nor is one pushed with registers to keep an argument. */
                    if (!e.load && e.homes >> 4 && reg < 4) continue;
                    (e.load ? read : stored)[(-k + 3) / 4 - 1] = 1;
                }
            }
            const bool through = e.kind == XDC_RISC_CALL_REG || e.kind == XDC_RISC_JUMP_REG;
            int kind = -1;
            if (e.kind == XDC_RISC_JUMP_REG) {
                kind = walk_targets(&w, at, targets, XDC_ARM64_CASES, &more);
                if (kind != 1) more = 0;
            }
            if (e.kind == XDC_RISC_JUMP || e.kind == XDC_RISC_BRANCH) targets[more++] = e.target;
            const bool leaves = more == 1 && (targets[0] < entry || targets[0] - entry >= size);
            if (e.kind == XDC_RISC_CALL || leaves || (e.target && helper_copy(c, (uint32_t)e.target)) || (through && kind != 1)) {
                xdc_arm32_call *list = through ? calls->indirect : calls->direct;
                size_t *used = through ? &calls->indirect_count : &calls->direct_count, i = 0;
                const uint32_t key = through ? at : (uint32_t)e.target;
                while (i < *used && list[i].address != key) i++;
                if (i == 64) calls->overflow = true;
                else {
                    if (i == *used) {
                        list[i].address = key;
                        list[i].site = at;
                        list[i].target = through && e.read_count && e.kind == XDC_RISC_CALL_REG ? e.read[0].reg : 15;
                        if (through && kind == 0 && !e.memory) list[i].target = e.read[0].reg;
                        places[i][through] = p.at[13];
                        ++*used;
                    }
                }
                if (leaves) more = 0;
            }
            for (size_t i = 0; i < more; i++) {
                if (count == capacity) {
                    calls_place *grown = (calls_place *)realloc(left, capacity * 2 * sizeof(*left));
                    if (!grown) {
                        ok = false;
                        break;
                    }
                    left = grown;
                    capacity *= 2;
                }
                left[count] = p;
                left[count++].address = (uint32_t)targets[i];
            }
            if (!ok || (!e.conditional && (e.kind == XDC_RISC_JUMP || e.kind == XDC_RISC_RETURN || e.kind == XDC_RISC_JUMP_REG || e.kind == XDC_RISC_STOP || e.kind == XDC_RISC_LOST))) break;
            const int32_t from = e.moves ? p.at[e.from] : CALLS_UNKNOWN;
            for (unsigned i = 0; i < e.write_count; i++)
                if (e.write[i].reg < 16) p.at[e.write[i].reg] = CALLS_UNKNOWN;
            if (e.kind == XDC_RISC_CALL || e.kind == XDC_RISC_CALL_REG)
                for (unsigned i = 0; i < 15; i++)
                    if (0x500f >> i & 1) p.at[i] = CALLS_UNKNOWN;
            if (e.moves && from != CALLS_UNKNOWN) {
                const int64_t sum = from + (int64_t)(int32_t)(uint32_t)e.by;
                p.at[e.to] = sum >= -0x10000000 && sum <= 0x10000000 ? (int32_t)sum : CALLS_UNKNOWN;
                if (e.to != 13 && e.to != frame && e.to != e.from && sum < 0 && sum >= -4 * CALLS_WORDS && !(e.from == 13 && !e.by && !e.conditional && calls_outgoing(&w, at + e.size, e.to))) pointed[(-sum + 3) / 4 - 1] = 1;
            }
            p.address += e.size;
        }
    }
    for (unsigned through = 0; ok && through < 2; through++)
        for (size_t i = 0; i < (through ? calls->indirect_count : calls->direct_count); i++) {
            const int32_t sp = places[i][through];
            unsigned words = 0;
            for (int64_t k = sp; sp != CALLS_UNKNOWN && k < 0 && k >= -4 * CALLS_WORDS && words < 16; k += 4, words++) {
                const size_t slot = (size_t)(-k / 4 - 1);
                if (!stored[slot] || read[slot] || pointed[slot]) break;
            }
            (through ? calls->indirect : calls->direct)[i].words = (uint8_t)words;
        }
    free(w.seen);
    free(done);
    free(left);
    free(targets);
    free(places);
    return ok;
}
