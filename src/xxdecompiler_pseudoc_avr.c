/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_avr.h"
#include "xxdecompiler_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- instructions --------------------------------------------------------- */
enum {
    O_BAD, O_NOP, O_MOVW, O_MUL, O_MULS, O_MULSU, O_CPC, O_SBC, O_ADD, O_CPSE, O_CP, O_SUB, O_ADC, O_AND, O_EOR, O_OR, O_MOV, O_CPI, O_SBCI, O_SUBI, O_ORI, O_ANDI, O_LDI,
    O_LD, O_ST, O_LDS, O_STS, O_POP, O_PUSH, O_COM, O_NEG, O_SWAP, O_INC, O_ASR, O_LSR, O_ROR, O_DEC, O_BSET, O_BCLR, O_RET, O_IJMP, O_ICALL, O_JMP, O_CALL, O_ADIW, O_SBIW,
    O_IN, O_OUT, O_BRBS, O_BRBC, O_BLD, O_BST, O_SBRC, O_SBRS,
    /* What the walk makes of them. */
    O_ALLOC,    /* RCALL .+0: two bytes of the stack. */
    O_TAIL,     /* A jump out of the function: a call and a return. */
    O_SWITCH,   /* JMP __tablejump2__ with the bound that guards it: k cases, the table at target. */
    O_ABSORBED, /* Part of the instruction before it. */
    /* Several instructions that are one operation on n bytes: a[] the
     * registers of the left operand and of the result, lowest byte first,
     * b[] those of the right one, or imm[] where bimm has the byte's bit. */
    O_WARITH,   /* wop: W_ADD, W_SUB, W_CMP. */
    O_WLOGIC,   /* wop: the instruction's own code. */
    O_WSHR,     /* wop: O_LSR or O_ASR, by one bit. */
    O_WNEG,
    O_WLOAD,    /* a[] from the address of the first instruction (r, mode, k); k2 is what the base register gains. */
    O_WSTORE,   /* b[] to it. */
    O_MUL16,    /* a[0..1] = b[0..1] * b[2..3]. */
    O_MUL16C    /* a[0..1] = the byte b[2] * b[0..1]. */
};
enum { W_ADD, W_SUB, W_CMP };
enum { M_DISP, M_POST, M_PRE };
enum { F_C, F_Z, F_N, F_V, F_S, F_H, F_T, F_I };
typedef struct avr_insn {
    uint8_t op, d, r, length; /* length in bytes. */
    uint8_t mode, n, wop, bimm;
    uint16_t k, k2; /* An immediate, a displacement, a port, a bit; cases of a switch. */
    uint32_t target; /* A byte address of program memory. */
    uint8_t a[4], b[4], imm[4];
    uint8_t span; /* Instructions this one stands for, itself included. */
} avr_insn;
enum { V_ANY, V_ENTRY, V_CONST, V_FLO, V_FHI, V_POISON, V_SREG, V_DLO, V_DHI, V_NEAR /* A number, on some path one that is an address of the frame. */ };
typedef struct avr_value {
    uint8_t kind;
    uint8_t q;  /* ENTRY: the register whose incoming value this is. CONST: 1 when it is the zero r1 is expected to hold on entry. */
    int16_t at; /* CONST: the byte. FLO, FHI: a byte of the incoming stack pointer plus this. */
    uint32_t tag; /* DLO, DHI: which address of the frame, at a distance not known; the halves of one have one tag. */
} avr_value;
enum { AVR_CELLS = 24 };
typedef struct avr_state {
    bool reached, sph;
    int16_t sph_at;
    int32_t sp; /* The stack pointer less its incoming value. */
    int32_t pushed; /* The last byte pushed that is a number and still there, or 0. */
    avr_value r[32];
    uint32_t used; /* Read since it was written. */
    int8_t zreg;   /* The register that is 0 exactly when Z is set, or -1. */
    uint8_t held;
    struct {
        int16_t at;
        avr_value v;
    } cell[AVR_CELLS]; /* Bytes pushed that hold an incoming register. */
} avr_state;
typedef struct avr_summary {
    bool complete, returns;
    uint32_t inputs, written;
    const char *problem;
    bool needs_zero; /* It takes r1 to be 0. A library routine may be entered with, and leave, half a product there: written then has r1. */
    bool leftover;   /* r18..r21 hold nothing it returns. */
    bool sets_zero;  /* Whatever r1 was, every return leaves the 0 the routine has put there itself. */
} avr_summary;
typedef struct avr_chain {
    struct avr_chain *up;
    uint32_t target;
    avr_summary provisional;
    bool cyclic;
    unsigned depth;
} avr_chain;
typedef struct avr_code {
    const xdc_avr_image *program;
    uint32_t start, end; /* Byte addresses of program memory: the function, or all of it for a callee. */
    uint32_t zero_at[32]; /* Instructions that were taken to read r1 as zero. */
    unsigned zero_count;
    uint32_t floor;      /* The lowest address its code may be at: a library routine jumps back into another. */
    bool strict;         /* The function itself: what a C function does not do is a problem. */
    avr_insn *insns;
    uint32_t *where;
    avr_state *states;
    uint32_t *map; /* By word of program memory: the instruction, or NONE. */
    uint8_t *leader, *nofuse; /* nofuse: its bytes of memory are not one value of the frame. */
    uint32_t *live, *after; /* Registers read from the instruction on, and after it. */
    avr_summary *sums;
    uint8_t *summed;
    size_t count, capacity, words;
    const char *problem;
    uint32_t problem_at;
    avr_chain *chain;
    unsigned *budget;
    uint32_t inputs, written;
    bool other_r1; /* Some return leaves r1 as it came, or no 0. */
    bool returns, needs_zero, escapes; /* escapes: an address of the frame is used as a number. */
    unsigned result; /* 0, 8, 16, 32 or 64. */
} avr_code;
#define ARG_REGS UINT32_C(0x03ffff00)  /* r8..r25 */
#define SAVED_REGS UINT32_C(0x3003fffc) /* r2..r17, r28, r29 */
static const uint8_t tablejump2[] = {0xee, 0x0f, 0xff, 0x1f, 0x05, 0x90, 0xf4, 0x91, 0xe0, 0x2d, 0x09, 0x94};
static void avr_free(avr_code *c)
{
    free(c->insns);
    free(c->where);
    free(c->states);
    free(c->map);
    free(c->leader);
    free(c->nofuse);
    free(c->live);
    free(c->after);
    free(c->sums);
    free(c->summed);
    memset(c, 0, sizeof(*c));
}
static bool avr_problem(avr_code *c, const char *text, uint32_t at)
{
    if (!c->problem) {
        c->problem = text;
        c->problem_at = at;
    }
    return false;
}
static bool flash(const xdc_avr_image *p, uint32_t at, size_t count, const uint8_t **out)
{
    if (!p || !p->code || p->address < XDC_AVR_FLASH) return false;
    const uint64_t address = (uint64_t)XDC_AVR_FLASH + at;
    if (address < p->address || address - p->address > p->size || count > p->size - (address - p->address)) return false;
    const size_t offset = (size_t)(address - p->address);
    if (p->valid)
        for (size_t i = 0; i < count; i++)
            if (!p->valid[offset + i]) return false;
    *out = p->code + offset;
    return true;
}
static bool is_tablejump(const xdc_avr_image *p, uint32_t at)
{
    const uint8_t *bytes;
    return flash(p, at, sizeof(tablejump2), &bytes) && !memcmp(bytes, tablejump2, sizeof(tablejump2));
}
static bool avr_decode(const avr_code *c, uint32_t at, avr_insn *x)
{
    const uint8_t *p;
    memset(x, 0, sizeof(*x));
    if ((at & 1) || !flash(c->program, at, 2, &p)) return false;
    const unsigned w = p[0] | (unsigned)p[1] << 8;
    const unsigned d5 = (w >> 4) & 31, r5 = (w & 15) | ((w >> 5) & 16), d4 = 16 + ((w >> 4) & 15), k8 = ((w >> 4) & 0xf0) | (w & 15);
    x->length = 2;
    x->span = 1;
    x->d = (uint8_t)d5;
    x->r = (uint8_t)r5;
    if (w == 0) x->op = O_NOP;
    else if ((w & 0xff00) == 0x0100) x->op = O_MOVW, x->d = (uint8_t)(((w >> 4) & 15) * 2), x->r = (uint8_t)((w & 15) * 2);
    else if ((w & 0xff00) == 0x0200) x->op = O_MULS, x->d = (uint8_t)d4, x->r = (uint8_t)(16 + (w & 15));
    else if ((w & 0xff88) == 0x0300) x->op = O_MULSU, x->d = (uint8_t)(16 + ((w >> 4) & 7)), x->r = (uint8_t)(16 + (w & 7));
    else if ((w & 0xff00) == 0x0300) return false; /* FMUL, FMULS, FMULSU */
    else if ((w & 0xc000) == 0x0000) {
        static const uint8_t ops[16] = {O_BAD, O_CPC, O_SBC, O_ADD, O_CPSE, O_CP, O_SUB, O_ADC, O_AND, O_EOR, O_OR, O_MOV, O_BAD, O_BAD, O_BAD, O_BAD};
        if ((w >> 12) == 3) x->op = O_CPI, x->d = (uint8_t)d4, x->k = (uint16_t)k8;
        else x->op = ops[(w >> 10) & 15];
    } else if ((w & 0xc000) == 0x4000) {
        static const uint8_t ops[4] = {O_SBCI, O_SUBI, O_ORI, O_ANDI};
        x->op = ops[(w >> 12) & 3], x->d = (uint8_t)d4, x->k = (uint16_t)k8;
    } else if ((w & 0xd000) == 0x8000) {
        x->op = w & 0x0200 ? O_ST : O_LD;
        x->r = w & 8 ? 28 : 30;
        x->mode = M_DISP;
        x->k = (uint16_t)(((w >> 8) & 0x20) | ((w >> 7) & 0x18) | (w & 7));
    } else if ((w & 0xfc00) == 0x9000) {
        const bool store = (w & 0x0200) != 0;
        switch (w & 15) {
            case 0:
                x->op = store ? O_STS : O_LDS;
                if (!flash(c->program, at, 4, &p)) return false;
                x->k = (uint16_t)(p[2] | (unsigned)p[3] << 8);
                x->length = 4;
                break;
            case 1: x->op = store ? O_ST : O_LD, x->r = 30, x->mode = M_POST; break;
            case 2: x->op = store ? O_ST : O_LD, x->r = 30, x->mode = M_PRE; break;
            case 9: x->op = store ? O_ST : O_LD, x->r = 28, x->mode = M_POST; break;
            case 10: x->op = store ? O_ST : O_LD, x->r = 28, x->mode = M_PRE; break;
            case 12: x->op = store ? O_ST : O_LD, x->r = 26, x->mode = M_DISP; break;
            case 13: x->op = store ? O_ST : O_LD, x->r = 26, x->mode = M_POST; break;
            case 14: x->op = store ? O_ST : O_LD, x->r = 26, x->mode = M_PRE; break;
            case 15: x->op = store ? O_PUSH : O_POP; break;
            default: return false; /* LPM, ELPM, XCH and the like. */
        }
    } else if ((w & 0xfe00) == 0x9400) {
        static const uint8_t ops[16] = {O_COM, O_NEG, O_SWAP, O_INC, O_BAD, O_ASR, O_LSR, O_ROR, O_BAD, O_BAD, O_DEC, O_BAD, O_BAD, O_BAD, O_BAD, O_BAD};
        if ((w & 15) == 8) {
            if ((w & 0x0100) == 0) x->op = w & 0x80 ? O_BCLR : O_BSET, x->k = (uint16_t)((w >> 4) & 7);
            else if (w == 0x9508) x->op = O_RET;
            else return false; /* RETI, SLEEP, BREAK, WDR, LPM, SPM */
        } else if ((w & 15) == 9) {
            if (w == 0x9409) x->op = O_IJMP;
            else if (w == 0x9509) x->op = O_ICALL;
            else return false;
            x->target = XDC_AVR_INDIRECT + at; /* The calls are told apart by their places. */
        } else if ((w & 14) == 12 || (w & 14) == 14) {
            if (!flash(c->program, at, 4, &p)) return false;
            const uint32_t k = ((uint32_t)((w >> 3) & 0x3e) | (w & 1)) << 16 | p[2] | (uint32_t)p[3] << 8;
            x->op = (w & 14) == 12 ? O_JMP : O_CALL;
            x->target = k * 2;
            x->length = 4;
        } else x->op = ops[w & 15];
    } else if ((w & 0xfe00) == 0x9600) {
        x->op = w & 0x0100 ? O_SBIW : O_ADIW;
        x->d = (uint8_t)(24 + ((w >> 4) & 3) * 2);
        x->k = (uint16_t)(((w >> 2) & 0x30) | (w & 15));
    } else if ((w & 0xfc00) == 0x9800) return false; /* CBI, SBIC, SBI, SBIS */
    else if ((w & 0xfc00) == 0x9c00) x->op = O_MUL;
    else if ((w & 0xf000) == 0xb000) x->op = w & 0x0800 ? O_OUT : O_IN, x->k = (uint16_t)(((w >> 5) & 0x30) | (w & 15)), x->r = (uint8_t)d5;
    else if ((w & 0xe000) == 0xc000) {
        const int32_t k = (int32_t)((w & 0xfff) ^ 0x800) - 0x800;
        x->op = w & 0x1000 ? O_CALL : O_JMP;
        x->target = (uint32_t)((int32_t)at + 2 + 2 * k);
    } else if ((w & 0xf000) == 0xe000) x->op = O_LDI, x->d = (uint8_t)d4, x->k = (uint16_t)k8;
    else if ((w & 0xf800) == 0xf000) {
        const int32_t k = (int32_t)(((w >> 3) & 0x7f) ^ 0x40) - 0x40;
        x->op = w & 0x0400 ? O_BRBC : O_BRBS;
        x->k = (uint16_t)(w & 7);
        x->target = (uint32_t)((int32_t)at + 2 + 2 * k);
    } else if ((w & 0xf808) == 0xf800) {
        static const uint8_t ops[4] = {O_BLD, O_BST, O_SBRC, O_SBRS};
        x->op = ops[(w >> 9) & 3];
        x->k = (uint16_t)(w & 7);
        x->r = (uint8_t)d5;
    } else return false;
    if (x->op == O_BAD) return false;
    if ((x->op == O_BRBS || x->op == O_BRBC) && (x->k == F_H || x->k == F_I)) return false;
    if (x->op == O_BSET && (x->k == F_H || x->k == F_I || x->k == F_S)) return false;
    if (x->op == O_BCLR && (x->k == F_H || x->k == F_S)) return false;
    if (x->op == O_CALL && x->target == at + x->length) x->op = O_ALLOC;
    return true;
}
static size_t avr_index(const avr_code *c, uint32_t at)
{
    if ((at & 1) || at / 2 >= c->words) return SIZE_MAX;
    return c->map[at / 2] == XDC_IR_NONE ? SIZE_MAX : c->map[at / 2];
}
static bool avr_enqueue(avr_code *c, uint32_t target, uint32_t source, bool leader)
{
    if ((target & 1) || target / 2 >= c->words || target < c->floor || target >= c->end) return avr_problem(c, "a branch leaves the function", source);
    if (c->map[target / 2] == XDC_IR_NONE) {
        if (c->count >= c->capacity) return avr_problem(c, "reachable instruction limit", source);
        c->map[target / 2] = (uint32_t)c->count;
        c->where[c->count++] = target;
    }
    if (leader) c->leader[c->map[target / 2]] = 1;
    return true;
}
/* The instructions an instruction may be followed by; the cases of a switch
 * are the lifter's and the walk's own to list. */
static unsigned avr_next(const avr_code *c, size_t i, uint32_t out[2])
{
    const avr_insn *x = c->insns + i;
    const uint32_t next = c->where[i] + x->length;
    avr_insn skipped;
    switch (x->op) {
        case O_RET:
        case O_TAIL:
        case O_SWITCH:
        case O_IJMP: return 0;
        case O_JMP:
            out[0] = x->target;
            return 1;
        case O_BRBS:
        case O_BRBC:
            out[0] = next, out[1] = x->target;
            return 2;
        case O_SBRC:
        case O_SBRS:
        case O_CPSE:
            out[0] = next;
            if (!avr_decode(c, next, &skipped)) return 1;
            out[1] = next + skipped.length;
            return 2;
        default:
            out[0] = next;
            return 1;
    }
}
static uint32_t case_target(const avr_code *c, const avr_insn *x, unsigned k)
{
    const uint8_t *p;
    if (!flash(c->program, x->target + 2 * k, 2, &p)) return UINT32_MAX;
    return (uint32_t)(p[0] | (unsigned)p[1] << 8) * 2;
}
/* JMP __tablejump2__ at i: the table and its bound. The index is compared
 * and then made the table's entry, in one of the compiler's ways:
 *     CPI rI,N; CPC rI+1,r1; BRLO here / BRSH away           a 16-bit index
 *     MOVW r30,rI; SBIW rI,N; BRLO here / BRSH away          the same, the copy in Z
 *     CPI rB,N; BRLO here / BRSH away                         an 8-bit index, then
 *         MOV r30,rB; LDI r31,0  or  MOV r30,rB; ADD rB,rB; SBC r31,r31 (N <= 128)
 *     here: SUBI rI,lo8(-T); SBCI rI+1,hi8(-T); [MOVW r30,rI;] JMP
 * with nothing else coming to the lines after the branch. */
