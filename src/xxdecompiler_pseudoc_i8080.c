/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_i8080.h"
#include "xxdecompiler_internal.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xxdecompiler_pseudoc_i8080_aztec.inc"

/* ---- the library's routines ---------------------------------------------- */
enum {
    H_NONE,
    H_CSAVE,
    H_SWITCH,
    /* Left as calls: DE and HL in, HL out. */
    H_DV, H_UD, H_RM, H_UM,
    /* Operations of DE (left) and HL (right). */
    H_ML, H_SB, H_AN, H_OR, H_XR, H_EQ, H_NE, H_LT, H_GT, H_LE, H_GE, H_UL, H_UG, H_UE, H_UF, H_LS, H_UR, H_RS,
    /* Of HL alone. */
    H_CM, H_NG, H_NT,
    /* Of the accumulators for long, in the order the library holds the routines. */
    H_LLIS, H_LLDS, H_LLIP, H_LLDP, H_LST, H_LPSH, H_LPOP, H_LSWAP, H_LNG, H_LTST, H_LAD, H_LSB, H_LAN, H_LOR, H_LXR, H_LCM, H_LLS, H_LUR, H_LRS,
    H_LDV, H_LRM, H_LUD, H_LUM, H_LML, H_LEQ, H_LNE, H_LLT, H_LLE, H_LGE, H_LGT, H_LUL, H_LUE, H_LUF, H_LUG, H_UTOX, H_ITOX, H_XTOI
};
static const struct { uint16_t offset; uint8_t kind; } aztec_math[] = {
    {0x000, H_DV}, {0x00e, H_UD}, {0x015, H_RM}, {0x038, H_UM}, {0x06d, H_ML}, {0x085, H_RS}, {0x09f, H_LS}, {0x0af, H_UR}, {0x0c4, H_AN},
    {0x0cc, H_CM}, {0x0d4, H_OR}, {0x0dc, H_XR}, {0x0e4, H_NT}, {0x0ec, H_EQ}, {0x0fb, H_NE}, {0x10b, H_GE}, {0x10c, H_LE}, {0x126, H_LT},
    {0x127, H_GT}, {0x140, H_NG}, {0x14a, H_SB}, {0x153, H_SWITCH}, {0x17a, H_UF}, {0x17b, H_UE}, {0x188, H_UL}, {0x189, H_UG}};
static const uint16_t aztec_long[] = {0x000, 0x007, 0x00d, 0x014, 0x026, 0x038, 0x046, 0x051, 0x06e, 0x07e, 0x0c6, 0x0db, 0x0f0, 0x104, 0x118, 0x12c, 0x13a, 0x15b, 0x15e,
                                      0x18d, 0x1a8, 0x1d1, 0x1d7, 0x274, 0x2b4, 0x2bf, 0x2cb, 0x2d4, 0x2e0, 0x2e9, 0x2f5, 0x2fe, 0x30a, 0x313, 0x31f, 0x329, 0x338};
#define AZTEC_CSAVE 8u /* In aztec_frame; cret is at 0. */
static bool program_bytes(const xdc_i80_image *p, uint32_t at, size_t count, const uint8_t **out)
{
    if (!p || !p->code || at > 0x10000 || count > 0x10000 - at) return false;
    const uint64_t address = (uint64_t)XDC_I80_MEMORY + at;
    if (address < p->address || address - p->address > p->size || count > p->size - (address - p->address)) return false;
    const size_t offset = (size_t)(address - p->address);
    if (p->valid)
        for (size_t i = 0; i < count; i++)
            if (!p->valid[offset + i]) return false;
    *out = p->code + offset;
    return true;
}
/* The routines stand at `at` in the program, their own addresses relocated there. The addresses of the long
 * accumulators (outer) are relocated to where the program has those: every one by the same distance. */
static bool unit_at(const xdc_i80_image *p, uint32_t at, const uint8_t *bytes, size_t size, const uint16_t *addresses, size_t count, const uint16_t *outer, size_t outer_count)
{
    const uint8_t *have;
    size_t next = 0, far = 0;
    unsigned base = 0;
    if (!program_bytes(p, at, size, &have)) return false;
    for (size_t i = 0; i < size; i++) {
        if (next < count && addresses[next] == i) {
            const unsigned held = bytes[i] | (unsigned)bytes[i + 1] << 8, found = have[i] | (unsigned)have[i + 1] << 8;
            if (((held + at) & 0xffff) != found) return false;
            next++;
            i++;
        } else if (far < outer_count && outer[far] == i) {
            const unsigned held = bytes[i] | (unsigned)bytes[i + 1] << 8, found = have[i] | (unsigned)have[i + 1] << 8;
            if (far && ((found - held) & 0xffff) != base) return false;
            base = (found - held) & 0xffff;
            far++;
            i++;
        } else if (bytes[i] != have[i]) return false;
    }
    return true;
}
static bool long_unit_at(const xdc_i80_image *p, uint32_t at)
{
    return unit_at(p, at, aztec_long_bytes, sizeof(aztec_long_bytes), aztec_long_addresses, sizeof(aztec_long_addresses) / sizeof(aztec_long_addresses[0]), aztec_long_accumulators,
                   sizeof(aztec_long_accumulators) / sizeof(aztec_long_accumulators[0]));
}
static unsigned routine_at(const xdc_i80_image *p, uint32_t target)
{
    if (!p || p->abi != XDC_I80_ABI_AZTEC) return H_NONE;
    if (target >= AZTEC_CSAVE && unit_at(p, target - AZTEC_CSAVE, aztec_frame_bytes, sizeof(aztec_frame_bytes), aztec_frame_addresses,
                                         sizeof(aztec_frame_addresses) / sizeof(aztec_frame_addresses[0]), NULL, 0))
        return H_CSAVE;
    for (size_t i = 0; i < sizeof(aztec_math) / sizeof(aztec_math[0]); i++)
        if (target >= aztec_math[i].offset && unit_at(p, target - aztec_math[i].offset, aztec_math_bytes, sizeof(aztec_math_bytes), aztec_math_addresses,
                                                      sizeof(aztec_math_addresses) / sizeof(aztec_math_addresses[0]), NULL, 0))
            return aztec_math[i].kind;
    for (unsigned i = 0; i < sizeof(aztec_long) / sizeof(aztec_long[0]); i++)
        if (target >= aztec_long[i] && long_unit_at(p, target - aztec_long[i])) return H_LLIS + i;
    return H_NONE;
}

