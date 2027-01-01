/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_risc.h"
#include <string.h>

/* PowerPC, 32 and 64 bits, either byte order: the System V convention of the
 * 32-bit processors and ELFv2. The condition register is thirty-two one-bit
 * registers, the carry of XER one more; the link and the count register are
 * general slots. Vector and VSX instructions are not described.
 *
 * Some pairs of instructions are one unit of eight bytes: what the first one
 * leaves cannot be said in the graph, what both do can. */

enum { PPC_CTR = 11, PPC_TOC = 12, PPC_LR = 30, PPC_NONE = 100 };

/* r3..r10 are slots 0..7, r11 8, r12 9, r0 10; r15 28, r16..r30 13..27, r31
 * the frame pointer. r13 and r14 have no slot: r13 is the system's, r14 the
 * last register a compiler takes. */
static uint8_t ppc_general(unsigned r)
{
    static const uint8_t slot[32] = {10, XDC_A64_SP, PPC_TOC, 0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  PPC_NONE, PPC_NONE, 28,
                                     13, 14,         15,      16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,       27,       29};
    return slot[r & 31];
}
/* f1..f13 are 0..12, f0 13, the kept f31..f14 14..31: the first ones a compiler takes fit the masks of 64 variables. */
static uint8_t ppc_floating(unsigned f)
{
    f &= 31;
    return (uint8_t)(32 + (f == 0 ? 13 : f < 14 ? f - 1 : 45 - f));
}
static xdc_rop *ppc_add(xdc_risc_instruction *d, unsigned kind, unsigned ir, unsigned bits, unsigned rd, unsigned rs, unsigned rt)
{
    xdc_rop *p = d->op + (d->count < 4 ? d->count : 3);
    if (d->count < 4) d->count++;
    else d->refused = true; /* More than an instruction holds. */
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
static xdc_rop *ppc_immediate(xdc_risc_instruction *d, unsigned kind, unsigned ir, unsigned bits, unsigned rd, unsigned rs, int64_t value)
{
    xdc_rop *p = ppc_add(d, kind, ir, bits, rd, rs, XDC_ROP_ZERO);
    p->constant = true;
    p->imm = value;
    return p;
}
static void ppc_copy(xdc_risc_instruction *d, unsigned bits, unsigned rd, unsigned rs)
{
    ppc_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, bits, rd, rs, 0);
}
/* A record form: CR0 from the result against zero. */
static void ppc_record(xdc_risc_instruction *d, unsigned bits, unsigned rd)
{
    ppc_immediate(d, XDC_ROP_RELATE, 0, bits, XDC_ROP_FIELD0, rd, 0)->sign = true;
}
static uint64_t ppc_mask(unsigned bits, unsigned from, unsigned to)
{
    const uint64_t full = bits == 64 ? UINT64_MAX : UINT32_MAX, high = full >> from, low = full << (bits - 1 - to) & full;
    return from <= to ? high & low : high | low;
}
static bool ppc_word(const xdc_risc_image *image, uint64_t address, uint32_t *w)
{
    return xdc_risc_word(image, address, 4, w);
}
/* ELFv2: the two instructions at a function's global entry, which find the
 * table of contents from the function's own address in r12. */
