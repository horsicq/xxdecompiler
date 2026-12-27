/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_x86_callee.h"
#include <cdisasm/cdisasm_x86.h>
#include <string.h>

/* 32-bit Watcom C: its 64-bit arithmetic routines and the registers its
 * bodies save. */

#define WATCOM_STATES 1024u
#define UNKNOWN INT32_MIN

/* The routines of 1.9 and 2.0, then those of 11.0. A register to register
 * instruction has two encodings and the libraries differ in which they use,
 * so both forms are compared as the one with the store direction. */
static const uint8_t multiply[] = {0x85, 0xd2, 0x75, 0x07, 0x85, 0xc9, 0x75, 0x03, 0xf7, 0xe3, 0xc3, 0x50, 0x52, 0xf7,
                                   0xe1, 0x89, 0xc1, 0x58, 0xf7, 0xe3, 0x01, 0xc1, 0x58, 0xf7, 0xe3, 0x01, 0xca, 0xc3};
static const uint8_t divide[] = {
    0x09, 0xc9, 0x75, 0x1a, 0x4b, 0x74, 0x16, 0x43, 0x39, 0xd3, 0x77, 0x09, 0x89, 0xc1, 0x89, 0xd0, 0x29, 0xd2, 0xf7, 0xf3, 0x91, 0xf7, 0xf3, 0x89, 0xd3, 0x89, 0xca, 0x29, 0xc9,
    0xc3, 0x39, 0xd1, 0x72, 0x1c, 0x75, 0x12, 0x39, 0xc3, 0x77, 0x0e, 0x29, 0xd8, 0x89, 0xc3, 0x29, 0xc9, 0x29, 0xd2, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xc3, 0x29, 0xc9, 0x29, 0xdb,
    0x93, 0x87, 0xca, 0xc3, 0x55, 0x56, 0x57, 0x29, 0xf6, 0x89, 0xf7, 0x89, 0xf5, 0x01, 0xdb, 0x11, 0xc9, 0x72, 0x13, 0x45, 0x39, 0xd1, 0x72, 0xf5, 0x77, 0x04, 0x39, 0xc3, 0x76,
    0xef, 0xf8, 0x11, 0xf6, 0x11, 0xff, 0x4d, 0x78, 0x22, 0xd1, 0xd9, 0xd1, 0xdb, 0x29, 0xd8, 0x19, 0xca, 0xf5, 0x72, 0xee, 0x01, 0xf6, 0x11, 0xff, 0x4d, 0x78, 0x0c, 0xd1, 0xe9,
    0xd1, 0xdb, 0x01, 0xd8, 0x11, 0xca, 0x73, 0xef, 0xeb, 0xdb, 0x01, 0xd8, 0x11, 0xca, 0x89, 0xc3, 0x89, 0xd1, 0x89, 0xf0, 0x89, 0xfa, 0x5f, 0x5e, 0x5d, 0xc3};
/* The calls inside are compared by where they lead: a divide as above. */
static const uint8_t divide_signed[] = {0x09, 0xd2, 0x78, 0x1e, 0x09, 0xc9, 0x78, 0x06, 0xe8, 0,    0,    0,    0,    0xc3, 0xf7, 0xd9, 0xf7, 0xdb, 0x83, 0xd9, 0x00, 0xe8,
                                        0,    0,    0,    0,    0xf7, 0xda, 0xf7, 0xd8, 0x83, 0xda, 0x00, 0xc3, 0xf7, 0xda, 0xf7, 0xd8, 0x83, 0xda, 0x00, 0x09, 0xc9, 0x79,
                                        0x14, 0xf7, 0xd9, 0xf7, 0xdb, 0x83, 0xd9, 0x00, 0xe8, 0,    0,    0,    0,    0xf7, 0xd9, 0xf7, 0xdb, 0x83, 0xd9, 0x00, 0xc3, 0xe8,
                                        0,    0,    0,    0,    0xf7, 0xd9, 0xf7, 0xdb, 0x83, 0xd9, 0x00, 0xf7, 0xda, 0xf7, 0xd8, 0x83, 0xda, 0x00, 0xc3};
