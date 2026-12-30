/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_risc_callee.h"
#include <xxdecompiler/xxdecompiler_source.h>
#include <stdlib.h>
#include <string.h>

enum { RISC_LIMIT = 6000, RISC_NODES = 32, RISC_FUNCTIONS = 512, RISC_DEPTH = 24, RISC_UNKNOWN = INT32_MIN };

/* What is true at an instruction, over the paths that reach it. */
typedef struct risc_state {
    uint8_t written[64]; /* Bits every path has overwritten. */
    uint8_t value[64];   /* Bits of the widest value a path left; 0 for none. */
    uint64_t computed;   /* Every path left a value the body computed. */
    uint64_t fresh;      /* Some path left one nothing has used. */
    uint64_t advanced;   /* Last written by adding a constant to the same register. */
    uint64_t idle;       /* Every path left one nothing has read, not even to store it. */
    int32_t at[2];       /* Stack and frame register less the entry's stack. */
    /* 32 bits, where the first argument arrives in the result's register and a
     * path may hand it back as it is. */
    uint64_t chosen;     /* Every path computed the value, or passed a conditional instruction that may have. */
    uint64_t maybe;      /* Every path computed it or left the register alone. */
    uint64_t solid;      /* Nothing read the value on a path that computed it. */
    uint64_t stale;      /* Some path left what a call did. */
    uint64_t touched;    /* Some path put a value there since the walk began. */
    uint64_t made;       /* Every path left what an instruction of the body computed, not a call. */
    uint64_t carried;    /* Every path left what was computed with a carry. */
    uint64_t mine;       /* Some path left what an instruction of the body computed and nothing has read. */
    bool second_float;   /* ARM64: the same of V1. */
    bool second;         /* Some path left in the register after the result's what a call did that may return something there. */
    bool zeroed;         /* ARM64: every path left the upper half of the result register zero. */
    bool halved;         /* Some path left there what a body did that returns one half or both. */
    bool sign, open;     /* 32-bit ARM: there, some path left the sign of the result nothing has read; or what a call through a pointer did. */
    uint64_t by[2];      /* The instruction, plus 1, that made the integer result register's value and the floating one's; 0 as it came, all ones for several or a call. */
    uint8_t other;       /* A register, plus one, with an address in the caller's argument words, */
    int32_t other_at;    /* and which: `at` for it. */
    uint8_t within;      /* The same for an address in the frame itself. */
    int32_t within_at;
    int32_t listed; /* Below 0: some path stored the address of this word, which a list of variable arguments may begin with. */
    uint8_t home[16];    /* 32 bits: which argument register, plus one, the word i + 1 below the entry's stack keeps. */
    /* XDC_RISC_RULES_SLOTS: */
    uint64_t spoiled;    /* Some path left what a call did not promise. */
    uint64_t placed;     /* Some path wrote it last other than by stepping it. */
    uint32_t frame;      /* Every path left an address in the frame. */
    uint8_t under;       /* 32-bit ARM: the condition, plus one, of the flags as they are now, */
    uint16_t pending;    /* and the registers every path has written if it holds. */
    uint8_t sum[2];      /* What the second result register is the sum of, plus 1; 0 for unknown. */
} risc_state;
enum { RISC_AS_WIDE = 33 }; /* A `value` whose width is not known. */
typedef struct risc_node {
    uint64_t address;
    risc_state state;
    bool queued;
} risc_node;
typedef struct risc_memo {
    uint64_t entry;
    bool busy, again; /* `again`: a call found it busy and took `contract` for an answer. */
    xdc_x86_callee_contract contract;
} risc_memo;
typedef struct risc_scan {
    const xdc_risc_machine *m;
    const void *context;
    risc_memo *memo;
    size_t memo_count;
    bool memory;
    uint64_t site;
    xdc_risc_site *found;
    bool cycle; /* The walk begins behind the call at `site`: see risc_site_cycle. */
    const xdc_arm64_code *stated; /* ARM64, the body itself: its sites. */
    size_t steps; /* Instructions looked at for this question: bodies that call each other are read again. */
    bool spent;
} risc_scan;
#define RISC_STEPS ((size_t)400000)
typedef struct risc_body {
    risc_node *nodes[RISC_LIMIT / RISC_NODES + 1]; /* As far as they are used. */
    size_t count;
    uint32_t *slots, *queue; /* Address hash, and a ring of nodes. */
    size_t head, waiting;
    bool memory; /* There was none for another node. */
    uint64_t mixed[2][16]; /* Of risc_state's `by`: those that met another one on some way. */
    unsigned mixed_count[2];
} risc_body;
static void risc_mixed(risc_body *b, unsigned which, uint64_t by)
{
    if (!by || by == UINT64_MAX) return;
    for (unsigned i = 0; i < b->mixed_count[which]; i++)
        if (b->mixed[which][i] == by) return;
    if (b->mixed_count[which] < 16) b->mixed[which][b->mixed_count[which]++] = by;
}

static risc_node *risc_at(const risc_body *b, size_t i)
{
    return b->nodes[i / RISC_NODES] + i % RISC_NODES;
}
static void risc_free(risc_body *b)
{
    for (size_t i = 0; i < sizeof(b->nodes) / sizeof(*b->nodes) && b->nodes[i]; i++) free(b->nodes[i]);
    free(b->slots), free(b->queue);
}
static risc_node *risc_find(risc_body *b, uint64_t address, uint32_t *index, bool *created)
{
    size_t h = (size_t)((address >> 1) * UINT64_C(0x9e3779b97f4a7c15) >> 50);
    while (b->slots[h]) {
        *index = b->slots[h] - 1;
        if (risc_at(b, *index)->address == address) return risc_at(b, *index);
        h = (h + 1) & 16383;
    }
    if (b->count == RISC_LIMIT) return NULL;
    if (!(b->count % RISC_NODES) && !(b->nodes[b->count / RISC_NODES] = (risc_node *)calloc(RISC_NODES, sizeof(risc_node)))) {
        b->memory = true;
        return NULL;
    }
    *index = (uint32_t)b->count;
    b->slots[h] = (uint32_t)++b->count;
    risc_node *n = risc_at(b, *index);
    n->address = address;
    *created = true;
    return n;
}
static bool risc_reach(risc_body *b, uint64_t address, const risc_state *state)
{
    bool created = false;
    uint32_t index = 0;
    risc_node *n = risc_find(b, address, &index, &created);
    if (!n) return false;
    if (created) n->state = *state;
    else {
        risc_state merged = n->state;
        for (unsigned i = 0; i < 64; i++) {
            if (state->written[i] < merged.written[i]) merged.written[i] = state->written[i];
            if (state->value[i] > merged.value[i]) merged.value[i] = state->value[i];
        }
        merged.chosen = (merged.chosen | merged.computed) & (state->chosen | state->computed);
        merged.maybe &= state->maybe;
        merged.solid &= state->solid;
        merged.made &= state->made;
        merged.computed &= state->computed;
        merged.fresh |= state->fresh;
        merged.stale |= state->stale;
        merged.touched |= state->touched;
        merged.carried &= state->carried;
        merged.mine |= state->mine;
        merged.second |= state->second;
        merged.second_float |= state->second_float;
        merged.zeroed &= state->zeroed;
        merged.sign |= state->sign;
        merged.open |= state->open;
        merged.halved |= state->halved;
        for (unsigned i = 0; i < 2; i++)
            if (state->by[i] && merged.by[i] != state->by[i]) {
                if (merged.by[i]) risc_mixed(b, i, merged.by[i]), risc_mixed(b, i, state->by[i]);
                merged.by[i] = merged.by[i] ? UINT64_MAX : state->by[i];
            }
        if (merged.other != state->other || merged.other_at != state->other_at) {
            if (!merged.other) merged.other = state->other;
            merged.other_at = RISC_UNKNOWN;
        }
        if (merged.within != state->within || merged.within_at != state->within_at) merged.within = 0, merged.within_at = 0;
        if (!merged.listed) merged.listed = state->listed;
        merged.advanced &= state->advanced;
        merged.idle &= state->idle;
        merged.spoiled |= state->spoiled;
        merged.frame &= state->frame;
        merged.placed |= state->placed;
        merged.pending = merged.under == state->under ? merged.pending & state->pending : 0;
        if (!merged.pending) merged.under = 0;
        if (merged.sum[0] != state->sum[0] || merged.sum[1] != state->sum[1]) merged.sum[0] = merged.sum[1] = 0;
        for (unsigned i = 0; i < 2; i++)
            if (merged.at[i] != state->at[i]) merged.at[i] = RISC_UNKNOWN;
        for (unsigned i = 0; i < 16; i++)
            if (state->home[i] > merged.home[i]) merged.home[i] = state->home[i];
        if (!memcmp(&merged, &n->state, sizeof(merged))) return true;
        n->state = merged;
    }
    if (!n->queued) {
        n->queued = true;
        b->queue[(b->head + b->waiting++) % RISC_LIMIT] = index;
    }
    return true;
}
/* A call may have changed `reg`. */
static void slots_spoiled(risc_state *state, unsigned reg)
{
    state->spoiled |= UINT64_C(1) << reg;
    state->placed &= ~(UINT64_C(1) << reg);
    if (reg < 32) state->frame &= ~(UINT32_C(1) << reg);
}
static void risc_read(const risc_scan *s, risc_state *state, xdc_x86_callee_contract *c, uint64_t *computed_with, unsigned reg, unsigned bits, bool stored)
{
    if (state->written[reg] < bits) {
        if (reg < 16) c->read_gpr |= UINT32_C(1) << reg;
        if (reg < 16 && c->gpr_bits[reg] < bits) c->gpr_bits[reg] = bits;
        if (reg >= 32 && reg < 48 && s->m->doubles) {
            if (bits == 32 || !c->xmm_bits[reg - 32]) c->xmm_bits[reg - 32] = (uint8_t)bits;
        } else if (reg >= 32 && reg < 48 && c->xmm_bits[reg - 32] < bits) c->xmm_bits[reg - 32] = bits;
        if (!stored) *computed_with |= UINT64_C(1) << reg;
    }
    if (state->value[reg] || state->written[reg]) state->solid &= ~(UINT64_C(1) << reg), state->mine &= ~(UINT64_C(1) << reg);
    if (reg == s->m->float_result + 1u) state->second_float = false;
    if (reg == s->m->result + 1u) state->second = state->sign = state->open = state->halved = false;
    state->idle &= ~(UINT64_C(1) << reg);
    /* Storing the second result register consumes a scratch word.
     * It is not independent evidence for a two-register return. */
    if (!stored || (s->m->rules == XDC_RISC_RULES_SLOTS && s->m->pair && reg == s->m->pair)) state->fresh &= ~(UINT64_C(1) << reg);
}
static void risc_note(xdc_x86_callee_contract *c, unsigned reg)
{
    if (reg < 32) c->gpr_written |= UINT32_C(1) << reg, c->gpr_seen |= UINT32_C(1) << reg;
    else c->xmm_written |= UINT32_C(1) << (reg - 32);
}
static const xdc_x86_callee_contract *risc_function(risc_scan *s, uint64_t entry, unsigned depth);

static void risc_call(risc_scan *s, risc_state *state, xdc_x86_callee_contract *c, uint64_t *computed_with, const xdc_x86_callee_contract *callee)
{
    const xdc_risc_machine *m = s->m;
    uint64_t changed = m->volatile_registers;
    const uint32_t seen = c->gpr_seen;
    if (callee) {
        for (unsigned i = 0; i < 16; i++) {
            const uint32_t before = c->read_gpr;
            if (callee->gpr_bits[i] && (m->volatile_registers >> i & 1)) risc_read(s, state, c, computed_with, i, callee->gpr_bits[i], false);
            if (!(callee->read_gpr >> i & 1)) c->read_gpr = before;
            if (callee->xmm_bits[i]) risc_read(s, state, c, computed_with, 32 + i, callee->xmm_bits[i], false);
        }
        if (callee->complete) changed &= callee->gpr_written | (uint64_t)callee->xmm_written << 32;
        if (!callee->complete) c->complete = false;
        if (callee->calls_away) c->calls_away = true;
        if (callee->guessed || callee->path_lost) c->guessed = true;
    } else c->calls_away = true;
    for (unsigned i = 0; i < 64; i++)
        if (changed >> i & 1) {
            state->written[i] = 128;
            state->value[i] = 0;
            if (state->within == i + 1) state->within = 0, state->within_at = 0;
            state->computed &= ~(UINT64_C(1) << i);
            state->made &= ~(UINT64_C(1) << i);
            state->advanced &= ~(UINT64_C(1) << i);
            state->fresh &= ~(UINT64_C(1) << i);
            state->idle &= ~(UINT64_C(1) << i);
            state->chosen &= ~(UINT64_C(1) << i);
            state->maybe &= ~(UINT64_C(1) << i);
            state->mine &= ~(UINT64_C(1) << i);
            state->stale |= UINT64_C(1) << i;
            if (m->rules == XDC_RISC_RULES_SLOTS) slots_spoiled(state, i);
            risc_note(c, i);
        }
    if (m->rules == XDC_RISC_RULES_ARM64 && changed >> (m->float_result + 1) & 1) state->second_float = callee && callee->second_float;
    if (changed >> (m->result + 1) & 1) state->second = callee && callee->second_left, state->open = !callee || callee->open_left || (callee->path_lost && !callee->returns), state->halved = callee && callee->half_result;
    if (changed >> m->result & 3) state->sign = false;
    if (changed >> m->result & 1) state->zeroed = callee && callee->complete && callee->result_bits == 32 && callee->upper_zero;
    c->gpr_seen = seen | (callee ? callee->gpr_seen & (uint32_t)changed : 0);
    const unsigned general = callee ? callee->result_bits : m->bits, floating = callee ? callee->float_bits : 0;
    if (m->rules == XDC_RISC_RULES_SLOTS && m->pair && general == 64) {
        const uint64_t bit = UINT64_C(1) << m->pair;
        state->value[m->pair] = 32, state->computed |= bit, state->fresh |= bit, state->spoiled &= ~bit, state->placed |= bit, state->maybe |= bit, state->solid |= bit, state->stale &= ~bit;
    }
    if (general) {
        const uint64_t bit = UINT64_C(1) << m->result;
        state->stale &= ~bit;
        /* What a body returned that only jumps on through a pointer is as wide
         * as the other returns are, else all of the register. */
        const bool as_wide = callee && !callee->returns && callee->path_lost && m->rules == XDC_RISC_RULES_ARM64;
        state->value[m->result] = as_wide ? RISC_AS_WIDE : (uint8_t)general, state->computed |= bit, state->fresh |= bit, state->maybe |= bit, state->solid |= bit;
        if (m->rules == XDC_RISC_RULES_ARM32 && m->pair && general > m->bits) {
            const uint64_t high = UINT64_C(1) << m->pair;
            state->stale &= ~high;
            state->value[m->result] = state->value[m->pair] = (uint8_t)m->bits;
            state->computed |= high, state->fresh |= high, state->idle |= high, state->maybe |= high, state->solid |= high;
        }
        if (m->rules == XDC_RISC_RULES_SLOTS) state->spoiled &= ~bit, state->placed |= bit;
    }
    if (floating) {
        const uint64_t bit = UINT64_C(1) << m->float_result;
        state->value[m->float_result] = (uint8_t)floating, state->computed |= bit, state->fresh |= bit, state->maybe |= bit, state->solid |= bit;
    }
}
/* A stated variadic call takes its fixed arguments. For a declared
 * AArch64 import the declaration is the only body evidence available:
 * following its placeholder as code would spuriously demand X8. */
