/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_risc.h"
#include "xxdecompiler_internal.h"
#include <cdisasm/cdisasm_config.h>
#if CDISASM_CONFIG_USE_ARCH_MIPS && CDISASM_CONFIG_USE_DISASM_FORMAT
#include <cdisasm/cdisasm_mips.h>
#endif
#if CDISASM_CONFIG_USE_ARCH_PPC && CDISASM_CONFIG_USE_DISASM_FORMAT
#include <cdisasm/cdisasm_ppc.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* RISC-V and MIPS functions: what they take and leave, their switches, and
 * the lowering of their operations to the shared graph. */

enum { RISC_CASES = XDC_ARM64_CASES, RISC_LINE = 48, RISC_SITES = 64 };

/* RISC-V: a0..a7, t0..t6 and ra are volatile, fa and ft likewise; s0..s11,
 * gp and tp are kept, and fs0..fs11 whole. */
static const xdc_risc_target riscv_target = {xdc_riscv_decode, 2, UINT32_C(0x4000feff), UINT32_C(0xfff000ff), UINT32_C(0x3fff0000), UINT32_C(0x000fff00), 16, 0, 1, 0, 8, 8, false};
/* MIPS o32: s0..s7, fp and f20..f30 are kept; v0 is slot 9. */
static const xdc_risc_target mips_target = {xdc_mips_decode, 4, UINT32_C(0x5c03feff), UINT32_C(0xffff03ff), UINT32_C(0x23fc0000), UINT32_C(0x0000fc00), 26, 9, 10, 2, 4, 2, true};
/* PowerPC (xxdecompiler_pseudoc_ppc.c): r3..r10, r11, r12, r0 and the count
 * register are slots 0..11 and volatile with the link register, r2 is slot 12,
 * r16..r31 are kept; f1..f13 and f0 are volatile, f14..f31 kept. The 32-bit
 * convention passes eight floating arguments, the 64-bit one thirteen. */
static const xdc_risc_target ppc32_target = {xdc_ppc_decode, 4, UINT32_C(0x40000fff), UINT32_C(0x00003fff), UINT32_C(0x3fffe000), UINT32_C(0x07ffc000), 12, 0, 1, 0, 8, 8, false, true, true, 8};
static const xdc_risc_target ppc64_target = {xdc_ppc_decode, 4, UINT32_C(0x40000fff), UINT32_C(0x00003fff), UINT32_C(0x3fffe000), UINT32_C(0x07ffc000), 12, 0, 1, 0, 8, 13, false, true, true, 32};
/* SPARC V9 (xxdecompiler_pseudoc_sparc.c): %i0..%i5 are slots 0..5 and %o0..%o5
 * slots 6..11. A callee's window keeps this function's %i, %l and %fp, and it
 * finds this function's %o as its %i: the two sets trade places for the time
 * of a call, so the mask of what a call changes names slots 0..5. */
static const xdc_risc_target sparc64_target = {xdc_sparc_decode, 4, UINT32_C(0x07f0003f), UINT32_C(0xffffffff), 0, 0, 28, 0, 1, 0, 6, 8, false, true, false, 128, 6};

const xdc_risc_target *xdc_risc_target_of(xxdecompiler_family family, xxdecompiler_mode mode)
{
    if (family == XXDECOMPILER_FAMILY_RISCV && ((unsigned)mode == XXDECOMPILER_RISCV_32 || (unsigned)mode == XXDECOMPILER_RISCV_64)) return &riscv_target;
    if (family == XXDECOMPILER_FAMILY_MIPS && ((unsigned)mode == XXDECOMPILER_MIPS_32 || (unsigned)mode == XXDECOMPILER_MIPS_32_BIG)) return &mips_target;
    if (family == XXDECOMPILER_FAMILY_PPC && (unsigned)mode == XXDECOMPILER_PPC_32_BIG) return &ppc32_target;
    if (family == XXDECOMPILER_FAMILY_PPC && ((unsigned)mode == XXDECOMPILER_PPC_64 || (unsigned)mode == XXDECOMPILER_PPC_64_BIG)) return &ppc64_target;
    if (family == XXDECOMPILER_FAMILY_SPARC && (unsigned)mode == XXDECOMPILER_SPARC_64) return &sparc64_target;
    return NULL;
}
unsigned xdc_risc_bits(xxdecompiler_family family, xxdecompiler_mode mode)
{
    if (family == XXDECOMPILER_FAMILY_PPC || family == XXDECOMPILER_FAMILY_SPARC) return (unsigned)mode >= 64 ? 64 : 32;
    return (family == XXDECOMPILER_FAMILY_RISCV && (unsigned)mode == XXDECOMPILER_RISCV_64) || (unsigned)mode == XXDECOMPILER_MIPS_64_BIG ? 64 : 32;
}
bool xdc_risc_word(const xdc_risc_image *image, uint64_t address, unsigned bytes, uint32_t *value)
{
    const xdc_arm64_code *c = &image->code;
    if (address < c->address || address - c->address > c->size || c->size - (size_t)(address - c->address) < bytes) return false;
    const size_t at = (size_t)(address - c->address);
    *value = 0;
    for (unsigned i = 0; i < bytes; i++) {
        if (c->valid && !c->valid[at + i]) return false;
        *value |= (uint32_t)c->code[at + i] << 8 * (image->big ? bytes - 1 - i : i);
    }
    return true;
}
bool xdc_risc_image_init(xdc_risc_image *image, xxdecompiler_family family, xxdecompiler_mode mode, const xdc_arm64_code *code)
{
    memset(image, 0, sizeof(*image));
    image->code = *code;
    image->family = family;
    image->bits = xdc_risc_bits(family, mode);
    image->big = (family == XXDECOMPILER_FAMILY_MIPS && (unsigned)mode == XXDECOMPILER_MIPS_32_BIG) || ((family == XXDECOMPILER_FAMILY_PPC || family == XXDECOMPILER_FAMILY_SPARC) && (unsigned)mode & 1u);
    image->target = xdc_risc_target_of(family, mode);
    image->seen = (uint8_t *)calloc(code->size / 16 + 1, 1);
    return image->seen != NULL;
}
void xdc_risc_image_free(xdc_risc_image *image)
{
    free(image->seen);
    free(image->expected);
    image->seen = NULL;
    image->expected = NULL;
    image->expected_count = 0;
}
static bool risc_seen(const xdc_risc_image *image, uint64_t address)
{
    if (address < image->code.address || address - image->code.address >= image->code.size) return false;
    const size_t at = (size_t)(address - image->code.address) / 2;
    return image->seen[at / 8] >> (at & 7) & 1;
}
static const xdc_risc_target *risc_target(const xdc_risc_image *image)
{
    return image->target;
}
static bool risc_decode(const xdc_risc_image *image, uint64_t address, xdc_risc_instruction *d)
{
    if (!risc_target(image)->decode(image, address, d)) return false;
    const size_t at = (size_t)(address - image->code.address) / 2;
    image->seen[at / 8] |= (uint8_t)(1u << (at & 7));
    return true;
}
/* Whether an operation is on the general registers only at both ends. */
static bool risc_general(unsigned reg)
{
    return reg < 32;
}
/* Bits of `reg` an operation reads; 0 when it does not read it at all. */
static unsigned risc_read_bits(const xdc_risc_image *image, const xdc_rop *p, unsigned which)
{
    const unsigned reg = which == 0 ? p->rs : which == 1 ? p->rt : which == 2 ? p->ru : p->rd, whole = image->bits;
    if (reg >= 64) return 0; /* Zero, the flag, a one-bit register. */
    if (which == 3) return p->kind == XDC_ROP_PLACE || p->kind == XDC_ROP_WIDE_ADD || ((p->kind == XDC_ROP_MASK || p->kind == XDC_ROP_BIT) && p->sign) ? whole : p->kind == XDC_ROP_SET_TOP ? 32 : 0; /* Read and changed: bits put into the rest of rd. */
    if (which == 1 && p->constant) return 0;
    switch (p->kind) {
        case XDC_ROP_SET: return 0;
        case XDC_ROP_LOAD: return which != 1 ? whole : 0;
        case XDC_ROP_STORE: return which != 1 ? whole : p->bytes * 8u;
        case XDC_ROP_TEST: return whole;
        case XDC_ROP_CHOOSE: return which == 1 ? whole : p->bits;
        case XDC_ROP_TOP: return 64;
        case XDC_ROP_TO_FLOAT: return p->bytes * 8u;
        case XDC_ROP_RESIZE: return 96u - p->bits;
        default: return p->bits;
    }
}

/* ---- What a body takes and leaves --------------------------------------- */

static void risc_reads(xdc_risc_effect *e, unsigned reg, unsigned bits, bool stored)
{
    if (reg >= 64) return; /* Zero, the flag, a one-bit register. */
    for (unsigned i = 0; i < e->write_count; i++) /* Set by this same instruction. */
        if (e->write[i].reg == reg) {
            e->write[i].tested = true;
            return;
        }
    if (e->read_count == 8) return;
    e->read[e->read_count].reg = (uint8_t)reg;
    e->read[e->read_count].bits = (uint8_t)(bits < 32 ? 32 : bits);
    e->read[e->read_count++].stored = stored;
}
static void risc_writes(xdc_risc_effect *e, unsigned reg, unsigned bits)
{
    if (reg >= 64 || e->write_count == 4) return;
    e->write[e->write_count].reg = (uint8_t)reg;
    e->write[e->write_count++].bits = (uint8_t)bits;
}
static bool risc_effect(const void *context, uint64_t address, xdc_risc_effect *e)
{
    static const uint8_t kinds[] = {XDC_RISC_PLAIN, XDC_RISC_JUMP, XDC_RISC_BRANCH, XDC_RISC_CALL, XDC_RISC_CALL_REG, XDC_RISC_RETURN, XDC_RISC_JUMP_REG, XDC_RISC_STOP};
    const xdc_risc_image *image = (const xdc_risc_image *)context;
    const xdc_risc_target *t = risc_target(image);
    xdc_risc_instruction d;
    xdc_risc_image nested;
    /* A leaf uses %o0..%o5 even when its caller opened a window. */
    if (t->window && e->entry && e->entry != image->body) {
        nested = *image;
        nested.body = e->entry;
        nested.body_size = 0;
        image = &nested;
    }
    if (!risc_decode(image, address, &d)) return false;
    e->size = d.size;
    e->target = d.target;
    if (d.size == 4 && image->family == XXDECOMPILER_FAMILY_RISCV && !memcmp(image->code.code + (size_t)(address - image->code.address), "\x13\x00\x60\x05", 4)) e->variable = true;
    if (d.refused) {
        uint32_t w;
        e->kind = XDC_RISC_LOST;
        /* PowerPC64: a small whole number made in a vector register nobody
         * follows, and the double made of it, in a callee (vspltisw,
         * xvcvsxwdp): only a floating register is written. */
        if (t == &ppc64_target && address - image->body >= image->body_size && xdc_risc_word(image, address, 4, &w)) {
            if (w >> 26 == 4 && (w & 0xffffu) == 0x038cu) e->kind = XDC_RISC_PLAIN;
            else if (w >> 26 == 60 && !(w >> 16 & 31) && (w & 0x7ffu) == 0x3e2u) {
                const unsigned to = w >> 21 & 31; /* As ppc_floating numbers it. */
                e->kind = XDC_RISC_PLAIN;
                risc_writes(e, 32 + (to == 0 ? 13 : to < 14 ? to - 1 : 45 - to), 64);
            }
        }
        return true;
    }
    e->kind = (xdc_risc_kind)kinds[d.end];
    if (t->window && d.end == XDC_END_JUMP) {
        uint32_t w;
        /* CALL with RESTORE in its delay slot has already placed the
         * arguments in the incoming slots. The target has its own window. */
        if (xdc_risc_word(image, address, 4, &w) && w >> 30 == 1) {
            e->kind = XDC_RISC_CALL;
            e->tail = true;
        }
    }
    if (d.end == XDC_END_CALL_REG || d.end == XDC_END_JUMP_REG || d.end == XDC_END_BRANCH) {
        risc_reads(e, d.rs, image->bits, false);
        if (d.end == XDC_END_BRANCH) {
            risc_reads(e, d.rt, image->bits, false);
            if (t == &riscv_target && image->bits == 32 &&
                ((d.rs == t->result_high && d.rt == XDC_ROP_ZERO) || (d.rt == t->result_high && d.rs == XDC_ROP_ZERO)))
                e->pair_zero = d.ir == XDC_IR_EQ ? 1 : d.ir == XDC_IR_NE ? -1 : 0;
        }
    }
    for (unsigned i = 0; i < d.count; i++) {
        const xdc_rop *p = d.op + i;
        for (unsigned k = 0; k < 4; k++) {
            const unsigned bits = risc_read_bits(image, p, k), reg = k == 0 ? p->rs : k == 1 ? p->rt : k == 2 ? p->ru : p->rd;
            if (bits && !(reg == t->global && image->has_global)) risc_reads(e, reg, bits, p->kind == XDC_ROP_STORE && k == 1);
        }
        if ((p->kind == XDC_ROP_LOAD || p->kind == XDC_ROP_STORE) && p->ru == XDC_ROP_ZERO) {
            e->memory = true;
            e->load = p->kind == XDC_ROP_LOAD;
            e->base = p->rs;
            e->offset = p->imm;
            e->bytes = p->bytes;
        }
        if (p->kind == XDC_ROP_ALU && p->bits == image->bits && risc_general(p->rd)) {
            /* A copy is a sum, or, or exclusive or with zero. */
            const bool copies = p->ir == XDC_IR_ADD || p->ir == XDC_IR_OR || p->ir == XDC_IR_XOR;
            const uint8_t from = copies && !p->constant && p->rs == XDC_ROP_ZERO ? p->rt : p->rs;
            if (risc_general(from) && (p->constant ? p->ir == XDC_IR_ADD || (copies && !p->imm) : copies && (p->rs == XDC_ROP_ZERO || p->rt == XDC_ROP_ZERO))) {
                if (t->window && p->rd == 27 && from == XDC_A64_SP) e->saves = true;
                e->moves = true;
                e->to = p->rd;
                e->from = from;
                e->by = p->constant ? p->imm : 0;
            }
        }
        if (d.count == 1 && image->big && image->bits == 32 && t->result_high && p->bits == 32 && p->constant) {
            e->sign = (p->kind == XDC_ROP_ALU || p->kind == XDC_ROP_SHIFT) && p->ir == XDC_IR_ASHR &&
                      p->imm == 31 && p->rd == t->result && (p->rs == t->result_high || p->rs == t->result);
            e->sign_low = p->kind == XDC_ROP_ALU && p->ir == XDC_IR_OR && p->imm == 1 &&
                          p->rd == t->result_high && p->rs == t->result;
        }
        if (d.count == 1 && !p->constant && p->bits == image->bits) {
            e->adds = p->kind == XDC_ROP_ALU && p->ir == XDC_IR_ADD;
            e->below = p->kind == XDC_ROP_TEST && p->ir == XDC_IR_ULT;
            /* MIPS may hoist the table page in v1 across the loop. It
             * then forms the address for LW followed by JR through it. */
            if (e->adds && image->family == XXDECOMPILER_FAMILY_MIPS && t->result_high &&
                (p->rs == t->result_high || p->rt == t->result_high)) {
                xdc_risc_instruction load, jump;
                e->table_base = t->decode(image, address + d.size, &load) && !load.refused && load.count == 1 &&
                                load.end == XDC_END_NONE && load.op[0].kind == XDC_ROP_LOAD && load.op[0].rs == p->rd &&
                                t->decode(image, address + d.size + load.size, &jump) && !jump.refused &&
                                jump.end == XDC_END_JUMP_REG && jump.rs == load.op[0].rd;
            }
        }
        /* The whole register always changes. */
        if (p->kind != XDC_ROP_STORE)
            risc_writes(e, p->rd, p->kind == XDC_ROP_UNKNOWN ? 0 : risc_general(p->rd) ? image->bits : p->kind == XDC_ROP_LOAD || p->kind == XDC_ROP_TO_INT ? p->bytes * 8u : p->kind == XDC_ROP_SET_TOP ? 64 : p->bits);
        /* V9 single results use %f0 (the high half), arguments use %f1. */
        if (t->window && p->rd == 48 && p->bits == 32) risc_writes(e, 32, 32);
        if (p->kind == XDC_ROP_WIDE_ADD) risc_writes(e, p->ru, image->bits);
    }
    /* A tail call by a jump out of the body cannot be told from a jump
     * within it: both go on at the target. */
    return true;
}

