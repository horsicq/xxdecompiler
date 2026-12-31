/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_signature.h"
#include "xxdecompiler_pseudoc_intrinsic.h"
#include <stdlib.h>
#include <string.h>

typedef struct signature_context {
    const xdc_ir_graph *g;
    const xdc_signature_contract *contract;
    xdc_signature *result;
    xdc_memory memory;
    uint64_t *seen, *hints, *explicit_seen;
    unsigned char *return_state, *void_kill;
    unsigned char *spilled; /* Answers of spilled_register() plus two; zero: not asked. */
    size_t view_work; /* Left for one walk of value_signedness or entry_garbage. */
    /* Set while the demand is an indirect call's target operand: a live-in
     * there is the called address (a presentation input), not a data value. */
    bool call_target_demand;
    bool registers_only;
    uint64_t incoming[16], type_hints[16], explicit_hints[16];
    bool arithmetic;
    unsigned arithmetic_use; /* Reached through ADD/SUB/MUL operands. */
    bool preservation_observed, explicit_hint;
    /* A return path leaves the result register as it arrived: that path has
     * no result, and it is not the nothing a void call leaves either. */
    bool declared_half, other_half; /* destroyed_bits met XDC_X64_DECLARED_HALF, or another undefined value. */
    bool untouched_result;
    bool entry_argument; /* The result register arrives with an argument. */
    unsigned narrow;     /* The bits of the result some path leaves no garbage above, 0 for all. */
    bool alone; /* Nothing but a result can be observed of the body: see result_alone. */
    size_t work;
} signature_context;
static bool fail(signature_context *p, xdc_ir_id value, const char *error)
{
    if (!p->result->error) {
        p->result->error = error;
        p->result->failed_value = value;
    }
    return false;
}
static xdc_ir_type integer(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static unsigned width_index(unsigned bits)
{
    return bits == 0 ? 0 : bits == 1 ? 1 : bits == 8 ? 2 : bits == 16 ? 3 : bits == 32 ? 4 : bits == 64 ? 5 : 6;
}
static unsigned type_key(xdc_ir_type type)
{
    unsigned index = width_index(type.bits);
    if (type.kind == XDC_IR_POINTER) {
        unsigned pointee = width_index(type.pointee_bits);
        if ((type.bits != 32 && type.bits != 64) || pointee > 5) return 0;
        return 11 + (type.bits == 64 ? 12 : 0) + pointee + (type.pointee_signed ? 6 : 0);
    }
    /* Keys 35/36: IEEE binary32/binary64 carried in a register. */
    if (type.kind == XDC_IR_FLOAT) return type.bits == 32 ? 35 : type.bits == 64 ? 36 : 0;
    return type.kind == XDC_IR_INTEGER && index > 0 && index < 6 ? index + (type.is_signed ? 5 : 0) : 0;
}
static xdc_ir_type key_type(unsigned key)
{
    static const unsigned widths[] = {0, 1, 8, 16, 32, 64};
    if (key == 35 || key == 36) {
        xdc_ir_type t = integer(key == 35 ? 32 : 64);
        t.kind = XDC_IR_FLOAT;
        t.is_signed = false;
        return t;
    }
    if (key <= 10) {
        xdc_ir_type t = integer(widths[(key - 1) % 5 + 1]);
        t.is_signed = key > 5;
        return t;
    }
    key -= 11;
    xdc_ir_type t = integer(key >= 12 ? 64 : 32);
    key %= 12;
    t.kind = XDC_IR_POINTER;
    t.pointee_bits = widths[key % 6];
    t.pointee_signed = key >= 6;
    return t;
}
static bool step(signature_context *p, xdc_ir_id value, unsigned depth)
{
    if (depth > 512 || !p->work) return fail(p, value, "signature demand proof limit exceeded");
    p->work--;
    return true;
}
static int incoming_register(const signature_context *p, xdc_ir_id value)
{
    for (size_t i = 0; i < p->g->variable_count; i++)
        if (p->g->initial[i] == value) return (int)i;
    return -1;
}
static bool need(signature_context *, xdc_ir_id, uint64_t, xdc_ir_type, unsigned);
static bool require_full(signature_context *p, xdc_ir_id value, xdc_ir_type hint, unsigned depth)
{
    return need(p, value, xdc_pc_width_mask(p->g->nodes[value].type.bits), hint, depth);
}
static bool need(signature_context *p, xdc_ir_id value, uint64_t mask, xdc_ir_type hint, unsigned depth)
{
    if (!step(p, value, depth)) return false;
    value = xdc_ir_resolve(p->g, value);
    if (value >= p->g->node_count) return fail(p, value, "invalid signature value");
    const xdc_ir_node *n = p->g->nodes + value;
    mask &= xdc_pc_width_mask(n->type.bits);
    mask &= ~n->facts.known;
    if (!mask) return true;
    unsigned key = type_key(hint);
    uint64_t hint_bit = UINT64_C(1) << key;
    uint64_t *seen_hints = p->explicit_hint ? p->explicit_seen : p->hints;
    if (!(mask & ~p->seen[value]) && (seen_hints[value] & hint_bit)) return true;
    p->seen[value] |= mask;
    seen_hints[value] |= hint_bit;
    const xdc_ir_id *a = n->inputs;
    unsigned in_bits = n->input_count ? p->g->nodes[a[0]].type.bits : 0;
    xdc_ir_type none = integer(0);
    switch (n->op) {
        case XDC_IR_UNDEFINED: {
            int reg = incoming_register(p, value);
            for (size_t i = 0; reg >= 0 && i < p->contract->argument_count; i++)
                if (p->contract->argument_registers[i] == (unsigned)reg) {
                    p->incoming[i] |= mask;
                    if (p->arithmetic) p->arithmetic_use |= 1u << i;
                    if (p->explicit_hint) p->explicit_hints[i] |= key ? hint_bit : 0;
                    else p->type_hints[i] |= key ? hint_bit : 0;
                    return true;
                }
            if (reg >= 0 && p->contract->display_inputs && p->call_target_demand && !depth) return true;
            p->result->failed_register = reg >= 0 ? (unsigned)reg : UINT32_MAX;
            p->result->required_bits = mask;
            return fail(p, value, reg >= 0 ? "non-argument register live-in" : "read of a destroyed or undefined register value");
        }
        case XDC_IR_CONSTANT:
        case XDC_IR_STACK_ADDRESS:
        case XDC_IR_RETURN_ADDRESS:
        case XDC_IR_SEGMENT_BASE: return true;
        case XDC_IR_PARAMETER: return fail(p, value, "signature probe already has parameter bindings");
        case XDC_IR_PHI: {
            const xdc_ir_block *b = p->g->blocks + n->block;
            for (size_t i = 0; i < n->input_count; i++) {
                if (!(n->block == 0 && i == 0) && !p->g->blocks[b->predecessors[i - (n->block == 0)]].reachable) continue;
                if (!need(p, a[i], mask, hint, depth + 1)) return false;
            }
            return true;
        }
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
        case XDC_IR_BITCAST: return need(p, a[0], mask & xdc_pc_width_mask(in_bits), hint, depth + 1);
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT: {
            if (n->op == XDC_IR_SEXT && (mask & ~xdc_pc_width_mask(in_bits))) mask |= UINT64_C(1) << (in_bits - 1);
            /* A type at the wide result does not require a wide input. The
             * extension describes an operand-width interpretation; it is weaker
             * evidence than a direct declared formal at that input width. */
            bool explicit_hint = p->explicit_hint;
            /* A 32-bit register write zero-extends: no signedness evidence. */
            if (n->op == XDC_IR_ZEXT && in_bits == 32 && n->type.bits == 64) hint = integer(0);
            else if (in_bits != n->type.bits) {
                hint = integer(in_bits);
                hint.is_signed = n->op == XDC_IR_SEXT;
                p->explicit_hint = false;
            }
            bool ok = need(p, a[0], mask & xdc_pc_width_mask(in_bits), hint, depth + 1);
            p->explicit_hint = explicit_hint;
            return ok;
        }
        case XDC_IR_UMULH:
        case XDC_IR_UREM128:
            for (size_t i = 0; i < n->input_count; i++)
                if (!require_full(p, a[i], n->type, depth + 1)) return false;
            return true;
        case XDC_IR_RBIT:
        case XDC_IR_CLZ: return require_full(p, a[0], n->type, depth + 1);
        case XDC_IR_EXTRACT: return need(p, a[0], mask << n->immediate, none, depth + 1);
        case XDC_IR_BYTE_JOIN:
            for (size_t i = 0; i < n->input_count; i++) {
                unsigned shift = (unsigned)((n->immediate >> (i * 3)) & 7) * 8;
                if (!need(p, a[i], ((mask >> (i * 8)) & 255) << shift, none, depth + 1)) return false;
            }
            return true;
        case XDC_IR_INSERT: {
            uint64_t field = xdc_pc_width_mask(p->g->nodes[a[1]].type.bits) << n->immediate;
            return need(p, a[0], mask & ~field, none, depth + 1) && need(p, a[1], (mask & field) >> n->immediate, hint, depth + 1);
        }
        case XDC_IR_SELECT:
            if (!require_full(p, a[0], none, depth + 1)) return false;
            if (xdc_pc_bits_constant(p->g->nodes[a[0]].facts)) return need(p, a[p->g->nodes[a[0]].facts.value ? 1 : 2], mask, hint, depth + 1);
            return need(p, a[1], mask, hint, depth + 1) && need(p, a[2], mask, hint, depth + 1);
        case XDC_IR_AND:
        case XDC_IR_OR:
        case XDC_IR_XOR: {
            uint64_t left = mask, right = mask;
            if (n->op != XDC_IR_XOR) {
                xdc_pc_bitvector x = p->g->nodes[a[0]].facts, y = p->g->nodes[a[1]].facts;
                left &= ~(y.known & (n->op == XDC_IR_AND ? ~y.value : y.value));
                right &= ~(x.known & (n->op == XDC_IR_AND ? ~x.value : x.value));
            }
            return need(p, a[0], left, none, depth + 1) && need(p, a[1], right, none, depth + 1);
        }
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL: {
            uint64_t low = mask;
            low |= low >> 1;
            low |= low >> 2;
            low |= low >> 4;
            low |= low >> 8;
            low |= low >> 16;
            low |= low >> 32;
            xdc_ir_type left = none, right = none;
            if (hint.kind == XDC_IR_POINTER && n->op != XDC_IR_MUL) { /* A scaled index is no pointer. */
                if (xdc_pc_bits_constant(p->g->nodes[a[1]].facts)) left = hint;
                else if (n->op == XDC_IR_ADD && xdc_pc_bits_constant(p->g->nodes[a[0]].facts)) right = hint;
            } else if (n->type.kind == XDC_IR_INTEGER) {
                /* Ghidra's integer arithmetic prefers a signed view of its
                 * operands: a formal with no other type evidence is signed. */
                bool arithmetic = p->arithmetic;
                p->arithmetic = true;
                bool ok = need(p, a[0], low, left, depth + 1) && need(p, a[1], low, right, depth + 1);
                p->arithmetic = arithmetic;
                return ok;
            }
            return need(p, a[0], low, left, depth + 1) && need(p, a[1], low, right, depth + 1);
        }
        case XDC_IR_SHL:
        case XDC_IR_LSHR:
        case XDC_IR_ASHR: {
            xdc_pc_bitvector shift = p->g->nodes[a[1]].facts;
            /* A shift right by width-1 extracts the sign bit: a signed operand. */
            if (n->op != XDC_IR_SHL && xdc_pc_bits_constant(shift) && shift.value + 1 == n->type.bits && n->type.bits >= 8) {
                xdc_ir_type sign = integer(n->type.bits);
                sign.is_signed = true;
                return need(p, a[0], UINT64_C(1) << (n->type.bits - 1), sign, depth + 1);
            }
            if (xdc_pc_bits_constant(shift) && shift.value < n->type.bits) {
                unsigned amount = (unsigned)shift.value;
                if (n->op == XDC_IR_SHL) mask >>= amount;
                else {
                    bool sign = n->op == XDC_IR_ASHR && amount && (mask & ~xdc_pc_width_mask(n->type.bits - amount));
                    mask <<= amount;
                    if (sign) mask |= UINT64_C(1) << (n->type.bits - 1);
                }
                return need(p, a[0], mask, none, depth + 1);
            }
            return require_full(p, a[0], none, depth + 1) && require_full(p, a[1], none, depth + 1);
        }
        case XDC_IR_POPCOUNT: return require_full(p, a[0], none, depth + 1);
        case XDC_IR_EQ:
        case XDC_IR_NE:
        case XDC_IR_ULT:
        case XDC_IR_ULE:
        case XDC_IR_SLT:
        case XDC_IR_SLE:
        case XDC_IR_SDIV:
        case XDC_IR_UDIV:
        case XDC_IR_ADD_CARRY:
        case XDC_IR_ADD_OVERFLOW:
        case XDC_IR_SUB_BORROW:
        case XDC_IR_SUB_OVERFLOW: return require_full(p, a[0], none, depth + 1) && require_full(p, a[1], none, depth + 1);
        case XDC_IR_LOAD: {
            if (p->registers_only) return true;
            xdc_memory_proof proof;
            if (!xdc_memory_load(&p->memory, value, &proof)) return fail(p, value, p->memory.error);
            if (proof.forwarded_value != XDC_IR_NONE) return need(p, proof.forwarded_value, mask << proof.forwarded_bit_offset, hint, depth + 1);
            for (unsigned i = 0; i < n->type.bits / 8; i++)
                if (proof.bytes[i].source != XDC_IR_NONE &&
                    !need(p, proof.bytes[i].source, ((mask >> (i * 8)) & 255) << (proof.bytes[i].byte_offset * 8), none, depth + 1))
                    return false;
            return true; /* Its address is an independent observable root. */
        }
        case XDC_IR_FP_I_TO_F:
        case XDC_IR_FP_U_TO_F:
        case XDC_IR_FP_F_TO_F:
        case XDC_IR_FP_SIN:
        case XDC_IR_FP_COS:
        case XDC_IR_FP_TAN:
        case XDC_IR_FP_SQRT:
        case XDC_IR_FP_FLOOR:
        case XDC_IR_FP_F_TO_I: return require_full(p, a[1], p->g->nodes[a[1]].type, depth + 1);
        case XDC_IR_FP_MUL:
        case XDC_IR_FP_ADD:
        case XDC_IR_FP_SUB:
        case XDC_IR_FP_DIV:
        case XDC_IR_FP_ATAN2:
        case XDC_IR_FP_COMPARE: return require_full(p, a[1], none, depth + 1) && require_full(p, a[2], none, depth + 1);
        case XDC_IR_FP_FUSED:
            return require_full(p, a[1], none, depth + 1) && require_full(p, a[2], none, depth + 1) && require_full(p, n->inputs[3], none, depth + 1);
        case XDC_IR_CALL: return n->name && *n->name ? true : fail(p, value, "unknown callee signature");
        default: return fail(p, value, "unsupported signature demand operation");
    }
}
/* A reachable branch always needs its condition. Reuse the normal
 * bit demand rules, stopping at loads until frame recovery is done.
 * An incomplete walk (including allocation/limit failures) says nothing. */
bool xdc_signature_bad_branch(const xdc_ir_graph *g, const xdc_signature_contract *c, xdc_signature *result)
{
    *result = (xdc_signature){.failed_value = XDC_IR_NONE, .failed_register = UINT32_MAX};
    signature_context p = {.g = g, .contract = c, .result = result, .work = 1000000, .registers_only = true};
    p.seen = calloc(g->node_count, sizeof(*p.seen));
    p.hints = calloc(g->node_count, sizeof(*p.hints));
    bool ok = p.seen && p.hints;
    for (size_t i = 0; ok && i < g->block_count; i++) {
        const xdc_ir_block *b = g->blocks + i;
        if (b->reachable && b->terminator == XDC_IR_BRANCH) ok = require_full(&p, b->condition, integer(0), 0);
    }
    free(p.seen);
    free(p.hints);
    return !ok && result->required_bits != 0;
}
static bool merge_return(signature_context *p, xdc_ir_id value, xdc_ir_type incoming, xdc_ir_type *type, bool *have)
{
    if (!*have) {
        *type = incoming;
        *have = true;
        return true;
    }
    /* Paths leaving RAX with different representations only share scratch
     * contents; without a declaration there is no common result: void. */
    if (p->contract->keep_result && type->kind == XDC_IR_INTEGER && incoming.kind == XDC_IR_INTEGER && type->bits + incoming.bits == 96) {
        /* The body leaves a result on every path, and a 32-bit one is zero
         * above: the 64 bits hold either. */
        *type = integer(64);
        return true;
    }
    if (p->contract->keep_result && type->bits == incoming.bits && type->kind != incoming.kind && type->kind != XDC_IR_FLOAT && incoming.kind != XDC_IR_FLOAT) {
        /* An address on one path and a number on another, as an integer. */
        *type = integer(type->bits);
        return true;
    }
    if (p->contract->keep_result && p->narrow && type->bits && incoming.bits && type->kind == XDC_IR_INTEGER && incoming.kind != XDC_IR_FLOAT && (type->bits == p->narrow || incoming.bits == p->narrow)) {
        /* What one path leaves as it was is no result on any other. */
        *type = integer(type->bits < incoming.bits ? type->bits : incoming.bits);
        return true;
    }
    if (type->bits && incoming.bits && (type->bits != incoming.bits || type->kind != incoming.kind)) {
        /* Numbers and addresses of different widths still share a result: a
         * path that leaves 8 or 16 bits leaves nothing above them, so that
         * much is common; 32 bits beside 64 are extended to them. To call it
         * void would drop a result that returning it never harms. */
        if (type->kind != XDC_IR_FLOAT && incoming.kind != XDC_IR_FLOAT && type->kind != XDC_IR_MEMORY && incoming.kind != XDC_IR_MEMORY) {
            const unsigned low = type->bits < incoming.bits ? type->bits : incoming.bits, high = type->bits < incoming.bits ? incoming.bits : type->bits;
            const bool is_signed = type->bits == incoming.bits ? false : (type->bits < incoming.bits ? type->is_signed : incoming.is_signed);
            *type = integer(low < 32 ? low : high);
            type->is_signed = low < 32 && low != high && is_signed;
            return true;
        }
        *type = integer(0);
        return true;
    }
    /* A value on one path and the nothing a void call leaves on another is
     * no result either: the caller cannot rely on what only some paths leave
     * behind. An untouched register is not even that — it is undefined, and
     * a function whose result is undefined on a path has none to recover. */
    if (!type->bits != !incoming.bits) {
        if (p->untouched_result && !p->contract->argument_result && !p->contract->empty_return)
            return fail(p, value, "conflicting scalar return representations");
        *type = integer(0);
        return true;
    }
    if (type->bits != incoming.bits || type->kind != incoming.kind) return fail(p, value, "conflicting scalar return representations");
    if (type->kind == XDC_IR_POINTER && (type->pointee_bits != incoming.pointee_bits || type->pointee_signed != incoming.pointee_signed))
        return fail(p, value, "conflicting scalar return representations");
    type->is_signed = type->is_signed && incoming.is_signed;
    return true;
}
/* Signedness a value's computation carries: 1 signed, 0 unsigned, -1 neutral
 * (constants). Arithmetic of signed operands stays signed (C int + int). */
static int value_signedness(signature_context *p, xdc_ir_id value, unsigned depth)
{
    value = xdc_ir_resolve(p->g, value);
    if (!depth) p->view_work = 100000; /* Paths that join again multiply. */
    if (value >= p->g->node_count || depth > 64 || !p->view_work) return 0;
    p->view_work--;
    const xdc_ir_node *n = p->g->nodes + value;
    switch (n->op) {
        case XDC_IR_CONSTANT:
        case XDC_IR_UNDEFINED: return -1; /* No view of its own. */
        case XDC_IR_SEXT: return 1;
        case XDC_IR_ASHR: return (p->contract->partial_temporaries && (n->type.bits == 8 || n->type.bits == 16)) || n->type.is_signed;
        case XDC_IR_ZEXT:
            /* A 32-bit register write zero-extends: the value keeps its view. */
            if (n->type.bits == 64 && p->g->nodes[n->inputs[0]].type.bits == 32) return value_signedness(p, n->inputs[0], depth + 1);
            return 0;
        case XDC_IR_COPY:
        case XDC_IR_TRUNC: return value_signedness(p, n->inputs[0], depth + 1);
        case XDC_IR_EXTRACT: return n->immediate ? 0 : value_signedness(p, n->inputs[0], depth + 1); /* Low bits keep the view. */
        case XDC_IR_INSERT: return n->input_count == 2 && !n->immediate ? value_signedness(p, n->inputs[1], depth + 1) : 0;
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL:
        case XDC_IR_PHI: {
            int result = -1;
            size_t first = 0;
            for (size_t i = first; i < n->input_count; i++) {
                if (n->op == XDC_IR_PHI && xdc_ir_resolve(p->g, n->inputs[i]) == value) continue;
                int child = value_signedness(p, n->inputs[i], depth + 1);
                if (child < 0) continue;
                if (!child) return 0;
                result = 1;
            }
            return result;
        }
        default: return n->type.kind == XDC_IR_INTEGER && n->type.is_signed ? 1 : 0;
    }
}
/* Bits that depend on what the result register held at entry, which no
 * argument put there, or on what a call without a result left in it: garbage
 * a caller must not read. */
/* Whether two conditions are each other's opposite: 1, the same: 2. */
static unsigned conditions_related(const xdc_ir_graph *g, xdc_ir_id a, xdc_ir_id b)
{
    unsigned turned = 0;
    a = xdc_ir_resolve(g, a), b = xdc_ir_resolve(g, b);
    for (unsigned side = 0; side < 2; side++)
        for (unsigned steps = 0; steps < 8; steps++) {
            const xdc_ir_node *n = g->nodes + (side ? b : a);
            if (n->op != XDC_IR_XOR || n->type.bits != 1) break;
            const xdc_ir_id left = xdc_ir_resolve(g, n->inputs[0]), right = xdc_ir_resolve(g, n->inputs[1]);
            const bool on_right = g->nodes[right].op == XDC_IR_CONSTANT;
            if (!on_right && g->nodes[left].op != XDC_IR_CONSTANT) break;
            turned ^= g->nodes[on_right ? right : left].immediate & 1;
            *(side ? &b : &a) = on_right ? left : right;
        }
    if (a == b) return turned ? 1 : 2;
    const xdc_ir_node *x = g->nodes + a, *y = g->nodes + b;
    if ((x->op != XDC_IR_EQ && x->op != XDC_IR_NE) || (y->op != XDC_IR_EQ && y->op != XDC_IR_NE)) return 0;
    if (xdc_ir_resolve(g, x->inputs[0]) != xdc_ir_resolve(g, y->inputs[0]) || xdc_ir_resolve(g, x->inputs[1]) != xdc_ir_resolve(g, y->inputs[1])) return 0;
    return (x->op != y->op) != (turned != 0) ? 1 : 2;
}
static uint64_t entry_garbage(signature_context *p, xdc_ir_id value, unsigned depth)
{
    value = xdc_ir_resolve(p->g, value);
    if (value >= p->g->node_count) return UINT64_MAX;
    if (!depth) p->view_work = 100000;
    const xdc_ir_node *n = p->g->nodes + value;
    const uint64_t mask = xdc_pc_width_mask(n->type.bits);
    if (value == p->g->initial[p->contract->return_register]) return p->entry_argument ? 0 : mask;
    if (n->op == XDC_IR_UNDEFINED && (p->void_kill[value] || n->immediate == XDC_X64_NO_RESULT)) return mask;
    if (depth > 24 || !p->view_work) return 0; /* The ordinary proof decides. */
    p->view_work--;
    const xdc_ir_id *a = n->inputs;
    switch (n->op) {
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT: return entry_garbage(p, a[0], depth + 1) & mask;
        case XDC_IR_INSERT: {
            const uint64_t inside = xdc_pc_width_mask(p->g->nodes[a[1]].type.bits) << n->immediate;
            /* A full-width move or LEA after a low-byte or low-word
             * load also carries the temporary's old high bits to EAX.
             * Only narrow the return. Reads by other instructions still
             * have to satisfy the ordinary bit demand proof. */
            uint64_t before = entry_garbage(p, a[0], depth + 1);
            if (!n->immediate && p->contract->partial_temporaries && (inside == 0xff || inside == 0xffff)) {
                const int reg = incoming_register(p, xdc_ir_resolve(p->g, a[0]));
                if (reg >= 0 && reg < 64 && (p->contract->partial_temporaries >> reg & 1)) before = mask;
            }
            return ((before & ~inside) | (entry_garbage(p, a[1], depth + 1) << n->immediate)) & mask;
        }
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL: {
            const uint64_t either = entry_garbage(p, a[0], depth + 1) | entry_garbage(p, a[1], depth + 1);
            return either ? mask & ~((either & (0 - either)) - 1) : 0; /* A carry only goes up. */
        }
        case XDC_IR_AND:
        case XDC_IR_OR: {
            /* AND with a zero bit and OR with a one bit do not depend on the other side. */
            uint64_t either = entry_garbage(p, a[0], depth + 1) | entry_garbage(p, a[1], depth + 1);
            for (unsigned i = 0; i < 2; i++) {
                const xdc_ir_node *c = p->g->nodes + xdc_ir_resolve(p->g, a[i]);
                if (c->op == XDC_IR_CONSTANT) either &= n->op == XDC_IR_AND ? c->immediate : ~c->immediate;
            }
            return either & mask;
        }
        case XDC_IR_XOR: return (entry_garbage(p, a[0], depth + 1) | entry_garbage(p, a[1], depth + 1)) & mask;
        case XDC_IR_PHI:
        case XDC_IR_SELECT: {
            uint64_t bits = 0;
            for (size_t i = n->op == XDC_IR_SELECT; i < n->input_count; i++)
                if (xdc_ir_resolve(p->g, a[i]) != value) {
                    /* Two moves on opposite conditions: one of them happens. */
                    xdc_ir_id arm = xdc_ir_resolve(p->g, a[i]);
                    for (unsigned steps = 0; n->op == XDC_IR_SELECT && steps < 8 && p->g->nodes[arm].op == XDC_IR_SELECT; steps++) {
                        const unsigned related = conditions_related(p->g, a[0], p->g->nodes[arm].inputs[0]);
                        if (!related) break;
                        arm = xdc_ir_resolve(p->g, p->g->nodes[arm].inputs[(related == 2) == (i == 1) ? 1 : 2]);
                    }
                    bits |= entry_garbage(p, arm, depth + 1);
                }
            return bits & mask;
        }
        default: return 0;
    }
}
/* Bits that come from a register a call destroyed, seen through moves and
 * joins alone; 0 where the search is given up. */
static uint64_t destroyed_bits(signature_context *p, xdc_ir_id value, unsigned depth)
{
    value = xdc_ir_resolve(p->g, value);
    if (!depth) p->view_work = 100000;
    if (value >= p->g->node_count || depth > 24 || !p->view_work) return 0;
    p->view_work--;
    const xdc_ir_node *n = p->g->nodes + value;
    const uint64_t mask = xdc_pc_width_mask(n->type.bits);
    const xdc_ir_id *a = n->inputs;
    uint64_t bits = 0;
    switch (n->op) {
        case XDC_IR_UNDEFINED:
            if (n->immediate == XDC_X64_DECLARED_HALF) p->declared_half = true;
            else if (mask && incoming_register(p, value) < 0) p->other_half = true;
            return incoming_register(p, value) < 0 ? mask : 0;
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT: return destroyed_bits(p, a[0], depth + 1) & mask;
        case XDC_IR_INSERT: {
            const uint64_t inside = xdc_pc_width_mask(p->g->nodes[a[1]].type.bits) << n->immediate;
            return ((destroyed_bits(p, a[0], depth + 1) & ~inside) | (destroyed_bits(p, a[1], depth + 1) << n->immediate)) & mask;
        }
        case XDC_IR_PHI:
        case XDC_IR_SELECT:
            for (size_t i = n->op == XDC_IR_SELECT; i < n->input_count; i++)
                if (xdc_ir_resolve(p->g, a[i]) != value) bits |= destroyed_bits(p, a[i], depth + 1);
            return bits & mask;
        default: return 0;
    }
}
/* Whether anything takes more than 32 bits of a value: not what only hands it on. */
static bool read_whole(const xdc_ir_graph *g, xdc_ir_id value)
{
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op == XDC_IR_PHI || n->op == XDC_IR_COPY || n->op == XDC_IR_SELECT || n->op == XDC_IR_UNDEFINED || (n->op == XDC_IR_TRUNC && n->type.bits <= 32)) continue;
        for (size_t k = 0; k < n->input_count; k++)
            if (n->inputs[k] < g->node_count && xdc_ir_resolve(g, n->inputs[k]) == value) return true;
    }
    return false;
}
/* Bits that may be set by something else than a destroyed register: those a
 * result that is taken for a narrower one would lose. */
