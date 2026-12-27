/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_x86_handler.h"
#if XXDECOMPILER_ENABLE_X86
#include <string.h>

enum { HELPER_STEPS = 96, LINE_STEPS = 64, HELPER_WORK = 2000 };

bool xdc_x86_stores_handler(const cdisasm_instruction *d)
{
    for (unsigned i = 0; i < d->operand_count; i++) {
        const cdisasm_opcode *o = d->opcode + i;
        if (o->type == CDISASM_OPERAND_MEMORY && o->segment_reg == CDISASM_X86_REG_FS && !o->base_reg && !o->index_reg &&
            !(uint32_t)((o->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) ? o->address : o->imm) && (o->access & CDISASM_OPERAND_ACCESS_WRITE)) return true;
    }
    return false;
}
/* Borland's helper has the form with 16-bit addresses: MOV fs:[0],reg. Its length, or 0. */
static unsigned short_store(const xdc_x86_image *image, uint64_t address)
{
    static const uint8_t form[6] = {0x64, 0x67, 0x89, 0x06, 0, 0};
    if (address < image->address || address - image->address >= image->size || image->size - (size_t)(address - image->address) < sizeof(form)) return 0;
    const uint8_t *const p = image->code + (size_t)(address - image->address);
    for (unsigned i = 0; i < sizeof(form); i++)
        if ((image->valid && !image->valid[(size_t)(address - image->address) + i]) || (i == 3 ? p[i] & 0xc7 : p[i]) != form[i]) return 0;
    return sizeof(form);
}
static bool target_of(const cdisasm_instruction *d, uint64_t *target)
{
    if (d->operand_count != 1 || d->opcode[0].type != CDISASM_OPERAND_IMMEDIATE || !(d->opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) return false;
    *target = (uint32_t)d->opcode[0].imm;
    return true;
}
/* `work`: the instructions the whole search may still look at. */
static bool leaves_handler(const xdc_x86_image *image, uint64_t address, unsigned depth, unsigned *work)
{
    struct {
        uint64_t at;
        bool stored;
    } seen[HELPER_STEPS];
    size_t count = 1;
    bool any = false;
    seen[0].at = address;
    seen[0].stored = false;
    if (image->mode != 32) return false;
    for (size_t done = 0; done < count; done++) {
        cdisasm_instruction d;
        uint64_t next[2];
        unsigned follow = 0;
        bool stored = seen[done].stored;
        if (!*work) return false;
        --*work;
        if (seen[done].at < image->address || seen[done].at - image->address >= image->size || !xdc_x86_decode_at(image, seen[done].at, &d)) continue;
        if (short_store(image, seen[done].at) || xdc_x86_stores_handler(&d)) stored = !stored; /* What one path links in and out again is its own. */
        if (d.name_id == CDISASM_X86_NAME_RET) {
            any = any || stored;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_INT3) continue;
        if (d.name_id == CDISASM_X86_NAME_CALL) {
            if (depth == 2) return false; /* A helper calls no more than the check of a cookie and another helper. */
            if (target_of(&d, next) && leaves_handler(image, next[0], depth + 1, work)) stored = !stored;
        }
        if ((d.opcode_groups & CDISASM_GROUP_JUMP) && target_of(&d, next)) follow = 1;
        if (d.name_id != CDISASM_X86_NAME_JMP) next[follow++] = seen[done].at + d.opcode_size;
        for (unsigned i = 0; i < follow; i++) {
            size_t k = 0;
            while (k < count && (seen[k].at != next[i] || seen[k].stored != stored)) k++;
            if (k < count) continue;
            if (count == HELPER_STEPS) return any; /* No helper is this long. */
            seen[count].at = next[i];
            seen[count++].stored = stored;
        }
    }
    return any;
}
bool xdc_x86_handler_helper(const xdc_x86_image *image, uint64_t address)
{
    unsigned work = HELPER_WORK;
    return leaves_handler(image, address, 0, &work);
}
bool xdc_x86_installs_handler(const xdc_x86_image *image, uint64_t address)
{
    bool sized = false; /* EAX = a constant: the call of a stack probe may follow. */
    if (image->mode != 32) return false;
    for (unsigned step = 0; step < LINE_STEPS; step++) {
        cdisasm_instruction d;
        uint64_t target;
        if (address < image->address || address - image->address >= image->size || !xdc_x86_decode_at(image, address, &d)) return false;
        if (short_store(image, address) || xdc_x86_stores_handler(&d)) return true;
        if (d.name_id == CDISASM_X86_NAME_CALL) {
            if (!target_of(&d, &target)) return false;
            if (xdc_x86_handler_helper(image, target)) return true;
            if (!sized) return false;
        } else if (d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || (d.opcode_groups & CDISASM_GROUP_JUMP)) return false;
        sized = d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_EAX && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE;
        address += d.opcode_size;
    }
    return false;
}
#endif
