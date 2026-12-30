/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_m65cc.h"
#include "xxdecompiler_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- instructions ---------------------------------------------------------- */
enum {
    O_BAD, O_LDA, O_LDX, O_LDY, O_STA, O_STX, O_STY, O_ADC, O_SBC, O_AND, O_ORA, O_EOR, O_CMP, O_CPX, O_CPY, O_BIT, O_INC, O_DEC, O_ASL, O_LSR, O_ROL, O_ROR,
    O_INX, O_INY, O_DEX, O_DEY, O_TAX, O_TXA, O_TAY, O_TYA, O_PHA, O_PLA, O_PHP, O_PLP, O_CLC, O_SEC, O_CLV, O_NOP, O_JMP, O_JSR, O_RTS, O_BR
};
enum { M_IMP, M_ACC, M_IMM, M_ZP, M_ZPX, M_ZPY, M_ABS, M_ABX, M_ABY, M_IZX, M_IZY, M_REL, M_IND };
enum { F_C, F_Z, F_N, F_V };
static const struct {
    uint8_t code, op, mode;
} opcodes[] = {
    {0xa9, O_LDA, M_IMM}, {0xa5, O_LDA, M_ZP}, {0xb5, O_LDA, M_ZPX}, {0xad, O_LDA, M_ABS}, {0xbd, O_LDA, M_ABX}, {0xb9, O_LDA, M_ABY}, {0xa1, O_LDA, M_IZX}, {0xb1, O_LDA, M_IZY},
    {0xa2, O_LDX, M_IMM}, {0xa6, O_LDX, M_ZP}, {0xb6, O_LDX, M_ZPY}, {0xae, O_LDX, M_ABS}, {0xbe, O_LDX, M_ABY},
    {0xa0, O_LDY, M_IMM}, {0xa4, O_LDY, M_ZP}, {0xb4, O_LDY, M_ZPX}, {0xac, O_LDY, M_ABS}, {0xbc, O_LDY, M_ABX},
    {0x85, O_STA, M_ZP}, {0x95, O_STA, M_ZPX}, {0x8d, O_STA, M_ABS}, {0x9d, O_STA, M_ABX}, {0x99, O_STA, M_ABY}, {0x81, O_STA, M_IZX}, {0x91, O_STA, M_IZY},
    {0x86, O_STX, M_ZP}, {0x96, O_STX, M_ZPY}, {0x8e, O_STX, M_ABS}, {0x84, O_STY, M_ZP}, {0x94, O_STY, M_ZPX}, {0x8c, O_STY, M_ABS},
    {0x69, O_ADC, M_IMM}, {0x65, O_ADC, M_ZP}, {0x75, O_ADC, M_ZPX}, {0x6d, O_ADC, M_ABS}, {0x7d, O_ADC, M_ABX}, {0x79, O_ADC, M_ABY}, {0x61, O_ADC, M_IZX}, {0x71, O_ADC, M_IZY},
    {0xe9, O_SBC, M_IMM}, {0xe5, O_SBC, M_ZP}, {0xf5, O_SBC, M_ZPX}, {0xed, O_SBC, M_ABS}, {0xfd, O_SBC, M_ABX}, {0xf9, O_SBC, M_ABY}, {0xe1, O_SBC, M_IZX}, {0xf1, O_SBC, M_IZY},
    {0x29, O_AND, M_IMM}, {0x25, O_AND, M_ZP}, {0x35, O_AND, M_ZPX}, {0x2d, O_AND, M_ABS}, {0x3d, O_AND, M_ABX}, {0x39, O_AND, M_ABY}, {0x21, O_AND, M_IZX}, {0x31, O_AND, M_IZY},
    {0x09, O_ORA, M_IMM}, {0x05, O_ORA, M_ZP}, {0x15, O_ORA, M_ZPX}, {0x0d, O_ORA, M_ABS}, {0x1d, O_ORA, M_ABX}, {0x19, O_ORA, M_ABY}, {0x01, O_ORA, M_IZX}, {0x11, O_ORA, M_IZY},
    {0x49, O_EOR, M_IMM}, {0x45, O_EOR, M_ZP}, {0x55, O_EOR, M_ZPX}, {0x4d, O_EOR, M_ABS}, {0x5d, O_EOR, M_ABX}, {0x59, O_EOR, M_ABY}, {0x41, O_EOR, M_IZX}, {0x51, O_EOR, M_IZY},
    {0xc9, O_CMP, M_IMM}, {0xc5, O_CMP, M_ZP}, {0xd5, O_CMP, M_ZPX}, {0xcd, O_CMP, M_ABS}, {0xdd, O_CMP, M_ABX}, {0xd9, O_CMP, M_ABY}, {0xc1, O_CMP, M_IZX}, {0xd1, O_CMP, M_IZY},
    {0xe0, O_CPX, M_IMM}, {0xe4, O_CPX, M_ZP}, {0xec, O_CPX, M_ABS}, {0xc0, O_CPY, M_IMM}, {0xc4, O_CPY, M_ZP}, {0xcc, O_CPY, M_ABS}, {0x24, O_BIT, M_ZP}, {0x2c, O_BIT, M_ABS},
    {0xe6, O_INC, M_ZP}, {0xf6, O_INC, M_ZPX}, {0xee, O_INC, M_ABS}, {0xfe, O_INC, M_ABX}, {0xc6, O_DEC, M_ZP}, {0xd6, O_DEC, M_ZPX}, {0xce, O_DEC, M_ABS}, {0xde, O_DEC, M_ABX},
    {0x0a, O_ASL, M_ACC}, {0x06, O_ASL, M_ZP}, {0x16, O_ASL, M_ZPX}, {0x0e, O_ASL, M_ABS}, {0x1e, O_ASL, M_ABX}, {0x4a, O_LSR, M_ACC}, {0x46, O_LSR, M_ZP}, {0x56, O_LSR, M_ZPX}, {0x4e, O_LSR, M_ABS}, {0x5e, O_LSR, M_ABX},
    {0x2a, O_ROL, M_ACC}, {0x26, O_ROL, M_ZP}, {0x36, O_ROL, M_ZPX}, {0x2e, O_ROL, M_ABS}, {0x3e, O_ROL, M_ABX}, {0x6a, O_ROR, M_ACC}, {0x66, O_ROR, M_ZP}, {0x76, O_ROR, M_ZPX}, {0x6e, O_ROR, M_ABS}, {0x7e, O_ROR, M_ABX},
    {0xe8, O_INX, M_IMP}, {0xc8, O_INY, M_IMP}, {0xca, O_DEX, M_IMP}, {0x88, O_DEY, M_IMP}, {0xaa, O_TAX, M_IMP}, {0x8a, O_TXA, M_IMP}, {0xa8, O_TAY, M_IMP}, {0x98, O_TYA, M_IMP},
    {0x48, O_PHA, M_IMP}, {0x68, O_PLA, M_IMP}, {0x08, O_PHP, M_IMP}, {0x28, O_PLP, M_IMP}, {0x18, O_CLC, M_IMP}, {0x38, O_SEC, M_IMP}, {0xb8, O_CLV, M_IMP}, {0xea, O_NOP, M_IMP}, {0xd8, O_NOP, M_IMP} /* CLD */,
    {0x4c, O_JMP, M_ABS}, {0x6c, O_JMP, M_IND}, {0x20, O_JSR, M_ABS}, {0x60, O_RTS, M_IMP},
    {0x10, O_BR, M_REL}, {0x30, O_BR, M_REL}, {0x50, O_BR, M_REL}, {0x70, O_BR, M_REL}, {0x90, O_BR, M_REL}, {0xb0, O_BR, M_REL}, {0xd0, O_BR, M_REL}, {0xf0, O_BR, M_REL}};
static const uint8_t mode_length[] = {1, 1, 2, 2, 2, 2, 3, 3, 3, 2, 2, 2, 3};
/* The flag a branch tests, by the two high bits of its opcode. */
static const uint8_t branch_flag[4] = {F_N, F_V, F_C, F_Z};

/* ---- the values the walk knows ---------------------------------------------- */
/* K_LO, K_HI: the low and the high byte of (the C stack pointer on entry + k). */
enum { K_NUM, K_CONST, K_ENTRY, K_LO, K_HI, K_POISON, K_FLAGS };
/* What a K_ENTRY came in: A, X, sreg (arguments, maybe) and regbank (the caller's, to be given back). */
enum { Q_A, Q_X, Q_SREG0, Q_SREG1, Q_BANK0 };
/* In q of a K_NUM, beside a bit for each argument it may be: on some way it is a byte of an address of the frame, or of the arguments. */
enum { Q_NEAR = 0x10, Q_ABOVE = 0x20 };
typedef struct ms_value {
    uint8_t kind, q;
    int16_t k;
} ms_value;
/* A set of values of the low byte of the C stack pointer on entry. */
typedef struct ms_set {
    uint64_t w[4];
} ms_set;
/* FL_NUM: the flag variable has it. FL_CONST: so it has, and the value is known. FL_T: set where the low
 * byte of the stack pointer on entry is in `on` (the graph has nothing). */
enum { FL_NUM, FL_CONST, FL_T, FL_POISON };
enum { NOWHERE = INT16_MIN };
typedef struct ms_flag {
    uint8_t kind, value;
    ms_set on;
} ms_flag;
enum { MS_CELLS = 24, MS_HW = 12, MS_ZP = 24, Z_SREG = 0, Z_REGBANK = 18 };
typedef struct ms_state {
    bool reached;
    ms_value a, x, y, sp[2], z[MS_ZP], hwc[MS_HW];
    ms_flag f[4];
    ms_set t;
    int16_t hw, last_lo;
    int16_t a_from, vec_from[2]; /* The byte of the C stack A was read from; two bytes of memory written with such, where and from where. */
    uint16_t vec_at[2];
    uint8_t held, fresh, wrote; /* fresh: set of sreg states. wrote: the body has put something in A (1) or X (2). */
    struct {
        int16_t at;
        ms_value v;
    } cell[MS_CELLS]; /* Bytes of the C stack that are no plain numbers. */
} ms_state;
typedef struct ms_inst {
    uint16_t pc, ctx, operand;
    uint8_t op, mode, cc, edges; /* edges: 1 the next, 2 the other, as the last pass found them. */
    uint8_t pick;                /* A branch on the stack pointer's carry: 1 where only the jump is lifted. */
    uint32_t next, other;
    uint32_t variant; /* The same instruction followed once more, for another number in Y. */
    bool copy;        /* It is such a one. */
    bool vector, vector_sreg; /* A call through the runtime's jump, as the last pass found it. */
    uint8_t vector_bytes;
} ms_inst;
typedef struct ms_ctx {
    uint16_t parent, ret_pc, root; /* root: the function's own instruction this all began at. */
    int16_t hw;
    uint8_t depth;
} ms_ctx;
typedef struct ms_summary {
    bool complete, returns, keeps;
    unsigned stack_bytes, result;
    uint8_t inputs;
    const char *problem;
} ms_summary;
typedef struct ms_link {
    uint32_t start;
    ms_summary provisional;
    bool cyclic;
    const struct ms_link *up;
} ms_link;
/* A function that uses an address of its C stack as a number: the bytes from `room` up to `top` (its own, above what is only
 * pushed for a call, below where it keeps the caller's register variables) are then memory, which a number may lead to. The
 * others stay variables: nothing has their address. */
typedef struct ms_room {
    bool memory;
    int room, top;
} ms_room;
typedef struct ms_code {
    const xdc_m65_program *program;
    ms_room space;
    bool escapes; /* An address of the C stack is used as a number: the lowest such, the highest. */
    int lowest, highest, mixed, saves;
    uint32_t start, end;
    bool strict, final;
    ms_inst *insts;
    ms_state *states;
    size_t count, capacity;
    ms_ctx *ctxs;
    size_t ctx_count, ctx_capacity;
    uint32_t *map;
    size_t map_size;
    uint32_t *queue;
    uint8_t *queued;
    size_t queue_count;
    const char *problem;
    uint32_t problem_inst;
    /* What the returns say. */
    bool returns, ax_numbers, ax_made, sreg_numbers, sreg_fresh, sreg_maybe, keeps;
    int stack_bytes, top_read, low;
    uint8_t inputs, entry_left; /* entry_left: what some return leaves as it came in. */
    unsigned result;
    struct {
        uint32_t target;
        ms_summary sum;
    } called[64];
    size_t called_count;
    const ms_link *chain;
    ms_link self; /* The function's own link, once the walk is done and the chain it was in is gone. */
    unsigned *budget;
} ms_code;
#define ALL_SET ((ms_set){{~UINT64_C(0), ~UINT64_C(0), ~UINT64_C(0), ~UINT64_C(0)}})
static bool set_has(const ms_set *s, unsigned t)
{
    return s->w[t >> 6] >> (t & 63) & 1;
}
static void set_put(ms_set *s, unsigned t)
{
    s->w[t >> 6] |= UINT64_C(1) << (t & 63);
}
static bool set_empty(const ms_set *s)
{
    return !(s->w[0] | s->w[1] | s->w[2] | s->w[3]);
}
static ms_set set_and(const ms_set *a, const ms_set *b, bool invert)
{
    ms_set r;
    for (unsigned i = 0; i < 4; i++) r.w[i] = a->w[i] & (invert ? ~b->w[i] : b->w[i]);
    return r;
}
static bool set_same(const ms_set *a, const ms_set *b)
{
    return !memcmp(a, b, sizeof(*a));
}
static bool is_number(const ms_value *v)
{
    return v->kind == K_NUM || v->kind == K_CONST || v->kind == K_ENTRY;
}
static bool ms_problem(ms_code *c, const char *text, uint32_t inst)
{
    if (!c->problem) c->problem = text, c->problem_inst = inst;
    return false;
}
/* An address of the C stack is used as a number, or an index leads somewhere from it. */
static void escape(ms_code *c, int k)
{
    c->escapes = true;
    if (k < c->lowest) c->lowest = k;
    if (k > c->highest) c->highest = k;
}
/* A byte of the function's own C stack that is memory, not a variable. */
static bool in_memory(const ms_code *c, int at)
{
    return c->space.memory && at >= c->space.room && at < c->space.top;
}
/* The high byte of (entry + k), counted from the high byte of entry, where the low byte of entry is t. */
static int hi_of(int t, int k)
{
    const int v = t + k;
    return v >= 0 ? v / 256 : -((255 - v) / 256);
}
/* For every low byte the path allows: high(entry + j) is high(entry + k) + base, one more where the byte is in `on`. */
static bool hi_is(const ms_set *t, int j, int k, int base, const ms_set *on)
{
    for (unsigned v = 0; v < 256; v++)
        if (set_has(t, v) && ((hi_of((int)v, j) - hi_of((int)v, k) - base - (on && set_has(on, v) ? 1 : 0)) & 255)) return false;
    return true;
}
/* The k whose high byte it is. */
static bool hi_find(const ms_state *s, int k, int base, const ms_set *on, int *found)
{
    int candidates[12];
    unsigned n = 0;
    candidates[n++] = s->last_lo;
    if (s->sp[0].kind == K_LO) candidates[n++] = s->sp[0].k;
    if (s->a.kind == K_LO) candidates[n++] = s->a.k;
    if (s->x.kind == K_LO) candidates[n++] = s->x.k;
    if (s->y.kind == K_LO) candidates[n++] = s->y.k;
    candidates[n++] = k;
    candidates[n++] = k - 1;
    candidates[n++] = k + 1;
    candidates[n++] = k + 256 * base;
    candidates[n++] = k + 256 * (base + 1);
    for (unsigned i = 0; i < n; i++)
        if (candidates[i] > -30000 && candidates[i] < 30000 && hi_is(&s->t, candidates[i], k, base, on)) {
            *found = candidates[i];
            return true;
        }
    return false;
}
/* The flag where the low byte of (entry + k), with `add` more, meets the test. */
enum { T_ZERO, T_MINUS, T_CARRY /* the sum is over 255 */, T_NOBORROW /* the sum is not under 0 */ };
static ms_flag flag_where(const ms_state *s, int k, int add, int test)
{
    ms_flag f = {FL_T, 0, {{0, 0, 0, 0}}};
    for (unsigned v = 0; v < 256; v++) {
        if (!set_has(&s->t, v)) continue;
        const int low = (int)((v + (unsigned)(k & 255)) & 255), sum = low + add;
        const bool on = test == T_ZERO ? !(sum & 255) : test == T_MINUS ? (sum & 128) != 0 : test == T_CARRY ? sum > 255 : sum >= 0;
        if (on) set_put(&f.on, v);
    }
    return f;
}
static ms_flag flag_number(void)
{
    return (ms_flag){FL_NUM, 0, {{0, 0, 0, 0}}};
}
static ms_flag flag_constant(bool value)
{
    return (ms_flag){FL_CONST, value, {{0, 0, 0, 0}}};
}
static ms_flag flag_poison(void)
{
    return (ms_flag){FL_POISON, 0, {{0, 0, 0, 0}}};
}
/* 0 or 1 where the flag is that on every path here, -1 otherwise. */
static int flag_known(const ms_state *s, unsigned f)
{
    const ms_flag *x = s->f + f;
    if (x->kind == FL_CONST) return x->value;
    if (x->kind != FL_T) return -1;
    const ms_set on = set_and(&s->t, &x->on, false), off = set_and(&s->t, &x->on, true);
    return set_empty(&on) ? 0 : set_empty(&off) ? 1 : -1;
}
/* The pointer the two bytes are, where they are the bytes of one. */
static bool pointer_of(const ms_state *s, const ms_value *lo, const ms_value *hi, int *k)
{
    if (lo->kind != K_LO || hi->kind != K_HI || !hi_is(&s->t, lo->k, hi->k, 0, NULL)) return false;
    *k = lo->k;
    return true;
}
static int find_cell(const ms_state *s, int at)
{
    for (unsigned k = 0; k < s->held; k++)
        if (s->cell[k].at == at) return (int)k;
    return -1;
}
static void drop_cell(ms_state *s, int at)
{
    const int k = find_cell(s, at);
    if (k >= 0) s->cell[k] = s->cell[--s->held];
}
static bool put_cell(ms_code *c, ms_state *s, int at, ms_value v, uint32_t inst)
{
    if ((v.kind == K_NUM && !v.q) || v.kind == K_CONST) {
        drop_cell(s, at);
        return true;
    }
    int k = find_cell(s, at);
    if (k < 0) {
        if (s->held == MS_CELLS) return ms_problem(c, "more kept values on the C stack than this follows", inst);
        k = s->held++;
    }
    s->cell[k].at = (int16_t)at;
    s->cell[k].v = v;
    return true;
}
/* The high bytes named after the low bytes they stand with, and nothing kept under the stack pointer. */
static void normalize(ms_state *s)
{
#define PAIR(lo, hi) \
    if ((lo).kind == K_LO && (hi).kind == K_HI && (lo).k != (hi).k && hi_is(&s->t, (lo).k, (hi).k, 0, NULL)) (hi).k = (lo).k
    PAIR(s->sp[0], s->sp[1]);
    PAIR(s->a, s->x);
    for (unsigned i = 0; i + 1 < MS_ZP; i += 2) PAIR(s->z[i], s->z[i + 1]);
    for (unsigned k = 0; k < s->held; k++) {
        if (s->cell[k].v.kind != K_HI) continue;
        const int lower = find_cell(s, s->cell[k].at - 1);
        if (lower >= 0) PAIR(s->cell[lower].v, s->cell[k].v);
    }
#undef PAIR
    for (unsigned i = 0; i < 4; i++)
        if (s->f[i].kind == FL_T) s->f[i].on = set_and(&s->f[i].on, &s->t, false);
    if (s->y.kind == K_LO) {
        /* Y is the stack pointer's low byte, and a branch has said what that is (pusha): a known number. */
        int is = -1;
        for (unsigned t = 0; t < 256 && is != -2; t++)
            if (set_has(&s->t, t)) is = is >= 0 && is != (int)((t + (unsigned)s->y.k) & 255) ? -2 : (int)((t + (unsigned)s->y.k) & 255);
        if (is >= 0) s->y = (ms_value){K_CONST, 0, (int16_t)is};
    }
    int sp;
    if (pointer_of(s, s->sp, s->sp + 1, &sp)) {
        for (unsigned k = 0; k < s->held;) {
            if (s->cell[k].at < sp) s->cell[k] = s->cell[--s->held];
            else k++;
        }
    }
}
/* The value is used as a number. */
static bool number(ms_code *c, const ms_value *v, uint32_t inst)
{
    switch (v->kind) {
        case K_NUM:
            c->inputs |= v->q & 15; /* On some way it is what came in. */
            if (c->strict && (v->q & (Q_NEAR | Q_ABOVE))) escape(c, v->q & Q_ABOVE ? 0 : c->mixed);
            return true;
        case K_CONST: return true;
        case K_ENTRY:
            if (v->q < Q_BANK0) {
                c->inputs |= (uint8_t)(1u << v->q);
                return true;
            }
            return c->strict ? ms_problem(c, "a register variable of the caller is read as a number", inst) : true;
        case K_LO:
        case K_HI:
            if (c->strict) escape(c, v->k);
            return true;
        case K_FLAGS: return c->strict ? ms_problem(c, "the flags are used as a number", inst) : true;
        default: return c->strict ? ms_problem(c, "a value that holds nothing is read", inst) : true;
    }
}
static uint8_t byte_at(const ms_code *c, uint32_t pc, bool *ok)
{
    const xdc_m65_image *image = &c->program->image;
    const uint64_t address = (uint64_t)XDC_M65_MEMORY + pc;
    if (pc > 0xffff || address < image->address || address - image->address >= image->size || (image->valid && !image->valid[address - image->address])) {
        *ok = false;
        return 0;
    }
    return image->code[address - image->address];
}
static bool is_function(const ms_code *c, uint32_t pc)
{
    const uint64_t address = (uint64_t)XDC_M65_MEMORY + pc;
    if (pc == c->start) return true;
    for (size_t i = 0; i < c->program->function_count; i++)
        if (c->program->functions[i] == address) return true;
    return false;
}

