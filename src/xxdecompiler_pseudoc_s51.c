/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_s51.h"
#include "xxdecompiler_internal.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- instructions --------------------------------------------------------- */
/* What an instruction reads and writes, by bit: R0..R7, then these. */
enum { R_A = 8, R_B, R_DPL, R_DPH, F_CY, F_OV, F_F0, F_F1 };
#define BIT(r) (1u << (r))
#define ARGS (BIT(R_DPL) | BIT(R_DPH) | BIT(R_B) | BIT(R_A))
#define ARGS8 (ARGS | 0xf0u)
/* The bytes of an argument and of a result, the lowest first: four, and R4..R7 for one of eight bytes. */
static const uint8_t arg_register[8] = {R_DPL, R_DPH, R_B, R_A, 4, 5, 6, 7};
enum {
    I_BAD, I_NOP,
    I_MOV,                 /* d = s */
    I_ADD, I_ADDC, I_SUBB, /* A and s */
    I_ORL, I_ANL, I_XRL,   /* d and s */
    I_INC, I_DEC,          /* d */
    I_XCH,                 /* A with s */
    I_SWAP, I_RL, I_RLC, I_RR, I_RRC, I_CPL, /* A */
    I_MUL, I_DIV,
    I_INCDPTR, I_MOVDPTR /* imm */,
    I_PUSH /* s */, I_POP /* d */,
    I_JMP, I_JZ, I_JNZ, I_JC, I_JNC,
    I_JB, I_JNB, I_JBC,    /* bit */
    I_JXF,                 /* Jump where F0 and F1 differ. */
    I_CJNE,                /* d with s; CY = d < s */
    I_DJNZ,                /* d */
    I_CALL, I_RET,
    I_SETB, I_CLRB, I_CPLB, /* bit */
    I_MOVCB, I_MOVBC,       /* CY = bit; bit = CY */
    I_ANLC, I_ORLC,         /* CY and bit, or its inverse */
    I_JMPA,                 /* JMP @A+DPTR */
    I_DROP,                 /* SP -= imm: DEC SP, or MOV A,SP; ADD A,#-n; MOV SP,A, which leaves A, CY and OV to nobody. */
    /* What the walk makes of them. */
    I_TAIL,  /* A jump out of the function: a call and a return. */
    I_SWITCH, /* JMP @A+DPTR into imm jumps at target, s.n bytes each by A; or, s.n 1, by a table of addresses there and the register d. */
    I_ENTER,  /* An LCALL of a place in the function that pushes the address of a function and returns to that: a jump there, */
    I_THROUGH /* and the RET: a call of that function, which goes on at target. Without the LCALL a call and a return: target is NONE.
               * imm: the bytes it takes off the stack. */
};
enum { O_NONE, O_REG, O_SFR, O_MEM /* internal memory at n */, O_IND /* internal memory at R0 or R1 */, O_IMM, O_XDPTR, O_CDPTR /* the program at A+DPTR */, O_CPC /* at A + target */,
       O_SP /* the stack pointer, read: followed in a called function, not lifted */, O_XIND /* external memory at P2:R0 or P2:R1: followed in a called function, not lifted */, O_BAD };
enum { B_NONE, B_FLAG, B_REG, B_MEM, B_SFR, B_BAD };
enum { WHY_NONE, WHY_SFR, WHY_OTHER };
typedef struct s5_operand {
    uint8_t kind, n; /* REG: the register. MEM: the address. IND: 0 or 1. IMM: the byte. */
} s5_operand;
typedef struct s5_bit {
    uint8_t kind, at, n; /* FLAG: at is F_*. REG: bit n of register at. MEM: bit n of the byte of internal memory at. */
} s5_bit;
typedef struct s5_insn {
    uint8_t op, length, why;
    s5_operand d, s;
    s5_bit bit;
    bool inverted;
    uint16_t imm;
    uint32_t target;
} s5_insn;
typedef struct s5_sum {
    bool complete, returns;
    uint16_t inputs; /* Read before it is written: what only saves a register to put it back is no reading of it. */
    uint16_t may;    /* Written on some way, and not what it was again at every return. */
    uint16_t must;   /* Written, whole, on every way to every return. */
    uint16_t fresh;  /* And not consumed since, at every return. */
    uint16_t clean;  /* Nor copied. */
    bool stack;      /* It, or a function it calls, reads the stack pointer: it may take arguments from the stack. */
    uint8_t reach;   /* Then: so many bytes below its return address, or REACH_UNKNOWN. */
    bool pokes;      /* And it may write there. */
    const char *problem;
    /* SDCC's own function that reads or writes through a pointer to any memory (B says which, DPTR where),
     * known by its bytes: it leaves DPH as it was, or 0 where B says the internal memory or the paged one. */
    bool generic_pointer;
} s5_sum;
typedef struct s5_entry {
    uint32_t target;
    uint8_t state; /* 1 while it is being followed, 2 when known. */
    bool used;
    unsigned depth;
    s5_sum sum;
} s5_entry;
enum { S5_ENTRIES = 160, S5_DEPTH = 40, S5_BUDGET = 300000, S5_CAPACITY = 20000 };
typedef struct s5_world {
    const xdc_s51_image *program;
    s5_entry entries[S5_ENTRIES];
    size_t count;
    unsigned budget, depth, lowest;
    bool failed; /* An allocation. */
} s5_world;
typedef struct s5_state {
    bool reached;
    int8_t sp; /* The stack pointer less its incoming value. */
    uint16_t must, may, fresh, clean;
    uint16_t hollow; /* What a called function may have written and did not write on every way: no argument for another. */
    /* What a register, or a byte the function pushed, may hold: bit r the incoming value of register r, bit 15 any other value. */
    uint16_t tag[12], cell[XDC_S51_STACK_CELLS + 1];
} s5_state;
typedef struct s5_node {
    s5_insn x;
    uint32_t where;
    s5_sum sum; /* Of a call. */
    uint8_t stacked; /* Bytes of the stack given to it: pushed, and thrown away right after it. */
} s5_node;
typedef struct s5_code {
    s5_world *w;
    uint32_t start, end; /* The function, or all of the program for a callee. */
    bool strict;         /* The function itself: what leaves it is another function. */
    s5_node *nodes;
    s5_state *states;
    uint16_t *live, *after;
    uint32_t *map; /* By address: the instruction, or NONE. */
    uint8_t *leader;
    size_t count, capacity;
    const char *problem;
    uint32_t problem_at;
    uint16_t inputs, passed, may, must, fresh, clean, kept, result_set;
    bool stack; /* As s5_sum.stack. */
    uint8_t reach;
    bool pokes;
    bool upper, no_upper; /* At some return R4..R7 hold what the function made and has not used; at some, neither that nor what came in. */
    uint16_t written;   /* At every return: written whole and not read since, a register put back as it was too. */
    uint16_t left[12];  /* By register: what it may hold at a return (as s5_state.tag). */
    bool returns;
    unsigned result; /* Bytes. */
    int deepest;
    struct {
        uint32_t ret, back;
    } through[32]; /* The RETs of I_ENTER. */
    unsigned through_count;
} s5_code;
#define NONE UINT32_MAX
#define REACH_UNKNOWN 255
#define TAG_OTHER UINT16_C(0x8000)
static void s5_free(s5_code *c)
{
    free(c->nodes);
    free(c->states);
    free(c->live);
    free(c->after);
    free(c->map);
    free(c->leader);
    memset(c, 0, sizeof(*c));
}
static bool s5_problem(s5_code *c, const char *text, uint32_t at)
{
    if (!c->problem) {
        c->problem = text;
        c->problem_at = at;
    }
    return false;
}
static bool mem(const xdc_s51_image *p, uint32_t at, size_t count, const uint8_t **out)
{
    if (!p || !p->code || p->address < XDC_S51_CODE) return false;
    const uint64_t address = (uint64_t)XDC_S51_CODE + at;
    if (address < p->address || address - p->address > p->size || count > p->size - (address - p->address)) return false;
    const size_t offset = (size_t)(address - p->address);
    if (p->valid)
        for (size_t i = 0; i < count; i++)
            if (!p->valid[offset + i]) return false;
    *out = p->code + offset;
    return true;
}
/* A direct address: a register, a byte of internal memory, or a special function register that is neither. */
static s5_operand direct(uint8_t a)
{
    if (a < 8) return (s5_operand){O_REG, a};
    if (a < 0x80) return (s5_operand){O_MEM, a};
    if (a == 0x81) return (s5_operand){O_SP, 0};
    if (a == 0x82) return (s5_operand){O_REG, R_DPL};
    if (a == 0x83) return (s5_operand){O_REG, R_DPH};
    if (a == 0xe0) return (s5_operand){O_REG, R_A};
    if (a == 0xf0) return (s5_operand){O_REG, R_B};
    return (s5_operand){a == 0xd0 ? O_BAD : O_SFR, a};
}
static s5_bit bit_of(uint8_t b)
{
    if (b < 0x80) return (s5_bit){B_MEM, (uint8_t)(0x20 + (b >> 3)), (uint8_t)(b & 7)};
    if ((b & 0xf8) == 0xe0) return (s5_bit){B_REG, R_A, (uint8_t)(b & 7)};
    if ((b & 0xf8) == 0xf0) return (s5_bit){B_REG, R_B, (uint8_t)(b & 7)};
    if (b == 0xd7) return (s5_bit){B_FLAG, F_CY, 0};
    if (b == 0xd2) return (s5_bit){B_FLAG, F_OV, 0};
    if (b == 0xd5) return (s5_bit){B_FLAG, F_F0, 0};
    if (b == 0xd1) return (s5_bit){B_FLAG, F_F1, 0};
    return (s5_bit){(b & 0xf8) == 0xd0 ? B_BAD : B_SFR, b, 0};
}
/* The operand the low four bits of an opcode name: 4 #, 5 direct, 6..7 @Ri, 8..15 Rn. */
static s5_operand low_operand(unsigned low, const uint8_t *b, unsigned *n)
{
    if (low == 4) return (s5_operand){O_IMM, b[(*n)++]};
    if (low == 5) return direct(b[(*n)++]);
    if (low < 8) return (s5_operand){O_IND, (uint8_t)(low & 1)};
    return (s5_operand){O_REG, (uint8_t)(low & 7)};
}
static bool s5_decode(const xdc_s51_image *program, uint32_t at, s5_insn *x)
{
    uint8_t b[4] = {0, 0, 0, 0};
    unsigned have = 0, n = 1;
    const uint8_t *p;
    const s5_operand a = {O_REG, R_A};
    int rel = -1; /* The byte the distance of a jump is in. */
    memset(x, 0, sizeof(*x));
    for (; have < 3 && mem(program, at + have, 1, &p); have++) b[have] = *p;
    if (!have) return false;
    const uint8_t op = b[0];
    const unsigned low = op & 15, high = op >> 4;
    if (low >= 4) {
        static const uint8_t alu[16] = {0, 0, I_ADD, I_ADDC, I_ORL, I_ANL, I_XRL, 0, 0, I_SUBB};
        switch (high) {
            case 0:
            case 1:
                x->op = high ? I_DEC : I_INC;
                x->d = low == 4 ? a : low_operand(low, b, &n);
                break;
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 9:
                x->op = alu[high];
                x->d = a;
                x->s = low_operand(low, b, &n);
                break;
            case 7:
                x->op = I_MOV;
                x->d = low == 4 ? a : low_operand(low, b, &n);
                x->s = (s5_operand){O_IMM, b[n++]};
                break;
            case 8:
                if (low == 4) x->op = I_DIV;
                else {
                    x->op = I_MOV;
                    x->s = low_operand(low, b, &n);
                    x->d = direct(b[n++]);
                }
                break;
            case 10:
                if (low == 4) x->op = I_MUL;
                else if (low == 5) x->op = I_BAD;
                else {
                    x->op = I_MOV;
                    x->d = low_operand(low, b, &n);
                    x->s = direct(b[n++]);
                }
                break;
            case 11:
                x->op = I_CJNE;
                if (low == 4 || low == 5) x->d = a, x->s = low_operand(low, b, &n);
                else x->d = low_operand(low, b, &n), x->s = (s5_operand){O_IMM, b[n++]};
                rel = (int)n++;
                break;
            case 12:
                if (low == 4) x->op = I_SWAP;
                else x->op = I_XCH, x->d = a, x->s = low_operand(low, b, &n);
                break;
            case 13:
                if (low == 4 || low == 6 || low == 7) x->op = I_BAD, x->why = WHY_OTHER; /* DA A, XCHD */
                else x->op = I_DJNZ, x->d = low_operand(low, b, &n), rel = (int)n++;
                break;
            case 14:
                x->op = I_MOV;
                x->d = a;
                x->s = low == 4 ? (s5_operand){O_IMM, 0} : low_operand(low, b, &n);
                break;
            default:
                if (low == 4) x->op = I_CPL;
                else x->op = I_MOV, x->d = low_operand(low, b, &n), x->s = a;
                break;
        }
    } else if (low == 1) {
        x->op = op & 0x10 ? I_CALL : I_JMP;
        x->target = ((at + 2) & 0xf800) | (uint32_t)(op >> 5) << 8 | b[1];
        n = 2;
    } else {
        switch (op) {
            case 0x00: x->op = I_NOP; break;
            case 0x02:
            case 0x12:
                x->op = op == 0x02 ? I_JMP : I_CALL;
                x->target = (uint32_t)b[1] << 8 | b[2];
                n = 3;
                break;
            case 0x22: x->op = I_RET; break;
            case 0x03: x->op = I_RR; break;
            case 0x13: x->op = I_RRC; break;
            case 0x23: x->op = I_RL; break;
            case 0x33: x->op = I_RLC; break;
            case 0x10:
            case 0x20:
            case 0x30:
                x->op = op == 0x10 ? I_JBC : op == 0x20 ? I_JB : I_JNB;
                x->bit = bit_of(b[n++]);
                rel = (int)n++;
                break;
            case 0x40: x->op = I_JC, rel = (int)n++; break;
            case 0x50: x->op = I_JNC, rel = (int)n++; break;
            case 0x60: x->op = I_JZ, rel = (int)n++; break;
            case 0x70: x->op = I_JNZ, rel = (int)n++; break;
            case 0x80: x->op = I_JMP, rel = (int)n++; break;
            case 0x42:
            case 0x52:
            case 0x62:
                x->op = op == 0x42 ? I_ORL : op == 0x52 ? I_ANL : I_XRL;
                x->d = direct(b[n++]);
                x->s = a;
                break;
            case 0x43:
            case 0x53:
            case 0x63:
                x->op = op == 0x43 ? I_ORL : op == 0x53 ? I_ANL : I_XRL;
                x->d = direct(b[n++]);
                x->s = (s5_operand){O_IMM, b[n++]};
                break;
            case 0x72:
            case 0xa0:
                x->op = I_ORLC, x->bit = bit_of(b[n++]), x->inverted = op == 0xa0;
                break;
            case 0x82:
            case 0xb0:
                x->op = I_ANLC, x->bit = bit_of(b[n++]), x->inverted = op == 0xb0;
                break;
            case 0x92: x->op = I_MOVBC, x->bit = bit_of(b[n++]); break;
            case 0xa2: x->op = I_MOVCB, x->bit = bit_of(b[n++]); break;
            case 0xb2: x->op = I_CPLB, x->bit = bit_of(b[n++]); break;
            case 0xc2: x->op = I_CLRB, x->bit = bit_of(b[n++]); break;
            case 0xd2: x->op = I_SETB, x->bit = bit_of(b[n++]); break;
            case 0xb3: x->op = I_CPLB, x->bit = (s5_bit){B_FLAG, F_CY, 0}; break;
            case 0xc3: x->op = I_CLRB, x->bit = (s5_bit){B_FLAG, F_CY, 0}; break;
            case 0xd3: x->op = I_SETB, x->bit = (s5_bit){B_FLAG, F_CY, 0}; break;
            case 0x73: x->op = I_JMPA; break;
            case 0x83:
                x->op = I_MOV, x->d = a, x->s = (s5_operand){O_CPC, 0};
                x->target = (at + 1) & 0xffff;
                break;
            case 0x93: x->op = I_MOV, x->d = a, x->s = (s5_operand){O_CDPTR, 0}; break;
            case 0x90:
                x->op = I_MOVDPTR;
                x->imm = (uint16_t)(b[1] << 8 | b[2]);
                n = 3;
                break;
            case 0xa3: x->op = I_INCDPTR; break;
            case 0xc0: x->op = I_PUSH, x->s = direct(b[n++]); break;
            case 0xd0: x->op = I_POP, x->d = direct(b[n++]); break;
            case 0xe0: x->op = I_MOV, x->d = a, x->s = (s5_operand){O_XDPTR, 0}; break;
            case 0xf0: x->op = I_MOV, x->d = (s5_operand){O_XDPTR, 0}, x->s = a; break;
            case 0xe2:
            case 0xe3: x->op = I_MOV, x->d = a, x->s = (s5_operand){O_XIND, (uint8_t)(op & 1)}; break;
            case 0xf2:
            case 0xf3: x->op = I_MOV, x->d = (s5_operand){O_XIND, (uint8_t)(op & 1)}, x->s = a; break;
            default: x->op = I_BAD, x->why = WHY_OTHER; break; /* RETI */
        }
    }
    if (n > have) return false;
    if (x->op == I_MOV && x->d.kind == O_REG && x->d.n == R_A && x->s.kind == O_SP && mem(program, at + 2, 4, &p) && p[0] == 0x24 && p[1] >= 0x80 && p[2] == 0xf5 && p[3] == 0x81) {
        x->op = I_DROP, x->s = (s5_operand){O_NONE, 0}, x->imm = (uint16_t)(256 - p[1]);
        n = 6;
    } else if (x->op == I_DEC && x->d.kind == O_SP) x->op = I_DROP, x->d = (s5_operand){O_NONE, 0}, x->imm = 1;
    /* MOV A,PSW; SWAP A; XRL A,PSW; JB ACC.1,there: bit 1 is F1 xor what was bit 5, F0. Of A nothing is left: here MOV A,R2
     * follows and there CLR C; MOV A,R2. Only this use of PSW as a byte is known (the sum of SDCC's floating-point library). */
    if (op == 0xe5 && mem(program, at, 9, &p) && !memcmp(p, "\xe5\xd0\xc4\x65\xd0\x20\xe1", 7) && p[8] == 0xea) {
        const uint32_t there = (at + 8 + (uint32_t)(int32_t)(int8_t)p[7]) & 0xffff;
        if (mem(program, there, 2, &p) && p[0] == 0xc3 && p[1] == 0xea) {
            x->op = I_JXF, x->d = x->s = (s5_operand){O_NONE, 0}, x->target = there, x->length = 8;
            return true;
        }
    }
    if (x->d.kind == O_SP || (x->s.kind == O_SP && (x->op != I_MOV || op == 0x85))) x->d.kind = O_BAD; /* Read by a MOV, else not described. */
    if (x->d.kind == O_BAD || x->s.kind == O_BAD || x->bit.kind == B_BAD) x->op = I_BAD, x->why = WHY_SFR;
    if (rel >= 0) x->target = (at + n + (uint32_t)(int32_t)(int8_t)b[rel]) & 0xffff;
    x->length = (uint8_t)n;
    return true;
}
static uint16_t op_reads(s5_operand o)
{
    switch (o.kind) {
        case O_REG:
        case O_IND:
        case O_XIND: return (uint16_t)BIT(o.n);
        case O_XDPTR: return BIT(R_DPL) | BIT(R_DPH);
        case O_CDPTR: return BIT(R_A) | BIT(R_DPL) | BIT(R_DPH);
        case O_CPC: return BIT(R_A);
        default: return 0;
    }
}
/* What a write to it reads: where it is. */
static uint16_t op_address(s5_operand o)
{
    return o.kind == O_IND || o.kind == O_XIND ? (uint16_t)BIT(o.n) : o.kind == O_XDPTR ? BIT(R_DPL) | BIT(R_DPH) : 0;
}
static uint16_t op_writes(s5_operand o)
{
    return o.kind == O_REG ? (uint16_t)BIT(o.n) : 0;
}
/* What an instruction that is no call reads, writes whole (*writes) and writes a part of (*part). */
static void s5_rw(const s5_insn *x, uint16_t *reads, uint16_t *writes, uint16_t *part)
{
    uint16_t r = 0, w = 0, some = 0;
    const s5_bit *b = &x->bit;
    const uint16_t bit_read = b->kind == B_FLAG || b->kind == B_REG ? (uint16_t)BIT(b->at) : 0;
    switch (x->op) {
        case I_MOV: r = op_reads(x->s) | op_address(x->d), w = op_writes(x->d); break;
        case I_ADD: r = BIT(R_A) | op_reads(x->s), w = BIT(R_A) | BIT(F_CY) | BIT(F_OV); break;
        case I_ADDC:
        case I_SUBB:
            r = BIT(R_A) | BIT(F_CY) | op_reads(x->s), w = BIT(R_A) | BIT(F_CY) | BIT(F_OV);
            if (x->op == I_SUBB && x->s.kind == O_REG && x->s.n == R_A) r = BIT(F_CY); /* A less itself: the borrow alone, in every bit. */
            break;
        case I_ORL:
        case I_ANL:
        case I_XRL: r = op_reads(x->d) | op_reads(x->s), w = op_writes(x->d); break;
        case I_INC:
        case I_DEC:
        case I_DJNZ: r = op_reads(x->d), w = op_writes(x->d); break;
        case I_XCH: r = BIT(R_A) | op_reads(x->s), w = BIT(R_A) | op_writes(x->s); break;
        case I_SWAP:
        case I_RL:
        case I_RR:
        case I_CPL: r = w = BIT(R_A); break;
        case I_RLC:
        case I_RRC: r = w = BIT(R_A) | BIT(F_CY); break;
        case I_MUL:
        case I_DIV: r = BIT(R_A) | BIT(R_B), w = BIT(R_A) | BIT(R_B) | BIT(F_CY) | BIT(F_OV); break;
        case I_INCDPTR: r = w = BIT(R_DPL) | BIT(R_DPH); break;
        case I_MOVDPTR: w = BIT(R_DPL) | BIT(R_DPH); break;
        case I_PUSH: r = op_reads(x->s); break;
        case I_POP: w = op_writes(x->d); break;
        case I_JZ:
        case I_JNZ: r = BIT(R_A); break;
        case I_JC:
        case I_JNC: r = BIT(F_CY); break;
        case I_JB:
        case I_JNB: r = bit_read; break;
        case I_JXF: r = BIT(F_F0) | BIT(F_F1); break;
        case I_CJNE: r = op_reads(x->d) | op_reads(x->s), w = BIT(F_CY); break;
        case I_JBC:
        case I_CPLB:
            r = bit_read;
            if (b->kind == B_FLAG) w = bit_read;
            else some = bit_read;
            break;
        case I_SETB:
        case I_CLRB:
            if (b->kind == B_FLAG) w = bit_read;
            else r = some = bit_read;
            break;
        case I_MOVCB: r = bit_read, w = BIT(F_CY); break;
        case I_MOVBC:
            r = BIT(F_CY);
            if (b->kind == B_FLAG) w = bit_read;
            else r |= bit_read, some = bit_read;
            break;
        case I_ANLC:
        case I_ORLC: r = BIT(F_CY) | bit_read, w = BIT(F_CY); break;
        case I_JMPA: r = BIT(R_A) | BIT(R_DPL) | BIT(R_DPH); break;
        case I_SWITCH:
            if (x->s.n != 1) r = BIT(R_A);
            else r = op_reads(x->d), w = BIT(R_A) | BIT(R_DPL) | BIT(R_DPH) | BIT(F_CY) | BIT(F_OV);
            break;
        case I_DROP: w = x->d.kind == O_REG ? BIT(R_A) | BIT(F_CY) | BIT(F_OV) : 0; break;
        default: break;
    }
    *reads = r, *writes = w, *part = some;
}