static uint64_t stated_bits(signature_context *p, xdc_ir_id value, unsigned depth)
{
    value = xdc_ir_resolve(p->g, value);
    if (!depth) p->view_work = 100000;
    if (value >= p->g->node_count) return UINT64_MAX;
    const xdc_ir_node *n = p->g->nodes + value;
    const uint64_t mask = xdc_pc_width_mask(n->type.bits);
    const xdc_ir_id *a = n->inputs;
    if (depth > 24 || !p->view_work) return mask;
    p->view_work--;
    uint64_t bits = 0;
    switch (n->op) {
        /* An argument handed back in the register it came in is as wide as the body reads it. */
        case XDC_IR_UNDEFINED: return incoming_register(p, value) < 0 || (value == p->g->initial[p->contract->return_register] && !read_whole(p->g, value)) ? 0 : mask;
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT: return stated_bits(p, a[0], depth + 1) & mask;
        case XDC_IR_INSERT: {
            const uint64_t inside = xdc_pc_width_mask(p->g->nodes[a[1]].type.bits) << n->immediate;
            return ((stated_bits(p, a[0], depth + 1) & ~inside) | (stated_bits(p, a[1], depth + 1) << n->immediate)) & mask;
        }
        case XDC_IR_PHI:
        case XDC_IR_SELECT:
            for (size_t i = n->op == XDC_IR_SELECT; i < n->input_count; i++)
                if (xdc_ir_resolve(p->g, a[i]) != value) bits |= stated_bits(p, a[i], depth + 1);
            return bits & mask;
        default: return n->facts_reached ? mask & ~(n->facts.known & ~n->facts.value) : mask;
    }
}
static bool result_type(signature_context *p, xdc_ir_id value, xdc_ir_type *type, unsigned depth)
{
    if (!depth && p->contract->keep_result && p->g->variable_bits[p->contract->return_register] <= 64) {
        bool argument = false;
        for (size_t i = 0; i < p->contract->argument_count; i++) argument = argument || p->contract->argument_registers[i] == p->contract->return_register;
        p->entry_argument = argument;
        const uint64_t garbage = entry_garbage(p, value, 0);
        if ((garbage & UINT32_MAX) && !(garbage & 0xff)) {
            *type = integer(garbage & 0xff00 ? 8 : 16);
            if (!p->narrow || type->bits < p->narrow) p->narrow = type->bits;
            type->is_signed = value_signedness(p, value, 0) == 1;
            return true;
        }
    }
    if (!step(p, value, depth)) return false;
    value = xdc_ir_resolve(p->g, value);
    if (value >= p->g->node_count) return fail(p, value, "invalid return storage");
    const xdc_ir_node *n = p->g->nodes + value;
    if (p->return_state[value]) return fail(p, value, "cyclic scalar return representation");
    if (n->op == XDC_IR_UNDEFINED) {
        /* Borland, Watcom and regparm C pass the first argument where the result
         * goes: beside computed values it is a result (return a > b ? a : b). So it is in
         * X0 where the body itself puts it back before every return. */
        bool argument = false;
        for (size_t i = 0; (p->contract->keep_result ? p->contract->argument_result || depth || p->g->variable_bits[p->contract->return_register] == 64 : p->alone && depth) && i < p->contract->argument_count; i++)
            if (p->contract->argument_registers[i] == p->contract->return_register) argument = true;
        if (value == p->g->initial[p->contract->return_register] && !argument) {
            *type = integer(0);
            p->untouched_result = true;
            return true;
        }
        if (p->void_kill[value] == 1 || (n->immediate == XDC_X64_NO_RESULT && value != p->g->initial[p->contract->return_register])) {
            *type = integer(0);
            return true;
        }
        if (incoming_register(p, value) >= 0) {
            *type = n->type;
            return true;
        }
        return fail(p, value, "undefined scalar return representation");
    }
    p->return_state[value] = 1;
    bool ok = true;
    if (n->op == XDC_IR_PHI || n->op == XDC_IR_SELECT) {
        bool have = false;
        size_t first = n->op == XDC_IR_SELECT ? 1 : 0;
        const xdc_ir_block *block = n->op == XDC_IR_PHI ? p->g->blocks + n->block : NULL;
        /* A constant input is type-neutral beside typed values. */
        bool typed = false;
        for (size_t i = first; i < n->input_count; i++) {
            if (block && !(n->block == 0 && i == 0) && !p->g->blocks[block->predecessors[i - (n->block == 0)]].reachable) continue;
            if (p->g->nodes[xdc_ir_resolve(p->g, n->inputs[i])].op != XDC_IR_CONSTANT) typed = true;
        }
        xdc_ir_type neutral = {0};
        bool neutral_seen = false, void_merge = false, cyclic = false;
        for (size_t i = first; ok && i < n->input_count; i++) {
            if (block && !(n->block == 0 && i == 0) && !p->g->blocks[block->predecessors[i - (n->block == 0)]].reachable) continue;
            xdc_ir_type child;
            /* A value carried round a loop adds no representation of its own:
             * whatever it is came in through the other inputs, with or without
             * a result that the body's scan found. */
            if ((p->contract->keep_result || p->contract->carried_result) && p->return_state[xdc_ir_resolve(p->g, n->inputs[i])]) {
                cyclic = true;
                continue;
            }
            ok = result_type(p, n->inputs[i], &child, depth + 1);
            if (ok && typed && p->g->nodes[xdc_ir_resolve(p->g, n->inputs[i])].op == XDC_IR_CONSTANT) {
                neutral = child;
                neutral_seen = true;
                continue;
            }
            /* A computed value beside a path whose RAX holds nothing (killed
             * or untouched) has no common result either: void. */
            if (ok && have && ((type->bits && !child.bits) || (!type->bits && child.bits && !neutral_seen))) {
                *type = integer(0);
                void_merge = true;
                continue;
            }
            if (ok && void_merge) continue;
            if (ok) ok = merge_return(p, value, child, type, &have);
        }
        /* Only constants among the typed inputs' representations: keep them. */
        /* A constant beside only void (untouched) paths still conflicts. */
        if (ok && neutral_seen && !void_merge && (!have || !type->bits || neutral.bits != type->bits || neutral.kind != type->kind))
            ok = merge_return(p, value, neutral, type, &have);
        if (ok && !have && cyclic) {
            *type = integer(n->type.bits);
            have = true;
        }
        ok = ok && have;
    } else if (n->op == XDC_IR_COPY) {
        ok = result_type(p, n->inputs[0], type, depth + 1);
        if (ok && type->bits && n->type.kind == XDC_IR_POINTER) *type = n->type;
    } else if (n->op == XDC_IR_INSERT && !n->immediate && p->g->nodes[n->inputs[0]].op == XDC_IR_UNDEFINED) {
        ok = result_type(p, n->inputs[1], type, depth + 1);
    } else if (n->op == XDC_IR_ZEXT && n->type.bits == 64 && p->g->nodes[n->inputs[0]].type.bits == 32) {
        int sign = value_signedness(p, n->inputs[0], 0);
        /* Look through views (register moves, 32-bit zero extension). */
        xdc_ir_id root = xdc_ir_resolve(p->g, n->inputs[0]);
        for (unsigned steps = 0; steps < 16 && root < p->g->node_count; steps++) {
            const xdc_ir_node *m = p->g->nodes + root;
            if (m->op == XDC_IR_COPY || m->op == XDC_IR_TRUNC || (m->op == XDC_IR_ZEXT && p->g->nodes[m->inputs[0]].type.bits == 32))
                root = xdc_ir_resolve(p->g, m->inputs[0]);
            else break;
        }
        xdc_ir_op inner = root < p->g->node_count ? p->g->nodes[root].op : XDC_IR_UNDEFINED;
        *type = integer(32);
        type->is_signed = sign == 1 || (sign < 0 && (inner == XDC_IR_ADD || inner == XDC_IR_SUB || inner == XDC_IR_MUL));
    } else {
        *type = n->type;
        if (n->op == XDC_IR_SEXT) type->is_signed = true;
        /* Ghidra's integer arithmetic is signed unless an operand has an
         * unsigned view of its own. */
        if (type->kind == XDC_IR_INTEGER && (n->op == XDC_IR_ADD || n->op == XDC_IR_SUB || n->op == XDC_IR_MUL) && value_signedness(p, value, 0) != 0)
            type->is_signed = true;
        if (!type_key(*type)) ok = fail(p, value, "unsupported scalar return type");
        if (n->op == XDC_IR_CALL && (!n->name || !*n->name)) ok = fail(p, value, "unknown callee signature");
    }
    p->return_state[value] = 0;
    return ok;
}
/* The preserved register whose incoming value this is, also when it comes back
 * from the slot it was saved in: a function that jumps into another one
 * restores its registers, and that one saves them again. -1: none. */