/* ---- instructions --------------------------------------------------------- */
enum {
    I_BAD, I_NOP, I_MOV, I_MVI, I_LXI, I_LDA, I_STA, I_LHLD, I_SHLD, I_XCHG, I_ALU, I_INR, I_DCR, I_INX, I_DCX, I_DAD, I_JMP, I_JCC, I_CALL, I_RET, I_PUSH,
    I_POP, I_SPHL,
    I_LOAD16,  /* MOV lo,M; INX H; MOV hi,M (for HL: MOV A,M; INX H; MOV H,M; MOV L,A). a: the pair. */
    I_STORE16, /* MOV M,lo; INX H; MOV M,hi. */
    I_ENTER,   /* LXI D,-locals; CALL csave. */
    I_HELPER,  /* CALL of a support routine: a is its kind. */
    I_LONG,    /* CALL of one for long: a is its kind. .llip and .llis have the four bytes of a constant after the call. */
    I_SWITCH   /* CALL .swt and its table: imm cases. */
};
enum { R_B, R_C, R_D, R_E, R_H, R_L, R_M, R_A, R_IMM };
enum { P_BC, P_DE, P_HL, P_SP };
typedef struct i80_insn {
    uint8_t op, a, b; /* I_CALL: a marks PCHL, b counts discarded words. */
    uint16_t length, imm;
} i80_insn;
enum { V_ANY, V_CONST, V_FRAME, V_MIXED };
typedef struct i80_value {
    uint8_t kind;
    uint8_t halves; /* FRAME: bit 0 the low byte, bit 1 the high byte still is the address's. */
    int32_t at;     /* CONST: the number. FRAME: the incoming stack pointer plus this. */
} i80_value;
typedef struct i80_frame {
    bool reached, result; /* result: every path here has written HL. */
    int32_t sp;
    i80_value hl, de;
    uint8_t held;      /* Pushed cells that hold a frame address, or a half of one (cell_halves, as i80_value.halves). */
    /* The halves of HL (their bits of defined) that still hold what a routine for long left there, which is no value
     * of C. With one of them filled since (MOV H,B; MOV L,C), the other may not be read. */
    uint8_t fill;
    uint8_t cell_halves[6];
    /* Written since the entry: bit r for register R_r, then Z, CY and S, and the long accumulators (the primary also by
     * a callee that leaves a long). The last bit: the carry is clear. */
    uint16_t defined;
    /* The cells [dead_low, dead_high) went to a callee as its arguments: they
     * are its own to write, so what they hold is not what was pushed. */
    int32_t dead_low, dead_high;
    int32_t cell[6], cell_at[6];
} i80_frame;
/* The functions being followed, each for the one above it. */
typedef struct i80_chain {
    struct i80_chain *up;
    unsigned target; /* The program's address. */
    unsigned room;   /* The fewest cells a call of it from below has pushed. */
    unsigned depth;
    unsigned *budget;
    bool again, left; /* It calls itself; such a call is taken to leave a long. */
} i80_chain;
typedef struct i80_summary {
    bool complete, returns, result, entered, bc_changed;
    bool left;      /* Every return leaves a long in the primary accumulator, and no int in HL. */
    unsigned slots; /* Cells of 16 bits. */
    uint32_t wide;  /* Bit k: the cells k and k + 1 are one long. */
    unsigned open;  /* The least depth of a function above that this one, or one it calls, calls back: what such a call leaves is not known. */
    const char *problem;
} i80_summary;
typedef struct i80_code {
    const uint8_t *code, *valid;
    size_t size;
    uint32_t address; /* XDC_I80_MEMORY + the program's. */
    const xdc_i80_image *program;
    i80_insn *insns;
    uint32_t *where;
    i80_frame *frames;
    uint32_t *map; /* By offset: the instruction, or NONE. */
    size_t count, capacity;
    const char *problem;
    uint32_t problem_at;
    bool entered, returns, result;
    bool valued, part, returned_frame; /* Of the returns: the last has a result; some do and some do not; HL is a frame address at one. */
    bool left, some_left, longs; /* Every return leaves a long and none an int; some return does; the body works on long. */
    int32_t base; /* The stack pointer where the body's own pushes begin. */
    unsigned slots;
    uint32_t wide, narrow; /* Bit k: the argument cells k and k + 1 are read or written as one long; the cell k as an int or a byte. */
    unsigned open;         /* i80_summary.open. */
    uint8_t unit;          /* 1: the program holds the routines for long; 2: it does not. */
    /* A callee, followed for what it takes and leaves: its own calls are
     * followed too, and a register read before it is written is refused. */
    bool callee, bc_written;
    /* escapes: refused, but not where the function's own part of the stack is memory: an address there is then the
     * 16 bits it is, held in its register or cell like any other number, and what those lead to may be a local. */
    bool memory, escapes;
    i80_chain *chain;
    uint8_t *called; /* By instruction: the call was followed; the cells it takes, plus 1, and CALLED_LONG where it leaves a long. */
    /* The lifter's callees, for the cells each takes. */
    const xdc_x64_callee *callees;
    size_t callee_count;
} i80_code;
static void i80_free(i80_code *c)
{
    free(c->insns);
    free(c->where);
    free(c->frames);
    free(c->map);
    free(c->called);
    c->called = NULL;
    c->insns = NULL;
    c->where = NULL;
    c->frames = NULL;
    c->map = NULL;
}
static bool i80_problem(i80_code *c, const char *text, uint32_t at)
{
    if (!c->problem) {
        c->problem = text;
        c->problem_at = at;
    }
    return false;
}
static bool readable(const i80_code *c, size_t offset, size_t count)
{
    if (offset > c->size || count > c->size - offset) return false;
    if (c->valid)
        for (size_t i = 0; i < count; i++)
            if (!c->valid[offset + i]) return false;
    return true;
}
static unsigned word_at(const uint8_t *p)
{
    return p[0] | (unsigned)p[1] << 8;
}
static bool i80_decode(const i80_code *c, size_t offset, i80_insn *x)
{
    memset(x, 0, sizeof(*x));
    if (!readable(c, offset, 1)) return false;
    const uint8_t *p = c->code + offset;
    const unsigned op = p[0];
    const bool two = readable(c, offset, 2), three = readable(c, offset, 3);
    x->length = 1;
    if (three && p[1] == 0x23) {
        static const struct { uint8_t first, last, op, pair; } fused[] = {
            {0x5e, 0x56, I_LOAD16, P_DE}, {0x4e, 0x46, I_LOAD16, P_BC}, {0x73, 0x72, I_STORE16, P_DE}, {0x71, 0x70, I_STORE16, P_BC}};
        for (size_t i = 0; i < 4; i++)
            if (op == fused[i].first && p[2] == fused[i].last) {
                x->op = fused[i].op;
                x->a = fused[i].pair;
                x->length = 3;
                return true;
            }
        if (op == 0x7e && p[2] == 0x66 && readable(c, offset, 4) && p[3] == 0x6f) {
            x->op = I_LOAD16;
            x->a = P_HL;
            x->length = 4;
            return true;
        }
    }
    if (op == 0x00) x->op = I_NOP;
    else if ((op & 0xc0) == 0x40 && op != 0x76) x->op = I_MOV, x->a = (op >> 3) & 7, x->b = op & 7;
    else if ((op & 0xc7) == 0x06) x->op = I_MVI, x->a = (op >> 3) & 7, x->length = 2;
    else if ((op & 0xcf) == 0x01) x->op = I_LXI, x->a = (op >> 4) & 3, x->length = 3;
    else if (op == 0x3a) x->op = I_LDA, x->length = 3;
    else if (op == 0x32) x->op = I_STA, x->length = 3;
    else if (op == 0x2a) x->op = I_LHLD, x->length = 3;
    else if (op == 0x22) x->op = I_SHLD, x->length = 3;
    else if (op == 0xeb) x->op = I_XCHG;
    else if ((op & 0xc0) == 0x80) x->op = I_ALU, x->a = (op >> 3) & 7, x->b = op & 7;
    else if ((op & 0xc7) == 0xc6) x->op = I_ALU, x->a = (op >> 3) & 7, x->b = R_IMM, x->length = 2;
    else if ((op & 0xc7) == 0x04) x->op = I_INR, x->a = (op >> 3) & 7;
    else if ((op & 0xc7) == 0x05) x->op = I_DCR, x->a = (op >> 3) & 7;
    else if ((op & 0xcf) == 0x03) x->op = I_INX, x->a = (op >> 4) & 3;
    else if ((op & 0xcf) == 0x0b) x->op = I_DCX, x->a = (op >> 4) & 3;
    else if ((op & 0xcf) == 0x09) x->op = I_DAD, x->a = (op >> 4) & 3;
    else if (op == 0xc3) x->op = I_JMP, x->length = 3;
    else if ((op & 0xc7) == 0xc2) x->op = I_JCC, x->a = (op >> 3) & 7, x->length = 3;
    else if (op == 0xcd) x->op = I_CALL, x->length = 3;
    else if (op == 0xc9) x->op = I_RET;
    else if ((op & 0xcf) == 0xc5) x->op = I_PUSH, x->a = (op >> 4) & 3;
    else if ((op & 0xcf) == 0xc1) x->op = I_POP, x->a = (op >> 4) & 3;
    else if (op == 0xf9) x->op = I_SPHL;
    else return false;
    /* Add and subtract with carry, the parity conditions and the flags as a
     * byte have nothing here that states them. */
    if (x->op == I_ALU && (x->a == 1 || x->a == 3)) return false;
    if (x->op == I_JCC && (x->a == 4 || x->a == 5)) return false;
    if ((x->op == I_PUSH || x->op == I_POP) && x->a == 3) return false;
    if (x->length == 2) {
        if (!two) return false;
        x->imm = p[1];
    } else if (x->length == 3) {
        if (!three) return false;
        x->imm = (uint16_t)word_at(p + 1);
    }
    if (x->op == I_LXI && x->a == P_DE && offset == 0 && readable(c, 3, 3) && p[3] == 0xcd && routine_at(c->program, word_at(p + 4)) == H_CSAVE) {
        x->op = I_ENTER;
        x->length = 6;
    } else if (x->op == I_CALL) {
        const unsigned routine = routine_at(c->program, x->imm);
        if (routine == H_CSAVE) return false;
        if (routine == H_SWITCH) {
            if (!readable(c, offset + 3, 2)) return false;
            const unsigned cases = word_at(p + 3);
            if (cases > 512 || !readable(c, offset + 3, 4 + 4 * (size_t)cases)) return false;
            x->op = I_SWITCH;
            x->imm = (uint16_t)cases;
            x->length = (uint16_t)(7 + 4 * cases);
        } else if (routine >= H_LLIS) {
            x->op = I_LONG;
            x->a = (uint8_t)routine;
            if (routine == H_LLIS || routine == H_LLIP) {
                if (!readable(c, offset + 3, 4)) return false;
                x->length = 7;
            }
        } else if (routine != H_NONE) {
            x->op = I_HELPER;
            x->a = (uint8_t)routine;
        } else {
            const uint8_t *entry;
            if (program_bytes(c->program, x->imm, 1, &entry) && *entry == 0xe9) {
                /* CALL to PCHL. Count only the words discarded immediately
                 * after the call, excluding earlier pushes kept for later. */
                x->a = 1;
                size_t at = offset + x->length;
                while (x->b < 16 && readable(c, at, 1)) {
                    if (c->code[at] == 0xd1 || c->code[at] == 0xc1) ++at; /* POP D or B */
                    else if (readable(c, at, 2) && c->code[at] == 0x33 && c->code[at + 1] == 0x33) at += 2; /* INX SP twice */
                    else break;
                    ++x->b;
                }
            }
        }
    }
    return true;
}
/* The instruction a 16-bit address of the program names. */
static bool i80_enqueue(i80_code *c, unsigned target, uint32_t source)
{
    const uint64_t address = (uint64_t)XDC_I80_MEMORY + target;
    if (address < c->address || address - c->address >= c->size) return i80_problem(c, "a branch leaves the function", source);
    const size_t offset = (size_t)(address - c->address);
    if (c->map[offset] != XDC_IR_NONE) return true;
    if (c->count >= c->capacity) return i80_problem(c, "reachable instruction limit", source);
    c->map[offset] = (uint32_t)c->count;
    c->where[c->count++] = (uint32_t)address;
    return true;
}
static size_t i80_index(const i80_code *c, unsigned target)
{
    const uint64_t address = (uint64_t)XDC_I80_MEMORY + target;
    if (address < c->address || address - c->address >= c->size) return SIZE_MAX;
    return c->map[address - c->address] == XDC_IR_NONE ? SIZE_MAX : c->map[address - c->address];
}
static unsigned switch_target(const i80_code *c, size_t i, unsigned k)
{
    /* k < cases: that case; k == cases: the default. */
    const uint8_t *table = c->code + (c->where[i] - c->address) + 5;
    return k < c->insns[i].imm ? word_at(table + 4 * k + 2) : word_at(table + 4 * (size_t)c->insns[i].imm);
}
static bool i80_walk(i80_code *c, size_t limit)
{
    if (!c->size || c->address < XDC_I80_MEMORY || c->address - XDC_I80_MEMORY > 0xffff) return i80_problem(c, "address outside the program's 64 KB", c->address);
    if (c->size > 0x10000 - (c->address - XDC_I80_MEMORY)) c->size = 0x10000 - (c->address - XDC_I80_MEMORY);
    c->capacity = c->size < limit ? c->size : limit;
    c->insns = calloc(c->capacity, sizeof(*c->insns));
    c->where = calloc(c->capacity, sizeof(*c->where));
    c->frames = calloc(c->capacity, sizeof(*c->frames));
    c->map = malloc((c->size + 1) * sizeof(*c->map));
    c->called = calloc(c->capacity, 1);
    if (!c->insns || !c->where || !c->frames || !c->map || !c->called) return false;
    for (size_t i = 0; i <= c->size; i++) c->map[i] = XDC_IR_NONE;
    if (!i80_enqueue(c, c->address - XDC_I80_MEMORY, c->address)) return false;
    for (size_t i = 0; i < c->count; i++) {
        const uint32_t at = c->where[i];
        const size_t offset = at - c->address;
        const unsigned here = at - XDC_I80_MEMORY;
        i80_insn *x = c->insns + i;
        if (!i80_decode(c, offset, x)) return i80_problem(c, "an instruction this decompiler does not describe", at);
        bool falls = true;
        switch (x->op) {
            case I_RET: falls = false; break;
            case I_JMP:
                if (!i80_enqueue(c, x->imm, at)) return false;
                falls = false;
                break;
            case I_JCC:
                if (!i80_enqueue(c, x->imm, at)) return false;
                break;
            case I_SWITCH:
                for (unsigned k = 0; k <= x->imm; k++)
                    if (!i80_enqueue(c, switch_target(c, i, k), at)) return false;
                falls = false;
                break;
            default: break;
        }
        if (falls && (here + x->length > 0xffff || !i80_enqueue(c, here + x->length, at))) return i80_problem(c, "missing instruction after fallthrough", at);
    }
    for (size_t i = 0; i < c->count; i++)
        for (unsigned k = 1; k < c->insns[i].length; k++)
            if (c->map[c->where[i] - c->address + k] != XDC_IR_NONE) return i80_problem(c, "overlapping instructions", c->where[i]);
    return true;
}

/* ---- the frame ------------------------------------------------------------ */
static int32_t signed16(unsigned v)
{
    return (int32_t)(int16_t)(uint16_t)v;
}
static bool whole(const i80_value *v)
{
    return v->kind == V_FRAME && v->halves == 3;
}
/* An address of the function's own part of the stack that is a number too. */
static bool named(const i80_code *c, const i80_value *v)
{
    return c->memory && whole(v) && v->at < 0;
}
static bool escape(i80_code *c, const char *text, uint32_t where)
{
    c->escapes = true;
    return i80_problem(c, text, where);
}
/* The register pair is read as a number. */
static bool number(i80_code *c, const i80_value *v, uint32_t where)
{
    if (named(c, v)) return true;
    if (v->kind == V_FRAME || v->kind == V_MIXED) c->escapes = true;
    return v->kind == V_FRAME || v->kind == V_MIXED ? i80_problem(c, "a frame address used as a number", where) : true;
}
/* One byte of the pair is written. */
static void half_written(const i80_code *c, i80_value *v, unsigned bit)
{
    if (named(c, v)) v->kind = V_ANY;
    else if (v->kind == V_FRAME) {
        v->halves &= (uint8_t)~bit;
        if (!v->halves) v->kind = V_ANY;
    } else if (v->kind == V_CONST) v->kind = V_ANY;
    else if (v->kind == V_MIXED) v->kind = V_MIXED;
}
/* A cell of the frame: where it is in the x86 frame. False for one that lies
 * across the return address or two arguments. A long (four bytes) is two
 * argument cells: slot is the upper one. */