/* ---- the instructions as they are reached ---------------------------------- */
/* A routine of the runtime is followed where it is called: an instruction is
 * one of the code and of the call it was reached through. */
static uint32_t map_slot(const ms_code *c, uint16_t ctx, uint16_t pc)
{
    uint32_t h = ((uint32_t)ctx * 0x9e3779b1u) ^ ((uint32_t)pc * 0x85ebca6bu);
    h ^= h >> 15;
    for (;; h++) {
        const uint32_t slot = h % (uint32_t)c->map_size, i = c->map[slot];
        if (i == UINT32_MAX || (c->insts[i].ctx == ctx && c->insts[i].pc == pc)) return slot;
    }
}
static uint32_t ms_instance(ms_code *c, uint16_t ctx, uint32_t pc, uint32_t from)
{
    if (pc > 0xffff) {
        ms_problem(c, "a jump out of the program", from);
        return UINT32_MAX;
    }
    const uint32_t slot = map_slot(c, ctx, (uint16_t)pc);
    if (c->map[slot] != UINT32_MAX) return c->map[slot];
    bool ok = true;
    const uint8_t code = byte_at(c, pc, &ok);
    ms_inst x = {(uint16_t)pc, ctx, 0, O_BAD, M_IMP, 0, 0, 0, UINT32_MAX, UINT32_MAX, UINT32_MAX, false};
    for (size_t k = 0; ok && k < sizeof(opcodes) / sizeof(opcodes[0]); k++)
        if (opcodes[k].code == code) x.op = opcodes[k].op, x.mode = opcodes[k].mode;
    if (ok && x.op != O_BAD) {
        const unsigned length = mode_length[x.mode];
        const unsigned lo = length > 1 ? byte_at(c, pc + 1, &ok) : 0, hi = length > 2 ? byte_at(c, pc + 2, &ok) : 0;
        x.operand = (uint16_t)(lo | hi << 8);
        if (x.op == O_BR) {
            x.cc = (uint8_t)(branch_flag[code >> 6] | (code >> 5 & 1) << 2);
            x.operand = (uint16_t)(pc + 2 + (lo & 0x80 ? (int)lo - 256 : (int)lo));
        }
    }
    if (!ok || x.op == O_BAD) {
        ms_problem(c, ok ? "an instruction this decompiler does not describe" : "code outside the program", from == UINT32_MAX ? 0 : from);
        return UINT32_MAX;
    }
    if (c->count == c->capacity || (c->budget && !*c->budget)) {
        ms_problem(c, "more code than this follows", from == UINT32_MAX ? 0 : from);
        return UINT32_MAX;
    }
    if (c->budget) --*c->budget;
    c->insts[c->count] = x;
    memset(c->states + c->count, 0, sizeof(*c->states));
    c->map[slot] = (uint32_t)c->count;
    return (uint32_t)c->count++;
}
static unsigned length_of(const ms_inst *x)
{
    return mode_length[x->mode];
}

/* ---- one instruction -------------------------------------------------------- */
enum { L_IMM, L_ACC, L_SPCELL, L_ZCELL, L_FRAME, L_MEM };
/* Where an operand is. L_MEM: the address is base, or the pointer's value, with the index register added. */
typedef struct ms_place {
    uint8_t where, index /* 0, 1 X, 2 Y; of L_FRAME too, where the value is not known */, pointer /* 0, 1 the runtime's cells z[at], z[at + 1], 2 the bytes at base */;
    int32_t at; /* L_IMM the value, L_SPCELL 0 or 1, L_ZCELL the cell, L_FRAME the distance from the entry stack pointer. */
    uint16_t base;
} ms_place;
static ms_place place_of_address(const ms_code *c, unsigned address)
{
    const unsigned zp = c->program->zp;
    ms_place p = {L_MEM, 0, 0, 0, (uint16_t)address};
    if (address >= zp && address < zp + 2) p.where = L_SPCELL, p.at = (int32_t)(address - zp);
    else if (address >= zp + 2 && address < zp + 2 + MS_ZP) p.where = L_ZCELL, p.at = (int32_t)(address - zp - 2);
    return p;
}
/* The bytes a pointer in the zero page at `at` leads to, `plus` further. */
static bool place_through(ms_code *c, const ms_state *s, unsigned at, const ms_value *index, unsigned index_register, ms_place *p, uint32_t inst)
{
    const ms_place lo = place_of_address(c, at), hi = place_of_address(c, (at + 1) & 0xff);
    const ms_value *l = lo.where == L_SPCELL ? s->sp + lo.at : lo.where == L_ZCELL ? s->z + lo.at : NULL;
    const ms_value *h = hi.where == L_SPCELL ? s->sp + hi.at : hi.where == L_ZCELL ? s->z + hi.at : NULL;
    int k;
    *p = (ms_place){L_MEM, (uint8_t)index_register, 2, 0, (uint16_t)at};
    if (!l && !h) return !index || number(c, index, inst);
    if (!l || !h) return ms_problem(c, "a pointer half in the runtime's zero page", inst);
    if (pointer_of(s, l, h, &k)) {
        int by = index && index->kind == K_CONST ? index->k & 255 : index ? -1 : 0;
        if (index && index->kind == K_LO) {
            /* The low byte of the stack pointer itself, where a branch has said what it is (pusha: Y is 0 there). */
            for (unsigned t = 0; t < 256 && by != -2; t++)
                if (set_has(&s->t, t)) by = by >= 0 && by != (int)((t + (unsigned)index->k) & 255) ? -2 : (int)((t + (unsigned)index->k) & 255);
        }
        if (by < 0 && (!c->strict || k >= 0)) return ms_problem(c, "the C stack is indexed with a value", inst);
        if (by < 0) {
            /* An index into an object of the frame that starts there, or below: C goes nowhere else from an address. */
            if (!number(c, index, inst)) return false;
            escape(c, k);
            *p = (ms_place){L_FRAME, (uint8_t)index_register, 0, k, 0};
            return true;
        }
        *p = (ms_place){L_FRAME, 0, 0, k + by, 0};
        return true;
    }
    if (lo.where == L_SPCELL) return ms_problem(c, "the C stack pointer cannot be followed", inst);
    if (!number(c, l, inst) || !number(c, h, inst) || (index && !number(c, index, inst))) return false;
    p->pointer = 1;
    p->at = lo.at;
    return true;
}
static bool ms_place_of(ms_code *c, const ms_state *s, uint32_t inst, ms_place *p)
{
    const ms_inst *x = c->insts + inst;
    const unsigned zp = c->program->zp;
    switch (x->mode) {
        case M_IMM: *p = (ms_place){L_IMM, 0, 0, x->operand, 0}; return true;
        case M_ACC: *p = (ms_place){L_ACC, 0, 0, 0, 0}; return true;
        case M_ZP:
        case M_ABS: *p = place_of_address(c, x->operand); return true;
        case M_ZPX:
        case M_ZPY:
        case M_ABX:
        case M_ABY: {
            const bool by_x = x->mode == M_ZPX || x->mode == M_ABX, zero = x->mode == M_ZPX || x->mode == M_ZPY;
            const ms_value *index = by_x ? &s->x : &s->y;
            if (index->kind == K_CONST) {
                *p = place_of_address(c, (x->operand + (unsigned)index->k) & (zero ? 0xffu : 0xffffu));
                return true;
            }
            if (!number(c, index, inst)) return false;
            /* The runtime's cells are no memory of the graph: an index that may reach them is not followed. */
            if (zero || (x->operand < zp + 2 + MS_ZP && x->operand + 255u >= zp)) return ms_problem(c, "an indexed access to the runtime's zero page", inst);
            *p = (ms_place){L_MEM, (uint8_t)(by_x ? 1 : 2), 0, 0, x->operand};
            return true;
        }
        case M_IZY: return place_through(c, s, x->operand, &s->y, 2, p, inst);
        case M_IZX:
            if (s->x.kind != K_CONST) return ms_problem(c, "a pointer chosen by X", inst);
            return place_through(c, s, (x->operand + (unsigned)s->x.k) & 0xff, NULL, 0, p, inst);
        default: return ms_problem(c, "an operand this decompiler does not describe", inst);
    }
}
/* Bit n in fresh represents one possible state at this instruction.
 * n has a bit per sreg byte written and not read since, plus 4 for
 * an indirect call. Keep the two bytes of each path together: a shared
 * RTS needs evidence of a complete pair on at least one path. */
static void ms_sreg_update(ms_state *s, unsigned clear, unsigned set)
{
    uint8_t next = 0;
    for (unsigned n = 0; n < 8; ++n)
        if (s->fresh & (1u << n)) next |= (uint8_t)(1u << ((n & ~clear) | set));
    s->fresh = next;
}
static bool ms_read(ms_code *c, ms_state *s, const ms_place *p, ms_value *v, uint32_t inst)
{
    int sp;
    switch (p->where) {
        case L_IMM: *v = (ms_value){K_CONST, 0, (int16_t)p->at}; return true;
        case L_ACC: *v = s->a; return true;
        case L_SPCELL: *v = s->sp[p->at]; return true;
        case L_ZCELL:
            *v = s->z[p->at];
            if (p->at < 2) ms_sreg_update(s, 1u << p->at, 0);
            return true;
        case L_FRAME: {
            const int k = find_cell(s, p->at);
            if (!pointer_of(s, s->sp, s->sp + 1, &sp)) return ms_problem(c, "the C stack pointer cannot be followed", inst);
            if (p->at < sp) return ms_problem(c, "a read below the C stack pointer", inst);
            if (p->at >= 64) return ms_problem(c, "a read far above the C stack pointer", inst);
            if (p->index) {
                *v = (ms_value){K_NUM, 0, 0};
                return true;
            }
            if (p->at > c->top_read) c->top_read = p->at;
            *v = k >= 0 ? s->cell[k].v : (ms_value){K_NUM, 0, 0};
            return true;
        }
        default:
            if (p->pointer == 1 && p->at < 2) ms_sreg_update(s, 3, 0);
            *v = (ms_value){K_NUM, 0, 0};
            return true;
    }
}
/* Something is written where a number led: what the frame's memory holds is not known any more. What was an address or
 * an argument there is a number now, if it is read again; what is nothing stays nothing. */
static void clobber(ms_code *c, ms_state *s)
{
    for (unsigned k = 0; c->space.memory && k < s->held;) {
        const ms_value v = s->cell[k].v;
        if (!in_memory(c, s->cell[k].at) || v.kind == K_POISON || v.kind == K_FLAGS || (v.kind == K_ENTRY && v.q >= Q_BANK0)) {
            k++;
            continue;
        }
        if (v.kind == K_LO || v.kind == K_HI) escape(c, v.k);
        if (v.kind == K_ENTRY) c->inputs |= (uint8_t)(1u << v.q);
        if (v.kind == K_NUM) c->inputs |= v.q & 15;
        if (v.kind == K_NUM && (v.q & (Q_NEAR | Q_ABOVE))) escape(c, v.q & Q_ABOVE ? 0 : c->mixed);
        s->cell[k] = s->cell[--s->held];
    }
}
static bool ms_write(ms_code *c, ms_state *s, const ms_place *p, ms_value v, uint32_t inst)
{
    int sp;
    switch (p->where) {
        case L_ACC: s->a = v; return true;
        case L_SPCELL: s->sp[p->at] = v; return true;
        case L_ZCELL:
            s->z[p->at] = v;
            if (p->at < 2) ms_sreg_update(s, 4u | (1u << p->at), is_number(&v) ? 1u << p->at : 0);
            return true;
        case L_FRAME:
            if (!pointer_of(s, s->sp, s->sp + 1, &sp)) return ms_problem(c, "the C stack pointer cannot be followed", inst);
            if (p->at < sp) return ms_problem(c, "a write below the C stack pointer", inst);
            if (p->at >= 64) return ms_problem(c, "a write far above the C stack pointer", inst);
            if (p->index) {
                clobber(c, s);
                return number(c, &v, inst);
            }
            if (p->at > c->top_read) c->top_read = p->at;
            if (c->strict && (v.kind == K_LO || v.kind == K_HI) && p->at >= 0 && !number(c, &v, inst)) return false;
            if (v.kind == K_ENTRY && v.q >= Q_BANK0 && p->at < c->saves) c->saves = p->at;
            return put_cell(c, s, p->at, v, inst);
        case L_MEM:
            for (unsigned k = 0; k < 2; k++)
                if (p->pointer || p->index || s->vec_at[k] == p->base) s->vec_from[k] = NOWHERE;
            if (p->pointer) clobber(c, s);
            if (p->pointer == 1 && p->at < 2) ms_sreg_update(s, 3, 0);
            return number(c, &v, inst);
        default: return ms_problem(c, "a write to a constant", inst);
    }
}
/* Z and N after a value went through a register or a cell. */
static void flags_of_value(ms_state *s, const ms_value *v)
{
    switch (v->kind) {
        case K_CONST:
            s->f[F_Z] = flag_constant(!(v->k & 255));
            s->f[F_N] = flag_constant((v->k & 128) != 0);
            break;
        case K_NUM: s->f[F_Z] = s->f[F_N] = flag_number(); break;
        case K_ENTRY: s->f[F_Z] = s->f[F_N] = v->q < Q_BANK0 ? flag_number() : flag_poison(); break;
        case K_LO:
            s->f[F_Z] = flag_where(s, v->k, 0, T_ZERO);
            s->f[F_N] = flag_where(s, v->k, 0, T_MINUS);
            break;
        default: s->f[F_Z] = s->f[F_N] = flag_poison(); break;
    }
}
/* A value that came in and now is tested or moved on with its flags: an argument. */
static void taken(ms_code *c, const ms_value *v)
{
    if (v->kind == K_ENTRY && v->q < Q_BANK0) c->inputs |= (uint8_t)(1u << v->q);
    if (v->kind == K_NUM) c->inputs |= v->q & 15;
}
/* One more or one less. */
static ms_value stepped(const ms_state *s, const ms_value *v, int by, ms_state *out)
{
    int j;
    switch (v->kind) {
        case K_CONST: return (ms_value){K_CONST, 0, (int16_t)((v->k + by) & 255)};
        case K_LO:
            out->last_lo = (int16_t)(v->k + by);
            return (ms_value){K_LO, 0, (int16_t)(v->k + by)};
        case K_HI:
            if (hi_find(s, v->k, by, NULL, &j)) return (ms_value){K_HI, 0, (int16_t)j};
            return (ms_value){K_POISON, 0, 0};
        case K_NUM:
        case K_ENTRY: return (ms_value){K_NUM, 0, 0};
        default: return (ms_value){K_POISON, 0, 0};
    }
}
static const ms_summary *ms_called(ms_code *c, uint32_t target);
/* The runtime's jmpvec is a JMP in memory whose address the program writes: what the image has there leads out of the
 * program. A call of it is a call of the function whose address is in the two bytes after the first. */
