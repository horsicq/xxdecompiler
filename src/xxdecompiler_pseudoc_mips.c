/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_risc.h"
#include <string.h>

/* MIPS32 release 2 with a floating unit of register pairs, o32. A branch and
 * the instruction in its delay slot are one unit of eight bytes. */

enum { MIPS_HI = 27, MIPS_LO = 28, MIPS_RA = 30 };

static uint8_t mips_general(unsigned r)
{
    static const uint8_t slot[32] = {XDC_ROP_ZERO, 11, 9, 10, 0, 1, 2, 3, 4, 5, 6, 7, 12, 13, 14, 15, 18, 19, 20, 21, 22, 23, 24, 25, 16, 17, 8, 8, 26, 31, 29, 30};
    return slot[r & 31]; /* k0 and k1 go to slot 8, which mips_plain refuses. */
}
/* f12, f14 are 0, 1; f0 2; the other volatile even ones 3..9, the kept ones
 * f20..f30 10..15; the odd ones, high halves of a pair, sixteen above. */
static uint8_t mips_floating(unsigned f)
{
    static const uint8_t slot[16] = {2, 3, 4, 5, 6, 7, 0, 1, 8, 9, 10, 11, 12, 13, 14, 15};
    return (uint8_t)(32 + slot[f >> 1 & 15] + (f & 1 ? 16 : 0));
}
static xdc_rop *mips_add(xdc_risc_instruction *d, unsigned kind, unsigned ir, unsigned bits, unsigned rd, unsigned rs, unsigned rt)
{
    xdc_rop *p = d->op + d->count++;
    memset(p, 0, sizeof(*p));
    p->kind = (uint8_t)kind;
    p->ir = (uint8_t)ir;
    p->bits = (uint8_t)bits;
    p->rd = (uint8_t)rd;
    p->rs = (uint8_t)rs;
    p->rt = (uint8_t)rt;
    p->ru = XDC_ROP_ZERO;
    return p;
}
static void mips_immediate(xdc_risc_instruction *d, unsigned kind, unsigned ir, unsigned rd, unsigned rs, int64_t value)
{
    xdc_rop *p = mips_add(d, kind, ir, 32, rd, rs, XDC_ROP_ZERO);
    p->constant = true;
    p->imm = value;
}
static void mips_copy(xdc_risc_instruction *d, unsigned rd, unsigned rs)
{
    mips_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, rd, rs, 0);
}
static bool mips_float(xdc_risc_instruction *d, uint32_t w)
{
    const unsigned form = w >> 21 & 31, ft = w >> 16 & 31, fs = w >> 11 & 31, fd = w >> 6 & 31, fn = w & 63, bits = form == 17 ? 64 : 32;
    const uint8_t xt = mips_general(ft), vs = mips_floating(fs), vd = mips_floating(fd), vt = mips_floating(ft);
    xdc_rop *p;
    if (form < 8) {
        if (w & 0x7ff) return false;
        switch (form) {
            case 0: mips_add(d, XDC_ROP_MOVE, 0, 32, xt, vs, XDC_ROP_ZERO); return true;
            case 3: mips_add(d, XDC_ROP_TOP, 0, 32, xt, vs, XDC_ROP_ZERO); return !(fs & 1);
            case 4: mips_add(d, XDC_ROP_MOVE, 0, 32, vs, xt, XDC_ROP_ZERO); return true;
            case 7: mips_add(d, XDC_ROP_SET_TOP, 0, 32, vs, xt, XDC_ROP_ZERO); return !(fs & 1);
            default: return false;
        }
    }
    if (form == 20) {
        if (ft || (fn != 32 && fn != 33) || (fn == 33 && fd & 1)) return false;
        p = mips_add(d, XDC_ROP_TO_FLOAT, 0, fn == 33 ? 64 : 32, vd, vs, XDC_ROP_ZERO);
        p->bytes = 4;
        p->sign = true;
        return true;
    }
    if (form != 16 && form != 17) return false;
    if (bits == 64 && fs & 1) return false;
    if (fn >= 48) { /* C.cond: false, unordered, equal, less, their unions; from 8 on NaN signals. */
        static const uint8_t condition[8] = {0, XDC_IR_NE, XDC_IR_EQ, XDC_IR_EQ, XDC_IR_SLT, XDC_IR_SLT, XDC_IR_SLE, XDC_IR_SLE};
        const unsigned which = fn & 7;
        if (fd || !which || fn >= 56 || (bits == 64 && ft & 1)) return false; /* Only condition 0, only quiet. */
        p = mips_add(d, XDC_ROP_COMPARE, condition[which], bits, XDC_ROP_FLAG, vs, vt);
        p->sign = which & 1;
        p->sign2 = true;
        return true;
    }
    if (bits == 64 && fd & 1 && fn != 32 && fn != 13) return false;
    switch (fn) {
        case 0:
        case 1:
        case 2:
        case 3:
            if (bits == 64 && ft & 1) return false;
            mips_add(d, XDC_ROP_FLOAT, fn == 0 ? XDC_IR_FP_ADD : fn == 1 ? XDC_IR_FP_SUB : fn == 2 ? XDC_IR_FP_MUL : XDC_IR_FP_DIV, bits, vd, vs, vt);
            return true;
        case 5:
        case 6:
        case 7: /* ABS, MOV, NEG */
            if (ft) return false;
            p = mips_add(d, XDC_ROP_SIGN, 0, bits, vd, vs, vs);
            p->sign = fn == 7;
            p->sign2 = fn == 5;
            return true;
        case 13: /* TRUNC.W */
            if (ft) return false;
            p = mips_add(d, XDC_ROP_TO_INT, 0, bits, vd, vs, XDC_ROP_ZERO);
            p->bytes = 4;
            p->sign = true;
            return true;
        case 17: /* MOVF, MOVT */
            if (ft & ~1u) return false;
            p = mips_add(d, XDC_ROP_CHOOSE, ft ? XDC_IR_NE : XDC_IR_EQ, bits, vd, vs, XDC_ROP_FLAG);
            p->ru = vd;
            return true;
        case 18:
        case 19: /* MOVZ, MOVN */
            p = mips_add(d, XDC_ROP_CHOOSE, fn == 19 ? XDC_IR_NE : XDC_IR_EQ, bits, vd, vs, xt);
            p->ru = vd;
            return true;
        case 32:
        case 33: /* CVT.S, CVT.D */
            if (ft || (fn == 33) == (bits == 64) || (fn == 33 && fd & 1)) return false;
            mips_add(d, XDC_ROP_RESIZE, 0, fn == 33 ? 64 : 32, vd, vs, XDC_ROP_ZERO);
            return true;
        default: return false;
    }
}
/* One instruction that is no branch. */
static bool mips_plain(xdc_risc_instruction *d, uint32_t w)
{
    static const uint8_t immediate[8] = {0, XDC_IR_ADD, XDC_IR_SLT, XDC_IR_ULT, XDC_IR_AND, XDC_IR_OR, XDC_IR_XOR, 0};
    const unsigned op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 31, sa = w >> 6 & 31, fn = w & 63;
    const uint8_t xs = mips_general(rs), xt = mips_general(rt), xd = mips_general(rd);
    const int64_t offset = (int16_t)w;
    xdc_rop *p;
    if (!w) return true;
    switch (op) {
        case 0:
            switch (fn) {
                case 0:
                case 2:
                case 3:
                    if (rs && !(fn == 2 && rs == 1)) return false;
                    mips_immediate(d, rs ? XDC_ROP_TURN : XDC_ROP_ALU, fn == 0 ? XDC_IR_SHL : fn == 2 ? XDC_IR_LSHR : XDC_IR_ASHR, xd, xt, sa);
                    return true;
                case 4:
                case 6:
                case 7:
                    if (sa && !(fn == 6 && sa == 1)) return false;
                    mips_add(d, sa ? XDC_ROP_TURN : XDC_ROP_ALU, fn == 4 ? XDC_IR_SHL : fn == 6 ? XDC_IR_LSHR : XDC_IR_ASHR, 32, xd, xt, xs);
                    return true;
                case 1: /* MOVF, MOVT */
                    if (sa || rt & ~1u) return false;
                    p = mips_add(d, XDC_ROP_CHOOSE, rt ? XDC_IR_NE : XDC_IR_EQ, 32, xd, xs, XDC_ROP_FLAG);
                    p->ru = xd;
                    return true;
                case 10:
                case 11: /* MOVZ, MOVN */
                    if (sa) return false;
                    p = mips_add(d, XDC_ROP_CHOOSE, fn == 11 ? XDC_IR_NE : XDC_IR_EQ, 32, xd, xs, xt);
                    p->ru = xd;
                    return true;
                case 16: mips_copy(d, xd, MIPS_HI); return !(rs | rt | sa);
                case 17: mips_copy(d, MIPS_HI, xs); return !(rt | rd | sa);
                case 18: mips_copy(d, xd, MIPS_LO); return !(rs | rt | sa);
                case 19: mips_copy(d, MIPS_LO, xs); return !(rt | rd | sa);
                case 24:
                case 25: /* MULT, MULTU */
                    if (rd | sa) return false;
                    mips_add(d, XDC_ROP_ALU, XDC_IR_MUL, 32, MIPS_LO, xs, xt);
                    p = mips_add(d, XDC_ROP_HIGH, 0, 32, MIPS_HI, xs, xt);
                    p->sign = p->sign2 = fn == 24;
                    return true;
                case 26:
                case 27: /* DIV, DIVU */
                    if (rd | sa) return false;
                    mips_add(d, XDC_ROP_ALU, fn == 26 ? XDC_IR_SDIV : XDC_IR_UDIV, 32, MIPS_LO, xs, xt);
                    p = mips_add(d, XDC_ROP_REST, 0, 32, MIPS_HI, xs, xt);
                    p->sign = fn == 26;
                    return true;
                case 33:
                case 35:
                case 36:
                case 37:
                case 38:
                    if (sa) return false;
                    mips_add(d, XDC_ROP_ALU, fn == 33 ? XDC_IR_ADD : fn == 35 ? XDC_IR_SUB : fn == 36 ? XDC_IR_AND : fn == 37 ? XDC_IR_OR : XDC_IR_XOR, 32, xd, xs, xt);
                    return true;
                case 39: /* NOR */
                    if (sa) return false;
                    if (xt == XDC_ROP_ZERO || xs == XDC_ROP_ZERO) mips_immediate(d, XDC_ROP_ALU, XDC_IR_XOR, xd, xt == XDC_ROP_ZERO ? xs : xt, -1);
                    else mips_add(d, XDC_ROP_ALU, XDC_IR_OR, 32, xd, xs, xt), mips_immediate(d, XDC_ROP_ALU, XDC_IR_XOR, xd, xd, -1);
                    return true;
                case 42:
                case 43: mips_add(d, XDC_ROP_TEST, fn == 42 ? XDC_IR_SLT : XDC_IR_ULT, 32, xd, xs, xt); return !sa;
                default: return false;
            }
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14: mips_immediate(d, op == 10 || op == 11 ? XDC_ROP_TEST : XDC_ROP_ALU, immediate[op - 8], xt, xs, op < 12 ? offset : (int64_t)(w & 0xffff)); return true;
        case 15: mips_immediate(d, XDC_ROP_SET, 0, xt, XDC_ROP_ZERO, (int64_t)(int32_t)(w << 16)); return !rs;
        case 17: return mips_float(d, w);
        case 19: /* COP1X */
            if (fn == 0 || fn == 1) {
                if (rd || (fn && sa & 1)) return false;
                p = mips_add(d, XDC_ROP_LOAD, 0, 32, mips_floating(sa), xs, XDC_ROP_ZERO);
            } else if (fn == 8 || fn == 9) {
                if (sa || (fn == 9 && rd & 1)) return false;
                p = mips_add(d, XDC_ROP_STORE, 0, 32, XDC_ROP_ZERO, xs, mips_floating(rd));
            } else {
                const unsigned form = fn & 7, kind = fn >> 3;
                if (kind < 4 || form > 1 || (form && (rs | rt | rd | sa) & 1)) return false;
                p = mips_add(d, XDC_ROP_MULTIPLY_ADD, 0, form ? 64 : 32, mips_floating(sa), mips_floating(rd), mips_floating(rt));
                p->ru = mips_floating(rs);
                p->sign = kind >= 6;
                p->sign2 = kind & 1;
                return true;
            }
            p->ru = xt;
            p->bytes = fn & 1 ? 8 : 4;
            return true;
        case 28:
            if (sa) return false;
            if (fn == 32 && rt == rd) mips_add(d, XDC_ROP_COUNT, XDC_IR_CLZ, 32, xd, xs, XDC_ROP_ZERO);
            else if (fn == 2) mips_add(d, XDC_ROP_ALU, XDC_IR_MUL, 32, xd, xs, xt);
            else if (!rd && (fn == 0 || fn == 1 || fn == 4 || fn == 5)) {
                p = mips_add(d, XDC_ROP_WIDE_ADD, 0, 32, MIPS_LO, xs, xt);
                p->ru = MIPS_HI;
                p->sign = !(fn & 1);
                p->sign2 = fn & 4;
            } else return false;
            return true;
        case 31:
            if (fn == 0 && sa + rd < 32) { /* EXT */
                mips_immediate(d, XDC_ROP_FIELD, 0, xt, xs, sa);
                d->op[d->count - 1].bytes = (uint8_t)(rd + 1);
                return true;
            }
            if (fn == 4 && rd >= sa) { /* INS */
                mips_immediate(d, XDC_ROP_PLACE, 0, xt, xs, sa);
                d->op[d->count - 1].bytes = (uint8_t)(rd - sa + 1);
                return true;
            }
            if (fn != 32 || rs) return false;
            if (sa == 2) mips_add(d, XDC_ROP_SWAP, 0, 32, xd, xt, XDC_ROP_ZERO);
            else if (sa == 16 || sa == 24) {
                mips_immediate(d, XDC_ROP_FIELD, 0, xd, xt, 0);
                d->op[d->count - 1].bytes = sa == 16 ? 8 : 16;
                d->op[d->count - 1].sign = true;
            } else return false;
            return true;
        case 32:
        case 33:
        case 35:
        case 36:
        case 37:
            p = mips_add(d, XDC_ROP_LOAD, 0, 32, xt, xs, XDC_ROP_ZERO);
            p->bytes = (uint8_t)((op & 3) == 3 ? 4 : 1u << (op & 3));
            p->sign = op < 36;
            p->imm = offset;
            return true;
        case 40:
        case 41:
        case 43:
            p = mips_add(d, XDC_ROP_STORE, 0, 32, XDC_ROP_ZERO, xs, xt);
            p->bytes = op == 43 ? 4 : op == 41 ? 2 : 1;
            p->imm = offset;
            return true;
        case 49:
        case 53: /* LWC1, LDC1 */
            if (op == 53 && rt & 1) return false;
            p = mips_add(d, XDC_ROP_LOAD, 0, 32, mips_floating(rt), xs, XDC_ROP_ZERO);
            p->bytes = op == 53 ? 8 : 4;
            p->imm = offset;
            return true;
        case 57:
        case 61: /* SWC1, SDC1 */
            if (op == 61 && rt & 1) return false;
            p = mips_add(d, XDC_ROP_STORE, 0, 32, XDC_ROP_ZERO, xs, mips_floating(rt));
            p->bytes = op == 61 ? 8 : 4;
            p->imm = offset;
            return true;
        default: return false;
    }
}
/* LWL and LWR, SWL and SWR of the same word: one access of any alignment. */
static bool mips_unaligned(const xdc_risc_image *image, xdc_risc_instruction *d, uint32_t w, uint32_t next)
{
    const bool store = w >> 26 >= 42;
    const uint32_t left = store ? 42 : 34, right = store ? 46 : 38;
    if ((w ^ next) & 0x03ff0000u || !((w >> 26 == left && next >> 26 == right) || (w >> 26 == right && next >> 26 == left))) return false;
    const int32_t high = (int16_t)(w >> 26 == left ? w : next), low = (int16_t)(w >> 26 == left ? next : w), first = image->big ? high : low;
    if ((image->big ? low : high) != first + 3 || (!store && (w >> 21 & 31) == (w >> 16 & 31))) return false;
    const uint8_t xs = mips_general(w >> 21 & 31), xt = mips_general(w >> 16 & 31);
    xdc_rop *p = store ? mips_add(d, XDC_ROP_STORE, 0, 32, XDC_ROP_ZERO, xs, xt) : mips_add(d, XDC_ROP_LOAD, 0, 32, xt, xs, XDC_ROP_ZERO);
    p->bytes = 4;
    p->sign2 = true;
    p->imm = first;
    d->size = 8;
    return true;
}
/* Whether an operation names a register: k0 and k1 are the system's; the
 * link register changes before the delay slot of a call. */
