/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_m68k.h"
#include "xxdecompiler_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- instructions --------------------------------------------------------
 * Registers are numbered D0..D7 = 0..7 and A0..A7 = 8..15 here. */
enum { EA_NONE, EA_DREG, EA_AREG, EA_IND, EA_POSTINC, EA_PREDEC, EA_DISP, EA_INDEX, EA_ABS, EA_PCDISP, EA_PCINDEX, EA_IMM };
typedef struct m68k_ea {
    uint8_t mode, reg, index, index_long, scale;
    int32_t disp;   /* DISP, INDEX and PCINDEX. */
    uint32_t value; /* ABS: the address. PCDISP: the address. PCINDEX: the address before the index. IMM. */
} m68k_ea;
enum {
    OP_INVALID, OP_MOVE, OP_MOVEA, OP_MOVEQ, OP_LEA, OP_PEA, OP_CLR, OP_NEG, OP_NOT, OP_TST, OP_EXT, OP_SWAP, OP_ADD, OP_SUB, OP_AND, OP_OR, OP_EOR, OP_CMP,
    OP_ADDA, OP_SUBA, OP_CMPA, OP_MULU, OP_MULS, OP_MULL, OP_SHIFT, OP_BCC, OP_BSR, OP_DBF, OP_SCC, OP_JMP, OP_JSR, OP_RTS, OP_LINK, OP_UNLK, OP_MOVEM, OP_BIT,
    OP_EXG, OP_NOP
};
typedef struct m68k_insn {
    uint8_t op, size, cc, length;
    /* SHIFT: 0 arithmetic, 1 logical, 3 rotate, and 4 when left. BIT: 0 TST, 1
     * CHG, 2 CLR, 3 SET. EXT: bytes of the source. MULL: 1 signed. MOVEM: 1 to
     * registers. */
    uint8_t kind;
    bool direct;     /* JMP and JSR: target is the destination. */
    uint8_t jumps;   /* Incoming jumps, saturated at two. */
    uint16_t mask;   /* MOVEM: D0 in bit 0, A7 in bit 15. */
    uint32_t target; /* BCC, BSR, DBF, and JMP or JSR when direct. */
    m68k_ea src, dst;
} m68k_insn;
typedef struct m68k_reader {
    const uint8_t *code, *valid;
    size_t size, at;
    uint32_t address;
    bool cpu020, bad;
} m68k_reader;
static unsigned rd16(m68k_reader *r)
{
    if (r->at + 2 > r->size || (r->valid && (!r->valid[r->at] || !r->valid[r->at + 1]))) {
        r->bad = true;
        return 0;
    }
    unsigned v = (unsigned)r->code[r->at] << 8 | r->code[r->at + 1];
    r->at += 2;
    return v;
}
static uint32_t rd32(m68k_reader *r)
{
    uint32_t high = rd16(r);
    return high << 16 | rd16(r);
}
static bool rd_index(m68k_reader *r, m68k_ea *e)
{
    unsigned x = rd16(r);
    if (r->bad || (x & 0x100)) return false; /* The 68020's full format is not a compiler's. */
    e->index = (uint8_t)(x >> 12);
    e->index_long = (x >> 11) & 1;
    e->scale = (uint8_t)(1u << ((x >> 9) & 3));
    e->disp = (int8_t)x;
    return e->scale == 1 || r->cpu020;
}
static bool rd_ea(m68k_reader *r, unsigned mode, unsigned reg, unsigned size, m68k_ea *e)
{
    memset(e, 0, sizeof(*e));
    e->reg = (uint8_t)reg;
    e->scale = 1;
    switch (mode) {
        case 0: e->mode = EA_DREG; return true;
        case 1: e->mode = EA_AREG; return size != 1;
        case 2: e->mode = EA_IND; return true;
        case 3: e->mode = EA_POSTINC; return true;
        case 4: e->mode = EA_PREDEC; return true;
        case 5:
            e->mode = EA_DISP;
            e->disp = (int16_t)rd16(r);
            return !r->bad;
        case 6: e->mode = EA_INDEX; return rd_index(r, e);
        default: break;
    }
    switch (reg) {
        case 0:
            e->mode = EA_ABS;
            e->value = (uint32_t)(int32_t)(int16_t)rd16(r);
            return !r->bad;
        case 1:
            e->mode = EA_ABS;
            e->value = rd32(r);
            return !r->bad;
        case 2: {
            uint32_t base = r->address + (uint32_t)r->at;
            e->mode = EA_PCDISP;
            e->value = base + (uint32_t)(int32_t)(int16_t)rd16(r);
            return !r->bad;
        }
        case 3: {
            uint32_t base = r->address + (uint32_t)r->at;
            e->mode = EA_PCINDEX;
            if (!rd_index(r, e)) return false;
            e->value = base + (uint32_t)e->disp;
            return true;
        }
        case 4:
            e->mode = EA_IMM;
            if (size == 4) e->value = rd32(r);
            else if (size == 2) e->value = rd16(r);
            else if (size == 1) e->value = rd16(r) & 0xff;
            else return false;
            return !r->bad;
        default: return false;
    }
}
static bool ea_memory(const m68k_ea *e)
{
    return e->mode >= EA_IND && e->mode <= EA_PCINDEX;
}
static bool ea_writable(const m68k_ea *e)
{
    return e->mode >= EA_DREG && e->mode <= EA_ABS;
}
/* The modes that name an address without stepping a register. */
static bool ea_control(const m68k_ea *e)
{
    return e->mode == EA_IND || (e->mode >= EA_DISP && e->mode <= EA_PCINDEX);
}
static m68k_ea ea_register(unsigned reg)
{
    m68k_ea e = {0};
    e.mode = reg < 8 ? EA_DREG : EA_AREG;
    e.reg = (uint8_t)(reg & 7);
    e.scale = 1;
    return e;
}
static m68k_ea ea_immediate(uint32_t value)
{
    m68k_ea e = {0};
    e.mode = EA_IMM;
    e.value = value;
    e.scale = 1;
    return e;
}
/* One instruction. 0 for what is no instruction, or none of those a C
 * compiler writes: the caller refuses the function. */
static unsigned m68k_decode(const uint8_t *code, const uint8_t *valid, size_t available, uint32_t address, bool cpu020, m68k_insn *x)
{
    static const uint8_t sizes[4] = {1, 2, 4, 0};
    m68k_reader r = {code, valid, available, 0, address, cpu020, false};
    memset(x, 0, sizeof(*x));
    const unsigned w = rd16(&r), line = w >> 12, mode = (w >> 3) & 7, reg = w & 7, top = (w >> 9) & 7, sz = (w >> 6) & 3;
    bool ok = false;
    if (r.bad) return 0;
    switch (line) {
        case 0:
            if ((w & 0x100) || top == 4) {
                if ((w & 0x100) && mode == 1) break; /* MOVEP */
                x->op = OP_BIT;
                x->kind = (uint8_t)sz;
                x->size = mode == 0 ? 4 : 1;
                x->src = (w & 0x100) ? ea_register(top) : ea_immediate(rd16(&r) & 0xff);
                ok = rd_ea(&r, mode, reg, 1, &x->dst) && ea_writable(&x->dst);
                break;
            }
            if (top == 7 || sz == 3) break;
            {
                static const uint8_t ops[7] = {OP_OR, OP_AND, OP_SUB, OP_ADD, OP_INVALID, OP_EOR, OP_CMP};
                x->op = ops[top];
                x->size = sizes[sz];
                x->src = ea_immediate(x->size == 4 ? rd32(&r) : rd16(&r) & (x->size == 1 ? 0xffu : 0xffffu));
                ok = rd_ea(&r, mode, reg, x->size, &x->dst) && ea_writable(&x->dst) && x->dst.mode != EA_AREG;
            }
            break;
        case 1:
        case 2:
        case 3:
            x->size = line == 1 ? 1 : line == 2 ? 4 : 2;
            ok = rd_ea(&r, mode, reg, x->size, &x->src) && rd_ea(&r, (w >> 6) & 7, top, x->size, &x->dst) && ea_writable(&x->dst);
            x->op = x->dst.mode == EA_AREG ? OP_MOVEA : OP_MOVE;
            break;
        case 4:
            if ((w & 0xf1c0) == 0x41c0) {
                x->op = OP_LEA;
                x->size = 4;
                x->dst = ea_register(8 + top);
                ok = rd_ea(&r, mode, reg, 4, &x->src) && ea_control(&x->src);
            } else if (w == 0x4e75) {
                x->op = OP_RTS;
                ok = true;
            } else if (w == 0x4e71) {
                x->op = OP_NOP;
                ok = true;
            } else if ((w & 0xfff8) == 0x4e50) {
                x->op = OP_LINK;
                x->dst = ea_register(8 + reg);
                x->src = ea_immediate((uint32_t)(int32_t)(int16_t)rd16(&r));
                ok = reg != 7;
            } else if ((w & 0xfff8) == 0x4e58) {
                x->op = OP_UNLK;
                x->dst = ea_register(8 + reg);
                ok = reg != 7;
            } else if ((w & 0xff80) == 0x4e80) {
                x->op = (w & 0x40) ? OP_JMP : OP_JSR;
                ok = rd_ea(&r, mode, reg, 4, &x->src) && ea_control(&x->src);
                x->direct = x->src.mode == EA_ABS || x->src.mode == EA_PCDISP;
                x->target = x->src.value;
            } else if ((w & 0xfff8) == 0x4840) {
                x->op = OP_SWAP;
                x->size = 4;
                x->dst = ea_register(reg);
                ok = true;
            } else if ((w & 0xffc0) == 0x4840) {
                x->op = OP_PEA;
                x->size = 4;
                ok = rd_ea(&r, mode, reg, 4, &x->src) && ea_control(&x->src);
            } else if ((w & 0xfff8) == 0x4880 || (w & 0xfff8) == 0x48c0 || ((w & 0xfff8) == 0x49c0 && cpu020)) {
                x->op = OP_EXT;
                x->size = (w & 0xfff8) == 0x4880 ? 2 : 4;
                x->kind = (w & 0xfff8) == 0x48c0 ? 2 : 1;
                x->dst = ea_register(reg);
                ok = true;
            } else if ((w & 0xfb80) == 0x4880) {
                x->op = OP_MOVEM;
                x->size = (w & 0x40) ? 4 : 2;
                x->kind = (w >> 10) & 1;
                x->mask = (uint16_t)rd16(&r);
                ok = rd_ea(&r, mode, reg, x->size, &x->dst) && (x->dst.mode == EA_IND || x->dst.mode == EA_DISP || x->dst.mode == (x->kind ? EA_POSTINC : EA_PREDEC));
                if (ok && x->dst.mode == EA_PREDEC) {
                    unsigned reversed = 0;
                    for (unsigned i = 0; i < 16; i++)
                        if (x->mask >> i & 1) reversed |= 1u << (15 - i);
                    x->mask = (uint16_t)reversed;
                }
            } else if ((w & 0xffc0) == 0x4c00 && cpu020) {
                unsigned extension = rd16(&r);
                x->op = OP_MULL;
                x->size = 4;
                x->kind = (extension >> 11) & 1;
                x->dst = ea_register((extension >> 12) & 7);
                ok = !(extension & 0x87f8) && rd_ea(&r, mode, reg, 4, &x->src) && x->src.mode != EA_AREG;
            } else if (sz != 3 && ((w & 0xff00) == 0x4200 || (w & 0xff00) == 0x4400 || (w & 0xff00) == 0x4600 || (w & 0xff00) == 0x4a00)) {
                x->op = (w & 0xff00) == 0x4200 ? OP_CLR : (w & 0xff00) == 0x4400 ? OP_NEG : (w & 0xff00) == 0x4600 ? OP_NOT : OP_TST;
                x->size = sizes[sz];
                ok = rd_ea(&r, mode, reg, x->size, &x->dst) && ea_writable(&x->dst) && x->dst.mode != EA_AREG;
            }
            break;
        case 5:
            if (sz == 3) {
                x->cc = (uint8_t)((w >> 8) & 15);
                if (mode == 1) {
                    x->op = OP_DBF;
                    x->size = 2;
                    x->dst = ea_register(reg);
                    x->target = address + 2 + (uint32_t)(int32_t)(int16_t)rd16(&r);
                    ok = x->cc == 1; /* DBRA; the other conditions are no compiler's. */
                } else {
                    x->op = OP_SCC;
                    x->size = 1;
                    ok = rd_ea(&r, mode, reg, 1, &x->dst) && ea_writable(&x->dst);
                }
            } else {
                x->size = sizes[sz];
                x->src = ea_immediate(top ? top : 8);
                ok = rd_ea(&r, mode, reg, x->size, &x->dst) && ea_writable(&x->dst);
                x->op = (w & 0x100) ? OP_SUB : OP_ADD;
                if (ok && x->dst.mode == EA_AREG) { /* The whole register, and no flags. */
                    x->op = (w & 0x100) ? OP_SUBA : OP_ADDA;
                    x->size = 4;
                    x->dst = ea_register(8 + reg);
                }
            }
            break;
        case 6: {
            int32_t displacement = (int8_t)w;
            if (displacement == 0) displacement = (int16_t)rd16(&r);
            else if (displacement == -1) {
                if (!cpu020) break;
                displacement = (int32_t)rd32(&r);
            }
            x->cc = (uint8_t)((w >> 8) & 15);
            x->op = x->cc == 1 ? OP_BSR : OP_BCC;
            x->target = address + 2 + (uint32_t)displacement;
            ok = !(x->target & 1);
            break;
        }
        case 7:
            if (w & 0x100) break;
            x->op = OP_MOVEQ;
            x->size = 4;
            x->src = ea_immediate((uint32_t)(int32_t)(int8_t)w);
            x->dst = ea_register(top);
            ok = true;
            break;
        case 8:
        case 9:
        case 0xb:
        case 0xc:
        case 0xd: {
            const unsigned opmode = (w >> 6) & 7;
            const uint8_t plain = line == 8 ? OP_OR : line == 9 ? OP_SUB : line == 0xb ? OP_CMP : line == 0xc ? OP_AND : OP_ADD;
            if (opmode == 3 || opmode == 7) {
                if (line == 8) break; /* DIVU, DIVS: a quotient that may not fit. */
                if (line == 0xc) {
                    x->op = opmode == 3 ? OP_MULU : OP_MULS;
                    x->size = 2;
                    x->dst = ea_register(top);
                    ok = rd_ea(&r, mode, reg, 2, &x->src) && x->src.mode != EA_AREG;
                } else {
                    x->op = line == 9 ? OP_SUBA : line == 0xb ? OP_CMPA : OP_ADDA;
                    x->size = opmode == 3 ? 2 : 4;
                    x->dst = ea_register(8 + top);
                    ok = rd_ea(&r, mode, reg, x->size, &x->src);
                }
                break;
            }
            x->size = sizes[opmode & 3];
            if (opmode < 3) {
                x->op = plain;
                x->dst = ea_register(top);
                ok = rd_ea(&r, mode, reg, x->size, &x->src) && (x->src.mode != EA_AREG || line == 9 || line == 0xb || line == 0xd);
            } else if (mode == 0 && line == 0xb) {
                x->op = OP_EOR;
                x->src = ea_register(top);
                x->dst = ea_register(reg);
                ok = true;
            } else if (line == 0xc && ((w & 0xf1f8) == 0xc140 || (w & 0xf1f8) == 0xc148 || (w & 0xf1f8) == 0xc188)) {
                x->op = OP_EXG;
                x->size = 4;
                x->src = ea_register(((w & 0xf1f8) == 0xc148 ? 8 : 0) + top);
                x->dst = ea_register(((w & 0xf1f8) == 0xc140 ? 0 : 8) + reg);
                ok = true;
            } else if (mode >= 2) { /* Modes 0 and 1 are ADDX, SUBX, ABCD, SBCD and CMPM. */
                x->op = line == 0xb ? OP_EOR : plain;
                x->src = ea_register(top);
                ok = rd_ea(&r, mode, reg, x->size, &x->dst) && ea_writable(&x->dst);
            }
            break;
        }
        case 0xe:
            if (sz == 3 || ((w >> 3) & 3) == 2) break; /* Memory shifts, bit fields, and rotates through X. */
            x->op = OP_SHIFT;
            x->size = sizes[sz];
            x->kind = (uint8_t)(((w >> 3) & 3) | ((w & 0x100) ? 4 : 0));
            x->dst = ea_register(reg);
            x->src = (w & 0x20) ? ea_register(top) : ea_immediate(top ? top : 8);
            ok = true;
            break;
        default: break;
    }
    if (!ok || r.bad || x->op == OP_INVALID) return 0;
    x->length = (uint8_t)r.at;
    return (unsigned)r.at;
}
/* The registers an instruction writes, D0 in bit 0. A call writes those the
 * convention frees, which the caller adds. */