static bool through_vector(const ms_code *c, const ms_inst *x)
{
    bool ok = true, leads = true;
    if (!c->strict || x->op != O_JSR || x->mode == M_IND || x->ctx || (x->operand >= c->start && x->operand < c->end) || is_function(c, x->operand)) return false;
    if (byte_at(c, x->operand, &ok) != 0x4c || !ok) return false;
    const unsigned lo = byte_at(c, x->operand + 1u, &ok), hi = byte_at(c, x->operand + 2u, &ok);
    byte_at(c, lo | hi << 8, &leads);
    return ok && !leads;
}
static unsigned entry_bits(const ms_value *v)
{
    return v->kind == K_ENTRY && v->q < Q_BANK0 ? 1u << v->q : v->kind == K_NUM ? v->q & 15u : 0;
}
/* Nobody knows what that function takes. cc65 pushes its address, then all arguments but the last, and loads the address from
 * under them: where it was read from says how many bytes they are, and the callee removes them. The last is in A/X, with sreg
 * where it is long: that is passed where it holds a number (the caller's own only where the body has read it as its argument:
 * cc65 saves its last parameter first). */
static bool vector_call(ms_code *c, uint32_t i, const ms_state *in, ms_summary *sum)
{
    ms_inst *x = c->insts + i;
    int sp, from[2] = {NOWHERE, NOWHERE};
    *sum = (ms_summary){true, true, true, 0, 32, 3, NULL};
    if (!pointer_of(in, in->sp, in->sp + 1, &sp)) return ms_problem(c, "the C stack pointer cannot be followed", i);
    for (unsigned k = 0; k < 4; k++)
        if (in->vec_from[k & 1] != NOWHERE && in->vec_at[k & 1] == (uint16_t)(x->operand + 1u + k / 2)) from[k / 2] = in->vec_from[k & 1];
    if (from[0] == NOWHERE || from[1] != from[0] + 1 || from[0] < sp || from[0] - sp > 20) return ms_problem(c, "a call through a pointer that is not under its arguments", i);
    sum->stack_bytes = (unsigned)(from[0] - sp);
    if (is_number(in->z) && is_number(in->z + 1) && !((entry_bits(in->z) | entry_bits(in->z + 1)) & ~(unsigned)c->inputs)) sum->inputs = 15;
    if (x->vector) sum->inputs = x->vector_sreg ? 15 : 3;
    else if (c->final) x->vector = true, x->vector_sreg = sum->inputs == 15, x->vector_bytes = (uint8_t)sum->stack_bytes;
    return true;
}
/* The state after instruction i on its way on (*next) and where it goes
 * otherwise (*other); *edges says which there are. False with a problem. */
static bool ms_step(ms_code *c, uint32_t i, const ms_state *in, ms_state *next, ms_state *other, unsigned *edges)
{
    const ms_inst *x = c->insts + i;
    ms_state *s = next;
    ms_place p;
    ms_value v, r;
    int carry, j;
    *s = *in;
    *edges = 1;
    switch (x->op) {
        case O_LDA:
        case O_LDX:
        case O_LDY:
            if (!ms_place_of(c, in, i, &p) || !ms_read(c, s, &p, &v, i)) return false;
            taken(c, &v);
            *(x->op == O_LDA ? &s->a : x->op == O_LDX ? &s->x : &s->y) = v;
            flags_of_value(s, &v);
            break;
        case O_STA:
        case O_STX:
        case O_STY:
            if (!ms_place_of(c, in, i, &p) || !ms_write(c, s, &p, x->op == O_STA ? in->a : x->op == O_STX ? in->x : in->y, i)) return false;
            break;
        case O_TAX: taken(c, &in->a), s->x = in->a, flags_of_value(s, &s->x); break;
        case O_TAY: taken(c, &in->a), s->y = in->a, flags_of_value(s, &s->y); break;
        case O_TXA: taken(c, &in->x), s->a = in->x, flags_of_value(s, &s->a); break;
        case O_TYA: taken(c, &in->y), s->a = in->y, flags_of_value(s, &s->a); break;
        case O_INX:
        case O_DEX:
        case O_INY:
        case O_DEY: {
            ms_value *reg = x->op == O_INX || x->op == O_DEX ? &s->x : &s->y;
            const ms_value was = *reg;
            if ((was.kind == K_ENTRY || was.kind == K_POISON || was.kind == K_FLAGS) && !number(c, &was, i)) return false;
            *reg = stepped(in, &was, x->op == O_INX || x->op == O_INY ? 1 : -1, s);
            flags_of_value(s, reg);
            break;
        }
        case O_INC:
        case O_DEC:
            if (!ms_place_of(c, in, i, &p) || !ms_read(c, s, &p, &v, i)) return false;
            if ((v.kind == K_ENTRY || v.kind == K_POISON || v.kind == K_FLAGS) && !number(c, &v, i)) return false;
            r = stepped(in, &v, x->op == O_INC ? 1 : -1, s);
            if (!ms_write(c, s, &p, r, i)) return false;
            flags_of_value(s, &r);
            break;
        case O_ADC:
        case O_SBC: {
            const bool subtract = x->op == O_SBC;
            if (!ms_place_of(c, in, i, &p) || !ms_read(c, s, &p, &v, i)) return false;
            carry = flag_known(in, F_C);
            const ms_value *lo = in->a.kind == K_LO ? &in->a : v.kind == K_LO && !subtract ? &v : NULL, *hi = in->a.kind == K_HI ? &in->a : v.kind == K_HI && !subtract ? &v : NULL;
            const ms_value *with = lo ? (lo == &in->a ? &v : &in->a) : hi ? (hi == &in->a ? &v : &in->a) : NULL;
            if (lo && with->kind == K_CONST && carry >= 0) {
                /* The low byte of the stack pointer and a constant: the low byte of the pointer that far on. */
                const int add = subtract ? -(with->k & 255) - (1 - carry) : (with->k & 255) + carry;
                /* Adding the complement of a number with the carry set takes the number away (subysp): the byte
                 * and the carry are the same, and the pointer meant is the one below. Were it the one above,
                 * its high byte would not fit and the pointer would not be followed. */
                const bool down = !subtract && carry == 1 && (with->k & 255) >= 128;
                s->f[F_C] = flag_where(in, lo->k, add, subtract ? T_NOBORROW : T_CARRY);
                s->a = (ms_value){K_LO, 0, (int16_t)(lo->k + add - (down ? 256 : 0))};
                s->last_lo = s->a.k;
                s->f[F_Z] = flag_where(in, s->a.k, 0, T_ZERO);
                s->f[F_N] = flag_where(in, s->a.k, 0, T_MINUS);
                s->f[F_V] = flag_poison();
                break;
            }
            if (hi && with->kind == K_CONST && (in->f[F_C].kind == FL_T || in->f[F_C].kind == FL_CONST)) {
                /* The high byte and the carry of the low one. */
                const ms_set none = {{0, 0, 0, 0}}, all = ALL_SET;
                const ms_set *on = in->f[F_C].kind == FL_T ? &in->f[F_C].on : in->f[F_C].value ? &all : &none;
                const int base = subtract ? -(with->k & 255) - 1 : (with->k & 255);
                s->a = hi_find(in, hi->k, base, on, &j) ? (ms_value){K_HI, 0, (int16_t)j} : (ms_value){K_POISON, 0, 0};
                s->f[F_C] = s->f[F_Z] = s->f[F_N] = s->f[F_V] = flag_poison();
                break;
            }
            if (!number(c, &in->a, i) || !number(c, &v, i)) return false;
            if (in->f[F_C].kind != FL_NUM && carry < 0 && c->strict) return ms_problem(c, "a carry that cannot be followed", i);
            s->a = (ms_value){K_NUM, 0, 0};
            s->f[F_C] = s->f[F_Z] = s->f[F_N] = s->f[F_V] = flag_number();
            break;
        }
        case O_AND:
        case O_ORA:
        case O_EOR:
            if (!ms_place_of(c, in, i, &p) || !ms_read(c, s, &p, &v, i) || !number(c, &in->a, i) || !number(c, &v, i)) return false;
            if (in->a.kind == K_CONST && v.kind == K_CONST) {
                /* Two known numbers (subysp makes the number to add from Y so). */
                const int a = in->a.k & 255, b = v.k & 255;
                s->a = (ms_value){K_CONST, 0, (int16_t)(x->op == O_AND ? a & b : x->op == O_ORA ? a | b : a ^ b)};
                flags_of_value(s, &s->a);
                break;
            }
            s->a = (ms_value){K_NUM, 0, 0};
            s->f[F_Z] = s->f[F_N] = flag_number();
            break;
        case O_CMP:
        case O_CPX:
        case O_CPY: {
            const ms_value *reg = x->op == O_CMP ? &in->a : x->op == O_CPX ? &in->x : &in->y;
            if (!ms_place_of(c, in, i, &p) || !ms_read(c, s, &p, &v, i)) return false;
            if (reg->kind == K_LO && v.kind == K_CONST) {
                s->f[F_C] = flag_where(in, reg->k, -(v.k & 255), T_NOBORROW);
                s->f[F_Z] = flag_where(in, reg->k, -(v.k & 255), T_ZERO);
                s->f[F_N] = flag_where(in, reg->k, -(v.k & 255), T_MINUS);
                break;
            }
            if (!number(c, reg, i) || !number(c, &v, i)) return false;
            s->f[F_C] = s->f[F_Z] = s->f[F_N] = flag_number();
            break;
        }
        case O_BIT:
            if (!ms_place_of(c, in, i, &p) || !ms_read(c, s, &p, &v, i) || !number(c, &in->a, i) || !number(c, &v, i)) return false;
            s->f[F_Z] = s->f[F_N] = s->f[F_V] = flag_number();
            break;
        case O_ASL:
        case O_LSR:
        case O_ROL:
        case O_ROR:
            if (!ms_place_of(c, in, i, &p) || !ms_read(c, s, &p, &v, i) || !number(c, &v, i)) return false;
            if ((x->op == O_ROL || x->op == O_ROR) && in->f[F_C].kind != FL_NUM && flag_known(in, F_C) < 0 && c->strict) return ms_problem(c, "a carry that cannot be followed", i);
            if (!ms_write(c, s, &p, (ms_value){K_NUM, 0, 0}, i)) return false;
            s->f[F_C] = s->f[F_Z] = s->f[F_N] = flag_number();
            break;
        case O_PHA:
        case O_PHP:
            if (in->hw >= MS_HW) return ms_problem(c, "more on the hardware stack than this follows", i);
            if (x->op == O_PHA) v = in->a;
            else {
                /* q: the flags that are something. */
                v = (ms_value){K_FLAGS, 0, 0};
                for (unsigned f = 0; f < 4; f++)
                    if (in->f[f].kind == FL_NUM || flag_known(in, f) >= 0) v.q |= (uint8_t)(1u << f);
            }
            s->hwc[s->hw++] = v;
            break;
        case O_PLA:
        case O_PLP:
            if (in->hw <= c->ctxs[x->ctx].hw) return ms_problem(c, "the hardware stack is taken from below what the routine put there", i);
            v = s->hwc[--s->hw];
            if (x->op == O_PLA) {
                taken(c, &v);
                if (v.kind == K_FLAGS && !number(c, &v, i)) return false;
                s->a = v.kind == K_FLAGS ? (ms_value){K_NUM, 0, 0} : v;
                flags_of_value(s, &s->a);
            } else {
                for (unsigned f = 0; f < 4; f++) s->f[f] = v.kind == K_FLAGS && (v.q >> f & 1) ? flag_number() : flag_poison();
            }
            break;
        case O_CLC: s->f[F_C] = flag_constant(false); break;
        case O_SEC: s->f[F_C] = flag_constant(true); break;
        case O_CLV: s->f[F_V] = flag_constant(false); break;
        case O_NOP: break;
        case O_BR: {
            const unsigned f = x->cc & 3;
            const bool when = x->cc >> 2 & 1;
            const ms_flag *flag = in->f + f;
            if (flag->kind == FL_POISON) return ms_problem(c, "a branch on a value that cannot be followed", i);
            *other = *in;
            if (flag->kind == FL_CONST) *edges = flag->value == when ? 2 : 1;
            else if (flag->kind == FL_T) {
                const ms_set on = set_and(&in->t, &flag->on, false), off = set_and(&in->t, &flag->on, true);
                other->t = when ? on : off;
                next->t = when ? off : on;
                *edges = (set_empty(&next->t) ? 0u : 1u) | (set_empty(&other->t) ? 0u : 2u);
                normalize(other);
            } else {
                /* Each way knows what the flag was (its variable holds it still). */
                *edges = 3;
                other->f[f] = flag_constant(when);
                next->f[f] = flag_constant(!when);
            }
            break;
        }
        case O_JMP:
        case O_JSR: {
            if (x->mode == M_IND) return ms_problem(c, "a jump through memory", i);
            const bool inside = x->ctx == 0 && x->operand >= c->start && x->operand < c->end && x->operand != c->start, vector = through_vector(c, x);
            if (!vector && (inside || !is_function(c, x->operand))) {
                /* Its own code, or a routine of the runtime that is followed here. */
                *edges = x->op == O_JMP ? 2 : 1;
                if (x->op == O_JMP) *other = *in;
                break;
            }
            ms_summary unknown;
            if (vector && !vector_call(c, i, in, &unknown)) return false;
            const ms_summary *sum = vector ? &unknown : ms_called(c, x->operand);
            int sp;
            if (!sum) return false;
            if (!sum->complete) return ms_problem(c, sum->problem ? sum->problem : "a called function that cannot be followed", i);
            if (!pointer_of(in, in->sp, in->sp + 1, &sp)) return ms_problem(c, "the C stack pointer cannot be followed", i);
            for (unsigned k = 0; k < sum->stack_bytes; k++) {
                const int cell = find_cell(in, sp + (int)k);
                if (cell < 0) continue;
                if (!number(c, &in->cell[cell].v, i)) return false;
            }
            for (unsigned q = 0; q < 4; q++) {
                const ms_value *reg = q == Q_A ? &in->a : q == Q_X ? &in->x : in->z + Z_SREG + (q - Q_SREG0);
                if (!(sum->inputs >> q & 1)) continue;
                if (!number(c, reg, i)) return false;
            }
            const ms_value nothing = {K_POISON, 0, 0}, made = {K_NUM, 0, 0};
            clobber(c, s);
            s->sp[0] = (ms_value){K_LO, 0, (int16_t)(sp + (int)sum->stack_bytes)};
            s->sp[1] = (ms_value){K_HI, 0, (int16_t)(sp + (int)sum->stack_bytes)};
            s->a = s->x = sum->result ? made : nothing;
            s->wrote = 3;
            s->y = nothing;
            for (unsigned k = 0; k < MS_ZP; k++)
                if (k < 2) s->z[k] = sum->result == 32 ? made : nothing;
                else if (k < Z_REGBANK || !sum->keeps) s->z[k] = nothing;
            s->fresh = (uint8_t)(1u << (sum->result == 32 ? vector ? 7 : 3 : 0));
            s->vec_from[0] = s->vec_from[1] = s->a_from = NOWHERE;
            for (unsigned f = 0; f < 4; f++) s->f[f] = flag_poison();
            /* A jump to a function is its call and the return: of the function (4), or of the routine that jumps. */
            if (x->op == O_JMP && in->hw != c->ctxs[x->ctx].hw) return ms_problem(c, "a routine returns with its own bytes on the hardware stack", i);
            *edges = !sum->returns ? 0 : x->op == O_JSR ? 1 : x->ctx ? 2 : 4;
            if (*edges == 2) {
                normalize(s);
                *other = *s;
            }
            break;
        }
        case O_RTS:
            if (in->hw != c->ctxs[x->ctx].hw) return ms_problem(c, "a routine returns with its own bytes on the hardware stack", i);
            *edges = x->ctx ? 2 : 4;
            if (x->ctx) *other = *in;
            break;
        default: return ms_problem(c, "an instruction this decompiler does not describe", i);
    }
    if (x->op == O_LDA) s->a_from = p.where == L_FRAME && !p.index ? (int16_t)p.at : NOWHERE;
    if (x->op == O_STA && p.where == L_MEM && !p.index && !p.pointer && s->a_from != NOWHERE) {
        s->vec_at[0] = s->vec_at[1], s->vec_from[0] = s->vec_from[1];
        s->vec_at[1] = p.base, s->vec_from[1] = s->a_from;
    }
    switch (x->op) {
        case O_LDA:
        case O_TXA:
        case O_TYA:
        case O_PLA:
        case O_ADC:
        case O_SBC:
        case O_AND:
        case O_ORA:
        case O_EOR:
            next->wrote |= 1;
            if (x->op != O_LDA) next->a_from = NOWHERE;
            break;
        case O_ASL:
        case O_LSR:
        case O_ROL:
        case O_ROR:
            if (x->mode == M_ACC) next->wrote |= 1, next->a_from = NOWHERE;
            break;
        case O_LDX:
        case O_TAX:
        case O_INX:
        case O_DEX: next->wrote |= 2; break;
        default: break;
    }
    normalize(next);
    return true;
}

