/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_source_cpp.h"
#include <stdlib.h>
#include <string.h>
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_risc_callee.h"
#include "xxdecompiler_pseudoc_x64_calls.h"
#include "xxdecompiler_pseudoc_x86_callee.h"

/* What a register or a word of the stack holds is a number that stands for one
 * value: two that hold the same number hold the same value. The numbers come
 * from a walk over the body, to a fixed point. */
enum { MADE_BY_ENTRY = 1, MADE_BY_JOIN, MADE_BY_CODE, LOADED, MOVED, CONSTANT, SUM };
enum {
    SPAN = 1 << 16,       /* Bytes of the body looked at. */
    VALUES = 1 << 16,
    WORDS = 48,           /* Words of the stack known at once. */
    REGISTERS = 34,
    EPOCH = 32,           /* What memory outside the stack holds: changes with each store. */
    STEPS = 1 << 20,
    LOST = 64,            /* Behind a call that removes an unknown number of words. */
    DEPTH = 3,            /* Virtual functions that end in virtual calls themselves. */
    RUNS = 96,
    FAMILIES = 32
};
enum { AT_CODE = 1, AT_LEADER = 2, AT_QUEUED = 4 };
typedef struct value {
    uint8_t kind;
    uint32_t a, b;
    int64_t by;
} value;
typedef struct word {
    uint32_t base, value;
    int32_t at;
    bool pushed, written; /* By PUSH; by a store that names the stack pointer. */
} word;
typedef struct state {
    uint32_t registers[REGISTERS];
    word words[WORDS];
    uint8_t word_count;
    bool seen;
} state;
enum { RESULT_NONE, RESULT_INT32, RESULT_INT64, RESULT_FLOAT32, RESULT_FLOAT64, RESULT_UNKNOWN, RESULT_INTEGER /* or nothing */ };
/* What the functions of one family take, all of them together. */
typedef struct taken {
    uint32_t family;
    bool open; /* A body may forward arguments its scan did not account for. */
    bool conflict, any; /* any: some body was read. */
    bool pop_known, reads_register; /* x86-32: ECX. */
    bool on_stack;      /* x86-32: a body reads words of the stack. */
    bool memory_result; /* ARM64: X8. */
    bool second;        /* The result goes on in a second register. */
    unsigned pop, slots;
    uint8_t general[16], floating[16], slot_bits[16];
    unsigned result;
} taken;
typedef struct site {
    uint64_t address;
    bool jump, resolved, failed, assumed;
    int pop;            /* x86-32: bytes the callee removes, -1: not known. */
    unsigned pops[4], pop_count; /* What it may be. */
    unsigned result;
    bool member;        /* x86-32: ECX is the object whose table the function comes from. */
    bool hidden;        /* `this` is the second argument. */
    bool other_register; /* x86-32: ECX is no argument. */
    taken what;
    /* Not x86-32: argument positions with nothing in them, and the widths of
     * what the body put in the others for this call. */
    bool looked;
    bool table;         /* The function comes from the table of the object it is passed. */
    bool reals;         /* One of them takes a floating value. */
    bool integers;      /* None of those it may be takes or returns a floating value. */
    uint32_t lost;
    uint32_t made;      /* x64: XMM registers in which this body leaves a value on every way here. */
    uint8_t general[8], floating[8];
} site;
/* The families of a slot, read once for a body. */
typedef struct read_slot {
    uint32_t slot;
    size_t count;
    taken families[FAMILIES];
} read_slot;
enum { SLOTS = 24 };
typedef struct walk {
    const xxdecompiler_source_function *f;
    xdc_x86_image image;
    xdc_arm64_code arm;
    bool x86, x64, a64, windows;
    unsigned width, sp, bp;
    size_t size;
    unsigned char *flags;
    uint32_t *leader; /* Index + 1 of its state. */
    state *states;
    size_t state_count, state_room;
    uint32_t *queue;
    size_t head, tail;
    value *values;
    uint32_t *table;
    size_t value_count;
    site sites[XDC_CPP_SITES];
    size_t site_count;
    size_t steps;
    unsigned runs, depth;
    read_slot *read;
    size_t read_count;
    size_t prologue;    /* x86-32: bytes of it: what only saves registers and makes room. */
    int64_t level;      /* x86-32: the stack pointer behind the prologue; arguments lie below. */
    int own_pop;        /* x86-32: bytes the body removes from its caller's stack, -1: not known. */
    bool framed;        /* x86-32: EBP is the frame's register, by which the body reaches its variables. */
    xdc_x86_callee_contract own; /* x86 */
    bool takes_register; /* x86-32: the body reads ECX as it got it. */
    bool returns, other_result; /* x86: it returns; with something else in (R)AX than its first argument. */
    uint64_t inputs;    /* inputs_of, 0: not made yet. */
    bool no_memory, gave_up, wrong; /* wrong: the stack does not come out even. */
} walk;

static uint32_t number_of(walk *w, unsigned kind, uint32_t a, uint32_t b, int64_t by)
{
    uint64_t h = (kind * UINT64_C(0x9e3779b97f4a7c15)) ^ a;
    h = (h ^ h >> 29) * UINT64_C(0xbf58476d1ce4e5b9) + b;
    h = (h ^ h >> 32) * UINT64_C(0x94d049bb133111eb) + (uint64_t)by;
    h ^= h >> 31;
    for (size_t i = (size_t)h & (2 * VALUES - 1);; i = (i + 1) & (2 * VALUES - 1)) {
        const uint32_t n = w->table[i];
        if (!n) {
            if (w->value_count >= VALUES) {
                w->gave_up = true;
                return 1;
            }
            w->values[w->value_count] = (value){(uint8_t)kind, a, b, by};
            return w->table[i] = (uint32_t)++w->value_count;
        }
        const value *v = w->values + n - 1;
        if (v->kind == kind && v->a == a && v->b == b && v->by == by) return n;
    }
}
static const value *value_of(const walk *w, uint32_t n) { return w->values + n - 1; }
static uint32_t moved(walk *w, uint32_t n, int64_t by)
{
    const value v = *value_of(w, n);
    if (v.kind == MOVED) n = v.a, by += v.by;
    else if (v.kind == CONSTANT) n = 0, by += v.by;
    if (w->width == 4) by = (int32_t)(uint32_t)(uint64_t)by;
    return !n ? number_of(w, CONSTANT, 0, 0, by) : by ? number_of(w, MOVED, n, 0, by) : n;
}
static uint32_t split(const walk *w, uint32_t n, int64_t *by)
{
    const value *v = value_of(w, n);
    *by = v->kind == MOVED ? v->by : 0;
    return v->kind == MOVED ? v->a : n;
}
/* Of two registers: an object's part whose place the object itself states. */
static uint32_t sum(walk *w, uint32_t a, uint32_t b)
{
    int64_t x, y;
    a = split(w, a, &x), b = split(w, b, &y);
    if (value_of(w, a)->kind == CONSTANT || value_of(w, b)->kind == CONSTANT) {
        const bool first = value_of(w, a)->kind == CONSTANT;
        return moved(w, first ? b : a, x + y + value_of(w, first ? a : b)->by);
    }
    return moved(w, number_of(w, SUM, a < b ? a : b, a < b ? b : a, 0), x + y);
}
/* The stack pointer as the body got it, or as the body aligned it. */
static bool stack_value(const walk *w, uint32_t n)
{
    const value *v = value_of(w, n);
    return (v->kind == MADE_BY_ENTRY && v->a == w->sp) || (v->kind == MADE_BY_CODE && (v->b == w->sp || v->b == w->sp + LOST));
}
static uint32_t made(walk *w, size_t at, unsigned what) { return number_of(w, MADE_BY_CODE, (uint32_t)at, what, 0); }
static void forget(state *s, uint32_t base, int64_t at, unsigned size, unsigned width)
{
    for (unsigned i = 0; i < s->word_count;)
        if (s->words[i].base == base && s->words[i].at < at + (int64_t)size && at < s->words[i].at + (int64_t)width) s->words[i] = s->words[--s->word_count];
        else i++;
}
static void keep(state *s, uint32_t base, int64_t at, uint32_t n)
{
    if (at < INT32_MIN || at > INT32_MAX) return;
    if (s->word_count == WORDS) {
        memmove(s->words, s->words + 1, (WORDS - 1) * sizeof(*s->words));
        s->word_count--;
    }
    s->words[s->word_count++] = (word){base, n, (int32_t)at, false, false};
}
static void store(walk *w, state *s, size_t at, uint32_t address, unsigned size, uint32_t n)
{
    int64_t by;
    const uint32_t base = split(w, address, &by);
    if (!stack_value(w, base)) {
        s->registers[EPOCH] = made(w, at, EPOCH);
        return;
    }
    forget(s, base, by, size, w->width);
    if (size < w->width) keep(s, base, by, made(w, at, 44));
    else if (n && size == w->width) keep(s, base, by, n);
    else
        for (unsigned i = 0; size >= w->width && i < size / w->width && i < 4; i++) keep(s, base, by + (int64_t)(i * w->width), made(w, at, 40 + i));
}
static uint32_t load(walk *w, state *s, uint32_t address)
{
    int64_t by;
    const uint32_t base = split(w, address, &by);
    const bool stack = stack_value(w, base);
    for (unsigned i = 0; stack && i < s->word_count; i++)
        if (s->words[i].base == base && s->words[i].at == by) return s->words[i].value;
    return number_of(w, LOADED, base, stack ? 0 : s->registers[EPOCH], by);
}
static bool stack_word(const walk *w, const state *s, unsigned index, uint32_t *n)
{
    int64_t by;
    const uint32_t base = split(w, s->registers[w->sp], &by);
    if (!stack_value(w, base)) return false;
    for (unsigned i = 0; i < s->word_count; i++)
        if (s->words[i].base == base && s->words[i].at == by + (int64_t)index * w->width) {
            *n = s->words[i].value;
            return true;
        }
    return false;
}
static word *word_of(const walk *w, state *s, int64_t offset)
{
    int64_t by;
    const uint32_t base = split(w, s->registers[w->sp], &by);
    for (unsigned i = 0; stack_value(w, base) && i < s->word_count; i++)
        if (s->words[i].base == base && s->words[i].at == by + offset) return s->words + i;
    return NULL;
}
/* x86-32: words on the top of the stack that may be arguments: neither what
 * the prologue saved nor, as far as that shows, a local variable. *open: there
 * may be more. */
static unsigned words_ready(const walk *w, state *s, bool *open)
{
    unsigned n = 0;
    int64_t by;
    const uint32_t base = split(w, s->registers[w->sp], &by);
    const value *b = value_of(w, base);
    const bool entry = b->kind == MADE_BY_ENTRY && b->a == w->sp;
    *open = !stack_value(w, base) || (b->kind == MADE_BY_CODE && b->b == w->sp + LOST);
    for (; n < 32; n++) {
        const word *x = word_of(w, s, (int64_t)n * 4);
        if (!x || (w->framed ? !x->pushed && !x->written : entry && x->at >= w->level)) break;
        const value *v = value_of(w, x->value);
        if (v->kind == MADE_BY_ENTRY && (v->a == 3 || v->a == 5 || v->a == 6 || v->a == 7 || (v->a < 3 && !w->takes_register))) break;
    }
    return n;
}
/* What a function was passed on the stack is its own: it may hold anything
 * when it returns. */
