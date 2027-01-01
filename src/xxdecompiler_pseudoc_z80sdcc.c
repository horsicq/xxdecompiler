/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_z80sdcc.h"
#include "xxdecompiler_internal.h"
#include <cdisasm/cdisasm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- instructions --------------------------------------------------------- */
enum {
    Z_BAD, Z_NOP, Z_IN, Z_OUT, Z_IFF, Z_LDAI,
    Z_LD8,    /* d = s; operands as below. */
    Z_LD16I,  /* pair d = imm */
    Z_LD16M,  /* pair d = the word at imm */
    Z_ST16M,  /* the word at imm = pair d */
    Z_LDSP,   /* SP = pair s */
    Z_PUSH, Z_POP, /* pair d */
    Z_EXDEHL,
    Z_EXSP,   /* pair d with the word at SP */
    Z_ALU,    /* A = A (n: ADD ADC SUB SBC AND XOR OR CP) s */
    Z_INC8, Z_DEC8,   /* d */
    Z_INC16, Z_DEC16, /* pair d, SP too */
    Z_ADD16,  /* pair d += pair s (SP too) */
    Z_ADC16, Z_SBC16, /* HL, pair s */
    Z_RLCA, Z_RRCA, Z_RLA, Z_RRA,
    Z_ROT,    /* n: RLC RRC RL RR SLA SRA - SRL; d */
    Z_BIT, Z_RES, Z_SET, /* bit n of d */
    Z_JP, Z_JPCC, Z_JPR /* through pair d */, Z_DJNZ, Z_CALL, Z_RET, Z_RETCC,
    Z_CPL, Z_NEG, Z_SCF, Z_CCF,
    Z_BLOCK,  /* n: 0 LDI, 1 LDD, 2 LDIR, 3 LDDR; 4 CPI, 5 CPD, 6 CPIR, 7 CPDR */
    /* What the walk makes of them. */
    Z_ENTER,  /* CALL ___sdcc_enter_ix: PUSH IX; IX = SP; HL lost. */
    Z_TAIL,   /* A jump out of the function: a call and a return. */
    Z_TAILCC, /* The same on a condition. */
    Z_SWITCH  /* JP (HL) into a table of k jumps at target. */
};
/* Operands of 8 bits: the processor's own numbers, 6 being the byte at HL. */
enum { R_B, R_C, R_D, R_E, R_H, R_L, R_F /* as a register: in PUSH AF */, R_A, R_IXH, R_IXL, R_IYH, R_IYL, R_COUNT };
enum { OP_MHL = 6, OP_MIX = 8, OP_MIY, OP_IMM, OP_MBC, OP_MDE, OP_MNN };
enum { P_BC, P_DE, P_HL, P_AF, P_IX, P_IY, P_SP };
enum { A_ADD, A_ADC, A_SUB, A_SBC, A_AND, A_XOR, A_OR, A_CP };
enum { C_NZ, C_Z, C_NC, C_C, C_PO, C_PE, C_P, C_M };
static const uint8_t pair_hi[6] = {R_B, R_D, R_H, R_A, R_IXH, R_IYH}, pair_lo[6] = {R_C, R_E, R_L, R_F, R_IXL, R_IYL};
#define BIT(r) (1u << (r))
#define PAIR_BITS(p) (BIT(pair_hi[p]) | BIT(pair_lo[p]))
typedef struct zs_insn {
    uint8_t op, length, d, s, n, cc;
    int8_t disp;      /* Of an operand at IX or IY. */
    uint16_t imm, k;  /* An immediate or an address; the cases of a switch. */
    uint32_t target;
} zs_insn;
/* DLO, DHI: a half of an address of the frame at a distance not known; NEAR: a number made of one, or one on some path. */
enum { V_ANY, V_ENTRY, V_CONST, V_FLO, V_FHI, V_POISON, V_RETLO, V_RETHI, V_FLAGS, V_ARG, V_DLO, V_DHI, V_NEAR };
typedef struct zs_value {
    uint8_t kind;
    uint8_t q;  /* ENTRY: incoming register. FLAGS: whether bit 2 holds saved IFF2. */
    int16_t at; /* CONST: the byte. FLO, FHI: a byte of the incoming stack pointer plus this. ARG: the incoming stack byte there. */
    uint32_t tag; /* DLO, DHI: which address. The place that makes one names it, and nothing of an earlier turn of a
                   * loop still has the name there: equal names are equal addresses. POISON: one more than the call
                   * through a register that may have taken it for an argument, `at` its place among those. */
} zs_value;
enum { ZS_CELLS = 40, NO_ROOM = INT32_MIN };
typedef struct zs_state {
    bool reached;
    uint8_t pv;    /* What P/V is: 0 unknown, 1 overflow, 2 parity, 3 saved IFF2. */
    int32_t sp;    /* The stack pointer less its incoming value. */
    int32_t room;  /* Where the stack pointer was set lower: nothing has written the two bytes there since. Else NO_ROOM. */
    zs_value r[R_COUNT];
    uint16_t used; /* Read since it was written. */
    bool exchanged_inputs; /* EX DE,HL exchanged incoming argument halves. */
    uint8_t flags_of; /* One more than the register whose last value the flags are of, or 0. */
    uint8_t unsure;   /* 1: a call through a register came before, which may have removed arguments of its own; 2: and the stack was used by SP since. */
    uint16_t left;    /* What a called routine left there, the function itself nothing since. */
    uint8_t held;
    struct {
        int16_t at;
        zs_value v;
    } cell[ZS_CELLS]; /* Bytes of the stack that hold no number of the program: the return address, a register kept. */
} zs_state;
typedef struct zs_summary {
    bool complete, returns;
    uint16_t inputs, written;
    unsigned stack_bytes, result;
    int pop;
    const char *problem;
} zs_summary;
typedef struct zs_chain {
    struct zs_chain *up;
    uint32_t target;
    zs_summary provisional;
    bool cyclic;
    unsigned depth;
} zs_chain;
typedef struct zs_code {
    const xdc_zs_image *program;
    uint32_t start, end; /* The function, or all of the program for a callee. */
    uint32_t floor;
    bool strict;         /* The function itself: what a C function does not do is a problem. */
    zs_insn *insns;
    uint32_t *where;
    zs_state *states;
    uint32_t *map; /* By address: the instruction, or NONE. */
    uint8_t *leader;
    uint16_t *live, *after;
    zs_summary *sums;
    uint8_t *summed;
    uint8_t *limit;      /* Of a call through a register: the bytes of the stack below which nothing is read after it. */
    bool shorter;        /* One of those has become less. */
    size_t count, capacity, bytes;
    const char *problem;
    uint32_t problem_at;
    zs_chain *chain;
    unsigned *budget;
    uint16_t inputs, written;
    unsigned stack_in; /* Incoming stack bytes read. */
    bool returns, pop_known;
    int pop;
    unsigned result; /* 0, 8, 16 or 32; 24: DE or A, 40: HL:DE or A. */
    /* An address of the frame is used as a number: the bytes from bottom to the return address are then memory. */
    bool escapes, memory;
    int32_t bottom, settled, lowest, highest; /* settled: the lowest room made or byte named; lowest, highest: the addresses used. */
} zs_code;
#define ARG_REGS (BIT(R_A) | BIT(R_H) | BIT(R_L) | BIT(R_D) | BIT(R_E))
static const uint8_t enter_ix[] = {0xe1, 0xdd, 0xe5, 0xdd, 0x21, 0x00, 0x00, 0xdd, 0x39, 0xe9};
static void zs_free(zs_code *c)
{
    free(c->insns);
    free(c->where);
    free(c->states);
    free(c->map);
    free(c->leader);
    free(c->live);
    free(c->after);
    free(c->sums);
    free(c->summed);
    free(c->limit);
    memset(c, 0, sizeof(*c));
}
static bool zs_problem(zs_code *c, const char *text, uint32_t at)
{
    if (!c->problem) {
        c->problem = text;
        c->problem_at = at;
    }
    return false;
}
static bool mem(const xdc_zs_image *p, uint32_t at, size_t count, const uint8_t **out)
{
    if (!p || !p->code || p->address < XDC_ZS_MEMORY) return false;
    const uint64_t address = (uint64_t)XDC_ZS_MEMORY + at;
    if (address < p->address || address - p->address > p->size || count > p->size - (address - p->address)) return false;
    const size_t offset = (size_t)(address - p->address);
    if (p->valid)
        for (size_t i = 0; i < count; i++)
            if (!p->valid[offset + i]) return false;
    *out = p->code + offset;
    return true;
}
static bool is_enter(const xdc_zs_image *p, uint32_t at)
{
    const uint8_t *bytes;
    return mem(p, at, sizeof(enter_ix), &bytes) && !memcmp(bytes, enter_ix, sizeof(enter_ix));
}
/* The instruction at `at`. Under DD or FD the operand at HL is one at IX or
 * IY with a displacement and the pair HL is IX or IY; the halves of IX and IY
 * and a prefix that changes nothing are no instructions of the Z80. */
static bool zs_decode(const zs_code *c, uint32_t at, zs_insn *x)
{
    const uint8_t *p;
    uint8_t b[4] = {0, 0, 0, 0};
    unsigned have = 0, pos = 0, index = 0;
    for (; have < 4 && mem(c->program, at + have, 1, &p); have++) b[have] = *p;
    memset(x, 0, sizeof(*x));
    x->cc = 0xff;
    if (!have) return false;
    if (b[0] == 0xdd || b[0] == 0xfd) index = b[0] == 0xdd ? 1 : 2, pos = 1;
    if (pos >= have) return false;
    const unsigned op = b[pos++], hl = index == 1 ? P_IX : index == 2 ? P_IY : P_HL, mhl = index == 1 ? OP_MIX : index == 2 ? OP_MIY : OP_MHL;
    bool used = false; /* The prefix did something. */
#define NEED(n) \
    do { \
        if (pos + (n) > have) return false; \
    } while (0)
#define OPERAND(r, out) \
    do { \
        if ((r) == 6 && index) { \
            NEED(1); \
            x->disp = (int8_t)b[pos++]; \
            (out) = (uint8_t)mhl; \
            used = true; \
        } else (out) = (uint8_t)(r); \
    } while (0)
#define PAIR(pp) ((pp) == 2 ? (used = true, hl) : (pp) == 3 ? P_SP : (pp))
    if (op == 0xcb) {
        unsigned code;
        if (index) {
            NEED(2);
            x->disp = (int8_t)b[pos++];
            code = b[pos++];
            if ((code & 7) != 6) return false;
            x->d = (uint8_t)mhl;
        } else {
            NEED(1);
            code = b[pos++];
            x->d = (uint8_t)(code & 7);
        }
        x->n = (uint8_t)((code >> 3) & 7);
        x->op = (uint8_t)((code >> 6) == 0 ? Z_ROT : (code >> 6) == 1 ? Z_BIT : (code >> 6) == 2 ? Z_RES : Z_SET);
        if (x->op == Z_ROT && x->n == 6) return false;
        x->length = (uint8_t)pos;
        return true;
    }
    if (op == 0xed) {
        if (index) return false;
        NEED(1);
        const unsigned code = b[pos++], pp = (code >> 4) & 3;
        if ((code & 0xcf) == 0x42 || (code & 0xcf) == 0x4a) x->op = code & 8 ? Z_ADC16 : Z_SBC16, x->d = P_HL, x->s = (uint8_t)(pp == 3 ? P_SP : pp);
        else if ((code & 0xcf) == 0x43 || (code & 0xcf) == 0x4b) {
            NEED(2);
            if (pp == 3) return false;
            x->op = code & 8 ? Z_LD16M : Z_ST16M;
            x->d = (uint8_t)pp;
            x->imm = (uint16_t)(b[pos] | b[pos + 1] << 8);
            pos += 2;
        } else if (code == 0x44) x->op = Z_NEG;
        else if (code == 0x4d) x->op = Z_RET, x->n = 1; /* RETI */
        else if (code == 0x57) x->op = Z_LDAI;
        else if ((code & 0xc6) == 0x40 && (code & 0x38) != 0x30)
            x->op = code & 1 ? Z_OUT : Z_IN, x->d = (uint8_t)((code >> 3) & 7), x->n = 1; /* (C) */
        else if (code == 0xa0 || code == 0xa8 || code == 0xb0 || code == 0xb8) x->op = Z_BLOCK, x->n = (uint8_t)((code >> 3 & 1) | (code >> 3 & 2));
        else if (code == 0xa1 || code == 0xa9 || code == 0xb1 || code == 0xb9) x->op = Z_BLOCK, x->n = (uint8_t)(4 | (code >> 3 & 1) | (code >> 3 & 2));
        else return false;
        x->length = (uint8_t)pos;
        return true;
    }
    const unsigned xx = op >> 6, y = (op >> 3) & 7, z = op & 7, pp = y >> 1, q = y & 1;
    if (xx == 1) {
        if (op == 0x76) return false;
        x->op = Z_LD8;
        OPERAND(y, x->d);
        OPERAND(z, x->s);
        if (index && !used) return false;
    } else if (xx == 2) {
        x->op = Z_ALU;
        x->n = (uint8_t)y;
        OPERAND(z, x->s);
        if (index && !used) return false;
    } else if (xx == 0) {
        switch (z) {
            case 0:
                if (y == 0) x->op = Z_NOP;
                else if (y == 1) return false;
                else {
                    NEED(1);
                    x->op = (uint8_t)(y == 2 ? Z_DJNZ : y == 3 ? Z_JP : Z_JPCC);
                    if (y >= 4) x->cc = (uint8_t)(y - 4);
                    x->target = (uint32_t)((int32_t)at + (int32_t)pos + 1 + (int8_t)b[pos]) & 0xffff;
                    pos++;
                }
                break;
            case 1:
                if (q) x->op = Z_ADD16, x->d = (uint8_t)hl, x->s = (uint8_t)PAIR(pp), used = true;
                else {
                    NEED(2);
                    x->op = Z_LD16I;
                    x->d = (uint8_t)PAIR(pp);
                    x->imm = (uint16_t)(b[pos] | b[pos + 1] << 8);
                    pos += 2;
                }
                break;
            case 2:
                if (pp < 2) {
                    x->op = Z_LD8;
                    x->d = (uint8_t)(q ? R_A : pp ? OP_MDE : OP_MBC);
                    x->s = (uint8_t)(q ? (pp ? OP_MDE : OP_MBC) : R_A);
                } else {
                    NEED(2);
                    x->imm = (uint16_t)(b[pos] | b[pos + 1] << 8);
                    pos += 2;
                    if (pp == 2) x->op = (uint8_t)(q ? Z_LD16M : Z_ST16M), x->d = (uint8_t)hl, used = true;
                    else x->op = Z_LD8, x->d = (uint8_t)(q ? R_A : OP_MNN), x->s = (uint8_t)(q ? OP_MNN : R_A);
                }
                break;
            case 3:
                x->op = (uint8_t)(q ? Z_DEC16 : Z_INC16);
                x->d = (uint8_t)PAIR(pp);
                break;
            case 4:
            case 5:
                x->op = (uint8_t)(z == 4 ? Z_INC8 : Z_DEC8);
                OPERAND(y, x->d);
                if ((y == 4 || y == 5) && index) return false;
                break;
            case 6:
                x->op = Z_LD8;
                OPERAND(y, x->d);
                if ((y == 4 || y == 5) && index) return false;
                NEED(1);
                x->s = OP_IMM;
                x->imm = b[pos++];
                break;
            default:
                if (y == 4) return false; /* DAA */
                x->op = (uint8_t)(y == 0 ? Z_RLCA : y == 1 ? Z_RRCA : y == 2 ? Z_RLA : y == 3 ? Z_RRA : y == 5 ? Z_CPL : y == 6 ? Z_SCF : Z_CCF);
                break;
        }
        if (index && !used) return false;
    } else {
        switch (z) {
            case 0: x->op = Z_RETCC, x->cc = (uint8_t)y; break;
            case 1:
                if (!q) x->op = Z_POP, x->d = (uint8_t)(pp == 2 ? (used = true, hl) : pp == 3 ? P_AF : pp);
                else if (pp == 0) x->op = Z_RET;
                else if (pp == 1) return false; /* EXX */
                else x->op = (uint8_t)(pp == 2 ? Z_JPR : Z_LDSP), x->d = x->s = (uint8_t)hl, used = true;
                break;
            case 2:
            case 4:
                if (z == 4) return false; /* CALL cc: no compiler of C writes it. */
                NEED(2);
                x->op = Z_JPCC;
                x->cc = (uint8_t)y;
                x->target = (uint32_t)(b[pos] | b[pos + 1] << 8);
                pos += 2;
                break;
            case 3:
                if (y == 0) {
                    NEED(2);
                    x->op = Z_JP;
                    x->target = (uint32_t)(b[pos] | b[pos + 1] << 8);
                    pos += 2;
                } else if ((y == 2 || y == 3) && !index) {
                    NEED(1);
                    x->op = y == 2 ? Z_OUT : Z_IN;
                    x->d = R_A;
                    x->imm = b[pos++];
                } else if (y >= 6 && !index) x->op = Z_IFF, x->n = (uint8_t)(y & 1);
                else if (y == 4) x->op = Z_EXSP, x->d = (uint8_t)hl, used = true;
                else if (y == 5 && !index) x->op = Z_EXDEHL;
                else return false;
                break;
            case 5:
                if (!q) x->op = Z_PUSH, x->d = (uint8_t)(pp == 2 ? (used = true, hl) : pp == 3 ? P_AF : pp);
                else if (pp == 0) {
                    NEED(2);
                    x->op = Z_CALL;
                    x->target = (uint32_t)(b[pos] | b[pos + 1] << 8);
                    pos += 2;
                } else return false;
                break;
            case 6:
                NEED(1);
                x->op = Z_ALU;
                x->n = (uint8_t)y;
                x->s = OP_IMM;
                x->imm = b[pos++];
                break;
            default: return false; /* RST */
        }
        if (index && !used) return false;
    }
#undef NEED
#undef OPERAND
#undef PAIR
    /* A register of 8 bits under a prefix is a half of IX or IY unless the other operand is the memory one. */
    if (index && (x->op == Z_LD8 || x->op == Z_ALU) && x->d != mhl && x->s != mhl) return false;
    if (index && x->op == Z_LD8 && x->d == mhl && x->s == mhl) return false;
    x->length = (uint8_t)pos;
    return true;
}
static size_t zs_index(const zs_code *c, uint32_t at)
{
    if (at >= c->bytes) return SIZE_MAX;
    return c->map[at] == XDC_IR_NONE ? SIZE_MAX : c->map[at];
}
static bool zs_enqueue(zs_code *c, uint32_t target, uint32_t source, bool leader)
{
    if (target >= c->bytes || target < c->floor || target >= c->end) return zs_problem(c, "a branch leaves the function", source);
    if (c->map[target] == XDC_IR_NONE) {
        if (c->count >= c->capacity) return zs_problem(c, "reachable instruction limit", source);
        c->map[target] = (uint32_t)c->count;
        c->where[c->count++] = target;
    }
    if (leader) c->leader[c->map[target]] = 1;
    return true;
}
/* The instructions an instruction may be followed by; the cases of a switch are listed apart. */
static unsigned zs_next(const zs_code *c, size_t i, uint32_t out[2])
{
    const zs_insn *x = c->insns + i;
    const uint32_t next = c->where[i] + x->length;
    switch (x->op) {
        case Z_RET:
        case Z_TAIL:
        case Z_SWITCH:
        case Z_JPR: return 0;
        case Z_JP:
            out[0] = x->target;
            return 1;
        case Z_JPCC:
        case Z_DJNZ:
            out[0] = next, out[1] = x->target;
            return 2;
        default:
            out[0] = next;
            return 1;
    }
}
/* LD HL,table; ADD HL,DE; ADD HL,DE; LD E,(HL); INC HL; LD H,(HL); LD L,E; JP (HL):
 * the switch of SDCC, DE its index (or BC, C where E is), the table words of addresses. The bound
 * is tested before in more ways than one, so the cases are counted from the
 * table itself: it ends before the first place one of its own entries jumps
 * to, and (in the function itself) at a word that is no address of the
 * function. That takes every case there is, and may take words that are
 * none: a value of DE that leads to one of those does not occur. */
