/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_X86_DECODE_H
#define XXDECOMPILER_X86_DECODE_H
#include <stdbool.h>
#include <cdisasm/cdisasm_x86.h>
#include <stdint.h>
#include <string.h>

/* 64-bit x86 decoding for the decompiler. An operand-size prefix on a near
 * relative CALL/JMP/Jcc (66 E8 iw, 66 E9 iw, 66 0F 8x iw) is vendor-defined
 * in 64-bit mode: Intel ignores it (rel32), AMD uses a 16-bit displacement.
 * The decompiler follows the AMD reading, as Ghidra's SLEIGH does: a rel16
 * instruction whose target keeps the upper bits of the next address and
 * wraps the low 16 bits, (next & ~0xffff) | ((next + rel16) & 0xffff).
 * REX.W restores the 64-bit operand size and the ordinary decoding. */
/* As above for mode 64 or 32. In 32-bit protected mode the operand-size
 * prefix makes CALL/JMP/Jcc rel16 architecturally (EIP is truncated to 16
 * bits); the same SLEIGH target, keeping the upper bits of the next address,
 * is used. There is no REX prefix in 32-bit mode. */
/* The SSE instruction a 128-bit VEX one performs on (destination, last source)
 * once its first source is in the destination; 0 for any other instruction.
 * `three` tells the forms that have that separate first source. */