static unsigned m68k_written(const m68k_insn *x)
{
    unsigned mask = 0;
    const m68k_ea *both[2] = {&x->src, &x->dst};
    for (unsigned i = 0; i < 2; i++)
        if (both[i]->mode == EA_POSTINC || both[i]->mode == EA_PREDEC) mask |= 1u << (8 + both[i]->reg);
    switch (x->op) {
        case OP_CMP: case OP_CMPA: case OP_TST: case OP_BCC: case OP_JMP: case OP_NOP: case OP_RTS: break;
        case OP_BIT:
            if (x->kind && x->dst.mode == EA_DREG) mask |= 1u << x->dst.reg;
            break;
        case OP_PEA: case OP_BSR: case OP_JSR: mask |= 1u << 15; break;
        case OP_LINK: case OP_UNLK: mask |= 1u << 15 | 1u << (8 + x->dst.reg); break;
        case OP_MOVEM:
            if (x->kind) mask |= x->mask;
            break;
        case OP_EXG: mask |= 1u << (x->src.reg + (x->src.mode == EA_AREG ? 8 : 0));
        /* fall through */
        default:
            if (x->dst.mode == EA_DREG) mask |= 1u << x->dst.reg;
            if (x->dst.mode == EA_AREG) mask |= 1u << (8 + x->dst.reg);
            break;
    }
    return mask;
}

/* ---- a function's instructions, and its frame ---------------------------- */
/* MIXED: a frame address on one path here and not, or another, on the next.
 * Nothing can say which cell an access through it names, so a function that
 * uses the register while it is so is refused; most only leave it behind. */
enum { FRAME_UNSET, FRAME_KNOWN, FRAME_UNKNOWN, FRAME_MIXED };
typedef struct m68k_frame {
    bool reached;
    int32_t sp;       /* A7 is the incoming A7 plus this. */
    uint8_t state[7]; /* A0..A6. */
    int32_t at[7];    /* KNOWN: the register is the incoming A7 plus this. */
    bool d0;          /* Every path here has written D0. */
    uint8_t via0;     /* Bit r: the address A_r holds was made from the incoming A0. */
    /* What the registers hold of the caller's (D0 = 0 .. A7 = 15). */
    uint16_t prepared; /* Whole registers explicitly loaded since the last call. */
    uint8_t pushes;   /* Consecutive outgoing long pushes still at the top of the stack. */
    uint8_t own[16];  /* Low bytes the function has written. */
    uint8_t flags;    /* 1: Z is the function's own; 2: the other flags are. */
    uint16_t entry;   /* Bit r: the register holds what it held at the entry. */
    uint16_t saved;   /* Bit r: the frame cell at saved_at[r] holds what r held at the entry. */
    int32_t saved_at[16];
    /* The cells [dead_low, dead_high) went to a callee as its arguments: they
     * are its own to write, so what they hold is not what was put there. */
    int32_t dead_low, dead_high;
} m68k_frame;
/* The functions being followed, each for the one above it. */
typedef struct m68k_chain {
    struct m68k_chain *up;
    uint32_t target;
    unsigned room; /* The fewest cells a call of it from below has pushed. */
    unsigned depth;
    unsigned *budget;
} m68k_chain;
/* A function another calls. Registers are bits D0 = 0 .. A7 = 15, the flags 16. */
typedef struct m68k_summary {
    bool complete, returns, result, a0, frame_address;
    unsigned slots;
    uint32_t changed; /* Registers a return leaves with another value. */
    uint32_t live_in; /* Registers read before the function writes them. */
    uint32_t written;
    const char *problem;
} m68k_summary;
typedef struct m68k_nested {
    uint8_t state; /* 0 not looked at, 1 nothing known, 2 known. */
    bool result, a0;
    uint8_t slots;
    uint32_t changed, live_in;
    uint16_t arguments; /* Register operands of a vector call. */
} m68k_nested;
typedef struct m68k_code {
    const uint8_t *code, *valid;
    size_t size;
    uint32_t address;
    unsigned abi;
    bool cpu020;
    m68k_insn *insns;
    uint32_t *where; /* Address of each. */
    m68k_frame *frames;
    uint32_t *map; /* By half the offset: the instruction, or NONE. */
    size_t count, capacity;
    const char *problem;
    uint32_t problem_at;
    /* The cells [be_low, be_top) are an object other code may read. */
    int32_t be_low, be_top;
    int32_t be_high; /* The highest address taken. */
    bool escaped, frame_address, returns, result;
    unsigned slots, written;
    /* The image, for what the function's calls take and leave; without it
     * nothing is asked of them. callee: the function is followed for another
     * that calls it, and what it calls must be followed too. */
    const xdc_m68k_image *image;
    bool callee, args_a0, args_a7;
    m68k_chain *chain;
    m68k_nested *calls; /* By instruction. */
    uint32_t live_in, changed;
    /* The lifter's callees, for the cells each takes, when there is no image. */
    const xdc_x64_callee *callees;
    size_t callee_count;
    bool stale; /* A cell that went to a callee is read after the call. */
    uint32_t stale_at;
} m68k_code;
static void m68k_code_free(m68k_code *c)
{
    free(c->insns);
    free(c->where);
    free(c->frames);
    free(c->map);
    free(c->calls);
    c->calls = NULL;
    c->insns = NULL;
    c->where = NULL;
    c->frames = NULL;
    c->map = NULL;
}
static bool m68k_problem(m68k_code *c, const char *text, uint32_t at)
{
    if (!c->problem) {
        c->problem = text;
        c->problem_at = at;
    }
    return false;
}
static size_t m68k_index(const m68k_code *c, uint32_t address)
{
    uint64_t offset = (uint64_t)address - c->address;
    if (address < c->address || offset >= c->size || (offset & 1)) return SIZE_MAX;
    return c->map[offset / 2] == XDC_IR_NONE ? SIZE_MAX : c->map[offset / 2];
}
static bool m68k_enqueue(m68k_code *c, uint32_t address, uint32_t source)
{
    uint64_t offset = (uint64_t)address - c->address;
    if (address < c->address || offset >= c->size || (offset & 1)) return m68k_problem(c, "a branch leaves the function", source);
    if (c->map[offset / 2] != XDC_IR_NONE) return true;
    if (c->count >= c->capacity) return m68k_problem(c, "reachable instruction limit", source);
    c->map[offset / 2] = (uint32_t)c->count;
    c->where[c->count++] = address;
    return true;
}
/* Every instruction the entry reaches. False with problem set, or with none
 * for an allocation that failed. */
static bool m68k_walk(m68k_code *c, size_t limit)
{
    size_t halves = c->size / 2;
    if (!c->size || (c->address & 1)) return m68k_problem(c, "odd function address", c->address);
    c->capacity = halves < limit ? halves : limit;
    if (!c->capacity) c->capacity = 1;
    c->insns = calloc(c->capacity, sizeof(*c->insns));
    c->where = calloc(c->capacity, sizeof(*c->where));
    c->frames = calloc(c->capacity, sizeof(*c->frames));
    c->map = malloc((halves + 1) * sizeof(*c->map));
    c->calls = calloc(c->capacity, sizeof(*c->calls));
    if (!c->insns || !c->where || !c->frames || !c->map || !c->calls) return false;
    for (size_t i = 0; i <= halves; i++) c->map[i] = XDC_IR_NONE;
    if (!m68k_enqueue(c, c->address, c->address)) return false;
    for (size_t i = 0; i < c->count; i++) {
        const uint32_t at = c->where[i];
        const size_t offset = at - c->address;
        m68k_insn *x = c->insns + i;
        if (!m68k_decode(c->code + offset, c->valid ? c->valid + offset : NULL, c->size - offset, at, c->cpu020, x))
            return m68k_problem(c, "an instruction this decompiler does not describe", at);
        for (unsigned half = 1; half < x->length / 2u; half++)
            if (c->map[offset / 2 + half] != XDC_IR_NONE) return m68k_problem(c, "overlapping instructions", at);
        bool falls = true;
        switch (x->op) {
            case OP_RTS: falls = false; break;
            case OP_BCC:
                if (!m68k_enqueue(c, x->target, at)) return false;
                falls = x->cc != 0;
                break;
            case OP_DBF:
                if (!m68k_enqueue(c, x->target, at)) return false;
                break;
            case OP_JMP:
                if (!x->direct) return m68k_problem(c, "indirect jump", at);
                if (!m68k_enqueue(c, x->target, at)) return false;
                falls = false;
                break;
            default: break;
        }
        if (falls && !m68k_enqueue(c, at + x->length, at)) return m68k_problem(c, "missing instruction after fallthrough", at);
    }
    /* Count branch targets and reject jumps into an instruction. */
    for (size_t i = 0; i < c->count; i++) {
        const m68k_insn *x = c->insns + i;
        if (x->op == OP_BCC || x->op == OP_DBF || x->op == OP_JMP) {
            m68k_insn *to = c->insns + m68k_index(c, x->target);
            if (to->jumps < 2) ++to->jumps;
        }
        for (unsigned half = 1; half < c->insns[i].length / 2u; half++)
            if (c->map[(c->where[i] - c->address) / 2 + half] != XDC_IR_NONE) return m68k_problem(c, "overlapping instructions", c->where[i]);
    }
    return true;
}
static void m68k_escape(m68k_code *c, int32_t at)
{
    if (!c->escaped || at < c->be_low) c->be_low = at;
    if (!c->escaped || at > c->be_high) c->be_high = at;
    c->escaped = true;
}
static uint8_t frame_state(const m68k_frame *s, unsigned areg, int32_t *at)
{
    if (areg == 7) {
        *at = s->sp;
        return FRAME_KNOWN;
    }
    *at = s->at[areg];
    return s->state[areg];
}
/* An argument cell is read through this register. */
static void arg_access(m68k_code *c, const m68k_frame *s, unsigned areg)
{
    if (areg < 7 && (s->via0 >> areg & 1)) c->args_a0 = true;
    else c->args_a7 = true;
}
static bool frame_use(m68k_code *c, const m68k_frame *s, unsigned areg, uint32_t where)
{
    return areg >= 7 || s->state[areg] != FRAME_MIXED || m68k_problem(c, "a register holds a frame address on one path only", where);
}
static void frame_forget(m68k_code *c, m68k_frame *s, unsigned areg, bool record)
{
    if (areg < 7) {
        if (s->state[areg] == FRAME_KNOWN && record) m68k_escape(c, s->at[areg]);
        s->state[areg] = FRAME_UNKNOWN;
    }
}
/* A memory operand: the stepping of its register, and what the access says
 * about the frame. */