static bool zs_switch(zs_code *c, uint32_t at, zs_insn *x)
{
    static const uint8_t tail[2][7] = {{0x09, 0x09, 0x4e, 0x23, 0x66, 0x69, 0xe9}, {0x19, 0x19, 0x5e, 0x23, 0x66, 0x6b, 0xe9}};
    const uint8_t *p;
    if (x->op != Z_LD16I || x->d != P_HL || !mem(c->program, at + 3, sizeof(tail[0]), &p)) return false;
    const unsigned index = !memcmp(p, tail[0], sizeof(tail[0])) ? P_BC : P_DE;
    if (index == P_DE && memcmp(p, tail[1], sizeof(tail[1]))) return false;
    const uint32_t table = x->imm;
    uint32_t limit = 0x10000;
    unsigned n = 0;
    for (; n < 256 && table + 2 * n + 1 < limit; n++) {
        if (!mem(c->program, table + 2 * n, 2, &p)) break;
        const uint32_t to = (uint32_t)(p[0] | (unsigned)p[1] << 8);
        if (c->strict && (to < c->start || to >= c->end)) break;
        if (to > table && to < limit) limit = to;
    }
    if (!n || n == 256) return false;
    x->op = Z_SWITCH;
    x->s = (uint8_t)index;
    x->length = 10;
    x->k = (uint16_t)n;
    x->target = table;
    return true;
}
static uint32_t case_target(const zs_code *c, const zs_insn *x, unsigned k)
{
    const uint8_t *p;
    if (!mem(c->program, x->target + 2 * k, 2, &p)) return UINT32_MAX;
    return (uint32_t)(p[0] | (unsigned)p[1] << 8);
}
/* ___sdcc_call_hl and ___sdcc_call_iy are the jump alone: a CALL of one is a call of the function whose address the pair has. */
static unsigned goes_through(const xdc_zs_image *p, uint32_t at)
{
    const uint8_t *bytes;
    if (mem(p, at, 1, &bytes) && bytes[0] == 0xe9) return P_HL;
    return mem(p, at, 2, &bytes) && bytes[0] == 0xfd && bytes[1] == 0xe9 ? P_IY : 0;
}
static bool zs_walk(zs_code *c, size_t limit)
{
    c->bytes = c->program->address >= XDC_ZS_MEMORY ? (size_t)(c->program->address - XDC_ZS_MEMORY + c->program->size) : 0;
    if (c->program->address < XDC_ZS_MEMORY || c->bytes > 0x10000 || c->start >= c->end) return zs_problem(c, "address outside the program", c->start);
    c->capacity = c->bytes < limit ? c->bytes : limit;
    c->insns = calloc(c->capacity + 1, sizeof(*c->insns));
    c->where = calloc(c->capacity + 1, sizeof(*c->where));
    c->states = calloc(c->capacity + 1, sizeof(*c->states));
    c->leader = calloc(c->capacity + 1, 1);
    c->live = calloc(c->capacity + 1, sizeof(*c->live));
    c->after = calloc(c->capacity + 1, sizeof(*c->after));
    c->sums = calloc(c->capacity + 1, sizeof(*c->sums));
    c->summed = calloc(c->capacity + 1, 1);
    c->limit = malloc(c->capacity + 1);
    if (c->limit) memset(c->limit, 0xff, c->capacity + 1);
    c->map = malloc((c->bytes + 1) * sizeof(*c->map));
    if (!c->insns || !c->where || !c->states || !c->leader || !c->live || !c->after || !c->sums || !c->summed || !c->limit || !c->map) return false;
    for (size_t i = 0; i <= c->bytes; i++) c->map[i] = XDC_IR_NONE;
    if (!zs_enqueue(c, c->start, c->start, false)) return false;
    size_t done = 0;
    for (;;) {
        for (size_t i = done; i < c->count; i++) {
            const uint32_t at = c->where[i];
            zs_insn *x = c->insns + i;
            uint32_t next[2] = {0};
            if (!zs_decode(c, at, x)) return zs_problem(c, "an instruction this decompiler does not describe", at);
            if (x->op == Z_CALL && is_enter(c->program, x->target)) x->op = Z_ENTER;
            if (x->op == Z_CALL && (x->d = (uint8_t)goes_through(c->program, x->target)) != 0) x->target = XDC_ZS_INDIRECT + at;
            if (zs_switch(c, at, x)) {
                for (unsigned k = 0; k < x->k; k++)
                    if (!zs_enqueue(c, case_target(c, x, k), at, true)) return false;
                continue;
            }
            if ((x->op == Z_JP || x->op == Z_JPCC) && (x->target < c->floor || x->target >= c->end)) {
                if (!c->strict) return zs_problem(c, "a branch leaves the function", at);
                x->op = (uint8_t)(x->op == Z_JP ? Z_TAIL : Z_TAILCC);
            }
            const unsigned n = zs_next(c, i, next);
            for (unsigned k = 0; k < n; k++)
                if (!zs_enqueue(c, next[k], at, (k == 1 && next[1] != next[0]) || x->op == Z_JP)) return x->op == Z_JP || k ? false : zs_problem(c, "missing instruction after fallthrough", at);
        }
        done = c->count;
        break;
    }
    /* No instruction inside another. */
    for (size_t i = 0; i < c->count; i++)
        for (unsigned k = 1; k < c->insns[i].length; k++)
            if (c->where[i] + k < c->bytes && c->map[c->where[i] + k] != XDC_IR_NONE) return zs_problem(c, "overlapping instructions", c->where[i]);
    return true;
}

/* ---- what the registers and the stack hold -------------------------------- */
static bool zs_summarize(const xdc_zs_image *program, uint32_t target, zs_chain *up, unsigned *budget, zs_summary *out);
static bool reg8(unsigned operand)
{
    return operand < 8 && operand != OP_MHL;
}
static unsigned pair_of(unsigned r)
{
    return r / 2;
}
/* Not a number of the program. */
static bool special(const zs_value *v)
{
    return v->kind == V_FLO || v->kind == V_FHI || v->kind == V_POISON || v->kind == V_RETLO || v->kind == V_RETHI || v->kind == V_FLAGS || v->kind >= V_DLO;
}
/* Made of an address of the frame: a number too, once the frame is memory. */
static bool framed(const zs_value *v)
{
    return v->kind == V_FLO || v->kind == V_FHI || v->kind >= V_DLO;
}
static void address_used(zs_code *c, int32_t at)
{
    if (at < c->lowest) c->lowest = at;
    if (at > c->highest) c->highest = at;
}
static zs_value near_value(zs_code *c, const zs_value *v)
{
    if (v->kind == V_FLO || v->kind == V_FHI) address_used(c, v->at);
    return (zs_value){V_NEAR, 0, 0, 0};
}
static void count_arg(zs_code *c, int32_t at)
{
    if (at >= 2 && (unsigned)(at - 1) > c->stack_in) c->stack_in = (unsigned)(at - 1);
}
static bool not_number(zs_code *c, const zs_value *v, uint32_t where)
{
    if (!special(v)) return true;
    /* A callee may do with its own frame what it likes, but what it reaches from the address of its arguments is the caller's. */
    if (!c->strict) return (v->kind == V_FLO || v->kind == V_FHI) && v->at >= 0 ? zs_problem(c, "a called routine takes the address of its arguments", where) : true;
    if (framed(v)) {
        c->escapes = true;
        if (v->kind == V_FLO || v->kind == V_FHI) address_used(c, v->at);
        return true;
    }
    if (v->kind == V_POISON && v->tag && v->tag <= c->count && c->limit[v->tag - 1] > v->at) {
        /* Read after that call: it was kept there, and is no argument, which would be the callee's to change. */
        c->limit[v->tag - 1] = (uint8_t)v->at;
        c->shorter = true;
    }
    return zs_problem(c, v->kind == V_RETLO || v->kind == V_RETHI ? "the return address is used as a number" : v->kind == V_FLAGS ? "the flags are used as a number" : "the address of a local is used as a number", where);
}
/* The register is read as a number, to be kept as it is: copied or stored. */
static bool keep(zs_code *c, zs_state *s, unsigned r, uint32_t where)
{
    const zs_value *v = s->r + r;
    if (!not_number(c, v, where)) return false;
    if (v->kind == V_ENTRY) c->inputs |= (uint16_t)BIT(v->q);
    if (v->kind == V_ARG) count_arg(c, v->at);
    return true;
}
/* The register is read as a number and used. */
static bool num(zs_code *c, zs_state *s, unsigned r, uint32_t where)
{
    if (!keep(c, s, r, where)) return false;
    s->used |= (uint16_t)BIT(r);
    return true;
}
static bool num_pair(zs_code *c, zs_state *s, unsigned p, uint32_t where)
{
    return num(c, s, pair_hi[p], where) && num(c, s, pair_lo[p], where);
}
static void put(zs_state *s, unsigned r, uint8_t kind, int at)
{
    s->r[r] = (zs_value){kind, 0, (int16_t)at};
    s->used &= (uint16_t)~BIT(r);
}
static void put_pair(zs_state *s, unsigned p, uint8_t kind)
{
    put(s, pair_hi[p], kind, 0);
    put(s, pair_lo[p], kind, 0);
}
static bool frame_pair(const zs_state *s, unsigned p, int32_t *at)
{
    if (p > P_IY || p == P_AF) return false;
    const zs_value *lo = s->r + pair_lo[p], *hi = s->r + pair_hi[p];
    if (lo->kind != V_FLO || hi->kind != V_FHI || lo->at != hi->at) return false;
    *at = lo->at;
    return true;
}
/* A pair that is an address of the frame, at a distance not known. */
static bool moving_pair(const zs_state *s, unsigned p)
{
    return p <= P_IY && p != P_AF && s->r[pair_lo[p]].kind == V_DLO && s->r[pair_hi[p]].kind == V_DHI && s->r[pair_lo[p]].tag == s->r[pair_hi[p]].tag;
}
static bool framed_pair(const zs_state *s, unsigned p)
{
    return p <= P_IY && p != P_AF && (framed(s->r + pair_lo[p]) || framed(s->r + pair_hi[p]));
}
static bool const_pair(const zs_state *s, unsigned p, unsigned *value)
{
    if (p > P_IY || p == P_AF) return false;
    const zs_value *lo = s->r + pair_lo[p], *hi = s->r + pair_hi[p];
    if (lo->kind != V_CONST || hi->kind != V_CONST) return false;
    *value = (unsigned)(lo->at & 0xff) | (unsigned)(hi->at & 0xff) << 8;
    return true;
}
static void set_frame(zs_state *s, unsigned p, int32_t at)
{
    if (at < -30000 || at > 30000) {
        put_pair(s, p, V_POISON);
        return;
    }
    put(s, pair_lo[p], V_FLO, at);
    put(s, pair_hi[p], V_FHI, at);
}
static void set_moving(zs_state *s, unsigned p, uint32_t tag)
{
    put(s, pair_lo[p], V_DLO, 0);
    put(s, pair_hi[p], V_DHI, 0);
    s->r[pair_lo[p]].tag = s->r[pair_hi[p]].tag = tag;
}
static int find_cell(const zs_state *s, int32_t at)
{
    for (unsigned k = 0; k < s->held; k++)
        if (s->cell[k].at == at) return (int)k;
    return -1;
}
static void drop_cell(zs_state *s, int32_t at)
{
    const int k = find_cell(s, at);
    if (k >= 0) s->cell[k] = s->cell[--s->held];
}
static void drop_below(zs_state *s, int32_t sp)
{
    for (unsigned k = 0; k < s->held;)
        if (s->cell[k].at < sp) s->cell[k] = s->cell[--s->held];
        else k++;
}
static bool hold_cell(zs_code *c, zs_state *s, int32_t at, zs_value v, uint32_t where)
{
    int k = find_cell(s, at);
    if (at < -30000 || at > 30000) return zs_problem(c, "a frame too large to follow", where);
    if (k < 0) {
        if (s->held == ZS_CELLS) return zs_problem(c, "more kept registers on the stack than this follows", where);
        k = s->held++;
    }
    s->cell[k].at = (int16_t)at;
    s->cell[k].v = v;
    return true;
}
/* A byte goes to the stack at `at`. */
static bool push_byte(zs_code *c, zs_state *s, int32_t at, zs_value v, uint32_t where)
{
    /* A byte of memory: anything that has the address may write it. */
    if (c->memory && at >= c->bottom && at < 0 && ((v.kind == V_ENTRY && (BIT(v.q) & ARG_REGS)) || framed(&v))) {
        if (v.kind == V_ENTRY) c->inputs |= (uint16_t)BIT(v.q);
        drop_cell(s, at);
        return true;
    }
    switch (v.kind) {
        case V_ANY:
        case V_CONST:
            drop_cell(s, at);
            return true;
        case V_ARG:
            /* Put back where it came from, it is still the argument; elsewhere it is a number read. */
            if (v.at != at) count_arg(c, v.at);
            drop_cell(s, at);
            return true;
        default: return hold_cell(c, s, at, v, where);
    }
}
/* A pair goes to the stack where the stack pointer is. A moving address goes there whole: `at` says from where. */
static bool push_pair(zs_code *c, zs_state *s, unsigned p, uint32_t where)
{
    zs_value lo = p == P_AF ? (zs_value){V_FLAGS, s->pv == 3, 0, 0} : s->r[pair_lo[p]], hi = s->r[pair_hi[p]];
    if (moving_pair(s, p)) lo.at = hi.at = (int16_t)s->sp;
    else {
        if (lo.kind == V_DLO || lo.kind == V_DHI) lo = near_value(c, &lo);
        if (hi.kind == V_DLO || hi.kind == V_DHI) hi = near_value(c, &hi);
    }
    return push_byte(c, s, s->sp, lo, where) && push_byte(c, s, s->sp + 1, hi, where);
}
static zs_value pop_byte(const zs_state *s, int32_t at)
{
    const int k = find_cell(s, at);
    if (k >= 0) return s->cell[k].v;
    return at >= 2 ? (zs_value){V_ARG, 0, (int16_t)at} : (zs_value){V_ANY, 0, 0};
}
/* The frame's byte at `at` is read as a number. */
static bool cell_read(zs_code *c, zs_state *s, int32_t at, uint32_t where)
{
    const int k = find_cell(s, at);
    if (at < s->sp) return zs_problem(c, "a read below the stack pointer", where);
    if (k >= 0) {
        const zs_value *v = &s->cell[k].v;
        if (v->kind == V_RETLO || v->kind == V_RETHI) return zs_problem(c, "the return address is read", where);
        if (!not_number(c, v, where)) return false;
        if (v->kind == V_ENTRY) c->inputs |= (uint16_t)BIT(v->q);
        return true;
    }
    count_arg(c, at);
    if (at < c->settled) c->settled = at;
    return true;
}
/* A byte a callee takes from the stack: no byte the function names. */
static bool taken_by_call(zs_code *c, zs_state *s, int32_t at, uint32_t where)
{
    const int32_t settled = c->settled;
    const bool ok = cell_read(c, s, at, where);
    c->settled = settled;
    return ok;
}
static bool cell_write(zs_code *c, zs_state *s, int32_t at, uint32_t where)
{
    const int k = find_cell(s, at);
    if (at < s->sp) return zs_problem(c, "a write below the stack pointer", where);
    if (k >= 0 && (s->cell[k].v.kind == V_RETLO || s->cell[k].v.kind == V_RETHI)) return zs_problem(c, "the return address is overwritten", where);
    drop_cell(s, at);
    if (at == s->room || at == s->room + 1) s->room = NO_ROOM;
    count_arg(c, at);
    if (at < c->settled) c->settled = at;
    return true;
}
/* The stack pointer goes up over bytes nobody took, no POP and no call: room of the function's own, however it was made. */
static void room_ends(zs_code *c, const zs_state *s, int32_t to)
{
    for (int32_t at = s->sp; at < to && at < 0; at++) {
        const int k = find_cell(s, at);
        if ((k < 0 || s->cell[k].v.kind != V_POISON) && at < c->settled) c->settled = at;
    }
}
/* The pair whose value is the address of a memory operand, or P_SP for none. */
static unsigned operand_pair(unsigned operand)
{
    return operand == OP_MHL ? P_HL : operand == OP_MBC ? P_BC : operand == OP_MDE ? P_DE : operand == OP_MIX ? P_IX : operand == OP_MIY ? P_IY : P_SP;
}
static bool operand_frame(const zs_state *s, const zs_insn *x, unsigned operand, int32_t *at)
{
    const unsigned p = operand_pair(operand);
    if (p == P_SP || !frame_pair(s, p, at)) return false;
    if (operand == OP_MIX || operand == OP_MIY) *at += x->disp;
    return true;
}
static bool mem_access(zs_code *c, zs_state *s, const zs_insn *x, unsigned operand, bool write, uint32_t where)
{
    int32_t at;
    const unsigned p = operand_pair(operand);
    if (write && !operand_frame(s, x, operand, &at)) s->room = NO_ROOM;
    if (operand_frame(s, x, operand, &at)) return write ? cell_write(c, s, at, where) : cell_read(c, s, at, where);
    if (p != P_SP && moving_pair(s, p)) {
        c->escapes = true;
        return true;
    }
    return p == P_SP || num_pair(c, s, p, where);
}
/* The function whose address is in a pair. Nobody knows what it takes: it gets every register an argument may be in, as the
 * machine gives it, and may leave a result in any that one is returned in. */
static bool through(const zs_insn *x)
{
    return (x->op == Z_CALL || x->op == Z_TAIL) && x->target >= XDC_ZS_INDIRECT;
}
static bool zs_called(zs_code *c, size_t i, zs_summary *out)
{
    if (!c->summed[i] && through(c->insns + i)) {
        c->sums[i] = (zs_summary){.complete = true, .returns = true, .result = 40, .written = (uint16_t)((1u << R_COUNT) - 1 - PAIR_BITS(P_IX))};
        c->sums[i].inputs = (uint16_t)(ARG_REGS | PAIR_BITS(c->insns[i].d));
        c->summed[i] = 1;
    }
    if (!c->summed[i]) {
        if (!zs_summarize(c->program, c->insns[i].target, c->chain, c->budget, c->sums + i)) return false;
        c->summed[i] = 1;
    }
    *out = c->sums[i];
    return true;
}
static uint16_t result_set(unsigned bits)
{
    if (bits == 24 || bits == 40) return (uint16_t)(result_set(bits - 8) | BIT(R_A));
    return (uint16_t)(bits == 32 ? BIT(R_H) | BIT(R_L) | BIT(R_D) | BIT(R_E) : bits == 16 ? BIT(R_D) | BIT(R_E) : bits == 8 ? BIT(R_A) : 0);
}
/* The return, having removed `pop` bytes beyond the return address. */
static bool returned(zs_code *c, const zs_state *s, int32_t pop, uint32_t where)
{
    if (pop < 0 || pop > 4096) return zs_problem(c, "a return that leaves more on the stack than it found", where);
    if (c->pop_known && c->pop != pop) return zs_problem(c, "returns that leave the stack differently", where);
    c->pop = pop;
    c->pop_known = true;
    for (unsigned r = 0; r < R_COUNT; r++) {
        const bool kept = r == R_F || (s->r[r].kind == V_ENTRY && s->r[r].q == r);
        if (!kept) c->written |= (uint16_t)BIT(r);
        if (!kept && c->strict && (r == R_IXH || r == R_IXL)) return zs_problem(c, "IX is not restored", where);
    }
    c->returns = true;
    return true;
}
static bool is_return_address(const zs_state *s, int32_t at)
{
    const int lo = find_cell(s, at), hi = find_cell(s, at + 1);
    return lo >= 0 && hi >= 0 && s->cell[lo].v.kind == V_RETLO && s->cell[hi].v.kind == V_RETHI;
}
static bool parity_jump(zs_code *c, const zs_state *s, const zs_insn *x, uint32_t where)
{
    return (x->cc != C_PO && x->cc != C_PE) || s->pv == 1 || s->pv == 3 ? true : zs_problem(c, "a jump on parity", where);
}
static void set_const(zs_state *s, unsigned p, unsigned value)
{
    put(s, pair_lo[p], V_CONST, (int)(value & 0xff));
    put(s, pair_hi[p], V_CONST, (int)(value >> 8 & 0xff));
}
/* How many bytes LDI, LDD, LDIR or LDDR copies, 0 when that is not known. */
static unsigned block_count(const zs_state *s, const zs_insn *x)
{
    unsigned n;
    if (x->n < 2) return 1;
    return const_pair(s, P_BC, &n) ? (n ? n : 0x10000) : 0;
}
/* LDI, LDD, LDIR, LDDR: one byte after the other. Where an end is a known place of the frame the count is known too, and each byte is one of its cells. */
static bool block_copy(zs_code *c, size_t i, zs_state *s, uint32_t where)
{
    const zs_insn *x = c->insns + i;
    const int step = x->n & 1 ? -1 : 1;
    const unsigned n = block_count(s, x);
    int32_t from = 0, to = 0;
    unsigned value;
    const bool in = frame_pair(s, P_HL, &from), out = frame_pair(s, P_DE, &to);
    if ((in || out) && (!n || n > 256)) return zs_problem(c, "a block of the stack is copied", where);
    if (!num_pair(c, s, P_BC, where) || (!in && !moving_pair(s, P_HL) && !num_pair(c, s, P_HL, where)) || (!out && !moving_pair(s, P_DE) && !num_pair(c, s, P_DE, where))) return false;
    if (moving_pair(s, P_HL) || moving_pair(s, P_DE)) c->escapes = true;
    for (unsigned k = 0; (in || out) && k < n; k++) {
        if (in && !cell_read(c, s, from + step * (int32_t)k, where)) return false;
        if (out && !cell_write(c, s, to + step * (int32_t)k, where)) return false;
    }
    if (in) set_frame(s, P_HL, from + step * (int32_t)n);
    else if (moving_pair(s, P_HL)) set_moving(s, P_HL, (uint32_t)i << 8 | 2);
    else put_pair(s, P_HL, V_ANY);
    if (out) set_frame(s, P_DE, to + step * (int32_t)n);
    else if (moving_pair(s, P_DE)) set_moving(s, P_DE, (uint32_t)i << 8 | 3);
    else put_pair(s, P_DE, V_ANY);
    if (x->n >= 2) set_const(s, P_BC, 0);
    else if (const_pair(s, P_BC, &value)) set_const(s, P_BC, value - 1);
    else put_pair(s, P_BC, V_ANY);
    return true;
}
/* What a pair is after arithmetic on an address of the frame that leaves no address: a number made of one, if it was one before. */
static void blur(zs_code *c, zs_state *s, unsigned p)
{
    const zs_value lo = s->r[pair_lo[p]], hi = s->r[pair_hi[p]];
    const bool bad = (special(&lo) && !framed(&lo)) || (special(&hi) && !framed(&hi));
    near_value(c, &lo);
    near_value(c, &hi);
    put_pair(s, p, bad ? V_POISON : V_NEAR);
}
/* One instruction. False with no problem set only when memory ran out. */
static void zs_rw(zs_code *c, size_t i, uint16_t *reads, uint16_t *writes);
/* Whether the instruction reads the flags, whether it sets them, and the
 * register it sets them of (R_COUNT for none: a comparison, a pair). */