static void risc_declared_call(risc_scan *s, unsigned depth, risc_state *state, xdc_x86_callee_contract *c, uint64_t *computed_with, xdc_risc_effect *e)
{
    const struct xxdecompiler_source_callee *callee = NULL;
    xdc_x86_callee_contract stated;
    if (!s->stated || depth || (e->kind != XDC_RISC_CALL && e->kind != XDC_RISC_JUMP)) return;
    for (size_t i = 0; i < s->stated->callee_count; i++) {
        const xxdecompiler_source_callee *candidate = s->stated->callees + i;
        if (candidate->address != e->target) continue;
        const bool direct = s->m->rules == XDC_RISC_RULES_ARM64 || (s->m->rules == XDC_RISC_RULES_SLOTS && !s->m->window);
        if (candidate->variadic || (direct && candidate->imported && !candidate->infer_prototype &&
                                    !candidate->return_type.type_ref && !candidate->does_not_return))
            callee = candidate;
    }
    if (!callee) return;
    const xxdecompiler_type_kind result = callee->return_type.kind;
    memset(&stated, 0, sizeof(stated));
    for (size_t i = 0; i < callee->parameter_count; i++) {
        unsigned reg = callee->parameters[i].register_index;
        const xxdecompiler_source_type *type = &callee->parameters[i].type;
        if (reg < 16) stated.gpr_bits[reg] = callee->variadic || type->is_pointer ? s->m->bits : type->kind == XXDECOMPILER_TYPE_I8 || type->kind == XXDECOMPILER_TYPE_U8 ? 64 : 32;
        else if (!callee->variadic && reg >= XXDECOMPILER_SOURCE_X64_XMM0 && reg < XXDECOMPILER_SOURCE_X64_XMM0 + 8)
            stated.xmm_bits[reg - XXDECOMPILER_SOURCE_X64_XMM0] = type->kind == XXDECOMPILER_TYPE_F4 ? 32 : 64;
    }
    stated.returns = stated.complete = true;
    stated.read_gpr = UINT32_MAX;
    stated.gpr_written = stated.xmm_written = UINT32_MAX;
    if (result == XXDECOMPILER_TYPE_F4 || result == XXDECOMPILER_TYPE_F8) stated.float_bits = result == XXDECOMPILER_TYPE_F4 ? 32 : 64;
    else if (callee->return_type.is_pointer) stated.result_bits = s->m->bits;
    else if (result == XXDECOMPILER_TYPE_I8 || result == XXDECOMPILER_TYPE_U8) stated.result_bits = 64;
    else if (result != XXDECOMPILER_TYPE_VOID) stated.result_bits = 32;
    risc_call(s, state, c, computed_with, &stated);
    e->kind = e->kind == XDC_RISC_JUMP ? XDC_RISC_RETURN : XDC_RISC_PLAIN; /* The jump's result is this body's. */
}
static void risc_home_read(xdc_x86_callee_contract *c, uint64_t *computed_with, unsigned home)
{
    if (!home || home > 16) return;
    c->gpr_bits[home - 1] = 32;
    c->read_gpr |= UINT32_C(1) << (home - 1);
    *computed_with |= UINT64_C(1) << (home - 1);
}
/* The words of the frame that keep argument registers: a push of one is an
 * argument only when the body looks at the word again. */
static void risc_homes(const risc_scan *s, risc_state *state, xdc_x86_callee_contract *c, uint64_t *computed_with, const xdc_risc_effect *e)
{
    const xdc_risc_machine *m = s->m;
    const bool frame = e->memory && (e->base == m->stack || e->base == m->frame);
    const int32_t base = frame ? state->at[e->base == m->frame] : e->memory && state->other == e->base + 1 ? state->other_at : e->memory && state->within == e->base + 1 ? state->within_at : RISC_UNKNOWN;
    const int64_t at = base == RISC_UNKNOWN ? 0 : base + e->offset;
    if (e->restores) {
        if (e->homes & 1 && at <= -4 && at >= -64 && !(at & 3)) risc_home_read(c, computed_with, state->home[-at / 4 - 1]);
        return;
    }
    if (e->load) {
        for (int64_t k = at; k < at + e->bytes && at < 0; k += 4)
            if (k < 0 && k >= -64) risc_home_read(c, computed_with, state->home[(-k + 3) / 4 - 1]);
        return;
    }
    if (!e->memory) return;
    unsigned word = 0;
    for (unsigned i = 0; e->homes && i < 16; i++) {
        if (!(e->homes >> i & 1)) continue;
        const int64_t k = at + 4 * word++;
        const bool argument = i >= m->argument_first && i < m->argument_first + m->argument_count, own = argument && state->written[i] < 32;
        if (k <= -4 && k >= -64 && !(k & 3)) state->home[-k / 4 - 1] = own ? (uint8_t)(i + 1) : 0;
        else if (own) risc_read(s, state, c, computed_with, i, 32, true);
        if (argument && !own) state->idle &= ~(UINT64_C(1) << i);
    }
    for (unsigned i = 0; !e->homes && i < e->read_count; i++) {
        if (!e->read[i].stored) continue;
        const unsigned reg = e->read[i].reg;
        const int64_t k = at + 4 * word++;
        if (k < 0 && k >= -64 && !(k & 3)) state->home[-k / 4 - 1] = e->bytes >= 4 && reg >= m->argument_first && reg < m->argument_first + m->argument_count && state->written[reg] < 32 ? (uint8_t)(reg + 1) : 0;
    }
}
static bool risc_leftover(const risc_state *state, const xdc_risc_effect *e)
{
    return e->moves && !e->by && e->write_count == 1 && e->to != e->from && (state->stale >> e->from & 1);
}
/* `reg` is written: what the second result register is the sum of now. */
static void risc_sum(const xdc_risc_machine *m, risc_state *state, const xdc_risc_effect *e, unsigned reg)
{
    if (!m->second_low) return;
    if (reg == m->pair) {
        const bool sum = e->adds && e->read_count == 2;
        state->sum[0] = sum && e->read[0].reg < 32 ? (uint8_t)(e->read[0].reg + 1) : 0;
        state->sum[1] = sum && e->read[1].reg < 32 ? (uint8_t)(e->read[1].reg + 1) : 0;
    }
    if (state->sum[0] == reg + 1) state->sum[0] = 0;
    if (state->sum[1] == reg + 1) state->sum[1] = 0;
}
/* The rules of XDC_RISC_RULES_SLOTS. `reg` is written. */
static void slots_written(const xdc_risc_machine *m, risc_state *state, const xdc_risc_effect *e, unsigned reg)
{
    const uint64_t bit = UINT64_C(1) << reg;
    risc_sum(m, state, e, reg);
    state->spoiled &= ~bit;
    if (reg < 32) {
        const bool within = e->moves && e->to == reg && (e->from == m->stack || (e->from == m->frame && state->at[1] != RISC_UNKNOWN) || state->frame >> e->from & 1);
        state->frame = within ? state->frame | UINT32_C(1) << reg : state->frame & ~(UINT32_C(1) << reg);
    }
    if (e->moves && e->to == reg && e->from == reg) state->placed &= ~bit;
    else state->placed |= bit;
}
/* The result register's bit of `fresh` where `made` puts that register plus a
 * constant in another one, which one of the next three instructions, in a
 * straight line, stores to memory before anything writes it; else 0. */
static uint64_t risc_stored_next(risc_scan *s, const xdc_risc_machine *m, const xdc_risc_effect *made, uint64_t at, uint64_t fresh)
{
    const unsigned reg = made->to;
    fresh &= UINT64_C(1) << m->result;
    if (m->rules != XDC_RISC_RULES_ARM32 || made->kind != XDC_RISC_PLAIN || !made->moves || !made->by || made->from != m->result || made->to == made->from || made->read_count != 1) return 0;
    for (unsigned step = 0; step < 3; step++) {
        xdc_risc_effect e;
        memset(&e, 0, sizeof(e));
        if (!m->effect(s->context, at, &e) || e.kind != XDC_RISC_PLAIN || e.conditional || !e.size) return 0;
        for (unsigned i = 0; i < e.read_count; i++)
            if (e.read[i].reg == reg) return e.memory && !e.load && e.read[i].stored ? fresh : 0;
        for (unsigned i = 0; i < e.write_count; i++)
            if (e.write[i].reg == reg) return 0;
        at += e.size;
    }
    return 0;
}
typedef struct slots_result {
    uint64_t placed;
    /* A path returns the first argument as it came; one a value of its own. */
    bool kept, own;
    /* A return has the result register written by the body; the body reaches
     * memory or other code (see slots_finish). */
    bool made, reaches;
} slots_result;
/* The registers this return may hand something back in. */
static uint64_t slots_return(const xdc_risc_machine *m, const risc_state *state, slots_result *r)
{
    uint64_t have = state->computed;
    if (m->argument_result && !state->written[m->result] && !(state->spoiled >> m->result & 1)) have |= UINT64_C(1) << m->result, r->kept = true;
    const bool floats = m->argument_result && m->float_count && m->float_result == m->float_first;
    if (floats && !state->written[m->float_result] && !(state->spoiled >> m->float_result & 1)) have |= UINT64_C(1) << m->float_result;
    r->placed |= state->fresh & state->placed;
    r->own = r->own || (state->fresh & state->placed) >> m->result & 1;
    r->made = r->made || (state->written[m->result] && (state->computed >> m->result & 1));
    return have;
}
/* AArch64 at a return: the floating result register that no instruction on
 * every path computed, but that every path computed or left as it came, hands
 * the first floating argument back where a path left it (a loop that may not
 * run, a value changed under a condition). */
static uint64_t risc_float_maybe(const xdc_risc_machine *m, const risc_state *state, slots_result *r)
{
    const uint64_t bit = UINT64_C(1) << m->float_result;
    if (m->rules == XDC_RISC_RULES_ARM32 || m->rules == XDC_RISC_RULES_SLOTS || !m->float_count || m->float_result != m->float_first) return 0;
    if (state->computed & bit || !(state->maybe & bit) || state->spoiled & bit || state->stale & bit) return 0;
    r->kept = true;
    return bit;
}
/* That holds only for an argument the body reads in the result's width. */
static bool risc_float_kept(const xdc_risc_machine *m, const slots_result *r, const xdc_x86_callee_contract *c, unsigned floating)
{
    if (m->rules == XDC_RISC_RULES_SLOTS || !r->kept) return true;
    return m->float_result >= 32 && m->float_result < 48 && c->xmm_bits[m->float_result - 32] == (floating == 32 ? 32u : 64u);
}
/* After the walk: true for a result of two registers. */
static bool slots_finish(const xdc_risc_machine *m, const slots_result *r, uint64_t results, uint64_t *left, unsigned *general)
{
    const uint64_t result = UINT64_C(1) << m->result, high = m->pair ? UINT64_C(1) << m->pair : 0;
    const bool wide = high && results & *left & r->placed & high && (!m->flags || results & *left & result);
    if (r->kept) *general = m->bits;
    if (wide && r->kept) *left |= result;
    if (wide) *left |= results & result;                  /* Read again for the carry. */
    if (r->kept && !r->own && !wide) *left &= ~result; /* An advanced pointer. */
    /* A body with no memory access and no call can be seen only by a result:
     * where one return hands back the first argument and another what the
     * body wrote there, that register is it (gcd: the loop copies it on). */
    if (r->kept && r->made && !r->reaches && !wide && results & result) *left |= result;
    return wide;
}
/* What the argument registers hold at the instruction asked about. */
/* A register window: for the time of a call the outgoing registers stand
 * where the callee finds its arguments, and the incoming ones out of its way. */
