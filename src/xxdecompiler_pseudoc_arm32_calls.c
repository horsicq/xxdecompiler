/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_arm32_calls.h"
#include "xxdecompiler_pseudoc_arm32.h"
#include <xxdecompiler/xxdecompiler.h>
#include <cdisasm/cdisasm_arm.h>
#include <stdlib.h>
#include <string.h>

/* The scan is keyed by halfword, because Thumb instructions are two or four
 * bytes and A32 instructions four, all halfword-aligned. An instruction is
 * recorded at the index of its first halfword; start_of[] maps every halfword
 * it covers back to that index, so the fallthrough predecessor of a site is
 * found without guessing its length. */
typedef struct a32_scan {
    const uint8_t *code, *valid;
    size_t code_size;
    size_t halfwords;
    uint32_t address;
    unsigned mode;
    cdisasm_arm_instruction *instructions; /* Per start halfword; opcode_size 0 when absent. */
    unsigned char *condition;              /* Per start halfword: effective condition 0..14. */
    unsigned char *size_hw;                /* Per start halfword: 1 or 2. */
    unsigned char *leader;                 /* A branch other than fallthrough enters here. */
    size_t *start_of;                      /* Per occupied halfword: the start halfword, else SIZE_MAX. */
    const uint64_t *call_returns;
    size_t call_return_count;
} a32_scan;

static bool a32_call_return(const a32_scan *s, uint64_t address)
{
    for (size_t i = 0; i < s->call_return_count; i++)
        if (s->call_returns[i] == address) return true;
    return false;
}
static const cdisasm_arm_instruction *a32_at(const a32_scan *s, size_t hw)
{
    return hw < s->halfwords && s->instructions[hw].opcode_size ? s->instructions + hw : NULL;
}
/* Ends a straight-line segment (any branch, call or return). */
static bool a32_control(const cdisasm_arm_instruction *d)
{
    return (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) != 0;
}
/* R0..R3 index of a register operand, or -1. ARM32 registers are 32 bits. */
static int a32_argument(cdisasm_arm_reg_id reg)
{
    if (reg >= CDISASM_ARM_REG_R0 && reg <= CDISASM_ARM_REG_R3) return (int)(reg - CDISASM_ARM_REG_R0);
    return -1;
}

/* Worklist decode mirroring the lifter's a32_decode: fallthrough carries IT
 * state, and a decode problem simply stops that path rather than failing. */
static void a32_decode_all(a32_scan *s)
{
    size_t *queue = malloc(s->halfwords * sizeof(*queue));
    unsigned char *state = malloc(s->halfwords); /* IT byte enqueued for each halfword. */
    unsigned char *queued = calloc(s->halfwords, 1);
    size_t head = 0, tail = 0;
    unsigned decode_mode = s->mode == XXDECOMPILER_ARM_THUMB ? CDISASM_ARM_MODE_T32 : CDISASM_ARM_MODE_A32;
    if (!queue || !state || !queued) {
        free(queue);
        free(state);
        free(queued);
        return;
    }
    for (size_t i = 0; i < s->halfwords; i++) s->start_of[i] = SIZE_MAX;
    queue[tail] = 0;
    state[0] = 0;
    queued[0] = 1;
    tail++;
    while (head < tail) {
        size_t hw = queue[head++];
        unsigned char it = state[hw];
        size_t offset = hw * 2;
        cdisasm_arm_instruction *d = s->instructions + hw;
        cdisasm_arm_decode_flags flags = CDISASM_ARM_DECODE_FLAGS_NONE_INITIALIZER;
        if (it) flags.bitmap[0] |= CDISASM_ARM_DECODE_OPTION_IN_IT_BLOCK;
        bool mapped = true;
        if (s->valid)
            for (unsigned b = 0; b < 2; b++)
                if (!s->valid[offset + b]) mapped = false;
        uint32_t size = mapped ? cdisasm_arm_decode(CDISASM_ARM_CPU_ANY, decode_mode, s->code + offset, s->code_size - offset, s->address + offset, &flags, d) : 0;
        if (!size || d->last_error_id || (size != 2 && size != 4) || size / 2 > s->halfwords - hw) {
            memset(d, 0, sizeof(*d));
            continue;
        }
        unsigned condition = it ? it >> 4 : d->condition;
        if (condition == 15 && d->name_id == CDISASM_ARM_NAME_BLX && d->operand_count == 1 && d->operand[0].type == CDISASM_OPERAND_IMMEDIATE) condition = 14;
        if (condition > 14) {
            memset(d, 0, sizeof(*d));
            continue;
        }
        s->condition[hw] = (unsigned char)condition;
        s->size_hw[hw] = (unsigned char)(size / 2);
        for (unsigned half = 0; half < size / 2; half++) s->start_of[hw + half] = hw;
        unsigned nextstate = it ? (it & 7 ? (it & 0xe0) | ((it << 1) & 0x1f) : 0) : 0;
        if (d->name_id == CDISASM_ARM_NAME_IT) {
            unsigned encoded = d->raw_instruction & 255;
            if (it || decode_mode != CDISASM_ARM_MODE_T32 || !(encoded & 15) || (encoded >> 4) >= 14) {
                memset(d, 0, sizeof(*d));
                continue;
            }
            nextstate = encoded;
        }
        if (d->name_id == CDISASM_ARM_NAME_B) {
            uint32_t target = (uint32_t)d->branch_target;
            if (target >= s->address && (uint64_t)target - s->address < s->halfwords * 2 && !((target - s->address) & 1)) {
                size_t next = (size_t)((target - s->address) / 2);
                s->leader[next] = 1;
                if (!queued[next]) {
                    queued[next] = 1;
                    state[next] = 0;
                    queue[tail++] = next;
                }
            }
        }
        /* A jump or return does not fall through; a call, a conditional
         * instruction and everything else does. */
        bool terminal = (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_RETURN)) != 0 && condition >= 14 && d->name_id != CDISASM_ARM_NAME_CBZ &&
                        d->name_id != CDISASM_ARM_NAME_CBNZ;
        size_t fall = hw + size / 2;
        if (!terminal && fall < s->halfwords && !queued[fall]) {
            queued[fall] = 1;
            state[fall] = (unsigned char)nextstate;
            queue[tail++] = fall;
        }
    }
    free(queue);
    free(state);
    free(queued);
}