static bool avr_switch(avr_code *c, size_t i)
{
    avr_insn *x = c->insns + i;
    const uint32_t at = c->where[i];
    /* The index is moved to Z after the table is added, or is in Z already. */
    size_t m = avr_index(c, at - 2);
    if (at < c->start + 6 || m == SIZE_MAX || c->leader[i]) return false;
    const bool moved = c->insns[m].op == O_MOVW;
    const uint32_t first = at - (moved ? 6 : 4);
    const size_t s2 = avr_index(c, first + 2), s1 = avr_index(c, first);
    if (s2 == SIZE_MAX || s1 == SIZE_MAX || (moved && c->leader[m]) || c->leader[s2]) return false;
    const avr_insn *b = c->insns + s2, *a = c->insns + s1;
    const unsigned index = moved ? c->insns[m].r : 30;
    if ((moved && c->insns[m].d != 30) || a->op != O_SUBI || b->op != O_SBCI || a->d != index || b->d != index + 1) return false;
    const unsigned table = (0x10000u - (a->k | (unsigned)b->k << 8)) & 0xffff;
    /* A byte widened into Z just before. */
    uint32_t head = first;
    int byte = -1;
    bool sign = false;
    if (index == 30 && first >= c->start + 4 && !c->leader[s1]) {
        const size_t p1 = avr_index(c, first - 2), p2 = avr_index(c, first - 4), p3 = first >= c->start + 6 ? avr_index(c, first - 6) : SIZE_MAX;
        if (p1 != SIZE_MAX && p2 != SIZE_MAX && c->insns[p1].op == O_LDI && c->insns[p1].d == 31 && c->insns[p1].k == 0 && c->insns[p2].op == O_MOV && c->insns[p2].d == 30 && !c->leader[p1])
            byte = c->insns[p2].r, head = first - 4;
        else if (p1 != SIZE_MAX && p2 != SIZE_MAX && p3 != SIZE_MAX && c->insns[p1].op == O_SBC && c->insns[p1].d == 31 && c->insns[p1].r == 31 && c->insns[p2].op == O_ADD &&
                 c->insns[p2].d == c->insns[p2].r && c->insns[p3].op == O_MOV && c->insns[p3].d == 30 && c->insns[p3].r == c->insns[p2].d && !c->leader[p1] && !c->leader[p2])
            byte = c->insns[p3].r, head = first - 6, sign = true;
        if (byte >= 30) return false;
    }
    /* The one way to the head. */
    size_t from = SIZE_MAX;
    unsigned ways = 0;
    for (size_t j = 0; j < c->count; j++) {
        uint32_t next[2];
        const unsigned n = avr_next(c, j, next);
        for (unsigned k = 0; k < n; k++)
            if (next[k] == head) from = j, ways++;
    }
    if (ways != 1 || head == c->start) return false;
    const avr_insn *br = c->insns + from;
    const uint32_t bat = c->where[from];
    /* Carry set is "lower": BRLO comes here when taken, BRSH when not. */
    if (!((br->op == O_BRBS && br->k == F_C && br->target == head && bat + 2 != head) || (br->op == O_BRBC && br->k == F_C && bat + 2 == head && br->target != head))) return false;
    const size_t c2 = avr_index(c, bat - 2), c1 = bat >= c->start + 4 ? avr_index(c, bat - 4) : SIZE_MAX;
    if (bat < c->start + 2 || c2 == SIZE_MAX || c->leader[from]) return false;
    unsigned bound = 0;
    if (byte >= 0) {
        const avr_insn *cp = c->insns + c2;
        if (cp->op != O_CPI || cp->d != (unsigned)byte || !cp->k || (sign && cp->k > 128)) return false;
        bound = cp->k;
    } else {
        if (c1 == SIZE_MAX || c->leader[c2]) return false;
        const avr_insn *hi = c->insns + c2, *lo = c->insns + c1;
        if (lo->op == O_CPI && hi->op == O_CPC && lo->d == index && hi->d == index + 1 && hi->r == 1 && lo->k) {
            /* r1 must be the zero the compiler keeps there: the walk sees to it. */
            if (c->zero_count == sizeof(c->zero_at) / sizeof(*c->zero_at)) return false;
            c->zero_at[c->zero_count++] = (uint32_t)c2;
            bound = lo->k;
        } else if (lo->op == O_MOVW && lo->d == 30 && index == 30 && !moved && hi->op == O_SBIW && hi->d == lo->r && hi->d != 30 && hi->k) bound = hi->k;
        else return false;
    }
    for (unsigned k = 0; k < bound; k++) {
        const uint32_t to = case_target(c, &(avr_insn){.target = table * 2}, k);
        if (to == UINT32_MAX || to < c->floor || to >= c->end) return false;
    }
    x->op = O_SWITCH;
    x->k = (uint16_t)bound;
    x->target = table * 2;
    return true;
}
static bool avr_walk(avr_code *c, size_t limit)
{
    /* Program memory up to the end of what is given: a lone function's bytes are not at its start. */
    c->words = c->program->address >= XDC_AVR_FLASH ? (size_t)((c->program->address - XDC_AVR_FLASH + c->program->size) / 2) : 0;
    if (c->program->address < XDC_AVR_FLASH || c->words > 0x100000 || c->start >= c->end || (c->start & 1)) return avr_problem(c, "address outside program memory", c->start);
    c->capacity = c->words < limit ? c->words : limit;
    c->insns = calloc(c->capacity + 1, sizeof(*c->insns));
    c->where = calloc(c->capacity + 1, sizeof(*c->where));
    c->states = calloc(c->capacity + 1, sizeof(*c->states));
    c->leader = calloc(c->capacity + 1, 1);
    c->nofuse = calloc(c->capacity + 1, 1);
    c->live = calloc(c->capacity + 1, sizeof(*c->live));
    c->after = calloc(c->capacity + 1, sizeof(*c->after));
    c->sums = calloc(c->capacity + 1, sizeof(*c->sums));
    c->summed = calloc(c->capacity + 1, 1);
    c->map = malloc((c->words + 1) * sizeof(*c->map));
    if (!c->insns || !c->where || !c->states || !c->leader || !c->nofuse || !c->live || !c->after || !c->sums || !c->summed || !c->map) return false;
    for (size_t i = 0; i <= c->words; i++) c->map[i] = XDC_IR_NONE;
    if (!avr_enqueue(c, c->start, c->start, false)) return false;
    size_t done = 0;
    for (;;) {
        for (size_t i = done; i < c->count; i++) {
            const uint32_t at = c->where[i];
            avr_insn *x = c->insns + i;
            uint32_t next[2];
            if (!avr_decode(c, at, x)) return avr_problem(c, "an instruction this decompiler does not describe", at);
            if (x->op == O_BCLR && x->k == F_I) {
                /* CLI: only between the reading of SREG and the writing of the stack pointer. */
                avr_insn before;
                if (at < 2 || !avr_decode(c, at - 2, &before) || before.op != O_IN || before.k != 0x3f) return avr_problem(c, "interrupts are disabled", at);
            }
            if (x->op == O_JMP && (x->target < c->floor || x->target >= c->end || is_tablejump(c->program, x->target))) {
                if (is_tablejump(c->program, x->target)) continue; /* Resolved below, when all that comes to it is known. */
                if (!c->strict) return avr_problem(c, "a branch leaves the function", at);
                x->op = O_TAIL;
            }
            const unsigned n = avr_next(c, i, next);
            if ((x->op == O_SBRC || x->op == O_SBRS || x->op == O_CPSE) && n != 2) return avr_problem(c, "an instruction this decompiler does not describe", at + 2);
            for (unsigned k = 0; k < n; k++)
                if (!avr_enqueue(c, next[k], at, k == 1 || x->op == O_JMP)) return x->op == O_JMP || k ? false : avr_problem(c, "missing instruction after fallthrough", at);
        }
        const size_t before = c->count;
        done = c->count;
        for (size_t i = 0; i < before; i++) {
            avr_insn *x = c->insns + i;
            if (x->op != O_JMP || !is_tablejump(c->program, x->target) || x->target == c->where[i]) continue;
            if (!avr_switch(c, i)) continue;
            for (unsigned k = 0; k < x->k; k++)
                if (!avr_enqueue(c, case_target(c, x, k), c->where[i], true)) return false;
        }
        if (c->count == before) break;
    }
    for (size_t i = 0; i < c->count; i++) {
        if (c->insns[i].op == O_JMP && is_tablejump(c->program, c->insns[i].target)) return avr_problem(c, "a switch whose bound is not found", c->where[i]);
        if (c->insns[i].length == 4 && c->map[c->where[i] / 2 + 1] != XDC_IR_NONE) return avr_problem(c, "overlapping instructions", c->where[i]);
    }
    return true;
}

/* ---- instructions that are one operation ---------------------------------- */
/* The instruction that follows i with nothing else coming to it, or NONE. */
static size_t follows(const avr_code *c, size_t i)
{
    const avr_insn *x = c->insns + i;
    switch (x->op) {
        case O_RET: case O_TAIL: case O_SWITCH: case O_IJMP: case O_ICALL: case O_JMP: case O_BRBS: case O_BRBC: case O_SBRC: case O_SBRS: case O_CPSE: case O_CALL: return SIZE_MAX;
        default: break;
    }
    const size_t j = avr_index(c, c->where[i] + x->length);
    return j == SIZE_MAX || c->leader[j] ? SIZE_MAX : j;
}
static void absorb(avr_code *c, size_t i, unsigned count)
{
    size_t j = i;
    c->insns[i].span = (uint8_t)count;
    for (unsigned k = 1; k < count; k++) {
        j = follows(c, j);
        c->insns[j].op = O_ABSORBED;
    }
}
/* No register a byte writes is read by a later byte. */
static bool bytes_apart(const avr_insn *w, bool right)
{
    for (unsigned i = 0; i < w->n; i++)
        for (unsigned j = i + 1; j < w->n; j++) {
            if (w->a[i] == w->a[j]) return false;
            if (right && !(w->bimm >> j & 1) && w->b[j] == w->a[i]) return false;
        }
    return true;
}
static void avr_fuse(avr_code *c)
{
    for (size_t i = 0; i < c->count; i++) {
        avr_insn *x = c->insns + i, w = *x;
        size_t at[8];
        unsigned n = 1;
        if (x->op == O_ABSORBED) continue;
        /* A skip executes the instruction after it or not: that one stands alone. */
        at[0] = i;
        while (n < 8 && (at[n] = follows(c, at[n - 1])) != SIZE_MAX) n++;
#define X(k) (c->insns + at[k])
        /* 16-bit products (mulhi3 of avr-gcc). */
        if (n >= 7 && x->op == O_MUL && X(1)->op == O_MOVW && X(1)->r == 0 && X(2)->op == O_MUL && X(3)->op == O_ADD && X(3)->r == 0 && X(3)->d == X(1)->d + 1 && X(4)->op == O_MUL &&
            X(5)->op == O_ADD && X(5)->r == 0 && X(5)->d == X(3)->d && X(6)->op == O_EOR && X(6)->d == 1 && X(6)->r == 1) {
            /* x = lo(x->d or r), y: the two cross products are lo * hi both ways. */
            for (unsigned swap = 0; swap < 2; swap++) {
                const unsigned p = swap ? x->r : x->d, q = swap ? x->d : x->r;
                if ((p & 1) || (q & 1)) continue;
                bool one = false, two = false;
                for (unsigned k = 2; k <= 4; k += 2) {
                    const unsigned u = X(k)->d, v = X(k)->r;
                    if ((u == p && v == q + 1) || (v == p && u == q + 1)) one = true;
                    else if ((u == p + 1 && v == q) || (v == p + 1 && u == q)) two = true;
                }
                const unsigned d = X(1)->d;
                if (p == q || !one || !two || d == p || d == q || d < 2 || p < 2 || q < 2) continue;
                w.op = O_MUL16, w.n = 2;
                w.a[0] = (uint8_t)d, w.a[1] = (uint8_t)(d + 1), w.b[0] = (uint8_t)p, w.b[1] = (uint8_t)(p + 1), w.b[2] = (uint8_t)q, w.b[3] = (uint8_t)(q + 1);
                *x = w;
                absorb(c, i, 7);
                break;
            }
            if (x->op == O_MUL16) continue;
        }
        if (n >= 6 && x->op == O_MUL && x->d == x->r && !(x->d & 1) && x->d >= 2 && X(1)->op == O_MOVW && X(1)->r == 0 && X(2)->op == O_MUL &&
            ((X(2)->d == x->d && X(2)->r == x->d + 1) || (X(2)->r == x->d && X(2)->d == x->d + 1)) && X(3)->op == O_ADD && X(3)->r == 0 && X(3)->d == X(1)->d + 1 && X(4)->op == O_ADD &&
            X(4)->r == 0 && X(4)->d == X(3)->d && X(5)->op == O_EOR && X(5)->d == 1 && X(5)->r == 1 && X(1)->d != x->d && X(1)->d >= 2) {
            w.op = O_MUL16, w.n = 2;
            w.a[0] = X(1)->d, w.a[1] = (uint8_t)(X(1)->d + 1), w.b[0] = w.b[2] = x->d, w.b[1] = w.b[3] = (uint8_t)(x->d + 1);
            *x = w;
            absorb(c, i, 6);
            continue;
        }
        if (n >= 5 && x->op == O_MUL && X(1)->op == O_MOVW && X(1)->r == 0 && X(2)->op == O_MUL && X(3)->op == O_ADD && X(3)->r == 0 && X(3)->d == X(1)->d + 1 && X(4)->op == O_EOR &&
            X(4)->d == 1 && X(4)->r == 1) {
            for (unsigned swap = 0; swap < 2; swap++) {
                const unsigned byte = swap ? x->r : x->d, lo = swap ? x->d : x->r, d = X(1)->d;
                if ((lo & 1) || lo < 2 || d < 2 || d == lo || byte == d || byte == d + 1 || byte < 2 || byte == lo || byte == lo + 1) continue;
                if (!((X(2)->d == byte && X(2)->r == lo + 1) || (X(2)->r == byte && X(2)->d == lo + 1))) continue;
                w.op = O_MUL16C, w.n = 2;
                w.a[0] = (uint8_t)d, w.a[1] = (uint8_t)(d + 1), w.b[0] = (uint8_t)lo, w.b[1] = (uint8_t)(lo + 1), w.b[2] = (uint8_t)byte;
                *x = w;
                absorb(c, i, 5);
                break;
            }
            if (x->op == O_MUL16C) continue;
        }
        /* -x: NEG hi; NEG lo; SBC hi,r1, and for four bytes COM, COM, COM, NEG, SBCI -1 three times. */
        if (n >= 3 && x->op == O_NEG && X(1)->op == O_NEG && X(2)->op == O_SBC && X(2)->r == 1 && X(2)->d == x->d && X(1)->d + 1 == x->d && !(X(1)->d & 1) && X(1)->d >= 2) {
            w.op = O_WNEG, w.n = 2, w.a[0] = X(1)->d, w.a[1] = x->d;
            *x = w;
            absorb(c, i, 3);
            continue;
        }
        if (n >= 7 && x->op == O_COM && X(1)->op == O_COM && X(2)->op == O_COM && X(3)->op == O_NEG && X(4)->op == O_SBCI && X(5)->op == O_SBCI && X(6)->op == O_SBCI && X(4)->k == 0xff &&
            X(5)->k == 0xff && X(6)->k == 0xff && !(X(3)->d & 1) && X(3)->d >= 2 && X(2)->d == X(3)->d + 1 && X(1)->d == X(3)->d + 2 && x->d == X(3)->d + 3 && X(4)->d == X(2)->d &&
            X(5)->d == X(1)->d && X(6)->d == x->d) {
            w.op = O_WNEG, w.n = 4;
            for (unsigned k = 0; k < 4; k++) w.a[k] = (uint8_t)(X(3)->d + k);
            *x = w;
            absorb(c, i, 7);
            continue;
        }
        /* Addition, subtraction and comparison with the carry handed on. */
        if ((x->op == O_ADD || x->op == O_SUB || x->op == O_SUBI || x->op == O_CP || x->op == O_CPI) && !(x->op == O_SUB && x->d == x->r)) {
            const unsigned kind = x->op == O_ADD ? W_ADD : x->op == O_CP || x->op == O_CPI ? W_CMP : W_SUB;
            unsigned bytes = 1;
            w.bimm = 0;
            w.a[0] = x->d;
            if (x->op == O_SUBI || x->op == O_CPI) w.imm[0] = (uint8_t)x->k, w.bimm = 1;
            else w.b[0] = x->r;
            while (bytes < 4 && bytes < n) {
                const avr_insn *y = X(bytes);
                const bool fits = kind == W_ADD ? y->op == O_ADC : kind == W_CMP ? y->op == O_CPC : (y->op == O_SBC && y->d != y->r) || y->op == O_SBCI;
                if (!fits) break;
                w.a[bytes] = y->d;
                if (y->op == O_SBCI) w.imm[bytes] = (uint8_t)y->k, w.bimm |= (uint8_t)(1u << bytes);
                else w.b[bytes] = y->r;
                bytes++;
            }
            if (bytes == 3) bytes = 2;
            w.n = (uint8_t)bytes;
            if (bytes >= 2) {
                if (bytes == 2) w.bimm &= 3;
                if (kind == W_CMP || bytes_apart(&w, true)) {
                    w.op = O_WARITH, w.wop = (uint8_t)kind;
                    *x = w;
                    absorb(c, i, bytes);
                    continue;
                }
            }
            w = *x;
        }
        /* The same logical operation, or the same move, on neighbouring registers. */
        if ((x->op == O_AND || x->op == O_OR || x->op == O_EOR || x->op == O_ANDI || x->op == O_ORI || x->op == O_COM || x->op == O_LDI || x->op == O_MOV) && !(x->d & 1) && x->d >= 2) {
            const bool immediate = x->op == O_ANDI || x->op == O_ORI || x->op == O_LDI, unary = x->op == O_COM;
            unsigned bytes = 0;
            w.bimm = 0;
            while (bytes < 4 && bytes < n && X(bytes)->op == x->op && X(bytes)->d == x->d + bytes) {
                w.a[bytes] = X(bytes)->d;
                if (immediate) w.imm[bytes] = (uint8_t)X(bytes)->k, w.bimm |= (uint8_t)(1u << bytes);
                else w.b[bytes] = unary ? X(bytes)->d : X(bytes)->r;
                bytes++;
            }
            if (bytes == 3) bytes = 2;
            w.n = (uint8_t)bytes;
            if (bytes == 2) w.bimm &= 3;
            if (bytes >= 2 && bytes_apart(&w, !immediate && !unary)) {
                w.op = O_WLOGIC, w.wop = x->op;
                *x = w;
                absorb(c, i, bytes);
                continue;
            }
            w = *x;
        }
        /* A shift right by one bit: LSR or ASR of the highest byte, ROR of those below. */
        if ((x->op == O_LSR || x->op == O_ASR) && n >= 2) {
            unsigned bytes = 1;
            while (bytes < 4 && bytes < n && X(bytes)->op == O_ROR && X(bytes)->d + bytes == x->d) bytes++;
            if (bytes == 3) bytes = 2;
            if (bytes >= 2 && !((x->d + 1 - bytes) & 1) && x->d + 1 - bytes >= 2) {
                w.op = O_WSHR, w.wop = x->op, w.n = (uint8_t)bytes;
                for (unsigned k = 0; k < bytes; k++) w.a[k] = (uint8_t)(x->d + 1 - bytes + k);
                *x = w;
                absorb(c, i, bytes);
                continue;
            }
        }
        /* Bytes of one value in memory, lowest first. */
        if ((x->op == O_LD || x->op == O_ST || x->op == O_LDS || x->op == O_STS) && x->mode != M_PRE && n >= 2 && !c->nofuse[i]) {
            const bool load = x->op == O_LD || x->op == O_LDS, direct = x->op == O_LDS || x->op == O_STS;
            unsigned bytes = 1, gain = x->mode == M_POST ? 1 : 0;
            bool stop = false;
            w.bimm = 0;
            w.a[0] = w.b[0] = x->d;
            while (!stop && bytes < 4 && bytes < n) {
                const avr_insn *y = X(bytes);
                if (y->op != x->op || (load && y->d != x->d + bytes)) break;
                if (direct) {
                    if (y->k != x->k + bytes) break;
                } else if (y->r != x->r) break;
                else if (x->mode == M_POST) {
                    /* The last byte may leave the pointer where it is. */
                    if (y->mode == M_POST) gain++;
                    else if (y->mode == M_DISP && y->k == 0) stop = true;
                    else break;
                } else if (y->mode != M_DISP || y->k != x->k + bytes) break;
                w.a[bytes] = w.b[bytes] = y->d;
                bytes++;
            }
            if (bytes == 3) bytes = 2, gain = gain > 2 ? 2 : gain, stop = false;
            bool fine = bytes >= 2 && (!load || (!(x->d & 1) && x->d >= 2));
            /* The pointer is not among the registers loaded, nor (as it moves) among those stored. */
            for (unsigned k = 0; fine && k < bytes && !direct; k++)
                if ((load || x->mode == M_POST) && (w.a[k] == x->r || w.a[k] == x->r + 1)) fine = false;
            /* With three bytes fused as two, the pointer has moved past two only. */
            if (fine && x->mode == M_POST && gain != bytes && gain != bytes - 1) fine = false;
            if (fine) {
                w.op = load ? O_WLOAD : O_WSTORE, w.wop = x->op, w.n = (uint8_t)bytes, w.k2 = (uint16_t)gain;
                *x = w;
                absorb(c, i, bytes);
                continue;
            }
        }
#undef X
    }
}