static void risc_trade(const xdc_risc_machine *m, risc_state *state)
{
    uint64_t *const masks[] = {&state->computed, &state->fresh, &state->idle, &state->chosen, &state->maybe, &state->solid, &state->stale, &state->made, &state->carried, &state->spoiled, &state->placed, &state->touched, &state->mine};
    uint8_t *const names[] = {&state->other, &state->within, &state->sum[0], &state->sum[1]};
    for (unsigned k = 0; k < m->argument_count; k++) {
        const unsigned a = m->argument_first + k, b = a + m->window;
        const uint8_t written = state->written[a], value = state->value[a];
        state->written[a] = state->written[b], state->written[b] = written;
        state->value[a] = state->value[b], state->value[b] = value;
        for (size_t i = 0; i < sizeof(masks) / sizeof(masks[0]); i++)
            if ((*masks[i] >> a & 1) != (*masks[i] >> b & 1)) *masks[i] ^= UINT64_C(1) << a | UINT64_C(1) << b;
        if ((state->frame >> a & 1) != (state->frame >> b & 1)) state->frame ^= UINT32_C(1) << a | UINT32_C(1) << b;
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
            if (*names[i] == a + 1) *names[i] = (uint8_t)(b + 1);
            else if (*names[i] == b + 1) *names[i] = (uint8_t)(a + 1);
    }
}
/* A computed value nothing read, left in a register after the result's. */
static uint64_t risc_wide(const xdc_risc_machine *m, const risc_state *state)
{
    const uint64_t unread = state->computed & state->fresh & state->idle;
    return unread & (((UINT64_C(1) << m->results) - 1) << (m->result + 1));
}
static void risc_site(const risc_scan *s, const risc_state *state)
{
    const xdc_risc_machine *m = s->m;
    xdc_risc_site *f = s->found;
    memset(f, 0, sizeof(*f));
    f->reached = true;
    f->frame = state->frame;
    for (unsigned i = 0; i < 16; i++) {
        const bool own = state->computed >> i & 1;
        if (state->written[i] && !own) f->left |= UINT32_C(1) << i;
        if (m->rules == XDC_RISC_RULES_ARM32 && state->stale >> i & 1) f->left |= UINT32_C(1) << i, f->lost |= UINT32_C(1) << i;
        if (i == m->result + 1u && (state->second || (m->bits == 32 && state->halved) || (f->left >> i & 1 && state->mine >> i & 1))) {
            /* A body that leaves a value there returned it, and a loop that
             * puts one there before its first call takes the next from the call. */
            f->half = UINT32_C(1) << i;
            f->left &= ~f->half, f->lost &= ~f->half;
        }
        if (m->bits == 32 && i == m->result + 1u && state->open) f->open = UINT32_C(1) << i;
        if (state->spoiled >> i & 1) f->spoiled |= UINT32_C(1) << i;
        if (state->mine >> i & 1) f->some |= UINT32_C(1) << i;
        if (state->written[i]) f->bits[i] = own && state->value[i] != RISC_AS_WIDE ? state->value[i] : 64;
        if (s->cycle && !(state->touched >> i & 1)) f->cycle |= UINT32_C(1) << i;
    }
    for (unsigned i = 0; i < m->float_count; i++)
    {
        const unsigned reg = m->float_first + i;
        if (state->fresh >> reg & 1) f->floats |= UINT32_C(1) << i;
        if (!state->written[reg] && !((state->computed | state->spoiled) >> reg & 1)) f->own_floats |= UINT32_C(1) << i;
    }
}
/* What every return has: the caller's own value or one the body made and
 * nothing read. No instruction makes a value nobody wants, so where one
 * return has such a value (`mine`) the register is the result. */
typedef struct risc_sure {
    uint64_t every, mine, as_came, both;
    uint32_t bases; /* Registers memory was reached through. */
    bool apart;     /* Some return has one half of a pair as it came and the other not. */
    /* Which instructions made the integer and the floating value at the
     * returns, and which of those made one that some path reads: that one has
     * another use (the last step of a loop's variable). */
    uint64_t made[2], used[2][16];
    unsigned used_count[2];
    bool upper_kept; /* ARM64: some return leaves the upper half of the result register unproven. */
} risc_sure;
static void risc_sure_used(risc_sure *r, const risc_state *state, unsigned which)
{
    const uint64_t by = state->by[which];
    if (!by) return;
    for (unsigned i = 0; i < r->used_count[which]; i++)
        if (r->used[which][i] == by) return;
    if (r->used_count[which] < 16) r->used[which][r->used_count[which]++] = by;
}
static void risc_sure_reads(const xdc_risc_machine *m, risc_sure *r, const risc_state *state, const xdc_risc_effect *e)
{
    for (unsigned i = 0; i < e->read_count; i++)
        if (e->read[i].reg == m->result) risc_sure_used(r, state, 0);
        else if (m->float_count && e->read[i].reg == m->float_result) risc_sure_used(r, state, 1);
    if (e->kind == XDC_RISC_CALL || e->kind == XDC_RISC_CALL_REG || e->kind == XDC_RISC_JUMP_REG) risc_sure_used(r, state, 0); /* It may take it. */
}
static void risc_sure_writes(const xdc_risc_machine *m, risc_state *state, const xdc_risc_effect *e, uint64_t address)
{
    for (unsigned i = 0; i < e->write_count; i++) {
        const uint64_t by = e->write[i].bits ? address + 1 : UINT64_MAX;
        if (e->write[i].reg == m->result) state->by[0] = by, state->zeroed = m->rules == XDC_RISC_RULES_ARM64 && e->write[i].bits && e->write[i].bits <= 32;
        else if (m->float_count && e->write[i].reg == m->float_result) state->by[1] = by;
    }
}
/* 1 it has, 0 it has none, -1 not known. */
static int risc_sure_has_use(const risc_sure *r, const risc_body *b, unsigned which)
{
    const uint64_t by = r->made[which];
    bool several = r->used_count[which] == 16;
    if (!by || by == UINT64_MAX) return -1;
    for (unsigned i = 0; i < r->used_count[which]; i++)
        if (r->used[which][i] == by) return 1;
        else if (r->used[which][i] == UINT64_MAX) {
            several = several || b->mixed_count[which] == 16;
            for (unsigned k = 0; k < b->mixed_count[which]; k++) several = several || b->mixed[which][k] == by;
        }
    return several ? -1 : 0;
}
/* Every return has the integer one instruction made for nothing else, and that
 * does not hold for the floating value (the last step of a loop's variable,
 * several of them where the loop was unrolled): the integer is the result. */
