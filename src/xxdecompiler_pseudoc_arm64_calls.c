/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_arm64_calls.h"
#include "xxdecompiler_pseudoc_arm64_flow.h"
#include <stdlib.h>
#include <string.h>

typedef struct a64_scan {
    const uint8_t *code, *valid;
    size_t words;
    uint64_t address;
    cdisasm_arm_instruction *instructions; /* Per word; opcode_size 0 when absent. */
    unsigned char *leader;                 /* A branch other than fallthrough enters here. */
    const uint64_t *call_returns;
    size_t call_return_count;
} a64_scan;
static bool a64_call_return(const a64_scan *s, uint64_t address)
{
    for (size_t i = 0; i < s->call_return_count; i++)
        if (s->call_returns[i] == address) return true;
    return false;
}
static const cdisasm_arm_instruction *a64_at(const a64_scan *s, size_t word)
{
    return word < s->words && s->instructions[word].opcode_size ? s->instructions + word : NULL;
}
static bool a64_conditional(const cdisasm_arm_instruction *d)
{
    return (d->name_id == CDISASM_ARM_NAME_B && d->condition < CDISASM_ARM_CONDITION_AL) || d->name_id == CDISASM_ARM_NAME_CBZ || d->name_id == CDISASM_ARM_NAME_CBNZ ||
           d->name_id == CDISASM_ARM_NAME_TBZ || d->name_id == CDISASM_ARM_NAME_TBNZ;
}
/* Ends a straight-line segment (branches, calls and returns). */
static bool a64_control(const cdisasm_arm_instruction *d)
{
    return d->name_id == CDISASM_ARM_NAME_B || d->name_id == CDISASM_ARM_NAME_BL || xdc_a64_jump_name(d->name_id) || xdc_a64_return_name(d->name_id) || a64_conditional(d);
}
static bool a64_decode_all(a64_scan *s, const char **error)
{
    size_t *queue = malloc(s->words * sizeof(*queue)), head = 0, tail = 0;
    unsigned char *queued = calloc(s->words, 1);
    if (!queue || !queued) {
        free(queue);
        free(queued);
        *error = "a64 call scan allocation failed";
        return false;
    }
    queue[tail++] = 0;
    queued[0] = 1;
    while (head < tail) {
        size_t word = queue[head++];
        cdisasm_arm_instruction *d = s->instructions + word;
        bool mapped = true;
        if (s->valid)
            for (unsigned b = 0; b < 4; b++)
                if (!s->valid[word * 4 + b]) mapped = false;
        if (!mapped || cdisasm_arm_decode(CDISASM_ARM_CPU_ANY, CDISASM_ARM_MODE_A64, s->code + word * 4, 4, s->address + word * 4, NULL, d) != 4 || d->last_error_id) {
            memset(d, 0, sizeof(*d));
            continue;
        }
        bool returns = a64_call_return(s, d->address);
        bool falls = !returns && !xdc_a64_return_name(d->name_id) && !xdc_a64_jump_name(d->name_id) && !(d->name_id == CDISASM_ARM_NAME_B && !a64_conditional(d));
        if (!returns && (d->name_id == CDISASM_ARM_NAME_B || a64_conditional(d)) && d->branch_target >= s->address && d->branch_target - s->address < s->words * 4 &&
            !((d->branch_target - s->address) & 3)) {
            size_t next = (size_t)((d->branch_target - s->address) / 4);
            s->leader[next] = 1;
            if (!queued[next]) {
                queued[next] = 1;
                queue[tail++] = next;
            }
        }
        if (falls && word + 1 < s->words && !queued[word + 1]) {
            queued[word + 1] = 1;
            queue[tail++] = word + 1;
        }
    }
    free(queue);
    free(queued);
    return true;
}
/* X0..X7 index and width of a register operand, or -1. */
static int a64_argument(cdisasm_arm_reg_id reg, unsigned *bits)
{
    if (reg >= CDISASM_ARM_REG_X0 && reg <= CDISASM_ARM_REG_X7) {
        *bits = 64;
        return (int)(reg - CDISASM_ARM_REG_X0);
    }
    if (reg >= CDISASM_ARM_REG_W0 && reg <= CDISASM_ARM_REG_W7) {
        *bits = 32;
        return (int)(reg - CDISASM_ARM_REG_W0);
    }
    return -1;
}
static bool a64_init(a64_scan *s, const uint8_t *code, const uint8_t *valid, size_t size, uint64_t address, const uint64_t *call_returns, size_t call_return_count,
                     const char **error)
{
    memset(s, 0, sizeof(*s));
    if (!code || !size || size % 4 || size > 16u * 1024u * 1024u) {
        *error = "invalid a64 call scan input";
        return false;
    }
    s->code = code;
    s->valid = valid;
    s->words = size / 4;
    s->address = address;
    s->call_returns = call_returns;
    s->call_return_count = call_return_count;
    s->instructions = calloc(s->words, sizeof(*s->instructions));
    s->leader = calloc(s->words, 1);
    if (!s->instructions || !s->leader) {
        *error = "a64 call scan allocation failed";
        return false;
    }
    return a64_decode_all(s, error);
}
static void a64_free(a64_scan *s)
{
    free(s->instructions);
    free(s->leader);
}
/* An unconditional branch out of the supplied code: the lowering lifts it as
 * a tail call, so its target is a callee and its result is the caller's own. */