static void consume(const walk *w, state *s, unsigned count, bool all_pushed)
{
    for (unsigned i = 0; i < 64; i++) {
        word *x = word_of(w, s, (int64_t)i * w->width);
        if (i >= count && (!all_pushed || !x || !x->pushed)) break;
        if (x) *x = s->words[--s->word_count];
    }
}
/* ---- x86 ---- */
static int general(unsigned r, unsigned *bits)
{
    if (r >= CDISASM_X86_REG_RAX && r <= CDISASM_X86_REG_R15) return *bits = 64, (int)(r - CDISASM_X86_REG_RAX);
    if (r >= CDISASM_X86_REG_EAX && r <= CDISASM_X86_REG_R15D) return *bits = 32, (int)(r - CDISASM_X86_REG_EAX);
    if (r >= CDISASM_X86_REG_AX && r <= CDISASM_X86_REG_R15W) return *bits = 16, (int)(r - CDISASM_X86_REG_AX);
    if (r >= CDISASM_X86_REG_AL && r <= CDISASM_X86_REG_BL) return *bits = 8, (int)(r - CDISASM_X86_REG_AL);
    if (r >= CDISASM_X86_REG_AH && r <= CDISASM_X86_REG_BH) return *bits = 8, (int)(r - CDISASM_X86_REG_AH);
    if (r >= CDISASM_X86_REG_SPL && r <= CDISASM_X86_REG_R15B) return *bits = 8, (int)(r - CDISASM_X86_REG_SPL + 4);
    return -1;
}
/* A whole register, or -1. */
static int whole(const walk *w, const cdisasm_opcode *o)
{
    unsigned bits = 0;
    const int r = o->type == CDISASM_OPERAND_REGISTER ? general(o->reg, &bits) : -1;
    return r >= 0 && bits == w->width * 8 ? r : -1;
}
/* The number of a memory operand's address, or 0. */
static uint32_t address_of(walk *w, const state *s, const cdisasm_instruction *d, const cdisasm_opcode *o)
{
    unsigned bits = 0;
    if (o->type != CDISASM_OPERAND_MEMORY || o->segment_reg || (o->index_reg && (o->scale > 1 || !o->base_reg))) return 0;
    if (o->base_reg == CDISASM_X86_REG_RIP) return number_of(w, CONSTANT, 0, 0, (int64_t)(d->address + d->opcode_size + o->imm));
    const int64_t by = w->width == 4 ? (int32_t)(uint32_t)o->imm : (int64_t)o->imm;
    if (!o->base_reg) return number_of(w, CONSTANT, 0, 0, by);
    const int r = general(o->base_reg, &bits);
    if (r < 0 || bits != w->width * 8) return 0;
    const int x = o->index_reg ? general(o->index_reg, &bits) : -1;
    if (o->index_reg && (x < 0 || bits != w->width * 8)) return 0;
    return moved(w, x < 0 ? s->registers[r] : sum(w, s->registers[r], s->registers[x]), by);
}
static bool ends_far(const xdc_x86_callee_contract *c) { return !c->returns && !c->path_lost && !c->unread && !c->cut; }
/* The function an import's slot leads to, or 0. */
static uint64_t import_at(const walk *w, uint64_t slot)
{
    for (size_t i = 0; i < w->f->import_slot_count; i++)
        if (w->f->import_slots[i].slot == slot) return w->f->import_slots[i].target;
    return 0;
}
/* What a call does to the registers, the memory and (x86-32) the stack. */
static bool called(walk *w, state *s, size_t at, uint64_t target)
{
    static const unsigned char volatile_general[] = {0, 1, 2, 8, 9, 10, 11, 6, 7};
    int pop = w->x64 ? 0 : -1;
    unsigned slots = w->windows ? 4 : 0;
    bool variadic = false;
    if (target) {
        for (size_t i = 0; i < w->f->callee_count; i++)
            if (w->f->callees[i].address == target) {
                if (w->f->callees[i].does_not_return) return false;
                if (!w->f->callees[i].infer_prototype && pop < 0) pop = (int)w->f->callees[i].stack_pop;
            }
        xdc_x86_callee_contract c;
        if (!xdc_x86_callee_scan(&w->image, target, &c)) {
            w->no_memory = true;
            return false;
        }
        if (target >= w->image.address && target - w->image.address < w->image.size) {
            if (ends_far(&c) && c.complete) return false;
            if (pop < 0 && c.stack_pop_known) pop = (int)c.stack_pop;
            slots += c.stack_slots;
            variadic = c.frame_address;
        }
    } else
        for (size_t i = 0; i < w->site_count; i++)
            if (w->sites[i].address == w->f->address + at && pop < 0) pop = w->sites[i].pop;
    consume(w, s, slots, !w->x64 && (variadic || !target));
    const unsigned count = w->x64 ? (w->windows ? 7 : 9) : 3;
    for (unsigned i = 0; i < count; i++) s->registers[volatile_general[i]] = made(w, at, volatile_general[i]);
    s->registers[EPOCH] = made(w, at, EPOCH);
    if (pop < 0) {
        /* Where the stack pointer is now nobody knows; the frame's words stay. */
        s->registers[w->sp] = made(w, at, w->sp + LOST);
        return true;
    }
    int64_t by;
    s->registers[w->sp] = moved(w, s->registers[w->sp], pop);
    const uint32_t base = split(w, s->registers[w->sp], &by);
    for (unsigned i = 0; i < s->word_count;)
        if (s->words[i].base == base && s->words[i].at < by) s->words[i] = s->words[--s->word_count];
        else i++;
    return true;
}
/* MOV [ESP+k],x: an argument, where the variables are reached otherwise. */
static void mark_written(const walk *w, state *s, const cdisasm_opcode *o)
{
    unsigned bits = 0;
    const int r = general(o->base_reg, &bits);
    /* Clang without optimisation copies ESP first. */
    const bool top = o->base_reg == CDISASM_X86_REG_ESP || (r >= 0 && r != (int)w->bp && bits == 32 && s->registers[r] == s->registers[w->sp]);
    for (unsigned i = 0; !w->x64 && top && !o->index_reg && i < (o->size + 3u) / 4 && i < 4; i++) {
        word *x = word_of(w, s, (int64_t)(int32_t)(uint32_t)o->imm + i * 4);
        if (x) x->written = true;
    }
}
static void step_x86(walk *w, state *s, const cdisasm_instruction *d, size_t at)
{
    uint32_t *const r = s->registers;
    const cdisasm_opcode *const to = d->opcode, *const from = d->opcode + 1;
    const int target = d->operand_count ? whole(w, to) : -1, source = d->operand_count > 1 ? whole(w, from) : -1;
    unsigned bits;
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOV:
            if (target >= 0) {
                if (source >= 0) r[target] = r[source];
                else if (from->type == CDISASM_OPERAND_IMMEDIATE) r[target] = number_of(w, CONSTANT, 0, 0, w->width == 4 ? (int32_t)(uint32_t)from->imm : (int64_t)from->imm);
                else {
                    const uint32_t a = address_of(w, s, d, from);
                    r[target] = a ? load(w, s, a) : made(w, at, (unsigned)target);
                }
                return;
            }
            if (to->type == CDISASM_OPERAND_MEMORY && to->size == w->width) {
                const uint32_t a = address_of(w, s, d, to);
                if (a) {
                    store(w, s, at, a, w->width, source >= 0 ? r[source] : from->type == CDISASM_OPERAND_IMMEDIATE ? number_of(w, CONSTANT, 0, 0, w->width == 4 ? (int32_t)(uint32_t)from->imm : (int64_t)from->imm) : 0);
                    mark_written(w, s, to);
                    return;
                }
            }
            break;
        case CDISASM_X86_NAME_LEA:
            if (target >= 0) {
                const uint32_t a = address_of(w, s, d, from);
                r[target] = a ? a : made(w, at, (unsigned)target);
                return;
            }
            break;
        case CDISASM_X86_NAME_PUSH: {
            uint32_t n = 0;
            if (target >= 0) n = r[target];
            else if (to->type == CDISASM_OPERAND_IMMEDIATE) n = number_of(w, CONSTANT, 0, 0, (int64_t)to->imm);
            else {
                const uint32_t a = address_of(w, s, d, to);
                if (a) n = load(w, s, a);
            }
            r[w->sp] = moved(w, r[w->sp], -(int64_t)w->width);
            store(w, s, at, r[w->sp], w->width, n);
            if (!w->x64) {
                word *x = word_of(w, s, 0);
                const value *v = n ? value_of(w, n) : NULL;
                if (x) x->pushed = v && !(v->kind == MADE_BY_ENTRY && (at < w->prologue || v->a == 3 || v->a == 5 || v->a == 6 || v->a == 7));
                /* Takes back what a callee removed from the area for arguments (GCC -Os). */
                const value *b = x ? value_of(w, x->base) : NULL;
                if (b && w->f->cplusplus_itanium && b->kind == MADE_BY_ENTRY && b->a == w->sp && at >= w->prologue && x->at >= w->level) x->pushed = false;
            }
            return;
        }
        case CDISASM_X86_NAME_POP:
            if (target >= 0) {
                const uint32_t n = load(w, s, r[w->sp]);
                r[w->sp] = moved(w, r[w->sp], w->width);
                r[target] = n;
                return;
            }
            r[w->sp] = moved(w, r[w->sp], w->width);
            break;
        case CDISASM_X86_NAME_ENTER: /* PUSH EBP; MOV EBP,ESP; SUB ESP,n */
            if (d->operand_count != 2 || to->type != CDISASM_OPERAND_IMMEDIATE || from->type != CDISASM_OPERAND_IMMEDIATE || from->imm) break;
            r[w->sp] = moved(w, r[w->sp], -(int64_t)w->width);
            store(w, s, at, r[w->sp], w->width, r[w->bp]);
            r[w->bp] = r[w->sp];
            r[w->sp] = moved(w, r[w->sp], -(int64_t)(uint16_t)to->imm);
            return;
        case CDISASM_X86_NAME_LEAVE:
            r[w->sp] = r[w->bp];
            r[w->bp] = load(w, s, r[w->sp]);
            r[w->sp] = moved(w, r[w->sp], w->width);
            return;
        case CDISASM_X86_NAME_ADD:
        case CDISASM_X86_NAME_SUB:
            if (target >= 0 && from->type == CDISASM_OPERAND_IMMEDIATE) {
                const int64_t by = w->width == 4 ? (int32_t)(uint32_t)from->imm : (int64_t)from->imm;
                r[target] = moved(w, r[target], d->name_id == CDISASM_X86_NAME_ADD ? by : -by);
                return;
            }
            if (d->name_id == CDISASM_X86_NAME_ADD && target >= 0 && target != (int)w->sp && target != (int)w->bp) {
                const uint32_t a = source >= 0 ? 0 : address_of(w, s, d, from);
                if (source >= 0 || (a && from->size == w->width)) {
                    r[target] = sum(w, r[target], source >= 0 ? r[source] : load(w, s, a));
                    return;
                }
            }
            break;
        case CDISASM_X86_NAME_MUL:
        case CDISASM_X86_NAME_DIV:
        case CDISASM_X86_NAME_IDIV:
        case CDISASM_X86_NAME_IMUL:
            if (d->name_id != CDISASM_X86_NAME_IMUL || d->operand_count < 2) r[0] = made(w, at, 0), r[2] = made(w, at, 2);
            break;
        case CDISASM_X86_NAME_CWD:
        case CDISASM_X86_NAME_CDQ:
        case CDISASM_X86_NAME_CQO: r[2] = made(w, at, 2); return;
        case CDISASM_X86_NAME_CBW:
        case CDISASM_X86_NAME_CWDE:
        case CDISASM_X86_NAME_CDQE:
        case CDISASM_X86_NAME_CMPXCHG: r[0] = made(w, at, 0); break;
        case CDISASM_X86_NAME_CPUID: r[3] = made(w, at, 3), r[1] = made(w, at, 1); /* Falls through. */
        case CDISASM_X86_NAME_RDTSC: r[0] = made(w, at, 0), r[2] = made(w, at, 2); return;
        case CDISASM_X86_NAME_MOVSB:
        case CDISASM_X86_NAME_MOVSW:
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_MOVSQ:
        case CDISASM_X86_NAME_STOSB:
        case CDISASM_X86_NAME_STOSW:
        case CDISASM_X86_NAME_STOSD:
        case CDISASM_X86_NAME_STOSQ:
        case CDISASM_X86_NAME_LODSB:
        case CDISASM_X86_NAME_LODSW:
        case CDISASM_X86_NAME_LODSD:
        case CDISASM_X86_NAME_LODSQ:
        case CDISASM_X86_NAME_SCASB:
        case CDISASM_X86_NAME_SCASW:
        case CDISASM_X86_NAME_SCASD:
        case CDISASM_X86_NAME_SCASQ:
        case CDISASM_X86_NAME_CMPSB:
        case CDISASM_X86_NAME_CMPSW:
        case CDISASM_X86_NAME_CMPSD:
        case CDISASM_X86_NAME_CMPSQ:
            if (d->operand_count >= 2 && (to->type == CDISASM_OPERAND_REGISTER || from->type == CDISASM_OPERAND_REGISTER) && d->name_id != CDISASM_X86_NAME_STOSD) {
                const unsigned x = to->type == CDISASM_OPERAND_REGISTER ? to->reg : from->reg;
                if (general(x, &bits) < 0) break; /* The scalar instruction of the same name. */
            }
            r[0] = made(w, at, 0), r[1] = made(w, at, 1), r[6] = made(w, at, 6), r[7] = made(w, at, 7), r[EPOCH] = made(w, at, EPOCH);
            return;
        default: break;
    }
    for (unsigned i = 0; i < d->operand_count; i++) {
        const cdisasm_opcode *const o = d->opcode + i;
        if (!(o->access & CDISASM_OPERAND_ACCESS_WRITE)) continue;
        if (o->type == CDISASM_OPERAND_REGISTER) {
            const int k = general(o->reg, &bits);
            if (k >= 0) r[k] = made(w, at, (unsigned)k);
        } else if (o->type == CDISASM_OPERAND_MEMORY) {
            const uint32_t a = address_of(w, s, d, o);
            if (a) store(w, s, at, a, o->size ? o->size : 1, 0), mark_written(w, s, o);
            else r[EPOCH] = made(w, at, EPOCH);
        }
    }
}
/* ---- ARM64 ---- */
static uint32_t word_at(const walk *w, size_t at)
{
    const uint8_t *c = w->f->code + at;
    return c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24;
}
static int64_t extended(uint32_t x, unsigned bits) { return (int64_t)((uint64_t)x << (64 - bits)) >> (64 - bits); }
static void write_a64(walk *w, state *s, size_t at, unsigned r)
{
    if (r < 31) s->registers[r] = made(w, at, r);
}
static void step_a64(walk *w, state *s, uint32_t o, size_t at)
{
    uint32_t *const r = s->registers;
    const unsigned d = o & 31, n = o >> 5 & 31, m = o >> 16 & 31;
    const int64_t scaled = (int64_t)(o >> 10 & 0xfff) * 8, plain = extended(o >> 12 & 0x1ff, 9), paired = extended(o >> 15 & 0x7f, 7) * 8;
    if ((o & 0xffc00000) == 0xf9400000) { /* LDR Xd, [Xn, #scaled] */
        const uint32_t x = load(w, s, moved(w, r[n], scaled));
        if (d < 31) r[d] = x;
    } else if ((o & 0xffe00000) == 0xf8400000 && (o >> 10 & 3) != 2 && !(o >> 21 & 1)) {
        const unsigned how = o >> 10 & 3;
        const uint32_t x = load(w, s, how == 1 ? r[n] : moved(w, r[n], plain));
        if (how) r[n] = moved(w, r[n], plain);
        if (d < 31) r[d] = x;
    } else if ((o & 0xffc00000) == 0xf9000000) store(w, s, at, moved(w, r[n], scaled), 8, d < 31 ? r[d] : number_of(w, CONSTANT, 0, 0, 0));
    else if ((o & 0xffe00000) == 0xf8000000 && (o >> 10 & 3) != 2) {
        const unsigned how = o >> 10 & 3;
        store(w, s, at, how == 1 ? r[n] : moved(w, r[n], plain), 8, d < 31 ? r[d] : number_of(w, CONSTANT, 0, 0, 0));
        if (how) r[n] = moved(w, r[n], plain);
    } else if ((o & 0xfe000000) == 0xa8000000 && (o >> 23 & 3)) { /* LDP and STP of X registers. */
        const unsigned how = o >> 23 & 3, e = o >> 10 & 31;
        const uint32_t a = how == 1 ? r[n] : moved(w, r[n], paired);
        if (o >> 22 & 1) {
            const uint32_t x = load(w, s, a), y = load(w, s, moved(w, a, 8));
            if (how != 2) r[n] = moved(w, r[n], paired);
            if (d < 31) r[d] = x;
            if (e < 31) r[e] = y;
        } else {
            store(w, s, at, a, 8, d < 31 ? r[d] : number_of(w, CONSTANT, 0, 0, 0));
            store(w, s, at, moved(w, a, 8), 8, e < 31 ? r[e] : number_of(w, CONSTANT, 0, 0, 0));
            if (how != 2) r[n] = moved(w, r[n], paired);
        }
    } else if ((o & 0x7f800000) == 0x11000000 || (o & 0x7f800000) == 0x51000000) { /* ADD, SUB with a constant. */
        const int64_t by = (int64_t)(o >> 10 & 0xfff) << (o >> 22 & 1 ? 12 : 0);
        r[d] = o >> 31 ? moved(w, r[n], o >> 30 & 1 ? -by : by) : made(w, at, d);
    } else if ((o & 0xffe0ffe0) == 0xaa0003e0) { /* MOV Xd, Xm */
        if (d < 31) r[d] = m < 31 ? r[m] : number_of(w, CONSTANT, 0, 0, 0);
    } else if ((o & 0xffe0fc00) == 0x8b000000 && n < 31 && m < 31) { /* ADD Xd, Xn, Xm */
        if (d < 31) r[d] = sum(w, r[n], r[m]);
    } else if ((o & 0xffe0fc00) == 0xf8606800) { /* LDR Xd, [Xn, Xm] */
        const uint32_t x = m < 31 ? load(w, s, sum(w, r[n], r[m])) : load(w, s, r[n]);
        if (d < 31) r[d] = x;
    } else if ((o & 0x9f000000) == 0x90000000) { /* ADRP */
        if (d < 31) r[d] = number_of(w, CONSTANT, 0, 0, (int64_t)(((w->f->address + at) & ~UINT64_C(0xfff)) + ((uint64_t)extended((o >> 5 & 0x7ffff) << 2 | (o >> 29 & 3), 21) << 12)));
    } else if ((o & 0x0a000000) == 0x08000000) { /* Any other load or store. */
        const bool vector = o >> 26 & 1;
        const bool pair = (o & 0x3a000000) == 0x28000000;
        const bool single = (o & 0x3a000000) == 0x38000000;
        const bool reads = single ? (o >> 22 & 3) != 0 && !(vector && (o >> 22 & 3) == 2) : (o >> 22 & 1) != 0;
        if (!reads) {
            int64_t by;
            if (!stack_value(w, split(w, r[n], &by))) r[EPOCH] = made(w, at, EPOCH);
            else if (vector && (o & 0xffc00000) == 0xfd000000) store(w, s, at, moved(w, r[n], scaled), 8, 0);
        }
        if (!vector && reads) {
            write_a64(w, s, at, d);
            if (pair) write_a64(w, s, at, o >> 10 & 31);
        } else if (!vector && !pair && !single) write_a64(w, s, at, m); /* The status of an exclusive store. */
        if ((pair && (o >> 23 & 3) != 2) || (single && !(o >> 24 & 1) && !(o >> 21 & 1) && (o >> 10 & 1))) r[n] = made(w, at, n == 31 ? 95 : n);
    } else if ((o & 0x0e000000) == 0x0e000000) { /* Floating and vector operations; some leave an integer. */
        if ((o & 0x7f20fc00) == 0x1e200000 && ((o >> 16 & 7) < 2 || (o >> 16 & 7) > 3)) write_a64(w, s, at, d);
        else if ((o & 0xbfe0fc00) == 0x0e003c00 || (o & 0xbfe0fc00) == 0x0e002c00) write_a64(w, s, at, d);
    } else write_a64(w, s, at, d);
}
/* ---- The walk ---- */
/* Where the instruction at `at` goes on: false at the body's end. */
typedef struct way {
    uint32_t length;
    bool next, call, indirect, lost;
    uint64_t target;       /* Of a direct branch or call. */
    bool branch;
    unsigned through;      /* Register of an indirect one, or 64 for a memory operand. */
    cdisasm_instruction d;
    uint32_t o;
} way;
static bool way_at(const walk *w, size_t at, way *x)
{
    memset(x, 0, offsetof(way, d));
    if (at >= w->size) return false;
    x->next = true;
    if (w->a64) {
        if (at + 4 > w->size || (w->f->code_valid && !(w->f->code_valid[at] && w->f->code_valid[at + 3]))) return false;
        const uint32_t o = x->o = word_at(w, at);
        const uint64_t here = w->f->address + at;
        x->length = 4;
        if ((o & 0x7c000000) == 0x14000000) {
            x->target = here + (uint64_t)(extended(o & 0x3ffffff, 26) * 4);
            x->call = o >> 31;
            x->branch = !x->call;
            x->next = x->call;
        } else if ((o & 0xff000010) == 0x54000000 || (o & 0x7e000000) == 0x34000000) x->branch = true, x->target = here + (uint64_t)(extended(o >> 5 & 0x7ffff, 19) * 4);
        else if ((o & 0x7e000000) == 0x36000000) x->branch = true, x->target = here + (uint64_t)(extended(o >> 5 & 0x3fff, 14) * 4);
        else if ((o & 0xffdffc1f) == 0xd61f0000) x->indirect = true, x->call = o >> 21 & 1, x->next = x->call, x->through = o >> 5 & 31;
        else if ((o & 0xfffffc1f) == 0xd65f0000 || (o & 0xffe0001f) == 0xd4200000 || !(o >> 16)) x->next = false;
        return true;
    }
    x->length = xdc_x86_decode_at(&w->image, w->f->address + at, &x->d);
    if (!x->length || at + x->length > w->size) return false;
    const cdisasm_instruction *const d = &x->d;
    if (d->name_id == CDISASM_X86_NAME_RET || d->name_id == CDISASM_X86_NAME_INT3 || d->name_id == CDISASM_X86_NAME_UD2 || d->name_id == CDISASM_X86_NAME_HLT) x->next = false;
    else if (d->name_id == CDISASM_X86_NAME_CALL || (d->opcode_groups & CDISASM_GROUP_JUMP)) {
        unsigned bits;
        x->call = d->name_id == CDISASM_X86_NAME_CALL;
        x->next = d->name_id != CDISASM_X86_NAME_JMP;
        if (d->operand_count != 1) return x->next;
        if (d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE) {
            x->target = w->width == 4 ? (uint32_t)d->opcode[0].imm : d->opcode[0].imm;
            x->branch = !x->call;
        } else {
            x->indirect = true;
            x->through = d->opcode[0].type == CDISASM_OPERAND_REGISTER ? (unsigned)general(d->opcode[0].reg, &bits) : 64;
        }
    }
    return true;
}
static state *state_at(walk *w, size_t at)
{
    if (w->leader[at]) return w->states + w->leader[at] - 1;
    if (w->state_count == w->state_room) {
        const size_t room = w->state_room ? w->state_room * 2 : 32;
        state *grown = realloc(w->states, room * sizeof(*grown));
        if (!grown) {
            w->no_memory = true;
            return NULL;
        }
        w->states = grown;
        w->state_room = room;
    }
    memset(w->states + w->state_count, 0, sizeof(*w->states));
    w->leader[at] = (uint32_t)++w->state_count;
    return w->states + w->state_count - 1;
}
static void enqueue(walk *w, size_t at)
{
    if (w->flags[at] & AT_QUEUED) return;
    w->flags[at] |= AT_QUEUED;
    w->queue[w->tail] = (uint32_t)at;
    w->tail = (w->tail + 1) % (w->size + 1);
}
static void unknown_state(walk *w, state *s, size_t at)
{
    for (unsigned i = 0; i < REGISTERS; i++) s->registers[i] = number_of(w, MADE_BY_JOIN, (uint32_t)at, i, 0);
    s->word_count = 0;
    s->seen = true;
}
static void join(walk *w, size_t at, const state *from)
{
    state *to = state_at(w, at);
    bool changed = false;
    if (!to) return;
    if (!to->seen) {
        *to = *from;
        to->seen = changed = true;
    } else {
        for (unsigned i = 0; i < REGISTERS; i++)
            if (to->registers[i] != from->registers[i]) {
                const uint32_t n = number_of(w, MADE_BY_JOIN, (uint32_t)at, i, 0);
                if (to->registers[i] != n) to->registers[i] = n, changed = true;
            }
        for (unsigned i = 0; i < to->word_count;) {
            bool same = false;
            for (unsigned k = 0; k < from->word_count && !same; k++) same = from->words[k].base == to->words[i].base && from->words[k].at == to->words[i].at && from->words[k].value == to->words[i].value;
            if (same) i++;
            else to->words[i] = to->words[--to->word_count], changed = true;
        }
    }
    if (changed) enqueue(w, at);
}
static bool inside(const walk *w, uint64_t target, size_t *at)
{
    if (target < w->f->address || target - w->f->address >= w->size) return false;
    *at = (size_t)(target - w->f->address);
    return !w->a64 || !(*at & 3);
}
/* x86-32: JMP [table + register * 4], the cases that lead into the body. */
static size_t table_case(const walk *w, const cdisasm_instruction *d, uint32_t i)
{
    const cdisasm_opcode *o = d->opcode;
    size_t at;
    if (w->x64 || !d->operand_count || o->type != CDISASM_OPERAND_MEMORY || !o->index_reg || o->base_reg || o->scale != 4) return 0;
    const uint64_t slot = (uint32_t)o->imm + (uint64_t)i * 4;
    if (slot < w->image.address || slot - w->image.address > w->image.size || w->image.size - (size_t)(slot - w->image.address) < 4) return 0;
    const uint8_t *b = w->image.code + (size_t)(slot - w->image.address);
    return inside(w, b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24, &at) ? at : 0;
}
/* Finds the body's instructions and the places where paths meet. */
static bool explore(walk *w, size_t start)
{
    bool any = false;
    if (w->flags[start] & AT_CODE) return false;
    w->flags[start] |= AT_LEADER;
    enqueue(w, start);
    while (w->head != w->tail) {
        size_t at = w->queue[w->head];
        w->head = (w->head + 1) % (w->size + 1);
        w->flags[at] &= (unsigned char)~AT_QUEUED;
        way x;
        for (; !(w->flags[at] & AT_CODE) && way_at(w, at, &x); at += x.length) {
            size_t to;
            if (++w->steps > STEPS) return w->gave_up = true, any;
            w->flags[at] |= AT_CODE;
            if (x.branch && inside(w, x.target, &to)) {
                w->flags[to] |= AT_LEADER;
                if (!(w->flags[to] & AT_CODE)) enqueue(w, to);
            }
            any = any || x.indirect;
            for (uint32_t i = 0; x.indirect && !x.call && !w->a64 && i < 1024 && (to = table_case(w, &x.d, i)) != 0; i++) {
                w->flags[to] |= AT_LEADER;
                if (!(w->flags[to] & AT_CODE)) enqueue(w, to);
            }
            if (!x.next || at + x.length >= w->size) break;
            if (w->flags[at + x.length] & AT_CODE) w->flags[at + x.length] |= AT_LEADER;
        }
    }
    return any;
}
static site *site_at(walk *w, uint64_t address)
{
    for (size_t i = 0; i < w->site_count; i++)
        if (w->sites[i].address == address) return w->sites + i;
    return NULL;
}
/* MOV ESP,EBP; LEAVE; LEA ESP,[EBP-k] */
static bool releases(const cdisasm_instruction *d)
{
    if (d->name_id == CDISASM_X86_NAME_LEAVE) return true;
    if (d->operand_count != 2 || d->opcode[0].type != CDISASM_OPERAND_REGISTER || d->opcode[0].reg != CDISASM_X86_REG_ESP) return false;
    return (d->name_id == CDISASM_X86_NAME_MOV && d->opcode[1].type == CDISASM_OPERAND_REGISTER && d->opcode[1].reg == CDISASM_X86_REG_EBP) ||
           (d->name_id == CDISASM_X86_NAME_LEA && d->opcode[1].type == CDISASM_OPERAND_MEMORY && d->opcode[1].base_reg == CDISASM_X86_REG_EBP);
}
/* x86-32: where the prologue leaves the stack pointer, from its value at the
 * entry: the last register it saves, and the room it makes before anything else. */