/* ---- what the registers hold ---------------------------------------------- */
static bool avr_summarize(const xdc_avr_image *program, uint32_t target, avr_chain *up, unsigned *budget, avr_summary *out);
static bool frame_kind(const avr_value *v)
{
    return v->kind == V_FLO || v->kind == V_FHI || v->kind == V_POISON || v->kind == V_DLO || v->kind == V_DHI;
}
static bool frame_pair(const avr_state *s, unsigned lo, int32_t *at)
{
    if (s->r[lo].kind != V_FLO || s->r[lo + 1].kind != V_FHI || s->r[lo].at != s->r[lo + 1].at) return false;
    *at = s->r[lo].at;
    return true;
}
/* A pair that points into the frame somewhere: what a loop walks an array with. */
static bool moving_pair(const avr_state *s, unsigned lo)
{
    return s->r[lo].kind == V_DLO && s->r[lo + 1].kind == V_DHI && s->r[lo].tag == s->r[lo + 1].tag;
}
/* Either: the lifter holds its 32-bit address in the pair's variable. */
static bool address_pair(const avr_state *s, unsigned lo)
{
    int32_t at;
    return !(lo & 1) && lo >= 2 && (frame_pair(s, lo, &at) || moving_pair(s, lo));
}
static void put_moving(avr_state *s, unsigned lo, uint32_t tag)
{
    s->r[lo] = (avr_value){V_DLO, 0, 0, tag};
    s->r[lo + 1] = (avr_value){V_DHI, 0, 0, tag};
    s->used &= ~(UINT32_C(3) << lo);
}
/* The register is read as a number: of a whole address of the frame the variable has it. */
static bool num(avr_code *c, avr_state *s, unsigned r, uint32_t where)
{
    const avr_value *v = s->r + r;
    if (frame_kind(v) && c->strict && !address_pair(s, r & ~1u)) return avr_problem(c, "the address of a local is used as a number", where);
    if (v->kind == V_SREG && c->strict) return avr_problem(c, "the status register is used as a number", where);
    if (v->kind == V_ENTRY) c->inputs |= UINT32_C(1) << v->q;
    if (v->kind == V_CONST && v->q) c->needs_zero = true;
    if (frame_kind(v) || v->kind == V_NEAR) c->escapes = true;
    s->used |= UINT32_C(1) << r;
    return true;
}
static void put(avr_state *s, unsigned r, uint8_t kind, int at)
{
    s->r[r] = (avr_value){kind, 0, (int16_t)at};
    s->used &= ~(UINT32_C(1) << r);
}
/* A copy: what a register holds goes with it, but an incoming value, which is then read. */
static bool copy(avr_code *c, avr_state *s, unsigned d, unsigned r, uint32_t where)
{
    const avr_value v = s->r[r];
    if (v.kind == V_ENTRY || v.kind == V_ANY || v.kind == V_NEAR || v.kind == V_DLO || v.kind == V_DHI) {
        if (!num(c, s, r, where)) return false;
        put(s, d, V_ANY, 0);
    } else {
        s->r[d] = v;
        s->used &= ~(UINT32_C(1) << d);
    }
    return true;
}
static void forget_cell(avr_state *s, int32_t at, unsigned bytes)
{
    unsigned kept = 0;
    for (unsigned i = 0; i < s->held; i++)
        if (s->cell[i].at < at || s->cell[i].at >= at + (int32_t)bytes) s->cell[kept++] = s->cell[i];
    s->held = (uint8_t)kept;
}
static void forget_below(avr_state *s)
{
    unsigned kept = 0;
    for (unsigned i = 0; i < s->held; i++)
        if (s->cell[i].at > s->sp) s->cell[kept++] = s->cell[i];
    s->held = (uint8_t)kept;
}
/* Bytes at the address the pair r holds (moved by k) are read or written.
 * *frame: they are a cell of the frame, at *at from the incoming stack pointer. */
static bool through(avr_code *c, avr_state *s, const avr_insn *x, unsigned bytes, bool write, uint32_t where, bool *frame, int32_t *at)
{
    const int32_t disp = x->mode == M_DISP ? (int32_t)x->k : x->mode == M_PRE ? -1 : 0;
    *frame = false;
    if (frame_pair(s, x->r, at)) {
        *frame = true;
        *at += disp;
        /* Above the frame are the return address and the arguments the caller pushed. */
        if (*at + (int32_t)bytes - 1 > 0) return avr_problem(c, "an argument on the stack", where);
        if (*at <= s->sp) return avr_problem(c, "an access below the stack pointer", where);
        if (write) forget_cell(s, *at, bytes);
        /* A register kept there is no value of the function's own. */
        for (unsigned k = 0; k < s->held; k++)
            if (s->cell[k].at >= *at && s->cell[k].at < *at + (int32_t)bytes) return avr_problem(c, "a saved register is read from the frame", where);
        return true;
    }
    if ((frame_kind(s->r + x->r) || frame_kind(s->r + x->r + 1)) && !moving_pair(s, x->r)) return avr_problem(c, c->strict ? "an address that is the frame's on one path only" : "a stack address it cannot follow", where);
    return num(c, s, x->r, where) && num(c, s, x->r + 1u, where);
}
/* The base register after the access. */
static void moved(avr_state *s, const avr_insn *x, bool frame, int by)
{
    if (!by) return;
    if (frame) {
        s->r[x->r].at = (int16_t)(s->r[x->r].at + by);
        s->r[x->r + 1].at = (int16_t)(s->r[x->r + 1].at + by);
    } else if (moving_pair(s, x->r)) {
        /* It stays in the array it is in. */
    } else {
        put(s, x->r, V_ANY, 0);
        put(s, x->r + 1u, V_ANY, 0);
    }
}
static bool zero_r1(avr_code *c, const avr_state *s, uint32_t where)
{
    if (s->r[1].kind == V_CONST && s->r[1].q) c->needs_zero = true;
    return s->r[1].kind == V_CONST && s->r[1].at == 0 ? true : avr_problem(c, "r1 is not zero where the compiler's code takes it to be", where);
}
static bool avr_called(avr_code *c, size_t i, avr_summary *out)
{
    if (c->insns[i].op == O_ICALL || c->insns[i].op == O_IJMP) {
        /* Nobody knows what it takes: it gets every register an argument may be in, as the machine gives it, and may leave
         * a result in any that one is returned in. The rest is the compiler's convention. */
        c->sums[i] = (avr_summary){.complete = true, .returns = true, .inputs = UINT32_C(0xc0000000) | ARG_REGS, .written = UINT32_C(0xcffc0001), .needs_zero = true};
        c->summed[i] = 1;
    }
    if (!c->summed[i]) {
        if (!avr_summarize(c->program, c->insns[i].target, c->chain, c->budget, c->sums + i)) return false;
        c->summed[i] = 1;
    }
    *out = c->sums[i];
    return true;
}
/* The return: what the caller gets back. */
static bool returned(avr_code *c, const avr_state *s, uint32_t where)
{
    if (s->sp != 0) return avr_problem(c, "a return with the function's own pushes on the stack", where);
    if (c->strict && !zero_r1(c, s, where)) return false;
    for (unsigned r = 0; r < 32; r++) {
        const bool kept = (r == 1 && s->r[1].kind == V_CONST && s->r[1].at == 0) || (s->r[r].kind == V_ENTRY && s->r[r].q == r);
        if (!kept) c->written |= UINT32_C(1) << r;
        if (!kept && c->strict && (SAVED_REGS >> r & 1)) return avr_problem(c, "a register the caller keeps is not restored", where);
    }
    if (!(s->r[1].kind == V_CONST && s->r[1].at == 0 && !s->r[1].q)) c->other_r1 = true;
    c->returns = true;
    return true;
}
/* Every byte of the function is an instruction the walk has come to: no case of a switch is left that a jump through a
 * register might lead to, so it is the call of another function in place of a return. */
