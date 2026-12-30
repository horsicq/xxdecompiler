/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_risc.h"
#include <string.h>

/* SPARC V9, the 64-bit convention, as Clang writes it: every function opens
 * a register window with SAVE as its first instruction and leaves through
 * RET with RESTORE in the delay slot. The registers are named as the function
 * sees them after its SAVE: %i0..%i5 are the arguments and %i0 the result,
 * %o, %l and %g1..%g5 are scratch. A branch and the instruction in its delay
 * slot are one unit of eight bytes, as on MIPS.
 *
 * The stack pointer of the graph is the real one: the 2047 bytes of bias are
 * taken off wherever %sp or %fp is a base, and any other use of the two is
 * refused. A function without SAVE at its entry is a leaf in its caller's
 * window: its arguments and result are in %o0..%o5, it leaves through RETL
 * and calls nothing, but for the tail call that keeps %o7 in %g1.
 *
 * A callee finds this function's %o registers as its %i: around a call the
 * lifter and the callee scan trade slots 0..5 and 6..11 (`window` of the
 * target). A call with RESTORE in its delay slot hands this function's %i on
 * and does not come back: a jump out of the body.
 *
 * Refused: annulled conditional branches, single-precision arithmetic and the
 * upper sixteen doubles, the condition codes of anything but a comparison,
 * RETURN, a second SAVE. */
enum { SP_BAD = 253, SP_TEMP = 26, SP_FRAME = 27, SP_BIAS = 2047 };
static uint8_t sp_general(bool leaf, unsigned r)
{
    static const uint8_t slot[32] = {XDC_ROP_ZERO, 20, 21, 22, 23, 24, SP_BAD, SP_BAD, 6, 7, 8, 9, 10, 11, XDC_A64_SP, 25, 12, 13, 14, 15, 16, 17, 18, 19, 0, 1, 2, 3, 4, 5, SP_FRAME, 30};
    /* A leaf without a window of its own: the arguments are where the caller
     * put them, in %o0..%o5, and the caller's %l and %i are not its to touch. */
    static const uint8_t bare[32] = {XDC_ROP_ZERO, 20, 21, 22, 23, 24, SP_BAD, SP_BAD, 0, 1, 2, 3, 4, 5, XDC_A64_SP, 30, SP_BAD, SP_BAD, SP_BAD, SP_BAD, SP_BAD, SP_BAD, SP_BAD, SP_BAD,
                                    SP_BAD, SP_BAD, SP_BAD, SP_BAD, SP_BAD, SP_BAD, SP_BAD, SP_BAD};
    return leaf ? bare[r & 31] : slot[r & 31];
}
static bool sp_stack(unsigned r)
{
    return r == 14 || r == 30;
}
static xdc_rop *sp_add(xdc_risc_instruction *d, unsigned kind, unsigned ir, unsigned bits, unsigned rd, unsigned rs, unsigned rt)
{
    xdc_rop *p = d->op + (d->count < 4 ? d->count : 3);
    if (d->count < 4) d->count++;
    else d->refused = true; /* More than a unit holds. */
    memset(p, 0, sizeof(*p));
    p->kind = (uint8_t)kind;
    p->ir = (uint8_t)ir;
    p->bits = (uint8_t)bits;
    p->rd = (uint8_t)rd;
    p->rs = (uint8_t)rs;
    p->rt = (uint8_t)rt;
    p->ru = XDC_ROP_ZERO;
    if (rd == SP_BAD || rs == SP_BAD || rt == SP_BAD) d->refused = true;
    return p;
}
static xdc_rop *sp_immediate(xdc_risc_instruction *d, unsigned kind, unsigned ir, unsigned bits, unsigned rd, unsigned rs, int64_t imm)
{
    xdc_rop *p = sp_add(d, kind, ir, bits, rd, rs, XDC_ROP_ZERO);
    p->constant = true;
    p->imm = imm;
    return p;
}
static int64_t sp_signed(uint32_t value, unsigned bits)
{
    return (int64_t)((uint64_t)value << (64 - bits)) >> (64 - bits);
}
/* The condition of a branch or a conditional move as a one-bit register and
 * whether it has to be set. The bits are those of four comparisons: the low
 * words as signed and as unsigned numbers, then the whole registers. */