static bool frame_operand(m68k_code *c, m68k_frame *s, const m68k_ea *e, unsigned bytes, bool access, bool record, uint32_t where)
{
    int32_t at = 0;
    if (e->mode < EA_IND || e->mode > EA_INDEX) return true;
    if (e->reg > 7 || (e->mode == EA_INDEX && e->index > 15)) return m68k_problem(c, "invalid address register", where);
    if (!frame_use(c, s, e->reg, where) || (e->mode == EA_INDEX && e->index >= 8 && !frame_use(c, s, e->index - 8u, where))) return false;
    const uint8_t state = frame_state(s, e->reg, &at);
    const int32_t step = e->reg == 7 && bytes == 1 ? 2 : (int32_t)bytes;
    if (e->mode == EA_INDEX) {
        if (e->index >= 8 && e->index != 15) {
            int32_t other;
            if (frame_state(s, e->index - 8u, &other) == FRAME_KNOWN && record) m68k_escape(c, other);
        }
        if (e->index == 15 || (state == FRAME_KNOWN && record)) {
            if (e->index == 15) return m68k_problem(c, "the stack pointer as an index", where);
            /* An index can leave the argument area even when its constant
             * displacement alone would put it below the return address. */
            m68k_escape(c, at >= 4 && (s->via0 >> e->reg & 1) ? at : at + e->disp);
        }
        return true;
    }
    if (e->mode == EA_PREDEC) at -= step;
    if (e->mode == EA_DISP) at += e->disp;
    if (state == FRAME_KNOWN && access && record) {
        if (at >= 4) {
            unsigned slots = (unsigned)((at - 4 + (int32_t)bytes + 3) / 4);
            if (slots > c->slots) c->slots = slots;
            arg_access(c, s, e->reg);
        } else if (at + (int32_t)bytes > 0) c->frame_address = true; /* The return address. */
    }
    if (e->mode == EA_PREDEC || e->mode == EA_POSTINC) {
        if (e->reg == 7) s->sp += e->mode == EA_PREDEC ? -step : step;
        else frame_forget(c, s, e->reg, record);
    }
    return true;
}
#define NO_CELL INT32_MIN
static bool m68k_summarize(const xdc_m68k_image *image, const uint8_t *code, const uint8_t *valid, size_t size, uint64_t address, unsigned abi, bool cpu020, bool callee,
                           m68k_chain *up, unsigned *budget, m68k_summary *out);
/* What the call at instruction i takes and leaves. */
static bool nested_call(m68k_code *c, size_t i, const m68k_frame *s)
{
    m68k_nested *n = c->calls + i;
    const uint32_t target = c->insns[i].target, where = c->where[i];
    const m68k_insn *x = c->insns + i;
    if (x->op == OP_JSR && !x->direct) {
        /* A callback has no body to inspect. Match pushed cells to the
         * cleanup before any branch, call or further stack movement. */
        if (x->src.mode != EA_PCINDEX && (x->src.reg == 7 || s->state[x->src.reg] != FRAME_UNKNOWN))
            return m68k_problem(c, "indirect call through a frame address", where);
        uint32_t after = where + x->length;
        int32_t bytes = 0;
        for (unsigned step = 0; step < 16; step++) {
            const size_t next = m68k_index(c, after);
            if (next == SIZE_MAX) break;
            const m68k_insn *pop = c->insns + next;
            if (pop->dst.mode == EA_AREG && pop->dst.reg == 7) {
                if (pop->op == OP_ADDA && pop->src.mode == EA_IMM)
                    bytes = pop->size == 2 ? (int16_t)pop->src.value : (int32_t)pop->src.value;
                else if (pop->op == OP_LEA && pop->src.mode == EA_DISP && pop->src.reg == 7)
                    bytes = pop->src.disp;
            }
            if ((m68k_written(pop) & (1u << 15)) || pop->op == OP_RTS || pop->op == OP_BCC ||
                pop->op == OP_DBF || pop->op == OP_JMP) break;
            after += pop->length;
        }
        if (bytes < 0 || bytes % 4 || bytes > 64 || bytes / 4 > s->pushes)
            return m68k_problem(c, "indirect call cleanup does not match argument pushes", where);
        /* Unreleased pushes are not arguments when they save registers. */
        for (unsigned j = (unsigned)bytes / 4; j < s->pushes; j++) {
            unsigned r = 0;
            while (r < 16 && (!(s->saved >> r & 1) || s->saved_at[r] != s->sp + 4 * (int32_t)j)) ++r;
            if (r == 16) return m68k_problem(c, "indirect call has unconfirmed argument pushes", where);
        }
        n->slots = (uint8_t)(bytes / 4);
        n->state = 2;
        n->result = true;
        /* A negative displacement from A6 calls a library vector. Its stub
         * prepares argument registers and saves A6 separately. */
        if (x->src.mode == EA_DISP && x->src.reg == 6 && x->src.disp < 0) {
            n->arguments = s->prepared & 0x1fffu; /* D0-D7, A0-A4 */
            if (n->slots) return m68k_problem(c, "mixed register and stack vector arguments", where);
        }
        return true;
    }
    if (n->state) return true;
    n->state = 1;
    n->result = true;
    for (size_t k = 0; !c->image && k < c->callee_count; k++)
        if (c->callees[k].address == target) {
            const xdc_x64_callee *callee = c->callees + k;
            unsigned slots = 0;
            for (size_t j = 0; j < callee->parameter_count; j++)
                if (callee->parameters[j].reg >= 64 && callee->parameters[j].reg < 80 && callee->parameters[j].reg - 63u > slots) slots = callee->parameters[j].reg - 63u;
            n->state = 2;
            n->result = callee->return_type.bits != 0;
            n->a0 = callee->runtime_helper == XDC_M68K_CALLEE_A0;
            n->slots = (uint8_t)slots;
            return true;
        }
    if (!c->image || !c->chain) return true;
    for (m68k_chain *k = c->chain; k; k = k->up)
        if (k->target == target) {
            /* It is being followed: what it takes is known when that ends. */
            unsigned room = UINT32_MAX;
            if (s->sp < 0) room = (unsigned)(-s->sp) / 4;
            else room = 0;
            if (c->abi == XDC_M68K_ABI_CC68K && s->state[0] == FRAME_KNOWN) {
                const unsigned through = s->at[0] < 0 ? (unsigned)(-s->at[0]) / 4 : 0;
                if (through < room) room = through;
            }
            if (room < k->room) k->room = room;
            n->state = 2;
            return true;
        }
    const xdc_m68k_image *p = c->image;
    m68k_summary sum;
    if (target < p->address || target - p->address >= p->size) return !c->callee || m68k_problem(c, "a call that leaves the image", where);
    const size_t offset = (size_t)(target - p->address);
    if (!m68k_summarize(p, p->code + offset, p->valid ? p->valid + offset : NULL, p->size - offset, target, p->abi, p->cpu020, true, c->chain, c->chain->budget, &sum)) return false;
    if (!sum.complete || sum.frame_address || sum.slots > 16) return !c->callee || m68k_problem(c, "a function it calls cannot be followed", where);
    n->state = 2;
    n->result = sum.returns && sum.result;
    n->a0 = sum.a0;
    n->slots = (uint8_t)sum.slots;
    n->changed = sum.changed;
    n->live_in = sum.live_in;
    return true;
}
static void reg_taken(m68k_code *c, const m68k_frame *s, unsigned r, unsigned bytes, bool record)
{
    if (r < 15 && s->own[r] < bytes && record) c->live_in |= 1u << r;
}
static void reg_given(m68k_frame *s, unsigned r, unsigned bytes)
{
    if (r >= 15) return;
    if (r >= 8) bytes = 4;
    if (s->own[r] < bytes) s->own[r] = (uint8_t)bytes;
    s->entry &= (uint16_t)~(1u << r);
}
static void reg_restored(m68k_frame *s, unsigned r)
{
    s->own[r] = 0;
    s->entry |= (uint16_t)(1u << r);
}
static unsigned ea_reg(const m68k_ea *e)
{
    return e->mode == EA_DREG ? e->reg : e->mode == EA_AREG ? 8u + e->reg : 16;
}
/* The registers a memory operand's address is made of. */
static void ea_taken(m68k_code *c, m68k_frame *s, const m68k_ea *e, bool record)
{
    if (e->mode < EA_IND || e->mode > EA_INDEX) {
        if (e->mode == EA_PCINDEX) reg_taken(c, s, e->index, e->index_long ? 4 : 2, record);
        return;
    }
    reg_taken(c, s, 8u + e->reg, 4, record);
    if (e->mode == EA_INDEX) reg_taken(c, s, e->index, e->index_long ? 4 : 2, record);
    if ((e->mode == EA_POSTINC || e->mode == EA_PREDEC) && e->reg != 7) s->entry &= (uint16_t)~(1u << (8 + e->reg));
}
/* The frame cell a memory operand names, or NO_CELL; *sp follows A7. */
static int32_t ea_cell(const m68k_frame *s, const m68k_ea *e, unsigned bytes, int32_t *sp)
{
    if (e->mode < EA_IND || e->mode > EA_DISP) return NO_CELL;
    const int32_t step = e->reg == 7 && bytes == 1 ? 2 : (int32_t)bytes;
    int32_t at = e->reg == 7 ? *sp : s->at[e->reg];
    const bool known = e->reg == 7 || s->state[e->reg] == FRAME_KNOWN;
    if (e->mode == EA_PREDEC) at -= step;
    if (e->mode == EA_DISP) at += e->disp;
    if (e->reg == 7 && e->mode == EA_PREDEC) *sp -= step;
    if (e->reg == 7 && e->mode == EA_POSTINC) *sp += step;
    return known ? at : NO_CELL;
}
static void cell_given(m68k_frame *s, int32_t at, unsigned bytes)
{
    if (at == NO_CELL) return;
    for (unsigned r = 0; r < 16; r++)
        if ((s->saved >> r & 1) && s->saved_at[r] < at + (int32_t)bytes && at < s->saved_at[r] + 4) s->saved &= (uint16_t)~(1u << r);
    /* Written again from its lowest cell up, it is the function's once more. */
    if (at <= s->dead_low && at + (int32_t)bytes > s->dead_low) s->dead_low = at + (int32_t)bytes;
}
static void cell_taken(m68k_code *c, const m68k_frame *s, int32_t at, unsigned bytes, bool record, uint32_t where)
{
    if (at == NO_CELL || !record) return;
    for (unsigned r = 0; r < 16; r++)
        if ((s->saved >> r & 1) && s->saved_at[r] < at + (int32_t)bytes && at < s->saved_at[r] + 4) c->live_in |= 1u << r;
    if (s->dead_low < s->dead_high && at < s->dead_high && at + (int32_t)bytes > s->dead_low && !c->stale) {
        c->stale = true;
        c->stale_at = where;
    }
}
/* A source operand is read. */
static void operand_taken(m68k_code *c, m68k_frame *s, const m68k_ea *e, unsigned bytes, int32_t *sp, bool record, uint32_t where)
{
    const unsigned r = ea_reg(e);
    if (r < 16) reg_taken(c, s, r, bytes, record);
    else {
        ea_taken(c, s, e, record);
        cell_taken(c, s, ea_cell(s, e, bytes, sp), bytes, record, where);
    }
}
/* A destination is written (and read first, when the instruction changes it). */
static void operand_given(m68k_code *c, m68k_frame *s, const m68k_ea *e, unsigned bytes, bool read, int32_t *sp, bool record, uint32_t where)
{
    const unsigned r = ea_reg(e);
    if (r < 16) {
        if (read) reg_taken(c, s, r, bytes, record);
        reg_given(s, r, bytes);
    } else if (ea_memory(e)) {
        ea_taken(c, s, e, record);
        const int32_t cell = ea_cell(s, e, bytes, sp);
        if (read) cell_taken(c, s, cell, bytes, record, where);
        cell_given(s, cell, bytes);
    }
}
/* What instruction i reads of what the caller left in the registers and
 * flags, and what it leaves of them: own, entry, saved and flags of the
 * state, which is otherwise that before the instruction. */