static bool risc_sure_integer(const xdc_risc_machine *m, const risc_sure *r, const risc_body *b)
{
    const uint64_t bit = UINT64_C(1) << m->result;
    return r->every & r->mine & bit && !(r->as_came & bit) && !(r->bases >> m->result & 1) && !risc_sure_has_use(r, b, 0) && risc_sure_has_use(r, b, 1) != 0;
}
static void risc_sure_return(const xdc_risc_machine *m, risc_sure *r, const risc_state *state)
{
    if (m->pair && !state->written[m->result] != !state->written[m->pair]) r->apart = true;
    r->every &= state->maybe & state->solid & ~state->stale;
    r->mine |= state->mine;
    r->upper_kept |= !state->zeroed;
    for (unsigned i = 0; i < 2; i++)
        if (state->by[i] && r->made[i] != state->by[i]) r->made[i] = r->made[i] ? UINT64_MAX : state->by[i];
    r->both &= state->made & state->idle & state->placed;
    for (unsigned i = 0; i < 64; i++)
        if (!state->written[i]) r->as_came |= UINT64_C(1) << i;
}
static bool risc_sure_of(const xdc_risc_machine *m, const risc_sure *r, unsigned reg)
{
    const uint64_t bit = UINT64_C(1) << reg;
    const bool argument = reg < 32 ? reg >= m->argument_first && reg < m->argument_first + m->argument_count : reg >= m->float_first && reg < m->float_first + m->float_count;
    /* An address stepped along memory is left unread by the last step. */
    return r->every & r->mine & bit && (!(r->as_came & bit) || argument) && !(reg < 32 && r->bases >> reg & 1);
}
static bool risc_stores(const xdc_risc_effect *e, unsigned reg)
{
    for (unsigned i = 0; i < e->read_count; i++)
        if (e->read[i].stored && e->read[i].reg == reg) return true;
    return false;
}
static void risc_listed(const xdc_risc_machine *m, const risc_state *state, xdc_x86_callee_contract *c, uint64_t *computed_with)
{
    const unsigned home = state->home[(3 - state->listed) / 4 - 1];
    if (!home || state->home[0] != m->argument_first + m->argument_count) return;
    risc_home_read(c, computed_with, home);
    c->frame_address = true;
}
/* A condition and its opposite differ in the lowest bit. */
static bool risc_same_flags(const risc_state *state, const xdc_risc_effect *e)
{
    return state->under && e->condition && (e->condition - 1) >> 1 == (state->under - 1) >> 1;
}
static void risc_hold(risc_state *state, unsigned registers)
{
    for (unsigned i = 0; i < 16; i++)
        if (registers >> i & 1) state->written[i] = 128;
}
static unsigned risc_writes(const xdc_risc_effect *e)
{
    unsigned found = 0;
    for (unsigned i = 0; i < e->write_count; i++)
        if (e->write[i].reg < 13) found |= 1u << e->write[i].reg;
    return found;
}
/* Keeps what is written under a condition while the flags stay; the result is what the opposite condition has written before. */
static uint16_t risc_condition(risc_state *state, const xdc_risc_effect *e)
{
    const uint16_t both = e->conditional && e->condition != state->under && risc_same_flags(state, e) ? state->pending : 0;
    if (e->flags || (e->conditional && e->condition != state->under)) state->under = 0, state->pending = 0;
    if (e->conditional && e->kind == XDC_RISC_PLAIN && !e->flags) {
        state->pending |= (uint16_t)risc_writes(e);
        state->under = state->pending ? e->condition : 0;
    }
    return both;
}
static bool risc_walk(risc_scan *s, uint64_t entry, unsigned depth, xdc_x86_callee_contract *c)
{
    const xdc_risc_machine *m = s->m;
    risc_body b = {0};
    risc_state start;
    bool table_base = false, table_jump = false;
    uint64_t pair_writer = 0;
    bool sign_left = false, open_left = false; /* Second halves returned: made here, or left by a call that may have none. */
    uint32_t handed_on = 0; /* As they came at a jump through a pointer. */
    bool made_left = false, call_left = false, halved = false; /* The same: unread, made here; by a call through a pointer; by a body with `half_result`. */
    bool jumped = false; /* A path ends in a jump to who knows where. */
    uint64_t computed_with = 0, results = UINT64_MAX, left = 0, halves = UINT64_MAX, maybe = UINT64_MAX, kept = UINT64_MAX, some = 0, incoming = 0, sure = UINT64_MAX, unread = 0, every = UINT64_MAX, given = 0;
    slots_result slots = {0};
    risc_sure sure_of = {.every = UINT64_MAX, .both = UINT64_MAX};
    unsigned general = 0, floating = 0;
    bool as_wide = false;
    const bool arm32 = m->rules == XDC_RISC_RULES_ARM32, slots_rules = m->rules == XDC_RISC_RULES_SLOTS;
    uint64_t extra_results = 0, advanced = 0;
    bool branches = false, back = false; /* The same of a jump. */
    memset(c, 0, sizeof(*c));
    c->complete = true;
    c->stack_pop_known = true;
    b.slots = (uint32_t *)calloc(16384, sizeof(*b.slots));
    b.queue = (uint32_t *)malloc(RISC_LIMIT * sizeof(*b.queue));
    if (!b.slots || !b.queue) {
        risc_free(&b);
        s->memory = false;
        return false;
    }
    memset(&start, 0, sizeof(start));
    start.at[1] = RISC_UNKNOWN;
    start.maybe = start.solid = UINT64_MAX;
    /* The outgoing registers of a new window hold nothing of the caller's. */
    for (unsigned k = 0; m->window && k < m->argument_count; k++) {
        const unsigned reg = m->argument_first + m->window + k;
        start.written[reg] = 128;
        start.stale |= UINT64_C(1) << reg;
        start.spoiled |= UINT64_C(1) << reg;
        start.maybe &= ~(UINT64_C(1) << reg);
    }
    if (s->cycle && !depth) {
        /* Behind a call: what it may change holds what it left, and where the stack is was not followed. */
        start.at[0] = RISC_UNKNOWN;
        risc_call(s, &start, c, &computed_with, NULL);
    }
    risc_reach(&b, entry, &start);
    for (size_t work = 0; b.waiting && work < RISC_LIMIT * 24; work++) {
        if (++s->steps > RISC_STEPS) s->spent = true;
        if (s->spent) break; /* c->complete goes with what still waits. */
        risc_node *n = risc_at(&b, b.queue[b.head]);
        risc_state state = n->state;
        xdc_risc_effect e;
        b.head = (b.head + 1) % RISC_LIMIT;
        b.waiting--;
        n->queued = false;
        memset(&e, 0, sizeof(e));
        e.entry = entry;
        const bool decoded = m->effect(s->context, n->address, &e);
        if (!decoded || e.kind == XDC_RISC_LOST) {
            /* The slot-based decoder returns LOST specifically for a
             * decoded but unsupported instruction. A missing target
             * instead fails the read, or is handled at a jump below. */
            if (decoded && m->rules == XDC_RISC_RULES_SLOTS) c->refused_instruction = true;
            c->complete = false;
            c->path_lost = true;
            if (!e.read_count) continue;
        }
        const uint64_t next = n->address + e.size;
        if (e.variable) c->passes_variable = true;
        if (m->rules == XDC_RISC_RULES_ARM64 && e.memory && !e.load && e.base == 8 && !state.written[8]) c->stores_through_x8 = true;
        if (e.memory && e.base < 32) sure_of.bases |= UINT32_C(1) << e.base;
        if (!slots_rules && s->found && !depth && (n->address == s->site || (e.kind == XDC_RISC_CALL && e.target == s->site))) risc_site(s, &state);
        const bool other = state.other && e.memory && state.other == e.base + 1;
        if (e.memory || e.kind == XDC_RISC_CALL || e.kind == XDC_RISC_CALL_REG || e.kind == XDC_RISC_LOST || e.kind == XDC_RISC_STOP) slots.reaches = true;
        if (state.other && !(e.moves && e.from == state.other - 1)) {
            /* The address may only serve to load the words. */
            for (unsigned i = 0; i < e.read_count; i++)
                if (e.read[i].reg == state.other - 1 && !(other && e.load && state.other_at != RISC_UNKNOWN)) c->frame_address = true;
        } else if (state.other) c->frame_address = true;
        if (e.memory && (e.base == m->stack || e.base == m->frame || other)) {
            const int32_t base = other ? state.other_at : state.at[e.base == m->frame];
            const int64_t at = base == RISC_UNKNOWN ? -1 : base + e.offset - (int64_t)m->link;
            if (at >= 0) {
                if (m->rules == XDC_RISC_RULES_ARM64 && e.load) {
                    for (unsigned j = 0; j <= (unsigned)e.memory_pair; j++) {
                        const uint64_t off = (uint64_t)at + j * e.bytes;
                        if (off < sizeof(c->a64_stack) && c->a64_stack[off] < e.bytes) c->a64_stack[off] = (uint8_t)e.bytes;
                    }
                }
                if (e.load && at / m->slot < 16) {
                    const unsigned slot = (unsigned)(at / m->slot);
                    if (slot + 1 > c->stack_slots) c->stack_slots = slot + 1;
                    if (c->stack_bits[slot] < e.bytes * 8) c->stack_bits[slot] = e.bytes * 8;
                }
            }
            /* One instruction may load several arguments. */
            if (arm32 && e.load)
                for (int64_t k = at < 0 ? (3 - at) / 4 * 4 : 4; k < e.bytes; k += 4)
                    if (at + k >= 0 && (at + k) / 4 < 16 && base != RISC_UNKNOWN) {
                        const unsigned slot = (unsigned)((at + k) / 4);
                        if (slot + 1 > c->stack_slots) c->stack_slots = slot + 1;
                        c->stack_bits[slot] = 32;
                    }
            if (arm32 && at >= 0 && at / 4 < 16 && c->stack_bits[at / 4] > 32) c->stack_bits[at / 4] = 32;
        }
        if (arm32) risc_homes(s, &state, c, &computed_with, &e);
        /* The list's address may be made before its first words are stored. */
        if (arm32 && e.memory && !e.load && state.within && state.within_at < 0 && state.within_at >= -64 && state.home[(-state.within_at + 3) / 4 - 1] &&
            state.home[0] == m->argument_first + m->argument_count) {
            risc_home_read(c, &computed_with, state.home[(-state.within_at + 3) / 4 - 1]);
            c->frame_address = true;
        }
        /* Or be stored, and its register used again, before that. */
        if (arm32 && e.memory && !e.load && state.listed) risc_listed(m, &state, c, &computed_with);
        if (arm32 && state.within && state.within_at < 0 && state.within_at >= -64 && risc_stores(&e, state.within - 1u)) state.listed = state.within_at;
        /* The low half of a sum is compared for its carry, and is a result still. */
        const bool carry = slots_rules && m->second_low && e.below && e.read_count == 2 && e.read[0].reg == m->pair && e.read[1].reg < 32 &&
                           (state.sum[0] == e.read[1].reg + 1u || state.sum[1] == e.read[1].reg + 1u);
        /* A caller can initialize an object through the unchanged pointer
         * it just received. Consecutive stores do not advance that pointer. */
        const uint64_t pointer = slots_rules && m->pair && e.memory && !e.load && e.base == m->result && state.by[0] == UINT64_MAX
                                   ? state.fresh & state.computed & (UINT64_C(1) << m->result) : 0;
        /* Forming the opposite word of a sign-extended pair is not
         * a final consumption of the first word. An in-place ASR alone
         * still returns one word. */
        const bool extend = slots_rules && m->second_low && e.sign && e.read_count == 1 && e.read[0].reg == m->pair;
        const uint64_t sign_word = slots_rules && m->second_low && e.sign_low && state.sign ?
                                   state.fresh & (UINT64_C(1) << m->result) : 0;
        const uint64_t kept_fresh = pointer | sign_word | (carry || extend ? state.fresh & UINT64_C(1) << m->pair : 0) | risc_stored_next(s, m, &e, n->address + e.size, state.fresh);
        /* 32-bit ARM: a new value made of the result register's in another
         * register and stored from there leaves the old one as it was, which
         * a body with no result has no reason to keep (return g++). */
        uint8_t written[16];
        const uint16_t held = arm32 && e.condition && e.condition == state.under ? state.pending : 0;
        for (unsigned i = 0; i < 16; i++) {
            written[i] = state.written[i];
            if (held >> i & 1) state.written[i] = 128;
        }
        risc_sure_reads(m, &sure_of, &state, &e);
        for (unsigned i = 0; i < e.read_count; i++) risc_read(s, &state, c, &computed_with, e.read[i].reg, e.read[i].bits, e.read[i].stored);
        memcpy(state.written, written, sizeof(written));
        const uint16_t both = arm32 ? risc_condition(&state, &e) : 0;
        state.fresh |= kept_fresh;
        if (e.kind == XDC_RISC_LOST) continue;
        if (e.conditional) {
            risc_state skipped = state;
            for (unsigned i = 0; e.kind == XDC_RISC_PLAIN && i < e.write_count; i++)
                if (e.write[i].bits) skipped.chosen |= state.maybe & UINT64_C(1) << e.write[i].reg;
            if (both && e.kind == XDC_RISC_PLAIN) risc_hold(&skipped, both & risc_writes(&e));
            if (!risc_reach(&b, next, &skipped)) c->complete = false;
        }
        int32_t moved = RISC_UNKNOWN;
        bool taken = false;
        int32_t within = 0;
        const int32_t before = state.at[0];
        if (arm32 && e.moves && e.from == state.within - 1 && e.to == e.from && e.by > -4096 && e.by < 4096) within = state.within_at + (int32_t)e.by;
        if (e.moves && (e.from == m->stack || e.from == m->frame) && state.at[e.from == m->frame] != RISC_UNKNOWN) {
            const int64_t sum = state.at[e.from == m->frame] + e.by;
            if (sum > -0x7fffffff && sum < 0x7fffffff) moved = (int32_t)sum;
            if (arm32 && !e.conditional && e.to != m->stack && e.to != m->frame && sum < 0 && sum > -0x100000) within = (int32_t)sum;
            /* The address of the caller's argument area. */
            if (e.to != m->stack && e.to != m->frame && sum >= (m->argument_result ? 1 : 0)) {
                if (arm32 && !state.other) taken = true;
                else c->frame_address = true;
            }
            if (arm32 && e.to != m->stack && e.to != m->frame && sum < 0 && sum >= -64 && state.home[(-sum + 3) / 4 - 1]) {
                /* Of an argument register's word; with the last register just
                 * below the caller's words, this is how a list of variable
                 * arguments begins. */
                risc_home_read(c, &computed_with, state.home[(-sum + 3) / 4 - 1]);
                if (state.home[0] == m->argument_first + m->argument_count) c->frame_address = true;
            }
        }
        /* What a call left stays that in another register. */
        if (arm32 && risc_leftover(&state, &e)) e.write[0].bits = 0;
        for (unsigned i = 0; i < e.write_count; i++) {
            const unsigned reg = e.write[i].reg;
            const uint64_t bit = UINT64_C(1) << reg;
            if (reg == m->stack || reg == m->frame) state.at[reg == m->frame] = e.moves && e.to == reg ? moved : e.saves && reg == m->frame ? before : RISC_UNKNOWN;
            /* A narrow write clears the rest of the register. */
            state.written[reg] = 128;
            if (reg == m->float_result + 1u) state.second_float = false;
            if (reg == m->result + 1u) state.second = state.open = state.halved = false;
            if (reg == m->result || reg == m->result + 1u) state.sign = false;
            if (e.write[i].bits) state.touched |= bit;
            state.stale = e.write[i].bits ? state.stale & ~bit : state.stale | bit;
            if (reg < 16 && e.rest >> reg & 1) state.stale &= ~bit;
            if (state.within == reg + 1) state.within = 0, state.within_at = 0;
            if (state.other == reg + 1) state.other = 0, state.other_at = 0;
            state.value[reg] = e.write[i].bits;
            state.computed |= bit;
            state.fresh |= bit;
            state.advanced = e.moves && e.to == reg && e.from == reg && e.by ? state.advanced | bit : state.advanced & ~bit;
            state.idle |= bit;
            state.chosen &= ~bit;
            state.solid |= bit;
            state.made |= bit;
            state.mine = e.write[i].bits ? state.mine | bit : state.mine & ~bit;
            if (e.tests || e.write[i].tested) state.solid &= ~bit, state.mine &= ~bit;
            /* A word already used for flags (e.g. PPC andi.) may survive
             * the early return without being a second result. */
            if (m->pair && reg == m->pair && e.write[i].tested)
                state.fresh &= ~bit, state.idle &= ~bit;
            if (slots_rules && m->pair && reg == m->pair && e.moves && e.to == reg && e.from == reg) state.mine &= ~bit; /* A counter's last step. */
            state.carried = e.carries ? state.carried | bit : state.carried & ~bit;
            state.maybe = e.write[i].bits ? state.maybe | bit : state.maybe & ~bit;
            if (!e.write[i].bits) state.computed &= ~bit, state.fresh &= ~bit, state.idle &= ~bit;
            if (slots_rules) slots_written(m, &state, &e, reg);
            risc_note(c, reg);
        }
        table_base |= e.table_base;
        if (m->pair && (risc_writes(&e) >> m->pair & 1))
            pair_writer = pair_writer && pair_writer != n->address + 1 ? UINT64_MAX : n->address + 1;
        if (e.sign) state.sign = true;
        risc_sure_writes(m, &state, &e, n->address);
        if (within < 0) state.within = (uint8_t)(e.to + 1), state.within_at = within;
        if (taken) state.other = (uint8_t)(e.to + 1), state.other_at = moved;
        const bool windowed = !e.tail && m->window && (e.kind == XDC_RISC_CALL || e.kind == XDC_RISC_CALL_REG);
        if (windowed) risc_trade(m, &state);
        if (slots_rules && s->found && !depth && (n->address == s->site || (e.kind == XDC_RISC_CALL && e.target == s->site))) risc_site(s, &state);
        /* Delay-slot writes above supply arguments to the last call.
         * Stop before scanning the implementation and its successors. */
        if (m->endings && (e.kind == XDC_RISC_CALL || e.kind == XDC_RISC_JUMP)) {
            bool ends = false;
            for (size_t k = 0; k < m->endings->callee_count; ++k) {
                const xxdecompiler_source_callee *f = m->endings->callees + k;
                if (f->address != e.target || !f->does_not_return || f->infer_prototype) continue;
                for (size_t j = 0; j < f->parameter_count; ++j) {
                    const unsigned reg = f->parameters[j].register_index;
                    if (reg < m->argument_count) risc_read(s, &state, c, &computed_with, m->argument_first + reg, m->bits, false);
                }
                ends = true;
                break;
            }
            if (ends) continue;
        }
        if (e.kind == XDC_RISC_JUMP_REG) {
            uint64_t targets[XDC_ARM64_CASES];
            size_t count = 0;
            const int kind = m->targets ? m->targets(s->context, n->address, targets, XDC_ARM64_CASES, &count) : -1;
            if (kind == 1) {
                table_jump = true;
                for (size_t i = 0; i < count; i++)
                    if (!risc_reach(&b, targets[i], &state)) c->complete = false;
                continue;
            }
            if (kind) {
                c->complete = false;
                c->path_lost = jumped = true;
                /* What the body leaves untouched may be handed on, all of it. */
                for (unsigned i = m->argument_first; !m->window && i < m->argument_first + m->argument_count && i < 16; i++)
                    if (!state.written[i]) handed_on |= UINT32_C(1) << i;
                if (kind == 2) c->calls_away = true;
                continue;
            }
        }
        xdc_x86_callee_contract stated = {0};
        const struct xxdecompiler_source_indirect_call *known = NULL;
        for (size_t i = 0; s->stated && !depth && (e.kind == XDC_RISC_CALL_REG || e.kind == XDC_RISC_JUMP_REG) && i < s->stated->site_count; i++)
            if (s->stated->sites[i].address == n->address && !s->stated->sites[i].return_type.type_ref) known = s->stated->sites + i;
        if (known) {
            const xxdecompiler_type_kind result = known->return_type.kind;
            if (result == XXDECOMPILER_TYPE_F4 || result == XXDECOMPILER_TYPE_F8) stated.float_bits = result == XXDECOMPILER_TYPE_F4 ? 32 : 64;
            else if (result == XXDECOMPILER_TYPE_VOID && !known->return_type.is_pointer) stated.returns = true;
            else known = NULL;
        }
        risc_declared_call(s, depth, &state, c, &computed_with, &e);
        if (e.kind == XDC_RISC_CALL_REG || e.kind == XDC_RISC_JUMP_REG)
            /* What the body leaves untouched may be passed on. */
            for (unsigned i = m->argument_first; !windowed && i < m->argument_first + m->argument_count && i != e.read[0].reg; i++) {
                const uint32_t before = c->read_gpr;
                if (!state.written[i]) risc_read(s, &state, c, &computed_with, i, m->bits, false);
                c->read_gpr = before;
            }
        if (e.kind == XDC_RISC_CALL || e.kind == XDC_RISC_CALL_REG || e.kind == XDC_RISC_JUMP_REG) {
            const xdc_x86_callee_contract *callee = known ? &stated : NULL;
            if (e.kind == XDC_RISC_CALL) {
                /* A V9 library call has no body in the image. Use its stated
                 * floating signature when joining it with an inline result. */
                for (size_t i = 0; s->stated && !depth && m->window && i < s->stated->callee_count; i++) {
                    const xxdecompiler_source_callee *f = s->stated->callees + i;
                    if (f->address != e.target || f->infer_prototype || f->variadic || f->return_type.is_pointer ||
                        (f->return_type.kind != XXDECOMPILER_TYPE_F4 && f->return_type.kind != XXDECOMPILER_TYPE_F8)) continue;
                    stated.float_bits = f->return_type.kind == XXDECOMPILER_TYPE_F4 ? 32 : 64;
                    stated.complete = stated.returns = true;
                    stated.gpr_written = stated.xmm_written = stated.read_gpr = UINT32_MAX;
                    for (size_t j = 0; j < f->parameter_count; j++) {
                        const unsigned k = f->parameters[j].register_index;
                        if (k < 16) stated.gpr_bits[k] = 64;
                        else if (k - XXDECOMPILER_SOURCE_X64_XMM0 < 16)
                            stated.xmm_bits[k - XXDECOMPILER_SOURCE_X64_XMM0] = f->parameters[j].type.kind == XXDECOMPILER_TYPE_F4 ? 32 : 64;
                    }
                    callee = &stated;
                    break;
                }
                if (!callee) callee = risc_function(s, e.target, depth + 1);
                if (!s->memory) break;
                if (callee && callee->complete && !callee->returns) continue;
                if (!callee) c->complete = false;
            }
            const bool away = c->calls_away;
            risc_call(s, &state, c, &computed_with, callee);
            state.by[0] = state.by[1] = UINT64_MAX;
            if (e.kind == XDC_RISC_CALL && !callee) c->calls_away = away, c->guessed = true; /* What that body writes is not known. */
        }
        if (windowed) risc_trade(m, &state);
        if (e.tail || e.kind == XDC_RISC_RETURN || e.kind == XDC_RISC_JUMP_REG) {
            c->returns = true;
            if (e.kind == XDC_RISC_JUMP_REG) c->jumps_on = true;
            if (arm32) {
                results &= state.computed | state.chosen;
                maybe &= state.maybe & state.solid;
                kept &= state.maybe;
                sure &= state.computed & state.idle & state.made;
                unread |= state.fresh & state.idle;
                every &= state.computed | state.chosen;
                given |= state.computed & state.fresh & state.idle & state.carried;
                for (unsigned i = 0; i < 64; i++) {
                    if (state.value[i]) some |= UINT64_C(1) << i;
                    if (!state.written[i]) incoming |= UINT64_C(1) << i;
                }
            } else results &= slots_rules ? slots_return(m, &state, &slots) : state.computed | risc_float_maybe(m, &state, &slots);
            const uint64_t extra = risc_wide(m, &state);
            extra_results |= extra & ~state.advanced;
            advanced |= extra & state.advanced;
            if (state.second || state.mine >> (m->result + 1) & 1) c->second_left = true;
            if (m->rules == XDC_RISC_RULES_ARM64 && (state.second_float || state.mine >> (m->float_result + 1) & 1)) c->second_float = true;
            sign_left |= state.sign;
            made_left |= state.mine >> (m->result + 1) & 1;
            call_left |= state.open;
            halved |= state.halved;
            open_left |= state.open || state.second;
            risc_sure_return(m, &sure_of, &state);
            left |= state.fresh;
            halves &= state.computed & state.idle;
            if (state.value[m->result] == RISC_AS_WIDE) as_wide = true;
            else if (state.value[m->result] > general) general = state.value[m->result];
            if (m->float_count && state.value[m->float_result] > floating) floating = state.value[m->float_result];
            if (m->doubles && !state.value[m->float_result]) floating = 64; /* As it came: a double unless every return makes a single. */
            continue;
        }
        if (e.kind == XDC_RISC_STOP) continue;
        branches = branches || (e.kind == XDC_RISC_BRANCH && e.target <= n->address);
        back = back || (e.kind == XDC_RISC_JUMP && e.target <= n->address);
        /* Past a branch on the same condition it holds, or does not. */
        risc_state gone = state, on = state;
        /* A guard supplies the known high zero on one edge, including
         * when the two exits join before RET. This is not a fresh write:
         * a different path must still supply a newly placed high word. */
        if (m->pair && e.pair_zero)
            (e.pair_zero > 0 ? &gone : &on)->computed |= UINT64_C(1) << m->pair;
        if (arm32 && e.kind == XDC_RISC_BRANCH && risc_same_flags(&state, &e)) risc_hold(e.condition == state.under ? &gone : &on, state.pending);
        if ((e.kind == XDC_RISC_JUMP || e.kind == XDC_RISC_BRANCH) && !risc_reach(&b, e.target, &gone)) c->complete = false;
        if (e.kind != XDC_RISC_JUMP && !risc_reach(&b, next, &on)) c->complete = false;
    }
    /* The address advanced for the next iteration can be left in %i1..%i3
     * on loop exit. It was used by the body, even if the last step was not. */
    if (branches || back) advanced &= ~(uint64_t)sure_of.bases;
    if (extra_results || advanced) c->wide_result = true;
    if (b.waiting) c->complete = false;
    if (b.memory) s->memory = false;
    risc_free(&b);
    if (arm32) {
        /* A value left unread at one return is there for the caller: the
         * other returns hand back what the register holds. */
        const uint64_t all = results & left;
        results = all | (maybe & some) | (kept & left);
        /* A floating value made for every return, which one of them leaves
         * unread, goes before an integer some return has as it came. */
        if (m->float_count && !(all >> m->result & 1) && (all & unread) >> m->float_result & 1) results &= ~(UINT64_C(1) << m->result);
        /* The upper half of a pair whose lower one stays as it came; with
         * a loop it may be a counter. */
        if (m->pair && !branches && halves & left & kept & UINT64_C(1) << m->pair && kept >> m->result & 1) results |= UINT64_C(1) << m->result;
        /* A floating value every return has and nothing read has no other use
         * than to be the result; an integer may be a counter whose flags
         * were wanted. */
        if (m->float_count && sure >> m->float_result & 1 && results >> m->float_result & 1) results &= ~(UINT64_C(1) << (risc_sure_integer(m, &sure_of, &b) ? m->float_result : m->result));
        left = UINT64_MAX;
        halves |= maybe & some;
        /* Every return has an upper half, and one of them leaves unread what
         * only a sum of two words computes. */
        halves |= every & given;
    }
    bool wide = slots_rules && slots_finish(m, &slots, results, &left, &general);
    const uint64_t general_bit = UINT64_C(1) << m->result, real_bit = UINT64_C(1) << m->float_result;
    const unsigned real_read = m->float_result >= 32 && m->float_result < 48 ? c->xmm_bits[m->float_result - 32] : 0;
    /* SPARC gives the first argument one register: where it came in an integer
     * one the floating one holds nothing, so it is not handed back. */
    const bool apart = m->window && m->float_count && sure_of.as_came & real_bit && c->gpr_bits[m->argument_first];
    if (apart) results &= ~real_bit;
    const bool integer = !arm32 && m->float_count && risc_sure_integer(m, &sure_of, &b);
    if (integer) results = (results | general_bit) & ~real_bit;
    const bool real = c->returns && !apart && !integer && m->float_count && risc_sure_of(m, &sure_of, m->float_result) &&
                      (!(sure_of.as_came & real_bit) || m->doubles || real_read == (floating == 32 ? 32u : 64u));
    /* RV hard-float: the loop may skip both updates. An updated
     * a0 tested on the back edge and an updated fa0 used by the
     * comparison can encode either source result with identical code. */
    const uint64_t pair = general_bit | real_bit;
    if (slots_rules && m->argument_result && m->float_count && !m->window && !m->doubles && (branches || back) &&
        (sure_of.as_came & pair) == pair && (c->gpr_written & general_bit) && !(sure_of.bases & general_bit) &&
        risc_sure_has_use(&sure_of, &b, 0) == 1 && risc_sure_has_use(&sure_of, &b, 1) == 1)
        c->ambiguous_loop_result = true;
    if (real) {
        /* RISC-V and SPARC return a structure of both classes in both. */
        if (slots_rules && m->float_first == m->float_result && !m->doubles && sure_of.both & general_bit && !(sure_of.bases >> m->result & 1)) c->wide_result = true;
        results = (results | real_bit) & ~general_bit;
        left |= real_bit;
        wide = false;
    } else if (c->returns && !arm32 && m->result == m->argument_first && sure_of.as_came & general_bit && risc_sure_of(m, &sure_of, m->result)) {
        results |= general_bit;
        left |= general_bit;
        /* As it came it is as wide as the body reads it, or all of it. */
        if (c->gpr_bits[m->result] != 32) general = m->bits;
        if (c->gpr_bits[m->result] < general) c->gpr_bits[m->result] = general <= 32 ? 32 : 64;
    }
    /* RV32 and PowerPC32 pass a two-word argument in the result registers.
     * Changing only the second word preserves the first. Even an in-place
     * increment is a result when no loop or address use consumes it. */
    const bool second_only = slots_rules && m->pair && m->result == m->argument_first &&
                             slots.kept && !(c->gpr_written & general_bit) && !branches && !back &&
                             (results & left & ~sure_of.as_came & ~(uint64_t)sure_of.bases) >> m->pair & 1;
    if (!real && slots_rules && m->pair && c->returns && sure_of.every & general_bit &&
        (second_only || (!sure_of.apart && risc_sure_of(m, &sure_of, m->pair)))) {
        /* The other half is made for the caller: so is this one. The halves of
         * a value are made, or left as they came, together. */
        results |= general_bit;
        left |= general_bit;
        wide = true;
        if (sure_of.as_came & general_bit && c->gpr_bits[m->result] < 32) c->gpr_bits[m->result] = 32;
        if (sure_of.as_came >> m->pair & 1 && c->gpr_bits[m->pair] < 32) c->gpr_bits[m->pair] = 32;
    }
    c->stepped_result = m->rules == XDC_RISC_RULES_ARM64 && c->returns && !branches && !back && !real && !integer && sure_of.every & sure_of.mine & sure_of.as_came & general_bit;
    if (as_wide && !general && !(sure_of.as_came & general_bit)) general = m->bits;
    for (unsigned i = 0; i < 16; i++)
        if ((handed_on >> i & 1) && c->gpr_bits[i] && c->gpr_bits[i] < m->bits) c->gpr_bits[i] = m->bits;
    if (c->returns && (results & left) >> m->result & 1) c->result_bits = general <= 32 ? 32 : general > 64 ? 64 : general;
    c->upper_zero = m->rules == XDC_RISC_RULES_ARM64 && c->returns && !sure_of.upper_kept && !c->path_lost && !c->jumps_on;
    if (arm32 && m->pair && c->result_bits && halves >> m->pair & 1) c->result_bits = m->bits * 2;
    /* A single definition used for the table address can reach the
     * out-of-range return unread. No case supplied a new low word. */
    if (table_base && table_jump && pair_writer && pair_writer != UINT64_MAX) wide = false;
    if (wide && c->result_bits) c->result_bits = 64;
    c->open_left = m->bits == 32 && (call_left || jumped);
    c->half_result = (arm32 && sign_left && open_left && c->result_bits == m->bits) ||
                     (m->rules != XDC_RISC_RULES_ARM64 && (halved || (made_left && (call_left || jumped))) && c->result_bits != m->bits * 2);
    if (c->returns && m->float_count && (results & left) >> m->float_result & 1 && risc_float_kept(m, &slots, c, floating)) c->float_bits = floating == 32 ? 32 : 64;
    /* It only jumps on through a pointer: what that call returned, if anything,
     * is still there, as after a call through one. */
    if (!c->returns && jumped && !m->window) c->result_bits = m->bits;
    /* One way out leaves the first argument as it came, another what a call
     * through a pointer returned: handed back, or a result nobody has. The
     * caller who is told of it loses nothing. */
    if (c->returns && jumped && !arm32 && !m->window && !c->result_bits && !c->float_bits && m->result == m->argument_first && sure_of.every & sure_of.as_came & general_bit) {
        c->result_bits = m->bits;
        c->gpr_bits[m->result] = m->bits;
    }
    if (arm32) {
        c->float_spent = c->float_bits && !(sure >> m->float_result & 1);
        /* What a path hands back as it came is an argument. */
        if (c->result_bits && incoming >> m->result & 1) c->gpr_bits[m->result] = 32, c->read_gpr |= UINT32_C(1) << m->result;
        if (c->result_bits > 32 && incoming >> m->pair & 1) c->gpr_bits[m->pair] = 32, c->read_gpr |= UINT32_C(1) << m->pair;
        if (c->float_bits && incoming >> m->float_result & 1 && c->xmm_bits[m->float_result - 32] < c->float_bits) c->xmm_bits[m->float_result - 32] = c->float_bits;
    }
    /* Every argument register from some point on is only put on the stack:
     * the register save area of a function with a variable argument list. */
    if (!arm32 && !m->home && m->argument_count >= 4 && m->argument_first + m->argument_count <= 16) {
        const unsigned last = m->argument_first + m->argument_count - 1;
        if (c->gpr_bits[last] == m->bits && c->gpr_bits[last - 1] == m->bits && !(computed_with >> last & 1) && !(computed_with >> (last - 1) & 1)) c->frame_address = true;
    }
    return s->memory;
}
/* Two things a C function has no use for. A pointer to a base class is made in
 * X0 and, after a store through it, still there at the end: it is returned (a
 * result too many is harmless). And X8, unwritten, is where a store goes: the
 * place of a class the function returns, though not all of its code was read. */