static bool mips_names(const xdc_risc_instruction *d, unsigned slot)
{
    for (unsigned i = 0; i < d->count; i++)
        if (d->op[i].rd == slot || d->op[i].rs == slot || d->op[i].rt == slot || d->op[i].ru == slot) return true;
    return d->rs == slot || d->rt == slot;
}
static void mips_branch(xdc_risc_instruction *d, unsigned ir, unsigned rs, unsigned rt)
{
    d->end = XDC_END_BRANCH;
    d->ir = (uint8_t)ir;
    d->rs = (uint8_t)rs;
    d->rt = (uint8_t)rt;
}
bool xdc_mips_decode(const xdc_risc_image *image, uint64_t address, xdc_risc_instruction *d)
{
    uint32_t w, next;
    memset(d, 0, sizeof(*d));
    d->address = address;
    d->size = 4;
    d->rs = d->rt = XDC_ROP_ZERO;
    if (address & 3 || !xdc_risc_word(image, address, 4, &w)) return false;
    const unsigned op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 31, fn = w & 63;
    const uint8_t xs = mips_general(rs), xt = mips_general(rt);
    d->target = (uint32_t)(address + 4 + (uint64_t)((int64_t)(int16_t)w * 4));
    if (op == 2 || op == 3) {
        d->end = op == 3 ? XDC_END_CALL : XDC_END_JUMP;
        d->target = ((uint32_t)(address + 4) & 0xf0000000u) | (w & 0x03ffffffu) << 2;
    } else if (op == 0 && fn == 8 && !(w & 0x001ffbc0u)) { /* JR, JR.HB */
        d->end = rs == 31 ? XDC_END_RETURN : XDC_END_JUMP_REG;
        d->rs = xs;
    } else if (op == 0 && fn == 9 && !rt && rd == 31) {
        d->end = XDC_END_CALL_REG;
        d->rs = xs;
    } else if (op == 1 && (rt == 0 || rt == 1)) mips_branch(d, rt ? XDC_IR_SLE : XDC_IR_SLT, rt ? XDC_ROP_ZERO : xs, rt ? xs : XDC_ROP_ZERO);
    else if (op == 1 && rt == 17 && !rs) d->end = XDC_END_CALL; /* BAL */
    else if (op == 4 && rs == rt) d->end = XDC_END_JUMP;
    else if (op == 4 || op == 5) mips_branch(d, op == 4 ? XDC_IR_EQ : XDC_IR_NE, xs, xt);
    else if (op == 6 && !rt) mips_branch(d, XDC_IR_SLE, xs, XDC_ROP_ZERO);
    else if (op == 7 && !rt) mips_branch(d, XDC_IR_SLT, XDC_ROP_ZERO, xs);
    else if (op == 17 && rs == 8 && rt < 2) mips_branch(d, rt ? XDC_IR_NE : XDC_IR_EQ, XDC_ROP_FLAG, XDC_ROP_ZERO);
    else if (op == 0 && fn == 13) d->end = XDC_END_TRAP; /* BREAK: no delay slot */
    if (d->end != XDC_END_NONE && d->end != XDC_END_TRAP) {
        d->delayed = true;
        d->size = 8;
        if (!xdc_risc_word(image, address + 4, 4, &next)) return false;
        d->refused = !mips_plain(d, next) || ((d->end == XDC_END_CALL || d->end == XDC_END_CALL_REG) && mips_names(d, MIPS_RA));
    } else if (d->end == XDC_END_NONE) {
        d->refused = !mips_plain(d, w);
        if (d->refused && op >= 34 && op <= 46 && xdc_risc_word(image, address + 4, 4, &next)) {
            d->count = 0;
            d->refused = !mips_unaligned(image, d, w, next);
        }
        /* The compiler's check of a divisor, which C leaves undefined. */
        if (!d->refused && !op && (fn == 26 || fn == 27) && rt && xdc_risc_word(image, address + 4, 4, &next) && (next & ~UINT32_C(0xffc0)) == (rt << 21 | 0x34)) d->size = 8;
    }
    if (mips_names(d, 8)) d->refused = true;
    return true;
}
