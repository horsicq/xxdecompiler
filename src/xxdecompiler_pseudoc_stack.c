/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_stack.h"
#include "xxdecompiler_pseudoc_intrinsic.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct stack_affine {
    unsigned char state;
    bool based;
    uint64_t offset;
} stack_affine;
enum {
    STACK_UNREACHED,
    STACK_AFFINE,
    STACK_UNKNOWN
};
typedef struct stack_analysis {
    const xdc_ir_graph *graph;
    xdc_stack_contract contract;
    xdc_stack_proof *proof;
    stack_affine *values;
    bool *dynamic;
    xdc_memory memory;
    size_t remaining;
    const char *error;
} stack_analysis;
static bool stack_error(stack_analysis *a, const char *message)
{
    if (!a->error) a->error = message;
    return false;
}
static bool stack_step(stack_analysis *a)
{
    if (!a->remaining) return stack_error(a, "stack proof work limit exceeded");
    a->remaining--;
    return true;
}
static bool stack_reachable(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    return n->block == XDC_IR_NONE || g->blocks[n->block].reachable;
}
static bool stack_phi_input(const xdc_ir_graph *g, const xdc_ir_node *n, size_t i)
{
    if (n->block == 0 && !i) return true;
    const xdc_ir_block *b = g->blocks + n->block;
    size_t p = i - (n->block == 0);
    return p < b->predecessor_count && g->blocks[b->predecessors[p]].reachable;
}
static bool stack_constant(const xdc_ir_graph *g, xdc_ir_id id, unsigned bits, uint64_t *value)
{
    xdc_pc_bitvector f = g->nodes[id].facts;
    if (f.width != bits || !xdc_pc_bits_constant(f)) return false;
    *value = f.value;
    return true;
}
static stack_affine stack_eval(stack_analysis *a, xdc_ir_id id)
{
    const xdc_ir_graph *g = a->graph;
    const xdc_ir_node *n = g->nodes + id;
    stack_affine out = {STACK_UNKNOWN, false, 0};
    uint64_t constant = 0, mask = xdc_pc_width_mask(a->contract.address_bits);
    if (id == a->proof->root) return (stack_affine){STACK_AFFINE, true, 0};
    if (n->op == XDC_IR_PHI) {
        out.state = STACK_UNREACHED;
        for (size_t i = 0; i < n->input_count; i++)
            if (stack_phi_input(g, n, i)) {
                stack_affine from = a->values[n->inputs[i]];
                out.based |= from.based;
                if (!from.state) continue;
                if (!out.state) {
                    out.state = from.state;
                    out.offset = from.offset;
                } else if (out.state != STACK_AFFINE || from.state != STACK_AFFINE || out.offset != from.offset) {
                    out.state = STACK_UNKNOWN;
                    out.offset = 0;
                }
            }
        return out;
    }
    /* A load's address is not provenance for its loaded scalar value. Unknown
     * loaded pointers remain unclassified and are handled by alias analysis. */
    if (n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL || n->type.kind == XDC_IR_MEMORY) return out;
    if (n->op == XDC_IR_STACK_ADDRESS) {
        out.based = true;
        return out;
    }
    for (size_t i = 0; i < n->input_count; i++) out.based |= a->values[n->inputs[i]].based;
    if (n->type.bits != a->contract.address_bits) return out;
    if ((n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) && n->input_count == 1 &&
        g->nodes[n->inputs[0]].type.bits == n->type.bits)
        return a->values[n->inputs[0]];
    if ((n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) && n->input_count == 2) {
        stack_affine base = a->values[n->inputs[0]];
        if (stack_constant(g, n->inputs[1], n->type.bits, &constant)) {
            if (base.state == STACK_UNREACHED) return (stack_affine){STACK_UNREACHED, out.based, 0};
            if (base.state == STACK_AFFINE) return (stack_affine){STACK_AFFINE, true, (n->op == XDC_IR_ADD ? base.offset + constant : base.offset - constant) & mask};
        } else if (n->op == XDC_IR_ADD && stack_constant(g, n->inputs[0], n->type.bits, &constant)) {
            base = a->values[n->inputs[1]];
            if (base.state == STACK_UNREACHED) return (stack_affine){STACK_UNREACHED, out.based, 0};
            if (base.state == STACK_AFFINE) return (stack_affine){STACK_AFFINE, true, (base.offset + constant) & mask};
        }
    }
    if (n->op == XDC_IR_SELECT && n->input_count == 3) {
        if (stack_constant(g, n->inputs[0], 1, &constant)) return a->values[n->inputs[constant ? 1 : 2]];
        stack_affine yes = a->values[n->inputs[1]], no = a->values[n->inputs[2]];
        if (!yes.state || !no.state) return (stack_affine){STACK_UNREACHED, out.based, 0};
        if (yes.state == STACK_AFFINE && no.state == STACK_AFFINE && yes.offset == no.offset && g->nodes[n->inputs[0]].facts.defined == 1) return yes;
    }
    return out;
}
/* 1: exactly one affine stack term (offset set), 0: no stack provenance,
 * -1: anything else (mixed, multiple bases, unknown stack derivation). */