static int spilled_search(signature_context *p, xdc_ir_id value)
{
    for (unsigned depth = 0; depth < 8; depth++) {
        value = xdc_ir_resolve(p->g, value);
        const int reg = incoming_register(p, value);
        if (reg >= 0) return reg < 64 && (p->contract->preserved_registers & (UINT64_C(1) << reg)) ? reg : -1;
        if (value >= p->g->node_count || p->g->nodes[value].op != XDC_IR_LOAD) return -1;
        xdc_memory_proof proof;
        if (!xdc_memory_load(&p->memory, value, &proof) || !proof.private_frame || proof.forwarded_value == XDC_IR_NONE || proof.forwarded_bit_offset ||
            p->g->nodes[xdc_ir_resolve(p->g, proof.forwarded_value)].type.bits != p->g->nodes[value].type.bits)
            return -1;
        value = proof.forwarded_value;
    }
    return -1;
}
static int spilled_register(signature_context *p, xdc_ir_id value)
{
    if (value >= p->g->node_count) return -1;
    if (!p->spilled[value]) p->spilled[value] = (unsigned char)(spilled_search(p, value) + 2);
    return p->spilled[value] - 2;
}
static bool preserved_store(signature_context *p, xdc_ir_id id, bool *preserved)
{
    *preserved = false;
    const xdc_ir_node *n = p->g->nodes + id;
    xdc_ir_id value = xdc_ir_resolve(p->g, n->inputs[2]);
    /* C object model: an escaped object address never reaches a prologue save. */
    bool escaped = p->memory.stack_escaped && !p->g->external_objects;
    if (p->preservation_observed || escaped) return true;
    int reg = spilled_register(p, value);
    if (reg < 0) return true;
    unsigned bits = p->g->nodes[value].type.bits;
    if (bits != p->g->nodes[n->inputs[2]].type.bits || !xdc_ir_address_bits(p->g, bits)) return true;
    xdc_memory_proof proof;
    if (!xdc_memory_range(&p->memory, id, n->inputs[1], bits / 8, &proof)) return fail(p, id, p->memory.error);
    *preserved = proof.private_frame && (!proof.stack_escaped || p->g->external_objects) && proof.forwarded_bit_offset == 0 &&
                 (proof.saved_entry_value == value || (proof.forwarded_value != XDC_IR_NONE && spilled_register(p, proof.forwarded_value) == reg));
    return true;
}
/* A value only carried by COPY/PHI nodes and register outputs, or saved again:
 * no operation, effect, condition or result reads it. */