static bool avr_covered(const avr_code *c)
{
    uint32_t at = c->start;
    while (at < c->end) {
        const size_t i = avr_index(c, at);
        if (i == SIZE_MAX) return false;
        at += c->insns[i].length;
    }
    return true;
}
static void avr_rw(avr_code *c, size_t i, uint32_t *reads, uint32_t *writes);
static bool avr_step_(avr_code *c, size_t i, avr_state *s, bool *leaves);
/* One instruction. False with no problem set only when memory ran out. */
static bool avr_step(avr_code *c, size_t i, avr_state *s, bool *leaves)
{
    const avr_insn *x = c->insns + i;
    int zreg = s->zreg;
    if (!avr_step_(c, i, s, leaves)) return false;
    switch (x->op) {
        case O_DEC: case O_INC: case O_SUBI: case O_ANDI: case O_ORI: case O_AND: case O_OR: case O_EOR: case O_COM: case O_SUB: case O_ADD: zreg = x->d; break;
        case O_CPI: zreg = x->k ? -1 : x->d; break;
        case O_NOP: case O_ABSORBED: case O_MOVW: case O_MOV: case O_LDI: case O_LD: case O_ST: case O_LDS: case O_STS: case O_PUSH: case O_POP: case O_IN: case O_BRBS: case O_BRBC: case O_JMP:
        case O_SBRC: case O_SBRS: case O_CPSE: case O_BLD: case O_BST: case O_SWAP: case O_WLOAD: case O_WSTORE: case O_ALLOC: {
            uint32_t reads, writes;
            avr_rw(c, i, &reads, &writes);
            if (zreg >= 0 && (writes >> zreg & 1)) zreg = -1;
            break;
        }
        default: zreg = -1; break;
    }
    s->zreg = (int8_t)zreg;
    return true;
}
/* p + n, n + p or p - n of a pair p with an address of the frame and a number n: 1 when p is the left operand, 2 the right one. */
static unsigned address_arithmetic(const avr_state *s, const avr_insn *x)
{
    if (x->op != O_WARITH || x->n != 2 || x->wop == W_CMP || (x->a[0] & 1) || x->a[1] != x->a[0] + 1 || x->a[0] < 2) return 0;
    const bool left = address_pair(s, x->a[0]), right = !(x->bimm & 3) && x->b[1] == x->b[0] + 1 && address_pair(s, x->b[0]);
    /* The other operand has no half of an address either. */
    if (left && !right && ((x->bimm & 1) || !frame_kind(s->r + x->b[0])) && ((x->bimm & 2) || !frame_kind(s->r + x->b[1]))) return 1;
    if (right && !left && x->wop == W_ADD && !frame_kind(s->r + x->a[0]) && !frame_kind(s->r + x->a[1])) return 2;
    return 0;
}
static bool avr_step_(avr_code *c, size_t i, avr_state *s, bool *leaves)
{
    const avr_insn *x = c->insns + i;
    const uint32_t where = c->where[i];
    int32_t at;
    bool frame;
    *leaves = false;
    switch (x->op) {
        case O_NOP:
        case O_ABSORBED: return true;
        case O_MOVW:
            if (moving_pair(s, x->r)) {
                put_moving(s, x->d, s->r[x->r].tag);
                return true;
            }
            return copy(c, s, x->d, x->r, where) && copy(c, s, x->d + 1u, x->r + 1u, where);
        case O_MOV: return copy(c, s, x->d, x->r, where);
        case O_LDI:
            put(s, x->d, V_CONST, x->k);
            return true;
        case O_EOR:
            if (x->d == x->r) {
                put(s, x->d, V_CONST, 0);
                return true;
            }
            /* fallthrough */
        case O_ADD: case O_ADC: case O_SUB: case O_SBC: case O_AND: case O_OR:
            /* r - r is 0, and with the carry 0 or -1, whatever r holds. */
            if ((x->op == O_SUB || x->op == O_SBC) && x->d == x->r) {
                put(s, x->d, V_ANY, 0);
                return true;
            }
            if (!num(c, s, x->d, where) || !num(c, s, x->r, where)) return false;
            put(s, x->d, V_ANY, 0);
            return true;
        case O_CP: case O_CPC: case O_CPSE: return num(c, s, x->d, where) && num(c, s, x->r, where);
        case O_CPI: case O_BST: case O_SBRC: case O_SBRS: return num(c, s, x->op == O_CPI ? x->d : x->r, where);
        case O_SBCI: case O_SUBI: case O_ORI: case O_ANDI: case O_COM: case O_NEG: case O_SWAP: case O_INC: case O_ASR: case O_LSR: case O_ROR: case O_DEC:
            if (!num(c, s, x->d, where)) return false;
            put(s, x->d, V_ANY, 0);
            return true;
        case O_BLD:
            if (!num(c, s, x->r, where)) return false;
            put(s, x->r, V_ANY, 0);
            return true;
        case O_MUL: case O_MULS: case O_MULSU:
            if (!num(c, s, x->d, where) || !num(c, s, x->r, where)) return false;
            put(s, 0, V_ANY, 0);
            put(s, 1, V_ANY, 0);
            return true;
        case O_ADIW:
        case O_SBIW:
            if (frame_pair(s, x->d, &at)) {
                at += x->op == O_ADIW ? (int32_t)x->k : -(int32_t)x->k;
                s->r[x->d].at = s->r[x->d + 1].at = (int16_t)at;
                return true;
            }
            if (moving_pair(s, x->d)) return true;
            if (!num(c, s, x->d, where) || !num(c, s, x->d + 1u, where)) return false;
            put(s, x->d, V_ANY, 0);
            put(s, x->d + 1u, V_ANY, 0);
            return true;
        case O_LD:
            if (!through(c, s, x, 1, false, where, &frame, &at)) return false;
            moved(s, x, frame, x->mode == M_POST ? 1 : x->mode == M_PRE ? -1 : 0);
            put(s, x->d, V_ANY, 0);
            return true;
        case O_ST:
            if (!num(c, s, x->d, where) || !through(c, s, x, 1, true, where, &frame, &at)) return false;
            moved(s, x, frame, x->mode == M_POST ? 1 : x->mode == M_PRE ? -1 : 0);
            return true;
        case O_WLOAD:
            if (x->wop == O_LD) {
                if (!through(c, s, x, x->n, false, where, &frame, &at)) return false;
                moved(s, x, frame, x->k2);
            }
            for (unsigned k = 0; k < x->n; k++) put(s, x->a[k], V_ANY, 0);
            return true;
        case O_WSTORE:
            for (unsigned k = 0; k < x->n; k++)
                if (!num(c, s, x->b[k], where)) return false;
            if (x->wop == O_ST) {
                if (!through(c, s, x, x->n, true, where, &frame, &at)) return false;
                moved(s, x, frame, x->k2);
            }
            return true;
        case O_LDS:
            put(s, x->d, V_ANY, 0);
            return true;
        case O_STS:
            return num(c, s, x->d, where);
        case O_PUSH:
            if (frame_kind(s->r + x->d)) {
                if (!num(c, s, x->d, where)) return false;
            } else if (s->r[x->d].kind == V_ENTRY) {
                if (s->held == AVR_CELLS) return avr_problem(c, "more registers pushed than this follows", where);
                s->cell[s->held].at = (int16_t)s->sp;
                s->cell[s->held++].v = s->r[x->d];
            } else if (!num(c, s, x->d, where)) return false;
            else s->pushed = s->sp;
            s->sp -= 1;
            if (s->sp < -30000) return avr_problem(c, "a frame too large", where);
            return true;
        case O_POP:
            s->sp += 1;
            if (s->sp > 0) return avr_problem(c, "a pop of what the function did not push", where);
            put(s, x->d, V_ANY, 0);
            for (unsigned k = 0; k < s->held; k++)
                if (s->cell[k].at == s->sp) s->r[x->d] = s->cell[k].v;
            forget_below(s);
            if (s->pushed <= s->sp) s->pushed = 0;
            return true;
        case O_ALLOC:
            s->sp -= 2;
            return true;
        case O_IN:
            if (x->k == 0x3d) put(s, x->r, V_FLO, s->sp);
            else if (x->k == 0x3e) put(s, x->r, V_FHI, s->sp);
            else if (x->k == 0x3f) put(s, x->r, V_SREG, 0);
            else return avr_problem(c, "a port is read", where);
            return true;
        case O_OUT:
            if (x->k == 0x3f) return s->r[x->r].kind == V_SREG ? true : avr_problem(c, "the status register is written", where);
            if (x->k == 0x3e && s->r[x->r].kind == V_FHI) {
                s->sph = true;
                s->sph_at = s->r[x->r].at;
                return true;
            }
            if (x->k == 0x3d && s->r[x->r].kind == V_FLO && s->sph && s->sph_at == s->r[x->r].at) {
                s->sph = false;
                s->sp = s->r[x->r].at;
                if (s->sp > 0) return avr_problem(c, "the stack pointer is set above the function's frame", where);
                forget_below(s);
                return true;
            }
            return avr_problem(c, x->k == 0x3d || x->k == 0x3e ? "the stack pointer is set to what this cannot follow" : "a port is written", where);
        case O_BSET:
        case O_BCLR:
        case O_BRBS:
        case O_BRBC:
        case O_JMP: return true;
        case O_WARITH: {
            if (x->n == 2 && (x->bimm & 3) == 3 && x->wop != W_CMP && frame_pair(s, x->a[0], &at) && x->a[1] == x->a[0] + 1) {
                const int32_t by = (int32_t)(int16_t)(uint16_t)(x->imm[0] | (unsigned)x->imm[1] << 8);
                at += x->wop == W_ADD ? by : -by;
                s->r[x->a[0]].at = s->r[x->a[1]].at = (int16_t)at;
                return true;
            }
            if (address_arithmetic(s, x)) {
                /* A C pointer stays in its object: the sum is an address of the frame again. */
                const bool left = address_pair(s, x->a[0]);
                for (unsigned k = 0; k < 2; k++)
                    if (left ? !(x->bimm >> k & 1) && !num(c, s, x->b[k], where) : !num(c, s, x->a[k], where)) return false;
                put_moving(s, x->a[0], (uint32_t)i << 5 | 1);
                return true;
            }
            for (unsigned k = 0; k < x->n; k++)
                if (!num(c, s, x->a[k], where) || (!(x->bimm >> k & 1) && !num(c, s, x->b[k], where))) return false;
            for (unsigned k = 0; k < x->n && x->wop != W_CMP; k++) put(s, x->a[k], V_ANY, 0);
            return true;
        }
        case O_WLOGIC:
            for (unsigned k = 0; k < x->n; k++) {
                if (x->wop == O_LDI) put(s, x->a[k], V_CONST, x->imm[k]);
                else if (x->wop == O_MOV) {
                    if (!copy(c, s, x->a[k], x->b[k], where)) return false;
                } else if (x->wop == O_EOR && x->a[k] == x->b[k]) put(s, x->a[k], V_CONST, 0);
                else {
                    if (!num(c, s, x->a[k], where) || (!(x->bimm >> k & 1) && !num(c, s, x->b[k], where))) return false;
                }
            }
            for (unsigned k = 0; k < x->n && x->wop != O_LDI && x->wop != O_MOV; k++)
                if (!(x->wop == O_EOR && x->a[k] == x->b[k])) put(s, x->a[k], V_ANY, 0);
            return true;
        case O_WSHR:
        case O_WNEG:
            if (x->op == O_WNEG && x->n == 2 && !zero_r1(c, s, where)) return false;
            for (unsigned k = 0; k < x->n; k++)
                if (!num(c, s, x->a[k], where)) return false;
            for (unsigned k = 0; k < x->n; k++) put(s, x->a[k], V_ANY, 0);
            return true;
        case O_MUL16:
        case O_MUL16C:
            for (unsigned k = 0; k < (x->op == O_MUL16 ? 4u : 3u); k++)
                if (!num(c, s, x->b[k], where)) return false;
            put(s, x->a[0], V_ANY, 0);
            put(s, x->a[1], V_ANY, 0);
            put(s, 0, V_ANY, 0);
            put(s, 1, V_CONST, 0);
            return true;
        case O_SWITCH:
            if (!num(c, s, 30, where) || !num(c, s, 31, where)) return false;
            put(s, 30, V_ANY, 0);
            put(s, 31, V_ANY, 0);
            put(s, 0, V_ANY, 0);
            return true;
        case O_ICALL:
        case O_IJMP:
            if (!c->strict) return avr_problem(c, x->op == O_IJMP ? "a jump through a register" : "a call through a register", where);
            if (x->op == O_IJMP && !avr_covered(c)) return avr_problem(c, "a jump through a register", where);
            if (s->pushed && s->pushed == s->sp + 1) return avr_problem(c, "a call through a register that may have arguments on the stack", where);
            /* fall through */
        case O_CALL:
        case O_TAIL: {
            avr_summary sum;
            if (!avr_called(c, i, &sum)) {
                c->problem = NULL;
                return false;
            }
            if (!sum.complete) return avr_problem(c, sum.problem ? sum.problem : "a callee that cannot be followed", where);
            if (sum.needs_zero && !zero_r1(c, s, where)) return false;
            for (unsigned r = 0; r < 32; r++)
                if (sum.inputs >> r & 1) {
                    if (!num(c, s, r, where)) return false;
                }
            for (unsigned r = 0; r < 32; r++)
                if (sum.written >> r & 1) put(s, r, V_ANY, 0);
            if (sum.leftover) s->used |= UINT32_C(0x003c0000); /* Not left there for the caller. */
            if (sum.sets_zero) put(s, 1, V_CONST, 0);
            if (!sum.returns) {
                *leaves = true;
                return true;
            }
            if (x->op == O_TAIL || x->op == O_IJMP) {
                *leaves = true;
                return returned(c, s, where);
            }
            return true;
        }
        case O_RET:
            *leaves = true;
            return returned(c, s, where);
        default: return avr_problem(c, "an instruction this decompiler does not describe", where);
    }
}
static void value_merge(avr_value *to, const avr_value *from, bool *changed)
{
    if (to->kind == V_CONST && from->kind == V_CONST && from->q && !to->q) to->q = 1, *changed = true;
    if (to->kind == from->kind && to->tag == from->tag && (to->kind == V_ANY || to->kind == V_POISON || to->kind == V_SREG || (to->kind == V_ENTRY ? to->q == from->q : to->at == from->at))) return;
    const uint8_t kind = frame_kind(to) || frame_kind(from) ? V_POISON : to->kind == V_NEAR || from->kind == V_NEAR ? V_NEAR : V_ANY;
    if (to->kind != kind) *changed = true;
    *to = (avr_value){kind, 0, 0, 0};
}
static bool avr_merge(avr_code *c, uint32_t target, const avr_state *s, bool *changed)
{
    const size_t to = avr_index(c, target);
    if (to == SIZE_MAX) return avr_problem(c, "a branch leaves the function", target);
    avr_state *t = c->states + to;
    if (!t->reached) {
        *t = *s;
        t->reached = true;
        *changed = true;
        return true;
    }
    if (t->sp != s->sp || t->sph != s->sph || (t->sph && t->sph_at != s->sph_at)) return avr_problem(c, "the stack depth differs between two paths", target);
    for (unsigned r = 0; r < 32; r += 2) {
        const bool ours = address_pair(t, r), theirs = address_pair(s, r);
        int32_t a, b;
        if (ours && theirs && !(frame_pair(t, r, &a) && frame_pair(s, r, &b) && a == b)) {
            /* Two places of the frame: an address of it either way. */
            const uint32_t tag = (uint32_t)to << 5 | 2;
            if (!(moving_pair(t, r) && (moving_pair(s, r) ? s->r[r].tag == t->r[r].tag : t->r[r].tag == tag)) && !(moving_pair(t, r) && t->r[r].tag == tag)) {
                const uint32_t used = t->used;
                put_moving(t, r, tag);
                t->used = used;
                *changed = true;
            }
            continue;
        }
        /* An address of the frame on one path and a number on the other: a number. */
        if (ours != theirs && (ours || !frame_kind(t->r + r)) && (ours || !frame_kind(t->r + r + 1)) && (theirs || !frame_kind(s->r + r)) && (theirs || !frame_kind(s->r + r + 1))) {
            if (t->r[r].kind != V_NEAR || t->r[r + 1].kind != V_NEAR) *changed = true;
            t->r[r] = t->r[r + 1] = (avr_value){V_NEAR, 0, 0, 0};
            continue;
        }
        for (unsigned k = r; k < r + 2; k++) {
            const bool zero = (t->r[k].kind == V_CONST && t->r[k].q) || (s->r[k].kind == V_CONST && s->r[k].q);
            value_merge(t->r + k, s->r + k, changed);
            if (zero && t->r[k].kind != V_CONST) c->needs_zero = true; /* Whoever reads it now may be reading that zero. */
        }
    }
    if (s->used & ~t->used) t->used |= s->used, *changed = true;
    if (s->pushed < t->pushed) t->pushed = s->pushed, *changed = true;
    if (t->zreg != s->zreg && t->zreg != -1) t->zreg = -1, *changed = true;
    unsigned kept = 0;
    for (unsigned k = 0; k < t->held; k++) {
        bool same = false;
        for (unsigned j = 0; j < s->held; j++)
            if (t->cell[k].at == s->cell[j].at && t->cell[k].v.kind == s->cell[j].v.kind && t->cell[k].v.q == s->cell[j].v.q) same = true;
        if (same) t->cell[kept++] = t->cell[k];
    }
    if (kept != t->held) t->held = (uint8_t)kept, *changed = true;
    return true;
}
/* What an instruction reads and writes of the registers; flags are not followed. */
static void avr_rw(avr_code *c, size_t i, uint32_t *reads, uint32_t *writes)
{
    const avr_insn *x = c->insns + i;
#define B(r) (UINT32_C(1) << (r))
    *reads = *writes = 0;
    switch (x->op) {
        case O_MOVW: *reads = B(x->r) | B(x->r + 1), *writes = B(x->d) | B(x->d + 1); break;
        case O_MOV: *reads = B(x->r), *writes = B(x->d); break;
        case O_LDI: case O_LDS: case O_POP: *writes = B(x->d); break;
        case O_IN: *writes = B(x->r); break;
        case O_EOR: case O_ADD: case O_ADC: case O_SUB: case O_SBC: case O_AND: case O_OR:
            *reads = (x->op == O_EOR || x->op == O_SUB || x->op == O_SBC) && x->d == x->r ? 0 : B(x->d) | B(x->r), *writes = B(x->d);
            break;
        case O_CP: case O_CPC: case O_CPSE: *reads = B(x->d) | B(x->r); break;
        case O_CPI: case O_STS: case O_PUSH: *reads = B(x->d); break;
        case O_BST: case O_SBRC: case O_SBRS: case O_OUT: *reads = B(x->r); break;
        case O_SBCI: case O_SUBI: case O_ORI: case O_ANDI: case O_COM: case O_NEG: case O_SWAP: case O_INC: case O_ASR: case O_LSR: case O_ROR: case O_DEC:
            *reads = *writes = B(x->d);
            break;
        case O_BLD: *reads = *writes = B(x->r); break;
        case O_MUL: case O_MULS: case O_MULSU: *reads = B(x->d) | B(x->r), *writes = 3; break;
        case O_ADIW: case O_SBIW: *reads = *writes = B(x->d) | B(x->d + 1); break;
        case O_LD: *reads = B(x->r) | B(x->r + 1), *writes = B(x->d) | (x->mode != M_DISP ? B(x->r) | B(x->r + 1) : 0); break;
        case O_ST: *reads = B(x->r) | B(x->r + 1) | B(x->d), *writes = x->mode != M_DISP ? B(x->r) | B(x->r + 1) : 0; break;
        case O_WLOAD:
        case O_WSTORE:
            if (x->wop == O_LD || x->wop == O_ST) *reads = B(x->r) | B(x->r + 1), *writes = x->k2 ? B(x->r) | B(x->r + 1) : 0;
            for (unsigned k = 0; k < x->n; k++)
                if (x->op == O_WLOAD) *writes |= B(x->a[k]);
                else *reads |= B(x->b[k]);
            break;
        case O_WARITH:
        case O_WLOGIC:
            for (unsigned k = 0; k < x->n; k++) {
                if (x->wop != O_LDI && x->wop != O_MOV) *reads |= B(x->a[k]);
                if (!(x->bimm >> k & 1)) *reads |= B(x->b[k]);
                if (x->op != O_WARITH || x->wop != W_CMP) *writes |= B(x->a[k]);
            }
            break;
        case O_WSHR:
        case O_WNEG:
            for (unsigned k = 0; k < x->n; k++) *reads |= B(x->a[k]), *writes |= B(x->a[k]);
            break;
        case O_MUL16:
        case O_MUL16C:
            for (unsigned k = 0; k < (x->op == O_MUL16 ? 4u : 3u); k++) *reads |= B(x->b[k]);
            *writes = B(x->a[0]) | B(x->a[1]) | 3;
            break;
        case O_SWITCH: *reads = B(30) | B(31), *writes = B(30) | B(31) | 1; break;
        case O_CALL:
        case O_TAIL:
        case O_ICALL:
        case O_IJMP:
            if (c->summed[i]) *reads = c->sums[i].inputs, *writes = c->sums[i].written;
            break;
        default: break;
    }
#undef B
}
static uint32_t result_set(unsigned bits)
{
    return (uint32_t)(bits == 64 ? 0xff : bits == 32 ? 0xf0 : bits == 16 ? 0xc0 : bits == 8 ? 0x40 : 0) << 18;
}
static unsigned result_bits(uint32_t set)
{
    set >>= 18;
    return set & 0x0f ? 64 : set & 0x30 ? 32 : set & 0x80 ? 16 : set & 0x40 ? 8 : 0;
}
/* The registers that are read after each instruction. */
static void avr_liveness(avr_code *c)
{
    const uint32_t at_exit = result_set(c->result);
    memset(c->live, 0, c->count * sizeof(*c->live));
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = c->count; i-- > 0;) {
            const avr_insn *x = c->insns + i;
            uint32_t next[2], reads, writes;
            uint32_t out = 0;
            if (!c->states[i].reached) continue;
            if (x->op == O_RET || x->op == O_TAIL || x->op == O_IJMP) out = at_exit;
            else if (x->op == O_SWITCH) {
                for (unsigned k = 0; k < x->k; k++) {
                    const size_t j = avr_index(c, case_target(c, x, k));
                    if (j != SIZE_MAX) out |= c->live[j];
                }
            } else {
                const unsigned n = avr_next(c, i, next);
                for (unsigned k = 0; k < n; k++) {
                    const size_t j = avr_index(c, next[k]);
                    if (j != SIZE_MAX) out |= c->live[j];
                }
            }
            avr_rw(c, i, &reads, &writes);
            const uint32_t in = (out & ~writes) | reads;
            c->after[i] = out;
            if (in != c->live[i]) c->live[i] = in, changed = true;
        }
    }
}
static bool avr_states(avr_code *c)
{
    avr_state first;
    memset(&first, 0, sizeof(first));
    first.reached = true;
    for (unsigned r = 0; r < 32; r++) first.r[r] = (avr_value){V_ENTRY, (uint8_t)r, 0};
    first.r[1] = (avr_value){V_CONST, 1, 0, 0};
    first.zreg = -1;
    c->states[0] = first;
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < c->count; i++) {
            if (!c->states[i].reached) continue;
            avr_state s = c->states[i];
            const avr_insn *x = c->insns + i;
            uint32_t next[2];
            bool leaves;
            if (!avr_step(c, i, &s, &leaves)) return false;
            if (leaves) continue;
            if (x->op == O_SWITCH) {
                for (unsigned k = 0; k < x->k; k++)
                    if (!avr_merge(c, case_target(c, x, k), &s, &changed)) return false;
                continue;
            }
            const unsigned n = avr_next(c, i, next);
            for (unsigned k = 0; k < n; k++) {
                /* Where Z is set, the register it was computed from is 0. */
                const bool zero = (x->op == O_BRBS || x->op == O_BRBC) && x->k == F_Z && s.zreg >= 0 && k == (x->op == O_BRBS ? 1u : 0u) && next[0] != next[1];
                avr_state to = s;
                if (zero) to.r[s.zreg] = (avr_value){V_CONST, 0, 0};
                if (!avr_merge(c, next[k], &to, &changed)) return false;
            }
        }
    }
    return true;
}
/* A value of several bytes read or written in the frame, where other
 * instructions take the same bytes differently: those are then bytes each. */
