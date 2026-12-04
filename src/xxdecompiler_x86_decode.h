/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_X86_DECODE_H
#define XXDECOMPILER_X86_DECODE_H
#include <cdisasm/cdisasm_x86.h>
#include <stdint.h>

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
static inline uint32_t xdc_x86_decode(unsigned mode, const uint8_t *code, size_t size, uint64_t address, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *d)
{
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
static inline uint32_t xdc_x86_decode64(const uint8_t *code, size_t size, uint64_t address, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *d)
{
    return xdc_x86_decode(64, code, size, address, flags, d);
}
#endif