static bool a64_tail_branch(const a64_scan *s, const cdisasm_arm_instruction *d)
{
    return d->name_id == CDISASM_ARM_NAME_B && !a64_conditional(d) && (d->branch_target < s->address || d->branch_target - s->address >= s->words * 4);
}
static bool a64_site(const a64_scan *s, const cdisasm_arm_instruction *d, uint64_t *target)
{
    if (d->name_id == CDISASM_ARM_NAME_BL) {
        *target = d->branch_target;
        return true;
    }
    if (d->name_id == CDISASM_ARM_NAME_B && !a64_conditional(d)) {
        /* An unconditional branch out of the supplied code is a tail call, and
         * the lowering lifts it as one whether or not an override says so, so
         * this has to see it as a call site too -- otherwise the lowering asks
         * for a prototype that was never inferred. */
        if (a64_call_return(s, d->address) || a64_tail_branch(s, d)) {
            *target = d->branch_target;
            return true;
        }
    }
    return false;
}
bool xdc_a64_direct_call_targets(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *targets, size_t capacity, size_t *count, const char **error)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!count || (capacity && !targets)) {
        *error = "invalid a64 call target output";
        return false;
    }
    *count = 0;
    a64_scan s;
    bool ok = a64_init(&s, code, code_valid, code_size, address, call_returns, call_return_count, error);
    for (size_t w = 0; ok && w < s.words; w++) {
        const cdisasm_arm_instruction *d = a64_at(&s, w);
        uint64_t callee;
        bool seen = false;
        if (!d || !a64_site(&s, d, &callee)) continue;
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
    a64_free(&s);
    if (!ok) *count = 0;
    return ok;
}
/* One call site's contribution to a prototype: the arguments its own
 * straight-line segment prepares and the result it reads back. Shared by the
 * direct form, which merges every site of one target, and the indirect form,
 * where a site is all there is to read. */