/* ---- the walk ---------------------------------------------------------------- */
static bool merge_value(ms_code *c, ms_value *t, const ms_value *s, const ms_set *tt, const ms_set *ts)
{
    if (t->kind == s->kind && t->q == s->q && t->k == s->k) return false;
    if (t->kind == K_POISON) return false;
    const bool plain_t = t->kind == K_NUM || t->kind == K_CONST || (t->kind == K_ENTRY && t->q < Q_BANK0), plain_s = s->kind == K_NUM || s->kind == K_CONST || (s->kind == K_ENTRY && s->q < Q_BANK0);
    if (plain_t && plain_s) {
        /* A number, which on some way is what came in: a parameter once it is read (q says which). */
        const uint8_t may = (uint8_t)((t->kind == K_ENTRY ? 1u << t->q : t->kind == K_NUM ? t->q : 0) | (s->kind == K_ENTRY ? 1u << s->q : s->kind == K_NUM ? s->q : 0));
        const bool changed = t->kind != K_NUM || t->q != may;
        *t = (ms_value){K_NUM, may, 0};
        return changed;
    }
    if ((t->kind == K_CONST && s->kind == K_LO) || (t->kind == K_LO && s->kind == K_CONST)) {
        /* A known number that is the stack pointer's low byte on its way (where a branch said what that is). */
        const ms_value *known = t->kind == K_CONST ? t : s, *low = t->kind == K_CONST ? s : t;
        const ms_set *on = t->kind == K_CONST ? tt : ts;
        bool same = true;
        for (unsigned v = 0; v < 256 && same; v++)
            if (set_has(on, v) && ((v + (unsigned)low->k) & 255) != (unsigned)(known->k & 255)) same = false;
        if (same) {
            const bool changed = t->kind != K_LO;
            *t = *low;
            return changed;
        }
    }
    if (t->kind == K_FLAGS && s->kind == K_FLAGS) {
        const bool changed = (t->q & s->q) != t->q;
        t->q &= s->q;
        return changed;
    }
    if (t->kind == K_HI && s->kind == K_HI) {
        /* One high byte under two names, each right on its own path. */
        const int both[2] = {t->k, s->k};
        for (unsigned n = 0; n < 2; n++)
            if (hi_is(tt, both[n], t->k, 0, NULL) && hi_is(ts, both[n], s->k, 0, NULL)) {
                const bool changed = t->k != both[n];
                t->k = (int16_t)both[n];
                return changed;
            }
    }
    const bool address_t = t->kind == K_LO || t->kind == K_HI, address_s = s->kind == K_LO || s->kind == K_HI;
    if (c->space.memory && (plain_t || address_t) && (plain_s || address_s)) {
        /* An address and a number, or two addresses: a number, if it is read. */
        uint8_t may = 0;
        for (unsigned n = 0; n < 2; n++) {
            const ms_value *v = n ? s : t;
            if (v->kind == K_ENTRY) may |= (uint8_t)(1u << v->q);
            else if (v->kind == K_NUM) may |= v->q;
            else if (v->kind == K_LO || v->kind == K_HI) {
                may |= v->k >= 0 ? Q_ABOVE : Q_NEAR;
                if (v->k < c->mixed) c->mixed = v->k;
            }
        }
        const bool changed = t->kind != K_NUM || t->q != may;
        *t = (ms_value){K_NUM, may, 0};
        return changed;
    }
    *t = (ms_value){K_POISON, 0, 0};
    return true;
}
static bool merge_flag(ms_flag *t, const ms_flag *s, const ms_set *tt, const ms_set *ts)
{
    if (t->kind == FL_POISON) return false;
    if ((t->kind == FL_NUM || t->kind == FL_CONST) && (s->kind == FL_NUM || s->kind == FL_CONST)) {
        if (t->kind == FL_NUM || (s->kind == FL_CONST && s->value == t->value)) return false;
        *t = flag_number();
        return true;
    }
    if (t->kind == FL_T && s->kind == FL_T) {
        /* A set on each path, restricted to the path's own: where the paths share a value they must agree. */
        const ms_set a = set_and(&t->on, ts, false), b = set_and(&s->on, tt, false);
        if (set_same(&a, &b)) {
            ms_set all;
            for (unsigned i = 0; i < 4; i++) all.w[i] = t->on.w[i] | s->on.w[i];
            const bool changed = !set_same(&all, &t->on);
            t->on = all;
            return changed;
        }
    }
    *t = flag_poison();
    return true;
}
/* The state `s` comes to the instruction too. */
static bool ms_merge(ms_code *c, ms_state *t, const ms_state *s, uint32_t inst)
{
    bool changed = false;
    if (!t->reached) {
        *t = *s;
        t->reached = true;
        return true;
    }
    if (t->hw != s->hw) {
        ms_problem(c, "the hardware stack differs where two paths meet", inst);
        return false;
    }
    changed |= merge_value(c, &t->a, &s->a, &t->t, &s->t);
    changed |= merge_value(c, &t->x, &s->x, &t->t, &s->t);
    changed |= merge_value(c, &t->y, &s->y, &t->t, &s->t);
    for (unsigned k = 0; k < 2; k++) changed |= merge_value(c, t->sp + k, s->sp + k, &t->t, &s->t);
    for (unsigned k = 0; k < MS_ZP; k++) changed |= merge_value(c, t->z + k, s->z + k, &t->t, &s->t);
    for (int k = 0; k < t->hw; k++) changed |= merge_value(c, t->hwc + k, s->hwc + k, &t->t, &s->t);
    for (unsigned k = 0; k < 4; k++) changed |= merge_flag(t->f + k, s->f + k, &t->t, &s->t);
    const ms_value plain = {K_NUM, 0, 0};
    for (unsigned k = 0; k < t->held;) {
        const int m = find_cell(s, t->cell[k].at);
        changed |= merge_value(c, &t->cell[k].v, m >= 0 ? &s->cell[m].v : &plain, &t->t, &s->t);
        if (t->cell[k].v.kind == K_NUM && !t->cell[k].v.q) t->cell[k] = t->cell[--t->held];
        else k++;
    }
    for (unsigned k = 0; k < s->held; k++)
        if (find_cell(t, s->cell[k].at) < 0) {
            ms_value v = plain;
            merge_value(c, &v, &s->cell[k].v, &t->t, &s->t);
            const bool kept = v.kind != K_NUM || v.q;
            if (kept && t->held < MS_CELLS) t->cell[t->held].at = s->cell[k].at, t->cell[t->held++].v = v, changed = true;
            else if (kept) {
                ms_problem(c, "more kept values on the C stack than this follows", inst);
                return false;
            }
        }
    if (t->a_from != s->a_from && t->a_from != NOWHERE) t->a_from = NOWHERE, changed = true;
    for (unsigned k = 0; k < 2; k++)
        if ((t->vec_from[k] != s->vec_from[k] || t->vec_at[k] != s->vec_at[k]) && t->vec_from[k] != NOWHERE) t->vec_from[k] = NOWHERE, changed = true;
    if (s->fresh & ~t->fresh) t->fresh |= s->fresh, changed = true;
    if (s->wrote & ~t->wrote) t->wrote |= s->wrote, changed = true;
    for (unsigned i = 0; i < 4; i++)
        if (s->t.w[i] & ~t->t.w[i]) t->t.w[i] |= s->t.w[i], changed = true;
    return changed;
}
/* The runtime's routines take Y as an index into the C stack, and the
 * compiler loads it on each of two ways before they meet. Where a state comes
 * with another known number in Y than the one that came first, the instruction
 * is followed once more for it (up to four times), until Y is the same again. */
static uint32_t ms_variant(ms_code *c, uint32_t to, const ms_state *s, uint32_t from)
{
    if (s->y.kind != K_CONST) return to;
    for (unsigned n = 0;; n++) {
        const ms_state *t = c->states + to;
        if (!t->reached || t->y.kind != K_CONST || t->y.k == s->y.k || n == 3) return to;
        if (c->insts[to].variant == UINT32_MAX) {
            if (c->count == c->capacity || (c->budget && !*c->budget)) {
                ms_problem(c, "more code than this follows", from);
                return UINT32_MAX;
            }
            if (c->budget) --*c->budget;
            ms_inst x = c->insts[to];
            x.edges = x.pick = 0;
            x.next = x.other = x.variant = UINT32_MAX;
            x.copy = true;
            c->insts[c->count] = x;
            memset(c->states + c->count, 0, sizeof(*c->states));
            c->insts[to].variant = (uint32_t)c->count;
            return (uint32_t)c->count++;
        }
        to = c->insts[to].variant;
    }
}
static void ms_enqueue(ms_code *c, uint32_t i)
{
    if (c->queued[i]) return;
    c->queued[i] = 1;
    c->queue[c->queue_count++] = i;
}
/* Is the instruction a call of a C function (and not code followed here)? */
static bool is_call(const ms_code *c, const ms_inst *x)
{
    if ((x->op != O_JMP && x->op != O_JSR) || x->mode == M_IND) return false;
    if (through_vector(c, x)) return true;
    const bool inside = x->ctx == 0 && x->operand >= c->start && x->operand < c->end && x->operand != c->start;
    return !inside && is_function(c, x->operand);
}
/* Where the instruction goes on (which 1) or otherwise (which 2). */
static uint32_t ms_successor(ms_code *c, uint32_t i, unsigned which, const ms_state *state)
{
    ms_inst *x = c->insts + i;
    uint32_t *slot = which == 1 ? &x->next : &x->other;
    if (*slot != UINT32_MAX) return *slot;
    uint16_t ctx = x->ctx;
    uint32_t pc = x->pc + length_of(x);
    if (which == 1 && x->op == O_JSR && !is_call(c, x)) {
        const ms_ctx *up = c->ctxs + x->ctx;
        if (up->depth >= 12 || c->ctx_count == c->ctx_capacity) {
            ms_problem(c, "calls nested deeper than this follows", i);
            return UINT32_MAX;
        }
        c->ctxs[c->ctx_count] = (ms_ctx){x->ctx, (uint16_t)(x->pc + 3), x->ctx ? up->root : x->pc, state->hw, (uint8_t)(up->depth + 1)};
        ctx = (uint16_t)c->ctx_count++;
        pc = x->operand;
    } else if (which == 2) {
        if (x->op == O_RTS || (x->op == O_JMP && is_call(c, x))) pc = c->ctxs[x->ctx].ret_pc, ctx = c->ctxs[x->ctx].parent;
        else pc = x->operand;
    }
    const uint32_t to = ms_instance(c, ctx, pc, i);
    c->insts[i].next = which == 1 ? to : c->insts[i].next; /* insts does not move: its room is given at the start. */
    if (which == 2) c->insts[i].other = to;
    return to;
}
static bool ms_return(ms_code *c, uint32_t i, const ms_state *s)
{
    int sp;
    if (s->hw) return ms_problem(c, "the function returns with bytes on the hardware stack", i);
    if (!pointer_of(s, s->sp, s->sp + 1, &sp)) return ms_problem(c, "the C stack pointer cannot be followed", i);
    if (sp < 0 || sp > 64) return ms_problem(c, "the function leaves the C stack lower than it found it", i);
    if (c->stack_bytes >= 0 && c->stack_bytes != sp) return ms_problem(c, "the returns take different amounts from the C stack", i);
    c->stack_bytes = sp;
    const bool numbers = is_number(&s->a) && is_number(&s->x);
    if (!numbers) c->ax_numbers = false;
    else if (s->wrote) c->ax_made = true;
    const ms_value *left[4] = {&s->a, &s->x, s->z, s->z + 1};
    for (unsigned k = 0; k < 4; k++) {
        if (k >= 2 && !is_number(left[k])) c->sreg_numbers = false;
        if (left[k]->kind == K_ENTRY && left[k]->q < Q_BANK0) c->entry_left |= (uint8_t)(1u << left[k]->q);
        if (left[k]->kind == K_NUM) c->entry_left |= left[k]->q & 15;
    }
    if (s->fresh & (1u << 3)) c->sreg_fresh = true;
    if (s->fresh & (1u << 7)) c->sreg_maybe = true;
    for (unsigned q = 0; q < 6; q++)
        if (s->z[Z_REGBANK + q].kind != K_ENTRY || s->z[Z_REGBANK + q].q != Q_BANK0 + q) {
            c->keeps = false;
            if (c->strict) return ms_problem(c, "a register variable of the caller is not given back", i);
        }
    c->returns = true;
    return true;
}
static void ms_free(ms_code *c)
{
    free(c->insts);
    free(c->states);
    free(c->ctxs);
    free(c->map);
    free(c->queue);
    free(c->queued);
    memset(c, 0, sizeof(*c));
}
/* Follows the code from start. False with c->problem set, or with none when memory ran out. */
static bool ms_open(ms_code *c, const xdc_m65_program *program, uint32_t start, uint32_t end, bool strict, size_t capacity, const ms_link *chain, unsigned *budget, ms_room space)
{
    memset(c, 0, sizeof(*c));
    c->space = space;
    c->highest = INT16_MIN;
    c->lowest = c->mixed = c->saves = 0;
    c->program = program;
    c->start = start;
    c->end = end;
    c->strict = strict;
    c->chain = chain;
    c->budget = budget;
    c->capacity = capacity;
    c->ctx_capacity = capacity / 4 + 16;
    c->map_size = capacity * 2 + 1;
    c->insts = malloc(capacity * sizeof(*c->insts));
    c->states = malloc(capacity * sizeof(*c->states));
    c->ctxs = malloc(c->ctx_capacity * sizeof(*c->ctxs));
    c->map = malloc(c->map_size * sizeof(*c->map));
    c->queue = malloc(capacity * sizeof(*c->queue));
    c->queued = calloc(capacity, 1);
    if (!c->insts || !c->states || !c->ctxs || !c->map || !c->queue || !c->queued) return false;
    memset(c->map, 0xff, c->map_size * sizeof(*c->map));
    c->ctxs[0] = (ms_ctx){0, 0, (uint16_t)start, 0, 0};
    c->ctx_count = 1;
    c->stack_bytes = -1;
    c->ax_numbers = c->sreg_numbers = c->keeps = true;
    c->top_read = -1;
    ms_state *first = malloc(3 * sizeof(*first)), *next = first ? first + 1 : NULL, *other = first ? first + 2 : NULL;
    if (!first) return false;
    memset(first, 0, sizeof(*first));
    const ms_value nothing = {K_POISON, 0, 0};
    first->reached = true;
    first->fresh = 1u << 0;
    first->a = (ms_value){K_ENTRY, Q_A, 0};
    first->x = (ms_value){K_ENTRY, Q_X, 0};
    first->y = nothing;
    first->sp[0] = (ms_value){K_LO, 0, 0};
    first->sp[1] = (ms_value){K_HI, 0, 0};
    for (unsigned k = 0; k < MS_ZP; k++) first->z[k] = k < 2 ? (ms_value){K_ENTRY, (uint8_t)(Q_SREG0 + k), 0} : k >= Z_REGBANK ? (ms_value){K_ENTRY, (uint8_t)(Q_BANK0 + k - Z_REGBANK), 0} : nothing;
    for (unsigned k = 0; k < 4; k++) first->f[k] = flag_poison();
    first->a_from = first->vec_from[0] = first->vec_from[1] = NOWHERE;
    first->t = ALL_SET;
    const uint32_t entry = ms_instance(c, 0, start, UINT32_MAX);
    bool ok = entry != UINT32_MAX;
    if (ok) {
        c->states[entry] = *first;
        ms_enqueue(c, entry);
    }
    size_t steps = 0;
    while (ok && c->queue_count) {
        const uint32_t i = c->queue[--c->queue_count];
        unsigned edges = 0;
        c->queued[i] = 0;
        *first = c->states[i];
        if (++steps > capacity * 40) {
            ok = ms_problem(c, "code that does not settle", i);
            break;
        }
        /* What cannot be followed yet may be followed once every path has come: the last pass says. */
        if (!ms_step(c, i, first, next, other, &edges)) {
            c->problem = NULL;
            continue;
        }
        for (unsigned which = 1; which <= 2; which++) {
            if (!(edges & which)) continue;
            uint32_t to = ms_successor(c, i, which, first);
            if (to != UINT32_MAX) to = ms_variant(c, to, which == 1 ? next : other, i);
            if (to == UINT32_MAX) {
                c->problem = NULL;
                continue;
            }
            if (ms_merge(c, c->states + to, which == 1 ? next : other, to)) ms_enqueue(c, to);
            c->problem = NULL;
        }
    }
    /* The last pass: every instruction that is reached once more, with what came to it. */
    c->final = true;
    c->low = c->lowest = c->saves = 0;
    c->highest = INT16_MIN;
    c->escapes = false;
    c->queue_count = 0;
    memset(c->queued, 0, c->capacity);
    if (ok) c->queued[entry] = 1, c->queue[c->queue_count++] = entry;
    while (ok && c->queue_count) {
        const uint32_t i = c->queue[--c->queue_count];
        uint32_t ways[2] = {UINT32_MAX, UINT32_MAX};
        unsigned edges = 0;
        int sp;
        *first = c->states[i];
        if (pointer_of(first, first->sp, first->sp + 1, &sp) && sp < c->low) c->low = sp;
        if (!ms_step(c, i, first, next, other, &edges)) {
            ok = false;
            break;
        }
        c->insts[i].edges = (uint8_t)edges;
        for (unsigned which = 1; ok && which <= 2; which++) {
            if (!(edges & which)) continue;
            uint32_t to = ms_successor(c, i, which, first);
            if (to != UINT32_MAX) to = ms_variant(c, to, which == 1 ? next : other, i);
            /* Nothing new comes anywhere now; what could not be put together says so here. */
            if (to == UINT32_MAX) ok = false;
            else if (ms_merge(c, c->states + to, which == 1 ? next : other, to)) ok = ms_problem(c, "code that does not settle", i);
            if (c->problem) ok = false;
            ways[which - 1] = to;
            if (ok && !c->queued[to]) c->queued[to] = 1, c->queue[c->queue_count++] = to;
        }
        /* The ways as they are now, for the reader of the code. */
        if (ok && (edges & 1)) c->insts[i].next = ways[0];
        if (ok && (edges & 2)) c->insts[i].other = ways[1];
        if (ok && (edges & 1) && pointer_of(next, next->sp, next->sp + 1, &sp) && sp < c->low) c->low = sp;
        if (ok && (edges & 4)) ok = ms_return(c, i, next);
    }
    /* What an earlier round reached and this one does not is no code of the function. */
    for (uint32_t i = 0; ok && i < c->count; i++)
        if (!c->queued[i]) c->states[i].reached = false;
    free(first);
    if (ok && !c->problem) {
        /* A result is what the body made: in A/X, or in sreg above A/X as they came (a value widened). */
        /* What a function nobody knows left in sreg is a result where the other returns have made one there too. */
        const bool wide = c->sreg_numbers && (c->sreg_fresh || (c->sreg_maybe && !(c->entry_left & 12 & ~c->inputs)));
        c->result = c->returns && c->ax_numbers && (c->ax_made || wide) ? (wide ? 32 : 16) : 0;
        if (c->result) c->inputs |= c->entry_left & 3;
        if (c->result == 32) c->inputs |= c->entry_left & 12;
        if (!c->returns) c->stack_bytes = 0;
        if (c->strict && c->top_read >= c->stack_bytes) ok = ms_problem(c, "the function reads the C stack above what it removes", entry);
        if (ok && c->low < XDC_M65_FRAME_LOW) ok = ms_problem(c, "a frame larger than this follows", entry);
    }
    return ok && !c->problem;
}
static ms_summary summary_of(const ms_code *c, bool ok)
{
    ms_summary s = {ok, false, false, 0, 0, 0, ok ? NULL : c->problem};
    if (ok) s.returns = c->returns, s.keeps = c->keeps, s.stack_bytes = (unsigned)c->stack_bytes, s.result = c->result, s.inputs = c->inputs & 15;
    return s;
}
static bool same_summary(const ms_summary *a, const ms_summary *b)
{
    return a->complete == b->complete && a->returns == b->returns && a->keeps == b->keeps && a->stack_bytes == b->stack_bytes && a->result == b->result && a->inputs == b->inputs;
}
/* Follows a function until what it says of itself no longer changes (it may call itself). The code is
 * left open in *c for the caller to read and to free. False without a problem: no memory. */