static void a64_cplusplus(const xdc_arm64_code *image, uint64_t entry, xdc_x86_callee_contract *c)
{
    bool made = false, came = false, eighth = false;
    uint64_t end = entry;
    for (uint64_t at = entry; at - entry < 4096 && at >= image->address && at + 4 <= image->address + image->size; at += 4) {
        const uint8_t *b = image->code + (size_t)(at - image->address);
        if (image->valid && !(image->valid[at - image->address] && image->valid[at - image->address + 3])) break;
        const uint32_t word = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
        const unsigned d = word & 31, n = word >> 5 & 31;
        if (xdc_a64_return_word(word)) { /* RET */
            if (at < end) continue;
            break;
        }
        if ((word >> 26 & 7) == 5) { /* Branches. */
            int64_t by = 0;
            if ((word & 0xfc000000u) == 0x94000000u || (xdc_a64_branch_word(word) && (word >> 21 & 1))) made = came = false, eighth = true;
            else if ((word & 0xfc000000u) == 0x14000000u) by = (int64_t)((word & 0x3ffffffu) ^ 0x2000000u) - 0x2000000;
            else if ((word & 0xff000010u) == 0x54000000u || (word & 0x7e000000u) == 0x34000000u) by = (int64_t)((word >> 5 & 0x7ffffu) ^ 0x40000u) - 0x40000;
            else if ((word & 0x7e000000u) == 0x36000000u) by = (int64_t)((word >> 5 & 0x3fffu) ^ 0x2000u) - 0x2000;
            if (by > 0 && by < 1024 && at + (uint64_t)by * 4 > end) end = at + (uint64_t)by * 4;
            if (at >= end && ((word & 0xfc000000u) == 0x14000000u || (xdc_a64_branch_word(word) && !(word >> 21 & 1)))) {
                if (by >= 0) made = false; /* It goes on elsewhere. */
                break;
            }
            continue;
        }
        const bool memory = (word & 0x0a000000u) == 0x08000000u, pair = memory && (word & 0x3a000000u) == 0x28000000u;
        const bool store = memory && (word & 0x3b000000u) != 0x18000000u /* A literal. */ && !(word >> 22 & 1) && (!(word >> 23 & 1) || pair || word >> 26 & 1);
        if (store && n == 8 && !eighth) c->gpr_bits[8] = 64;
        if (memory && word >> 26 & 1) continue; /* Vector registers. */
        if (store) continue;
        if (d == 8 || (pair && (word >> 10 & 31) == 8)) eighth = true;
        if ((word & 0xff800000u) == 0x91000000u && !d && n != 31) made = true, came = came || !n;
        else if (!d || (pair && !(word >> 10 & 31))) made = came = false;
    }
    if (!made || !c->returns || c->result_bits || c->float_bits) return;
    c->result_bits = 64;
    c->result_unsure = false;
    if (came) c->gpr_bits[0] = 64;
}
/* Its name says that it hands back the first argument, which it leaves in X0 or R0. */
static void arm_returns_this(const xdc_arm64_code *image, uint64_t entry, unsigned bits, xdc_x86_callee_contract *c)
{
    size_t low = 0, high = image->this_function_count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (image->this_functions[middle] < entry) low = middle + 1;
        else high = middle;
    }
    if (low == image->this_function_count || image->this_functions[low] != entry) return;
    c->float_bits = c->float_beside = 0; /* What is left in V0 is no result. */
    c->result_bits = bits;
    c->second_left = c->result_unsure = false;
    if (c->gpr_bits[0] < bits) c->gpr_bits[0] = bits;
}
static const xdc_x86_callee_contract *risc_function(risc_scan *s, uint64_t entry, unsigned depth)
{
    for (size_t i = 0; i < s->memo_count; i++)
        if (s->memo[i].entry == entry) {
            if (s->memo[i].busy && s->m->rules == XDC_RISC_RULES_ARM32) {
                s->memo[i].again = true;
                return &s->memo[i].contract;
            }
            return s->memo[i].busy ? NULL : &s->memo[i].contract;
        }
    if (depth > RISC_DEPTH || s->memo_count == RISC_FUNCTIONS || s->spent) return NULL;
    risc_memo *memo = s->memo + s->memo_count++;
    memo->entry = entry;
    memo->busy = true;
    memo->again = false;
    if (s->m->rules == XDC_RISC_RULES_ARM32) {
        /* A recursive body is what its calls take it for: from calls that take
         * nothing and leave a result, until that holds. */
        const size_t inner = s->memo_count;
        memset(&memo->contract, 0, sizeof(memo->contract));
        memo->contract.complete = memo->contract.returns = true;
        memo->contract.result_bits = 32;
        for (unsigned round = 0;; round++) {
            xdc_x86_callee_contract found;
            memo->again = false;
            s->memo_count = inner;
            if (!risc_walk(s, entry, depth, &found)) return NULL;
            const bool same = !memcmp(&found, &memo->contract, sizeof(found));
            memo->contract = found;
            if (!memo->again || same) break;
            if (round == 7) {
                memo->contract.complete = false;
                break;
            }
        }
        if (s->m->named) arm_returns_this(s->m->named, entry, 32, &memo->contract);
        memo->busy = false;
        return &memo->contract;
    }
    if (!risc_walk(s, entry, depth, &memo->contract)) return NULL;
    if (s->m->rules == XDC_RISC_RULES_ARM64) arm_returns_this((const xdc_arm64_code *)s->context, entry, 64, &memo->contract);
    if (s->m->rules == XDC_RISC_RULES_ARM64 && ((const xdc_arm64_code *)s->context)->cplusplus) a64_cplusplus((const xdc_arm64_code *)s->context, entry, &memo->contract);
    memo->busy = false;
    return &memo->contract;
}
static bool risc_callee_scan(const xdc_risc_machine *m, const void *context, uint64_t entry, xdc_x86_callee_contract *contract, const xdc_arm64_code *stated)
{
    risc_scan s = {m, context, NULL, 0, true, 0, NULL, false, stated};
    s.memo = (risc_memo *)calloc(RISC_FUNCTIONS, sizeof(*s.memo));
    if (!s.memo) return false;
    const xdc_x86_callee_contract *found = risc_function(&s, entry, 0);
    if (found) *contract = *found;
    free(s.memo);
    return s.memory && found;
}
bool xdc_risc_scan_with_calls(const xdc_risc_machine *m, const void *context, uint64_t entry,
                              xdc_x86_callee_contract *contract, const xdc_arm64_code *code)
{
    return risc_callee_scan(m, context, entry, contract, code);
}
bool xdc_risc_callee_scan(const xdc_risc_machine *m, const void *context, uint64_t entry, xdc_x86_callee_contract *contract)
{
    return risc_callee_scan(m, context, entry, contract, NULL);
}