static void flag_use(const zs_insn *x, bool *reads, bool *sets, unsigned *of)
{
    *reads = *sets = false;
    *of = R_COUNT;
    switch (x->op) {
        case Z_ALU:
            *reads = x->n == A_ADC || x->n == A_SBC;
            *sets = true;
            if (x->n != A_CP) *of = R_A;
            break;
        case Z_INC8:
        case Z_DEC8:
        case Z_ROT:
            *reads = x->op == Z_ROT && (x->n == 2 || x->n == 3);
            *sets = true;
            if (x->d < R_COUNT && x->d != OP_MHL && x->d != R_F) *of = x->d;
            break;
        case Z_LDAI: *sets = true; break;
        case Z_IN: *sets = x->n != 0; break;
        case Z_NEG: *sets = true, *of = R_A; break;
        case Z_RLA:
        case Z_RRA: *reads = *sets = true, *of = R_A; break;
        case Z_ADC16:
        case Z_SBC16: *reads = *sets = true; break;
        case Z_RLCA:
        case Z_RRCA: *sets = true, *of = R_A; break;
        case Z_ADD16:
        case Z_BIT:
        case Z_CPL:
        case Z_SCF:
        case Z_BLOCK:
        case Z_CALL: *sets = true; break;
        case Z_POP: *sets = x->d == P_AF; break;
        case Z_CCF: *reads = *sets = true; break;
        case Z_JPCC:
        case Z_RETCC:
        case Z_TAILCC: *reads = true; break;
        default: break;
    }
}
/* PUSH AF; LD HL,n; ADD HL,SP; POP AF, no jump into it: nothing writes the byte or reads a flag in between, so after it the
 * flags are what they were before. Whether this is its ADD or its POP. */
static bool flags_kept(const zs_code *c, size_t i)
{
    const zs_insn *x = c->insns + i;
    const uint32_t pop = c->where[i] + (x->op == Z_ADD16), from = pop - 5;
    const uint8_t *p;
    if (!(x->op == Z_ADD16 && x->s == P_SP) && !(x->op == Z_POP && x->d == P_AF)) return false;
    if (pop < c->start + 5 || !mem(c->program, from, 6, &p) || p[0] != 0xf5 || p[1] != 0x21 || p[4] != 0x39 || p[5] != 0xf1) return false;
    const size_t at[] = {zs_index(c, from), zs_index(c, from + 1), zs_index(c, from + 4), zs_index(c, pop)};
    for (unsigned k = 0; k < 4; k++)
        if (at[k] == SIZE_MAX || (k && c->leader[at[k]])) return false;
    return true;
}
/* A call through a register is taken to remove nothing from the stack. The balance at the return proves it: one that did would leave
 * the pointer too high. It proves nothing when SP is set from IX in between, so then nothing may have used the stack by SP since. */
static bool balance(zs_code *c, size_t i, zs_state *s)
{
    const zs_insn *x = c->insns + i;
    const bool called = x->op == Z_CALL || x->op == Z_TAIL || x->op == Z_TAILCC;
    if (s->unsure && (x->op == Z_PUSH || x->op == Z_POP || x->op == Z_EXSP || (x->op == Z_ADD16 && x->s == P_SP) || (called && (x->target >= XDC_ZS_INDIRECT || !c->summed[i] || c->sums[i].stack_bytes)))) s->unsure = 2;
    if (called && x->target >= XDC_ZS_INDIRECT && !s->unsure) s->unsure = 1;
    if (x->op != Z_LDSP || !s->unsure) return true;
    /* SP made from SP keeps what it is wrong by. */
    if (x->s != P_IX && i && !c->leader[i] && c->insns[i - 1].op == Z_ADD16 && c->insns[i - 1].s == P_SP && c->insns[i - 1].d == x->s && c->where[i - 1] + c->insns[i - 1].length == c->where[i]) return true;
    if (x->s != P_IX || s->unsure == 2) return zs_problem(c, "a call through a register that may remove its arguments from the stack", c->where[i]);
    s->unsure = 0;
    return true;
}
static bool zs_step_plain(zs_code *c, size_t i, zs_state *s, bool *leaves);
static bool zs_covered(const zs_code *c);
static bool hollow(const zs_value *v);
/* A value whose flags decide something has been used: it is no result left for the caller. */
static bool zs_step(zs_code *c, size_t i, zs_state *s, bool *leaves)
{
    bool reads, sets;
    unsigned of;
    uint16_t r, w;
    flag_use(c->insns + i, &reads, &sets, &of);
    zs_rw(c, i, &r, &w);
    /* A carry that goes on into the next byte of the same number is no test of the value. */
    const uint8_t op = c->insns[i].op;
    /* What a call through a register may have taken off for itself is computed with: it had not. */
    for (unsigned n = 0; n < R_COUNT && op != Z_PUSH && op != Z_LD8; n++)
        if ((r >> n & 1) && s->r[n].kind == V_POISON && s->r[n].tag && !not_number(c, s->r + n, c->where[i])) return false;
    if (reads && s->flags_of && (op == Z_JPCC || op == Z_RETCC || op == Z_TAILCC || op == Z_ADC16 || op == Z_SBC16)) s->used |= (uint16_t)BIT(s->flags_of - 1);
    if (!zs_step_plain(c, i, s, leaves)) return false;
    if (!balance(c, i, s)) return false;
    if (sets && flags_kept(c, i)) sets = false;
    if (sets) s->flags_of = (uint8_t)(of < R_COUNT ? of + 1 : 0);
    else if (s->flags_of && (w >> (s->flags_of - 1) & 1)) s->flags_of = 0;
    if (c->insns[i].op == Z_CALL) s->left |= w;
    else s->left &= (uint16_t)~w;
    return true;
}
static bool zs_covered(const zs_code *c)
{
    for (uint32_t at = c->start; at < c->end;) {
        const size_t i = zs_index(c, at);
        if (i == SIZE_MAX) return false;
        at += c->insns[i].length;
    }
    return true;
}
static bool zs_step_plain(zs_code *c, size_t i, zs_state *s, bool *leaves)
{
    const zs_insn *x = c->insns + i;
    const uint32_t where = c->where[i];
    int32_t at = 0, other = 0;
    unsigned value, second;
    *leaves = false;
    switch (x->op) {
        case Z_NOP:
        case Z_SCF:
        case Z_CCF:
        case Z_JP:
        case Z_IFF: return true;
        case Z_LDAI:
            s->pv = 3;
            put(s, R_A, V_ANY, 0);
            return true;
        case Z_IN:
            if (x->n && !num_pair(c, s, P_BC, where)) return false;
            if (x->n) s->pv = 2;
            put(s, x->d, V_ANY, 0);
            return true;
        case Z_OUT:
            return (!x->n || num_pair(c, s, P_BC, where)) && num(c, s, x->d, where);
        case Z_LD8: {
            zs_value v = {V_ANY, 0, 0};
            if (x->s == OP_IMM) v = (zs_value){V_CONST, 0, (int16_t)x->imm};
            else if (reg8(x->s)) {
                v = s->r[x->s];
                if (v.kind == V_ENTRY || v.kind == V_ANY || v.kind == V_ARG) {
                    if (!keep(c, s, x->s, where)) return false;
                    v = (zs_value){V_ANY, 0, 0, 0};
                }
            } else if (operand_frame(s, x, x->s, &at) && at >= s->sp && find_cell(s, at) >= 0 && framed(&s->cell[find_cell(s, at)].v)) {
                v = s->cell[find_cell(s, at)].v;
                if (v.kind == V_DLO || v.kind == V_DHI) v = near_value(c, &v);
            } else if (!mem_access(c, s, x, x->s, false, where)) return false;
            if (reg8(x->d)) {
                /* Moved on: what stays behind is a copy, no result. */
                if (reg8(x->s)) s->used |= (uint16_t)BIT(x->s);
                s->r[x->d] = v;
                s->used &= (uint16_t)~BIT(x->d);
                /* The second half of a moving address: the whole one stands where the halves came from, or they are numbers. */
                if (x->d != R_A && moving_pair(s, pair_of(x->d)) && !(reg8(x->s) && x->s != R_A && pair_of(x->s) != pair_of(x->d) && moving_pair(s, pair_of(x->s)) && s->r[x->s].tag == v.tag))
                    s->r[pair_lo[pair_of(x->d)]] = s->r[pair_hi[pair_of(x->d)]] = (zs_value){V_NEAR, 0, 0, 0};
                return true;
            }
            if (framed(&v) && operand_frame(s, x, x->d, &at)) return cell_write(c, s, at, where) && push_byte(c, s, at, v.kind == V_FLO || v.kind == V_FHI ? v : near_value(c, &v), where);
            if (!not_number(c, &v, where)) return false;
            return mem_access(c, s, x, x->d, true, where);
        }
        case Z_LD16I:
            if (x->d == P_SP) return zs_problem(c, "the stack pointer is set to what this cannot follow", where);
            put(s, pair_lo[x->d], V_CONST, x->imm & 0xff);
            put(s, pair_hi[x->d], V_CONST, x->imm >> 8);
            return true;
        case Z_LD16M:
            put_pair(s, x->d, V_ANY);
            return true;
        case Z_ST16M: return keep(c, s, pair_hi[x->d], where) && keep(c, s, pair_lo[x->d], where);
        case Z_LDSP:
            if (!frame_pair(s, x->s, &at)) return zs_problem(c, "the stack pointer is set to what this cannot follow", where);
            if (at < s->sp && at < c->settled) c->settled = at;
            room_ends(c, s, at);
            if (at < s->sp - 1) s->room = at;
            s->sp = at;
            drop_below(s, s->sp);
            return true;
        case Z_PUSH:
            s->sp -= 2;
            return push_pair(c, s, x->d, where);
        case Z_POP: {
            const zs_value lo = pop_byte(s, s->sp), hi = pop_byte(s, s->sp + 1);
            /* POP AF takes two bytes off the stack, arguments or room of the function's own: what it leaves in A is no result. */
            const bool dropped = x->d == P_AF;
            if (dropped) room_ends(c, s, s->sp + 2);
            /* A moving address on the stack is a number: its bytes are there, not the address. */
            const bool whole = lo.kind == V_DLO || hi.kind == V_DHI || lo.kind == V_DHI || hi.kind == V_DLO;
            if (x->d == P_AF) s->pv = lo.kind == V_FLAGS && lo.q ? 3 : flags_kept(c, i) ? s->pv : 0;
            else s->r[pair_lo[x->d]] = lo;
            s->r[pair_hi[x->d]] = hi;
            if (whole && !dropped && !(lo.kind == V_DLO && hi.kind == V_DHI && lo.tag == hi.tag && lo.at == s->sp && hi.at == s->sp)) s->r[pair_lo[x->d]] = s->r[pair_hi[x->d]] = (zs_value){V_NEAR, 0, 0, 0};
            else if (whole && !dropped) s->r[pair_lo[x->d]].at = s->r[pair_hi[x->d]].at = 0;
            s->used &= (uint16_t)~PAIR_BITS(x->d);
            if (dropped) s->used |= (uint16_t)BIT(R_A);
            s->sp += 2;
            drop_below(s, s->sp);
            return true;
        }
        case Z_EXDEHL: {
            const zs_value d = s->r[R_D], e = s->r[R_E];
            s->exchanged_inputs = s->r[R_H].kind == V_ENTRY && s->r[R_H].q == R_H
                && s->r[R_L].kind == V_ENTRY && s->r[R_L].q == R_L;
            s->r[R_D] = s->r[R_H], s->r[R_E] = s->r[R_L], s->r[R_H] = d, s->r[R_L] = e;
            /* Put where it is: as new as what a load leaves. */
            s->used &= (uint16_t)~(BIT(R_D) | BIT(R_E) | BIT(R_H) | BIT(R_L));
            return true;
        }
        case Z_EXSP: {
            zs_value lo = pop_byte(s, s->sp), hi = pop_byte(s, s->sp + 1);
            /* What it gets for it is nothing yet. */
            if (s->room == s->sp) lo = hi = (zs_value){V_POISON, 0, 0, 0};
            s->room = NO_ROOM;
            if (!push_pair(c, s, x->d, where)) return false;
            s->r[pair_lo[x->d]] = lo;
            s->r[pair_hi[x->d]] = hi;
            if (lo.kind == V_DLO && hi.kind == V_DHI && lo.tag == hi.tag && lo.at == s->sp && hi.at == s->sp) s->r[pair_lo[x->d]].at = s->r[pair_hi[x->d]].at = 0;
            else if (lo.kind >= V_DLO || hi.kind >= V_DLO) s->r[pair_lo[x->d]] = s->r[pair_hi[x->d]] = (zs_value){V_NEAR, 0, 0, 0};
            s->used &= (uint16_t)~PAIR_BITS(x->d);
            return true;
        }
        case Z_ALU:
            s->pv = x->n >= A_AND && x->n <= A_OR ? 2 : 1;
            if (x->s == R_A && (x->n == A_XOR || x->n == A_SUB)) {
                put(s, R_A, V_CONST, 0);
                return true;
            }
            if (x->s == R_A && x->n == A_SBC) {
                put(s, R_A, V_ANY, 0);
                return true;
            }
            /* CP A,A only clears the carry. */
            if (x->s == R_A && x->n == A_CP) return true;
            if (!num(c, s, R_A, where)) return false;
            if (reg8(x->s) ? !num(c, s, x->s, where) : x->s != OP_IMM && !mem_access(c, s, x, x->s, false, where)) return false;
            if (x->n != A_CP) put(s, R_A, V_ANY, 0);
            return true;
        case Z_INC8:
        case Z_DEC8:
            s->pv = 1;
            if (!reg8(x->d)) return mem_access(c, s, x, x->d, false, where) && mem_access(c, s, x, x->d, true, where);
            if (framed(s->r + x->d) && c->strict) {
                const zs_value v = near_value(c, s->r + x->d);
                put(s, x->d, V_NEAR, 0);
                return v.kind == V_NEAR;
            }
            if (special(s->r + x->d)) {
                if (!c->strict && !not_number(c, s->r + x->d, where)) return false;
                put(s, x->d, V_POISON, 0);
                return true;
            }
            if (!num(c, s, x->d, where)) return false;
            put(s, x->d, V_ANY, 0);
            return true;
        case Z_INC16:
        case Z_DEC16: {
            const int step = x->op == Z_INC16 ? 1 : -1;
            if (x->d == P_SP) {
                /* PUSH AF; INC SP is the one byte A. */
                if (step < 0 && s->sp + step < c->settled) c->settled = s->sp + step;
                if (step > 0 && !(find_cell(s, s->sp) >= 0 && s->cell[find_cell(s, s->sp)].v.kind == V_FLAGS)) room_ends(c, s, s->sp + 1);
                s->sp += step;
                drop_below(s, s->sp);
                return true;
            }
            if (frame_pair(s, x->d, &at)) {
                set_frame(s, x->d, at + step);
                return true;
            }
            if (const_pair(s, x->d, &value)) {
                value = (value + (unsigned)step) & 0xffff;
                put(s, pair_lo[x->d], V_CONST, (int)(value & 0xff));
                put(s, pair_hi[x->d], V_CONST, (int)(value >> 8));
                return true;
            }
            if (moving_pair(s, x->d)) {
                set_moving(s, x->d, (uint32_t)i << 8 | 1);
                return true;
            }
            if (special(s->r + pair_lo[x->d]) || special(s->r + pair_hi[x->d])) {
                blur(c, s, x->d);
                return true;
            }
            if (!num_pair(c, s, x->d, where)) return false;
            put_pair(s, x->d, V_ANY);
            return true;
        }
        case Z_ADD16:
            if (x->s == P_SP) {
                if (const_pair(s, x->d, &value)) set_frame(s, x->d, s->sp + (int16_t)value);
                else if (special(s->r + pair_lo[x->d]) || special(s->r + pair_hi[x->d])) put_pair(s, x->d, V_POISON);
                else {
                    /* The number has the array's place in it: any byte from here on. */
                    if (!num_pair(c, s, x->d, where)) return false;
                    address_used(c, s->sp);
                    set_moving(s, x->d, (uint32_t)i << 8 | 1);
                }
                return true;
            }
            if (x->s != x->d) {
                const bool fa = frame_pair(s, x->d, &at), fb = frame_pair(s, x->s, &other), ca = const_pair(s, x->d, &value), cb = const_pair(s, x->s, &second);
                if (fa && cb) {
                    set_frame(s, x->d, at + (int16_t)second);
                    return true;
                }
                if (ca && fb) {
                    set_frame(s, x->d, other + (int16_t)value);
                    return true;
                }
                if (fa || fb) {
                    /* An element of an array in the frame: where is not followed. */
                    if (!num_pair(c, s, fa ? x->s : x->d, where)) return false;
                    if (!c->strict && (fa ? at : other) >= 0) return zs_problem(c, "a called routine takes the address of its arguments", where);
                    if (framed_pair(s, fa ? x->s : x->d)) {
                        blur(c, s, x->d);
                        return true;
                    }
                    /* A C pointer stays in its object: an address of the frame. */
                    address_used(c, fa ? at : other);
                    set_moving(s, x->d, (uint32_t)i << 8 | 1);
                    return true;
                }
                if (moving_pair(s, x->d) != moving_pair(s, x->s)) {
                    const unsigned number = moving_pair(s, x->d) ? x->s : x->d;
                    if (!special(s->r + pair_lo[number]) && !special(s->r + pair_hi[number])) {
                        if (!num_pair(c, s, number, where)) return false;
                        set_moving(s, x->d, (uint32_t)i << 8 | 1);
                        return true;
                    }
                }
            }
            if (special(s->r + pair_lo[x->d]) || special(s->r + pair_hi[x->d]) || special(s->r + pair_lo[x->s]) || special(s->r + pair_hi[x->s])) {
                if (framed_pair(s, x->d) || framed_pair(s, x->s)) {
                    for (unsigned k = 0; k < 2; k++) near_value(c, s->r + (k ? pair_hi : pair_lo)[x->s]);
                    const bool bad = (special(s->r + pair_lo[x->s]) && !framed(s->r + pair_lo[x->s])) || (special(s->r + pair_hi[x->s]) && !framed(s->r + pair_hi[x->s]));
                    blur(c, s, x->d);
                    if (bad) put_pair(s, x->d, V_POISON);
                } else put_pair(s, x->d, V_POISON);
                return true;
            }
            if (!num_pair(c, s, x->d, where) || !num_pair(c, s, x->s, where)) return false;
            put_pair(s, x->d, V_ANY);
            return true;
        case Z_ADC16:
        case Z_SBC16:
            s->pv = 1;
            if (x->s == P_SP) return zs_problem(c, "the stack pointer is used as a number", where);
            if (x->op == Z_SBC16 && x->s == P_HL) {
                put_pair(s, P_HL, V_ANY);
                return true;
            }
            if (!num_pair(c, s, P_HL, where) || !num_pair(c, s, x->s, where)) return false;
            put_pair(s, P_HL, V_ANY);
            return true;
        case Z_RLCA:
        case Z_RRCA:
        case Z_RLA:
        case Z_RRA:
        case Z_CPL:
        case Z_NEG:
            if (x->op == Z_NEG) s->pv = 1;
            if (!num(c, s, R_A, where)) return false;
            put(s, R_A, V_ANY, 0);
            return true;
        case Z_ROT:
        case Z_RES:
        case Z_SET:
            if (x->op == Z_ROT) s->pv = 2;
            if (!reg8(x->d)) return mem_access(c, s, x, x->d, false, where) && mem_access(c, s, x, x->d, true, where);
            if (!num(c, s, x->d, where)) return false;
            put(s, x->d, V_ANY, 0);
            return true;
        case Z_BIT:
            s->pv = 0;
            return reg8(x->d) ? num(c, s, x->d, where) : mem_access(c, s, x, x->d, false, where);
        case Z_JPCC: return parity_jump(c, s, x, where);
        case Z_DJNZ:
            if (!num(c, s, R_B, where)) return false;
            put(s, R_B, V_ANY, 0);
            return true;
        case Z_JPR:
            if (s->r[pair_lo[x->d]].kind != V_RETLO || s->r[pair_hi[x->d]].kind != V_RETHI) {
                /* Every byte of the function is an instruction the walk has come to, so no case of a switch is left that this
                 * may lead to: it is a call in place of a return. */
                if (!c->strict || !zs_covered(c)) return zs_problem(c, "a jump through a register", where);
                c->insns[i].op = Z_TAIL;
                c->insns[i].target = XDC_ZS_INDIRECT + where;
                return zs_step_plain(c, i, s, leaves);
            }
            *leaves = true;
            return returned(c, s, s->sp - 2, where);
        case Z_RET:
        case Z_RETCC:
            if (!parity_jump(c, s, x, where)) return false;
            if (!is_return_address(s, s->sp)) return zs_problem(c, "a return that is not to the caller", where);
            *leaves = x->op == Z_RET;
            return returned(c, s, s->sp, where);
        case Z_TAILCC: {
            /* What the call does it does where the jump goes; here nothing changes. */
            zs_state taken = *s;
            bool gone;
            if (!parity_jump(c, s, x, where)) return false;
            c->insns[i].op = Z_TAIL;
            const bool ok = zs_step(c, i, &taken, &gone);
            c->insns[i].op = Z_TAILCC;
            return ok;
        }
        case Z_CALL:
        case Z_TAIL: {
            zs_summary sum;
            const int32_t args = x->op == Z_TAIL ? s->sp + 2 : s->sp;
            if (!zs_called(c, i, &sum)) {
                c->problem = NULL;
                return false;
            }
            if (!sum.complete) return zs_problem(c, sum.problem ? sum.problem : "a callee that cannot be followed", where);
            const bool indirect = through(x);
            if (indirect && !c->strict) return zs_problem(c, "a call through a register", where);
            if (indirect && x->op == Z_CALL) {
                /* What it has pushed and does not read again may be arguments the caller takes off again. (Those a callee
                 * takes off itself it cannot have: the function's returns find the stack as it is without that.) */
                unsigned n = 0;
                for (; n < c->limit[i] && args + (int32_t)n < 0; n++) {
                    const int cell = find_cell(s, args + (int32_t)n);
                    if (cell >= 0 && hollow(&s->cell[cell].v)) break;
                }
                if (n > 20) return zs_problem(c, "a call through a register that may have arguments on the stack", where);
                sum.stack_bytes = c->sums[i].stack_bytes = n & ~1u;
            }
            if (x->op == Z_TAIL && !is_return_address(s, s->sp)) return zs_problem(c, "a jump out of the function that is no call", where);
            for (unsigned r = 0; r < R_COUNT; r++)
                if (sum.inputs >> r & 1) {
                    if (!num(c, s, r, where)) return false;
                }
            for (unsigned k = 0; k < sum.stack_bytes; k++) {
                const int cell = find_cell(s, args + (int32_t)k);
                if (cell >= 0 && framed(&s->cell[cell].v) ? !not_number(c, &s->cell[cell].v, where) : !taken_by_call(c, s, args + (int32_t)k, where)) return false;
                /* The callee may have written it: nothing to read any more. */
                if (!hold_cell(c, s, args + (int32_t)k, (zs_value){V_POISON, 0, (int16_t)k, indirect ? (uint32_t)i + 1 : 0}, where)) return false;
            }
            for (unsigned r = 0; r < R_COUNT; r++)
                if (sum.written >> r & 1) put(s, r, BIT(r) & (result_set(40) | BIT(R_F)) ? V_ANY : V_POISON, 0); /* No result is ever anywhere else. */
            s->room = NO_ROOM;
            /* What it leaves besides its result is nothing to take; with a result in DE, HL may be its high half. */
            /* The compiler keeps nothing in a register over a call: what was there before is no result either. */
            s->used |= (uint16_t)~(sum.written & (result_set(sum.result) | (sum.result >= 16 ? PAIR_BITS(P_HL) : 0u)));
            s->pv = 0;
            if (!sum.returns) {
                *leaves = true;
                return true;
            }
            if (x->op == Z_TAIL) {
                *leaves = true;
                return returned(c, s, s->sp + sum.pop, where);
            }
            s->sp += sum.pop;
            drop_below(s, s->sp);
            return true;
        }
        case Z_BLOCK:
            s->pv = 0;
            s->room = NO_ROOM;
            if (x->n >= 4) {
                if (!num(c, s, R_A, where) || !num_pair(c, s, P_BC, where) || !num_pair(c, s, P_HL, where)) return false;
                put_pair(s, P_BC, V_ANY);
                put_pair(s, P_HL, V_ANY);
                return true;
            }
            return block_copy(c, i, s, where);
        case Z_ENTER:
            s->sp -= 2;
            if (!push_byte(c, s, s->sp, s->r[R_IXL], where) || !push_byte(c, s, s->sp + 1, s->r[R_IXH], where)) return false;
            set_frame(s, P_IX, s->sp);
            put_pair(s, P_HL, V_POISON);
            return true;
        case Z_SWITCH:
            if (!num_pair(c, s, x->s, where)) return false;
            /* The jump's own address, and what made it, are nothing of the program. */
            put_pair(s, P_HL, V_POISON);
            put(s, pair_lo[x->s], V_POISON, 0);
            s->used |= (uint16_t)(BIT(R_H) | BIT(R_L) | BIT(pair_lo[x->s]));
            return true;
        default: return zs_problem(c, "an instruction this decompiler does not describe", where);
    }
}
static bool same_value(const zs_value *a, const zs_value *b)
{
    if (a->kind != b->kind) return false;
    return a->kind == V_ENTRY ? a->q == b->q : a->kind == V_CONST || a->kind == V_FLO || a->kind == V_FHI || a->kind == V_ARG ? a->at == b->at : a->kind == V_DLO || a->kind == V_DHI ? a->tag == b->tag && a->at == b->at : true;
}
/* A value that stops being what it was where two paths meet. */
static void forget(zs_code *c, const zs_value *v)
{
    if (v->kind == V_ARG) count_arg(c, v->at);
    if (v->kind == V_ENTRY && (BIT(v->q) & ARG_REGS)) c->inputs |= (uint16_t)BIT(v->q);
}
/* What the caller left in a register that carries no argument: no value of
 * the function, so where it meets one the result is neither. */