static const uint8_t left[] = {0x89, 0xd9, 0x80, 0xe1, 0x3f, 0xf6, 0xc1, 0x20, 0x75, 0x06, 0x0f, 0xa5, 0xc2, 0xd3, 0xe0, 0xc3, 0x89, 0xc2, 0x80, 0xe9, 0x20, 0x31, 0xc0, 0xd3, 0xe2, 0xc3};
static const uint8_t logical[] = {0x89, 0xd9, 0x80, 0xe1, 0x3f, 0xf6, 0xc1, 0x20, 0x75, 0x06, 0x0f, 0xad, 0xd0, 0xd3, 0xea, 0xc3, 0x89, 0xd0, 0x83, 0xe9, 0x20, 0x31, 0xd2, 0xd3, 0xe8, 0xc3};
static const uint8_t arithmetic[] = {0x89, 0xd9, 0x80, 0xe1, 0x3f, 0xf6, 0xc1, 0x20, 0x75, 0x06, 0x0f, 0xad, 0xd0, 0xd3,
                                     0xfa, 0xc3, 0x89, 0xd0, 0x80, 0xe9, 0x20, 0xc1, 0xfa, 0x1f, 0xd3, 0xf8, 0xc3};
static const uint8_t left_11[] = {0x83, 0xe3, 0x3f, 0xf6, 0xc3, 0x60, 0x75, 0x08, 0x89, 0xd9, 0x0f, 0xa5, 0xc2, 0xd3,
                                  0xe0, 0xc3, 0x89, 0xd9, 0x89, 0xc2, 0x83, 0xe9, 0x20, 0x31, 0xc0, 0xd3, 0xe2, 0xc3};
static const uint8_t logical_11[] = {0x83, 0xe3, 0x3f, 0xf6, 0xc3, 0x60, 0x75, 0x08, 0x89, 0xd9, 0x0f, 0xad, 0xd0, 0xd3,
                                     0xea, 0xc3, 0x89, 0xd9, 0x89, 0xd0, 0x83, 0xe9, 0x20, 0x31, 0xd2, 0xd3, 0xe8, 0xc3};
static const uint8_t arithmetic_11[] = {0x83, 0xe3, 0x3f, 0xf6, 0xc3, 0x60, 0x75, 0x08, 0x89, 0xd9, 0x0f, 0xad, 0xd0, 0xd3, 0xfa,
                                        0xc3, 0x89, 0xd9, 0x89, 0xd0, 0x83, 0xe9, 0x20, 0xc1, 0xfa, 0x1f, 0xd3, 0xf8, 0xc3};

static bool same_body(const xdc_x86_image *image, uint64_t address, const uint8_t *body, size_t size)
{
    if (address < image->address || address - image->address >= image->size || image->size - (size_t)(address - image->address) < size) return false;
    const size_t offset = (size_t)(address - image->address);
    const uint8_t *p = image->code + offset;
    for (size_t i = 0; i < size; i++)
        if (image->valid && !image->valid[offset + i]) return false;
    for (size_t i = 0; i < size;) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, address + i, &d);
        if (!length || length > size - i) return false;
        /* 03/13/1b/23/2b/33/3b/0b/8b r, rm of two registers is 01.../89 rm, r. */
        if (length == 2 && p[i] != body[i] && (p[i] == (body[i] | 2)) && (body[i] == 0x89 || body[i] < 0x40) && (body[i] & 7) == 1 && p[i + 1] >= 0xc0 &&
            body[i + 1] == (0xc0 | (p[i + 1] & 7) << 3 | (p[i + 1] >> 3 & 7))) {
            i += 2;
            continue;
        }
        if (length == 5 && p[i] == 0xe8 && body[i] == 0xe8) {
            const uint32_t away = p[i + 1] | (uint32_t)p[i + 2] << 8 | (uint32_t)p[i + 3] << 16 | (uint32_t)p[i + 4] << 24;
            if (!same_body(image, (uint32_t)((uint32_t)address + (uint32_t)i + 5 + away), divide, sizeof(divide))) return false;
            i += 5;
            continue;
        }
        if (memcmp(p + i, body + i, length)) return false;
        i += length;
    }
    return true;
}
unsigned xdc_x86_watcom_helper(const xdc_x86_image *image, uint64_t address)
{
    static const struct {
        const uint8_t *bytes;
        size_t size;
        unsigned kind;
    } helpers[] = {{multiply, sizeof(multiply), XDC_X86_HELPER_WATCOM_MUL},
                   {divide, sizeof(divide), XDC_X86_HELPER_WATCOM_UDIV},
                   {divide_signed, sizeof(divide_signed), XDC_X86_HELPER_WATCOM_SDIV},
                   {left, sizeof(left), XDC_X86_HELPER_WATCOM_SHL},
                   {logical, sizeof(logical), XDC_X86_HELPER_WATCOM_LSHR},
                   {arithmetic, sizeof(arithmetic), XDC_X86_HELPER_WATCOM_ASHR},
                   {left_11, sizeof(left_11), XDC_X86_HELPER_WATCOM_SHL},
                   {logical_11, sizeof(logical_11), XDC_X86_HELPER_WATCOM_LSHR},
                   {arithmetic_11, sizeof(arithmetic_11), XDC_X86_HELPER_WATCOM_ASHR}};
    if (image->mode != 32 || !image->code) return 0;
    for (size_t k = 0; k < sizeof(helpers) / sizeof(*helpers); k++)
        if (same_body(image, address, helpers[k].bytes, helpers[k].size)) return helpers[k].kind;
    return 0;
}