/* Round a loop: every path from this call's own return back to it leaves a
 * register as the call left it. The second time round it holds nothing, and
 * an argument is put there before every execution of the call. Not for ARM32,
 * whose sites already drop what a call left on any path. */
static bool risc_site_cycle(const xdc_risc_machine *m, const void *context, uint64_t site, xdc_risc_site *found)
{
    xdc_risc_effect e;
    xdc_risc_site again;
    xdc_x86_callee_contract contract;
    risc_scan s = {m, context, NULL, 0, true, site, &again, true};
    memset(&e, 0, sizeof(e));
    memset(&again, 0, sizeof(again));
    if (!found->reached || m->rules == XDC_RISC_RULES_ARM32 || !m->effect(context, site, &e) || (e.kind != XDC_RISC_CALL && e.kind != XDC_RISC_CALL_REG) || !e.size) return true;
    s.memo = (risc_memo *)calloc(RISC_FUNCTIONS, sizeof(*s.memo));
    if (!s.memo) return false;
    if (risc_walk(&s, site + e.size, 0, &contract) && again.reached && !contract.path_lost) found->cycle = again.cycle & (uint32_t)(m->volatile_registers & 0xffff) & ~found->half;
    free(s.memo);
    return s.memory;
}
bool xdc_risc_site_scan(const xdc_risc_machine *m, const void *context, uint64_t entry, uint64_t site, xdc_risc_site *found)
{
    risc_scan s = {m, context, NULL, 0, true, site, found, false, NULL};
    memset(found, 0, sizeof(*found));
    s.memo = (risc_memo *)calloc(RISC_FUNCTIONS, sizeof(*s.memo));
    if (!s.memo) return false;
    (void)risc_function(&s, entry, 0);
    free(s.memo);
    return s.memory && risc_site_cycle(m, context, site, found);
}

/* ---- AArch64 ------------------------------------------------------------ */

static void a64_reads(xdc_risc_effect *e, unsigned reg, unsigned bits, bool stored)
{
    e->read[e->read_count].reg = (uint8_t)reg;
    e->read[e->read_count].bits = (uint8_t)bits;
    e->read[e->read_count++].stored = stored;
}
static void a64_writes(xdc_risc_effect *e, unsigned reg, unsigned bits)
{
    e->write[e->write_count].reg = (uint8_t)reg;
    e->write[e->write_count++].bits = (uint8_t)bits;
}
static int64_t a64_signed(uint32_t value, unsigned bits)
{
    return (int64_t)((uint64_t)value << (64 - bits)) >> (64 - bits);
}
static bool a64_word(const xdc_arm64_code *image, uint64_t address, uint32_t *w)
{
    if (address < image->address || address - image->address > image->size || image->size - (size_t)(address - image->address) < 4) return false;
    const size_t at = (size_t)(address - image->address);
    if (image->valid && !(image->valid[at] && image->valid[at + 1] && image->valid[at + 2] && image->valid[at + 3])) return false;
    *w = image->code[at] | (uint32_t)image->code[at + 1] << 8 | (uint32_t)image->code[at + 2] << 16 | (uint32_t)image->code[at + 3] << 24;
    return true;
}
int xdc_arm64_cookie(const xdc_arm64_code *image, uint64_t address)
{
    /* The page of the cookie and its offset there vary. */
    static const struct {
        uint32_t word, mask;
    } push[] = {{0xd10043ffu, ~0u}, {0x90000011u, 0x9f00001fu}, {0xf9400231u, 0xffc003ffu}, {0xcb3163f1u, ~0u}, {0xf90007f1u, ~0u}, {0xd65f03c0u, ~0u}},
      pop[] = {{0x90000011u, 0x9f00001fu}, {0xf94007f0u, ~0u}, {0xf9400231u, 0xffc003ffu}, {0xcb3063f0u, ~0u}, {0xeb11021fu, ~0u}, {0x54000001u, 0xff00001fu}, {0x910043ffu, ~0u}, {0xd65f03c0u, ~0u}};
    uint32_t w;
    unsigned i = 0;
    while (i < 6 && a64_word(image, address + i * 4, &w) && (w & push[i].mask) == push[i].word) i++;
    if (i == 6) return -16;
    for (i = 0; i < 8 && a64_word(image, address + i * 4, &w) && (w & pop[i].mask) == pop[i].word;) i++;
    return i == 8 ? 16 : 0;
}
static bool a64_effect(const void *context, uint64_t address, xdc_risc_effect *e);
/* Microsoft's interlocked helpers find out once what the processor has: ADR X15,
 * back; B probe. Whether the code there changes X16 and X17 alone and always
 * ends in BR X15. */