/* ---- Switches ----------------------------------------------------------- */

typedef struct jump_value {
    bool known;
    uint8_t part;  /* Of the thing `id`: 0 all, 1 its low 32 bits sign extended, 2 zero extended. */
    uint8_t how;   /* 1 a sum of unknown things, 2 loaded from a fixed address, 3 loaded from a table at `value`, 4 `value` plus something, 5 loaded from a sum of unknown things. */
    uint8_t less;  /* 1: whether thing (id, part) is below `count`; 2: whether it is not. */
    uint32_t id;
    uint8_t bytes; /* What the load of `how` 3 took. */
    uint64_t value;
    uint64_t count;
} jump_value;
typedef struct jump_run {
    const xdc_risc_image *image;
    jump_value reg[32];
    struct {
        uint8_t base;
        int64_t offset;
        unsigned bytes;
        jump_value value;
    } slot[24];
    unsigned slots;
    uint32_t step;
    bool guarded;
    uint32_t guard;
    uint8_t guard_part;
    uint64_t given;
    bool found;
    jump_value selector;
    uint64_t compare, fallback, count;
} jump_run;
typedef struct risc_table {
    uint64_t compare; /* The instruction that compares the selector. */
    uint8_t selector; /* The slot it reads it from. */
    uint64_t fallback;
    unsigned count;
    uint64_t targets[RISC_CASES];
} risc_table;

static uint64_t jump_mask(const jump_run *r)
{
    return r->image->bits == 64 ? UINT64_MAX : UINT32_MAX;
}
static jump_value jump_known(const jump_run *r, uint64_t value)
{
    jump_value v = {0};
    v.known = true;
    v.value = value & jump_mask(r);
    return v;
}
static jump_value jump_check(const jump_run *r, jump_value v)
{
    if (!r->guarded || v.known || v.less || v.how == 3 || v.id != r->guard || (!v.part && r->guard_part)) return v;
    return jump_known(r, r->given); /* Small: its extensions are itself. */
}
static jump_value jump_read(const jump_run *r, unsigned reg)
{
    if (reg == XDC_ROP_ZERO) return jump_known(r, 0);
    if (reg >= 32) {
        jump_value none = {0};
        return none;
    }
    if (reg == risc_target(r->image)->global && r->image->has_global) return jump_known(r, r->image->global);
    return jump_check(r, r->reg[reg]);
}
/* The low 32 bits, extended. */
static jump_value jump_part(const jump_run *r, jump_value v, bool sign)
{
    if (r->image->bits == 32) return v;
    if (v.known) return jump_known(r, sign ? (uint64_t)(int64_t)(int32_t)v.value : (uint32_t)v.value);
    if (v.less) return v;
    v.part = sign ? 1 : 2;
    v.how = 0;
    return jump_check(r, v);
}
static uint64_t jump_compute(unsigned ir, unsigned bits, uint64_t a, uint64_t b)
{
    const uint64_t mask = bits == 64 ? UINT64_MAX : UINT32_MAX;
    uint64_t v = 0;
    a &= mask;
    switch (ir) {
        case XDC_IR_ADD: v = a + b; break;
        case XDC_IR_SUB: v = a - b; break;
        case XDC_IR_MUL: v = a * b; break;
        case XDC_IR_AND: v = a & b; break;
        case XDC_IR_OR: v = a | b; break;
        case XDC_IR_XOR: v = a ^ b; break;
        case XDC_IR_SHL: v = a << (b & (bits - 1)); break;
        case XDC_IR_LSHR: v = a >> (b & (bits - 1)); break;
        case XDC_IR_ASHR: v = (uint64_t)((int64_t)(a << (64 - bits)) >> (64 - bits) >> (b & (bits - 1))); break;
        default: break;
    }
    return bits == 32 ? (uint64_t)(int64_t)(int32_t)v : v;
}
static bool image_constant(const xdc_arm64_code *code, bool big, uint64_t address, unsigned bytes, uint64_t *value)
{
    const uint8_t *from = NULL;
    for (size_t i = 0; i < code->readonly_count && !from; i++) {
        const xxdecompiler_pseudoc_readonly *r = code->readonly + i;
        if (r->data && address >= r->address && address - r->address <= r->size && r->size - (address - r->address) >= bytes) from = r->data + (size_t)(address - r->address);
    }
    if (!from && address >= code->address && address - code->address <= code->size && code->size - (size_t)(address - code->address) >= bytes) {
        const size_t at = (size_t)(address - code->address);
        for (unsigned i = 0; code->valid && i < bytes; i++)
            if (!code->valid[at + i]) return false;
        from = code->code + at;
    }
    if (!from) return false;
    *value = 0;
    for (unsigned i = 0; i < bytes; i++) *value |= (uint64_t)from[i] << 8 * (big ? bytes - 1 - i : i);
    return true;
}
static bool jump_constant(const xdc_risc_image *image, uint64_t address, unsigned bytes, uint64_t *value)
{
    return image_constant(&image->code, image->big, address, bytes, value);
}
static void jump_write(jump_run *r, unsigned reg, jump_value v)
{
    if (reg >= 32) return;
    /* Slots are named by the register that addresses them. */
    unsigned kept = 0;
    for (unsigned i = 0; i < r->slots; i++)
        if (r->slot[i].base != reg) r->slot[kept++] = r->slot[i];
    r->slots = kept;
    r->reg[reg] = jump_check(r, v);
}
static void jump_op(jump_run *r, const xdc_rop *p, unsigned index)
{
    const unsigned whole = r->image->bits;
    jump_value fresh = {0};
    fresh.id = 64 + r->step * 8 + index * 2;
    if (p->kind == XDC_ROP_STORE) {
        const bool own = p->rs == XDC_A64_SP || p->rs == 29;
        unsigned kept = 0;
        for (unsigned i = 0; i < r->slots; i++)
            if (own && p->ru == XDC_ROP_ZERO && r->slot[i].base == p->rs && (r->slot[i].offset + r->slot[i].bytes <= p->imm || p->imm + p->bytes <= r->slot[i].offset)) r->slot[kept++] = r->slot[i];
        r->slots = kept;
        if (own && p->ru == XDC_ROP_ZERO && p->bytes >= 4 && p->rt < 32 + (p->rt == XDC_ROP_ZERO) * 224 && r->slots < 24) {
            r->slot[r->slots].base = p->rs;
            r->slot[r->slots].offset = p->imm;
            r->slot[r->slots].bytes = p->bytes;
            r->slot[r->slots++].value = jump_read(r, p->rt);
        }
        return;
    }
    const jump_value a = jump_read(r, p->rs), b = p->constant ? jump_known(r, (uint64_t)p->imm) : jump_read(r, p->rt);
    switch (p->kind) {
        case XDC_ROP_SET: jump_write(r, p->rd, jump_known(r, (uint64_t)p->imm)); return;
        case XDC_ROP_ALU:
            if (a.known && b.known) {
                if (p->ir == XDC_IR_SDIV || p->ir == XDC_IR_UDIV) break;
                jump_write(r, p->rd, jump_known(r, jump_compute(p->ir, p->bits, a.value, b.value)));
                return;
            }
            if (!p->constant && (p->ir == XDC_IR_ADD || p->ir == XDC_IR_OR) && (p->rs == XDC_ROP_ZERO || p->rt == XDC_ROP_ZERO)) {
                /* RISC-V C.MV and SPARC MOV read the hardwired zero. Preserve
                 * the original pointer, including any table provenance. */
                const jump_value from = p->rs == XDC_ROP_ZERO ? b : a;
                jump_write(r, p->rd, p->bits == whole ? from : jump_part(r, from, true));
                return;
            }
            if (p->constant && !p->imm && (p->ir == XDC_IR_ADD || p->ir == XDC_IR_OR)) { /* A copy, or SEXT.W */
                jump_write(r, p->rd, p->bits == whole ? a : jump_part(r, a, true));
                return;
            }
            if (p->ir == XDC_IR_ADD && p->bits == whole) {
                const jump_value *base = a.known || a.how == 4 ? &a : b.known || b.how == 4 ? &b : NULL, *other = base == &a ? &b : &a;
                fresh.how = 1;
                if (base) fresh.how = 4, fresh.value = base->value + (other->known ? other->value : 0);
            }
            break;
        case XDC_ROP_TEST:
            if (a.known && b.known) {
                const int64_t x = (int64_t)(a.value << (64 - whole)), y = (int64_t)(b.value << (64 - whole));
                jump_write(r, p->rd, jump_known(r, p->ir == XDC_IR_ULT ? a.value < b.value : p->ir == XDC_IR_SLT ? x < y : 0));
                if (p->ir != XDC_IR_ULT && p->ir != XDC_IR_SLT) break;
                return;
            }
            if (p->ir == XDC_IR_ULT && !a.less && !b.less) {
                if (b.known) fresh.less = 1, fresh.id = a.id, fresh.part = a.part, fresh.count = b.value;
                else if (a.known) fresh.less = 2, fresh.id = b.id, fresh.part = b.part, fresh.count = a.value + 1;
                fresh.value = r->step; /* Where it was compared. */
            }
            break;
        case XDC_ROP_FIELD:
            if (a.known && p->bytes < 64) {
                uint64_t v = a.value >> p->imm & ((UINT64_C(1) << p->bytes) - 1);
                if (p->sign) v = (uint64_t)((int64_t)(v << (64 - p->bytes)) >> (64 - p->bytes));
                jump_write(r, p->rd, jump_known(r, v));
                return;
            }
            break;
        case XDC_ROP_LOAD: {
            uint64_t v;
            if (p->rd >= 32 && p->rd != XDC_ROP_ZERO) return;
            if (p->ru != XDC_ROP_ZERO) break;
            for (unsigned i = 0; i < r->slots; i++)
                if (r->slot[i].base == p->rs && r->slot[i].offset == p->imm && r->slot[i].bytes == p->bytes) {
                    jump_write(r, p->rd, p->bytes * 8u == whole ? r->slot[i].value : jump_part(r, r->slot[i].value, p->sign));
                    return;
                }
            if (a.known) {
                if (jump_constant(r->image, (a.value + (uint64_t)p->imm) & jump_mask(r), p->bytes, &v)) {
                    if (p->sign && p->bytes < 8) v = (uint64_t)((int64_t)(v << (64 - 8 * p->bytes)) >> (64 - 8 * p->bytes));
                    jump_write(r, p->rd, jump_known(r, v));
                    return;
                }
                fresh.how = 2;
            } else if (a.how == 4) fresh.how = 3, fresh.bytes = (uint8_t)p->bytes, fresh.value = a.value + (uint64_t)p->imm;
            else if (a.how == 1) fresh.how = 5;
            else if ((p->rs == XDC_A64_SP || p->rs == 29) && p->bytes >= 4 && r->slots < 24) {
                r->slot[r->slots].base = p->rs;
                r->slot[r->slots].offset = p->imm;
                r->slot[r->slots].bytes = p->bytes;
                r->slot[r->slots++].value = fresh;
                if (p->rd == p->rs) break;
                jump_write(r, p->rd, p->bytes * 8u == whole ? fresh : jump_part(r, fresh, p->sign));
                return;
            }
            break;
        }
        default: break;
    }
    if (p->rd != XDC_ROP_FLAG) jump_write(r, p->rd, fresh);
    if (p->kind == XDC_ROP_WIDE_ADD) fresh.id++, jump_write(r, p->ru, fresh);
}
/* A conditional branch the line does not take limits the selector. */
static void jump_guard(jump_run *r, const xdc_risc_instruction *d)
{
    const jump_value a = jump_read(r, d->rs), b = jump_read(r, d->rt);
    const jump_value *selector = NULL;
    uint64_t count = 0, compare = d->address;
    if (r->guarded) return;
    if (d->ir == XDC_IR_ULT && a.known && !b.known && !b.less) selector = &b, count = a.value + 1; /* K < x left: x <= K */
    if (d->ir == XDC_IR_ULE && a.known && !b.known && !b.less) selector = &b, count = a.value;     /* K <= x left: x < K */
    if ((d->ir == XDC_IR_EQ || d->ir == XDC_IR_NE) && ((a.less && b.known && !b.value) || (b.less && a.known && !a.value))) {
        const jump_value *test = a.less ? &a : &b;
        if ((test->less == 1) == (d->ir == XDC_IR_EQ)) selector = test, count = test->count, compare = 0;
    }
    if (!selector || !count || count > RISC_CASES) return;
    r->found = true;
    r->selector = *selector;
    r->selector.less = 0;
    r->count = count;
    r->compare = compare;
    if (!compare) r->compare = selector->value; /* A step; see jump_line. */
    r->fallback = d->target;
}
/* What registers hold where a line begins. */
typedef struct risc_given {
    uint32_t known;
    uint64_t value[32];
} risc_given;
static bool jump_line(const xdc_risc_image *image, const uint64_t *line, unsigned count, const risc_given *given, jump_run *r)
{
    r->image = image;
    for (unsigned i = 0; i < 32; i++) {
        r->reg[i].id = i + 1;
        if (given && given->known >> i & 1) r->reg[i] = jump_known(r, given->value[i]);
    }
    for (r->step = 0; r->step < count; r->step++) {
        xdc_risc_instruction d;
        if (!risc_decode(image, line[r->step], &d) || d.refused) return false;
        const bool step = d.end == XDC_END_BRANCH && !d.delayed;
        if (d.delayed && d.end == XDC_END_BRANCH) {
            jump_guard(r, &d);
            for (unsigned i = 0; i < d.count; i++) jump_op(r, d.op + i, i);
        } else {
            for (unsigned i = 0; i < d.count; i++) jump_op(r, d.op + i, i);
            if (step) jump_guard(r, &d);
        }
        if (r->found && r->compare < count) r->compare = line[r->compare];
    }
    return true;
}
/* The instructions that run one after another up to `branch`. */
static unsigned risc_line(const xdc_risc_image *image, uint64_t branch, uint64_t first, uint64_t line[RISC_LINE])
{
    xdc_risc_instruction d = {0};
    unsigned count = 0;
    for (uint64_t at = branch; count < RISC_LINE && at > first;) {
        static const uint8_t sizes[] = {8, 4, 2, 6};
        unsigned k = 0;
        for (; k < 4; k++) {
            const uint64_t from = at - sizes[k];
            if (from < first || from > at || !risc_seen(image, from) || !risc_decode(image, from, &d) || d.size != sizes[k]) continue;
            break;
        }
        if (k == 4 || d.refused || (d.end != XDC_END_NONE && d.end != XDC_END_BRANCH)) break;
        at -= sizes[k];
        line[count++] = at;
    }
    for (unsigned i = 0; i < count / 2; i++) {
        const uint64_t swap = line[i];
        line[i] = line[count - 1 - i];
        line[count - 1 - i] = swap;
    }
    return count;
}
/* A loop may start with a forward jump past a case to the guard.
 * Use that incoming path to propose constants, including a MIPS delay
 * slot. r_proved and xdc_risc_confirm check them on every way in. */