static bool uses_step(m68k_code *c, size_t i, m68k_frame *s, bool record)
{
    const m68k_insn *x = c->insns + i;
    const unsigned n = x->size;
    const uint32_t where = c->where[i];
    int32_t sp = s->sp;
    uint8_t flags = 3; /* What the instruction leaves of the flags as its own. */
    switch (x->op) {
        case OP_MOVE:
        case OP_MOVEA: {
            const unsigned from = ea_reg(&x->src), to = ea_reg(&x->dst);
            bool save = false, restore = false;
            if (from < 16) {
                /* A register as it came in, put away: not a use of it. */
                if (n == 4 && (s->entry >> from & 1) && to == 16) save = true;
                else reg_taken(c, s, from, n, record);
            } else {
                ea_taken(c, s, &x->src, record);
                const int32_t cell = ea_cell(s, &x->src, n, &sp);
                if (n == 4 && to < 15 && cell != NO_CELL && (s->saved >> to & 1) && s->saved_at[to] == cell) restore = true;
                else cell_taken(c, s, cell, n, record, where);
            }
            if (to < 16) {
                if (restore) reg_restored(s, to);
                else reg_given(s, to, x->op == OP_MOVEA ? 4 : n);
            } else {
                ea_taken(c, s, &x->dst, record);
                const int32_t cell = ea_cell(s, &x->dst, n, &sp);
                cell_given(s, cell, n);
                if (save && cell != NO_CELL && from < 15) {
                    s->saved |= (uint16_t)(1u << from);
                    s->saved_at[from] = cell;
                } else if (save) reg_taken(c, s, from, 4, record);
            }
            if (x->op == OP_MOVEA) flags = 0;
            break;
        }
        case OP_MOVEQ: reg_given(s, x->dst.reg, 4); break;
        case OP_LEA:
            ea_taken(c, s, &x->src, record);
            reg_given(s, 8u + x->dst.reg, 4);
            flags = 0;
            break;
        case OP_PEA:
            ea_taken(c, s, &x->src, record);
            cell_given(s, sp - 4, 4);
            flags = 0;
            break;
        case OP_CLR: operand_given(c, s, &x->dst, n, false, &sp, record, where); break;
        case OP_NEG:
        case OP_NOT: operand_given(c, s, &x->dst, n, true, &sp, record, where); break;
        case OP_TST: operand_taken(c, s, &x->dst, n, &sp, record, where); break;
        case OP_EXT:
            reg_taken(c, s, x->dst.reg, x->kind, record);
            reg_given(s, x->dst.reg, n);
            break;
        case OP_SWAP:
            reg_taken(c, s, x->dst.reg, 4, record);
            reg_given(s, x->dst.reg, 4);
            break;
        case OP_ADD:
        case OP_SUB:
        case OP_AND:
        case OP_OR:
        case OP_EOR:
        case OP_CMP:
            /* A register less itself, or exclusive-or itself, reads nothing. */
            if ((x->op == OP_SUB || x->op == OP_EOR) && x->src.mode == EA_DREG && x->dst.mode == EA_DREG && x->src.reg == x->dst.reg) {
                reg_given(s, x->dst.reg, n);
                break;
            }
            operand_taken(c, s, &x->src, n, &sp, record, where);
            if (x->op == OP_CMP) operand_taken(c, s, &x->dst, n, &sp, record, where);
            else if (x->op == OP_AND && x->src.mode == EA_IMM && x->dst.mode == EA_DREG && x->src.value <= 0xffff) {
                /* The lifter reads as much as the constant keeps. */
                reg_taken(c, s, x->dst.reg, x->src.value <= 0xff ? 1 : 2, record);
                reg_given(s, x->dst.reg, n);
            } else operand_given(c, s, &x->dst, n, true, &sp, record, where);
            break;
        case OP_ADDA:
        case OP_SUBA:
        case OP_CMPA:
            operand_taken(c, s, &x->src, n, &sp, record, where);
            reg_taken(c, s, 8u + x->dst.reg, 4, record);
            if (x->op != OP_CMPA) reg_given(s, 8u + x->dst.reg, 4);
            if (x->op != OP_CMPA) flags = 0;
            break;
        case OP_MULU:
        case OP_MULS:
        case OP_MULL:
            operand_taken(c, s, &x->src, x->op == OP_MULL ? 4 : 2, &sp, record, where);
            reg_taken(c, s, x->dst.reg, x->op == OP_MULL ? 4 : 2, record);
            reg_given(s, x->dst.reg, 4);
            break;
        case OP_SHIFT:
            if (x->src.mode == EA_DREG) reg_taken(c, s, x->src.reg, 1, record);
            reg_taken(c, s, x->dst.reg, n, record);
            reg_given(s, x->dst.reg, n);
            break;
        case OP_BIT:
            if (x->src.mode == EA_DREG) reg_taken(c, s, x->src.reg, 1, record);
            if (x->kind) operand_given(c, s, &x->dst, n, true, &sp, record, where);
            else operand_taken(c, s, &x->dst, n, &sp, record, where);
            flags = 1;
            break;
        case OP_SCC:
            if (x->cc >= 2 && (s->flags & 3) != 3 && record) c->live_in |= 1u << 16;
            operand_given(c, s, &x->dst, 1, false, &sp, record, where);
            flags = 0;
            break;
        case OP_BCC:
            if (x->cc >= 2 && (s->flags & (x->cc == 6 || x->cc == 7 ? 1 : 3)) != (x->cc == 6 || x->cc == 7 ? 1 : 3) && record) c->live_in |= 1u << 16;
            flags = 0;
            break;
        case OP_EXG: {
            const unsigned a = ea_reg(&x->src), b = ea_reg(&x->dst);
            const uint8_t held = s->own[a];
            if (a >= 15 || b >= 15) break;
            s->own[a] = s->own[b];
            s->own[b] = held;
            /* Neither holds its own incoming value now; one that came in is the other's. */
            if ((s->entry >> a & 1) && record) c->live_in |= 1u << a;
            if ((s->entry >> b & 1) && record) c->live_in |= 1u << b;
            s->entry &= (uint16_t)~(1u << a | 1u << b);
            flags = 0;
            break;
        }
        case OP_DBF:
            reg_taken(c, s, x->dst.reg, 2, record);
            reg_given(s, x->dst.reg, 2);
            flags = 0;
            break;
        case OP_LINK: {
            const unsigned r = 8u + x->dst.reg;
            cell_given(s, sp - 4, 4);
            if (s->entry >> r & 1) {
                s->saved |= (uint16_t)(1u << r);
                s->saved_at[r] = sp - 4;
            } else reg_taken(c, s, r, 4, record);
            reg_given(s, r, 4);
            flags = 0;
            break;
        }
        case OP_UNLK: {
            const unsigned r = 8u + x->dst.reg;
            const int32_t cell = s->state[x->dst.reg] == FRAME_KNOWN ? s->at[x->dst.reg] : NO_CELL;
            reg_taken(c, s, r, 4, record);
            if (cell != NO_CELL && (s->saved >> r & 1) && s->saved_at[r] == cell) reg_restored(s, r);
            else {
                cell_taken(c, s, cell, 4, record, where);
                reg_given(s, r, 4);
            }
            flags = 0;
            break;
        }
        case OP_MOVEM: {
            unsigned count = 0, k = 0;
            for (unsigned r = 0; r < 16; r++) count += x->mask >> r & 1;
            ea_taken(c, s, &x->dst, record);
            int32_t at = x->dst.reg == 7 ? sp : s->at[x->dst.reg];
            const bool known = x->dst.reg == 7 || s->state[x->dst.reg] == FRAME_KNOWN;
            if (x->dst.mode == EA_PREDEC) at -= 4 * (int32_t)count;
            if (x->dst.mode == EA_DISP) at += x->dst.disp;
            /* The lowest register is at the lowest address either way. */
            if (!x->kind && known) cell_given(s, at, 4 * count);
            for (unsigned r = 0; r < 15; r++) {
                if (!(x->mask >> r & 1)) continue;
                const int32_t cell = known ? at + 4 * (int32_t)k : NO_CELL;
                k++;
                if (!x->kind) {
                    if (cell != NO_CELL && (s->entry >> r & 1)) {
                        s->saved |= (uint16_t)(1u << r);
                        s->saved_at[r] = cell;
                    } else reg_taken(c, s, r, 4, record);
                } else if (cell != NO_CELL && (s->saved >> r & 1) && s->saved_at[r] == cell) reg_restored(s, r);
                else {
                    cell_taken(c, s, cell, 4, record, where);
                    reg_given(s, r, 4);
                }
            }
            flags = 0;
            break;
        }
        case OP_BSR:
        case OP_JSR: {
            if (x->op == OP_JSR && !x->direct) ea_taken(c, s, &x->src, record);
            if (!nested_call(c, i, s)) return false;
            const m68k_nested *call = c->calls + i;
            const unsigned loose = c->abi == XDC_M68K_ABI_CC68K ? 0x0307u : 0x0303u; /* D0-D1(-D2), A0-A1. */
            if (call->state == 2) {
                for (unsigned r = 0; r < 15; r++)
                    if (call->live_in >> r & 1) reg_taken(c, s, r, 4, record);
                if ((call->live_in >> 16 & 1) && s->flags != 3 && record) c->live_in |= 1u << 16;
                /* The cells it takes: this function's own arguments passed
                 * on, or cells this function filled. */
                int32_t base = NO_CELL;
                if (!call->a0) base = s->sp;
                else if (s->state[0] == FRAME_KNOWN) base = s->at[0];
                else if (s->state[0] == FRAME_MIXED && call->slots) return m68k_problem(c, "a register holds a frame address on one path only", where);
                for (unsigned j = 0; base != NO_CELL && j < call->slots; j++) {
                    const int32_t at = base + 4 * (int32_t)j;
                    if (at >= 4) {
                        if (record && (unsigned)(at - 4) / 4 + 1 > c->slots) c->slots = (unsigned)(at - 4) / 4 + 1;
                        if (record && call->a0 && (s->via0 & 1)) c->args_a0 = true;
                        else if (record) c->args_a7 = true;
                    } else if (at > -4 && record) c->frame_address = true;
                    cell_taken(c, s, at, 4, record, where);
                }
                /* What it took is its own from here on. */
                if (base != NO_CELL && call->slots) {
                    const int32_t end = base + 4 * (int32_t)call->slots;
                    for (unsigned j = 0; j < call->slots; j++) cell_given(s, base + 4 * (int32_t)j, 4);
                    if (s->dead_low >= s->dead_high) s->dead_low = base, s->dead_high = end;
                    else {
                        if (base < s->dead_low) s->dead_low = base;
                        if (end > s->dead_high) s->dead_high = end;
                    }
                }
            }
            for (unsigned r = 0; r < 15; r++)
                if ((loose >> r & 1) || (call->state == 2 && (call->changed >> r & 1))) reg_given(s, r, 4), s->own[r] = 4;
            break;
        }
        case OP_RTS:
            if (record) c->changed |= ~(uint32_t)s->entry & 0x7fffu;
            flags = 0;
            break;
        default: flags = 0; break;
    }
    s->flags |= flags;
    /* A5 is the base of CC68K's data in every function. */
    if (c->abi == XDC_M68K_ABI_CC68K && !(s->entry >> 13 & 1)) return m68k_problem(c, "A5, the base of the data, is changed", where);
    return true;
}
static bool frame_move(m68k_code *c, size_t i, m68k_frame *s, bool record);
/* The state after instruction i, from the state before it. */
static bool frame_step(m68k_code *c, size_t i, m68k_frame *s, bool record)
{
    const m68k_insn *x = c->insns + i;
    const int32_t before = s->sp;
    if (!uses_step(c, i, s, record) || !frame_move(c, i, s, record)) return false;
    if (x->op == OP_JSR || x->op == OP_BSR) {
        s->pushes = 0;
        s->prepared = 0;
    } else {
        const unsigned written = m68k_written(x);
        s->prepared &= (uint16_t)~written;
        if (x->op == OP_MOVEM && x->kind) s->prepared |= x->mask;
        else if ((x->op == OP_MOVE && x->size == 4) || x->op == OP_MOVEA || x->op == OP_MOVEQ || x->op == OP_LEA) {
            const unsigned r = ea_reg(&x->dst);
            if (r < 8 || (r < 15 && s->state[r - 8] == FRAME_UNKNOWN)) s->prepared |= (uint16_t)(1u << r);
        }
        if (s->sp == before - 4 && (x->op == OP_PEA ||
            (x->dst.mode == EA_PREDEC && x->dst.reg == 7 && x->size == 4 && (x->op == OP_MOVE || x->op == OP_CLR)))) {
            if (s->pushes < 16) ++s->pushes;
        } else if (before != s->sp) s->pushes = 0;
    }
    /* What the stack pointer has left behind holds nothing. */
    for (unsigned r = 0; r < 16; r++)
        if ((s->saved >> r & 1) && s->saved_at[r] < s->sp) s->saved &= (uint16_t)~(1u << r);
    if (s->dead_low < s->sp) s->dead_low = s->sp;
    if (s->dead_low >= s->dead_high) s->dead_low = s->dead_high = 0;
    return true;
}
static bool frame_move(m68k_code *c, size_t i, m68k_frame *s, bool record)
{
    const m68k_insn *x = c->insns + i;
    const uint32_t where = c->where[i];
    int32_t at = 0;
    const bool address_only = x->op == OP_LEA || x->op == OP_PEA || x->op == OP_JMP || x->op == OP_JSR;
    if (m68k_written(x) & 1u) s->d0 = true;
    if (x->op == OP_MOVEM) {
        unsigned count = 0;
        for (unsigned r = 0; r < 16; r++) count += x->mask >> r & 1;
        if (x->size != 4) return m68k_problem(c, "MOVEM of words", where);
        if ((x->mask >> (8 + x->dst.reg) & 1) && x->dst.mode != EA_IND && x->dst.mode != EA_DISP) return m68k_problem(c, "MOVEM steps a register it moves", where);
        if (x->kind && (x->mask >> (8 + x->dst.reg) & 1)) return m68k_problem(c, "MOVEM loads the register it reads through", where);
        if (x->kind && (x->mask >> 15 & 1)) return m68k_problem(c, "the stack pointer is loaded from memory", where);
        if (!frame_use(c, s, x->dst.reg, where)) return false;
        for (unsigned r = 8; r < 15; r++) {
            if (!(x->mask >> r & 1) || x->kind) continue;
            if (!frame_use(c, s, r - 8, where)) return false;
            if (s->state[r - 8] == FRAME_KNOWN && record) m68k_escape(c, s->at[r - 8]);
        }
        const uint8_t state = frame_state(s, x->dst.reg, &at);
        if (x->dst.mode == EA_PREDEC) at -= 4 * (int32_t)count;
        if (x->dst.mode == EA_DISP) at += x->dst.disp;
        if (state == FRAME_KNOWN && record) {
            if (at >= 4) arg_access(c, s, x->dst.reg);
            if (at >= 4 && (unsigned)(at - 4) / 4 + count > c->slots) c->slots = (unsigned)(at - 4) / 4 + count;
            else if (at < 4 && at + 4 * (int32_t)count > 0) c->frame_address = true;
        }
        if (x->dst.mode == EA_PREDEC || x->dst.mode == EA_POSTINC) {
            if (x->dst.reg == 7) s->sp += x->dst.mode == EA_PREDEC ? -4 * (int32_t)count : 4 * (int32_t)count;
            else frame_forget(c, s, x->dst.reg, record);
        }
        for (unsigned r = 8; x->kind && r < 15; r++)
            if (x->mask >> r & 1) s->state[r - 8] = FRAME_UNKNOWN;
        return true;
    }
    if (!frame_operand(c, s, &x->src, x->size, !address_only, record, where)) return false;
    if (x->src.mode == EA_AREG && !frame_use(c, s, x->src.reg, where)) return false;
    if (x->dst.mode == EA_AREG && x->op != OP_MOVEA && x->op != OP_LEA && x->op != OP_UNLK && !frame_use(c, s, x->dst.reg, where)) return false;
    /* A frame address read as a value leaves what is followed here. */
    if (x->src.mode == EA_AREG && x->op != OP_MOVEA && x->op != OP_CMPA && x->op != OP_CMP && x->op != OP_EXG &&
        frame_state(s, x->src.reg, &at) == FRAME_KNOWN && record)
        m68k_escape(c, at);
    switch (x->op) {
        case OP_LEA:
        case OP_PEA:
        case OP_MOVEA: {
            const bool copy = x->op == OP_MOVEA;
            uint8_t state = FRAME_UNKNOWN;
            if (copy && x->src.mode == EA_AREG) state = frame_state(s, x->src.reg, &at);
            else if (!copy && (x->src.mode == EA_IND || x->src.mode == EA_DISP)) {
                state = frame_state(s, x->src.reg, &at);
                at += x->src.mode == EA_DISP ? x->src.disp : 0;
            }
            if (copy && x->size != 4) {
                if (state == FRAME_KNOWN && at >= 4 && (s->via0 >> x->src.reg & 1) && record) m68k_escape(c, at);
                state = FRAME_UNKNOWN;
            }
            if (x->op == OP_PEA) {
                if (state == FRAME_KNOWN && record) m68k_escape(c, at);
                s->sp -= 4;
                return true;
            }
            if (x->dst.reg == 7) {
                if (state != FRAME_KNOWN) return m68k_problem(c, "the stack pointer is set to a computed value", where);
                s->sp = at;
                return true;
            }
            if (state == FRAME_KNOWN) {
                /* LEA disp(An),Am and MOVEA.L can leave a fixed alias of
                 * CC68K's argument pointer. Keep counting the cells through
                 * it. A use as a value or a variable offset still escapes. */
                const size_t next = m68k_index(c, where + x->length);
                const bool taken = c->abi == XDC_M68K_ABI_CC68K && at >= 4 && x->src.reg != 7 && (s->via0 >> x->src.reg & 1);
                const bool given = c->abi == XDC_M68K_ABI_CC68K && copy && x->dst.reg == 0 && x->src.reg == 7 && next != SIZE_MAX &&
                                   (c->insns[next].op == OP_BSR || c->insns[next].op == OP_JSR);
                if (!taken && !given && record) m68k_escape(c, at);
            }
            s->state[x->dst.reg] = state == FRAME_KNOWN ? FRAME_KNOWN : FRAME_UNKNOWN;
            s->at[x->dst.reg] = at;
            s->via0 = (uint8_t)((s->via0 & ~(1u << x->dst.reg)) | (state == FRAME_KNOWN && x->src.reg != 7 && (s->via0 >> x->src.reg & 1) ? 1u << x->dst.reg : 0));
            return true;
        }
        case OP_ADDA:
        case OP_SUBA:
            if (x->dst.reg == 7) {
                if (x->src.mode != EA_IMM) return m68k_problem(c, "the stack pointer moves by a computed amount", where);
                int32_t by = x->size == 2 ? (int32_t)(int16_t)x->src.value : (int32_t)x->src.value;
                s->sp += x->op == OP_ADDA ? by : -by;
            } else frame_forget(c, s, x->dst.reg, record);
            return true;
        case OP_LINK:
            if (s->state[x->dst.reg] == FRAME_KNOWN && record) m68k_escape(c, s->at[x->dst.reg]);
            s->sp -= 4;
            s->state[x->dst.reg] = FRAME_KNOWN;
            s->at[x->dst.reg] = s->sp;
            s->via0 &= (uint8_t)~(1u << x->dst.reg);
            s->sp += (int32_t)x->src.value;
            return true;
        case OP_UNLK:
            if (frame_state(s, x->dst.reg, &at) != FRAME_KNOWN) return m68k_problem(c, "UNLK of a register that is no frame", where);
            s->sp = at + 4;
            s->state[x->dst.reg] = FRAME_UNKNOWN;
            return true;
        case OP_EXG:
            if ((x->src.mode == EA_AREG && x->src.reg == 7) || (x->dst.mode == EA_AREG && x->dst.reg == 7))
                return m68k_problem(c, "the stack pointer is exchanged", where);
            if (x->src.mode == EA_AREG) frame_forget(c, s, x->src.reg, record);
            if (x->dst.mode == EA_AREG) frame_forget(c, s, x->dst.reg, record);
            return true;
        case OP_BSR:
        case OP_JSR:
            if (s->sp & 3) return m68k_problem(c, "a call with the stack pointer inside a cell", where);
            s->state[0] = s->state[1] = FRAME_UNKNOWN;
            /* D0 is the function's result after a call that leaves one. */
            s->d0 = c->calls[i].state != 2 || c->calls[i].result;
            return true;
        case OP_RTS:
            if (s->sp) return m68k_problem(c, "a return with the stack pointer moved", where);
            if (record) {
                if (!c->returns) c->result = true;
                c->returns = true;
                c->result = c->result && s->d0;
            }
            return true;
        default: break;
    }
    if (!frame_operand(c, s, &x->dst, x->size, true, record, where)) return false;
    if (x->dst.mode == EA_AREG) {
        if (x->dst.reg == 7) return m68k_problem(c, "the stack pointer is set to a computed value", where);
        frame_forget(c, s, x->dst.reg, record);
    }
    return true;
}
static bool frame_merge(m68k_code *c, size_t to, const m68k_frame *s, bool *changed)
{
    m68k_frame *t = c->frames + to;
    if (!t->reached) {
        *t = *s;
        t->reached = true;
        *changed = true;
        return true;
    }
    if (t->sp != s->sp) return m68k_problem(c, "the stack depth differs between two paths", c->where[to]);
    for (unsigned r = 0; r < 7; r++)
        if (t->state[r] != FRAME_MIXED &&
            (s->state[r] != t->state[r] || (t->state[r] == FRAME_KNOWN && (s->at[r] != t->at[r] || ((s->via0 ^ t->via0) >> r & 1))))) {
            t->state[r] = FRAME_MIXED;
            *changed = true;
        }
    for (unsigned r = 0; r < 16; r++) {
        if (s->own[r] < t->own[r]) t->own[r] = s->own[r], *changed = true;
        if ((t->saved >> r & 1) && (!(s->saved >> r & 1) || s->saved_at[r] != t->saved_at[r])) t->saved &= (uint16_t)~(1u << r), *changed = true;
    }
    if (t->pushes > s->pushes) t->pushes = s->pushes, *changed = true;
    if (t->prepared & ~s->prepared) t->prepared &= s->prepared, *changed = true;
    if (t->entry & ~s->entry) t->entry &= s->entry, *changed = true;
    if (s->dead_low < s->dead_high && (t->dead_low >= t->dead_high || s->dead_low < t->dead_low || s->dead_high > t->dead_high)) {
        if (t->dead_low >= t->dead_high) t->dead_low = s->dead_low, t->dead_high = s->dead_high;
        if (s->dead_low < t->dead_low) t->dead_low = s->dead_low;
        if (s->dead_high > t->dead_high) t->dead_high = s->dead_high;
        *changed = true;
    }
    if (t->flags & ~s->flags) t->flags &= s->flags, *changed = true;
    if (t->d0 && !s->d0) {
        t->d0 = false;
        *changed = true;
    }
    return true;
}
static int32_t m68k_local_room(m68k_code *c)
{
    /* The registers the entry saves end the locals: MOVEM or MOVE to -(A7),
     * LINK's own push, and CC68K's copy of the argument pointer between them. */
    int32_t top = 0;
    int64_t room = 0;
    for (size_t i = m68k_index(c, c->address); i != SIZE_MAX; i = m68k_index(c, c->where[i] + c->insns[i].length)) {
        const m68k_insn *x = c->insns + i;
        if (x->op == OP_MOVEM && !x->kind && x->dst.mode == EA_PREDEC && x->dst.reg == 7) {
            for (unsigned r = 0; r < 16; r++) top -= 4 * (int32_t)(x->mask >> r & 1);
        } else if (x->op == OP_MOVE && x->size == 4 && x->dst.mode == EA_PREDEC && x->dst.reg == 7 && (x->src.mode == EA_DREG || x->src.mode == EA_AREG)) top -= 4;
        else if (x->op == OP_LINK) {
            top -= 4;
            if ((int32_t)x->src.value < 0) room = -(int64_t)(int32_t)x->src.value;
            break;
        } else if (!(x->op == OP_MOVEA && x->src.mode == EA_AREG && x->src.reg == 0 && x->dst.reg == 6)) {
            /* The room for the locals, made next. */
            if ((x->op == OP_SUBA || x->op == OP_ADDA) && x->dst.reg == 7 && x->src.mode == EA_IMM) {
                const int64_t by = x->size == 2 ? (int32_t)(int16_t)x->src.value : (int32_t)x->src.value;
                if (x->op == OP_SUBA ? by > 0 : by < 0) room = by < 0 ? -by : by;
            }
            break;
        }
    }
    c->be_top = top;
    return room > INT32_MAX || top - room < INT32_MIN ? 0 : (int32_t)room;
}
/* CC68K returns an aggregate by copying a local into the caller's buffer:
 * MOVEQ #n,Dn; MOVE.B (As)+,(Ad)+; SUBQ.L #1,Dn; BNE to the MOVE.B.
 * The source walks one big-endian object. Prove the trip count and the
 * entire extent before treating the back edge as a cursor in that object. */