static int whole(unsigned r)
{
    return r >= CDISASM_X86_REG_EAX && r <= CDISASM_X86_REG_EDI ? (int)(r - CDISASM_X86_REG_EAX) : -1;
}
static int part_of(unsigned r)
{
    if (r >= CDISASM_X86_REG_AX && r <= CDISASM_X86_REG_DI) return (int)(r - CDISASM_X86_REG_AX);
    if (r >= CDISASM_X86_REG_AL && r <= CDISASM_X86_REG_BL) return (int)(r - CDISASM_X86_REG_AL);
    if (r >= CDISASM_X86_REG_AH && r <= CDISASM_X86_REG_BH) return (int)(r - CDISASM_X86_REG_AH);
    return whole(r);
}
typedef struct path_state {
    uint64_t at;
    int32_t above; /* Bytes on the stack above the slot; negative once it is popped; or UNKNOWN. */
    int32_t frame; /* The same for the address EBP holds. */
    bool back;     /* The register has been popped back from the slot. */
    int32_t least; /* With ABOVE lost to an alignment, bytes the slot is above the stack pointer at least; or UNKNOWN. */
} path_state;
/* After the pop: an instruction that cannot change the register. */
static bool leaves(const cdisasm_instruction *d, int r)
{
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOV:
        case CDISASM_X86_NAME_MOVZX:
        case CDISASM_X86_NAME_MOVSX:
        case CDISASM_X86_NAME_LEA:
        case CDISASM_X86_NAME_ADD:
        case CDISASM_X86_NAME_SUB:
        case CDISASM_X86_NAME_XOR:
        case CDISASM_X86_NAME_AND:
        case CDISASM_X86_NAME_OR:
        case CDISASM_X86_NAME_CMP:
        case CDISASM_X86_NAME_TEST:
        case CDISASM_X86_NAME_NOP:
        case CDISASM_X86_NAME_INC:
        case CDISASM_X86_NAME_DEC:
        case CDISASM_X86_NAME_NEG:
        case CDISASM_X86_NAME_NOT:
        case CDISASM_X86_NAME_SHL:
        case CDISASM_X86_NAME_SHR:
        case CDISASM_X86_NAME_SAR:
        case CDISASM_X86_NAME_FLD:
        case CDISASM_X86_NAME_FSTP:
        case CDISASM_X86_NAME_FCHS:
        case CDISASM_X86_NAME_FILD:
        case CDISASM_X86_NAME_FST:
        case CDISASM_X86_NAME_FXCH:
        case CDISASM_X86_NAME_FABS:
        case CDISASM_X86_NAME_FADD:
        case CDISASM_X86_NAME_FADDP:
        case CDISASM_X86_NAME_FSUB:
        case CDISASM_X86_NAME_FSUBP:
        case CDISASM_X86_NAME_FSUBR:
        case CDISASM_X86_NAME_FSUBRP:
        case CDISASM_X86_NAME_FMUL:
        case CDISASM_X86_NAME_FMULP:
        case CDISASM_X86_NAME_FDIV:
        case CDISASM_X86_NAME_FDIVP:
        case CDISASM_X86_NAME_FDIVR:
        case CDISASM_X86_NAME_FDIVRP:
        case CDISASM_X86_NAME_FWAIT: break;
        case CDISASM_X86_NAME_IMUL:
            if (d->operand_count < 2) return false; /* That one writes EDX. */
            break;
        default: return false;
    }
    for (unsigned i = 0; i < d->operand_count; i++)
        if (d->opcode[i].type == CDISASM_OPERAND_REGISTER && (d->opcode[i].access & CDISASM_OPERAND_ACCESS_WRITE) && part_of(d->opcode[i].reg) == r) return false;
    return true;
}
/* ADD ESP, n close behind a call, with nothing that touches the stack before it. */
static bool caller_removes(const xdc_x86_image *image, uint64_t at)
{
    for (unsigned n = 0; n < 5; n++) {
        cdisasm_instruction d;
        const uint32_t size = xdc_x86_decode_at(image, at, &d);
        if (!size || (d.opcode_groups & CDISASM_GROUP_JUMP)) return false;
        for (unsigned i = 0; i < d.operand_count; i++) {
            const cdisasm_opcode *o = d.opcode + i;
            if (o->type == CDISASM_OPERAND_REGISTER && part_of(o->reg) == 4) return !i && d.name_id == CDISASM_X86_NAME_ADD && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE;
            if (o->type == CDISASM_OPERAND_MEMORY && (o->base_reg == CDISASM_X86_REG_ESP || o->index_reg == CDISASM_X86_REG_ESP)) return false;
        }
        switch (d.name_id) {
            case CDISASM_X86_NAME_MOV:
            case CDISASM_X86_NAME_MOVZX:
            case CDISASM_X86_NAME_MOVSX:
            case CDISASM_X86_NAME_LEA:
            case CDISASM_X86_NAME_ADD:
            case CDISASM_X86_NAME_SUB:
            case CDISASM_X86_NAME_IMUL:
            case CDISASM_X86_NAME_XOR:
            case CDISASM_X86_NAME_AND:
            case CDISASM_X86_NAME_OR:
            case CDISASM_X86_NAME_INC:
            case CDISASM_X86_NAME_DEC:
            case CDISASM_X86_NAME_NEG:
            case CDISASM_X86_NAME_NOT:
            case CDISASM_X86_NAME_SHL:
            case CDISASM_X86_NAME_SHR:
            case CDISASM_X86_NAME_SAR: break;
            default: return false; /* PUSH, POP, a call, or anything not known to leave the stack alone. */
        }
        at += size;
    }
    return false;
}
bool xdc_x86_watcom_saved(const xdc_x86_image *image, uint64_t at, int r, int32_t before, unsigned (*removes)(const xdc_x86_image *, uint64_t))
{
    path_state seen[WATCOM_STATES];
    uint32_t count = 0, done = 0, returns = 0;
    if (before == UNKNOWN) return false;
    seen[count++] = (path_state){at, 0, UNKNOWN, false, UNKNOWN};
    while (done < count) {
        path_state s = seen[done++];
        cdisasm_instruction d;
        uint64_t next[2];
        unsigned follow = 0;
        const uint32_t length = xdc_x86_decode_at(image, s.at, &d);
        if (!length) return false;
        const bool jump = (d.opcode_groups & CDISASM_GROUP_JUMP) != 0;
        const bool direct = d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE && (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE);
        const int first = d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER ? whole(d.opcode[0].reg) : -1;
        const int second = d.operand_count > 1 && d.opcode[1].type == CDISASM_OPERAND_REGISTER ? whole(d.opcode[1].reg) : -1;
        const bool constant = d.operand_count > 1 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE;
        if (d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2) continue;
        if (d.name_id == CDISASM_X86_NAME_RET) {
            /* The slot lies that far below the return address: what was
             * popped is this one and no other. */
            if (!s.back || s.above == UNKNOWN || -s.above != before + 4) return false;
            returns++;
            continue;
        }
        /* Whatever else reaches the slot uses its value or changes it. */
        for (unsigned i = 0; i < d.operand_count && !s.back; i++) {
            const cdisasm_opcode *o = d.opcode + i;
            if (o->type != CDISASM_OPERAND_MEMORY || o->index_reg || (o->base_reg != CDISASM_X86_REG_ESP && o->base_reg != CDISASM_X86_REG_EBP)) continue;
            const int32_t from = o->base_reg == CDISASM_X86_REG_ESP ? s.above : s.frame, by = (int32_t)o->imm, size = o->size ? (int32_t)o->size : 1;
            if (from == UNKNOWN) {
                if (o->base_reg == CDISASM_X86_REG_ESP && (s.least == UNKNOWN || by + size > s.least)) return false;
                continue;
            }
            if (by < from + 4 && by + size > from) return false;
        }
        next[follow++] = s.at + length;
        if (d.name_id == CDISASM_X86_NAME_PUSH) {
            if (s.above != UNKNOWN) s.above += 4;
            if (s.least != UNKNOWN) s.least += 4;
        } else if (d.name_id == CDISASM_X86_NAME_POP) {
            if (first < 0) return false;
            s.least = UNKNOWN;
            if (first == r) {
                if (s.back) return false;
                /* With the depth lost behind an indirect call, the return says
                 * whether this was the slot. */
                if (!s.above || s.above == UNKNOWN) s.back = true, s.above = 0;
            } else if (!s.above && !s.back) return false;
            if (s.above != UNKNOWN) s.above -= 4;
            if (first == 5) s.frame = UNKNOWN;
        } else if (d.name_id == CDISASM_X86_NAME_LEAVE) {
            s.above = s.frame == UNKNOWN ? UNKNOWN : s.frame - 4;
            s.frame = UNKNOWN;
            if (s.above != UNKNOWN && s.above < 0 && !s.back) return false;
        } else if (d.name_id == CDISASM_X86_NAME_CALL) {
            if (s.back) return false;
            if (!removes) return false;
            s.least = UNKNOWN;
            if (direct) {
                if (s.above != UNKNOWN) s.above -= (int32_t)removes(image, d.opcode[0].imm);
            } else {
                /* The caller removes the arguments, or the callee did. */
                if (!caller_removes(image, s.at + length)) s.above = UNKNOWN;
            }
            if (s.above != UNKNOWN && s.above < 0) return false;
        } else if (jump) {
            if (!direct) return false;
            if (d.name_id == CDISASM_X86_NAME_JMP) follow = 0;
            next[follow++] = d.opcode[0].imm;
        } else if (first == 4) {
            const int32_t amount = constant ? (int32_t)d.opcode[1].imm : 0;
            /* Aligning moves the stack pointer down only: the slot is at least as far above it. */
            s.least = d.name_id == CDISASM_X86_NAME_AND && constant ? s.above : UNKNOWN;
            if (d.name_id == CDISASM_X86_NAME_SUB && constant) s.above = s.above == UNKNOWN ? UNKNOWN : s.above + amount;
            else if (d.name_id == CDISASM_X86_NAME_ADD && constant) s.above = s.above == UNKNOWN ? UNKNOWN : s.above - amount;
            else if (d.name_id == CDISASM_X86_NAME_MOV && second == 5) s.above = s.frame;
            else if (d.name_id == CDISASM_X86_NAME_LEA && d.opcode[1].base_reg == CDISASM_X86_REG_EBP && !d.opcode[1].index_reg) s.above = s.frame == UNKNOWN ? UNKNOWN : s.frame - (int32_t)d.opcode[1].imm;
            else if (d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST) s.above = UNKNOWN;
            /* Dropped without a pop: a spill or room. */
            if (!s.back && s.above != UNKNOWN && s.above < 0) return false;
        } else {
            if (d.name_id == CDISASM_X86_NAME_MOV && second == 4 && first != 5 && (!s.above || s.above == UNKNOWN) && !s.back) return false;
            if (s.back && !leaves(&d, r)) return false;
            if (d.name_id == CDISASM_X86_NAME_MOV && first == 5 && second == 4) s.frame = s.above;
            else
                for (unsigned i = 0; i < d.operand_count; i++)
                    if (d.opcode[i].type == CDISASM_OPERAND_REGISTER && (d.opcode[i].access & CDISASM_OPERAND_ACCESS_WRITE) && part_of(d.opcode[i].reg) == 5) s.frame = UNKNOWN;
        }
        for (unsigned i = 0; i < follow; i++) {
            bool known = false;
            for (uint32_t k = 0; k < count && !known; k++) known = seen[k].at == next[i] && seen[k].above == s.above && seen[k].frame == s.frame && seen[k].back == s.back && seen[k].least == s.least;
            if (known) continue;
            if (count == WATCOM_STATES) return false;
            seen[count] = s;
            seen[count++].at = next[i];
        }
    }
    return returns != 0;
}
/* Registers EAX to EBX that some path from here reads before it writes them:
 * bit masks, and only evidence, for a path also ends at a call or a jump that
 * is not followed. */