static int stack_indexed(const stack_analysis *a, xdc_ir_id id, uint64_t *offset, unsigned depth)
{
    const xdc_ir_graph *g = a->graph;
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count || depth > 16) return -1;
    stack_affine v = a->values[id];
    if (!v.based) return 0;
    if (v.state == STACK_AFFINE) {
        *offset = v.offset;
        return 1;
    }
    const xdc_ir_node *n = g->nodes + id;
    if (n->op == XDC_IR_ADD && n->input_count == 2 && n->type.bits == a->contract.address_bits) {
        uint64_t left = 0, right = 0;
        int l = stack_indexed(a, n->inputs[0], &left, depth + 1), r = stack_indexed(a, n->inputs[1], &right, depth + 1);
        if (l < 0 || r < 0 || l + r != 1) return -1;
        *offset = l ? left : right;
        return 1;
    }
    if (n->op == XDC_IR_SUB && n->input_count == 2 && n->type.bits == a->contract.address_bits) {
        const xdc_ir_id base_id = xdc_ir_resolve(g, n->inputs[0]);
        uint64_t right = 0;
        if (base_id >= g->node_count || !a->values[base_id].based || a->values[base_id].state != STACK_AFFINE ||
            stack_indexed(a, n->inputs[1], &right, depth + 1) != 0)
            return -1;
        *offset = a->values[base_id].offset;
        return 1;
    }
    /* A pointer induction: every input is the same frame address or this PHI
     * plus a value without stack provenance (C object model: it stays an
     * index into the object at that address). */
    if (n->op == XDC_IR_PHI && n->type.bits == a->contract.address_bits) {
        bool anchored = false;
        uint64_t anchor = 0;
        for (size_t i = 0; i < n->input_count; i++) {
            xdc_ir_id in = xdc_ir_resolve(g, n->inputs[i]);
            if (in >= g->node_count) return -1;
            stack_affine v = a->values[in];
            if (v.based && v.state == STACK_AFFINE) {
                if (anchored && anchor != v.offset) return -1;
                anchored = true;
                anchor = v.offset;
                continue;
            }
            const xdc_ir_node *step = g->nodes + in;
            /* An 8-bit processor's loop that starts at an element: the same object at an index. */
            const bool stepped = (step->op == XDC_IR_ADD || step->op == XDC_IR_SUB) && step->input_count == 2 &&
                                 (xdc_ir_resolve(g, step->inputs[0]) == id || (step->op == XDC_IR_ADD && xdc_ir_resolve(g, step->inputs[1]) == id));
            uint64_t start = 0;
            if (g->window16 && !stepped && depth < 8) {
                if (stack_indexed(a, in, &start, depth + 1) != 1 || (anchored && anchor != start)) return -1;
                anchored = true;
                anchor = start;
                continue;
            }
            if ((step->op != XDC_IR_ADD && step->op != XDC_IR_SUB) || step->input_count != 2) return -1;
            unsigned self = xdc_ir_resolve(g, step->inputs[0]) == id ? 0 : (step->op == XDC_IR_ADD && xdc_ir_resolve(g, step->inputs[1]) == id) ? 1 : 2;
            if (self == 2) {
                /* The start is itself one frame address plus an index (LEA
                 * EAX,[ESP+ESI+11]): by the same rule an address into the
                 * object at that frame address. */
                uint64_t start = 0;
                if (step->op != XDC_IR_ADD || step->block == n->block || stack_indexed(a, in, &start, depth + 1) != 1 || (anchored && anchor != start)) return -1;
                anchored = true;
                anchor = start;
                continue;
            }
            if (a->values[xdc_ir_resolve(g, step->inputs[self ^ 1])].based) return -1;
        }
        if (!anchored) return -1;
        *offset = anchor;
        return 1;
    }
    return -1;
}
static bool stack_values(stack_analysis *a)
{
    bool changed = true;
    const xdc_ir_graph *g = a->graph;
    while (changed) {
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (!stack_reachable(g, n)) continue;
            if (!stack_step(a)) return false;
            /* The allocated range is separate from the fixed frame. Follow
             * copies, indices and joins of its address until SP is restored. */
            if (a->dynamic && !a->dynamic[i] && n->type.bits == 64 && n->op != XDC_IR_LOAD && n->op != XDC_IR_CALL && n->type.kind != XDC_IR_MEMORY)
                for (size_t j = 0; j < n->input_count; ++j) {
                    if (!stack_step(a)) return false;
                    if ((n->op != XDC_IR_PHI || stack_phi_input(g, n, j)) && a->dynamic[n->inputs[j]]) {
                        a->dynamic[i] = changed = true;
                        break;
                    }
                }
            stack_affine old = a->values[i], value = stack_eval(a, (xdc_ir_id)i);
            if (old.state != value.state || old.based != value.based || old.offset != value.offset) {
                a->values[i] = value;
                changed = true;
            }
        }
    }
    return true;
}
/* A copy or ADD #0 committing a register value to SP. */
static xdc_ir_id stack_copy(const xdc_ir_graph *g, xdc_ir_id id)
{
    id = xdc_ir_resolve(g, id);
    for (unsigned i = 0; i < 8 && id < g->node_count; ++i) {
        const xdc_ir_node *n = g->nodes + id;
        uint64_t c;
        if (n->op != XDC_IR_COPY && !(n->op == XDC_IR_ADD && stack_constant(g, n->inputs[1], 64, &c) && !c)) break;
        id = xdc_ir_resolve(g, n->inputs[0]);
    }
    return id;
}
/* A Win64 caller may reserve the fixed home space immediately before
 * the call, after the dynamic allocation. Recognize only one exact
 * adjustment of the original allocation, never an arbitrary SP write. */
typedef enum dynamic_position { STACK_FIXED, STACK_ARRAY, STACK_OUTGOING } dynamic_position;
static dynamic_position stack_position(const xdc_ir_graph *g, const xdc_stack_contract *c, xdc_ir_id allocation, xdc_ir_id value)
{
    xdc_ir_id id = stack_copy(g, value);
    if (id == allocation) return STACK_ARRAY;
    if (c->home_bytes != 32 || id >= g->node_count) return STACK_FIXED;
    const xdc_ir_node *n = g->nodes + id;
    uint64_t delta;
    if ((n->op != XDC_IR_SUB && n->op != XDC_IR_ADD) || n->type.bits != 64 || stack_copy(g, n->inputs[0]) != allocation ||
        !stack_constant(g, n->inputs[1], 64, &delta)) return STACK_FIXED;
    return (n->op == XDC_IR_SUB ? delta : 0 - delta) == c->home_bytes ? STACK_OUTGOING : STACK_FIXED;
}
/* Separate a single compiler allocation from the fixed frame. Recognize
 * SP - ((bytes + 15) & -16) committed to SP, then restored from a fixed
 * anchor. Only that exact SP value can stand below the fixed frame and
 * the ordinary analysis must still prove all static depths and returns. */
bool xdc_stack_alloca(xdc_ir_graph *g, xdc_stack_contract *c)
{
    if (c->address_bits != 64 || (c->home_bytes && c->home_bytes != 32) || !g->finalized) return true;
    const unsigned sp = c->sp_variable;
    xdc_ir_id allocation = XDC_IR_NONE, base = XDC_IR_NONE;
    for (size_t i = 0; i < g->block_count; ++i) {
        const xdc_ir_block *b = g->blocks + i;
        if (!b->reachable || b->entry[sp] == b->output[sp]) continue;
        const xdc_ir_id out = stack_copy(g, b->output[sp]);
        if (out >= g->node_count) return true;
        const xdc_ir_node *sub = g->nodes + out;
        if (sub->op != XDC_IR_SUB || sub->type.bits != 64 || sub->block == XDC_IR_NONE ||
            stack_copy(g, sub->inputs[0]) != stack_copy(g, b->entry[sp])) continue;
        const xdc_ir_node *mask = g->nodes + xdc_ir_resolve(g, sub->inputs[1]);
        uint64_t bits;
        if (mask->op != XDC_IR_AND || !stack_constant(g, mask->inputs[1], 64, &bits) || bits != UINT64_MAX - 15) continue;
        const xdc_ir_node *round = g->nodes + xdc_ir_resolve(g, mask->inputs[0]);
        /* LEA can put the displacement before the scaled index. */
        if (round->op != XDC_IR_ADD) continue;
        unsigned constant = stack_constant(g, round->inputs[1], 64, &bits) ? 1 : 0;
        if (!stack_constant(g, round->inputs[constant], 64, &bits) || bits != 15 ||
            stack_constant(g, round->inputs[constant ^ 1], 64, &bits)) continue;
        if (allocation != XDC_IR_NONE) return true;
        allocation = out;
        base = b->entry[sp];
    }
    if (allocation == XDC_IR_NONE) return true;
    bool restored = false;
    for (size_t i = 0; i < g->block_count; ++i) {
        const xdc_ir_block *b = g->blocks + i;
        if (!b->reachable) continue;
        const bool active = stack_position(g, c, allocation, b->output[sp]) != STACK_FIXED;
        if (b->terminator == XDC_IR_RETURN && active) return true;
        if (!active && stack_position(g, c, allocation, b->entry[sp]) != STACK_FIXED) restored = true;
    }
    if (!restored) return true;
    xdc_ir_node *n = g->nodes + allocation;
    n->op = XDC_IR_CALL;
    /* Win64 keeps the outgoing argument area below the array. Preserve
     * those bytes because the array address can be SP + home_bytes. */
    n->intrinsic = c->home_bytes ? XDC_INTRINSIC_ALLOCA_WIN64 : XDC_INTRINSIC_ALLOCA;
    n->immediate = XDC_INTRINSIC_ADDRESS + n->intrinsic;
    n->inputs[0] = g->blocks[n->block].entry[c->memory_variable];
    n->type.kind = XDC_IR_POINTER;
    c->dynamic_sp = allocation;
    c->dynamic_base = base;
    c->unbalanced_returns = false;
    return xdc_ir_name(g, allocation, xdc_intrinsic_name(n->intrinsic)) && xdc_ir_refresh(g);
}
static bool stack_depth(stack_analysis *a, xdc_ir_id value, uint64_t *depth)
{
    uint64_t outgoing = 0;
    if (a->contract.dynamic_sp) {
        dynamic_position position = stack_position(a->graph, &a->contract, a->contract.dynamic_sp, value);
        if (position != STACK_FIXED) value = a->contract.dynamic_base;
        if (position == STACK_OUTGOING) outgoing = a->contract.home_bytes;
    }
    stack_affine f = a->values[value];
    unsigned bits = a->contract.address_bits;
    if (f.state != STACK_AFFINE) return stack_error(a, "SP is not a proven incoming-stack offset");
    if (f.offset && !(f.offset & (UINT64_C(1) << (bits - 1)))) return stack_error(a, "SP moves above its incoming value");
    *depth = ((0 - f.offset) & xdc_pc_width_mask(bits)) + outgoing;
    return *depth <= a->contract.max_frame_bytes || stack_error(a, "stack allocation exceeds the proven frame bound");
}
/* A conditional pointer directly selects one of two named stack slots.
 * Check both against the caller's object contract before recording their
 * enclosing span for alias and return-address checks. */