static bool ppc_entry(const xdc_risc_image *image, uint64_t address)
{
    uint32_t w, next;
    if (image->bits != 64 || !image->has_global || !ppc_word(image, address, &w) || !ppc_word(image, address + 4, &next)) return false;
    if ((w & 0xffff0000u) != 0x3c4c0000u || (next & 0xffff0000u) != 0x38420000u) return false;
    return address + (uint64_t)((int64_t)(int16_t)w * 65536) + (uint64_t)(int64_t)(int16_t)next == image->global;
}
/* A place that only returns: a conditional return is a branch there. */
static bool ppc_return(const xdc_risc_image *image, uint64_t address, uint64_t *found)
{
    const bool own = address - image->body < image->body_size;
    const uint64_t first = own ? image->body : address, last = own ? image->body + image->body_size : address + 4096;
    uint32_t w;
    bool any = false;
    for (uint64_t at = first; at < last && ppc_word(image, at, &w); at += 4) {
        if (w != 0x4e800020u) continue;
        *found = at;
        any = true;
        if (at > address) break;
    }
    return any;
}
static void ppc_branch(xdc_risc_instruction *d, unsigned ir, unsigned rs)
{
    d->end = XDC_END_BRANCH;
    d->ir = (uint8_t)ir;
    d->rs = (uint8_t)rs;
    d->rt = XDC_ROP_ZERO;
}
/* A branch by BO and BI: always, on one condition bit, or on the count. */
static bool ppc_conditional(xdc_risc_instruction *d, unsigned bo, unsigned bi, unsigned whole)
{
    if ((bo & 0x14) == 0x14) d->end = XDC_END_JUMP;
    else if ((bo & 0x14) == 0x04) ppc_branch(d, bo & 8 ? XDC_IR_NE : XDC_IR_EQ, XDC_ROP_FIELD0 + bi);
    else if ((bo & 0x14) == 0x10) {
        ppc_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, whole, PPC_CTR, PPC_CTR, -1);
        ppc_branch(d, bo & 2 ? XDC_IR_EQ : XDC_IR_NE, PPC_CTR);
    } else return false;
    return true;
}
static xdc_rop *ppc_memory(xdc_risc_instruction *d, bool store, unsigned reg, unsigned ra, unsigned index, int64_t offset, unsigned bytes)
{
    const uint8_t base = ra ? ppc_general(ra) : XDC_ROP_ZERO;
    xdc_rop *p = store ? ppc_add(d, XDC_ROP_STORE, 0, 32, XDC_ROP_ZERO, base, reg) : ppc_add(d, XDC_ROP_LOAD, 0, 32, reg, base, XDC_ROP_ZERO);
    if (index != XDC_ROP_ZERO) {
        if (base == XDC_ROP_ZERO) p->rs = (uint8_t)index;
        else p->ru = (uint8_t)index;
    }
    p->bytes = (uint8_t)bytes;
    p->imm = offset;
    return p;
}
/* The base of an update form becomes the address. */
static bool ppc_update(xdc_risc_instruction *d, unsigned whole, unsigned ra, unsigned index, int64_t offset, unsigned loaded)
{
    const uint8_t base = ppc_general(ra);
    if (!ra || base == loaded) return false;
    if (index != XDC_ROP_ZERO && index == loaded && d->count && !d->refused) { /* The load would destroy the index: the address first. */
        xdc_rop load = d->op[--d->count];
        ppc_add(d, XDC_ROP_ALU, XDC_IR_ADD, whole, base, base, index);
        load.rs = base;
        load.ru = XDC_ROP_ZERO;
        load.imm = 0;
        *ppc_add(d, load.kind, 0, 32, 0, 0, 0) = load;
        return true;
    }
    if (index != XDC_ROP_ZERO) ppc_add(d, XDC_ROP_ALU, XDC_IR_ADD, whole, base, base, index);
    else ppc_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, whole, base, base, offset);
    return true;
}
static bool ppc_float(xdc_risc_instruction *d, uint32_t w, bool single)
{
    const unsigned frt = ppc_floating(w >> 21), fra = ppc_floating(w >> 16), frb = ppc_floating(w >> 11), frc = ppc_floating(w >> 6), low = w >> 1 & 31, all = w >> 1 & 1023;
    xdc_rop *p;
    if (w & 1) return false; /* CR1 from the status. */
    if (all == 22 && !(w >> 16 & 31)) { /* fsqrt, fsqrts */
        ppc_add(d, XDC_ROP_SQRT, 0, single ? 32 : 64, frt, frb, XDC_ROP_ZERO);
        return true;
    }
    if (low >= 18 && low != 22 && low != 23 && low != 24 && low != 26 && low != 27) {
        static const uint8_t plain[32] = {[18] = XDC_IR_FP_DIV, [20] = XDC_IR_FP_SUB, [21] = XDC_IR_FP_ADD, [25] = XDC_IR_FP_MUL};
        if (low == 19) return false;
        if (low < 28) {
            if (low == 25 ? (w >> 11 & 31) != 0 : (w >> 6 & 31) != 0) return false;
            ppc_add(d, single ? XDC_ROP_SINGLE : XDC_ROP_FLOAT, plain[low], single ? 32 : 64, frt, fra, low == 25 ? frc : frb);
            return true;
        }
        /* A * C - B, A * C + B, and both negated. */
        p = ppc_add(d, single ? XDC_ROP_SINGLE : XDC_ROP_FUSED, XDC_IR_FP_FUSED, single ? 32 : 64, frt, fra, frc);
        p->ru = (uint8_t)frb;
        p->sign2 = low == 28 || low == 30;
        if (low >= 30) ppc_add(d, XDC_ROP_SIGN, 0, 64, frt, frt, frt)->sign = true;
        return true;
    }
    if (single) {
        if ((all != 846 && all != 974) || (w >> 16 & 31)) return false;
        p = ppc_add(d, XDC_ROP_SINGLE, all == 846 ? XDC_IR_FP_I_TO_F : XDC_IR_FP_U_TO_F, 32, frt, frb, XDC_ROP_ZERO);
        p->bytes = 8;
        return true;
    }
    switch (all) {
        case 0:
        case 32: /* fcmpu, fcmpo */
            if (w >> 21 & 3) return false;
            ppc_add(d, XDC_ROP_RELATE, 0, 64, XDC_ROP_FIELD0 + (w >> 23 & 7) * 4, fra, frb)->sign2 = all == 0;
            return true;
        case 12: /* frsp */
            if (w >> 16 & 31) return false;
            ppc_add(d, XDC_ROP_RESIZE, 0, 32, frt, frb, XDC_ROP_ZERO);
            return true;
        case 15:
        case 815:
        case 143: /* fctiwz, fctidz, fctiwuz */
            if (w >> 16 & 31) return false;
            if (all == 143) return false; /* Below zero it gives zero, which no conversion of C does. */
            p = ppc_add(d, XDC_ROP_TO_INT, 0, 64, frt, frb, XDC_ROP_ZERO);
            p->bytes = all == 815 ? 8 : 4;
            p->sign = true;
            return true;
        case 846:
        case 974: /* fcfid, fcfidu */
            if (w >> 16 & 31) return false;
            p = ppc_add(d, XDC_ROP_TO_FLOAT, 0, 64, frt, frb, XDC_ROP_ZERO);
            p->bytes = 8;
            p->sign = all == 846;
            return true;
        case 40:
        case 72:
        case 136:
        case 264: /* fneg, fmr, fnabs, fabs */
            if (w >> 16 & 31) return false;
            p = ppc_add(d, XDC_ROP_SIGN, 0, 64, frt, frb, frb);
            p->sign = all == 40;
            p->sign2 = all == 264 || all == 136;
            if (all == 136) ppc_add(d, XDC_ROP_SIGN, 0, 64, frt, frt, frt)->sign = true;
            return true;
        case 8: /* fcpsgn: B with the sign of A */
            ppc_add(d, XDC_ROP_SIGN, 0, 64, frt, frb, fra);
            return true;
        default: return false;
    }
}
/* Opcode 60: the scalar instructions of VSX on its first thirty-two
 * registers, which are the floating ones. Nothing of vectors. */