static unsigned risc_table_line(const xdc_risc_image *image, uint64_t branch, uint64_t first, uint64_t line[RISC_LINE])
{
    unsigned count = risc_line(image, branch, first, line);
    const unsigned step = risc_target(image)->step;
    if (!count || count >= RISC_LINE || !step) return count;
    uint64_t at = line[0];
    for (unsigned i = 0; i < RISC_LINE && at >= first && at - first >= step; i++) {
        xdc_risc_instruction d;
        at -= step;
        if (!risc_seen(image, at) || !risc_decode(image, at, &d) || d.refused || d.end != XDC_END_JUMP) continue;
        unsigned start = 0;
        while (start < count && line[start] != d.target) start++;
        if (start == count) continue;
        uint64_t prefix[RISC_LINE];
        unsigned before = risc_line(image, at, first, prefix);
        if (before + 1 + count - start > RISC_LINE) break;
        memmove(line + before + 1, line + start, (count - start) * sizeof(*line));
        memcpy(line, prefix, before * sizeof(*line));
        line[before] = at;
        return before + 1 + count - start;
    }
    return count;
}
/* Where a register jump goes: 1 a table, 0 through a pointer, 2 through a
 * variable at a fixed address, -1 unknown. [own, own + own_size) are
 * addresses that a function pointer cannot hold. */
static int risc_jump(const xdc_risc_image *image, uint64_t branch, uint64_t first, uint64_t own, uint64_t own_size, const risc_given *given, risc_table *table)
{
    xdc_risc_instruction jump, d;
    uint64_t line[RISC_LINE];
    if (!risc_decode(image, branch, &jump) || jump.end != XDC_END_JUMP_REG || jump.rs >= 32) return -1;
    const unsigned count = risc_table_line(image, branch, first, line);
    jump_run *r = (jump_run *)calloc(1, sizeof(*r)), *plain = (jump_run *)malloc(sizeof(*plain));
    int kind = -1;
    if (r && plain && jump_line(image, line, count, given, r)) {
        *plain = *r;
        if (plain->found) {
            bool resolved = true;
            uint32_t w;
            table->compare = plain->compare;
            table->fallback = plain->fallback;
            table->count = (unsigned)plain->count;
            table->selector = XDC_ROP_ZERO;
            if (risc_decode(image, plain->compare, &d)) {
                /* The register compared: the one that is not the limit. */
                const uint8_t rs = d.end == XDC_END_BRANCH && !(d.count && d.op[0].kind == XDC_ROP_TEST) ? d.rt : d.op[0].constant ? d.op[0].rs : XDC_ROP_ZERO;
                table->selector = rs;
                if (d.end != XDC_END_BRANCH && !d.op[0].constant) { /* SLTU of two registers: which one was the limit? */
                    memset(r, 0, sizeof(*r));
                    unsigned at = 0;
                    while (at < count && line[at] != plain->compare) at++;
                    if (jump_line(image, line, at, given, r)) table->selector = jump_read(r, d.op[0].rs).known ? d.op[0].rt : d.op[0].rs;
                }
            }
            if (table->selector >= 32) resolved = false;
            for (unsigned k = 0; resolved && k < table->count; k++) {
                memset(r, 0, sizeof(*r));
                r->guarded = true;
                r->guard = plain->selector.id;
                r->guard_part = plain->selector.part;
                r->given = k;
                resolved = jump_line(image, line, count, given, r) && r->reg[jump.rs].known && !(r->reg[jump.rs].value & (risc_target(image)->step - 1)) &&
                           xdc_risc_word(image, r->reg[jump.rs].value, 2, &w);
                table->targets[k] = r->reg[jump.rs].value;
            }
            if (resolved) kind = 1;
        }
        if (kind < 0) {
            const jump_value to = plain->reg[jump.rs];
            uint64_t entry;
            /* What an entry of an unseen table holds may be a case of a switch. */
            if (to.known || to.how == 1 || to.how == 4 || to.how == 5) kind = -1;
            else if (to.how == 3)
                /* A table: of functions only when what it holds lies outside the body. */
                kind = own_size && to.bytes * 8u == image->bits && jump_constant(image, to.value & jump_mask(plain), image->bits / 8, &entry) && entry - own >= own_size ? 0 : -1;
            else kind = to.how == 2 ? 2 : 0;
        }
    }
    free(r);
    free(plain);
    return kind;
}
static int risc_targets(const void *context, uint64_t address, uint64_t *targets, size_t capacity, size_t *count)
{
    risc_table *table = (risc_table *)malloc(sizeof(*table));
    if (!table) return -1;
    const xdc_risc_image *image = (const xdc_risc_image *)context;
    const bool own = address - image->body < image->body_size;
    const int kind = risc_jump(image, address, 0, own ? image->body : 0, own ? image->body_size : 0, NULL, table);
    if (kind == 1 && table->count <= capacity) memcpy(targets, table->targets, table->count * sizeof(*targets)), *count = table->count;
    free(table);
    return kind;
}
static unsigned risc_window(const xdc_risc_image *image)
{
    return risc_target(image)->window && !xdc_sparc_leaf(image) ? risc_target(image)->window : 0;
}
static xdc_risc_machine risc_machine(const xdc_risc_image *image)
{
    const xdc_risc_target *t = risc_target(image);
    xdc_risc_machine m = {risc_effect, risc_targets, image->bits, XDC_A64_SP, t->window ? 27 : 29 /* %fp */, 0, t->arguments, t->result, 32, t->floats, 32 + t->float_result,
                          (uint64_t)t->volatile_float << 32 | t->volatile_general, image->bits / 8, XDC_RISC_RULES_SLOTS, image->bits == 32 ? t->result_high : 0, t->result == 0, t->pairs ? 16 : 0, image->big, t->window ? t->link + 48u /* The home of %i0..%i5. */ : t->link, t->doubles, t->fields, t->window ? 3 : 0, risc_window(image)};
    m.endings = &image->code;
    return m;
}
static unsigned risc_result_use(const xdc_risc_image *, uint64_t, unsigned, unsigned, bool *);

/* Recognize straight-line unaligned word copies, including a final store
 * in the return delay slot. Use the same paired operations as the lifter.
 * A later arithmetic instruction or a new value in v0 defeats the match. */
static bool mips_copy_word(const xdc_risc_image *image, uint64_t entry)
{
    if (!image->body_size || image->body_size > 256) return false;
    bool loaded = false, stored = false;
    int64_t frame = 0;
    for (uint64_t at = entry; at - entry < image->body_size;) {
        xdc_risc_instruction d;
        if (!xdc_mips_decode(image, at, &d) || d.refused || !d.size || (d.end != XDC_END_NONE && d.end != XDC_END_RETURN)) return false;
        for (unsigned i = 0; i < d.count; i++) {
            const xdc_rop *op = d.op + i;
            /* A leaf can still save fp/ra, set fp from sp, then release
             * the frame in the return delay slot. Only admit operations
             * on the frame registers themselves, never a result update. */
            if (op->kind == XDC_ROP_ALU && op->rt == XDC_ROP_ZERO) {
                if (op->constant && op->ir == XDC_IR_ADD && op->rd == XDC_A64_SP && op->rs == XDC_A64_SP &&
                    (at == entry ? op->imm < 0 : frame && op->imm == frame)) {
                    frame -= op->imm;
                    continue;
                }
                if (frame && !op->constant && (op->ir == XDC_IR_OR || op->ir == XDC_IR_ADD) &&
                    ((op->rd == 29 && op->rs == XDC_A64_SP) || (op->rd == XDC_A64_SP && op->rs == 29))) continue;
            }
            if (op->kind != XDC_ROP_LOAD && op->kind != XDC_ROP_STORE) return false;
            if (op->rs == mips_target.result) return false;
            if (op->kind == XDC_ROP_LOAD && op->rd == mips_target.result) {
                loaded = op->sign2 && op->bytes == 4;
                stored = false;
            }
            if (op->kind == XDC_ROP_STORE && op->rt == mips_target.result && op->sign2 && op->bytes == 4) stored = loaded;
        }
        if (d.end == XDC_END_RETURN) return stored && !frame;
        at += d.size;
    }
    return false;
}
/* Only a use after the delay slot is positive evidence. Merely returning
 * with the same registers still live is ambiguous. Bound the optional
 * caller search on large images. */
static unsigned mips_copy_use(const xdc_risc_image *image, uint64_t entry)
{
    const xdc_arm64_code *code = &image->code;
    unsigned bits = 0;
    for (size_t i = 0; i + 8 <= code->size && i < 1048576; i += 4) {
        uint32_t w;
        const uint64_t at = code->address + i;
        if (!xdc_risc_word(image, at, 4, &w) || (w >> 26 != 3 && w >> 16 != 0x411)) continue;
        xdc_risc_instruction d;
        if (!xdc_mips_decode(image, at, &d) || d.refused || d.end != XDC_END_CALL || d.target != entry) continue;
        bool passed = false;
        if (risc_result_use(image, at + d.size, mips_target.result, 0, &passed)) {
            bits = 32;
            if (risc_result_use(image, at + d.size, mips_target.result_high, 0, &passed)) return 64;
        }
    }
    return bits;
}
bool xdc_risc_contract(const xdc_risc_image *image, uint64_t entry, xdc_x86_callee_contract *contract)
{
    xdc_risc_image local;
    uint32_t first;
    const bool copy_candidate = image->family == XXDECOMPILER_FAMILY_MIPS && image->bits == 32 &&
                                xdc_risc_word(image, entry, 4, &first) &&
                                ((first >> 26) == 34 || (first >> 26) == 38 ||
                                 (first >> 16 == 0x27bd && (int16_t)first < 0)); /* addiu sp,sp,-frame */
    if (copy_candidate && image->body != entry) {
        /* Partial-word pairs are bounded by the body they occur in.
         * Use a small leaf callee's own extent, including its delay slot. */
        for (unsigned off = 0; off <= 248; off += 4) {
            uint32_t word;
            if (!xdc_risc_word(image, entry + off, 4, &word)) break;
            if (word == 0x03e00008u) {
                local = *image;
                local.body = entry;
                local.body_size = off + 8;
                if (mips_copy_word(&local, entry)) image = &local;
                break;
            }
        }
    }
    const xdc_risc_machine m = risc_machine(image);
    if (!xdc_risc_scan_with_calls(&m, image, entry, contract, m.window || entry == image->body ? &image->code : NULL)) return false;
    if (copy_candidate && image->body == entry && mips_copy_word(image, entry)) {
        contract->result_bits = mips_copy_use(image, entry);
        contract->copy_result_ambiguous = !contract->result_bits;
    }
    /* The source knows eight floating argument registers; PowerPC64 has thirteen. */
    for (unsigned i = 8; i < risc_target(image)->floats; i++)
        if (contract->xmm_bits[i]) return false;
    return true;
}
bool xdc_risc_site_at(const xdc_risc_image *image, uint64_t entry, uint64_t site, xdc_risc_site *found)
{
    const xdc_risc_machine m = risc_machine(image);
    return xdc_risc_site_scan(&m, image, entry, site, found);
}

/* ---- Calls of one body -------------------------------------------------- */

typedef struct risc_body {
    xdc_risc_instruction *list; /* In the order they were reached. */
    size_t count;
    uint32_t *map; /* By step from the entry; NONE for none. */
    unsigned char *targeted;
    size_t steps;
} risc_body;
static void risc_body_free(risc_body *b)
{
    free(b->list);
    free(b->map);
    free(b->targeted);
    memset(b, 0, sizeof(*b));
}
typedef struct risc_switch {
    uint64_t address;
    xdc_ir_id selector;
    risc_table table;
    uint32_t helpers[RISC_CASES];
    uint64_t entry; /* Where `given` has to hold; see r_proved. */
    risc_given given;
} risc_switch;
/* The reachable instructions of [entry, entry + size). A register jump is
 * looked at only when nothing else is left, so that the line before it is
 * known. `switches` may be NULL: unresolved jumps then just end. */
