/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_risc.h"
#include <string.h>

/* RV32 and RV64: I, M, F, D and the compressed forms, as plain operations. */

static int64_t rv_signed(uint32_t value, unsigned bits)
{
    return (int64_t)((uint64_t)value << (64 - bits)) >> (64 - bits);
}
static uint32_t rv_field(uint32_t word, unsigned high, unsigned low)
{
    return word >> low & ((UINT32_C(2) << (high - low)) - 1);
}
/* x0..x31: ra 30, sp, gp 16, tp 28, t 9..15, s0 29, s1..s11 17..27, a 0..7. */
static uint8_t rv_general(unsigned x)
{
    static const uint8_t slot[32] = {XDC_ROP_ZERO, 30, 31, 16, 28, 9, 10, 11, 29, 17, 0, 1, 2, 3, 4, 5, 6, 7, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 12, 13, 14, 15};
    return slot[x & 31];
}
/* f0..f31: fa 0..7, fs 8..19, ft 20..31. */
static uint8_t rv_floating(unsigned f)
{
    static const uint8_t slot[32] = {20, 21, 22, 23, 24, 25, 26, 27, 8, 9, 0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 28, 29, 30, 31};
    return (uint8_t)(32 + slot[f & 31]);
}
static uint32_t rv_i(uint32_t imm, uint32_t rs1, uint32_t funct3, uint32_t rd, uint32_t op)
{
    return (imm & 0xfff) << 20 | rs1 << 15 | funct3 << 12 | rd << 7 | op;
}
static uint32_t rv_s(uint32_t imm, uint32_t rs2, uint32_t rs1, uint32_t funct3, uint32_t op)
{
    return (imm >> 5 & 0x7f) << 25 | rs2 << 20 | rs1 << 15 | funct3 << 12 | (imm & 31) << 7 | op;
}
static uint32_t rv_r(uint32_t funct7, uint32_t rs2, uint32_t rs1, uint32_t funct3, uint32_t rd, uint32_t op)
{
    return funct7 << 25 | rs2 << 20 | rs1 << 15 | funct3 << 12 | rd << 7 | op;
}
static uint32_t rv_j(uint32_t imm, uint32_t rd)
{
    return (imm >> 20 & 1) << 31 | (imm >> 1 & 0x3ff) << 21 | (imm >> 11 & 1) << 20 | (imm >> 12 & 0xff) << 12 | rd << 7 | 0x6f;
}
static uint32_t rv_b(uint32_t imm, uint32_t rs1, uint32_t funct3)
{
    return (imm >> 12 & 1) << 31 | (imm >> 5 & 0x3f) << 25 | rs1 << 15 | funct3 << 12 | (imm >> 1 & 15) << 8 | (imm >> 11 & 1) << 7 | 0x63;
}
/* The full instruction a compressed one stands for, or 0. */
static uint32_t rv_expand(uint32_t c, bool wide)
{
    const uint32_t rd = rv_field(c, 11, 7), rs2 = rv_field(c, 6, 2), rdc = 8 + rv_field(c, 4, 2), rsc = 8 + rv_field(c, 9, 7);
    const uint32_t imm6 = (uint32_t)rv_signed(rv_field(c, 12, 12) << 5 | rs2, 6), shift = rv_field(c, 12, 12) << 5 | rs2;
    const uint32_t word = rv_field(c, 12, 10) << 3 | rv_field(c, 6, 6) << 2 | rv_field(c, 5, 5) << 6;
    const uint32_t twin = rv_field(c, 12, 10) << 3 | rv_field(c, 6, 5) << 6;
    uint32_t imm;
    if (!c) return 0;
    switch ((c & 3) << 3 | c >> 13) {
        case 0: /* c.addi4spn */
            imm = rv_field(c, 12, 11) << 4 | rv_field(c, 10, 7) << 6 | rv_field(c, 6, 6) << 2 | rv_field(c, 5, 5) << 3;
            return imm ? rv_i(imm, 2, 0, rdc, 0x13) : 0;
        case 1: return rv_i(twin, rsc, 3, rdc, 0x07);
        case 2: return rv_i(word, rsc, 2, rdc, 0x03);
        case 3: return wide ? rv_i(twin, rsc, 3, rdc, 0x03) : rv_i(word, rsc, 2, rdc, 0x07);
        case 4: /* Zcb: the two offset bits of C.LBU are not contiguous in significance. */
            if (rv_field(c, 12, 10) == 0) {
                imm = rv_field(c, 5, 5) << 1 | rv_field(c, 6, 6);
                return rv_i(imm, rsc, 4, rdc, 0x03);
            }
            if (rv_field(c, 12, 10) == 1) {
                /* C.LH / C.LHU use bit 6 for sign extension and bit 5 for offset 2. */
                return rv_i(rv_field(c, 5, 5) << 1, rsc, rv_field(c, 6, 6) ? 1 : 5, rdc, 0x03);
            }
            return 0;
        case 5: return rv_s(twin, rdc, rsc, 3, 0x27);
        case 6: return rv_s(word, rdc, rsc, 2, 0x23);
        case 7: return wide ? rv_s(twin, rdc, rsc, 3, 0x23) : rv_s(word, rdc, rsc, 2, 0x27);
        case 8: return rv_i(imm6, rd, 0, rd, 0x13);
        case 9:
        case 13:
            if (wide && c >> 13 == 1) return rd ? rv_i(imm6, rd, 0, rd, 0x1b) : 0;
            imm = rv_field(c, 12, 12) << 11 | rv_field(c, 11, 11) << 4 | rv_field(c, 10, 9) << 8 | rv_field(c, 8, 8) << 10 | rv_field(c, 7, 7) << 6 |
                  rv_field(c, 6, 6) << 7 | rv_field(c, 5, 3) << 1 | rv_field(c, 2, 2) << 5;
            return rv_j((uint32_t)rv_signed(imm, 12), c >> 13 == 1 ? 1 : 0);
        case 10: return rv_i(imm6, 0, 0, rd, 0x13);
        case 11:
            if (rd == 2) {
                imm = rv_field(c, 12, 12) << 9 | rv_field(c, 6, 6) << 4 | rv_field(c, 5, 5) << 6 | rv_field(c, 4, 3) << 7 | rv_field(c, 2, 2) << 5;
                return imm ? rv_i((uint32_t)rv_signed(imm, 10), 2, 0, 2, 0x13) : 0;
            }
            return imm6 ? imm6 << 12 | rd << 7 | 0x37 : 0;
        case 12:
            switch (rv_field(c, 11, 10)) {
                case 0: return !wide && shift > 31 ? 0 : rv_i(shift, rsc, 5, rsc, 0x13);
                case 1: return !wide && shift > 31 ? 0 : rv_i(shift | 0x400, rsc, 5, rsc, 0x13);
                case 2: return rv_i(imm6, rsc, 7, rsc, 0x13);
                default:
                    if (rv_field(c, 12, 12)) {
                        /* Zcb C.MUL is a full XLEN multiply, even beside C.SUBW/C.ADDW. */
                        if (rv_field(c, 6, 5) == 2) return rv_r(1, rdc, rsc, 0, rsc, 0x33);
                        if (!wide || rv_field(c, 6, 5) > 1) return 0;
                        return rv_r(rv_field(c, 6, 5) ? 0 : 0x20, rdc, rsc, 0, rsc, 0x3b);
                    }
                    switch (rv_field(c, 6, 5)) {
                        case 0: return rv_r(0x20, rdc, rsc, 0, rsc, 0x33);
                        case 1: return rv_r(0, rdc, rsc, 4, rsc, 0x33);
                        case 2: return rv_r(0, rdc, rsc, 6, rsc, 0x33);
                        default: return rv_r(0, rdc, rsc, 7, rsc, 0x33);
                    }
            }
        case 14:
        case 15:
            imm = rv_field(c, 12, 12) << 8 | rv_field(c, 11, 10) << 3 | rv_field(c, 6, 5) << 6 | rv_field(c, 4, 3) << 1 | rv_field(c, 2, 2) << 5;
            return rv_b((uint32_t)rv_signed(imm, 9), rsc, c >> 13 == 6 ? 0 : 1);
        case 16: return !wide && shift > 31 ? 0 : rv_i(shift, rd, 1, rd, 0x13);
        case 17: return rv_i(rv_field(c, 12, 12) << 5 | rv_field(c, 6, 5) << 3 | rv_field(c, 4, 2) << 6, 2, 3, rd, 0x07);
        case 18:
            imm = rv_field(c, 12, 12) << 5 | rv_field(c, 6, 4) << 2 | rv_field(c, 3, 2) << 6;
            return rd ? rv_i(imm, 2, 2, rd, 0x03) : 0;
        case 19:
            if (!wide) return rv_i(rv_field(c, 12, 12) << 5 | rv_field(c, 6, 4) << 2 | rv_field(c, 3, 2) << 6, 2, 2, rd, 0x07);
            return rd ? rv_i(rv_field(c, 12, 12) << 5 | rv_field(c, 6, 5) << 3 | rv_field(c, 4, 2) << 6, 2, 3, rd, 0x03) : 0;
        case 20:
            if (!rv_field(c, 12, 12)) return rs2 ? rv_r(0, rs2, 0, 0, rd, 0x33) : rd ? rv_i(0, rd, 0, 0, 0x67) : 0;
            return rs2 ? rv_r(0, rs2, rd, 0, rd, 0x33) : rd ? rv_i(0, rd, 0, 1, 0x67) : UINT32_C(0x00100073);
        case 21: return rv_s(rv_field(c, 12, 10) << 3 | rv_field(c, 9, 7) << 6, rs2, 2, 3, 0x27);
        case 22: return rv_s(rv_field(c, 12, 9) << 2 | rv_field(c, 8, 7) << 6, rs2, 2, 2, 0x23);
        case 23:
            return wide ? rv_s(rv_field(c, 12, 10) << 3 | rv_field(c, 9, 7) << 6, rs2, 2, 3, 0x23)
                        : rv_s(rv_field(c, 12, 9) << 2 | rv_field(c, 8, 7) << 6, rs2, 2, 2, 0x27);
        default: return 0;
    }
}
static bool rv_fetch(const xdc_risc_image *image, uint64_t address, uint32_t *w, unsigned *size)
{
    if (!xdc_risc_word(image, address, 2, w)) return false;
    *size = 2;
    if ((*w & 3) != 3) {
        *w = rv_expand(*w, image->bits == 64);
        return true;
    }
    *size = 4;
    return xdc_risc_word(image, address, 4, w);
}
static xdc_rop *rv_add(xdc_risc_instruction *d, unsigned kind, unsigned ir, unsigned bits, unsigned rd, unsigned rs, unsigned rt)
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
static void rv_immediate(xdc_rop *p, int64_t value)
{
    p->constant = true;
    p->imm = value;
}
static void rv_float(xdc_risc_instruction *d, uint32_t w, unsigned bits)
{
    const unsigned rd = w >> 7 & 31, rs1 = w >> 15 & 31, rs2 = w >> 20 & 31, funct3 = w >> 12 & 7, group = w >> 27, width = w >> 25 & 1 ? 64 : 32;
    const uint8_t fd = rv_floating(rd), fa = rv_floating(rs1), fb = rv_floating(rs2), xd = rv_general(rd), xa = rv_general(rs1);
    const bool nearest = funct3 == 0 || funct3 == 7;
    xdc_rop *p;
    if (w >> 25 & 2) {
        d->refused = true;
        return;
    }
    switch (group) {
        case 0:
        case 1:
        case 2:
        case 3:
            rv_add(d, nearest ? XDC_ROP_FLOAT : XDC_ROP_OPAQUE, group == 0 ? XDC_IR_FP_ADD : group == 1 ? XDC_IR_FP_SUB : group == 2 ? XDC_IR_FP_MUL : XDC_IR_FP_DIV, width, fd, fa, fb);
            return;
        case 4:
            if (funct3 > 2) break;
            p = rv_add(d, XDC_ROP_SIGN, 0, width, fd, fa, fb);
            p->sign = funct3 == 1;
            p->sign2 = funct3 == 2;
            return;
        case 5: /* FMIN, FMAX */
        case 11: /* FSQRT */
            rv_add(d, XDC_ROP_OPAQUE, 0, width, fd, fa, group == 5 ? fb : XDC_ROP_ZERO);
            return;
        case 8:
            if (rs2 != (width == 64 ? 0u : 1u) || (width == 32 && !nearest)) break;
            rv_add(d, XDC_ROP_RESIZE, 0, width, fd, fa, XDC_ROP_ZERO);
            return;
        case 20:
            if (funct3 > 2) break;
            p = rv_add(d, XDC_ROP_COMPARE, funct3 == 2 ? XDC_IR_EQ : funct3 == 1 ? XDC_IR_SLT : XDC_IR_SLE, width, xd, fa, fb);
            p->sign2 = funct3 == 2;
            return;
        case 24: /* To an integer: C truncates. */
            if (rs2 > (bits == 64 ? 3u : 1u)) break;
            p = rv_add(d, funct3 == 1 ? XDC_ROP_TO_INT : XDC_ROP_OPAQUE, 0, width, xd, fa, XDC_ROP_ZERO);
            p->bytes = rs2 & 2 ? 8 : 4;
            p->sign = !(rs2 & 1);
            return;
        case 26:
            if (rs2 > (bits == 64 ? 3u : 1u)) break;
            p = rv_add(d, nearest || (width == 64 && !(rs2 & 2)) ? XDC_ROP_TO_FLOAT : XDC_ROP_OPAQUE, 0, width, fd, xa, XDC_ROP_ZERO);
            p->bytes = rs2 & 2 ? 8 : 4;
            p->sign = !(rs2 & 1);
            return;
        case 28:
            if (rs2 || funct3 > 1 || width > bits) break;
            rv_add(d, funct3 ? XDC_ROP_OPAQUE : XDC_ROP_MOVE, 0, width, xd, fa, XDC_ROP_ZERO); /* FCLASS is not stated. */
            return;
        case 30:
            if (rs2 || funct3 || width > bits) break;
            rv_add(d, XDC_ROP_MOVE, 0, width, fd, xa, XDC_ROP_ZERO);
            return;
        default: break;
    }
    d->refused = true;
}
bool xdc_riscv_decode(const xdc_risc_image *image, uint64_t address, xdc_risc_instruction *d)
{
    static const uint8_t alu[8] = {XDC_IR_ADD, XDC_IR_SHL, XDC_IR_SLT, XDC_IR_ULT, XDC_IR_XOR, XDC_IR_LSHR, XDC_IR_OR, XDC_IR_AND};
    static const uint8_t branch[8] = {XDC_IR_EQ, XDC_IR_NE, 0, 0, XDC_IR_SLT, XDC_IR_SLE, XDC_IR_ULT, XDC_IR_ULE};
    uint32_t w;
    unsigned size;
    memset(d, 0, sizeof(*d));
    d->address = address;
    d->rs = d->rt = XDC_ROP_ZERO;
    if (!rv_fetch(image, address, &w, &size)) return false;
    d->size = (uint8_t)size;
    const unsigned rd = w >> 7 & 31, rs1 = w >> 15 & 31, rs2 = w >> 20 & 31, funct3 = w >> 12 & 7, funct7 = w >> 25, bits = image->bits;
    const uint8_t xd = rv_general(rd), xa = rv_general(rs1), xb = rv_general(rs2);
    const int64_t immediate = rv_signed(w >> 20, 12);
    const uint64_t mask = bits == 64 ? UINT64_MAX : UINT32_MAX;
    xdc_rop *p;
    switch (w & 0x7f) {
        case 0x37: /* LUI */
            rv_immediate(rv_add(d, XDC_ROP_SET, 0, bits, xd, XDC_ROP_ZERO, XDC_ROP_ZERO), rv_signed(w & 0xfffff000u, 32));
            return true;
        case 0x17: { /* AUIPC, alone or with the jump it reaches further for */
            const uint64_t high = (address + (uint64_t)rv_signed(w & 0xfffff000u, 32)) & mask;
            uint32_t next;
            unsigned more;
            rv_immediate(rv_add(d, XDC_ROP_SET, 0, bits, xd, XDC_ROP_ZERO, XDC_ROP_ZERO), (int64_t)high);
            if (rd && rv_fetch(image, address + size, &next, &more) && (next & 0x707f) == 0x67 && (next >> 15 & 31) == rd && (next >> 7 & 31) <= 1) {
                d->size = (uint8_t)(size + more);
                d->target = (high + (uint64_t)rv_signed(next >> 20, 12)) & mask & ~UINT64_C(1);
                d->end = next >> 7 & 31 ? XDC_END_CALL : XDC_END_JUMP;
            }
            return true;
        }
        case 0x6f: { /* JAL */
            const uint32_t to = (w >> 31) << 20 | rv_field(w, 19, 12) << 12 | rv_field(w, 20, 20) << 11 | rv_field(w, 30, 21) << 1;
            if (rd > 1) break;
            d->end = rd ? XDC_END_CALL : XDC_END_JUMP;
            d->target = (address + (uint64_t)rv_signed(to, 21)) & mask;
            return true;
        }
        case 0x67: /* JALR */
            if (funct3 || rd > 1 || immediate) break;
            d->end = rd ? XDC_END_CALL_REG : rs1 == 1 ? XDC_END_RETURN : XDC_END_JUMP_REG;
            d->rs = xa;
            return true;
        case 0x63: { /* Branches; BGE and BGEU as "rs2 <= rs1" */
            const uint32_t to = (w >> 31) << 12 | rv_field(w, 7, 7) << 11 | rv_field(w, 30, 25) << 5 | rv_field(w, 11, 8) << 1;
            if (funct3 == 2 || funct3 == 3) break;
            d->end = XDC_END_BRANCH;
            d->ir = branch[funct3];
            d->rs = funct3 == 5 || funct3 == 7 ? xb : xa;
            d->rt = funct3 == 5 || funct3 == 7 ? xa : xb;
            d->target = (address + (uint64_t)rv_signed(to, 13)) & mask;
            return true;
        }
        case 0x03:
            if (funct3 == 7 || (bits == 32 && (funct3 == 3 || funct3 == 6))) break;
            p = rv_add(d, XDC_ROP_LOAD, 0, bits, xd, xa, XDC_ROP_ZERO);
            p->bytes = (uint8_t)(1u << (funct3 & 3));
            p->sign = !(funct3 & 4);
            p->imm = immediate;
            return true;
        case 0x23:
            if (funct3 > (bits == 64 ? 3u : 2u)) break;
            p = rv_add(d, XDC_ROP_STORE, 0, bits, XDC_ROP_ZERO, xa, xb);
            p->bytes = (uint8_t)(1u << funct3);
            p->imm = rv_signed(funct7 << 5 | rd, 12);
            return true;
        case 0x07:
        case 0x27:
            if (funct3 != 2 && funct3 != 3) break;
            if (w & 0x20) p = rv_add(d, XDC_ROP_STORE, 0, bits, XDC_ROP_ZERO, xa, rv_floating(rs2)), p->imm = rv_signed(funct7 << 5 | rd, 12);
            else p = rv_add(d, XDC_ROP_LOAD, 0, bits, rv_floating(rd), xa, XDC_ROP_ZERO), p->imm = immediate;
            p->bytes = (uint8_t)(1u << funct3);
            return true;
        case 0x13:
        case 0x1b: {
            const bool narrow = w & 8;
            const unsigned width = narrow ? 32 : bits, high = width == 64 ? funct7 & 0x7e : funct7;
            if (narrow && (bits == 32 || (funct3 && funct3 != 1 && funct3 != 5))) break;
            if (funct3 == 2 || funct3 == 3) {
                rv_immediate(rv_add(d, XDC_ROP_TEST, alu[funct3], bits, xd, xa, XDC_ROP_ZERO), immediate);
                return true;
            }
            if (funct3 == 1 || funct3 == 5) {
                if (high && !(funct3 == 5 && high == 0x20)) break;
                rv_immediate(rv_add(d, XDC_ROP_ALU, high ? XDC_IR_ASHR : alu[funct3], width, xd, xa, XDC_ROP_ZERO), w >> 20 & (width - 1));
                return true;
            }
            if (!rd && !rs1 && !immediate) return true; /* NOP */
            rv_immediate(rv_add(d, XDC_ROP_ALU, alu[funct3], width, xd, xa, XDC_ROP_ZERO), immediate);
            return true;
        }
        case 0x33:
        case 0x3b: {
            const bool narrow = w & 8;
            const unsigned width = narrow ? 32 : bits;
            if (narrow && bits == 32) break;
            if (!narrow && funct7 == 0x10 && (funct3 == 2 || funct3 == 4 || funct3 == 6)) {
                /* Zba SH1ADD, SH2ADD and SH3ADD. The destination can be the base. */
                rv_add(d, XDC_ROP_SCALED_ADD, 0, bits, xd, xa, xb)->imm = funct3 / 2;
                return true;
            }
            if (funct7 == 1) {
                if (narrow && funct3 >= 1 && funct3 <= 3) break;
                if (!funct3) rv_add(d, XDC_ROP_ALU, XDC_IR_MUL, width, xd, xa, xb);
                else if (funct3 < 4) p = rv_add(d, XDC_ROP_HIGH, 0, width, xd, xa, xb), p->sign = funct3 != 3, p->sign2 = funct3 == 1;
                else if (funct3 < 6) rv_add(d, XDC_ROP_ALU, funct3 == 4 ? XDC_IR_SDIV : XDC_IR_UDIV, width, xd, xa, xb);
                else p = rv_add(d, XDC_ROP_REST, 0, width, xd, xa, xb), p->sign = funct3 == 6;
                return true;
            }
            if (funct7 && !(funct7 == 0x20 && (!funct3 || funct3 == 5))) break;
            if (narrow && funct3 && funct3 != 1 && funct3 != 5) break;
            if (funct3 == 2 || funct3 == 3) rv_add(d, XDC_ROP_TEST, alu[funct3], bits, xd, xa, xb);
            else rv_add(d, XDC_ROP_ALU, funct7 ? (funct3 ? XDC_IR_ASHR : XDC_IR_SUB) : alu[funct3], width, xd, xa, xb);
            return true;
        }
        case 0x43: /* FMADD */
        case 0x47: /* FMSUB */
        case 0x4b: /* FNMSUB */
        case 0x4f: /* FNMADD */
            if (funct7 & 2) break;
            p = rv_add(d, funct3 == 0 || funct3 == 7 ? XDC_ROP_FUSED : XDC_ROP_OPAQUE, 0, funct7 & 1 ? 64 : 32, rv_floating(rd), rv_floating(rs1), rv_floating(rs2));
            p->ru = rv_floating(w >> 27);
            p->sign = (w & 0x7f) >= 0x4b;
            p->sign2 = (w & 0x7f) == 0x47 || (w & 0x7f) == 0x4f;
            return true;
        case 0x53: rv_float(d, w, bits); return true;
        case 0x73:
            if (w != 0x00100073u) break;
            d->end = XDC_END_TRAP;
            return true;
        default: break;
    }
    d->refused = true;
    return true;
}