static bool sp_condition(unsigned cond, bool wide, uint8_t *bit, bool *set)
{
    static const int8_t where[16] = {-1, 2, 1, 0, 5, 4, -1, -1, -1, 2, 1, 0, 5, 4, -1, -1};
    static const uint8_t is[16] = {0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0};
    if (where[cond & 15] < 0) return false; /* Never, always, negative, overflow. */
    *bit = (uint8_t)(XDC_ROP_FIELD0 + where[cond & 15] + (wide ? 8 : 0));
    *set = is[cond & 15];
    return true;
}
/* A double is in the slot of half its number; of the two singles there the
 * even one is the high word and the odd one the low. Even singles occupy
 * separate slots, sixteen after their double. The odd singles include the
 * incoming arguments and are read in the low words. */
static uint8_t sp_single(unsigned e)
{
    return (uint8_t)((e & 1 ? 32 : 48) + (e >> 1));
}
static uint8_t sp_double(unsigned e)
{
    return e & 1 ? SP_BAD : (uint8_t)(32 + (e >> 1));
}
static uint8_t sp_carrier(unsigned e)
{
    return e & 1 ? SP_BAD : (uint8_t)(48 + (e >> 1));
}
/* After a double is written: its high word is no carrier's any more. */
static void sp_written(xdc_risc_instruction *d, unsigned e)
{
    sp_add(d, XDC_ROP_UNKNOWN, 0, 64, sp_carrier(e), XDC_ROP_ZERO, XDC_ROP_ZERO);
}
static bool sp_real_condition(unsigned cond, unsigned cc, uint8_t *bit, bool *set)
{
    /* Not equal, less, greater, unordered, equal; not less, not greater,
     * ordered. The rest ask two bits: for the first field the compare leaves
     * their sums after it (less or greater, unordered or less, unordered or
     * greater). */
    static const int8_t where[16] = {-1, 2, 4, 5, 0, 6, 1, 3, -1, 2, 4, 5, 0, 6, 1, 3};
    static const uint8_t is[16] = {0, 0, 1, 1, 1, 1, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0};
    if (where[cond & 15] < 0 || (where[cond & 15] >= 4 && (cc & 3))) return false;
    *bit = (uint8_t)(XDC_ROP_FIELD0 + 16 + (cc & 3) * 4 + where[cond & 15]);
    *set = is[cond & 15];
    return true;
}
/* after: the word executed next, or 0 when that is not known here. */
static bool sp_float(xdc_risc_instruction *d, uint32_t w, uint32_t after)
{
    const unsigned rd = w >> 25 & 31, op3 = w >> 19 & 63, rs1 = w >> 14 & 31, opf = w >> 5 & 0x1ff, rs2 = w & 31;
    const uint8_t fd = sp_double(rd), fa = sp_double(rs1), fb = sp_double(rs2);
    xdc_rop *p;
    if (op3 == 53) {
        uint8_t bit = 0;
        bool set = false;
        if (opf == 0x51 || opf == 0x55 || opf == 0x52 || opf == 0x56) { /* fcmp[s,d], fcmpe[s,d] */
            const bool single = opf & 1;
            if (rd & ~3u) return false;
            sp_add(d, XDC_ROP_RELATE, 0, single ? 32 : 64, XDC_ROP_FIELD0 + 16 + rd * 4,
                   single ? sp_single(rs1) : fa, single ? sp_single(rs2) : fb)->sign2 = opf < 0x55;
            if (!rd) {
                sp_add(d, XDC_ROP_LOGIC, XDC_IR_OR, 1, XDC_ROP_FIELD0 + 20, XDC_ROP_FIELD0 + 16, XDC_ROP_FIELD0 + 17);
                sp_add(d, XDC_ROP_LOGIC, XDC_IR_OR, 1, XDC_ROP_FIELD0 + 21, XDC_ROP_FIELD0 + 19, XDC_ROP_FIELD0 + 16);
                sp_add(d, XDC_ROP_LOGIC, XDC_IR_OR, 1, XDC_ROP_FIELD0 + 22, XDC_ROP_FIELD0 + 19, XDC_ROP_FIELD0 + 17);
            }
            return true;
        }
        if ((opf & 0x3f) != 2 || (w >> 18 & 1)) return false; /* fmovd on a condition */
        if (opf >> 6 < 4 ? !sp_real_condition(w >> 14 & 15, opf >> 6, &bit, &set) : (opf >> 6 != 4 && opf >> 6 != 6) || !sp_condition(w >> 14 & 15, opf >> 6 == 6, &bit, &set)) return false;
        sp_add(d, XDC_ROP_CHOOSE, set ? XDC_IR_NE : XDC_IR_EQ, 64, fd, fb, bit)->ru = fd;
        sp_written(d, rd);
        return true;
    }
    switch (opf) {
        case 0x29: /* fsqrts */
            if (rs1) return false;
            sp_add(d, XDC_ROP_SQRT, 0, 32, sp_single(rd), sp_single(rs2), XDC_ROP_ZERO);
            return true;
        case 0x2a: /* fsqrtd */
            if (rs1) return false;
            sp_add(d, XDC_ROP_SQRT, 0, 64, fd, fb, XDC_ROP_ZERO);
            sp_written(d, rd);
            return true;
        case 0x41:
        case 0x45:
        case 0x49:
        case 0x4d: /* fadds, fsubs, fmuls, fdivs */
            sp_add(d, XDC_ROP_FLOAT, opf == 0x41 ? XDC_IR_FP_ADD : opf == 0x45 ? XDC_IR_FP_SUB : opf == 0x49 ? XDC_IR_FP_MUL : XDC_IR_FP_DIV,
                   32, sp_single(rd), sp_single(rs1), sp_single(rs2));
            return true;
        case 0x42:
        case 0x46:
        case 0x4a:
        case 0x4e:
            sp_add(d, XDC_ROP_FLOAT, opf == 0x42 ? XDC_IR_FP_ADD : opf == 0x46 ? XDC_IR_FP_SUB : opf == 0x4a ? XDC_IR_FP_MUL : XDC_IR_FP_DIV, 64, fd, fa, fb);
            sp_written(d, rd);
            return true;
        case 0x01:
        case 0x05:
        case 0x09: /* fmovs, fnegs, fabss */
            if (rs1) return false;
            p = sp_add(d, XDC_ROP_SIGN, 0, 32, sp_single(rd), sp_single(rs2), sp_single(rs2));
            p->sign = opf == 0x05;
            p->sign2 = opf == 0x09;
            return true;
        case 0x02:
        case 0x06:
        case 0x0a: /* fmovd, fnegd, fabsd */
            if (rs1) return false;
            p = sp_add(d, XDC_ROP_SIGN, 0, 64, fd, fb, fb);
            p->sign = opf == 0x06;
            p->sign2 = opf == 0x0a;
            sp_written(d, rd);
            return true;
        case 0x88: /* fxtod */
            if (rs1) return false;
            sp_add(d, XDC_ROP_MOVE, 0, 64, SP_TEMP, fb, XDC_ROP_ZERO);
            p = sp_add(d, XDC_ROP_TO_FLOAT, 0, 64, fd, SP_TEMP, XDC_ROP_ZERO);
            p->bytes = 8, p->sign = true;
            sp_written(d, rd);
            return true;
        case 0x82: /* fdtox */
            if (rs1) return false;
            p = sp_add(d, XDC_ROP_TO_INT, 0, 64, SP_TEMP, fb, XDC_ROP_ZERO);
            p->bytes = 8, p->sign = true;
            sp_add(d, XDC_ROP_MOVE, 0, 64, fd, SP_TEMP, XDC_ROP_ZERO);
            sp_written(d, rd);
            return true;
        case 0xc4: /* fitos */
            if (rs1) return false;
            p = sp_add(d, XDC_ROP_TO_FLOAT, 0, 32, sp_single(rd), sp_single(rs2), XDC_ROP_ZERO);
            p->bytes = 4, p->sign = true;
            return true;
        case 0xc6: /* fdtos */
            if (rs1) return false;
            sp_add(d, XDC_ROP_RESIZE, 0, 32, sp_single(rd), fb, XDC_ROP_ZERO);
            return true;
        case 0xc8: /* fitod: the integer is a single's bits */
            if (rs1) return false;
            sp_add(d, XDC_ROP_MOVE, 0, 64, SP_TEMP, sp_carrier(rs2), XDC_ROP_ZERO);
            p = sp_add(d, XDC_ROP_TO_FLOAT, 0, 64, fd, SP_TEMP, XDC_ROP_ZERO);
            p->bytes = 4, p->sign = true;
            sp_written(d, rd);
            return true;
        case 0xd1:
        case 0xd2: /* fstoi, fdtoi: the integer goes on through memory, or it may be a single result */
            if (rs1 || (after & 0xfff80000u) != (0xc1200000u | rd << 25)) return false;
            p = sp_add(d, XDC_ROP_TO_INT, 0, opf == 0xd1 ? 32 : 64, SP_TEMP, opf == 0xd1 ? sp_single(rs2) : fb, XDC_ROP_ZERO);
            p->bytes = 4, p->sign = true;
            sp_add(d, XDC_ROP_MOVE, 0, 64, sp_carrier(rd), SP_TEMP, XDC_ROP_ZERO);
            sp_add(d, XDC_ROP_UNKNOWN, 0, 64, sp_double(rd), XDC_ROP_ZERO, XDC_ROP_ZERO);
            return true;
        case 0xc9: /* fstod */
            if (rs1) return false;
            sp_add(d, XDC_ROP_RESIZE, 0, 64, fd, sp_single(rs2), XDC_ROP_ZERO);
            sp_written(d, rd);
            return true;
        default: return false;
    }
}
/* An instruction that only computes; false when it is not described. */
static bool sp_plain(xdc_risc_instruction *d, uint32_t w, bool leaf, uint32_t after)
{
    const unsigned op = w >> 30, rd = w >> 25 & 31, op3 = w >> 19 & 63, rs1 = w >> 14 & 31, rs2 = w & 31;
    const bool i = w >> 13 & 1;
    const int64_t simm = sp_signed(w & 0x1fff, 13);
    const uint8_t xd = sp_general(leaf, rd), xs = sp_general(leaf, rs1), xt = sp_general(leaf, rs2);
    xdc_rop *p;
    if (op == 0) {
        if ((w >> 22 & 7) != 4) return false;
        if (rd) sp_immediate(d, XDC_ROP_SET, 0, 64, xd, XDC_ROP_ZERO, (int64_t)((uint64_t)(w & 0x3fffff) << 10));
        return !sp_stack(rd);
    }
    if (op == 1) return false;
    if (op == 2 && (op3 == 52 || op3 == 53)) return sp_float(d, w, after);
    if (op == 2 && op3 == 44 && !(w >> 18 & 1)) { /* MOVcc on a floating condition */
        uint8_t bit;
        bool set;
        if (!sp_real_condition(w >> 14 & 15, w >> 11 & 3, &bit, &set) || (!i && (w >> 5 & 0x3f)) || sp_stack(rd) || (!i && sp_stack(rs2))) return false;
        if (!rd) return true;
        if (i) sp_immediate(d, XDC_ROP_SET, 0, 64, SP_TEMP, XDC_ROP_ZERO, sp_signed(w & 0x7ff, 11));
        sp_add(d, XDC_ROP_CHOOSE, set ? XDC_IR_NE : XDC_IR_EQ, 64, xd, i ? SP_TEMP : xt, bit)->ru = xd;
        return true;
    }
    if (!i && sp_stack(rs2)) return false;
    if (op == 3 && (op3 == 32 || op3 == 35 || op3 == 36 || op3 == 39)) { /* A single or a double to or from memory */
        const bool store = op3 >= 36, whole = op3 == 35 || op3 == 39;
        const uint8_t slot = whole ? sp_double(rd) : sp_single(rd);
        if ((sp_stack(rs1) && !i) || (!i && (w >> 5 & 0xff))) return false;
        p = store ? sp_add(d, XDC_ROP_STORE, 0, 64, XDC_ROP_ZERO, xs, slot) : sp_add(d, XDC_ROP_LOAD, 0, whole ? 64 : 32, slot, xs, XDC_ROP_ZERO);
        p->bytes = whole ? 8 : 4;
        if (i) p->imm = simm - (sp_stack(rs1) ? SP_BIAS : 0);
        else {
            p->ru = xt;
            if (xt == SP_BAD) d->refused = true;
        }
        if (whole && !store) sp_written(d, rd);
        return true;
    }
    if (op == 3) {
        unsigned bytes;
        bool sign = false, store = false;
        switch (op3) {
            case 0: bytes = 4; break;
            case 1: bytes = 1; break;
            case 2: bytes = 2; break;
            case 8: bytes = 4, sign = true; break;
            case 9: bytes = 1, sign = true; break;
            case 10: bytes = 2, sign = true; break;
            case 11: bytes = 8; break;
            case 4: bytes = 4, store = true; break;
            case 5: bytes = 1, store = true; break;
            case 6: bytes = 2, store = true; break;
            case 14: bytes = 8, store = true; break;
            default: return false;
        }
        if (sp_stack(rd) || (!store && !rd) || (sp_stack(rs1) && !i) || (!i && (w >> 5 & 0xff))) return false;
        p = store ? sp_add(d, XDC_ROP_STORE, 0, 64, XDC_ROP_ZERO, xs, xd) : sp_add(d, XDC_ROP_LOAD, 0, 64, xd, xs, XDC_ROP_ZERO);
        p->bytes = (uint8_t)bytes;
        p->sign = sign;
        if (i) p->imm = simm - (sp_stack(rs1) ? SP_BIAS : 0);
        else {
            p->ru = xt;
            if (xt == SP_BAD) d->refused = true;
        }
        return true;
    }
    /* The address of something in the frame. */
    if (sp_stack(rs1)) {
        if (op3 == 0 && i && rd == 14 && rs1 == 14) { /* A leaf makes room. */
            sp_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, 64, xd, xs, simm);
            return true;
        }
        if (op3 != 0 || !i || !rd || sp_stack(rd)) return false;
        sp_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, 64, xd, xs, simm - SP_BIAS);
        return true;
    }
    if (sp_stack(rd)) return false;
    switch (op3) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 9:
        case 13:
        case 45: {
            const unsigned ir = op3 == 0 ? XDC_IR_ADD : op3 == 1 ? XDC_IR_AND : op3 == 2 ? XDC_IR_OR : op3 == 3 ? XDC_IR_XOR : op3 == 4 ? XDC_IR_SUB : op3 == 9 ? XDC_IR_MUL : op3 == 13 ? XDC_IR_UDIV : XDC_IR_SDIV;
            if (!i && (w >> 5 & 0xff)) return false;
            if (!rd) return op3 != 13 && op3 != 45;
            if (i && !rs1 && (op3 == 0 || op3 == 2 || op3 == 3)) sp_immediate(d, XDC_ROP_SET, 0, 64, xd, XDC_ROP_ZERO, simm);
            else if (i) sp_immediate(d, XDC_ROP_ALU, ir, 64, xd, xs, simm);
            else sp_add(d, XDC_ROP_ALU, ir, 64, xd, xs, xt);
            return true;
        }
        case 5:
        case 6:
        case 7: { /* ANDN, ORN, XNOR */
            const unsigned ir = op3 == 5 ? XDC_IR_AND : op3 == 6 ? XDC_IR_OR : XDC_IR_XOR;
            if (!i && (w >> 5 & 0xff)) return false;
            if (!rd) return true;
            if (i) sp_immediate(d, XDC_ROP_ALU, ir, 64, xd, xs, ~simm);
            else sp_add(d, XDC_ROP_LOGIC, ir, 64, xd, xs, xt)->sign2 = true;
            return true;
        }
        case 20: /* SUBCC into nothing: a comparison, four ways */
            if (rd || (!i && (w >> 5 & 0xff))) return false;
            for (unsigned k = 0; k < 4; k++) {
                p = i ? sp_immediate(d, XDC_ROP_RELATE, 0, k & 2 ? 64 : 32, XDC_ROP_FIELD0 + k * 4, xs, simm) : sp_add(d, XDC_ROP_RELATE, 0, k & 2 ? 64 : 32, XDC_ROP_FIELD0 + k * 4, xs, xt);
                p->sign = !(k & 1);
            }
            return true;
        case 37:
        case 38:
        case 39: { /* SLL, SRL, SRA and the 64-bit ones */
            const bool wide = w >> 12 & 1;
            const unsigned count = w & (wide ? 63 : 31), ir = op3 == 37 ? XDC_IR_SHL : op3 == 38 ? XDC_IR_LSHR : XDC_IR_ASHR;
            if (w & (i ? (wide ? 0xfc0 : 0xfe0) : 0xfe0)) return false;
            if (!rd) return true;
            if (wide || op3 == 39) {
                if (i) sp_immediate(d, XDC_ROP_ALU, ir, wide ? 64 : 32, xd, xs, count);
                else sp_add(d, XDC_ROP_ALU, ir, wide ? 64 : 32, xd, xs, xt);
            } else if (op3 == 37) { /* The whole register moves, by a count of five bits. */
                if (i) sp_immediate(d, XDC_ROP_ALU, ir, 64, xd, xs, count);
                else {
                    sp_immediate(d, XDC_ROP_ALU, XDC_IR_AND, 64, SP_TEMP, xt, 31);
                    sp_add(d, XDC_ROP_ALU, ir, 64, xd, xs, SP_TEMP);
                }
            } else { /* The low word moves and zeros come in above it. */
                if (!i) sp_add(d, XDC_ROP_ALU, ir, 32, xd, xs, xt);
                p = sp_immediate(d, XDC_ROP_FIELD, 0, 64, xd, i ? xs : xd, i ? count : 0);
                p->bytes = (uint8_t)(i ? 32 - count : 32);
            }
            return true;
        }
        case 44: { /* MOVcc on the integer condition codes */
            uint8_t bit;
            bool set;
            const unsigned cc = w >> 11 & 3;
            if ((cc != 0 && cc != 2) || !sp_condition(w >> 14 & 15, cc == 2, &bit, &set) || (!i && (w >> 5 & 0x3f))) return false;
            if (!rd) return true;
            if (i) sp_immediate(d, XDC_ROP_SET, 0, 64, SP_TEMP, XDC_ROP_ZERO, sp_signed(w & 0x7ff, 11));
            sp_add(d, XDC_ROP_CHOOSE, set ? XDC_IR_NE : XDC_IR_EQ, 64, xd, i ? SP_TEMP : xt, bit)->ru = xd;
            return true;
        }
        case 47: { /* MOVr */
            const unsigned rcond = w >> 10 & 7;
            const uint8_t from = i ? SP_TEMP : xt;
            if (!(rcond & 3) || (!i && (w >> 5 & 0x1f)) || xs == XDC_A64_SP) return false;
            if (!rd) return true;
            if (i) sp_immediate(d, XDC_ROP_SET, 0, 64, SP_TEMP, XDC_ROP_ZERO, sp_signed(w & 0x3ff, 10));
            /* Zero, not above, below; then the three opposites. */
            if (rcond == 1 || rcond == 5) sp_add(d, XDC_ROP_CHOOSE, rcond == 1 ? XDC_IR_EQ : XDC_IR_NE, 64, xd, from, xs)->ru = xd;
            else if (rcond == 2 || rcond == 3) sp_add(d, XDC_ROP_CHOOSE, rcond == 2 ? XDC_IR_SLE : XDC_IR_SLT, 64, xd, from, xs)->ru = xd;
            else sp_add(d, XDC_ROP_CHOOSE, rcond == 6 ? XDC_IR_SLE : XDC_IR_SLT, 64, xd, xd, xs)->ru = from;
            return true;
        }
        default: return false;
    }
}
static bool sp_word(const xdc_risc_image *image, uint64_t address, uint32_t *w)
{
    return xdc_risc_word(image, address, 4, w);
}
bool xdc_sparc_leaf(const xdc_risc_image *image)
{
    uint32_t first;
    return sp_word(image, image->body, &first) && (first & 0xc1f80000u) != 0x81e00000u;
}
/* Whether an operation names a register: %o7 changes before the delay slot of a call. */
static bool sp_names(const xdc_risc_instruction *d, unsigned slot)
{
    for (unsigned i = 0; i < d->count; i++)
        if (d->op[i].rd == slot || d->op[i].rs == slot || d->op[i].rt == slot || d->op[i].ru == slot) return true;
    return false;
}
/* Whether control may reach `at` other than from the instruction before it,
 * which is not in a delay slot: only within the body decompiled is that known. */