static bool a32_init(a32_scan *s, const uint8_t *code, const uint8_t *valid, size_t size, uint32_t address, unsigned mode, const uint64_t *call_returns,
                     size_t call_return_count, const char **error)
{
    memset(s, 0, sizeof(*s));
    if (!code || !size || (size & 1) || size > 16u * 1024u * 1024u || (mode != XXDECOMPILER_ARM_32 && mode != XXDECOMPILER_ARM_THUMB) ||
        (mode == XXDECOMPILER_ARM_32 && (size & 3))) {
        *error = "invalid a32 call scan input";
        return false;
    }
    s->code = code;
    s->valid = valid;
    s->code_size = size;
    s->halfwords = size / 2;
    s->address = address;
    s->mode = mode;
    s->call_returns = call_returns;
    s->call_return_count = call_return_count;
    s->instructions = calloc(s->halfwords, sizeof(*s->instructions));
    s->condition = calloc(s->halfwords, 1);
    s->size_hw = calloc(s->halfwords, 1);
    s->leader = calloc(s->halfwords, 1);
    s->start_of = malloc(s->halfwords * sizeof(*s->start_of));
    if (!s->instructions || !s->condition || !s->size_hw || !s->leader || !s->start_of) {
        free(s->instructions);
        free(s->condition);
        free(s->size_hw);
        free(s->leader);
        free(s->start_of);
        *error = "a32 call scan allocation failed";
        return false;
    }
    a32_decode_all(s);
    return true;
}
static void a32_free(a32_scan *s)
{
    free(s->instructions);
    free(s->condition);
    free(s->size_hw);
    free(s->leader);
    free(s->start_of);
}

/* An unconditional B out of the supplied code is a tail call, lifted as a call
 * whose result is the caller's own. */
static bool a32_tail_branch(const a32_scan *s, const cdisasm_arm_instruction *d, size_t hw)
{
    return d->name_id == CDISASM_ARM_NAME_B && s->condition[hw] >= 14 && (d->branch_target < s->address || d->branch_target - s->address >= s->halfwords * 2);
}
/* A direct call or tail-call site, with its target. */
static bool a32_site(const a32_scan *s, const cdisasm_arm_instruction *d, size_t hw, uint64_t *target)
{
    if ((d->name_id == CDISASM_ARM_NAME_BL || d->name_id == CDISASM_ARM_NAME_BLX) && d->operand_count == 1 && d->operand[0].type == CDISASM_OPERAND_IMMEDIATE) {
        *target = d->branch_target;
        return true;
    }
    if (d->name_id == CDISASM_ARM_NAME_B && s->condition[hw] >= 14 && (a32_call_return(s, d->address) || a32_tail_branch(s, d, hw))) {
        *target = d->branch_target;
        return true;
    }
    return false;
}

/* One site's contribution. Returns false (and sets error) when the site has a
 * conditional write to an argument register: the register is only maybe
 * prepared, so the prefix is not decidable and the whole inference refuses
 * rather than printing arguments that a predicate may not have set. */