static bool frame_cell(int32_t at, unsigned bytes, int32_t *x86, unsigned *slot)
{
    *slot = 0;
    if (at < 0) {
        *x86 = at;
        return at + (int32_t)bytes <= 0;
    }
    if (at < 2 || (unsigned)((at - 2) % 2) + bytes > (bytes == 4 ? 4 : 2)) return false;
    *slot = (unsigned)(at - 2) / 2 + (bytes == 4 ? 2 : 1);
    *x86 = 4 + 4 * ((at - 2) / 2) + (at - 2) % 2;
    return true;
}
/* The byte(s) HL points at are read or written. */
static bool through_hl(i80_code *c, const i80_frame *s, unsigned bytes, uint32_t where)
{
    int32_t x86;
    unsigned slot;
    if (s->hl.kind == V_MIXED || (s->hl.kind == V_FRAME && !whole(&s->hl))) return escape(c, "an address that is the frame's on one path only", where);
    if (s->hl.kind != V_FRAME) return true;
    if (!frame_cell(s->hl.at, bytes, &x86, &slot)) return i80_problem(c, "a frame access lies across two cells", where);
    /* csave's own cells: the saved BC under the return address, and below the
     * locals the stack pointer to return to and the address of cret. */
    if (c->entered && s->hl.at < 0 && s->hl.at + (int32_t)bytes > c->base && (s->hl.at < c->base + 4 || s->hl.at + (int32_t)bytes > -2))
        return i80_problem(c, "an access of a cell csave made", where);
    if (s->dead_low < s->dead_high && s->hl.at < s->dead_high && s->hl.at + (int32_t)bytes > s->dead_low)
        return i80_problem(c, "a cell that went to a callee as its argument is used after the call", where);
    /* A pushed address is known by its place; what the cell holds is a number only where the address is one. */
    for (unsigned k = 0; k < s->held; k++)
        if (s->hl.at < s->cell[k] + 2 && s->hl.at + (int32_t)bytes > s->cell[k]) return i80_problem(c, "a pushed frame address used as a number", where);
    if (slot > c->slots) c->slots = slot;
    /* An argument is a long or an int, for every access of it: its place among the x86 arguments depends on that. */
    if (bytes == 4 && slot > 32) return i80_problem(c, "a long argument beyond the thirty-second cell", where);
    if (bytes == 4 && slot) c->wide |= UINT32_C(1) << (slot - 2);
    else if (slot && slot <= 32) c->narrow |= UINT32_C(1) << (slot - 1);
    return true;
}
static void forget_below(i80_frame *s)
{
    unsigned kept = 0;
    for (unsigned i = 0; i < s->held; i++)
        if (s->cell[i] >= s->sp) s->cell[kept] = s->cell[i], s->cell_halves[kept] = s->cell_halves[i], s->cell_at[kept++] = s->cell_at[i];
    s->held = (uint8_t)kept;
}
static i80_value *pair_value(i80_frame *s, unsigned pair)
{
    return pair == P_HL ? &s->hl : pair == P_DE ? &s->de : NULL;
}
static i80_value *byte_pair(i80_frame *s, unsigned reg, unsigned *bit)
{
    *bit = reg == R_L || reg == R_E ? 1 : 2;
    return reg == R_H || reg == R_L ? &s->hl : reg == R_D || reg == R_E ? &s->de : NULL;
}
static void moved(i80_value *v, int32_t by)
{
    if (v->kind == V_CONST) v->at = (v->at + by) & 0xffff;
    else if (v->kind == V_FRAME) v->at += by;
}
static bool byte_read(i80_code *c, i80_frame *s, unsigned reg, uint32_t where)
{
    unsigned bit;
    if (reg == R_M) return through_hl(c, s, 1, where);
    const i80_value *v = byte_pair(s, reg, &bit);
    if (v && !named(c, v) && (v->kind == V_MIXED || (v->kind == V_FRAME && (v->halves & bit)))) return escape(c, "a frame address used as a number", where);
    return true;
}
static bool byte_write(i80_code *c, i80_frame *s, unsigned reg, uint32_t where)
{
    unsigned bit;
    if (reg == R_M) return through_hl(c, s, 1, where);
    i80_value *v = byte_pair(s, reg, &bit);
    if (v) half_written(c, v, bit);
    if (reg == R_H || reg == R_L) s->result = true;
    return true;
}
enum { D_BC = 0x03, D_DE = 0x0c, D_HL = 0x30, D_A = 0x80, D_Z = 0x100, D_CY = 0x200, D_S = 0x400, D_FLAGS = 0x700, D_LP = 0x800, D_LS = 0x1000, D_NC = 0x2000 };
enum { CALLED_LONG = 0x80 };
static const uint16_t defined_pair[4] = {D_BC, D_DE, D_HL, 0};
static unsigned defined_byte(unsigned reg)
{
    return reg == R_M ? D_HL : reg == R_IMM ? 0 : 1u << reg;
}
/* A callee reads these: what it has not written came from its caller, and a
 * prototype of stack cells cannot say so. */
static bool half_filled(const i80_frame *s)
{
    return s->fill == 1u << R_H || s->fill == 1u << R_L;
}
static bool taken(i80_code *c, const i80_frame *s, unsigned bits, uint32_t where)
{
    if (half_filled(s) && (bits & s->fill)) return i80_problem(c, "a half of HL is read that a routine for long left", where);
    return !c->callee || (s->defined & bits) == bits || i80_problem(c, "the function takes an argument in a register", where);
}
static void given(i80_code *c, i80_frame *s, unsigned bits)
{
    s->defined |= (uint16_t)bits;
    if (bits & D_CY) s->defined &= (uint16_t)~D_NC;
    if (bits & D_BC) c->bc_written = true;
}
/* A long accumulator is read: it holds what the function put there, or what a callee that returns a long left in the
 * primary. Nothing else is known to be in the library's memory. */
static bool accumulated(i80_code *c, const i80_frame *s, unsigned bits, uint32_t where)
{
    return (s->defined & bits) == bits || i80_problem(c, "a long accumulator is read before it is written", where);
}
static bool i80_summarize(const xdc_i80_image *program, const xdc_i80_image *body, uint64_t target, bool callee, i80_chain *up, unsigned *budget, i80_summary *out);
/* A call in a callee: what it calls is followed as it is. */
static bool nested_call(i80_code *c, size_t i, const i80_frame *s)
{
    const unsigned target = c->insns[i].imm;
    const uint32_t where = c->where[i];
    const unsigned pushed = s->sp < c->base ? (unsigned)(c->base - s->sp) / 2 : 0;
    if (c->called[i]) return true;
    for (i80_chain *k = c->chain; k; k = k->up)
        if (k->target == target) {
            /* It is being followed: what it takes is known when that ends. */
            if (pushed < k->room) k->room = pushed;
            c->called[i] = (uint8_t)(1 + (pushed < 16 ? pushed : 16)); /* All it can have taken. */
            /* What it leaves is not: the function itself is followed again where that is a long (i80_summarize), and
             * one above is taken to leave an int, which the functions between must not turn into a long. */
            if (k == c->chain) k->again = true;
            else if (k->depth < c->open) c->open = k->depth;
            if (k == c->chain && k->left) c->called[i] |= CALLED_LONG;
            return true;
        }
    const xdc_i80_image *p = c->program;
    const uint64_t address = (uint64_t)XDC_I80_MEMORY + target;
    i80_summary n;
    if (!p || !p->code || !c->chain || address < p->address || address - p->address >= p->size) return i80_problem(c, "a call that leaves the program", where);
    if (!i80_summarize(p, p, address, true, c->chain, c->chain->budget, &n)) return false;
    if (!n.complete) return i80_problem(c, "a function it calls cannot be followed", where);
    if (n.slots > pushed) return i80_problem(c, "a call takes more arguments than the function pushed", where);
    /* The cells it takes are its own to write. */
    for (unsigned k = 0; k < s->held; k++)
        if (s->cell[k] < s->sp + 2 * (int32_t)n.slots && (s->cell_at[k] >= 0 || s->cell_halves[k] != 3)) return i80_problem(c, "the address of a local is passed to a function", where);
    if (n.bc_changed) c->bc_written = true;
    if (n.open < c->open) c->open = n.open;
    c->called[i] = (uint8_t)((1 + n.slots) | (n.left ? CALLED_LONG : 0));
    return true;
}
static bool long_unit(const xdc_i80_image *p)
{
    if (!p || !p->code || p->address < XDC_I80_MEMORY || p->address - XDC_I80_MEMORY > 0xffff) return false;
    for (size_t i = 0; i + sizeof(aztec_long_bytes) <= p->size; i++)
        if (p->code[i] == aztec_long_bytes[0] && p->code[i + 1] == aztec_long_bytes[1] && long_unit_at(p, (uint32_t)(p->address - XDC_I80_MEMORY + i))) return true;
    return false;
}
/* A call that has no prototype, in the scan of the function itself: the callee is followed for whether it leaves a
 * long, as the scan that makes its prototype does. Only a program that holds the routines for long has such a callee. */