static bool ppc_vsx(const xdc_risc_image *image, xdc_risc_instruction *d, uint32_t w)
{
    const unsigned code = w >> 3 & 255, one = w >> 2 & 511;
    const uint8_t xt = ppc_floating(w >> 21), xa = ppc_floating(w >> 16), xb = ppc_floating(w >> 11);
    xdc_rop *p;
    if (image->bits != 64 || (w & 3)) return false; /* A register of the upper thirty-two. */
    if (!(w & 4)) { /* Two sources. */
        static const uint8_t plain[4] = {XDC_IR_FP_ADD, XDC_IR_FP_SUB, XDC_IR_FP_MUL, XDC_IR_FP_DIV};
        switch (code) {
            case 0:
            case 8:
            case 16:
            case 24: ppc_add(d, XDC_ROP_SINGLE, plain[code >> 3], 32, xt, xa, xb); return true;
            case 32:
            case 40:
            case 48:
            case 56: ppc_add(d, XDC_ROP_FLOAT, plain[code >> 3 & 3], 64, xt, xa, xb); return true;
            case 1:
            case 9:
            case 17:
            case 25:
            case 129:
            case 137:
            case 145:
            case 153:
            case 33:
            case 41:
            case 49:
            case 57:
            case 161:
            case 169:
            case 177:
            case 185: { /* T = A * B +- T, or A * T +- B; and those negated */
                const bool single = !(code & 32), second = code & 8;
                p = ppc_add(d, single ? XDC_ROP_SINGLE : XDC_ROP_FUSED, XDC_IR_FP_FUSED, single ? 32 : 64, xt, xa, second ? xt : xb);
                p->ru = second ? xb : xt;
                p->sign2 = (code & 16) != 0;
                if (code & 128) ppc_add(d, XDC_ROP_SIGN, 0, 64, xt, xt, xt)->sign = true;
                return true;
            }
            case 35:
            case 43: /* xscmpudp, xscmpodp */
                if (w >> 21 & 3) return false;
                ppc_add(d, XDC_ROP_RELATE, 0, 64, XDC_ROP_FIELD0 + (w >> 23 & 7) * 4, xa, xb)->sign2 = code == 35;
                return true;
            case 154: /* xxlxor of a register with itself: zero */
                if (xa != xb) return false;
                ppc_immediate(d, XDC_ROP_SET, 0, 64, xt, XDC_ROP_ZERO, 0);
                return true;
            case 146: /* xxlor of a register with itself: a copy */
                if (xa != xb) return false;
                ppc_add(d, XDC_ROP_SIGN, 0, 64, xt, xa, xa);
                return true;
            case 176: /* xscpsgndp: B with the sign of A */
                ppc_add(d, XDC_ROP_SIGN, 0, 64, xt, xb, xa);
                return true;
            default: break; /* One source: a longer code. */
        }
    }
    if (w >> 16 & 31) return false;
    switch (one) {
        case 11:
        case 75: /* xssqrtsp, xssqrtdp */
            ppc_add(d, XDC_ROP_SQRT, 0, one == 11 ? 32 : 64, xt, xb, XDC_ROP_ZERO);
            return true;
        case 377:
        case 345:
        case 361: /* xsnegdp, xsabsdp, xsnabsdp */
            p = ppc_add(d, XDC_ROP_SIGN, 0, 64, xt, xb, xb);
            p->sign = one == 377;
            p->sign2 = one != 377;
            if (one == 361) ppc_add(d, XDC_ROP_SIGN, 0, 64, xt, xt, xt)->sign = true;
            return true;
        case 267: /* xscvdpspn packs the bits of a scalar single. */
            ppc_add(d, XDC_ROP_PACK_SINGLE, 0, 32, xt, xb, XDC_ROP_ZERO);
            return true;
        case 72:
        case 328: /* xscvdpuxws, xscvdpuxds */
        case 88:
        case 344: /* xscvdpsxws, xscvdpsxds */
            p = ppc_add(d, XDC_ROP_TO_INT, 0, 64, xt, xb, XDC_ROP_ZERO);
            p->bytes = one & 256 ? 8 : 4;
            p->sign = (one & 16) != 0;
            p->sign2 = !p->sign; /* Saturate unsigned VSX conversions. */
            return true;
        case 376:
        case 360: /* xscvsxddp, xscvuxddp */
            p = ppc_add(d, XDC_ROP_TO_FLOAT, 0, 64, xt, xb, XDC_ROP_ZERO);
            p->bytes = 8;
            p->sign = one == 376;
            return true;
        case 312:
        case 296: /* xscvsxdsp, xscvuxdsp */
            p = ppc_add(d, XDC_ROP_SINGLE, one == 312 ? XDC_IR_FP_I_TO_F : XDC_IR_FP_U_TO_F, 32, xt, xb, XDC_ROP_ZERO);
            p->bytes = 8;
            return true;
        case 281: /* xsrsp */
            ppc_add(d, XDC_ROP_RESIZE, 0, 32, xt, xb, XDC_ROP_ZERO);
            return true;
        default: return false;
    }
}
/* Opcode 31. */
static bool ppc_extended(const xdc_risc_image *image, xdc_risc_instruction *d, uint32_t w)
{
    const unsigned whole = image->bits, t = w >> 21 & 31, a = w >> 16 & 31, b = w >> 11 & 31, all = w >> 1 & 1023, part = w >> 1 & 511;
    const uint8_t xt = ppc_general(t), xa = ppc_general(a), xb = ppc_general(b);
    const bool record = w & 1;
    xdc_rop *p;
    if (w == 0x7fe00008u) { /* trap */
        d->end = XDC_END_TRAP;
        return true;
    }
    if ((w >> 1 & 31) == 15) { /* isel */
        if (record) return false;
        p = ppc_add(d, XDC_ROP_CHOOSE, XDC_IR_NE, whole, xt, a ? xa : XDC_ROP_ZERO, XDC_ROP_FIELD0 + (w >> 6 & 31));
        p->ru = xb;
        return true;
    }
    /* Sums and products, which have an overflow form that is not described. */
    switch (part) {
        case 266:
        case 40:
        case 104:
        case 235:
        case 233:
        case 75:
        case 11:
        case 73:
        case 9:
        case 491:
        case 459:
        case 489:
        case 457:
        case 10:
        case 8:
        case 138:
        case 136:
        case 202:
        case 200:
        case 234:
        case 232: {
            const bool high = part == 75 || part == 11 || part == 73 || part == 9, wide = part == 233 || part == 73 || part == 9 || part == 489 || part == 457;
            const bool word = part == 235 || part == 75 || part == 11 || part == 491 || part == 459;
            if ((w >> 10 & 1) || (wide && whole != 64)) return false;
            if ((part == 104 || part == 202 || part == 200 || part == 234 || part == 232) && b) return false;
            if (record && word && whole == 64) return false; /* Compares bits that are not defined. */
            switch (part) {
                case 266: ppc_add(d, XDC_ROP_ALU, XDC_IR_ADD, whole, xt, xa, xb); break;
                case 40: ppc_add(d, XDC_ROP_ALU, XDC_IR_SUB, whole, xt, xb, xa); break;
                case 104: ppc_add(d, XDC_ROP_ALU, XDC_IR_SUB, whole, xt, XDC_ROP_ZERO, xa); break;
                case 235:
                    if (whole == 64) ppc_add(d, XDC_ROP_PRODUCT, 0, 32, xt, xa, xb)->sign = true;
                    else ppc_add(d, XDC_ROP_ALU, XDC_IR_MUL, 32, xt, xa, xb);
                    break;
                case 233: ppc_add(d, XDC_ROP_ALU, XDC_IR_MUL, 64, xt, xa, xb); break;
                case 491:
                case 459:
                case 489:
                case 457: ppc_add(d, XDC_ROP_ALU, part == 491 || part == 489 ? XDC_IR_SDIV : XDC_IR_UDIV, wide ? 64 : 32, xt, xa, xb); break;
                case 10: ppc_add(d, XDC_ROP_SUM, 0, whole, xt, xa, xb); break;
                case 8:
                    p = ppc_add(d, XDC_ROP_SUM, 0, whole, xt, xa, xb);
                    p->sign = true;
                    p->bytes = 1;
                    break;
                case 138:
                case 136:
                    p = ppc_add(d, XDC_ROP_SUM, 0, whole, xt, xa, xb);
                    p->sign = part == 136;
                    p->bytes = 2;
                    break;
                default:
                    if (high) {
                        p = ppc_add(d, XDC_ROP_HIGH, 0, wide ? 64 : 32, xt, xa, xb);
                        p->sign = p->sign2 = part == 75 || part == 73;
                        break;
                    }
                    p = ppc_immediate(d, XDC_ROP_SUM, 0, whole, xt, xa, part == 234 || part == 232 ? -1 : 0);
                    p->sign = part == 200 || part == 232;
                    p->bytes = 2;
                    break;
            }
            if (record) ppc_record(d, whole, xt);
            return true;
        }
        default: break;
    }
    switch (all) {
        case 0:
        case 32: /* cmp, cmpl */
            if (record || (t & 2) || ((t & 1) && whole != 64)) return false;
            ppc_add(d, XDC_ROP_RELATE, 0, t & 1 ? 64 : 32, XDC_ROP_FIELD0 + (t >> 2) * 4, xa, xb)->sign = all == 0;
            return true;
        case 28:
        case 444:
        case 316:
            if (all == 444 && t == b) ppc_copy(d, whole, xa, xt); /* mr */
            else ppc_add(d, XDC_ROP_ALU, all == 28 ? XDC_IR_AND : all == 444 ? XDC_IR_OR : XDC_IR_XOR, whole, xa, xt, xb);
            break;
        case 476:
        case 124:
        case 284:
        case 60:
        case 412: /* nand, nor, eqv, andc, orc */
            if (all == 124 && t == b) {
                ppc_immediate(d, XDC_ROP_ALU, XDC_IR_XOR, whole, xa, xt, -1);
                break;
            }
            p = ppc_add(d, XDC_ROP_LOGIC, all == 476 || all == 60 ? XDC_IR_AND : all == 284 ? XDC_IR_XOR : XDC_IR_OR, whole, xa, xt, xb);
            p->sign = all == 476 || all == 124 || all == 284;
            p->sign2 = all == 60 || all == 412;
            break;
        case 24:
        case 536:
        case 792:
        case 27:
        case 539:
        case 794: /* slw, srw, sraw, sld, srd, srad */
            if (all != 24 && all != 536 && all != 792 && whole != 64) return false;
            ppc_add(d, XDC_ROP_SHIFT, all == 24 || all == 27 ? XDC_IR_SHL : all == 536 || all == 539 ? XDC_IR_LSHR : XDC_IR_ASHR, all == 24 || all == 536 || all == 792 ? 32 : 64, xa, xt, xb);
            if (record && whole == 64 && (all == 24 || all == 536 || all == 792)) return false;
            break;
        case 824: /* srawi */
            ppc_immediate(d, XDC_ROP_SHIFT, XDC_IR_ASHR, 32, xa, xt, b);
            break;
        case 826:
        case 827: /* sradi */
            if (whole != 64) return false;
            ppc_immediate(d, XDC_ROP_SHIFT, XDC_IR_ASHR, 64, xa, xt, b | (w >> 1 & 1) << 5);
            break;
        case 26:
        case 58: { /* cntlzw, cntlzd */
            const bool wide = all == 58;
            if (b || record || (wide && whole != 64)) return false;
            ppc_add(d, XDC_ROP_COUNT, XDC_IR_CLZ, wide ? 64 : 32, xa, xt, XDC_ROP_ZERO)->sign = true; /* Whether it is the whole width may be asked. */
            return true;
        }
        case 378:
        case 506:
        case 122: /* popcntw, popcntd, popcntb */
            if (b || record || (all == 506 && whole != 64)) return false;
            ppc_add(d, XDC_ROP_COUNT, XDC_IR_POPCOUNT, all == 122 ? 8 : all == 378 ? 32 : 64, xa, xt, XDC_ROP_ZERO);
            return true;
        case 538:
        case 570: /* cnttzw, cnttzd */
            if (b || record) return false;
            ppc_add(d, XDC_ROP_UNKNOWN, 0, whole, xa, xt, XDC_ROP_ZERO);
            return true;
        case 954:
        case 922:
        case 986: /* extsb, extsh, extsw */
            if (b || (all == 986 && whole != 64)) return false;
            p = ppc_immediate(d, XDC_ROP_FIELD, 0, whole, xa, xt, 0);
            p->bytes = all == 954 ? 8 : all == 922 ? 16 : 32;
            p->sign = true;
            break;
        case 19: { /* mfcr, mfocrf: with the rotation after it, one condition bit */
            const bool one = w >> 20 & 1;
            const unsigned fields = w >> 12 & 255;
            if (record || (one ? (w & 0x800u) != 0 || !fields || (fields & (fields - 1)) : (w & 0x000ff800u) != 0)) return false;
            ppc_immediate(d, XDC_ROP_READ_CR, 0, whole, xt, XDC_ROP_ZERO, one ? fields : 255);
            return true;
        }
        case 144: { /* mtcrf, mtocrf */
            const unsigned fields = w >> 12 & 255;
            unsigned field = 0;
            if (record || (w & 0x800u) || !fields || (fields & (fields - 1))) return false;
            while (!(fields << field & 0x80u)) field++;
            ppc_immediate(d, XDC_ROP_WRITE_CR, 0, whole, XDC_ROP_FIELD0 + field * 4, xt, field)->sign = field == 0; /* CR0 integer spill: SO is not modelled. */
            return true;
        }
        case 51:
        case 115:
        case 179:
        case 211:
        case 243: /* mfvsrd, mfvsrwz, mtvsrd, mtvsrwa, mtvsrwz: the bits between the files */
            if (b || record || whole != 64) return false;
            p = all < 179 ? ppc_add(d, XDC_ROP_MOVE, 0, all == 51 ? 64 : 32, xa, ppc_floating(t), XDC_ROP_ZERO) : ppc_add(d, XDC_ROP_MOVE, 0, all == 179 ? 64 : 32, ppc_floating(t), xa, XDC_ROP_ZERO);
            p->sign = all == 211;
            return true;
        case 339:
        case 467: { /* mfspr, mtspr */
            const unsigned spr = (w >> 16 & 31) | (w >> 11 & 31) << 5;
            if (record || (spr != 8 && spr != 9)) return false;
            if (all == 339) ppc_copy(d, whole, xt, spr == 8 ? PPC_LR : PPC_CTR);
            else ppc_copy(d, whole, spr == 8 ? PPC_LR : PPC_CTR, xt);
            return true;
        }
        default: {
            /* Memory at the sum of two registers. */
            static const struct {
                uint16_t code;
                uint8_t bytes, how; /* 1 store, 2 sign, 4 update, 8 floating, 16 reversed, 32 the low word of a floating register, 64 64 bits only */
            } indexed[] = {{23, 4, 0},   {55, 4, 4},   {87, 1, 0},   {119, 1, 4},  {279, 2, 0},   {311, 2, 4},   {343, 2, 2},    {375, 2, 6},   {341, 4, 66},   {373, 4, 70},  {21, 8, 64},
                           {53, 8, 68},  {151, 4, 1},  {183, 4, 5},  {215, 1, 1},  {247, 1, 5},   {407, 2, 1},   {439, 2, 5},    {149, 8, 65},  {181, 8, 69},   {534, 4, 16},  {790, 2, 16},
                           {532, 8, 80}, {662, 4, 17}, {918, 2, 17}, {660, 8, 81}, {535, 4, 8},   {567, 4, 12},  {599, 8, 8},    {631, 8, 12},  {663, 4, 9},    {695, 4, 13},  {727, 8, 9},
                           {759, 8, 13}, {983, 4, 41}, {855, 4, 42}, {887, 4, 40},
                           {588, 8, 72}, {716, 8, 73}, {524, 4, 72}, {652, 4, 73}, {76, 4, 106}, {12, 4, 104}, {140, 4, 105}}; /* The same of VSX, on the floating registers. */
            unsigned i = 0;
            while (i < sizeof(indexed) / sizeof(*indexed) && indexed[i].code != all) i++;
            if (i == sizeof(indexed) / sizeof(*indexed) || record) return false;
            const unsigned how = indexed[i].how, reg = how & 8 ? ppc_floating(t) : xt;
            if ((how & 64) && whole != 64) return false;
            if (how & 16) {
                if (how & 1) {
                    p = ppc_add(d, XDC_ROP_STORE_REVERSED, 0, whole, XDC_ROP_ZERO, a ? xa : xb, xt);
                    if (a) p->ru = xb;
                    p->bytes = indexed[i].bytes;
                } else {
                    ppc_memory(d, false, xt, a, xb, 0, indexed[i].bytes);
                    ppc_add(d, XDC_ROP_REVERSE, 0, whole, xt, xt, XDC_ROP_ZERO)->bytes = indexed[i].bytes;
                }
                return true;
            }
            p = ppc_memory(d, how & 1, reg, a, xb, 0, indexed[i].bytes);
            p->sign = (how & 2) != 0;
            if (how & 32) { /* The integer in a floating register, as it is. */
                if (how & 1) p->sign = true;
                else p->constant = true;
            }
            return !(how & 4) || ppc_update(d, whole, a, xb, 0, how & 9 ? XDC_ROP_ZERO : xt);
        }
    }
    if (record) ppc_record(d, whole, xa);
    return true;
}
static bool ppc_decode(const xdc_risc_image *image, uint64_t address, xdc_risc_instruction *d, bool deep);
/* Whether a branch of the body lands after `from`, up to `to`: the
 * instructions between are then not one run. */