static bool a32_analyze_site(const a32_scan *s, size_t site_hw, unsigned caller_return_bits, xdc_a32_call_prototype *out, const char **error)
{
    /* decided[reg]: the closest-to-call write to Rreg has been seen, so
     * earlier writes to it no longer matter. The defining write is the first
     * one met walking backward; only it decides whether Rreg is prepared. */
    unsigned char prepared[4] = {0}, decided[4] = {0};
    /* Backward over the fallthrough segment: the instruction ending exactly at
     * each point, stopping at a leader or a control instruction. */
    size_t cur = site_hw;
    for (;;) {
        if (cur == 0 || s->leader[cur]) break;
        size_t p = s->start_of[cur - 1];
        if (p == SIZE_MAX) break;
        const cdisasm_arm_instruction *d = a32_at(s, p);
        if (!d || p + s->size_hw[p] != cur || a32_control(d)) break;
        for (unsigned k = 0; k < d->operand_count; k++) {
            const cdisasm_arm_operand *o = d->operand + k;
            int reg;
            if (o->type != CDISASM_OPERAND_REGISTER || !(o->access & CDISASM_OPERAND_ACCESS_WRITE) || (reg = a32_argument(o->reg)) < 0 || decided[reg]) continue;
            decided[reg] = 1;
            /* The defining write is conditional: the register is only maybe
             * prepared, so the prefix is not decidable. */
            if (s->condition[p] < 14) {
                *error = "conditional argument register write at a call site";
                return false;
            }
            prepared[reg] = 1;
        }
        cur = p;
    }
    unsigned count = 0;
    for (unsigned i = 0; i < 4; i++)
        if (prepared[i]) count = i + 1;
    if (count > out->integer_count) out->integer_count = count;

    /* Result: a call that then returns hands it back; otherwise the first R0
     * read, before a write, in the following segment. */
    unsigned result = 0;
    bool handed = false;
    const cdisasm_arm_instruction *sited = a32_at(s, site_hw);
    if (a32_call_return(s, sited->address) || a32_tail_branch(s, sited, site_hw)) {
        result = caller_return_bits;
        handed = true;
    } else {
        size_t next = site_hw + s->size_hw[site_hw];
        while (next < s->halfwords) {
            const cdisasm_arm_instruction *d = a32_at(s, next);
            if (!d || s->leader[next]) break;
            bool read = false, written = false;
            for (unsigned k = 0; k < d->operand_count; k++) {
                const cdisasm_arm_operand *o = d->operand + k;
                if (o->type == CDISASM_OPERAND_REGISTER && o->reg == CDISASM_ARM_REG_R0) {
                    if (o->access & CDISASM_OPERAND_ACCESS_READ) read = true;
                    if (o->access & CDISASM_OPERAND_ACCESS_WRITE) written = true;
                } else if (o->type == CDISASM_OPERAND_MEMORY && (o->base_reg == CDISASM_ARM_REG_R0 || o->index_reg == CDISASM_ARM_REG_R0)) read = true;
            }
            if (read) {
                result = 32;
                break;
            }
            if (d->name_id == CDISASM_ARM_NAME_B && s->condition[next] >= 14 && a32_call_return(s, d->address)) {
                result = caller_return_bits;
                handed = true;
                break;
            }
            if (written || a32_control(d)) break;
            next += s->size_hw[next];
        }
    }
    if (result > out->return_bits) out->return_bits = result;
    out->caller_result = (out->sites == 0 || out->caller_result) && handed;
    out->sites++;
    return true;
}

bool xdc_a32_direct_call_targets(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint32_t address, unsigned mode, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!count || (capacity && !targets)) {
        *error = "invalid a32 call target output";
        return false;
    }
    *count = 0;
    a32_scan s;
    if (!a32_init(&s, code, code_valid, code_size, address, mode, call_returns, call_return_count, error)) return false;
    bool ok = true;
    for (size_t hw = 0; hw < s.halfwords; hw++) {
        const cdisasm_arm_instruction *d = a32_at(&s, hw);
        uint64_t callee;
        bool seen = false;
        if (!d || !a32_site(&s, d, hw, &callee)) continue;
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
    a32_free(&s);
    if (!ok) *count = 0;
    return ok;
}
bool xdc_a32_infer_call_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint32_t address, unsigned mode, const uint64_t *call_returns,
                                  size_t call_return_count, uint64_t target, unsigned caller_return_bits, xdc_a32_call_prototype *out, const char **error)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!out) {
        *error = "missing a32 call prototype output";
        return false;
    }
    memset(out, 0, sizeof(*out));
    a32_scan s;
    if (!a32_init(&s, code, code_valid, code_size, address, mode, call_returns, call_return_count, error)) return false;
    bool ok = true;
    for (size_t hw = 0; ok && hw < s.halfwords; hw++) {
        const cdisasm_arm_instruction *d = a32_at(&s, hw);
        uint64_t callee;
        if (!d || !a32_site(&s, d, hw, &callee) || callee != target) continue;
        ok = a32_analyze_site(&s, hw, caller_return_bits, out, error);
    }
    a32_free(&s);
    if (!ok) memset(out, 0, sizeof(*out));
    return ok;
}