static bool unnamed_call(i80_code *c, size_t i)
{
    const xdc_i80_image *p = c->program;
    const uint64_t address = (uint64_t)XDC_I80_MEMORY + c->insns[i].imm;
    unsigned budget = 4000;
    i80_summary n;
    if (c->called[i]) return true;
    c->called[i] = 1;
    if (!c->unit) c->unit = long_unit(p) ? 1 : 2;
    if (c->unit == 2 || address < p->address || address - p->address >= p->size) return true;
    for (size_t k = 0; k < c->count; k++)
        if (k != i && c->insns[k].op == I_CALL && !c->insns[k].a && c->insns[k].imm == c->insns[i].imm && c->called[k]) {
            c->called[i] = c->called[k];
            return true;
        }
    if (!i80_summarize(p, p, address, true, NULL, &budget, &n)) return false;
    if (n.complete && n.left) c->called[i] |= CALLED_LONG;
    return true;
}
/* The first 16-bit cell of a callee's argument, which is the x86 stack argument reg - 64: a long before it is two cells. */
static unsigned callee_cell(const xdc_x64_callee *callee, unsigned reg)
{
    unsigned cell = reg - 64;
    for (size_t j = 0; j < callee->parameter_count; j++)
        if (callee->parameters[j].reg >= 64 && callee->parameters[j].reg < reg && callee->parameters[j].type.bits > 16) cell++;
    return cell;
}
static bool frame_move(i80_code *c, size_t i, i80_frame *s);
static bool frame_step(i80_code *c, size_t i, i80_frame *s)
{
    const i80_insn *x = c->insns + i;
    if (half_filled(s) && (x->op == I_XCHG || x->op == I_RET)) return i80_problem(c, "a half of HL is read that a routine for long left", c->where[i]);
    if (!frame_move(c, i, s)) return false;
    if (x->op == I_LONG) s->fill = s->result ? 0 : D_HL;
    else if ((x->op == I_MOV || x->op == I_MVI) && (x->a == R_H || x->a == R_L)) s->fill &= (uint8_t)~(1u << x->a);
    else if (x->op == I_ENTER || x->op == I_LHLD || x->op == I_XCHG || x->op == I_DAD || x->op == I_LOAD16 || x->op == I_STORE16 || x->op == I_HELPER || x->op == I_SWITCH ||
             x->op == I_CALL || ((x->op == I_LXI || x->op == I_INX || x->op == I_DCX || x->op == I_POP) && x->a == P_HL))
        s->fill = 0;
    /* What the stack pointer has passed is nobody's. */
    if (s->dead_low < s->sp) s->dead_low = s->sp;
    if (s->dead_low >= s->dead_high) s->dead_low = s->dead_high = 0;
    return true;
}
static bool frame_move(i80_code *c, size_t i, i80_frame *s)
{
    const i80_insn *x = c->insns + i;
    const uint32_t where = c->where[i];
    i80_value *v;
    /* What the instruction reads of the registers and flags, and writes. */
    switch (x->op) {
        case I_ENTER:
            given(c, s, D_DE | D_HL | D_CY);
            /* csave's last DAD adds the size of the locals, negative, to the stack pointer. */
            if (!x->imm) s->defined |= D_NC;
            break;
        case I_MOV:
            if (!taken(c, s, defined_byte(x->b) | (x->a == R_M ? D_HL : 0), where)) return false;
            if (x->a != R_M) given(c, s, 1u << x->a);
            break;
        case I_MVI:
            if (x->a == R_M && !taken(c, s, D_HL, where)) return false;
            if (x->a != R_M) given(c, s, 1u << x->a);
            break;
        case I_LXI: given(c, s, defined_pair[x->a]); break;
        case I_LDA: given(c, s, D_A); break;
        case I_STA:
            if (!taken(c, s, D_A, where)) return false;
            break;
        case I_LHLD: given(c, s, D_HL); break;
        case I_SHLD:
        case I_SPHL:
            if (!taken(c, s, D_HL, where)) return false;
            break;
        case I_XCHG: s->defined = (uint16_t)((s->defined & ~(D_DE | D_HL)) | (s->defined & D_DE) << 2 | (s->defined & D_HL) >> 2); break;
        case I_ALU:
            /* A - A and A ^ A read nothing. */
            if (!(x->b == R_A && (x->a == 2 || x->a == 5)) && !taken(c, s, D_A | defined_byte(x->b), where)) return false;
            given(c, s, D_FLAGS | (x->a == 7 ? 0 : D_A));
            if (x->a >= 4 && x->a <= 6) s->defined |= D_NC;
            break;
        case I_INR:
        case I_DCR:
            if (!taken(c, s, defined_byte(x->a), where)) return false;
            given(c, s, D_Z | D_S | (x->a == R_M ? 0 : 1u << x->a));
            break;
        case I_INX:
        case I_DCX:
            if (!taken(c, s, defined_pair[x->a], where)) return false;
            given(c, s, defined_pair[x->a]);
            break;
        case I_DAD:
            if (!taken(c, s, D_HL | defined_pair[x->a], where)) return false;
            given(c, s, D_CY);
            /* The frame does not go around the end of the memory. */
            if (x->a == P_SP && s->hl.kind == V_CONST && signed16((unsigned)s->hl.at) >= 0) s->defined |= D_NC;
            break;
        case I_JCC:
            if (!taken(c, s, x->a < 2 ? D_Z : x->a < 4 ? D_CY : D_S, where)) return false;
            break;
        case I_PUSH:
            if (!taken(c, s, defined_pair[x->a], where)) return false;
            break;
        case I_POP: given(c, s, defined_pair[x->a]); break;
        case I_LOAD16:
            if (!taken(c, s, D_HL, where)) return false;
            given(c, s, defined_pair[x->a] | (x->a == P_HL ? D_A : 0));
            break;
        case I_STORE16:
            if (!taken(c, s, D_HL | defined_pair[x->a], where)) return false;
            break;
        case I_HELPER:
            if (!taken(c, s, D_HL | (x->a < H_CM ? D_DE : 0), where)) return false;
            given(c, s, D_DE | D_HL | D_A | D_FLAGS);
            break;
        case I_SWITCH:
            if (!taken(c, s, D_HL, where)) return false;
            given(c, s, D_DE | D_HL | D_A | D_FLAGS);
            break;
        case I_LONG: {
            const unsigned k = x->a;
            const bool two = (k >= H_LAD && k <= H_LXR) || (k >= H_LLS && k <= H_LUG); /* Of the primary (left) and the secondary. */
            c->longs = true;
            if ((k == H_LLDS || k == H_LLDP || k == H_LST || k == H_UTOX || k == H_ITOX) && !taken(c, s, D_HL, where)) return false;
            if ((two || k == H_LST || k == H_LPSH || k == H_LNG || k == H_LTST || k == H_LCM || k == H_XTOI) && !accumulated(c, s, D_LP | (two ? D_LS : 0), where)) return false;
            /* The library's .lur has lost its instruction that clears the carry: the bits it shifts in are the carry it is called with. */
            if (k == H_LUR && !(s->defined & D_NC)) return i80_problem(c, "an unsigned shift of a long that fills with a carry not known to be clear", where);
            if (k == H_LSWAP) s->defined = (uint16_t)((s->defined & ~(D_LP | D_LS)) | (s->defined & D_LP ? D_LS : 0) | (s->defined & D_LS ? D_LP : 0));
            /* What a routine leaves in HL, DE and A is its own; the loads, the stores and the pushes change no flag,
             * and DAD in .llip and .llis has no carry, the program not going around the end of the memory. */
            given(c, s, D_DE | D_HL | D_A | (k == H_LLIS || k == H_LLDS || k == H_LPOP ? D_LS : k == H_LLIP || k == H_LLDP || k == H_UTOX || k == H_ITOX ? D_LP : 0));
            if (k == H_LLIS || k == H_LLIP) given(c, s, D_CY), s->defined |= D_NC;
            else if (k >= H_LNG && k != H_UTOX && k != H_XTOI) given(c, s, D_FLAGS);
            if (k == H_ITOX) s->defined |= D_NC;
            /* A division makes a negative divisor positive where it is, and all four are left as calls. */
            if (k >= H_LDV && k <= H_LUM) s->defined &= (uint16_t)~D_LS;
            break;
        }
        case I_CALL: {
            unsigned slots = 0;
            bool left = false, named = false;
            if (x->a) {
                if (!taken(c, s, D_HL, where) || !number(c, &s->hl, where)) return false;
                slots = x->b;
                if (slots >= 16 || s->sp + 2 * (int32_t)slots > c->base)
                    return i80_problem(c, "the PCHL call does not have a supported argument area", where);
            } else if (c->callee) {
                if (!nested_call(c, i, s)) return false;
                slots = (c->called[i] & ~CALLED_LONG) - 1u;
                left = (c->called[i] & CALLED_LONG) != 0;
            }
            for (size_t k = 0; !x->a && !c->callee && k < c->callee_count; k++)
                if (c->callees[k].address == (uint64_t)XDC_I80_MEMORY + x->imm) {
                    for (size_t j = 0; j < c->callees[k].parameter_count; j++) {
                        const xdc_x64_parameter *q = c->callees[k].parameters + j;
                        if (q->reg >= 64 && q->reg < 80 && callee_cell(c->callees + k, q->reg) + (q->type.bits > 16 ? 2 : 1) > slots)
                            slots = callee_cell(c->callees + k, q->reg) + (q->type.bits > 16 ? 2 : 1);
                    }
                    left = c->callees[k].return_type.bits > 16;
                    named = true;
                }
            if (!x->a && !c->callee && !named) {
                if (!unnamed_call(c, i)) return false;
                left = (c->called[i] & CALLED_LONG) != 0;
            }
            for (unsigned k = 0; !c->callee && k < s->held; k++)
                if (s->cell[k] < s->sp + 2 * (int32_t)slots) return escape(c, "the address of a local is passed to a function", where);
            if (slots) {
                const int32_t end = s->sp + 2 * (int32_t)slots;
                if (s->dead_low < s->dead_high && s->sp < s->dead_high && end > s->dead_low)
                    return i80_problem(c, "a cell that went to a callee as its argument is used after the call", where);
                if (s->dead_low >= s->dead_high) s->dead_low = s->sp, s->dead_high = end;
                else {
                    if (s->sp < s->dead_low) s->dead_low = s->sp;
                    if (end > s->dead_high) s->dead_high = end;
                }
            }
            given(c, s, D_DE | D_HL | D_A | D_FLAGS);
            /* The accumulators are the callee's to use: the primary holds what a callee that returns a long left. */
            s->defined = (uint16_t)((s->defined & ~(D_LP | D_LS)) | (left ? D_LP : 0));
            if (left) c->longs = true;
            break;
        }
        default: break;
    }
    switch (x->op) {
        case I_NOP:
        case I_JMP:
        case I_JCC: return true;
        case I_ENTER:
            s->sp = signed16(x->imm) - 6;
            if (signed16(x->imm) > 0) return i80_problem(c, "a frame of negative size", where);
            s->hl.kind = s->de.kind = V_ANY;
            return true;
        case I_MOV: return byte_read(c, s, x->b, where) && byte_write(c, s, x->a, where);
        case I_MVI: return byte_write(c, s, x->a, where);
        case I_LXI:
            if (x->a == P_SP) return i80_problem(c, "the stack pointer set to a number", where);
            if ((v = pair_value(s, x->a)) != NULL) *v = (i80_value){V_CONST, 0, x->imm};
            if (x->a == P_HL) s->result = true;
            return true;
        case I_LDA:
        case I_STA: return true;
        case I_LHLD:
            s->hl.kind = V_ANY;
            s->result = true;
            return true;
        case I_SHLD: return number(c, &s->hl, where);
        case I_XCHG: {
            const i80_value t = s->hl;
            s->hl = s->de;
            s->de = t;
            s->result = true;
            return true;
        }
        case I_ALU: return x->b == R_IMM || byte_read(c, s, x->b, where);
        case I_INR:
        case I_DCR: return byte_read(c, s, x->a, where) && byte_write(c, s, x->a, where);
        case I_INX:
        case I_DCX:
            if (x->a == P_SP) {
                s->sp += x->op == I_INX ? 1 : -1;
                forget_below(s);
            } else if ((v = pair_value(s, x->a)) != NULL) {
                if (v->kind == V_MIXED || (v->kind == V_FRAME && !whole(v))) return escape(c, "a frame address used as a number", where);
                moved(v, x->op == I_INX ? 1 : -1);
            }
            if (x->a == P_HL) s->result = true;
            return true;
        case I_DAD:
            s->result = true;
            if (x->a == P_SP) {
                if (s->hl.kind != V_CONST) return i80_problem(c, "the stack pointer added to a value that is not constant", where);
                s->hl = (i80_value){V_FRAME, 3, s->sp + signed16((unsigned)s->hl.at)};
                return true;
            }
            if (!number(c, &s->hl, where)) return false;
            if (x->a == P_DE && !number(c, &s->de, where)) return false;
            if (x->a == P_HL && s->hl.kind == V_CONST) s->hl.at = (s->hl.at * 2) & 0xffff;
            else if (x->a == P_DE && s->hl.kind == V_CONST && s->de.kind == V_CONST) s->hl.at = (s->hl.at + s->de.at) & 0xffff;
            else if (named(c, &s->hl) && x->a == P_DE && s->de.kind == V_CONST) moved(&s->hl, signed16((unsigned)s->de.at));
            else s->hl.kind = V_ANY;
            return true;
        case I_PUSH:
            s->sp -= 2;
            if ((v = pair_value(s, x->a)) != NULL && (v->kind == V_FRAME || v->kind == V_MIXED)) {
                if (v->kind == V_MIXED) return escape(c, "a frame address used as a number", where);
                if (named(c, v)) return true; /* The cell has the number. */
                if (s->held == 6) return i80_problem(c, "too many frame addresses on the stack", where);
                s->cell_halves[s->held] = v->halves;
                s->cell[s->held] = s->sp;
                s->cell_at[s->held++] = v->at;
            }
            return true;
        case I_POP: {
            bool held = false;
            int32_t at = 0;
            uint8_t halves = 0;
            if (s->sp + 2 > c->base) return i80_problem(c, "a pop of what the function did not push", where);
            for (unsigned k = 0; k < s->held; k++)
                if (s->cell[k] == s->sp) held = true, at = s->cell_at[k], halves = s->cell_halves[k];
            s->sp += 2;
            forget_below(s);
            if ((v = pair_value(s, x->a)) != NULL) *v = held ? (i80_value){V_FRAME, halves, at} : (i80_value){V_ANY, 0, 0};
            else if (held) return i80_problem(c, "a frame address used as a number", where);
            if (x->a == P_HL) s->result = true;
            return true;
        }
        case I_SPHL:
            if (!whole(&s->hl)) return i80_problem(c, "the stack pointer set to a value that is not the frame's", where);
            if (s->hl.at > c->base) return i80_problem(c, "a pop of what the function did not push", where);
            s->sp = s->hl.at;
            forget_below(s);
            return true;
        case I_LOAD16:
            if (!through_hl(c, s, 2, where)) return false;
            if (x->a == P_HL) s->hl.kind = V_ANY, s->result = true;
            else {
                moved(&s->hl, 1);
                if (x->a == P_DE) s->de.kind = V_ANY;
            }
            return true;
        case I_STORE16:
            if (!through_hl(c, s, 2, where) || (x->a == P_DE && !number(c, &s->de, where))) return false;
            moved(&s->hl, 1);
            return true;
        case I_HELPER:
            if (!number(c, &s->hl, where) || (x->a < H_CM && !number(c, &s->de, where))) return false;
            s->hl.kind = s->de.kind = V_ANY;
            s->result = true;
            return true;
        case I_SWITCH:
            if (!number(c, &s->hl, where)) return false;
            s->hl.kind = s->de.kind = V_ANY;
            return true;
        case I_LONG:
            if ((x->a == H_LLDS || x->a == H_LLDP || x->a == H_LST) && !through_hl(c, s, 4, where)) return false;
            if ((x->a == H_UTOX || x->a == H_ITOX) && !number(c, &s->hl, where)) return false;
            if (x->a == H_LPSH) s->sp -= 4;
            if (x->a == H_LPOP) {
                if (s->sp + 4 > c->base) return i80_problem(c, "a pop of what the function did not push", where);
                for (unsigned k = 0; k < s->held; k++)
                    if (s->cell[k] < s->sp + 4) return i80_problem(c, "a frame address used as a number", where);
                if (s->dead_low < s->dead_high && s->sp < s->dead_high && s->sp + 4 > s->dead_low)
                    return i80_problem(c, "a cell that went to a callee as its argument is used after the call", where);
                s->sp += 4;
            }
            s->hl.kind = s->de.kind = V_ANY;
            /* A comparison leaves 1 or 0 in HL and .xtoi the low half; the others an address or a part of a long. */
            s->result = x->a == H_LTST || (x->a >= H_LEQ && x->a <= H_LUG) || x->a == H_XTOI;
            return true;
        case I_CALL:
            /* Which cells it takes, the lifter knows from its prototype. */
            s->hl.kind = s->de.kind = V_ANY;
            s->result = !(s->defined & D_LP);
            return true;
        case I_RET:
            if (s->sp != c->base) return i80_problem(c, "a return with the function's own pushes on the stack", where);
            if (whole(&s->hl)) s->result = false; /* An address in the frame that ends here: no value of C. */
            else if (!number(c, &s->hl, where)) return false;
            if (c->returns && c->valued != s->result) c->part = true;
            c->returned_frame = c->returned_frame || whole(&s->hl);
            c->valued = s->result;
            c->returns = true;
            c->result = c->result && s->result;
            /* No int in HL, and a long in the primary: the function's result where every return has it. */
            c->left = c->left && !s->result && (s->defined & D_LP);
            c->some_left = c->some_left || (!s->result && (s->defined & D_LP));
            return true;
        default: return i80_problem(c, "an instruction this decompiler does not describe", where);
    }
}
static void value_merge(const i80_code *c, i80_value *to, const i80_value *from, bool *changed)
{
    const i80_value any = {V_ANY, 0, 0};
    const bool same = to->kind == from->kind && to->at == from->at && to->halves == from->halves;
    if (!same && named(c, to)) *to = any, *changed = true;
    if (!same && named(c, from)) from = &any;
    if (to->kind == from->kind && (to->kind == V_ANY || to->kind == V_MIXED || (to->at == from->at && to->halves == from->halves))) return;
    const uint8_t kind = to->kind == V_FRAME || from->kind == V_FRAME || to->kind == V_MIXED || from->kind == V_MIXED ? V_MIXED : V_ANY;
    if (to->kind != kind) *changed = true;
    to->kind = kind;
}
static bool frame_merge(i80_code *c, size_t to, const i80_frame *s, bool *changed)
{
    i80_frame *t = c->frames + to;
    if (!t->reached) {
        *t = *s;
        t->reached = true;
        *changed = true;
        return true;
    }
    if (t->sp != s->sp || t->held != s->held) return i80_problem(c, "the stack depth differs between two paths", c->where[to]);
    for (unsigned k = 0; k < t->held; k++)
        if (t->cell[k] != s->cell[k] || t->cell_at[k] != s->cell_at[k] || t->cell_halves[k] != s->cell_halves[k]) return i80_problem(c, "the stack depth differs between two paths", c->where[to]);
    if (t->fill != s->fill) {
        if (half_filled(t) || half_filled(s)) return i80_problem(c, "a half of HL is what a routine for long left on one path only", c->where[to]);
        if (!t->fill) t->fill = D_HL, *changed = true;
    }
    value_merge(c, &t->hl, &s->hl, changed);
    value_merge(c, &t->de, &s->de, changed);
    if (t->defined & ~s->defined) t->defined &= s->defined, *changed = true;
    if (s->dead_low < s->dead_high && (t->dead_low >= t->dead_high || s->dead_low < t->dead_low || s->dead_high > t->dead_high)) {
        if (t->dead_low >= t->dead_high) t->dead_low = s->dead_low, t->dead_high = s->dead_high;
        if (s->dead_low < t->dead_low) t->dead_low = s->dead_low;
        if (s->dead_high > t->dead_high) t->dead_high = s->dead_high;
        *changed = true;
    }
    if (t->result && !s->result) t->result = false, *changed = true;
    return true;
}
static bool i80_frames(i80_code *c)
{
    c->entered = c->count && c->insns[0].op == I_ENTER;
    c->base = c->entered ? signed16(c->insns[0].imm) - 6 : 0;
    c->result = true;
    memset(c->frames, 0, c->count * sizeof(*c->frames));
    c->frames[0].reached = true;
    for (bool changed = true; changed;) {
        changed = false;
        c->returns = c->valued = c->part = c->returned_frame = c->some_left = false;
        c->result = c->left = true;
        for (size_t i = 0; i < c->count; i++) {
            if (!c->frames[i].reached) continue;
            i80_frame s = c->frames[i];
            const i80_insn *x = c->insns + i;
            const unsigned next = c->where[i] - XDC_I80_MEMORY + x->length;
            if (!frame_step(c, i, &s)) return false;
            if (x->op == I_RET) continue;
            if (x->op == I_SWITCH) {
                for (unsigned k = 0; k <= x->imm; k++)
                    if (!frame_merge(c, i80_index(c, switch_target(c, i, k)), &s, &changed)) return false;
                continue;
            }
            if ((x->op == I_JMP || x->op == I_JCC) && !frame_merge(c, i80_index(c, x->imm), &s, &changed)) return false;
            if (x->op != I_JMP && !frame_merge(c, i80_index(c, next), &s, &changed)) return false;
        }
    }
    if (!c->returns) c->result = c->left = false;
    if (c->part && c->returned_frame) return i80_problem(c, "a frame address used as a number", c->address);
    if ((c->wide | c->wide << 1) & c->narrow || c->wide & c->wide << 1) return i80_problem(c, "an argument used as a long and as an int", c->address);
    return true;
}
static bool i80_try(i80_code *c, const xdc_i80_image *program, const uint8_t *code, const uint8_t *valid, size_t size, uint64_t address, size_t limit, i80_chain *chain,
                    const xdc_x64_callee *callees, size_t callee_count, bool memory)
{
    memset(c, 0, sizeof(*c));
    c->memory = memory;
    c->callees = callees;
    c->callee_count = callee_count;
    c->callee = chain != NULL;
    c->chain = chain;
    c->code = code;
    c->valid = valid;
    c->size = size;
    c->program = program;
    c->open = UINT_MAX;
    if (address > UINT32_MAX) return i80_problem(c, "address outside the program's 64 KB", 0);
    c->address = (uint32_t)address;
    return i80_walk(c, limit) && i80_frames(c);
}
static bool i80_open(i80_code *c, const xdc_i80_image *program, const uint8_t *code, const uint8_t *valid, size_t size, uint64_t address, size_t limit, i80_chain *chain,
                     const xdc_x64_callee *callees, size_t callee_count, bool memory)
{
    /* A callee is followed for its contract alone: what it does with its locals' addresses is its own. */
    if (i80_try(c, program, code, valid, size, address, limit, chain, callees, callee_count, memory || chain)) return true;
    if (memory || chain || !c->escapes) return false;
    i80_free(c);
    return i80_try(c, program, code, valid, size, address, limit, chain, callees, callee_count, true);
}
/* HL, A, DE, BC where EAX, ECX, EDX, EBX are: BC, which a function restores,
 * where the x86 register is that a function restores. */