static void find_level(walk *w)
{
    static const unsigned char saved[8] = {0, 1, 0, 1, 0, 1, 1, 1};
    int64_t at_stack = 0;
    bool plain = true;
    unsigned written = 0;
    way x;
    w->level = 0;
    w->framed = false;
    w->prologue = 0;
    for (size_t at = 0; way_at(w, at, &x) && x.next && !x.call && !x.branch && !x.indirect; at += x.length) {
        const cdisasm_instruction *const d = &x.d;
        const int r = d->operand_count ? whole(w, d->opcode) : -1;
        if (at == w->prologue && ((d->name_id == CDISASM_X86_NAME_PUSH && r >= 0) || (d->name_id == CDISASM_X86_NAME_SUB && r == 4) || (d->name_id == CDISASM_X86_NAME_MOV && (r == 5 || r == 7) && whole(w, d->opcode + 1) == (r == 5 ? 4 : 7))))
            w->prologue = at + x.length;
        if (d->name_id == CDISASM_X86_NAME_ENTER && !at && d->operand_count == 2 && !d->opcode[1].imm) {
            at_stack = w->level = -4 - (int64_t)(uint16_t)d->opcode[0].imm;
            w->prologue = x.length;
            w->framed = true;
            plain = false;
            continue;
        }
        if (d->name_id == CDISASM_X86_NAME_PUSH) {
            at_stack -= 4;
            if (r >= 0 && saved[r] && !(written >> r & 1) && (r != 1 || !w->takes_register)) w->level = at_stack;
            else plain = false;
            continue;
        }
        if (d->name_id == CDISASM_X86_NAME_SUB && r == 4 && d->opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
            at_stack -= (int64_t)(int32_t)(uint32_t)d->opcode[1].imm;
            if (plain) w->level = at_stack;
            plain = false;
            continue;
        }
        if (d->name_id == CDISASM_X86_NAME_MOV && r == 5 && whole(w, d->opcode + 1) == 4) {
            written |= 32;
            w->framed = true;
            continue;
        }
        if (r == 4) break; /* AND ESP,-16 and the like. */
        for (unsigned i = 0; i < d->operand_count; i++) {
            unsigned bits;
            const int k = d->opcode[i].type == CDISASM_OPERAND_REGISTER && (d->opcode[i].access & CDISASM_OPERAND_ACCESS_WRITE) ? general(d->opcode[i].reg, &bits) : -1;
            if (k >= 0) written |= 1u << k;
        }
        if (d->name_id != CDISASM_X86_NAME_MOV || r != 7 || whole(w, d->opcode + 1) != 7) plain = false;
    }
}
/* GCC's calls keep the arguments' room: behind a function that removes its
 * own arguments it takes the same number of bytes again. -1: that is not seen. */
