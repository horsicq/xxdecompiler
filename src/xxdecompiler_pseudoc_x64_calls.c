/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_x86_decode.h"
#include "xxdecompiler_pseudoc_x64_calls.h"
#include "xxdecompiler_pseudoc_x86_callee.h"
#include <cdisasm/cdisasm_x86.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static const unsigned call_argument_registers[6] = {7, 6, 2, 1, 8, 9};
/* The Microsoft x64 argument slots, as the lifter's variadic path reads them. */
static const unsigned microsoft_argument_registers[4] = {1, 2, 8, 9};
typedef struct call_scan {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address;
    cdisasm_instruction *instructions; /* Indexed by byte offset; opcode_size 0 when absent. */
    unsigned char *target;             /* A branch other than fallthrough enters here. */
    const uint64_t *call_returns;      /* Override addresses: a direct CALL/JMP that then returns. */
    size_t call_return_count;
    /* Stated call destinations (Ghidra `override dest ... CALL_CALL`): pairs of
     * instruction address and destination. The lifter takes the destination of
     * such a call from the statement rather than from the operand, so the scan
     * that reads its arguments must read the same destination -- otherwise an
     * indirect call whose destination is stated looks like no call site at all
     * and the callee's prototype is inferred from nothing. */
    const uint64_t *dest_overrides; /* address, target, address, target, ... */
    size_t dest_override_count;     /* Pairs. */
    unsigned mode;                  /* 64, 32 for x86-32, or 16 for real mode. */
    uint64_t segment;               /* Real mode: the code segment's linear address. */
    xdc_x86_cache *cache;           /* Or NULL. */
    bool dos_fp_emulator;
} call_scan;
static bool call_return_site(const call_scan *s, uint64_t address)
{
    for (size_t i = 0; i < s->call_return_count; i++)
        if (s->call_returns[i] == address) return true;
    return false;
}
/* The destination stated for the call at address, if one is. */
static bool stated_destination(const call_scan *s, uint64_t address, uint64_t *target)
{
    for (size_t i = 0; i < s->dest_override_count; i++)
        if (s->dest_overrides[i * 2] == address) {
            *target = s->dest_overrides[i * 2 + 1];
            return true;
        }
    return false;
}
/* GPR index in xxdecompiler_pseudoc_register order and accessed width. */
static int gpr(unsigned r, unsigned *bits, unsigned *shift)
{
    *shift = 0;
    if (r >= CDISASM_X86_REG_RAX && r <= CDISASM_X86_REG_R15) {
        *bits = 64;
        return (int)(r - CDISASM_X86_REG_RAX);
    }
    if (r >= CDISASM_X86_REG_EAX && r <= CDISASM_X86_REG_R15D) {
        *bits = 32;
        return (int)(r - CDISASM_X86_REG_EAX);
    }
    if (r >= CDISASM_X86_REG_AX && r <= CDISASM_X86_REG_R15W) {
        *bits = 16;
        return (int)(r - CDISASM_X86_REG_AX);
    }
    if (r >= CDISASM_X86_REG_AL && r <= CDISASM_X86_REG_BL) {
        *bits = 8;
        return (int)(r - CDISASM_X86_REG_AL);
    }
    if (r >= CDISASM_X86_REG_AH && r <= CDISASM_X86_REG_BH) {
        *bits = 8;
        *shift = 8;
        return (int)(r - CDISASM_X86_REG_AH);
    }
    if (r >= CDISASM_X86_REG_SPL && r <= CDISASM_X86_REG_R15B) {
        *bits = 8;
        return (int)(r - CDISASM_X86_REG_SPL + 4);
    }
    return -1;
}
static int xmm(unsigned r)
{
    return r >= CDISASM_X86_REG_XMM0 && r <= CDISASM_X86_REG_XMM15 ? (int)(r - CDISASM_X86_REG_XMM0) : -1;
}
/* Width of a scalar SSE value an instruction writes to its XMM destination. */
static unsigned scalar_float_bits(unsigned name)
{
    switch (name) {
        case CDISASM_X86_NAME_MOVSS:
        case CDISASM_X86_NAME_CVTSI2SS:
        case CDISASM_X86_NAME_CVTSD2SS:
        case CDISASM_X86_NAME_ADDSS:
        case CDISASM_X86_NAME_SUBSS:
        case CDISASM_X86_NAME_MULSS:
        case CDISASM_X86_NAME_DIVSS:
        case CDISASM_X86_NAME_ROUNDSS:
        case CDISASM_X86_NAME_SQRTSS:
        case CDISASM_X86_NAME_MINSS:
        case CDISASM_X86_NAME_MAXSS: return 32;
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_CVTSI2SD:
        case CDISASM_X86_NAME_CVTSS2SD:
        case CDISASM_X86_NAME_ADDSD:
        case CDISASM_X86_NAME_SUBSD:
        case CDISASM_X86_NAME_MULSD:
        case CDISASM_X86_NAME_DIVSD:
        case CDISASM_X86_NAME_ROUNDSD:
        case CDISASM_X86_NAME_SQRTSD: return 64;
        default: return 0;
    }
}
static const cdisasm_instruction *at(const call_scan *s, size_t off)
{
    return off < s->size && s->instructions[off].opcode_size ? s->instructions + off : NULL;
}
static bool direct(const cdisasm_instruction *d, uint64_t *target)
{
    if (d->operand_count != 1 || d->opcode[0].type != CDISASM_OPERAND_IMMEDIATE || !(d->opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) return false;
    *target = d->opcode[0].imm;
    return true;
}
static bool decoded_met(const void *user, uint64_t address, cdisasm_instruction *d)
{
    const cdisasm_instruction *const met = at((const call_scan *)user, (size_t)(address - ((const call_scan *)user)->address));
    if (met) *d = *met;
    return met != NULL;
}
static bool decode_all(call_scan *s, const char **error)
{
    size_t *queue = malloc(s->size * sizeof(*queue)), head = 0, tail = 0;
    unsigned char *queued = calloc(s->size, 1);
    if (!queue || !queued) {
        free(queue);
        free(queued);
        *error = "call prototype scan allocation failed";
        return false;
    }
    bool ok = true;
    queue[tail++] = 0;
    queued[0] = 1;
    while (ok && head < tail) {
        size_t off = queue[head++], available = s->size - off;
        if (available > 15) available = 15;
        if (s->valid)
            for (size_t i = 0; i < available; i++)
                if (!s->valid[off + i]) {
                    available = i;
                    break;
                }
        cdisasm_instruction *d = s->instructions + off;
        uint32_t length = !available ? 0
                                     : xdc_x86_cached_decode(s->cache, s->mode ? s->mode : 64, s->segment, s->dos_fp_emulator, s->code + off, available, s->address + off, d);
        /* Bytes after a noreturn call may be data: that path simply ends. */
        if (!length || d->last_error_id || length != d->opcode_size || length > available) {
            memset(d, 0, sizeof(*d));
            continue;
        }
        uint64_t target;
        bool jump = (d->opcode_groups & CDISASM_GROUP_JUMP) != 0;
        bool returns = call_return_site(s, s->address + off);
        xdc_x86_switch table;
        if (jump && !returns && !direct(d, &target) && xdc_x86_switch_at(s->cache, s->mode ? s->mode : 64, d, s->address, s->address + s->size, decoded_met, s, &table))
            for (uint32_t i = 0; i < table.count; i++) {
                if (!xdc_x86_switch_case(s->cache, &table, i, &target)) continue;
                const size_t next = (size_t)(target - s->address);
                if (target < s->address || next >= s->size) continue;
                s->target[next] = 1;
                if (!queued[next]) queued[next] = 1, queue[tail++] = next;
            }
        bool falls = !returns && d->name_id != CDISASM_X86_NAME_RET && !(jump && d->name_id == CDISASM_X86_NAME_JMP);
        /* As in the lifter: behind a breakpoint, and behind a call that ends a
         * function, stands another one, whose calls are not this one's. */
        if (d->name_id == CDISASM_X86_NAME_INT3 || (d->name_id == CDISASM_X86_NAME_INT && d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE && d->opcode[0].imm == 3)) falls = false;
        if ((!s->mode || s->mode == 64) && d->name_id == CDISASM_X86_NAME_CALL && xdc_x86_call_ends(s->code, s->valid, s->size, off + length)) falls = false;
        if (!returns && jump && direct(d, &target) && target >= s->address && target - s->address < s->size) {
            size_t next = (size_t)(target - s->address);
            s->target[next] = 1;
            if (!queued[next]) {
                queued[next] = 1;
                queue[tail++] = next;
            }
        }
        if (falls && off + length < s->size && !queued[off + length]) {
            queued[off + length] = 1;
            queue[tail++] = off + length;
        }
    }
    free(queue);
    free(queued);
    return ok;
}
static void *copy_of(const void *data, size_t size)
{
    void *copy = malloc(size ? size : 1);
    if (copy && size) memcpy(copy, data, size);
    return copy;
}
/* The instructions of the scan's code: from the cache when it holds this very
 * body, else decoded, and kept there if it is of a usual size. */
static bool open_scan(call_scan *s, const char *allocation, const char **error)
{
    xdc_x86_body *kept = s->size <= 1024u * 1024u ? xdc_x86_cached_bodies(s->cache) : NULL;
    const unsigned mode = s->mode ? s->mode : 64;
    for (unsigned i = 0; kept && i < 2; i++) {
        const xdc_x86_body b = kept[i];
        if (!b.instructions || b.size != s->size || b.address != s->address || b.mode != mode || b.dos_fp_emulator != s->dos_fp_emulator || b.segment != s->segment || b.call_return_count != s->call_return_count ||
            !b.valid != !s->valid || memcmp(b.code, s->code, s->size) || (b.valid && memcmp(b.valid, s->valid, s->size)) ||
            (b.call_return_count && memcmp(b.call_returns, s->call_returns, b.call_return_count * sizeof(*b.call_returns))))
            continue;
        kept[i] = kept[0];
        kept[0] = b;
        s->instructions = b.instructions;
        s->target = b.target;
        return true;
    }
    s->instructions = calloc(s->size, sizeof(*s->instructions));
    s->target = calloc(s->size, 1);
    if (!s->instructions || !s->target) {
        *error = allocation;
        return false;
    }
    if (!decode_all(s, error)) return false;
    if (kept) {
        xdc_x86_body b = {copy_of(s->code, s->size), s->valid ? copy_of(s->valid, s->size) : NULL, copy_of(s->call_returns, s->call_return_count * sizeof(*s->call_returns)),
                          s->size, s->call_return_count, s->address, s->segment, mode, NULL, NULL, s->dos_fp_emulator};
        if (b.code && b.call_returns && (b.valid || !s->valid)) {
            b.instructions = s->instructions;
            b.target = s->target;
            xdc_x86_body_clear(kept + 1);
            kept[1] = kept[0];
            kept[0] = b;
        } else xdc_x86_body_clear(&b);
    }
    return true;
}
static void close_scan(call_scan *s)
{
    const xdc_x86_body *kept = xdc_x86_cached_bodies(s->cache);
    if (s->instructions && kept && kept[0].instructions == s->instructions) return; /* The cache's. */
    free(s->instructions);
    free(s->target);
}
/* Whether GPR reg holds a 64-bit LEA address at instruction offset end,
 * following full-width register copies backwards within one basic block.
 * A SysV callee-saved register keeps its value across an intervening call. */
static bool lea_value(const call_scan *s, size_t end, int reg, unsigned depth)
{
    size_t current = end;
    unsigned steps = 0;
    bool preserved = reg == 3 || reg == 5 || (reg >= 12 && reg <= 15);
    while (depth < 4 && !s->target[current] && current && steps++ < 256) {
        const cdisasm_instruction *p = NULL;
        for (size_t back = 1; back <= 15 && back <= current; back++) {
            const cdisasm_instruction *c = at(s, current - back);
            if (c && c->opcode_size == back) {
                p = c;
                break;
            }
        }
        if (!p || (p->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_RETURN))) return false;
        current -= p->opcode_size;
        if ((p->opcode_groups & CDISASM_GROUP_CALL) || p->name_id == CDISASM_X86_NAME_CALL) {
            if (!preserved) return false;
            continue;
        }
        for (unsigned i = 0; i < p->operand_count; i++) {
            const cdisasm_opcode *o = p->opcode + i;
            if (o->type != CDISASM_OPERAND_REGISTER || !(o->access & CDISASM_OPERAND_ACCESS_WRITE)) continue;
            unsigned bits, shift;
            if (gpr(o->reg, &bits, &shift) != reg) continue;
            if (p->name_id == CDISASM_X86_NAME_LEA && bits == 64 && !shift) return true;
            if (p->name_id == CDISASM_X86_NAME_MOV && bits == 64 && p->operand_count == 2 && i == 0 && p->opcode[1].type == CDISASM_OPERAND_REGISTER) {
                unsigned from_bits, from_shift;
                int from = gpr(p->opcode[1].reg, &from_bits, &from_shift);
                return from >= 0 && from_bits == 64 && lea_value(s, current, from, depth + 1);
            }
            return false;
        }
    }
    return false;
}
/* Latest write to each argument register within the call's basic block. */
/* Every branch entering offset is a forward conditional jump from an
 * earlier instruction of the same straight-line region (ending at call). */