static bool stack_selected_slots(const stack_analysis *a, const xdc_ir_node *n, xdc_stack_access *access)
{
    const xdc_ir_graph *g = a->graph;
    const unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
    if (bits != 32 || a->contract.address_bits != 32 || !a->contract.defer_indexed) return false;
    const xdc_ir_node *choice = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
    uint64_t delta = 0;
    if (choice->op == XDC_IR_ADD && stack_constant(g, choice->inputs[1], 32, &delta) && !delta)
        choice = g->nodes + xdc_ir_resolve(g, choice->inputs[0]);
    if (choice->op != XDC_IR_SELECT || choice->input_count != 3) return false;
    uint64_t low = UINT32_MAX, high = 0;
    for (size_t j = 1; j <= 2; j++) {
        const stack_affine arm = a->values[choice->inputs[j]];
        if (arm.state != STACK_AFFINE || arm.offset < 4 || arm.offset > 64 || (arm.offset & 3)) return false;
        size_t k = 0;
        while (k < a->contract.object_count && (a->contract.objects[k].offset != arm.offset || a->contract.objects[k].size != 4)) k++;
        if (k == a->contract.object_count) return false;
        if (arm.offset < low) low = arm.offset;
        if (arm.offset > high) high = arm.offset;
    }
    *access = (xdc_stack_access){false, 0, 0, 0, true, low, high - low + 4};
    return true;
}
static bool stack_scalar_location(const stack_analysis *a, uint64_t base, uint64_t active, bool *own)
{
    const unsigned bits = a->contract.address_bits, bytes = bits / 8;
    if (base % bytes || !base) return false;
    const uint64_t depth = (0 - base) & xdc_pc_width_mask(bits);
    *own = depth >= bytes && depth <= a->contract.max_frame_bytes && (depth <= active || depth - active <= a->contract.redzone_bytes);
    if (bits == 64 && a->contract.home_bytes == 32 && base >= 8 && base <= 32) *own = true;
    if (*own) return true;
    for (size_t i = 0; i < a->contract.object_count; ++i)
        if (a->contract.objects[i].offset == base && a->contract.objects[i].size == bytes) return true;
    return false;
}

/* A pointer-sized lvalue can alternate between one known frame slot and
 * the caller's objects. Follow only copies and exact choices: an offset
 * addition on either path would require an array proof. The cycle itself
 * supplies no anchor. */
static bool stack_scalar_choice(stack_analysis *a, const xdc_ir_node *access, uint64_t active, xdc_stack_access *out)
{
    const xdc_ir_graph *g = a->graph;
    const unsigned bits = a->contract.address_bits;
    if (!g->external_objects || !a->contract.return_address || !a->contract.defer_indexed || !a->memory.graph || (bits != 64 && bits != 32)) return false;
    if ((access->op == XDC_IR_LOAD ? access->type.bits : g->nodes[access->inputs[2]].type.bits) != bits) return false;
    xdc_ir_id pending[64], seen[64];
    unsigned count = 0, used = 0;
    bool local = false, foreign = false;
    uint64_t base = 0;
    pending[count++] = access->inputs[1];
    while (count) {
        const xdc_ir_id id = xdc_ir_resolve(g, pending[--count]);
        if (id >= g->node_count || !stack_step(a)) return false;
        unsigned j = 0;
        while (j < used && seen[j] != id) ++j;
        if (j < used) continue;
        if (used == 64) return false;
        seen[used++] = id;
        const xdc_ir_node *n = g->nodes + id;
        if (n->type.bits != bits) return false;
        const stack_affine arm = a->values[id];
        if (arm.state == STACK_AFFINE) {
            if (local && base != arm.offset) return false;
            local = true;
            base = arm.offset;
        } else if (!arm.based) {
            if (!xdc_memory_foreign_pointer(&a->memory, id)) return false;
            foreign = true;
        } else if (n->op == XDC_IR_PHI || n->op == XDC_IR_SELECT) {
            for (size_t i = n->op == XDC_IR_SELECT; i < n->input_count; i++) {
                if (n->op == XDC_IR_PHI && !stack_phi_input(g, n, i)) continue;
                if (count == 64) return false;
                pending[count++] = n->inputs[i];
            }
        } else {
            uint64_t delta = 0;
            if (n->op == XDC_IR_COPY || (n->op == XDC_IR_ADD && stack_constant(g, n->inputs[1], bits, &delta) && !delta))
                pending[count++] = n->inputs[0];
            else return false;
        }
    }
    bool own;
    if (!local || !foreign || !stack_scalar_location(a, base, active, &own)) return false;
    *out = (xdc_stack_access){false, 0, 0, 0, true, base, bits / 8, own};
    return true;
}

/* An inline buffer and an external allocation may share a pointer. Keep
 * the choice in the IR. Only its local arm contributes a frame object,
 * which the caller must still recover and validate as for other indices. */