/* ---- the functions the code calls ------------------------------------------ */
static bool s5_function(s5_code *c, s5_world *w, uint32_t start, uint32_t end, bool strict);
static s5_sum sum_problem(const char *problem)
{
    return (s5_sum){.problem = problem};
}
/* __gptrget and __gptrput of SDCC 4.5.0's library, whole. */
static bool s5_generic_pointer(const xdc_s51_image *program, uint32_t target)
{
    static const uint8_t get[28] = {0x20, 0xf7, 0x14, 0x30, 0xf6, 0x14, 0x88, 0x83, 0xa8, 0x82, 0x20, 0xf5, 0x07, 0xe6, 0xa8, 0x83, 0x75, 0x83, 0x00, 0x22, 0xe2, 0x80, 0xf7, 0xe4, 0x93, 0x22, 0xe0, 0x22};
    static const uint8_t put[27] = {0x20, 0xf7, 0x11, 0x30, 0xf6, 0x13, 0x88, 0x83, 0xa8, 0x82, 0x20, 0xf5, 0x09, 0xf6, 0xa8, 0x83, 0x75, 0x83, 0x00, 0x22, 0x80, 0xfe, 0xf2, 0x80, 0xf5, 0xf0, 0x22};
    const uint8_t *p;
    return (mem(program, target, sizeof(get), &p) && !memcmp(p, get, sizeof(get))) || (mem(program, target, sizeof(put), &p) && !memcmp(p, put, sizeof(put)));
}
static bool same_sum(const s5_sum *a, const s5_sum *b)
{
    return a->complete == b->complete && a->returns == b->returns && a->inputs == b->inputs && a->may == b->may && a->must == b->must && a->fresh == b->fresh && a->clean == b->clean && a->stack == b->stack && a->reach == b->reach && a->pokes == b->pokes;
}
/* What the function at an address does, as its caller sees it. One that calls
 * itself, or is called by what it calls, is followed with what is known of it
 * so far, again until that no longer changes. */
static s5_sum s5_called(s5_world *w, uint32_t target)
{
    for (size_t i = 0; i < w->count; i++) {
        s5_entry *e = w->entries + i;
        if (e->target != target) continue;
        if (e->state == 1) {
            e->used = true;
            if (e->depth < w->lowest) w->lowest = e->depth;
        }
        return e->sum;
    }
    if (w->count == S5_ENTRIES || w->depth >= S5_DEPTH) return sum_problem("calls nested deeper than this follows");
    const size_t index = w->count++;
    s5_entry *e = w->entries + index;
    const unsigned outer = w->lowest;
    unsigned mine = UINT_MAX;
    e->target = target;
    e->state = 1;
    e->depth = ++w->depth;
    /* Before anything is known of it: it returns, having read nothing and written everything. */
    e->sum = (s5_sum){.complete = true, .returns = true, .must = 0xffff, .fresh = 0xffff, .clean = 0xffff};
    for (unsigned round = 0;; round++) {
        s5_sum now;
        s5_code *c = calloc(1, sizeof(*c));
        e->used = false;
        w->lowest = UINT_MAX;
        w->count = index + 1; /* What was found with the last guess is found again. */
        if (!c || !s5_function(c, w, target, target, false)) {
            w->failed = true;
            now = sum_problem("out of memory");
        } else if (c->problem) now = sum_problem(c->problem);
        else now = (s5_sum){.complete = true, .returns = c->returns, .inputs = c->inputs, .may = c->may, .must = c->returns ? c->must : 0xffff, .fresh = c->returns ? c->fresh : 0xffff,
                            .clean = c->returns ? c->clean : 0xffff, .stack = c->stack, .reach = c->reach, .pokes = c->pokes, .generic_pointer = s5_generic_pointer(w->program, target)};
        if (c) s5_free(c);
        free(c);
        mine = w->lowest;
        if (!now.complete || !e->used || same_sum(&now, &e->sum)) {
            e->sum = now;
            break;
        }
        if (round == 16) {
            e->sum = sum_problem("functions that call each other in a way this does not follow");
            break;
        }
        e->sum = now;
    }
    w->depth--;
    const s5_sum result = e->sum;
    if (mine < e->depth) {
        /* It rests on a guess about a function that is still being followed: not kept. */
        w->count = index;
        w->lowest = outer < mine ? outer : mine;
    } else {
        e->state = 2;
        w->lowest = outer;
    }
    return result;
}