typedef struct sig_use_map {
    size_t *off;
    xdc_ir_id *users;
    unsigned char *block_used;
} sig_use_map;
static void sig_use_map_free(sig_use_map *m)
{
    if (!m) return;
    free(m->off);
    free(m->users);
    free(m->block_used);
}
static bool sig_use_map_build(const xdc_ir_graph *g, sig_use_map *m)
{
    memset(m, 0, sizeof(*m));
    m->off = calloc(g->node_count + 1, sizeof(*m->off));
    m->block_used = calloc(g->node_count, 1);
    if (!m->off || !m->block_used) {
        sig_use_map_free(m);
        return false;
    }
    for (size_t q = 0; q < g->node_count; q++) {
        const xdc_ir_node *u = g->nodes + q;
        if (u->block == XDC_IR_NONE || !g->blocks[u->block].reachable) continue;
        for (size_t a = 0; a < u->input_count; a++)
            if (u->inputs[a] < g->node_count) m->off[u->inputs[a] + 1]++;
    }
    for (size_t i = 1; i <= g->node_count; i++) m->off[i] += m->off[i - 1];
    size_t total = m->off[g->node_count];
    m->users = malloc((total ? total : 1) * sizeof(*m->users));
    size_t *cur = malloc((g->node_count ? g->node_count : 1) * sizeof(*cur));
    if (!m->users || !cur) {
        free(cur);
        sig_use_map_free(m);
        return false;
    }
    memcpy(cur, m->off, g->node_count * sizeof(*cur));
    for (size_t q = 0; q < g->node_count; q++) {
        const xdc_ir_node *u = g->nodes + q;
        if (u->block == XDC_IR_NONE || !g->blocks[u->block].reachable) continue;
        for (size_t a = 0; a < u->input_count; a++)
            if (u->inputs[a] < g->node_count) m->users[cur[u->inputs[a]]++] = (xdc_ir_id)q;
    }
    free(cur);
    for (size_t b = 0; b < g->block_count; b++) {
        if (!g->blocks[b].reachable) continue;
        if (g->blocks[b].condition != XDC_IR_NONE) {
            xdc_ir_id r = xdc_ir_resolve(g, g->blocks[b].condition);
            if (r < g->node_count) m->block_used[r] = 1;
        }
        if (g->blocks[b].result != XDC_IR_NONE) {
            xdc_ir_id r = xdc_ir_resolve(g, g->blocks[b].result);
            if (r < g->node_count) m->block_used[r] = 1;
        }
    }
    return true;
}
static bool unobserved_restore(signature_context *p, const sig_use_map *uses, xdc_ir_id value)
{
    const xdc_ir_graph *g = p->g;
    xdc_ir_id carried[64];
    size_t count = 0;
    carried[count++] = value;
    for (size_t c = 0; c < count; c++) {
        if (uses->block_used[carried[c]]) return false;
        size_t begin = uses->off[carried[c]], end = uses->off[carried[c] + 1];
        xdc_ir_id prev_u = XDC_IR_NONE;
        for (size_t idx = begin; idx < end; idx++) {
            xdc_ir_id q = uses->users[idx];
            if (q == prev_u) continue;
            prev_u = q;
            const xdc_ir_node *u = g->nodes + q;
            if (u->op == XDC_IR_STORE && u->inputs[1] != carried[c] && spilled_register(p, u->inputs[2]) >= 0) continue; /* Its slot is one more to check. */
            if (u->op != XDC_IR_COPY && u->op != XDC_IR_PHI) return false;
            bool known = false;
            for (size_t k = 0; k < count; k++)
                if (carried[k] == q) known = true;
            if (!known) {
                if (count == 64) return false;
                carried[count++] = q;
            }
        }
    }
    return true;
}
static bool preservation_observers(signature_context *p)
{
    if (!p->contract->frame_count) return true;
    typedef struct {
        xdc_ir_id base;
        uint64_t offset;
        unsigned spill;
        bool valid_stack;
    } spill_store;
    spill_store *spills = NULL;
    size_t spill_count = 0, spill_cap = 0;
    bool spills_collected = false;
    sig_use_map uses = {0};
    bool uses_built = false;
    for (size_t i = 0; i < p->g->node_count; i++) {
        const xdc_ir_node *n = p->g->nodes + i;
        if (n->op != XDC_IR_LOAD || n->block == XDC_IR_NONE || !p->g->blocks[n->block].reachable) continue;
        if (p->preservation_observed) break;
        if (p->g->external_objects) {
            xdc_memory_address addr;
            if (!xdc_memory_resolve_address(&p->memory, n->inputs[1], &addr)) {
                free(spills);
                sig_use_map_free(&uses);
                return fail(p, (xdc_ir_id)i, p->memory.error);
            }
            if (addr.kind != XDC_MEMORY_STACK_RELATIVE) continue;
        }
        xdc_memory_proof proof;
        if (!xdc_memory_load(&p->memory, (xdc_ir_id)i, &proof)) {
            free(spills);
            sig_use_map_free(&uses);
            return fail(p, (xdc_ir_id)i, p->memory.error);
        }
        /* Exact forwarded data is demanded again by need(), and a fully known
         * load cannot observe undefined preserved bits. Other loads need a
         * proof that their complete range lies outside every private frame. */
        if (proof.forwarded_value != XDC_IR_NONE || xdc_pc_bits_constant(proof.facts)) continue;
        /* C object model: a read through a non-frame-relative address reaches
         * only C objects, never a prologue spill of an incoming register. */
        if (p->g->external_objects && proof.address.kind != XDC_MEMORY_STACK_RELATIVE) continue;
        bool disjoint = proof.address.kind == XDC_MEMORY_STACK_RELATIVE;
        if (proof.entry_bound && proof.address.binding < p->memory.binding_count && p->memory.bindings[proof.address.binding].disjoint_from_private) continue;
        uint64_t mask = xdc_pc_width_mask(proof.address.bits);
        if (p->g->external_objects && disjoint) {
            /* C object model: a frame read observes a preserved register only
             * by overlapping one of its spills. */
            if (!spills_collected) {
                spills_collected = true;
                for (size_t j = 0; j < p->g->node_count; j++) {
                    const xdc_ir_node *s = p->g->nodes + j;
                    if (s->op != XDC_IR_STORE || s->block == XDC_IR_NONE || !p->g->blocks[s->block].reachable) continue;
                    if (spilled_register(p, s->inputs[2]) < 0) continue;
                    xdc_memory_address at;
                    if (!xdc_memory_resolve_address(&p->memory, s->inputs[1], &at)) {
                        free(spills);
                        return fail(p, (xdc_ir_id)j, p->memory.error);
                    }
                    if (spill_count == spill_cap) {
                        size_t next_cap = spill_cap ? spill_cap * 2 : 16;
                        spill_store *grown = realloc(spills, next_cap * sizeof(*spills));
                        if (!grown) {
                            free(spills);
                            return fail(p, (xdc_ir_id)j, "out of memory");
                        }
                        spills = grown;
                        spill_cap = next_cap;
                    }
                    if (at.kind != XDC_MEMORY_STACK_RELATIVE) {
                        spills[spill_count++] = (spill_store){XDC_IR_NONE, 0, 0, false};
                        break;
                    }
                    spills[spill_count++] = (spill_store){xdc_ir_resolve(p->g, at.base), at.offset, p->g->nodes[s->inputs[2]].type.bits / 8, true};
                }
            }
            xdc_ir_id proof_base = xdc_ir_resolve(p->g, proof.address.base);
            for (size_t k = 0; disjoint && k < spill_count; k++) {
                if (!spills[k].valid_stack || spills[k].base != proof_base) {
                    disjoint = false;
                    break;
                }
                /* Reloading exactly the save slot into a value nothing else
                 * reads (the epilogue restore) observes nothing. */
                if (spills[k].offset == proof.address.offset && spills[k].spill * 8 == n->type.bits) {
                    if (!uses_built) {
                        if (!sig_use_map_build(p->g, &uses)) {
                            free(spills);
                            return fail(p, (xdc_ir_id)i, "out of memory");
                        }
                        uses_built = true;
                    }
                    if (unobserved_restore(p, &uses, (xdc_ir_id)i)) continue;
                }
                for (unsigned b = 0; b < n->type.bits / 8; b++)
                    if (((proof.address.offset + b - spills[k].offset) & mask) < spills[k].spill) {
                        disjoint = false;
                        break;
                    }
            }
            if (!disjoint) p->preservation_observed = true;
            continue;
        }
        for (size_t f = 0; disjoint && f < p->contract->frame_count; f++) {
            const xdc_memory_frame *frame = p->contract->frames + f;
            if (xdc_ir_resolve(p->g, proof.address.base) != xdc_ir_resolve(p->g, frame->base)) {
                disjoint = false;
                break;
            }
            for (unsigned b = 0; b < n->type.bits / 8; b++)
                if (((proof.address.offset + b - frame->offset) & mask) < frame->size) {
                    disjoint = false;
                    break;
                }
        }
        if (!disjoint) p->preservation_observed = true;
    }
    free(spills);
    sig_use_map_free(&uses);
    return true;
}
/* Follow the low part of a return register or a store operand through
 * width changes and exact stack spills. Arithmetic and partial spills stop
 * the walk. An XMM scalar often occupies a zero-filled wider register. */