static bool hollow(const zs_value *v)
{
    return (special(v) && !framed(v)) || (v->kind == V_ENTRY && !(BIT(v->q) & ARG_REGS));
}
static bool zs_merge(zs_code *c, uint32_t target, const zs_state *s, bool *changed)
{
    const size_t j = zs_index(c, target);
    if (j == SIZE_MAX) return zs_problem(c, "a branch leaves the function", target);
    zs_state *t = c->states + j;
    if (!t->reached) {
        *t = *s;
        t->reached = true;
        *changed = true;
        return true;
    }
    if (t->sp != s->sp) return zs_problem(c, "paths that leave the stack differently", target);
    for (unsigned p = 0; p <= P_IY; p++) {
        /* Two places of the frame: an address of it either way. */
        int32_t a, b;
        const bool here = frame_pair(t, p, &a), there = frame_pair(s, p, &b);
        const uint32_t tag = (uint32_t)j << 8 | 16 | p;
        if (p == P_AF || !(here || moving_pair(t, p)) || !(there || moving_pair(s, p)) || (here && there && a == b) || (!here && t->r[pair_lo[p]].tag == tag) ||
            (!here && !there && t->r[pair_lo[p]].tag == s->r[pair_lo[p]].tag))
            continue;
        if (here) address_used(c, a);
        if (there) address_used(c, b);
        const uint16_t used = t->used;
        set_moving(t, p, tag);
        t->used = used;
        *changed = true;
    }
    for (unsigned r = 0; r < R_COUNT; r++) {
        if (same_value(t->r + r, s->r + r)) continue;
        if (t->r[r].kind == V_DLO || t->r[r].kind == V_DHI) {
            const unsigned p = r / 2;
            int32_t at;
            if (r != R_A && r != R_F && t->r[r].tag == ((uint32_t)j << 8 | 16 | p) && (moving_pair(s, p) || frame_pair(s, p, &at)) && moving_pair(t, p)) {
                if (frame_pair(s, p, &at)) address_used(c, at);
                continue;
            }
        }
        forget(c, t->r + r);
        forget(c, s->r + r);
        if (!c->strict && (!not_number(c, t->r + r, target) || !not_number(c, s->r + r, target))) return false;
        const uint8_t kind = hollow(t->r + r) || hollow(s->r + r) ? V_POISON : framed(t->r + r) || framed(s->r + r) ? V_NEAR : V_ANY;
        near_value(c, t->r + r);
        near_value(c, s->r + r);
        const zs_value *taken = t->r[r].kind == V_POISON && t->r[r].tag ? t->r + r : s->r + r;
        if (t->r[r].kind != kind) t->r[r] = kind == V_POISON && taken->kind == V_POISON ? *taken : (zs_value){kind, 0, 0, 0}, *changed = true;
    }
    if (t->pv != s->pv && t->pv) t->pv = 0, *changed = true;
    if (s->used & ~t->used) t->used |= s->used, *changed = true;
    if (t->exchanged_inputs && !s->exchanged_inputs) t->exchanged_inputs = false, *changed = true;
    if (t->unsure < s->unsure) t->unsure = s->unsure, *changed = true;
    if (t->room != s->room && t->room != NO_ROOM) t->room = NO_ROOM, *changed = true;
    if (t->flags_of != s->flags_of && t->flags_of) t->flags_of = 0, *changed = true;
    if (s->left & ~t->left) t->left |= s->left, *changed = true;
    /* A byte that is a number on both paths is one; one kept otherwise on one
     * path only, or kept differently, is nothing to read. */
    for (unsigned k = 0; k < t->held;) {
        const int m = find_cell(s, t->cell[k].at);
        if (m >= 0 && same_value(&t->cell[k].v, &s->cell[m].v)) {
            k++;
            continue;
        }
        if (!hollow(&t->cell[k].v) && (m < 0 || !hollow(&s->cell[m].v)) && (framed(&t->cell[k].v) || (m >= 0 && framed(&s->cell[m].v)))) {
            near_value(c, &t->cell[k].v);
            if (m >= 0) near_value(c, &s->cell[m].v);
            forget(c, &t->cell[k].v);
            if (m >= 0) forget(c, &s->cell[m].v);
            if (t->cell[k].v.kind != V_NEAR) t->cell[k].v = (zs_value){V_NEAR, 0, 0, 0}, *changed = true;
            k++;
            continue;
        }
        if (!hollow(&t->cell[k].v) && (m < 0 || !hollow(&s->cell[m].v))) {
            forget(c, &t->cell[k].v);
            if (m >= 0) forget(c, &s->cell[m].v);
            t->cell[k] = t->cell[--t->held];
            *changed = true;
            continue;
        }
        if (t->cell[k].v.kind != V_POISON) t->cell[k].v = m >= 0 && s->cell[m].v.kind == V_POISON ? s->cell[m].v : (zs_value){V_POISON, 0, 0}, *changed = true;
        k++;
    }
    for (unsigned k = 0; k < s->held; k++)
        if (find_cell(t, s->cell[k].at) < 0) {
            if (framed(&s->cell[k].v)) {
                near_value(c, &s->cell[k].v);
                if (s->cell[k].at < t->sp) continue;
                if (!hold_cell(c, t, s->cell[k].at, (zs_value){V_NEAR, 0, 0, 0}, target)) return false;
                *changed = true;
                continue;
            }
            if (!hollow(&s->cell[k].v)) {
                forget(c, &s->cell[k].v);
                continue;
            }
            if (s->cell[k].at < t->sp) continue;
            if (!hold_cell(c, t, s->cell[k].at, s->cell[k].v.kind == V_POISON ? s->cell[k].v : (zs_value){V_POISON, 0, 0, 0}, target)) return false;
            *changed = true;
        }
    return true;
}
static bool zs_states_once(zs_code *c)
{
    zs_state first;
    memset(&first, 0, sizeof(first));
    first.reached = true;
    for (unsigned r = 0; r < R_COUNT; r++) first.r[r] = (zs_value){V_ENTRY, (uint8_t)r, 0};
    first.r[R_F] = (zs_value){V_FLAGS, 0, 0};
    first.room = NO_ROOM;
    first.held = 2;
    first.cell[0].at = 0, first.cell[0].v = (zs_value){V_RETLO, 0, 0};
    first.cell[1].at = 1, first.cell[1].v = (zs_value){V_RETHI, 0, 0};
    c->states[0] = first;
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < c->count; i++) {
            if (!c->states[i].reached) continue;
            zs_state s = c->states[i];
            const zs_insn *x = c->insns + i;
            bool leaves;
            uint32_t next[2];
            if (!zs_step(c, i, &s, &leaves)) return false;
            if (leaves) continue;
            if (x->op == Z_SWITCH) {
                for (unsigned k = 0; k < x->k; k++)
                    if (!zs_merge(c, case_target(c, x, k), &s, &changed)) return false;
                continue;
            }
            const unsigned n = zs_next(c, i, next);
            for (unsigned k = 0; k < n; k++)
                if (!zs_merge(c, next[k], &s, &changed)) return false;
        }
    }
    return true;
}
/* Again, as long as what a call through a register may have taken for an argument is read after it. */
static bool zs_states(zs_code *c)
{
    for (unsigned round = 0;; round++) {
        c->shorter = false;
        if (zs_states_once(c)) return true;
        if (!c->shorter || round == 64) return false;
        c->problem = NULL;
        c->inputs = c->written = 0;
        c->stack_in = 0;
        c->returns = c->pop_known = false;
        memset(c->states, 0, c->count * sizeof(*c->states));
    }
}
/* The registers an instruction reads and writes, for what is read later. */
static void zs_rw(zs_code *c, size_t i, uint16_t *reads, uint16_t *writes)
{
    const zs_insn *x = c->insns + i;
#define OPERAND_READS(o) (reg8(o) ? BIT(o) : operand_pair(o) == P_SP ? 0u : PAIR_BITS(operand_pair(o)))
    unsigned r = 0, w = 0;
    switch (x->op) {
        case Z_IN: r = x->n ? PAIR_BITS(P_BC) : 0, w = BIT(x->d); break;
        case Z_OUT: r = (x->n ? PAIR_BITS(P_BC) : 0) | BIT(x->d); break;
        case Z_LDAI: w = BIT(R_A); break;
        case Z_LD8:
            if (x->s != OP_IMM) r |= OPERAND_READS(x->s);
            if (reg8(x->d)) w |= BIT(x->d);
            else r |= OPERAND_READS(x->d);
            break;
        case Z_LD16I:
        case Z_LD16M:
        case Z_POP: w = x->d == P_SP ? 0 : PAIR_BITS(x->d); break;
        case Z_ST16M:
        case Z_PUSH:
        case Z_JPR: r = PAIR_BITS(x->d) & ~BIT(R_F); break;
        case Z_LDSP: r = PAIR_BITS(x->s); break;
        case Z_EXDEHL: r = w = BIT(R_D) | BIT(R_E) | BIT(R_H) | BIT(R_L); break;
        case Z_EXSP: r = w = PAIR_BITS(x->d); break;
        case Z_ALU:
            if (x->s == R_A && (x->n == A_XOR || x->n == A_SUB || x->n == A_SBC)) w = BIT(R_A);
            else if (x->s == R_A && x->n == A_CP) break;
            else {
                r = BIT(R_A) | (x->s == OP_IMM ? 0u : OPERAND_READS(x->s));
                if (x->n != A_CP) w = BIT(R_A);
            }
            break;
        case Z_INC8: case Z_DEC8: case Z_ROT: case Z_RES: case Z_SET:
            r = OPERAND_READS(x->d);
            if (reg8(x->d)) w = BIT(x->d);
            break;
        case Z_BIT: r = OPERAND_READS(x->d); break;
        case Z_INC16: case Z_DEC16:
            if (x->d != P_SP) r = w = PAIR_BITS(x->d);
            break;
        case Z_ADD16: case Z_ADC16: case Z_SBC16:
            r = PAIR_BITS(x->d) | (x->s == P_SP ? 0u : PAIR_BITS(x->s));
            if (x->op == Z_SBC16 && x->s == P_HL) r = 0;
            w = PAIR_BITS(x->d);
            break;
        case Z_RLCA: case Z_RRCA: case Z_RLA: case Z_RRA: case Z_CPL: case Z_NEG: r = w = BIT(R_A); break;
        case Z_DJNZ: r = w = BIT(R_B); break;
        case Z_BLOCK:
            r = w = PAIR_BITS(P_BC) | PAIR_BITS(P_DE) | PAIR_BITS(P_HL);
            if (x->n >= 4) r = BIT(R_A) | PAIR_BITS(P_BC) | PAIR_BITS(P_HL), w = PAIR_BITS(P_BC) | PAIR_BITS(P_HL);
            break;
        case Z_ENTER:
            r = PAIR_BITS(P_IX);
            w = PAIR_BITS(P_IX) | PAIR_BITS(P_HL);
            break;
        case Z_SWITCH:
            r = PAIR_BITS(x->s);
            w = PAIR_BITS(P_HL) | BIT(pair_lo[x->s]);
            break;
        case Z_CALL:
        case Z_TAIL:
            if (c->summed[i]) r = c->sums[i].inputs, w = c->sums[i].written;
            break;
        case Z_TAILCC:
            if (c->summed[i]) r = c->sums[i].inputs;
            break;
        default: break;
    }
#undef OPERAND_READS
    *reads = (uint16_t)r;
    *writes = (uint16_t)w;
}
/* The registers that are read after each instruction. */
static void zs_liveness(zs_code *c)
{
    const uint16_t at_exit = result_set(c->result);
    memset(c->live, 0, c->count * sizeof(*c->live));
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = c->count; i-- > 0;) {
            const zs_insn *x = c->insns + i;
            uint32_t next[2];
            uint16_t reads, writes, out = 0;
            if (!c->states[i].reached) continue;
            if (x->op == Z_RET || x->op == Z_TAIL || x->op == Z_JPR || x->op == Z_RETCC) out = at_exit;
            /* Where the jump goes, the callee's result is the function's. */
            if (x->op == Z_TAILCC && c->summed[i]) out = (uint16_t)(at_exit & ~c->sums[i].written);
            if (x->op == Z_SWITCH) {
                for (unsigned k = 0; k < x->k; k++) {
                    const size_t j = zs_index(c, case_target(c, x, k));
                    if (j != SIZE_MAX) out |= c->live[j];
                }
            } else {
                const unsigned n = zs_next(c, i, next);
                for (unsigned k = 0; k < n; k++) {
                    const size_t j = zs_index(c, next[k]);
                    if (j != SIZE_MAX) out |= c->live[j];
                }
            }
            zs_rw(c, i, &reads, &writes);
            uint16_t in = (uint16_t)((out & ~writes) | reads);
            /* An exchange reads what is read of the other after it. */
            if (x->op == Z_EXDEHL) {
                const unsigned d = out >> R_D & 1, e = out >> R_E & 1, h = out >> R_H & 1, lo = out >> R_L & 1;
                in = (uint16_t)((out & ~(PAIR_BITS(P_DE) | PAIR_BITS(P_HL))) | h << R_D | lo << R_E | d << R_H | e << R_L);
            }
            c->after[i] = out;
            if (in != c->live[i]) c->live[i] = in, changed = true;
        }
    }
}
/* What the function returns. Nothing in the code says it: the compiler leaves
 * a result of 8 bits in A, of 16 in DE and of 32 in HL:DE, and whatever it
 * worked with in the others. So the result is read off the returns, and the
 * function is refused where they do not tell.
 * A register can hold the result when every return leaves a number there (A:
 * one the body put there; DE: at some return one the body put there, at the
 * others what came in). Such a value is fresh when the body has not used it
 * since: not read, not copied on, its flags not tested, not taken off the
 * stack by POP AF.
 *   One of A and DE can hold it: that one. (A function without a result that
 *   works with A or DE reads as one with a result nobody takes.)
 *   Both can, one of them fresh: the fresh one; the other is what was worked
 *   with.
 *   Both fresh: the one the function put there itself, when the other was
 *   left by a routine it called.
 * Else the function returns both, and the line before it says that nothing
 * tells which is the result: DE (or HL:DE) below, A from bit 32 up.
 * HL is the high half when some return leaves there what the body computed
 * and has not used, and every other what came in HL. SDCC can also move
 * the complete DE input to HL and replace DE with a constant. What came
 * in and is given back is an argument. */