static int taken_back(const walk *w, uint64_t site_address, unsigned *pushes)
{
    way x;
    size_t at = (size_t)(site_address - w->f->address);
    *pushes = 0;
    if (!w->f->cplusplus_itanium || !way_at(w, at, &x)) return -1;
    for (unsigned n = 0; n < 8; n++) {
        at += x.length;
        if (!way_at(w, at, &x) || !x.next || x.call || x.branch || x.indirect || releases(&x.d)) return -1;
        /* GCC -Os takes four bytes back with a PUSH of any register the call left. */
        const int pushed = x.d.name_id == CDISASM_X86_NAME_PUSH ? whole(w, x.d.opcode) : -1;
        if (pushed >= 0 && pushed < 3) {
            ++*pushes;
            continue;
        }
        if (*pushes) {
            for (unsigned i = 0; i < x.d.operand_count; i++)
                if (whole(w, x.d.opcode + i) == 4 || (x.d.opcode[i].type == CDISASM_OPERAND_MEMORY && x.d.opcode[i].base_reg == CDISASM_X86_REG_ESP)) return -1;
            if (x.d.name_id == CDISASM_X86_NAME_PUSH || x.d.name_id == CDISASM_X86_NAME_POP) *pushes = 9;
            continue;
        }
        if (x.d.name_id == CDISASM_X86_NAME_SUB && whole(w, x.d.opcode) == 4 && x.d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)
            return x.d.opcode[1].imm <= 60 && !(x.d.opcode[1].imm & 3) ? (int)x.d.opcode[1].imm : -1;
        /* Nothing uses the stack pointer before it is right again. */
        if (x.d.name_id == CDISASM_X86_NAME_PUSH || x.d.name_id == CDISASM_X86_NAME_POP) return 0;
        for (unsigned i = 0; i < x.d.operand_count; i++)
            if (whole(w, x.d.opcode + i) == 4 || (x.d.opcode[i].type == CDISASM_OPERAND_MEMORY && x.d.opcode[i].base_reg == CDISASM_X86_REG_ESP)) return 0;
    }
    return -1;
}
/* From one leader to where the straight line ends. last: nothing changes any
 * more, and the sites and the returns are looked at. */
static void follow(walk *w, size_t at, bool last, state *at_site)
{
    state s = w->states[w->leader[at] - 1];
    way x;
    for (bool first = true; way_at(w, at, &x); first = false) {
        size_t to;
        if (++w->steps > STEPS) w->gave_up = true;
        if (w->no_memory || w->gave_up) return;
        if (!first && (w->flags[at] & AT_LEADER)) {
            if (!last) join(w, at, &s);
            return;
        }
        if (last && x.indirect) {
            site *t = site_at(w, w->f->address + at);
            if (!t && w->site_count < XDC_CPP_SITES) {
                t = w->sites + w->site_count;
                *t = (site){.address = w->f->address + at, .jump = !x.call, .pop = -1};
                w->site_count++;
            }
            if (t) at_site[t - w->sites] = s;
        }
        if (last && w->x86 && !w->x64 && releases(&x.d)) {
            /* What was pushed for a call was taken by one. */
            const word *top = word_of(w, &s, 0);
            if (top && (top->pushed || (top->written && w->framed && !w->f->cplusplus_itanium))) w->wrong = true;
        }
        if (last && w->x86 && !w->x64 && !x.next && x.d.name_id == CDISASM_X86_NAME_JMP && (x.indirect || !inside(w, x.target, &to))) {
            int64_t by;
            const uint32_t base = split(w, s.registers[w->sp], &by);
            if (stack_value(w, base) && by && value_of(w, base)->kind == MADE_BY_ENTRY && !(x.indirect && table_case(w, &x.d, 0))) w->wrong = true;
        }
        if (last && w->x64 && x.d.name_id == CDISASM_X86_NAME_RET) {
            const value *const result = value_of(w, s.registers[0]);
            w->returns = true;
            if (result->kind != MADE_BY_ENTRY || result->a != (w->windows ? 1u : 7u)) w->other_result = true;
        }
        if (last && w->x86 && !w->x64 && x.d.name_id == CDISASM_X86_NAME_RET) {
            static const unsigned char kept[4] = {3, 5, 6, 7};
            int64_t by;
            const uint32_t base = split(w, s.registers[w->sp], &by);
            if (stack_value(w, base) && by && value_of(w, base)->kind == MADE_BY_ENTRY) w->wrong = true;
            const value *result = value_of(w, s.registers[0]);
            const value *from = result->kind == LOADED && result->a ? value_of(w, result->a) : NULL;
            w->returns = true;
            /* Watcom has the object's address in EAX, coming and going. */
            const bool same = result->kind == MADE_BY_ENTRY && (result->a == 1 || (!result->a && w->f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && w->own.gpr_bits[0]));
            if (!same && !(from && from->kind == MADE_BY_ENTRY && from->a == w->sp && result->by == 4)) w->other_result = true;
            for (unsigned i = 0; i < 4; i++) {
                const value *v = value_of(w, s.registers[kept[i]]);
                if (v->kind == MADE_BY_JOIN || v->kind == LOADED || (v->kind == MADE_BY_ENTRY && v->a == kept[i])) continue;
                w->wrong = true;
            }
        }
        if (x.branch && inside(w, x.target, &to) && !last) join(w, to, &s);
        for (uint32_t i = 0; !last && x.indirect && !x.call && !w->a64 && i < 1024 && (to = table_case(w, &x.d, i)) != 0; i++) join(w, to, &s);
        if (!x.next) return;
        if (x.call) {
            uint64_t target = x.target;
            if (x.indirect && !w->a64) {
                const uint32_t a = address_of(w, &s, &x.d, x.d.opcode);
                if (a && value_of(w, a)->kind == CONSTANT) target = import_at(w, (uint64_t)value_of(w, a)->by & (w->width == 4 ? UINT32_MAX : UINT64_MAX));
            }
            if (w->a64) {
                for (unsigned i = 0; i <= 18; i++) s.registers[i] = made(w, at, i);
                s.registers[30] = made(w, at, 30), s.registers[EPOCH] = made(w, at, EPOCH);
            } else if (!called(w, &s, at, target)) return;
        } else if (w->a64) step_a64(w, &s, x.o, at);
        else if (!x.branch) step_x86(w, &s, &x.d, at);
        at += x.length;
        if (at >= w->size) return;
    }
}
static void run(walk *w, bool last, state *at_site)
{
    if (!last) {
        w->runs++;
        w->state_count = 0;
        w->value_count = 0;
        memset(w->table, 0, 2 * VALUES * sizeof(*w->table));
        memset(w->leader, 0, (w->size + 1) * sizeof(*w->leader));
        state *s = state_at(w, 0);
        if (!s) return;
        for (unsigned i = 0; i < REGISTERS; i++) s->registers[i] = number_of(w, MADE_BY_ENTRY, i, 0, 0);
        s->seen = true;
        enqueue(w, 0);
        while (w->head != w->tail) {
            const size_t at = w->queue[w->head];
            w->head = (w->head + 1) % (w->size + 1);
            w->flags[at] &= (unsigned char)~AT_QUEUED;
            if (!w->no_memory && !w->gave_up) follow(w, at, false, NULL);
        }
        /* Behind a jump table that is not followed nothing is known. */
        for (size_t at = 1; at < w->size && !w->no_memory && !w->gave_up; at++) {
            if ((w->flags[at] & (AT_LEADER | AT_CODE)) != (AT_LEADER | AT_CODE) || w->leader[at] || !w->f->code_size_stated) continue;
            s = state_at(w, at);
            if (!s) break;
            unknown_state(w, s, at);
            enqueue(w, at);
            while (w->head != w->tail) {
                const size_t next = w->queue[w->head];
                w->head = (w->head + 1) % (w->size + 1);
                w->flags[next] &= (unsigned char)~AT_QUEUED;
                if (!w->no_memory && !w->gave_up) follow(w, next, false, NULL);
            }
        }
        return;
    }
    w->wrong = false;
    for (size_t at = 0; at < w->size && !w->no_memory && !w->gave_up; at++)
        if (w->leader[at] && w->states[w->leader[at] - 1].seen) {
            const value *sp = value_of(w, w->states[w->leader[at] - 1].registers[w->sp]);
            if (w->x86 && !w->x64 && sp->kind == MADE_BY_JOIN && sp->a == at && !w->f->code_size_stated) w->wrong = true;
            follow(w, at, true, at_site);
        }
}
/* ---- What virtual functions take ---- */
static bool sites_of(const xxdecompiler_source_function *f, xdc_cpp_sites *out, unsigned depth);
#if XXDECOMPILER_ENABLE_X86
typedef struct kept_contract {
    xdc_x86_callee_contract contract;
    bool unknown;
} kept_contract;
/* All that contract_of goes by besides the image's bytes, the address and the depth. */
static uint64_t inputs_of(walk *w)
{
    const xxdecompiler_source_function *const f = w->f;
    if (w->inputs) return w->inputs;
    const uint64_t plain[] = {(uint64_t)f->family, f->mode, (uint64_t)f->abi, (uint64_t)f->system, f->cplusplus, f->cplusplus_itanium, f->cplusplus_this_is_argument, f->image_address, f->image_size, w->windows, w->image.eax_free, w->image.sysv};
    uint64_t h = xdc_x86_digest(1, plain, sizeof(plain));
    h = xdc_x86_digest(h, f->virtual_functions, f->virtual_function_count * sizeof(*f->virtual_functions));
    h = xdc_x86_digest(h, f->this_functions, f->this_function_count * sizeof(*f->this_functions));
    h = xdc_x86_digest(h, f->import_slots, f->import_slot_count * sizeof(*f->import_slots));
    return w->inputs = h ? h : 1;
}
#endif
static bool contract_of(walk *w, uint64_t address, xdc_x86_callee_contract *c, bool *known, bool *unknown)
{
    *known = address >= w->f->image_address && address - w->f->image_address < w->f->image_size;
    memset(c, 0, sizeof(*c));
    if (!*known) return true;
    if (w->a64 ? !xdc_arm64_callee_scan(&w->arm, address, c) : !xdc_x86_callee_scan(&w->image, address, c)) return false;
    if ((!c->path_lost && !c->jumps_on && !(w->x64 && !c->complete && c->open_gpr)) || w->depth >= DEPTH) return true;
    /* It ends in a virtual call itself, or hands on to one what it got (x64). */
#if XXDECOMPILER_ENABLE_X86
    kept_contract keep;
    const uint64_t key[4] = {address, w->depth, w->x86 ? inputs_of(w) : 0, 0};
    if (w->x86 && xdc_x86_kept_contract(w->f->code_cache, w->f->image_code, key, &keep, sizeof(keep))) {
        *c = keep.contract;
        if (unknown) *unknown = keep.unknown;
        return true;
    }
#endif
    xdc_cpp_sites *inner = malloc(sizeof(*inner));
    xxdecompiler_source_function g = *w->f;
    const size_t at = (size_t)(address - w->f->image_address);
    if (!inner) return false;
    g.address = address;
    g.code = w->f->image_code + at;
    g.code_valid = w->f->image_valid ? w->f->image_valid + at : NULL;
    g.code_size = w->f->image_size - at;
    g.code_size_stated = false;
    g.callee_count = 0;
    bool ok = sites_of(&g, inner, w->depth + 1);
    if (ok && unknown) *unknown = inner->problem != NULL;
    if (ok && inner->count) {
        xdc_x86_callee_contract again = {0};
        if (w->a64) {
            xdc_arm64_code code = w->arm;
            code.sites = inner->calls;
            code.site_count = inner->count;
            ok = xdc_arm64_callee_scan(&code, address, &again);
        } else {
            xdc_x86_image image = w->image;
            image.sites = inner->calls;
            image.site_count = inner->count;
            image.tails = inner->flows;
            image.tail_count = inner->flow_count;
            image.site_reads = w->x64;
            ok = xdc_x86_callee_scan(&image, address, &again);
        }
        if (ok) *c = again;
    }
#if XXDECOMPILER_ENABLE_X86
    if (ok && w->x86) {
        memset(&keep, 0, sizeof(keep));
        keep.contract = *c;
        keep.unknown = inner->problem != NULL;
        xdc_x86_keep_contract(w->f->code_cache, w->f->image_code, key, &keep, sizeof(keep));
    }
#endif
    free(inner);
    return ok;
}
static unsigned result_of(const walk *w, const xdc_x86_callee_contract *c)
{
    if (c->x87_result == 1) return RESULT_FLOAT64;
    if (c->result_unsure && !c->x87_unknown && !c->path_lost && !c->unread && !c->cut) return RESULT_INTEGER;
    /* An opaque call (e.g. operator delete) leaves the x87 depth open.
     * Windows x64 does not use it to return a value. A subsequent write
     * of the saved object to RAX on every return still defines the result. */
    const bool integer = w->windows && c->result_bits && !c->path_lost && !c->cut && !c->unread;
    if ((c->x87_unknown && !integer) || c->result_unsure || c->two_results || c->half_result) return RESULT_UNKNOWN;
    if (c->result_bits) return c->result_bits <= 32 ? RESULT_INT32 : RESULT_INT64;
    if (c->float_bits && (w->x64 || w->a64)) return c->float_bits == 32 ? RESULT_FLOAT32 : RESULT_FLOAT64;
    return c->path_lost || c->unread || c->cut || c->open_left || !c->returns ? RESULT_UNKNOWN : RESULT_NONE;
}
static bool joined_result(const walk *w, unsigned *to, unsigned from)
{
    if (from == RESULT_INTEGER || *to == RESULT_INTEGER) {
        const unsigned other = from == RESULT_INTEGER ? *to : from;
        if (other == RESULT_FLOAT32 || other == RESULT_FLOAT64) return false;
        *to = other == RESULT_NONE ? RESULT_INTEGER : other;
        return true;
    }
    if (*to == from || from == RESULT_NONE || from == RESULT_UNKNOWN) {
        if (from == RESULT_UNKNOWN && *to == RESULT_NONE) *to = from;
        return true;
    }
    if (*to == RESULT_NONE || *to == RESULT_UNKNOWN) return *to = from, true;
    if ((w->x64 || w->a64) && *to <= RESULT_INT64 && from <= RESULT_INT64) return *to = RESULT_INT64, true;
    /* The upper half of what returns 32 bits is of no use, and does no harm. */
    if (*to <= RESULT_INT64 && from <= RESULT_INT64) return *to = RESULT_INT64, true;
    return false;
}
static bool add_function(walk *w, taken *t, uint64_t address)
{
    xdc_x86_callee_contract c;
    bool known;
    if (!contract_of(w, address, &c, &known, NULL)) return false;
    if (!known || ends_far(&c)) return true; /* A pure one, or one that only throws: it says nothing. */
    const unsigned result = result_of(w, &c);
    if (!t->any) t->result = result;
    else if (!joined_result(w, &t->result, result)) t->conflict = true;
    t->any = true;
    if (w->x64 && w->windows && (c.path_lost || c.unread || c.cut || c.open_gpr)) t->open = true;
    t->second = t->second || (c.second_left && !w->windows);
    if (w->x86 && !w->x64) {
        if (c.stack_pop_known && c.returns) {
            if (t->pop_known && t->pop != c.stack_pop) t->conflict = true;
            t->pop_known = true;
            t->pop = c.stack_pop;
        }
        if (c.gpr_bits[1]) t->reads_register = true;
        if (c.stack_slots) t->on_stack = true;
        if (c.gpr_bits[0] || c.gpr_bits[2]) t->conflict = true;
        return true;
    }
    if (w->a64 && c.gpr_bits[8]) t->memory_result = true;
    for (unsigned i = 0; i < 8; i++) {
        static const unsigned char sysv[6] = {7, 6, 2, 1, 8, 9}, windows[4] = {1, 2, 8, 9};
        const unsigned limit = w->a64 ? 8 : w->windows ? 4 : 6;
        const unsigned bits = i >= limit ? 0 : c.gpr_bits[w->a64 ? i : w->windows ? windows[i] : sysv[i]], real = w->windows && i >= 4 ? 0 : c.xmm_bits[i];
        if (bits > t->general[i]) t->general[i] = (uint8_t)bits;
        if (real > 64) t->conflict = true;
        if (real && t->floating[i] && t->floating[i] != real) t->conflict = true;
        if (real) t->floating[i] = (uint8_t)real;
        if (w->windows && t->general[i] && t->floating[i]) t->conflict = true;
    }
    if (c.stack_slots > 8 || c.frame_address) t->conflict = true;
    for (unsigned i = 0; i < c.stack_slots && i < 8; i++)
        if (c.stack_bits[i] > t->slot_bits[i]) t->slot_bits[i] = (uint8_t)(c.stack_bits[i] > 64 ? 64 : c.stack_bits[i]);
    if (c.stack_slots > t->slots) t->slots = c.stack_slots;
    return true;
}
/* A family that takes what an earlier one does adds nothing: one is kept. */
static void settle(taken *families, size_t *count)
{
    taken *const last = families + *count - 1;
    if (!*count) return;
    if (!last->any) {
        --*count;
        return;
    }
    for (size_t i = 0; i + 1 < *count; i++) {
        taken known = families[i];
        known.family = last->family;
        if (memcmp(&known, last, sizeof(known))) continue;
        --*count;
        return;
    }
}
/* The families with a function in the slot; none where there are too many. */
static bool families_at(walk *w, uint32_t slot, taken *families, size_t *count)
{
    const xxdecompiler_source_virtual_function *v = w->f->virtual_functions;
    size_t low = 0, high = w->f->virtual_function_count;
    *count = 0;
    for (size_t i = 0; i < w->read_count; i++)
        if (w->read[i].slot == slot) {
            *count = w->read[i].count;
            memcpy(families, w->read[i].families, *count * sizeof(*families));
            return true;
        }
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (v[middle].slot < slot) low = middle + 1;
        else high = middle;
    }
    for (; low < w->f->virtual_function_count && v[low].slot == slot; low++) {
        if (!*count || families[*count - 1].family != v[low].family) {
            settle(families, count);
            if (*count == FAMILIES) return *count = 0, true;
            memset(families + *count, 0, sizeof(*families));
            families[*count].family = v[low].family;
            ++*count;
        }
        if (!add_function(w, families + *count - 1, v[low].address)) return false;
    }
    settle(families, count);
    if (!w->read) w->read = malloc(SLOTS * sizeof(*w->read));
    if (w->read && w->read_count < SLOTS) {
        read_slot *const kept = w->read + w->read_count++;
        kept->slot = slot;
        kept->count = *count;
        memcpy(kept->families, families, *count * sizeof(*families));
    }
    return true;
}
/* What the code behind the call does with a result: RESULT_FLOAT64 or
 * RESULT_INT32 for its kind, RESULT_NONE where nothing looks at it first. */