static bool frame_access(const avr_code *c, size_t i, int32_t *at, unsigned *bytes, bool *fused)
{
    const avr_insn *x = c->insns + i;
    const avr_state *s = c->states + i;
    int32_t base;
    if (!s->reached) return false;
    *fused = false;
    *bytes = 1;
    if (x->op == O_PUSH) *at = s->sp;
    else if (x->op == O_POP) *at = s->sp + 1;
    else if ((x->op == O_LD || x->op == O_ST) && frame_pair(s, x->r, &base)) *at = base + (x->mode == M_DISP ? (int32_t)x->k : x->mode == M_PRE ? -1 : 0);
    else if ((x->op == O_WLOAD || x->op == O_WSTORE) && (x->wop == O_LD || x->wop == O_ST) && frame_pair(s, x->r, &base)) {
        *at = base + (x->mode == M_DISP ? (int32_t)x->k : 0);
        *bytes = x->n;
        *fused = true;
    } else return false;
    return true;
}
static bool avr_frame_conflicts(avr_code *c)
{
    bool found = false;
    for (size_t i = 0; i < c->count; i++) {
        int32_t at, other_at;
        unsigned bytes, other_bytes;
        bool fused, other_fused;
        if (!frame_access(c, i, &at, &bytes, &fused) || !fused) continue;
        for (size_t j = 0; j < c->count && !c->nofuse[i]; j++)
            if (j != i && frame_access(c, j, &other_at, &other_bytes, &other_fused) && other_at < at + (int32_t)bytes && at < other_at + (int32_t)other_bytes && (other_at != at || other_bytes != bytes))
                c->nofuse[i] = 1, found = true;
    }
    return found;
}
/* The registers of r18..r25 in mask that some return hands back as they came. */
static uint32_t avr_kept(avr_code *c, unsigned mask)
{
    uint32_t kept = 0;
    for (size_t i = 0; i < c->count; i++) {
        const avr_insn *x = c->insns + i;
        if (!c->states[i].reached || (x->op != O_RET && x->op != O_TAIL && x->op != O_IJMP)) continue;
        avr_state s = c->states[i];
        bool leaves;
        if (!avr_step(c, i, &s, &leaves) || (x->op == O_TAIL && !c->sums[i].returns)) continue;
        for (unsigned n = 18; n < 26; n++)
            if ((mask >> (n - 18) & 1) && s.r[n].kind == V_ENTRY && s.r[n].q == n) kept |= UINT32_C(1) << n;
    }
    return kept;
}
/* The function's own result, from what its returns leave in r18..r25. A wider
 * one than the source's holds it too: nothing that is returned is left out,
 * and the line before the function names the registers. */
static bool avr_result(avr_code *c)
{
    bool wide = true, unused = false, any = false, written = false, eight = true, left = false;
    for (size_t i = 0; i < c->count; i++) {
        const avr_insn *x = c->insns + i;
        if (!c->states[i].reached || (x->op != O_RET && x->op != O_TAIL && x->op != O_IJMP)) continue;
        avr_state s = c->states[i];
        bool leaves;
        if (!avr_step(c, i, &s, &leaves)) return false;
        if (x->op == O_TAIL && !c->sums[i].returns) continue;
        any = true;
#define WRITTEN(n) (!(s.r[n].kind == V_ENTRY && s.r[n].q == (n)))
#define LEFT(n) (WRITTEN(n) || (c->inputs >> (n) & 1))
        written = written || WRITTEN(24) || WRITTEN(25);
        wide = wide && WRITTEN(22) && WRITTEN(23) && WRITTEN(24) && WRITTEN(25);
        if (!(s.used >> 22 & 3)) unused = true;
        /* Eight bytes: each one set here or an argument the body reads, or all of them the first argument handed back. */
        unsigned kept = 0;
        for (unsigned n = 18; n < 26; n++) {
            if (s.r[n].kind == V_POISON || !LEFT(n)) eight = eight && s.r[n].kind != V_POISON, kept++;
            /* No compiler sets a byte nothing reads, if it is no part of the result. */
            if (n < 22 && WRITTEN(n) && !(s.used >> n & 1)) left = true;
        }
        if (kept && kept != 8)
            for (unsigned n = 18; n < 26; n++) eight = eight && LEFT(n);
    }
    c->result = !any || !written ? 0 : eight && left && !c->program->narrow_result ? 64 : wide && unused ? 32 : 16;
    if (c->result == 64) c->inputs |= avr_kept(c, 0xff);
    /* A byte of r25:r24 no return path writes is the caller's own, handed back:
     * the high byte of an argument the body never reads (a & 0xff00 | b & 0xff). */
    for (size_t i = 0; c->result == 16 && i < c->count; i++) {
        const avr_insn *x = c->insns + i;
        if (!c->states[i].reached || (x->op != O_RET && x->op != O_TAIL && x->op != O_IJMP)) continue;
        avr_state s = c->states[i];
        bool leaves;
        if (!avr_step(c, i, &s, &leaves)) return false;
        if (x->op == O_TAIL && !c->sums[i].returns) continue;
        if (!WRITTEN(24)) c->inputs |= UINT32_C(1) << 24;
        if (!WRITTEN(25)) c->inputs |= UINT32_C(1) << 25;
    }
#undef LEFT
#undef WRITTEN
    return true;
}
static bool avr_open(avr_code *c, const xdc_avr_image *program, uint32_t start, uint32_t end, bool strict, size_t limit, avr_chain *chain, unsigned *budget)
{
    memset(c, 0, sizeof(*c));
    c->program = program;
    c->start = start;
    c->floor = strict ? start : 0;
    c->end = end;
    c->strict = strict;
    c->chain = chain;
    c->budget = budget;
    if (!avr_walk(c, limit)) return false;
    avr_insn *raw = malloc((c->count + 1) * sizeof(*raw));
    if (!raw) return false;
    memcpy(raw, c->insns, c->count * sizeof(*raw));
    for (unsigned round = 0;; round++) {
        memcpy(c->insns, raw, c->count * sizeof(*raw));
        avr_fuse(c);
        memset(c->states, 0, c->count * sizeof(*c->states));
        c->inputs = c->written = 0;
        c->returns = c->needs_zero = c->other_r1 = false;
        if (!avr_states(c)) {
            free(raw);
            return false;
        }
        for (unsigned k = 0; k < c->zero_count; k++) {
            const avr_state *z = c->states + c->zero_at[k];
            if (z->reached && !(z->r[1].kind == V_CONST && z->r[1].at == 0)) {
                free(raw);
                return avr_problem(c, "r1 is not zero where the compiler's code takes it to be", c->where[c->zero_at[k]]);
            }
        }
        if (!strict || !avr_frame_conflicts(c)) break;
        if (round == 16) {
            free(raw);
            return avr_problem(c, "values of the frame that overlap", start);
        }
    }
    free(raw);
    if (strict && !avr_result(c)) return false;
    avr_liveness(c);
    /* A read whose value nothing uses (a library routine shifts a register
     * it has not set on one path) asks for no argument. */
    if (c->count) c->inputs &= c->live[0];
    return true;
}
bool xdc_avr_callable(const char *name)
{
    /* The float routines of avr-libc and libgcc: arguments in r18..r25 as for any C function. */
    static const char *const names[] = {"__addsf3", "__subsf3", "__mulsf3", "__divsf3", "__ltsf2", "__lesf2", "__gtsf2", "__gesf2", "__eqsf2", "__nesf2", "__unordsf2", "__cmpsf2",
                                        "__fixsfsi", "__fixunssfsi", "__floatsisf", "__floatunsisf", "__fixsfdi", "__fixunssfdi", "__floatdisf", "__floatundisf"};
    for (size_t i = 0; name && i < sizeof(names) / sizeof(*names); i++)
        if (!strcmp(name, names[i])) return true;
    return false;
}
bool xdc_avr_callable_whole(const char *name)
{
    return name && (!strcmp(name, "__fixsfdi") || !strcmp(name, "__fixunssfdi"));
}
static uint32_t program_end(const xdc_avr_image *p)
{
    return (uint32_t)(p->address - XDC_AVR_FLASH + p->size);
}
/* What the body at target takes and leaves. False only when memory ran out. */
static bool avr_summarize(const xdc_avr_image *program, uint32_t target, avr_chain *up, unsigned *budget, avr_summary *out)
{
    memset(out, 0, sizeof(*out));
    for (avr_chain *e = up; e; e = e->up)
        if (e->target == target) {
            e->cyclic = true;
            *out = e->provisional;
            return true;
        }
    avr_chain link = {up, target, {true, false, 0, 0, NULL, false, false, false}, false, up ? up->depth + 1 : 0};
    if (link.depth > 12) {
        out->problem = "its calls go too deep to follow";
        return true;
    }
    for (unsigned round = 0; round < 8; round++) {
        avr_code c;
        if (!*budget) {
            out->problem = "its calls go too deep to follow";
            return true;
        }
        --*budget;
        link.cyclic = false;
        const bool ok = avr_open(&c, program, target, program_end(program), false, 20000, &link, budget);
        if (!ok && !c.problem) {
            avr_free(&c);
            return false;
        }
        avr_summary now = {ok, c.returns, c.inputs, c.written, ok ? NULL : c.problem, c.needs_zero, false, ok && c.returns && !c.other_r1};
        /* Its arguments are in registers: one read from the stack has no place in the prototype. */
        avr_free(&c);
        const bool same = now.complete == link.provisional.complete && now.returns == link.provisional.returns && now.inputs == link.provisional.inputs && now.written == link.provisional.written && now.needs_zero == link.provisional.needs_zero && now.sets_zero == link.provisional.sets_zero;
        link.provisional = now;
        if (!now.complete || !link.cyclic || same) break;
    }
    *out = link.provisional;
    for (size_t i = 0; out->complete && i < program->callable_count; i++)
        if ((program->callable[i] & ~XDC_AVR_WHOLE) == target) out->inputs &= ~UINT32_C(0xcc000001), out->leftover = !(program->callable[i] & XDC_AVR_WHOLE);
    return true;
}
static bool body_extent(const xdc_avr_image *body, uint32_t *start, uint32_t *end)
{
    if (!body || !body->code || !body->size || body->address < XDC_AVR_FLASH || body->address - XDC_AVR_FLASH > 0x7ffffe || body->size > 0x800000) return false;
    *start = (uint32_t)(body->address - XDC_AVR_FLASH);
    *end = *start + (uint32_t)body->size;
    return true;
}
uint64_t xdc_avr_preserved(void)
{
    /* Y and the pairs of r2..r7: no argument travels in them. Those of r8..r17 the walk proves restored. */
    return UINT64_C(0xe020);
}
const char *const xdc_avr_register_names[16] = {"r24", "r22", "r20", "r18", "SP", "r28", "r26", "r30", "r16", "r14", "r12", "r10", "r8", "r6", "r4", "r2"};
/* The x86 variable of a register pair, by the pair's number r / 2. */
static const uint8_t pair_variable[16] = {0xff, 15, 14, 13, 12, 11, 10, 9, 8, 3, 2, 1, 0, 6, 5, 7};
/* Where the argument registers end: the count of pairs from r24 down that hold one. */
static unsigned parameter_pairs(uint32_t inputs)
{
    unsigned count = 0;
    for (unsigned j = 0; j < 9; j++)
        if (inputs >> (24 - 2 * j) & 3) count = j + 1;
    return count;
}
bool xdc_avr_own_scan(const xdc_avr_image *program, const xdc_avr_image *body, xdc_x86_callee_contract *own)
{
    avr_code c;
    uint32_t start, end;
    unsigned budget = 4000;
    memset(own, 0, sizeof(*own));
    if (!body_extent(body, &start, &end)) return true;
    const bool ok = avr_open(&c, program, start, end, true, 100000, NULL, &budget);
    if (!ok && !c.problem) {
        avr_free(&c);
        return false;
    }
    own->complete = ok;
    own->path_lost = !ok;
    if (ok) {
        own->stack_slots = parameter_pairs(c.inputs);
        for (unsigned j = 0; j < own->stack_slots; j++) own->stack_bits[j] = 16;
        own->integer_slots = (1u << own->stack_slots) - 1;
        own->returns = c.returns;
        own->result_bits = !c.returns || !c.result ? 0 : c.result >= 32 ? 64 : 32;
        own->stack_pop_known = true;
        own->gpr_written = 0xffcf & ~(uint32_t)xdc_avr_preserved();
    }
    avr_free(&c);
    return true;
}
/* The width of the result in r25 and down: 0, 8, 16, 32 or 64 bits. */
unsigned xdc_avr_own_result(const xdc_avr_image *program, const xdc_avr_image *body)
{
    avr_code c;
    uint32_t start, end;
    unsigned budget = 4000, result = 0;
    if (!body_extent(body, &start, &end)) return 0;
    if (avr_open(&c, program, start, end, true, 100000, NULL, &budget) && c.returns) result = c.result;
    avr_free(&c);
    return result;
}
/* The calls of an opened function, one entry for each function called. */
static bool avr_collect(avr_code *c, xdc_avr_call *calls, size_t capacity, size_t *count, const char **problem)
{
    static const uint8_t others[] = {26, 30, 28, 6, 4, 2, 0};
    *count = 0;
    for (size_t i = 0; i < c->count; i++) {
        const avr_insn *x = c->insns + i;
        if (!c->states[i].reached || (x->op != O_CALL && x->op != O_TAIL && x->op != O_ICALL && x->op != O_IJMP) || !c->summed[i]) continue;
        const avr_summary *s = c->sums + i;
        const uint64_t target = (uint64_t)XDC_AVR_FLASH + x->target;
        const unsigned bits = result_bits(c->after[i] & s->written & UINT32_C(0x03fc0000));
        /* What a callee leaves anywhere else is no result C has a place for. */
        if (c->after[i] & s->written & ~UINT32_C(0x03fc0000)) {
            *problem = "a value is taken from a register a called routine leaves it in";
            return false;
        }
        xdc_avr_call *call = NULL;
        for (size_t k = 0; k < *count; k++)
            if (calls[k].target == target) call = calls + k;
        if (call) {
            if (bits > call->result_bits) call->result_bits = bits;
            continue;
        }
        if (*count == capacity) {
            *problem = "direct call target count exceeds the limit";
            return false;
        }
        call = calls + (*count)++;
        memset(call, 0, sizeof(*call));
        call->target = target;
        call->inputs = s->inputs;
        call->written = s->written;
        call->returns = s->returns;
        call->complete = s->complete;
        call->problem = s->problem;
        call->result_bits = bits;
        call->indirect = x->target >= XDC_AVR_INDIRECT;
        if (call->indirect) call->pair[0] = 30, call->bits[call->count++] = 16;
        const unsigned pairs = parameter_pairs(s->inputs);
        for (unsigned j = 0; j < pairs; j++) {
            const unsigned r = 24 - 2 * j, in = (s->inputs >> r) & 3;
            call->pair[call->count] = (uint8_t)r;
            call->bits[call->count++] = !in ? 0 : in == 1 ? 8 : 16;
        }
        for (unsigned j = 0; j < sizeof(others); j++) {
            const unsigned r = others[j], in = (s->inputs >> r) & 3;
            if (!in || (r == 0 && in == 2) || call->indirect) continue; /* r1 alone: the zero every caller holds there. */
            call->pair[call->count] = (uint8_t)r;
            call->bits[call->count++] = in == 1 ? 8 : 16;
        }
    }
    return true;
}
bool xdc_avr_calls(const xdc_avr_image *program, const xdc_avr_image *body, xdc_avr_call *calls, size_t capacity, size_t *count, const char **problem)
{
    avr_code c;
    uint32_t start, end;
    unsigned budget = 4000;
    *count = 0;
    *problem = NULL;
    if (!body_extent(body, &start, &end)) return true;
    const bool ok = avr_open(&c, program, start, end, true, 100000, NULL, &budget);
    if (!ok && !c.problem) {
        avr_free(&c);
        *problem = NULL;
        return false;
    }
    /* What cannot be followed is the lifter's to report, at its instruction. */
    const bool fine = !ok || avr_collect(&c, calls, capacity, count, problem);
    if (!ok) *count = 0;
    avr_free(&c);
    return fine;
}