static bool zs_result(zs_code *c)
{
    bool de = true, hl = true, a = true, any = false, de_new = false, hl_new = false, a_new = false, de_own = false, a_own = false, de_made = false;
    bool de_passthrough = true;
    c->result = 0;
    for (unsigned pass = 0; pass < 2; pass++) {
        for (size_t i = 0; i < c->count; i++) {
            const zs_insn *x = c->insns + i;
            if (!c->states[i].reached || (x->op != Z_RET && x->op != Z_RETCC && x->op != Z_JPR && x->op != Z_TAIL && x->op != Z_TAILCC)) continue;
            zs_state s = c->states[i];
            if ((x->op == Z_RETCC || x->op == Z_TAILCC) && s.flags_of) s.used |= (uint16_t)BIT(s.flags_of - 1);
            if (x->op == Z_TAIL || x->op == Z_TAILCC) {
                bool leaves;
                const uint8_t op = x->op;
                c->insns[i].op = Z_TAIL;
                const bool stepped = zs_step(c, i, &s, &leaves);
                c->insns[i].op = op;
                if (!stepped) return false;
                if (!c->sums[i].returns) continue;
            }
            if (pass) {
                const uint16_t set = result_set(c->result);
                for (unsigned n = 0; n < R_COUNT; n++)
                    if ((set >> n & 1) && s.r[n].kind == V_ENTRY) c->inputs |= (uint16_t)BIT(s.r[n].q);
                continue;
            }
            any = true;
#define OWN(n) (s.r[n].kind == V_ENTRY && s.r[n].q == (n))
#define MADE(n) (!special(s.r + (n)) && !OWN(n))
#define NEW(n) (MADE(n) && !(s.used >> (n) & 1))
#define COMPUTED(n) (!special(s.r + (n)) && s.r[n].kind != V_ENTRY && !(s.used >> (n) & 1))
            de = de && !special(s.r + R_D) && !special(s.r + R_E);
            de_new = de_new || NEW(R_D) || NEW(R_E);
            de_made = de_made || MADE(R_D) || MADE(R_E);
            de_own = de_own || (NEW(R_D) && !(s.left >> R_D & 1)) || (NEW(R_E) && !(s.left >> R_E & 1));
            a_own = a_own || (NEW(R_A) && !(s.left >> R_A & 1));
            /* A 16-bit return often ends with EX DE,HL. Only take the
             * exchanged input as a high half when both bytes of DE are
             * replaced with a fresh constant after the exchange. */
            const bool shifted = s.exchanged_inputs && s.r[R_H].kind == V_ENTRY && s.r[R_H].q == R_D
                && s.r[R_L].kind == V_ENTRY && s.r[R_L].q == R_E
                && s.r[R_D].kind == V_CONST && s.r[R_E].kind == V_CONST
                && !(s.used & result_set(32));
            hl = hl && (shifted || (!special(s.r + R_H) && !special(s.r + R_L)
                && (s.r[R_H].kind != V_ENTRY || OWN(R_H)) && (s.r[R_L].kind != V_ENTRY || OWN(R_L))));
            hl_new = hl_new || shifted || COMPUTED(R_H) || COMPUTED(R_L);
            /* A leaf replacing only the high word leaves the argument
             * already in the low half of the 32-bit result. */
            de_passthrough = de_passthrough && OWN(R_D) && OWN(R_E)
                && c->written == PAIR_BITS(P_HL) && COMPUTED(R_H) && COMPUTED(R_L)
                && s.r[R_H].kind == V_CONST && s.r[R_L].kind == V_CONST;
            a = a && MADE(R_A);
            a_new = a_new || NEW(R_A);
#undef OWN
#undef MADE
#undef NEW
#undef COMPUTED
        }
        if (!pass && any) {
            /* What the function put there itself counts before what a routine it called left. */
            const bool in_de = de && (de_made || de_passthrough), in_a = a;
            bool take_de = in_de, both = false;
            if (in_de && in_a) {
                if (de_new != a_new) take_de = de_new;
                else if (de_new && de_own != a_own) take_de = de_own;
                else both = c->strict;
            }
            c->result = take_de ? (hl && hl_new ? 32 : 16) : in_a ? 8 : 0;
            if (both) c->result += 8;
        }
    }
    return true;
}
static bool zs_open(zs_code *c, const xdc_zs_image *program, uint32_t start, uint32_t end, bool strict, size_t limit, zs_chain *chain, unsigned *budget)
{
    memset(c, 0, sizeof(*c));
    c->program = program;
    c->start = start;
    c->end = end;
    c->floor = strict ? start : 0;
    c->strict = strict;
    c->chain = chain;
    c->budget = budget;
    c->settled = c->lowest = 0;
    c->highest = INT32_MIN;
    if (!zs_walk(c, limit) || !zs_states(c)) return false;
    if (strict && c->escapes) {
        /* A number carries an address of the frame: whoever has it may write what is there, from the lowest byte that is room of
         * the function's own up. What is pushed below that and taken off again has no address; if one of those is named, all is memory. */
        if (c->highest >= 0) return zs_problem(c, "the address of an argument is used as a number", c->start);
        int32_t bottom = 0;
        for (size_t i = 0; i < c->count; i++)
            if (c->states[i].reached && c->states[i].sp < bottom) bottom = c->states[i].sp;
        c->bottom = c->lowest < c->settled ? bottom - 2 : c->settled;
        c->memory = true;
        c->inputs = c->written = 0;
        c->stack_in = 0;
        c->returns = c->pop_known = false;
        memset(c->states, 0, c->count * sizeof(*c->states));
        if (!zs_states(c)) return false;
        if (c->highest >= 0) return zs_problem(c, "the address of an argument is used as a number", c->start);
    }
    if (!zs_result(c)) return false;
    zs_liveness(c);
    /* A read whose value nothing uses asks for no argument. */
    if (c->count) c->inputs &= c->live[0];
    return true;
}
static uint32_t program_end(const xdc_zs_image *p)
{
    return (uint32_t)(p->address - XDC_ZS_MEMORY + p->size);
}
/* What the body at target takes and leaves. False only when memory ran out. */
static bool zs_summarize(const xdc_zs_image *program, uint32_t target, zs_chain *up, unsigned *budget, zs_summary *out)
{
    memset(out, 0, sizeof(*out));
    for (zs_chain *e = up; e; e = e->up)
        if (e->target == target) {
            e->cyclic = true;
            *out = e->provisional;
            return true;
        }
    zs_chain link = {up, target, {true, false, 0, 0, 0, 0, 0, NULL}, false, up ? up->depth + 1 : 0};
    if (link.depth > 12) {
        out->problem = "its calls go too deep to follow";
        return true;
    }
    for (unsigned round = 0; round < 8; round++) {
        zs_code c;
        if (!*budget) {
            out->problem = "its calls go too deep to follow";
            return true;
        }
        --*budget;
        link.cyclic = false;
        const bool ok = zs_open(&c, program, target, program_end(program), false, 20000, &link, budget);
        if (!ok && !c.problem) {
            zs_free(&c);
            return false;
        }
        zs_summary now = {ok, c.returns, c.inputs, c.written, c.stack_in, c.result, c.pop, ok ? NULL : c.problem};
        /* The caller receives the entire returned word, including a
         * low half passed through from the argument. */
        if (ok && c.result == 32 && c.written == PAIR_BITS(P_HL)) now.written |= (uint16_t)PAIR_BITS(P_DE);
        zs_free(&c);
        const zs_summary *was = &link.provisional;
        const bool same = now.complete == was->complete && now.returns == was->returns && now.inputs == was->inputs && now.written == was->written && now.stack_bytes == was->stack_bytes &&
                          now.result == was->result && now.pop == was->pop;
        link.provisional = now;
        if (!now.complete || !link.cyclic || same) break;
    }
    *out = link.provisional;
    return true;
}