enum { VAR_HL = 0, VAR_A = 1, VAR_DE = 2, VAR_BC = 3, VAR_LP = 6, VAR_LS = 7 };
/* The long accumulators, which the library holds in its memory (lnprm, lnsec) and only its routines read and write,
 * are two more registers. Any function may change them, and they hold nothing at the entry: the lifter says so
 * itself, in a function that works on long. */
const char *const xdc_i80_register_names[16] = {"HL", "A", "DE", "BC", "SP", "R5", "LNPRM", "LNSEC", "R8", "R9", "R10", "R11", "R12", "R13", "R14", "R15"};
uint32_t xdc_i80_volatile(void)
{
    return UINT32_C(0x07);
}
uint32_t xdc_i80_preserved(void)
{
    return UINT32_C(0xffef) & ~(xdc_i80_volatile() | 1u << VAR_LP | 1u << VAR_LS);
}
bool xdc_i80_callee_scan(const xdc_i80_image *program, const xdc_i80_image *body, uint64_t target, bool callee, xdc_x86_callee_contract *contract, unsigned *how, const char **why)
{
    *why = NULL;
    memset(contract, 0, sizeof(*contract));
    *how = 0;
    if (target < body->address || target - body->address >= body->size) return true;
    if (target >= XDC_I80_MEMORY && target - XDC_I80_MEMORY <= 0xffff) {
        const unsigned routine = routine_at(program, (uint32_t)(target - XDC_I80_MEMORY));
        if ((routine >= H_DV && routine <= H_UM) || (routine >= H_LDV && routine <= H_LUM)) {
            contract->complete = contract->returns = contract->stack_pop_known = true;
            contract->stack_slots = 2;
            contract->stack_bits[0] = contract->stack_bits[1] = routine >= H_LDV ? 32 : 16;
            contract->integer_slots = 3;
            contract->result_bits = 32;
            contract->gpr_written = xdc_i80_volatile();
            *how = XDC_I80_CALLEE_REGISTERS | (routine >= H_LDV ? XDC_I80_CALLEE_LONG : 0);
            return true;
        }
    }
    unsigned budget = 4000;
    i80_summary n;
    if (!i80_summarize(program, body, target, callee, NULL, &budget, &n)) return false;
    contract->complete = n.complete;
    contract->path_lost = !n.complete;
    *why = n.problem;
    if (n.complete) {
        /* The x86 arguments: a long, two cells here, is one of them. */
        unsigned slots = 0;
        for (unsigned cell = 0; cell < n.slots; cell++, slots++) {
            const bool wide = cell < 31 && (n.wide >> cell & 1);
            if (slots < 16) contract->stack_bits[slots] = wide ? 32 : 16;
            if (wide) cell++;
        }
        contract->stack_slots = slots;
        contract->integer_slots = slots >= 32 ? UINT32_MAX : (1u << slots) - 1;
        contract->returns = n.returns;
        contract->result_bits = n.returns && (n.result || n.left) ? 32 : 0;
        if (n.returns && n.left) *how |= XDC_I80_CALLEE_LONG;
        contract->stack_pop_known = true;
        /* BC is kept by a function that never writes it, or goes through
         * csave and cret. */
        contract->gpr_written = xdc_i80_volatile() | (callee && n.bc_changed ? 1u << VAR_BC : 0);
        if (n.entered) *how |= XDC_I80_CALLEE_CRET;
    }
    return true;
}
/* What the body at target takes and leaves. False only when memory ran out. */
static bool i80_summarize(const xdc_i80_image *program, const xdc_i80_image *body, uint64_t target, bool callee, i80_chain *up, unsigned *budget, i80_summary *out)
{
    i80_code c;
    i80_chain link = {up, (unsigned)(target - XDC_I80_MEMORY) & 0xffff, UINT32_MAX, up ? up->depth + 1 : 0, budget};
    memset(out, 0, sizeof(*out));
    out->open = UINT_MAX;
    if (link.depth > 12 || !*budget) {
        out->problem = "its calls go too deep to follow";
        return true;
    }
    --*budget;
    const size_t offset = (size_t)(target - body->address);
    bool ok = i80_open(&c, program, body->code + offset, body->valid ? body->valid + offset : NULL, body->size - offset, target, 100000, callee ? &link : NULL, NULL, 0, false);
    if (!ok && !c.problem) {
        i80_free(&c);
        return false;
    }
    if (link.again && !(ok && c.result)) {
        /* It calls itself, and such a call was taken to leave an int in HL. That did not give every return one: once
         * more with a long in the primary, which stands where every return then has one and the body works on long. */
        i80_code again;
        link.left = true;
        const bool opened = i80_open(&again, program, body->code + offset, body->valid ? body->valid + offset : NULL, body->size - offset, target, 100000, &link, NULL, 0, false);
        if (opened && again.left && again.longs) {
            i80_free(&c);
            c = again;
            ok = true;
        } else {
            const bool memory = !opened && !again.problem;
            i80_free(&again);
            if (memory) {
                i80_free(&c);
                return false;
            }
        }
    }
    /* Functions that call each other: one above was taken to leave an int where this one, or one between, called it.
     * Where this one leaves a long on some return, that may not be so. */
    if (ok && c.open <= link.depth && c.some_left) ok = i80_problem(&c, "functions that call each other leave a long", c.address);
    /* A call of it from inside itself was taken to push what it takes. */
    out->complete = ok && c.slots <= link.room;
    out->problem = ok ? out->complete ? NULL : "it calls itself with fewer cells than it takes" : c.problem;
    out->slots = c.slots;
    out->wide = c.wide;
    out->left = c.left;
    out->open = c.open < link.depth ? c.open : UINT_MAX;
    out->returns = c.returns;
    out->result = c.result;
    out->entered = c.entered;
    out->bc_changed = !c.entered && c.bc_written;
    i80_free(&c);
    return true;
}
static uint32_t call_target(const i80_code *c, size_t i)
{
    return c->insns[i].a ? XDC_I80_INDIRECT + (c->where[i] - XDC_I80_MEMORY) : XDC_I80_MEMORY + c->insns[i].imm;
}
bool xdc_i80_call_targets(const xdc_i80_image *program, const xdc_i80_image *f, xdc_i80_call *targets, size_t capacity, size_t *count, const char **problem)
{
    i80_code c;
    memset(&c, 0, sizeof(c));
    c.code = f->code;
    c.valid = f->valid;
    c.size = f->size;
    c.program = program;
    c.address = (uint32_t)f->address;
    *count = 0;
    *problem = NULL;
    /* What cannot be followed is the lifter's to report, at its instruction. */
    if (f->address > UINT32_MAX || (!i80_walk(&c, 100000) && !c.problem)) {
        i80_free(&c);
        *problem = "instruction allocation";
        return false;
    }
    for (size_t i = 0; i < c.count && c.insns; i++) {
        const i80_insn *x = c.insns + i;
        uint64_t target;
        bool known = false;
        if (x->op == I_CALL) target = call_target(&c, i);
        else if ((x->op == I_HELPER && x->a >= H_DV && x->a <= H_UM) || (x->op == I_LONG && x->a >= H_LDV && x->a <= H_LUM))
            target = (uint64_t)XDC_I80_MEMORY + word_at(c.code + (c.where[i] - c.address) + 1);
        else continue;
        for (size_t k = 0; k < *count; k++) known = known || targets[k].address == target;
        if (known) continue;
        if (*count == capacity) {
            i80_free(&c);
            *problem = "call target count exceeds the limit";
            return false;
        }
        targets[(*count)++] = (xdc_i80_call){target, x->op == I_CALL ? x->b : 0};
    }
    i80_free(&c);
    return true;
}