static bool sp_entered(const xdc_risc_image *image, uint64_t at)
{
    uint32_t w;
    if (!image->body_size || at - image->body >= image->body_size || at - image->body < 4) return true;
    for (uint64_t from = image->body; from - image->body < image->body_size; from += 4) {
        if (!sp_word(image, from, &w)) return true;
        const unsigned op = w >> 30, op2 = w >> 22 & 7;
        const bool branch = (op == 0 && (op2 == 1 || op2 == 2 || op2 == 3 || op2 == 5 || op2 == 6)) || op == 1, through = op == 2 && (w >> 19 & 63) == 56;
        uint64_t to = from + (uint64_t)(sp_signed(w, op == 1 ? 30 : op2 == 2 || op2 == 6 ? 22 : 19) * 4);
        if (op == 0 && op2 == 3) to = from + (uint64_t)(sp_signed((w >> 20 & 3) << 14 | (w & 0x3fff), 16) * 4);
        if (branch && to == at) return true;
        if ((branch || through) && from + 8 == at) return true; /* The one before is in a delay slot. */
        if (through && w != 0x81c7e008u && w != 0x81c3e008u && (w >> 25 & 31) != 15) return true; /* A jump through a register may come here. */
    }
    return false;
}
/* The 32-bit divisions take the high word of the dividend from %y, which is
 * written just before: zero, or the sign of the low word, computed by the
 * instruction before that. With that the quotient is the one of the two low
 * words. */