static unsigned result_used_a64(const walk *w, size_t at)
{
    way x;
    for (unsigned i = 0; i < 24; i++) {
        at += 4;
        if (!way_at(w, at, &x) || x.call || x.indirect || !x.next) return RESULT_UNKNOWN;
        const uint32_t o = x.o, d = o & 31, n = o >> 5 & 31, m = o >> 16 & 31;
        if ((o & 0x7e000000) == 0x34000000 && !d) return RESULT_INT32; /* CBZ */
        if (x.branch) return RESULT_UNKNOWN;
        if ((o & 0x5e000000) == 0x1e000000) { /* Floating operations of scalars. */
            const bool converts = (o & 0x7f20fc00) == 0x1e200000 && (o >> 16 & 7) >= 2 && (o >> 16 & 7) != 4 && (o >> 16 & 7) != 5 && (o >> 16 & 7) != 6;
            if (converts || (o & 0x7f27fc00) == 0x1e270000) return n ? RESULT_UNKNOWN : RESULT_INT32; /* From a general register. */
            const bool two = (o & 0x0c00) == 0x0800 || (o & 0x0c00) == 0x0400 || (o & 0x0c00) == 0x0c00 || (o & 0xfc00) == 0x2000 || (o >> 24 & 1);
            if ((o & 0xff201fe0) != 0x1e201000 && (!n || (two && !m) || ((o >> 24 & 1) && !(o >> 10 & 31)))) return RESULT_FLOAT64;
            if (!d) return RESULT_UNKNOWN;
        } else if ((o & 0x3b000000) == 0x39000000 || (o & 0x3b000000) == 0x38000000) { /* Loads and stores. */
            const bool store = !(o >> 22 & 3);
            if (!n) return RESULT_INT32;
            if (store && !d) return o >> 26 & 1 ? RESULT_FLOAT64 : RESULT_INT32;
            if (!store && !d) return RESULT_UNKNOWN;
        } else if ((o & 0x1f000000) == 0x11000000 || (o & 0x1f800000) == 0x12000000 || (o & 0x1f800000) == 0x13000000) { /* With a constant. */
            if (!n) return RESULT_INT32;
            if (!d) return RESULT_UNKNOWN;
        } else if ((o & 0x1f000000) == 0x0a000000 || (o & 0x1f000000) == 0x0b000000 || (o & 0x1f000000) == 0x1a000000 || (o & 0x1f000000) == 0x1b000000) { /* Two registers. */
            if (!n || !m || ((o & 0x1f000000) == 0x1b000000 && !(o >> 10 & 31))) return RESULT_INT32;
            if (!d) return RESULT_UNKNOWN;
        } else if ((o & 0x1f000000) != 0x10000000 && (o & 0x1f800000) != 0x12800000 && (o & 0x3a000000) != 0x28000000) return RESULT_UNKNOWN;
        else if ((o & 0x3a000000) == 0x28000000 && (!d || !(o >> 10 & 31))) return o >> 22 & 1 ? RESULT_UNKNOWN : o >> 26 & 1 ? RESULT_FLOAT64 : RESULT_INT32;
        else if (!d) return RESULT_UNKNOWN;
    }
    return RESULT_UNKNOWN;
}
static unsigned result_used(const walk *w, uint64_t site_address)
{
    way x;
    size_t at = (size_t)(site_address - w->f->address);
    if (w->a64) return result_used_a64(w, at);
    if (!way_at(w, at, &x)) return RESULT_UNKNOWN;
    for (unsigned i = 0; i < 24; i++) {
        at += x.length;
        if (!way_at(w, at, &x) || x.call || x.branch || x.indirect || !x.next) return RESULT_UNKNOWN;
        const cdisasm_instruction *const d = &x.d;
        bool written = false;
        if (!w->x64) {
            const int effect = xdc_x86_x87_effect(d, 0);
            const uint8_t first = w->f->code[at];
            if (effect < 0) return RESULT_FLOAT64;
            if (effect > 0) return RESULT_UNKNOWN; /* On top of it, or of nothing. */
            /* FMUL [m] and the like, but not FLDCW, FNSTCW and FNSTSW. */
            if (first >= 0xd8 && first <= 0xdf && d->name_id != CDISASM_X86_NAME_FLDCW && d->name_id != CDISASM_X86_NAME_FNSTCW && d->name_id != CDISASM_X86_NAME_FNSTSW) return RESULT_FLOAT64;
        }
        for (unsigned k = 0; k < d->operand_count; k++) {
            const cdisasm_opcode *const o = d->opcode + k;
            unsigned bits;
            const bool zero = d->operand_count == 2 && d->name_id == CDISASM_X86_NAME_XOR && d->opcode[0].reg == d->opcode[1].reg;
            if (o->type == CDISASM_OPERAND_MEMORY && (general(o->base_reg, &bits) == 0 || general(o->index_reg, &bits) == 0)) return RESULT_INT32;
            if (o->type != CDISASM_OPERAND_REGISTER) continue;
            if (general(o->reg, &bits) == 0) {
                if ((o->access & CDISASM_OPERAND_ACCESS_READ) && !zero) return RESULT_INT32;
                written = true;
            }
            if (w->x64 && o->reg == CDISASM_X86_REG_XMM0) {
                if (o->access & CDISASM_OPERAND_ACCESS_READ) return RESULT_FLOAT64;
                return RESULT_INT32;
            }
        }
        if (written) return w->x64 ? RESULT_UNKNOWN : RESULT_NONE;
    }
    return RESULT_UNKNOWN;
}
static unsigned kind_of(unsigned result)
{
    return result == RESULT_FLOAT32 || result == RESULT_FLOAT64 ? RESULT_FLOAT64 : result == RESULT_UNKNOWN ? RESULT_UNKNOWN : RESULT_INT32;
}
/* The place in a table of functions that the call at a site takes its target
 * from; returns where the table's address was read, or NULL. */
static const value *table_slot(walk *w, const site *t, const state *s, uint32_t *slot)
{
    const size_t at = (size_t)(t->address - w->f->address);
    way x;
    int64_t in_table;
    if (!way_at(w, at, &x)) return NULL;
    uint32_t table;
    if (x.through == 64) {
        const uint32_t a = address_of(w, s, &x.d, x.d.opcode);
        if (!a || x.d.opcode[0].size != w->width) return NULL;
        table = split(w, a, &in_table);
    } else {
        const value *v = value_of(w, s->registers[x.through]);
        if (v->kind != LOADED) return NULL;
        table = v->a, in_table = v->by;
    }
    if (in_table < 0 || in_table % w->width || in_table / w->width > 4095) return NULL;
    const value *v = value_of(w, table);
    if (v->kind != LOADED || !v->a) return NULL;
    *slot = (uint32_t)(in_table / w->width);
    return v;
}
/* The call at a site, as far as it is one of a virtual function: the slot and
 * where `this` is. */