static xxdecompiler_status risc_reach(const xdc_risc_image *image, uint64_t entry, size_t size, size_t limit, const xdc_arm64_input *input, risc_body *b, risc_switch **switches,
                                      size_t *switch_count, const char **error, uint64_t *where)
{
    const unsigned step = risc_target(image)->step;
    memset(b, 0, sizeof(*b));
    b->steps = size / step;
    *where = entry;
    *error = "instruction map allocation";
    if (!b->steps) return XXDECOMPILER_INVALID_ARGUMENT;
    const size_t capacity = b->steps < limit ? b->steps : limit;
    size_t *queue = (size_t *)malloc(capacity * sizeof(*queue)), head = 0, tail = 0, late = 0;
    size_t *jumps = (size_t *)malloc(capacity * sizeof(*jumps)), jump_count = 0;
    b->list = (xdc_risc_instruction *)calloc(capacity, sizeof(*b->list));
    b->map = (uint32_t *)malloc(b->steps * sizeof(*b->map));
    b->targeted = (unsigned char *)calloc(b->steps, 1);
    xxdecompiler_status status = queue && jumps && b->list && b->map && b->targeted ? XXDECOMPILER_OK : XXDECOMPILER_OUT_OF_MEMORY;
    if (status == XXDECOMPILER_OK) {
        for (size_t i = 0; i < b->steps; i++) b->map[i] = XDC_IR_NONE;
        b->targeted[0] = 1;
        b->map[0] = 0;
        queue[tail++] = 0;
    }
#define RISC_GO(address_, jumped_)                                                                                              \
    do {                                                                                                                        \
        const uint64_t to_ = (address_) - entry;                                                                                \
        if (to_ >= size || to_ % step) {                                                                                        \
            status = XXDECOMPILER_UNSUPPORTED;                                                                                  \
            *error = "a path that leaves the function";                                                                         \
            break;                                                                                                              \
        }                                                                                                                       \
        if (jumped_) b->targeted[to_ / step] = 1;                                                                               \
        if (b->map[to_ / step] != XDC_IR_NONE) break;                                                                           \
        if (tail >= capacity) {                                                                                                 \
            status = XXDECOMPILER_LIMIT_REACHED;                                                                                \
            *error = "reachable instruction limit";                                                                             \
            break;                                                                                                              \
        }                                                                                                                       \
        b->map[to_ / step] = (uint32_t)tail;                                                                                    \
        queue[tail++] = (size_t)to_ / step;                                                                                     \
    } while (0)
    while (status == XXDECOMPILER_OK && (head < tail || late < jump_count)) {
        if (head == tail) {
            const xdc_risc_instruction *d = b->list + jumps[late++];
            risc_switch *s;
            if (!switches) continue;
            *where = d->address;
            risc_switch *grown = (risc_switch *)realloc(*switches, (*switch_count + 1) * sizeof(*grown));
            if (!grown) {
                status = XXDECOMPILER_OUT_OF_MEMORY;
                break;
            }
            *switches = grown;
            s = grown + *switch_count;
            memset(s, 0, sizeof(*s));
            s->address = d->address;
            const int kind = risc_jump(image, d->address, entry, entry, size, NULL, &s->table);
            if (kind < 0) {
                status = XXDECOMPILER_UNSUPPORTED;
                *error = "a jump through a register";
                break;
            }
            if (kind == 2) { /* Its contract is a lost path: no arguments, no result. */
                status = XXDECOMPILER_UNSUPPORTED;
                *error = "a jump through a stored pointer, whose arguments and result the code does not state";
                break;
            }
            if (kind != 1) continue;
            ++*switch_count;
            for (unsigned k = 0; status == XXDECOMPILER_OK && k < s->table.count; k++) RISC_GO(s->table.targets[k], true);
            continue;
        }
        const uint32_t index = (uint32_t)head;
        const uint64_t address = entry + queue[head++] * step;
        xdc_risc_instruction *d = b->list + index;
        *where = address;
        b->count = head;
        if (!risc_decode(image, address, d)) {
            status = XXDECOMPILER_INVALID_IMAGE;
            *error = "unmapped instruction";
            break;
        }
        if (d->refused) {
            if (!switches) continue;
            status = XXDECOMPILER_UNSUPPORTED;
            *error = "instruction semantics";
            break;
        }
        const bool local = d->target - entry < size;
        bool on = d->end == XDC_END_NONE || d->end == XDC_END_BRANCH || d->end == XDC_END_CALL || d->end == XDC_END_CALL_REG;
        if (d->end == XDC_END_CALL && input)
            for (size_t i = 0; i < input->callee_count; i++)
                if (input->callees[i].address == d->target && input->callees[i].does_not_return) on = false;
        if (d->end == XDC_END_JUMP_REG) jumps[jump_count++] = index;
        if (d->end == XDC_END_BRANCH && !d->return_taken && !local) {
            status = XXDECOMPILER_UNSUPPORTED;
            *error = "external conditional branch";
            break;
        }
        if ((d->end == XDC_END_JUMP && local) || (d->end == XDC_END_BRANCH && !d->return_taken)) RISC_GO(d->target, true);
        if (status == XXDECOMPILER_OK && on) RISC_GO(address + d->size, false);
    }
#undef RISC_GO
    free(queue);
    free(jumps);
    if (status == XXDECOMPILER_OK) *error = NULL;
    return status;
}
static bool risc_leaves(const risc_body *b, uint64_t entry, size_t size, const xdc_risc_instruction *d)
{
    (void)b;
    return d->end == XDC_END_CALL || (d->end == XDC_END_JUMP && d->target - entry >= size);
}
bool xdc_risc_call_targets(const xdc_risc_image *image, uint64_t entry, size_t size, uint64_t *targets, size_t capacity, size_t *count, const char **error)
{
    risc_body b;
    risc_switch *switches = NULL;
    size_t switch_count = 0;
    uint64_t where;
    const char *problem;
    const xxdecompiler_status status = risc_reach(image, entry, size, 100000, NULL, &b, &switches, &switch_count, &problem, &where);
    *count = 0;
    /* What stops the walk is reported when the body itself is lowered. */
    for (size_t at = 0; status != XXDECOMPILER_OUT_OF_MEMORY && b.map && at < b.steps; at++) {
        if (b.map[at] == XDC_IR_NONE || b.map[at] >= b.count) continue;
        const xdc_risc_instruction *d = b.list + b.map[at];
        size_t i = 0;
        if (!risc_leaves(&b, entry, size, d)) continue;
        while (i < *count && targets[i] != d->target) i++;
        if (i < *count) continue;
        if (*count == capacity) {
            *error = "too many direct call targets";
            risc_body_free(&b);
            free(switches);
            return false;
        }
        targets[(*count)++] = d->target;
    }
    risc_body_free(&b);
    free(switches);
    return true;
}
/* Whether what a call leaves in the result register is read before it is
 * overwritten, in the straight line after it: its bits. */
/* The widest read of a call's result before it is replaced; once read, a path
 * that is not followed to that point may want the whole register. */
static unsigned risc_result_use(const xdc_risc_image *image, uint64_t at, unsigned result, unsigned caller_bits, bool *handed_back)
{
    unsigned bits = 0;
    for (unsigned i = 0; i < 64; i++) {
        xdc_risc_effect e = {0};
        if (!risc_effect(image, at, &e) || e.kind == XDC_RISC_LOST) break;
        for (unsigned k = 0; k < e.read_count; k++)
            if (e.read[k].reg == result && e.read[k].bits > bits) bits = e.read[k].bits;
        for (unsigned k = 0; k < e.write_count; k++)
            if (e.write[k].reg == result) return bits;
        if (e.kind == XDC_RISC_RETURN) {
            *handed_back = true;
            return bits > caller_bits ? bits : caller_bits;
        }
        if (e.kind != XDC_RISC_PLAIN) break;
        at += e.size;
    }
    return bits ? image->bits : 0;
}
bool xdc_risc_call_prototype(const xdc_risc_image *image, uint64_t entry, size_t size, uint64_t target, unsigned caller_return_bits, xdc_a64_call_prototype *proto)
{
    const xdc_risc_target *t = risc_target(image);
    risc_body b;
    risc_switch *switches = NULL;
    size_t switch_count = 0;
    uint64_t where;
    const char *problem;
    bool ok = risc_reach(image, entry, size, 100000, NULL, &b, &switches, &switch_count, &problem, &where) != XXDECOMPILER_OUT_OF_MEMORY;
    memset(proto, 0, sizeof(*proto));
    for (size_t i = 0; ok && i < b.count; i++) {
        const xdc_risc_instruction *d = b.list + i;
        xdc_risc_site site;
        if (!risc_leaves(&b, entry, size, d) || d->target != target) continue;
        if (!xdc_risc_site_at(image, entry, d->address, &site)) {
            ok = false;
            break;
        }
        proto->sites++;
        for (unsigned k = 0; k < 8; k++) proto->integer_pointer[k] = (proto->sites == 1 || proto->integer_pointer[k]) && site.reached && site.frame >> k & 1;
        for (unsigned k = 0; site.reached && k < t->arguments && k < 8; k++) {
            if (!site.bits[k] || (site.left | site.spoiled) >> k & 1) continue;
            if (k + 1 > proto->integer_count) proto->integer_count = k + 1;
        }
        unsigned bits = caller_return_bits;
        bool handed = d->end == XDC_END_JUMP;
        if (!handed) bits = risc_result_use(image, d->address + d->size, t->result + risc_window(image), caller_return_bits, &handed);
        if (handed) proto->caller_result = true;
        if (bits > proto->return_bits) proto->return_bits = bits;
    }
    for (unsigned k = 0; k < proto->integer_count; k++) proto->integer_bits[k] = image->bits;
    risc_body_free(&b);
    free(switches);
    return ok;
}
/* Whether `reg` is the stack pointer at `at`: itself, or the copy of it an
 * unoptimized body makes there to store arguments through. */
static bool risc_stack_copy(const xdc_risc_image *image, const risc_body *b, uint64_t from, uint64_t at, unsigned reg)
{
    uint64_t last = 0;
    bool copy = false;
    if (reg == XDC_A64_SP) return true;
    if (reg == (risc_window(image) ? 27u : 29u)) return false;
    for (size_t i = 0; i < b->count; i++) {
        const uint64_t where = b->list[i].address;
        xdc_risc_effect e;
        memset(&e, 0, sizeof(e));
        if (where < from || where >= at || where < last || !risc_effect(image, where, &e)) continue;
        for (unsigned k = 0; k < e.write_count; k++)
            if (e.write[k].reg == reg) last = where, copy = e.moves && e.to == reg && e.from == XDC_A64_SP && !e.by;
    }
    return copy;
}
/* Whether the straight run of instructions before the call at `call` leaves a
 * word where the arguments beyond the registers go, which the body neither
 * reads back nor takes the address of: compilers store nothing in vain. */
static bool risc_stacked(const xdc_risc_image *image, const risc_body *b, uint64_t call)
{
    const xdc_risc_target *t = risc_target(image);
    const int64_t first = t->window ? 176 : t == &mips_target ? 16 : t == &ppc32_target ? 8 : t == &ppc64_target ? 96 : 0;
    const bool delayed = t->window || t == &mips_target;
    uint64_t from = 0;
    for (size_t i = 0; i < b->count; i++)
        if ((b->list[i].end == XDC_END_CALL || b->list[i].end == XDC_END_CALL_REG) && b->list[i].address < call && b->list[i].address + (delayed ? 8 : 1) > from) from = b->list[i].address + (delayed ? 8 : 1);
    /* What lies above the frame is the caller's: PowerPC saves its return address there. */
    int64_t frame = 0;
    for (size_t i = 0; i < b->count; i++) {
        xdc_risc_effect e;
        memset(&e, 0, sizeof(e));
        if (risc_effect(image, b->list[i].address, &e) && e.moves && e.from == XDC_A64_SP && e.to == XDC_A64_SP && -e.by > frame) frame = -e.by;
    }
    for (size_t i = 0; i < b->count * 2; i++) {
        /* The instruction in a call's delay slot is not in the list. */
        if (i & 1 && (!delayed || b->list[i / 2].address != call)) continue;
        const uint64_t at = b->list[i / 2].address + (i & 1 ? 4 : 0);
        xdc_risc_effect e;
        memset(&e, 0, sizeof(e));
        if (at < from || at > call + (delayed ? 4 : 0) || !risc_effect(image, at, &e) || !e.memory || e.load || e.offset < first || e.offset >= first + 8 * (int64_t)(image->bits / 8) || (frame && e.offset >= frame) || !risc_stack_copy(image, b, from, at, e.base)) continue;
        bool local = false;
        for (size_t k = 0; !local && k < b->count * 2; k++) {
            xdc_risc_effect other;
            memset(&other, 0, sizeof(other));
            if ((k & 1 && !delayed) || !risc_effect(image, b->list[k / 2].address + (k & 1 ? 4 : 0), &other)) continue;
            local = (other.memory && other.load && other.base == XDC_A64_SP && other.offset < e.offset + (int64_t)e.bytes && e.offset < other.offset + (int64_t)other.bytes) ||
                    (other.moves && other.from == XDC_A64_SP && other.to != XDC_A64_SP && other.by <= e.offset && other.by >= first && other.to != (t->window ? 27 : 29));
        }
        if (!local) return true;
    }
    return false;
}
/* The wrapper takes its callback first, saves it, and moves the
 * transformed second argument into the first outgoing position. The
 * saved pointer and the old copy of the value are not extra arguments. */
static bool risc_unary_tail(const xdc_risc_image *image, uint64_t entry, const xdc_risc_instruction *jump)
{
    const xdc_risc_target *t = risc_target(image);
    if ((t != &riscv_target && !t->window) || jump->rs >= 32) return false;
    uint64_t line[RISC_LINE];
    unsigned count = risc_line(image, jump->address, entry, line);
    jump_run run = {0};
    if (!count || line[0] != entry || !jump_line(image, line, count, NULL, &run) || run.found) return false;
    const jump_value target = run.reg[jump->rs];
    if (target.id != 1 || target.part || target.known) return false;
    for (unsigned i = 0; i < jump->count; i++) jump_op(&run, jump->op + i, i);
    if (run.reg[0].known || run.reg[0].id < 2 || run.reg[0].id != run.reg[1].id || run.reg[0].part != run.reg[1].part) return false;
    for (unsigned i = 2; i < t->arguments; ++i)
        if (i != jump->rs && (run.reg[i].id != i + 1 || run.reg[i].known || run.reg[i].part)) return false;
    return true;
}
bool xdc_risc_indirect_sites(const xdc_risc_image *image, uint64_t entry, size_t size, xdc_risc_indirect *sites, size_t capacity, size_t *count)
{
    risc_body b;
    risc_switch *switches = NULL;
    size_t switch_count = 0;
    uint64_t where;
    const char *problem;
    const bool ok = risc_reach(image, entry, size, 100000, NULL, &b, &switches, &switch_count, &problem, &where) != XXDECOMPILER_OUT_OF_MEMORY;
    *count = 0;
    for (size_t i = 0; ok && i < b.count && *count < capacity; i++) {
        const xdc_risc_instruction *d = b.list + i;
        bool table = false;
        if (d->end != XDC_END_CALL_REG && d->end != XDC_END_JUMP_REG) continue;
        for (size_t k = 0; k < switch_count; k++)
            if (switches[k].address == d->address) table = true;
        if (table) continue;
        sites[*count].address = d->address;
        sites[*count].slot = d->rs;
        sites[*count].unary_tail = d->end == XDC_END_JUMP_REG && risc_unary_tail(image, entry, d);
        sites[*count].stacked = d->end == XDC_END_CALL_REG && risc_stacked(image, &b, d->address);
        /* Out of a register window the arguments are the outgoing registers: the position among those, or none. */
        if (d->end == XDC_END_CALL_REG && risc_window(image)) sites[*count].slot = d->rs - risc_window(image) < risc_target(image)->arguments ? d->rs - risc_window(image) : 255;
        (*count)++;
    }
    risc_body_free(&b);
    free(switches);
    return ok;
}

/* ---- Lowering ----------------------------------------------------------- */

typedef struct risc_lifter {
    const xdc_arm64_input *input;
    const xdc_risc_image *image;
    const xdc_risc_target *target;
    xdc_ir_graph *graph;
    xxdecompiler_result *diagnostic;
    risc_body body;
    risc_switch *switches;
    size_t switch_count;
    uint32_t *blocks; /* By step. */
    const xdc_risc_instruction *instruction;
    unsigned bits; /* Of a general register. */
    uint32_t sequence;
} risc_lifter;