static unsigned m68k_copy_span(const m68k_code *c, size_t i, size_t to, int32_t room)
{
    const m68k_insn *branch = c->insns + i, *move = c->insns + to;
    if (c->abi != XDC_M68K_ABI_CC68K || room <= 0 || branch->op != OP_BCC || branch->cc != 6 || branch->jumps ||
        move->op != OP_MOVE || move->jumps != 1 || move->src.mode != EA_POSTINC || move->dst.mode != EA_POSTINC ||
        move->src.reg == 7 || move->dst.reg == 7 || move->src.reg == move->dst.reg) return 0;
    const size_t dec = m68k_index(c, branch->target + move->length);
    if (dec == SIZE_MAX) return 0;
    const m68k_insn *sub = c->insns + dec;
    if (sub->jumps || sub->op != OP_SUB || sub->size != 4 || sub->dst.mode != EA_DREG || sub->src.mode != EA_IMM ||
        sub->src.value != 1 || c->where[dec] + sub->length != c->where[i]) return 0;
    /* The immediate count is a two-byte MOVEQ or a six-byte MOVE.L. */
    size_t set = m68k_index(c, branch->target - 2);
    if (set == SIZE_MAX) set = m68k_index(c, branch->target - 6);
    if (set == SIZE_MAX) return 0;
    const m68k_insn *init = c->insns + set;
    if ((init->op != OP_MOVEQ && init->op != OP_MOVE) || init->size != 4 || init->src.mode != EA_IMM || init->dst.mode != EA_DREG ||
        init->dst.reg != sub->dst.reg || c->where[set] + init->length != branch->target) return 0;
    const m68k_frame *head = c->frames + to;
    const unsigned r = move->src.reg;
    if (head->state[r] != FRAME_KNOWN || (head->via0 >> r & 1) || head->state[move->dst.reg] != FRAME_UNKNOWN) return 0;
    const int32_t at = head->at[r];
    if (at < head->sp || at < c->be_top - room || at >= c->be_top || init->src.value > (unsigned)(c->be_top - at) / move->size) return 0;
    const unsigned span = init->src.value * move->size;
    if (head->dead_low < head->dead_high && at < head->dead_high && at + (int32_t)span > head->dead_low) return 0;
    return span;
}
/* Where A7 and the registers copied from it stand before every instruction. */
static bool m68k_frames(m68k_code *c)
{
    const int32_t room = m68k_local_room(c), top = c->be_top;
    m68k_frame entry = {0};
    bool changed = true;
    entry.reached = true;
    for (unsigned r = 0; r < 7; r++) entry.state[r] = FRAME_UNKNOWN;
    entry.entry = 0xffff;
    if (c->abi == XDC_M68K_ABI_CC68K) {
        entry.state[0] = FRAME_KNOWN;
        entry.at[0] = 4;
        entry.via0 = 1;
    }
    c->frames[0] = entry;
    for (unsigned round = 0; changed; round++) {
        changed = false;
        if (round > 64) return m68k_problem(c, "frame analysis does not settle", c->address);
        for (size_t i = 0; i < c->count; i++) {
            const m68k_insn *x = c->insns + i;
            m68k_frame s = c->frames[i];
            if (!s.reached) continue;
            if (!frame_step(c, i, &s, false)) return false;
            if (x->op == OP_RTS || (x->op == OP_JMP)) {
                if (x->op == OP_JMP && !frame_merge(c, m68k_index(c, x->target), &s, &changed)) return false;
                continue;
            }
            if (x->op == OP_BCC || x->op == OP_DBF) {
                const size_t to = m68k_index(c, x->target);
                const unsigned span = m68k_copy_span(c, i, to, room);
                const unsigned r = c->insns[to].src.reg;
                if (span) {
                    /* Keep the object's base for frame classification. The
                     * lifted MOVE still increments both actual pointers. */
                    s.state[r] = FRAME_KNOWN;
                    s.at[r] = c->frames[to].at[r];
                }
                if (!frame_merge(c, to, &s, &changed)) return false;
                if (span) s.at[r] += (int32_t)span;
            }
            if (x->op == OP_BCC && !x->cc) continue;
            if (!frame_merge(c, m68k_index(c, c->where[i] + x->length), &s, &changed)) return false;
        }
    }
    /* The states are final: what the accesses say. */
    for (size_t i = 0; i < c->count; i++) {
        m68k_frame s = c->frames[i];
        if (!frame_step(c, i, &s, true)) return false;
    }
    if (c->stale) return m68k_problem(c, "a cell that went to a callee as its argument is read after the call", c->stale_at);
    if (!c->escaped) c->be_low = top;
    else if (c->be_high >= 0) return m68k_problem(c, "the address of an argument is taken", c->address);
    else if (c->be_high >= top) return m68k_problem(c, "the address of the saved registers is taken", c->address);
    /* A pointer to a local may be moved down as well as up, to the start of
     * its object: once one is taken, all the room the entry made for locals
     * is the program's memory. What the function pushes under that is no
     * object. An address taken under it says the room is not as read here,
     * and then every cell under the saved registers is. */
    else c->be_low = room && c->be_low >= top - room ? top - room : INT32_MIN;
    /* CC68K's callee reads its arguments where A0 points; a routine that
     * reads them over its own A7 is called with them there. One that does
     * both has no caller that is known to agree. */
    if (c->abi == XDC_M68K_ABI_CC68K && c->args_a0 && c->args_a7) return m68k_problem(c, "arguments read through both A0 and A7", c->address);
    return true;
}
/* The cell an access of `bytes` at disp(areg) names, before the instruction's
 * own stepping: 0 when it is big-endian memory at that address, 1 when it is a
 * frame cell (add *mirror to the address), -1 when it lies across cells. */