/* ---- what the body says of itself ------------------------------------------ */
static bool body_extent(const xdc_zs_image *body, uint32_t *start, uint32_t *end)
{
    if (!body || !body->code || !body->size || body->address < XDC_ZS_MEMORY || body->address - XDC_ZS_MEMORY > 0xffff || body->size > 0x10000 - (size_t)(body->address - XDC_ZS_MEMORY)) return false;
    *start = (uint32_t)(body->address - XDC_ZS_MEMORY);
    *end = *start + (uint32_t)body->size;
    return true;
}
uint64_t xdc_zs_preserved(void)
{
    return UINT64_C(0x20); /* IX */
}
const char *const xdc_zs_register_names[16] = {"DE", "BC", "HL", "A", "SP", "IX", "IY", "r7", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"};
/* The parameters: A, HL and DE where the body reads them, then the cells of the stack. */
static void zs_signature(const zs_code *c, xdc_zs_signature *out)
{
    memset(out, 0, sizeof(*out));
    if (c->inputs & BIT(R_A)) out->where[out->count++] = XDC_ZS_IN_A;
    if (c->inputs & PAIR_BITS(P_HL)) out->where[out->count++] = XDC_ZS_IN_HL;
    if (c->inputs & PAIR_BITS(P_DE)) out->where[out->count++] = XDC_ZS_IN_DE;
    for (unsigned k = 0; k < (c->stack_in + 1) / 2 && out->count < 16; k++) out->where[out->count++] = XDC_ZS_IN_STACK;
    out->result = c->returns ? c->result : 0;
    out->complete = true;
}
static const char *zs_fits(const zs_code *c)
{
    if (c->inputs & ~ARG_REGS) return "the body reads a register that holds no argument";
    if (c->stack_in > 26) return "more arguments on the stack than this follows";
    return NULL;
}
bool xdc_zs_own_scan(const xdc_zs_image *program, const xdc_zs_image *body, xdc_x86_callee_contract *own, xdc_zs_signature *signature)
{
    zs_code c;
    uint32_t start, end;
    unsigned budget = 4000;
    xdc_zs_signature mine;
    memset(own, 0, sizeof(*own));
    if (signature) memset(signature, 0, sizeof(*signature));
    if (!body_extent(body, &start, &end)) return true;
    const bool ok = zs_open(&c, program, start, end, true, 100000, NULL, &budget) && !zs_fits(&c);
    if (!ok && !c.problem && !c.insns) {
        zs_free(&c);
        return false;
    }
    own->complete = ok;
    own->path_lost = !ok;
    if (ok) {
        zs_signature(&c, &mine);
        own->stack_slots = mine.count;
        for (unsigned j = 0; j < own->stack_slots; j++) own->stack_bits[j] = 16;
        own->integer_slots = (1u << own->stack_slots) - 1;
        own->returns = c.returns;
        own->result_bits = !mine.result ? 0 : mine.result > 16 ? 64 : 32;
        own->stack_pop_known = true;
        own->gpr_written = 0x4f;
        if (signature) *signature = mine;
    }
    zs_free(&c);
    return true;
}
static bool zs_collect(zs_code *c, xdc_zs_call *calls, size_t capacity, size_t *count, const char **problem)
{
    static const uint8_t pairs[] = {P_HL, P_DE, P_BC, P_IY}, places[] = {XDC_ZS_IN_HL, XDC_ZS_IN_DE, XDC_ZS_IN_BC, XDC_ZS_IN_IY};
    *count = 0;
    for (size_t i = 0; i < c->count; i++) {
        const zs_insn *x = c->insns + i;
        if (!c->states[i].reached || (x->op != Z_CALL && x->op != Z_TAIL && x->op != Z_TAILCC) || !c->summed[i]) continue;
        const zs_summary *s = c->sums + i;
        const uint64_t target = (uint64_t)XDC_ZS_MEMORY + x->target;
        const uint16_t taken = (uint16_t)((x->op == Z_TAILCC ? result_set(c->result) : c->after[i]) & s->written);
        /* What a callee leaves anywhere else is no result C has a place for. (IY may be pushed to make room for a pair: the
         * lifter has nothing in it, and who computes with that is refused there.) */
        const bool indirect = x->target >= XDC_ZS_INDIRECT;
        if (taken & ~(PAIR_BITS(P_IY) | BIT(R_A) | PAIR_BITS(P_DE) | PAIR_BITS(P_HL))) {
            *problem = "a value is taken from a register a called routine leaves it in";
            return false;
        }
        const unsigned bits = (taken & BIT(R_A)) && (taken & (PAIR_BITS(P_DE) | PAIR_BITS(P_HL))) ? 64 : taken & PAIR_BITS(P_HL) ? 32 : taken & PAIR_BITS(P_DE) ? 16 : taken & BIT(R_A) ? 8 : 0;
        if ((s->written & result_set(bits == 64 ? 40 : bits)) != result_set(bits == 64 ? 40 : bits)) {
            *problem = "a value is taken from a register a called routine leaves it in";
            return false;
        }
        xdc_zs_call *call = NULL;
        for (size_t k = 0; k < *count; k++)
            if (calls[k].target == target) call = calls + k;
        if (call) {
            /* One callee, one result: A and DE are different ones. */
            if (bits && call->result_bits && (bits == 8) != (call->result_bits == 8)) {
                if ((s->written & result_set(40)) != result_set(40)) {
                    *problem = "a called routine's result is taken from A here and from DE there";
                    return false;
                }
                call->result_bits = 64;
            }
            if (bits > call->result_bits) call->result_bits = bits;
            continue;
        }
        if (*count == capacity) {
            *problem = "direct call target count exceeds the limit";
            return false;
        }
        if ((s->inputs & PAIR_BITS(P_IX)) || s->stack_bytes > 20) {
            *problem = s->inputs & PAIR_BITS(P_IX) ? "a called routine reads the caller's frame pointer" : "a called routine takes more from the stack than this follows";
            return false;
        }
        call = calls + (*count)++;
        memset(call, 0, sizeof(*call));
        call->target = target;
        call->inputs = s->inputs;
        call->written = s->written;
        call->stack_bytes = s->stack_bytes;
        call->pop = s->pop;
        call->returns = s->returns;
        call->result_bits = bits;
        call->indirect = indirect;
        if (indirect) call->where[call->count] = x->d == P_IY ? XDC_ZS_IN_IY : XDC_ZS_IN_HL, call->bits[call->count++] = 16;
        if (s->inputs & BIT(R_A)) call->where[call->count] = XDC_ZS_IN_A, call->bits[call->count++] = 8;
        for (unsigned j = 0; j < sizeof(pairs); j++) {
            const unsigned in = s->inputs & PAIR_BITS(pairs[j]);
            if (!in || (indirect && pairs[j] == x->d)) continue;
            call->where[call->count] = places[j];
            call->bits[call->count++] = in == BIT(pair_lo[pairs[j]]) ? 8 : 16;
        }
        for (unsigned k = 0; k < s->stack_bytes; k += 2) {
            call->where[call->count] = XDC_ZS_IN_STACK;
            call->bits[call->count++] = k + 1 < s->stack_bytes ? 16 : 8;
        }
    }
    return true;
}
bool xdc_zs_calls(const xdc_zs_image *program, const xdc_zs_image *body, xdc_zs_call *calls, size_t capacity, size_t *count, const char **problem)
{
    zs_code c;
    uint32_t start, end;
    unsigned budget = 4000;
    *count = 0;
    *problem = NULL;
    if (!body_extent(body, &start, &end)) return true;
    const bool ok = zs_open(&c, program, start, end, true, 100000, NULL, &budget);
    if (!ok && !c.problem && !c.insns) {
        zs_free(&c);
        return false;
    }
    /* What cannot be followed is the lifter's to report, at its instruction. */
    const bool fine = !ok || zs_collect(&c, calls, capacity, count, problem);
    if (!ok) *count = 0;
    zs_free(&c);
    return fine;
}

/* ---- lifting -------------------------------------------------------------- */
typedef struct zs_lifter {
    const xdc_zs_input *input;
    xdc_ir_graph *g;
    xxdecompiler_result *result;
    zs_code c;
    xdc_zs_call calls[64];
    size_t call_count;
    uint32_t *blocks;
    size_t current;
    uint32_t sequence;
    xdc_ir_id stack;       /* The incoming stack pointer. */
    xdc_ir_id entry[8];    /* The registers as the function received them. */
    xdc_zs_signature signature;
    unsigned registers;    /* Parameters that came in registers. */
    uint16_t written_now;  /* Registers the instruction being lifted has written. */
    /* Values of 16 bits whose halves have been taken: put together again they are the value. */
    struct {
        xdc_ir_id whole, lo, hi;
    } splits[128];
    unsigned split_next;
    struct {
        xdc_ir_id variable, value;
    } wide[6]; /* The 16 bits of a pair's variable, as last read. */
    /* The half of a pair the instruction before wrote, when nothing else comes here. */
    size_t half_at;
    unsigned half_register;
    xdc_ir_id half_value;
    /* The graph has a block for every instruction, and a variable read at the
     * start of one is a node of that block. Where instructions follow each
     * other with nothing else coming in, the value the one before left is the
     * value: shadow has it, by variable, and the lifter reads that. */
    xdc_ir_id *shadow;
    uint32_t *basic;      /* By instruction: the first of its run. */
    uint32_t *returns;    /* By instruction: the block of a conditional return's return. */
    uint64_t origin;      /* The address of a block that is no instruction's, while it is written. */
    int32_t low, high;    /* The bytes of the frame that are variables. */
} zs_lifter;
static xdc_ir_id vread(zs_lifter *l, unsigned variable)
{
    if (variable >= l->g->variable_count) return XDC_IR_NONE;
    if (l->shadow[variable] == XDC_IR_NONE) l->shadow[variable] = xdc_ir_read(l->g, variable);
    return l->shadow[variable];
}
static bool vwrite(zs_lifter *l, unsigned variable, xdc_ir_id value)
{
    if (value == XDC_IR_NONE || variable >= l->g->variable_count || !xdc_ir_write(l->g, variable, value)) return false;
    l->shadow[variable] = value;
    return true;
}
/* A new run of instructions: nothing made before is known to be at hand. */
static void forget_run(zs_lifter *l)
{
    for (size_t v = 0; v < l->g->variable_count; v++) l->shadow[v] = XDC_IR_NONE;
    for (unsigned k = 0; k < 128; k++) l->splits[k].whole = l->splits[k].lo = l->splits[k].hi = XDC_IR_NONE;
    for (unsigned k = 0; k < 6; k++) l->wide[k].variable = l->wide[k].value = XDC_IR_NONE;
    l->half_at = SIZE_MAX;
}
static const uint8_t pair_variable[6] = {1, 0, 2, 3, 5, 6};
static xdc_ir_type i_type(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static xdc_ir_type i_memory(void)
{
    return (xdc_ir_type){0, XDC_IR_MEMORY, false, 0, false};
}
static bool i_error(zs_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint32_t where)
{
    const uint64_t address = (uint64_t)XDC_ZS_MEMORY + where;
    xdc_fail(l->result, status, (uint32_t)(address - l->input->base.address), "Z80: %s", message);
    if (l->result) {
        xxdecompiler_diagnostic_detail *detail = &l->result->detail;
        snprintf(detail->phase, sizeof(detail->phase), "z80-lifting");
        snprintf(detail->category, sizeof(detail->category), "%s", category);
        if (address >= l->input->base.address && address - l->input->base.address < l->input->base.code_size) {
            detail->has_instruction = true;
            detail->instruction_address = address;
#if USE_ARCH_Z80
            cdisasm_z80_instruction decoded;
            const size_t offset = (size_t)(address - l->input->base.address);
            if (cdisasm_z80_decode(CDISASM_Z80_CPU_Z80, 0, l->input->base.code + offset, l->input->base.code_size - offset, where, NULL, &decoded)) {
                detail->opcode_id = decoded.name_id;
                detail->has_opcode = cdisasm_z80_format(&decoded, 0, detail->opcode, sizeof(detail->opcode)) != 0;
            }
#endif
        }
    }
    return false;
}
static bool i_refuse(zs_lifter *l, const char *message)
{
    return i_error(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", message, l->c.where[l->current]);
}
static xdc_ir_origin i_origin(zs_lifter *l, unsigned operand)
{
    /* Every node of a block has the block's address. */
    if (l->origin) return (xdc_ir_origin){l->origin, l->sequence++, (uint16_t)operand};
    return (xdc_ir_origin){l->current < l->c.count ? (uint64_t)XDC_ZS_MEMORY + l->c.where[l->current] : l->input->base.address, l->sequence++, (uint16_t)operand};
}
static xdc_ir_id mk(zs_lifter *l, xdc_ir_op op, unsigned bits, const xdc_ir_id *in, size_t count, uint64_t immediate)
{
    for (size_t i = 0; i < count; i++)
        if (in[i] == XDC_IR_NONE) return XDC_IR_NONE;
    return xdc_ir_make(l->g, op, i_type(bits), in, count, immediate, i_origin(l, 0));
}
static xdc_ir_id cst(zs_lifter *l, unsigned bits, uint64_t value)
{
    return xdc_ir_constant(l->g, bits, bits >= 64 ? value : value & ((UINT64_C(1) << bits) - 1));
}
static xdc_ir_id bin(zs_lifter *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id in[] = {a, b};
    return mk(l, op, bits, in, 2, 0);
}
static xdc_ir_id resize(zs_lifter *l, xdc_ir_id value, unsigned from, unsigned to)
{
    return from == to || value == XDC_IR_NONE ? value : mk(l, from > to ? XDC_IR_TRUNC : XDC_IR_ZEXT, to, &value, 1, 0);
}
static xdc_ir_id bit(zs_lifter *l, xdc_ir_id value, unsigned at)
{
    return mk(l, XDC_IR_EXTRACT, 1, &value, 1, at);
}
static xdc_ir_id inv(zs_lifter *l, xdc_ir_id flag)
{
    return bin(l, XDC_IR_XOR, 1, flag, xdc_ir_constant(l->g, 1, 1));
}
static xdc_ir_id undefined(zs_lifter *l, unsigned bits, unsigned operand)
{
    return xdc_ir_make(l->g, XDC_IR_UNDEFINED, i_type(bits), NULL, 0, 0, i_origin(l, operand));
}
static const zs_state *state(const zs_lifter *l)
{
    return l->c.states + l->current;
}
/* The halves of a value of 16 bits, the same nodes each time. */
static xdc_ir_id half(zs_lifter *l, xdc_ir_id whole, bool high)
{
    if (whole == XDC_IR_NONE) return XDC_IR_NONE;
    unsigned k = 0;
    for (; k < 128 && l->splits[k].whole != whole; k++) {}
    if (k == 128) {
        k = l->split_next++ % 128;
        l->splits[k].whole = whole;
        l->splits[k].lo = l->splits[k].hi = XDC_IR_NONE;
    }
    xdc_ir_id *slot = high ? &l->splits[k].hi : &l->splits[k].lo;
    if (*slot != XDC_IR_NONE) return *slot;
    *slot = high ? resize(l, bin(l, XDC_IR_LSHR, 16, whole, cst(l, 8, 8)), 16, 8) : resize(l, whole, 16, 8);
    return *slot;
}
static xdc_ir_id join(zs_lifter *l, xdc_ir_id lo, xdc_ir_id hi)
{
    if (lo == XDC_IR_NONE || hi == XDC_IR_NONE) return XDC_IR_NONE;
    for (unsigned k = 0; k < 128; k++)
        if (l->splits[k].whole != XDC_IR_NONE && l->splits[k].lo == lo && l->splits[k].hi == hi) return l->splits[k].whole;
    /* Taken apart again, it is the two bytes. */
    const xdc_ir_id whole = bin(l, XDC_IR_OR, 16, bin(l, XDC_IR_SHL, 16, resize(l, hi, 8, 16), cst(l, 8, 8)), resize(l, lo, 8, 16));
    const unsigned k = l->split_next++ % 128;
    l->splits[k].whole = whole;
    l->splits[k].lo = lo;
    l->splits[k].hi = hi;
    return whole;
}
static xdc_ir_id pair_read(zs_lifter *l, unsigned p)
{
    const xdc_ir_id variable = vread(l, pair_variable[p]);
    if (variable == XDC_IR_NONE) return XDC_IR_NONE;
    if (l->wide[p].variable != variable || l->wide[p].value == XDC_IR_NONE) {
        l->wide[p].variable = variable;
        l->wide[p].value = resize(l, variable, 32, 16);
    }
    return l->wide[p].value;
}
static bool pair_write(zs_lifter *l, unsigned p, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    l->written_now |= (uint16_t)PAIR_BITS(p);
    if (l->half_at != SIZE_MAX && pair_of(l->half_register) == p) l->half_at = SIZE_MAX;
    const xdc_ir_id wide = resize(l, value, 16, 32);
    if (wide == XDC_IR_NONE || !vwrite(l, pair_variable[p], wide)) return false;
    l->wide[p].variable = wide;
    l->wide[p].value = value;
    return true;
}
static xdc_ir_id rd8(zs_lifter *l, unsigned r)
{
    if (r == R_A) return resize(l, vread(l, 3), 32, 8);
    const unsigned p = pair_of(r);
    return half(l, pair_read(l, p), r == pair_hi[p]);
}
/* The instruction that ran just before this one, when no other does: the one before it in its block. */
static size_t previous(const zs_lifter *l)
{
    if (l->current >= l->c.count || l->c.leader[l->current]) return SIZE_MAX;
    const uint32_t at = l->c.where[l->current];
    for (unsigned back = 1; back <= 4 && back <= at - l->c.start; back++) {
        const size_t j = zs_index(&l->c, at - back);
        if (j == SIZE_MAX) continue;
        return l->c.insns[j].length == back && l->basic[j] == l->basic[l->current] ? j : SIZE_MAX;
    }
    return SIZE_MAX;
}
/* The half the instruction before wrote, still what the pair holds. */
static bool half_before(const zs_lifter *l, unsigned r)
{
    return l->half_at != SIZE_MAX && l->half_register == r && previous(l) == l->half_at;
}
static bool wr8(zs_lifter *l, unsigned r, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    if (r == R_A) {
        l->written_now |= BIT(R_A);
        return vwrite(l, 3, resize(l, value, 8, 32));
    }
    const unsigned p = pair_of(r), other = r == pair_hi[p] ? pair_lo[p] : pair_hi[p];
    const bool high = r == pair_hi[p];
    const zs_value *v = l->current < l->c.count ? &state(l)->r[other] : NULL;
    xdc_ir_id whole;
    /* Nothing reads the other half before it is written again. */
    const bool dead = v && l->c.after && p != P_IX && !(l->c.after[l->current] >> other & 1);
    if (v && !(l->written_now >> other & 1) && (dead || v->kind == V_POISON || (v->kind == V_ENTRY && v->q == other && !(l->c.inputs >> other & 1) && p != P_IX))) {
        /* The other half holds nothing, or nothing yet: what the caller left in a register
         * that is no argument. The walk has seen nobody read it as a number (it refuses that). */
        whole = high ? bin(l, XDC_IR_SHL, 16, resize(l, value, 8, 16), cst(l, 8, 8)) : resize(l, value, 8, 16);
    } else if ((l->written_now >> other & 1) && l->half_at == l->current && l->half_register == other) {
        whole = high ? join(l, l->half_value, value) : join(l, value, l->half_value);
    } else if (!(l->written_now >> other & 1) && half_before(l, other)) {
        whole = high ? join(l, l->half_value, value) : join(l, value, l->half_value);
    } else {
        xdc_ir_id in[] = {pair_read(l, p), value};
        whole = mk(l, high ? XDC_IR_BYTE_JOIN : XDC_IR_INSERT, 16, in, 2, 0);
    }
    const uint16_t written = l->written_now;
    if (!pair_write(l, p, whole)) return false;
    l->written_now = (uint16_t)(written | BIT(r));
    l->half_at = l->current;
    l->half_register = r;
    l->half_value = value;
    return true;
}
/* A register that holds a part of the frame's address, of the return address
 * or the flags: the walk has refused every use of it as a number, so any
 * value will do. */
static bool undefine(zs_lifter *l, unsigned r)
{
    return wr8(l, r, cst(l, 8, 0));
}
/* A register whose value is lost: a read of it is refused later. */
static bool lose(zs_lifter *l, unsigned r)
{
    return wr8(l, r, undefined(l, 8, r));
}
static bool lose_pair(zs_lifter *l, unsigned p)
{
    return pair_write(l, p, undefined(l, 16, pair_lo[p]));
}
static bool undefine_pair(zs_lifter *l, unsigned p)
{
    return pair_write(l, p, cst(l, 16, 0));
}
/* What the walk made of the register after this instruction, where that is no number. */
static bool settle(zs_lifter *l, const zs_state *after, unsigned r)
{
    const zs_value *v = after->r + r;
    if (v->kind == V_POISON) return lose(l, r);
    if (l->c.memory && framed(v)) return true;
    if (special(v)) return undefine(l, r);
    return true;
}
/* In a frame that is memory a half of an address is a byte like any other, and its register or cell has it. */
static bool is_number(const zs_lifter *l, const zs_value *v)
{
    return !special(v) || (l->c.memory && framed(v));
}
/* A pair's variable holds all 32 bits of an address of the frame, whose low 16 are the pair's number. */
static bool address_write(zs_lifter *l, unsigned p, xdc_ir_id address)
{
    l->written_now |= (uint16_t)PAIR_BITS(p);
    if (l->half_at != SIZE_MAX && pair_of(l->half_register) == p) l->half_at = SIZE_MAX;
    return address != XDC_IR_NONE && vwrite(l, pair_variable[p], address);
}
static xdc_ir_id at_stack(zs_lifter *l, int32_t at)
{
    return at ? bin(l, XDC_IR_ADD, 32, l->stack, cst(l, 32, (uint32_t)at)) : l->stack;
}
static bool frame_variable(zs_lifter *l, int32_t at, unsigned *variable)
{
    *variable = XDC_IR_NONE;
    if (at < l->low || at >= l->high) return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", "a frame larger than this follows", l->c.where[l->current]);
    *variable = (unsigned)(XDC_ZS_FRAME0 + at - l->low);
    return true;
}
static xdc_ir_id load(zs_lifter *l, xdc_ir_id address, unsigned bits);
static bool store(zs_lifter *l, xdc_ir_id address, xdc_ir_id value);
static bool in_memory(const zs_lifter *l, int32_t at)
{
    return l->c.memory && at >= l->c.bottom && at < 0;
}
static xdc_ir_id frame_get(zs_lifter *l, int32_t at)
{
    unsigned variable;
    if (in_memory(l, at)) return load(l, at_stack(l, at), 8);
    return frame_variable(l, at, &variable) ? vread(l, variable) : XDC_IR_NONE;
}
static bool frame_put(zs_lifter *l, int32_t at, xdc_ir_id value)
{
    unsigned variable;
    if (in_memory(l, at)) return store(l, at_stack(l, at), value);
    return value != XDC_IR_NONE && frame_variable(l, at, &variable) && vwrite(l, variable, value);
}
static xdc_ir_id memory_address(zs_lifter *l, xdc_ir_id address16)
{
    return bin(l, XDC_IR_ADD, 32, cst(l, 32, XDC_ZS_MEMORY), resize(l, address16, 16, 32));
}
static xdc_ir_id load(zs_lifter *l, xdc_ir_id address, unsigned bits)
{
    xdc_ir_id in[] = {vread(l, XDC_X64_MEMORY), address};
    const xdc_ir_id id = mk(l, XDC_IR_LOAD, bits, in, 2, 0);
    if (id != XDC_IR_NONE) l->g->nodes[id].effects = XDC_IR_EFFECT_READ;
    return id;
}
static bool store(zs_lifter *l, xdc_ir_id address, xdc_ir_id value)
{
    xdc_ir_id in[] = {vread(l, XDC_X64_MEMORY), address, value};
    if (address == XDC_IR_NONE || value == XDC_IR_NONE) return false;
    const xdc_ir_id id = xdc_ir_make(l->g, XDC_IR_STORE, i_memory(), in, 3, 0, i_origin(l, 0));
    if (id == XDC_IR_NONE) return false;
    l->g->nodes[id].effects = XDC_IR_EFFECT_WRITE;
    return vwrite(l, XDC_X64_MEMORY, id);
}
/* Memory and the I/O bus are distinct. SDCC's immediate __sfr operands
 * name the low port byte, while its (C) form uses the entire BC pair. */
static xdc_ir_id zs_io_read(zs_lifter *l, xdc_ir_id address)
{
    const xdc_ir_id id = load(l, address, 8);
    if (id != XDC_IR_NONE) l->g->nodes[id].effects |= XDC_IR_EFFECT_VOLATILE;
    return id;
}
static bool zs_io_write(zs_lifter *l, xdc_ir_id address, xdc_ir_id value)
{
    if (!store(l, address, value)) return false;
    l->g->nodes[vread(l, XDC_X64_MEMORY)].effects |= XDC_IR_EFFECT_VOLATILE;
    return true;
}
/* The variable that has the address whose halves a PUSH put at `at`. */
static xdc_ir_id held_get(zs_lifter *l, int32_t at)
{
    unsigned variable;
    return frame_variable(l, at, &variable) ? vread(l, variable + (unsigned)(l->high - l->low)) : XDC_IR_NONE;
}
/* The program's address a memory operand names: not a known one of the frame. */
static xdc_ir_id operand_address(zs_lifter *l, const zs_insn *x, unsigned operand)
{
    if (operand == OP_MNN) return cst(l, 32, XDC_ZS_MEMORY + x->imm);
    if (moving_pair(state(l), operand_pair(operand))) {
        const xdc_ir_id address = vread(l, pair_variable[operand_pair(operand)]);
        return (operand == OP_MIX || operand == OP_MIY) && x->disp ? bin(l, XDC_IR_ADD, 32, address, cst(l, 32, (uint32_t)(int32_t)x->disp)) : address;
    }
    xdc_ir_id base = pair_read(l, operand_pair(operand));
    if ((operand == OP_MIX || operand == OP_MIY) && x->disp) base = bin(l, XDC_IR_ADD, 16, base, cst(l, 16, (uint16_t)(int16_t)x->disp));
    return memory_address(l, base);
}
static xdc_ir_id operand_read(zs_lifter *l, const zs_insn *x, unsigned operand)
{
    int32_t at;
    if (operand == OP_IMM) return cst(l, 8, x->imm);
    if (reg8(operand)) return rd8(l, operand);
    if (operand != OP_MNN && operand_frame(state(l), x, operand, &at)) return frame_get(l, at);
    return load(l, operand_address(l, x, operand), 8);
}
static bool operand_write(zs_lifter *l, const zs_insn *x, unsigned operand, xdc_ir_id value)
{
    int32_t at;
    if (reg8(operand)) return wr8(l, operand, value);
    if (operand != OP_MNN && operand_frame(state(l), x, operand, &at)) return frame_put(l, at, value);
    return store(l, operand_address(l, x, operand), value);
}
static bool flags_unknown(zs_lifter *l)
{
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_OF; i++)
        if (!vwrite(l, i, undefined(l, 1, i))) return false;
    return true;
}
static bool flags_zs(zs_lifter *l, xdc_ir_id value, unsigned bits)
{
    return value != XDC_IR_NONE && vwrite(l, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, value, cst(l, bits, 0))) && vwrite(l, XDC_X64_SF, bit(l, value, bits - 1));
}
/* P/V after an instruction that makes it the parity: no jump on it gets here. */
static bool parity(zs_lifter *l)
{
    return vwrite(l, XDC_X64_OF, undefined(l, 1, XDC_X64_OF));
}
/* a + b or a - b, with the carry in where carry is set; all of C, Z, S and the overflow. */
static xdc_ir_id arithmetic(zs_lifter *l, xdc_ir_id a, xdc_ir_id b, unsigned bits, bool subtract, bool carry)
{
    const xdc_ir_op op = subtract ? XDC_IR_SUB : XDC_IR_ADD, carry_op = subtract ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, over_op = subtract ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW;
    xdc_ir_id result = bin(l, op, bits, a, b), out = bin(l, carry_op, 1, a, b), over = bin(l, over_op, 1, a, b);
    if (carry) {
        const xdc_ir_id in = resize(l, vread(l, XDC_X64_CF), 1, bits), first = result;
        result = bin(l, op, bits, first, in);
        out = bin(l, XDC_IR_OR, 1, out, bin(l, carry_op, 1, first, in));
        over = bin(l, XDC_IR_XOR, 1, over, bin(l, over_op, 1, first, in));
    }
    if (result == XDC_IR_NONE || out == XDC_IR_NONE || over == XDC_IR_NONE) return XDC_IR_NONE;
    if (!vwrite(l, XDC_X64_CF, out) || !vwrite(l, XDC_X64_OF, over) || !flags_zs(l, result, bits)) return XDC_IR_NONE;
    return result;
}
static uint32_t block_at(zs_lifter *l, uint32_t target)
{
    const size_t i = zs_index(&l->c, target);
    return i == SIZE_MAX ? XDC_IR_NONE : l->blocks[i];
}
static xdc_ir_id condition(zs_lifter *l, unsigned cc)
{
    static const uint8_t variable[4] = {XDC_X64_ZF, XDC_X64_CF, XDC_X64_OF, XDC_X64_SF};
    const xdc_ir_id flag = vread(l, variable[cc / 2]);
    return cc & 1 ? flag : inv(l, flag);
}
/* A byte of the stack as a POP or a call takes it. */
static xdc_ir_id stack_byte(zs_lifter *l, int32_t at, bool *number)
{
    const zs_state *s = state(l);
    const int k = find_cell(s, at);
    *number = true;
    if (k >= 0) {
        const zs_value *v = &s->cell[k].v;
        if (v->kind == V_ENTRY) {
            if (v->q == R_A) return resize(l, l->entry[3], 32, 8);
            const unsigned p = pair_of(v->q);
            return half(l, resize(l, l->entry[pair_variable[p]], 32, 16), v->q == pair_hi[p]);
        }
        if (l->c.memory && framed(v)) return frame_get(l, at);
        *number = false;
        return v->kind == V_POISON ? undefined(l, 8, 0) : cst(l, 8, 0);
    }
    if (at >= 2 + 2 * (int32_t)((l->c.stack_in + 1) / 2)) return undefined(l, 8, 0);
    return frame_get(l, at);
}
/* The address of the frame a PUSH put at `at`, whole. */
static bool held_address(zs_lifter *l, int32_t at, xdc_ir_id *address)
{
    const zs_state *s = state(l);
    const int lo = find_cell(s, at), hi = find_cell(s, at + 1);
    if (!l->c.memory || lo < 0 || hi < 0) return false;
    const zs_value *a = &s->cell[lo].v, *b = &s->cell[hi].v;
    if (a->kind == V_FLO && b->kind == V_FHI && a->at == b->at) *address = at_stack(l, a->at);
    else if (a->kind == V_DLO && b->kind == V_DHI && a->tag == b->tag && a->at == at && b->at == at) *address = held_get(l, at);
    else return false;
    return *address != XDC_IR_NONE;
}
/* The value the function returns, from the registers as they are now. */
static bool lift_return(zs_lifter *l)
{
    const xdc_ir_type type = l->input->base.return_type;
    xdc_ir_id value = XDC_IR_NONE;
    /* The shared code looks for a result where DE is: a result in A is put there, DE being nothing the caller reads. */
    if (l->c.result == 8 && !vwrite(l, 0, resize(l, rd8(l, R_A), 8, 32))) return false;
    if (type.bits) {
        if (type.kind == XDC_IR_FLOAT || (type.bits != 32 && type.bits != 64) || !l->c.result || (l->c.result > 16) != (type.bits == 64))
            return i_error(l, XXDECOMPILER_UNSUPPORTED, "signature", "the result is not what the body leaves in A, DE or HL:DE", l->c.where[l->current]);
        if (l->c.result == 24 || l->c.result == 40) {
            value = resize(l, pair_read(l, P_DE), 16, 64);
            if (l->c.result == 40) value = bin(l, XDC_IR_OR, 64, value, bin(l, XDC_IR_SHL, 64, resize(l, pair_read(l, P_HL), 16, 64), cst(l, 8, 16)));
            value = bin(l, XDC_IR_OR, 64, value, bin(l, XDC_IR_SHL, 64, resize(l, rd8(l, R_A), 8, 64), cst(l, 8, 32)));
        } else if (l->c.result == 32) {
            const xdc_ir_id high = bin(l, XDC_IR_SHL, 32, resize(l, pair_read(l, P_HL), 16, 32), cst(l, 8, 16));
            value = resize(l, bin(l, XDC_IR_OR, 32, high, resize(l, pair_read(l, P_DE), 16, 32)), 32, 64);
        } else if (l->c.result == 16) value = resize(l, pair_read(l, P_DE), 16, 32);
        else value = vread(l, 0);
        if (value == XDC_IR_NONE) return false;
    }
    /* The walk has proved IX restored. */
    if (!vwrite(l, 5, l->entry[5]) || !vwrite(l, XDC_X64_SP, l->stack)) return false;
    return xdc_ir_return(l->g, value);
}
static bool lift_call(zs_lifter *l, const zs_insn *x)
{
    const uint64_t target = (uint64_t)XDC_ZS_MEMORY + x->target;
    const uint32_t where = l->c.where[l->current];
    const zs_state *s = state(l);
    const int32_t arguments = x->op == Z_CALL ? s->sp : s->sp + 2;
    const xdc_x64_callee *callee = NULL;
    const xdc_zs_call *call = NULL;
    for (size_t i = 0; i < l->input->base.callee_count; i++)
        if (l->input->base.callees[i].address == target) callee = l->input->base.callees + i;
    for (size_t i = 0; i < l->call_count; i++)
        if (l->calls[i].target == target) call = l->calls + i;
    if (!callee || !call) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "explicit callee prototype", where);
    if (callee->parameter_count != call->count || callee->return_type.kind == XDC_IR_FLOAT || callee->return_type.bits != call->result_bits)
        return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "the callee's prototype is not the one its body states", where);
    xdc_ir_id inputs[32], memory = vread(l, XDC_X64_MEMORY);
    size_t count = 1;
    unsigned taken = 0;
    inputs[0] = memory;
    for (size_t i = 0; i < callee->parameter_count; i++) {
        const xdc_x64_parameter *p = callee->parameters + i;
        const unsigned bits = call->bits[i];
        xdc_ir_id value;
        bool number = true, second = true;
        if (p->reg != 64 + i || p->type.kind == XDC_IR_FLOAT || p->type.bits != bits) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a Z80 argument is a register or a cell of the stack", where);
        switch (call->where[i]) {
            case XDC_ZS_IN_A: value = rd8(l, R_A); break;
            case XDC_ZS_IN_HL: value = bits == 8 ? rd8(l, R_L) : pair_read(l, P_HL); break;
            case XDC_ZS_IN_DE: value = bits == 8 ? rd8(l, R_E) : pair_read(l, P_DE); break;
            case XDC_ZS_IN_BC: value = bits == 8 ? rd8(l, R_C) : pair_read(l, P_BC); break;
            case XDC_ZS_IN_IY: value = pair_read(l, P_IY); break;
            default:
                if (bits == 16 && held_address(l, arguments + (int32_t)taken, &value)) {
                    value = resize(l, value, 32, 16);
                    taken += 2;
                    break;
                }
                value = stack_byte(l, arguments + (int32_t)taken, &number);
                if (bits == 16) value = join(l, value, stack_byte(l, arguments + (int32_t)taken + 1, &second));
                taken += 2;
                break;
        }
        if (!number || !second) return i_error(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "an argument that is no number", where);
        if (value == XDC_IR_NONE) return false;
        inputs[count++] = xdc_ir_make(l->g, XDC_IR_COPY, p->type, &value, 1, 0, i_origin(l, (unsigned)i));
    }
    xdc_ir_type type = callee->return_type;
    if (!type.bits) type = i_memory();
    const xdc_ir_id node = xdc_ir_make(l->g, XDC_IR_CALL, type, inputs, count, target, i_origin(l, 0));
    if (node == XDC_IR_NONE) return false;
    l->g->nodes[node].effects = callee->memory_effects;
    l->g->nodes[node].does_not_return = callee->does_not_return;
    if (callee->name && !xdc_ir_name(l->g, node, callee->name)) return false;
    if (callee->memory_effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        xdc_ir_id deps[] = {memory, node};
        if (!vwrite(l, XDC_X64_MEMORY, xdc_ir_make(l->g, XDC_IR_MEMORY_CLOBBER, i_memory(), deps, 2, 0, i_origin(l, 0)))) return false;
    }
    if (!flags_unknown(l)) return false;
    /* Its arguments on the stack are its own to change. */
    for (unsigned k = 0; k < call->stack_bytes; k++)
        if (arguments + (int32_t)k < l->high && !in_memory(l, arguments + (int32_t)k) && !frame_put(l, arguments + (int32_t)k, undefined(l, 8, k))) return false;
    const unsigned bits = call->result_bits;
    for (unsigned p = 0; p < 6; p++) {
        const unsigned written = call->written & PAIR_BITS(p) & ~BIT(R_F);
        if (!written) continue;
        if (p == P_AF) {
            if (!vwrite(l, 3, bits == 64 ? resize(l, resize(l, bin(l, XDC_IR_LSHR, 64, node, cst(l, 8, 32)), 64, 8), 8, 32) : bits == 8 ? resize(l, node, 8, 32) : undefined(l, 32, R_A))) return false;
        } else if (p == P_DE && bits >= 16) {
            if (!pair_write(l, p, resize(l, node, bits, 16))) return false;
        } else if (p == P_HL && bits >= 32) {
            if (!pair_write(l, p, resize(l, bin(l, XDC_IR_LSHR, bits, node, cst(l, 8, 16)), bits, 16))) return false;
        } else if (written == PAIR_BITS(p)) {
            l->written_now |= (uint16_t)PAIR_BITS(p);
            if (l->half_at != SIZE_MAX && pair_of(l->half_register) == p) l->half_at = SIZE_MAX;
            if (!vwrite(l, pair_variable[p], xdc_ir_make(l->g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, p == P_DE && !bits ? XDC_X64_NO_RESULT : 0, i_origin(l, p)))) return false;
        } else if (!lose(l, written & BIT(pair_hi[p]) ? pair_hi[p] : pair_lo[p])) return false;
    }
    if (callee->does_not_return) return xdc_ir_noreturn(l->g);
    return x->op == Z_CALL || lift_return(l);
}
static bool lift_switch(zs_lifter *l, const zs_insn *x)
{
    const xdc_ir_id value = pair_read(l, x->s);
    const uint32_t parent = l->blocks[l->current];
    if (!flags_unknown(l) || !lose_pair(l, P_HL) || !lose(l, pair_lo[x->s])) return false;
    for (unsigned k = 0; k + 1 < x->k; k++) {
        const uint32_t yes = block_at(l, case_target(&l->c, x, k));
        const uint32_t no = xdc_ir_add_control_block(l->g, parent);
        if (yes == XDC_IR_NONE || no == XDC_IR_NONE) return false;
        if (!xdc_ir_branch(l->g, bin(l, XDC_IR_EQ, 1, value, cst(l, 16, k)), yes, no)) return false;
        if (!xdc_ir_begin_block(l->g, no)) return false;
    }
    /* The bound before the jump leaves no other value than the last. */
    const uint32_t last = block_at(l, case_target(&l->c, x, x->k - 1u));
    return last != XDC_IR_NONE && xdc_ir_jump(l->g, last);
}
/* One end of a block copy at its byte k: a cell of the frame, or an address. */
static xdc_ir_id copy_address(zs_lifter *l, unsigned p, xdc_ir_id base, int32_t k)
{
    if (moving_pair(state(l), p)) return k ? bin(l, XDC_IR_ADD, 32, base, cst(l, 32, (uint32_t)k)) : base;
    return memory_address(l, k ? bin(l, XDC_IR_ADD, 16, base, cst(l, 16, (uint16_t)k)) : base);
}
/* LDI, LDD, LDIR, LDDR with a known count: its bytes one after the other, as the processor copies them. */
static bool lift_copy(zs_lifter *l, const zs_insn *x, const zs_state *after)
{
    const zs_state *s = state(l);
    const unsigned n = block_count(s, x);
    const int32_t step = x->n & 1 ? -1 : 1;
    int32_t from = 0, to = 0;
    if (!n || n > 256) return i_refuse(l, "a block copy (LDIR, LDDR) of a length not known, or a long one");
    const bool in = frame_pair(s, P_HL, &from), out = frame_pair(s, P_DE, &to);
    const xdc_ir_id hl = in ? XDC_IR_NONE : moving_pair(s, P_HL) ? vread(l, 2) : pair_read(l, P_HL), de = out ? XDC_IR_NONE : moving_pair(s, P_DE) ? vread(l, 0) : pair_read(l, P_DE);
    for (unsigned k = 0; k < n; k++) {
        const int32_t at = step * (int32_t)k;
        bool number = true;
        /* A byte the copy has written is read back as that: the cells are taken as they are by now. */
        const bool again = in && out && k && from + at - to >= (step > 0 ? 0 : at + 1) && from + at - to <= (step > 0 ? at - 1 : 0);
        const xdc_ir_id value = !in ? load(l, copy_address(l, P_HL, hl, at), 8) : again ? frame_get(l, from + at) : stack_byte(l, from + at, &number);
        if (!number) return i_refuse(l, "a block copy of what is no number");
        if (value == XDC_IR_NONE || (out ? !frame_put(l, to + at, value) : !store(l, copy_address(l, P_DE, de, at), value))) return false;
    }
    if (!in && (moving_pair(after, P_HL) ? !address_write(l, P_HL, copy_address(l, P_HL, hl, step * (int32_t)n)) : !pair_write(l, P_HL, bin(l, XDC_IR_ADD, 16, hl, cst(l, 16, (uint16_t)(step * (int32_t)n)))))) return false;
    if (!out && (moving_pair(after, P_DE) ? !address_write(l, P_DE, copy_address(l, P_DE, de, step * (int32_t)n)) : !pair_write(l, P_DE, bin(l, XDC_IR_ADD, 16, de, cst(l, 16, (uint16_t)(step * (int32_t)n)))))) return false;
    if (in && !l->c.memory && !undefine_pair(l, P_HL)) return false;
    if (out && !l->c.memory && !undefine_pair(l, P_DE)) return false;
    return pair_write(l, P_BC, x->n >= 2 ? cst(l, 16, 0) : bin(l, XDC_IR_SUB, 16, pair_read(l, P_BC), cst(l, 16, 1))) && parity(l);
}
static bool lift(zs_lifter *l, const zs_state *after)
{
    const zs_insn *x = l->c.insns + l->current;
    const zs_state *s = state(l);
    const uint32_t where = l->c.where[l->current], next = where + x->length;
    xdc_ir_id a, b, r, carry;
    switch (x->op) {
        case Z_NOP: return true;
        case Z_IN:
        case Z_OUT:
            a = x->n ? bin(l, XDC_IR_ADD, 32, cst(l, 32, XDC_ZS_PORT), resize(l, pair_read(l, P_BC), 16, 32))
                     : cst(l, 32, XDC_ZS_PORT + x->imm);
            if (x->op == Z_OUT) return zs_io_write(l, a, rd8(l, x->d));
            r = zs_io_read(l, a);
            return wr8(l, x->d, r) && (!x->n || (flags_zs(l, r, 8) && parity(l)));
        case Z_IFF: return zs_io_write(l, cst(l, 32, XDC_ZS_IFF), cst(l, 8, x->n));
        case Z_LDAI:
            a = zs_io_read(l, cst(l, 32, XDC_ZS_I));
            b = zs_io_read(l, cst(l, 32, XDC_ZS_IFF));
            return wr8(l, R_A, a) && flags_zs(l, a, 8) && vwrite(l, XDC_X64_OF, bit(l, b, 0));
        case Z_LD8:
            if (reg8(x->d)) {
                if (!is_number(l, after->r + x->d)) return settle(l, after, x->d);
                /* The second half of a moving address: all of it, from where the halves came. */
                if (x->d != R_A && l->c.memory && moving_pair(after, pair_of(x->d)) && !(moving_pair(s, pair_of(x->d)) && s->r[x->d].tag == after->r[x->d].tag))
                    return address_write(l, pair_of(x->d), vread(l, pair_variable[pair_of(x->s)]));
                return wr8(l, x->d, operand_read(l, x, x->s));
            }
            return operand_write(l, x, x->d, operand_read(l, x, x->s));
        case Z_LD16I: return pair_write(l, x->d, cst(l, 16, x->imm));
        case Z_LD16M: return pair_write(l, x->d, load(l, cst(l, 32, XDC_ZS_MEMORY + x->imm), 16));
        case Z_ST16M: return store(l, cst(l, 32, XDC_ZS_MEMORY + x->imm), pair_read(l, x->d));
        case Z_LDSP: return true;
        case Z_PUSH: {
            const zs_value *lo = s->r + pair_lo[x->d], *hi = s->r + pair_hi[x->d];
            /* Room first, then what is put in it. */
            if (in_memory(l, s->sp - 2) && !vwrite(l, XDC_X64_SP, at_stack(l, s->sp - 2))) return false;
            /* A register the function only keeps, and what is no argument in one: the cell is known by what it holds. */
            const bool kept = l->c.memory && s->sp - 2 < 0 && in_memory(l, s->sp - 2);
            const bool low = x->d != P_AF && is_number(l, lo) && !(kept && lo->kind == V_ENTRY && !(BIT(lo->q) & ARG_REGS)), high = is_number(l, hi) && !(kept && hi->kind == V_ENTRY && !(BIT(hi->q) & ARG_REGS));
            unsigned variable;
            if (l->c.memory && moving_pair(s, x->d) && (!frame_variable(l, s->sp - 2, &variable) || !vwrite(l, variable + (unsigned)(l->high - l->low), vread(l, pair_variable[x->d])))) return false;
            /* Only the saved IFF2 bit is recoverable from the flags byte. */
            if (x->d == P_AF && s->pv == 3) {
                a = resize(l, vread(l, XDC_X64_OF), 1, 8);
                if (!frame_put(l, s->sp - 2, bin(l, XDC_IR_SHL, 8, a, cst(l, 8, 2)))) return false;
            }
            if (low && high) {
                const xdc_ir_id whole = pair_read(l, x->d);
                return frame_put(l, s->sp - 2, half(l, whole, false)) && frame_put(l, s->sp - 1, half(l, whole, true));
            }
            return (!low || frame_put(l, s->sp - 2, rd8(l, pair_lo[x->d]))) && (!high || frame_put(l, s->sp - 1, rd8(l, pair_hi[x->d])));
        }
        case Z_POP: {
            bool low, high;
            xdc_ir_id address;
            if (x->d != P_AF && held_address(l, s->sp, &address)) return address_write(l, x->d, address);
            const xdc_ir_id lo = stack_byte(l, s->sp, &low), hi = stack_byte(l, s->sp + 1, &high);
            if (lo == XDC_IR_NONE || hi == XDC_IR_NONE) return false;
            if (x->d == P_AF) {
                if (!(flags_kept(&l->c, l->current) || flags_unknown(l)) || !wr8(l, R_A, hi)) return false;
                const zs_value flags = pop_byte(s, s->sp);
                return flags.kind != V_FLAGS || !flags.q || vwrite(l, XDC_X64_OF, bit(l, frame_get(l, s->sp), 2));
            }
            /* A register the caller left, whole again. */
            const int kl = find_cell(s, s->sp), kh = find_cell(s, s->sp + 1);
            if (kl >= 0 && kh >= 0 && s->cell[kl].v.kind == V_ENTRY && s->cell[kh].v.kind == V_ENTRY && s->cell[kl].v.q != R_F && s->cell[kl].v.q != R_A) {
                const unsigned q = pair_of(s->cell[kl].v.q);
                if (s->cell[kl].v.q == pair_lo[q] && s->cell[kh].v.q == pair_hi[q]) {
                    if (!pair_write(l, x->d, resize(l, l->entry[pair_variable[q]], 32, 16))) return false;
                    return q != x->d || vwrite(l, pair_variable[q], l->entry[pair_variable[q]]);
                }
            }
            return pair_write(l, x->d, join(l, lo, hi));
        }
        case Z_EXDEHL: {
            /* The variables as they are: one of them may hold nothing. */
            const xdc_ir_id de = vread(l, 0), hl = vread(l, 2);
            const struct { xdc_ir_id variable, value; } wide = {l->wide[P_DE].variable, l->wide[P_DE].value};
            l->written_now |= (uint16_t)(PAIR_BITS(P_DE) | PAIR_BITS(P_HL));
            if (l->half_at != SIZE_MAX && (pair_of(l->half_register) == P_DE || pair_of(l->half_register) == P_HL)) l->half_at = SIZE_MAX;
            l->wide[P_DE].variable = l->wide[P_HL].variable, l->wide[P_DE].value = l->wide[P_HL].value;
            l->wide[P_HL].variable = wide.variable, l->wide[P_HL].value = wide.value;
            return vwrite(l, 0, hl) && vwrite(l, 2, de);
        }
        case Z_EXSP: {
            bool low, high;
            const xdc_ir_id lo = stack_byte(l, s->sp, &low), hi = stack_byte(l, s->sp + 1, &high), whole = pair_read(l, x->d);
            const zs_value *vlo = s->r + pair_lo[x->d], *vhi = s->r + pair_hi[x->d];
            xdc_ir_id address = XDC_IR_NONE;
            const bool held = held_address(l, s->sp, &address);
            unsigned variable;
            if (lo == XDC_IR_NONE || hi == XDC_IR_NONE) return false;
            if (l->c.memory && moving_pair(s, x->d) && (!frame_variable(l, s->sp, &variable) || !vwrite(l, variable + (unsigned)(l->high - l->low), vread(l, pair_variable[x->d])))) return false;
            if (is_number(l, vlo) && !frame_put(l, s->sp, half(l, whole, false))) return false;
            if (is_number(l, vhi) && !frame_put(l, s->sp + 1, half(l, whole, true))) return false;
            if (held) return address_write(l, x->d, address);
            return pair_write(l, x->d, join(l, lo, hi));
        }
        case Z_ALU: {
            const bool same = x->s == R_A;
            a = same && (x->n == A_SUB || x->n == A_SBC || x->n == A_XOR || x->n == A_CP) ? cst(l, 8, 0) : rd8(l, R_A);
            b = same ? a : operand_read(l, x, x->s);
            switch (x->n) {
                case A_ADD: case A_ADC: return wr8(l, R_A, arithmetic(l, a, b, 8, false, x->n == A_ADC));
                case A_SUB: case A_SBC: return wr8(l, R_A, arithmetic(l, a, b, 8, true, x->n == A_SBC));
                case A_CP: return arithmetic(l, a, b, 8, true, false) != XDC_IR_NONE;
                default: {
                    r = bin(l, x->n == A_AND ? XDC_IR_AND : x->n == A_OR ? XDC_IR_OR : XDC_IR_XOR, 8, a, b);
                    if (same && x->n != A_XOR) r = a;
                    if (!flags_zs(l, r, 8) || !vwrite(l, XDC_X64_CF, xdc_ir_constant(l->g, 1, 0)) || !parity(l)) return false;
                    /* LD A,L; OR A,H: Z says whether the pair is 0. */
                    const size_t j = previous(l);
                    if (x->n == A_OR && reg8(x->s) && !same && j != SIZE_MAX && l->c.insns[j].op == Z_LD8 && l->c.insns[j].d == R_A && reg8(l->c.insns[j].s) && l->c.insns[j].s != R_A &&
                        pair_of(l->c.insns[j].s) == pair_of(x->s) && l->c.insns[j].s != x->s && is_number(l, s->r + pair_lo[pair_of(x->s)]) && is_number(l, s->r + pair_hi[pair_of(x->s)])) {
                        if (!vwrite(l, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, pair_read(l, pair_of(x->s)), cst(l, 16, 0)))) return false;
                    }
                    return same && x->n != A_XOR ? true : wr8(l, R_A, r);
                }
            }
        }
        case Z_INC8:
        case Z_DEC8:
            if (reg8(x->d) && !is_number(l, s->r + x->d)) return flags_unknown(l) && settle(l, after, x->d);
            a = operand_read(l, x, x->d);
            r = bin(l, x->op == Z_INC8 ? XDC_IR_ADD : XDC_IR_SUB, 8, a, cst(l, 8, 1));
            return flags_zs(l, r, 8) && vwrite(l, XDC_X64_OF, bin(l, XDC_IR_EQ, 1, r, cst(l, 8, x->op == Z_INC8 ? 0x80 : 0x7f))) && operand_write(l, x, x->d, r);
        case Z_INC16:
        case Z_DEC16:
            if (x->d == P_SP) return true;
            if (!is_number(l, after->r + pair_lo[x->d]) || !is_number(l, after->r + pair_hi[x->d])) return settle(l, after, pair_lo[x->d]) && settle(l, after, pair_hi[x->d]);
            if (l->c.memory && moving_pair(after, x->d)) return address_write(l, x->d, bin(l, x->op == Z_INC16 ? XDC_IR_ADD : XDC_IR_SUB, 32, vread(l, pair_variable[x->d]), cst(l, 32, 1)));
            int32_t place;
            if (l->c.memory && frame_pair(after, x->d, &place)) return true; /* Written after the instruction, as every known address is. */
            return pair_write(l, x->d, bin(l, x->op == Z_INC16 ? XDC_IR_ADD : XDC_IR_SUB, 16, pair_read(l, x->d), cst(l, 16, 1)));
        case Z_ADD16: {
            const bool kept = flags_kept(&l->c, l->current);
            if (l->c.memory && (moving_pair(after, x->d) || (framed_pair(after, x->d) && !special(s->r + pair_lo[x->d]) && x->s == P_SP) || frame_pair(after, x->d, &(int32_t){0}))) {
                /* An address and a number, whichever is which: the number is a distance inside the object. */
                if (!kept && !vwrite(l, XDC_X64_CF, undefined(l, 1, XDC_X64_CF))) return false;
                if (!moving_pair(after, x->d)) return true;
                int32_t at;
                const bool left = x->s != P_SP && (frame_pair(s, x->d, &at) || moving_pair(s, x->d));
                const unsigned from = left ? x->d : x->s, number = left ? x->s : x->d;
                a = x->s == P_SP ? at_stack(l, s->sp) : frame_pair(s, from, &at) ? at_stack(l, at) : vread(l, pair_variable[from]);
                b = pair_read(l, number);
                return address_write(l, x->d, bin(l, XDC_IR_ADD, 32, a, mk(l, XDC_IR_SEXT, 32, &b, 1, 0)));
            }
            if (!is_number(l, after->r + pair_lo[x->d]) || !is_number(l, after->r + pair_hi[x->d]))
                return (kept || vwrite(l, XDC_X64_CF, undefined(l, 1, XDC_X64_CF))) && settle(l, after, pair_lo[x->d]) && settle(l, after, pair_hi[x->d]);
            a = pair_read(l, x->d), b = pair_read(l, x->s);
            return (kept || vwrite(l, XDC_X64_CF, bin(l, XDC_IR_ADD_CARRY, 1, a, b))) && pair_write(l, x->d, bin(l, XDC_IR_ADD, 16, a, b));
        }
        case Z_ADC16:
        case Z_SBC16:
            a = pair_read(l, P_HL), b = pair_read(l, x->s);
            if (x->op == Z_SBC16 && x->s == P_HL) a = b = cst(l, 16, 0);
            return pair_write(l, P_HL, arithmetic(l, a, b, 16, x->op == Z_SBC16, true));
        case Z_RLCA:
        case Z_RRCA:
        case Z_RLA:
        case Z_RRA: {
            a = rd8(l, R_A);
            const bool left = x->op == Z_RLCA || x->op == Z_RLA;
            carry = bit(l, a, left ? 7 : 0);
            const xdc_ir_id in = resize(l, x->op == Z_RLCA || x->op == Z_RRCA ? carry : vread(l, XDC_X64_CF), 1, 8);
            r = left ? bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_SHL, 8, a, cst(l, 8, 1)), in) : bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_LSHR, 8, a, cst(l, 8, 1)), bin(l, XDC_IR_SHL, 8, in, cst(l, 8, 7)));
            return vwrite(l, XDC_X64_CF, carry) && wr8(l, R_A, r);
        }
        case Z_ROT: {
            a = operand_read(l, x, x->d);
            const bool left = x->n == 0 || x->n == 2 || x->n == 4;
            carry = bit(l, a, left ? 7 : 0);
            xdc_ir_id in = XDC_IR_NONE;
            if (x->n == 0 || x->n == 1) in = resize(l, carry, 1, 8);
            else if (x->n == 2 || x->n == 3) in = resize(l, vread(l, XDC_X64_CF), 1, 8);
            if (x->n == 5) r = bin(l, XDC_IR_ASHR, 8, a, cst(l, 8, 1));
            else if (left) r = bin(l, XDC_IR_SHL, 8, a, cst(l, 8, 1));
            else r = bin(l, XDC_IR_LSHR, 8, a, cst(l, 8, 1));
            if (in != XDC_IR_NONE) r = bin(l, XDC_IR_OR, 8, r, left ? in : bin(l, XDC_IR_SHL, 8, in, cst(l, 8, 7)));
            return flags_zs(l, r, 8) && vwrite(l, XDC_X64_CF, carry) && parity(l) && operand_write(l, x, x->d, r);
        }
        case Z_BIT:
            a = operand_read(l, x, x->d);
            return vwrite(l, XDC_X64_ZF, inv(l, bit(l, a, x->n))) && vwrite(l, XDC_X64_SF, undefined(l, 1, XDC_X64_SF)) && parity(l);
        case Z_RES:
        case Z_SET:
            a = operand_read(l, x, x->d);
            return operand_write(l, x, x->d, x->op == Z_RES ? bin(l, XDC_IR_AND, 8, a, cst(l, 8, ~(1u << x->n))) : bin(l, XDC_IR_OR, 8, a, cst(l, 8, 1u << x->n)));
        case Z_CPL: return wr8(l, R_A, bin(l, XDC_IR_XOR, 8, rd8(l, R_A), cst(l, 8, 0xff)));
        case Z_NEG: return wr8(l, R_A, arithmetic(l, cst(l, 8, 0), rd8(l, R_A), 8, true, false));
        case Z_SCF: return vwrite(l, XDC_X64_CF, xdc_ir_constant(l->g, 1, 1));
        case Z_CCF: return vwrite(l, XDC_X64_CF, inv(l, vread(l, XDC_X64_CF)));
        case Z_BLOCK: {
            if (x->n >= 4) return i_refuse(l, "a block search (CPI, CPIR)");
            return lift_copy(l, x, after);
        }
        case Z_ENTER: {
            const xdc_ir_id ix = pair_read(l, P_IX);
            return (l->c.memory || (frame_put(l, s->sp - 2, half(l, ix, false)) && frame_put(l, s->sp - 1, half(l, ix, true)))) && pair_write(l, P_IX, cst(l, 16, 0)) && lose_pair(l, P_HL);
        }
        case Z_SWITCH: return lift_switch(l, x);
        case Z_JP: {
            const uint32_t to = block_at(l, x->target);
            return to != XDC_IR_NONE && xdc_ir_jump(l->g, to);
        }
        case Z_JPCC: {
            const uint32_t yes = block_at(l, x->target), no = block_at(l, next);
            return yes != XDC_IR_NONE && no != XDC_IR_NONE && xdc_ir_branch(l->g, condition(l, x->cc), yes, no);
        }
        case Z_DJNZ: {
            const uint32_t yes = block_at(l, x->target), no = block_at(l, next);
            r = bin(l, XDC_IR_SUB, 8, rd8(l, R_B), cst(l, 8, 1));
            return wr8(l, R_B, r) && yes != XDC_IR_NONE && no != XDC_IR_NONE && xdc_ir_branch(l->g, bin(l, XDC_IR_NE, 1, r, cst(l, 8, 0)), yes, no);
        }
        case Z_RETCC: {
            /* The return has a block of its own, which no instruction's address names. */
            const uint32_t no = block_at(l, next), yes = l->returns[l->current];
            if (yes == XDC_IR_NONE || no == XDC_IR_NONE || !xdc_ir_branch(l->g, condition(l, x->cc), yes, no) || !xdc_ir_begin_block(l->g, yes)) return false;
            forget_run(l);
            l->origin = (uint64_t)XDC_ZS_MEMORY + 0x10000 + where;
            const bool done = lift_return(l);
            l->origin = 0;
            return done;
        }
        case Z_TAILCC: {
            const uint32_t no = block_at(l, next), yes = l->returns[l->current];
            if (yes == XDC_IR_NONE || no == XDC_IR_NONE || !xdc_ir_branch(l->g, condition(l, x->cc), yes, no) || !xdc_ir_begin_block(l->g, yes)) return false;
            forget_run(l);
            l->origin = (uint64_t)XDC_ZS_MEMORY + 0x10000 + where;
            const bool done = lift_call(l, x);
            l->origin = 0;
            return done;
        }
        case Z_CALL:
        case Z_TAIL: return lift_call(l, x);
        case Z_RET:
            if (x->n && !zs_io_write(l, cst(l, 32, XDC_ZS_RETI), cst(l, 8, 1))) return false;
            return lift_return(l);
        case Z_JPR: return lift_return(l);
        default: return false;
    }
}
/* What the function has when its first instruction runs: its arguments, which
 * stand here as the x86 arguments on the stack, and nothing in the registers
 * that hold none. */