/* ---- lifting -------------------------------------------------------------- */
typedef struct i80_lifter {
    const xdc_i80_input *input;
    xdc_ir_graph *g;
    xxdecompiler_result *result;
    i80_code c;
    uint32_t *blocks;
    size_t current;
    uint32_t sequence;
    xdc_ir_id stack; /* The incoming stack pointer. */
    xdc_ir_id bc;    /* BC as csave saved it. */
} i80_lifter;
static xdc_ir_type i_type(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static xdc_ir_type i_memory(void)
{
    return (xdc_ir_type){0, XDC_IR_MEMORY, false, 0, false};
}
static bool i_error(i80_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint32_t address)
{
    xdc_fail(l->result, status, address - (uint32_t)l->input->base.address, "8080: %s", message);
    if (l->result) {
        xxdecompiler_diagnostic_detail *detail = &l->result->detail;
        snprintf(detail->phase, sizeof(detail->phase), "i8080-lifting");
        snprintf(detail->category, sizeof(detail->category), "%s", category);
        if (address >= l->input->base.address && (uint64_t)address - l->input->base.address < l->input->base.code_size) {
            detail->has_instruction = true;
            detail->instruction_address = address;
        }
    }
    return false;
}
static xdc_ir_origin i_origin(i80_lifter *l, unsigned operand)
{
    return (xdc_ir_origin){l->current < l->c.count ? l->c.where[l->current] : l->input->base.address, l->sequence++, (uint16_t)operand};
}
static xdc_ir_id mk(i80_lifter *l, xdc_ir_op op, unsigned bits, const xdc_ir_id *in, size_t count, uint64_t immediate)
{
    return xdc_ir_make(l->g, op, i_type(bits), in, count, immediate, i_origin(l, 0));
}
static xdc_ir_id cst(i80_lifter *l, unsigned bits, uint64_t value)
{
    return xdc_ir_constant(l->g, bits, value & ((UINT64_C(1) << bits) - 1));
}
static xdc_ir_id bin(i80_lifter *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id in[] = {a, b};
    return a == XDC_IR_NONE || b == XDC_IR_NONE ? XDC_IR_NONE : mk(l, op, bits, in, 2, 0);
}
static xdc_ir_id resize(i80_lifter *l, xdc_ir_id value, unsigned from, unsigned to)
{
    return from == to || value == XDC_IR_NONE ? value : mk(l, from > to ? XDC_IR_TRUNC : XDC_IR_ZEXT, to, &value, 1, 0);
}
static xdc_ir_id undefined(i80_lifter *l, unsigned bits, unsigned operand)
{
    return xdc_ir_make(l->g, XDC_IR_UNDEFINED, i_type(bits), NULL, 0, 0, i_origin(l, operand));
}
static const unsigned char pair_variable[3] = {VAR_BC, VAR_DE, VAR_HL};
static xdc_ir_id pair_read(i80_lifter *l, unsigned pair)
{
    return resize(l, xdc_ir_read(l->g, pair_variable[pair]), 32, 16);
}
static bool pair_write(i80_lifter *l, unsigned pair, xdc_ir_id value)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->g, pair_variable[pair], resize(l, value, 16, 32));
}
static bool a_write(i80_lifter *l, xdc_ir_id value)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->g, VAR_A, resize(l, value, 8, 32));
}
static xdc_ir_id at_stack(i80_lifter *l, int32_t at)
{
    return at ? bin(l, XDC_IR_ADD, 32, l->stack, cst(l, 32, (uint32_t)at)) : l->stack;
}
/* The pair is a frame address after the instruction: its variable has the number, where it is one. */
static bool address_write(i80_lifter *l, unsigned pair, int32_t at)
{
    return pair_write(l, pair, l->c.memory && at < 0 ? resize(l, at_stack(l, at), 32, 16) : cst(l, 16, 0));
}
/* Where HL points, for an access of that many bytes, in the state before the
 * instruction (by: bytes HL has moved within it). */
static xdc_ir_id hl_address(i80_lifter *l, unsigned bytes, int32_t by)
{
    const i80_frame *s = l->c.frames + l->current;
    if (s->hl.kind == V_FRAME) {
        int32_t x86;
        unsigned slot;
        if (!frame_cell(s->hl.at + by, bytes, &x86, &slot)) return XDC_IR_NONE;
        /* A long argument is one x86 argument: those after it are a cell nearer. */
        for (int32_t k = 0; k < 32 && k < (s->hl.at + by - 2) / 2; k++)
            if (l->c.wide >> k & 1) x86 -= 4;
        return at_stack(l, x86);
    }
    if (s->hl.kind == V_CONST) return cst(l, 32, XDC_I80_MEMORY + (((uint32_t)s->hl.at + (uint32_t)by) & 0xffff));
    xdc_ir_id at = pair_read(l, P_HL);
    if (by) at = bin(l, XDC_IR_ADD, 16, at, cst(l, 16, (uint32_t)by));
    return bin(l, XDC_IR_ADD, 32, cst(l, 32, XDC_I80_MEMORY), resize(l, at, 16, 32));
}
static xdc_ir_id stack_address(i80_lifter *l, int32_t at)
{
    return at_stack(l, at);
}
static xdc_ir_id load(i80_lifter *l, xdc_ir_id address, unsigned bits)
{
    xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_X64_MEMORY), address};
    if (address == XDC_IR_NONE) return XDC_IR_NONE;
    const xdc_ir_id id = mk(l, XDC_IR_LOAD, bits, in, 2, 0);
    if (id != XDC_IR_NONE) l->g->nodes[id].effects = XDC_IR_EFFECT_READ;
    return id;
}
static bool store(i80_lifter *l, xdc_ir_id address, xdc_ir_id value)
{
    xdc_ir_id in[] = {xdc_ir_read(l->g, XDC_X64_MEMORY), address, value};
    if (address == XDC_IR_NONE || value == XDC_IR_NONE) return false;
    const xdc_ir_id id = xdc_ir_make(l->g, XDC_IR_STORE, i_memory(), in, 3, 0, i_origin(l, 0));
    if (id == XDC_IR_NONE) return false;
    l->g->nodes[id].effects = XDC_IR_EFFECT_WRITE;
    return xdc_ir_write(l->g, XDC_X64_MEMORY, id);
}
static xdc_ir_id byte_get(i80_lifter *l, unsigned reg)
{
    if (reg == R_A) return resize(l, xdc_ir_read(l->g, VAR_A), 32, 8);
    if (reg == R_M) return load(l, hl_address(l, 1, 0), 8);
    const xdc_ir_id pair = pair_read(l, reg / 2);
    return reg & 1 ? resize(l, pair, 16, 8) : resize(l, bin(l, XDC_IR_LSHR, 16, pair, cst(l, 8, 8)), 16, 8);
}
static bool byte_put(i80_lifter *l, unsigned reg, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    if (reg == R_A) return a_write(l, value);
    if (reg == R_M) return store(l, hl_address(l, 1, 0), value);
    /* The other half holds what a routine for long left, which nothing reads (taken): the pair is made without it. */
    const bool fresh = (reg == R_H || reg == R_L) && (l->c.frames[l->current].fill & (reg == R_H ? 1u << R_L : 1u << R_H));
    const xdc_ir_id pair = fresh ? cst(l, 16, 0) : pair_read(l, reg / 2);
    if (reg & 1) {
        xdc_ir_id in[] = {pair, value};
        return pair_write(l, reg / 2, mk(l, XDC_IR_INSERT, 16, in, 2, 0));
    }
    xdc_ir_id in[] = {pair, value};
    return pair_write(l, reg / 2, mk(l, XDC_IR_BYTE_JOIN, 16, in, 2, 0));
}
static bool flags_result(i80_lifter *l, xdc_ir_id value, unsigned bits)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, value, cst(l, bits, 0))) &&
           xdc_ir_write(l->g, XDC_X64_SF, mk(l, XDC_IR_EXTRACT, 1, &value, 1, bits - 1));
}
static bool flags_unknown(i80_lifter *l)
{
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
        if (!xdc_ir_write(l->g, i, undefined(l, 1, i))) return false;
    return true;
}
static xdc_ir_id condition(i80_lifter *l, unsigned cc)
{
    const xdc_ir_id flag = xdc_ir_read(l->g, cc < 2 ? XDC_X64_ZF : cc < 4 ? XDC_X64_CF : XDC_X64_SF);
    /* NZ, NC and P are the flag clear. */
    return cc & 1 ? flag : bin(l, XDC_IR_XOR, 1, flag, xdc_ir_constant(l->g, 1, 1));
}
static uint32_t block_at(i80_lifter *l, unsigned target)
{
    const size_t i = i80_index(&l->c, target);
    return i == SIZE_MAX ? XDC_IR_NONE : l->blocks[i];
}
/* HL takes a 16-bit result of the library: Z says whether it is 0, and
 * nothing else the routine leaves is stated. */