/* ---- lifting -------------------------------------------------------------- */
typedef struct avr_lifter {
    const xdc_avr_input *input;
    xdc_ir_graph *g;
    xxdecompiler_result *result;
    avr_code c;
    xdc_avr_call calls[64];
    size_t call_count;
    uint32_t *blocks;
    size_t current;
    uint32_t sequence;
    xdc_ir_id stack;      /* The incoming stack pointer. */
    xdc_ir_id entry[16];  /* The pairs as the function received them. */
    xdc_ir_id entry_r01[2];
    unsigned parameters;  /* Pairs from r25:r24 down that hold an argument. */
    uint32_t written_now; /* Registers the instruction being lifted has written. */
} avr_lifter;
static xdc_ir_type i_type(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static xdc_ir_type i_memory(void)
{
    return (xdc_ir_type){0, XDC_IR_MEMORY, false, 0, false};
}
static bool i_error(avr_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint32_t where)
{
    const uint64_t address = (uint64_t)XDC_AVR_FLASH + where;
    xdc_fail(l->result, status, (uint32_t)(address - l->input->base.address), "AVR: %s", message);
    if (l->result) {
        xxdecompiler_diagnostic_detail *detail = &l->result->detail;
        snprintf(detail->phase, sizeof(detail->phase), "avr-lifting");
        snprintf(detail->category, sizeof(detail->category), "%s", category);
        if (address >= l->input->base.address && address - l->input->base.address < l->input->base.code_size) {
            detail->has_instruction = true;
            detail->instruction_address = address;
        }
    }
    return false;
}
static xdc_ir_origin i_origin(avr_lifter *l, unsigned operand)
{
    return (xdc_ir_origin){l->current < l->c.count ? (uint64_t)XDC_AVR_FLASH + l->c.where[l->current] : l->input->base.address, l->sequence++, (uint16_t)operand};
}
static xdc_ir_id mk(avr_lifter *l, xdc_ir_op op, unsigned bits, const xdc_ir_id *in, size_t count, uint64_t immediate)
{
    for (size_t i = 0; i < count; i++)
        if (in[i] == XDC_IR_NONE) return XDC_IR_NONE;
    return xdc_ir_make(l->g, op, i_type(bits), in, count, immediate, i_origin(l, 0));
}
static xdc_ir_id cst(avr_lifter *l, unsigned bits, uint64_t value)
{
    return xdc_ir_constant(l->g, bits, bits >= 64 ? value : value & ((UINT64_C(1) << bits) - 1));
}
static xdc_ir_id bin(avr_lifter *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id in[] = {a, b};
    return mk(l, op, bits, in, 2, 0);
}
static xdc_ir_id resize(avr_lifter *l, xdc_ir_id value, unsigned from, unsigned to)
{
    return from == to || value == XDC_IR_NONE ? value : mk(l, from > to ? XDC_IR_TRUNC : XDC_IR_ZEXT, to, &value, 1, 0);
}
static xdc_ir_id sext(avr_lifter *l, xdc_ir_id value, unsigned to)
{
    return mk(l, XDC_IR_SEXT, to, &value, 1, 0);
}
static xdc_ir_id bit(avr_lifter *l, xdc_ir_id value, unsigned at)
{
    return mk(l, XDC_IR_EXTRACT, 1, &value, 1, at);
}
static xdc_ir_id inv(avr_lifter *l, xdc_ir_id flag)
{
    return bin(l, XDC_IR_XOR, 1, flag, xdc_ir_constant(l->g, 1, 1));
}
static xdc_ir_id undefined(avr_lifter *l, unsigned bits, unsigned operand)
{
    return xdc_ir_make(l->g, XDC_IR_UNDEFINED, i_type(bits), NULL, 0, 0, i_origin(l, operand));
}
static const avr_state *state(const avr_lifter *l)
{
    return l->c.states + l->current;
}
static xdc_ir_id pair_read(avr_lifter *l, unsigned lo)
{
    if (lo == 0) {
        const xdc_ir_id high = bin(l, XDC_IR_SHL, 16, resize(l, xdc_ir_read(l->g, XDC_AVR_R1), 32, 16), cst(l, 8, 8));
        return bin(l, XDC_IR_OR, 16, high, resize(l, bin(l, XDC_IR_AND, 32, xdc_ir_read(l->g, XDC_AVR_R0), cst(l, 32, 0xff)), 32, 16));
    }
    return resize(l, xdc_ir_read(l->g, pair_variable[lo / 2]), 32, 16);
}
static xdc_ir_id rd8(avr_lifter *l, unsigned r)
{
    if (r < 2) return resize(l, xdc_ir_read(l->g, XDC_AVR_R0 + r), 32, 8);
    const xdc_ir_id pair = pair_read(l, r & ~1u);
    return r & 1 ? resize(l, bin(l, XDC_IR_LSHR, 16, pair, cst(l, 8, 8)), 16, 8) : resize(l, pair, 16, 8);
}
static bool pair_write(avr_lifter *l, unsigned lo, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    l->written_now |= UINT32_C(3) << lo;
    if (lo == 0)
        return xdc_ir_write(l->g, XDC_AVR_R0, resize(l, resize(l, value, 16, 8), 8, 32)) &&
               xdc_ir_write(l->g, XDC_AVR_R1, resize(l, resize(l, bin(l, XDC_IR_LSHR, 16, value, cst(l, 8, 8)), 16, 8), 8, 32));
    return xdc_ir_write(l->g, pair_variable[lo / 2], resize(l, value, 16, 32));
}
static bool wr8(avr_lifter *l, unsigned r, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    if (r < 2) return xdc_ir_write(l->g, XDC_AVR_R0 + r, resize(l, value, 8, 32));
    /* The other half holds nothing yet: what the caller left in a register
     * that is no argument, which the walk has seen nobody read. */
    const unsigned other = r ^ 1u;
    const avr_value *v = l->current < l->c.count ? &state(l)->r[other] : NULL;
    const bool argument = (other >= 8 && other < 26 && (24 - (other & ~1u)) / 2 < l->parameters) || (l->c.inputs >> other & 1);
    /* Nor is a half anything to keep that no instruction reads any more, here or later (a register that
     * holds what came in it is one the caller may want back). */
    uint32_t reads = 0, writes = 0;
    if (v) avr_rw(&l->c, l->current, &reads, &writes);
    const bool dead = v && !((l->c.after[l->current] | reads | writes) >> other & 1) && !(v->kind == V_ENTRY && v->q == other);
    if (v && !(l->written_now >> other & 1) && (dead || (v->kind == V_ENTRY && v->q == other && !argument))) {
        const xdc_ir_id wide = resize(l, value, 8, 16);
        l->written_now |= UINT32_C(1) << r;
        return wide != XDC_IR_NONE && xdc_ir_write(l->g, pair_variable[r / 2], resize(l, r & 1 ? bin(l, XDC_IR_SHL, 16, wide, cst(l, 8, 8)) : wide, 16, 32));
    }
    xdc_ir_id in[] = {pair_read(l, r & ~1u), value};
    const uint32_t before = l->written_now;
    const bool ok = pair_write(l, r & ~1u, mk(l, r & 1 ? XDC_IR_BYTE_JOIN : XDC_IR_INSERT, 16, in, 2, 0));
    l->written_now = before | UINT32_C(1) << r;
    return ok;
}
/* A register that holds a part of the frame's address or the status register:
 * the walk has refused every use of it as a number, so any value will do. */
static bool undefine(avr_lifter *l, unsigned r)
{
    return wr8(l, r, cst(l, 8, 0));
}
/* A register whose value is lost: a read of it is refused later. */
static bool lose(avr_lifter *l, unsigned r)
{
    if (r < 2) return xdc_ir_write(l->g, XDC_AVR_R0 + r, undefined(l, 32, r));
    xdc_ir_id in[] = {pair_read(l, r & ~1u), undefined(l, 8, r)};
    const uint32_t before = l->written_now;
    const bool ok = pair_write(l, r & ~1u, mk(l, r & 1 ? XDC_IR_BYTE_JOIN : XDC_IR_INSERT, 16, in, 2, 0));
    l->written_now = before | UINT32_C(1) << r;
    return ok;
}
/* n bytes as one value: registers, or constants where immediate has the byte's bit. */
static xdc_ir_id wide_read(avr_lifter *l, const uint8_t *regs, const uint8_t *imm, unsigned immediate, unsigned n)
{
    xdc_ir_id halves[2] = {XDC_IR_NONE, XDC_IR_NONE};
    for (unsigned j = 0; j < n; j += 2) {
        const unsigned both = (immediate >> j) & 3;
        if (both == 3) halves[j / 2] = cst(l, 16, imm[j] | (unsigned)imm[j + 1] << 8);
        else if (!both && !(regs[j] & 1) && regs[j + 1] == regs[j] + 1) halves[j / 2] = pair_read(l, regs[j]);
        else {
            const xdc_ir_id low = both & 1 ? cst(l, 16, imm[j]) : resize(l, rd8(l, regs[j]), 8, 16);
            const xdc_ir_id high = both & 2 ? cst(l, 16, imm[j + 1]) : resize(l, rd8(l, regs[j + 1]), 8, 16);
            halves[j / 2] = bin(l, XDC_IR_OR, 16, bin(l, XDC_IR_SHL, 16, high, cst(l, 8, 8)), low);
        }
    }
    if (n == 2) return halves[0];
    return bin(l, XDC_IR_OR, 32, bin(l, XDC_IR_SHL, 32, resize(l, halves[1], 16, 32), cst(l, 8, 16)), resize(l, halves[0], 16, 32));
}
static bool wide_write(avr_lifter *l, const uint8_t *regs, unsigned n, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    for (unsigned j = 0; j < n; j += 2) {
        const xdc_ir_id half = n == 2 ? value : resize(l, j ? bin(l, XDC_IR_LSHR, 32, value, cst(l, 8, 16)) : value, 32, 16);
        if (!(regs[j] & 1) && regs[j + 1] == regs[j] + 1) {
            if (!pair_write(l, regs[j], half)) return false;
        } else if (!wr8(l, regs[j], resize(l, half, 16, 8)) || !wr8(l, regs[j + 1], resize(l, bin(l, XDC_IR_LSHR, 16, half, cst(l, 8, 8)), 16, 8))) return false;
    }
    return true;
}
static xdc_ir_id at_stack(avr_lifter *l, int32_t at)
{
    return at ? bin(l, XDC_IR_ADD, 32, l->stack, cst(l, 32, (uint32_t)at)) : l->stack;
}
/* The byte at `at` from the incoming stack pointer: the processor's stack
 * pointer names the byte under the last one pushed, the x86 one the last. */
static xdc_ir_id frame_address(avr_lifter *l, int32_t at)
{
    return at_stack(l, at - 1);
}
static xdc_ir_id data_address(avr_lifter *l, xdc_ir_id address16)
{
    return bin(l, XDC_IR_ADD, 32, cst(l, 32, XDC_AVR_DATA), resize(l, address16, 16, 32));
}
static xdc_ir_id load(avr_lifter *l, xdc_ir_id address, unsigned bits)
{
    xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_X64_MEMORY), address};
    const xdc_ir_id id = mk(l, XDC_IR_LOAD, bits, in, 2, 0);
    if (id != XDC_IR_NONE) l->g->nodes[id].effects = XDC_IR_EFFECT_READ;
    return id;
}
static bool store(avr_lifter *l, xdc_ir_id address, xdc_ir_id value)
{
    xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_X64_MEMORY), address, value};
    if (address == XDC_IR_NONE || value == XDC_IR_NONE) return false;
    const xdc_ir_id id = xdc_ir_make(l->g, XDC_IR_STORE, i_memory(), in, 3, 0, i_origin(l, 0));
    if (id == XDC_IR_NONE) return false;
    l->g->nodes[id].effects = XDC_IR_EFFECT_WRITE;
    return xdc_ir_write(l->g, XDC_X64_MEMORY, id);
}
/* The pair's variable gets an address of the frame, whose low 16 bits are the pair's number. */
static bool address_write(avr_lifter *l, unsigned lo, xdc_ir_id address)
{
    l->written_now |= UINT32_C(3) << lo;
    return address != XDC_IR_NONE && xdc_ir_write(l->g, pair_variable[lo / 2], address);
}
/* The address an LD or ST names, in the state before it, and the base register after it. */
static xdc_ir_id through_address(avr_lifter *l, const avr_insn *x, int gain)
{
    const avr_state *s = state(l);
    const int32_t disp = x->mode == M_DISP ? (int32_t)x->k : x->mode == M_PRE ? -1 : 0;
    int32_t at;
    if (frame_pair(s, x->r, &at)) return frame_address(l, at + disp);
    if (moving_pair(s, x->r)) {
        const xdc_ir_id address = xdc_ir_read(l->g, pair_variable[x->r / 2]);
        if (gain && !address_write(l, x->r, bin(l, XDC_IR_ADD, 32, address, cst(l, 32, (uint32_t)gain)))) return XDC_IR_NONE;
        return disp ? bin(l, XDC_IR_ADD, 32, address, cst(l, 32, (uint32_t)disp)) : address;
    }
    xdc_ir_id base = pair_read(l, x->r);
    if (gain && !pair_write(l, x->r, bin(l, XDC_IR_ADD, 16, base, cst(l, 16, (uint32_t)gain)))) return XDC_IR_NONE;
    if (disp) base = bin(l, XDC_IR_ADD, 16, base, cst(l, 16, (uint32_t)disp));
    return data_address(l, base);
}
static bool flags_unknown(avr_lifter *l)
{
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_OF; i++)
        if (!xdc_ir_write(l->g, i, undefined(l, 1, i))) return false;
    return true;
}
static bool flags_nz(avr_lifter *l, xdc_ir_id value, unsigned bits)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, value, cst(l, bits, 0))) && xdc_ir_write(l->g, XDC_X64_SF, bit(l, value, bits - 1));
}
static bool flags_logic(avr_lifter *l, xdc_ir_id value, unsigned bits)
{
    return flags_nz(l, value, bits) && xdc_ir_write(l->g, XDC_X64_OF, xdc_ir_constant(l->g, 1, 0));
}
/* a + b or a - b, with the carry in where carry is set; z_and: Z is kept only while the result is 0 too. */
static xdc_ir_id arithmetic(avr_lifter *l, xdc_ir_id a, xdc_ir_id b, unsigned bits, bool subtract, bool carry, bool z_and, bool z_low)
{
    const xdc_ir_op op = subtract ? XDC_IR_SUB : XDC_IR_ADD, carry_op = subtract ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, over_op = subtract ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW;
    /* The carry out of x + x (LSL) is the top bit of x. */
    xdc_ir_id result = bin(l, op, bits, a, b), out = op == XDC_IR_ADD && a == b ? bit(l, a, bits - 1) : bin(l, carry_op, 1, a, b), over = bin(l, over_op, 1, a, b);
    if (carry) {
        const xdc_ir_id in = resize(l, xdc_ir_read(l->g, XDC_X64_CF), 1, bits), first = result;
        result = bin(l, op, bits, first, in);
        out = bin(l, XDC_IR_OR, 1, out, bin(l, carry_op, 1, first, in));
        over = bin(l, XDC_IR_XOR, 1, over, bin(l, over_op, 1, first, in));
    }
    if (result == XDC_IR_NONE || out == XDC_IR_NONE || over == XDC_IR_NONE) return XDC_IR_NONE;
    /* ADC leaves Z of its own byte alone: of a chain, of the highest byte. */
    xdc_ir_id zero = z_low ? bin(l, XDC_IR_EQ, 1, resize(l, bin(l, XDC_IR_LSHR, bits, result, cst(l, 8, bits - 8)), bits, 8), cst(l, 8, 0)) : bin(l, XDC_IR_EQ, 1, result, cst(l, bits, 0));
    if (z_and) zero = bin(l, XDC_IR_AND, 1, zero, xdc_ir_read(l->g, XDC_X64_ZF));
    if (!xdc_ir_write(l->g, XDC_X64_CF, out) || !xdc_ir_write(l->g, XDC_X64_OF, over) || !xdc_ir_write(l->g, XDC_X64_ZF, zero) || !xdc_ir_write(l->g, XDC_X64_SF, bit(l, result, bits - 1)))
        return XDC_IR_NONE;
    return result;
}
static uint32_t block_at(avr_lifter *l, uint32_t target)
{
    const size_t i = avr_index(&l->c, target);
    return i == SIZE_MAX ? XDC_IR_NONE : l->blocks[i];
}
static xdc_ir_id flag_read(avr_lifter *l, unsigned flag)
{
    switch (flag) {
        case F_C: return xdc_ir_read(l->g, XDC_X64_CF);
        case F_Z: return xdc_ir_read(l->g, XDC_X64_ZF);
        case F_N: return xdc_ir_read(l->g, XDC_X64_SF);
        case F_V: return xdc_ir_read(l->g, XDC_X64_OF);
        case F_S: return bin(l, XDC_IR_NE, 1, xdc_ir_read(l->g, XDC_X64_SF), xdc_ir_read(l->g, XDC_X64_OF));
        case F_T: return xdc_ir_read(l->g, XDC_X64_PF);
        default: return XDC_IR_NONE;
    }
}
static unsigned flag_variable(unsigned flag)
{
    return flag == F_C ? XDC_X64_CF : flag == F_Z ? XDC_X64_ZF : flag == F_N ? XDC_X64_SF : flag == F_V ? XDC_X64_OF : XDC_X64_PF;
}
/* The value the function returns, from the registers as they are now. */
static bool lift_return(avr_lifter *l)
{
    const xdc_ir_type type = l->input->base.return_type;
    const avr_state *s = state(l);
    xdc_ir_id value = XDC_IR_NONE;
    if (type.bits) {
        if (type.kind == XDC_IR_FLOAT || (type.bits != 32 && type.bits != 64) || !l->c.result || (l->c.result >= 32) != (type.bits == 64))
            return i_error(l, XXDECOMPILER_UNSUPPORTED, "signature", "the result is not what the body leaves in r22..r25", l->c.where[l->current]);
        if (l->c.result == 64) {
            static const uint8_t low[4] = {18, 19, 20, 21}, high[4] = {22, 23, 24, 25};
            const xdc_ir_id first = resize(l, wide_read(l, low, NULL, 0, 4), 32, 64), second = resize(l, wide_read(l, high, NULL, 0, 4), 32, 64);
            value = bin(l, XDC_IR_OR, 64, bin(l, XDC_IR_SHL, 64, second, cst(l, 8, 32)), first);
        } else if (l->c.result == 32) {
            static const uint8_t regs[4] = {22, 23, 24, 25};
            value = resize(l, wide_read(l, regs, NULL, 0, 4), 32, 64);
        } else if (l->c.result == 16) value = resize(l, pair_read(l, 24), 16, 32);
        else value = resize(l, rd8(l, 24), 8, 32);
        if (value == XDC_IR_NONE) return false;
    }
    (void)s;
    /* The walk has proved the registers the caller keeps restored. */
    for (unsigned v = 0; v < 16; v++)
        if ((xdc_avr_preserved() >> v & 1) && !xdc_ir_write(l->g, v, l->entry[v])) return false;
    if (!xdc_ir_write(l->g, XDC_X64_SP, l->stack)) return false;
    return xdc_ir_return(l->g, value);
}
static bool lift_call(avr_lifter *l, const avr_insn *x)
{
    const uint64_t target = (uint64_t)XDC_AVR_FLASH + x->target;
    const uint32_t where = l->c.where[l->current];
    const xdc_x64_callee *callee = NULL;
    const xdc_avr_call *call = NULL;
    for (size_t i = 0; i < l->input->base.callee_count; i++)
        if (l->input->base.callees[i].address == target) callee = l->input->base.callees + i;
    for (size_t i = 0; i < l->call_count; i++)
        if (l->calls[i].target == target) call = l->calls + i;
    if (!callee || !call) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "explicit callee prototype", where);
    if (callee->parameter_count != call->count || callee->return_type.kind == XDC_IR_FLOAT || callee->return_type.bits != call->result_bits)
        return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "the callee's prototype is not the one its body states", where);
    xdc_ir_id inputs[32], memory = xdc_ir_read(l->g, XDC_X64_MEMORY);
    size_t count = 1;
    inputs[0] = memory;
    for (size_t i = 0; i < callee->parameter_count; i++) {
        const xdc_x64_parameter *p = callee->parameters + i;
        const unsigned bits = call->bits[i];
        if (p->reg != 64 + i || p->type.kind == XDC_IR_FLOAT || p->type.bits != (bits ? bits : 16))
            return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "an AVR argument is a register pair", where);
        xdc_ir_id value = !bits ? cst(l, 16, 0) : bits == 8 ? rd8(l, call->pair[i]) : pair_read(l, call->pair[i]);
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
        if (!xdc_ir_write(l->g, XDC_X64_MEMORY, xdc_ir_make(l->g, XDC_IR_MEMORY_CLOBBER, i_memory(), deps, 2, 0, i_origin(l, 0)))) return false;
    }
    if (!flags_unknown(l) || !xdc_ir_write(l->g, XDC_X64_PF, undefined(l, 1, XDC_X64_PF))) return false;
    /* The result's lowest register. */
    const unsigned first = call->result_bits == 64 ? 18 : call->result_bits == 32 ? 22 : 24, last = call->result_bits == 8 ? 24 : call->result_bits ? 25 : 0;
    for (unsigned lo = 0; lo < 32; lo += 2) {
        const unsigned written = (call->written >> lo) & 3;
        if (!written) continue;
        const bool low = lo >= first && lo <= last, high = lo + 1 >= first && lo + 1 <= last;
        if (written == 3 && !low && !high && lo >= 2) {
            /* Nothing the function may use: the walk has seen that it does not. */
            l->written_now |= UINT32_C(3) << lo;
            if (!xdc_ir_write(l->g, pair_variable[lo / 2], xdc_ir_make(l->g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, lo == 24 ? XDC_X64_NO_RESULT : 0, i_origin(l, lo)))) return false;
            continue;
        }
        if (low && high) {
            xdc_ir_id part = node;
            if (lo > first) part = bin(l, XDC_IR_LSHR, call->result_bits, node, cst(l, 8, 8 * (lo - first)));
            if (part == XDC_IR_NONE) return false;
            /* A byte the function does not write is still the caller's own. */
            if (written == 3 ? !pair_write(l, lo, resize(l, part, call->result_bits, 16))
                : written == 1 ? !wr8(l, lo, resize(l, part, call->result_bits, 8))
                               : !wr8(l, lo + 1, resize(l, bin(l, XDC_IR_LSHR, call->result_bits, part, cst(l, 8, 8)), call->result_bits, 8)))
                return false;
            continue;
        }
        if (written & 1) {
            if (low ? !wr8(l, lo, resize(l, node, call->result_bits, 8)) : !lose(l, lo)) return false;
        }
        if ((written & 2) && !lose(l, lo + 1)) return false;
    }
    if (callee->does_not_return) return xdc_ir_noreturn(l->g);
    return (x->op != O_TAIL && x->op != O_IJMP) || lift_return(l);
}
static bool lift_switch(avr_lifter *l, const avr_insn *x)
{
    const size_t i = l->current;
    const xdc_ir_id value = pair_read(l, 30);
    const uint32_t parent = l->blocks[i];
    if (!flags_unknown(l) || !xdc_ir_write(l->g, pair_variable[15], undefined(l, 32, 30)) || !lose(l, 0)) return false;
    for (unsigned k = 0; k + 1 < x->k; k++) {
        const uint32_t yes = block_at(l, case_target(&l->c, x, k));
        const uint32_t no = xdc_ir_add_control_block(l->g, parent);
        if (yes == XDC_IR_NONE || no == XDC_IR_NONE) return false;
        if (!xdc_ir_branch(l->g, bin(l, XDC_IR_EQ, 1, value, cst(l, 16, x->target / 2 + k)), yes, no)) return false;
        if (!xdc_ir_begin_block(l->g, no)) return false;
    }
    /* The bound before the jump leaves no other value than the last. */
    const uint32_t last = block_at(l, case_target(&l->c, x, x->k - 1u));
    return last != XDC_IR_NONE && xdc_ir_jump(l->g, last);
}
static bool lift(avr_lifter *l)
{
    const avr_insn *x = l->c.insns + l->current;
    const avr_state *s = state(l);
    const uint32_t where = l->c.where[l->current], next = where + x->length;
    xdc_ir_id a, b, r, carry;
    int32_t at;
    switch (x->op) {
        case O_NOP:
        case O_ABSORBED: return true;
        case O_MOVW:
            if (address_pair(s, x->r) && x->d >= 2) return address_write(l, x->d, xdc_ir_read(l->g, pair_variable[x->r / 2]));
            if (frame_kind(s->r + x->r) || frame_kind(s->r + x->r + 1)) return undefine(l, x->d) && undefine(l, x->d + 1u);
            return pair_write(l, x->d, pair_read(l, x->r));
        case O_MOV: return frame_kind(s->r + x->r) && !address_pair(s, x->r & ~1u) ? undefine(l, x->d) : wr8(l, x->d, rd8(l, x->r));
        case O_LDI: return wr8(l, x->d, cst(l, 8, x->k));
        case O_ADD: case O_ADC:
            a = rd8(l, x->d), b = x->d == x->r ? a : rd8(l, x->r);
            return wr8(l, x->d, arithmetic(l, a, b, 8, false, x->op == O_ADC, false, false));
        case O_SUB: case O_SBC: case O_CP: case O_CPC:
            a = rd8(l, x->d), b = rd8(l, x->r);
            if ((x->op == O_SUB || x->op == O_SBC) && x->d == x->r) a = b = cst(l, 8, 0);
            r = arithmetic(l, a, b, 8, true, x->op == O_SBC || x->op == O_CPC, x->op == O_SBC || x->op == O_CPC, false);
            return r != XDC_IR_NONE && (x->op == O_CP || x->op == O_CPC || wr8(l, x->d, r));
        case O_SUBI: case O_SBCI: case O_CPI:
            a = rd8(l, x->d), b = cst(l, 8, x->k);
            r = arithmetic(l, a, b, 8, true, x->op == O_SBCI, x->op == O_SBCI, false);
            return r != XDC_IR_NONE && (x->op == O_CPI || wr8(l, x->d, r));
        case O_NEG:
            r = arithmetic(l, cst(l, 8, 0), rd8(l, x->d), 8, true, false, false, false);
            return wr8(l, x->d, r);
        case O_AND: case O_OR: case O_EOR:
            if (x->op == O_EOR && x->d == x->r) r = cst(l, 8, 0);
            else r = bin(l, x->op == O_AND ? XDC_IR_AND : x->op == O_OR ? XDC_IR_OR : XDC_IR_XOR, 8, rd8(l, x->d), rd8(l, x->r));
            return flags_logic(l, r, 8) && wr8(l, x->d, r);
        case O_ANDI: case O_ORI:
            r = bin(l, x->op == O_ANDI ? XDC_IR_AND : XDC_IR_OR, 8, rd8(l, x->d), cst(l, 8, x->k));
            return flags_logic(l, r, 8) && wr8(l, x->d, r);
        case O_COM:
            r = bin(l, XDC_IR_XOR, 8, rd8(l, x->d), cst(l, 8, 0xff));
            return flags_logic(l, r, 8) && xdc_ir_write(l->g, XDC_X64_CF, xdc_ir_constant(l->g, 1, 1)) && wr8(l, x->d, r);
        case O_SWAP:
            a = rd8(l, x->d);
            return wr8(l, x->d, bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_SHL, 8, a, cst(l, 8, 4)), bin(l, XDC_IR_LSHR, 8, a, cst(l, 8, 4))));
        case O_INC: case O_DEC:
            r = bin(l, x->op == O_INC ? XDC_IR_ADD : XDC_IR_SUB, 8, rd8(l, x->d), cst(l, 8, 1));
            return flags_nz(l, r, 8) && xdc_ir_write(l->g, XDC_X64_OF, bin(l, XDC_IR_EQ, 1, r, cst(l, 8, x->op == O_INC ? 0x80 : 0x7f))) && wr8(l, x->d, r);
        case O_LSR: case O_ASR: case O_ROR:
            a = rd8(l, x->d);
            carry = bit(l, a, 0);
            if (x->op == O_ROR) r = bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_LSHR, 8, a, cst(l, 8, 1)), bin(l, XDC_IR_SHL, 8, resize(l, xdc_ir_read(l->g, XDC_X64_CF), 1, 8), cst(l, 8, 7)));
            else r = bin(l, x->op == O_LSR ? XDC_IR_LSHR : XDC_IR_ASHR, 8, a, cst(l, 8, 1));
            return flags_nz(l, r, 8) && xdc_ir_write(l->g, XDC_X64_CF, carry) && xdc_ir_write(l->g, XDC_X64_OF, bin(l, XDC_IR_XOR, 1, bit(l, r, 7), carry)) && wr8(l, x->d, r);
        case O_MUL: case O_MULS: case O_MULSU:
            a = rd8(l, x->d), b = rd8(l, x->r);
            a = x->op == O_MUL ? resize(l, a, 8, 16) : sext(l, a, 16);
            b = x->op == O_MULS ? sext(l, b, 16) : resize(l, b, 8, 16);
            r = bin(l, XDC_IR_MUL, 16, a, b);
            return r != XDC_IR_NONE && xdc_ir_write(l->g, XDC_X64_CF, bit(l, r, 15)) && xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, r, cst(l, 16, 0))) && pair_write(l, 0, r);
        case O_ADIW: case O_SBIW:
            if (address_pair(s, x->d))
                return flags_unknown(l) && address_write(l, x->d, frame_pair(s, x->d, &at) ? frame_address(l, x->op == O_ADIW ? at + (int32_t)x->k : at - (int32_t)x->k)
                                                                                           : bin(l, x->op == O_ADIW ? XDC_IR_ADD : XDC_IR_SUB, 32, xdc_ir_read(l->g, pair_variable[x->d / 2]), cst(l, 32, x->k)));
            r = arithmetic(l, pair_read(l, x->d), cst(l, 16, x->k), 16, x->op == O_SBIW, false, false, false);
            return pair_write(l, x->d, r);
        case O_LD: {
            const xdc_ir_id address = through_address(l, x, x->mode == M_POST ? 1 : x->mode == M_PRE ? -1 : 0);
            return wr8(l, x->d, load(l, address, 8));
        }
        case O_ST: {
            /* The value first: ST X+,r26 stores what the register held. */
            const xdc_ir_id value = rd8(l, x->d);
            return store(l, through_address(l, x, x->mode == M_POST ? 1 : x->mode == M_PRE ? -1 : 0), value);
        }
        case O_LDS: return wr8(l, x->d, load(l, cst(l, 32, XDC_AVR_DATA + x->k), 8));
        case O_STS: return store(l, cst(l, 32, XDC_AVR_DATA + x->k), rd8(l, x->d));
        case O_WLOAD: {
            const xdc_ir_id address = x->wop == O_LDS ? cst(l, 32, XDC_AVR_DATA + x->k) : through_address(l, x, x->k2);
            return wide_write(l, x->a, x->n, load(l, address, 8u * x->n));
        }
        case O_WSTORE: {
            const xdc_ir_id value = wide_read(l, x->b, NULL, 0, x->n);
            return store(l, x->wop == O_STS ? cst(l, 32, XDC_AVR_DATA + x->k) : through_address(l, x, x->k2), value);
        }
        case O_PUSH:
            /* What the caller left in a register is kept by the walk, not in a cell. */
            if (s->r[x->d].kind == V_ENTRY) return true;
            return store(l, frame_address(l, s->sp), rd8(l, x->d));
        case O_POP:
            for (unsigned k = 0; k < s->held; k++)
                if (s->cell[k].at == s->sp + 1) {
                    const unsigned q = s->cell[k].v.q, other = x->d ^ 1u;
                    if (q < 2) return wr8(l, x->d, resize(l, l->entry_r01[q], 32, 8));
                    const xdc_ir_id whole = l->entry[pair_variable[q / 2]], pair = resize(l, whole, 32, 16);
                    if (!wr8(l, x->d, q & 1 ? resize(l, bin(l, XDC_IR_LSHR, 16, pair, cst(l, 8, 8)), 16, 8) : resize(l, pair, 16, 8))) return false;
                    /* With both halves back the pair is what it was. */
                    if (q == x->d && x->d >= 2 && s->r[other].kind == V_ENTRY && s->r[other].q == other) return xdc_ir_write(l->g, pair_variable[q / 2], whole);
                    return true;
                }
            return wr8(l, x->d, load(l, frame_address(l, s->sp + 1), 8));
        case O_ALLOC: return true;
        case O_IN: return undefine(l, x->r);
        case O_OUT: return x->k != 0x3f || (flags_unknown(l) && xdc_ir_write(l->g, XDC_X64_PF, undefined(l, 1, XDC_X64_PF)));
        case O_BSET: case O_BCLR: return x->k == F_I || xdc_ir_write(l->g, flag_variable(x->k), xdc_ir_constant(l->g, 1, x->op == O_BSET));
        case O_BST: return xdc_ir_write(l->g, XDC_X64_PF, bit(l, rd8(l, x->r), x->k));
        case O_BLD:
            a = bin(l, XDC_IR_AND, 8, rd8(l, x->r), cst(l, 8, ~(1u << x->k)));
            return wr8(l, x->r, bin(l, XDC_IR_OR, 8, a, bin(l, XDC_IR_SHL, 8, resize(l, xdc_ir_read(l->g, XDC_X64_PF), 1, 8), cst(l, 8, x->k))));
        case O_WARITH: {
            const unsigned bits = 8u * x->n;
            if (x->n == 2 && (x->bimm & 3) == 3 && x->wop != W_CMP && frame_pair(s, x->a[0], &at) && x->a[1] == x->a[0] + 1) return flags_unknown(l);
            const unsigned address = address_arithmetic(s, x);
            if (address) {
                /* The number is a distance inside an object, less than 32 KB either way. */
                const xdc_ir_id by = address == 1 ? wide_read(l, x->b, x->imm, x->bimm, 2) : pair_read(l, x->a[0]), from = xdc_ir_read(l->g, pair_variable[(address == 1 ? x->a[0] : x->b[0]) / 2]);
                return flags_unknown(l) && address_write(l, x->a[0], bin(l, x->wop == W_ADD ? XDC_IR_ADD : XDC_IR_SUB, 32, from, (x->bimm & 3) == 3 && address == 1 ? cst(l, 32, (uint32_t)(int32_t)(int16_t)(uint16_t)(x->imm[0] | (unsigned)x->imm[1] << 8)) : sext(l, by, 32)));
            }
            a = wide_read(l, x->a, NULL, 0, x->n);
            b = wide_read(l, x->b, x->imm, x->bimm, x->n);
            r = arithmetic(l, a, b, bits, x->wop != W_ADD, false, false, x->wop == W_ADD);
            return r != XDC_IR_NONE && (x->wop == W_CMP || wide_write(l, x->a, x->n, r));
        }
        case O_WLOGIC: {
            const unsigned bits = 8u * x->n;
            if (x->wop == O_LDI) return wide_write(l, x->a, x->n, wide_read(l, x->a, x->imm, x->bimm, x->n));
            if (x->wop == O_MOV) {
                for (unsigned k = 0; k < x->n; k++)
                    if (frame_kind(s->r + x->b[k]) && !address_pair(s, x->b[k] & ~1u) ? !undefine(l, x->a[k]) : !wr8(l, x->a[k], rd8(l, x->b[k]))) return false;
                return true;
            }
            a = wide_read(l, x->a, NULL, 0, x->n);
            if (x->wop == O_COM) r = bin(l, XDC_IR_XOR, bits, a, cst(l, bits, 0xffffffff));
            else {
                bool same = x->wop == O_EOR;
                for (unsigned k = 0; k < x->n; k++) same = same && x->a[k] == x->b[k];
                b = wide_read(l, x->b, x->imm, x->bimm, x->n);
                r = same ? cst(l, bits, 0) : bin(l, x->wop == O_AND || x->wop == O_ANDI ? XDC_IR_AND : x->wop == O_OR || x->wop == O_ORI ? XDC_IR_OR : XDC_IR_XOR, bits, a, b);
            }
            if (r == XDC_IR_NONE) return false;
            /* The flags are those of the last instruction: of the highest byte. */
            const xdc_ir_id top = resize(l, bin(l, XDC_IR_LSHR, bits, r, cst(l, 8, bits - 8)), bits, 8);
            if (!flags_logic(l, top, 8) || (x->wop == O_COM && !xdc_ir_write(l->g, XDC_X64_CF, xdc_ir_constant(l->g, 1, 1)))) return false;
            return wide_write(l, x->a, x->n, r);
        }
        case O_WSHR: {
            const unsigned bits = 8u * x->n;
            a = wide_read(l, x->a, NULL, 0, x->n);
            r = bin(l, x->wop == O_LSR ? XDC_IR_LSHR : XDC_IR_ASHR, bits, a, cst(l, 8, 1));
            carry = bit(l, a, 0);
            /* Those of the last ROR: of the lowest byte. */
            const xdc_ir_id low = resize(l, r, bits, 8);
            return flags_nz(l, low, 8) && xdc_ir_write(l->g, XDC_X64_CF, carry) && xdc_ir_write(l->g, XDC_X64_OF, bin(l, XDC_IR_XOR, 1, bit(l, low, 7), carry)) && wide_write(l, x->a, x->n, r);
        }
        case O_WNEG: {
            const unsigned bits = 8u * x->n;
            r = bin(l, XDC_IR_SUB, bits, cst(l, bits, 0), wide_read(l, x->a, NULL, 0, x->n));
            return flags_unknown(l) && wide_write(l, x->a, x->n, r);
        }
        case O_MUL16:
        case O_MUL16C:
            a = pair_read(l, x->b[0]);
            b = x->op == O_MUL16 ? pair_read(l, x->b[2]) : resize(l, rd8(l, x->b[2]), 8, 16);
            return flags_unknown(l) && pair_write(l, x->a[0], bin(l, XDC_IR_MUL, 16, a, b)) && lose(l, 0) && wr8(l, 1, cst(l, 8, 0));
        case O_SWITCH: return lift_switch(l, x);
        case O_JMP: {
            const uint32_t to = block_at(l, x->target);
            return to != XDC_IR_NONE && xdc_ir_jump(l->g, to);
        }
        case O_BRBS: case O_BRBC: {
            const uint32_t yes = block_at(l, x->target), no = block_at(l, next);
            const xdc_ir_id flag = flag_read(l, x->k);
            return yes != XDC_IR_NONE && no != XDC_IR_NONE && flag != XDC_IR_NONE && xdc_ir_branch(l->g, x->op == O_BRBS ? flag : inv(l, flag), yes, no);
        }
        case O_SBRC: case O_SBRS: case O_CPSE: {
            uint32_t to[2];
            if (avr_next(&l->c, l->current, to) != 2) return false;
            const uint32_t yes = block_at(l, to[1]), no = block_at(l, to[0]);
            xdc_ir_id skip;
            if (x->op == O_CPSE) skip = bin(l, XDC_IR_EQ, 1, rd8(l, x->d), rd8(l, x->r));
            else {
                skip = bit(l, rd8(l, x->r), x->k);
                if (x->op == O_SBRC) skip = inv(l, skip);
            }
            return yes != XDC_IR_NONE && no != XDC_IR_NONE && skip != XDC_IR_NONE && xdc_ir_branch(l->g, skip, yes, no);
        }
        case O_CALL:
        case O_TAIL:
        case O_ICALL:
        case O_IJMP: return lift_call(l, x);
        case O_RET: return lift_return(l);
        default: return false;
    }
}
/* What the function has when its first instruction runs: its arguments,
 * which the caller left in the register pairs from r24 down and which stand
 * here as the x86 arguments on the stack; nothing in the other registers a
 * call may change; 0 in r1. */