static bool lift_entry(zs_lifter *l)
{
    unsigned cell = 0;
    for (unsigned j = 0; j < l->signature.count; j++) {
        const xdc_ir_id value = load(l, at_stack(l, 4 + 4 * (int32_t)j), 16);
        switch (l->signature.where[j]) {
            case XDC_ZS_IN_A:
                if (!vwrite(l, 3, resize(l, resize(l, value, 16, 8), 8, 32))) return false;
                break;
            case XDC_ZS_IN_HL:
            case XDC_ZS_IN_DE:
                if (!pair_write(l, l->signature.where[j] == XDC_ZS_IN_HL ? P_HL : P_DE, value)) return false;
                break;
            default:
                if (!frame_put(l, 2 + 2 * (int32_t)cell, half(l, value, false)) || !frame_put(l, 3 + 2 * (int32_t)cell, half(l, value, true))) return false;
                cell++;
                break;
        }
    }
    for (unsigned v = 0; v < 8; v++) l->entry[v] = vread(l, v);
    return true;
}
/* Where a block of the graph starts: where a jump comes, after an instruction
 * that may go elsewhere, and after what is no instruction. */
static bool block_start(const zs_code *c, uint32_t at, size_t i)
{
    if (at == c->start || c->leader[i] || !c->states[i].reached) return true;
    for (unsigned back = 1; back <= 10 && back <= at - c->start; back++) {
        const size_t j = zs_index(c, at - back);
        if (j == SIZE_MAX) continue;
        const zs_insn *x = c->insns + j;
        if (x->length != back) return true;
        if (!c->states[j].reached) return true;
        switch (x->op) {
            case Z_JP: case Z_JPCC: case Z_JPR: case Z_DJNZ: case Z_RET: case Z_RETCC: case Z_TAIL: case Z_TAILCC: case Z_SWITCH: return true;
            case Z_CALL: return !c->summed[j] || !c->sums[j].returns;
            default: return false;
        }
    }
    return true;
}
bool xdc_zs_lift(const xdc_zs_input *input, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *result)
{
    if (result) memset(result, 0, sizeof(*result));
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    const xdc_x64_input *in = input ? &input->base : NULL;
    uint32_t start, end;
    const xdc_zs_image body = {in ? in->code : NULL, in ? in->code_valid : NULL, in ? in->code_size : 0, in ? in->address : 0};
    if (!in || !in->code || !in->code_size || !in->x86_32 || in->parameter_count || in->callee_count > 64 || (in->callee_count && !in->callees) || in->return_type.kind == XDC_IR_FLOAT ||
        in->return_type.bits > 64 || !body_extent(&body, &start, &end)) {
        xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "Z80: invalid function input");
        return false;
    }
    zs_lifter *l = calloc(1, sizeof(*l));
    if (!l) {
        xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "Z80: lifter allocation");
        return false;
    }
    l->input = input;
    l->g = g;
    l->result = result;
    l->current = SIZE_MAX;
    l->half_at = SIZE_MAX;
    const size_t limit = options && options->max_instructions ? options->max_instructions : 100000, block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    unsigned budget = 4000;
    const char *problem = NULL;
    bool ok = limit <= 1000000 && block_limit <= 65536;
    if (!ok) i_error(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid graph limits", start);
    if (ok && !zs_open(&l->c, &input->image, start, end, true, limit, NULL, &budget)) {
        const bool decode = l->c.problem && !strcmp(l->c.problem, "an instruction this decompiler does not describe");
        i_error(l, l->c.problem ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_OUT_OF_MEMORY, !l->c.problem ? "resource-limit" : decode ? "unsupported-semantics" : "stack-allocation",
                l->c.problem ? l->c.problem : "instruction allocation", l->c.problem ? l->c.problem_at : start);
        ok = false;
    }
    if (ok && zs_fits(&l->c)) {
        i_error(l, XXDECOMPILER_UNSUPPORTED, "signature", zs_fits(&l->c), start);
        ok = false;
    }
    if (ok && !zs_collect(&l->c, l->calls, 64, &l->call_count, &problem)) {
        i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", problem ? problem : "direct call target scan", start);
        ok = false;
    }
    /* A jump back to the first instruction: what the function has on entry
     * then needs a block before it, at an address no instruction has. */
    const bool looped = ok && l->c.leader[0];
    /* The frame: from under the lowest the stack pointer goes to the last argument read. */
    size_t variables = XDC_ZS_FRAME0;
    if (ok) {
        l->low = 0;
        l->high = 2 + 2 * (int32_t)((l->c.stack_in + 1) / 2);
        for (size_t i = 0; i < l->c.count; i++)
            if (l->c.states[i].reached && l->c.states[i].sp - 2 < l->low) l->low = l->c.states[i].sp - 2;
        if (l->low < XDC_ZS_FRAME_LOW) {
            i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", "a frame larger than this follows", start);
            ok = false;
        }
        variables += (size_t)(l->high - l->low) * (l->c.memory ? 2 : 1);
    }
    unsigned *widths = calloc(variables, sizeof(*widths));
    l->shadow = malloc(variables * sizeof(*l->shadow));
    l->basic = ok ? malloc((l->c.count + 1) * sizeof(*l->basic)) : NULL;
    l->returns = ok ? malloc((l->c.count + 1) * sizeof(*l->returns)) : NULL;
    if (ok && (!widths || !l->shadow || !l->basic || !l->returns)) {
        i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", start);
        ok = false;
    }
    if (ok) {
        for (unsigned i = 0; i < variables; i++)
            widths[i] = i < 16 || (ok && i >= XDC_X64_VARIABLES + (size_t)(l->high - l->low)) ? 32 : i >= XDC_X64_VARIABLES ? 8 : ((i >= XDC_X64_XMM0 && i < XDC_X64_FP_STATE) || i >= XDC_X64_XMM_HIGH0) ? 64 : i < 21 ? 1 : 0;
        l->blocks = malloc((l->c.count + 1) * sizeof(*l->blocks));
        ok = l->blocks && xdc_ir_graph_init(g, widths, variables, limit * 128 + 128 + l->c.count * variables, block_limit);
        if (!ok) i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", start);
    }
    free(widths);
    if (ok) {
        g->external_objects = in->c_object_model;
        g->window16 = l->c.memory;
        xdc_ir_type pointer = i_type(32);
        pointer.kind = XDC_IR_POINTER;
        const xdc_ir_id stack = xdc_ir_make(g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, i_origin(l, 0));
        ok = xdc_ir_set_initial(g, XDC_X64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, i_memory(), NULL, 0, 0, i_origin(l, 0))) && xdc_ir_set_initial(g, XDC_X64_SP, stack);
        l->stack = stack;
        zs_signature(&l->c, &l->signature);
        /* What a call may change holds nothing but the arguments, which the entry writes. */
        for (unsigned v = 0; ok && v < 7; v++)
            if (v != 4 && v != 5) ok = xdc_ir_set_initial(g, v, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, 0, i_origin(l, v)));
        for (unsigned i = XDC_X64_CF; ok && i <= XDC_X64_PF; i++) ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(1), NULL, 0, 0, i_origin(l, i)));
        if (!ok) i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "entry state allocation", start);
    }
    if (ok) forget_run(l);
    uint32_t first = XDC_IR_NONE;
    if (looped) {
        first = xdc_ir_add_block(g, in->address + 0x10000);
        ok = first != XDC_IR_NONE;
    }
    /* Address order, with the entry first: it is block 0. */
    uint32_t run = 0;
    for (uint32_t at = start; ok && at < end; at++) {
        const size_t i = zs_index(&l->c, at);
        if (i == SIZE_MAX) continue;
        if (block_start(&l->c, at, i)) run = (uint32_t)i;
        l->basic[i] = run;
        l->blocks[i] = xdc_ir_add_block(g, (uint64_t)XDC_ZS_MEMORY + at);
        const bool side = (l->c.insns[i].op == Z_RETCC || l->c.insns[i].op == Z_TAILCC) && l->c.states[i].reached;
        l->returns[i] = side ? xdc_ir_add_block(g, (uint64_t)XDC_ZS_MEMORY + 0x10000 + at) : XDC_IR_NONE;
        ok = l->blocks[i] != XDC_IR_NONE && (l->returns[i] != XDC_IR_NONE || !side);
    }
    if (looped) {
        l->current = 0;
        l->origin = in->address + 0x10000;
        ok = ok && xdc_ir_begin_block(g, first) && lift_entry(l) && xdc_ir_jump(g, l->blocks[0]);
        l->origin = 0;
    }
    for (uint32_t at = start; ok && at < end; at++) {
        const size_t i = zs_index(&l->c, at);
        if (i == SIZE_MAX) continue;
        l->current = i;
        l->written_now = 0;
        l->sequence = 0;
        ok = xdc_ir_begin_block(g, l->blocks[i]);
        if (ok && l->basic[i] == i) forget_run(l);
        if (ok && !l->c.states[i].reached) {
            /* Decoded and never come to: after a call that does not return. */
            ok = xdc_ir_trap(g);
            continue;
        }
        if (ok && at == start && !looped) ok = lift_entry(l);
        zs_state after = l->c.states[i];
        bool leaves = false;
        ok = ok && zs_step(&l->c, i, &after, &leaves) && lift(l, &after);
        /* A pair that has come to be a known address of the frame. */
        for (unsigned p = 0; ok && l->c.memory && p <= P_IY && g->blocks[g->current_block].terminator == XDC_IR_OPEN; p++) {
            int32_t is, was;
            if (frame_pair(&after, p, &is) && !(frame_pair(l->c.states + i, p, &was) && was == is && !(l->written_now & PAIR_BITS(p)))) ok = address_write(l, p, at_stack(l, is));
        }
        if (ok && g->blocks[g->current_block].terminator == XDC_IR_OPEN) {
            /* The stack pointer the instruction leaves. */
            ok = after.sp == l->c.states[i].sp || after.sp > 0 || vwrite(l, XDC_X64_SP, at_stack(l, after.sp));
        }
        if (ok && g->blocks[g->current_block].terminator == XDC_IR_OPEN) {
            const uint32_t next = block_at(l, at + l->c.insns[i].length);
            ok = next != XDC_IR_NONE && xdc_ir_jump(g, next);
        }
        if (!ok && (!result || result->status == XXDECOMPILER_OK))
            i_error(l, g->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, g->error ? "resource-limit" : "unsupported-semantics", g->error ? g->error : "instruction semantics", at);
    }
    free(l->shadow);
    free(l->basic);
    free(l->returns);
    free(l->blocks);
    zs_free(&l->c);
    free(l);
    return ok;
}