static bool routine_result(i80_lifter *l, xdc_ir_id value)
{
    return value != XDC_IR_NONE && flags_unknown(l) && xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, value, cst(l, 16, 0))) && pair_write(l, P_HL, value) &&
           xdc_ir_write(l->g, VAR_DE, undefined(l, 32, VAR_DE)) && xdc_ir_write(l->g, VAR_A, undefined(l, 32, VAR_A));
}
static bool lift_call(i80_lifter *l, uint32_t target)
{
    const xdc_x64_callee *callee = NULL;
    const uint32_t where = l->c.where[l->current];
    const i80_frame *s = l->c.frames + l->current;
    for (size_t i = 0; i < l->input->base.callee_count; i++)
        if (l->input->base.callees[i].address == target) callee = l->input->base.callees + i;
    if (!callee) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "explicit callee prototype", where);
    const bool registers = (callee->runtime_helper & XDC_I80_CALLEE_REGISTERS) != 0;
    const bool indirect = target >= XDC_I80_INDIRECT;
    xdc_ir_id inputs[32], memory = xdc_ir_read(l->g, XDC_X64_MEMORY);
    size_t count = 1;
    inputs[0] = memory;
    if (registers && callee->parameter_count != 2) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a support routine takes DE and HL", where);
    for (size_t i = 0; i < callee->parameter_count; i++) {
        const xdc_x64_parameter *p = callee->parameters + i;
        /* A long is two cells, or an accumulator of a support routine. */
        const unsigned bits = p->type.bits > 16 ? 32 : 16;
        if (p->reg < 64 || p->reg >= 80 || p->type.kind == XDC_IR_FLOAT || !p->type.bits || p->type.bits > (indirect ? 16 : 32) || count == 32)
            return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "an 8080 argument is a 16-bit cell of the stack", where);
        xdc_ir_id value;
        if (indirect && p->reg == 64) value = pair_read(l, P_HL);
        else if (registers && bits == 32) value = xdc_ir_read(l->g, p->reg == 64 ? VAR_LP : VAR_LS);
        else if (registers) value = pair_read(l, p->reg == 64 ? P_DE : P_HL);
        else {
            const int32_t at = s->sp + 2 * (int32_t)(callee_cell(callee, p->reg) - indirect);
            if (at + (int32_t)bits / 8 > l->c.base) return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", "a call takes more arguments than the function pushed", where);
            for (unsigned k = 0; k < s->held; k++)
                if (s->cell[k] >= at && s->cell[k] < at + (int32_t)bits / 8) return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", "the address of a local is passed to a function", where);
            value = load(l, stack_address(l, at), bits);
        }
        value = resize(l, value, bits, p->type.bits);
        if (value == XDC_IR_NONE) return false;
        inputs[count++] = xdc_ir_make(l->g, XDC_IR_COPY, p->type, &value, 1, 0, i_origin(l, (unsigned)i));
    }
    xdc_ir_type type = callee->return_type;
    if (type.kind == XDC_IR_FLOAT || type.bits > 32) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "an 8080 result is HL", where);
    if (!type.bits) type = i_memory();
    const xdc_ir_id call = xdc_ir_make(l->g, XDC_IR_CALL, type, inputs, count, target, i_origin(l, 0));
    if (call == XDC_IR_NONE) return false;
    l->g->nodes[call].effects = callee->memory_effects;
    l->g->nodes[call].does_not_return = callee->does_not_return;
    if (callee->name && !xdc_ir_name(l->g, call, callee->name)) return false;
    if (callee->memory_effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        xdc_ir_id deps[] = {memory, call};
        if (!xdc_ir_write(l->g, XDC_X64_MEMORY, xdc_ir_make(l->g, XDC_IR_MEMORY_CLOBBER, i_memory(), deps, 2, 0, i_origin(l, 0)))) return false;
    }
    if (!flags_unknown(l) || !xdc_ir_write(l->g, VAR_DE, undefined(l, 32, VAR_DE)) || !xdc_ir_write(l->g, VAR_A, undefined(l, 32, VAR_A))) return false;
    /* A callee that writes BC and does not go through csave and cret. */
    if ((callee->clobbered_registers >> VAR_BC & 1) && !xdc_ir_write(l->g, VAR_BC, undefined(l, 32, VAR_BC))) return false;
    /* The accumulators are any callee's to use: the primary has the result of one that returns a long. */
    if (l->c.longs && !xdc_ir_write(l->g, VAR_LS, undefined(l, 32, VAR_LS))) return false;
    if (l->c.longs && !(type.kind != XDC_IR_MEMORY && type.bits > 16) && !xdc_ir_write(l->g, VAR_LP, undefined(l, 32, VAR_LP))) return false;
    if (type.kind == XDC_IR_MEMORY) {
        if (!xdc_ir_write(l->g, VAR_HL, undefined(l, 32, VAR_HL))) return false;
    } else if (type.bits > 16) {
        if (!xdc_ir_write(l->g, VAR_LP, resize(l, call, type.bits, 32)) || !xdc_ir_write(l->g, VAR_HL, undefined(l, 32, VAR_HL))) return false;
    } else {
        const xdc_ir_id value = resize(l, resize(l, call, type.bits, type.bits < 8 ? 8 : type.bits), type.bits < 8 ? 8 : type.bits, 16);
        if (!pair_write(l, P_HL, value)) return false;
        /* cret and the division routines end with the test of HL. */
        if ((callee->runtime_helper & (XDC_I80_CALLEE_CRET | XDC_I80_CALLEE_REGISTERS)) && type.bits == 16 &&
            !xdc_ir_write(l->g, XDC_X64_ZF, bin(l, XDC_IR_EQ, 1, value, cst(l, 16, 0))))
            return false;
    }
    return !callee->does_not_return || xdc_ir_noreturn(l->g);
}
static xdc_ir_id truth(i80_lifter *l, xdc_ir_op op, xdc_ir_id a, xdc_ir_id b)
{
    return resize(l, bin(l, op, 1, a, b), 1, 16);
}
static bool lift_routine(i80_lifter *l, unsigned kind)
{
    const xdc_ir_id left = pair_read(l, P_DE), right = pair_read(l, P_HL);
    xdc_ir_id r = XDC_IR_NONE;
    if (kind >= H_DV && kind <= H_UM)
        return lift_call(l, XDC_I80_MEMORY + word_at(l->c.code + (l->c.where[l->current] - l->c.address) + 1));
    if (kind == H_LS || kind == H_UR || kind == H_RS) {
        /* By the low five bits of the count: sixteen or more leave nothing of
         * the value, or its sign. */
        const xdc_ir_id count = bin(l, XDC_IR_AND, 8, resize(l, right, 16, 8), cst(l, 8, 31));
        const xdc_ir_id inside = bin(l, XDC_IR_ULT, 1, count, cst(l, 8, 16)), masked = bin(l, XDC_IR_AND, 8, count, cst(l, 8, 15));
        if (kind == H_RS) {
            xdc_ir_id in[] = {inside, masked, cst(l, 8, 15)};
            r = bin(l, XDC_IR_ASHR, 16, left, mk(l, XDC_IR_SELECT, 8, in, 3, 0));
        } else {
            xdc_ir_id in[] = {inside, bin(l, kind == H_LS ? XDC_IR_SHL : XDC_IR_LSHR, 16, left, masked), cst(l, 16, 0)};
            r = mk(l, XDC_IR_SELECT, 16, in, 3, 0);
        }
        return routine_result(l, r);
    }
    switch (kind) {
        case H_ML: r = bin(l, XDC_IR_MUL, 16, left, right); break;
        case H_SB: r = bin(l, XDC_IR_SUB, 16, left, right); break;
        case H_AN: r = bin(l, XDC_IR_AND, 16, left, right); break;
        case H_OR: r = bin(l, XDC_IR_OR, 16, left, right); break;
        case H_XR: r = bin(l, XDC_IR_XOR, 16, left, right); break;
        case H_EQ: r = truth(l, XDC_IR_EQ, left, right); break;
        case H_NE: r = truth(l, XDC_IR_NE, left, right); break;
        case H_LT: r = truth(l, XDC_IR_SLT, left, right); break;
        case H_GT: r = truth(l, XDC_IR_SLT, right, left); break;
        case H_LE: r = truth(l, XDC_IR_SLE, left, right); break;
        case H_GE: r = truth(l, XDC_IR_SLE, right, left); break;
        case H_UL: r = truth(l, XDC_IR_ULT, left, right); break;
        case H_UG: r = truth(l, XDC_IR_ULT, right, left); break;
        case H_UE: r = truth(l, XDC_IR_ULE, left, right); break;
        case H_UF: r = truth(l, XDC_IR_ULE, right, left); break;
        case H_CM: r = bin(l, XDC_IR_XOR, 16, right, cst(l, 16, 0xffff)); break;
        case H_NG: r = bin(l, XDC_IR_SUB, 16, cst(l, 16, 0), right); break;
        case H_NT: r = truth(l, XDC_IR_EQ, right, cst(l, 16, 0)); break;
        default: return false;
    }
    return routine_result(l, r);
}
/* A routine for long. The accumulators are variables: nothing but the library's routines reads or writes its memory
 * that holds them. */