/* ---- the code of a function ------------------------------------------------- */
static size_t s5_index(const s5_code *c, uint32_t at)
{
    return at < 0x10000 && c->map[at] != NONE ? c->map[at] : SIZE_MAX;
}
/* On at its target and nowhere else. */
static bool goes_to(unsigned op)
{
    return op == I_JMP || op == I_ENTER || op == I_THROUGH;
}
static bool is_conditional(unsigned op)
{
    return op == I_JZ || op == I_JNZ || op == I_JC || op == I_JNC || op == I_JB || op == I_JNB || op == I_JBC || op == I_JXF || op == I_CJNE || op == I_DJNZ;
}
/* A table of jumps after JMP @A+DPTR, as SDCC writes a switch: MOV DPTR,#table
 * before it, the table after it, an LJMP (or, all of them, an SJMP) into the
 * function for each case. The table ends where the first case begins. */
static uint32_t table_target(const s5_code *c, uint32_t table, unsigned stride, unsigned k)
{
    const uint8_t *p;
    if (!mem(c->w->program, table + stride * k, stride, &p) || p[0] != (stride == 3 ? 0x02 : 0x80)) return NONE;
    return stride == 3 ? (uint32_t)p[1] << 8 | p[2] : (table + stride * k + 2 + (uint32_t)(int32_t)(int8_t)p[1]) & 0xffff;
}
static bool s5_switch(const s5_code *c, uint32_t at, s5_insn *x)
{
    const uint8_t *p;
    const uint32_t table = at + 1;
    uint32_t limit = c->end;
    unsigned n = 0;
    if (at < c->start + 3 || !mem(c->w->program, at - 3, 3, &p) || p[0] != 0x90 || ((uint32_t)p[1] << 8 | p[2]) != table) return false;
    if (!mem(c->w->program, table, 1, &p) || (p[0] != 0x02 && p[0] != 0x80)) return false;
    const unsigned stride = p[0] == 0x02 ? 3 : 2;
    for (; n < 255 / stride && table + stride * n + stride - 1 < limit; n++) {
        const uint32_t to = table_target(c, table, stride, n);
        if (to == NONE || to < c->start || to >= c->end || (to >= at - 3 && to < table + stride * (n + 1))) break;
        if (to > table && to < limit) limit = to;
    }
    while (n && table + stride * n > limit) n--;
    if (!n) return false;
    x->op = I_SWITCH;
    x->imm = (uint16_t)n;
    x->target = table;
    x->s.n = (uint8_t)stride;
    return true;
}
/* MOV A,Rn; ADD A,#low; MOVC A,@A+PC; MOV DPL,A; MOV A,Rn; ADD A,#high; MOVC A,@A+PC; MOV DPH,A; CLR A; JMP @A+DPTR: SDCC's switch
 * of more cases, a table of the low bytes of the addresses and right after it one of the high bytes. The two are of one
 * size, so the place of the second says how many cases there are; the bound was tested before, as for the other kind. */
static bool s5_table_switch(const s5_code *c, uint32_t at, s5_insn *x)
{
    const uint8_t *p, *t;
    if (at + 14 > c->end || !mem(c->w->program, at, 14, &p) || (p[0] & 0xf8) != 0xe8 || p[6] != p[0] || p[1] != 0x24 || p[3] != 0x83 || p[4] != 0xf5 || p[5] != 0x82 || p[7] != 0x24 || p[9] != 0x83 ||
        p[10] != 0xf5 || p[11] != 0x83 || p[12] != 0xe4 || p[13] != 0x73) return false;
    const uint32_t low = at + 4 + p[2], high = at + 10 + p[8];
    if (low != at + 14 || high <= low || high - low > 128) return false;
    const unsigned n = high - low;
    /* The sums are of eight bits: no case may go round. */
    if (n - 1 + p[2] > 255 || n - 1 + p[8] > 255 || high + n > c->end || !mem(c->w->program, low, 2 * n, &t)) return false;
    for (unsigned k = 0; k < n; k++) {
        const uint32_t to = (uint32_t)t[n + k] << 8 | t[k];
        if (to < c->start || to >= c->end || (to > at && to < high + n)) return false;
    }
    *x = (s5_insn){.op = I_SWITCH, .length = 14, .d = {O_REG, (uint8_t)(p[0] & 7)}, .s = {O_NONE, 1}, .imm = (uint16_t)n, .target = low};
    return true;
}
static uint32_t case_target(const s5_code *c, const s5_insn *x, unsigned k)
{
    const uint8_t *p;
    if (x->s.n == 1) return mem(c->w->program, x->target, 2 * x->imm, &p) ? (uint32_t)p[x->imm + k] << 8 | p[k] : NONE;
    return table_target(c, x->target, x->s.n, k);
}
static int by_where(const void *a, const void *b)
{
    const s5_node *x = a, *y = b;
    return x->where < y->where ? -1 : x->where > y->where;
}
/* An LCALL at `at` of a place in the function that does nothing but load what the called function takes and push an address
 * of two bytes, and then RET: SDCC's call through a pointer. The function there returns to what follows the LCALL. */
static bool s5_enter(s5_code *c, uint32_t at, s5_insn *x)
{
    uint32_t to = x->target;
    unsigned pushed = 0;
    for (unsigned steps = 0; steps < 48; steps++) {
        s5_insn y;
        if (to < c->start || to >= c->end || !s5_decode(c->w->program, to, &y)) return false;
        if (y.op == I_RET) {
            if (pushed != 2 || c->through_count == 32) return false;
            for (unsigned k = 0; k < c->through_count; k++)
                if (c->through[k].ret == to) return false;
            if (c->map[to] != NONE) return false;
            c->through[c->through_count].ret = to;
            c->through[c->through_count++].back = at + x->length;
            x->op = I_ENTER;
            return true;
        }
        if (y.op == I_PUSH) pushed++;
        else if (y.op == I_BAD || y.op == I_POP || y.op == I_DROP || y.op == I_CALL || y.op == I_JMP || y.op == I_JMPA || is_conditional(y.op)) return false;
        to += y.length;
    }
    return false;
}
/* Every instruction that can be reached, in the order of their addresses. False on allocation failure. */
static bool s5_walk(s5_code *c)
{
    uint32_t *todo = malloc(sizeof(*todo) * 64);
    size_t depth = 0, room = 64;
    if (!todo) return false;
    todo[depth++] = c->start;
#define PUSH(address)                                                 \
    do {                                                              \
        if (depth == room) {                                          \
            uint32_t *wider = realloc(todo, sizeof(*todo) * room * 2); \
            if (!wider) {                                             \
                free(todo);                                           \
                return false;                                         \
            }                                                         \
            todo = wider, room *= 2;                                  \
        }                                                             \
        todo[depth++] = (address);                                    \
    } while (0)
    while (depth && !c->problem) {
        const uint32_t at = todo[--depth];
        if (at >= 0x10000 || (c->strict && (at < c->start || at >= c->end))) {
            s5_problem(c, c->strict ? "the code runs on past the function's end" : "code outside the program", at);
            break;
        }
        if (c->map[at] != NONE) continue;
        if (c->count == c->capacity) {
            const size_t wider = c->capacity ? c->capacity * 2 : 256;
            s5_node *grown = wider > S5_CAPACITY ? NULL : realloc(c->nodes, wider * sizeof(*grown));
            if (!grown) {
                if (wider > S5_CAPACITY) {
                    s5_problem(c, "more code than this follows", at);
                    break;
                }
                free(todo);
                return false;
            }
            c->nodes = grown;
            c->capacity = wider;
        }
        s5_node *node = c->nodes + c->count;
        s5_insn *x = &node->x;
        memset(node, 0, sizeof(*node));
        node->where = at;
        if (!c->w->budget) {
            s5_problem(c, "more code than this follows", at);
            break;
        }
        c->w->budget--;
        if (!s5_decode(c->w->program, at, x)) {
            s5_problem(c, "code outside the program", at);
            break;
        }
        if (c->strict) (void)s5_table_switch(c, at, x);
        if (x->op == I_JMPA && !(c->strict && s5_switch(c, at, x))) {
            s5_problem(c, "a jump through a register", at);
            break;
        }
        if (x->op == I_BAD) {
            s5_problem(c, x->why == WHY_SFR ? "a special function register" : "an instruction this decompiler does not describe", at);
            break;
        }
        if (x->s.kind == O_SP) {
            if (c->strict) {
                s5_problem(c, "the stack pointer is read", at);
                break;
            }
            c->stack = true;
        }
        if (c->strict && x->op == I_JMP && (x->target < c->start || x->target >= c->end)) x->op = I_TAIL;
        if (c->strict && is_conditional(x->op) && (x->target < c->start || x->target >= c->end)) {
            s5_problem(c, "a conditional jump out of the function", at);
            break;
        }
        if (c->strict && x->op == I_CALL && x->target > c->start && x->target < c->end) s5_enter(c, at, x);
        for (unsigned k = 0; k < c->through_count; k++)
            if (c->through[k].ret == at) x->op = I_THROUGH, x->imm = 4, x->target = c->through[k].back;
        if (x->op == I_CALL || x->op == I_TAIL) {
            node->sum = s5_called(c->w, x->target);
            if (!node->sum.complete) {
                s5_problem(c, node->sum.problem ? node->sum.problem : "a called function that cannot be followed", at);
                break;
            }
        }
        c->stack = c->stack || node->sum.stack;
        c->map[at] = (uint32_t)c->count++;
        if (x->op == I_SWITCH) {
            for (unsigned k = 0; k < x->imm; k++) PUSH(case_target(c, x, k));
            continue;
        }
        if (x->op == I_RET || x->op == I_TAIL || (x->op == I_CALL && !node->sum.returns)) continue;
        if (goes_to(x->op) || is_conditional(x->op)) PUSH(x->target);
        if (!goes_to(x->op)) PUSH(at + x->length);
    }
#undef PUSH
    free(todo);
    if (c->problem) return true;
    qsort(c->nodes, c->count, sizeof(*c->nodes), by_where);
    for (size_t i = 0; i < c->count; i++) c->map[c->nodes[i].where] = (uint32_t)i;
    return true;
}
/* A call and the function's return. */
static bool leaves(const s5_insn *x)
{
    return x->op == I_TAIL || (x->op == I_THROUGH && x->target == NONE);
}
static bool is_call(const s5_insn *x)
{
    return x->op == I_CALL || x->op == I_TAIL || x->op == I_THROUGH;
}
/* Every byte of the function is one of an instruction the walk has come to (but for a RET that stands behind another, where the
 * compiler ends a function that does not come there), so there is no case of a switch it does not know. */
static bool s5_covered(const s5_code *c)
{
    const uint8_t *p;
    size_t before = SIZE_MAX;
    for (uint32_t at = c->start; at < c->end;) {
        const size_t i = s5_index(c, at);
        if (i == SIZE_MAX) {
            if (before == SIZE_MAX || (c->nodes[before].x.op != I_RET && c->nodes[before].x.op != I_THROUGH) || !mem(c->w->program, at, 1, &p) || p[0] != 0x22) return false;
            before = SIZE_MAX;
            at++;
            continue;
        }
        before = i;
        at += c->nodes[i].x.length;
    }
    return true;
}
/* What a call through a pointer does. Nobody knows what the function there takes: it gets the bytes of an argument as the
 * machine has them, from the first as far as they hold anything, and may leave a result in all of them. */