static bool ppc_entered(const xdc_risc_image *image, uint64_t from, uint64_t to)
{
    if (from - image->body >= image->body_size || to - image->body >= image->body_size) return true;
    for (uint64_t at = image->body; at - image->body < image->body_size; at += 4) {
        uint32_t w;
        uint64_t target;
        if (!ppc_word(image, at, &w)) return true;
        if (w >> 26 == 18) target = (w & 2 ? 0 : at) + (uint64_t)(((int64_t)(w & 0x03fffffcu) ^ 0x02000000) - 0x02000000);
        else if (w >> 26 == 16) target = (w & 2 ? 0 : at) + (uint64_t)(int64_t)(int16_t)(w & 0xfffcu);
        else if (w >> 26 == 19 && (w >> 1 & 1023) == 528 && !(w & 1)) return true; /* Through the count register: anywhere. */
        else continue;
        if (image->bits == 32) target &= UINT32_MAX;
        if (target > from && target <= to) return true;
    }
    return false;
}
/* vspltisw and, a few instructions on, the xvcvsxwdp of its vector register:
 * a small whole number as a double. Nothing else of vectors is described,
 * so the body must not call (a vector could be an argument), and between the
 * two stand only instructions of general and floating registers. */
static bool ppc_splat_between(uint32_t w, unsigned vector)
{
    const unsigned op = w >> 26;
    if (op == 14 || op == 15 || (op >= 48 && op <= 51) || op == 59 || op == 63) return true;
    if (op == 4) return (w & 0xffffu) == 0x038cu && (w >> 21 & 31) != vector;
    return op == 60 && !(w & 1) && ((w & 0x7feu) == 0x3e2u || !(w & 7));
}
static bool ppc_splat(const xdc_risc_image *image, uint64_t address, bool convert, unsigned vector, unsigned *number)
{
    uint32_t w;
    bool found = false;
    uint64_t other = address;
    if (image->bits != 64 || address - image->body >= image->body_size) return false;
    for (uint64_t at = image->body; at - image->body < image->body_size; at += 4) {
        if (!ppc_word(image, at, &w)) return false;
        if ((w >> 26 == 18 && (w & 1)) || (w >> 26 == 16 && (w & 1)) || (w >> 26 == 19 && (w >> 1 & 1023) == 528)) return false; /* A call, or a jump through the count register. */
        if (w >> 26 == 18 && ((w & 2 ? 0 : at) + (uint64_t)(((int64_t)(w & 0x03fffffcu) ^ 0x02000000) - 0x02000000)) - image->body >= image->body_size) return false; /* A jump out. */
    }
    for (unsigned n = 0; n < 8 && !found; n++) {
        other = convert ? other - 4 : other + 4;
        if (other - image->body >= image->body_size || !ppc_word(image, other, &w)) return false;
        if (convert ? w >> 26 == 4 && (w & 0xffffu) == 0x038cu && (w >> 21 & 31) == vector : w >> 26 == 60 && (w >> 16 & 31) == 0 && (w >> 11 & 31) == vector && (w & 0x7ffu) == 0x3e2u) found = true;
        else if (!ppc_splat_between(w, vector)) return false;
    }
    if (!found || (convert ? ppc_entered(image, other, address) : ppc_entered(image, address, other))) return false;
    *number = w >> 16 & 31;
    return true;
}
/* The instruction that gave the general register `reg` the value it has at
 * `address`, when the instructions from it to there run one after another. */