static bool sp_divide(const xdc_risc_image *image, uint64_t address, uint32_t w, xdc_risc_instruction *d, bool leaf)
{
    uint32_t before, divide;
    const bool sign = w != 0x81800000u && w != 0x81802000u;
    const unsigned t = w & 31;
    xdc_rop *p;
    if (!sp_word(image, address + 4, &divide) || (divide & 0xc1f80000u) != (sign ? 0x80780000u : 0x80700000u)) return false;
    const unsigned rd = divide >> 25 & 31, rs1 = divide >> 14 & 31;
    if (!(divide >> 13 & 1) && ((divide >> 5 & 0xff) || sp_stack(divide & 31))) return false;
    if (sp_stack(rd) || sp_stack(rs1) || !rd) return false;
    if (sign) { /* wr %g0, t, %y after sra a, 31, t */
        if ((w & ~UINT32_C(31)) != 0x81800000u || !t || sp_stack(t) || t == rs1 || !sp_word(image, address - 4, &before)) return false;
        if (before != (0x8138201fu | t << 25 | rs1 << 14) || sp_entered(image, address)) return false;
    }
    d->size = 8;
    if (divide >> 13 & 1) p = sp_immediate(d, XDC_ROP_ALU, sign ? XDC_IR_SDIV : XDC_IR_UDIV, 32, sp_general(leaf, rd), sp_general(leaf, rs1), sp_signed(divide & 0x1fff, 13));
    else p = sp_add(d, XDC_ROP_ALU, sign ? XDC_IR_SDIV : XDC_IR_UDIV, 32, sp_general(leaf, rd), sp_general(leaf, rs1), sp_general(leaf, divide & 31));
    if (sign) {
        p->ru = sp_general(leaf, t); /* It went into %y: the walks over a body see it read. */
        if (p->ru == SP_BAD) d->refused = true;
    } else {
        p = sp_immediate(d, XDC_ROP_FIELD, 0, 64, sp_general(leaf, rd), sp_general(leaf, rd), 0);
        p->bytes = 32;
    }
    return true;
}
bool xdc_sparc_decode(const xdc_risc_image *image, uint64_t address, xdc_risc_instruction *d)
{
    uint32_t w, next, before;
    memset(d, 0, sizeof(*d));
    d->address = address;
    d->size = 4;
    d->rs = d->rt = XDC_ROP_ZERO;
    if (address & 3 || !sp_word(image, address, &w)) return false;
    const unsigned op = w >> 30, op2 = w >> 22 & 7, op3 = w >> 19 & 63, rd = w >> 25 & 31, rs1 = w >> 14 & 31;
    const bool annul = w >> 29 & 1;
    const bool leaf = xdc_sparc_leaf(image);
    bool way_out = false;
    if (op == 0 && (op2 == 1 || op2 == 2 || op2 == 5 || op2 == 6)) { /* BPcc, Bicc, FBPfcc, FBfcc */
        const bool real = op2 >= 5, wide = op2 == 1 || op2 == 5;
        const unsigned cond = w >> 25 & 15, cc = wide ? w >> 20 & 3 : 0;
        uint8_t bit = 0;
        bool set = false;
        d->target = address + (uint64_t)(sp_signed(w, wide ? 19 : 22) * 4);
        if (cond == 8) {
            d->end = XDC_END_JUMP;
            if (annul) return true; /* The delay slot is not executed. */
        } else if (annul || (real ? !sp_real_condition(cond, cc, &bit, &set) : (cc != 0 && cc != 2) || !sp_condition(cond, cc == 2, &bit, &set))) {
            d->refused = true;
            return true;
        } else {
            d->end = XDC_END_BRANCH;
            d->ir = (uint8_t)(set ? XDC_IR_NE : XDC_IR_EQ);
            d->rs = bit;
        }
    } else if (op == 0 && op2 == 3) { /* BPr */
        const unsigned rcond = w >> 25 & 7;
        const uint8_t x = sp_general(leaf, rs1);
        d->target = address + (uint64_t)(sp_signed((w >> 20 & 3) << 14 | (w & 0x3fff), 16) * 4);
        if (annul || (w >> 28 & 1) || !(rcond & 3) || x == SP_BAD || sp_stack(rs1)) {
            d->refused = true;
            return true;
        }
        d->end = XDC_END_BRANCH;
        d->ir = (uint8_t)(rcond == 1 ? XDC_IR_EQ : rcond == 5 ? XDC_IR_NE : rcond == 2 || rcond == 7 ? XDC_IR_SLE : XDC_IR_SLT);
        d->rs = rcond == 6 || rcond == 7 ? XDC_ROP_ZERO : x; /* Above zero, not below: zero against it. */
        d->rt = rcond == 6 || rcond == 7 ? x : XDC_ROP_ZERO;
    } else if (op == 1 && !leaf) { /* CALL; with RESTORE in its delay slot the callee returns for this function */
        d->target = address + (uint64_t)(sp_signed(w, 30) * 4);
        d->end = XDC_END_CALL;
        if (!sp_word(image, address + 4, &next)) return false;
        if (next >> 30 == 2 && (next >> 19 & 63) == 61) d->end = XDC_END_JUMP, way_out = true;
    } else if (op == 1 && sp_word(image, address + 4, &next) && next == 0x9e100001u && sp_word(image, address - 4, &before) && before == 0x8210000fu && !sp_entered(image, address)) {
        /* Without a window: mov %o7, %g1; call; mov %g1, %o7. The callee returns for this function. */
        d->target = address + (uint64_t)(sp_signed(w, 30) * 4);
        d->end = XDC_END_JUMP;
        d->delayed = true;
        d->size = 8;
        return true;
    } else if (op == 2 && op3 == 56 && !leaf && rd == 15 && !sp_stack(rs1) && sp_general(leaf, rs1) != SP_BAD && rs1 != 15 && (w & 0x3fff) == ((w >> 13 & 1) ? 0x2000u : 0u)) {
        d->end = XDC_END_CALL_REG; /* A call through a register. */
        d->rs = sp_general(leaf, rs1);
    } else if (op == 2 && op3 == 56) { /* JMPL */
        if (w == (leaf ? 0x81c3e008u : 0x81c7e008u)) d->end = XDC_END_RETURN, way_out = !leaf;
        else if (!rd && !sp_stack(rs1) && sp_general(leaf, rs1) != SP_BAD && rs1 != 31 && rs1 != 15 && (w & 0x3fff) == ((w >> 13 & 1) ? 0x2000u : 0u)) {
            d->end = XDC_END_JUMP_REG;
            d->rs = sp_general(leaf, rs1);
            /* A tail JMPL leaves the window in its delay slot, just like
             * a direct tail CALL. Ordinary switch jumps keep the window. */
            way_out = !leaf && sp_word(image, address + 4, &next) && next >> 30 == 2 && (next >> 19 & 63) == 61;
        } else {
            d->refused = true;
            return true;
        }
    } else if (op == 2 && op3 == 60) { /* SAVE: the entry's only */
        /* Of another function when outside the body: a callee's. */
        if (leaf || (address != image->body && address - image->body < image->body_size) || (w & 0xfffff000u) != 0x9de3b000u) d->refused = true;
        sp_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, 64, SP_FRAME, XDC_A64_SP, 0);
        sp_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, 64, XDC_A64_SP, XDC_A64_SP, sp_signed(w & 0x1fff, 13));
        return true;
    } else {
        if ((w & 0xc1ffffffu) == 0x81414000u && !sp_stack(rd) && sp_general(leaf, rd) != SP_BAD) { /* rd %pc, rd */
            if (rd) sp_immediate(d, XDC_ROP_SET, 0, 64, sp_general(leaf, rd), XDC_ROP_ZERO, (int64_t)address);
            return true;
        }
        if (op == 2 && op3 == 48 && sp_divide(image, address, w, d, leaf)) return true;
        d->count = 0;
        d->refused = !sp_plain(d, w, leaf, sp_word(image, address + 4, &next) ? next : 0);
        return true;
    }
    d->delayed = true;
    d->size = 8;
    if (!sp_word(image, address + 4, &next)) return false;
    if (way_out) { /* RESTORE: what it adds goes to the caller's %o, this function's %i */
        const unsigned to = next >> 25 & 31, a = next >> 14 & 31;
        const bool i = next >> 13 & 1;
        if (next >> 30 != 2 || (next >> 19 & 63) != 61 || (to && (to < 8 || to > 13)) || sp_stack(a) || (!i && (sp_stack(next & 31) || (next >> 5 & 0xff)))) {
            d->refused = true;
            return true;
        }
        if (to && i) sp_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, 64, to - 8, sp_general(leaf, a), sp_signed(next & 0x1fff, 13));
        else if (to) sp_add(d, XDC_ROP_ALU, XDC_IR_ADD, 64, to - 8, sp_general(leaf, a), sp_general(leaf, next & 31));
        sp_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, 64, XDC_A64_SP, SP_FRAME, 0);
        return true;
    }
    if (!sp_plain(d, next, leaf, 0)) d->refused = true;
    if ((d->end == XDC_END_CALL || d->end == XDC_END_CALL_REG) && sp_names(d, 25)) d->refused = true;
    return true;
}