static bool a64_detour(const xdc_arm64_code *image, uint64_t probe)
{
    enum { MOST = 40 };
    uint64_t queue[MOST];
    size_t count = 1;
    bool back = false;
    queue[0] = probe;
    for (size_t i = 0; i < count; i++) {
        uint32_t w;
        xdc_risc_effect e = {0};
        if (!a64_word(image, queue[i], &w) || (w & 0x9f000000u) == 0x10000000u) return false;
        if (w == 0xd61f01e0u) {
            back = true;
            continue;
        }
        if (!a64_effect(image, queue[i], &e) || (e.kind != XDC_RISC_PLAIN && e.kind != XDC_RISC_JUMP && e.kind != XDC_RISC_BRANCH)) return false;
        for (unsigned k = 0; k < e.write_count; k++)
            if (e.write[k].reg != 16 && e.write[k].reg != 17) return false;
        const uint64_t next[] = {e.target, queue[i] + 4};
        for (unsigned k = e.kind == XDC_RISC_PLAIN; k < (e.kind == XDC_RISC_JUMP ? 1u : 2u); k++) {
            size_t q = 0;
            while (q < count && queue[q] != next[k]) q++;
            if (q < count) continue;
            if (count == MOST) return false;
            queue[count++] = next[k];
        }
    }
    return back;
}
static bool a64_effect(const void *context, uint64_t address, xdc_risc_effect *e)
{
    const xdc_arm64_code *image = (const xdc_arm64_code *)context;
    if (address < image->address || (address & 3) || address - image->address > image->size || image->size - (size_t)(address - image->address) < 4) return false;
    const size_t at = (size_t)(address - image->address);
    if (image->valid && !(image->valid[at] && image->valid[at + 1] && image->valid[at + 2] && image->valid[at + 3])) return false;
    const uint8_t *b = image->code + at;
    const uint32_t w = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
    const unsigned rd = w & 31, rn = w >> 5 & 31, rm = w >> 16 & 31, ra = w >> 10 & 31, bits = w >> 31 ? 64 : 32;
    e->size = 4;
#define ZR_READ(r, n) \
    do { \
        if ((r) != 31) a64_reads(e, r, n, false); \
    } while (0)
#define ZR_WRITE(r, n) \
    do { \
        if ((r) != 31) a64_writes(e, r, n); \
    } while (0)
    if ((w & 0x7c000000u) == 0x14000000u) { /* B, BL */
        e->kind = w >> 31 ? XDC_RISC_CALL : XDC_RISC_JUMP;
        e->target = address + (uint64_t)(a64_signed(w & 0x3ffffff, 26) * 4);
        const int cookie = w >> 31 ? xdc_arm64_cookie(image, e->target) : 0;
        if (cookie) {
            e->kind = XDC_RISC_PLAIN;
            a64_writes(e, 31, 64);
            a64_writes(e, 16, 64);
            a64_writes(e, 17, 64);
            a64_writes(e, 30, 64);
            e->moves = true, e->to = e->from = 31, e->by = cookie;
        }
        return true;
    }
    if ((w & 0xff000010u) == 0x54000000u) { /* B.cond */
        e->kind = (w & 15) >= 14 ? XDC_RISC_JUMP : XDC_RISC_BRANCH;
        e->target = address + (uint64_t)(a64_signed(w >> 5 & 0x7ffff, 19) * 4);
        return true;
    }
    if ((w & 0x7e000000u) == 0x34000000u) { /* CBZ, CBNZ */
        e->kind = XDC_RISC_BRANCH;
        e->target = address + (uint64_t)(a64_signed(w >> 5 & 0x7ffff, 19) * 4);
        ZR_READ(rd, bits);
        return true;
    }
    if ((w & 0x7e000000u) == 0x36000000u) { /* TBZ, TBNZ */
        e->kind = XDC_RISC_BRANCH;
        e->target = address + (uint64_t)(a64_signed(w >> 5 & 0x3fff, 14) * 4);
        ZR_READ(rd, bits);
        return true;
    }
    if (xdc_a64_return_word(w)) {
        e->kind = (rn == 30 || (w & 0xfffffbffu) == 0xd65f0bffu) ? XDC_RISC_RETURN : XDC_RISC_LOST;
        return true;
    }
    if (xdc_a64_branch_word(w) && (w >> 21 & 1)) {
        e->kind = XDC_RISC_CALL_REG;
        a64_reads(e, rn, 64, false);
        return true;
    }
    if (xdc_a64_branch_word(w) && !(w >> 21 & 1)) {
        e->kind = XDC_RISC_JUMP_REG;
        a64_reads(e, rn, 64, false);
        return true;
    }
    if (w == XXDECOMPILER_SOURCE_VARIADIC_A64) e->variable = true;
    if ((w & 0xfffff01fu) == 0xd503201fu) return true;                /* Hints: NOP, BTI, PACIASP. */
    if ((w & 0xffe0001fu) == 0xd4200000u || (w >> 16) == 0) { /* BRK, UDF */
        e->kind = XDC_RISC_STOP;
        return true;
    }
    if ((w & 0x1f000000u) == 0x10000000u) { /* ADR, ADRP */
        ZR_WRITE(rd, 64);
        uint32_t next;
        if (rd == 15 && !(w >> 31) && a64_word(image, address + 4, &next) && (next & 0xfc000000u) == 0x14000000u && a64_detour(image, address + 4 + (uint64_t)(a64_signed(next & 0x3ffffff, 26) * 4))) {
            e->kind = XDC_RISC_JUMP;
            e->target = address + (uint64_t)a64_signed((w >> 5 & 0x7ffff) << 2 | (w >> 29 & 3), 21);
        }
        return true;
    }
    if ((w & 0x1f800000u) == 0x11000000u) { /* ADD, SUB immediate */
        const int64_t by = (int64_t)(w >> 10 & 0xfff) << (w >> 22 & 1 ? 12 : 0);
        const bool flags = w >> 29 & 1;
        a64_reads(e, rn, bits, false);
        if (!(flags && rd == 31)) a64_writes(e, rd, bits);
        e->tests = flags;
        if (bits == 64 && !flags) e->moves = true, e->to = (uint8_t)rd, e->from = (uint8_t)rn, e->by = w >> 30 & 1 ? -by : by;
        return true;
    }
    if ((w & 0x1f800000u) == 0x12800000u) { /* MOVN, MOVZ, MOVK */
        if ((w >> 29 & 3) == 3) ZR_READ(rd, bits);
        ZR_WRITE(rd, bits);
        return true;
    }
    if ((w & 0x1f800000u) == 0x12000000u) { /* Logical immediate */
        ZR_READ(rn, bits);
        if (!((w >> 29 & 3) == 3 && rd == 31)) a64_writes(e, rd, bits);
        e->tests = (w >> 29 & 3) == 3;
        return true;
    }
    if ((w & 0x1f800000u) == 0x13000000u) { /* Bit fields */
        const unsigned immr = w >> 16 & 63, imms = w >> 10 & 63, top = imms >= immr ? imms : imms;
        if ((w >> 29 & 3) == 1) ZR_READ(rd, bits);
        ZR_READ(rn, top < 32 ? 32 : bits);
        ZR_WRITE(rd, bits);
        return true;
    }
    if ((w & 0x1f800000u) == 0x13800000u || (w & 0x1fe00000u) == 0x1a800000u || (w & 0x7fe00000u) == 0x1ac00000u || (w & 0x1fe00000u) == 0x1a000000u) {
        /* EXTR, conditional select, two sources, ADC and SBC */
        ZR_READ(rn, bits);
        ZR_READ(rm, bits);
        ZR_WRITE(rd, bits);
        return true;
    }
    if ((w & 0x7fe00000u) == 0x5ac00000u) { /* One source */
        ZR_READ(rn, bits);
        ZR_WRITE(rd, bits);
        return true;
    }
    if ((w & 0x1fe00000u) == 0x1a400000u) { /* CCMP, CCMN */
        ZR_READ(rn, bits);
        if (!(w >> 11 & 1)) ZR_READ(rm, bits);
        return true;
    }
    if ((w & 0x1f000000u) == 0x0a000000u) { /* Logical, shifted register */
        if ((w & 0x7fe0ffe0u) == 0x2a0003e0u && rm == 31) {
            ZR_WRITE(rd, bits);
            return true;
        }
        ZR_READ(rn, bits);
        ZR_READ(rm, bits);
        ZR_WRITE(rd, bits);
        e->tests = (w >> 29 & 3) == 3;
        return true;
    }
    if ((w & 0x1f000000u) == 0x0b000000u) { /* ADD, SUB register */
        const bool extended = w >> 21 & 1;
        const unsigned option = w >> 13 & 7;
        if (extended) a64_reads(e, rn, bits, false);
        else ZR_READ(rn, bits);
        ZR_READ(rm, extended && (option & 3) != 3 ? 32 : bits);
        if (extended && !(w >> 29 & 1)) a64_writes(e, rd, bits);
        else ZR_WRITE(rd, bits);
        e->tests = w >> 29 & 1;
        return true;
    }
    if ((w & 0x7f000000u) == 0x1b000000u) { /* Multiplications */
        const unsigned op = w >> 21 & 7, from = op == 1 || op == 5 ? 32 : bits;
        ZR_READ(rn, from);
        ZR_READ(rm, from);
        ZR_READ(ra, bits);
        ZR_WRITE(rd, bits);
        return true;
    }
    if ((w & 0x3b000000u) == 0x18000000u) { /* Load literal */
        const unsigned opc = w >> 30;
        if (w >> 26 & 1) a64_writes(e, 32 + rd, 32u << opc);
        else ZR_WRITE(rd, opc == 0 ? 32 : 64);
        return true;
    }
    if ((w & 0x3a000000u) == 0x28000000u) { /* Pairs */
        const bool vector = w >> 26 & 1, load = w >> 22 & 1;
        const unsigned opc = w >> 30, mode = w >> 23 & 3, size = vector ? 32u << opc : opc == 2 ? 64 : 32;
        const int64_t by = a64_signed(w >> 15 & 127, 7) * (int64_t)(size / 8);
        const unsigned add = vector ? 32 : 0, to = !vector && opc == 1 ? 64 : size;
        a64_reads(e, rn, 64, false);
        e->memory_pair = !vector;
        e->memory = true, e->load = load, e->base = (uint8_t)rn, e->offset = mode == 1 ? 0 : by, e->bytes = size / 8;
        for (unsigned i = 0; i < 2; i++) {
            const unsigned reg = i ? ra : rd;
            if (!vector && reg == 31) continue;
            if (load) a64_writes(e, add + reg, to);
            else a64_reads(e, add + reg, size, true);
        }
        if (mode & 1) {
            a64_writes(e, rn, 64);
            e->moves = true, e->to = e->from = (uint8_t)rn, e->by = by;
        }
        return true;
    }
    if ((w & 0x3a000000u) == 0x38000000u) { /* One register */
        const bool vector = w >> 26 & 1;
        const unsigned size = w >> 30, opc = w >> 22 & 3;
        const unsigned width = vector && (opc & 2) ? 128 : 8u << size;
        const bool load = opc != 0 && !(vector && opc == 2);
        if (vector && (opc & 2) && size) {
            e->kind = XDC_RISC_LOST;
            return true;
        }
        a64_reads(e, rn, 64, false);
        e->memory = true, e->load = load, e->base = (uint8_t)rn, e->bytes = width / 8;
        if (w >> 24 & 1) e->offset = (int64_t)(w >> 10 & 0xfff) * (int64_t)(width / 8);
        else if (w >> 21 & 1) {
            if ((w >> 10 & 3) != 2) { /* Atomics */
                e->kind = XDC_RISC_LOST;
                return true;
            }
            ZR_READ(rm, w >> 13 & 1 ? 64 : 32);
            e->memory = false;
        } else {
            const int64_t by = a64_signed(w >> 12 & 511, 9);
            const unsigned mode = w >> 10 & 3;
            e->offset = mode == 1 ? 0 : by;
            if (mode & 1) {
                a64_writes(e, rn, 64);
                e->moves = true, e->to = e->from = (uint8_t)rn, e->by = by;
            }
        }
        if (vector) {
            if (load) a64_writes(e, 32 + rd, width);
            else a64_reads(e, 32 + rd, width, true);
        } else if (load) ZR_WRITE(rd, opc == 2 || (opc == 1 && size == 3) ? 64 : 32);
        else if (rd != 31) a64_reads(e, rd, width < 32 ? 32 : width, true);
        return true;
    }
    if ((w & 0x7f000000u) == 0x1e000000u) { /* Scalar floating point */
        const unsigned from = w >> 22 & 1 ? 64 : 32;
        const unsigned fixed = w >> 16 & 31;
        if (!(w >> 23 & 1) && !(w >> 21 & 1) && (fixed == 2 || fixed == 3 || fixed == 0x18 || fixed == 0x19)) { /* SCVTF, UCVTF, FCVTZS, FCVTZU of fixed point */
            if (fixed < 4) {
                ZR_READ(rn, bits);
                a64_writes(e, 32 + rd, from);
            } else {
                a64_reads(e, 32 + rn, from, false);
                ZR_WRITE(rd, bits);
            }
            return true;
        }
        if (w >> 23 & 1 || !(w >> 21 & 1)) {
            e->kind = XDC_RISC_LOST;
            return true;
        }
        if (!(w >> 10 & 63)) { /* To and from the general registers */
            const unsigned op = w >> 16 & 7;
            if (op == 2 || op == 3 || op == 7) {
                ZR_READ(rn, bits);
                a64_writes(e, 32 + rd, from);
            } else {
                a64_reads(e, 32 + rn, from, false);
                ZR_WRITE(rd, bits);
            }
            return true;
        }
        if ((w & 0xfc07u) == 0x2000u) { /* Comparisons */
            a64_reads(e, 32 + rn, from, false);
            if (!(w >> 3 & 1)) a64_reads(e, 32 + rm, from, false);
            return true;
        }
        if ((w & 0x1fe0u) == 0x1000u) { /* A constant */
            a64_writes(e, 32 + rd, from);
            return true;
        }
        if ((w & 0x7c00u) == 0x4000u) { /* One source */
            const unsigned op = w >> 15 & 63;
            a64_reads(e, 32 + rn, from, false);
            a64_writes(e, 32 + rd, op == 4 ? 32 : op == 5 ? 64 : from);
            return true;
        }
        a64_reads(e, 32 + rn, from, false);
        a64_reads(e, 32 + rm, from, false);
        if ((w >> 10 & 3) != 1) a64_writes(e, 32 + rd, from);
        return true;
    }
    if ((w & 0xff800000u) == 0x1f000000u) { /* FMADD and its kin */
        const unsigned from = w >> 22 & 1 ? 64 : 32;
        a64_reads(e, 32 + rn, from, false);
        a64_reads(e, 32 + rm, from, false);
        a64_reads(e, 32 + ra, from, false);
        a64_writes(e, 32 + rd, from);
        return true;
    }
    if ((w & 0x9ff80400u) == 0x0f000400u) { /* MOVI, MVNI */
        /* The zero of a float is made this way too: no width. */
        a64_writes(e, 32 + rd, (w & 0xbff8ffe0u) == 0x0f000400u || (w & 0xfff8ffe0u) == 0x2f00e400u ? 1 : 128);
        return true;
    }
    if ((w & 0x9fe0fc00u) == 0x0f20a400u) { /* SXTL, UXTL of two words */
        a64_reads(e, 32 + rn, w >> 30 & 1 ? 128 : 64, false);
        a64_writes(e, 32 + rd, 128);
        return true;
    }
    if ((w & 0xdf200000u) == 0x5e200000u && (w >> 10 & 3) == 2) { /* Scalar conversions of one register */
        a64_reads(e, 32 + rn, w >> 22 & 1 ? 64 : 32, false);
        a64_writes(e, 32 + rd, w >> 22 & 1 ? 64 : 32);
        return true;
    }
    if ((w & 0x9f000000u) == 0x0e000000u) { /* Vector arithmetic: at most three sources */
        const bool general = (w & 0xbfe0fc00u) == 0x0e000c00u || (w & 0xbfe0fc00u) == 0x0e003c00u || (w & 0xbfe0fc00u) == 0x0e002c00u || (w & 0xffe0fc00u) == 0x4e001c00u;
        const unsigned width = w >> 30 & 1 ? 128 : 64;
        if ((w & 0xbfe0fc00u) == 0x0e000c00u) { /* DUP from a general register */
            ZR_READ(rn, rm & 15 ? 32 : 64);
            a64_writes(e, 32 + rd, 128);
        } else if ((w & 0xbfe0fc00u) == 0x0e003c00u || (w & 0xbfe0fc00u) == 0x0e002c00u) { /* UMOV, SMOV */
            a64_reads(e, 32 + rn, 128, false);
            ZR_WRITE(rd, width == 128 ? 64 : 32);
        } else if (general) { /* INS */
            ZR_READ(rn, rm & 15 ? 32 : 64);
            a64_reads(e, 32 + rd, 128, false);
            a64_writes(e, 32 + rd, 128);
        } else {
            a64_reads(e, 32 + rn, width, false);
            /* BSL, BIT, BIF, FMLA, FMLS, MLA, MLS keep some of what was there. */
            if (((w & 0xbf20fc00u) == 0x2e201c00u && w >> 22 & 3) || (w & 0xbf20fc00u) == 0x0e20cc00u || (w & 0x9f20fc00u) == 0x0e209400u) a64_reads(e, 32 + rd, width, false);
            if (!((w & 0x3e0c00u) == 0x200800u || (w & 0x3e0c00u) == 0x300800u)) a64_reads(e, 32 + rm, width, false);
            /* A sum, difference, product or bound of integers is on its way to
             * memory or a general register: no floating value. */
            const unsigned op = w >> 10 & 63;
            const bool integers = w >> 21 & 1 && (op == 0x21 || op == 0x27 || op == 0x19 || op == 0x1b);
            a64_writes(e, 32 + rd, integers ? 0 : 128);
        }
        return true;
    }
    if ((w & 0xfffff01fu) == 0xd503301fu && ((w >> 5 & 7) == 2 || ((w >> 5 & 7) >= 4 && (w >> 5 & 7) < 7))) return true; /* CLREX, DSB, DMB, ISB */
    if ((w & 0xfff00000u) == 0xd5300000u) { /* MRS */
        ZR_WRITE(rd, 64);
        return true;
    }
    if (rn != 31 && rn != 29) {
        const unsigned width = w >> 31 && w >> 30 & 1 ? 64 : 32;
        const bool atomic = (w & 0x3f200c00u) == 0x38200000u && (!(w >> 15 & 1) || !(w >> 12 & 7) || (w & 0x3ffffc00u) == 0x38bfc000u); /* LDADD.., SWP, LDAPR */
        const bool ordered = (w & 0x3f000000u) == 0x08000000u, swap = ordered && w >> 23 & 1 && w >> 21 & 1, two = ordered && !(w >> 23 & 1) && w >> 21 & 1;
        if (atomic || (ordered && (!two || w >> 31))) {
            const bool load = atomic || w >> 22 & 1;
            a64_reads(e, rn, 64, false);
            if (atomic || swap) { /* A read and a write in one. */
                if (rm != 31) a64_reads(e, rm, width, true);
                if (swap && rd != 31) a64_reads(e, rd, width, true);
                ZR_WRITE(swap ? rm : rd, width);
                return true;
            }
            if (load) ZR_WRITE(rd, width);
            else if (rd != 31) a64_reads(e, rd, width, true);
            if (two && load) ZR_WRITE(ra, width);
            else if (two && ra != 31) a64_reads(e, ra, width, true);
            if (!load && !(w >> 23 & 1)) ZR_WRITE(rm, 32); /* Whether it was done. */
            return true;
        }
    }
    e->kind = XDC_RISC_LOST;
#undef ZR_READ
#undef ZR_WRITE
    return true;
}
/* ---- The straight line before a register jump --------------------------- */