static xdc_ir_type r_type(unsigned bits)
{
    xdc_ir_type result = {0};
    result.bits = bits;
    return result;
}
static xdc_ir_type r_real_type(unsigned bits)
{
    xdc_ir_type result = {0};
    result.bits = bits;
    result.kind = XDC_IR_FLOAT;
    return result;
}
static xdc_ir_type r_memory_type(void)
{
    xdc_ir_type result = {0};
    result.kind = XDC_IR_MEMORY;
    return result;
}
static bool r_error(risc_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint64_t address)
{
    xxdecompiler_result *r = l->diagnostic;
    const char *cpu = l->image->family == XXDECOMPILER_FAMILY_RISCV ? "RISC-V" :
                      l->image->family == XXDECOMPILER_FAMILY_PPC ? "PowerPC" :
                      l->image->family == XXDECOMPILER_FAMILY_SPARC ? "SPARC" : "MIPS";
    char assembly[96] = {0};
    /* Match the POWER8 and MIPS R2 listings while keeping the raw word
     * in the structured diagnostic, also on builds without formatters. */
    const uint64_t offset = address - l->input->address;
    if (!strcmp(category, "unsupported-semantics") && address >= l->input->address &&
        offset < l->input->code_size && l->input->code_size - offset >= 4) {
#if CDISASM_CONFIG_USE_ARCH_PPC && CDISASM_CONFIG_USE_DISASM_FORMAT
        if (l->image->family == XXDECOMPILER_FAMILY_PPC) {
            cdisasm_ppc_instruction instruction;
            cdisasm_decode_flags flags = {0};
            flags.bitmap[0] = l->image->big ? CDISASM_PPC_DECODE_BIG_ENDIAN : CDISASM_PPC_DECODE_LITTLE_ENDIAN;
            if (cdisasm_ppc_decode(CDISASM_PPC_CPU_POWER8, l->image->bits, l->input->code + offset, 4, address, &flags, &instruction) == 4 &&
                !cdisasm_ppc_format(&instruction, CDISASM_PPC_FORMAT_REGISTER_NAMES, assembly, sizeof(assembly))) assembly[0] = 0;
        }
#endif
#if CDISASM_CONFIG_USE_ARCH_MIPS && CDISASM_CONFIG_USE_DISASM_FORMAT
        if (l->image->family == XXDECOMPILER_FAMILY_MIPS) {
            cdisasm_mips_instruction instruction;
            cdisasm_mips_decode_flags flags = CDISASM_MIPS_DECODE_FLAGS_NONE_INITIALIZER;
            flags.bitmap[0] = CDISASM_MIPS_DECODE_FLAG_EXPLICIT_FAMILIES | CDISASM_MIPS_DECODE_FLAG_FPU |
                              (l->image->bits == 64 ? CDISASM_MIPS_DECODE_FLAG_ISA_64R2 : CDISASM_MIPS_DECODE_FLAG_ISA_32R2);
            if (l->image->big) flags.bitmap[0] |= CDISASM_MIPS_DECODE_FLAG_BIG_ENDIAN;
            if (cdisasm_mips_decode(CDISASM_MIPS_CPU_ANY, l->image->bits, l->input->code + offset, 4, address, &flags, &instruction) == 4 &&
                !cdisasm_mips_format(&instruction, 0, assembly, sizeof(assembly))) assembly[0] = 0;
        }
#endif
    }
    xdc_fail(r, status, (uint32_t)(address - l->input->address), "%s: %s%s%s", cpu, message, *assembly ? ": " : "", assembly);
    if (r) {
        snprintf(r->detail.phase, sizeof(r->detail.phase), "risc-lifting");
        snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
        if (address >= l->input->address && address - l->input->address < l->input->code_size) {
            uint32_t w;
            r->detail.has_instruction = true;
            r->detail.instruction_address = address;
            if (xdc_risc_word(l->image, address, 4, &w) || xdc_risc_word(l->image, address, 2, &w)) {
                r->detail.has_opcode = true;
                r->detail.opcode_id = w;
                snprintf(r->detail.opcode, sizeof(r->detail.opcode), "%08x", (unsigned)w);
            }
        }
    }
    return false;
}
static xdc_ir_origin r_origin(risc_lifter *l, unsigned operand)
{
    xdc_ir_origin origin = {l->instruction ? l->instruction->address : l->input->address, l->sequence++, (uint16_t)operand};
    return origin;
}
static xdc_ir_id r_make(risc_lifter *l, xdc_ir_op op, unsigned width, const xdc_ir_id *inputs, size_t count, uint64_t immediate)
{
    for (size_t i = 0; i < count; i++)
        if (inputs[i] == XDC_IR_NONE) return XDC_IR_NONE;
    return xdc_ir_make(l->graph, op, r_type(width), inputs, count, immediate, r_origin(l, 0));
}
static xdc_ir_id r_binary(risc_lifter *l, xdc_ir_op op, unsigned width, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id inputs[] = {a, b};
    return r_make(l, op, width, inputs, 2, 0);
}
static xdc_ir_id r_constant(risc_lifter *l, unsigned width, uint64_t value)
{
    return xdc_ir_constant(l->graph, width, value & xdc_pc_width_mask(width));
}
static xdc_ir_id r_resize(risc_lifter *l, xdc_ir_id value, unsigned from, unsigned to, bool sign)
{
    if (from == to) return value;
    return r_make(l, from > to ? XDC_IR_TRUNC : sign ? XDC_IR_SEXT : XDC_IR_ZEXT, to, &value, 1, 0);
}
static xdc_ir_id r_cast(risc_lifter *l, xdc_ir_id value, xdc_ir_type type)
{
    return value == XDC_IR_NONE ? value : xdc_ir_make(l->graph, XDC_IR_BITCAST, type, &value, 1, 0, r_origin(l, 0));
}
static unsigned r_variable(unsigned slot)
{
    return slot < 32 ? slot : XDC_A64_V0 + slot - 32;
}
/* The variable of a one-bit register, or NONE: the flag, a condition bit, the carry. */
static unsigned r_bit(const risc_lifter *l, unsigned slot)
{
    if (slot == XDC_ROP_FLAG) return XDC_A64_N;
    if (!l->target->fields || slot < XDC_ROP_FIELD0 || slot > XDC_ROP_SHADOW) return XDC_IR_NONE;
    return slot == XDC_ROP_CARRY ? XDC_A64_C : slot == XDC_ROP_SHADOW ? XDC_A64_Z : XDC_A64_HIGH0 + slot - XDC_ROP_FIELD0;
}
/* The low `bits` of a register of either file, as an integer. */
static xdc_ir_id r_read(risc_lifter *l, unsigned slot, unsigned bits)
{
    if (slot == XDC_ROP_ZERO) return r_constant(l, bits, 0);
    const unsigned whole = slot < 32 ? l->bits : 64;
    if (r_bit(l, slot) != XDC_IR_NONE) return r_resize(l, xdc_ir_read(l->graph, r_bit(l, slot)), 1, bits, false);
    if (slot >= 64) return XDC_IR_NONE;
    if (slot == l->target->global && l->image->has_global) return r_constant(l, bits, l->image->global);
    if (bits > whole) return XDC_IR_NONE;
    if (l->target->pairs && slot >= 32 && slot < 48 && bits <= 32) return r_resize(l, xdc_ir_read(l->graph, XDC_A64_HIGH0 + slot - 32), 64, bits, false);
    return r_resize(l, xdc_ir_read(l->graph, r_variable(slot)), whole, bits, false);
}
static xdc_ir_id r_real(risc_lifter *l, unsigned slot, unsigned bits)
{
    return r_cast(l, r_read(l, slot, bits), r_real_type(bits));
}
/* Narrow general values are extended; a narrow floating one is boxed in ones. */
static bool r_write(risc_lifter *l, unsigned slot, xdc_ir_id value, unsigned bits, bool sign)
{
    if (value == XDC_IR_NONE) return false;
    if (slot == XDC_ROP_ZERO) return true;
    if (r_bit(l, slot) != XDC_IR_NONE) return bits == 1 && xdc_ir_write(l->graph, r_bit(l, slot), value);
    if (slot >= 64 || (slot == l->target->global && l->image->has_global)) return false;
    if (slot < 32) return xdc_ir_write(l->graph, slot, r_resize(l, value, bits, l->bits, sign));
    if (l->graph->nodes[value].type.kind == XDC_IR_FLOAT) value = r_cast(l, value, r_type(bits));
    if (l->target->pairs) {
        /* An even register has a view as a double and one as a single (HIGH0),
         * an odd one is a single: halves written on their own are never read
         * as one double here. */
        const unsigned even = slot >= 48 ? slot - 16 : slot, view = XDC_A64_HIGH0 + even - 32;
        if (bits == 64)
            return slot == even && xdc_ir_write(l->graph, r_variable(even), value) && xdc_ir_write(l->graph, view, value) &&
                   xdc_ir_write(l->graph, r_variable(even + 16), r_binary(l, XDC_IR_LSHR, 64, value, r_constant(l, 64, 32)));
        return xdc_ir_write(l->graph, slot == even ? view : r_variable(slot), r_resize(l, value, 32, 64, false)) &&
               xdc_ir_write(l->graph, r_variable(even), r_make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0));
    }
    if (bits < 64) value = r_make(l, XDC_IR_INSERT, 64, (xdc_ir_id[]){r_constant(l, 64, UINT64_MAX << bits), value}, 2, 0);
    return value != XDC_IR_NONE && xdc_ir_write(l->graph, r_variable(slot), value);
}
static xdc_ir_id r_fp(risc_lifter *l, xdc_ir_op op, xdc_ir_type type, const xdc_ir_id *values, size_t count, uint64_t immediate)
{
    xdc_ir_id inputs[4] = {xdc_ir_read(l->graph, XDC_A64_FP_STATE)};
    for (size_t i = 0; i < count; i++)
        if ((inputs[i + 1] = values[i]) == XDC_IR_NONE) return XDC_IR_NONE;
    xdc_ir_id result = xdc_ir_make(l->graph, op, type, inputs, count + 1, immediate, r_origin(l, 0));
    if (result == XDC_IR_NONE) return result;
    xdc_ir_id after[] = {inputs[0], result};
    return xdc_ir_write(l->graph, XDC_A64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, r_memory_type(), after, 2, 0, r_origin(l, 0))) ? result : XDC_IR_NONE;
}
static xdc_ir_id r_not(risc_lifter *l, xdc_ir_id value)
{
    return r_binary(l, XDC_IR_XOR, 1, value, r_constant(l, 1, 1));
}
static xdc_ir_id r_negated(risc_lifter *l, xdc_ir_id value, unsigned bits)
{
    value = r_binary(l, XDC_IR_XOR, bits, r_cast(l, value, r_type(bits)), r_constant(l, bits, UINT64_C(1) << (bits - 1)));
    return r_cast(l, value, r_real_type(bits));
}
static xdc_ir_id r_typed(risc_lifter *l, xdc_ir_id value, unsigned bits, bool is_signed)
{
    xdc_ir_type type = r_type(bits);
    type.is_signed = is_signed;
    return value == XDC_IR_NONE ? value : xdc_ir_make(l->graph, XDC_IR_COPY, type, &value, 1, 0, r_origin(l, 0));
}
/* The high half of a product; 64-bit operands go through 32-bit halves. */
static xdc_ir_id r_high(risc_lifter *l, xdc_ir_id a, xdc_ir_id b, unsigned bits, bool sign_a, bool sign_b)
{
    if (bits == 32) {
        xdc_ir_id product = r_binary(l, XDC_IR_MUL, 64, r_resize(l, a, 32, 64, sign_a), r_resize(l, b, 32, 64, sign_b));
        return r_resize(l, r_binary(l, XDC_IR_LSHR, 64, product, r_constant(l, 64, 32)), 64, 32, false);
    }
    const xdc_ir_id mask = r_constant(l, 64, UINT32_MAX), by = r_constant(l, 64, 32);
    const xdc_ir_op high_a = sign_a ? XDC_IR_ASHR : XDC_IR_LSHR, high_b = sign_b ? XDC_IR_ASHR : XDC_IR_LSHR;
    xdc_ir_id a0 = r_binary(l, XDC_IR_AND, 64, a, mask), b0 = r_binary(l, XDC_IR_AND, 64, b, mask);
    xdc_ir_id a1 = r_binary(l, high_a, 64, a, by), b1 = r_binary(l, high_b, 64, b, by);
    /* t = a1 * b0 + (a0 * b0 >> 32) has the sign of a; v = a0 * b1 + low(t) that of b. */
    xdc_ir_id t = r_binary(l, XDC_IR_ADD, 64, r_binary(l, XDC_IR_MUL, 64, a1, b0), r_binary(l, XDC_IR_LSHR, 64, r_binary(l, XDC_IR_MUL, 64, a0, b0), by));
    xdc_ir_id v = r_binary(l, XDC_IR_ADD, 64, r_binary(l, XDC_IR_MUL, 64, a0, b1), r_binary(l, XDC_IR_AND, 64, t, mask));
    return r_binary(l, XDC_IR_ADD, 64, r_binary(l, XDC_IR_ADD, 64, r_binary(l, XDC_IR_MUL, 64, a1, b1), r_binary(l, high_a, 64, t, by)), r_binary(l, high_b, 64, v, by));
}
static xdc_ir_id r_quotient(risc_lifter *l, xdc_ir_id a, xdc_ir_id b, unsigned bits, bool sign)
{
    /* The instruction gives a result for a zero divisor; C does not. */
    if (!l->input->c_division) return XDC_IR_NONE;
    return r_make(l, sign ? XDC_IR_SDIV : XDC_IR_UDIV, bits, (xdc_ir_id[]){a, b}, 2, sign);
}
/* A word of any alignment, a byte at a time: C cannot name it otherwise. */
static bool r_bytes(risc_lifter *l, const xdc_rop *p, xdc_ir_id at)
{
    xdc_ir_id whole = XDC_IR_NONE;
    for (unsigned i = 0; i < p->bytes; i++) {
        const unsigned shift = 8 * (l->image->big ? p->bytes - 1u - i : i);
        const xdc_ir_id token = xdc_ir_read(l->graph, XDC_A64_MEMORY), place = i ? r_binary(l, XDC_IR_ADD, l->bits, at, r_constant(l, l->bits, i)) : at;
        if (p->kind == XDC_ROP_LOAD) {
            xdc_ir_id value = r_make(l, XDC_IR_LOAD, 8, (xdc_ir_id[]){token, place}, 2, 0);
            if (value == XDC_IR_NONE) return false;
            l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
            value = r_resize(l, value, 8, 32, false);
            if (shift) value = r_binary(l, XDC_IR_SHL, 32, value, r_constant(l, 32, shift));
            whole = i ? r_binary(l, XDC_IR_OR, 32, whole, value) : value;
            continue;
        }
        xdc_ir_id value = r_read(l, p->rt, 32);
        if (shift) value = r_binary(l, XDC_IR_LSHR, 32, value, r_constant(l, 32, shift));
        value = r_resize(l, value, 32, 8, false);
        if (value == XDC_IR_NONE || place == XDC_IR_NONE) return false;
        value = xdc_ir_make(l->graph, XDC_IR_STORE, r_memory_type(), (xdc_ir_id[]){token, place, value}, 3, 0, r_origin(l, 0));
        if (value == XDC_IR_NONE) return false;
        l->graph->nodes[value].effects = XDC_IR_EFFECT_WRITE;
        if (!xdc_ir_write(l->graph, XDC_A64_MEMORY, value)) return false;
    }
    return p->kind == XDC_ROP_STORE || r_write(l, p->rd, whole, 32, true);
}
#include "xxdecompiler_pseudoc_risc_more.h"
static bool r_operation(risc_lifter *l, const xdc_rop *p)
{
    const unsigned whole = l->bits, bits = p->bits;
    xdc_ir_id a, b, value;
    if (p->kind > XDC_ROP_OPAQUE || (l->target->doubles && r_more_takes(p))) return r_more(l, p);
    switch (p->kind) {
        case XDC_ROP_SET: return r_write(l, p->rd, r_constant(l, whole, (uint64_t)p->imm), whole, false);
        case XDC_ROP_SCALED_ADD:
            a = r_read(l, p->rs, bits);
            b = r_read(l, p->rt, bits);
            value = r_binary(l, XDC_IR_SHL, bits, a, r_constant(l, bits, (uint64_t)p->imm));
            return r_write(l, p->rd, r_binary(l, XDC_IR_ADD, bits, b, value), bits, false);
        case XDC_ROP_ALU:
            a = r_read(l, p->rs, bits);
            b = p->constant ? r_constant(l, bits, (uint64_t)p->imm) : r_read(l, p->rt, bits);
            if (p->ir == XDC_IR_SDIV || p->ir == XDC_IR_UDIV) return r_write(l, p->rd, r_quotient(l, a, b, bits, p->ir == XDC_IR_SDIV), bits, true);
            if (p->ir == XDC_IR_SHL || p->ir == XDC_IR_LSHR || p->ir == XDC_IR_ASHR) {
                if (!p->constant) b = r_binary(l, XDC_IR_AND, bits, b, r_constant(l, bits, bits - 1));
                else if (!p->imm) return r_write(l, p->rd, a, bits, true);
            }
            if (p->constant && !p->imm && (p->ir == XDC_IR_ADD || p->ir == XDC_IR_OR)) return r_write(l, p->rd, a, bits, true); /* A copy */
            if (p->rs == XDC_ROP_ZERO && (p->ir == XDC_IR_ADD || p->ir == XDC_IR_OR)) return r_write(l, p->rd, b, bits, true);
            if (p->rt == XDC_ROP_ZERO && !p->constant && (p->ir == XDC_IR_ADD || p->ir == XDC_IR_OR)) return r_write(l, p->rd, a, bits, true);
            return r_write(l, p->rd, r_binary(l, (xdc_ir_op)p->ir, bits, a, b), bits, true);
        case XDC_ROP_TEST:
            a = r_read(l, p->rs, whole);
            b = p->constant ? r_constant(l, whole, (uint64_t)p->imm) : r_read(l, p->rt, whole);
            if (p->ir == XDC_IR_ULT && p->constant && p->imm == 1) value = r_binary(l, XDC_IR_EQ, 1, a, r_constant(l, whole, 0)); /* SEQZ */
            else if (p->ir == XDC_IR_ULT && !p->constant && p->rs == XDC_ROP_ZERO) value = r_binary(l, XDC_IR_NE, 1, b, r_constant(l, whole, 0)); /* SNEZ */
            else value = r_binary(l, (xdc_ir_op)p->ir, 1, a, b);
            return r_write(l, p->rd, value, 1, false);
        case XDC_ROP_REST:
            a = r_read(l, p->rs, bits);
            b = r_read(l, p->rt, bits);
            value = r_quotient(l, a, b, bits, p->sign);
            return r_write(l, p->rd, r_binary(l, XDC_IR_SUB, bits, a, r_binary(l, XDC_IR_MUL, bits, value, b)), bits, true);
        case XDC_ROP_HIGH: return r_write(l, p->rd, r_high(l, r_read(l, p->rs, bits), r_read(l, p->rt, bits), bits, p->sign, p->sign2), bits, true);
        case XDC_ROP_TURN: {
            a = r_read(l, p->rs, bits);
            if (p->constant) {
                if (!p->imm) return r_write(l, p->rd, a, bits, true);
                value = r_binary(l, XDC_IR_OR, bits, r_binary(l, XDC_IR_LSHR, bits, a, r_constant(l, bits, (uint64_t)p->imm)),
                                 r_binary(l, XDC_IR_SHL, bits, a, r_constant(l, bits, bits - (uint64_t)p->imm)));
                return r_write(l, p->rd, value, bits, true);
            }
            const xdc_ir_id low = r_constant(l, bits, bits - 1);
            b = r_binary(l, XDC_IR_AND, bits, r_read(l, p->rt, bits), low);
            const xdc_ir_id other = r_binary(l, XDC_IR_AND, bits, r_binary(l, XDC_IR_SUB, bits, r_constant(l, bits, 0), b), low);
            return r_write(l, p->rd, r_binary(l, XDC_IR_OR, bits, r_binary(l, XDC_IR_LSHR, bits, a, b), r_binary(l, XDC_IR_SHL, bits, a, other)), bits, true);
        }
        case XDC_ROP_FIELD: {
            a = r_read(l, p->rs, bits);
            if (p->bytes == 8 || p->bytes == 16 || p->bytes == 32) {
                value = p->imm ? r_binary(l, XDC_IR_LSHR, bits, a, r_constant(l, bits, (uint64_t)p->imm)) : a;
                return r_write(l, p->rd, r_resize(l, value, bits, p->bytes, false), p->bytes, p->sign);
            }
            if (p->sign) {
                value = r_binary(l, XDC_IR_SHL, bits, a, r_constant(l, bits, bits - p->bytes - (uint64_t)p->imm));
                value = r_binary(l, XDC_IR_ASHR, bits, value, r_constant(l, bits, bits - p->bytes));
            } else {
                value = p->imm ? r_binary(l, XDC_IR_LSHR, bits, a, r_constant(l, bits, (uint64_t)p->imm)) : a;
                if (p->bytes + (uint64_t)p->imm < bits) value = r_binary(l, XDC_IR_AND, bits, value, r_constant(l, bits, xdc_pc_width_mask(p->bytes)));
            }
            return r_write(l, p->rd, value, bits, true);
        }
        case XDC_ROP_PLACE: {
            const uint64_t field = xdc_pc_width_mask(p->bytes) << p->imm;
            a = r_binary(l, XDC_IR_AND, bits, r_read(l, p->rd, bits), r_constant(l, bits, ~field));
            b = r_binary(l, XDC_IR_AND, bits, r_read(l, p->rs, bits), r_constant(l, bits, xdc_pc_width_mask(p->bytes)));
            if (p->imm) b = r_binary(l, XDC_IR_SHL, bits, b, r_constant(l, bits, (uint64_t)p->imm));
            return r_write(l, p->rd, r_binary(l, XDC_IR_OR, bits, a, b), bits, true);
        }
        case XDC_ROP_SWAP: {
            xdc_ir_id in[8];
            uint64_t offsets = 0;
            a = r_read(l, p->rs, bits);
            for (unsigned i = 0; i < bits / 8; i++) {
                in[i] = a;
                offsets |= (uint64_t)(i ^ 1) << (3 * i);
            }
            return r_write(l, p->rd, r_make(l, XDC_IR_BYTE_JOIN, bits, in, bits / 8, offsets), bits, true);
        }
        case XDC_ROP_CHOOSE: {
            const bool real = p->rd >= 32 && p->rd != XDC_ROP_ZERO;
            xdc_ir_id in[3] = {XDC_IR_NONE, real ? r_real(l, p->rs, bits) : r_read(l, p->rs, bits), real ? r_real(l, p->ru, bits) : r_read(l, p->ru, bits)};
            if (r_bit(l, p->rt) != XDC_IR_NONE) in[0] = p->ir == XDC_IR_EQ ? r_not(l, xdc_ir_read(l->graph, r_bit(l, p->rt))) : xdc_ir_read(l->graph, r_bit(l, p->rt));
            else in[0] = r_binary(l, (xdc_ir_op)p->ir, 1, r_read(l, p->rt, whole), r_constant(l, whole, 0));
            if (real) {
                if (in[0] == XDC_IR_NONE || in[1] == XDC_IR_NONE || in[2] == XDC_IR_NONE) return false;
                return r_write(l, p->rd, xdc_ir_make(l->graph, XDC_IR_SELECT, r_real_type(bits), in, 3, 0, r_origin(l, 0)), bits, false);
            }
            return r_write(l, p->rd, r_make(l, XDC_IR_SELECT, bits, in, 3, 0), bits, true);
        }
        case XDC_ROP_LOAD:
        case XDC_ROP_STORE: {
            const unsigned width = p->bytes * 8u;
            const xdc_ir_id token = xdc_ir_read(l->graph, XDC_A64_MEMORY);
            a = r_read(l, p->rs, whole);
            if (p->imm) a = r_binary(l, XDC_IR_ADD, whole, a, r_constant(l, whole, (uint64_t)p->imm));
            if (p->ru != XDC_ROP_ZERO) a = r_binary(l, XDC_IR_ADD, whole, a, r_read(l, p->ru, whole));
            if (a == XDC_IR_NONE) return false;
            if (p->sign2) return r_bytes(l, p, a);
            if (p->kind == XDC_ROP_LOAD) {
                value = r_make(l, XDC_IR_LOAD, width, (xdc_ir_id[]){token, a}, 2, 0);
                if (value == XDC_IR_NONE) return false;
                l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
                return r_write(l, p->rd, value, width, p->sign);
            }
            b = r_read(l, p->rt, width);
            if (b == XDC_IR_NONE) return false;
            value = xdc_ir_make(l->graph, XDC_IR_STORE, r_memory_type(), (xdc_ir_id[]){token, a, b}, 3, 0, r_origin(l, 0));
            if (value == XDC_IR_NONE) return false;
            l->graph->nodes[value].effects = XDC_IR_EFFECT_WRITE;
            return xdc_ir_write(l->graph, XDC_A64_MEMORY, value);
        }
        case XDC_ROP_SQRT:
            a = l->target->doubles ? r_more_real(l, p->rs, bits) : r_real(l, p->rs, bits);
            value = r_fp(l, XDC_IR_FP_SQRT, r_real_type(bits), &a, 1, 0);
            return l->target->doubles ? r_more_set_real(l, p->rd, value, bits) : r_write(l, p->rd, value, bits, false);
        case XDC_ROP_FLOAT:
            return r_write(l, p->rd, r_fp(l, (xdc_ir_op)p->ir, r_real_type(bits), (xdc_ir_id[]){r_real(l, p->rs, bits), r_real(l, p->rt, bits)}, 2, 0), bits, false);
        case XDC_ROP_FUSED: {
            xdc_ir_id in[3] = {r_real(l, p->rs, bits), r_real(l, p->rt, bits), r_real(l, p->ru, bits)};
            if (in[0] == XDC_IR_NONE || in[2] == XDC_IR_NONE) return false;
            if (p->sign) in[0] = r_negated(l, in[0], bits);
            if (p->sign2) in[2] = r_negated(l, in[2], bits);
            return r_write(l, p->rd, r_fp(l, XDC_IR_FP_FUSED, r_real_type(bits), in, 3, 0), bits, false);
        }
        case XDC_ROP_MULTIPLY_ADD: {
            xdc_ir_id in[2] = {r_fp(l, XDC_IR_FP_MUL, r_real_type(bits), (xdc_ir_id[]){r_real(l, p->rs, bits), r_real(l, p->rt, bits)}, 2, 0), r_real(l, p->ru, bits)};
            if (in[0] == XDC_IR_NONE || in[1] == XDC_IR_NONE) return false;
            value = r_fp(l, p->sign2 ? XDC_IR_FP_SUB : XDC_IR_FP_ADD, r_real_type(bits), in, 2, 0);
            return r_write(l, p->rd, p->sign ? r_negated(l, value, bits) : value, bits, false);
        }
        case XDC_ROP_WIDE_ADD: {
            a = r_binary(l, XDC_IR_MUL, 64, r_resize(l, r_read(l, p->rs, 32), 32, 64, p->sign), r_resize(l, r_read(l, p->rt, 32), 32, 64, p->sign));
            b = r_binary(l, XDC_IR_OR, 64, r_resize(l, r_read(l, p->rd, 32), 32, 64, false),
                         r_binary(l, XDC_IR_SHL, 64, r_resize(l, r_read(l, p->ru, 32), 32, 64, false), r_constant(l, 64, 32)));
            value = r_binary(l, p->sign2 ? XDC_IR_SUB : XDC_IR_ADD, 64, b, a);
            return r_write(l, p->rd, r_resize(l, value, 64, 32, false), 32, true) &&
                   r_write(l, p->ru, r_resize(l, r_binary(l, XDC_IR_LSHR, 64, value, r_constant(l, 64, 32)), 64, 32, false), 32, true);
        }
        case XDC_ROP_TOP: return r_write(l, p->rd, r_resize(l, r_binary(l, XDC_IR_LSHR, 64, r_read(l, p->rs, 64), r_constant(l, 64, 32)), 64, 32, false), 32, true);
        case XDC_ROP_SET_TOP:
            b = r_read(l, p->rs, 32);
            value = r_binary(l, XDC_IR_OR, 64, r_resize(l, r_read(l, p->rd, 32), 32, 64, false), r_binary(l, XDC_IR_SHL, 64, r_resize(l, b, 32, 64, false), r_constant(l, 64, 32)));
            return value != XDC_IR_NONE && xdc_ir_write(l->graph, r_variable(p->rd), value) && xdc_ir_write(l->graph, r_variable(p->rd + 16u), r_resize(l, b, 32, 64, false));
        case XDC_ROP_SIGN: {
            const xdc_ir_id sign = r_constant(l, bits, UINT64_C(1) << (bits - 1)), rest = r_constant(l, bits, xdc_pc_width_mask(bits - 1));
            a = r_read(l, p->rs, bits);
            if (p->rs == p->rt && !p->sign && !p->sign2) return r_write(l, p->rd, a, bits, false);
            if (p->rs == p->rt) return r_write(l, p->rd, p->sign ? r_binary(l, XDC_IR_XOR, bits, a, sign) : r_binary(l, XDC_IR_AND, bits, a, rest), bits, false);
            b = r_read(l, p->rt, bits);
            if (p->sign) b = r_binary(l, XDC_IR_XOR, bits, b, sign);
            if (p->sign2) return r_write(l, p->rd, r_binary(l, XDC_IR_XOR, bits, a, r_binary(l, XDC_IR_AND, bits, b, sign)), bits, false);
            return r_write(l, p->rd, r_binary(l, XDC_IR_OR, bits, r_binary(l, XDC_IR_AND, bits, a, rest), r_binary(l, XDC_IR_AND, bits, b, sign)), bits, false);
        }
        case XDC_ROP_COMPARE: {
            value = r_fp(l, XDC_IR_FP_COMPARE, r_type(8), (xdc_ir_id[]){r_real(l, p->rs, bits), r_real(l, p->rt, bits)}, 2, p->sign2);
            if (value == XDC_IR_NONE) return false;
            /* COMISD's bits: less or unordered, unordered, equal or unordered. */
            const xdc_ir_id less = r_make(l, XDC_IR_EXTRACT, 1, &value, 1, 0), none = r_make(l, XDC_IR_EXTRACT, 1, &value, 1, 1), equal = r_make(l, XDC_IR_EXTRACT, 1, &value, 1, 2);
            xdc_ir_id holds = p->ir == XDC_IR_SLT ? less : p->ir == XDC_IR_EQ ? equal : p->ir == XDC_IR_SLE ? r_binary(l, XDC_IR_OR, 1, less, equal) : none;
            if (!p->sign && p->ir != XDC_IR_NE) holds = r_binary(l, XDC_IR_AND, 1, holds, r_not(l, none));
            if (p->rd == XDC_ROP_FLAG) return holds != XDC_IR_NONE && xdc_ir_write(l->graph, XDC_A64_N, holds);
            return r_write(l, p->rd, holds, 1, false);
        }
        case XDC_ROP_MOVE: return r_write(l, p->rd, r_read(l, p->rs, bits), bits, true);
        case XDC_ROP_TO_FLOAT: {
            const unsigned from = p->bytes * 8u;
            value = r_read(l, p->rs, from);
            if (from == 32 && !p->sign) value = r_typed(l, r_resize(l, value, 32, 64, false), 64, true);
            else value = r_typed(l, value, from, p->sign);
            return r_write(l, p->rd, r_fp(l, from == 64 && !p->sign ? XDC_IR_FP_U_TO_F : XDC_IR_FP_I_TO_F, r_real_type(bits), &value, 1, 0), bits, false);
        }
        case XDC_ROP_TO_INT: { /* Outside the range C leaves the result undefined. */
            const unsigned to = p->bytes * 8u;
            const bool direct = p->sign2 || (!p->sign && to == 64);
            xdc_ir_type type = r_type(direct || p->sign ? to : 64);
            type.is_signed = !direct;
            if (!l->input->c_division) return false;
            a = r_real(l, p->rs, bits);
            value = r_fp(l, XDC_IR_FP_F_TO_I, type, &a, 1, p->sign2 ? 2 : 1);
            return r_write(l, p->rd, r_resize(l, value, type.bits, to, false), to, true);
        }
        case XDC_ROP_RESIZE:
            a = r_real(l, p->rs, 96 - bits);
            return r_write(l, p->rd, r_fp(l, XDC_IR_FP_F_TO_F, r_real_type(bits), &a, 1, 0), bits, false);
        default: return false;
    }
}
static bool r_scalar(const risc_lifter *l, xdc_ir_type type, bool allow_void)
{
    if (type.kind == XDC_IR_FLOAT) return type.bits == 32 || type.bits == 64;
    return (type.kind == XDC_IR_INTEGER || type.kind == XDC_IR_POINTER) && type.bits <= 64 && (type.bits || allow_void) && (type.kind != XDC_IR_POINTER || type.bits == l->bits) &&
           type.pointee_bits <= 64;
}
/* Where a value travels: a general register or an argument one of the floats. */
static bool r_place(const risc_lifter *l, const xdc_arm64_parameter *p)
{
    if (!r_scalar(l, p->type, false)) return false;
    return p->type.kind == XDC_IR_FLOAT ? p->reg >= XDC_A64_V0 && p->reg < XDC_A64_V0 + 8 : p->reg < 31 && p->type.bits <= l->bits;
}
static xdc_ir_id r_result(risc_lifter *l)
{
    const xdc_ir_type type = l->input->return_type;
    if (!type.bits) return XDC_IR_NONE;
    if (l->target->window && type.kind == XDC_IR_FLOAT && type.bits == 32) return r_real(l, 48, 32);
    if (type.kind == XDC_IR_FLOAT) return l->target->doubles ? r_more_real(l, 32 + l->target->float_result, type.bits) : r_cast(l, r_read(l, 32 + l->target->float_result, type.bits), type);
    if (type.bits > l->bits) { /* A pair of registers; the target says which holds the high half. */
        const xdc_ir_id low = r_resize(l, xdc_ir_read(l->graph, l->target->result), 32, 64, false), high = r_resize(l, xdc_ir_read(l->graph, l->target->result_high), 32, 64, false);
        return l->image->big ? r_binary(l, XDC_IR_OR, 64, r_binary(l, XDC_IR_SHL, 64, low, r_constant(l, 64, 32)), high)
                             : r_binary(l, XDC_IR_OR, 64, low, r_binary(l, XDC_IR_SHL, 64, high, r_constant(l, 64, 32)));
    }
    return r_resize(l, xdc_ir_read(l->graph, l->target->result), l->bits, type.bits, false);
}
static bool r_return(risc_lifter *l)
{
    const xdc_ir_id value = r_result(l);
    if (l->input->return_type.bits && value == XDC_IR_NONE) return false;
    return xdc_ir_return(l->graph, value);
}
static bool r_undefine(risc_lifter *l, unsigned variable, unsigned bits)
{
    return xdc_ir_write(l->graph, variable, r_make(l, XDC_IR_UNDEFINED, bits, NULL, 0, 0));
}
/* `through` is the computed destination, or NONE for a direct call. */
static bool r_call(risc_lifter *l, uint64_t target, bool tail, xdc_ir_id through)
{
    const xdc_arm64_callee *callee = NULL;
    const size_t known = through != XDC_IR_NONE ? l->input->indirect_call_count : l->input->callee_count;
    for (size_t i = 0; i < known && !callee; i++) {
        const xdc_arm64_callee *c = (through != XDC_IR_NONE ? l->input->indirect_calls : l->input->callees) + i;
        if (c->address == (through != XDC_IR_NONE ? l->instruction->address : target)) callee = c;
    }
    if (!callee) return r_error(l, XXDECOMPILER_UNSUPPORTED, "calls", "a call without a prototype", l->instruction->address);
    for (size_t i = 0; through == XDC_IR_NONE && i < l->input->call_site_count; i++)
        if (l->input->call_sites[i].address == l->instruction->address) callee = l->input->call_sites + i;
    xdc_ir_id prior_link = xdc_ir_read(l->graph, 30), memory = xdc_ir_read(l->graph, XDC_A64_MEMORY), inputs[34];
    size_t count = 0;
    inputs[count++] = memory;
    for (size_t i = 0; i < callee->parameter_count; i++) {
        const xdc_arm64_parameter *p = callee->parameters + i;
        if (p->reg >= XDC_A64_STACK) {
            unsigned off = xdc_risc_stack_start(l->target, l->bits) + (p->reg - XDC_A64_STACK) * (l->bits / 8);
            if (l->image->big) off += (l->bits - p->type.bits) / 8;
            const xdc_ir_id at = r_binary(l, XDC_IR_ADD, l->bits, xdc_ir_read(l->graph, XDC_A64_SP), r_constant(l, l->bits, off));
            const xdc_ir_id value = r_make(l, XDC_IR_LOAD, p->type.bits, (xdc_ir_id[]){memory, at}, 2, 0);
            if (value == XDC_IR_NONE) return false;
            l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
            inputs[count++] = xdc_ir_make(l->graph, XDC_IR_COPY, p->type, &value, 1, 0, r_origin(l, (unsigned)i));
            continue;
        }
        const bool general = p->type.kind == XDC_IR_FLOAT && p->reg < 32; /* A variable argument. */
        xdc_ir_id value = general ? r_cast(l, r_read(l, p->reg, p->type.bits), p->type) : p->type.kind != XDC_IR_FLOAT ? r_read(l, p->reg, p->type.bits) : l->target->doubles ? r_more_real(l, 32 + p->reg - XDC_A64_V0, p->type.bits) : r_real(l, 32 + p->reg - XDC_A64_V0, p->type.bits);
        if (value == XDC_IR_NONE) return false;
        inputs[count++] = xdc_ir_make(l->graph, XDC_IR_COPY, p->type, &value, 1, 0, r_origin(l, (unsigned)i));
    }
    if (through != XDC_IR_NONE) inputs[count++] = through;
    const xdc_ir_type type = callee->return_type;
    const xdc_ir_id call = xdc_ir_make(l->graph, XDC_IR_CALL, type.bits ? type : r_memory_type(), inputs, count, through != XDC_IR_NONE ? 0 : target, r_origin(l, 0));
    if (call == XDC_IR_NONE) return false;
    l->graph->nodes[call].effects = callee->memory_effects;
    l->graph->nodes[call].indirect_call = through != XDC_IR_NONE;
    l->graph->nodes[call].does_not_return = callee->does_not_return;
    if (!xdc_ir_name(l->graph, call, through != XDC_IR_NONE ? "indirect" : callee->name)) return false;
    if (callee->memory_effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        const xdc_ir_id next = xdc_ir_make(l->graph, XDC_IR_MEMORY_CLOBBER, r_memory_type(), (xdc_ir_id[]){memory, call}, 2, 0, r_origin(l, 0));
        if (next == XDC_IR_NONE || !xdc_ir_write(l->graph, XDC_A64_MEMORY, next)) return false;
    }
    for (unsigned reg = 0; reg < 31; reg++)
        if (callee->clobbered_registers >> reg & 1) {
            /* The operand names the register to the return link proof. */
            const xdc_ir_id value = xdc_ir_make(l->graph, XDC_IR_UNDEFINED, r_type(l->bits), reg == 30 ? &prior_link : NULL, reg == 30, 0, r_origin(l, reg));
            if (!xdc_ir_write(l->graph, reg, value)) return false;
        }
    for (unsigned reg = 0; reg < 32; reg++)
        if ((l->target->volatile_float & ~callee->preserved_vectors) >> reg & 1 && (!r_undefine(l, XDC_A64_V0 + reg, 64) || (l->target->pairs && reg < 16 && !r_undefine(l, XDC_A64_HIGH0 + reg, 64)))) return false;
    if (!r_undefine(l, XDC_A64_N, 1)) return false;
    for (unsigned bit = XDC_ROP_FIELD0; l->target->fields && bit <= XDC_ROP_CARRY; bit++) /* The kept condition bits too: nothing shows that they are. */
        if (!r_undefine(l, r_bit(l, bit), 1)) return false;
    if (!xdc_ir_write(l->graph, XDC_A64_FP_STATE,
                      xdc_ir_make(l->graph, XDC_IR_FP_STATE_CLOBBER, r_memory_type(), (xdc_ir_id[]){xdc_ir_read(l->graph, XDC_A64_FP_STATE), call}, 2, 0, r_origin(l, 0))))
        return false;
    if (type.bits) {
        const unsigned whole = type.kind == XDC_IR_FLOAT ? 64 : l->bits, to = type.kind == XDC_IR_FLOAT ?
            XDC_A64_V0 + (l->target->window && type.bits == 32 ? 16 : l->target->float_result) : l->target->result;
        xdc_ir_id value = call;
        if (type.kind == XDC_IR_FLOAT && l->target->doubles) return r_more_set_real(l, 32 + l->target->float_result, value, type.bits) && (callee->does_not_return ? xdc_ir_noreturn(l->graph) : !tail || r_return(l));
        if (type.kind == XDC_IR_FLOAT) value = r_cast(l, value, r_type(type.bits));
        if (type.bits == 1) value = r_make(l, XDC_IR_ZEXT, 8, &value, 1, 0);
        if (type.bits > whole) {
            const unsigned low = l->image->big ? l->target->result_high : l->target->result, high = l->image->big ? l->target->result : l->target->result_high;
            if (!xdc_ir_write(l->graph, low, r_resize(l, value, 64, 32, false)) ||
                !xdc_ir_write(l->graph, high, r_resize(l, r_binary(l, XDC_IR_LSHR, 64, value, r_constant(l, 64, 32)), 64, 32, false)))
                return false;
        } else {
            if (type.bits < whole) value = r_make(l, XDC_IR_INSERT, whole, (xdc_ir_id[]){r_make(l, XDC_IR_UNDEFINED, whole, NULL, 0, 0), value}, 2, 0);
            if (!xdc_ir_write(l->graph, to, value) || (l->target->pairs && to >= XDC_A64_V0 && !xdc_ir_write(l->graph, to - XDC_A64_V0 + XDC_A64_HIGH0, value))) return false;
        }
    }
    if (callee->does_not_return) return xdc_ir_noreturn(l->graph);
    return !tail || r_return(l);
}
static uint32_t r_block(const risc_lifter *l, uint64_t address)
{
    const uint64_t at = address - l->input->address;
    return at < l->input->code_size && !(at % l->target->step) ? l->blocks[at / l->target->step] : XDC_IR_NONE;
}
/* The test for one case, in a block of its own after the first. */
static bool r_case(risc_lifter *l, risc_switch *s, unsigned k)
{
    /* The guard already branched around this jump for every out-of-range
     * selector. The last in-range case is unconditional. A second edge to
     * the guard's fallback would carry a frame created only on this path. */
    const uint32_t yes = r_block(l, s->table.targets[k]);
    if (k + 1 == s->table.count) return yes != XDC_IR_NONE && xdc_ir_jump(l->graph, yes);
    const uint32_t no = s->helpers[k + 1];
    return yes != XDC_IR_NONE && no != XDC_IR_NONE && s->selector != XDC_IR_NONE && xdc_ir_branch(l->graph, r_binary(l, XDC_IR_EQ, 1, s->selector, r_constant(l, l->bits, k)), yes, no);
}
/* A call out of a register window: the outgoing registers are the callee's
 * incoming ones, and it keeps this function's. */