static bool lift_entry(avr_lifter *l)
{
    const unsigned parameters = l->parameters;
    for (unsigned j = 0; j < 9; j++) {
        const unsigned lo = 24 - 2 * j;
        if (j < parameters && !pair_write(l, lo, load(l, at_stack(l, 4 + 4 * (int32_t)j), 16))) return false;
    }
    if (!xdc_ir_write(l->g, XDC_AVR_R1, cst(l, 32, 0))) return false;
    for (unsigned v = 0; v < 16; v++) l->entry[v] = xdc_ir_read(l->g, v);
    l->entry_r01[0] = xdc_ir_read(l->g, XDC_AVR_R0);
    l->entry_r01[1] = xdc_ir_read(l->g, XDC_AVR_R1);
    return true;
}
bool xdc_avr_lift(const xdc_avr_input *input, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *result)
{
    if (result) memset(result, 0, sizeof(*result));
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    const xdc_x64_input *in = input ? &input->base : NULL;
    uint32_t start, end;
    const xdc_avr_image body = {in ? in->code : NULL, in ? in->code_valid : NULL, in ? in->code_size : 0, in ? in->address : 0, NULL, 0};
    if (!in || !in->code || !in->code_size || !in->x86_32 || in->parameter_count || in->callee_count > 64 || (in->callee_count && !in->callees) || in->return_type.kind == XDC_IR_FLOAT ||
        in->return_type.bits > 64 || !body_extent(&body, &start, &end)) {
        xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "AVR: invalid function input");
        return false;
    }
    avr_lifter *l = calloc(1, sizeof(*l));
    if (!l) {
        xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "AVR: lifter allocation");
        return false;
    }
    l->input = input;
    l->g = g;
    l->result = result;
    l->current = SIZE_MAX;
    const size_t limit = options && options->max_instructions ? options->max_instructions : 100000, block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    unsigned budget = 4000;
    const char *problem = NULL;
    bool ok = limit <= 1000000 && block_limit <= 65536;
    if (!ok) i_error(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid graph limits", start);
    if (ok && !avr_open(&l->c, &input->image, start, end, true, limit, NULL, &budget)) {
        const bool decode = l->c.problem && !strcmp(l->c.problem, "an instruction this decompiler does not describe");
        i_error(l, l->c.problem ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_OUT_OF_MEMORY, !l->c.problem ? "resource-limit" : decode ? "unsupported-semantics" : "stack-allocation",
                l->c.problem ? l->c.problem : "instruction allocation", l->c.problem ? l->c.problem_at : start);
        ok = false;
    }
    if (ok && (l->c.inputs & ~ARG_REGS)) {
        i_error(l, XXDECOMPILER_UNSUPPORTED, "signature", "the body reads a register that holds no argument", start);
        ok = false;
    }
    if (ok && !avr_collect(&l->c, l->calls, 64, &l->call_count, &problem)) {
        i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", problem ? problem : "direct call target scan", start);
        ok = false;
    }
    unsigned widths[XDC_AVR_VARIABLES];
    for (unsigned i = 0; i < XDC_AVR_VARIABLES; i++)
        widths[i] = i < 16 || i >= XDC_X64_VARIABLES ? 32 : ((i >= XDC_X64_XMM0 && i < XDC_X64_FP_STATE) || i >= XDC_X64_XMM_HIGH0) ? 64 : i < 21 ? 1 : 0;
    if (ok) {
        l->blocks = malloc((l->c.count + 1) * sizeof(*l->blocks));
        ok = l->blocks && xdc_ir_graph_init(g, widths, XDC_AVR_VARIABLES, limit * 128 + 128, block_limit);
        if (!ok) i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", start);
    }
    if (ok) {
        g->external_objects = in->c_object_model;
        g->window16 = l->c.escapes; /* Else no number carries an address of the frame. */
        xdc_ir_type pointer = i_type(32);
        pointer.kind = XDC_IR_POINTER;
        const xdc_ir_id stack = xdc_ir_make(g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, i_origin(l, 0));
        ok = xdc_ir_set_initial(g, XDC_X64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, i_memory(), NULL, 0, 0, i_origin(l, 0))) && xdc_ir_set_initial(g, XDC_X64_SP, stack);
        l->stack = stack;
        l->parameters = parameter_pairs(l->c.inputs);
        /* What a call may change and no argument came in holds nothing. */
        for (unsigned lo = 18; ok && lo < 32; lo += 2)
            if (lo != 28 && !(lo < 26 && (24 - lo) / 2 < l->parameters))
                ok = xdc_ir_set_initial(g, pair_variable[lo / 2], xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, 0, i_origin(l, lo)));
        ok = ok && xdc_ir_set_initial(g, XDC_AVR_R0, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, 0, i_origin(l, 0)));
        for (unsigned i = XDC_X64_CF; ok && i <= XDC_X64_PF; i++) ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(1), NULL, 0, 0, i_origin(l, i)));
        if (!ok) i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "entry state allocation", start);
    }
    /* A jump back to the first instruction: what the function has on entry
     * then needs a block before it, at the odd address no instruction has. */
    const bool looped = ok && l->c.leader[0];
    uint32_t before = XDC_IR_NONE;
    if (looped) {
        before = xdc_ir_add_block(g, in->address + 1);
        ok = before != XDC_IR_NONE;
    }
    /* Address order, with the entry first: it is block 0. */
    for (size_t pass = 0; ok && pass < 2; pass++)
        for (uint32_t at = start; ok && at < end; at += 2) {
            const size_t i = avr_index(&l->c, at);
            if (i == SIZE_MAX || (pass == 0) != (at == start)) continue;
            l->blocks[i] = xdc_ir_add_block(g, (uint64_t)XDC_AVR_FLASH + at);
            ok = l->blocks[i] != XDC_IR_NONE;
        }
    if (looped) {
        l->current = 0;
        ok = ok && xdc_ir_begin_block(g, before) && lift_entry(l) && xdc_ir_jump(g, l->blocks[0]);
    }
    for (uint32_t at = start; ok && at < end; at += 2) {
        const size_t i = avr_index(&l->c, at);
        if (i == SIZE_MAX) continue;
        l->current = i;
        l->sequence = 0;
        l->written_now = 0;
        ok = xdc_ir_begin_block(g, l->blocks[i]);
        if (ok && !l->c.states[i].reached) {
            /* Decoded and never come to: after a call that does not return. */
            ok = xdc_ir_trap(g);
            continue;
        }
        if (ok && at == start && !looped) ok = lift_entry(l);
        ok = ok && lift(l);
        if (ok && g->blocks[g->current_block].terminator == XDC_IR_OPEN) {
            /* The stack pointer the instruction leaves. */
            avr_state after = l->c.states[i];
            bool leaves;
            ok = avr_step(&l->c, i, &after, &leaves) && (after.sp == l->c.states[i].sp || xdc_ir_write(g, XDC_X64_SP, at_stack(l, after.sp)));
            /* A pair that has come to hold a known address of the frame: the variable gets it. */
            for (unsigned lo = 2; ok && lo < 32; lo += 2) {
                int32_t is, was;
                if (frame_pair(&after, lo, &is) && !(frame_pair(l->c.states + i, lo, &was) && was == is && !(l->written_now >> lo & 3))) ok = xdc_ir_write(g, pair_variable[lo / 2], frame_address(l, is));
            }
        }
        if (ok && g->blocks[g->current_block].terminator == XDC_IR_OPEN) {
            const uint32_t next = block_at(l, at + l->c.insns[i].length);
            ok = next != XDC_IR_NONE && xdc_ir_jump(g, next);
        }
        if (!ok && (!result || result->status == XXDECOMPILER_OK))
            i_error(l, g->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, g->error ? "resource-limit" : "unsupported-semantics", g->error ? g->error : "instruction semantics", at);
    }
    free(l->blocks);
    avr_free(&l->c);
    free(l);
    return ok;
}