static bool ms_settle(ms_code *c, const xdc_m65_program *program, uint32_t start, uint32_t end, bool strict, size_t capacity, const ms_link *up, unsigned *budget, ms_room space, ms_summary *out)
{
    ms_link link = {start, {true, false, true, 0, 0, 0, NULL}, false, up};
    for (unsigned round = 0;; round++) {
        const bool ok = ms_open(c, program, start, end, strict, capacity, &link, budget, space);
        if (!ok && !c->problem) return false;
        const ms_summary now = summary_of(c, ok);
        const bool same = same_summary(&now, &link.provisional);
        link.provisional = now;
        if (!ok || !link.cyclic || same) break;
        if (round == 8) {
            link.provisional.complete = false;
            link.provisional.problem = c->problem = "a function that calls itself and does not settle";
            break;
        }
        ms_free(c);
    }
    *out = link.provisional;
    /* The code stays open for its reader, which may ask again what it calls. */
    c->self = link;
    c->self.up = NULL;
    c->chain = &c->self;
    return true;
}
static bool ms_function(ms_code *c, const xdc_m65_program *program, uint32_t start, uint32_t end, bool strict, size_t capacity, const ms_link *up, unsigned *budget, ms_summary *out)
{
    ms_room space = {false, 0, 0};
    if (!ms_settle(c, program, start, end, strict, capacity, up, budget, space, out)) return false;
    if (!strict || (out->complete && !c->escapes)) return true;
    /* Once more with the function's own C stack as memory, until what is named of it is in that. */
    const char *first = c->problem;
    const uint32_t first_inst = c->problem_inst;
    space = (ms_room){true, c->lowest, c->saves};
    for (unsigned round = 0; round < 8; round++) {
        ms_free(c);
        if (!ms_settle(c, program, start, end, strict, capacity, up, budget, space, out)) return false;
        const char *problem = c->problem;
        if (out->complete && c->lowest >= space.room && c->saves >= space.top) {
            if (c->escapes && c->highest < space.top) return true;
            problem = c->highest >= 0 ? "the address of an argument is used as a number" : "the address of a local is used as a number";
        } else if (out->complete || c->lowest < space.room || c->saves < space.top) {
            if (c->lowest < space.room) space.room = c->lowest;
            if (c->saves < space.top) space.top = c->saves;
            if (round < 7) continue;
            problem = "the address of a local is used as a number";
        }
        c->problem = first ? first : problem;
        if (first) c->problem_inst = first_inst;
        break;
    }
    out->complete = false;
    out->problem = c->problem;
    return true;
}
static const ms_summary *ms_called(ms_code *c, uint32_t target)
{
    for (const ms_link *link = c->chain; link; link = link->up)
        if (link->start == target) {
            /* It is being followed: what is known of it so far. */
            for (ms_link *between = (ms_link *)c->chain; between; between = (ms_link *)between->up) {
                between->cyclic = true;
                if (between == link) break;
            }
            return &link->provisional;
        }
    for (size_t k = 0; k < c->called_count; k++)
        if (c->called[k].target == target) return &c->called[k].sum;
    if (c->called_count == 64) {
        ms_problem(c, "more called functions than this follows", 0);
        return NULL;
    }
    ms_code *callee = malloc(sizeof(*callee));
    if (!callee) return NULL;
    ms_summary sum;
    const bool ok = ms_function(callee, c->program, target, target, false, 8192, c->chain, c->budget, &sum);
    ms_free(callee);
    free(callee);
    if (!ok) return NULL;
    /* What was found while a function up the chain was only half known holds for this walk; the next has its own. */
    c->called[c->called_count].target = target;
    c->called[c->called_count].sum = sum;
    return &c->called[c->called_count++].sum;
}
/* The parameters: the cells of the C stack from the highest down, then A/X and sreg where the body reads them. */
static void ms_signature(const ms_code *c, xdc_m65_signature *out)
{
    memset(out, 0, sizeof(*out));
    out->stack_bytes = (unsigned)c->stack_bytes;
    for (unsigned k = 0; k < (out->stack_bytes + 1) / 2; k++) out->where[out->count++] = XDC_M65_IN_STACK;
    if (c->inputs & 3) out->where[out->count++] = XDC_M65_IN_AX;
    if (c->inputs & 12) out->where[out->count++] = XDC_M65_IN_SREG;
    out->result = c->result;
    out->complete = true;
}
static const char *ms_fits(const ms_code *c)
{
    if ((unsigned)(c->stack_bytes + 1) / 2 + ((c->inputs & 3) != 0) + ((c->inputs & 12) != 0) > 16) return "more parameters than this follows";
    return NULL;
}
static bool body_extent(const xdc_m65_image *body, uint32_t *start, uint32_t *end)
{
    if (!body || !body->code || !body->size || body->address < XDC_M65_MEMORY || body->address - XDC_M65_MEMORY > 0xffff || body->size > 0x10000 - (size_t)(body->address - XDC_M65_MEMORY)) return false;
    *start = (uint32_t)(body->address - XDC_M65_MEMORY);
    *end = *start + (uint32_t)body->size;
    return true;
}
uint64_t xdc_m65_preserved(void)
{
    return 0;
}
const char *const xdc_m65_register_names[16] = {"AX", "X", "Y", "A", "SP", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"};
enum { MS_CAPACITY = 24000, MS_BUDGET = 400000 };
bool xdc_m65_own_scan(const xdc_m65_program *program, const xdc_m65_image *body, xdc_x86_callee_contract *own, xdc_m65_signature *signature)
{
    uint32_t start, end;
    unsigned budget = MS_BUDGET;
    ms_summary sum;
    memset(own, 0, sizeof(*own));
    if (signature) memset(signature, 0, sizeof(*signature));
    if (!body_extent(body, &start, &end)) return true;
    ms_code *c = malloc(sizeof(*c));
    if (!c) return false;
    if (!ms_function(c, program, start, end, true, MS_CAPACITY, NULL, &budget, &sum)) {
        ms_free(c);
        free(c);
        return false;
    }
    const bool ok = sum.complete && !ms_fits(c);
    own->complete = ok;
    own->path_lost = !ok;
    if (ok) {
        xdc_m65_signature mine;
        ms_signature(c, &mine);
        own->stack_slots = mine.count;
        for (unsigned j = 0; j < own->stack_slots; j++) own->stack_bits[j] = 16;
        own->integer_slots = (1u << own->stack_slots) - 1;
        own->returns = c->returns;
        own->result_bits = !mine.result ? 0 : mine.result == 32 ? 64 : 32;
        own->stack_pop_known = true;
        own->gpr_written = 0x4f;
        if (signature) *signature = mine;
    }
    ms_free(c);
    free(c);
    return true;
}
static void call_of(uint32_t target, const ms_summary *sum, xdc_m65_call *call)
{
    memset(call, 0, sizeof(*call));
    call->target = (uint64_t)XDC_M65_MEMORY + target;
    call->stack_bytes = sum->stack_bytes;
    call->ax = (sum->inputs & 3) != 0;
    call->sreg = (sum->inputs & 12) != 0;
    call->returns = sum->returns;
    call->keeps = sum->keeps;
    call->result_bits = sum->returns ? sum->result : 0;
    for (unsigned k = 0; k < (sum->stack_bytes + 1) / 2; k++) {
        call->where[call->count] = XDC_M65_IN_STACK;
        call->bits[call->count++] = (sum->stack_bytes & 1) && k == sum->stack_bytes / 2 ? 8 : 16;
    }
    if (call->ax) call->where[call->count] = XDC_M65_IN_AX, call->bits[call->count++] = 16;
    if (call->sreg) call->where[call->count] = XDC_M65_IN_SREG, call->bits[call->count++] = 16;
}
/* What the call is known by: its function, or through a pointer the place of the call, beyond all memory. */
static uint32_t call_key(const ms_code *c, uint32_t i)
{
    return c->insts[i].vector ? XDC_M65_INDIRECT + c->insts[i].pc : c->insts[i].operand;
}
/* The C functions the walk has called, each once. */
static bool ms_collect(const ms_code *c, xdc_m65_call *calls, size_t capacity, size_t *count, const char **problem)
{
    *count = 0;
    for (uint32_t i = 0; i < c->count; i++) {
        const ms_inst *x = c->insts + i;
        const ms_summary *sum = NULL;
        bool seen = false;
        if (!c->states[i].reached || !is_call(c, x)) continue;
        for (size_t k = 0; k < *count; k++) {
            if (calls[k].target != (uint64_t)XDC_M65_MEMORY + call_key(c, i)) continue;
            seen = true;
            if (x->vector && (calls[k].stack_bytes != x->vector_bytes || calls[k].sreg != x->vector_sreg)) {
                *problem = "a call through a pointer with different arguments on different ways";
                return false;
            }
        }
        if (seen) continue;
        for (const ms_link *link = c->chain; link && !sum; link = link->up)
            if (link->start == x->operand) sum = &link->provisional;
        for (size_t k = 0; k < c->called_count && !sum; k++)
            if (c->called[k].target == x->operand) sum = &c->called[k].sum;
        const ms_summary unknown = {true, true, true, x->vector_bytes, 32, x->vector_sreg ? 15 : 3, NULL};
        if (x->vector) sum = &unknown;
        if (!sum || !sum->complete || (sum->stack_bytes + 1) / 2 + 2 > 16) {
            *problem = !sum || sum->complete ? "a called function with more arguments than this follows" : sum->problem ? sum->problem : "a called function that cannot be followed";
            return false;
        }
        if (*count == capacity) {
            *problem = "more called functions than this follows";
            return false;
        }
        call_of(call_key(c, i), sum, calls + *count);
        if (x->vector) {
            /* Its first argument is the address of the function. */
            xdc_m65_call *call = calls + *count;
            memmove(call->where + 1, call->where, call->count);
            memmove(call->bits + 1, call->bits, call->count++);
            call->where[0] = XDC_M65_IN_VECTOR, call->bits[0] = 16;
            call->indirect = true, call->vector = (uint16_t)(x->operand + 1u);
        }
        ++*count;
    }
    return true;
}
bool xdc_m65_calls(const xdc_m65_program *program, const xdc_m65_image *body, xdc_m65_call *calls, size_t capacity, size_t *count, const char **problem)
{
    uint32_t start, end;
    unsigned budget = MS_BUDGET;
    ms_summary sum;
    *count = 0;
    *problem = NULL;
    if (!body_extent(body, &start, &end)) return true;
    ms_code *c = malloc(sizeof(*c));
    if (!c) return false;
    if (!ms_function(c, program, start, end, true, MS_CAPACITY, NULL, &budget, &sum)) {
        ms_free(c);
        free(c);
        return false;
    }
    /* What the walk itself could not follow is the lifter's to say, with the place. */
    const bool ok = !sum.complete || ms_collect(c, calls, capacity, count, problem);
    if (!sum.complete) *count = 0;
    ms_free(c);
    free(c);
    return ok;
}

/* ---- lifting -------------------------------------------------------------- */
typedef struct ms_lifter {
    const xdc_m65_input *input;
    xdc_ir_graph *g;
    xxdecompiler_result *result;
    ms_code c;
    xdc_m65_call calls[64];
    size_t call_count;
    uint32_t *blocks; /* By instruction: its block, where it starts one. */
    uint32_t *order;  /* The instructions that are lifted, in the order they are. */
    size_t order_count;
    uint8_t *live, *mark[2];
    uint32_t *preds;
    uint32_t current, sequence;
    uint64_t address; /* Of the block being written. */
    xdc_ir_id stack;  /* The incoming stack pointer (of the x86 frame the arguments come in). */
    xdc_m65_signature signature;
    xdc_ir_id *shadow; /* By variable: its value in the block being written, once read or written there. */
    ms_state before, next, other;
    int32_t low, high; /* The bytes of the C stack that are variables. */
} ms_lifter;
enum { V_X = 1, V_Y = 2, V_A = 3 };
static xdc_ir_id vread(ms_lifter *l, unsigned variable)
{
    if (variable >= l->g->variable_count) return XDC_IR_NONE;
    if (l->shadow[variable] == XDC_IR_NONE) l->shadow[variable] = xdc_ir_read(l->g, variable);
    return l->shadow[variable];
}
static bool vwrite(ms_lifter *l, unsigned variable, xdc_ir_id value)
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
/* The function's own instruction an instruction belongs to: itself, or the call that led to it. */
static uint32_t where_of(const ms_code *c, uint32_t i)
{
    if (i >= c->count) return c->start;
    const ms_inst *x = c->insts + i;
    if (x->ctx) return c->ctxs[x->ctx].root;
    return x->pc >= c->start && x->pc < c->end ? x->pc : c->start;
}
static bool i_error(ms_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint32_t where)
{
    const uint64_t address = (uint64_t)XDC_M65_MEMORY + where;
    xdc_fail(l->result, status, (uint32_t)(address - l->input->base.address), "6502: %s", message);
    if (l->result) {
        xxdecompiler_diagnostic_detail *detail = &l->result->detail;
        snprintf(detail->phase, sizeof(detail->phase), "m65-lifting");
        snprintf(detail->category, sizeof(detail->category), "%s", category);
        if (address >= l->input->base.address && address - l->input->base.address < l->input->base.code_size) {
            detail->has_instruction = true;
            detail->instruction_address = address;
        }
    }
    return false;
}
static bool i_refuse(ms_lifter *l, const char *message)
{
    return i_error(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", message, where_of(&l->c, l->current));
}
static xdc_ir_origin i_origin(ms_lifter *l, unsigned operand)
{
    return (xdc_ir_origin){l->address, l->sequence++, (uint16_t)operand};
}
static xdc_ir_id mk(ms_lifter *l, xdc_ir_op op, unsigned bits, const xdc_ir_id *in, size_t count, uint64_t immediate)
{
    for (size_t i = 0; i < count; i++)
        if (in[i] == XDC_IR_NONE) return XDC_IR_NONE;
    return xdc_ir_make(l->g, op, i_type(bits), in, count, immediate, i_origin(l, 0));
}
static xdc_ir_id cst(ms_lifter *l, unsigned bits, uint64_t value)
{
    return xdc_ir_constant(l->g, bits, bits >= 64 ? value : value & ((UINT64_C(1) << bits) - 1));
}
static xdc_ir_id bin(ms_lifter *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id in[] = {a, b};
    return mk(l, op, bits, in, 2, 0);
}
static xdc_ir_id resize(ms_lifter *l, xdc_ir_id value, unsigned from, unsigned to)
{
    return from == to || value == XDC_IR_NONE ? value : mk(l, from > to ? XDC_IR_TRUNC : XDC_IR_ZEXT, to, &value, 1, 0);
}
static xdc_ir_id bit(ms_lifter *l, xdc_ir_id value, unsigned at)
{
    return mk(l, XDC_IR_EXTRACT, 1, &value, 1, at);
}
static xdc_ir_id inv(ms_lifter *l, xdc_ir_id flag)
{
    return bin(l, XDC_IR_XOR, 1, flag, xdc_ir_constant(l->g, 1, 1));
}
static xdc_ir_id undefined(ms_lifter *l, unsigned bits, unsigned operand)
{
    return xdc_ir_make(l->g, XDC_IR_UNDEFINED, i_type(bits), NULL, 0, 0, i_origin(l, operand));
}
/* So far from the incoming stack pointer: the program's C stack is this function's frame. */
static xdc_ir_id at_stack(ms_lifter *l, int32_t k)
{
    return k ? bin(l, XDC_IR_ADD, 32, l->stack, cst(l, 32, (uint32_t)k)) : l->stack;
}
/* A byte of an address of the C stack, as a number: the walk knows which address. */
static bool is_address(const ms_lifter *l, const ms_value *v)
{
    return l->c.space.memory && (v->kind == K_LO || v->kind == K_HI);
}
static xdc_ir_id address_byte(ms_lifter *l, const ms_value *v)
{
    const xdc_ir_id whole = resize(l, at_stack(l, v->k), 32, 16);
    return resize(l, v->kind == K_HI ? bin(l, XDC_IR_LSHR, 16, whole, cst(l, 8, 8)) : whole, 16, 8);
}
static xdc_ir_id join16(ms_lifter *l, xdc_ir_id lo, xdc_ir_id hi)
{
    return bin(l, XDC_IR_OR, 16, bin(l, XDC_IR_SHL, 16, resize(l, hi, 8, 16), cst(l, 8, 8)), resize(l, lo, 8, 16));
}
static xdc_ir_id high8(ms_lifter *l, xdc_ir_id value, unsigned bits, unsigned from)
{
    return resize(l, from ? bin(l, XDC_IR_LSHR, bits, value, cst(l, 8, from)) : value, bits, 8);
}
/* A register the walk knows the number in is that number: its variable is not asked
 * (the stack pointer's own arithmetic leaves known numbers that no instruction of the graph made). */
static xdc_ir_id reg(ms_lifter *l, unsigned variable)
{
    const ms_value *is = variable == V_A ? &l->before.a : variable == V_X ? &l->before.x : &l->before.y;
    if (is->kind == K_CONST) return cst(l, 8, (uint64_t)(is->k & 255));
    if (is_address(l, is)) return address_byte(l, is);
    return resize(l, vread(l, variable), 32, 8);
}
static bool set_reg(ms_lifter *l, unsigned variable, xdc_ir_id value, const ms_value *kind)
{
    if (kind->kind == K_CONST) return vwrite(l, variable, cst(l, 32, (uint64_t)(kind->k & 255)));
    return vwrite(l, variable, is_number(kind) ? resize(l, value, 8, 32) : undefined(l, 32, variable));
}
static bool frame_variable(ms_lifter *l, int32_t at, unsigned *variable)
{
    *variable = XDC_IR_NONE;
    if (at < l->low || at >= l->high) return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", "a byte of the C stack outside the function's own", where_of(&l->c, l->current));
    *variable = (unsigned)(XDC_M65_FRAME0 + at - l->low);
    return true;
}
static xdc_ir_id memory_address(ms_lifter *l, xdc_ir_id address16)
{
    return bin(l, XDC_IR_ADD, 32, cst(l, 32, XDC_M65_MEMORY), resize(l, address16, 16, 32));
}
static xdc_ir_id load(ms_lifter *l, xdc_ir_id address, unsigned bits)
{
    xdc_ir_id in[] = {vread(l, XDC_X64_MEMORY), address};
    const xdc_ir_id id = mk(l, XDC_IR_LOAD, bits, in, 2, 0);
    if (id != XDC_IR_NONE) l->g->nodes[id].effects = XDC_IR_EFFECT_READ;
    return id;
}
static bool store(ms_lifter *l, xdc_ir_id address, xdc_ir_id value)
{
    xdc_ir_id in[] = {vread(l, XDC_X64_MEMORY), address, value};
    if (address == XDC_IR_NONE || value == XDC_IR_NONE) return false;
    const xdc_ir_id id = xdc_ir_make(l->g, XDC_IR_STORE, i_memory(), in, 3, 0, i_origin(l, 0));
    if (id == XDC_IR_NONE) return false;
    l->g->nodes[id].effects = XDC_IR_EFFECT_WRITE;
    return vwrite(l, XDC_X64_MEMORY, id);
}
/* The address in memory of a place that is one. */
static xdc_ir_id place_address(ms_lifter *l, const ms_place *p)
{
    xdc_ir_id base;
    if (p->pointer == 1) base = join16(l, vread(l, XDC_M65_ZP0 + (unsigned)p->at), vread(l, XDC_M65_ZP0 + (unsigned)p->at + 1));
    else if (p->pointer == 2) base = join16(l, load(l, memory_address(l, cst(l, 16, p->base)), 8), load(l, memory_address(l, cst(l, 16, (p->base + 1u) & 0xff)), 8));
    else base = cst(l, 16, p->base);
    if (p->where == L_FRAME) return p->index ? bin(l, XDC_IR_ADD, 32, at_stack(l, p->at), resize(l, reg(l, p->index == 1 ? V_X : V_Y), 8, 32)) : at_stack(l, p->at);
    if (p->index) base = bin(l, XDC_IR_ADD, 16, base, resize(l, reg(l, p->index == 1 ? V_X : V_Y), 8, 16));
    return memory_address(l, base);
}
/* The byte at a place; what is no number of the program reads as nothing. */
static xdc_ir_id rd(ms_lifter *l, const ms_place *p, const ms_value *kind)
{
    unsigned variable;
    if (is_address(l, kind)) return address_byte(l, kind);
    if (!is_number(kind)) return undefined(l, 8, 0);
    if (p->where == L_FRAME && (p->index || in_memory(&l->c, p->at))) return load(l, place_address(l, p), 8);
    switch (p->where) {
        case L_IMM: return cst(l, 8, (uint64_t)p->at);
        case L_ACC: return reg(l, V_A);
        case L_ZCELL: return vread(l, XDC_M65_ZP0 + (unsigned)p->at);
        case L_FRAME: return frame_variable(l, p->at, &variable) ? vread(l, variable) : XDC_IR_NONE;
        case L_MEM: return load(l, place_address(l, p), 8);
        default: return undefined(l, 8, 0);
    }
}
static bool wr(ms_lifter *l, const ms_place *p, xdc_ir_id value, const ms_value *kind)
{
    unsigned variable;
    if (value == XDC_IR_NONE) return false;
    if (p->where == L_FRAME && (p->index || in_memory(&l->c, p->at))) return is_number(kind) || is_address(l, kind) ? store(l, place_address(l, p), value) : true; /* What is nothing is not read there. */
    if (!is_number(kind) && !is_address(l, kind)) value = undefined(l, 8, 1);
    switch (p->where) {
        case L_ACC: return vwrite(l, V_A, resize(l, value, 8, 32));
        case L_SPCELL: return true;
        case L_ZCELL: return vwrite(l, XDC_M65_ZP0 + (unsigned)p->at, value);
        case L_FRAME: return frame_variable(l, p->at, &variable) && vwrite(l, variable, value);
        case L_MEM: return (is_number(kind) || is_address(l, kind)) && store(l, place_address(l, p), value);
        default: return false;
    }
}
static const uint8_t flag_variable[4] = {XDC_X64_CF, XDC_X64_ZF, XDC_X64_SF, XDC_X64_OF};
/* The flag after the instruction: the value made, where the walk says it is a number. */
static bool put_flag(ms_lifter *l, unsigned f, xdc_ir_id value)
{
    const ms_flag *after = l->next.f + f;
    if (after->kind == FL_CONST) return vwrite(l, flag_variable[f], cst(l, 1, after->value));
    if (after->kind != FL_NUM) return vwrite(l, flag_variable[f], undefined(l, 1, flag_variable[f]));
    return vwrite(l, flag_variable[f], value);
}
static bool put_zn(ms_lifter *l, xdc_ir_id value)
{
    return value != XDC_IR_NONE && put_flag(l, F_Z, bin(l, XDC_IR_EQ, 1, value, cst(l, 8, 0))) && put_flag(l, F_N, bit(l, value, 7));
}
/* The flag before the instruction as a value: its variable, or what the walk knows it is. */
static xdc_ir_id get_flag(ms_lifter *l, unsigned f)
{
    const int known = flag_known(&l->before, f);
    if (known >= 0) return cst(l, 1, (uint64_t)known);
    if (l->before.f[f].kind == FL_NUM) return vread(l, flag_variable[f]);
    return undefined(l, 1, flag_variable[f]);
}
static uint32_t block_of(ms_lifter *l, uint32_t i)
{
    return i == UINT32_MAX ? XDC_IR_NONE : l->blocks[i];
}
/* The value the function returns, from the registers as they are now. */
static bool lift_return(ms_lifter *l)
{
    const xdc_ir_type type = l->input->base.return_type;
    xdc_ir_id value = XDC_IR_NONE;
    /* The shared code looks for a result in variable 0. */
    const xdc_ir_id low = l->c.result ? resize(l, join16(l, reg(l, V_A), reg(l, V_X)), 16, 32) : XDC_IR_NONE;
    if (l->c.result && !vwrite(l, 0, low)) return false;
    if (type.bits) {
        if (type.kind == XDC_IR_FLOAT || (type.bits != 32 && type.bits != 64) || !l->c.result || (l->c.result == 32) != (type.bits == 64))
            return i_error(l, XXDECOMPILER_UNSUPPORTED, "signature", "the result is not what the body leaves in A/X or sreg", where_of(&l->c, l->current));
        if (l->c.result == 32) {
            const xdc_ir_id high = bin(l, XDC_IR_SHL, 32, resize(l, join16(l, vread(l, XDC_M65_ZP0), vread(l, XDC_M65_ZP0 + 1)), 16, 32), cst(l, 8, 16));
            value = resize(l, bin(l, XDC_IR_OR, 32, high, low), 32, 64);
        } else value = low;
        if (value == XDC_IR_NONE) return false;
    }
    if (!vwrite(l, XDC_X64_SP, l->stack)) return false;
    return xdc_ir_return(l->g, value);
}
/* Two bytes that are those of one address: the address. */
static bool whole_address(const ms_lifter *l, const ms_value *lo, const ms_value *hi, int *k)
{
    return l->c.space.memory && pointer_of(&l->before, lo, hi, k);
}
/* A byte of the C stack as a call takes it. */
static xdc_ir_id stack_byte(ms_lifter *l, int32_t at, bool *number_)
{
    const int k = find_cell(&l->before, at);
    unsigned variable;
    if (k >= 0 && is_address(l, &l->before.cell[k].v)) return address_byte(l, &l->before.cell[k].v);
    if (k >= 0 && !is_number(&l->before.cell[k].v)) *number_ = false;
    if (in_memory(&l->c, at)) return load(l, at_stack(l, at), 8);
    return frame_variable(l, at, &variable) ? vread(l, variable) : XDC_IR_NONE;
}
static bool lift_call(ms_lifter *l, const ms_inst *x)
{
    const uint64_t target = (uint64_t)XDC_M65_MEMORY + call_key(&l->c, (uint32_t)(x - l->c.insts));
    const uint32_t where = where_of(&l->c, l->current);
    const xdc_x64_callee *callee = NULL;
    const xdc_m65_call *call = NULL;
    int sp;
    for (size_t i = 0; i < l->input->base.callee_count; i++)
        if (l->input->base.callees[i].address == target) callee = l->input->base.callees + i;
    for (size_t i = 0; i < l->call_count; i++)
        if (l->calls[i].target == target) call = l->calls + i;
    if (!callee || !call || !pointer_of(&l->before, l->before.sp, l->before.sp + 1, &sp)) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "explicit callee prototype", where);
    if (callee->parameter_count != call->count || callee->return_type.kind == XDC_IR_FLOAT || callee->return_type.bits != call->result_bits)
        return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "the callee's prototype is not the one its body states", where);
    xdc_ir_id inputs[48], memory = vread(l, XDC_X64_MEMORY);
    size_t count = 1;
    unsigned cell = 0;
    inputs[0] = memory;
    for (size_t i = 0; i < callee->parameter_count; i++) {
        const xdc_x64_parameter *p = callee->parameters + i;
        const unsigned bits = call->bits[i];
        xdc_ir_id value;
        bool numbers = true;
        int k = 0;
        if (p->reg != 64 + i || p->type.kind == XDC_IR_FLOAT || p->type.bits != bits) return i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a 6502 argument is A/X, sreg or a cell of the C stack", where);
        switch (call->where[i]) {
            case XDC_M65_IN_VECTOR: value = load(l, memory_address(l, cst(l, 16, call->vector)), 16); break;
            case XDC_M65_IN_AX:
                if (whole_address(l, &l->before.a, &l->before.x, &k)) {
                    value = resize(l, at_stack(l, k), 32, 16);
                    break;
                }
                numbers = (is_number(&l->before.a) || is_address(l, &l->before.a)) && (is_number(&l->before.x) || is_address(l, &l->before.x));
                value = join16(l, reg(l, V_A), reg(l, V_X));
                break;
            case XDC_M65_IN_SREG:
                numbers = is_number(l->before.z) && is_number(l->before.z + 1);
                value = join16(l, vread(l, XDC_M65_ZP0), vread(l, XDC_M65_ZP0 + 1));
                break;
            default: {
                /* The first argument is the highest. */
                const int32_t at = bits == 16 ? sp + (int32_t)call->stack_bytes - 2 - 2 * (int32_t)cell : sp;
                const int lower = find_cell(&l->before, at), upper = bits == 16 ? find_cell(&l->before, at + 1) : -1;
                if (lower >= 0 && upper >= 0 && whole_address(l, &l->before.cell[lower].v, &l->before.cell[upper].v, &k)) {
                    value = resize(l, at_stack(l, k), 32, 16);
                    cell++;
                    break;
                }
                value = stack_byte(l, at, &numbers);
                if (bits == 16) value = join16(l, value, stack_byte(l, at + 1, &numbers));
                cell++;
                break;
            }
        }
        if (!numbers) return i_error(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "an argument that is no number", where);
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
    /* Its arguments on the C stack are gone, and so is all it may have worked with. */
    for (unsigned k = 0; k < call->stack_bytes; k++) {
        unsigned variable;
        if (in_memory(&l->c, sp + (int32_t)k)) continue; /* Below the stack pointer now: nothing reads it. */
        if (!frame_variable(l, sp + (int32_t)k, &variable) || !vwrite(l, variable, undefined(l, 8, k))) return false;
    }
    for (unsigned f = 0; f < 4; f++)
        if (!vwrite(l, flag_variable[f], undefined(l, 1, flag_variable[f]))) return false;
    const unsigned bits = call->result_bits;
    if (!vwrite(l, V_A, bits ? resize(l, high8(l, node, bits, 0), 8, 32) : xdc_ir_make(l->g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, XDC_X64_NO_RESULT, i_origin(l, V_A)))) return false;
    if (!vwrite(l, V_X, bits ? resize(l, high8(l, node, bits, 8), 8, 32) : undefined(l, 32, V_X)) || !vwrite(l, V_Y, undefined(l, 32, V_Y))) return false;
    for (unsigned k = 0; k < MS_ZP; k++) {
        if (k >= Z_REGBANK && call->keeps) break;
        if (!vwrite(l, XDC_M65_ZP0 + k, k < 2 && bits == 32 ? high8(l, node, 32, 16 + 8 * k) : undefined(l, 8, k))) return false;
    }
    if (callee->does_not_return) return xdc_ir_noreturn(l->g);
    return true;
}
/* a + b + carry or a - b - borrow, with C, Z, N and V after it. */
static xdc_ir_id arithmetic(ms_lifter *l, xdc_ir_id a, xdc_ir_id b, bool subtract, xdc_ir_id carry_in, int known)
{
    const xdc_ir_op op = subtract ? XDC_IR_SUB : XDC_IR_ADD, carry_op = subtract ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, over_op = subtract ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW;
    xdc_ir_id result = bin(l, op, 8, a, b), out = bin(l, carry_op, 1, a, b), over = bin(l, over_op, 1, a, b);
    /* The 6502's C is the carry of an addition and the absence of a borrow. */
    const bool plain = known >= 0 && (known != 0) == subtract;
    if (!plain) {
        const xdc_ir_id in = resize(l, subtract ? inv(l, carry_in) : carry_in, 1, 8), first = result;
        result = bin(l, op, 8, first, in);
        out = bin(l, XDC_IR_OR, 1, out, bin(l, carry_op, 1, first, in));
        over = bin(l, XDC_IR_XOR, 1, over, bin(l, over_op, 1, first, in));
    }
    if (result == XDC_IR_NONE || out == XDC_IR_NONE || over == XDC_IR_NONE) return XDC_IR_NONE;
    if (!put_flag(l, F_C, subtract ? inv(l, out) : out) || !put_flag(l, F_V, over) || !put_zn(l, result)) return XDC_IR_NONE;
    return result;
}
static bool numbers_at(ms_lifter *l, uint32_t to, const ms_state *now);
/* One instruction: l->before is the state it finds, l->next and l->other those it leaves. */
static bool lift(ms_lifter *l, unsigned edges)
{
    const ms_inst *x = l->c.insts + l->current;
    ms_state scratch = l->before;
    ms_place p = {L_IMM, 0, 0, 0, 0};
    ms_value v = {K_NUM, 0, 0};
    xdc_ir_id a, m, r;
    const bool operand = x->mode != M_IMP && x->mode != M_REL && x->op != O_JMP && x->op != O_JSR;
    if (operand && (!ms_place_of(&l->c, &l->before, l->current, &p) || (x->op != O_STA && x->op != O_STX && x->op != O_STY && !ms_read(&l->c, &scratch, &p, &v, l->current))))
        return i_refuse(l, l->c.problem ? l->c.problem : "an operand that cannot be followed");
    const ms_state *t = &l->next;
    switch (x->op) {
        case O_LDA:
        case O_LDX:
        case O_LDY: {
            const unsigned variable = x->op == O_LDA ? V_A : x->op == O_LDX ? V_X : V_Y;
            m = rd(l, &p, &v);
            return m != XDC_IR_NONE && set_reg(l, variable, m, x->op == O_LDA ? &t->a : x->op == O_LDX ? &t->x : &t->y) && put_zn(l, m);
        }
        case O_STA: return wr(l, &p, reg(l, V_A), &l->before.a);
        case O_STX: return wr(l, &p, reg(l, V_X), &l->before.x);
        case O_STY: return wr(l, &p, reg(l, V_Y), &l->before.y);
        case O_TAX: return set_reg(l, V_X, reg(l, V_A), &t->x) && put_zn(l, reg(l, V_A));
        case O_TAY: return set_reg(l, V_Y, reg(l, V_A), &t->y) && put_zn(l, reg(l, V_A));
        case O_TXA: return set_reg(l, V_A, reg(l, V_X), &t->a) && put_zn(l, reg(l, V_X));
        case O_TYA: return set_reg(l, V_A, reg(l, V_Y), &t->a) && put_zn(l, reg(l, V_Y));
        case O_INX:
        case O_DEX:
        case O_INY:
        case O_DEY: {
            const unsigned variable = x->op == O_INX || x->op == O_DEX ? V_X : V_Y;
            r = bin(l, x->op == O_INX || x->op == O_INY ? XDC_IR_ADD : XDC_IR_SUB, 8, reg(l, variable), cst(l, 8, 1));
            return set_reg(l, variable, r, variable == V_X ? &t->x : &t->y) && put_zn(l, r);
        }
        case O_INC:
        case O_DEC: {
            ms_value after = stepped(&l->before, &v, x->op == O_INC ? 1 : -1, &scratch);
            m = rd(l, &p, &v);
            r = bin(l, x->op == O_INC ? XDC_IR_ADD : XDC_IR_SUB, 8, m, cst(l, 8, 1));
            return wr(l, &p, r, &after) && put_zn(l, r);
        }
        case O_ADC:
        case O_SBC: {
            if (!is_number(&t->a) || t->f[F_C].kind == FL_T) {
                /* The stack pointer's arithmetic: nothing of it is a value of the graph. */
                for (unsigned f = 0; f < 4; f++)
                    if (!put_flag(l, f, undefined(l, 1, f))) return false;
                return vwrite(l, V_A, undefined(l, 32, V_A));
            }
            r = arithmetic(l, reg(l, V_A), rd(l, &p, &v), x->op == O_SBC, get_flag(l, F_C), flag_known(&l->before, F_C));
            return r != XDC_IR_NONE && set_reg(l, V_A, r, &t->a);
        }
        case O_AND:
        case O_ORA:
        case O_EOR:
            r = bin(l, x->op == O_AND ? XDC_IR_AND : x->op == O_ORA ? XDC_IR_OR : XDC_IR_XOR, 8, reg(l, V_A), rd(l, &p, &v));
            return set_reg(l, V_A, r, &t->a) && put_zn(l, r);
        case O_CMP:
        case O_CPX:
        case O_CPY:
            a = reg(l, x->op == O_CMP ? V_A : x->op == O_CPX ? V_X : V_Y);
            m = rd(l, &p, &v);
            r = bin(l, XDC_IR_SUB, 8, a, m);
            return r != XDC_IR_NONE && put_flag(l, F_C, inv(l, bin(l, XDC_IR_SUB_BORROW, 1, a, m))) && put_flag(l, F_Z, bin(l, XDC_IR_EQ, 1, a, m)) && put_flag(l, F_N, bit(l, r, 7));
        case O_BIT:
            m = rd(l, &p, &v);
            r = bin(l, XDC_IR_AND, 8, reg(l, V_A), m);
            return r != XDC_IR_NONE && put_flag(l, F_Z, bin(l, XDC_IR_EQ, 1, r, cst(l, 8, 0))) && put_flag(l, F_N, bit(l, m, 7)) && put_flag(l, F_V, bit(l, m, 6));
        case O_ASL:
        case O_LSR:
        case O_ROL:
        case O_ROR: {
            const bool left = x->op == O_ASL || x->op == O_ROL, through = x->op == O_ROL || x->op == O_ROR;
            const ms_value made = {K_NUM, 0, 0};
            m = rd(l, &p, &v);
            r = bin(l, left ? XDC_IR_SHL : XDC_IR_LSHR, 8, m, cst(l, 8, 1));
            if (through) {
                const xdc_ir_id in = resize(l, get_flag(l, F_C), 1, 8);
                r = bin(l, XDC_IR_OR, 8, r, left ? in : bin(l, XDC_IR_SHL, 8, in, cst(l, 8, 7)));
            }
            return r != XDC_IR_NONE && put_flag(l, F_C, bit(l, m, left ? 7 : 0)) && wr(l, &p, r, &made) && put_zn(l, r);
        }
        case O_PHA: return vwrite(l, XDC_M65_HW0 + (unsigned)l->before.hw, is_number(&l->before.a) ? reg(l, V_A) : undefined(l, 8, 0));
        case O_PHP: {
            if (t->hwc[l->before.hw].kind != K_FLAGS) return vwrite(l, XDC_M65_HW0 + (unsigned)l->before.hw, undefined(l, 8, 0));
            static const uint8_t at[4] = {0, 1, 7, 6};
            r = cst(l, 8, 0x30);
            for (unsigned f = 0; f < 4; f++)
                if (t->hwc[l->before.hw].q >> f & 1) r = bin(l, XDC_IR_OR, 8, r, bin(l, XDC_IR_SHL, 8, resize(l, get_flag(l, f), 1, 8), cst(l, 8, at[f])));
            return vwrite(l, XDC_M65_HW0 + (unsigned)l->before.hw, r);
        }
        case O_PLA:
            m = vread(l, XDC_M65_HW0 + (unsigned)l->before.hw - 1);
            return set_reg(l, V_A, m, &t->a) && put_zn(l, m);
        case O_PLP: {
            static const uint8_t at[4] = {0, 1, 7, 6};
            m = vread(l, XDC_M65_HW0 + (unsigned)l->before.hw - 1);
            for (unsigned f = 0; f < 4; f++)
                if (!put_flag(l, f, bit(l, m, at[f]))) return false;
            return true;
        }
        case O_CLC:
        case O_SEC: return put_flag(l, F_C, cst(l, 1, x->op == O_SEC));
        case O_CLV: return put_flag(l, F_V, cst(l, 1, 0));
        case O_NOP: return true;
        case O_BR: {
            if (!numbers_at(l, edges & 1 ? x->next : UINT32_MAX, &l->before) || !numbers_at(l, edges & 2 ? x->other : UINT32_MAX, &l->before)) return false;
            const unsigned f = x->cc & 3;
            const uint32_t yes = block_of(l, x->other), no = block_of(l, x->next);
            if (edges == 3 && l->before.f[f].kind == FL_NUM) {
                const xdc_ir_id flag = vread(l, flag_variable[f]);
                return yes != XDC_IR_NONE && no != XDC_IR_NONE && xdc_ir_branch(l->g, x->cc >> 2 & 1 ? flag : inv(l, flag), yes, no);
            }
            /* Decided, or the stack pointer's carry: one way goes on. */
            return true;
        }
        case O_JMP:
        case O_JSR:
            if (!is_call(&l->c, x)) return true;
            if (!lift_call(l, x)) return false;
            if (l->g->blocks[l->g->current_block].terminator != XDC_IR_OPEN) return true;
            if (edges == 4 && l->c.space.memory) {
                /* The return is an instruction of its own: the frame ends there. */
                const uint32_t after = xdc_ir_add_block(l->g, (uint64_t)XDC_M65_MEMORY + 0x80000 + l->current);
                if (after == XDC_IR_NONE || !xdc_ir_jump(l->g, after) || !xdc_ir_begin_block(l->g, after)) return false;
                l->sequence = 0;
                l->address = (uint64_t)XDC_M65_MEMORY + 0x80000 + l->current;
                for (size_t v = 0; v < l->g->variable_count; v++) l->shadow[v] = XDC_IR_NONE;
            }
            if (edges == 4) return lift_return(l);
            return edges != 0 || xdc_ir_trap(l->g);
        case O_RTS: return edges != 4 || lift_return(l);
        default: return i_refuse(l, "an instruction this decompiler does not describe");
    }
}
/* A register, a cell of the zero page or a byte of the C stack is a byte of an address here, which has no variable of its own (the walk
 * knows it), and a number where the code goes on, which has: the variable is given it. */
static bool numbers_at(ms_lifter *l, uint32_t to, const ms_state *now)
{
    if (!l->c.space.memory || to == UINT32_MAX) return true;
    const ms_state *then = l->c.states + to;
#define TURNS(field) (is_address(l, &now->field) && then->field.kind == K_NUM)
    if (TURNS(a) && !vwrite(l, V_A, resize(l, address_byte(l, &now->a), 8, 32))) return false;
    if (TURNS(x) && !vwrite(l, V_X, resize(l, address_byte(l, &now->x), 8, 32))) return false;
    if (TURNS(y) && !vwrite(l, V_Y, resize(l, address_byte(l, &now->y), 8, 32))) return false;
    for (unsigned k = 0; k < MS_ZP; k++)
        if (TURNS(z[k]) && !vwrite(l, XDC_M65_ZP0 + k, address_byte(l, now->z + k))) return false;
    for (int k = 0; k < now->hw; k++)
        if (TURNS(hwc[k]) && !vwrite(l, XDC_M65_HW0 + (unsigned)k, address_byte(l, now->hwc + k))) return false;
#undef TURNS
    for (unsigned k = 0; k < now->held; k++) {
        unsigned variable;
        const int m = find_cell(then, now->cell[k].at);
        if (!is_address(l, &now->cell[k].v) || in_memory(&l->c, now->cell[k].at) || (m >= 0 && then->cell[m].v.kind != K_NUM)) continue;
        if (now->cell[k].at < l->low || now->cell[k].at >= l->high) continue;
        if (!frame_variable(l, now->cell[k].at, &variable) || !vwrite(l, variable, address_byte(l, &now->cell[k].v))) return false;
    }
    return true;
}
static bool lift_entry(ms_lifter *l)
{
    unsigned cell = 0, variable;
    if (l->c.space.memory && !vwrite(l, XDC_X64_SP, at_stack(l, l->c.space.room))) return false;
    for (unsigned j = 0; j < l->signature.count; j++) {
        const xdc_ir_id value = load(l, bin(l, XDC_IR_ADD, 32, l->stack, cst(l, 32, 4 + 4 * j)), 16);
        const xdc_ir_id lo = resize(l, value, 16, 8), hi = high8(l, value, 16, 8);
        switch (l->signature.where[j]) {
            case XDC_M65_IN_AX:
                if (!vwrite(l, V_A, resize(l, lo, 8, 32)) || !vwrite(l, V_X, resize(l, hi, 8, 32))) return false;
                break;
            case XDC_M65_IN_SREG:
                if (!vwrite(l, XDC_M65_ZP0, lo) || !vwrite(l, XDC_M65_ZP0 + 1, hi)) return false;
                break;
            default: {
                /* The first is the highest; an odd byte is the last and lowest. */
                const int32_t at = (int32_t)l->signature.stack_bytes - 2 - 2 * (int32_t)cell++;
                if (at >= 0 && (!frame_variable(l, at, &variable) || !vwrite(l, variable, lo))) return false;
                if (!frame_variable(l, at + 1, &variable) || !vwrite(l, variable, at >= 0 ? hi : lo)) return false;
                break;
            }
        }
    }
    return true;
}
/* What can be reached from an instruction, by the ways the last pass found. */
static void reach(const ms_code *c, uint32_t from, uint8_t *mark, uint32_t *stack)
{
    size_t depth = 0;
    memset(mark, 0, c->count);
    if (from == UINT32_MAX) return;
    mark[from] = 1;
    stack[depth++] = from;
    while (depth) {
        const ms_inst *x = c->insts + stack[--depth];
        for (unsigned which = 1; which <= 2; which++) {
            const uint32_t to = which == 1 ? x->next : x->other;
            if (!(x->edges & which) || to == UINT32_MAX || mark[to]) continue;
            mark[to] = 1;
            stack[depth++] = to;
        }
    }
}
/* What an instruction on one of the two ways does to the graph. */
enum { ARM_QUIET, ARM_WRITES, ARM_STORE, ARM_OTHER };
typedef struct arm_written {
    unsigned registers; /* 1 A, 2 X, 4 Y */
    uint32_t cells;     /* Of the runtime's zero page. */
} arm_written;
static bool no_graph_number(const ms_value *v)
{
    return v->kind == K_CONST || v->kind == K_LO || v->kind == K_HI || v->kind == K_POISON;
}
static unsigned arm_kind(ms_code *c, uint32_t j, arm_written *w, ms_place *place)
{
    const ms_inst *y = c->insts + j;
    const ms_state *s = c->states + j;
    const char *problem = c->problem;
    const uint32_t problem_inst = c->problem_inst;
    ms_place p = {L_IMM, 0, 0, 0, 0};
    unsigned kind = ARM_OTHER;
    const bool operand = y->mode != M_IMP && y->mode != M_REL && y->op != O_JMP && y->op != O_JSR;
    if (operand && !ms_place_of(c, s, j, &p)) {
        c->problem = problem, c->problem_inst = problem_inst;
        return ARM_OTHER;
    }
    const ms_value *cell = p.where == L_SPCELL ? s->sp + p.at : p.where == L_ZCELL ? s->z + p.at : NULL;
    switch (y->op) {
        case O_NOP:
        case O_RTS: kind = ARM_QUIET; break;
        case O_JMP: kind = is_call(c, y) ? ARM_OTHER : ARM_QUIET; break;
        case O_BR: kind = s->f[y->cc & 3].kind != FL_NUM ? ARM_QUIET : ARM_OTHER; break;
        case O_INC:
        case O_DEC: kind = y->mode == M_ZP && cell && (cell->kind == K_LO || cell->kind == K_HI) ? ARM_QUIET : ARM_OTHER; break;
        case O_LDA:
        case O_LDX:
        case O_LDY:
            /* A known number, or a byte of the stack pointer: nothing the graph has a number for. */
            if (p.where == L_IMM || (cell && no_graph_number(cell))) kind = ARM_WRITES, w->registers |= y->op == O_LDA ? 1u : y->op == O_LDX ? 2u : 4u;
            break;
        case O_TAX:
        case O_TAY:
            if (no_graph_number(&s->a)) kind = ARM_WRITES, w->registers |= y->op == O_TAX ? 2u : 4u;
            break;
        case O_TXA:
        case O_TYA:
            if (no_graph_number(y->op == O_TXA ? &s->x : &s->y)) kind = ARM_WRITES, w->registers |= 1u;
            break;
        case O_INX:
        case O_DEX:
            if (no_graph_number(&s->x)) kind = ARM_WRITES, w->registers |= 2u;
            break;
        case O_INY:
        case O_DEY:
            if (no_graph_number(&s->y)) kind = ARM_WRITES, w->registers |= 4u;
            break;
        case O_STA:
        case O_STX:
        case O_STY: {
            const ms_value *from = y->op == O_STA ? &s->a : y->op == O_STX ? &s->x : &s->y;
            if (p.where == L_SPCELL) kind = ARM_QUIET;
            else if (p.where == L_ZCELL && no_graph_number(from)) kind = ARM_WRITES, w->cells |= 1u << p.at;
            else if (p.where == L_FRAME) kind = ARM_STORE, *place = p;
            break;
        }
        default: break;
    }
    c->problem = problem, c->problem_inst = problem_inst;
    return kind;
}
/* A branch on the carry of the stack pointer's own arithmetic goes both ways,
 * and the graph has nothing to decide it with. One way is lifted. That is
 * right where, until the ways meet, they do nothing but that arithmetic;
 * put known numbers, or bytes of the pointer, into registers and cells that
 * hold no number of the graph where the ways meet (so nothing reads them);
 * and store the same registers into the same bytes of the C stack, in the
 * same order (pusha stores A on either way). */
static bool pointer_branches(ms_lifter *l)
{
    ms_code *c = &l->c;
    for (uint32_t i = 0; i < c->count; i++) {
        ms_inst *x = c->insts + i;
        if (!c->states[i].reached || x->op != O_BR || x->edges != 3 || c->states[i].f[x->cc & 3].kind != FL_T) continue;
        const uint32_t where = where_of(c, i);
        const char *const more = "the carry of the C stack pointer decides more than the pointer";
        arm_written written = {0, 0};
        bool stores = false;
        reach(c, x->next, l->mark[0], l->order);
        reach(c, x->other, l->mark[1], l->order);
        for (uint32_t j = 0; j < c->count; j++) {
            ms_place p;
            if (l->mark[0][j] == l->mark[1][j]) continue;
            const unsigned kind = arm_kind(c, j, &written, &p);
            if (kind == ARM_OTHER) return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", more, where);
            stores = stores || kind == ARM_STORE;
        }
        if (stores) {
            /* Each way a straight line, with the same stores. */
            uint32_t at[2] = {x->next, x->other};
            for (;;) {
                ms_place p[2];
                bool store[2] = {false, false};
                for (unsigned a = 0; a < 2; a++)
                    while (at[a] != UINT32_MAX && l->mark[a][at[a]] && !l->mark[1 - a][at[a]]) {
                        const ms_inst *y = c->insts + at[a];
                        arm_written unused = {0, 0};
                        if (arm_kind(c, at[a], &unused, p + a) == ARM_STORE) {
                            store[a] = true;
                            break;
                        }
                        if ((y->edges & 3) != 1 && (y->edges & 3) != 2) return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", more, where);
                        at[a] = (y->edges & 3) == 1 ? y->next : y->other;
                    }
                if (!store[0] && !store[1]) break;
                if (!store[0] || !store[1]) return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", more, where);
                const ms_inst *y0 = c->insts + at[0], *y1 = c->insts + at[1];
                const ms_state *s0 = c->states + at[0], *s1 = c->states + at[1];
                const ms_value *v0 = y0->op == O_STA ? &s0->a : y0->op == O_STX ? &s0->x : &s0->y, *v1 = y1->op == O_STA ? &s1->a : y1->op == O_STX ? &s1->x : &s1->y;
                if (y0->op != y1->op || p[0].at != p[1].at || v0->kind != v1->kind || v0->q != v1->q || v0->k != v1->k || (y0->edges & 3) != 1 || (y1->edges & 3) != 1)
                    return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", more, where);
                at[0] = y0->next, at[1] = y1->next;
            }
        }
        /* Where the ways meet, what either wrote holds no number the graph would be asked for. */
        for (uint32_t j = 0; j < c->count && (written.registers || written.cells); j++) {
            const ms_inst *y = c->insts + j;
            if (l->mark[0][j] == l->mark[1][j]) continue;
            for (unsigned which = 1; which <= 2; which++) {
                const uint32_t to = which == 1 ? y->next : y->other;
                if (!(y->edges & which) || to == UINT32_MAX || !l->mark[0][to] || !l->mark[1][to]) continue;
                const ms_state *s = c->states + to;
                bool fine = true;
                if (written.registers & 1) fine = fine && no_graph_number(&s->a);
                if (written.registers & 2) fine = fine && no_graph_number(&s->x);
                if (written.registers & 4) fine = fine && no_graph_number(&s->y);
                for (unsigned k = 0; k < MS_ZP; k++)
                    if (written.cells >> k & 1) fine = fine && no_graph_number(s->z + k);
                /* The flags of what was loaded. */
                if (written.registers) fine = fine && s->f[F_Z].kind != FL_NUM && s->f[F_N].kind != FL_NUM;
                if (!fine) return i_error(l, XXDECOMPILER_UNSUPPORTED, "stack-allocation", more, where);
            }
        }
        x->pick = 1;
    }
    return true;
}
/* The instructions that are lifted, each run of them in a row. */
static bool lift_order(ms_lifter *l)
{
    ms_code *c = &l->c;
    uint32_t *stack = malloc((c->count + 1) * 2 * sizeof(*stack));
    size_t depth = 0;
    if (!stack) return false;
    memset(l->live, 0, c->count);
    memset(l->preds, 0, c->count * sizeof(*l->preds));
#define WAYS(x) ((x)->pick ? 2u : (unsigned)(x)->edges & 3u)
    l->live[0] = 1;
    stack[depth++] = 0;
    while (depth) {
        const ms_inst *x = c->insts + stack[--depth];
        for (unsigned which = 1; which <= 2; which++) {
            const uint32_t to = which == 1 ? x->next : x->other;
            if (!(WAYS(x) & which) || to == UINT32_MAX) continue;
            l->preds[to]++;
            if (l->live[to]) continue;
            l->live[to] = 1;
            stack[depth++] = to;
        }
    }
    /* A run goes on with the one instruction that follows, where nothing else leads to it. */
    memset(l->mark[0], 0, c->count);
    l->order_count = 0;
    stack[depth++] = 0;
    while (depth) {
        uint32_t i = stack[--depth];
        while (!l->mark[0][i]) {
            const ms_inst *x = c->insts + i;
            const unsigned ways = WAYS(x);
            l->mark[0][i] = 1;
            l->order[l->order_count++] = i;
            /* The way on first: what is pushed last is written next. */
            if ((ways & 2) && x->other != UINT32_MAX && !(ways == 2 && l->preds[x->other] == 1)) stack[depth++] = x->other;
            if ((ways & 1) && x->next != UINT32_MAX && !(ways == 1 && l->preds[x->next] == 1)) stack[depth++] = x->next;
            if (ways == 1 && x->next != UINT32_MAX && l->preds[x->next] == 1) i = x->next;
            else if (ways == 2 && x->other != UINT32_MAX && l->preds[x->other] == 1) i = x->other;
            else break;
        }
    }
#undef WAYS
    free(stack);
    return true;
}
bool xdc_m65_lift(const xdc_m65_input *input, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *result)
{
    if (result) memset(result, 0, sizeof(*result));
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    const xdc_x64_input *in = input ? &input->base : NULL;
    uint32_t start, end;
    const xdc_m65_image body = {in ? in->code : NULL, in ? in->code_valid : NULL, in ? in->code_size : 0, in ? in->address : 0};
    if (!in || !in->code || !in->code_size || !in->x86_32 || in->parameter_count || in->callee_count > 64 || (in->callee_count && !in->callees) || in->return_type.kind == XDC_IR_FLOAT ||
        in->return_type.bits > 64 || !body_extent(&body, &start, &end)) {
        xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "6502: invalid function input");
        return false;
    }
    ms_lifter *l = calloc(1, sizeof(*l));
    if (!l) {
        xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "6502: lifter allocation");
        return false;
    }
    l->input = input;
    l->g = g;
    l->result = result;
    l->current = UINT32_MAX;
    l->address = in->address;
    (void)options;
    unsigned budget = MS_BUDGET;
    const char *problem = NULL;
    ms_summary sum;
    bool ok = true;
    if (!ms_function(&l->c, &input->program, start, end, true, MS_CAPACITY, NULL, &budget, &sum)) {
        i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "instruction allocation", start);
        ok = false;
    }
    if (ok && !sum.complete) {
        const bool decode = l->c.problem && !strcmp(l->c.problem, "an instruction this decompiler does not describe");
        i_error(l, XXDECOMPILER_UNSUPPORTED, decode ? "unsupported-semantics" : "stack-allocation", l->c.problem ? l->c.problem : "code that cannot be followed", where_of(&l->c, l->c.problem_inst));
        ok = false;
    }
    if (ok && ms_fits(&l->c)) {
        i_error(l, XXDECOMPILER_UNSUPPORTED, "signature", ms_fits(&l->c), start);
        ok = false;
    }
    if (ok && !ms_collect(&l->c, l->calls, 64, &l->call_count, &problem)) {
        i_error(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", problem ? problem : "direct call target scan", start);
        ok = false;
    }
    const size_t count = l->c.count;
    size_t variables = XDC_M65_FRAME0;
    if (ok) {
        l->low = l->c.low;
        l->high = l->c.stack_bytes > 0 ? l->c.stack_bytes : 0;
        variables += (size_t)(l->high - l->low);
        l->blocks = malloc((count + 1) * sizeof(*l->blocks));
        l->order = malloc((count + 1) * 2 * sizeof(*l->order));
        l->preds = malloc((count + 1) * sizeof(*l->preds));
        l->live = malloc(count + 1);
        l->mark[0] = malloc(count + 1);
        l->mark[1] = malloc(count + 1);
        l->shadow = malloc(variables * sizeof(*l->shadow));
        if (!l->blocks || !l->order || !l->preds || !l->live || !l->mark[0] || !l->mark[1] || !l->shadow) {
            i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", start);
            ok = false;
        }
    }
    ok = ok && pointer_branches(l);
    if (ok && !lift_order(l)) {
        i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", start);
        ok = false;
    }
    /* A block for each run: an instruction starts one unless it only follows the one written before it. */
    size_t block_count = 0;
    if (ok) {
        for (size_t k = 0; k < l->order_count; k++) {
            const uint32_t i = l->order[k];
            const ms_inst *before = k ? l->c.insts + l->order[k - 1] : NULL;
            const unsigned ways = before ? (before->pick ? 2u : (unsigned)before->edges & 3u) : 0;
            const bool follows = before && !(l->c.space.memory && (l->c.insts[i].op == O_RTS || is_call(&l->c, l->c.insts + i) || is_call(&l->c, before))) && l->preds[i] == 1 && ((ways == 1 && before->next == i) || (ways == 2 && before->other == i));
            l->blocks[i] = follows ? XDC_IR_NONE : 0;
            block_count += !follows;
        }
        if (block_count > 60000) {
            i_error(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "more code than this follows", start);
            ok = false;
        }
    }
    if (ok) {
        unsigned *widths = calloc(variables, sizeof(*widths));
        ok = widths != NULL;
        for (unsigned i = 0; ok && i < variables; i++)
            widths[i] = i < 16 ? 32 : i >= XDC_X64_VARIABLES ? 8 : ((i >= XDC_X64_XMM0 && i < XDC_X64_FP_STATE) || i >= XDC_X64_XMM_HIGH0) ? 64 : i < 21 ? 1 : 0;
        ok = ok && xdc_ir_graph_init(g, widths, variables, l->order_count * 96 + 4096 + block_count * variables, block_count * (l->c.space.memory ? 2 : 1) + 16);
        free(widths);
        if (!ok) i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", start);
    }
    if (ok) {
        g->external_objects = in->c_object_model;
        g->window16 = l->c.space.memory;
        xdc_ir_type pointer = i_type(32);
        pointer.kind = XDC_IR_POINTER;
        const xdc_ir_id stack = xdc_ir_make(g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, i_origin(l, 0));
        ok = xdc_ir_set_initial(g, XDC_X64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, i_memory(), NULL, 0, 0, i_origin(l, 0))) && xdc_ir_set_initial(g, XDC_X64_SP, stack);
        l->stack = stack;
        ms_signature(&l->c, &l->signature);
        /* Nothing holds anything but the arguments, which the entry writes. */
        for (unsigned v = 0; ok && v < 7; v++)
            if (v != 4 && v != 5) ok = xdc_ir_set_initial(g, v, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(32), NULL, 0, 0, i_origin(l, v)));
        for (unsigned i = XDC_X64_CF; ok && i <= XDC_X64_PF; i++) ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(1), NULL, 0, 0, i_origin(l, i)));
        for (unsigned i = XDC_M65_ZP0; ok && i < variables; i++) ok = xdc_ir_set_initial(g, i, xdc_ir_make(g, XDC_IR_UNDEFINED, i_type(8), NULL, 0, 0, i_origin(l, i)));
        if (!ok) i_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "entry state allocation", start);
    }
    /* A jump back to the first instruction: what the function has on entry
     * then needs a block before it, at an address no instruction has. */
    const bool looped = ok && (l->preds[0] > 0 || l->c.space.memory); /* Or its frame is made there. */
    uint32_t first = XDC_IR_NONE;
    if (looped) {
        first = xdc_ir_add_block(g, in->address + 0x20000);
        ok = first != XDC_IR_NONE;
    }
    for (size_t k = 0; ok && k < l->order_count; k++) {
        const uint32_t i = l->order[k];
        const ms_inst *x = l->c.insts + i;
        if (l->blocks[i] == XDC_IR_NONE) continue;
        l->blocks[i] = xdc_ir_add_block(g, !x->ctx && !x->copy && x->pc >= start && x->pc < end ? (uint64_t)XDC_M65_MEMORY + x->pc : (uint64_t)XDC_M65_MEMORY + 0x30000 + i);
        ok = l->blocks[i] != XDC_IR_NONE;
    }
    if (looped) {
        l->current = 0;
        l->address = in->address + 0x20000;
        for (size_t v = 0; v < variables; v++) l->shadow[v] = XDC_IR_NONE;
        ok = ok && xdc_ir_begin_block(g, first) && lift_entry(l) && xdc_ir_jump(g, l->blocks[0]);
    }
    for (size_t k = 0; ok && k < l->order_count; k++) {
        const uint32_t i = l->order[k];
        const ms_inst *x = l->c.insts + i;
        unsigned edges = 0;
        l->current = i;
        if (l->blocks[i] != XDC_IR_NONE) {
            l->sequence = 0;
            l->address = !x->ctx && !x->copy && x->pc >= start && x->pc < end ? (uint64_t)XDC_M65_MEMORY + x->pc : (uint64_t)XDC_M65_MEMORY + 0x30000 + i;
            ok = xdc_ir_begin_block(g, l->blocks[i]);
            for (size_t v = 0; v < variables; v++) l->shadow[v] = XDC_IR_NONE;
            if (ok && !k && !looped) ok = lift_entry(l);
        }
        l->before = l->c.states[i];
        ok = ok && (ms_step(&l->c, i, &l->before, &l->next, &l->other, &edges) || i_refuse(l, l->c.problem ? l->c.problem : "instruction semantics"));
        const unsigned ways = x->pick ? 2u : edges;
        /* A way that is taken leaves the state of that way. */
        if (ok && ways == 2) l->next = l->other;
        ok = ok && lift(l, ways);
        if (ok && x->op != O_BR && g->blocks[g->current_block].terminator == XDC_IR_OPEN) ok = numbers_at(l, ways == 1 ? x->next : ways == 2 ? x->other : UINT32_MAX, &l->next);
        if (ok && g->blocks[g->current_block].terminator == XDC_IR_OPEN) {
            /* Goes on: in this block where the next instruction only follows, else with a jump. */
            const uint32_t to = ways == 1 ? x->next : ways == 2 ? x->other : UINT32_MAX;
            const bool follows = to != UINT32_MAX && k + 1 < l->order_count && l->order[k + 1] == to && l->blocks[to] == XDC_IR_NONE;
            if (!follows) ok = to != UINT32_MAX ? block_of(l, to) != XDC_IR_NONE && xdc_ir_jump(g, block_of(l, to)) : xdc_ir_trap(g);
        }
        if (!ok && (!result || result->status == XXDECOMPILER_OK))
            i_error(l, g->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, g->error ? "resource-limit" : "unsupported-semantics", g->error ? g->error : "instruction semantics", where_of(&l->c, i));
    }
    free(l->shadow);
    free(l->blocks);
    free(l->order);
    free(l->preds);
    free(l->live);
    free(l->mark[0]);
    free(l->mark[1]);
    ms_free(&l->c);
    free(l);
    return ok;
}
