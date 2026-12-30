/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_DOS_FP_H
#define XXDECOMPILER_DOS_FP_H
#include <cdisasm/cdisasm_x86.h>
#include <stdbool.h>
#include <string.h>

static inline bool xxdecompiler_dos_fp_interrupt(const uint8_t *code, size_t size)
{
    return size >= 2 && code[0] == 0xcd && code[1] >= 0x34 && code[1] <= 0x3d;
}

/* The emulator replaces WAIT plus the x87 opcode with INT 34h to 3Bh.
 * Return the number of bytes in the file, including the interrupt. */
static inline uint32_t xxdecompiler_dos_decode_fp(const uint8_t *code, size_t size, uint64_t address, cdisasm_instruction *instruction)
{
    if (!xxdecompiler_dos_fp_interrupt(code, size)) return 0;
    cdisasm_x86_decode_flags flags = CDISASM_X86_DECODE_FLAGS_ALL_INITIALIZER;
    uint8_t op[15];
    if (size > sizeof(op) + 1) size = sizeof(op) + 1;
    memcpy(op, code + 1, size - 1);
    if (code[1] == 0x3d) {
        op[0] = 0x9b;
        size = 2;
    } else if (code[1] == 0x3c) {
        /* High two bits of the escape byte select DS, SS, CS or ES. */
        static const uint8_t segment[] = {0x3e, 0x36, 0x2e, 0x26};
        if (size < 4 || (code[2] & 0x38) != 0x18) return 0;
        op[0] = segment[code[2] >> 6];
        op[1] = code[2] | 0xc0;
    } else op[0] = 0xd8 + (code[1] - 0x34);
    const uint32_t n = cdisasm_x86_decode(CDISASM_CPU_X86, 16, op, size - 1, address + 1, &flags, instruction);
    if (!n || n >= size || instruction->last_error_id) return 0;
    /* The synthetic instruction is one byte shorter. Keep the original IP
     * and operand positions for control flow, relocation and diagnostics. */
    instruction->address = address;
    instruction->opcode_size = n + 1;
    instruction->encoding.prefix_size++;
    instruction->encoding.opcode_offset++;
    if (instruction->encoding.modrm_offset) instruction->encoding.modrm_offset++;
    if (instruction->encoding.displacement_size) instruction->encoding.displacement_offset++;
    return n + 1;
}
#endif