static bool r_trade(risc_lifter *l, unsigned window)
{
    for (unsigned k = 0; k < l->target->arguments; k++) {
        const xdc_ir_id a = xdc_ir_read(l->graph, k), b = xdc_ir_read(l->graph, k + window);
        if (a == XDC_IR_NONE || b == XDC_IR_NONE || !xdc_ir_write(l->graph, k, b) || !xdc_ir_write(l->graph, k + window, a)) return false;
    }
    return true;
}
static bool r_window_call(risc_lifter *l, uint64_t target, xdc_ir_id through)
{
    const unsigned window = risc_window(l->image);
    const size_t known = through != XDC_IR_NONE ? l->input->indirect_call_count : l->input->callee_count;
    bool returns = true;
    if (!window) return r_call(l, target, false, through);
    for (size_t i = 0; i < known; i++) {
        const xdc_arm64_callee *c = (through != XDC_IR_NONE ? l->input->indirect_calls : l->input->callees) + i;
        if (c->address == (through != XDC_IR_NONE ? l->instruction->address : target)) {
            returns = !c->does_not_return;
            break;
        }
    }
    return r_trade(l, window) && r_call(l, target, false, through) && (!returns || r_trade(l, window));
}
static bool r_instruction(risc_lifter *l)
{
    const xdc_risc_instruction *d = l->instruction;
    const unsigned whole = l->bits;
    xdc_ir_id a = XDC_IR_NONE, b = XDC_IR_NONE;
    for (size_t i = 0; i < l->switch_count; i++)
        if (l->switches[i].table.compare == d->address) {
            if (!xdc_ir_write(l->graph, XDC_A64_SELECTOR, r_read(l, l->switches[i].table.selector, whole))) return false;
            break;
        }
    for (unsigned pass = 0; pass < 2; pass++) {
        if (pass == (d->delayed ? 0u : 1u)) {
            if (d->end == XDC_END_BRANCH) {
                if (r_bit(l, d->rs) != XDC_IR_NONE) a = xdc_ir_read(l->graph, r_bit(l, d->rs));
                else a = r_binary(l, (xdc_ir_op)d->ir, 1, r_read(l, d->rs, whole), r_read(l, d->rt, whole));
                if (r_bit(l, d->rs) != XDC_IR_NONE && d->ir == XDC_IR_EQ) a = r_not(l, a);
                if (a == XDC_IR_NONE) return false;
            }
            if (d->end == XDC_END_CALL_REG || d->end == XDC_END_JUMP_REG) {
                b = r_read(l, d->rs, whole);
                if (b == XDC_IR_NONE) return false;
            }
        } else
            for (unsigned i = 0; i < d->count; i++)
                if (!r_operation(l, d->op + i)) return false;
    }
    switch (d->end) {
        case XDC_END_NONE: return true;
        case XDC_END_JUMP: {
            const uint32_t to = r_block(l, d->target);
            return to != XDC_IR_NONE ? xdc_ir_jump(l->graph, to) : r_call(l, d->target, true, XDC_IR_NONE);
        }
        case XDC_END_BRANCH: {
            const uint32_t no = r_block(l, d->address + d->size);
            if (d->return_taken) {
                /* A loop can leave through bclr without a separate blr anywhere. */
                const uint32_t yes = xdc_ir_add_control_block(l->graph, r_block(l, d->address));
                return yes != XDC_IR_NONE && no != XDC_IR_NONE && xdc_ir_branch(l->graph, a, yes, no) &&
                       xdc_ir_begin_block(l->graph, yes) && r_return(l);
            }
            const uint32_t yes = r_block(l, d->target);
            return yes != XDC_IR_NONE && no != XDC_IR_NONE && xdc_ir_branch(l->graph, a, yes, no);
        }
        case XDC_END_CALL: return r_window_call(l, d->target, XDC_IR_NONE);
        case XDC_END_CALL_REG: return r_window_call(l, 0, b);
        case XDC_END_RETURN: return r_return(l);
        case XDC_END_JUMP_REG:
            for (size_t i = 0; i < l->switch_count; i++)
                if (l->switches[i].address == d->address) {
                    l->switches[i].selector = xdc_ir_read(l->graph, XDC_A64_SELECTOR);
                    return r_case(l, l->switches + i, 0);
                }
            return r_call(l, 0, true, b);
        default: return false; /* A trap. */
    }
}
static bool r_same(const risc_lifter *l, const risc_switch *s, uint64_t from, const risc_given *given)
{
    risc_table *again = (risc_table *)malloc(sizeof(*again));
    const bool same = again && risc_jump(l->image, s->address, from, l->input->address, l->input->code_size, given, again) == 1 && again->compare == s->table.compare &&
                      again->selector == s->table.selector && again->fallback == s->table.fallback && again->count == s->table.count &&
                      !memcmp(again->targets, s->table.targets, again->count * sizeof(again->targets[0]));
    free(again);
    return same;
}
/* The straight line that proves a table must be one: again, from the last
 * place another jump enters it. What that shorter line takes from before the
 * entry (a loop loads its limit and its table once) has to be a constant on
 * every way in; the graph shows it, see xdc_risc_confirm. */