static inline unsigned xdc_x86_legacy_sse(unsigned name, bool *three)
{
    *three = false;
    switch (name) {
        case CDISASM_X86_NAME_VMOVD: return CDISASM_X86_NAME_MOVD;
        case CDISASM_X86_NAME_VMOVQ: return CDISASM_X86_NAME_MOVQ;
        case CDISASM_X86_NAME_VMOVAPS: return CDISASM_X86_NAME_MOVAPS;
        case CDISASM_X86_NAME_VMOVAPD: return CDISASM_X86_NAME_MOVAPD;
        case CDISASM_X86_NAME_VMOVUPS: return CDISASM_X86_NAME_MOVUPS;
        case CDISASM_X86_NAME_VMOVUPD: return CDISASM_X86_NAME_MOVUPD;
        case CDISASM_X86_NAME_VMOVDQU: return CDISASM_X86_NAME_MOVDQU;
        case CDISASM_X86_NAME_VMOVDQA: return CDISASM_X86_NAME_MOVDQA;
        case CDISASM_X86_NAME_VCOMISS: return CDISASM_X86_NAME_COMISS;
        case CDISASM_X86_NAME_VCOMISD: return CDISASM_X86_NAME_COMISD;
        case CDISASM_X86_NAME_VUCOMISS: return CDISASM_X86_NAME_UCOMISS;
        case CDISASM_X86_NAME_VUCOMISD: return CDISASM_X86_NAME_UCOMISD;
        case CDISASM_X86_NAME_VCVTTSD2SI: return CDISASM_X86_NAME_CVTTSD2SI;
        case CDISASM_X86_NAME_VCVTTSS2SI: return CDISASM_X86_NAME_CVTTSS2SI;
        case CDISASM_X86_NAME_VCVTPS2PD: return CDISASM_X86_NAME_CVTPS2PD;
        case CDISASM_X86_NAME_VCVTDQ2PD: return CDISASM_X86_NAME_CVTDQ2PD;
        case CDISASM_X86_NAME_VCVTDQ2PS: return CDISASM_X86_NAME_CVTDQ2PS;
        case CDISASM_X86_NAME_VPSHUFD: return CDISASM_X86_NAME_PSHUFD;
        case CDISASM_X86_NAME_VMOVMSKPD: return CDISASM_X86_NAME_MOVMSKPD;
        case CDISASM_X86_NAME_VMOVMSKPS: return CDISASM_X86_NAME_MOVMSKPS;
        default: break;
    }
    *three = true;
    switch (name) {
        case CDISASM_X86_NAME_VADDSS: return CDISASM_X86_NAME_ADDSS;
        case CDISASM_X86_NAME_VADDSD: return CDISASM_X86_NAME_ADDSD;
        case CDISASM_X86_NAME_VSUBSS: return CDISASM_X86_NAME_SUBSS;
        case CDISASM_X86_NAME_VSUBSD: return CDISASM_X86_NAME_SUBSD;
        case CDISASM_X86_NAME_VMULSS: return CDISASM_X86_NAME_MULSS;
        case CDISASM_X86_NAME_VMULSD: return CDISASM_X86_NAME_MULSD;
        case CDISASM_X86_NAME_VDIVSS: return CDISASM_X86_NAME_DIVSS;
        case CDISASM_X86_NAME_VDIVSD: return CDISASM_X86_NAME_DIVSD;
        case CDISASM_X86_NAME_VMAXSS: return CDISASM_X86_NAME_MAXSS;
        case CDISASM_X86_NAME_VMAXSD: return CDISASM_X86_NAME_MAXSD;
        case CDISASM_X86_NAME_VMINSS: return CDISASM_X86_NAME_MINSS;
        case CDISASM_X86_NAME_VMINSD: return CDISASM_X86_NAME_MINSD;
        case CDISASM_X86_NAME_VSQRTSS: return CDISASM_X86_NAME_SQRTSS;
        case CDISASM_X86_NAME_VSQRTSD: return CDISASM_X86_NAME_SQRTSD;
        case CDISASM_X86_NAME_VCVTSI2SD: return CDISASM_X86_NAME_CVTSI2SD;
        case CDISASM_X86_NAME_VCVTSI2SS: return CDISASM_X86_NAME_CVTSI2SS;
        case CDISASM_X86_NAME_VCVTSS2SD: return CDISASM_X86_NAME_CVTSS2SD;
        case CDISASM_X86_NAME_VCVTSD2SS: return CDISASM_X86_NAME_CVTSD2SS;
        case CDISASM_X86_NAME_VXORPS: return CDISASM_X86_NAME_XORPS;
        case CDISASM_X86_NAME_VXORPD: return CDISASM_X86_NAME_XORPD;
        case CDISASM_X86_NAME_VANDPS: return CDISASM_X86_NAME_ANDPS;
        case CDISASM_X86_NAME_VANDPD: return CDISASM_X86_NAME_ANDPD;
        case CDISASM_X86_NAME_VORPS: return CDISASM_X86_NAME_ORPS;
        case CDISASM_X86_NAME_VORPD: return CDISASM_X86_NAME_ORPD;
        case CDISASM_X86_NAME_VPXOR: return CDISASM_X86_NAME_PXOR;
        case CDISASM_X86_NAME_VPAND: return CDISASM_X86_NAME_PAND;
        case CDISASM_X86_NAME_VPOR: return CDISASM_X86_NAME_POR;
        case CDISASM_X86_NAME_VPADDD: return CDISASM_X86_NAME_PADDD;
        case CDISASM_X86_NAME_VPSUBD: return CDISASM_X86_NAME_PSUBD;
        case CDISASM_X86_NAME_VPMULLD: return CDISASM_X86_NAME_PMULLD;
        case CDISASM_X86_NAME_VPMAXSD: return CDISASM_X86_NAME_PMAXSD;
        case CDISASM_X86_NAME_VPMINSD: return CDISASM_X86_NAME_PMINSD;
        case CDISASM_X86_NAME_VADDPS: return CDISASM_X86_NAME_ADDPS;
        case CDISASM_X86_NAME_VSUBPS: return CDISASM_X86_NAME_SUBPS;
        case CDISASM_X86_NAME_VMULPS: return CDISASM_X86_NAME_MULPS;
        case CDISASM_X86_NAME_VSHUFPS: return CDISASM_X86_NAME_SHUFPS;
        case CDISASM_X86_NAME_VPSRLDQ: return CDISASM_X86_NAME_PSRLDQ;
        case CDISASM_X86_NAME_VUNPCKLPS: return CDISASM_X86_NAME_UNPCKLPS;
        case CDISASM_X86_NAME_VUNPCKLPD: return CDISASM_X86_NAME_UNPCKLPD;
        case CDISASM_X86_NAME_VPUNPCKLDQ: return CDISASM_X86_NAME_PUNPCKLDQ;
        case CDISASM_X86_NAME_VPUNPCKLQDQ: return CDISASM_X86_NAME_PUNPCKLQDQ;
        case CDISASM_X86_NAME_VMOVHLPS: return CDISASM_X86_NAME_MOVHLPS;
        case CDISASM_X86_NAME_VMOVLHPS: return CDISASM_X86_NAME_MOVLHPS;
        case CDISASM_X86_NAME_VMOVSS: return CDISASM_X86_NAME_MOVSS;
        case CDISASM_X86_NAME_VMOVSD: return CDISASM_X86_NAME_MOVSD;
        default: return 0;
    }
}
static inline bool xdc_x86_vex_xmm(const cdisasm_instruction *d)
{
    for (unsigned i = 0; i < d->operand_count; i++)
        if (d->opcode[i].size > 16 || (d->opcode[i].type == CDISASM_OPERAND_REGISTER && d->opcode[i].reg >= CDISASM_X86_REG_YMM0 && d->opcode[i].reg <= CDISASM_X86_REG_YMM15)) return false;
    return true;
}
/* Rewrite in place the VEX forms that name their destination as first source. */
static inline void xdc_x86_plain_sse(cdisasm_instruction *d)
{
    bool three;
    unsigned name = xdc_x86_legacy_sse(d->name_id, &three);
    if (!name || !xdc_x86_vex_xmm(d)) return;
    if (!three || d->operand_count == 2) {
        d->name_id = name;
        return;
    }
    cdisasm_opcode *p = d->opcode;
    if (d->operand_count < 3 || p[0].type != CDISASM_OPERAND_REGISTER || p[1].type != CDISASM_OPERAND_REGISTER) return;
    const bool zero = (name == CDISASM_X86_NAME_XORPS || name == CDISASM_X86_NAME_XORPD || name == CDISASM_X86_NAME_PXOR) && p[2].type == CDISASM_OPERAND_REGISTER && p[1].reg == p[2].reg;
    if (zero) p[1] = p[2] = p[0], p[2].access = CDISASM_OPERAND_ACCESS_READ;
    if (p[0].reg != p[1].reg) return;
    d->name_id = name;
    p[0].access |= CDISASM_OPERAND_ACCESS_READ;
    for (unsigned i = 1; i + 1 < d->operand_count; i++) p[i] = p[i + 1];
    d->operand_count--;
}
/* Real mode (16-bit). Code addresses are linear from the load segment, and
 * `segment` is the linear address of the code segment the bytes run in, so
 * address - segment is the instruction pointer.
 *   - A near relative target wraps in the segment: segment + (IP + rel mod 64K).
 *   - CALL FAR seg:off becomes a direct CALL of the linear address seg * 16 +
 *     off: the relocated segment word is the segment's value for load segment
 *     0, which is how the image is mapped.
 *   - CALL FAR through memory becomes a CALL whose operand is 4 bytes.
 *   - RETF becomes RET.
 * A far call or return keeps a mark (xdc_x86_far), for the two bytes more
 * that its return address takes. */