static bool virtual_site(walk *w, const site *t, const state *s, uint32_t *slot, bool *second)
{
    const value *const v = table_slot(w, t, s, slot);
    if (!v) return false;
    const uint32_t object = moved(w, v->a, v->by);
    /* The table comes from the object itself, wherever its part is. */
    static const unsigned char windows[2] = {1, 2}, sysv[2] = {7, 6};
    uint32_t n;
    *second = false;
    if (w->a64) return s->registers[0] == object;
    if (w->x64) {
        const unsigned char *order = w->windows ? windows : sysv;
        if (s->registers[order[0]] == object) return true;
        return *second = !w->windows && s->registers[order[1]] == object;
    }
    if (s->registers[1] == object) return true;
    if (t->jump) {
        /* Past the return address. */
        int64_t top;
        const uint32_t base = split(w, s->registers[w->sp], &top);
        n = base && stack_value(w, base) ? load(w, (state *)s, moved(w, base, top + 4)) : 0;
        return *second = n == object;
    }
    return *second = stack_word(w, s, 0, &n) && n == object;
}
#ifdef XDC_CPP_TRACE
#include <stdio.h>
#pragma warning(disable : 4996)
static void trace(const walk *w, const site *t, uint32_t slot, const taken *f, bool fits)
{
    if (!getenv("XDC_TRACE")) return;
    fprintf(stderr, "site %llx d%u slot %u family %u: any %d conflict %d pop %d/%u ecx %d stack %d second %d mem %d slots %u result %u fits %d g", (unsigned long long)t->address, w->depth, slot, f->family, f->any, f->conflict, f->pop_known, f->pop, f->reads_register, f->on_stack, f->second, f->memory_result, f->slots, f->result, fits);
    for (unsigned i = 0; i < 8; i++) fprintf(stderr, " %u", f->general[i]);
    fprintf(stderr, " f");
    for (unsigned i = 0; i < 8; i++) fprintf(stderr, " %u", f->floating[i]);
    fprintf(stderr, "\n");
}
#else
#define trace(w, t, slot, f, fits) ((void)0)
#endif
static bool same_taken(const taken *a, const taken *b)
{
    return a->pop == b->pop && a->pop_known == b->pop_known;
}
/* x64 and ARM64: what lies in the argument registers at a site. */
static bool look(walk *w, site *t)
{
    static const unsigned char sysv[6] = {7, 6, 2, 1, 8, 9}, windows[4] = {1, 2, 8, 9};
    const unsigned limit = w->a64 ? 8 : w->windows ? 4 : 6;
    t->looked = false;
    t->lost = t->made = 0;
    memset(t->general, 0, sizeof(t->general));
    memset(t->floating, 0, sizeof(t->floating));
    if (w->a64) {
        xdc_risc_site left;
        if (!xdc_arm64_site_scan(&w->arm, w->f->address, t->address, &left)) return false;
        if (!left.reached) return true;
        t->lost = left.left | left.cycle;
        for (unsigned i = 0; i < 8; i++) t->general[i] = left.bits[i], t->floating[i] = left.floats >> i & 1 ? 64 : 0;
    } else {
        unsigned gpr[16], xmm[16];
        const char *error = NULL;
        uint64_t returns[1] = {t->address};
        xdc_x86_leftovers left = {0};
        /* Not w->f->code_size: that can be the rest of the image, with room for an instruction at every byte of it. */
        if (!xdc_x64_call_site_registers(w->f->code, w->f->code_valid, w->size, w->f->address, returns, t->jump, t->address, gpr, xmm, &error, w->f->code_cache)) memset(gpr, 0, sizeof(gpr)), memset(xmm, 0, sizeof(xmm));
        for (unsigned i = 0; i < (w->windows ? 4u : 8u); i++) t->floating[i] = (uint8_t)xmm[i]; /* Of use without the rest, too. */
        if (!xdc_x86_leftovers_at(&w->image, w->f->address, t->address, &left)) return false;
        if (!left.complete) return true;
        t->made = ~(left.own_xmm | left.xmm) & (w->windows ? 0xeu : 0xffu);
        for (unsigned i = 0; i < limit; i++) {
            const unsigned r = w->windows ? windows[i] : sysv[i];
            if ((((left.gpr | left.gpr_cycle) >> r & 1) && !gpr[r]) || (!(left.gpr_own >> r & 1) && (left.gpr_some >> r & 1)) || (left.gpr_cycle >> r & 1)) t->lost |= UINT32_C(1) << i;
            t->general[i] = (uint8_t)gpr[r];
        }
        for (unsigned i = 0; i < 8; i++)
            if ((left.xmm >> i & 1) && !xmm[i]) t->lost |= UINT32_C(1) << (16 + i);
    }
    t->looked = true;
    return true;
}
/* Whether the argument registers may hold what a family takes. */
static bool fits_registers(const walk *w, const site *t, const taken *f)
{
    static const unsigned char windows[4] = {1, 2, 8, 9};
    for (unsigned k = 0; k < 8; k++) {
        if (f->general[k] && (t->lost >> k & 1)) return false;
        if (f->floating[k] && (t->lost >> (16 + k) & 1)) return false;
        if (t->floating[k] && !f->floating[k]) return false; /* Nothing but an argument is left unread there. */
        if (!w->windows || k >= 4) continue;
        /* One of the two registers of a position is meant. What the body was
         * passed in the one, its caller did not pass in the other. */
        const bool integer = t->general[k] || w->own.gpr_bits[windows[k]], real = t->floating[k] || w->own.xmm_bits[k];
        if (f->floating[k] ? integer && !real : f->general[k] && real && !integer) return false;
    }
    return true;
}
/* x86-32: how many bytes the call at a site removes, as far as it alone tells. */
static int removed_by(walk *w, const site *t, state *s, unsigned *ready, bool *open)
{
    *ready = words_ready(w, s, open);
    if (t->jump) {
        /* A function that takes nothing in ECX is a __cdecl one: its caller
         * removes the arguments, and what it jumps to does not. */
        *open = true;
        return w->own_pop;
    }
    unsigned pushes;
    const int back = taken_back(w, t->address, &pushes);
    if (pushes && pushes <= *ready) {
        /* Arguments that MOV stored: this body does not push any. */
        unsigned n = 0;
        for (const word *x; n < pushes && (x = word_of(w, s, (int64_t)n * 4)) && x->written && !x->pushed;) n++;
        if (n == pushes) return (int)pushes * 4;
    }
    if (pushes) return -1;
    return back >= 0 ? back : !*ready && !*open ? 0 : -1;
}
/* x86-32: words were passed on the stack, and the function removes none: one
 * of C, called through a table of a structure whose address ECX holds by
 * chance. A word that waits for a later call is taken by that. */
static bool leaves_words(const walk *w, const site *t, state *s)
{
    way x;
    size_t at = (size_t)(t->address - w->f->address);
    bool open;
    if (t->jump || t->pop || !words_ready(w, s, &open) || !way_at(w, at, &x)) return false;
    if (w->f->cplusplus_itanium) return true;
    for (unsigned n = 0; n < 16; n++) {
        at += x.length;
        if (!way_at(w, at, &x) || !x.next || x.call || x.branch || x.indirect) return false;
        if (x.d.name_id == CDISASM_X86_NAME_POP || releases(&x.d) || (x.d.name_id == CDISASM_X86_NAME_ADD && whole(w, x.d.opcode) == 4)) return true;
    }
    return false;
}
/* With no table, the stack depth at a straight-line return can still
 * prove how many words the callee removed. An epilogue that restores ESP
 * from the frame pointer would lose this evidence. */
static bool balanced_return(walk *w, const site *t, const state *s, unsigned ready)
{
    size_t at = (size_t)(t->address - w->f->address);
    way x;
    int64_t by;
    const uint32_t base = split(w, s->registers[w->sp], &by);
    if (t->jump || ready > XDC_CPP_PARAMETERS - 2 || !way_at(w, at, &x) ||
        value_of(w, base)->kind != MADE_BY_ENTRY || value_of(w, base)->a != w->sp) return false;
    state after = *s;
    after.registers[w->sp] = moved(w, base, by + ready * 4);
    for (unsigned i = 0; i < 24; i++) {
        at += x.length;
        if (!way_at(w, at, &x) || x.call || x.branch || x.indirect || releases(&x.d)) break;
        if (x.d.name_id == CDISASM_X86_NAME_RET) return after.registers[w->sp] == base;
        if (!x.next || x.d.name_id == CDISASM_X86_NAME_PUSH) break;
        if (x.d.operand_count && whole(w, x.d.opcode) == 4 &&
            !(x.d.name_id == CDISASM_X86_NAME_ADD && x.d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)) break;
        step_x86(w, &after, &x.d, at);
    }
    return false;
}
/* Windows x64 shares positions between the two kinds of registers.
 * Even a body that ignores the object has a first position for it. */
static unsigned windows_positions(const taken *f)
{
    if (f->slots) return 4;
    for (unsigned i = 4; i > 1; i--)
        if (f->general[i - 1] || f->floating[i - 1]) return i;
    return 1;
}
/* Decides what the call at a site passes and returns, or leaves it open. */
static bool resolve(walk *w, site *t, state *s, const char **problem)
{
    taken families[FAMILIES];
    size_t count, kept = 0;
    uint32_t slot;
    bool hidden, open = false;
    unsigned ready = 0;
    const bool wide = w->x64 || w->a64;
    t->member = t->table = t->integers = t->reals = false;
    if (!virtual_site(w, t, s, &slot, &hidden)) return true;
    t->table = true;
    if (!families_at(w, slot, families, &count)) return false;
    if (wide && !look(w, t)) return false;
    if (wide && !t->looked) return true;
    const unsigned use = t->jump ? RESULT_UNKNOWN : result_used(w, t->address);
    if (!wide) {
        t->member = !hidden;
        if (t->pop < 0) t->pop = removed_by(w, t, s, &ready, &open);
    }
    for (size_t i = 0; i < count; i++) {
        const taken *const f = families + i;
        bool fits = true;
        if (!wide) {
            if (f->pop_known) {
                fits = f->pop <= 60 && !(f->pop & 3) && (t->pop < 0 ? open || f->pop <= ready * 4 : f->pop == (unsigned)t->pop);
                fits = fits && (hidden ? f->pop >= 4 : f->reads_register || !f->on_stack || f->pop);
            }
        }
        else fits = fits_registers(w, t, f);
        for (unsigned k = 0; w->x64 && k < f->slots; k++) {
            uint32_t n;
            fits = fits && !t->jump && stack_word(w, s, k + (w->windows ? 4 : 0), &n);
        }
        if (wide && f->result != RESULT_UNKNOWN && ((use == RESULT_FLOAT64 && kind_of(f->result) != RESULT_FLOAT64) || (use == RESULT_INT32 && kind_of(f->result) == RESULT_FLOAT64))) fits = false;
        trace(w, t, slot, f, fits);
        if (!fits) continue;
        if (f->conflict || (!wide && !f->pop_known && t->pop < 0)) return true; /* It may be this one, and what it takes is not known. */
        families[kept++] = *f;
    }
    t->integers = kept != 0;
    for (size_t i = 0; i < kept; i++) {
        t->integers = t->integers && !families[i].memory_result && (kind_of(families[i].result) == RESULT_INT32 || families[i].result == RESULT_NONE);
        for (unsigned k = 0; k < 16; k++) t->integers = t->integers && !families[i].floating[k], t->reals = t->reals || families[i].floating[k];
    }
    if (!kept && !hidden && !count) {
        if (!wide && !open && balanced_return(w, t, s, ready)) {
            t->pop = (int)ready * 4;
            t->assumed = true;
        }
        if (w->x64 && w->windows && t->jump && !t->made) {
            for (unsigned i = 0; i < 4; i++) if (t->floating[i]) return true;
            t->assumed = true;
            t->result = RESULT_INT64;
            t->resolved = true;
            return true;
        }
    }
    if (!wide && t->pop < 0) {
        t->pop_count = 0;
        for (size_t i = 0; i < kept; i++) {
            unsigned k = 0;
            while (k < t->pop_count && t->pops[k] != families[i].pop) k++;
            if (k == t->pop_count && k < 4) t->pops[t->pop_count++] = families[i].pop;
            else if (k == 4) return t->pop_count = 0, true;
        }
        if (t->pop_count != 1) return true; /* Which of them, the stack says later. */
        t->pop = (int)t->pops[0];
    }
    if (!wide && !hidden && leaves_words(w, t, s)) return true;
    if (!kept) {
        /* None of this program's classes: ECX and the words it removes are
         * what it takes all the same. */
        if (wide || hidden || (use == RESULT_UNKNOWN && !t->assumed)) return true;
        t->assumed = true;
        memset(&t->what, 0, sizeof(t->what));
        t->what.reads_register = true;
        t->result = use == RESULT_FLOAT64 ? RESULT_FLOAT64 : RESULT_INT32;
        t->hidden = t->other_register = false;
        t->resolved = true;
        return true;
    }
    /* Which kind of result, where they differ. */
    taken what = families[0];
    bool agree = true;
    for (size_t i = 1; i < kept && agree; i++) {
        /* Registers of the two kinds do not take each other's places but on
         * Windows, and words on the stack that nobody reads do no harm. */
        agree = wide || same_taken(&what, families + i);
        for (unsigned k = 0; wide && k < 8; k++) {
            const unsigned a = what.floating[k], b = families[i].floating[k];
            if ((a && b && a != b) || (w->windows && k < 4 && ((a && !b && families[i].general[k]) || (b && !a && what.general[k])))) agree = false;
            if (b) what.floating[k] = (uint8_t)b;
        }
        if (families[i].slots > what.slots) what.slots = families[i].slots;
        what.second = what.second && families[i].second;
        what.memory_result = what.memory_result && families[i].memory_result;
        what.reads_register = what.reads_register || families[i].reads_register;
        for (unsigned k = 0; k < 8; k++) {
            if (families[i].general[k] > what.general[k]) what.general[k] = families[i].general[k];
            if (families[i].slot_bits[k] > what.slot_bits[k]) what.slot_bits[k] = families[i].slot_bits[k];
        }
    }
    if (!agree && wide) return true;
    bool same = true;
    for (size_t i = 1; i < kept; i++) same = joined_result(w, &what.result, families[i].result) && same;
    if (!same) {
        if (t->jump) return true;
        bool chosen = false;
        what.result = RESULT_NONE;
        same = use != RESULT_UNKNOWN;
        for (size_t i = 0; i < kept && same; i++) {
            const unsigned kind = kind_of(families[i].result);
            if (use == RESULT_NONE ? kind == RESULT_FLOAT64 : kind != use) continue;
            if (!chosen) what.result = families[i].result, chosen = true;
            else same = joined_result(w, &what.result, families[i].result);
        }
        if (!same || !chosen) return true;
    }
    if (t->jump && what.result == RESULT_UNKNOWN) return true;
    if (what.memory_result) {
        *problem = "a virtual call returns a class in memory";
        return true;
    }
    if (wide && what.second && t->jump && what.result <= RESULT_INT64) {
        *problem = "a virtual call may return a class in two registers";
        return true;
    }
    if (w->x64 && w->windows) {
        const unsigned positions = windows_positions(&what);
        /* A method that calls out may forward a register unseen. Keep
         * its observed arguments if they agree, with a warning. */
        for (size_t i = 0; i < kept; i++) {
            what.open = what.open || families[i].open;
            if (windows_positions(families + i) != positions) t->assumed = true;
        }
        for (unsigned i = positions; i < 4; i++)
            if (t->general[i]) t->assumed = true;
    }
    t->what = what;
    t->result = what.result;
    t->hidden = hidden;
    t->other_register = !wide && hidden && !what.reads_register;
    t->resolved = true;
    return true;
}
/* x86-32: how many words each call takes decides where the next one finds its
 * own. Runs until nothing new is found; where a call may take more or fewer,
 * tries each, and one of them has to be the only one that comes out even. */