static bool r_proved(const risc_lifter *l, risc_switch *s)
{
    const unsigned step = l->target->step;
    size_t at = (size_t)(s->address - l->input->address) / step;
    while (at && !l->body.targeted[at]) at--;
    const uint64_t from = l->input->address + at * step;
    if (r_same(l, s, from, NULL)) return true;
    uint64_t line[RISC_LINE];
    const unsigned count = risc_table_line(l->image, s->address, l->input->address, line);
    unsigned before = 0;
    while (before < count && line[before] != from) before++;
    jump_run *r = (jump_run *)calloc(1, sizeof(*r));
    risc_given given = {0};
    bool ok = r && before < count && jump_line(l->image, line, before, NULL, r);
    for (unsigned i = 0; ok && i < 32; i++)
        if (r->reg[i].known) given.known |= UINT32_C(1) << i, given.value[i] = r->reg[i].value;
    free(r);
    if (!ok || !r_same(l, s, from, &given)) return false;
    for (unsigned i = 0; i < 32; i++) {
        if (!(given.known >> i & 1)) continue;
        given.known &= ~(UINT32_C(1) << i);
        if (!r_same(l, s, from, &given)) given.known |= UINT32_C(1) << i;
    }
    s->entry = from;
    s->given = given;
    return true;
}
static bool r_entry(risc_lifter *l)
{
    const xdc_arm64_input *input = l->input;
    xdc_ir_graph *g = l->graph;
    uint64_t bound = 0;
    if (l->image->mips_pic && !xdc_ir_set_initial(g, 17, r_constant(l, 32, input->address)))
        return r_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "PIC entry allocation", input->address);
    if (!xdc_ir_set_initial(g, XDC_A64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, r_memory_type(), NULL, 0, 0, r_origin(l, 0))))
        return r_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "floating state allocation", input->address);
    for (size_t i = 0; i < input->parameter_count; i++) {
        const xdc_arm64_parameter *p = input->parameters + i;
        if (!r_place(l, p) || bound >> p->reg & 1) return r_error(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid parameter binding", input->address);
        bound |= UINT64_C(1) << p->reg;
        const unsigned whole = g->variable_bits[p->reg];
        xdc_ir_id value = xdc_ir_parameter(g, p->type, p->name);
        if (p->type.bits == 1) value = r_make(l, XDC_IR_ZEXT, 8, &value, 1, 0);
        if (p->type.kind == XDC_IR_FLOAT) value = r_cast(l, value, r_type(p->type.bits));
        /* Both 64-bit conventions pass 32-bit integers sign-extended. */
        /* PowerPC and SPARC extend by the type; a body that reads the upper half takes all 64 bits. */
        if (p->type.kind == XDC_IR_INTEGER && p->type.bits == 32 && whole == 64) value = r_resize(l, value, 32, 64, !l->target->fields || p->type.is_signed);
        else if (p->type.bits < whole) value = r_make(l, XDC_IR_INSERT, whole, (xdc_ir_id[]){g->initial[p->reg], value}, 2, 0);
        if (value == XDC_IR_NONE || !xdc_ir_set_initial(g, p->reg, value)) return r_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "parameter allocation", input->address);
    }
    for (unsigned i = 0; l->target->pairs && i < 16; i++) /* The single in an even register: see r_write. */
        if (!xdc_ir_set_initial(g, XDC_A64_HIGH0 + i, g->initial[XDC_A64_V0 + i])) return r_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "register view", input->address);
    xdc_ir_type pointer = r_type(l->bits);
    pointer.kind = XDC_IR_POINTER;
    const xdc_ir_id stack = xdc_ir_make(g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, r_origin(l, 0));
    if (stack == XDC_IR_NONE || !xdc_ir_set_initial(g, XDC_A64_SP, stack)) return r_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "stack origin allocation", input->address);
    for (size_t i = 0; i < input->callee_count + input->indirect_call_count; i++) {
        const xdc_arm64_callee *c = i < input->callee_count ? input->callees + i : input->indirect_calls + (i - input->callee_count);
        bool ok = c->parameter_count <= 31 && (!c->parameter_count || c->parameters) && !(c->clobbered_registers >> 31) && r_scalar(l, c->return_type, true) && !c->summary &&
                  !(c->does_not_return && c->return_type.bits);
        uint64_t taken = 0;
        unsigned stack_count = 0;
        for (size_t k = 0; ok && k < c->parameter_count; k++) {
            const xdc_arm64_parameter *p = c->parameters + k;
            if (p->reg >= XDC_A64_STACK) {
                ok = p->reg == XDC_A64_STACK + stack_count++ && p->type.kind == XDC_IR_INTEGER &&
                     (p->type.bits == 32 || p->type.bits == l->bits);
                continue;
            }
            ok = c->parameters[k].type.bits != 1 && r_place(l, c->parameters + k) && !(taken >> c->parameters[k].reg & 1);
            taken |= UINT64_C(1) << c->parameters[k].reg;
        }
        if (!ok) return r_error(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee contract", input->address);
    }
    return true;
}
/* The constant part of a sum; what is not constant counts nothing. */
static uint64_t r_constant_part(const xdc_ir_graph *g, xdc_ir_id id, uint64_t mask, unsigned depth)
{
    id = id == XDC_IR_NONE ? id : xdc_ir_resolve(g, id);
    if (id >= g->node_count || depth > 16) return 0;
    const xdc_ir_node *n = g->nodes + id;
    if ((n->facts.known & n->facts.defined & mask) == mask) return n->facts.value & mask;
    if (n->op == XDC_IR_COPY) return r_constant_part(g, n->inputs[0], mask, depth + 1);
    if (n->op == XDC_IR_ADD) return (r_constant_part(g, n->inputs[0], mask, depth + 1) + r_constant_part(g, n->inputs[1], mask, depth + 1)) & mask;
    return 0;
}
typedef struct r_places {
    const xdc_arm64_code *code;
    const xdc_ir_graph *graph;
    bool big;
    unsigned bits;
    uint64_t body, size;
} r_places;
/* Whether an address read for a destination lies in a table of places inside
 * the body: such a jump is a switch and no call through a pointer. */