uint32_t xdc_x86_watcom_live(const xdc_x86_image *image, uint64_t at)
{
    struct {
        uint64_t at;
        uint32_t written;
    } seen[WATCOM_STATES];
    uint32_t count = 1, done = 0, live = 0;
    seen[0].at = at;
    seen[0].written = 0;
    while (done < count) {
        uint32_t written = seen[done].written;
        const uint64_t here = seen[done++].at;
        cdisasm_instruction d;
        uint64_t next[2];
        unsigned follow = 0;
        const uint32_t length = xdc_x86_decode_at(image, here, &d);
        if (!length || written == 0xf) continue;
        const bool same = d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == d.opcode[1].reg &&
                          (d.name_id == CDISASM_X86_NAME_XOR || d.name_id == CDISASM_X86_NAME_SUB || d.name_id == CDISASM_X86_NAME_SBB);
        for (unsigned i = 0; i < d.operand_count && !same; i++) {
            const cdisasm_opcode *o = d.opcode + i;
            const int r = o->type == CDISASM_OPERAND_REGISTER && (o->access & CDISASM_OPERAND_ACCESS_READ) ? part_of(o->reg) : -1;
            const int base = o->type == CDISASM_OPERAND_MEMORY ? whole(o->base_reg) : -1, index = o->type == CDISASM_OPERAND_MEMORY ? whole(o->index_reg) : -1;
            if (r >= 0 && r < 4 && !(written >> r & 1)) live |= UINT32_C(1) << r;
            if (base >= 0 && base < 4 && !(written >> base & 1)) live |= UINT32_C(0x101) << base;
            /* Counted on alone, which half of a wider value never is. */
            if (r >= 0 && r < 4 && !i && !(written >> r & 1) && (d.name_id == CDISASM_X86_NAME_INC || d.name_id == CDISASM_X86_NAME_DEC || (d.name_id == CDISASM_X86_NAME_ADD && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)))
                live |= UINT32_C(0x100) << r;
            if (index >= 0 && index < 4 && !(written >> index & 1)) live |= UINT32_C(1) << index;
        }
        for (unsigned i = 0; i < d.operand_count; i++) {
            const int r = d.opcode[i].type == CDISASM_OPERAND_REGISTER && (d.opcode[i].access & CDISASM_OPERAND_ACCESS_WRITE) ? part_of(d.opcode[i].reg) : -1;
            if (r >= 0 && r < 4) written |= UINT32_C(1) << r; /* A part written ends the evidence as well. */
        }
        if (d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2) continue;
        /* Operands that are not stated: enough to end the evidence. */
        if (d.name_id == CDISASM_X86_NAME_CDQ || d.name_id == CDISASM_X86_NAME_MUL || d.name_id == CDISASM_X86_NAME_DIV || d.name_id == CDISASM_X86_NAME_IDIV || (d.name_id == CDISASM_X86_NAME_IMUL && d.operand_count == 1)) written |= 5;
        if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            if (d.operand_count != 1 || d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE || !(d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) continue;
            next[follow++] = d.opcode[0].imm;
        }
        if (d.name_id != CDISASM_X86_NAME_JMP) next[follow++] = here + length;
        for (unsigned i = 0; i < follow; i++) {
            bool known = false;
            for (uint32_t k = 0; k < count && !known; k++) known = seen[k].at == next[i] && !(seen[k].written & ~written);
            if (known || count == WATCOM_STATES) continue;
            seen[count].at = next[i];
            seen[count++].written = written;
        }
    }
    return live;
}