static int m68k_cell(const m68k_code *c, const m68k_frame *s, unsigned areg, int32_t disp, unsigned bytes, int32_t *mirror)
{
    int32_t at = 0;
    *mirror = 0;
    if (frame_state(s, areg, &at) != FRAME_KNOWN) return 0;
    at += disp;
    if (c->escaped && at >= c->be_low && at < c->be_top) return at + (int32_t)bytes > c->be_top ? -1 : 0;
    if (c->escaped && at < c->be_low && at + (int32_t)bytes > c->be_low) return -1;
    const unsigned inside = (unsigned)at & 3u;
    if (inside + bytes > 4) return -1;
    *mirror = 4 - 2 * (int32_t)inside - (int32_t)bytes;
    return 1;
}
static bool m68k_code_open(m68k_code *c, const uint8_t *code, const uint8_t *valid, size_t size, uint64_t address, unsigned abi, bool cpu020, size_t limit,
                           const xdc_m68k_image *image, bool callee, m68k_chain *chain, const xdc_x64_callee *callees, size_t callee_count)
{
    memset(c, 0, sizeof(*c));
    c->callees = callees;
    c->callee_count = callee_count;
    c->code = code;
    c->valid = valid;
    c->size = size & ~(size_t)1;
    c->address = (uint32_t)address;
    c->abi = abi;
    c->cpu020 = cpu020;
    c->image = image;
    c->callee = callee;
    c->chain = chain;
    if (address > UINT32_MAX || size > UINT32_MAX - address) return m68k_problem(c, "address outside the 68000's", (uint32_t)address);
    return m68k_walk(c, limit) && m68k_frames(c);
}
static const unsigned char m68k_variable[16] = {0, 1, 2, 7, 8, 9, 10, 11, 3, 6, 12, 13, 14, 15, 5, 4};
const char *const xdc_m68k_register_names[16] = {"D0", "D1", "D2", "A0", "A7", "A6", "A1", "D3", "D4", "D5", "D6", "D7", "A2", "A3", "A4", "A5"};
uint32_t xdc_m68k_volatile(unsigned abi)
{
    return abi == XDC_M68K_ABI_CC68K ? UINT32_C(0x4f) : UINT32_C(0x4b);
}
uint32_t xdc_m68k_preserved(unsigned abi)
{
    return UINT32_C(0xffef) & ~xdc_m68k_volatile(abi);
}
/* False only when memory ran out. */
static bool m68k_summarize(const xdc_m68k_image *image, const uint8_t *code, const uint8_t *valid, size_t size, uint64_t address, unsigned abi, bool cpu020, bool callee,
                           m68k_chain *up, unsigned *budget, m68k_summary *out)
{
    m68k_code c;
    m68k_chain link = {up, (uint32_t)address, UINT32_MAX, up ? up->depth + 1 : 0, budget};
    memset(out, 0, sizeof(*out));
    if (link.depth > 12 || !*budget) {
        out->problem = "its calls go too deep to follow";
        return true;
    }
    --*budget;
    const bool ok = m68k_code_open(&c, code, valid, size, address, abi, cpu020, 100000, image, callee, &link, NULL, 0);
    if (!ok && !c.problem) {
        m68k_code_free(&c);
        return false;
    }
    out->complete = ok;
    out->problem = c.problem;
    if (ok) {
        const uint32_t given = abi == XDC_M68K_ABI_CC68K ? 1u << 8 | 1u << 13 | 1u << 15 : 1u << 15;
        out->slots = c.slots;
        out->frame_address = c.frame_address;
        out->returns = c.returns;
        out->result = c.result;
        /* Its arguments are where A0 points unless it reads them over A7. */
        out->a0 = abi == XDC_M68K_ABI_CC68K && !c.args_a7;
        out->changed = c.changed;
        out->live_in = c.live_in & ~given;
        for (size_t i = 0; i < c.count; i++) {
            out->written |= m68k_written(c.insns + i);
            if (c.insns[i].op == OP_BSR || c.insns[i].op == OP_JSR) out->written |= 1u << 16;
        }
        /* A call of it from inside itself was taken to push what it takes. */
        if (c.slots > link.room) {
            out->complete = false;
            out->problem = "it calls itself with fewer cells than it takes";
        }
    }
    m68k_code_free(&c);
    return true;
}
static uint32_t m68k_variables(uint32_t registers)
{
    uint32_t mask = 0;
    for (unsigned r = 0; r < 16; r++)
        if (registers >> r & 1) mask |= 1u << m68k_variable[r];
    return mask;
}
static void m68k_contract(const m68k_summary *n, unsigned abi, xdc_x86_callee_contract *contract)
{
    memset(contract, 0, sizeof(*contract));
    contract->complete = n->complete;
    contract->path_lost = !n->complete;
    if (!n->complete) return;
    contract->stack_slots = n->slots;
    for (unsigned j = 0; j < n->slots && j < 16; j++) contract->stack_bits[j] = 32;
    contract->integer_slots = n->slots >= 32 ? UINT32_MAX : (1u << n->slots) - 1;
    contract->frame_address = n->frame_address;
    contract->returns = n->returns;
    contract->result_bits = n->returns && n->result ? 32 : 0;
    contract->stack_pop_known = true;
    contract->gpr_written = m68k_variables(n->written & 0xffff) | (n->written >> 16 & 1 ? xdc_m68k_volatile(abi) : 0);
}
bool xdc_m68k_callee_scan(const xdc_m68k_image *image, uint64_t target, xdc_x86_callee_contract *contract, xdc_m68k_callee *more)
{
    m68k_summary n;
    unsigned budget = 4000;
    memset(contract, 0, sizeof(*contract));
    memset(more, 0, sizeof(*more));
    if (target < image->address || target - image->address >= image->size) return true;
    const size_t offset = (size_t)(target - image->address);
    if (!m68k_summarize(image, image->code + offset, image->valid ? image->valid + offset : NULL, image->size - offset, target, image->abi, image->cpu020, true, NULL, &budget, &n))
        return false;
    m68k_contract(&n, image->abi, contract);
    more->a0 = n.a0;
    more->changed = m68k_variables(n.changed);
    more->registers = n.live_in != 0;
    more->problem = n.problem;
    return true;
}
bool xdc_m68k_own_scan(const xdc_m68k_image *image, const xdc_m68k_image *body, xdc_x86_callee_contract *contract)
{
    m68k_summary n;
    unsigned budget = 4000;
    if (!m68k_summarize(image && image->code ? image : NULL, body->code, body->valid, body->size, body->address, body->abi, body->cpu020, false, NULL, &budget, &n)) return false;
    m68k_contract(&n, body->abi, contract);
    return true;
}
bool xdc_m68k_direct_call_targets(const xdc_m68k_image *f, uint64_t *targets, size_t capacity, size_t *count, const char **problem)
{
    m68k_code c;
    memset(&c, 0, sizeof(c));
    c.code = f->code;
    c.valid = f->valid;
    c.size = f->size & ~(size_t)1;
    c.address = (uint32_t)f->address;
    c.abi = f->abi;
    c.cpu020 = f->cpu020;
    *count = 0;
    *problem = NULL;
    /* What cannot be followed is the lifter's to report, at its instruction. */
    if (!m68k_walk(&c, 100000) && !c.problem) {
        m68k_code_free(&c);
        *problem = "instruction allocation";
        return false;
    }
    for (size_t i = 0; i < c.count && c.insns; i++) {
        const m68k_insn *x = c.insns + i;
        bool known = false;
        if (!x->op || (x->op != OP_BSR && !(x->op == OP_JSR && x->direct))) continue;
        for (size_t k = 0; k < *count; k++) known = known || targets[k] == x->target;
        if (known) continue;
        if (*count == capacity) {
            m68k_code_free(&c);
            *problem = "direct call target count exceeds the limit";
            return false;
        }
        targets[(*count)++] = x->target;
    }
    m68k_code_free(&c);
    return true;
}