static bool stack_local_or_external(stack_analysis *a, const xdc_ir_node *access, uint64_t active, uint64_t *base)
{
    const xdc_ir_graph *g = a->graph;
    if (!g->external_objects || a->contract.address_bits != 64 || !a->memory.graph) return false;
    const unsigned bits = access->op == XDC_IR_LOAD ? access->type.bits : g->nodes[access->inputs[2]].type.bits;
    if (!bits || bits > 64 || bits % 8) return false;
    xdc_ir_id id = access->inputs[1];
    for (unsigned depth = 0; depth < 16; depth++) {
        id = xdc_ir_resolve(g, id);
        if (id >= g->node_count) return false;
        const xdc_ir_node *n = g->nodes + id;
        if (n->type.bits != 64) return false;
        if (n->op == XDC_IR_ADD && n->input_count == 2) {
            /* The index itself must not contain a second frame address. */
            const unsigned index = a->values[n->inputs[0]].based ? 1 : 0;
            if (a->values[n->inputs[index]].based || !xdc_memory_foreign_pointer(&a->memory, n->inputs[index])) return false;
            id = n->inputs[index ^ 1];
            continue;
        }
        if (n->op != XDC_IR_PHI && !(n->op == XDC_IR_SELECT && n->input_count == 3)) return false;
        bool local = false, external = false;
        for (size_t i = n->op == XDC_IR_SELECT ? 1 : 0; i < n->input_count; i++) {
            if (!stack_step(a)) return false;
            const xdc_ir_id in = xdc_ir_resolve(g, n->inputs[i]);
            if (in >= g->node_count || g->nodes[in].type.bits != 64) return false;
            const stack_affine arm = a->values[in];
            if (arm.based) {
                if (arm.state != STACK_AFFINE || 0 - arm.offset < bits / 8 || 0 - arm.offset > active || (local && *base != arm.offset)) return false;
                *base = arm.offset;
                local = true;
            } else {
                if (!xdc_memory_foreign_pointer(&a->memory, in)) return false;
                external = true;
            }
        }
        return local && external;
    }
    return false;
}
static xdc_ir_id scalar_value(const xdc_ir_graph *g, xdc_ir_id id, unsigned bits)
{
    for (unsigned i = 0; i < 16; ++i) {
        id = xdc_ir_resolve(g, id);
        if (id >= g->node_count || g->nodes[id].type.bits != bits) return XDC_IR_NONE;
        const xdc_ir_node *n = g->nodes + id;
        uint64_t delta = 0;
        if (n->op != XDC_IR_COPY && !(n->op == XDC_IR_ADD && stack_constant(g, n->inputs[1], bits, &delta) && !delta)) return id;
        id = n->inputs[0];
    }
    return XDC_IR_NONE;
}
static xdc_ir_id scalar_read(const xdc_ir_graph *g, xdc_ir_id id, unsigned bits)
{
    const xdc_ir_id read = scalar_value(g, id, bits);
    if (read >= g->node_count || g->nodes[read].op != XDC_IR_LOAD || g->nodes[read].effects != XDC_IR_EFFECT_READ) return XDC_IR_NONE;
    return read;
}
/* A value stored through the selected address, or a new address stored
 * into the cursor, must not carry a second frame address. A load through
 * the cursor itself gets either the original word or another such value.
 * The caller separately checks all stores to both slots. */
static bool nonframe_word(stack_analysis *a, xdc_ir_id id, uint64_t slot, unsigned depth)
{
    const unsigned bits = a->contract.address_bits;
    const xdc_ir_graph *g = a->graph;
    id = scalar_value(g, id, bits);
    if (depth > 12 || id == XDC_IR_NONE || a->values[id].based) return false;
    const xdc_ir_node *n = g->nodes + id;
    if (n->op == XDC_IR_PARAMETER || n->op == XDC_IR_CONSTANT) return true;
    if (n->op == XDC_IR_UNDEFINED) {
        for (size_t i = 0; i < 16 && i < g->variable_count; i++)
            if (g->initial[i] == id) return true;
        return false;
    }
    if (n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) {
        uint64_t delta = 0;
        return stack_constant(g, n->inputs[1], bits, &delta) && nonframe_word(a, n->inputs[0], slot, depth + 1);
    }
    if (n->op != XDC_IR_LOAD || n->effects != XDC_IR_EFFECT_READ) return false;
    const xdc_stack_access *direct = a->proof->accesses + id;
    if (direct->indexed && a->values[n->inputs[1]].state == STACK_AFFINE && direct->object_offset >= bits / 8 &&
        direct->object_size == bits / 8 && !(direct->object_offset >> (bits - 1))) return true;
    if (direct->allocated) {
        /* A separate spill of an incoming value, before the address was
         * ever taken. Never treat a reload of the cursor itself as foreign. */
        const uint64_t mask = xdc_pc_width_mask(bits);
        if (direct->offset == slot || depth > 3 || g->node_count > a->remaining) return false;
        a->remaining -= g->node_count;
        const xdc_ir_node *definition = NULL;
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_stack_access *at = a->proof->accesses + i;
            const xdc_ir_node *store = g->nodes + i;
            if (store->op != XDC_IR_STORE || !at->allocated ||
                (((at->offset - direct->offset) & mask) >= direct->bytes && ((direct->offset - at->offset) & mask) >= at->bytes)) continue;
            if (definition || at->offset != direct->offset || at->bytes != direct->bytes || !xdc_ir_dominates(g, store->block, n->block)) return false;
            definition = store;
        }
        if (!definition) return false;
        const xdc_ir_id value = scalar_value(g, definition->inputs[2], bits);
        return value != XDC_IR_NONE && (g->nodes[value].op == XDC_IR_PARAMETER || g->nodes[value].op == XDC_IR_UNDEFINED) &&
               nonframe_word(a, value, slot, depth + 1);
    }
    const xdc_ir_id read = scalar_read(g, n->inputs[1], bits);
    if (read != XDC_IR_NONE && a->proof->accesses[read].allocated && a->proof->accesses[read].offset == slot) return true;
    return nonframe_word(a, n->inputs[1], slot, depth + 1);
}
/* A spilled cursor into a chain of pointer-sized links. Its first value
 * is one fixed slot's address. Advancing loads the link itself, which
 * points outside this frame. Other writes must be disjoint or replace
 * the link with a value that does not carry a second frame address. */