static bool ppc_origin(const xdc_risc_image *image, uint64_t address, unsigned reg, xdc_risc_instruction *def)
{
    uint64_t at = address;
    for (unsigned n = 0; n < 16 && at - image->body >= 4 && at - image->body < image->body_size; n++) {
        at -= 4;
        if (!ppc_decode(image, at, def, false) || def->refused || (def->end != XDC_END_NONE && def->end != XDC_END_BRANCH)) return false;
        for (unsigned i = 0; i < def->count; i++)
            if (def->op[i].kind != XDC_ROP_STORE && def->op[i].kind != XDC_ROP_STORE_REVERSED && (def->op[i].rd == reg || (def->op[i].kind == XDC_ROP_WIDE_ADD && def->op[i].ru == reg)))
                return def->size == 4 && !ppc_entered(image, at, address);
    }
    return false;
}
/* A rotation and mask of a value of which only one bit is described (the
 * condition register read whole, a count of leading zeros), when it takes
 * nothing else of it. */
static bool ppc_image(const xdc_risc_image *image, xdc_risc_instruction *d, unsigned into, unsigned from, unsigned by, uint64_t mask, bool insert, unsigned n)
{
    xdc_risc_instruction def, between;
    const uint64_t taken = mask;
    unsigned source, to = 0;
    if (!ppc_origin(image, d->address, from, &def) || def.count != 1 || (def.op[0].kind != XDC_ROP_READ_CR && def.op[0].kind != XDC_ROP_COUNT) || def.op[0].rd != from) return false;
    if (def.op[0].sign) { /* All zeros: the width, else less. */
        const uint64_t all = def.op[0].bits, low = all - 1, field = n == 64 ? UINT64_MAX : UINT32_MAX;
        if (all > n || ((((low << by) | (by ? low >> (n - by) : 0)) & field) & mask)) return false;
        mask &= ((all << by) | (by ? all >> (n - by) : 0)) & field;
        source = XDC_ROP_SHADOW;
    } else if (def.op[0].constant) {
        if (!mask || (mask & (mask - 1))) return false;
        while (!(mask >> to & 1)) to++;
        source = (to + n - by) % n;
        if (source > 31) return false;
        source = 31 - source;
        if (!(def.op[0].imm >> (7 - source / 4) & 1)) return false;
        source += XDC_ROP_FIELD0;
    } else return false;
    /* Nothing between may change the bit. */
    for (uint64_t at = def.address + 4; at < d->address; at += 4) {
        if (!ppc_decode(image, at, &between, false) || between.refused) return false;
        for (unsigned i = 0; i < between.count; i++)
            if (source == XDC_ROP_SHADOW ? between.op[i].kind == XDC_ROP_COUNT && between.op[i].sign : between.op[i].rd == source && between.op[i].kind != XDC_ROP_STORE) return false;
            else if ((between.op[i].kind == XDC_ROP_RELATE || between.op[i].kind == XDC_ROP_WRITE_CR) && source - between.op[i].rd < 4) return false;
    }
    if (insert && mask != taken) return false; /* The other bits would be cleared. */
    if (!mask) {
        ppc_immediate(d, XDC_ROP_SET, 0, image->bits, into, XDC_ROP_ZERO, 0);
        return true;
    }
    if (mask & (mask - 1)) return false;
    to = 0;
    while (!(mask >> to & 1)) to++;
    ppc_immediate(d, XDC_ROP_BIT, 0, image->bits, into, source, to)->sign = insert;
    return true;
}
/* A saved CR can outlive a comparison into the same field. Determine which
 * bits of the saved word are consumed before overwriting its GPR. Only
 * project a private stack spill with one matching reload and field restore.
 * Other uses still need the old, conservative unknown-word treatment. */