static bool solve(walk *w, state *at_site, unsigned depth, const char **problem, uint64_t *problem_address)
{
    for (;;) {
        bool changed = false;
        if (w->runs > RUNS) w->gave_up = true;
        run(w, false, NULL);
        run(w, true, at_site);
        if (w->no_memory) return false;
        if (w->gave_up) return true;
        for (size_t i = 0; i < w->site_count; i++) {
            site *t = w->sites + i;
            const int before = t->pop;
            if (t->resolved) continue;
            if (!resolve(w, t, at_site + i, problem)) return false;
            if (*problem) return *problem_address = t->address, true;
            changed = changed || t->pop != before;
        }
        if (w->x86 && !w->x64 && changed) continue;
        break;
    }
    if (!w->x86 || w->x64) return true;
    if (depth >= 5) return w->wrong = true;
    for (size_t i = 0; i < w->site_count; i++) {
        const site *t = w->sites + i;
        if (t->resolved || t->pop >= 0 || t->pop_count < 2) continue;
        site *saved = malloc(2 * sizeof(w->sites));
        if (!saved) return false;
        const size_t saved_count = w->site_count;
        const unsigned count = t->pop_count;
        unsigned pops[4], good = 0;
        size_t good_count = 0;
        memcpy(pops, t->pops, sizeof(pops));
        memcpy(saved, w->sites, sizeof(w->sites));
        bool ok = true;
        for (unsigned k = 0; k < count && ok && !w->gave_up && !*problem; k++) {
            memcpy(w->sites, saved, sizeof(w->sites));
            w->site_count = saved_count;
            w->sites[i].pop = (int)pops[k];
            ok = solve(w, at_site, depth + 1, problem, problem_address);
            if (ok && !w->wrong) {
                good++;
                memcpy(saved + XDC_CPP_SITES, w->sites, sizeof(w->sites));
                good_count = w->site_count;
            }
        }
        memcpy(w->sites, good == 1 ? saved + XDC_CPP_SITES : saved, sizeof(w->sites));
        w->site_count = good == 1 ? good_count : saved_count;
        w->wrong = good != 1;
        free(saved);
        return ok;
    }
    return true;
}
/* ---- The prototypes ---- */
static xxdecompiler_source_type type_of(xxdecompiler_type_kind kind) { return (xxdecompiler_source_type){kind, false, XXDECOMPILER_TYPE_VOID, 0}; }
static xxdecompiler_type_kind real_kind(unsigned bits) { return bits == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8; }
static bool describe(walk *w, const site *t, xdc_cpp_sites *out)
{
    static const unsigned char sysv[6] = {7, 6, 2, 1, 8, 9}, windows[4] = {1, 2, 8, 9};
    xxdecompiler_source_parameter *const p = out->parameters[out->count];
    const taken *const what = &t->what;
    size_t n = 0;
    memset(p, 0, sizeof(out->parameters[0]));
    if (w->x86 && !w->x64) {
        const unsigned words = (unsigned)t->pop / 4;
        if (words + 2 > XDC_CPP_PARAMETERS) return true;
        if (!t->other_register) {
            p[n++] = (xxdecompiler_source_parameter){1, type_of(XXDECOMPILER_TYPE_U4), NULL, false, false};
            /* C has no thiscall: a __fastcall function with a second register nobody reads. */
            if (words) p[n++] = (xxdecompiler_source_parameter){2, type_of(XXDECOMPILER_TYPE_U4), NULL, true, false};
        }
        for (unsigned i = 0; i < words; i++) p[n++] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + i, type_of(XXDECOMPILER_TYPE_U4), NULL, false, false};
    } else {
        const unsigned limit = w->a64 ? 8 : w->windows ? 4 : 6;
        const uint32_t lost = t->lost;
        unsigned integers = 0, floats = 0, bits[8];
        for (unsigned i = 0; i < 8; i++) {
            if (what->general[i]) integers = i + 1;
            if (what->floating[i]) floats = i + 1;
            /* A forwarded argument has no local write. Use the width read
             * in the matching bodies, keeping the object pointer full-size. */
            unsigned width = t->general[i];
            if (w->x64 && w->windows && !t->assumed && i && !width) width = what->general[i];
            bits[i] = width && width <= 32 ? 32 : 64;
            if (t->floating[i] && !what->floating[i]) return true; /* One that no known function takes. */
        }
        /* Every other position the call may pass something in is passed, too:
         * the function may be one of another program's class. */
        if (what->slots) integers = w->windows ? 4 : integers;
        unsigned passed = integers;
        if (w->x64 && w->windows && !t->assumed) passed = windows_positions(what);
        else while (passed < limit && !(lost >> passed & 1)) passed++;
        for (unsigned i = 0; i < (w->windows ? 4u : passed); i++) {
            const bool real = w->windows && what->floating[i];
            if (w->windows && !real && i >= passed && i >= floats) break;
            if (real) p[n++] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0 + i, type_of(real_kind(what->floating[i])), NULL, false, false};
            else p[n++] = (xxdecompiler_source_parameter){w->a64 ? i : w->windows ? windows[i] : sysv[i], type_of(bits[i] == 32 && what->general[i] <= 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8), NULL, (lost >> i & 1) != 0, false};
        }
        for (unsigned i = 0; !w->windows && i < floats; i++)
            p[n++] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0 + i, type_of(real_kind(what->floating[i] ? what->floating[i] : 64)), NULL, false, false};
        for (unsigned i = 0; i < what->slots; i++) {
            if (n >= XDC_CPP_PARAMETERS || w->a64) return true;
            p[n++] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + i + (w->windows ? 4 : 0), type_of(what->slot_bits[i] <= 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8), NULL, false, false};
        }
    }
    xxdecompiler_type_kind result = XXDECOMPILER_TYPE_VOID;
    switch (t->result) {
        case RESULT_NONE: break;
        case RESULT_FLOAT32: result = XXDECOMPILER_TYPE_F4; break;
        case RESULT_FLOAT64: result = XXDECOMPILER_TYPE_F8; break;
        case RESULT_INT32: result = XXDECOMPILER_TYPE_U4; break;
        case RESULT_INT64: result = XXDECOMPILER_TYPE_U8; break;
        case RESULT_INTEGER:
        default: result = w->width == 4 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8; break;
    }
    out->assumed[out->count] = t->assumed || what->open;
    out->calls[out->count++] = (xxdecompiler_source_indirect_call){t->address, n ? p : NULL, n, type_of(result), w->x86 && !w->x64 ? (uint32_t)t->pop : 0, false};
    if (t->jump && w->x86) out->flows[out->flow_count++] = (xxdecompiler_source_flow_override){t->address, XXDECOMPILER_SOURCE_CALL_RETURN, true};
    return true;
}
/* A virtual function removes what the others in its place remove. */
static bool own_from_family(walk *w, int *pop)
{
    const xxdecompiler_source_virtual_function *const v = w->f->virtual_functions;
    for (size_t i = 0; i < w->f->virtual_function_count; i++) {
        if (v[i].address != w->f->address) continue;
        for (size_t k = 0; k < w->f->virtual_function_count; k++) {
            xdc_x86_callee_contract c;
            if (v[k].slot != v[i].slot || v[k].family != v[i].family || v[k].address == w->f->address || v[k].address < w->f->image_address || v[k].address - w->f->image_address >= w->f->image_size) continue;
            if (!xdc_x86_callee_scan(&w->image, v[k].address, &c)) return false;
            if (c.returns && c.stack_pop_known) return *pop = (int)c.stack_pop, true;
        }
    }
    return true;
}
/* What fills up to the next block: nothing leads there, and it says nothing of
 * the registers of the block behind it. Its length, or 0. */
static uint32_t padding(const walk *w, size_t at)
{
    way x;
    if (w->a64) return at + 4 <= w->size && word_at(w, at) == UINT32_C(0xd503201f) ? 4 : 0;
    if (w->f->code[at] == 0xcc || w->f->code[at] == 0x90) return 1;
    if (!way_at(w, at, &x)) return 0;
    if (x.d.name_id == CDISASM_X86_NAME_NOP || (x.length == 2 && w->f->code[at] == 0x66 && w->f->code[at + 1] == 0x90)) return x.length;
    if (x.d.operand_count != 2 || w->width != 4) return 0;
    const cdisasm_opcode *const to = x.d.opcode, *const from = x.d.opcode + 1;
    if (to->type != CDISASM_OPERAND_REGISTER) return 0;
    if (x.d.name_id == CDISASM_X86_NAME_MOV) return from->type == CDISASM_OPERAND_REGISTER && from->reg == to->reg ? x.length : 0;
    /* LEA ESI,[ESI+0] */
    return x.d.name_id == CDISASM_X86_NAME_LEA && from->base_reg == to->reg && !from->index_reg && !from->imm ? x.length : 0;
}
/* Memory for the walk, and the body's instructions. *any: there is a site, or
 * *wanted the walk is for something else. */
static bool walk_begin(walk *w, const xxdecompiler_source_function *f, unsigned depth, bool wanted, bool *any)
{
    memset(w, 0, sizeof(*w));
    w->f = f;
    w->depth = depth;
    w->a64 = f->family == XXDECOMPILER_FAMILY_ARM;
    w->x86 = !w->a64;
    w->x64 = w->x86 && f->mode == XXDECOMPILER_X86_64;
    w->windows = w->x64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    w->width = w->x86 && !w->x64 ? 4 : 8;
    w->sp = w->a64 ? 31 : 4;
    w->bp = 5;
    w->size = f->code_size < SPAN ? f->code_size : SPAN;
    w->image = (xdc_x86_image){f->image_code, f->image_valid, f->image_size, f->image_address, w->x64 ? 64u : 32u, .eax_free = w->x64 || (f->abi >= XXDECOMPILER_SOURCE_ABI_X86_CDECL && f->abi <= XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL),
                               .sysv = w->x64 && !w->windows, .cache = f->code_cache};
    w->arm = (xdc_arm64_code){f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count, .this_functions = f->this_functions, .this_function_count = f->this_function_count, .cplusplus = f->cplusplus};
    w->flags = calloc(w->size + 1, 1);
    w->queue = malloc((w->size + 1) * sizeof(*w->queue));
    if (!w->flags || !w->queue) return false;
    *any = explore(w, 0);
    if (*any && f->code_size_stated) {
        /* What only a jump table leads to. */
        for (size_t at = 0; at < w->size && !w->gave_up;) {
            way x;
            const uint32_t filled = w->flags[at] & AT_CODE ? 0 : padding(w, at);
            if (filled) {
                at += filled;
                continue;
            }
            if (!(w->flags[at] & AT_CODE)) explore(w, at);
            at += (w->flags[at] & AT_CODE) && way_at(w, at, &x) ? x.length : w->a64 ? 4 : 1;
        }
    }
    *any = *any || wanted;
    if (!*any || w->gave_up) return true;
    if (w->x86 && !xdc_x86_callee_scan(&w->image, f->address, &w->own)) return false;
    if (w->x86 && !w->x64) {
        const xdc_x86_callee_contract own = w->own;
        w->takes_register = own.gpr_bits[1] != 0;
        w->own_pop = own.stack_pop_known && own.returns ? (int)own.stack_pop : w->takes_register ? -1 : 0;
        if (w->takes_register && w->own_pop < 0 && depth < DEPTH && !own_from_family(w, &w->own_pop)) return false;
        find_level(w);
    }
    w->leader = malloc((w->size + 1) * sizeof(*w->leader));
    w->values = malloc(VALUES * sizeof(*w->values));
    w->table = malloc(2 * VALUES * sizeof(*w->table));
    return w->leader && w->values && w->table;
}
static void walk_end(walk *w)
{
    free(w->flags);
    free(w->queue);
    free(w->leader);
    free(w->states);
    free(w->values);
    free(w->table);
    free(w->read);
}
/* Not x86-32: without a prototype the call would pass and return integers. A
 * jump hands on every register and whatever result there is. */
static bool loses_float(const walk *w, const site *t)
{
    if (!t->table || t->integers || (w->x86 && !w->x64)) return false;
    if (t->reals) return true;
    for (unsigned i = 0; i < 8; i++)
        if (t->floating[i] || (t->made >> i & 1)) return true; /* The second: maybe ahead of a branch, for this call or for something else. */
    return t->jump;
}
/* System V x64: something pushed for the call at `site`, an argument the
 * registers do not show. A PUSH that only saves a register comes before the
 * room for the frame. */
static bool pushed_for(const walk *w, uint64_t site)
{
    bool made = false, pushed = false;
    for (size_t at = 0; at < w->size && w->f->address + at < site;) {
        way x;
        if (!way_at(w, at, &x) || !x.length) return false;
        const cdisasm_instruction *const d = &x.d;
        if (x.call) made = true, pushed = false;
        else if (d->name_id == CDISASM_X86_NAME_SUB && d->operand_count == 2 && d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[0].reg == CDISASM_X86_REG_RSP) made = true;
        else if (d->name_id == CDISASM_X86_NAME_PUSH) pushed = pushed || made || d->opcode[0].type != CDISASM_OPERAND_REGISTER;
        at += x.length;
    }
    return pushed;
}
/* AArch64: X8 is where a class the callee returns goes: an address in this
 * frame, or what this function got there itself, which compilers use as an
 * ordinary register once it is of no more use. */
static bool place_in_x8(const walk *w, const state *s)
{
    int64_t by;
    const uint32_t n = s->registers[8], base = n ? split(w, n, &by) : 0;
    if (!base) return false;
    const value *v = value_of(w, base);
    return stack_value(w, base) || (v->kind == MADE_BY_ENTRY && v->a == 8);
}
/* `this` is an argument like the others: a call through a table is one through
 * a pointer, whose result is taken for an integer. Where the body does not show
 * what it is, because it hands it on, the program's tables may say otherwise. */