static void stack_spilled_choice(stack_analysis *a)
{
    const xdc_ir_graph *g = a->graph;
    xdc_stack_proof *p = a->proof;
    const unsigned bits = p->address_bits, bytes = bits / 8;
    if (!g->external_objects || !a->contract.return_address || !a->contract.defer_indexed || p->call_count ||
        (bits != 64 && bits != 32) || g->node_count > a->remaining / 3) return;
    a->remaining -= 3 * g->node_count;
    const uint64_t mask = xdc_pc_width_mask(bits);
    const xdc_ir_node *init = NULL;
    const xdc_stack_access *slot = NULL;
    uint64_t base = 0;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || !stack_reachable(g, n) || !a->values[n->inputs[2]].based) continue;
        if (init || !p->accesses[i].allocated || p->accesses[i].bytes != bytes ||
            a->values[n->inputs[2]].state != STACK_AFFINE) return;
        init = n;
        slot = p->accesses + i;
        base = a->values[n->inputs[2]].offset;
    }
    if (!init || ((slot->offset - base) & mask) < bytes || ((base - slot->offset) & mask) < bytes) return;
    const uint64_t depth = (0 - base) & mask;
    bool own;
    if (!stack_scalar_location(a, base, p->entry_bytes[init->block], &own)) return;
    bool advances = false, through = false, initialized = !own;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        const xdc_stack_access *access = p->accesses + i;
        if (n == init || !stack_reachable(g, n) || (n->op != XDC_IR_STORE && n->op != XDC_IR_LOAD)) continue;
        if (access->indexed && a->values[n->inputs[1]].state != STACK_AFFINE) return;
        const bool direct = access->allocated || access->indexed;
        const uint64_t at = access->allocated ? access->offset : a->values[n->inputs[1]].offset;
        const unsigned width = (n->op == XDC_IR_STORE ? g->nodes[n->inputs[2]].type.bits : n->type.bits) / 8;
        if (direct && (((base - at) & mask) < width || ((at - base) & mask) < bytes)) {
            if (n->op == XDC_IR_LOAD) continue;
            if (at != base || width != bytes || initialized || !xdc_ir_dominates(g, n->block, init->block) ||
                !nonframe_word(a, n->inputs[2], slot->offset, 0)) return;
            initialized = true;
            continue;
        }
        if (direct) {
            if (((slot->offset - at) & mask) >= width && ((at - slot->offset) & mask) >= bytes) continue;
            if (at != slot->offset || width != bytes) return;
            if (n->op == XDC_IR_STORE && xdc_ir_dominates(g, n->block, init->block)) continue;
            if (!xdc_ir_dominates(g, init->block, n->block)) return;
            if (n->op == XDC_IR_LOAD) continue;
        } else {
            const xdc_ir_id read = scalar_read(g, n->inputs[1], bits);
            if (read != XDC_IR_NONE && p->accesses[read].allocated && p->accesses[read].offset == slot->offset) {
                if (width != bytes || ((base >> (bits - 1)) && depth > p->entry_bytes[n->block] + a->contract.redzone_bytes)) return;
                through = true;
            } else if (n->op == XDC_IR_STORE && !nonframe_word(a, n->inputs[1], slot->offset, 0)) return;
            if (n->op == XDC_IR_LOAD) continue;
        }
        if (!nonframe_word(a, n->inputs[2], slot->offset, 0)) return;
        advances |= direct;
    }
    if (!initialized || !advances || !through) return;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (!stack_reachable(g, n) || (n->op != XDC_IR_STORE && n->op != XDC_IR_LOAD)) continue;
        xdc_stack_access *access = p->accesses + i;
        if (access->allocated && access->offset == slot->offset && access->bytes == bytes) {
            access->addressed_scalar = true;
            access->object_offset = slot->offset;
        }
        const xdc_ir_id read = scalar_read(g, n->inputs[1], bits);
        if (read != XDC_IR_NONE && p->accesses[read].allocated && p->accesses[read].offset == slot->offset)
            *access = (xdc_stack_access){false, 0, 0, 0, true, base, bytes, own};
    }
}