static xdc_ir_id transfer_source(signature_context *p, xdc_ir_id id, unsigned bits)
{
    const xdc_ir_graph *g = p->g;
    for (unsigned depth = 0; depth < 32; ++depth) {
        id = xdc_ir_resolve(g, id);
        if (id >= g->node_count) break;
        const xdc_ir_node *n = g->nodes + id;
        if (n->type.bits < bits) break;
        if (n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT || n->op == XDC_IR_COPY || n->op == XDC_IR_BITCAST ||
            (n->op == XDC_IR_EXTRACT && !n->immediate))
            id = n->inputs[0];
        else if (n->op == XDC_IR_INSERT && !n->immediate) id = n->inputs[1];
        else if (n->op == XDC_IR_LOAD) {
            if (n->type.bits != bits || bits > 64 || (n->effects & XDC_IR_EFFECT_VOLATILE)) break;
            xdc_memory_address address;
            if (!xdc_memory_resolve_address(&p->memory, n->inputs[1], &address)) break;
            if (address.kind != XDC_MEMORY_STACK_RELATIVE) return id;
            xdc_memory_proof proof;
            if (!xdc_memory_load(&p->memory, id, &proof) || proof.forwarded_value == XDC_IR_NONE || proof.forwarded_bit_offset) break;
            id = proof.forwarded_value;
        } else return id;
    }
    return XDC_IR_NONE;
}
/* A whole-register store normally leaves a possible result (return *p=x).
 * During a multiword copy or exchange there is stronger evidence: the
 * register is one of several independent loads transferred unchanged. Only
 * withdraw a result if each of its words is accounted for in this way. */
static bool transfer_temporary(signature_context *p, unsigned bits)
{
    const xdc_ir_graph *g = p->g;
    const xdc_signature_contract *c = p->contract;
    xdc_ir_id low = XDC_IR_NONE, high = XDC_IR_NONE, first = XDC_IR_NONE;
    bool stored_low = false, stored_high = !c->return_high, multiple = false, disabled = false, written = false, output = false;
    const bool real = g->variable_bits[c->return_register] == 16;
    if (bits > 64 || !bits) return false;
    for (size_t b = 0; b < g->block_count; b++) {
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable) continue;
        if (block->successor_count > 1) return false;
        if (block->terminator != XDC_IR_RETURN) continue;
        if (low != XDC_IR_NONE) return false;
        low = transfer_source(p, block->output[c->return_register], bits);
        if (c->return_high) high = transfer_source(p, block->output[c->return_high], bits);
    }
    if (low == XDC_IR_NONE || (c->return_high && high == XDC_IR_NONE)) return false;
    if (!real && g->nodes[low].op != XDC_IR_LOAD) return false;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (real && n->op == XDC_IR_CALL) {
            /* The 16-bit OUT operand must be in AX. Also recognize a
             * value used by a store inside a CLI/STI pair. */
            if (n->intrinsic == XDC_INTRINSIC_CLI) disabled = true, written = false;
            else if (n->intrinsic == XDC_INTRINSIC_STI) output = written, disabled = written = false;
            else if (n->intrinsic == XDC_INTRINSIC_OUT16 && n->input_count == 3)
                output = transfer_source(p, n->inputs[2], 16) == low;
            else disabled = written = output = false;
        }
        if (n->op != XDC_IR_STORE || n->input_count != 3 || (n->effects & XDC_IR_EFFECT_VOLATILE) || g->nodes[n->inputs[2]].type.bits != bits) continue;
        xdc_memory_address address;
        if (!xdc_memory_resolve_address(&p->memory, n->inputs[1], &address) || address.kind == XDC_MEMORY_STACK_RELATIVE) continue;
        xdc_ir_id source = transfer_source(p, n->inputs[2], bits);
        if (disabled && source == low && g->nodes[low].op == XDC_IR_CONSTANT) written = true;
        if (source == XDC_IR_NONE || g->nodes[source].op != XDC_IR_LOAD) continue;
        if (first == XDC_IR_NONE) first = source;
        else if (first != source) multiple = true;
        if (source == low) stored_low = true;
        if (source == high) stored_high = true;
    }
    return (output && !c->return_high) || (multiple && stored_low && stored_high);
}
/* A register view or carry relocates a value without consuming it: a value
 * that reaches a return through one is still the same definition's value. */
static bool result_view(xdc_ir_op op)
{
    return op == XDC_IR_PHI || op == XDC_IR_COPY || op == XDC_IR_TRUNC || op == XDC_IR_ZEXT || op == XDC_IR_SEXT;
}
/* Consumer index: for every value, the reachable nodes that read it, and
 * whether a reachable branch condition or a non-return block result reads it. */
typedef struct result_uses {
    size_t *offsets;     /* node_count+1 prefix offsets into users. */
    xdc_ir_id *users;    /* One entry per reading node, duplicates removed. */
    unsigned char *live; /* Backward liveness from observable effects only. */
    unsigned char *flag; /* Read by a branch condition or a non-return result. */
    unsigned char *seen;
    xdc_ir_id *work;
} result_uses;
static void result_uses_free(result_uses *u)
{
    free(u->offsets);
    free(u->users);
    free(u->live);
    free(u->flag);
    free(u->seen);
    free(u->work);
    memset(u, 0, sizeof(*u));
}
static bool result_uses_build(const xdc_ir_graph *g, result_uses *u)
{
    memset(u, 0, sizeof(*u));
    size_t n = g->node_count ? g->node_count : 1;
    u->offsets = calloc(n + 1, sizeof(*u->offsets));
    u->live = calloc(n, 1);
    u->flag = calloc(n, 1);
    u->seen = calloc(n, 1);
    u->work = malloc(n * sizeof(*u->work));
    if (!u->offsets || !u->live || !u->flag || !u->seen || !u->work) {
        result_uses_free(u);
        return false;
    }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *q = g->nodes + i;
        if (q->block == XDC_IR_NONE || q->block >= g->block_count || !g->blocks[q->block].reachable) continue;
        for (size_t a = 0; a < q->input_count; a++) {
            xdc_ir_id in = xdc_ir_resolve(g, q->inputs[a]);
            bool first = true;
            for (size_t b = 0; b < a; b++)
                if (xdc_ir_resolve(g, q->inputs[b]) == in) first = false;
            if (first && in < g->node_count) u->offsets[in + 1]++;
        }
    }
    for (size_t i = 1; i <= g->node_count; i++) u->offsets[i] += u->offsets[i - 1];
    u->users = malloc((u->offsets[g->node_count] ? u->offsets[g->node_count] : 1) * sizeof(*u->users));
    size_t *cursor = malloc(n * sizeof(*cursor));
    if (!u->users || !cursor) {
        free(cursor);
        result_uses_free(u);
        return false;
    }
    memcpy(cursor, u->offsets, g->node_count * sizeof(*cursor));
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *q = g->nodes + i;
        if (q->block == XDC_IR_NONE || q->block >= g->block_count || !g->blocks[q->block].reachable) continue;
        for (size_t a = 0; a < q->input_count; a++) {
            xdc_ir_id in = xdc_ir_resolve(g, q->inputs[a]);
            bool first = true;
            for (size_t b = 0; b < a; b++)
                if (xdc_ir_resolve(g, q->inputs[b]) == in) first = false;
            if (first && in < g->node_count) u->users[cursor[in]++] = (xdc_ir_id)i;
        }
    }
    free(cursor);
    /* Backward liveness seeded by observable effects and branch conditions
     * ONLY. The result register at a return is deliberately not a seed:
     * whether anything observes it is the question this answers. */
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *q = g->nodes + i;
        if (q->block == XDC_IR_NONE || q->block >= g->block_count || !g->blocks[q->block].reachable) continue;
        if ((q->effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE)) || q->op == XDC_IR_STORE || q->op == XDC_IR_CALL ||
            q->op == XDC_IR_MEMORY_CLOBBER || xdc_ir_is_fp_operation(q->op))
            u->live[i] = 1;
        if (q->table_target) u->live[i] = u->flag[i] = 1;
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (g->blocks[b].condition != XDC_IR_NONE) {
                xdc_ir_id v = xdc_ir_resolve(g, g->blocks[b].condition);
                if (v < g->node_count) {
                    u->live[v] = 1;
                    u->flag[v] = 1;
                }
            }
            if (g->blocks[b].terminator != XDC_IR_RETURN && g->blocks[b].result != XDC_IR_NONE) {
                xdc_ir_id v = xdc_ir_resolve(g, g->blocks[b].result);
                if (v < g->node_count) {
                    u->live[v] = 1;
                    u->flag[v] = 1;
                }
            }
        }
    for (size_t round = 0; round <= g->node_count; round++) {
        bool changed = false;
        for (size_t i = 0; i < g->node_count; i++)
            if (u->live[i])
                for (size_t a = 0; a < g->nodes[i].input_count; a++) {
                    xdc_ir_id in = xdc_ir_resolve(g, g->nodes[i].inputs[a]);
                    if (in < g->node_count && !u->live[in]) {
                        u->live[in] = 1;
                        changed = true;
                    }
                }
        if (!changed) break;
    }
    return true;
}
/* True when this definition is accounted for by something other than the
 * return: following only the register carry/view structure away from it
 * reaches a live node that reads it as a value. An FP state chain edge orders
 * an operation rather than reading its result, and a dead node reads nothing. */