static bool results_stated(const xxdecompiler_source_function *f, unsigned depth, xdc_cpp_sites *out)
{
    walk w;
    bool any = false;
    state *at_site = calloc(XDC_CPP_SITES, sizeof(*at_site));
    bool ok = walk_begin(&w, f, depth, false, &any) && at_site;
    if (ok && any && !w.gave_up) {
        run(&w, false, NULL);
        if (!w.no_memory && !w.gave_up) run(&w, true, at_site);
        ok = !w.no_memory;
        for (size_t i = 0; ok && !out->problem && i < w.site_count; i++) {
            taken families[FAMILIES];
            size_t count = 0;
            uint32_t slot;
            const site *const t = w.sites + i;
            if ((!t->jump && result_used(&w, t->address) != RESULT_UNKNOWN) || (!w.gave_up && !table_slot(&w, t, at_site + i, &slot))) continue;
            ok = w.gave_up || families_at(&w, slot, families, &count);
            if (ok && !count) out->problem = "a virtual call: what the function returns is not known", out->problem_address = t->address;
            for (size_t k = 0; ok && k < count; k++) {
                const unsigned kind = kind_of(families[k].result);
                if (kind != RESULT_INT32 || families[k].result == RESULT_INT64) out->problem = "a virtual call: what the function returns is not known", out->problem_address = t->address;
            }
        }
    }
    walk_end(&w);
    free(at_site);
    return ok;
}
static bool sites_of(const xxdecompiler_source_function *f, xdc_cpp_sites *out, unsigned depth)
{
    const bool a64 = f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_64 && XXDECOMPILER_ENABLE_ARM;
    const bool x86 = f->family == XXDECOMPILER_FAMILY_X86 && (f->mode == XXDECOMPILER_X86_32 || f->mode == XXDECOMPILER_X86_64);
    out->count = out->flow_count = 0;
    out->problem = NULL;
    out->problem_address = 0;
    out->place_only = false;
    uint64_t place = 0;
    /* What passes `this` like any argument calls a virtual function like any other through a pointer. */
    const bool plain = f->cplusplus_this_is_argument || (f->mode == XXDECOMPILER_X86_32 && x86 && f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX);
    if (f->cplusplus && plain && f->image_code && f->code && f->code_size && x86) return results_stated(f, depth, out);
    if (!f->cplusplus || plain || !f->image_code || !f->code || !f->code_size || (!a64 && !x86)) return true;
    walk w;
    bool any = false;
    state *at_site = calloc(XDC_CPP_SITES, sizeof(*at_site));
    bool ok = walk_begin(&w, f, depth, false, &any) && at_site;
    if (ok && any && !w.gave_up) {
        ok = solve(&w, at_site, 0, &out->problem, &out->problem_address);
        for (size_t i = 0; ok && !w.gave_up && !out->problem && i < w.site_count; i++) {
            const site *t = w.sites + i;
            if (t->resolved && !w.wrong) ok = describe(&w, t, out);
            else if (t->member) out->problem = "a virtual call: what the function takes is not known", out->problem_address = t->address;
            else if (w.x64 && !w.windows && pushed_for(&w, t->address)) out->problem = "a virtual call: what the function takes is not known", out->problem_address = t->address;
            else if (loses_float(&w, t)) out->problem = "a virtual call: what the function takes is not known", out->problem_address = t->address;
            else if (a64 && !place && t->address && place_in_x8(&w, at_site + i)) place = t->address;
        }
        if (!out->problem && place) out->problem = "a call through a pointer may return a class in memory", out->problem_address = place, out->place_only = true;
    }
    walk_end(&w);
    free(at_site);
    return ok;
}
/* GCC for x86-32: a body without calls and loops that takes its first argument
 * into EAX and adds a number to it there, not in the address it writes to: the
 * sum is what it returns, a pointer to a base class, unless it is NULL. */
static bool steps_pointer(const walk *w)
{
    bool loaded = false, stepped = false;
    way x;
    if (!w->x86 || w->x64 || !w->f->cplusplus_itanium || w->f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) return false;
    for (size_t at = 0; at < 256 && way_at(w, at, &x); at += x.length) {
        if (x.d.name_id == CDISASM_X86_NAME_RET) return stepped;
        if (x.call || x.indirect || ((x.branch || !x.next) && x.target <= w->f->address + at)) return false;
        const cdisasm_opcode *const to = x.d.opcode, *const from = x.d.opcode + 1;
        const bool here = x.d.operand_count == 2 && whole(w, to) == 0;
        if (here && x.d.name_id == CDISASM_X86_NAME_MOV) {
            loaded = from->type == CDISASM_OPERAND_MEMORY && !from->index_reg && !from->segment_reg &&
                     ((from->base_reg == CDISASM_X86_REG_EBP && w->framed && from->imm == 8) || (from->base_reg == CDISASM_X86_REG_ESP && !at && from->imm == 4));
            stepped = false;
        } else if (here && x.d.name_id == CDISASM_X86_NAME_ADD && loaded && !stepped && from->type == CDISASM_OPERAND_IMMEDIATE) stepped = true;
        else if (!(here && (x.d.name_id == CDISASM_X86_NAME_TEST || x.d.name_id == CDISASM_X86_NAME_CMP)))
            for (unsigned i = 0; i < x.d.operand_count; i++) {
                unsigned bits;
                if (x.d.opcode[i].type == CDISASM_OPERAND_REGISTER && general(x.d.opcode[i].reg, &bits) == 0) return false;
            }
    }
    return false;
}
/* Watcom, which has the object's address in EAX: ADD EAX,n for a part of the
 * object, and later SUB EAX,n. What gives it back, returns it. */
static bool restores_pointer(const walk *w)
{
    unsigned added[8], count = 0, pairs = 0;
    way x;
    if (!w->x86 || w->x64 || w->f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM) return false;
    for (size_t at = 0; at < w->size; at++) {
        if (!(w->flags[at] & AT_CODE)) continue;
        if (!way_at(w, at, &x)) return false;
        const cdisasm_opcode *const o = x.d.opcode;
        const bool number = x.d.operand_count == 2 && whole(w, o) == 0 && o[1].type == CDISASM_OPERAND_IMMEDIATE;
        if (number && x.d.name_id == CDISASM_X86_NAME_ADD) {
            if (count == 8) return false;
            added[count++] = (unsigned)o[1].imm;
        } else if (number && x.d.name_id == CDISASM_X86_NAME_SUB) {
            if (!count || added[--count] != (unsigned)o[1].imm) return false;
            pairs++;
        } else if (!x.call && x.d.operand_count && (o->access & CDISASM_OPERAND_ACCESS_WRITE) && o->type == CDISASM_OPERAND_REGISTER) {
            unsigned bits;
            if (general(o->reg, &bits) == 0) return false; /* Something else is put there. */
        }
    }
    return pairs && !count;
}
bool xdc_source_cpp_returns_pointer(const xxdecompiler_source_function *f, bool *yes)
{
    walk w;
    bool any = false;
    state *at_site = calloc(XDC_CPP_SITES, sizeof(*at_site));
    bool ok = walk_begin(&w, f, 0, true, &any) && at_site;
    *yes = false;
    if (ok && !w.gave_up) {
        run(&w, false, NULL);
        if (!w.no_memory && !w.gave_up) run(&w, true, at_site);
        ok = !w.no_memory;
        *yes = ok && !w.gave_up && w.returns && (!w.other_result || steps_pointer(&w) || restores_pointer(&w));
    }
    walk_end(&w);
    free(at_site);
    return ok;
}
/* System V x64: what the paths of a body leave in XMM0 (1) and XMM1 (2) at some
 * return, computed there and read by nothing. */
enum { LEFT_PLACES = 8192 };
typedef struct left_place {
    uint64_t address;
    unsigned char seen; /* A bit for each of the four states it was reached in. */
} left_place;
static left_place *place_of(left_place *places, uint64_t address, size_t *count)
{
    for (size_t i = (size_t)((address * UINT64_C(0x9e3779b97f4a7c15)) >> 51);; i = (i + 1) % LEFT_PLACES) {
        if (places[i].seen && places[i].address != address) continue;
        if (!places[i].seen) {
            if (++*count > LEFT_PLACES / 2) return NULL;
            places[i].address = address;
        }
        return places + i;
    }
}
static bool floats_left(const xdc_x86_image *image, uint64_t entry, unsigned depth, size_t *budget, unsigned *left)
{
    left_place *places = calloc(LEFT_PLACES, sizeof(*places));
    struct { uint64_t address; unsigned state; } *open = malloc(LEFT_PLACES * sizeof(*open));
    size_t count = 0, waiting = 0;
    bool ok = places && open;
    *left = 0;
    if (ok) open[waiting].address = entry, open[waiting++].state = 0;
    while (ok && waiting) {
        uint64_t at = open[--waiting].address;
        unsigned state = open[waiting].state;
        cdisasm_instruction d;
        while (*budget) {
            left_place *p = place_of(places, at, &count);
            if (!p || (p->seen >> state & 1)) break;
            p->seen |= (unsigned char)(1u << state);
            --*budget;
            const unsigned length = xdc_x86_decode_at(image, at, &d);
            if (!length || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2 || d.name_id == CDISASM_X86_NAME_HLT) break;
            if (d.name_id == CDISASM_X86_NAME_RET) {
                *left |= state;
                break;
            }
            const bool call = d.name_id == CDISASM_X86_NAME_CALL, direct = d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE;
            if (call) {
                unsigned inner = 0;
                if (direct && depth < 3) ok = floats_left(image, d.opcode[0].imm, depth + 1, budget, &inner);
                if (!ok) break;
                state = inner & 2; /* XMM0 alone is the call's own result, which may be of no use. */
            } else if (d.opcode_groups & CDISASM_GROUP_JUMP) {
                if (direct && waiting < LEFT_PLACES) open[waiting].address = d.opcode[0].imm, open[waiting++].state = state;
                if (d.name_id == CDISASM_X86_NAME_JMP) break;
            } else {
                const bool clears = d.operand_count >= 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == d.opcode[1].reg;
                unsigned read = 0, written = 0;
                for (unsigned i = 0; i < d.operand_count; i++) {
                    const cdisasm_opcode *const o = d.opcode + i;
                    if (o->type != CDISASM_OPERAND_REGISTER) continue;
                    const unsigned bit = o->reg == CDISASM_X86_REG_XMM0 || o->reg == CDISASM_X86_REG_YMM0 ? 1 : o->reg == CDISASM_X86_REG_XMM1 || o->reg == CDISASM_X86_REG_YMM1 ? 2 : 0;
                    if (o->access & CDISASM_OPERAND_ACCESS_WRITE) written |= bit;
                    if ((o->access & CDISASM_OPERAND_ACCESS_READ) && !clears) read |= bit;
                }
                state = (state & ~read) | written;
            }
            at += length;
        }
    }
    free(places);
    free(open);
    return ok;
}
bool xdc_source_cpp_floats_left(const xxdecompiler_source_function *f, unsigned *left)
{
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 64, .eax_free = true, .sysv = f->abi != XXDECOMPILER_SOURCE_ABI_X64_WINDOWS, .cache = f->code_cache};
    size_t budget = 20000;
    return floats_left(&image, f->address, 0, &budget, left);
}
bool xdc_source_cpp_sites(const xxdecompiler_source_function *function, xdc_cpp_sites *sites) { return sites_of(function, sites, 0); }
bool xdc_source_cpp_callee(const xxdecompiler_source_function *f, uint64_t address, xdc_x86_callee_contract *contract, bool *unknown)
{
    bool known;
    walk *w = calloc(1, sizeof(*w));
    if (!w) return false;
    w->f = f;
    w->x86 = w->x64 = true;
    w->windows = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    w->image = (xdc_x86_image){f->image_code, f->image_valid, f->image_size, f->image_address, 64u, .eax_free = true, .sysv = !w->windows, .cache = f->code_cache};
    const bool ok = contract_of(w, address, contract, &known, unknown);
    free(w);
    return ok;
}
bool xdc_source_cpp_floats_handed_on(const xxdecompiler_source_function *f, uint64_t address, unsigned bits[8], bool *unknown)
{
    memset(bits, 0, 8 * sizeof(*bits));
    *unknown = false;
    if (address < f->image_address || address - f->image_address >= f->image_size) return true;
    const xdc_arm64_code code = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count, .this_functions = f->this_functions, .this_function_count = f->this_function_count};
    const size_t at = (size_t)(address - f->image_address);
    xdc_cpp_sites *sites = malloc(sizeof(*sites));
    xxdecompiler_source_function g = *f;
    if (!sites) return false;
    g.address = address;
    g.code = f->image_code + at;
    g.code_valid = f->image_valid ? f->image_valid + at : NULL;
    g.code_size = f->image_size - at;
    g.code_size_stated = false;
    g.callee_count = 0;
    bool ok = sites_of(&g, sites, 1);
    if (ok && sites->problem && !sites->place_only) {
        /* What an earlier call destroyed is not handed on. */
        xdc_risc_site here = {0};
        ok = !sites->problem_address || xdc_arm64_site_scan(&code, address, sites->problem_address, &here);
        *unknown = !here.reached || (here.own_floats & 0xff);
    }
    for (size_t i = 0; ok && i < sites->count; i++) {
        xdc_risc_site here;
        ok = xdc_arm64_site_scan(&code, address, sites->calls[i].address, &here);
        for (size_t k = 0; ok && here.reached && k < sites->calls[i].parameter_count; k++) {
            const xxdecompiler_source_parameter *const p = sites->calls[i].parameters + k;
            const unsigned r = p->register_index - XXDECOMPILER_SOURCE_X64_XMM0;
            if (p->register_index < XXDECOMPILER_SOURCE_X64_XMM0 || r >= 8 || !(here.own_floats >> r & 1)) continue;
            const unsigned wide = p->type.kind == XXDECOMPILER_TYPE_F4 ? 32 : 64;
            if (wide > bits[r]) bits[r] = wide;
        }
    }
    free(sites);
    return ok;
}
#else
bool xdc_source_cpp_sites(const xxdecompiler_source_function *function, xdc_cpp_sites *sites)
{
    (void)function;
    memset(sites, 0, sizeof(*sites));
    return true;
}
bool xdc_source_cpp_returns_pointer(const xxdecompiler_source_function *function, bool *yes)
{
    (void)function;
    *yes = false;
    return true;
}
bool xdc_source_cpp_floats_left(const xxdecompiler_source_function *function, unsigned *left)
{
    (void)function;
    *left = 0;
    return true;
}
bool xdc_source_cpp_floats_handed_on(const xxdecompiler_source_function *function, uint64_t address, unsigned bits[8], bool *unknown)
{
    (void)function;
    (void)address;
    memset(bits, 0, 8 * sizeof(*bits));
    *unknown = false;
    return true;
}
#endif