static bool stack_blocks(stack_analysis *a)
{
    const xdc_ir_graph *g = a->graph;
    xdc_stack_proof *p = a->proof;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (!stack_step(a)) return false;
            const xdc_ir_block *block = g->blocks + b;
            if (!stack_depth(a, block->entry[a->contract.sp_variable], p->entry_bytes + b) || !stack_depth(a, block->output[a->contract.sp_variable], p->exit_bytes + b))
                return false;
            if (p->entry_bytes[b] > p->peak_bytes) p->peak_bytes = p->entry_bytes[b];
            if (p->exit_bytes[b] > p->peak_bytes) p->peak_bytes = p->exit_bytes[b];
            if (a->dynamic && block->terminator == XDC_IR_RETURN && block->result < g->node_count && a->dynamic[block->result])
                return stack_error(a, "returning the address of dynamic stack storage");
            if (block->terminator == XDC_IR_RETURN && p->exit_bytes[b] && !a->contract.unbalanced_returns)
                return stack_error(a, "returning path does not restore incoming SP");
        }
    uint64_t common = UINT64_MAX, below = 0;
    bool home_used = false;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (!stack_step(a)) return false;
        uint32_t block = n->block;
        if (n->op != XDC_IR_PHI && (n->origin.address & a->contract.physical_address_mask) != (g->blocks[block].address & a->contract.physical_address_mask))
            return stack_error(a, "stack proof requires one atomic instruction per block");
        if (a->dynamic && (n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL) &&
            stack_position(g, &a->contract, a->contract.dynamic_sp, g->blocks[block].entry[a->contract.sp_variable]) == STACK_FIXED) {
            for (size_t j = 1; j < n->input_count; ++j)
                if (a->dynamic[n->inputs[j]]) return stack_error(a, "dynamic stack storage used outside its lifetime");
        }
        if (n->op == XDC_IR_CALL && !n->intrinsic) { /* An intrinsic is one instruction, which leaves the stack alone. */
            if (p->entry_bytes[block] != p->exit_bytes[block] && !(a->contract.reuse_storage && p->exit_bytes[block] < p->entry_bytes[block])) return stack_error(a, "call and SP write share one instruction block");
            if (a->contract.tail_calls && !p->entry_bytes[block] && !p->exit_bytes[block] && g->blocks[block].terminator == XDC_IR_RETURN) continue;
            if (p->entry_bytes[block] < common) common = p->entry_bytes[block];
            p->call_count++;
        }
        if (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) continue;
        stack_affine address = a->values[n->inputs[1]];
        /* A stack index can be a constant spilled into another slot. Ask
         * memory SSA without assuming any private frame yet. Only an exact
         * result on the same incoming SP goes through the usual scalar
         * bounds and lifetime checks. */
        if (address.state != STACK_AFFINE && address.based && a->contract.defer_indexed) {
            xdc_memory_address resolved;
            if ((!a->memory.graph && !xdc_memory_init(&a->memory, g, NULL, 0, 0)) ||
                !xdc_memory_resolve_address(&a->memory, n->inputs[1], &resolved))
                return stack_error(a, a->memory.error ? a->memory.error : "stack index proof failed");
            if (resolved.kind == XDC_MEMORY_STACK_RELATIVE && resolved.base == p->root && resolved.bits == a->contract.address_bits)
                address = (stack_affine){STACK_AFFINE, true, resolved.offset};
        }
        if (address.state != STACK_AFFINE && address.based && stack_selected_slots(a, n, p->accesses + i)) continue;
        if (address.state != STACK_AFFINE && address.based && stack_scalar_choice(a, n, p->entry_bytes[block], p->accesses + i)) {
            if (p->accesses[i].addressed_scalar) {
                const uint64_t offset = p->accesses[i].object_offset;
                if (offset <= 32) home_used = true;
                if (a->contract.redzone_bytes && 0 - offset > p->entry_bytes[block] && (offset >> 63)) {
                    p->uses_redzone = true;
                    if (0 - offset > below) below = 0 - offset;
                }
            }
            continue;
        }
        if (address.state != STACK_AFFINE) {
            uint64_t base = 0;
            bool indexed = false;
            /* A conditional pointer into two argument homes stays in the
             * home area. Prove the whole access on each arm separately. */
            if (address.based && a->contract.defer_indexed && a->contract.address_bits == 64 && a->contract.home_bytes == 32) {
                const xdc_ir_node *choice = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
                uint64_t delta = 0;
                if (choice->op == XDC_IR_ADD && stack_constant(g, choice->inputs[1], 64, &delta) && !delta)
                    choice = g->nodes + xdc_ir_resolve(g, choice->inputs[0]);
                const unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
                if (choice->op == XDC_IR_SELECT && choice->input_count == 3 && bits && bits <= 64 && !(bits % 8)) {
                    const stack_affine one = a->values[choice->inputs[1]], two = a->values[choice->inputs[2]];
                    if (one.state == STACK_AFFINE && two.state == STACK_AFFINE && one.offset >= 8 && two.offset >= 8 &&
                        one.offset <= 32 && two.offset <= 32 && !((one.offset | two.offset) & 7)) {
                        p->accesses[i] = (xdc_stack_access){false, 0, 0, 0, true, 8, 32};
                        home_used = true;
                        continue;
                    }
                }
            }
            if (address.based && stack_indexed(a, n->inputs[1], &base, 0) == 1)
                for (size_t k = 0; k < a->contract.object_count && !indexed; k++) {
                    const xdc_ir_object *object = a->contract.objects + k;
                    uint64_t delta = (base - object->offset) & xdc_pc_width_mask(a->contract.address_bits);
                    if (delta < object->size) {
                        p->accesses[i] = (xdc_stack_access){false, 0, 0, 0, true, object->offset, object->size};
                        indexed = true;
                    }
                }
            if (address.based && !indexed && a->contract.defer_indexed &&
                (stack_indexed(a, n->inputs[1], &base, 0) == 1 || stack_local_or_external(a, n, p->entry_bytes[block], &base))) {
                /* A leaf array may have no fixed-address accesses at all.
                 * Include its base in the same red-zone accounting as a
                 * scalar so that object recovery can see the reserved bytes. */
                if (a->contract.redzone_bytes && !a->contract.redzone_calls && (base >> 63)) {
                    const uint64_t depth = 0 - base;
                    const uint64_t active = p->entry_bytes[block] > p->exit_bytes[block] ? p->entry_bytes[block] : p->exit_bytes[block];
                    if (depth > active && depth - active <= a->contract.redzone_bytes) p->uses_redzone = true;
                }
                /* Object identity is resolved by the caller (size zero until then). */
                p->accesses[i] = (xdc_stack_access){false, 0, 0, 0, true, base, 0};
                indexed = true;
            }
            if (address.based && !indexed && !xdc_ir_window_pointer(g, n->inputs[1])) return stack_error(a, "stack access has an unbounded or mixed incoming-SP address");
            continue;
        }
        unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
        if (!bits || (bits > 64 && bits != 80) || bits % 8) return stack_error(a, "stack access is not a bounded byte-sized scalar"); /* 80: x87 extended. */
        if (a->contract.return_address && n->op == XDC_IR_LOAD && address.offset < a->contract.address_bits / 8)
            return stack_error(a, "function reads its return address outside a supported native-word load");
        /* A declared object in the caller's argument area (above the return
         * address) is addressed as that object, outside this frame. */
        if (!(address.offset & (UINT64_C(1) << (a->contract.address_bits - 1)))) {
            bool inside = false;
            for (size_t k = 0; k < a->contract.object_count && !inside; k++) {
                const xdc_ir_object *object = a->contract.objects + k;
                if (object->offset & (UINT64_C(1) << (a->contract.address_bits - 1))) continue;
                if (address.offset >= object->offset && address.offset - object->offset < object->size && bits / 8 <= object->size - (address.offset - object->offset)) {
                    p->accesses[i] = (xdc_stack_access){false, 0, 0, 0, true, object->offset, object->size};
                    inside = true;
                }
            }
            if (inside) continue;
        }
        uint64_t active = p->entry_bytes[block] > p->exit_bytes[block] ? p->entry_bytes[block] : p->exit_bytes[block];
        if (a->contract.home_bytes && !(address.offset & (UINT64_C(1) << (a->contract.address_bits - 1))) && address.offset >= a->contract.address_bits / 8 &&
            address.offset - a->contract.address_bits / 8 < a->contract.home_bytes &&
            bits / 8 <= a->contract.home_bytes - (address.offset - a->contract.address_bits / 8)) {
            p->accesses[i] = (xdc_stack_access){true, address.offset, bits / 8, active};
            home_used = true;
            continue;
        }
        uint64_t depth = (0 - address.offset) & xdc_pc_width_mask(a->contract.address_bits);
        if (!(address.offset & (UINT64_C(1) << (a->contract.address_bits - 1))) || depth < bits / 8 || depth > a->contract.max_frame_bytes ||
            (depth > active && depth - active > a->contract.redzone_bytes))
            return stack_error(a, "stack access lies outside currently allocated frame storage");
        if (depth > active) p->uses_redzone = true;
        if (depth > active && depth > below) below = depth;
        p->accesses[i] = (xdc_stack_access){true, address.offset, bits / 8, active};
    }
    if (p->uses_redzone && p->call_count && a->contract.redzone_calls && below <= common) p->uses_redzone = false; /* All of it is in the frame at every call. */
    if (p->uses_redzone && p->call_count) return stack_error(a, "red-zone storage requires a function without reachable calls");
    if (!p->call_count) {
        common = p->peak_bytes;
        if (p->uses_redzone) {
            if (a->contract.redzone_bytes > a->contract.max_frame_bytes - common) return stack_error(a, "red-zone storage exceeds the proven frame bound");
            common += a->contract.redzone_bytes;
        }
    }
    p->has_frame = common != 0;
    p->frame = (xdc_memory_frame){p->root, (0 - common) & xdc_pc_width_mask(a->contract.address_bits), common};
    if (home_used) {
        /* The frame covers [incoming SP - common, incoming SP + 8 + home). */
        uint64_t top = a->contract.address_bits / 8 + a->contract.home_bytes;
        p->has_frame = true;
        p->frame.size = common + top;
    }
    return true;
}
static bool stack_lifetime(stack_analysis *a, bool *reused)
{
    const xdc_ir_graph *g = a->graph;
    unsigned char *phases = (unsigned char *)calloc(g->block_count, 1);
    if (!phases) return stack_error(a, "stack proof allocation failed");
    /* 1: before allocation, 2: allocation/body, 4: some storage released. */
    bool changed = true, ok = false;
    while (changed) {
        changed = false;
        for (size_t b = 0; b < g->block_count; b++)
            if (g->blocks[b].reachable) {
                if (!stack_step(a)) goto done;
                const xdc_ir_block *block = g->blocks + b;
                unsigned char incoming = b == 0 ? 1 : 0;
                for (size_t i = 0; i < block->predecessor_count; i++)
                    if (g->blocks[block->predecessors[i]].reachable) incoming |= phases[block->predecessors[i]];
                if (!incoming) continue;
                unsigned char output = incoming;
                if (a->proof->exit_bytes[b] > a->proof->entry_bytes[b]) {
                    if ((incoming & 4) && a->contract.reuse_storage) *reused = true;
                    else if (incoming & 4) {
                        stack_error(a, "frame storage is reallocated after a lifetime release");
                        goto done;
                    }
                    output = 2;
                } else if (a->proof->exit_bytes[b] < a->proof->entry_bytes[b]) output = 4;
                if (phases[b] != output) {
                    phases[b] = output;
                    changed = true;
                }
            }
    }
    ok = true;
done:
    free(phases);
    return ok;
}
/* Bytes released since they were last written, per block, indexed by depth
 * below the incoming SP (byte d covers address SP - d - 1). A union at joins;
 * a read of such a byte has no value of this function's own. */