static bool forward_target(const call_scan *s, size_t offset, size_t call)
{
    for (size_t i = 0; i < s->size; i++) {
        const cdisasm_instruction *d = s->instructions + i;
        uint64_t target;
        if (!d->opcode_size || !(d->opcode_groups & CDISASM_GROUP_JUMP) || !direct(d, &target) || target != s->address + offset) continue;
        if (i >= offset || d->name_id == CDISASM_X86_NAME_JMP) return false;
    }
    (void)call;
    return true;
}
static void arguments(const call_scan *s, size_t call, unsigned gpr_bits[16], unsigned xmm_bits[16], bool gpr_address[16])
{
    size_t current = call;
    unsigned steps = 0;
    bool xmm_read[16] = {0};
    while ((!s->target[current] || forward_target(s, current, call)) && current && steps++ < 256) {
        const cdisasm_instruction *p = NULL;
        for (size_t back = 1; back <= 15 && back <= current; back++) {
            const cdisasm_instruction *c = at(s, current - back);
            if (c && c->opcode_size == back) {
                p = c;
                break;
            }
        }
        if (!p || (p->opcode_groups & (CDISASM_GROUP_RETURN | CDISASM_GROUP_CALL)) || p->name_id == CDISASM_X86_NAME_CALL) return;
        /* A forward conditional jump landing inside the walked region keeps
         * the region straight-line; any other branch ends it. */
        if (p->opcode_groups & CDISASM_GROUP_JUMP) {
            uint64_t target;
            if (p->name_id == CDISASM_X86_NAME_JMP || !direct(p, &target) || target < s->address + current || target > s->address + call) return;
        }
        current -= p->opcode_size;
        /* An SSE value consumed by another instruction before the call is a
         * scratch computation (Ghidra excludes it from the parameters). */
        for (unsigned i = 0; i < p->operand_count; i++) {
            const cdisasm_opcode *o = p->opcode + i;
            int x;
            if (o->type == CDISASM_OPERAND_REGISTER && (o->access & CDISASM_OPERAND_ACCESS_READ) && !(o->access & CDISASM_OPERAND_ACCESS_WRITE) &&
                (x = xmm(o->reg)) >= 0 && !xmm_bits[x])
                xmm_read[x] = true;
        }
        for (unsigned i = 0; i < p->operand_count; i++) {
            const cdisasm_opcode *o = p->opcode + i;
            if (o->type != CDISASM_OPERAND_REGISTER || !(o->access & CDISASM_OPERAND_ACCESS_WRITE)) continue;
            unsigned bits, shift;
            int r = gpr(o->reg, &bits, &shift);
            if (r >= 0 && !shift && !gpr_bits[r]) {
                gpr_bits[r] = bits;
                gpr_address[r] = p->name_id == CDISASM_X86_NAME_LEA && bits == 64;
                if (!gpr_address[r] && p->name_id == CDISASM_X86_NAME_MOV && bits == 64 && i == 0 && p->operand_count == 2 &&
                    p->opcode[1].type == CDISASM_OPERAND_REGISTER) {
                    unsigned from_bits, from_shift;
                    int from = gpr(p->opcode[1].reg, &from_bits, &from_shift);
                    gpr_address[r] = from >= 0 && from_bits == 64 && lea_value(s, current, from, 0);
                }
            }
            int x = xmm(o->reg);
            unsigned width = scalar_float_bits(p->name_id);
            if (x >= 0 && !xmm_bits[x]) xmm_bits[x] = width && !xmm_read[x] ? width : UINT_MAX; /* UINT_MAX: written, not a scalar float argument. */
        }
    }
}
static unsigned implicit_accumulator_read(const cdisasm_instruction *d)
{
    switch (d->name_id) {
        case CDISASM_X86_NAME_CBW: return 8;
        case CDISASM_X86_NAME_CWDE:
        case CDISASM_X86_NAME_CWD: return 16;
        case CDISASM_X86_NAME_CDQE:
        case CDISASM_X86_NAME_CDQ: return 32;
        case CDISASM_X86_NAME_CQO: return 64;
        case CDISASM_X86_NAME_MUL:
        case CDISASM_X86_NAME_DIV:
        case CDISASM_X86_NAME_IDIV: return d->operand_count == 1 ? d->opcode[0].size * 8u : 64u;
        case CDISASM_X86_NAME_IMUL: return d->operand_count == 1 ? d->opcode[0].size * 8u : 0u;
        default: return 0;
    }
}
typedef struct use_state {
    unsigned bits;
    bool is_float;
} use_state;
/* Widest observation of the call result on paths before its overwrite. */
static void result_uses(const call_scan *s, size_t start, unsigned caller_bits, bool caller_float, unsigned char *seen, use_state *use, unsigned depth, bool xmm_gone)
{
    size_t off = start;
    for (unsigned steps = 0; steps < 4096 && depth < 64; steps++) {
        const cdisasm_instruction *d = at(s, off);
        if (!d) {
            use->bits = 64;
            return;
        }
        if (seen[off]) return;
        seen[off] = 1;
        unsigned implicit = implicit_accumulator_read(d);
        if (implicit && implicit > use->bits) use->bits = implicit;
        bool written = false, xmm_written = false;
        bool zero_idiom = (d->name_id == CDISASM_X86_NAME_XOR || d->name_id == CDISASM_X86_NAME_SUB) && d->operand_count == 2 &&
                          d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[1].type == CDISASM_OPERAND_REGISTER && d->opcode[0].reg == d->opcode[1].reg;
        /* GCC clears XMM0 before it converts EAX into it: no read of it, and EAX is still to come. */
        const bool cleared = (d->name_id == CDISASM_X86_NAME_PXOR || d->name_id == CDISASM_X86_NAME_XORPS || d->name_id == CDISASM_X86_NAME_XORPD) && d->operand_count == 2 &&
                             d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[1].type == CDISASM_OPERAND_REGISTER && d->opcode[0].reg == d->opcode[1].reg;
        const bool converted = (d->name_id == CDISASM_X86_NAME_CVTSI2SD || d->name_id == CDISASM_X86_NAME_CVTSI2SS) && d->operand_count == 2 && d->opcode[0].type == CDISASM_OPERAND_REGISTER;
        if ((cleared || converted) && xmm(d->opcode[0].reg) == 0) xmm_gone = true;
        for (unsigned i = 0; i < d->operand_count; i++) {
            const cdisasm_opcode *o = d->opcode + i;
            unsigned bits, shift;
            if (o->type == CDISASM_OPERAND_MEMORY) {
                if (gpr(o->base_reg, &bits, &shift) == 0 || gpr(o->index_reg, &bits, &shift) == 0)
                    if (use->bits < 64) use->bits = 64;
                continue;
            }
            if (o->type != CDISASM_OPERAND_REGISTER) continue;
            if (gpr(o->reg, &bits, &shift) == 0) {
                if ((o->access & CDISASM_OPERAND_ACCESS_READ) && !zero_idiom && bits + shift > use->bits) use->bits = bits + shift;
                if ((o->access & CDISASM_OPERAND_ACCESS_WRITE) && bits >= (s->mode == 16 ? 16u : 32u) && !shift) written = true;
            }
            if (xmm(o->reg) == 0 && !xmm_gone) {
                if ((o->access & CDISASM_OPERAND_ACCESS_READ) && !zero_idiom) {
                    unsigned width = scalar_float_bits(d->name_id);
                    use->is_float = true;
                    if ((width ? width : 64) > use->bits) use->bits = width ? width : 64;
                }
                if ((o->access & CDISASM_OPERAND_ACCESS_WRITE) && !(o->access & CDISASM_OPERAND_ACCESS_READ)) xmm_written = true;
            }
        }
        if (written || xmm_written || d->name_id == CDISASM_X86_NAME_CALL) return;
        if (d->name_id == CDISASM_X86_NAME_RET) {
            if (caller_bits && caller_bits > use->bits && !(caller_float && xmm_gone)) {
                use->bits = caller_bits;
                use->is_float = caller_float;
            }
            return;
        }
        uint64_t target;
        if (d->opcode_groups & CDISASM_GROUP_JUMP) {
            if (!direct(d, &target) || target < s->address || target - s->address >= s->size) {
                use->bits = 64;
                return;
            }
            size_t next = (size_t)(target - s->address);
            if (d->name_id == CDISASM_X86_NAME_JMP) {
                off = next;
                continue;
            }
            result_uses(s, next, caller_bits, caller_float, seen, use, depth + 1, xmm_gone);
        }
        off += d->opcode_size;
    }
}
static bool direct_call_targets_in(unsigned mode, uint64_t segment, bool dos_fp_emulator, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                   size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache);
static bool direct_call_targets(unsigned mode, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache)
{
    return direct_call_targets_in(mode, 0, false, code, code_valid, code_size, address, call_returns, call_return_count, targets, capacity, count, error, cache);
}
bool xdc_x86_real_direct_call_targets(uint64_t segment, bool dos_fp_emulator, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                      size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache)
{
    return direct_call_targets_in(16, segment, dos_fp_emulator, code, code_valid, code_size, address, call_returns, call_return_count, targets, capacity, count, error, cache);
}
static bool direct_call_targets_in(unsigned mode, uint64_t segment, bool dos_fp_emulator, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                   size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!count || (capacity && !targets) || !code || !code_size || code_size > 16u * 1024u * 1024u) {
        *error = "invalid call target scan input";
        return false;
    }
    *count = 0;
    call_scan s;
    memset(&s, 0, sizeof(s));
    s.code = code;
    s.valid = code_valid;
    s.size = code_size;
    s.address = address;
    s.call_returns = call_returns;
    s.call_return_count = call_return_count;
    s.mode = mode;
    s.segment = segment;
    s.dos_fp_emulator = dos_fp_emulator;
    s.cache = cache;
    bool ok = open_scan(&s, "call target scan allocation failed", error);
    for (size_t off = 0; ok && off < code_size; off++) {
        const cdisasm_instruction *d = at(&s, off);
        uint64_t callee;
        bool seen = false;
        if (!d || (d->name_id != CDISASM_X86_NAME_CALL && !(d->name_id == CDISASM_X86_NAME_JMP && call_return_site(&s, address + off))) || !direct(d, &callee)) continue;
        for (size_t i = 0; i < *count; i++)
            if (targets[i] == callee) seen = true;
        if (seen) continue;
        if (*count >= capacity) {
            *error = "too many distinct direct call targets";
            ok = false;
            break;
        }
        targets[(*count)++] = callee;
    }
    close_scan(&s);
    if (!ok) *count = 0;
    return ok;
}
bool xdc_x64_direct_call_targets(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache)
{
    return direct_call_targets(64, code, code_valid, code_size, address, call_returns, call_return_count, targets, capacity, count, error, cache);
}
bool xdc_x86_direct_call_targets(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error, xdc_x86_cache *cache)
{
    return direct_call_targets(32, code, code_valid, code_size, address, call_returns, call_return_count, targets, capacity, count, error, cache);
}
bool xdc_x64_call_site_registers(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t site_address, unsigned gpr_bits[16], unsigned xmm_bits[16], const char **error, xdc_x86_cache *cache)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!gpr_bits || !xmm_bits || !code || !code_size || code_size > 16u * 1024u * 1024u || site_address < address || site_address - address >= code_size) {
        *error = "invalid call site scan input";
        return false;
    }
    memset(gpr_bits, 0, 16 * sizeof(*gpr_bits));
    memset(xmm_bits, 0, 16 * sizeof(*xmm_bits));
    call_scan s;
    memset(&s, 0, sizeof(s));
    s.code = code;
    s.valid = code_valid;
    s.size = code_size;
    s.address = address;
    s.call_returns = call_returns;
    s.call_return_count = call_return_count;
    s.cache = cache;
    bool ok = open_scan(&s, "call site scan allocation failed", error);
    size_t site = (size_t)(site_address - address);
    bool pointers[16] = {0};
    if (ok && !at(&s, site)) {
        *error = "call site is not reachable decoded code";
        ok = false;
    }
    if (ok) arguments(&s, site, gpr_bits, xmm_bits, pointers);
    close_scan(&s);
    return ok;
}
bool xdc_x64_infer_call_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                  size_t call_return_count, uint64_t target, unsigned caller_return_bits, bool caller_return_float,
                                  const unsigned caller_parameter_bits[16], bool microsoft, const uint64_t *dest_overrides, size_t dest_override_count,
                                  xdc_x64_call_prototype *out, const char **error, xdc_x86_cache *cache)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!out) {
        *error = "missing call prototype output";
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (!code || !code_size || code_size > 16u * 1024u * 1024u) {
        *error = "invalid call prototype scan input";
        return false;
    }
    call_scan s;
    memset(&s, 0, sizeof(s));
    s.code = code;
    s.valid = code_valid;
    s.size = code_size;
    s.address = address;
    s.call_returns = call_returns;
    s.call_return_count = call_return_count;
    s.dest_overrides = dest_overrides;
    s.dest_override_count = dest_overrides ? dest_override_count : 0;
    s.cache = cache;
    unsigned char *seen = calloc(code_size, 1);
    bool ok = seen != NULL;
    if (!ok) *error = "call prototype scan allocation failed";
    if (ok) ok = open_scan(&s, "call prototype scan allocation failed", error);
    for (size_t off = 0; ok && off < code_size; off++) {
        const cdisasm_instruction *d = at(&s, off);
        uint64_t callee;
        bool tail = d && d->name_id == CDISASM_X86_NAME_JMP && call_return_site(&s, address + off);
        if (!d || (d->name_id != CDISASM_X86_NAME_CALL && !tail)) continue;
        if (!stated_destination(&s, address + off, &callee) && !direct(d, &callee)) continue;
        if (callee != target) continue;
        unsigned gpr_bits[16] = {0}, xmm_bits[16] = {0};
        bool gpr_address[16] = {0};
        arguments(&s, off, gpr_bits, xmm_bits, gpr_address);
        if (microsoft) {
            unsigned slots = 0;
            for (unsigned i = 0; i < 4; i++) {
                unsigned reg = microsoft_argument_registers[i];
                bool scalar = xmm_bits[i] && xmm_bits[i] != UINT_MAX;
                if (gpr_bits[reg] && scalar) {
                    *error = "ambiguous Microsoft x64 argument slot class";
                    ok = false;
                    break;
                }
                if (gpr_bits[reg] || scalar) slots = i + 1;
            }
            if (!ok) break;
            for (unsigned i = 0; i < slots; i++) {
                unsigned reg = microsoft_argument_registers[i];
                bool scalar = xmm_bits[i] && xmm_bits[i] != UINT_MAX;
                unsigned bits = scalar                                                ? xmm_bits[i]
                                : gpr_bits[reg]                                       ? gpr_bits[reg]
                                : caller_parameter_bits && caller_parameter_bits[reg] ? caller_parameter_bits[reg]
                                                                                      : 64;
                if (i < out->slot_count && out->slot_bits[i] && out->slot_float[i] != scalar) {
                    *error = "conflicting Microsoft x64 argument slot class";
                    ok = false;
                    break;
                }
                out->slot_float[i] = scalar;
                if (bits > out->slot_bits[i]) out->slot_bits[i] = bits;
                out->slot_pointer[i] = (out->sites == 0 || out->slot_pointer[i] || i >= out->slot_count) && !scalar && gpr_address[reg];
            }
            if (!ok) break;
            for (unsigned i = slots; i < out->slot_count; i++) out->slot_pointer[i] = false;
            if (slots > out->slot_count) out->slot_count = slots;
        } else {
            unsigned count = 0;
            for (unsigned i = 0; i < 6; i++)
                if (gpr_bits[call_argument_registers[i]]) count = i + 1;
            for (unsigned i = 0; i < count; i++) {
                unsigned reg = call_argument_registers[i];
                unsigned bits = gpr_bits[reg] ? gpr_bits[reg] : caller_parameter_bits && caller_parameter_bits[reg] ? caller_parameter_bits[reg] : 64;
                if (bits > out->integer_bits[i]) out->integer_bits[i] = bits;
                out->integer_pointer[i] = (out->sites == 0 || out->integer_pointer[i] || i >= out->integer_count) && gpr_address[reg];
            }
            for (unsigned i = count; i < out->integer_count; i++) out->integer_pointer[i] = false;
            if (count > out->integer_count) out->integer_count = count;
            unsigned floats = 0;
            for (unsigned i = 0; i < 8; i++)
                if (xmm_bits[i] && xmm_bits[i] != UINT_MAX) floats = i + 1;
                else break;
            for (unsigned i = 0; i < floats; i++)
                if (xmm_bits[i] > out->float_bits[i]) out->float_bits[i] = xmm_bits[i];
            if (floats > out->float_count) out->float_count = floats;
        }
        use_state use = {0, false};
        memset(seen, 0, code_size);
        /* A call that then returns hands its result straight back. */
        if (call_return_site(&s, address + off)) {
            use.bits = caller_return_bits;
            use.is_float = caller_return_float;
        } else result_uses(&s, off + d->opcode_size, caller_return_bits, caller_return_float, seen, &use, 0, false);
        if (use.bits > out->return_bits) {
            out->return_bits = use.bits;
            out->return_float = use.is_float;
        }
        out->sites++;
    }
    if (ok && out->return_bits) {
        unsigned b = out->return_bits;
        out->return_bits = out->return_float ? (b <= 32 ? 32 : 64) : b <= 8 ? 8 : b <= 16 ? 16 : b <= 32 ? 32 : 64;
    }
    close_scan(&s);
    free(seen);
    if (!ok) memset(out, 0, sizeof(*out));
    return ok;
}