static s5_sum s5_unknown(const s5_state *s)
{
    s5_sum sum = {.complete = true, .returns = true, .may = 0xffff, .must = ARGS8, .fresh = ARGS8, .clean = ARGS8};
    for (unsigned j = 0; j < 8 && !(s->hollow & BIT(arg_register[j])); j++) sum.inputs |= (uint16_t)BIT(arg_register[j]);
    return sum;
}
/* Where an instruction goes on: up to two places (a switch has its own). */
static unsigned s5_next(const s5_code *c, size_t i, size_t out[2])
{
    const s5_node *node = c->nodes + i;
    const s5_insn *x = &node->x;
    unsigned n = 0;
    if (x->op == I_RET || leaves(x) || x->op == I_SWITCH || (x->op == I_CALL && !node->sum.returns)) return 0;
    if (!goes_to(x->op)) out[n++] = s5_index(c, node->where + x->length);
    if (goes_to(x->op) || is_conditional(x->op)) out[n++] = s5_index(c, x->target);
    return n;
}
/* These are read: what holds a value that came in makes that an input, and a flag nothing has written is one. */
static void s5_used(s5_code *c, const s5_state *s, uint16_t reads)
{
    for (unsigned k = 0; k < 12; k++)
        if (reads & BIT(k)) c->inputs |= (uint16_t)(s->tag[k] & 0x0fff);
    c->inputs |= (uint16_t)(reads & ~s->must & (BIT(F_CY) | BIT(F_OV) | BIT(F_F0) | BIT(F_F1)));
}
/* The state an instruction leaves. False with a problem. */
static bool s5_flow(s5_code *c, size_t i, s5_state *s)
{
    s5_node *node = c->nodes + i;
    s5_insn *x = &node->x;
    uint16_t r, w, part;
    if (c->strict && x->op == I_RET && s->sp == 2 && s5_covered(c)) x->op = I_THROUGH, x->imm = 2, x->target = NONE;
    if (x->op == I_ENTER) {
        if (s->sp + 2 > XDC_S51_STACK_CELLS) return s5_problem(c, "more on the stack than this follows", node->where);
        s->cell[s->sp + 1] = s->cell[s->sp + 2] = 0;
        s->sp += 2;
        if (s->sp > c->deepest) c->deepest = s->sp;
        return true;
    }
    if (is_call(x)) {
        const s5_sum *sum = &node->sum;
        if (x->op == I_THROUGH) {
            if (s->sp < x->imm || (leaves(x) && s->sp != 2)) return s5_problem(c, "a return with the stack not as it was", node->where);
            node->sum = s5_unknown(s);
            /* The address: the byte pushed last is the high one. */
            c->inputs |= (uint16_t)((s->cell[s->sp] | s->cell[s->sp - 1]) & 0x0fff);
            for (unsigned k = 0; k < x->imm; k++) s->cell[s->sp--] = 0;
        }
        if (x->op == I_TAIL && s->sp) return s5_problem(c, "a jump out of the function with the stack not as it was", node->where);
        s5_used(c, s, sum->inputs);
        /* What it writes on some ways only may still be what it was. */
        for (unsigned k = 0; k < 12; k++)
            if (sum->may & BIT(k)) s->tag[k] = (uint16_t)(sum->must & BIT(k) ? TAG_OTHER : s->tag[k] | TAG_OTHER);
        s->fresh = (uint16_t)((s->fresh & ~sum->inputs & ~sum->may) | sum->fresh);
        s->clean = (uint16_t)((s->clean & ~sum->inputs & ~sum->may) | sum->clean);
        /* Jumped to at the end, it leaves what this function returns: what it writes on every way, and
         * of what it was given what it may write (its own functions written by hand read a result as they make it). */
        if (leaves(x)) s->fresh |= (uint16_t)((sum->must | (sum->may & sum->inputs)) & ARGS);
        s->must |= sum->must;
        s->may |= sum->may;
        s->hollow = (uint16_t)((s->hollow & ~sum->must) | (sum->may & ~sum->must));
        return true;
    }
    s5_rw(x, &r, &w, &part);
    /* A register moved, kept on the stack or exchanged is not yet read: what holds it now is it. */
    const bool moved = (x->op == I_MOV && x->d.kind == O_REG && x->s.kind == O_REG) || (x->op == I_PUSH && x->s.kind == O_REG) || (x->op == I_XCH && x->s.kind == O_REG);
    uint16_t from = TAG_OTHER;
    const uint16_t hollow = s->hollow;
    if (moved) from = s->tag[x->s.n];
    else s5_used(c, s, r);
    if (x->op == I_XCH && moved) s->tag[x->s.n] = s->tag[R_A], s->tag[R_A] = from;
    else {
        for (unsigned k = 0; k < 12; k++)
            if ((w | part) & BIT(k)) s->tag[k] = TAG_OTHER;
        if (x->op == I_MOV && moved) s->tag[x->d.n] = from;
    }
    /* JB/JNB inspect a bit without consuming its byte. In particular SDCC
     * tests ACC.4 before conditionally extending the sign of a long.
     * Keep the read for liveness above. JBC also clears the bit. */
    const bool tested = x->op == I_JB || x->op == I_JNB;
    s->fresh = (uint16_t)((s->fresh & ~((moved || tested ? 0 : r) | part)) | w);
    s->clean = (uint16_t)((s->clean & ~(r | part)) | w);
    if (x->op == I_XCH && moved) s->fresh = (uint16_t)(s->fresh | w), s->clean = (uint16_t)(s->clean | w);
    if (x->op == I_DJNZ || x->op == I_DROP || x->op == I_SWITCH) s->fresh &= (uint16_t)~w, s->clean &= (uint16_t)~w; /* A count that ran out is no result, nor is the stack pointer. */
    if (x->op == I_DROP) {
        if (s->sp < x->imm) return s5_problem(c, "more is taken off the stack than the function put there", node->where);
        /* Not popped, so put there for a called function to read: that is reading it. */
        for (unsigned k = 0; k < x->imm; k++) c->inputs |= (uint16_t)(s->cell[s->sp] & 0x0fff), s->cell[s->sp--] = 0;
    }
    s->must |= w;
    s->may |= (uint16_t)(w | part);
    s->hollow &= (uint16_t)~w;
    if (moved && x->op == I_MOV && (r & hollow)) s->hollow |= w;
    if (x->op == I_PUSH) {
        if (s->sp >= XDC_S51_STACK_CELLS) return s5_problem(c, "more on the stack than this follows", node->where);
        s->sp++;
        s->cell[s->sp] = from;
        if (s->sp > c->deepest) c->deepest = s->sp;
    }
    if (x->op == I_POP) {
        if (s->sp <= 0) return s5_problem(c, "the return address is taken from the stack", node->where);
        if (x->d.kind == O_REG) s->tag[x->d.n] = s->cell[s->sp];
        s->cell[s->sp] = 0;
        s->sp--;
    }
    if (x->op == I_RET && s->sp == 2) return s5_problem(c, "a return to an address the function pushed: a call through a pointer", node->where);
    if (x->op == I_RET && s->sp) return s5_problem(c, "a return with the stack not as it was", node->where);
    return true;
}
/* Where an instruction goes on, a switch too. */
static unsigned s5_successors(const s5_code *c, size_t i, size_t *out, unsigned room)
{
    const s5_insn *x = &c->nodes[i].x;
    if (x->op == I_SWITCH) {
        unsigned n = 0;
        for (unsigned k = 0; k < x->imm && n < room; k++) out[n++] = s5_index(c, case_target(c, x, k));
        return n;
    }
    return s5_next(c, i, out);
}
static bool s5_states(s5_code *c)
{
    size_t *todo = malloc(sizeof(*todo) * (c->count + 1)), depth = 0;
    uint8_t *queued = calloc(c->count + 1, 1);
    size_t next[96];
    if (!todo || !queued) {
        free(todo);
        free(queued);
        return false;
    }
    {
        s5_state *first = c->states + c->map[c->start];
        memset(first, 0, sizeof(*first));
        first->reached = true;
        for (unsigned k = 0; k < 12; k++) first->tag[k] = (uint16_t)BIT(k);
    }
    todo[depth++] = c->map[c->start];
    queued[c->map[c->start]] = 1;
    while (depth && !c->problem) {
        const size_t i = todo[--depth];
        s5_state s = c->states[i];
        queued[i] = 0;
        if (!s5_flow(c, i, &s)) break;
        const unsigned n = s5_successors(c, i, next, 96);
        for (unsigned k = 0; k < n; k++) {
            if (next[k] == SIZE_MAX) {
                s5_problem(c, "code that cannot be followed", c->nodes[i].where);
                break;
            }
            s5_state *t = c->states + next[k];
            bool changed = false;
            if (!t->reached) *t = s, changed = true;
            else {
                if (t->sp != s.sp) {
                    s5_problem(c, "the stack is not the same on every way to an instruction", c->nodes[next[k]].where);
                    break;
                }
                const uint16_t must = t->must & s.must, fresh = t->fresh & s.fresh, clean = t->clean & s.clean, may = t->may | s.may;
                const uint16_t hollow = t->hollow | s.hollow;
                changed = hollow != t->hollow || must != t->must || fresh != t->fresh || clean != t->clean || may != t->may;
                t->hollow = hollow, t->must = must, t->fresh = fresh, t->clean = clean, t->may = may;
                for (unsigned r = 0; r < 12 + (unsigned)s.sp; r++) {
                    uint16_t *mine = r < 12 ? t->tag + r : t->cell + (r - 11);
                    const uint16_t both = (uint16_t)(*mine | (r < 12 ? s.tag[r] : s.cell[r - 11]));
                    if (*mine != both) *mine = both, changed = true;
                }
            }
            if (changed && !queued[next[k]]) queued[next[k]] = 1, todo[depth++] = next[k];
        }
    }
    free(todo);
    free(queued);
    return true;
}
/* What is read after each instruction before it is written again. */
/* What an instruction needs of what it reads, where only these are read after it: one that
 * only fills registers nothing reads needs nothing, and a rotation through CY whose byte
 * nothing reads needs the byte alone. */
static uint16_t s5_needs(const s5_insn *x, uint16_t out)
{
    uint16_t r, w, part;
    bool registers;
    s5_rw(x, &r, &w, &part);
    switch (x->op) {
        case I_MOV:
        case I_ORL:
        case I_ANL:
        case I_XRL:
        case I_INC:
        case I_DEC: registers = x->d.kind == O_REG; break;
        case I_XCH: registers = x->s.kind == O_REG; break;
        case I_ADD:
        case I_ADDC:
        case I_SUBB:
        case I_SWAP:
        case I_RL:
        case I_RR:
        case I_CPL:
        case I_RLC:
        case I_RRC:
        case I_MUL:
        case I_DIV:
        case I_INCDPTR:
        case I_MOVDPTR:
        case I_MOVCB:
        case I_ANLC:
        case I_DROP:
        case I_ORLC: registers = true; break;
        case I_SETB:
        case I_CLRB:
        case I_CPLB:
        case I_MOVBC: registers = x->bit.kind == B_FLAG || x->bit.kind == B_REG; break;
        default: registers = false; break;
    }
    if (!registers) return r;
    if (!((w | part) & out)) return 0;
    if ((x->op == I_RLC || x->op == I_RRC) && !(out & BIT(R_A))) return BIT(R_A);
    return r;
}
static void s5_liveness(s5_code *c)
{
    size_t next[96];
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = c->count; i-- > 0;) {
            const s5_node *node = c->nodes + i;
            const s5_insn *x = &node->x;
            uint16_t out = 0, in, r, w, part;
            const unsigned n = s5_successors(c, i, next, 96);
            for (unsigned k = 0; k < n; k++)
                if (next[k] != SIZE_MAX) out |= c->live[next[k]];
            /* What the function's caller reads: the result, or anything where this is a function that is called. */
            if (x->op == I_RET || leaves(x)) out = c->strict ? c->result_set : 0xffff;
            if (is_call(x)) in = (uint16_t)((out & ~node->sum.must) | node->sum.inputs);
            else {
                s5_rw(x, &r, &w, &part);
                in = (uint16_t)((out & ~w) | s5_needs(x, out));
            }
            if (in != c->live[i] || out != c->after[i]) changed = true;
            c->live[i] = in, c->after[i] = out;
        }
    }
}
static unsigned arg_bytes(uint16_t set)
{
    unsigned n = 0;
    for (unsigned j = 0; j < 8; j++)
        if (set & BIT(arg_register[j])) n = j + 1;
    return n;
}
/* What a call finds on the stack for it: the bytes thrown away after it, before anything else is done with the stack or
 * called. A byte the function wants back it pops; one nobody reads again was put there for the called function. */
static unsigned s5_stacked(const s5_code *c, size_t i)
{
    size_t next[2];
    unsigned bytes = 0;
    for (unsigned steps = 0; steps < 24; steps++) {
        if (s5_next(c, i, next) != 1 || next[0] == SIZE_MAX) break;
        i = next[0];
        const uint8_t op = c->nodes[i].x.op;
        if (op == I_DROP) bytes += c->nodes[i].x.imm;
        else if (op == I_PUSH || op == I_POP || op == I_CALL || op == I_TAIL || op == I_RET || op == I_ENTER || op == I_THROUGH) break;
    }
    return bytes;
}
/* The bytes a function reads through the stack pointer: MOV A,SP; ADD A,#-k; MOV R0,A; MOV A,@R0, or MOV R0,SP; DEC R0 k times;
 * XCH A,@R0, with R0 only counted up from there reaches from SP-k on. Any other use is not known. */
static unsigned s5_reads_from(const s5_code *c, size_t i, bool *pokes)
{
    const uint8_t *p;
    const uint32_t at = c->nodes[i].where;
    uint32_t first = at + 4, last = at + 4; /* Where R0 is set. */
    int below = 0;
    if (!mem(c->w->program, at, 6, &p)) return REACH_UNKNOWN;
    if (p[0] == 0xe5 && p[1] == 0x81 && p[2] == 0x24 && p[3] >= 0x80 && p[4] == 0xf8 && p[5] == 0xe6) below = 256 - p[3];
    else if (p[0] == 0xa8 && p[1] == 0x81) {
        while (below < 3 && p[2 + below] == 0x18) below++;
        if (p[2 + below] != 0xc6) return REACH_UNKNOWN;
        first = at, last = at + 1 + (uint32_t)below;
    } else return REACH_UNKNOWN;
    for (size_t k = 0; k < c->count; k++) {
        const s5_insn *x = &c->nodes[k].x;
        const bool r0 = (x->d.kind == O_REG && !x->d.n) || (x->s.kind == O_REG && !x->s.n);
        if ((k != i && x->s.kind == O_SP) || (r0 && x->op != I_INC && (c->nodes[k].where < first || c->nodes[k].where > last))) return REACH_UNKNOWN;
        if ((x->d.kind == O_IND && !x->d.n) || (x->op == I_XCH && x->s.kind == O_IND)) *pokes = true;
        if ((x->op == I_CALL || x->op == I_TAIL) && (c->nodes[k].sum.inputs & BIT(0))) return REACH_UNKNOWN;
        if ((goes_to(x->op) || is_conditional(x->op)) && x->target > at && x->target <= last + 1) return REACH_UNKNOWN;
    }
    const int reach = below - 1 - c->states[i].sp;
    return reach <= 0 ? 0 : (unsigned)reach;
}
/* How far below its return address the function may read, by itself or by what it calls: a called function finds this one's
 * pushes and its own return address first. */