typedef struct jump_value {
    bool known;
    uint8_t how;    /* 1 a sum, 2 loaded from a fixed address, 0 anything else. */
    uint64_t value; /* Known: the value. Else an identity; its bit 0 says that
                     * only the low 32 bits of the thing count. */
} jump_value;
typedef struct jump_run {
    jump_value reg[32];
    struct {
        int64_t offset;
        unsigned bits;
        jump_value value;
    } slot[24];
    unsigned slots;
    uint64_t next; /* Identities. */
    bool guarded;
    uint64_t guard, given; /* The selector's identity, and the case it is. */
    /* The last guard met. */
    bool found;
    uint64_t selector, compare, fallback;
    unsigned count;
} jump_run;
static jump_value jump_known(uint64_t value, unsigned how)
{
    jump_value v = {true, (uint8_t)how, value};
    return v;
}
static jump_value jump_check(const jump_run *r, jump_value v)
{
    return r->guarded && !v.known && v.value == r->guard ? jump_known(r->given, 0) : v;
}
static jump_value jump_fresh(jump_run *r, unsigned bits, unsigned how)
{
    jump_value v = {false, (uint8_t)how, (r->next += 2) | (bits == 32)};
    return jump_check(r, v);
}
static jump_value jump_narrow(const jump_run *r, jump_value v, unsigned bits)
{
    v = jump_check(r, v);
    if (bits == 64) return v;
    if (v.known) v.value &= UINT32_MAX;
    else v.value |= 1;
    return jump_check(r, v);
}
static jump_value jump_read(const jump_run *r, unsigned reg, unsigned bits)
{
    if (reg == 31) return jump_known(0, 0);
    return jump_narrow(r, r->reg[reg], bits);
}
static bool jump_constant(const xdc_arm64_code *image, uint64_t address, unsigned bytes, uint64_t *value)
{
    const uint8_t *from = NULL;
    for (size_t i = 0; i < image->readonly_count && !from; i++) {
        const xxdecompiler_pseudoc_readonly *r = image->readonly + i;
        if (r->data && address >= r->address && address - r->address <= r->size && r->size - (address - r->address) >= bytes) from = r->data + (size_t)(address - r->address);
    }
    if (!from && address >= image->address && address - image->address <= image->size && image->size - (size_t)(address - image->address) >= bytes) {
        const size_t at = (size_t)(address - image->address);
        for (unsigned i = 0; image->valid && i < bytes; i++)
            if (!image->valid[at + i]) return false;
        from = image->code + at;
    }
    if (!from) return false;
    *value = 0;
    for (unsigned i = 0; i < bytes; i++) *value |= (uint64_t)from[i] << 8 * i;
    return true;
}
static bool jump_step(const xdc_arm64_code *image, uint64_t address, jump_run *r, uint64_t *pending)
{
    uint32_t w;
    xdc_risc_effect e = {0};
    if (!a64_word(image, address, &w) || !a64_effect(image, address, &e)) return false;
    const unsigned rd = w & 31, rn = w >> 5 & 31, rm = w >> 16 & 31, bits = w >> 31 ? 64 : 32;
    jump_value a, b;
    if ((w & 0x7fe0ffe0u) == 0x2a0003e0u) { /* MOV */
        if (rd != 31) r->reg[rd] = jump_read(r, rm, bits);
        return true;
    }
    if ((w & 0x1f000000u) == 0x10000000u) { /* ADR, ADRP */
        const int64_t by = a64_signed((w >> 5 & 0x7ffff) << 2 | (w >> 29 & 3), 21);
        if (rd != 31) r->reg[rd] = jump_known(w >> 31 ? (address & ~UINT64_C(4095)) + ((uint64_t)by << 12) : address + (uint64_t)by, 0);
        return true;
    }
    if ((w & 0x7f800000u) == 0x52800000u) { /* MOVZ */
        if (rd != 31) r->reg[rd] = jump_known((uint64_t)(w >> 5 & 0xffff) << 16 * (w >> 21 & 3), 0);
        return true;
    }
    if ((w & 0x7f800000u) == 0x11000000u && rn != 31 && rd != 31) { /* ADD immediate */
        a = jump_read(r, rn, bits);
        if (a.known) a.value += (uint64_t)(w >> 10 & 0xfff) << (w >> 22 & 1 ? 12 : 0), a.how = 0, r->reg[rd] = jump_narrow(r, a, bits);
        else r->reg[rd] = jump_fresh(r, bits, 1);
        return true;
    }
    if ((w & 0x7f800000u) == 0x71000000u && rn != 31 && !(w >> 22 & 1)) { /* CMP, SUBS immediate */
        a = jump_read(r, rn, bits);
        if (rd != 31) r->reg[rd] = jump_fresh(r, bits, 0);
        *pending = address;
        r->selector = a.value;
        r->count = a.known ? 0 : (w >> 10 & 0xfff) + 1;
        r->found = false;
        return true;
    }
    if ((w & 0xff000010u) == 0x54000000u) {
        const unsigned condition = w & 15;
        if (*pending && r->count && !r->guarded && (condition == 8 || condition == 2)) {
            r->found = true;
            r->compare = *pending;
            r->fallback = e.target;
            if (condition == 2) r->count--;
        }
        *pending = 0;
        return true;
    }
    if ((w & 0x7f000000u) == 0x0b000000u && rd != 31) { /* ADD register */
        a = jump_read(r, rn, bits);
        b = jump_read(r, rm, bits);
        if (w >> 21 & 1) {
            const unsigned option = w >> 13 & 7, amount = w >> 10 & 7, from = 8u << (option & 3);
            if (rn == 31 || amount > 4) a.known = false;
            b = from < 64 ? jump_read(r, rm, 32) : b;
            if (b.known) {
                b.value = option >> 2 ? (uint64_t)((int64_t)(b.value << (64 - from)) >> (64 - from)) : from < 64 ? b.value & ((UINT64_C(1) << from) - 1) : b.value;
                b.value <<= amount;
            }
        } else if (w >> 22 & 3) b.known = false;
        else if (b.known) b.value <<= w >> 10 & 63;
        if (a.known && b.known) a.value += b.value, a.how = 1, r->reg[rd] = jump_narrow(r, a, bits);
        else r->reg[rd] = jump_fresh(r, bits, 1);
        return true;
    }
    if ((w & 0x3f000000u) == 0x39000000u || (w & 0x3f200c00u) == 0x38200800u || (w & 0x3f200c00u) == 0x38000000u) { /* One general register */
        const unsigned size = w >> 30, opc = w >> 22 & 3, width = 8u << size, to = opc == 2 || size == 3 ? 64 : 32;
        if (rn == 31 && !(w >> 21 & 1 && !(w >> 24 & 1))) {
            unsigned i = 0;
            while (i < r->slots && r->slot[i].offset != e.offset) i++;
            if (!opc) {
                for (unsigned k = 0; k < r->slots; k++) /* Overlapping others. */
                    if (k != i && r->slot[k].offset < e.offset + 8 && e.offset < r->slot[k].offset + 8) r->slot[k].bits = 0;
                if (i == r->slots && i == 24) return false;
                if (i == r->slots) r->slots++;
                r->slot[i].offset = e.offset;
                r->slot[i].bits = width >= 32 ? width : 0;
                r->slot[i].value = jump_read(r, rd, width == 64 ? 64 : 32);
            } else if (rd != 31) {
                if (opc == 1 && width >= 32 && i < r->slots && r->slot[i].bits == width) r->reg[rd] = jump_check(r, r->slot[i].value);
                else {
                    r->reg[rd] = jump_fresh(r, to, 0);
                    if (opc == 1 && width >= 32 && i == r->slots && i < 24) r->slot[r->slots].offset = e.offset, r->slot[r->slots].bits = width, r->slot[r->slots++].value = r->reg[rd];
                }
            }
            return true;
        }
        if (!opc) { /* A store anywhere. */
            r->slots = 0;
            return true;
        }
        a = rn == 31 ? jump_fresh(r, 64, 0) : jump_read(r, rn, 64);
        bool indexed = false;
        if (!(w >> 24 & 1) && w >> 21 & 1) {
            const unsigned option = w >> 13 & 7;
            b = jump_read(r, rm, option & 1 ? 64 : 32);
            if (b.known && !(option & 1) && option >> 2) b.value = (uint64_t)(int64_t)(int32_t)b.value;
            if (b.known && w >> 12 & 1) b.value <<= size;
            if (!b.known) a.known = false;
            else a.value += b.value;
            indexed = true;
        } else if (a.known) a.value += (uint64_t)e.offset;
        if (rd == 31) return true;
        uint64_t value;
        if (a.known && jump_constant(image, a.value, width / 8, &value)) {
            if (opc >= 2) value = (uint64_t)((int64_t)(value << (64 - width)) >> (64 - width));
            r->reg[rd] = jump_narrow(r, jump_known(value, 0), to);
        } else r->reg[rd] = jump_fresh(r, to, a.known && !indexed ? 2 : 0);
        return true;
    }
    *pending = 0;
    if (e.kind != XDC_RISC_PLAIN && e.kind != XDC_RISC_BRANCH) return false;
    if (e.memory && !e.load) r->slots = 0;
    for (unsigned i = 0; i < e.write_count; i++) {
        if (e.write[i].reg == 31) r->slots = 0;
        else if (e.write[i].reg < 31) r->reg[e.write[i].reg] = jump_fresh(r, e.write[i].bits == 32 ? 32 : 64, 0);
    }
    return true;
}
static bool jump_line(const xdc_arm64_code *image, uint64_t first, uint64_t branch, jump_run *r)
{
    uint64_t pending = 0;
    for (unsigned i = 0; i < 32; i++) r->reg[i].value = (uint64_t)(i + 1) * 2;
    r->next = 128;
    for (uint64_t at = first; at < branch; at += 4)
        if (!jump_step(image, at, r, &pending)) return false;
    return true;
}
int xdc_arm64_jump(const xdc_arm64_code *image, uint64_t branch, uint64_t first, xdc_arm64_table *table)
{
    uint32_t w;
    uint64_t start = branch;
    if (!a64_word(image, branch, &w) || !xdc_a64_branch_word(w) || (w >> 21 & 1)) return -1;
    const unsigned reg = w >> 5 & 31;
    if (reg == 31) return -1;
    for (unsigned i = 0; i < 40 && start > first && start >= image->address + 4; i++) {
        xdc_risc_effect e = {0};
        if (!a64_effect(image, start - 4, &e) || (e.kind != XDC_RISC_PLAIN && e.kind != XDC_RISC_BRANCH)) break;
        start -= 4;
    }
    jump_run r = {0};
    if (!jump_line(image, start, branch, &r)) return -1;
    const jump_run plain = r;
    if (plain.found && plain.count && plain.count <= XDC_ARM64_CASES) {
        bool resolved = true;
        table->compare = plain.compare;
        table->fallback = plain.fallback;
        table->count = plain.count;
        for (unsigned k = 0; resolved && k < plain.count; k++) {
            memset(&r, 0, sizeof(r));
            r.guarded = true;
            r.guard = plain.selector;
            r.given = k;
            resolved = jump_line(image, start, branch, &r) && r.reg[reg].known && !(r.reg[reg].value & 3) && a64_word(image, r.reg[reg].value, &w);
            table->targets[k] = r.reg[reg].value;
        }
        if (resolved) return 1;
    }
    if (plain.reg[reg].known || plain.reg[reg].how == 1) return -1;
    return plain.reg[reg].how == 2 ? 2 : 0;
}
static int a64_targets(const void *context, uint64_t address, uint64_t *targets, size_t capacity, size_t *count)
{
    xdc_arm64_table *table = (xdc_arm64_table *)malloc(sizeof(*table));
    if (!table) return -1;
    const int kind = xdc_arm64_jump((const xdc_arm64_code *)context, address, 0, table);
    if (kind == 1 && table->count <= capacity) memcpy(targets, table->targets, table->count * sizeof(*targets)), *count = table->count;
    free(table);
    return kind;
}
static const xdc_risc_machine a64_machine = {a64_effect, a64_targets, 64, 31, 29, 0, 8, 0, 32, 8, 32, UINT64_C(0xffff00ff4007ffff), 8};
bool xdc_arm64_site_scan(const xdc_arm64_code *image, uint64_t entry, uint64_t site, xdc_risc_site *found)
{
    risc_scan s = {&a64_machine, image, NULL, 0, true, site, found, false, NULL};
    memset(found, 0, sizeof(*found));
    s.memo = (risc_memo *)calloc(RISC_FUNCTIONS, sizeof(*s.memo));
    if (!s.memo) return false;
    (void)risc_function(&s, entry, 0);
    free(s.memo);
    return s.memory && risc_site_cycle(&a64_machine, image, site, found);
}
bool xdc_arm64_callee_scan(const xdc_arm64_code *image, uint64_t entry, xdc_x86_callee_contract *contract)
{
    return risc_callee_scan(&a64_machine, image, entry, contract, image);
}