/* ---- lifting ------------------------------------------------------------- */
typedef struct m68k_lifter {
    const xdc_m68k_input *input;
    xdc_ir_graph *g;
    xxdecompiler_result *result;
    m68k_code c;
    uint32_t *blocks;
    size_t current;
    uint32_t sequence;
    m68k_frame now; /* The frame state as the current instruction's operands step it. */
} m68k_lifter;
typedef struct m68k_place {
    uint8_t kind; /* 0 register, 1 memory, 2 immediate. */
    uint8_t reg;
    bool big;     /* Memory in the processor's byte order. */
    uint32_t value;
    xdc_ir_id address;
} m68k_place;
static xdc_ir_type m_type(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static xdc_ir_type m_memory(void)
{
    return (xdc_ir_type){0, XDC_IR_MEMORY, false, 0, false};
}
static bool m_error(m68k_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint32_t address)
{
    xdc_fail(l->result, status, address - (uint32_t)l->input->base.address, "68000: %s", message);
    if (l->result) {
        xxdecompiler_diagnostic_detail *detail = &l->result->detail;
        snprintf(detail->phase, sizeof(detail->phase), "m68k-lifting");
        snprintf(detail->category, sizeof(detail->category), "%s", category);
        if (address >= l->input->base.address && (uint64_t)address - l->input->base.address < l->input->base.code_size) {
            detail->has_instruction = true;
            detail->instruction_address = address;
        }
    }
    return false;
}
static xdc_ir_origin m_origin(m68k_lifter *l, unsigned operand)
{
    return (xdc_ir_origin){l->current < l->c.count ? l->c.where[l->current] : l->input->base.address, l->sequence++, (uint16_t)operand};
}
static xdc_ir_id mk(m68k_lifter *l, xdc_ir_op op, unsigned bits, const xdc_ir_id *in, size_t count, uint64_t immediate)
{
    return xdc_ir_make(l->g, op, m_type(bits), in, count, immediate, m_origin(l, 0));
}
static xdc_ir_id cst(m68k_lifter *l, unsigned bits, uint64_t value)
{
    return xdc_ir_constant(l->g, bits, bits >= 64 ? value : value & ((UINT64_C(1) << bits) - 1));
}
static xdc_ir_id bin(m68k_lifter *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id in[] = {a, b};
    return mk(l, op, bits, in, 2, 0);
}
static xdc_ir_id inv(m68k_lifter *l, xdc_ir_id a)
{
    return bin(l, XDC_IR_XOR, 1, a, xdc_ir_constant(l->g, 1, 1));
}
static xdc_ir_id resize(m68k_lifter *l, xdc_ir_id value, unsigned from, unsigned to, bool sign)
{
    return from == to ? value : mk(l, from > to ? XDC_IR_TRUNC : sign ? XDC_IR_SEXT : XDC_IR_ZEXT, to, &value, 1, 0);
}
static xdc_ir_id select3(m68k_lifter *l, unsigned bits, xdc_ir_id condition, xdc_ir_id yes, xdc_ir_id no)
{
    xdc_ir_id in[] = {condition, yes, no};
    return mk(l, XDC_IR_SELECT, bits, in, 3, 0);
}
static xdc_ir_id reg_read(m68k_lifter *l, unsigned reg)
{
    return xdc_ir_read(l->g, m68k_variable[reg]);
}
static bool reg_write(m68k_lifter *l, unsigned reg, xdc_ir_id value)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->g, m68k_variable[reg], value);
}
/* The low bytes of a register; an address register is written whole. */
static bool reg_set(m68k_lifter *l, unsigned reg, unsigned bytes, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    if (bytes == 4) return reg_write(l, reg, value);
    if (reg >= 8) return reg_write(l, reg, resize(l, value, bytes * 8, 32, true));
    xdc_ir_id in[] = {reg_read(l, reg), value};
    return reg_write(l, reg, mk(l, XDC_IR_INSERT, 32, in, 2, 0));
}
static xdc_ir_id swapped(m68k_lifter *l, xdc_ir_id value, unsigned bytes)
{
    xdc_ir_id in[4];
    uint64_t order = 0;
    if (bytes == 1 || value == XDC_IR_NONE) return value;
    for (unsigned i = 0; i < bytes; i++) {
        in[i] = value;
        order |= (uint64_t)(bytes - 1 - i) << (3 * i);
    }
    return mk(l, XDC_IR_BYTE_JOIN, bytes * 8, in, bytes, order);
}
static xdc_ir_id offset(m68k_lifter *l, xdc_ir_id base, int32_t by)
{
    return by ? bin(l, XDC_IR_ADD, 32, base, cst(l, 32, (uint32_t)by)) : base;
}
static xdc_ir_id index_value(m68k_lifter *l, const m68k_ea *e)
{
    xdc_ir_id index = reg_read(l, e->index);
    if (!e->index_long) index = resize(l, resize(l, index, 32, 16, false), 16, 32, true);
    if (e->scale != 1) index = bin(l, XDC_IR_MUL, 32, index, cst(l, 32, e->scale));
    return index;
}
/* The address a control operand names. */
static xdc_ir_id ea_address(m68k_lifter *l, const m68k_ea *e)
{
    switch (e->mode) {
        case EA_IND: return reg_read(l, 8 + e->reg);
        case EA_DISP: return offset(l, reg_read(l, 8 + e->reg), e->disp);
        case EA_INDEX: return bin(l, XDC_IR_ADD, 32, offset(l, reg_read(l, 8 + e->reg), e->disp), index_value(l, e));
        case EA_ABS:
        case EA_PCDISP: return cst(l, 32, e->value);
        case EA_PCINDEX: return bin(l, XDC_IR_ADD, 32, cst(l, 32, e->value), index_value(l, e));
        default: return XDC_IR_NONE;
    }
}
static bool place(m68k_lifter *l, const m68k_ea *e, unsigned bytes, m68k_place *p)
{
    memset(p, 0, sizeof(*p));
    p->address = XDC_IR_NONE;
    switch (e->mode) {
        case EA_DREG: p->reg = e->reg; return true;
        case EA_AREG: p->reg = (uint8_t)(8 + e->reg); return bytes != 1;
        case EA_IMM:
            p->kind = 2;
            p->value = e->value;
            return true;
        case EA_IND:
        case EA_DISP:
        case EA_POSTINC:
        case EA_PREDEC: {
            const int32_t step = e->reg == 7 && bytes == 1 ? 2 : (int32_t)bytes;
            const int32_t disp = e->mode == EA_PREDEC ? -step : e->mode == EA_DISP ? e->disp : 0;
            int32_t mirror;
            const int cell = m68k_cell(&l->c, &l->now, e->reg, disp, bytes, &mirror);
            const xdc_ir_id base = reg_read(l, 8 + e->reg);
            if (cell < 0) return m_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", "a frame access lies across two cells", l->c.where[l->current]);
            p->kind = 1;
            p->big = cell == 0;
            p->address = offset(l, base, disp + mirror);
            if (e->mode == EA_PREDEC || e->mode == EA_POSTINC) {
                if (!reg_write(l, 8 + e->reg, offset(l, base, e->mode == EA_PREDEC ? -step : step))) return false;
                if (e->reg == 7) l->now.sp += e->mode == EA_PREDEC ? -step : step;
                else l->now.state[e->reg] = FRAME_UNKNOWN;
            }
            return p->address != XDC_IR_NONE;
        }
        case EA_INDEX:
        case EA_ABS:
        case EA_PCDISP:
        case EA_PCINDEX:
            p->kind = 1;
            p->big = true;
            p->address = ea_address(l, e);
            return p->address != XDC_IR_NONE;
        default: return false;
    }
}
static xdc_ir_id place_read(m68k_lifter *l, const m68k_place *p, unsigned bytes)
{
    if (p->kind == 2) return cst(l, bytes * 8, p->value);
    if (p->kind == 0) return resize(l, reg_read(l, p->reg), 32, bytes * 8, false);
    xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_X64_MEMORY), p->address};
    xdc_ir_id load = mk(l, XDC_IR_LOAD, bytes * 8, in, 2, 0);
    if (load == XDC_IR_NONE) return load;
    l->g->nodes[load].effects = XDC_IR_EFFECT_READ;
    return p->big ? swapped(l, load, bytes) : load;
}
static bool place_write(m68k_lifter *l, const m68k_place *p, unsigned bytes, xdc_ir_id value)
{
    if (value == XDC_IR_NONE || p->kind == 2) return false;
    if (p->kind == 0) return reg_set(l, p->reg, bytes, value);
    xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_X64_MEMORY), p->address, p->big ? swapped(l, value, bytes) : value};
    xdc_ir_id store = xdc_ir_make(l->g, XDC_IR_STORE, m_memory(), in, 3, 0, m_origin(l, 0));
    if (store == XDC_IR_NONE) return false;
    l->g->nodes[store].effects = XDC_IR_EFFECT_WRITE;
    return xdc_ir_write(l->g, XDC_X64_MEMORY, store);
}
static bool push32(m68k_lifter *l, xdc_ir_id value)
{
    m68k_ea e = {0};
    m68k_place p;
    e.mode = EA_PREDEC;
    e.reg = 7;
    return place(l, &e, 4, &p) && place_write(l, &p, 4, value);
}
static xdc_ir_id pop32(m68k_lifter *l)
{
    m68k_ea e = {0};
    m68k_place p;
    e.mode = EA_POSTINC;
    e.reg = 7;
    return place(l, &e, 4, &p) ? place_read(l, &p, 4) : XDC_IR_NONE;
}
/* N and Z of a result; V and C clear. */
static bool flags_logic(m68k_lifter *l, xdc_ir_id value, unsigned bits)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->g, XDC_X64_CF, xdc_ir_constant(l->g, 1, 0)) &&
           xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, value, cst(l, bits, 0))) && xdc_ir_write(l->g, XDC_X64_SF, mk(l, XDC_IR_EXTRACT, 1, &value, 1, bits - 1)) &&
           xdc_ir_write(l->g, XDC_X64_OF, xdc_ir_constant(l->g, 1, 0));
}
static bool flags_arithmetic(m68k_lifter *l, xdc_ir_id a, xdc_ir_id b, xdc_ir_id value, unsigned bits, bool subtract)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->g, XDC_X64_CF, bin(l, subtract ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, 1, a, b)) &&
           xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, value, cst(l, bits, 0))) && xdc_ir_write(l->g, XDC_X64_SF, mk(l, XDC_IR_EXTRACT, 1, &value, 1, bits - 1)) &&
           xdc_ir_write(l->g, XDC_X64_OF, bin(l, subtract ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW, 1, a, b));
}
static xdc_ir_id unknown_flag(m68k_lifter *l, unsigned flag)
{
    return xdc_ir_make(l->g, XDC_IR_UNDEFINED, m_type(1), NULL, 0, 0, m_origin(l, flag));
}
static xdc_ir_id condition(m68k_lifter *l, unsigned cc)
{
    xdc_ir_id c = xdc_ir_read(l->g, XDC_X64_CF), z = xdc_ir_read(l->g, XDC_X64_ZF), n = xdc_ir_read(l->g, XDC_X64_SF), v = xdc_ir_read(l->g, XDC_X64_OF);
    switch (cc) {
        case 0: return xdc_ir_constant(l->g, 1, 1);
        case 1: return xdc_ir_constant(l->g, 1, 0);
        case 2: return bin(l, XDC_IR_AND, 1, inv(l, c), inv(l, z));
        case 3: return bin(l, XDC_IR_OR, 1, c, z);
        case 4: return inv(l, c);
        case 5: return c;
        case 6: return inv(l, z);
        case 7: return z;
        case 8: return inv(l, v);
        case 9: return v;
        case 10: return inv(l, n);
        case 11: return n;
        case 12: return bin(l, XDC_IR_EQ, 1, n, v);
        case 13: return bin(l, XDC_IR_NE, 1, n, v);
        case 14: return bin(l, XDC_IR_AND, 1, inv(l, z), bin(l, XDC_IR_EQ, 1, n, v));
        default: return bin(l, XDC_IR_OR, 1, z, bin(l, XDC_IR_NE, 1, n, v));
    }
}
static uint32_t block_at(m68k_lifter *l, uint32_t address)
{
    size_t i = m68k_index(&l->c, address);
    return i == SIZE_MAX ? XDC_IR_NONE : l->blocks[i];
}
static bool lift_return(m68k_lifter *l)
{
    const xdc_ir_type type = l->input->base.return_type;
    if (!type.bits) return xdc_ir_return(l->g, XDC_IR_NONE);
    if (type.kind == XDC_IR_FLOAT || type.bits > 32) return false;
    return xdc_ir_return(l->g, resize(l, reg_read(l, 0), 32, type.bits, false));
}
static bool lift_call(m68k_lifter *l, uint32_t target)
{
    const xdc_x64_callee *callee = NULL;
    const uint32_t where = l->c.where[l->current];
    const m68k_insn *x = l->c.insns + l->current;
    const m68k_nested *site = l->c.calls + l->current;
    const bool indirect = x->op == OP_JSR && !x->direct;
    xdc_x64_callee computed = {0};
    xdc_x64_parameter args[16] = {0};
    if (indirect) {
        for (size_t i = 0; i < site->slots; ++i) {
            args[i].reg = 64 + (unsigned)i;
            args[i].type = m_type(32);
        }
        computed.name = "indirect";
        computed.parameters = args;
        computed.parameter_count = site->slots;
        computed.return_type = m_type(32);
        computed.clobbered_registers = xdc_m68k_volatile(l->c.abi);
        computed.memory_effects = XDC_IR_EFFECT_READ | XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN;
        callee = &computed;
    } else for (size_t i = 0; i < l->input->base.callee_count; i++)
        if (l->input->base.callees[i].address == target) callee = l->input->base.callees + i;
    if (!callee) return m_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "explicit callee prototype", where);
    xdc_ir_id inputs[32], memory = xdc_ir_read(l->g, XDC_X64_MEMORY);
    size_t count = 1;
    inputs[0] = memory;
    for (size_t i = 0; i < callee->parameter_count; i++) {
        const xdc_x64_parameter *p = callee->parameters + i;
        m68k_ea e = {0};
        m68k_place at;
        if (p->reg < 64 || p->reg >= 80 || p->type.kind == XDC_IR_FLOAT || !p->type.bits || p->type.bits > 32 || count == 32)
            return m_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a 68000 argument is a 4-byte cell of the stack", where);
        e.mode = EA_DISP;
        e.reg = callee->runtime_helper == XDC_M68K_CALLEE_A0 ? 0 : 7;
        if (e.reg == 0 && l->now.state[0] == FRAME_MIXED) return m_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", "a register holds a frame address on one path only", where);
        e.disp = 4 * (int32_t)(p->reg - 64);
        if (!place(l, &e, 4, &at)) return false;
        xdc_ir_id value = resize(l, place_read(l, &at, 4), 32, p->type.bits, false);
        if (value == XDC_IR_NONE) return false;
        inputs[count++] = xdc_ir_make(l->g, XDC_IR_COPY, p->type, &value, 1, 0, m_origin(l, (unsigned)i));
    }
    if (indirect) {
        for (unsigned r = 0; r < 15; ++r)
            if (site->arguments >> r & 1) inputs[count++] = reg_read(l, r);
        xdc_ir_id address = ea_address(l, &x->src);
        if (address == XDC_IR_NONE) return false;
        inputs[count++] = address;
        target = 0;
    }
    xdc_ir_type type = callee->return_type;
    if (type.kind == XDC_IR_FLOAT || type.bits > 32) return m_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a 68000 result is D0", where);
    if (!type.bits) type = m_memory();
    xdc_ir_id call = xdc_ir_make(l->g, XDC_IR_CALL, type, inputs, count, target, m_origin(l, 0));
    if (call == XDC_IR_NONE) return false;
    l->g->nodes[call].indirect_call = indirect;
    l->g->nodes[call].effects = callee->memory_effects;
    l->g->nodes[call].does_not_return = callee->does_not_return;
    if (callee->name && !xdc_ir_name(l->g, call, callee->name)) return false;
    if (callee->memory_effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        xdc_ir_id deps[] = {memory, call};
        if (!xdc_ir_write(l->g, XDC_X64_MEMORY, xdc_ir_make(l->g, XDC_IR_MEMORY_CLOBBER, m_memory(), deps, 2, 0, m_origin(l, 0)))) return false;
    }
    for (unsigned i = 0; i < 16; i++)
        if ((callee->clobbered_registers >> i & 1) && i != XDC_X64_SP)
            if (!xdc_ir_write(l->g, i, xdc_ir_make(l->g, XDC_IR_UNDEFINED, m_type(32), NULL, 0, 0, m_origin(l, i)))) return false;
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
        if (!xdc_ir_write(l->g, i, unknown_flag(l, i))) return false;
    if (type.kind != XDC_IR_MEMORY) {
        xdc_ir_id value = call;
        if (type.bits == 1) value = resize(l, value, 1, 8, false);
        if (type.bits < 32) {
            xdc_ir_id in[] = {xdc_ir_make(l->g, XDC_IR_UNDEFINED, m_type(32), NULL, 0, 0, m_origin(l, 0)), value};
            value = mk(l, XDC_IR_INSERT, 32, in, 2, 0);
        }
        if (!xdc_ir_write(l->g, 0, value)) return false;
    }
    return !callee->does_not_return || xdc_ir_noreturn(l->g);
}
static bool lift_shift(m68k_lifter *l, const m68k_insn *x)
{
    const unsigned bits = x->size * 8u, kind = x->kind & 3;
    const bool left = (x->kind & 4) != 0;
    const xdc_ir_id value = resize(l, reg_read(l, x->dst.reg), 32, bits, false);
    xdc_ir_id result, carry, overflow = xdc_ir_constant(l->g, 1, 0);
    if (x->src.mode == EA_IMM) {
        const unsigned count = x->src.value; /* 1..8, never more than the operand's bits. */
        if (kind == 3) {
            const unsigned by = left ? count % bits : (bits - count % bits) % bits;
            result = by ? bin(l, XDC_IR_OR, bits, bin(l, XDC_IR_SHL, bits, value, cst(l, 8, by)), bin(l, XDC_IR_LSHR, bits, value, cst(l, 8, bits - by))) : value;
            carry = mk(l, XDC_IR_EXTRACT, 1, &result, 1, left ? 0 : bits - 1);
        } else if (left) {
            result = count < bits ? bin(l, XDC_IR_SHL, bits, value, cst(l, 8, count)) : cst(l, bits, 0);
            carry = mk(l, XDC_IR_EXTRACT, 1, &value, 1, bits - count);
            if (kind == 0) overflow = unknown_flag(l, XDC_X64_OF);
        } else {
            if (kind == 0) result = bin(l, XDC_IR_ASHR, bits, value, cst(l, 8, count < bits ? count : bits - 1));
            else result = count < bits ? bin(l, XDC_IR_LSHR, bits, value, cst(l, 8, count)) : cst(l, bits, 0);
            carry = mk(l, XDC_IR_EXTRACT, 1, &value, 1, count - 1);
        }
    } else {
        /* The count is the register modulo 64: more than the operand has bits
         * leaves nothing of it, or its sign. */
        if (kind == 3) return false;
        const xdc_ir_id count = bin(l, XDC_IR_AND, 8, resize(l, reg_read(l, x->src.reg), 32, 8, false), cst(l, 8, 63));
        const xdc_ir_id inside = bin(l, XDC_IR_ULT, 1, count, cst(l, 8, bits));
        const xdc_ir_id masked = bin(l, XDC_IR_AND, 8, count, cst(l, 8, bits - 1));
        if (left || kind == 1) result = select3(l, bits, inside, bin(l, left ? XDC_IR_SHL : XDC_IR_LSHR, bits, value, masked), cst(l, bits, 0));
        else result = bin(l, XDC_IR_ASHR, bits, value, select3(l, 8, inside, masked, cst(l, 8, bits - 1)));
        carry = unknown_flag(l, XDC_X64_CF);
        if (left && kind == 0) overflow = unknown_flag(l, XDC_X64_OF);
    }
    return reg_set(l, x->dst.reg, x->size, result) && xdc_ir_write(l->g, XDC_X64_CF, carry) && xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, result, cst(l, bits, 0))) &&
           xdc_ir_write(l->g, XDC_X64_SF, mk(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 1)) && xdc_ir_write(l->g, XDC_X64_OF, overflow);
}
static bool lift_movem(m68k_lifter *l, const m68k_insn *x)
{
    m68k_ea e = x->dst;
    for (unsigned k = 0; k < 16; k++) {
        /* To -(An) the registers go from A7 down to D0. */
        const unsigned r = x->dst.mode == EA_PREDEC ? 15 - k : k;
        m68k_place p;
        if (!(x->mask >> r & 1)) continue;
        if (!place(l, &e, 4, &p)) return false;
        if (x->kind ? !reg_write(l, r, place_read(l, &p, 4)) : !place_write(l, &p, 4, reg_read(l, r))) return false;
        if (e.mode == EA_IND) {
            e.mode = EA_DISP;
            e.disp = 0;
        }
        if (e.mode == EA_DISP) e.disp += 4;
    }
    return true;
}
static bool lift(m68k_lifter *l)
{
    const m68k_insn *x = l->c.insns + l->current;
    const uint32_t where = l->c.where[l->current], next = where + x->length;
    const unsigned n = x->size, bits = n * 8u;
    m68k_place s, d;
    xdc_ir_id a, b, r;
    switch (x->op) {
        case OP_NOP: return true;
        case OP_MOVE:
            if (!place(l, &x->src, n, &s)) return false;
            a = place_read(l, &s, n);
            return place(l, &x->dst, n, &d) && place_write(l, &d, n, a) && flags_logic(l, a, bits);
        case OP_MOVEA:
            return place(l, &x->src, n, &s) && reg_write(l, 8 + x->dst.reg, resize(l, place_read(l, &s, n), bits, 32, true));
        case OP_MOVEQ:
            a = cst(l, 32, x->src.value);
            return reg_write(l, x->dst.reg, a) && flags_logic(l, a, 32);
        case OP_LEA: return reg_write(l, 8 + x->dst.reg, ea_address(l, &x->src));
        case OP_PEA:
            a = ea_address(l, &x->src);
            return a != XDC_IR_NONE && push32(l, a);
        case OP_CLR:
            a = cst(l, bits, 0);
            return place(l, &x->dst, n, &d) && place_write(l, &d, n, a) && flags_logic(l, a, bits);
        case OP_TST:
            return place(l, &x->dst, n, &d) && flags_logic(l, place_read(l, &d, n), bits);
        case OP_NOT:
            if (!place(l, &x->dst, n, &d)) return false;
            r = bin(l, XDC_IR_XOR, bits, place_read(l, &d, n), cst(l, bits, UINT32_MAX));
            return place_write(l, &d, n, r) && flags_logic(l, r, bits);
        case OP_NEG:
            if (!place(l, &x->dst, n, &d)) return false;
            a = cst(l, bits, 0);
            b = place_read(l, &d, n);
            r = bin(l, XDC_IR_SUB, bits, a, b);
            return place_write(l, &d, n, r) && flags_arithmetic(l, a, b, r, bits, true);
        case OP_EXT: {
            const unsigned from = x->kind * 8u;
            r = resize(l, resize(l, reg_read(l, x->dst.reg), 32, from, false), from, bits, true);
            return reg_set(l, x->dst.reg, n, r) && flags_logic(l, r, bits);
        }
        case OP_SWAP:
            a = reg_read(l, x->dst.reg);
            r = bin(l, XDC_IR_OR, 32, bin(l, XDC_IR_SHL, 32, a, cst(l, 8, 16)), bin(l, XDC_IR_LSHR, 32, a, cst(l, 8, 16)));
            return reg_write(l, x->dst.reg, r) && flags_logic(l, r, 32);
        case OP_ADD:
        case OP_SUB:
        case OP_AND:
        case OP_OR:
        case OP_EOR:
        case OP_CMP: {
            const xdc_ir_op op = x->op == OP_ADD ? XDC_IR_ADD : x->op == OP_AND ? XDC_IR_AND : x->op == OP_OR ? XDC_IR_OR : x->op == OP_EOR ? XDC_IR_XOR : XDC_IR_SUB;
            if (!place(l, &x->src, n, &s)) return false;
            b = place_read(l, &s, n);
            if (!place(l, &x->dst, n, &d)) return false;
            a = place_read(l, &d, n);
            /* AND with a constant of one byte or word reads that much. */
            const unsigned narrow = x->op == OP_AND && x->src.mode == EA_IMM ? (x->src.value <= 0xff ? 8u : x->src.value <= 0xffff ? 16u : bits) : bits;
            if (narrow < bits) r = resize(l, bin(l, XDC_IR_AND, narrow, resize(l, a, bits, narrow, false), cst(l, narrow, x->src.value)), narrow, bits, false);
            else r = bin(l, op, bits, a, b);
            if (x->op != OP_CMP && !place_write(l, &d, n, r)) return false;
            return op == XDC_IR_ADD || op == XDC_IR_SUB ? flags_arithmetic(l, a, b, r, bits, op == XDC_IR_SUB) : flags_logic(l, r, bits);
        }
        case OP_ADDA:
        case OP_SUBA:
        case OP_CMPA:
            if (!place(l, &x->src, n, &s)) return false;
            b = x->src.mode == EA_IMM ? cst(l, 32, n == 2 ? (uint32_t)(int32_t)(int16_t)x->src.value : x->src.value) : resize(l, place_read(l, &s, n), bits, 32, true);
            a = reg_read(l, 8 + x->dst.reg);
            r = bin(l, x->op == OP_ADDA ? XDC_IR_ADD : XDC_IR_SUB, 32, a, b);
            if (x->op == OP_CMPA) return flags_arithmetic(l, a, b, r, 32, true);
            if (x->dst.reg == 7 && x->src.mode == EA_IMM) l->now.sp += x->op == OP_ADDA ? (int32_t)l->g->nodes[b].immediate : -(int32_t)l->g->nodes[b].immediate;
            return reg_write(l, 8 + x->dst.reg, r);
        case OP_MULU:
        case OP_MULS:
            if (!place(l, &x->src, 2, &s)) return false;
            b = resize(l, place_read(l, &s, 2), 16, 32, x->op == OP_MULS);
            a = resize(l, resize(l, reg_read(l, x->dst.reg), 32, 16, false), 16, 32, x->op == OP_MULS);
            r = bin(l, XDC_IR_MUL, 32, a, b);
            return reg_write(l, x->dst.reg, r) && flags_logic(l, r, 32);
        case OP_MULL:
            if (!place(l, &x->src, 4, &s)) return false;
            r = bin(l, XDC_IR_MUL, 32, reg_read(l, x->dst.reg), place_read(l, &s, 4));
            /* V says whether the product fits: nothing here states it. */
            return reg_write(l, x->dst.reg, r) && flags_logic(l, r, 32) && xdc_ir_write(l->g, XDC_X64_OF, unknown_flag(l, XDC_X64_OF));
        case OP_SHIFT: return lift_shift(l, x);
        case OP_BIT: {
            if (!place(l, &x->dst, n, &d)) return false;
            a = place_read(l, &d, n);
            b = x->src.mode == EA_IMM ? cst(l, 8, x->src.value % bits) : bin(l, XDC_IR_AND, 8, resize(l, reg_read(l, x->src.reg), 32, 8, false), cst(l, 8, bits - 1));
            const xdc_ir_id bit = bin(l, XDC_IR_SHL, bits, cst(l, bits, 1), b);
            if (!xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, bin(l, XDC_IR_AND, bits, a, bit), cst(l, bits, 0)))) return false;
            if (x->kind == 0) return true;
            r = x->kind == 1   ? bin(l, XDC_IR_XOR, bits, a, bit)
                : x->kind == 2 ? bin(l, XDC_IR_AND, bits, a, bin(l, XDC_IR_XOR, bits, bit, cst(l, bits, UINT32_MAX)))
                               : bin(l, XDC_IR_OR, bits, a, bit);
            return place_write(l, &d, n, r);
        }
        case OP_SCC:
            return place(l, &x->dst, 1, &d) && place_write(l, &d, 1, select3(l, 8, condition(l, x->cc), cst(l, 8, 0xff), cst(l, 8, 0)));
        case OP_EXG: {
            const unsigned first = x->src.reg + (x->src.mode == EA_AREG ? 8u : 0u), second = x->dst.reg + (x->dst.mode == EA_AREG ? 8u : 0u);
            a = reg_read(l, first);
            b = reg_read(l, second);
            return reg_write(l, first, b) && reg_write(l, second, a);
        }
        case OP_LINK:
            if (!push32(l, reg_read(l, 8 + x->dst.reg))) return false;
            a = reg_read(l, 15);
            return reg_write(l, 8 + x->dst.reg, a) && reg_write(l, 15, offset(l, a, (int32_t)x->src.value));
        case OP_UNLK: {
            int32_t at;
            if (frame_state(&l->now, x->dst.reg, &at) != FRAME_KNOWN) return false;
            l->now.sp = at;
            return reg_write(l, 15, reg_read(l, 8 + x->dst.reg)) && reg_write(l, 8 + x->dst.reg, pop32(l));
        }
        case OP_MOVEM: return lift_movem(l, x);
        case OP_BCC: {
            const uint32_t yes = block_at(l, x->target), no = block_at(l, next);
            if (yes == XDC_IR_NONE) return false;
            if (!x->cc) return xdc_ir_jump(l->g, yes);
            return no != XDC_IR_NONE && xdc_ir_branch(l->g, condition(l, x->cc), yes, no);
        }
        case OP_DBF: {
            const uint32_t yes = block_at(l, x->target), no = block_at(l, next);
            r = bin(l, XDC_IR_SUB, 16, resize(l, reg_read(l, x->dst.reg), 32, 16, false), cst(l, 16, 1));
            return yes != XDC_IR_NONE && no != XDC_IR_NONE && reg_set(l, x->dst.reg, 2, r) && xdc_ir_branch(l->g, bin(l, XDC_IR_NE, 1, r, cst(l, 16, 0xffff)), yes, no);
        }
        case OP_JMP: {
            const uint32_t to = block_at(l, x->target);
            return to != XDC_IR_NONE && xdc_ir_jump(l->g, to);
        }
        case OP_BSR:
        case OP_JSR: return lift_call(l, x->target);
        case OP_RTS: return lift_return(l);
        default: return false;
    }
}
bool xdc_m68k_lift(const xdc_m68k_input *input, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *result)
{
    if (result) memset(result, 0, sizeof(*result));
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    const xdc_x64_input *in = input ? &input->base : NULL;
    if (!in || !in->code || !in->code_size || !in->x86_32 || in->address > UINT32_MAX || in->code_size - 1 > UINT32_MAX - in->address || in->parameter_count ||
        in->callee_count > 64 || (in->callee_count && !in->callees) || in->return_type.kind == XDC_IR_FLOAT || in->return_type.bits > 32) {
        xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "68000: invalid function input");
        return false;
    }
    m68k_lifter l = {0};
    l.input = input;
    l.g = g;
    l.result = result;
    l.current = SIZE_MAX;
    const size_t limit = options && options->max_instructions ? options->max_instructions : 100000, block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    if (limit > 1000000 || block_limit > 65536) return m_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid graph limits", (uint32_t)in->address);
    if (!m68k_code_open(&l.c, in->code, in->code_valid, in->code_size, in->address, input->abi, input->cpu020, limit, NULL, false, NULL, in->callees, in->callee_count)) {
        const bool decode = l.c.problem && (!strcmp(l.c.problem, "an instruction this decompiler does not describe") || !strcmp(l.c.problem, "indirect jump") ||
                                            !strncmp(l.c.problem, "indirect call", 13));
        m_error(&l, l.c.problem ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_OUT_OF_MEMORY, !l.c.problem ? "resource-limit" : decode ? "unsupported-semantics" : "cfg-structuring",
                l.c.problem ? l.c.problem : "instruction allocation", l.c.problem ? l.c.problem_at : (uint32_t)in->address);
        m68k_code_free(&l.c);
        return false;
    }
    unsigned widths[XDC_X64_VARIABLES];
    for (unsigned i = 0; i < XDC_X64_VARIABLES; i++) widths[i] = i < 16 ? 32 : ((i >= XDC_X64_XMM0 && i < XDC_X64_FP_STATE) || i >= XDC_X64_XMM_HIGH0) ? 64 : i < 21 ? 1 : 0;
    l.blocks = malloc(l.c.count * sizeof(*l.blocks));
    bool ok = l.blocks && xdc_ir_graph_init(g, widths, XDC_X64_VARIABLES, limit * 128 + 128, block_limit);
    if (!ok) m_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", (uint32_t)in->address);
    if (ok) {
        g->external_objects = in->c_object_model;
        xdc_ir_type pointer = m_type(32);
        pointer.kind = XDC_IR_POINTER;
        const xdc_ir_id stack = xdc_ir_make(g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, m_origin(&l, 0));
        ok = xdc_ir_set_initial(g, XDC_X64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, m_memory(), NULL, 0, 0, m_origin(&l, 0))) && xdc_ir_set_initial(g, XDC_X64_SP, stack);
        for (unsigned i = 0; ok && i < 16; i++)
            if ((in->undefined_registers >> i & 1) && i != XDC_X64_SP)
                ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, m_type(32), NULL, 0, 0, m_origin(&l, i)));
        /* CC68K: the caller's A7 before the call, which is this function's
         * incoming A7 past the return address. */
        if (ok && input->abi == XDC_M68K_ABI_CC68K) ok = xdc_ir_set_initial(g, m68k_variable[8], bin(&l, XDC_IR_ADD, 32, stack, xdc_ir_constant(g, 32, 4)));
        if (ok && input->a5_known) ok = xdc_ir_set_initial(g, m68k_variable[13], xdc_ir_constant(g, 32, input->a5));
        if (!ok) m_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "entry state allocation", (uint32_t)in->address);
    }
    /* Address order, with the entry first: it is block 0. */
    for (size_t pass = 0; ok && pass < 2; pass++)
        for (size_t half = 0; ok && half < l.c.size / 2; half++) {
            const uint32_t i = l.c.map[half];
            if (i == XDC_IR_NONE || (pass == 0) != (half == 0)) continue;
            l.blocks[i] = xdc_ir_add_block(g, in->address + half * 2);
            ok = l.blocks[i] != XDC_IR_NONE;
        }
    for (size_t half = 0; ok && half < l.c.size / 2; half++) {
        const uint32_t i = l.c.map[half];
        if (i == XDC_IR_NONE) continue;
        l.current = i;
        l.sequence = 0;
        l.now = l.c.frames[i];
        ok = xdc_ir_begin_block(g, l.blocks[i]) && lift(&l);
        if (ok && g->blocks[l.blocks[i]].terminator == XDC_IR_OPEN) {
            const uint32_t next = block_at(&l, l.c.where[i] + l.c.insns[i].length);
            ok = next != XDC_IR_NONE && xdc_ir_jump(g, next);
        }
        if (!ok && (!result || result->status == XXDECOMPILER_OK))
            m_error(&l, g->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, g->error ? "resource-limit" : "unsupported-semantics",
                    g->error ? g->error : "instruction semantics", l.c.where[i]);
    }
    free(l.blocks);
    m68k_code_free(&l.c);
    return ok;
}