/* x86-32 cdecl: arguments are the 4-byte slots the call's own straight-line
 * segment writes at the call's ESP + 4k, by PUSH (the latest push is slot 0)
 * or by MOV to [ESP + 4k]. Slots must be contiguous from 0. The result is the
 * widest EAX read after the call before an overwrite, as for x64. */
static bool x86_infer_call_prototype(unsigned mode, uint64_t segment, bool dos_fp_emulator, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                     size_t call_return_count, uint64_t target, unsigned caller_return_bits, xdc_x86_call_prototype *out, const char **error, xdc_x86_cache *cache);
bool xdc_x86_infer_call_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                  size_t call_return_count, uint64_t target, unsigned caller_return_bits, xdc_x86_call_prototype *out, const char **error, xdc_x86_cache *cache)
{
    return x86_infer_call_prototype(32, 0, false, code, code_valid, code_size, address, call_returns, call_return_count, target, caller_return_bits, out, error, cache);
}
/* Real mode: the slots are words, written by PUSH alone (nothing is addressed
 * through SP); PUSH CS before a near call is the call's own. */
bool xdc_x86_real_infer_call_prototype(uint64_t segment, bool dos_fp_emulator, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                       size_t call_return_count, uint64_t target, unsigned caller_return_bits, xdc_x86_call_prototype *out, const char **error, xdc_x86_cache *cache)
{
    return x86_infer_call_prototype(16, segment, dos_fp_emulator, code, code_valid, code_size, address, call_returns, call_return_count, target, caller_return_bits, out, error, cache);
}
static bool x86_infer_call_prototype(unsigned mode, uint64_t segment, bool dos_fp_emulator, const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                     size_t call_return_count, uint64_t target, unsigned caller_return_bits, xdc_x86_call_prototype *out, const char **error, xdc_x86_cache *cache)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!out) {
        *error = "missing call prototype output";
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (!code || !code_size || code_size > 16u * 1024u * 1024u) {
        *error = "invalid call prototype scan input";
        return false;
    }
    call_scan s;
    memset(&s, 0, sizeof(s));
    s.code = code;
    s.valid = code_valid;
    s.size = code_size;
    s.address = address;
    s.call_returns = call_returns;
    s.call_return_count = call_return_count;
    s.mode = mode;
    s.segment = segment;
    s.dos_fp_emulator = dos_fp_emulator;
    s.cache = cache;
    unsigned char *seen = calloc(code_size, 1);
    bool ok = seen != NULL;
    if (!ok) *error = "call prototype scan allocation failed";
    if (ok) ok = open_scan(&s, "call prototype scan allocation failed", error);
    for (size_t off = 0; ok && off < code_size; off++) {
        const cdisasm_instruction *d = at(&s, off);
        uint64_t callee;
        bool tail = d && d->name_id == CDISASM_X86_NAME_JMP && call_return_site(&s, address + off);
        if (!d || (d->name_id != CDISASM_X86_NAME_CALL && !tail) || !direct(d, &callee) || callee != target) continue;
        /* The bytes the caller takes off the stack after the call. */
        size_t after = off + d->opcode_size;
        uint64_t removed = 0, own = 0; /* own: without the registers the function gives back. */
        bool giving = false;
        for (const cdisasm_instruction *p; after < code_size && (p = at(&s, after)) != NULL; after += p->opcode_size) {
            unsigned bits, shift;
            const bool on_esp = p->operand_count >= 1 && p->opcode[0].type == CDISASM_OPERAND_REGISTER && gpr(p->opcode[0].reg, &bits, &shift) == 4;
            if (p->name_id == CDISASM_X86_NAME_ADD && on_esp && p->operand_count == 2 && p->opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
                removed += p->opcode[1].imm;
                if (!giving) own += p->opcode[1].imm;
                break;
            }
            /* Watcom can save the word result before releasing the
             * arguments. Count the following adjustment on this path. */
            if (mode == 16 && after == off + d->opcode_size && p->name_id == CDISASM_X86_NAME_MOV && p->operand_count == 2 &&
                p->opcode[0].type == CDISASM_OPERAND_REGISTER && p->opcode[0].reg == CDISASM_X86_REG_DX &&
                p->opcode[1].type == CDISASM_OPERAND_REGISTER && p->opcode[1].reg == CDISASM_X86_REG_AX &&
                !s.target[after] && after + p->opcode_size < code_size && !s.target[after + p->opcode_size]) continue;
            if (p->name_id == CDISASM_X86_NAME_NOP) continue;
            if (p->name_id != CDISASM_X86_NAME_POP) break;
            giving = giving || p->operand_count != 1 || p->opcode[0].type != CDISASM_OPERAND_REGISTER || gpr(p->opcode[0].reg, &bits, &shift) > 2;
            if (!giving) own += mode / 8;
            removed += mode / 8;
        }
        /* Walk back through this segment: the instructions starting at each
         * earlier offset whose fallthrough reaches here without a branch target. */
        uint32_t slots = 0;
        unsigned pushes = 0;
        size_t here = off;
        bool stop = false;
        for (unsigned steps = 0; !tail && steps < 64 && !stop && !s.target[here]; steps++) {
            size_t prev = SIZE_MAX;
            for (size_t back = 1; back <= 15 && back <= here; back++) {
                const cdisasm_instruction *p = at(&s, here - back);
                if (p && p->opcode_size == back) {
                    prev = here - back;
                    break;
                }
            }
            if (prev == SIZE_MAX) break;
            const cdisasm_instruction *p = at(&s, prev);
            if ((p->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) || p->name_id == CDISASM_X86_NAME_RET) break;
            if (mode == 16 && p->name_id == CDISASM_X86_NAME_PUSH && p->operand_count == 1 && p->opcode[0].type == CDISASM_OPERAND_REGISTER &&
                p->opcode[0].reg == CDISASM_X86_REG_CS && prev + p->opcode_size == off) {
                here = prev;
                continue;
            }
            /* SUB ESP makes room for a double: words of this call while the
             * caller removes more than was counted and each was written. */
            if (mode == 32 && p->name_id == CDISASM_X86_NAME_SUB && p->operand_count == 2 && p->opcode[0].type == CDISASM_OPERAND_REGISTER && p->opcode[0].reg == CDISASM_X86_REG_ESP &&
                p->opcode[1].type == CDISASM_OPERAND_IMMEDIATE && (p->opcode[1].imm == 4 || p->opcode[1].imm == 8) && pushes + p->opcode[1].imm / 4 <= 16 && pushes * UINT64_C(4) < removed &&
                (slots >> pushes & (p->opcode[1].imm == 8 ? 3u : 1u)) == (p->opcode[1].imm == 8 ? 3u : 1u)) {
                pushes += (unsigned)(p->opcode[1].imm / 4);
                here = prev;
                continue;
            }
            if (p->name_id == CDISASM_X86_NAME_PUSH) {
                const unsigned words = mode == 16 && (p->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) ? 2 : 1;
                if (p->operand_count != 1 || (p->opcode[0].type != CDISASM_OPERAND_IMMEDIATE && p->opcode[0].size != words * mode / 8) || pushes + words > 16) {
                    stop = true;
                    break;
                }
                slots |= (words == 2 ? UINT32_C(3) : UINT32_C(1)) << pushes;
                pushes += words;
            } else {
                for (unsigned k = 0; k < p->operand_count; k++) {
                    const cdisasm_opcode *o = p->opcode + k;
                    unsigned bits, shift;
                    if (o->type == CDISASM_OPERAND_REGISTER && gpr(o->reg, &bits, &shift) == 4 && (o->access & CDISASM_OPERAND_ACCESS_WRITE)) stop = true;
                    if (mode == 32 && o->type == CDISASM_OPERAND_MEMORY && (o->access & CDISASM_OPERAND_ACCESS_WRITE) && gpr(o->base_reg, &bits, &shift) == 4 && !o->index_reg &&
                        o->size == 4 && !(o->imm & 3) && o->imm / 4 + pushes < 16)
                        slots |= UINT32_C(1) << (o->imm / 4 + pushes);
                    /* A double is two words. */
                    if (mode == 32 && o->type == CDISASM_OPERAND_MEMORY && (o->access & CDISASM_OPERAND_ACCESS_WRITE) && gpr(o->base_reg, &bits, &shift) == 4 && !o->index_reg &&
                        o->size == 8 && !(o->imm & 3) && o->imm / 4 + pushes < 15)
                        slots |= UINT32_C(3) << (o->imm / 4 + pushes);
                }
            }
            here = prev;
        }
        unsigned count = 0;
        while (count < 16 && ((slots >> count) & 1)) count++;
        if (slots >> count) out->gap = true;
        if (count > out->integer_count) out->integer_count = count;
        if (removed != count * (mode / 8)) out->uncounted = true;
        if (out->sites < 64) {
            out->site[out->sites].address = address + off;
            /* In real mode only PUSH writes arguments. Limit the count
             * to the words the caller releases, excluding saved registers. */
            if (mode == 16) out->site[out->sites].words = tail || own > count * 2 || (own & 1) ? 0 : (unsigned)(own / 2);
            else out->site[out->sites].words = tail || own < count * UINT64_C(4) || own > 60 || (own & 3) ? 0 : (unsigned)(own / 4);
        }
        use_state use = {0, false};
        memset(seen, 0, code_size);
        if (call_return_site(&s, address + off)) use.bits = caller_return_bits;
        else result_uses(&s, off + d->opcode_size, caller_return_bits, false, seen, &use, 0, false);
        if (use.bits > out->return_bits) out->return_bits = use.bits;
        out->sites++;
    }
    if (ok && out->return_bits) {
        unsigned b = out->return_bits;
        out->return_bits = b <= 8 ? 8 : b <= 16 ? 16 : b <= 32 ? 32 : 64;
    }
    close_scan(&s);
    free(seen);
    if (!ok) memset(out, 0, sizeof(*out));
    return ok;
}