static bool result_accounted(const xdc_ir_graph *g, result_uses *u, xdc_ir_id d)
{
    memset(u->seen, 0, g->node_count);
    size_t head = 0, tail = 0;
    u->seen[d] = 1;
    u->work[tail++] = d;
    while (head < tail) {
        xdc_ir_id v = u->work[head++];
        if (u->flag[v]) return true;
        for (size_t i = u->offsets[v]; i < u->offsets[v + 1]; i++) {
            xdc_ir_id q = u->users[i];
            if (result_view(g->nodes[q].op)) {
                if (!u->seen[q]) {
                    u->seen[q] = 1;
                    u->work[tail++] = q;
                }
                continue;
            }
            if (g->nodes[q].op == XDC_IR_FP_STATE_AFTER || g->nodes[q].op == XDC_IR_FP_STATE_CLOBBER) continue;
            if (u->live[q]) return true;
        }
    }
    return false;
}
/* The same integer can be an index into an output buffer and the
 * function's result. Follow the returned value through register views,
 * optional scaling and a sum with another base to the store. A plain copy
 * from one memory location to another is not a computed result. */
static bool result_used_by_store(const xdc_ir_graph *g, result_uses *u, xdc_ir_id d, xdc_memory *memory)
{
    if (g->nodes[d].type.kind != XDC_IR_INTEGER || g->nodes[d].op == XDC_IR_CALL) return false;
    enum { VALUE = 1, SCALED, ADDRESS };
    memset(u->seen, 0, g->node_count);
    size_t head = 0, tail = 0;
    u->seen[d] = VALUE;
    u->work[tail++] = d;
    while (head < tail) {
        const xdc_ir_id v = u->work[head++];
        for (size_t i = u->offsets[v]; i < u->offsets[v + 1]; i++) {
            const xdc_ir_id q = u->users[i];
            const xdc_ir_node *n = g->nodes + q;
            if (u->seen[q] || !u->live[q]) continue;
            unsigned char stage = u->seen[v];
            if (n->op == XDC_IR_STORE) {
                if (stage == ADDRESS && xdc_ir_resolve(g, n->inputs[1]) == v) return true;
                if (stage == VALUE && g->nodes[d].op != XDC_IR_LOAD && xdc_ir_resolve(g, n->inputs[2]) == v) {
                    xdc_memory_address address;
                    if (xdc_memory_resolve_address(memory, n->inputs[1], &address) && address.kind != XDC_MEMORY_STACK_RELATIVE) return true;
                }
                continue;
            }
            if (stage == VALUE && (n->op == XDC_IR_MUL || n->op == XDC_IR_SHL) && xdc_pc_bits_constant(g->nodes[n->inputs[1]].facts))
                stage = SCALED;
            else if (n->op == XDC_IR_ADD) {
                const unsigned side = xdc_ir_resolve(g, n->inputs[0]) == v ? 1 : 0;
                const xdc_ir_id other = xdc_ir_resolve(g, n->inputs[side]);
                if (other == v) continue;
                if (!xdc_pc_bits_constant(g->nodes[other].facts)) stage = ADDRESS;
                else if (stage == VALUE && g->nodes[other].facts.value) stage = SCALED;
            } else if (!result_view(n->op)) continue;
            u->seen[q] = stage;
            u->work[tail++] = q;
        }
    }
    return false;
}
/* A factory may initialize a freshly returned object through the very
 * register in which it passes that pointer on. A write to the object or a
 * field accounts for the initialization, but cannot rule out that result. */
static bool result_initializes_object(const xdc_ir_graph *g, result_uses *u, xdc_ir_id d)
{
    const unsigned bits = g->nodes[d].type.bits;
    if (g->nodes[d].op != XDC_IR_CALL || !xdc_ir_address_bits(g, bits)) return false;
    memset(u->seen, 0, g->node_count);
    size_t head = 0, tail = 0;
    u->seen[d] = 1;
    u->work[tail++] = d;
    while (head < tail) {
        const xdc_ir_id v = u->work[head++];
        for (size_t i = u->offsets[v]; i < u->offsets[v + 1]; i++) {
            const xdc_ir_id q = u->users[i];
            const xdc_ir_node *n = g->nodes + q;
            if (u->seen[q] || !u->live[q]) continue;
            if (n->op == XDC_IR_STORE && n->input_count == 3 && xdc_ir_resolve(g, n->inputs[1]) == v) return true;
            if (n->type.bits != bits) continue;
            if ((n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) && n->input_count == 2) {
                const bool right = xdc_ir_resolve(g, n->inputs[1]) == v;
                const xdc_ir_id offset = xdc_ir_resolve(g, n->inputs[right ? 0 : 1]);
                if ((right && n->op == XDC_IR_SUB) || offset >= g->node_count || !xdc_pc_bits_constant(g->nodes[offset].facts)) continue;
            } else if (!result_view(n->op)) continue;
            u->seen[q] = 1;
            u->work[tail++] = q;
        }
    }
    return false;
}
/* The body made a new value out of this one in another place and stored it,
 * and read this one in no other way: the old value was kept, which code with
 * no result has no reason to do (return g++). Returning what a result-less
 * function leaves is harmless; dropping a result is not. */
static bool result_kept_aside(const xdc_ir_graph *g, result_uses *u, xdc_ir_id d)
{
    bool made = false;
    memset(u->seen, 0, g->node_count);
    size_t head = 0, tail = 0;
    u->seen[d] = 1;
    u->work[tail++] = d;
    /* seen: 1 a view of the value, 2 a view of a value made from it. */
    while (head < tail) {
        xdc_ir_id v = u->work[head++];
        const unsigned char level = u->seen[v];
        if (u->flag[v]) return false;
        for (size_t i = u->offsets[v]; i < u->offsets[v + 1]; i++) {
            xdc_ir_id q = u->users[i];
            const xdc_ir_node *n = g->nodes + q;
            unsigned char next;
            if (result_view(n->op)) next = level;
            else if (!u->live[q]) continue;
            else if (level == 1 && !n->effects && (n->op == XDC_IR_ADD || n->op == XDC_IR_SUB)) next = 2;
            else if (level == 2 && n->op == XDC_IR_STORE && n->input_count == 3 && xdc_ir_resolve(g, n->inputs[2]) == v && xdc_ir_resolve(g, n->inputs[1]) != v) {
                made = true;
                continue;
            } else return false;
            if (u->seen[q] && u->seen[q] != next) return false;
            if (!u->seen[q]) {
                u->seen[q] = next;
                u->work[tail++] = q;
            }
        }
    }
    return made;
}
/* Whether anything but the result can be observed of the body: a call, or a
 * write that is not proved to land in its own stack, or a floating operation
 * (its result may be the one returned elsewhere). Without one, a body with no
 * result in the integer register would do nothing at all. */
static bool result_alone(signature_context *p)
{
    const xdc_ir_graph *g = p->g;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *q = g->nodes + i;
        if (q->block == XDC_IR_NONE || q->block >= g->block_count || !g->blocks[q->block].reachable) continue;
        if (q->op == XDC_IR_STORE && q->input_count == 3) {
            xdc_memory_address at = {0};
            if (!xdc_memory_resolve_address(&p->memory, q->inputs[1], &at) || at.kind != XDC_MEMORY_STACK_RELATIVE) return false;
            continue;
        }
        if ((q->effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE)) || q->op == XDC_IR_CALL || q->op == XDC_IR_MEMORY_CLOBBER) return false;
        /* A floating operation may make a result that is returned elsewhere (ST0, XMM0). */
        if (xdc_ir_is_fp_operation(q->op) || (q->effects & XDC_IR_EFFECT_FP_STATE) || q->type.kind == XDC_IR_FLOAT) return false;
    }
    return true;
}
/* C: a call whose result nothing in the body works from is the call's own
 * result, not a demand of this function's return (a void body whose last
 * call leaves its result in the return register, FILL(buf, n)). A value the
 * body computes from the call's result (a non-view definition, a branch or
 * store reading it) makes the call a demand: return strlen(s), strlen(s)+1.
 * The call's own value is live (as its effect seed) but no other node reads
 * it except as a register-half insert (a declared high half of a narrow
 * call result). */
static bool call_value_unread(const xdc_ir_graph *g, xdc_ir_id call, xdc_ir_id value, unsigned depth)
{
    if (depth > 24 || call >= g->node_count || value >= g->node_count) return false;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *q = g->nodes + i;
        if (i == call || i == value) continue;
        if (q->block == XDC_IR_NONE || q->block >= g->block_count || !g->blocks[q->block].reachable) continue;
        if (q->op == XDC_IR_MEMORY_CLOBBER || q->op == XDC_IR_FP_STATE_CLOBBER || q->op == XDC_IR_FP_STATE_AFTER || q->op == XDC_IR_UNDEFINED) continue;
        if ((q->op == XDC_IR_ZEXT || q->op == XDC_IR_SEXT || q->op == XDC_IR_TRUNC) && q->effects) continue;
        bool reads_call = false, reads_value = false;
        for (size_t a = 0; a < q->input_count; a++) {
            xdc_ir_id in = xdc_ir_resolve(g, q->inputs[a]);
            if (in == call) reads_call = true;
            if (in == value) reads_value = true;
        }
        if (!reads_call && !reads_value) continue;
        if (q->op == XDC_IR_INSERT && q->input_count == 2) {
            /* A register-half insert is the declared half of the result (or
             * of a narrow call value): the old half stays, the new word is
             * the call's own value. Neither consumes the result. */
            continue;
        }
        if (q->op == XDC_IR_COPY || q->op == XDC_IR_TRUNC || q->op == XDC_IR_ZEXT || q->op == XDC_IR_SEXT || q->op == XDC_IR_PHI) {
            if (reads_value || reads_call)
                if (!call_value_unread(g, call, (xdc_ir_id)i, depth + 1)) return false;
            continue;
        }
        /* Any other value-producing node (or a store/branch) that reads the
         * call's result makes it a demand: a value the body worked from. */
        return false;
    }
    return true;
}
static bool call_result_unread(const xdc_ir_graph *g, xdc_ir_id call)
{
    if (call >= g->node_count || g->nodes[call].op != XDC_IR_CALL) return false;
    /* A call whose own value is returned by an exit (return strlen(s)) is a
     * demand of the body: only a call whose value no exit names is left
     * behind by the epilogue. */
    for (size_t b = 0; b < g->block_count; b++) {
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_RETURN) continue;
        for (unsigned r = 0; r < 16; r++)
            if (xdc_ir_resolve(g, block->output[r]) == call) return false;
    }
    return call_value_unread(g, call, call, 0);
}
/* A demand model recovers an ABI result only where the function's own code
 * puts a value in the result register FOR the return. Where every definition
 * that can reach the result register at a return is already accounted for by
 * a live consumer of its own, nothing in the function demands that register at
 * the return: the value is there because the computation left it there. The
 * same machine code is then what a result-less function compiles to, so the
 * binary does not state a result and none is recovered. A definition that no
 * other live consumer accounts for is the function materialising a return
 * value, and the result stands. Mixed paths keep the result.
 * This never applies to a declared result or to a separately proved floating
 * one, and an allocation failure keeps the result rather than withdrawing it. */