static bool lift_long(i80_lifter *l, const i80_insn *x)
{
    const i80_frame *s = l->c.frames + l->current;
    const uint8_t *constant = l->c.code + (l->c.where[l->current] - l->c.address) + 3;
    const unsigned kind = x->a;
    const xdc_ir_id left = xdc_ir_read(l->g, VAR_LP), right = xdc_ir_read(l->g, VAR_LS), hl = pair_read(l, P_HL);
    xdc_ir_id r = XDC_IR_NONE;
    bool ok = true;
    if (kind >= H_LDV && kind <= H_LUM) return lift_call(l, XDC_I80_MEMORY + x->imm);
    if (kind == H_LLS || kind == H_LUR || kind == H_LRS) {
        /* By the low six bits of the count: thirty-two or more leave nothing of the value, or its sign. .lur is
         * here only where the carry it fills with is clear. */
        const xdc_ir_id count = bin(l, XDC_IR_AND, 8, resize(l, right, 32, 8), cst(l, 8, 63));
        const xdc_ir_id inside = bin(l, XDC_IR_ULT, 1, count, cst(l, 8, 32)), masked = bin(l, XDC_IR_AND, 8, count, cst(l, 8, 31));
        if (kind == H_LRS) {
            xdc_ir_id in[] = {inside, masked, cst(l, 8, 31)};
            r = bin(l, XDC_IR_ASHR, 32, left, mk(l, XDC_IR_SELECT, 8, in, 3, 0));
        } else {
            xdc_ir_id in[] = {inside, bin(l, kind == H_LLS ? XDC_IR_SHL : XDC_IR_LSHR, 32, left, masked), cst(l, 32, 0)};
            r = mk(l, XDC_IR_SELECT, 32, in, 3, 0);
        }
    }
    switch (kind) {
        case H_LLIS:
        case H_LLIP: ok = xdc_ir_write(l->g, kind == H_LLIS ? VAR_LS : VAR_LP, cst(l, 32, word_at(constant) | (uint64_t)word_at(constant + 2) << 16)); break;
        case H_LLDS:
        case H_LLDP: r = load(l, hl_address(l, 4, 0), 32), ok = r != XDC_IR_NONE && xdc_ir_write(l->g, kind == H_LLDS ? VAR_LS : VAR_LP, r); break;
        case H_LST: ok = store(l, hl_address(l, 4, 0), left); break;
        case H_LPSH: ok = xdc_ir_write(l->g, XDC_X64_SP, at_stack(l, s->sp - 4)) && store(l, stack_address(l, s->sp - 4), left); break;
        case H_LPOP: r = load(l, stack_address(l, s->sp), 32), ok = r != XDC_IR_NONE && xdc_ir_write(l->g, VAR_LS, r); break;
        case H_LSWAP: ok = xdc_ir_write(l->g, VAR_LP, right) && xdc_ir_write(l->g, VAR_LS, left); break;
        case H_UTOX: ok = hl != XDC_IR_NONE && xdc_ir_write(l->g, VAR_LP, resize(l, hl, 16, 32)); break;
        case H_ITOX: ok = hl != XDC_IR_NONE && xdc_ir_write(l->g, VAR_LP, mk(l, XDC_IR_SEXT, 32, &hl, 1, 0)); break;
        case H_XTOI: return pair_write(l, P_HL, resize(l, left, 32, 16)) && xdc_ir_write(l->g, VAR_DE, undefined(l, 32, VAR_DE)) && xdc_ir_write(l->g, VAR_A, undefined(l, 32, VAR_A));
        case H_LTST: return routine_result(l, truth(l, XDC_IR_NE, left, cst(l, 32, 0)));
        case H_LEQ: return routine_result(l, truth(l, XDC_IR_EQ, left, right));
        case H_LNE: return routine_result(l, truth(l, XDC_IR_NE, left, right));
        case H_LLT: return routine_result(l, truth(l, XDC_IR_SLT, left, right));
        case H_LGT: return routine_result(l, truth(l, XDC_IR_SLT, right, left));
        case H_LLE: return routine_result(l, truth(l, XDC_IR_SLE, left, right));
        case H_LGE: return routine_result(l, truth(l, XDC_IR_SLE, right, left));
        case H_LUL: return routine_result(l, truth(l, XDC_IR_ULT, left, right));
        case H_LUG: return routine_result(l, truth(l, XDC_IR_ULT, right, left));
        case H_LUE: return routine_result(l, truth(l, XDC_IR_ULE, left, right));
        case H_LUF: return routine_result(l, truth(l, XDC_IR_ULE, right, left));
        case H_LAD: r = bin(l, XDC_IR_ADD, 32, left, right); break;
        case H_LSB: r = bin(l, XDC_IR_SUB, 32, left, right); break;
        case H_LML: r = bin(l, XDC_IR_MUL, 32, left, right); break;
        case H_LAN: r = bin(l, XDC_IR_AND, 32, left, right); break;
        case H_LOR: r = bin(l, XDC_IR_OR, 32, left, right); break;
        case H_LXR: r = bin(l, XDC_IR_XOR, 32, left, right); break;
        case H_LCM: r = bin(l, XDC_IR_XOR, 32, left, cst(l, 32, UINT32_MAX)); break;
        case H_LNG: r = bin(l, XDC_IR_SUB, 32, cst(l, 32, 0), left); break;
        default: break;
    }
    if ((kind == H_LNG || (kind >= H_LAD && kind <= H_LML)) && (r == XDC_IR_NONE || !xdc_ir_write(l->g, VAR_LP, r))) return false;
    /* The loads, the stores, the pushes and .utox change no flag; the others leave none that is stated, but that the
     * carry is clear after .llip, .llis (the program does not go around the end of the memory) and .itox. */
    if (ok && kind >= H_LNG && kind != H_UTOX) ok = flags_unknown(l);
    if (ok && (kind == H_LLIS || kind == H_LLIP || kind == H_ITOX)) ok = xdc_ir_write(l->g, XDC_X64_CF, xdc_ir_constant(l->g, 1, 0));
    return ok && xdc_ir_write(l->g, VAR_HL, undefined(l, 32, VAR_HL)) && xdc_ir_write(l->g, VAR_DE, undefined(l, 32, VAR_DE)) && xdc_ir_write(l->g, VAR_A, undefined(l, 32, VAR_A));
}
static bool lift_switch(i80_lifter *l, const i80_insn *x)
{
    const size_t i = l->current;
    const uint8_t *table = l->c.code + (l->c.where[i] - l->c.address) + 5;
    const xdc_ir_id value = pair_read(l, P_HL);
    const uint32_t parent = l->blocks[i];
    /* The routine leaves the target in HL and the value in DE: neither is a
     * number the cases may use. */
    if (!flags_unknown(l) || !xdc_ir_write(l->g, VAR_HL, undefined(l, 32, VAR_HL)) || !xdc_ir_write(l->g, VAR_DE, undefined(l, 32, VAR_DE)) ||
        !xdc_ir_write(l->g, VAR_A, undefined(l, 32, VAR_A)))
        return false;
    for (unsigned k = 0; k < x->imm; k++) {
        const uint32_t yes = block_at(l, switch_target(&l->c, i, k));
        const uint32_t no = k + 1 < x->imm ? xdc_ir_add_control_block(l->g, parent) : block_at(l, switch_target(&l->c, i, x->imm));
        if (yes == XDC_IR_NONE || no == XDC_IR_NONE) return false;
        if (!xdc_ir_branch(l->g, bin(l, XDC_IR_EQ, 1, value, cst(l, 16, word_at(table + 4 * k))), yes, no)) return false;
        if (k + 1 < x->imm && !xdc_ir_begin_block(l->g, no)) return false;
    }
    if (!x->imm) {
        const uint32_t to = block_at(l, switch_target(&l->c, i, 0));
        return to != XDC_IR_NONE && xdc_ir_jump(l->g, to);
    }
    return true;
}
static bool lift(i80_lifter *l)
{
    const i80_insn *x = l->c.insns + l->current;
    const i80_frame *s = l->c.frames + l->current;
    const uint32_t where = l->c.where[l->current];
    const unsigned next = where - XDC_I80_MEMORY + x->length;
    xdc_ir_id a, b, r;
    switch (x->op) {
        case I_NOP: return true;
        case I_ENTER:
            /* BC goes where cret takes it from: a cell the body has no name for. */
            l->bc = xdc_ir_read(l->g, VAR_BC);
            return xdc_ir_write(l->g, VAR_HL, undefined(l, 32, VAR_HL)) &&
                   xdc_ir_write(l->g, VAR_DE, undefined(l, 32, VAR_DE));
        case I_MOV: return byte_put(l, x->a, byte_get(l, x->b));
        case I_MVI: return byte_put(l, x->a, cst(l, 8, x->imm));
        case I_LXI: return pair_write(l, x->a, cst(l, 16, x->imm));
        case I_LDA: return a_write(l, load(l, cst(l, 32, XDC_I80_MEMORY + x->imm), 8));
        case I_STA: return store(l, cst(l, 32, XDC_I80_MEMORY + x->imm), byte_get(l, R_A));
        case I_LHLD: return pair_write(l, P_HL, load(l, cst(l, 32, XDC_I80_MEMORY + x->imm), 16));
        case I_SHLD: return store(l, cst(l, 32, XDC_I80_MEMORY + x->imm), pair_read(l, P_HL));
        case I_XCHG:
            a = xdc_ir_read(l->g, VAR_HL);
            b = xdc_ir_read(l->g, VAR_DE);
            return xdc_ir_write(l->g, VAR_HL, b) && xdc_ir_write(l->g, VAR_DE, a);
        case I_ALU: {
            static const xdc_ir_op ops[8] = {XDC_IR_ADD, XDC_IR_ADD, XDC_IR_SUB, XDC_IR_SUB, XDC_IR_AND, XDC_IR_XOR, XDC_IR_OR, XDC_IR_SUB};
            a = byte_get(l, R_A);
            b = x->b == R_IMM ? cst(l, 8, x->imm) : byte_get(l, x->b);
            r = bin(l, ops[x->a], 8, a, b);
            if (r == XDC_IR_NONE || !flags_result(l, r, 8)) return false;
            if (!xdc_ir_write(l->g, XDC_X64_CF, x->a >= 4 && x->a <= 6 ? xdc_ir_constant(l->g, 1, 0) : bin(l, x->a ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, 1, a, b))) return false;
            return x->a == 7 || a_write(l, r);
        }
        case I_INR:
        case I_DCR:
            r = bin(l, x->op == I_INR ? XDC_IR_ADD : XDC_IR_SUB, 8, byte_get(l, x->a), cst(l, 8, 1));
            return byte_put(l, x->a, r) && flags_result(l, r, 8);
        case I_INX:
        case I_DCX:
            if (x->a == P_SP) return true;
            if (x->a != P_BC && (x->a == P_HL ? s->hl.kind : s->de.kind) == V_FRAME)
                return address_write(l, x->a, (x->a == P_HL ? s->hl.at : s->de.at) + (x->op == I_INX ? 1 : -1));
            return pair_write(l, x->a, bin(l, x->op == I_INX ? XDC_IR_ADD : XDC_IR_SUB, 16, pair_read(l, x->a), cst(l, 16, 1)));
        case I_DAD:
            /* A frame address is not held in the variable: it is known. */
            /* The carry is that of the stack pointer's number, which nothing here states. */
            if (x->a == P_SP) return address_write(l, P_HL, s->sp + signed16((unsigned)s->hl.at)) && xdc_ir_write(l->g, XDC_X64_CF, undefined(l, 1, XDC_X64_CF));
            a = pair_read(l, P_HL);
            b = pair_read(l, x->a);
            return pair_write(l, P_HL, bin(l, XDC_IR_ADD, 16, a, b)) && xdc_ir_write(l->g, XDC_X64_CF, bin(l, XDC_IR_ADD_CARRY, 1, a, b));
        case I_PUSH: return xdc_ir_write(l->g, XDC_X64_SP, at_stack(l, s->sp - 2)) && store(l, stack_address(l, s->sp - 2), pair_read(l, x->a));
        case I_POP:
            /* A cell a callee took: what it holds is the callee's. */
            if (s->dead_low < s->dead_high && s->sp < s->dead_high && s->sp + 2 > s->dead_low) return xdc_ir_write(l->g, pair_variable[x->a], undefined(l, 32, pair_variable[x->a]));
            return pair_write(l, x->a, load(l, stack_address(l, s->sp), 16));
        case I_SPHL: return true;
        case I_LOAD16:
            r = load(l, hl_address(l, 2, 0), 16);
            if (x->a == P_HL) return a_write(l, resize(l, r, 16, 8)) && pair_write(l, P_HL, r);
            if (!(s->hl.kind == V_FRAME ? address_write(l, P_HL, s->hl.at + 1) : pair_write(l, P_HL, bin(l, XDC_IR_ADD, 16, pair_read(l, P_HL), cst(l, 16, 1))))) return false;
            return pair_write(l, x->a, r);
        case I_STORE16:
            if (!store(l, hl_address(l, 2, 0), pair_read(l, x->a))) return false;
            return s->hl.kind == V_FRAME ? address_write(l, P_HL, s->hl.at + 1) : pair_write(l, P_HL, bin(l, XDC_IR_ADD, 16, pair_read(l, P_HL), cst(l, 16, 1)));
        case I_HELPER: return lift_routine(l, x->a);
        case I_LONG: return lift_long(l, x);
        case I_SWITCH: return lift_switch(l, x);
        case I_JMP: {
            const uint32_t to = block_at(l, x->imm);
            return to != XDC_IR_NONE && xdc_ir_jump(l->g, to);
        }
        case I_JCC: {
            const uint32_t yes = block_at(l, x->imm), no = block_at(l, next);
            return yes != XDC_IR_NONE && no != XDC_IR_NONE && xdc_ir_branch(l->g, condition(l, x->a), yes, no);
        }
        case I_CALL: return lift_call(l, call_target(&l->c, l->current));
        case I_RET: {
            const xdc_ir_type type = l->input->base.return_type;
            if (l->c.entered && !xdc_ir_write(l->g, VAR_BC, l->bc)) return false;
            if (!xdc_ir_write(l->g, XDC_X64_SP, l->stack)) return false;
            /* A function that returns a long has it in the primary accumulator. */
            if (l->c.left && !xdc_ir_write(l->g, VAR_HL, xdc_ir_read(l->g, VAR_LP))) return false;
            if (!type.bits) return xdc_ir_return(l->g, XDC_IR_NONE);
            if (type.kind == XDC_IR_FLOAT || type.bits > 32) return false;
            return xdc_ir_return(l->g, resize(l, xdc_ir_read(l->g, VAR_HL), 32, type.bits));
        }
        default: return false;
    }
}
bool xdc_i80_lift(const xdc_i80_input *input, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *result)
{
    if (result) memset(result, 0, sizeof(*result));
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    const xdc_x64_input *in = input ? &input->base : NULL;
    if (!in || !in->code || !in->code_size || !in->x86_32 || in->address > UINT32_MAX || in->parameter_count || in->callee_count > 64 || (in->callee_count && !in->callees) ||
        in->return_type.kind == XDC_IR_FLOAT || in->return_type.bits > 32) {
        xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "8080: invalid function input");
        return false;
    }
    i80_lifter l = {0};
    l.input = input;
    l.g = g;
    l.result = result;
    l.current = SIZE_MAX;
    const size_t limit = options && options->max_instructions ? options->max_instructions : 100000, block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    if (limit > 1000000 || block_limit > 65536) return i_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid graph limits", (uint32_t)in->address);
    if (!i80_open(&l.c, &input->image, in->code, in->code_valid, in->code_size, in->address, limit, NULL, in->callees, in->callee_count, input->frame_memory)) {
        const bool decode = l.c.problem && !strcmp(l.c.problem, "an instruction this decompiler does not describe");
        i_error(&l, l.c.problem ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_OUT_OF_MEMORY, !l.c.problem ? "resource-limit" : decode ? "unsupported-semantics" : "stack-allocation",
                l.c.problem ? l.c.problem : "instruction allocation", l.c.problem ? l.c.problem_at : (uint32_t)in->address);
        i80_free(&l.c);
        return false;
    }
    unsigned widths[XDC_X64_VARIABLES];
    for (unsigned i = 0; i < XDC_X64_VARIABLES; i++) widths[i] = i < 16 ? 32 : ((i >= XDC_X64_XMM0 && i < XDC_X64_FP_STATE) || i >= XDC_X64_XMM_HIGH0) ? 64 : i < 21 ? 1 : 0;
    l.blocks = malloc(l.c.count * sizeof(*l.blocks));
    bool ok = l.blocks && xdc_ir_graph_init(g, widths, XDC_X64_VARIABLES, limit * 128 + 128, block_limit);
    if (!ok) i_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", (uint32_t)in->address);
    if (ok) {
        g->external_objects = in->c_object_model;
        g->window16 = l.c.memory;
        xdc_ir_type pointer = i_type(32);
        pointer.kind = XDC_IR_POINTER;
        const xdc_ir_id stack = xdc_ir_make(g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, i_origin(&l, 0));
        ok = xdc_ir_set_initial(g, XDC_X64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, i_memory(), NULL, 0, 0, i_origin(&l, 0))) && xdc_ir_set_initial(g, XDC_X64_SP, stack);
        l.stack = stack;
        for (unsigned i = 0; ok && i < 16; i++)
            if ((in->undefined_registers >> i & 1) && i != XDC_X64_SP) ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, 0, i_origin(&l, i)));
        for (unsigned i = VAR_LP; ok && l.c.longs && i <= VAR_LS; i++)
            if (!(in->undefined_registers >> i & 1)) ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, 0, i_origin(&l, i)));
        if (!ok) i_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "entry state allocation", (uint32_t)in->address);
    }
    /* Address order, with the entry first: it is block 0. */
    for (size_t pass = 0; ok && pass < 2; pass++)
        for (size_t offset = 0; ok && offset < l.c.size; offset++) {
            const uint32_t i = l.c.map[offset];
            if (i == XDC_IR_NONE || (pass == 0) != (offset == 0)) continue;
            l.blocks[i] = xdc_ir_add_block(g, in->address + offset);
            ok = l.blocks[i] != XDC_IR_NONE;
        }
    for (size_t offset = 0; ok && offset < l.c.size; offset++) {
        const uint32_t i = l.c.map[offset];
        if (i == XDC_IR_NONE) continue;
        l.current = i;
        l.sequence = 0;
        ok = xdc_ir_begin_block(g, l.blocks[i]) && lift(&l);
        if (ok && g->blocks[g->current_block].terminator == XDC_IR_OPEN) {
            /* The stack pointer the instruction leaves. */
            i80_frame after = l.c.frames[i];
            ok = frame_step(&l.c, i, &after) && (after.sp == l.c.frames[i].sp || xdc_ir_write(g, XDC_X64_SP, at_stack(&l, after.sp)));
        }
        if (ok && g->blocks[g->current_block].terminator == XDC_IR_OPEN) {
            const uint32_t next = block_at(&l, l.c.where[i] - XDC_I80_MEMORY + l.c.insns[i].length);
            ok = next != XDC_IR_NONE && xdc_ir_jump(g, next);
        }
        if (!ok && (!result || result->status == XXDECOMPILER_OK))
            i_error(&l, g->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, g->error ? "resource-limit" : "unsupported-semantics",
                    g->error ? g->error : "instruction semantics", l.c.where[i]);
    }
    free(l.blocks);
    i80_free(&l.c);
    return ok;
}