static inline bool xdc_x86_far(const cdisasm_instruction *d)
{
    return d->operand_count <= 1 && d->opcode[1].segment_reg == CDISASM_X86_REG_CS && (d->name_id == CDISASM_X86_NAME_CALL || d->name_id == CDISASM_X86_NAME_RET);
}
static inline uint32_t xdc_x86_decode_real(const uint8_t *code, size_t size, uint64_t address, uint64_t segment, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *d)
{
    uint32_t length = cdisasm_x86_decode(CDISASM_CPU_X86, 16, code, size, address, flags, d);
    if (!length || d->last_error_id) return length;
    if (d->name_id == CDISASM_X86_NAME_CALL || d->name_id == CDISASM_X86_NAME_RET) d->opcode[1].segment_reg = 0;
    if (d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE && (d->opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) {
        d->opcode[0].imm = segment + ((d->opcode[0].imm - segment) & UINT64_C(0xffff));
        d->branch_target = d->opcode[0].imm;
    } else if (d->name_id == CDISASM_X86_NAME_CALL_FAR && d->operand_count == 2 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE &&
               d->opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
        d->name_id = CDISASM_X86_NAME_CALL;
        d->opcode[0].imm = (d->opcode[1].imm & UINT64_C(0xffff)) * 16 + (d->opcode[0].imm & UINT64_C(0xffff));
        d->opcode[0].flags |= CDISASM_OPERAND_FLAG_PC_RELATIVE;
        d->branch_target = d->opcode[0].imm;
        d->operand_count = 1;
        memset(d->opcode + 1, 0, sizeof(d->opcode[1]));
        d->opcode[1].segment_reg = CDISASM_X86_REG_CS;
    } else if (d->name_id == CDISASM_X86_NAME_CALL_FAR && d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_MEMORY && d->opcode[0].size == 4) {
        d->name_id = CDISASM_X86_NAME_CALL;
        memset(d->opcode + 1, 0, sizeof(d->opcode[1]));
        d->opcode[1].segment_reg = CDISASM_X86_REG_CS;
    } else if (d->name_id == CDISASM_X86_NAME_RETF && d->operand_count <= 1) {
        d->name_id = CDISASM_X86_NAME_RET;
        memset(d->opcode + 1, 0, sizeof(d->opcode[1]));
        d->opcode[1].segment_reg = CDISASM_X86_REG_CS;
    }
    return length;
}
static inline uint32_t xdc_x86_decode_raw(unsigned mode, const uint8_t *code, size_t size, uint64_t address, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *d)
{
    /* Without a stated segment: the 64K the address lies in. */
    if (mode == 16) return xdc_x86_decode_real(code, size, address, address & ~UINT64_C(0xffff), flags, d);
    size_t at = 0;
    int operand16 = 0, wide = 0;
    while (at < size && at < 14) {
        uint8_t b = code[at];
        if (b == 0x66) operand16 = 1;
        else if (b != 0xf0 && b != 0xf2 && b != 0xf3 && b != 0x2e && b != 0x36 && b != 0x3e && b != 0x26 && b != 0x64 && b != 0x65 && b != 0x67) break;
        at++;
    }
    if (mode == 64 && at < size && (code[at] & 0xf0) == 0x40) {
        wide = (code[at] & 8) != 0;
        at++;
    }
    if (operand16 && !wide && at < size) {
        size_t opcode = code[at] == 0x0f ? 2 : 1;
        int relative = code[at] == 0xe8 || code[at] == 0xe9 || (opcode == 2 && at + 1 < size && (code[at + 1] & 0xf0) == 0x80);
        if (relative && at + opcode + 2 <= size) {
            size_t length = at + opcode + 2;
            int16_t rel = (int16_t)(uint16_t)(code[at + opcode] | (code[at + opcode + 1] << 8));
            uint64_t next = address + length;
            uint64_t target = (next & ~UINT64_C(0xffff)) | ((next + (uint64_t)(int64_t)rel) & UINT64_C(0xffff));
            /* Decode the equivalent rel32 form at this address for the
             * operation and operands, then restore the true length. */
            uint8_t form[6];
            size_t form_size = opcode + 4;
            uint32_t displacement = (uint32_t)(target - (address + form_size));
            form[0] = code[at];
            if (opcode == 2) form[1] = code[at + 1];
            for (unsigned k = 0; k < 4; k++) form[opcode + k] = (uint8_t)(displacement >> (8 * k));
            if (cdisasm_x86_decode(CDISASM_CPU_X86, mode, form, form_size, address, flags, d) != form_size || d->last_error_id) return 0;
            d->opcode_size = (uint32_t)length;
            d->branch_target = target;
            d->opcode[0].imm = target;
            return (uint32_t)length;
        }
    }
    return cdisasm_x86_decode(CDISASM_CPU_X86, mode, code, size, address, flags, d);
}
static inline uint32_t xdc_x86_decode(unsigned mode, const uint8_t *code, size_t size, uint64_t address, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *d)
{
    uint32_t length = xdc_x86_decode_raw(mode, code, size, address, flags, d);
    if (length) xdc_x86_plain_sse(d);
    return length;
}
static inline uint32_t xdc_x86_decode64(const uint8_t *code, size_t size, uint64_t address, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *d)
{
    return xdc_x86_decode(64, code, size, address, flags, d);
}
#endif
