/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_stack.h"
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
            if ((step->op != XDC_IR_ADD && step->op != XDC_IR_SUB) || step->input_count != 2) return -1;
            unsigned self = xdc_ir_resolve(g, step->inputs[0]) == id ? 0 : (step->op == XDC_IR_ADD && xdc_ir_resolve(g, step->inputs[1]) == id) ? 1 : 2;
            if (self == 2 || a->values[xdc_ir_resolve(g, step->inputs[self ^ 1])].based) return -1;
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
            stack_affine old = a->values[i], value = stack_eval(a, (xdc_ir_id)i);
            if (old.state != value.state || old.based != value.based || old.offset != value.offset) {
                a->values[i] = value;
                changed = true;
            }
        }
    }
    return true;
}
static bool stack_depth(stack_analysis *a, xdc_ir_id value, uint64_t *depth)
{
    stack_affine f = a->values[value];
    unsigned bits = a->contract.address_bits;
    if (f.state != STACK_AFFINE) return stack_error(a, "SP is not a proven incoming-stack offset");
    if (!f.offset) {
        *depth = 0;
        return true;
    }
    if (!(f.offset & (UINT64_C(1) << (bits - 1)))) return stack_error(a, "SP moves above its incoming value");
    *depth = (0 - f.offset) & xdc_pc_width_mask(bits);
    return *depth <= a->contract.max_frame_bytes || stack_error(a, "stack allocation exceeds the proven frame bound");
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
            if (block->terminator == XDC_IR_RETURN && p->exit_bytes[b] && !a->contract.unbalanced_returns)
                return stack_error(a, "returning path does not restore incoming SP");
        }
    uint64_t common = UINT64_MAX;
    bool home_used = false;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (!stack_step(a)) return false;
        uint32_t block = n->block;
        if (n->op != XDC_IR_PHI && (n->origin.address & a->contract.physical_address_mask) != (g->blocks[block].address & a->contract.physical_address_mask))
            return stack_error(a, "stack proof requires one atomic instruction per block");
        if (n->op == XDC_IR_CALL) {
            if (p->entry_bytes[block] != p->exit_bytes[block]) return stack_error(a, "call and SP write share one instruction block");
            if (p->entry_bytes[block] < common) common = p->entry_bytes[block];
            p->call_count++;
        }
        if (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) continue;
        stack_affine address = a->values[n->inputs[1]];
        if (address.state != STACK_AFFINE) {
            uint64_t base = 0;
            bool indexed = false;
            if (address.based && stack_indexed(a, n->inputs[1], &base, 0) == 1)
                for (size_t k = 0; k < a->contract.object_count && !indexed; k++) {
                    const xdc_ir_object *object = a->contract.objects + k;
                    uint64_t delta = (base - object->offset) & xdc_pc_width_mask(a->contract.address_bits);
                    if (delta < object->size) {
                        p->accesses[i] = (xdc_stack_access){false, 0, 0, 0, true, object->offset, object->size};
                        indexed = true;
                    }
                }
            if (address.based && !indexed && a->contract.defer_indexed && stack_indexed(a, n->inputs[1], &base, 0) == 1) {
                /* Object identity is resolved by the caller (size zero until then). */
                p->accesses[i] = (xdc_stack_access){false, 0, 0, 0, true, base, 0};
                indexed = true;
            }
            if (address.based && !indexed) return stack_error(a, "stack access has an unbounded or mixed incoming-SP address");
            continue;
        }
        unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
        if (!bits || (bits > 64 && bits != 80) || bits % 8) return stack_error(a, "stack access is not a bounded byte-sized scalar"); /* 80: x87 extended. */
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
        p->accesses[i] = (xdc_stack_access){true, address.offset, bits / 8, active};
    }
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
static bool stack_lifetime(stack_analysis *a)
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
                    if (incoming & 4) {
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
void xdc_stack_free(xdc_stack_proof *p)
{
    if (!p) return;
    free(p->accesses);
    free(p->entry_bytes);
    free(p->exit_bytes);
    memset(p, 0, sizeof(*p));
    p->root = XDC_IR_NONE;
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
        (contract.address_bits != 32 && contract.address_bits != 64) || !contract.physical_address_mask || contract.sp_variable >= g->variable_count ||
        contract.memory_variable >= g->variable_count || g->variable_bits[contract.sp_variable] != contract.address_bits ||
        g->variable_bits[contract.memory_variable] != 0) {
        p->error = "invalid atomic stack proof contract";
        return false;
    }
    if (!a.contract.max_frame_bytes) a.contract.max_frame_bytes = UINT64_C(1048576);
    if (a.contract.max_frame_bytes > (xdc_pc_width_mask(contract.address_bits) >> 1)) {
        p->error = "stack frame bound crosses the signed address range";
        return false;
    }
    if (contract.redzone_bytes && (contract.address_bits != 64 || contract.redzone_bytes > 128)) {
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
    bool ok = a.values && p->accesses && p->entry_bytes && p->exit_bytes;
    if (!ok) stack_error(&a, "stack proof allocation failed");
    if (ok)
        for (size_t i = 0; i < g->node_count; i++)
            if (stack_reachable(g, g->nodes + i) && !g->nodes[i].facts_reached) {
                ok = stack_error(&a, "stack proof graph is not analyzed");
                break;
            }
    if (ok) ok = stack_values(&a) && stack_blocks(&a) && stack_lifetime(&a);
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