static bool r_case_table(const r_places *p, xdc_ir_id address)
{
    const xdc_ir_graph *g = p->graph;
    xdc_ir_id seen[256] = {address == XDC_IR_NONE ? address : xdc_ir_resolve(g, address)};
    size_t count = 1;
    for (size_t at = 0; at < count; at++) {
        uint64_t entry;
        if (seen[at] >= g->node_count) continue;
        const uint64_t base = r_constant_part(g, seen[at], xdc_pc_width_mask(p->bits), 0);
        if (base && image_constant(p->code, p->big, base, p->bits / 8, &entry) && entry - p->body - 1 < p->size - 1) return true;
        const xdc_ir_node *n = g->nodes + seen[at];
        if (n->op != XDC_IR_PHI && n->op != XDC_IR_COPY && n->op != XDC_IR_ADD) continue;
        for (size_t i = 0; i < n->input_count; i++) {
            const xdc_ir_id id = n->inputs[i] == XDC_IR_NONE ? n->inputs[i] : xdc_ir_resolve(g, n->inputs[i]);
            size_t k = 0;
            while (k < count && seen[k] != id) k++;
            if (k < count) continue;
            if (count == sizeof(seen) / sizeof(*seen)) return true; /* Too much to look at. */
            seen[count++] = id;
        }
    }
    return false;
}
bool xdc_risc_calls_case(const xdc_arm64_code *code, bool big, unsigned bits, uint64_t body, uint64_t size, const xdc_ir_graph *graph)
{
    const r_places places = {code, graph, big, bits, body, size};
    for (size_t i = 0; i < graph->node_count && size > 1; i++) {
        const xdc_ir_node *n = graph->nodes + i;
        if (n->op != XDC_IR_CALL || !n->indirect_call || !n->input_count) continue;
        xdc_ir_id to = xdc_ir_resolve(graph, n->inputs[n->input_count - 1]);
        for (unsigned k = 0; k < 8 && to < graph->node_count && graph->nodes[to].op == XDC_IR_COPY; k++) to = xdc_ir_resolve(graph, graph->nodes[to].inputs[0]);
        if (to < graph->node_count && graph->nodes[to].op == XDC_IR_LOAD && r_case_table(&places, graph->nodes[to].inputs[1])) return true;
    }
    return false;
}
bool xdc_risc_confirm(const xdc_risc_image *image, const xdc_ir_graph *graph)
{
    const uint64_t mask = xdc_pc_width_mask(image->bits);
    if (xdc_risc_calls_case(&image->code, image->big, image->bits, image->body, image->body_size, graph)) return false;
    for (size_t i = 0; i < image->expected_count; i++) {
        const xdc_ir_id value = image->expected[i].value == XDC_IR_NONE ? XDC_IR_NONE : xdc_ir_resolve(graph, image->expected[i].value);
        if (value >= graph->node_count) return false;
        const xdc_pc_bitvector facts = graph->nodes[value].facts;
        if ((facts.known & facts.defined & mask) != mask || ((facts.value ^ image->expected[i].constant) & mask)) return false;
    }
    return true;
}
bool xdc_risc_lift(const xdc_arm64_input *input, xdc_risc_image *image, const xxdecompiler_options *options, xdc_ir_graph *graph, xxdecompiler_result *diagnostic)
{
    if (diagnostic) memset(diagnostic, 0, sizeof(*diagnostic));
    if (!graph) return false;
    memset(graph, 0, sizeof(*graph));
    const xdc_risc_target *target = image ? risc_target(image) : NULL;
    if (!target || !input || !input->code || !input->code_size || input->code_size % target->step || input->address % target->step || input->code_size > 16u * 1024u * 1024u ||
        input->address > UINT64_MAX - input->code_size || input->parameter_count > 31 || (input->parameter_count && !input->parameters) || input->callee_count > 64 ||
        (input->callee_count && !input->callees) || input->flow_override_count || input->address < image->code.address ||
        input->address - image->code.address > image->code.size || image->code.size - (size_t)(input->address - image->code.address) < input->code_size) {
        xdc_fail(diagnostic, XXDECOMPILER_INVALID_ARGUMENT, 0, "RISC: invalid function input");
        return false;
    }
    risc_lifter l = {0};
    l.input = input;
    l.image = image;
    l.target = target;
    l.graph = graph;
    l.diagnostic = diagnostic;
    l.bits = image->bits;
    if (!r_scalar(&l, input->return_type, true)) return r_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid result type", input->address);
    const size_t limit = options && options->max_instructions ? options->max_instructions : 100000, block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    if (limit > 1000000 || block_limit > 65536) return r_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid graph limits", input->address);
    unsigned widths[XDC_A64_VARIABLES];
    for (unsigned i = 0; i < XDC_A64_VARIABLES; i++)
        widths[i] = i < 32 || i == XDC_A64_SELECTOR ? l.bits : i < 36 || (target->fields && i >= XDC_A64_HIGH0 && i < XDC_A64_HIGH0 + 32) ? 1 : i == XDC_A64_MEMORY || i == XDC_A64_FP_STATE ? 0 : 64;
    if (!xdc_ir_graph_init(graph, widths, XDC_A64_VARIABLES, limit * 64 + 128, block_limit))
        return r_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", input->address);
    graph->big_endian = image->big;
    if (!r_entry(&l)) return false;
    const char *error = NULL;
    uint64_t where = input->address;
    const xxdecompiler_status status = risc_reach(image, input->address, input->code_size, limit, input, &l.body, &l.switches, &l.switch_count, &error, &where);
    bool ok = status == XXDECOMPILER_OK;
    if (!ok) r_error(&l, status, status == XXDECOMPILER_LIMIT_REACHED ? "resource-limit" : !strcmp(error, "instruction semantics") ? "unsupported-semantics" : "cfg-structuring", error, where);
    for (size_t i = 0; ok && i < l.switch_count; i++)
        if (!r_proved(&l, l.switches + i)) ok = r_error(&l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a switch entered below its range check", l.switches[i].address);
    l.blocks = ok ? (uint32_t *)malloc(l.body.steps * sizeof(*l.blocks)) : NULL;
    if (ok && !l.blocks) ok = r_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "block map allocation", input->address);
    for (size_t i = 0; ok && i < l.body.steps; i++) l.blocks[i] = XDC_IR_NONE;
    for (size_t i = 0; ok && i < l.body.steps; i++)
        if (l.body.map[i] != XDC_IR_NONE) ok = (l.blocks[i] = xdc_ir_add_block(graph, input->address + i * target->step)) != XDC_IR_NONE;
    for (size_t i = 0; ok && i < l.switch_count; i++)
        for (unsigned k = 1; ok && k < l.switches[i].table.count; k++)
            ok = (l.switches[i].helpers[k] = xdc_ir_add_control_block(graph, r_block(&l, l.switches[i].address))) != XDC_IR_NONE;
    for (size_t i = 0; ok && i < l.body.steps; i++) {
        if (l.blocks[i] == XDC_IR_NONE) continue;
        l.instruction = l.body.list + l.body.map[i];
        l.sequence = 0;
        ok = xdc_ir_begin_block(graph, l.blocks[i]) && (i || !target->doubles || r_more_entry(&l));
        for (size_t k = 0; ok && k < l.switch_count; k++)
            for (unsigned reg = 0; ok && reg < 32; reg++) {
                const risc_switch *s = l.switches + k;
                if (s->entry != l.instruction->address || !(s->given.known >> reg & 1)) continue;
                xdc_risc_expected *grown = (xdc_risc_expected *)realloc(image->expected, (image->expected_count + 1) * sizeof(*grown));
                if (!grown) ok = r_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "switch allocation", s->address);
                else {
                    image->expected = grown;
                    grown[image->expected_count++] = (xdc_risc_expected){xdc_ir_read(graph, reg), s->given.value[reg]};
                }
            }
        if (ok && !r_instruction(&l)) {
            if (!diagnostic || diagnostic->status == XXDECOMPILER_OK)
                r_error(&l, graph->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, graph->error ? "resource-limit" : "unsupported-semantics",
                        graph->error ? graph->error : "instruction semantics", l.instruction->address);
            ok = false;
        }
        if (ok && graph->blocks[l.blocks[i]].terminator == XDC_IR_OPEN) {
            const uint32_t next = r_block(&l, l.instruction->address + l.instruction->size);
            ok = next != XDC_IR_NONE && xdc_ir_jump(graph, next);
        }
    }
    for (size_t i = 0; ok && i < l.switch_count; i++) {
        l.instruction = l.body.list + l.body.map[(l.switches[i].address - input->address) / target->step];
        for (unsigned k = 1; ok && k < l.switches[i].table.count; k++) {
            l.sequence = UINT32_C(0x80000000) + k * 4;
            ok = xdc_ir_begin_block(graph, l.switches[i].helpers[k]) && r_case(&l, l.switches + i, k);
        }
    }
    if (!ok && diagnostic && diagnostic->status == XXDECOMPILER_OK)
        r_error(&l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", graph->error ? graph->error : "graph construction", l.instruction ? l.instruction->address : input->address);
    risc_body_free(&l.body);
    free(l.switches);
    free(l.blocks);
    return ok;
}