enum {
    STACK_REUSE_LIMIT = 1 << 20,     /* Of one frame, */
    STACK_REUSE_BYTES = 32 * 1024 * 1024 /* and over all blocks. */
};
static bool stack_reuse(stack_analysis *a, bool calls)
{
    const xdc_ir_graph *g = a->graph;
    const xdc_stack_proof *p = a->proof;
    const size_t peak = (size_t)p->peak_bytes;
    if (p->peak_bytes > STACK_REUSE_LIMIT || p->uses_redzone || (peak > 4096 && g->block_count > STACK_REUSE_BYTES / (peak + 1))) return stack_error(a, "reused frame storage exceeds the proof limit");
    const uint64_t mask = xdc_pc_width_mask(a->contract.address_bits), sign = UINT64_C(1) << (a->contract.address_bits - 1);
    /* Memory nodes per block, so that one visit costs only its own nodes. */
    uint32_t *first = (uint32_t *)malloc(g->block_count * sizeof(*first)), *next = (uint32_t *)malloc(g->node_count * sizeof(*next));
    unsigned char *stale = (unsigned char *)calloc(g->block_count, peak + 1), *now = (unsigned char *)malloc(peak + 1);
    unsigned char *called = (unsigned char *)calloc(g->block_count, 1);
    bool ok = first && next && stale && now && called;
    if (!ok) stack_error(a, "stack proof allocation failed");
    if (ok) {
        for (size_t b = 0; b < g->block_count; b++) first[b] = UINT32_MAX;
        for (size_t i = g->node_count; i-- > 0;) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->op == XDC_IR_CALL && !n->intrinsic && n->block != XDC_IR_NONE) called[n->block] = 1;
            if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
            next[i] = first[n->block];
            first[n->block] = (uint32_t)i;
        }
    }
    /* The last pass, after the sets are stable, checks the reads. */
    for (bool changed = true, check = false; ok && (changed || check);) {
        changed = false;
        for (size_t b = 0; ok && b < g->block_count; b++) {
            const xdc_ir_block *block = g->blocks + b;
            if (!block->reachable) continue;
            if (!stack_step(a)) ok = false;
            memset(now, 0, peak + 1);
            for (size_t i = 0; i < block->predecessor_count; i++)
                if (g->blocks[block->predecessors[i]].reachable)
                    for (size_t d = 0; d < peak; d++) now[d] |= stale[block->predecessors[i] * (peak + 1) + d];
            for (uint32_t i = first[b]; ok && check && i != UINT32_MAX; i = next[i]) {
                const xdc_stack_access *access = p->accesses + i;
                if (g->nodes[i].op != XDC_IR_LOAD) continue;
                uint64_t low = 0, high = 0; /* Depth interval [low, high). */
                if (access->indexed && (access->object_offset & sign)) {
                    high = (0 - access->object_offset) & mask;
                    low = access->object_size && access->object_size < high ? high - access->object_size : 0;
                } else if (access->allocated && (access->offset & sign)) {
                    high = (0 - access->offset) & mask;
                    low = high - access->bytes;
                }
                for (uint64_t d = low; ok && d < high && d < peak; d++)
                    if (now[d]) ok = stack_error(a, "reused frame storage is read before it is written again");
            }
            for (uint32_t i = first[b]; i != UINT32_MAX; i = next[i]) {
                const xdc_stack_access *access = p->accesses + i;
                if (g->nodes[i].op != XDC_IR_STORE || !access->allocated || !(access->offset & sign)) continue;
                uint64_t high = (0 - access->offset) & mask;
                for (uint64_t d = high - access->bytes; d < high && d < peak; d++) now[d] = 0;
            }
            for (uint64_t d = p->exit_bytes[b]; d < p->entry_bytes[b]; d++) now[d] = 1;
            /* A call may write anything below the SP it is made with. */
            if (calls && called[b]) {
                /* A Win64 callee also owns its argument home area. */
                const uint64_t sp = p->entry_bytes[b], home = a->contract.home_bytes;
                for (uint64_t d = sp > home ? sp - home : 0; d < peak; d++) now[d] = 1;
            }
            unsigned char *out = stale + b * (peak + 1);
            for (size_t d = 0; d < peak; d++)
                if (now[d] && !out[d]) out[d] = 1, changed = true;
        }
        if (check) break;
        if (!changed) check = true;
    }
    free(first);
    free(next);
    free(stale);
    free(now);
    free(called);
    return ok;
}
void xdc_stack_free(xdc_stack_proof *p)
{
    if (!p) return;
    free(p->accesses);
    free(p->entry_bytes);
    free(p->exit_bytes);
    memset(p, 0, sizeof(*p));
    p->root = XDC_IR_NONE;
}
/* Arithmetic on the incoming SP and constants only: valid in any block. */
static bool stack_closed(const xdc_ir_graph *g, xdc_ir_id id, xdc_ir_id root, unsigned depth)
{
    id = xdc_ir_resolve(g, id);
    if (id == root) return true;
    if (id >= g->node_count || depth > 64) return false;
    const xdc_ir_node *n = g->nodes + id;
    if (n->op == XDC_IR_CONSTANT) return true;
    if (n->op != XDC_IR_ADD && n->op != XDC_IR_SUB && n->op != XDC_IR_COPY) return false;
    for (size_t i = 0; i < n->input_count; i++)
        if (!stack_closed(g, n->inputs[i], root, depth + 1)) return false;
    return n->input_count != 0;
}
size_t xdc_stack_fold_phis(xdc_ir_graph *g, unsigned sp_variable, unsigned address_bits)
{
    xdc_stack_proof proof = {0};
    stack_analysis a = {0};
    size_t folded = 0;
    if (!g || g->error || !g->finalized || sp_variable >= g->variable_count || !g->node_count) return 0;
    a.graph = g;
    a.contract.address_bits = address_bits;
    a.proof = &proof;
    a.remaining = (g->node_count + g->block_count) * 128 + 65536;
    proof.root = xdc_ir_resolve(g, g->initial[sp_variable]);
    a.values = (stack_affine *)calloc(g->node_count, sizeof(*a.values));
    /* Real mode: a join inside a nested loop has the outer join among its
     * inputs, which is closed once that one is folded: passes until none
     * folds. What then is left reaches the stack through a value the printer
     * names, as if it were a pointer to the nearest local (compilers that
     * push their temporaries in loops): counted in g->stack_joins. */
    bool again = a.values && stack_values(&a);
    for (unsigned pass = 0; again && pass < (address_bits == 16 ? 64u : 1u); pass++) {
        const size_t before = folded;
        for (size_t i = 0; i < g->node_count; i++) {
            xdc_ir_node *n = g->nodes + i;
            if (n->op != XDC_IR_PHI || n->type.bits != address_bits || n->replacement != XDC_IR_NONE || a.values[i].state != STACK_AFFINE ||
                n->block == XDC_IR_NONE || !g->blocks[n->block].reachable)
                continue;
            for (size_t k = 0; k < n->input_count; k++) {
                xdc_ir_id input = xdc_ir_resolve(g, n->inputs[k]);
                if (input == (xdc_ir_id)i || input >= g->node_count || a.values[input].state != STACK_AFFINE || a.values[input].offset != a.values[i].offset ||
                    !stack_closed(g, input, proof.root, 0))
                    continue;
                n->replacement = input;
                folded++;
                break;
            }
        }
        again = folded != before;
    }
    g->stack_joins = 0;
    if (a.values && address_bits == 16)
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->op == XDC_IR_PHI && n->type.bits == address_bits && n->replacement == XDC_IR_NONE && a.values[i].state == STACK_AFFINE && n->block != XDC_IR_NONE &&
                g->blocks[n->block].reachable)
                g->stack_joins++;
        }
    free(a.values);
    return folded;
}
bool xdc_stack_analyze(const xdc_ir_graph *g, xdc_stack_contract contract, xdc_stack_proof *p)
{
    if (!p) return false;
    memset(p, 0, sizeof(*p));
    p->root = XDC_IR_NONE;
    stack_analysis a;
    memset(&a, 0, sizeof(a));
    a.graph = g;
    a.contract = contract;
    a.proof = p;
    if (!g || g->error || !g->finalized || !g->node_count || !g->block_count || !contract.atomic_instruction_blocks ||
        (contract.address_bits != 16 && contract.address_bits != 32 && contract.address_bits != 64) || !contract.physical_address_mask || contract.sp_variable >= g->variable_count ||
        contract.memory_variable >= g->variable_count || g->variable_bits[contract.sp_variable] != contract.address_bits ||
        g->variable_bits[contract.memory_variable] != 0 ||
        (contract.dynamic_sp && (contract.dynamic_sp >= g->node_count || contract.dynamic_base >= g->node_count ||
                                 g->nodes[contract.dynamic_sp].intrinsic != (contract.home_bytes ? XDC_INTRINSIC_ALLOCA_WIN64 : XDC_INTRINSIC_ALLOCA)))) {
        p->error = "invalid atomic stack proof contract";
        return false;
    }
    if (!a.contract.max_frame_bytes) a.contract.max_frame_bytes = contract.address_bits == 16 ? UINT64_C(16384) : UINT64_C(1048576);
    if (a.contract.max_frame_bytes > (xdc_pc_width_mask(contract.address_bits) >> 1)) {
        p->error = "stack frame bound crosses the signed address range";
        return false;
    }
    if (contract.redzone_bytes && (contract.address_bits != 64 || contract.redzone_bytes > (contract.redzone_calls ? 512u : 128u))) {
        p->error = "red-zone contract requires 64-bit addresses and at most 128 bytes";
        return false;
    }
    p->root = xdc_ir_resolve(g, g->initial[contract.sp_variable]);
    p->address_bits = contract.address_bits;
    if (p->root >= g->node_count || g->nodes[p->root].op != XDC_IR_STACK_ADDRESS) {
        p->root = XDC_IR_NONE;
        p->error = "SP has no incoming stack-address identity";
        return false;
    }
    if (g->node_count > SIZE_MAX / sizeof(*a.values) || g->node_count > SIZE_MAX / sizeof(*p->accesses) || g->block_count > SIZE_MAX / sizeof(*p->entry_bytes)) {
        p->root = XDC_IR_NONE;
        p->error = "stack proof allocation size overflow";
        return false;
    }
    a.remaining = contract.work_limit ? contract.work_limit : g->node_count > 65536 || g->block_count > 65536 ? 16777216 : (g->node_count + g->block_count) * 128 + 65536;
    p->graph = g;
    p->redzone_bytes = contract.redzone_bytes;
    a.values = (stack_affine *)calloc(g->node_count, sizeof(*a.values));
    p->accesses = (xdc_stack_access *)calloc(g->node_count, sizeof(*p->accesses));
    p->entry_bytes = (uint64_t *)calloc(g->block_count, sizeof(*p->entry_bytes));
    p->exit_bytes = (uint64_t *)calloc(g->block_count, sizeof(*p->exit_bytes));
    if (contract.dynamic_sp) {
        a.dynamic = (bool *)calloc(g->node_count, sizeof(*a.dynamic));
        if (a.dynamic) a.dynamic[contract.dynamic_sp] = true;
    }
    bool ok = a.values && p->accesses && p->entry_bytes && p->exit_bytes && (!contract.dynamic_sp || a.dynamic);
    if (!ok) stack_error(&a, "stack proof allocation failed");
    if (ok)
        for (size_t i = 0; i < g->node_count; i++)
            if (stack_reachable(g, g->nodes + i) && !g->nodes[i].facts_reached) {
                ok = stack_error(&a, "stack proof graph is not analyzed");
                break;
            }
    bool reused = false;
    if (ok) ok = stack_values(&a) && stack_blocks(&a) && stack_lifetime(&a, &reused) && (!reused || stack_reuse(&a, false));
    if (ok && !reused) stack_spilled_choice(&a);
    /* The frame ends where the shallowest call may write. Calls whose arguments
     * are left for one later cleanup are made ever deeper: what lies below is
     * the function's own too when it is always written after such a call. The
     * same goes for PUSH 8; POP ECX below every call, and where a call is made
     * with nothing on the stack at all. */
    /* A Win64 funclet can save an untouched incoming register below
     * the ordinary frame. Only extend for such a save. Preserve the
     * upper bound, including any home slots already used by the function. */
    if (ok && a.contract.reuse_storage && p->call_count &&
        (!a.contract.home_bytes || (a.contract.return_address && a.contract.address_bits == 64 && p->has_frame))) {
        bool extend = !a.contract.home_bytes;
        uint64_t deepest = 0;
        for (size_t i = 0; i < g->node_count; i++)
            if (g->nodes[i].op == XDC_IR_CALL && !g->nodes[i].intrinsic && g->nodes[i].block != XDC_IR_NONE && g->blocks[g->nodes[i].block].reachable && p->entry_bytes[g->nodes[i].block] > deepest)
                deepest = p->entry_bytes[g->nodes[i].block];
        /* One object of all the frame's bytes has those pushed below every call too. */
        const uint64_t mask = xdc_pc_width_mask(a.contract.address_bits), sign = UINT64_C(1) << (a.contract.address_bits - 1);
        const uint64_t frame_depth = a.contract.home_bytes ? (0 - p->frame.offset) & mask : (p->has_frame ? p->frame.size : 0);
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_stack_access *slot = p->accesses + i;
            if (!slot->allocated || !(slot->offset & sign)) continue;
            const uint64_t depth = (0 - slot->offset) & mask;
            if (depth > deepest) deepest = depth;
            if (!extend && depth > frame_depth && slot->bytes == 8 && g->nodes[i].op == XDC_IR_STORE) {
                const xdc_ir_id value = xdc_ir_resolve(g, g->nodes[i].inputs[2]);
                for (size_t r = 0; r < 16 && r < g->variable_count; ++r)
                    if (value < g->node_count && value == g->initial[r] && g->nodes[value].op == XDC_IR_UNDEFINED) extend = true;
            }
        }
        if (extend && deepest > frame_depth && (!a.contract.home_bytes || p->frame.size >= frame_depth) && stack_reuse(&a, true)) {
            const uint64_t above = a.contract.home_bytes ? p->frame.size - frame_depth : 0;
            p->frame = (xdc_memory_frame){p->root, (0 - deepest) & mask, deepest + above};
            p->has_frame = true;
        }
        a.error = NULL;
    }
    xdc_memory_free(&a.memory);
    free(a.dynamic);
    free(a.values);
    if (!ok) {
        const char *error = a.error;
        xdc_stack_free(p);
        p->error = error;
        return false;
    }
    return true;
}
const xdc_stack_access *xdc_stack_get_access(const xdc_stack_proof *p, xdc_ir_id id)
{
    return p && !p->error && p->graph && p->accesses && id < p->graph->node_count && p->accesses[id].allocated ? p->accesses + id : NULL;
}