static void s5_reach(s5_code *c)
{
    unsigned most = 0;
    for (size_t i = 0; i < c->count; i++) {
        const s5_node *node = c->nodes + i;
        unsigned reach = 0;
        if (!c->states[i].reached) continue;
        if (node->x.s.kind == O_SP) reach = s5_reads_from(c, i, &c->pokes);
        else if ((node->x.op == I_CALL || node->x.op == I_TAIL) && node->sum.stack) {
            const unsigned between = node->x.op == I_CALL ? 2u + (unsigned)c->states[i].sp : 0;
            /* What it writes there must be nothing the function looks at again. */
            const bool lost = node->sum.pokes && node->x.op == I_CALL && s5_stacked(c, i) < node->sum.reach;
            if (node->x.op == I_TAIL && node->sum.pokes) c->pokes = true;
            reach = lost || node->sum.reach == REACH_UNKNOWN ? REACH_UNKNOWN : node->sum.reach > between ? node->sum.reach - between : 0;
        }
        if (reach > most) most = reach;
    }
    c->reach = (uint8_t)(most > REACH_UNKNOWN ? REACH_UNKNOWN : most);
    c->stack = c->reach != 0;
    if (!c->stack) c->pokes = false;
}
static bool s5_function(s5_code *c, s5_world *w, uint32_t start, uint32_t end, bool strict)
{
    memset(c, 0, sizeof(*c));
    c->w = w;
    c->start = start;
    c->end = strict ? end : 0x10000;
    c->strict = strict;
    c->map = malloc(0x10000 * sizeof(*c->map));
    if (!c->map) return false;
    memset(c->map, 0xff, 0x10000 * sizeof(*c->map));
    if (!s5_walk(c)) return false;
    if (c->problem) return true;
    c->states = calloc(c->count + 1, sizeof(*c->states));
    c->live = calloc(c->count + 1, sizeof(*c->live));
    c->after = calloc(c->count + 1, sizeof(*c->after));
    c->leader = calloc(c->count + 1, 1);
    if (!c->states || !c->live || !c->after || !c->leader) return false;
    if (!s5_states(c)) return false;
    if (c->problem) return true;
    s5_reach(c);
    /* What every return leaves. */
    c->must = c->fresh = c->clean = c->kept = c->written = 0xffff;
    for (size_t i = 0; strict && i < c->count; i++) {
        s5_node *node = c->nodes + i;
        if (!c->states[i].reached || (!node->sum.stack && node->x.op != I_THROUGH)) continue;
        const unsigned bytes = node->x.op == I_CALL || (node->x.op == I_THROUGH && !leaves(&node->x)) ? s5_stacked(c, i) : 0;
        /* A function nobody knows is given what is pushed for it; where nothing is thrown away after it, that is nothing. */
        if (!bytes && node->x.op == I_THROUGH) continue;
        if (!bytes || bytes > 16 || bytes % 4 == 3 || (node->x.op == I_CALL && node->sum.reach != REACH_UNKNOWN && node->sum.reach > bytes)) return s5_problem(c, "a called function reads the stack, and what it is given there is not seen", node->where), true;
        node->stacked = (uint8_t)bytes;
    }
    for (size_t i = 0; i < c->count; i++) {
        const s5_node *node = c->nodes + i;
        s5_state s = c->states[i];
        size_t next[2];
        if (!s.reached) continue;
        if (!s5_flow(c, i, &s)) return true;
        c->may |= s.may;
        if (node->x.op == I_RET || (leaves(&node->x) && node->sum.returns)) {
            uint16_t kept = 0xf000;
            c->returns = true;
            c->must &= s.must;
            c->fresh &= s.fresh;
            c->clean &= s.clean;
            /* The upper half of a result: made here, or here still the argument's. */
            for (unsigned k = 4; k < 8; k++)
                if (!(s.clean & BIT(k)) && s.tag[k] != BIT(k)) c->no_upper = true;
            if ((s.clean & 0xf0) == 0xf0) c->upper = true;
            /* A register that holds what it held is kept; one that holds what another held gives that out. */
            for (unsigned k = 0; k < 12; k++) {
                if (s.tag[k] == BIT(k)) kept |= (uint16_t)BIT(k);
                else if (!strict) c->passed |= (uint16_t)(s.tag[k] & 0x0fff & ~BIT(k));
                c->left[k] |= s.tag[k];
            }
            c->kept &= kept;
            c->written &= s.fresh;
        }
        /* What jumps lead to starts a block. */
        if (node->x.op == I_SWITCH) {
            for (unsigned k = 0; k < node->x.imm; k++) {
                const size_t to = s5_index(c, case_target(c, &node->x, k));
                if (to != SIZE_MAX) c->leader[to] = 1;
            }
        } else if (goes_to(node->x.op) || is_conditional(node->x.op)) {
            const unsigned n = s5_next(c, i, next);
            for (unsigned k = 0; k < n; k++)
                if (next[k] != SIZE_MAX) c->leader[next[k]] |= (uint8_t)(goes_to(node->x.op) || k ? 3 : 1); /* 2: a jump leads here. */
        }
    }
    if (!c->returns) c->must = c->fresh = c->clean = c->kept = c->written = 0;
    c->kept &= 0x0fff;
    c->may &= (uint16_t)~c->kept, c->must &= (uint16_t)~c->kept, c->fresh &= (uint16_t)~c->kept, c->clean &= (uint16_t)~c->kept;
    for (size_t i = 0; i < c->count; i++) {
        /* The table's address is in DPTR only where the MOV before the jump put it. */
        if (c->nodes[i].x.op == I_SWITCH && c->nodes[i].x.s.n != 1 && ((c->leader[i] & 2) || !i || c->nodes[i - 1].x.op != I_MOVDPTR || c->nodes[i - 1].where + 3 != c->nodes[i].where))
            return s5_problem(c, "a jump through a register", c->nodes[i].where), true;
    }
    /* Clearing the high word of a long leaves the low word in DPTR.
     * Require both high bytes to be fresh and both low bytes untouched.
     * Include the input in summaries even without a physical DPTR read. */
    const uint16_t low = BIT(R_DPL) | BIT(R_DPH), high = BIT(R_B) | BIT(R_A);
    if ((c->kept & low) == low && (c->clean & high) == high) {
        c->written |= low;
        c->passed |= low;
    }
    if (strict) {
        /* The result: DPL, DPH, B, A as far as each was written (put back as it was, too) and not consumed
         * since, at every return. A register never touched is none of it: a function that returns its
         * argument as it came, or the low bytes of a wider number so, has no result or a shorter one here. */
        while (c->result < 4 && (c->written & BIT(arg_register[c->result]))) c->result_set |= (uint16_t)BIT(arg_register[c->result]), c->result++;
        /* R4..R7 are the upper half of one of eight bytes where all four were written and then neither read nor
         * copied (what a function only worked with there it has used), on some ways perhaps left as they came. */
        if (c->result == 4 && c->upper && !c->no_upper) c->result_set |= 0xf0, c->result = 8;
    }
    s5_liveness(c);
    /* R4 as it came in: a first argument of eight bytes has its upper half in R4..R7, and nothing else is ever there for a function. */
    if (strict && (c->live[c->map[start]] & ~ARGS) && ((c->live[c->map[start]] & ~ARGS8) || !(c->live[c->map[start]] & BIT(4)))) {
        /* A byte of it that rests on what no caller sets is none of the result: so many bytes less,
         * where that leaves a result that rests on the argument alone. */
        const unsigned whole = c->result;
        const uint16_t whole_set = c->result_set;
        while (c->result && (c->live[c->map[start]] & ~ARGS)) {
            c->result_set &= (uint16_t)~BIT(arg_register[--c->result]);
            memset(c->live, 0, (c->count + 1) * sizeof(*c->live));
            memset(c->after, 0, (c->count + 1) * sizeof(*c->after));
            s5_liveness(c);
        }
        if (c->live[c->map[start]] & ~ARGS) {
            c->result = whole, c->result_set = whole_set;
            memset(c->live, 0, (c->count + 1) * sizeof(*c->live));
            memset(c->after, 0, (c->count + 1) * sizeof(*c->after));
            s5_liveness(c);
        }
    }
    /* What the result is made of without being read: a register returned as it came, or in another. */
    for (unsigned j = 0; strict && j < c->result; j++) c->passed |= (uint16_t)(c->left[arg_register[j]] & 0x0fff);
    /* An input is read (not only kept and put back) and what is read of it reaches something. */
    c->inputs = (uint16_t)((c->inputs & c->live[c->map[start]]) | c->passed);
    return true;
}
static bool body_extent(const xdc_s51_image *body, uint32_t *start, uint32_t *end)
{
    if (!body || !body->code || !body->size || body->address < XDC_S51_CODE || body->address - XDC_S51_CODE > 0xffff || body->size > 0x10000 - (size_t)(body->address - XDC_S51_CODE)) return false;
    *start = (uint32_t)(body->address - XDC_S51_CODE);
    *end = *start + (uint32_t)body->size;
    return true;
}
uint64_t xdc_s51_preserved(void)
{
    return 0;
}
const char *const xdc_s51_register_names[16] = {"DPTR", "r1", "r2", "r3", "SP", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"};
static s5_world *s5_world_new(const xdc_s51_image *program)
{
    s5_world *w = calloc(1, sizeof(*w));
    if (!w) return NULL;
    w->program = program;
    w->budget = S5_BUDGET;
    w->lowest = UINT_MAX;
    return w;
}
bool xdc_s51_own_scan(const xdc_s51_image *program, const xdc_s51_image *body, xdc_x86_callee_contract *own, xdc_s51_signature *signature)
{
    uint32_t start, end;
    memset(own, 0, sizeof(*own));
    if (signature) memset(signature, 0, sizeof(*signature));
    if (!body_extent(body, &start, &end)) return true;
    s5_world *w = s5_world_new(program);
    s5_code *c = calloc(1, sizeof(*c));
    bool ok = w && c && s5_function(c, w, start, end, true) && !w->failed;
    if (ok) {
        const bool known = !c->problem;
        own->complete = known;
        own->path_lost = !known;
        if (known) {
            const unsigned bytes = arg_bytes(c->inputs);
            own->stack_slots = bytes > 4 ? 2 : bytes ? 1 : 0;
            own->stack_bits[0] = bytes == 1 ? 8 : bytes == 2 ? 16 : 32;
            own->stack_bits[1] = bytes == 5 ? 8 : bytes == 6 ? 16 : 32;
            own->integer_slots = own->stack_slots;
            own->returns = c->returns;
            own->result_bits = c->result == 8 ? 64 : c->result ? 32 : 0;
            own->stack_pop_known = true;
            own->gpr_written = 0x4f;
            if (signature) *signature = (xdc_s51_signature){bytes, c->result, true};
        }
    }
    if (c) s5_free(c);
    free(c);
    free(w);
    return ok;
}
/* What a call is known by: its function, or through a pointer the place of the call, beyond all memory. */
static uint64_t call_key(const s5_node *node)
{
    return (uint64_t)XDC_S51_CODE + (node->x.op == I_THROUGH ? XDC_S51_INDIRECT + node->where : node->x.target);
}
/* The functions the code calls, each once, with what its callers read of it. */
static bool s5_collect(const s5_code *c, xdc_s51_call *calls, size_t capacity, size_t *count, const char **problem)
{
    *count = 0;
    for (size_t i = 0; i < c->count; i++) {
        const s5_node *node = c->nodes + i;
        const s5_sum *sum = &node->sum;
        size_t k = 0;
        if (!c->states[i].reached || !is_call(&node->x)) continue;
        if (sum->inputs & ~ARGS8) {
            *problem = "a called function reads a register or a flag that carries no argument";
            return false;
        }
        /* What is read after it of what it writes; where it writes that on some ways only, what it leaves
         * rests on what was there: that is given to it too. */
        const uint16_t after = leaves(&node->x) ? c->result_set : c->after[i];
        const uint16_t read = (uint16_t)(after & (sum->must | sum->may) & ARGS8), given = (uint16_t)(sum->inputs | (after & sum->may & ~sum->must & ARGS8));
        const unsigned result = sum->returns ? arg_bytes(read) : 0, parameter = arg_bytes(given);
        for (; k < *count && calls[k].target != call_key(node); k++) {}
        if (k == *count) {
            if (*count == capacity) {
                *problem = "more called functions than this follows";
                return false;
            }
            calls[(*count)++] = (xdc_s51_call){call_key(node), parameter, result, sum->may, sum->must, sum->returns, node->stacked, node->x.op == I_THROUGH};
        } else {
            if (calls[k].stacked != node->stacked) {
                *problem = "a called function is given more on the stack here than there";
                return false;
            }
            if (result > calls[k].result) calls[k].result = result;
            if (parameter > calls[k].parameter) calls[k].parameter = parameter;
        }
    }
    return true;
}
bool xdc_s51_calls(const xdc_s51_image *program, const xdc_s51_image *body, xdc_s51_call *calls, size_t capacity, size_t *count, const char **problem)
{
    uint32_t start, end;
    *count = 0;
    *problem = NULL;
    if (!body_extent(body, &start, &end)) return true;
    s5_world *w = s5_world_new(program);
    s5_code *c = calloc(1, sizeof(*c));
    bool ok = w && c && s5_function(c, w, start, end, true) && !w->failed;
    /* What the walk itself could not follow is the lifter's to say, with the place. */
    if (ok && !c->problem) ok = s5_collect(c, calls, capacity, count, problem);
    if (c) s5_free(c);
    free(c);
    free(w);
    return ok;
}

/* ---- lifting -------------------------------------------------------------- */
typedef struct s5_lifter {
    const xdc_s51_input *input;
    xdc_ir_graph *g;
    xxdecompiler_result *result;
    s5_code c;
    xdc_s51_call calls[64];
    size_t call_count;
    uint32_t *blocks; /* By instruction: its block, where it starts one. */
    size_t current;
    uint32_t sequence;
    uint64_t address; /* Of the block being written. */
    xdc_ir_id stack;  /* The incoming stack pointer (of the x86 frame the argument comes in). */
    xdc_s51_signature signature;
    xdc_ir_id *shadow; /* By variable: its value in the block being written, once read or written there. */
} s5_lifter;
static xdc_ir_id vread(s5_lifter *l, unsigned variable)
{
    if (variable >= l->g->variable_count) return XDC_IR_NONE;
    if (l->shadow[variable] == XDC_IR_NONE) l->shadow[variable] = xdc_ir_read(l->g, variable);
    return l->shadow[variable];
}
static bool vwrite(s5_lifter *l, unsigned variable, xdc_ir_id value)
{
    if (value == XDC_IR_NONE || variable >= l->g->variable_count || !xdc_ir_write(l->g, variable, value)) return false;
    l->shadow[variable] = value;
    return true;
}
static xdc_ir_type i_type(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static xdc_ir_type i_memory(void)
{
    return (xdc_ir_type){0, XDC_IR_MEMORY, false, 0, false};
}
static bool i_error(s5_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint32_t where)
{
    const uint64_t address = (uint64_t)XDC_S51_CODE + where;
    xdc_fail(l->result, status, (uint32_t)(address - l->input->base.address), "8051: %s", message);
    if (l->result) {
        xxdecompiler_diagnostic_detail *detail = &l->result->detail;
        snprintf(detail->phase, sizeof(detail->phase), "s51-lifting");
        snprintf(detail->category, sizeof(detail->category), "%s", category);
        if (address >= l->input->base.address && address - l->input->base.address < l->input->base.code_size) {
            detail->has_instruction = true;
            detail->instruction_address = address;
        }
    }
    return false;
}
static bool i_refuse(s5_lifter *l, const char *message)
{
    return i_error(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", message, l->c.nodes[l->current].where);
}
static xdc_ir_origin i_origin(s5_lifter *l, unsigned operand)
{
    return (xdc_ir_origin){l->address, l->sequence++, (uint16_t)operand};
}
static xdc_ir_id mk(s5_lifter *l, xdc_ir_op op, unsigned bits, const xdc_ir_id *in, size_t count, uint64_t immediate)
{
    for (size_t i = 0; i < count; i++)
        if (in[i] == XDC_IR_NONE) return XDC_IR_NONE;
    return xdc_ir_make(l->g, op, i_type(bits), in, count, immediate, i_origin(l, 0));
}
static xdc_ir_id cst(s5_lifter *l, unsigned bits, uint64_t value)
{
    return xdc_ir_constant(l->g, bits, bits >= 64 ? value : value & ((UINT64_C(1) << bits) - 1));
}
static bool is_constant(const s5_lifter *l, xdc_ir_id value, uint64_t *out);
/* Known numbers are put together here: an address SDCC builds byte by byte is then one number. */
static xdc_ir_id bin(s5_lifter *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id in[] = {a, b};
    uint64_t x, y;
    if (bits <= 32 && is_constant(l, a, &x) && is_constant(l, b, &y)) {
        switch (op) {
            case XDC_IR_ADD: return cst(l, bits, x + y);
            case XDC_IR_SUB: return cst(l, bits, x - y);
            case XDC_IR_AND: return cst(l, bits, x & y);
            case XDC_IR_OR: return cst(l, bits, x | y);
            case XDC_IR_XOR: return cst(l, bits, x ^ y);
            case XDC_IR_SHL: return cst(l, bits, y < 32 ? x << y : 0);
            case XDC_IR_LSHR: return cst(l, bits, y < 32 ? x >> y : 0);
            default: break;
        }
    }
    return mk(l, op, bits, in, 2, 0);
}
static xdc_ir_id resize(s5_lifter *l, xdc_ir_id value, unsigned from, unsigned to)
{
    uint64_t x;
    if (from != to && is_constant(l, value, &x)) return cst(l, to, x);
    return from == to || value == XDC_IR_NONE ? value : mk(l, from > to ? XDC_IR_TRUNC : XDC_IR_ZEXT, to, &value, 1, 0);
}
static xdc_ir_id bit(s5_lifter *l, xdc_ir_id value, unsigned at)
{
    return mk(l, XDC_IR_EXTRACT, 1, &value, 1, at);
}
static xdc_ir_id inv(s5_lifter *l, xdc_ir_id flag)
{
    return bin(l, XDC_IR_XOR, 1, flag, xdc_ir_constant(l->g, 1, 1));
}
static xdc_ir_id undefined(s5_lifter *l, unsigned bits, unsigned operand)
{
    return xdc_ir_make(l->g, XDC_IR_UNDEFINED, i_type(bits), NULL, 0, 0, i_origin(l, operand));
}
/* A value the block itself made a constant of. */
static bool is_constant(const s5_lifter *l, xdc_ir_id value, uint64_t *out)
{
    if (value == XDC_IR_NONE || l->g->nodes[value].op != XDC_IR_CONSTANT) return false;
    *out = l->g->nodes[value].immediate;
    return true;
}
static xdc_ir_id join16(s5_lifter *l, xdc_ir_id lo, xdc_ir_id hi)
{
    return bin(l, XDC_IR_OR, 16, bin(l, XDC_IR_SHL, 16, resize(l, hi, 8, 16), cst(l, 8, 8)), resize(l, lo, 8, 16));
}
static xdc_ir_id byte_of(s5_lifter *l, xdc_ir_id value, unsigned bits, unsigned from)
{
    return resize(l, from ? bin(l, XDC_IR_LSHR, bits, value, cst(l, 8, from)) : value, bits, 8);
}
static xdc_ir_id reg(s5_lifter *l, unsigned r)
{
    return vread(l, XDC_S51_REG0 + r);
}
static bool set_reg(s5_lifter *l, unsigned r, xdc_ir_id value)
{
    return vwrite(l, XDC_S51_REG0 + r, value);
}
static xdc_ir_id dptr(s5_lifter *l)
{
    return join16(l, reg(l, R_DPL), reg(l, R_DPH));
}
static xdc_ir_id load(s5_lifter *l, xdc_ir_id address, unsigned bits, bool peripheral)
{
    xdc_ir_id in[] = {vread(l, XDC_X64_MEMORY), address};
    const xdc_ir_id id = mk(l, XDC_IR_LOAD, bits, in, 2, 0);
    if (id != XDC_IR_NONE) l->g->nodes[id].effects = XDC_IR_EFFECT_READ | (peripheral ? XDC_IR_EFFECT_VOLATILE : 0);
    return id;
}
static bool store(s5_lifter *l, xdc_ir_id address, xdc_ir_id value, bool peripheral)
{
    xdc_ir_id in[] = {vread(l, XDC_X64_MEMORY), address, value};
    if (address == XDC_IR_NONE || value == XDC_IR_NONE) return false;
    const xdc_ir_id id = xdc_ir_make(l->g, XDC_IR_STORE, i_memory(), in, 3, 0, i_origin(l, 0));
    if (id == XDC_IR_NONE) return false;
    l->g->nodes[id].effects = XDC_IR_EFFECT_WRITE | (peripheral ? XDC_IR_EFFECT_VOLATILE : 0);
    return vwrite(l, XDC_X64_MEMORY, id);
}
/* A byte of one of the three address spaces, by its number there. */
static xdc_ir_id space(s5_lifter *l, uint32_t base, xdc_ir_id at, unsigned bits)
{
    uint64_t known;
    if (is_constant(l, at, &known)) return cst(l, 32, base + known);
    return bin(l, XDC_IR_ADD, 32, cst(l, 32, base), resize(l, at, bits, 32));
}
/* Where an operand in memory is; NONE for one that is not. */
static xdc_ir_id operand_address(s5_lifter *l, const s5_insn *x, s5_operand o)
{
    switch (o.kind) {
        case O_MEM: return cst(l, 32, XDC_S51_DATA + o.n);
        case O_SFR: return cst(l, 32, XDC_S51_SFR + o.n);
        case O_IND: return space(l, XDC_S51_DATA, reg(l, o.n), 8);
        case O_XDPTR: return space(l, XDC_S51_XDATA, dptr(l), 16);
        case O_CDPTR: return space(l, XDC_S51_CODE, bin(l, XDC_IR_ADD, 16, dptr(l), resize(l, reg(l, R_A), 8, 16)), 16);
        case O_CPC: return space(l, XDC_S51_CODE, bin(l, XDC_IR_ADD, 16, cst(l, 16, x->target), resize(l, reg(l, R_A), 8, 16)), 16);
        default: return XDC_IR_NONE;
    }
}
static xdc_ir_id operand_read(s5_lifter *l, s5_operand o, xdc_ir_id address)
{
    if (o.kind == O_REG) return reg(l, o.n);
    if (o.kind == O_IMM) return cst(l, 8, o.n);
    return load(l, address, 8, o.kind == O_SFR);
}
static bool operand_write(s5_lifter *l, s5_operand o, xdc_ir_id address, xdc_ir_id value)
{
    if (o.kind == O_REG) return set_reg(l, o.n, value);
    return store(l, address, value, o.kind == O_SFR);
}
static xdc_ir_id flag_read(s5_lifter *l, unsigned f)
{
    if (f == F_CY) return vread(l, XDC_X64_CF);
    if (f == F_OV) return vread(l, XDC_X64_OF);
    return bit(l, vread(l, f == F_F0 ? XDC_S51_F0 : XDC_S51_F1), 0);
}
static bool flag_write(s5_lifter *l, unsigned f, xdc_ir_id value)
{
    if (f == F_CY) return vwrite(l, XDC_X64_CF, value);
    if (f == F_OV) return vwrite(l, XDC_X64_OF, value);
    return vwrite(l, f == F_F0 ? XDC_S51_F0 : XDC_S51_F1, resize(l, value, 1, 8));
}
static xdc_ir_id bit_read(s5_lifter *l, const s5_bit *b)
{
    if (b->kind == B_FLAG) return flag_read(l, b->at);
    if (b->kind == B_REG) return bit(l, reg(l, b->at), b->n);
    if (b->kind == B_SFR) return bit(l, load(l, cst(l, 32, XDC_S51_SFR_BIT + b->at), 8, true), 0);
    return bit(l, load(l, cst(l, 32, XDC_S51_DATA + b->at), 8, false), b->n);
}
static bool bit_write(s5_lifter *l, const s5_bit *b, xdc_ir_id value)
{
    uint64_t known;
    if (b->kind == B_FLAG) return flag_write(l, b->at, value);
    /* Bit writes address the bit itself. Reading a peripheral byte first
     * could acknowledge another interrupt or sample the pins instead. */
    if (b->kind == B_SFR) return store(l, cst(l, 32, XDC_S51_SFR_BIT + b->at), resize(l, value, 1, 8), true);
    const xdc_ir_id address = b->kind == B_MEM ? cst(l, 32, XDC_S51_DATA + b->at) : XDC_IR_NONE;
    const xdc_ir_id old = b->kind == B_REG ? reg(l, b->at) : load(l, address, 8, false);
    xdc_ir_id now;
    if (is_constant(l, value, &known)) now = known ? bin(l, XDC_IR_OR, 8, old, cst(l, 8, 1u << b->n)) : bin(l, XDC_IR_AND, 8, old, cst(l, 8, ~(1u << b->n)));
    else now = bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_AND, 8, old, cst(l, 8, ~(1u << b->n))), bin(l, XDC_IR_SHL, 8, resize(l, value, 1, 8), cst(l, 8, b->n)));
    return b->kind == B_REG ? set_reg(l, b->at, now) : store(l, address, now, false);
}
static uint32_t block_at(s5_lifter *l, uint32_t address)
{
    const size_t i = s5_index(&l->c, address);
    return i == SIZE_MAX ? XDC_IR_NONE : l->blocks[i];
}
/* A byte the function pushed: cell 1 is the first. */
static bool cell_variable(s5_lifter *l, int at, unsigned *variable)
{
    *variable = XDC_IR_NONE;
    if (at < 1 || at > l->c.deepest) return i_refuse(l, "a byte of the stack that the function did not push");
    *variable = (unsigned)(XDC_S51_STACK0 + at - 1);
    return true;
}
/* The value the function returns, from the registers as they are now. */
static bool lift_return(s5_lifter *l)
{
    const xdc_ir_type type = l->input->base.return_type;
    xdc_ir_id value = XDC_IR_NONE;
    for (unsigned j = 0; j < l->c.result && j < 4; j++) {
        const xdc_ir_id part = resize(l, reg(l, arg_register[j]), 8, 32);
        value = j ? bin(l, XDC_IR_OR, 32, value, bin(l, XDC_IR_SHL, 32, part, cst(l, 8, 8 * j))) : part;
        if (value == XDC_IR_NONE) return false;
    }
    /* The shared code looks for a result in variable 0. */
    if (l->c.result && !vwrite(l, 0, value)) return false;
    if (l->c.result == 8 && value != XDC_IR_NONE) {
        xdc_ir_id high = XDC_IR_NONE;
        for (unsigned j = 0; j < 4; j++) {
            const xdc_ir_id part = resize(l, reg(l, arg_register[4 + j]), 8, 32);
            high = j ? bin(l, XDC_IR_OR, 32, high, bin(l, XDC_IR_SHL, 32, part, cst(l, 8, 8 * j))) : part;
        }
        value = bin(l, XDC_IR_OR, 64, bin(l, XDC_IR_SHL, 64, resize(l, high, 32, 64), cst(l, 8, 32)), resize(l, value, 32, 64));
        if (value == XDC_IR_NONE) return false;
    }
    if (type.bits && (type.kind == XDC_IR_FLOAT || type.bits != (l->c.result == 8 ? 64u : 32u) || !l->c.result))
        return i_error(l, XXDECOMPILER_UNSUPPORTED, "signature", "the result is not what the body leaves in DPL, DPH, B and A", l->c.nodes[l->current].where);
    if (!type.bits) value = XDC_IR_NONE;
    if (!vwrite(l, XDC_X64_SP, l->stack)) return false;
    return xdc_ir_return(l->g, value);
}
static bool lift_call(s5_lifter *l, const s5_insn *x)
{
    const uint64_t target = call_key(l->c.nodes + l->current);
    const uint32_t where = l->c.nodes[l->current].where;
    const bool indirect = x->op == I_THROUGH;
    const int sp = l->c.states[l->current].sp - (indirect ? x->imm : 0);
    const xdc_x64_callee *callee = NULL;
    const xdc_s51_call *call = NULL;
    for (size_t i = 0; i < l->input->base.callee_count; i++)
        if (l->input->base.callees[i].address == target) callee = l->input->base.callees + i;
    for (size_t i = 0; i < l->call_count; i++)
        if (l->calls[i].target == target) call = l->calls + i;
    if (!callee || !call) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "explicit callee prototype", where);
    const unsigned result_bits = !call->result ? 0 : call->result == 1 ? 8 : call->result == 2 ? 16 : call->result <= 4 ? 32 : 64;
    const unsigned first = indirect, in_registers = xdc_s51_slots(call->parameter), parameters = in_registers + xdc_s51_slots(call->stacked);
    if (callee->parameter_count != first + parameters || parameters > 6 || callee->return_type.kind == XDC_IR_FLOAT || callee->return_type.bits != result_bits)
        return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "the callee's prototype is not the one its body states", where);
    xdc_ir_id inputs[9], memory = vread(l, XDC_X64_MEMORY);
    const xdc_ir_id b_before = reg(l, R_B), dph_before = reg(l, R_DPH);
    size_t count = 1;
    inputs[0] = memory;
    if (indirect) {
        /* The function's address, the low byte pushed first. */
        unsigned lo = 0, hi = 0;
        const int top = l->c.states[l->current].sp;
        if (callee->parameters[0].reg != 64 || callee->parameters[0].type.bits != 16) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "the address of the called function is of 16 bits", where);
        if (!cell_variable(l, top - 1, &lo) || !cell_variable(l, top, &hi)) return false;
        const xdc_ir_id value = join16(l, vread(l, lo), vread(l, hi));
        if (value == XDC_IR_NONE) return false;
        inputs[count++] = xdc_ir_make(l->g, XDC_IR_COPY, callee->parameters[0].type, &value, 1, 0, i_origin(l, 0));
    }
    for (unsigned k = 0; k < parameters; k++) {
        const xdc_x64_parameter *p = callee->parameters + first + k;
        xdc_ir_id value = XDC_IR_NONE;
        const bool pushed = k >= in_registers;
        const unsigned from = 4 * (pushed ? k - in_registers : k), left = (pushed ? call->stacked : call->parameter) - from, bytes = left < 4 ? left : 4, bits = xdc_s51_slot_bits(bytes);
        if (p->reg != 64 + first + k || p->type.kind == XDC_IR_FLOAT || p->type.bits != bits) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "an 8051 argument is DPL, DPH, B and A", where);
        for (unsigned j = 0; j < bytes; j++) {
            unsigned cell = 0;
            /* The byte pushed first is the lowest. */
            if (pushed && !cell_variable(l, sp - (int)call->stacked + 1 + (int)(from + j), &cell)) return false;
            const xdc_ir_id part = resize(l, pushed ? vread(l, cell) : reg(l, arg_register[from + j]), 8, bits);
            value = j ? bin(l, XDC_IR_OR, bits, value, bin(l, XDC_IR_SHL, bits, part, cst(l, 8, 8 * j))) : part;
        }
        if (value == XDC_IR_NONE) return false;
        inputs[count++] = xdc_ir_make(l->g, XDC_IR_COPY, p->type, &value, 1, 0, i_origin(l, 0));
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
    /* What it writes on every way is its result, as far as a caller reads it; what it may write holds nothing. */
    for (unsigned r = 0; r < 12; r++) {
        unsigned byte = 8;
        if (!(call->may & BIT(r))) continue;
        /* Written on every way, or given to it: then what it leaves is its to say. */
        for (unsigned j = 0; j < call->result; j++)
            if (arg_register[j] == r && ((call->must & BIT(r)) || j < call->parameter)) byte = j;
        xdc_ir_id value = byte < 8 ? byte_of(l, node, result_bits, 8 * byte) : undefined(l, 8, r);
        if (r == R_DPH && l->c.nodes[l->current].sum.generic_pointer) {
            /* B.7 the program, else B.6 clear the external memory: DPH as it was. Else 0. */
            xdc_ir_id in[] = {bin(l, XDC_IR_EQ, 1, bin(l, XDC_IR_AND, 8, b_before, cst(l, 8, 0xc0)), cst(l, 8, 0x40)), cst(l, 8, 0), dph_before};
            value = mk(l, XDC_IR_SELECT, 8, in, 3, 0);
        }
        if (!set_reg(l, r, value)) return false;
    }
    for (unsigned f = F_CY; f <= F_F1; f++)
        if ((call->may & BIT(f)) && !flag_write(l, f, undefined(l, 1, f))) return false;
    if (callee->does_not_return) return xdc_ir_noreturn(l->g);
    return true;
}
/* a + b + carry or a - b - borrow into A, with CY and OV after it. */
static bool arithmetic(s5_lifter *l, xdc_ir_id a, xdc_ir_id b, bool subtract, bool with_carry)
{
    const xdc_ir_op op = subtract ? XDC_IR_SUB : XDC_IR_ADD, carry_op = subtract ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, over_op = subtract ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW;
    xdc_ir_id result = bin(l, op, 8, a, b), out = bin(l, carry_op, 1, a, b), over = bin(l, over_op, 1, a, b);
    uint64_t known = 1;
    const xdc_ir_id carry = with_carry ? flag_read(l, F_CY) : XDC_IR_NONE;
    if (with_carry && !(is_constant(l, carry, &known) && !known)) {
        const xdc_ir_id in = resize(l, carry, 1, 8), first = result;
        result = bin(l, op, 8, first, in);
        out = bin(l, XDC_IR_OR, 1, out, bin(l, carry_op, 1, first, in));
        over = bin(l, XDC_IR_XOR, 1, over, bin(l, over_op, 1, first, in));
    }
    return result != XDC_IR_NONE && out != XDC_IR_NONE && over != XDC_IR_NONE && set_reg(l, R_A, result) && flag_write(l, F_CY, out) && flag_write(l, F_OV, over);
}
static bool lift_switch(s5_lifter *l, const s5_insn *x)
{
    /* Compared as 32 bits: the shared printer writes the value a switch goes by without a cast,
     * and C would then do the arithmetic of a byte in an int. */
    const bool table = x->s.n == 1;
    const xdc_ir_id value = resize(l, reg(l, table ? x->d.n : R_A), 8, 32);
    if (table && (!set_reg(l, R_A, undefined(l, 8, R_A)) || !set_reg(l, R_DPL, undefined(l, 8, R_DPL)) || !set_reg(l, R_DPH, undefined(l, 8, R_DPH)) ||
                  !flag_write(l, F_CY, undefined(l, 1, F_CY)) || !flag_write(l, F_OV, undefined(l, 1, F_OV)))) return false;
    const uint32_t parent = l->g->current_block;
    for (unsigned k = 0; k + 1 < x->imm; k++) {
        const uint32_t yes = block_at(l, case_target(&l->c, x, k));
        const uint32_t no = xdc_ir_add_control_block(l->g, parent);
        if (yes == XDC_IR_NONE || no == XDC_IR_NONE) return false;
        if (!xdc_ir_branch(l->g, bin(l, XDC_IR_EQ, 1, value, cst(l, 32, x->s.n * k)), yes, no)) return false;
        if (!xdc_ir_begin_block(l->g, no)) return false;
    }
    /* The bound before the jump leaves no other value than the last. */
    const uint32_t last = block_at(l, case_target(&l->c, x, x->imm - 1u));
    return last != XDC_IR_NONE && xdc_ir_jump(l->g, last);
}
static bool lift(s5_lifter *l)
{
    const s5_node *node = l->c.nodes + l->current;
    const s5_insn *x = &node->x;
    const int sp = l->c.states[l->current].sp;
    const xdc_ir_id a = reg(l, R_A);
    const uint32_t yes = is_conditional(x->op) ? block_at(l, x->target) : XDC_IR_NONE, no = is_conditional(x->op) ? block_at(l, node->where + x->length) : XDC_IR_NONE;
    xdc_ir_id at, from, v, r;
    unsigned variable;
    if (is_conditional(x->op) && (yes == XDC_IR_NONE || no == XDC_IR_NONE)) return i_refuse(l, "code that cannot be followed");
    if (x->d.kind == O_XIND || x->s.kind == O_XIND) return i_refuse(l, "MOVX through R0 or R1: the port P2 is the other half of the address");
    switch (x->op) {
        case I_NOP:
        case I_ENTER:
        case I_JMP: return true;
        case I_MOV:
            from = operand_address(l, x, x->s);
            v = operand_read(l, x->s, from);
            at = operand_address(l, x, x->d);
            return v != XDC_IR_NONE && operand_write(l, x->d, at, v);
        case I_ADD:
        case I_ADDC:
        case I_SUBB:
            v = operand_read(l, x->s, operand_address(l, x, x->s));
            if (x->op == I_SUBB && x->s.kind == O_REG && x->s.n == R_A) return arithmetic(l, cst(l, 8, 0), cst(l, 8, 0), true, true);
            return v != XDC_IR_NONE && arithmetic(l, a, v, x->op == I_SUBB, x->op != I_ADD);
        case I_ORL:
        case I_ANL:
        case I_XRL:
            v = operand_read(l, x->s, operand_address(l, x, x->s));
            at = operand_address(l, x, x->d);
            r = bin(l, x->op == I_ORL ? XDC_IR_OR : x->op == I_ANL ? XDC_IR_AND : XDC_IR_XOR, 8, operand_read(l, x->d, at), v);
            return r != XDC_IR_NONE && operand_write(l, x->d, at, r);
        case I_INC:
        case I_DEC:
        case I_DJNZ:
            at = operand_address(l, x, x->d);
            r = bin(l, x->op == I_INC ? XDC_IR_ADD : XDC_IR_SUB, 8, operand_read(l, x->d, at), cst(l, 8, 1));
            if (r == XDC_IR_NONE || !operand_write(l, x->d, at, r)) return false;
            return x->op != I_DJNZ || xdc_ir_branch(l->g, bin(l, XDC_IR_NE, 1, resize(l, r, 8, 32), cst(l, 32, 0)), yes, no);
        case I_XCH:
            at = operand_address(l, x, x->s);
            v = operand_read(l, x->s, at);
            return v != XDC_IR_NONE && operand_write(l, x->s, at, a) && set_reg(l, R_A, v);
        case I_SWAP: return set_reg(l, R_A, bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_SHL, 8, a, cst(l, 8, 4)), bin(l, XDC_IR_LSHR, 8, a, cst(l, 8, 4))));
        case I_RL: return set_reg(l, R_A, bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_SHL, 8, a, cst(l, 8, 1)), bin(l, XDC_IR_LSHR, 8, a, cst(l, 8, 7))));
        case I_RR: return set_reg(l, R_A, bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_LSHR, 8, a, cst(l, 8, 1)), bin(l, XDC_IR_SHL, 8, a, cst(l, 8, 7))));
        case I_RLC:
            /* Where nothing reads the byte it leaves, the CY that came in is not read either. */
            v = l->c.after[l->current] & BIT(R_A) ? flag_read(l, F_CY) : cst(l, 1, 0);
            return set_reg(l, R_A, bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_SHL, 8, a, cst(l, 8, 1)), resize(l, v, 1, 8))) && flag_write(l, F_CY, bit(l, a, 7));
        case I_RRC:
            v = l->c.after[l->current] & BIT(R_A) ? flag_read(l, F_CY) : cst(l, 1, 0);
            return set_reg(l, R_A, bin(l, XDC_IR_OR, 8, bin(l, XDC_IR_LSHR, 8, a, cst(l, 8, 1)), bin(l, XDC_IR_SHL, 8, resize(l, v, 1, 8), cst(l, 8, 7)))) && flag_write(l, F_CY, bit(l, a, 0));
        case I_CPL: return set_reg(l, R_A, bin(l, XDC_IR_XOR, 8, a, cst(l, 8, 0xff)));
        case I_MUL:
            v = bin(l, XDC_IR_MUL, 16, resize(l, a, 8, 16), resize(l, reg(l, R_B), 8, 16));
            return v != XDC_IR_NONE && set_reg(l, R_A, resize(l, v, 16, 8)) && set_reg(l, R_B, byte_of(l, v, 16, 8)) && flag_write(l, F_CY, cst(l, 1, 0)) &&
                   flag_write(l, F_OV, bin(l, XDC_IR_ULT, 1, cst(l, 16, 255), v));
        case I_DIV: {
            /* By zero the processor leaves A and B as they are and sets OV: a divisor of 1 does that to A, and B is 0 as it was. */
            const xdc_ir_id zero = bin(l, XDC_IR_EQ, 1, reg(l, R_B), cst(l, 8, 0)), by = bin(l, XDC_IR_OR, 8, reg(l, R_B), resize(l, zero, 1, 8));
            const xdc_ir_id quotient = bin(l, XDC_IR_UDIV, 8, a, by);
            return quotient != XDC_IR_NONE && set_reg(l, R_A, quotient) && set_reg(l, R_B, bin(l, XDC_IR_SUB, 8, a, bin(l, XDC_IR_MUL, 8, quotient, by))) && flag_write(l, F_CY, cst(l, 1, 0)) &&
                   flag_write(l, F_OV, zero);
        }
        case I_INCDPTR:
            v = bin(l, XDC_IR_ADD, 16, dptr(l), cst(l, 16, 1));
            return v != XDC_IR_NONE && set_reg(l, R_DPL, resize(l, v, 16, 8)) && set_reg(l, R_DPH, byte_of(l, v, 16, 8));
        case I_MOVDPTR: return set_reg(l, R_DPL, cst(l, 8, x->imm & 0xffu)) && set_reg(l, R_DPH, cst(l, 8, x->imm >> 8));
        case I_DROP: return x->d.kind != O_REG || (set_reg(l, R_A, undefined(l, 8, R_A)) && flag_write(l, F_CY, undefined(l, 1, F_CY)) && flag_write(l, F_OV, undefined(l, 1, F_OV)));
        case I_PUSH:
            v = operand_read(l, x->s, operand_address(l, x, x->s));
            return v != XDC_IR_NONE && cell_variable(l, sp + 1, &variable) && vwrite(l, variable, v);
        case I_POP:
            if (!cell_variable(l, sp, &variable)) return false;
            v = vread(l, variable);
            return v != XDC_IR_NONE && operand_write(l, x->d, operand_address(l, x, x->d), v);
        case I_JZ:
        case I_JNZ: return xdc_ir_branch(l->g, bin(l, x->op == I_JZ ? XDC_IR_EQ : XDC_IR_NE, 1, resize(l, a, 8, 32), cst(l, 32, 0)), yes, no);
        case I_JC:
        case I_JNC:
            v = flag_read(l, F_CY);
            return v != XDC_IR_NONE && xdc_ir_branch(l->g, x->op == I_JC ? v : inv(l, v), yes, no);
        case I_JXF: return xdc_ir_branch(l->g, bin(l, XDC_IR_XOR, 1, flag_read(l, F_F0), flag_read(l, F_F1)), yes, no);
        case I_JB:
        case I_JNB:
        case I_JBC:
            v = bit_read(l, &x->bit);
            if (v == XDC_IR_NONE) return false;
            /* A peripheral observes every write. JBC clears only on the taken edge. */
            if (x->op == I_JBC && x->bit.kind == B_SFR) {
                const uint32_t clear = xdc_ir_add_block(l->g, (uint64_t)XDC_S51_CODE + 0x60000 + node->where);
                if (clear == XDC_IR_NONE || !xdc_ir_branch(l->g, v, clear, no) || !xdc_ir_begin_block(l->g, clear)) return false;
                l->address = l->g->blocks[clear].address;
                l->sequence = 0;
                l->shadow[XDC_X64_MEMORY] = XDC_IR_NONE;
                return bit_write(l, &x->bit, cst(l, 1, 0)) && xdc_ir_jump(l->g, yes);
            }
            /* For ordinary bits, clearing an already clear bit changes nothing. */
            if (x->op == I_JBC && !bit_write(l, &x->bit, cst(l, 1, 0))) return false;
            return xdc_ir_branch(l->g, x->op == I_JNB ? inv(l, v) : v, yes, no);
        case I_CJNE:
            v = operand_read(l, x->d, operand_address(l, x, x->d));
            r = operand_read(l, x->s, operand_address(l, x, x->s));
            /* Equal or not as 32 bits, for what lift_switch says. */
            return v != XDC_IR_NONE && r != XDC_IR_NONE && flag_write(l, F_CY, bin(l, XDC_IR_ULT, 1, v, r)) &&
                   xdc_ir_branch(l->g, bin(l, XDC_IR_NE, 1, resize(l, v, 8, 32), resize(l, r, 8, 32)), yes, no);
        case I_SETB: return bit_write(l, &x->bit, cst(l, 1, 1));
        case I_CLRB: return bit_write(l, &x->bit, cst(l, 1, 0));
        case I_CPLB:
            v = bit_read(l, &x->bit);
            return v != XDC_IR_NONE && bit_write(l, &x->bit, inv(l, v));
        case I_MOVCB: return flag_write(l, F_CY, bit_read(l, &x->bit));
        case I_MOVBC: return bit_write(l, &x->bit, flag_read(l, F_CY));
        case I_ANLC:
        case I_ORLC:
            v = bit_read(l, &x->bit);
            if (x->inverted) v = inv(l, v);
            return flag_write(l, F_CY, bin(l, x->op == I_ANLC ? XDC_IR_AND : XDC_IR_OR, 1, flag_read(l, F_CY), v));
        case I_CALL:
        case I_TAIL:
        case I_THROUGH:
            if (!lift_call(l, x)) return false;
            if (l->g->blocks[l->g->current_block].terminator != XDC_IR_OPEN) return true;
            if (leaves(x)) return lift_return(l);
            return true;
        case I_RET: return lift_return(l);
        case I_SWITCH: return lift_switch(l, x);
        default: return i_refuse(l, "an instruction this decompiler does not describe");
    }
}
static bool lift_entry(s5_lifter *l)
{
    for (unsigned k = 0; 4 * k < l->signature.parameter; k++) {
        const unsigned left = l->signature.parameter - 4 * k, bytes = left < 4 ? left : 4, bits = xdc_s51_slot_bits(bytes);
        const xdc_ir_id value = load(l, bin(l, XDC_IR_ADD, 32, l->stack, cst(l, 32, 4 + 4 * k)), bits, false);
        for (unsigned j = 0; j < bytes; j++)
            if (!set_reg(l, arg_register[4 * k + j], byte_of(l, value, bits, 8 * j))) return false;
    }
    return true;
}
bool xdc_s51_lift(const xdc_s51_input *input, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *result)
{
    if (result) memset(result, 0, sizeof(*result));
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    const xdc_x64_input *in = input ? &input->base : NULL;
    uint32_t start, end;
    const xdc_s51_image body = {in ? in->code : NULL, in ? in->code_valid : NULL, in ? in->code_size : 0, in ? in->address : 0};
    if (!in || !in->code || !in->code_size || !in->x86_32 || in->parameter_count || in->callee_count > 64 || (in->callee_count && !in->callees) || in->return_type.kind == XDC_IR_FLOAT ||
        in->return_type.bits > 64 || !body_extent(&body, &start, &end)) {
        xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "8051: invalid function input");
        return false;
    }
    s5_lifter *l = calloc(1, sizeof(*l));
    s5_world *w = s5_world_new(&input->image);
    if (!l || !w) {
        free(l);
        free(w);
        xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "8051: lifter allocation");
        return false;
    }
    l->input = input;
    l->g = g;
    l->result = result;
    l->address = in->address;
    (void)options;
    const char *problem = NULL;
    bool ok = true;
    if (!s5_function(&l->c, w, start, end, true) || w->failed) {
        i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "instruction allocation", start);
        ok = false;
    }
    if (ok && l->c.problem) {
        const bool decode = !strcmp(l->c.problem, "an instruction this decompiler does not describe") || !strcmp(l->c.problem, "a special function register");
        i_error(l, XXDECOMPILER_UNSUPPORTED, decode ? "unsupported-semantics" : "control-flow", l->c.problem, l->c.problem_at >= start && l->c.problem_at < end ? l->c.problem_at : start);
        ok = false;
    }
    if (ok && !s5_collect(&l->c, l->calls, 64, &l->call_count, &problem)) {
        i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", problem ? problem : "direct call target scan", start);
        ok = false;
    }
    const size_t count = l->c.count;
    const size_t variables = XDC_S51_STACK0 + (ok ? (size_t)l->c.deepest : 0);
    const size_t first = ok ? l->c.map[start] : 0;
    size_t block_count = 0;
    if (ok) {
        l->blocks = malloc((count + 1) * sizeof(*l->blocks));
        l->shadow = malloc(variables * sizeof(*l->shadow));
        if (!l->blocks || !l->shadow) {
            i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", start);
            ok = false;
        }
    }
    if (ok) {
        /* A block starts at the first instruction, where a jump leads, and after what does not simply go on. */
        for (size_t i = 0; i < count; i++) {
            const bool follows = i && i != first && l->c.states[i].reached && !l->c.leader[i] && l->c.states[i - 1].reached && l->c.nodes[i - 1].where + l->c.nodes[i - 1].x.length == l->c.nodes[i].where &&
                                 !goes_to(l->c.nodes[i - 1].x.op) && l->c.nodes[i - 1].x.op != I_RET && l->c.nodes[i - 1].x.op != I_TAIL && l->c.nodes[i - 1].x.op != I_SWITCH && !is_conditional(l->c.nodes[i - 1].x.op);
            l->blocks[i] = follows || !l->c.states[i].reached ? XDC_IR_NONE : 0;
            block_count += l->blocks[i] == 0;
        }
        if (block_count > 60000) {
            i_error(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "more code than this follows", start);
            ok = false;
        }
    }
    if (ok) {
        unsigned *widths = calloc(variables, sizeof(*widths));
        size_t cases = 0;
        for (size_t i = 0; i < count; i++)
            if (l->c.nodes[i].x.op == I_SWITCH) cases += l->c.nodes[i].x.imm;
        ok = widths != NULL;
        for (unsigned i = 0; ok && i < variables; i++)
            widths[i] = i < 16 ? 32 : i >= XDC_X64_VARIABLES ? 8 : ((i >= XDC_X64_XMM0 && i < XDC_X64_FP_STATE) || i >= XDC_X64_XMM_HIGH0) ? 64 : i < 21 ? 1 : 0;
        ok = ok && xdc_ir_graph_init(g, widths, variables, count * 64 + 4096 + (block_count + cases) * variables, block_count + cases + 16);
        free(widths);
        if (!ok) i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", start);
    }
    if (ok) {
        g->external_objects = in->c_object_model;
        xdc_ir_type pointer = i_type(32);
        pointer.kind = XDC_IR_POINTER;
        const xdc_ir_id stack = xdc_ir_make(g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, i_origin(l, 0));
        ok = xdc_ir_set_initial(g, XDC_X64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, i_memory(), NULL, 0, 0, i_origin(l, 0))) && xdc_ir_set_initial(g, XDC_X64_SP, stack);
        l->stack = stack;
        l->signature = (xdc_s51_signature){arg_bytes(l->c.inputs), l->c.result, true};
        /* Nothing holds anything but the argument, which the entry writes. */
        for (unsigned v = 0; ok && v < 7; v++)
            if (v != 4 && v != 5) ok = xdc_ir_set_initial(g, v, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, 0, i_origin(l, v)));
        for (unsigned i = XDC_X64_CF; ok && i <= XDC_X64_PF; i++) ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(1), NULL, 0, 0, i_origin(l, i)));
        for (unsigned i = XDC_S51_REG0; ok && i < variables; i++) ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(8), NULL, 0, 0, i_origin(l, i)));
        if (!ok) i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "entry state allocation", start);
    }
    /* A jump back to the first instruction: what the function has on entry
     * then needs a block before it, at an address no instruction has. */
    const bool looped = ok && (l->c.leader[first] & 2);
    uint32_t before = XDC_IR_NONE;
    if (looped) {
        before = xdc_ir_add_block(g, in->address + 0x30000);
        ok = before != XDC_IR_NONE;
    }
    /* The entry's block first. */
    if (ok) {
        l->blocks[first] = xdc_ir_add_block(g, (uint64_t)XDC_S51_CODE + l->c.nodes[first].where);
        ok = l->blocks[first] != XDC_IR_NONE;
    }
    for (size_t i = 0; ok && i < count; i++) {
        if (l->blocks[i] == XDC_IR_NONE || i == first) continue;
        l->blocks[i] = xdc_ir_add_block(g, (uint64_t)XDC_S51_CODE + l->c.nodes[i].where);
        ok = l->blocks[i] != XDC_IR_NONE;
    }
    if (looped) {
        l->current = first;
        l->address = in->address + 0x30000;
        for (size_t v = 0; v < variables; v++) l->shadow[v] = XDC_IR_NONE;
        ok = ok && xdc_ir_begin_block(g, before) && lift_entry(l) && xdc_ir_jump(g, l->blocks[first]);
    }
    for (size_t k = 0; ok && k < count; k++) {
        /* The entry's instructions first: the graph starts with them. */
        const size_t i = k;
        const s5_node *node = l->c.nodes + i;
        if (!l->c.states[i].reached) continue;
        l->current = i;
        if (l->blocks[i] != XDC_IR_NONE) {
            l->sequence = 0;
            l->address = (uint64_t)XDC_S51_CODE + node->where;
            ok = xdc_ir_begin_block(g, l->blocks[i]);
            for (size_t v = 0; v < variables; v++) l->shadow[v] = XDC_IR_NONE;
            if (ok && i == first && !looped) ok = lift_entry(l);
        }
        ok = ok && lift(l);
        if (ok && g->blocks[g->current_block].terminator == XDC_IR_OPEN) {
            /* Goes on: in this block where the next instruction only follows, else with a jump. */
            if (node->x.op == I_CALL && !node->sum.returns) ok = xdc_ir_trap(g);
            else {
                const size_t to = s5_index(&l->c, goes_to(node->x.op) ? node->x.target : node->where + node->x.length);
                if (to == SIZE_MAX) ok = i_refuse(l, "code that cannot be followed");
                else if (l->blocks[to] != XDC_IR_NONE) ok = xdc_ir_jump(g, l->blocks[to]);
                else if (to != i + 1) ok = i_refuse(l, "code that cannot be followed");
            }
        }
        if (!ok && (!result || result->status == XXDECOMPILER_OK))
            i_error(l, g->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, g->error ? "resource-limit" : "unsupported-semantics", g->error ? g->error : "instruction semantics", node->where);
    }
    free(l->shadow);
    free(l->blocks);
    s5_free(&l->c);
    free(l);
    free(w);
    return ok;
}