static bool result_undemanded(const xdc_ir_graph *g, const xdc_signature_contract *c, xdc_memory *memory, bool call_temporaries)
{
    result_uses u;
    unsigned char *reach = NULL;
    xdc_ir_id *queue = NULL;
    bool withdraw = false;
    size_t defs = 0, accounted = 0;
    if (!result_uses_build(g, &u)) return false;
    size_t n = g->node_count ? g->node_count : 1;
    reach = calloc(n, 1);
    queue = malloc(n * sizeof(*queue));
    if (!reach || !queue) goto done;
    size_t head = 0, tail = 0;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && g->blocks[b].terminator == XDC_IR_RETURN) {
            xdc_ir_id v = xdc_ir_resolve(g, g->blocks[b].output[c->return_register]);
            if (v < g->node_count && !reach[v]) {
                reach[v] = 1;
                queue[tail++] = v;
            }
        }
    /* Reaching definitions: down through the carry/view structure only. */
    while (head < tail) {
        const xdc_ir_node *q = g->nodes + queue[head++];
        if (!result_view(q->op) && q->op != XDC_IR_INSERT) continue;
        for (size_t a = 0; a < q->input_count; a++) {
            xdc_ir_id in = xdc_ir_resolve(g, q->inputs[a]);
            if (in < g->node_count && !reach[in]) {
                reach[in] = 1;
                queue[tail++] = in;
            }
        }
    }
    for (size_t i = 0; i < g->node_count; i++) {
        if (!reach[i] || result_view(g->nodes[i].op)) continue;
        if (call_temporaries && g->nodes[i].op == XDC_IR_INSERT && g->nodes[i].input_count == 2) {
            const xdc_ir_id hi = xdc_ir_resolve(g, g->nodes[i].inputs[0]), lo = xdc_ir_resolve(g, g->nodes[i].inputs[1]);
            if (hi < g->node_count && g->nodes[hi].op == XDC_IR_UNDEFINED && lo < g->node_count && g->nodes[lo].op == XDC_IR_CALL) continue;
        }
        /* An incoming register value is not a definition this function made.
         * Whether the result register still holding one is a result is decided
         * by result_type's own rules (untouched storage, an incoming register
         * carried through), which this test never overrides. */
        if (g->nodes[i].op == XDC_IR_UNDEFINED || g->nodes[i].op == XDC_IR_PARAMETER) {
            /* A declared high half above a narrow call result is the call's
             * own register, not a new definition; an ordinary undefined
             * (entry-state) value is no result the body materialized. */
            if (call_temporaries && g->nodes[i].op == XDC_IR_UNDEFINED &&
                (g->nodes[i].immediate == XDC_X64_DECLARED_HALF || g->nodes[i].immediate == 0)) continue;
            defs = 0;
            break;
        }
        defs++;
        if (call_temporaries && g->nodes[i].op == XDC_IR_CALL && !result_kept_aside(g, &u, (xdc_ir_id)i) && !result_initializes_object(g, &u, (xdc_ir_id)i) &&
            call_result_unread(g, (xdc_ir_id)i)) { accounted++; continue; }
        if (result_accounted(g, &u, (xdc_ir_id)i) && !result_kept_aside(g, &u, (xdc_ir_id)i) && !result_initializes_object(g, &u, (xdc_ir_id)i) &&
            !(c->stored_result && result_used_by_store(g, &u, (xdc_ir_id)i, memory))) accounted++;
    }
    withdraw = defs && defs == accounted;