static void a64_analyze_site(const a64_scan *s, size_t w, unsigned caller_return_bits, unsigned argument_limit, xdc_a64_call_prototype *out)
{
    {
        const cdisasm_arm_instruction *d = a64_at(s, w);
        /* Arguments: the closest write of each X0..X7 in this segment. */
        unsigned bits[8] = {0};
        for (size_t back = w; back-- > 0;) {
            const cdisasm_arm_instruction *p = a64_at(s, back);
            if (!p || a64_control(p) || s->leader[back + 1]) break;
            for (unsigned k = 0; k < p->operand_count; k++) {
                const cdisasm_arm_operand *o = p->operand + k;
                unsigned width;
                int reg;
                if (o->type != CDISASM_OPERAND_REGISTER || !(o->access & CDISASM_OPERAND_ACCESS_WRITE) || (reg = a64_argument(o->reg, &width)) < 0) continue;
                if (!bits[reg]) bits[reg] = width;
            }
        }
        /* The prefix stops at argument_limit: for an indirect call that is the
         * register holding the target, which cannot also carry an argument,
         * since the arguments occupy X0 upwards without a gap. */
        unsigned count = 0;
        for (unsigned i = 0; i < 8 && i < argument_limit; i++)
            if (bits[i]) count = i + 1;
        for (unsigned i = 0; i < count; i++) {
            unsigned b = bits[i] ? bits[i] : 64;
            if (b > out->integer_bits[i]) out->integer_bits[i] = b;
        }
        if (count > out->integer_count) out->integer_count = count;
        /* Result: a call that then returns hands it back; otherwise the first
         * X0/W0 read (before a write) in the following segment. */
        unsigned result = 0;
        bool handed = false, conditional = false;
        if (a64_call_return(s, d->address) || a64_tail_branch(s, d)) {
            result = caller_return_bits;
            handed = true;
        } else
            for (size_t next = w + 1; next < s->words; next++) {
                const cdisasm_arm_instruction *p = a64_at(s, next);
                if (!p || s->leader[next]) break;
                bool read = false, written = false;
                unsigned width = 0;
                for (unsigned k = 0; k < p->operand_count; k++) {
                    const cdisasm_arm_operand *o = p->operand + k;
                    unsigned b;
                    if (o->type == CDISASM_OPERAND_REGISTER && a64_argument(o->reg, &b) == 0) {
                        if (o->access & CDISASM_OPERAND_ACCESS_READ) {
                            read = true;
                            if (b > width) width = b;
                        }
                        if (o->access & CDISASM_OPERAND_ACCESS_WRITE) written = true;
                    } else if (o->type == CDISASM_OPERAND_MEMORY && (o->base_reg == CDISASM_ARM_REG_X0 || o->index_reg == CDISASM_ARM_REG_X0)) {
                        read = true;
                        width = 64;
                    }
                }
                if (read) {
                    if (!conditional) result = width;
                    break;
                }
                if (xdc_a64_return_name(p->name_id)) {
                    if (conditional) out->fallthrough_result = true;
                    else {
                        result = caller_return_bits;
                        handed = true;
                    }
                    break;
                }
                if (written) break;
                /* An independent conditional test may precede the epilogue.
                 * Keep a separate hint for an undeclared object's call,
                 * without assuming the taken edge hands back X0 too. */
                if (!conditional && a64_conditional(p)) conditional = true;
                else if (a64_control(p)) break;
            }
        if (result > out->return_bits) out->return_bits = result;
        out->caller_result = (out->sites == 0 || out->caller_result) && handed;
        out->sites++;
    }
}
bool xdc_a64_indirect_call_sites(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                 size_t call_return_count, uint64_t *sites, size_t capacity, size_t *count, const char **error)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!count) return false;
    *count = 0;
    a64_scan s;
    bool ok = a64_init(&s, code, code_valid, code_size, address, call_returns, call_return_count, error);
    for (size_t w = 0; ok && w < s.words; w++) {
        const cdisasm_arm_instruction *d = a64_at(&s, w);
        if (!d || !xdc_a64_call_name(d->name_id)) continue;
        if (*count >= capacity) {
            *error = "indirect call site count exceeds capacity";
            ok = false;
            break;
        }
        sites[(*count)++] = d->address;
    }
    a64_free(&s);
    if (!ok) *count = 0;
    return ok;
}
static unsigned a64_argument_limit(const cdisasm_arm_instruction *d)
{
    unsigned bits;
    int target = d->operand_count && d->operand[0].type == CDISASM_OPERAND_REGISTER ? a64_argument(d->operand[0].reg, &bits) : -1;
    return target >= 0 ? (unsigned)target : 8;
}
bool xdc_a64_infer_call_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint8_t *original,
                                  const uint64_t *call_returns, size_t call_return_count, uint64_t target, unsigned caller_return_bits,
                                  xdc_a64_call_prototype *out, const char **error)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!out) {
        *error = "missing a64 call prototype output";
        return false;
    }
    memset(out, 0, sizeof(*out));
    a64_scan s;
    bool ok = a64_init(&s, code, code_valid, code_size, address, call_returns, call_return_count, error);
    for (size_t w = 0; ok && w < s.words; w++) {
        const cdisasm_arm_instruction *d = a64_at(&s, w);
        uint64_t callee;
        if (!d || !a64_site(&s, d, &callee) || callee != target) continue;
        /* Resolving a GOT call changes the branch, but the code that loaded
         * its target still writes a register in the caller's segment. */
        unsigned limit = 8;
        if (original && memcmp(original + 4 * w, code + 4 * w, 4)) {
            cdisasm_arm_instruction branch;
            if (cdisasm_arm_decode(CDISASM_ARM_CPU_ANY, CDISASM_ARM_MODE_A64, original + 4 * w, 4, d->address, NULL, &branch) == 4 && !branch.last_error_id &&
                ((d->name_id == CDISASM_ARM_NAME_B && branch.name_id == CDISASM_ARM_NAME_BR) ||
                 (d->name_id == CDISASM_ARM_NAME_BL && branch.name_id == CDISASM_ARM_NAME_BLR)))
                limit = a64_argument_limit(&branch);
        }
        a64_analyze_site(&s, w, caller_return_bits, limit, out);
    }
    a64_free(&s);
    if (!ok) memset(out, 0, sizeof(*out));
    return ok;
}
bool xdc_a64_infer_site_prototype(const uint8_t *code, const uint8_t *code_valid, size_t code_size, uint64_t address, const uint64_t *call_returns,
                                  size_t call_return_count, uint64_t site, unsigned caller_return_bits, xdc_a64_call_prototype *out, const char **error)
{
    const char *ignored;
    if (!error) error = &ignored;
    *error = NULL;
    if (!out) {
        *error = "missing a64 call prototype output";
        return false;
    }
    memset(out, 0, sizeof(*out));
    a64_scan s;
    bool ok = a64_init(&s, code, code_valid, code_size, address, call_returns, call_return_count, error);
    for (size_t w = 0; ok && w < s.words; w++) {
        const cdisasm_arm_instruction *d = a64_at(&s, w);
        if (!d || !xdc_a64_call_name(d->name_id) || d->address != site) continue;
        a64_analyze_site(&s, w, caller_return_bits, a64_argument_limit(d), out);
    }
    a64_free(&s);
    if (!ok) memset(out, 0, sizeof(*out));
    return ok;
}