static bool ppc_dead_gpr(const xdc_risc_image *image, uint64_t address, unsigned reg)
{
    xdc_risc_instruction next;
    for (unsigned j = 0; j < 4; j++, address += 4) {
        if (!ppc_decode(image, address, &next, false) || next.refused || next.end != XDC_END_NONE) return false;
        for (unsigned i = 0; i < next.count; i++) {
            const xdc_rop *p = next.op + i;
            if (p->rs == reg || p->rt == reg || p->ru == reg) return false;
            if (p->rd == reg) return p->kind != XDC_ROP_MASK || !p->sign;
        }
    }
    return false;
}
static uint32_t ppc_spill(const xdc_risc_image *image, const xdc_rop *p, uint64_t address, uint64_t at, unsigned rotate, unsigned fields)
{
    xdc_risc_instruction use;
    unsigned selected = 0;
    if (!ppc_dead_gpr(image, at + 4, p->rt) || ppc_entered(image, address, at)) return 0;
    for (uint64_t u = at + 4; u - image->body < image->body_size; u += 4) {
        uint32_t raw;
        if (ppc_word(image, u, &raw) && !raw) continue; /* ELFv2 traceback padding. */
        if (!ppc_decode(image, u, &use, false) || use.refused || use.end == XDC_END_CALL || use.end == XDC_END_CALL_REG) return 0;
        for (unsigned k = 0; k < use.count; k++) {
            const xdc_rop *load = use.op + k;
            if (load->kind != XDC_ROP_LOAD && load->kind != XDC_ROP_STORE) continue;
            if ((load->rs != ppc_general(31) && load->rs != XDC_A64_SP) || load->ru != XDC_ROP_ZERO) return 0;
            if (load->imm + load->bytes <= p->imm || load->imm >= p->imm + 4) continue;
            if (selected || load->kind != XDC_ROP_LOAD || load->rs != p->rs || load->imm != p->imm || load->bytes != 4) return 0;
            const unsigned tmp = load->rd;
            xdc_risc_instruction restore;
            uint64_t end = u + 4;
            if (!ppc_decode(image, end, &restore, false) || restore.refused || restore.count != 1) return 0;
            const xdc_rop *r = restore.op;
            if (rotate) {
                if (r->kind != XDC_ROP_MASK || r->rs != tmp || r->rd != tmp || r->bits != 32 || r->sign || r->sign2 ||
                    (uint32_t)r->imm != UINT32_MAX || r->bytes + rotate != 32) return 0;
                end += 4;
                if (!ppc_decode(image, end, &restore, false) || restore.refused || restore.count != 1) return 0;
            }
            if (r->kind != XDC_ROP_WRITE_CR || r->rs != tmp || !ppc_dead_gpr(image, end + 4, tmp)) return 0;
            const unsigned f = 7 - (unsigned)r->imm;
            if (!(fields >> f & 1)) return 0;
            selected = (r->sign ? 14u : 15u) << (f * 4);
        }
    }
    return selected;
}
static uint32_t ppc_snapshot(const xdc_risc_image *image, uint64_t address, unsigned reg, unsigned fields)
{
    xdc_risc_instruction next;
    unsigned rotate = 0;
    for (uint64_t at = address + 4; at <= address + 32; at += 4) {
        if (!ppc_decode(image, at, &next, false) || next.refused || next.end != XDC_END_NONE) break;
        for (unsigned i = 0; i < next.count; i++) {
            const xdc_rop *p = next.op + i;
            if (p->kind == XDC_ROP_MASK && p->bits == 32 && !p->sign && !p->sign2 && p->rs == reg && next.count == 1) {
                uint32_t mask = (uint32_t)p->imm;
                if (mask == UINT32_MAX && at == address + 4 && p->rd == reg) {
                    rotate = p->bytes;
                    continue;
                }
                if (rotate || !mask || (mask & (mask - 1)) || ppc_entered(image, address, at) || (p->rd != reg && !ppc_dead_gpr(image, at + 4, reg))) return 0;
                if (p->bytes) mask = mask >> p->bytes | mask << (32 - p->bytes);
                for (unsigned f = 0; f < 8; f++)
                    if ((fields >> f & 1) && (mask & (15u << (4 * f)))) return mask;
                return 0;
            }
            if (p->kind == XDC_ROP_STORE && p->rt == reg && p->bytes == 4 && p->ru == XDC_ROP_ZERO &&
                ((p->rs == ppc_general(31) && p->imm > 0) || (p->rs == XDC_A64_SP && p->imm < 0))) {
                return ppc_spill(image, p, address, at, rotate, fields);
            }
            if (p->rs == reg || p->rt == reg || p->ru == reg || p->rd == reg) return 0;
        }
    }
    return 0;
}
static bool ppc_one(const xdc_risc_image *image, xdc_risc_instruction *d, uint32_t w, bool deep)
{
    const unsigned whole = image->bits, op = w >> 26, t = w >> 21 & 31, a = w >> 16 & 31, b = w >> 11 & 31, all = w >> 1 & 1023;
    const uint8_t xt = ppc_general(t), xa = ppc_general(a);
    const int64_t offset = (int16_t)w;
    const uint64_t address = d->address;
    xdc_rop *p;
    /* ELF32 PIC reads the PC with bl .+4 or bcl 20,BI,.+4 followed
     * by mflr. Both unconditional forms set LR and fall through without
     * clobbering the argument registers. */
    if (whole == 32 && (w == 0x48000005u || (op == 16 && t == 20 && (w & 0xffffu) == 5))) {
        ppc_immediate(d, XDC_ROP_SET, 0, whole, PPC_LR, XDC_ROP_ZERO, (uint32_t)(address + 4));
        return true;
    }
    switch (op) {
        case 4: { /* vspltisw and the xvcvsxwdp of it: a small whole number as a double. The vector register keeps what is not described. */
            unsigned number;
            return (w & 0xffffu) == 0x038cu && ppc_splat(image, address, false, t, &number); /* Nothing here: see the xvcvsxwdp. */
        }
        case 7: ppc_immediate(d, XDC_ROP_ALU, XDC_IR_MUL, whole, xt, xa, offset); return true;
        case 8:
            p = ppc_immediate(d, XDC_ROP_SUM, 0, whole, xt, xa, offset);
            p->sign = true;
            p->bytes = 1;
            return true;
        case 10:
        case 11: /* cmpli, cmpi */
            if ((t & 2) || ((t & 1) && whole != 64)) return false;
            ppc_immediate(d, XDC_ROP_RELATE, 0, t & 1 ? 64 : 32, XDC_ROP_FIELD0 + (t >> 2) * 4, xa, op == 11 ? offset : (int64_t)(w & 0xffff))->sign = op == 11;
            return true;
        case 12:
        case 13:
            ppc_immediate(d, XDC_ROP_SUM, 0, whole, xt, xa, offset);
            if (op == 13) ppc_record(d, whole, xt);
            return true;
        case 14:
        case 15: {
            const int64_t value = op == 15 ? offset * 65536 : offset;
            if (op == 15 && t == 2 && a == 12) { /* The global entry. */
                if (!ppc_entry(image, address)) return false;
                d->size = 8;
                return true;
            }
            if (a) ppc_immediate(d, XDC_ROP_ALU, XDC_IR_ADD, whole, xt, xa, value);
            else ppc_immediate(d, XDC_ROP_SET, 0, whole, xt, XDC_ROP_ZERO, value);
            return true;
        }
        case 16:
            if (w & 3) return false; /* Absolute, or a call. */
            d->target = address + (uint64_t)(int64_t)(int16_t)(w & 0xfffc);
            return ppc_conditional(d, t, a, whole);
        case 18:
            if (w & 2) return false;
            d->target = address + (uint64_t)((int64_t)((uint64_t)(w & 0x03fffffcu) << 38) >> 38);
            if (whole == 32) d->target = (uint32_t)d->target;
            if (ppc_entry(image, d->target - 8)) d->target -= 8; /* The local entry of a function. */
            d->end = w & 1 ? XDC_END_CALL : XDC_END_JUMP;
            return true;
        case 19:
            switch (all) {
                case 16: /* bclr */
                    if ((w & 1) || (w & 0xf800u)) return false;
                    if ((t & 0x14) == 0x14) {
                        d->end = XDC_END_RETURN;
                        return true;
                    }
                    if ((t & 0x14) != 0x04 || !ppc_conditional(d, t, a, whole)) return false;
                    d->return_taken = !ppc_return(image, address, &d->target);
                    return true;
                case 528: /* bcctr */
                    if ((t & 0x14) != 0x14 || (w & 0xf800u)) return false;
                    d->end = w & 1 ? XDC_END_CALL_REG : XDC_END_JUMP_REG;
                    d->rs = PPC_CTR;
                    return true;
                case 0: /* mcrf */
                    if ((w & 1) || (t & 3) || (a & 3) || b) return false;
                    for (unsigned i = 0; i < 4; i++) ppc_add(d, XDC_ROP_LOGIC, XDC_IR_OR, 1, XDC_ROP_FIELD0 + t + i, XDC_ROP_FIELD0 + a + i, XDC_ROP_FIELD0 + a + i);
                    return true;
                case 257:
                case 449:
                case 193:
                case 225:
                case 33:
                case 289:
                case 129:
                case 417: /* crand, cror, crxor, crnand, crnor, creqv, crandc, crorc */
                    if (w & 1) return false;
                    p = ppc_add(d, XDC_ROP_LOGIC, all == 257 || all == 225 || all == 129 ? XDC_IR_AND : all == 193 || all == 289 ? XDC_IR_XOR : XDC_IR_OR, 1, XDC_ROP_FIELD0 + t, XDC_ROP_FIELD0 + a,
                                XDC_ROP_FIELD0 + b);
                    p->sign = all == 225 || all == 33 || all == 289;
                    p->sign2 = all == 129 || all == 417;
                    return true;
                default: return false;
            }
        case 20:
        case 21:
        case 23: { /* rlwimi, rlwinm, rlwnm */
            const unsigned from = w >> 6 & 31, to = w >> 1 & 31;
            if (deep && op != 23 && from <= to && ppc_image(image, d, xa, xt, b, ppc_mask(32, from, to), op == 20, 32)) {
                if (w & 1) ppc_record(d, whole, xa);
                return true;
            }
            d->count = 0;
            p = ppc_immediate(d, XDC_ROP_MASK, 0, 32, xa, xt, (int64_t)(whole == 64 ? ppc_mask(64, 32 + from, 32 + to) : ppc_mask(32, from, to)));
            if (op == 23) p->constant = false, p->sign2 = true, p->rt = ppc_general(b);
            else p->bytes = (uint8_t)b;
            p->sign = op == 20;
            if (w & 1) ppc_record(d, whole, xa);
            return true;
        }
        case 24:
        case 25:
        case 26:
        case 27:
        case 28:
        case 29:
            if (w == 0x60000000u) return true; /* nop */
            ppc_immediate(d, XDC_ROP_ALU, op < 26 ? XDC_IR_OR : op < 28 ? XDC_IR_XOR : XDC_IR_AND, whole, xa, xt, (int64_t)(w & 0xffff) << (op & 1 ? 16 : 0));
            if (op >= 28) ppc_record(d, whole, xa);
            return true;
        case 30: { /* The 64-bit rotations. */
            const unsigned by = b | (w >> 1 & 1) << 5, bound = (w >> 6 & 31) | (w >> 5 & 1) << 5, kind = w >> 2 & 7;
            if (whole != 64) return false;
            if (w >> 4 & 1) { /* rldcl, rldcr */
                if ((w >> 1 & 15) > 9) return false;
                p = ppc_add(d, XDC_ROP_MASK, 0, 64, xa, xt, ppc_general(b));
                p->sign2 = true;
                p->imm = (int64_t)(w >> 1 & 1 ? ppc_mask(64, 0, bound) : ppc_mask(64, bound, 63));
            } else {
                if (deep && kind == 0 && ppc_image(image, d, xa, xt, by, ppc_mask(64, bound, 63), false, 64)) {
                    if (w & 1) ppc_record(d, whole, xa);
                    return true;
                }
                p = ppc_immediate(d, XDC_ROP_MASK, 0, 64, xa, xt, (int64_t)(kind == 0 ? ppc_mask(64, bound, 63) : kind == 1 ? ppc_mask(64, 0, bound) : ppc_mask(64, bound, 63 - by)));
                p->bytes = (uint8_t)by;
                p->sign = kind == 3;
            }
            if (w & 1) ppc_record(d, whole, xa);
            return true;
        }
        case 31: return ppc_extended(image, d, w);
        case 32:
        case 33:
        case 34:
        case 35:
        case 40:
        case 41:
        case 42:
        case 43:
            p = ppc_memory(d, false, xt, a, XDC_ROP_ZERO, offset, op < 34 ? 4 : op < 36 ? 1 : 2);
            p->sign = op >= 42;
            return !(op & 1) || ppc_update(d, whole, a, XDC_ROP_ZERO, offset, xt);
        case 36:
        case 37:
        case 38:
        case 39:
        case 44:
        case 45:
            ppc_memory(d, true, xt, a, XDC_ROP_ZERO, offset, op < 38 ? 4 : op < 40 ? 1 : 2);
            return !(op & 1) || ppc_update(d, whole, a, XDC_ROP_ZERO, offset, XDC_ROP_ZERO);
        case 48:
        case 49:
        case 50:
        case 51:
        case 52:
        case 53:
        case 54:
        case 55:
            ppc_memory(d, op >= 52, ppc_floating(t), a, XDC_ROP_ZERO, offset, op & 2 ? 8 : 4);
            return !(op & 1) || ppc_update(d, whole, a, XDC_ROP_ZERO, offset, XDC_ROP_ZERO);
        case 58:
        case 62: { /* ld, ldu, lwa; std, stdu */
            const unsigned kind = w & 3;
            if (whole != 64 || kind > (op == 58 ? 2u : 1u)) return false;
            if (op == 58 && t == 2 && a == 1 && !kind && image->has_global) { /* The table of contents comes back after a call. */
                ppc_memory(d, false, XDC_ROP_ZERO, a, XDC_ROP_ZERO, offset & ~3, 8);
                return true;
            }
            p = ppc_memory(d, op == 62, xt, a, XDC_ROP_ZERO, offset & ~3, kind == 2 ? 4 : 8);
            p->sign = kind == 2;
            return kind != 1 || ppc_update(d, whole, a, XDC_ROP_ZERO, offset & ~3, op == 58 ? xt : XDC_ROP_ZERO);
        }
        case 59: return ppc_float(d, w, true);
        case 60: {
            unsigned number;
            if ((w & 0x7ffu) == 0x3e2u && !a && ppc_splat(image, address, true, b, &number)) {
                static const double numbers[32] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1};
                int64_t bits;
                memcpy(&bits, numbers + number, 8);
                ppc_immediate(d, XDC_ROP_SET, 0, 64, ppc_floating(t), XDC_ROP_ZERO, bits);
                return true;
            }
            return ppc_vsx(image, d, w);
        }
        case 63: return ppc_float(d, w, false);
        default: return false;
    }
}
static bool ppc_decode(const xdc_risc_image *image, uint64_t address, xdc_risc_instruction *d, bool deep)
{
    uint32_t w;
    memset(d, 0, sizeof(*d));
    d->address = address;
    d->size = 4;
    d->rs = d->rt = XDC_ROP_ZERO;
    if (address & 3 || !ppc_word(image, address, &w)) return false;
    if (!ppc_one(image, d, w, deep)) d->refused = true;
    if (deep && d->count == 1 && d->op->kind == XDC_ROP_READ_CR) {
        d->op->imm = ppc_snapshot(image, address, d->op->rd, (unsigned)d->op->imm);
        if (!d->op->imm) d->op->kind = XDC_ROP_UNKNOWN;
    }
    for (unsigned i = 0; i < d->count; i++)
        if (d->op[i].rd == PPC_NONE || d->op[i].rs == PPC_NONE || d->op[i].rt == PPC_NONE || d->op[i].ru == PPC_NONE) d->refused = true;
    if (d->rs == PPC_NONE) d->refused = true;
    return true;
}
bool xdc_ppc_decode(const xdc_risc_image *image, uint64_t address, xdc_risc_instruction *d)
{
    return ppc_decode(image, address, d, true);
}