done:
    free(reach);
    free(queue);
    result_uses_free(&u);
    return withdraw;
}
static bool signature_infer(const xdc_ir_graph *g, const xdc_signature_contract *c, const xdc_ir_type *forced, bool chosen, xdc_signature *result)
{
    if (!result) return false;
    memset(result, 0, sizeof(*result));
    result->failed_value = XDC_IR_NONE;
    result->failed_register = UINT32_MAX;
    signature_context p = {0};
    p.g = g;
    p.contract = c;
    p.result = result;
    p.work = 1000000;
    if (!g || !g->finalized || g->error || !c || c->argument_count > 16 || (c->argument_count && !c->argument_registers) || c->return_register >= g->variable_count ||
        (forced && (forced->kind != XDC_IR_FLOAT || (forced->bits != 32 && forced->bits != 64) || forced->bits > g->variable_bits[c->return_register])))
        return fail(&p, XDC_IR_NONE, "invalid signature probe input");
    for (size_t i = 0; i < c->argument_count; i++) {
        unsigned reg = c->argument_registers[i];
        if (reg >= g->variable_count || !xdc_ir_address_bits(g, g->variable_bits[reg])) return fail(&p, XDC_IR_NONE, "invalid ABI argument storage");
        for (size_t j = 0; j < i; j++)
            if (c->argument_registers[j] == reg) return fail(&p, XDC_IR_NONE, "duplicate ABI argument storage");
    }
    p.seen = calloc(g->node_count, sizeof(*p.seen));
    p.hints = calloc(g->node_count, sizeof(*p.hints));
    p.explicit_seen = calloc(g->node_count, sizeof(*p.explicit_seen));
    p.return_state = calloc(g->node_count, 1);
    p.void_kill = calloc(g->node_count, 1);
    p.spilled = calloc(g->node_count, 1);
    bool ok = p.spilled && p.seen && p.hints && p.explicit_seen && p.return_state && p.void_kill;
    if (!ok) fail(&p, XDC_IR_NONE, "signature proof allocation failed");
    if (ok && !xdc_memory_init_with_frames(&p.memory, g, c->bindings, c->binding_count, c->frames, c->frame_count, 4000000)) ok = fail(&p, XDC_IR_NONE, p.memory.error);
    if (ok) ok = preservation_observers(&p);
    /* Only an explicitly named void call can establish a void result kill. */
    xdc_ir_id call = XDC_IR_NONE;
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op == XDC_IR_CALL) call = (xdc_ir_id)i;
        else if (call != XDC_IR_NONE && n->block != XDC_IR_NONE && n->block != g->nodes[call].block) call = XDC_IR_NONE;
        else if (n->op == XDC_IR_UNDEFINED && call != XDC_IR_NONE && n->origin.operand == c->return_register && n->origin.address == g->nodes[call].origin.address &&
                 n->origin.sequence > g->nodes[call].origin.sequence)
            p.void_kill[i] = g->nodes[call].type.kind == XDC_IR_MEMORY && g->nodes[call].name ? 1 : 2; /* 2: beside a narrow result. */
    }
    if (ok && chosen && !c->settled && !forced) p.alone = result_alone(&p);
    bool have_return = false;
    /* A return that leaves the first argument in the result register says no
     * more than the others do: beside a computed result it returns that
     * argument, alone it returns nothing. */
    bool kept_argument = false;
    for (size_t i = 0; c->keep_result && i < c->argument_count; i++) kept_argument = kept_argument || c->argument_registers[i] == c->return_register;
    if (ok && c->settled) {
        result->return_type = *c->settled;
        have_return = true;
        bool sign = c->settled->kind == XDC_IR_INTEGER && c->settled->bits == 32;
        for (size_t b = 0; sign && b < g->block_count; b++)
            if (g->blocks[b].reachable && g->blocks[b].terminator == XDC_IR_RETURN) sign = value_signedness(&p, g->blocks[b].output[c->return_register], 0) == 1;
        result->return_type.is_signed = sign;
    }
    for (unsigned pass = c->settled ? 2 : 0; pass < 2; pass++)
    for (size_t b = 0; ok && b < g->block_count; b++)
        if (g->blocks[b].reachable && g->blocks[b].terminator == XDC_IR_RETURN) {
            xdc_ir_id value = g->blocks[b].output[c->return_register];
            xdc_ir_type type = {0};
            const bool kept = kept_argument && !forced && value != XDC_IR_NONE && xdc_ir_resolve(g, value) == g->initial[c->return_register];
            if (kept != (pass == 1)) continue;
            if (kept && have_return && (result->return_type.bits == 32 || result->return_type.bits == 16) && result->return_type.kind == XDC_IR_INTEGER && g->variable_bits[c->return_register] == result->return_type.bits) {
                result->return_type.is_signed = false;
                continue;
            }
            if (forced) type = *forced;
            ok = (forced || result_type(&p, value, &type, 0)) && merge_return(&p, value, type, &result->return_type, &have_return);
        }
    /* A result of 32 bits leaves the upper half of RAX as the call it came
     * from left it. Where one return does so, no other returns more, if the
     * others say so as well: a callee that ends in a 32-bit write clears that
     * half, and one that sees it does may return all of the register. Not so
     * behind a function of another file: this one would have widened it. */
    if (ok && have_return && !forced && !c->settled && !c->return_high && result->return_type.kind == XDC_IR_INTEGER && result->return_type.bits == 64 && g->variable_bits[c->return_register] == 64) {
        uint64_t destroyed = 0, stated = 0;
        p.declared_half = p.other_half = false;
        bool sign = true;
        for (size_t b = 0; b < g->block_count; b++)
            if (g->blocks[b].reachable && g->blocks[b].terminator == XDC_IR_RETURN) {
                destroyed |= destroyed_bits(&p, g->blocks[b].output[c->return_register], 0);
                stated |= stated_bits(&p, g->blocks[b].output[c->return_register], 0);
                sign = sign && value_signedness(&p, g->blocks[b].output[c->return_register], 0) == 1;
            }
        if (destroyed == UINT64_C(0xffffffff00000000) && stated >> 32 && (!p.declared_half || p.other_half)) ok = fail(&p, XDC_IR_NONE, "a 64-bit result beside that of a call whose upper half is not proven");
        else if (destroyed == UINT64_C(0xffffffff00000000)) {
            result->return_type = integer(32);
            result->return_type.is_signed = sign;
        }
    }
    /* A function with no reachable return (every path loops or does not
     * return) produces no ABI result: its signature is void. */
    if (ok && !have_return) {
        bool returns = false;
        for (size_t b = 0; b < g->block_count; b++)
            if (g->blocks[b].reachable && g->blocks[b].terminator == XDC_IR_RETURN) returns = true;
        if (returns) ok = fail(&p, XDC_IR_NONE, "no reachable scalar ABI return");
        else result->return_type = integer(0);
    }
    /* Every definition of the result register that reaches a return is already
     * accounted for by a live consumer of its own, so the function
     * materializes no result and a demand model must not invent one. Asked of
     * a result this library chooses for itself, whichever register carries it,
     * and never of one the caller asked to have inferred. See
     * result_undemanded. */
    if (ok && chosen && !c->settled && result->return_type.bits &&
        ((!c->keep_result && !p.alone && result_undemanded(g, c, &p.memory, false)) ||
         (c->call_result_temporary && result_undemanded(g, c, &p.memory, true)) ||
         (c->transfer_temporaries && transfer_temporary(&p, result->return_type.bits))))
        result->return_type = integer(0);
    for (size_t b = 0; ok && b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            const xdc_ir_block *block = g->blocks + b;
            if (block->terminator == XDC_IR_BRANCH) ok = require_full(&p, block->condition, integer(0), 0);
            if (ok && block->terminator == XDC_IR_RETURN && result->return_type.bits)
                ok = need(&p, block->output[c->return_register], xdc_pc_width_mask(result->return_type.bits),
                          /* A whole register is no evidence against a pointer. */
                          (c->argument_result || c->neutral_result) && result->return_type.kind == XDC_IR_INTEGER && result->return_type.bits == g->variable_bits[c->return_register] ? integer(0)
                                                                                                                                                               : result->return_type,
                          0);
            if (ok && block->terminator == XDC_IR_RETURN && result->return_type.bits && c->return_high) ok = require_full(&p, block->output[c->return_high], integer(0), 0);
            if (ok && block->terminator == XDC_IR_RETURN && c->settled && result->return_type.bits > g->variable_bits[c->return_register])
                ok = need(&p, block->output[c->return_register + 1], UINT32_MAX, integer(0), 0);
        }
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (n->op == XDC_IR_CALL) {
            if (!n->name || !*n->name) {
                ok = fail(&p, (xdc_ir_id)i, "unknown callee signature");
                break;
            }
            p.explicit_hint = true;
            for (size_t j = 1; ok && j < n->input_count; j++) {
                p.call_target_demand = n->indirect_call && j + 1 == n->input_count;
                ok = require_full(&p, n->inputs[j], g->nodes[n->inputs[j]].type, 0);
                p.call_target_demand = false;
            }
            p.explicit_hint = false;
        } else if (xdc_ir_is_fp_operation(n->op)) {
            /* Rounding, status and traps make discarded FP operations roots. */
            for (size_t j = 1; ok && j < n->input_count; j++) ok = require_full(&p, n->inputs[j], g->nodes[n->inputs[j]].type, 0);
        } else if (n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE) {
            xdc_ir_type pointer = integer(g->nodes[n->inputs[1]].type.bits);
            pointer.kind = XDC_IR_POINTER;
            pointer.pointee_bits = n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
            ok = require_full(&p, n->inputs[1], pointer, 0);
            if (ok && n->op == XDC_IR_STORE) {
                bool preserved;
                ok = preserved_store(&p, (xdc_ir_id)i, &preserved);
                /* An x87 control word in a local is not modelled: whoever reads it back asks for its value there. */
                if (ok && !preserved && n->immediate != XDC_IR_STORE_CONTROL_WORD) ok = require_full(&p, n->inputs[2], integer(0), 0);
            }
        }
    }
    for (size_t i = 0; ok && i < c->argument_count; i++)
        if (p.incoming[i]) {
            /* Ghidra sizes an inferred formal by the bits its uses demand. */
            unsigned width = 8;
            while (width < 64 && (p.incoming[i] & ~xdc_pc_width_mask(width))) width = width == 8 ? 16 : width == 16 ? 32 : 64;
            xdc_ir_type type = integer(width);
            bool have = false;
            uint64_t hints = p.type_hints[i], explicit_hints = 0;
            for (unsigned key = 1; key < 37; key++)
                if ((p.explicit_hints[i] & (UINT64_C(1) << key)) && !(p.incoming[i] & ~xdc_pc_width_mask(key_type(key).bits))) explicit_hints |= UINT64_C(1) << key;
            if (explicit_hints) hints = explicit_hints;
            for (unsigned key = 1; key < 37; key++)
                if (hints & (UINT64_C(1) << key)) {
                    xdc_ir_type hint = key_type(key);
                    if (p.incoming[i] & ~xdc_pc_width_mask(hint.bits)) continue;
                    if (!have) {
                        type = hint;
                        have = true;
                    } else if ((c->settled || c->mixed_arguments || ((c->plain_arguments || c->neutral_arguments) && type.kind != XDC_IR_FLOAT && hint.kind != XDC_IR_FLOAT)) && (type.kind != hint.kind || type.bits != hint.bits)) {
                        type = integer(g->variable_bits[c->argument_registers[i]]);
                        break;
                    } else if (c->neutral_types && (type.kind != hint.kind || type.bits != hint.bits)) {
                        /* Used as an address and as a number: the number, whole. */
                        type = integer(g->variable_bits[c->argument_registers[i]] > 32 && type.bits <= 32 && hint.bits <= 32 ? 32 : g->variable_bits[c->argument_registers[i]]);
                        break;
                    } else if (c->word_pointer && type.bits == hint.bits && type.bits == g->variable_bits[c->argument_registers[i]] &&
                               ((type.kind == XDC_IR_POINTER && hint.kind == XDC_IR_INTEGER) || (type.kind == XDC_IR_INTEGER && hint.kind == XDC_IR_POINTER))) {
                        /* A whole register used as an address and as a number
                         * (the address of the result, handed back): one value,
                         * declared as the integer; the uses cast it. */
                        type = integer(type.bits);
                        break;
                    } else if (type.kind != hint.kind || type.bits != hint.bits) {
                        ok = fail(&p, g->initial[c->argument_registers[i]], "conflicting argument type demands");
                        break;
                    } else if (type.kind == XDC_IR_POINTER && (type.pointee_bits != hint.pointee_bits || type.pointee_signed != hint.pointee_signed)) {
                        type.pointee_bits = 0;
                        type.pointee_signed = false;
                    } else type.is_signed = type.is_signed && hint.is_signed;
                }
            if (ok && !have && type.kind == XDC_IR_INTEGER && (p.arithmetic_use & (1u << i))) type.is_signed = true;
            /* Extension interpretations do not widen a formal beyond its demand. */
            if (ok && !explicit_hints && type.kind == XDC_IR_INTEGER && width < type.bits) type.bits = width;
            /* A declared integer formal settles neutral integer interpretations,
             * such as the signedness used by an extending instruction. It does
             * not erase an independently demanded pointer representation. */
            for (unsigned key = 1; ok && explicit_hints && !c->settled && !c->mixed_arguments && !c->neutral_types && key < 37; key++)
                if (p.type_hints[i] & (UINT64_C(1) << key)) {
                    xdc_ir_type hint = key_type(key);
                    if ((p.incoming[i] & ~xdc_pc_width_mask(hint.bits)) || type.kind == hint.kind) continue;
                    if ((c->plain_arguments || c->neutral_arguments) && type.kind != XDC_IR_FLOAT && hint.kind != XDC_IR_FLOAT) type = integer(g->variable_bits[c->argument_registers[i]]);
                    else
                        ok = fail(&p, g->initial[c->argument_registers[i]], "conflicting argument type demands");
                }
            if (ok && result->parameter_count == 8) ok = fail(&p, XDC_IR_NONE, "inferred parameter list exceeds eight registers");
            if (ok) result->parameters[result->parameter_count++] = (xdc_signature_parameter){c->argument_registers[i], type, p.incoming[i]};
        }
    xdc_memory_free(&p.memory);
    free(p.seen);
    free(p.hints);
    free(p.explicit_seen);
    free(p.return_state);
    free(p.void_kill);
    free(p.spilled);
    return ok;
}

bool xdc_signature_infer(const xdc_ir_graph *g, const xdc_signature_contract *c, xdc_signature *result)
{
    return signature_infer(g, c, NULL, true, result);
}
bool xdc_signature_infer_fp_return(const xdc_ir_graph *g, const xdc_signature_contract *c, xdc_ir_type type, xdc_signature *result)
{
    return signature_infer(g, c, &type, false, result);
}
bool xdc_signature_infer_fp_chosen(const xdc_ir_graph *g, const xdc_signature_contract *c, xdc_ir_type type, xdc_signature *result)
{
    return signature_infer(g, c, &type, true, result);
}
bool xdc_value_destroyed(const xdc_ir_graph *g, xdc_memory *memory, xdc_ir_id value, bool *destroyed)
{
    enum { MOST = 512 };
    struct {
        xdc_ir_id id;
        uint64_t bits;
    } queue[MOST];
    size_t count = 0;
    *destroyed = false;
    value = xdc_ir_resolve(g, value);
    if (value >= g->node_count) return false;
    queue[count].id = value;
    queue[count++].bits = xdc_pc_width_mask(g->nodes[value].type.bits);
    for (size_t head = 0; head < count; head++) {
        const xdc_ir_id at = queue[head].id;
        const xdc_ir_node *n = g->nodes + at;
        const uint64_t bits = queue[head].bits & ~n->facts.known;
        struct {
            xdc_ir_id id;
            uint64_t bits;
        } from[8];
        size_t from_count = 0, plain = n->input_count;
        if (!bits || n->op == XDC_IR_CALL) continue;
        if (n->op == XDC_IR_UNDEFINED) {
            bool incoming = false;
            for (size_t v = 0; !incoming && v < g->variable_count; v++) incoming = g->initial[v] == at;
            if (incoming) continue;
            *destroyed = true;
            return true;
        }
        if (n->op == XDC_IR_LOAD) {
            xdc_memory_proof proof;
            plain = 0;
            if (!xdc_memory_load(memory, at, &proof)) return false;
            if (proof.forwarded_value != XDC_IR_NONE) from[from_count].id = proof.forwarded_value, from[from_count++].bits = bits << proof.forwarded_bit_offset;
            else
                for (unsigned i = 0; i < n->type.bits / 8 && i < 8; i++)
                    if (proof.bytes[i].source != XDC_IR_NONE && (bits >> 8 * i & 255)) from[from_count].id = proof.bytes[i].source, from[from_count++].bits = (bits >> 8 * i & 255) << 8 * proof.bytes[i].byte_offset;
        } else if (n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || (n->op == XDC_IR_EXTRACT && n->immediate < 64)) {
            plain = 0;
            from[from_count].id = n->inputs[0], from[from_count++].bits = n->op == XDC_IR_EXTRACT ? bits << n->immediate : bits;
        } else if (n->op == XDC_IR_INSERT && n->immediate < 64) {
            const uint64_t inside = xdc_pc_width_mask(g->nodes[n->inputs[1]].type.bits) << n->immediate;
            plain = 0;
            from[from_count].id = n->inputs[0], from[from_count++].bits = bits & ~inside;
            from[from_count].id = n->inputs[1], from[from_count++].bits = (bits & inside) >> n->immediate;
        }
        for (size_t i = 0; i < from_count + plain; i++) {
            const xdc_ir_id next = xdc_ir_resolve(g, plain ? n->inputs[i] : from[i].id);
            if (next >= g->node_count) return false;
            if (g->nodes[next].type.kind == XDC_IR_MEMORY) continue;
            const uint64_t wanted = (plain ? n->op == XDC_IR_PHI ? bits : UINT64_MAX : from[i].bits) & xdc_pc_width_mask(g->nodes[next].type.bits);
            uint64_t known = 0;
            for (size_t k = 0; k < count; k++)
                if (queue[k].id == next) known |= queue[k].bits;
            if (!(wanted & ~known)) continue;
            if (count == MOST) return false;
            queue[count].id = next;
            queue[count++].bits = wanted & ~known;
        }
    }
    return true;
}
