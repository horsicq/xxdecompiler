/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_private.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct private_rewrite {
    bool active;
    xdc_ir_op op;
    xdc_ir_id *input;
    size_t input_count;
    uint64_t immediate;
} private_rewrite;
typedef struct private_read {
    xdc_memory_address address;
    unsigned bytes;
    bool anchored; /* C object model: derived from a frame object or not made here, never a spill. */
    xdc_ir_id load; /* Of exactly these bytes, or none. */
    bool writer_done;
    xdc_ir_id writer;
} private_read;
void xdc_private_lowering_free(xdc_private_lowering *p)
{
    if (p) {
        for (size_t i = 0; i < p->phi_count; i++) free(p->phis[i].stores);
        free(p->phis);
        free(p->private_store);
        memset(p, 0, sizeof(*p));
    }
}
static bool private_error(xdc_private_lowering *p, const char *error)
{
    xdc_private_lowering_free(p);
    p->error = error;
    return false;
}
static bool reachable(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    return n->block != XDC_IR_NONE && n->block < g->block_count && g->blocks[n->block].reachable;
}
static bool dominates_load(const xdc_ir_graph *g, xdc_ir_id source, xdc_ir_id load)
{
    if (source >= g->node_count || source == load) return false;
    const xdc_ir_node *s = g->nodes + source, *l = g->nodes + load;
    if (s->block == XDC_IR_NONE) return true;
    if (!reachable(g, s)) return false;
    return s->block == l->block ? source < load : xdc_ir_dominates(g, s->block, l->block);
}
static bool disjoint_from_frame(const xdc_memory *memory, const xdc_memory_frame *frame, const xdc_memory_address *address, unsigned bytes)
{
    if (address->kind == XDC_MEMORY_BOUND_OBJECT) {
        if (address->binding >= memory->binding_count) return false;
        const xdc_memory_binding *binding = memory->bindings + address->binding;
        if (!binding->disjoint_from_private) return false;
        uint64_t mask = xdc_pc_width_mask(address->bits);
        for (unsigned i = 0; i < bytes; i++)
            if (((address->offset + i - binding->offset) & mask) >= binding->size) return false;
        return true;
    }
    if (address->kind != XDC_MEMORY_STACK_RELATIVE || xdc_ir_resolve(memory->graph, address->base) != xdc_ir_resolve(memory->graph, frame->base)) return false;
    uint64_t mask = xdc_pc_width_mask(address->bits);
    for (unsigned i = 0; i < bytes; i++)
        if (((address->offset + i - frame->offset) & mask) < frame->size) return false;
    return true;
}
/* Locate one exact full-width writer on every memory path of an incoming
 * edge. This is deliberately narrower than byte forwarding: an overlapping
 * partial write or different writer at a nested join needs a separate SSA
 * construction and cannot be represented by this one edge value. */
static xdc_ir_id private_last_writer(xdc_memory *memory, xdc_ir_id token, const xdc_memory_address *target, unsigned bits, unsigned char *active, size_t *work,
                                     unsigned depth, const char **error)
{
    const xdc_ir_graph *g = memory->graph;
    if (!*work || depth >= 256) {
        *error = "private phi proof limit exceeded";
        return XDC_IR_NONE;
    }
    --*work;
    if (token >= g->node_count || g->nodes[token].type.kind != XDC_IR_MEMORY || active[token]) return XDC_IR_NONE;
    active[token] = 1;
    const xdc_ir_node *n = g->nodes + token;
    xdc_ir_id writer = XDC_IR_NONE;
    if (n->op == XDC_IR_STORE && !(n->effects & ~XDC_IR_EFFECT_WRITE)) {
        xdc_memory_address address;
        if (!xdc_memory_resolve_address(memory, n->inputs[1], &address)) {
            *error = memory->error;
            goto done;
        }
        unsigned written = g->nodes[n->inputs[2]].type.bits;
        if (address.kind == XDC_MEMORY_STACK_RELATIVE && address.base == target->base && address.bits == target->bits && address.offset == target->offset &&
            written == bits)
            writer = token;
        else if (written && written <= 64 && !(written % 8)) {
            xdc_memory_frame range = {target->base, target->offset, bits / 8};
            if (disjoint_from_frame(memory, &range, &address, written / 8))
                writer = private_last_writer(memory, n->inputs[0], target, bits, active, work, depth + 1, error);
        }
    } else if (n->op == XDC_IR_COPY) writer = private_last_writer(memory, n->inputs[0], target, bits, active, work, depth + 1, error);
    else if (n->op == XDC_IR_PHI && n->block < g->block_count && n->block) {
        const xdc_ir_block *block = g->blocks + n->block;
        bool found = false;
        if (n->input_count != block->predecessor_count) goto done;
        for (size_t i = 0; i < n->input_count; i++)
            if (g->blocks[block->predecessors[i]].reachable) {
                xdc_ir_id incoming = private_last_writer(memory, n->inputs[i], target, bits, active, work, depth + 1, error);
                if (incoming == XDC_IR_NONE || (found && incoming != writer)) {
                    writer = XDC_IR_NONE;
                    goto done;
                }
                writer = incoming;
                found = true;
            }
    } else if (n->op == XDC_IR_CALL || n->op == XDC_IR_MEMORY_CLOBBER) {
        /* A call cannot reach an allocated frame slot whose address never
         * escaped and that no exposed object or frame address covers. */
        const xdc_ir_node *call = n->op == XDC_IR_CALL ? n : n->input_count > 1 ? g->nodes + n->inputs[1] : NULL;
        bool unreachable = !memory->stack_escaped && memory->frames && !xdc_memory_exposed(memory, *target, bits / 8);
        if (call && call->op == XDC_IR_CALL && (unreachable || !(call->effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE))))
            writer = private_last_writer(memory, n->inputs[0], target, bits, active, work, depth + 1, error);
    }
done:
    active[token] = 0;
    return writer;
}
/* The multi-input memory PHI the slot's state comes from: back through
 * COPYs, one-input carrier PHIs, disjoint stores and calls that cannot reach
 * the slot (as private_last_writer passes them); NONE otherwise. */
static xdc_ir_id memory_root(xdc_memory *memory, xdc_ir_id token, const xdc_memory_address *target, unsigned bits)
{
    const xdc_ir_graph *g = memory->graph;
    for (unsigned steps = 0; steps < 100000; steps++) {
        if (token >= g->node_count || g->nodes[token].type.kind != XDC_IR_MEMORY) return XDC_IR_NONE;
        const xdc_ir_node *n = g->nodes + token;
        if (n->op == XDC_IR_COPY || (n->op == XDC_IR_PHI && n->input_count == 1)) {
            token = n->inputs[0];
            continue;
        }
        if (n->op == XDC_IR_PHI) return token;
        if (n->op == XDC_IR_STORE && !(n->effects & ~XDC_IR_EFFECT_WRITE)) {
            xdc_memory_address address;
            unsigned written = g->nodes[n->inputs[2]].type.bits;
            if (!xdc_memory_resolve_address(memory, n->inputs[1], &address) || !written || written > 64 || written % 8) return XDC_IR_NONE;
            xdc_memory_frame range = {target->base, target->offset, bits / 8};
            if (!disjoint_from_frame(memory, &range, &address, written / 8)) return XDC_IR_NONE;
            token = n->inputs[0];
            continue;
        }
        if (n->op == XDC_IR_CALL || n->op == XDC_IR_MEMORY_CLOBBER) {
            const xdc_ir_node *call = n->op == XDC_IR_CALL ? n : n->input_count > 1 ? g->nodes + n->inputs[1] : NULL;
            bool unreachable = !memory->stack_escaped && memory->frames && !xdc_memory_exposed(memory, *target, bits / 8);
            if (!call || call->op != XDC_IR_CALL || !(unreachable || !(call->effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE))))
                return XDC_IR_NONE;
            token = n->inputs[0];
            continue;
        }
        return XDC_IR_NONE;
    }
    return XDC_IR_NONE;
}
/* C object model: the store that last wrote exactly this frame slot on every
 * path, passing calls and stores without stack provenance (they reach C
 * objects only) and non-overlapping frame stores. */
/* The value is one a register held on entry, so that storing it only saves
 * the register. Where others can reach the bytes an argument's store counts,
 * and so it does when an address escaped that cannot be placed in the frame. */
static bool entry_register_value(const xdc_ir_graph *g, xdc_ir_id value, bool reachable)
{
    for (size_t v = 0; value != XDC_IR_NONE && v < g->variable_count; v++)
        if (g->variable_bits[v] && xdc_ir_resolve(g, g->initial[v]) == value && !(reachable && v < 128 && g->argument_variables[v / 64] >> (v % 64) & 1)) return true;
    return false;
}
typedef struct omw_cache {
    unsigned char *active;
    uint32_t *stamp;
    xdc_ir_id *val;
    uint32_t cur;
} omw_cache;
static xdc_ir_id object_model_writer_walk(xdc_memory *memory, xdc_ir_id token, const xdc_memory_address *slot, unsigned bytes, omw_cache *c, size_t *work,
                                          unsigned depth, bool *hit_cycle)
{
    const xdc_ir_graph *g = memory->graph;
    if (depth > 256 || !*work || token >= g->node_count || g->nodes[token].type.kind != XDC_IR_MEMORY) return XDC_IR_NONE;
    if (c->active[token]) {
        if (hit_cycle) *hit_cycle = true;
        return XDC_IR_NONE;
    }
    if (c->stamp && c->stamp[token] == c->cur) return c->val[token];
    --*work;
    const xdc_ir_node *n = g->nodes + token;
    xdc_ir_id writer = XDC_IR_NONE;
    bool local_cycle = false;
    c->active[token] = 1;
    if (n->op == XDC_IR_COPY) writer = object_model_writer_walk(memory, n->inputs[0], slot, bytes, c, work, depth + 1, &local_cycle);
    else if (n->op == XDC_IR_PHI && n->block < g->block_count && n->block) {
        const xdc_ir_block *block = g->blocks + n->block;
        bool found = false;
        if (n->input_count == block->predecessor_count)
            for (size_t i = 0; i < n->input_count; i++)
                if (g->blocks[block->predecessors[i]].reachable) {
                    xdc_ir_id incoming = object_model_writer_walk(memory, n->inputs[i], slot, bytes, c, work, depth + 1, &local_cycle);
                    if (incoming == XDC_IR_NONE || (found && incoming != writer)) {
                        writer = XDC_IR_NONE;
                        found = false;
                        break;
                    }
                    writer = incoming;
                    found = true;
                }
        if (!found) writer = XDC_IR_NONE;
    } else if (n->op == XDC_IR_STORE && !(n->effects & ~XDC_IR_EFFECT_WRITE)) {
        xdc_memory_address at;
        unsigned written = g->nodes[n->inputs[2]].type.bits / 8;
        bool stack_value = true;
        if (xdc_memory_resolve_address(memory, n->inputs[1], &at) && at.kind == XDC_MEMORY_STACK_RELATIVE && at.base == slot->base) {
            uint64_t mask = xdc_pc_width_mask(at.bits ? at.bits : 64);
            if (at.offset == slot->offset && written == bytes) writer = token;
            else if (((at.offset - slot->offset) & mask) >= bytes && ((slot->offset - at.offset) & mask) >= written)
                writer = object_model_writer_walk(memory, n->inputs[0], slot, bytes, c, work, depth + 1, &local_cycle);
        } else if (xdc_memory_may_be_stack(memory, n->inputs[1], &stack_value) && !stack_value)
            writer = object_model_writer_walk(memory, n->inputs[0], slot, bytes, c, work, depth + 1, &local_cycle);
    } else if (n->op == XDC_IR_MEMORY_CLOBBER || n->op == XDC_IR_CALL) writer = object_model_writer_walk(memory, n->inputs[0], slot, bytes, c, work, depth + 1, &local_cycle);
    c->active[token] = 0;
    if (local_cycle && hit_cycle) *hit_cycle = true;
    if (!local_cycle && c->stamp && *work) {
        c->stamp[token] = c->cur;
        c->val[token] = writer;
    }
    return writer;
}
static xdc_ir_id object_model_writer(xdc_memory *memory, xdc_ir_id token, const xdc_memory_address *slot, unsigned bytes, omw_cache *c)
{
    if (!c || !c->active) return XDC_IR_NONE;
    c->cur++;
    if (!c->cur && c->stamp) {
        memset(c->stamp, 0, memory->graph->node_count * sizeof(*c->stamp));
        c->cur = 1;
    }
    size_t walk = 100000;
    return object_model_writer_walk(memory, token, slot, bytes, c, &walk, 0, NULL);
}
/* A slot is used again once the register saved in it is back: where the last
 * write of all its bytes, on every path to the read, is another store, the
 * read does not see this one. */
static bool reads_another(xdc_memory *memory, private_read *read, xdc_ir_id store, omw_cache *c)
{
    if (read->load == XDC_IR_NONE || !memory->graph->external_objects || read->address.kind != XDC_MEMORY_STACK_RELATIVE) return false;
    if (!read->writer_done) {
        read->writer_done = true;
        read->writer = object_model_writer(memory, memory->graph->nodes[read->load].inputs[0], &read->address, read->bytes, c);
    }
    return read->writer != XDC_IR_NONE && read->writer != store;
}
/* Ghidra's adjacent-load concatenation: a frame slot written from two 8-byte
 * reads of contiguous memory (low part first in address order) and read back
 * as one 80-bit x87 value is one 80-bit read of that memory. The later of the
 * two reads supplies the memory state; every write between them is a frame
 * write below the incoming SP, disjoint from a caller-area or non-frame source. */
/* Address = base + constant (64-bit ADD/SUB with a constant operand). */
static xdc_ir_id address_terms_base(const xdc_ir_graph *g, xdc_ir_id id, uint64_t *offset)
{
    *offset = 0;
    for (unsigned steps = 0; steps < 16; steps++) {
        id = xdc_ir_resolve(g, id);
        if (id >= g->node_count) return XDC_IR_NONE;
        const xdc_ir_node *n = g->nodes + id;
        if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) || n->input_count != 2) return id;
        const xdc_ir_node *k = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
        if (!(k->op == XDC_IR_CONSTANT || (k->facts_reached && xdc_pc_bits_constant(k->facts)))) return id;
        uint64_t c = k->op == XDC_IR_CONSTANT ? k->immediate : k->facts.value;
        *offset += n->op == XDC_IR_ADD ? c : 0 - c;
        id = n->inputs[0];
    }
    return XDC_IR_NONE;
}
static bool concatenated_load(xdc_memory *memory, xdc_ir_id load, const xdc_memory_proof *proof, private_rewrite *rewrite, const char **error)
{
    const xdc_ir_graph *g = memory->graph;
    xdc_ir_id low = proof->bytes[0].source, high = proof->bytes[8].source;
    if (low >= g->node_count || high >= g->node_count || low == high) return true;
    for (unsigned b = 0; b < 10; b++) {
        xdc_ir_id want = b < 8 ? low : high;
        unsigned offset = b < 8 ? b : b - 8;
        if (proof->bytes[b].source != want || proof->bytes[b].byte_offset != offset) return true;
    }
    const xdc_ir_node *a = g->nodes + xdc_ir_resolve(g, low), *c = g->nodes + xdc_ir_resolve(g, high);
    if (a->op != XDC_IR_LOAD || c->op != XDC_IR_LOAD || a->type.bits != 64 || c->type.bits != 64 || (a->effects & XDC_IR_EFFECT_VOLATILE) ||
        (c->effects & XDC_IR_EFFECT_VOLATILE))
        return true;
    xdc_memory_address la, ha;
    if (!xdc_memory_resolve_address(memory, a->inputs[1], &la) || !xdc_memory_resolve_address(memory, c->inputs[1], &ha)) return true;
    /* Contiguity: resolved addresses 8 apart, or the same base plus constants 8 apart. */
    bool contiguous = la.kind != XDC_MEMORY_UNKNOWN && la.kind == ha.kind && la.base == ha.base && la.bits == ha.bits && ha.offset - la.offset == 8;
    if (!contiguous && la.kind == XDC_MEMORY_UNKNOWN && ha.kind == XDC_MEMORY_UNKNOWN) {
        uint64_t lo = 0, hi = 0;
        xdc_ir_id lb = address_terms_base(g, a->inputs[1], &lo), hb = address_terms_base(g, c->inputs[1], &hi);
        contiguous = lb != XDC_IR_NONE && lb == hb && hi - lo == 8;
    }
    if (!contiguous) return true;
    /* Caller-area (above the return address) or non-frame source only. */
    bool caller_area = la.kind == XDC_MEMORY_STACK_RELATIVE && !(la.offset >> (la.bits ? la.bits - 1 : 63));
    bool stack_value = true;
    if (la.kind != XDC_MEMORY_STACK_RELATIVE && !(g->external_objects && xdc_memory_may_be_stack(memory, a->inputs[1], &stack_value) && !stack_value)) return true;
    if (la.kind == XDC_MEMORY_STACK_RELATIVE && !caller_area) return true;
    xdc_ir_id first = xdc_ir_resolve(g, low), second = xdc_ir_resolve(g, high);
    if (!xdc_ir_dominates(g, g->nodes[first].block, g->nodes[second].block)) {
        xdc_ir_id t = first;
        first = second;
        second = t;
    }
    if (!xdc_ir_dominates(g, g->nodes[first].block, g->nodes[second].block)) return true;
    /* Between the reads: only frame stores below the incoming SP. */
    for (xdc_ir_id token = g->nodes[second].inputs[0], stop = g->nodes[first].inputs[0], steps = 0; token != stop; steps++) {
        if (steps > 64 || token >= g->node_count) return true;
        const xdc_ir_node *m = g->nodes + token;
        if (m->op == XDC_IR_COPY || (m->op == XDC_IR_PHI && m->input_count == 1)) {
            token = m->inputs[0];
            continue;
        }
        if (m->op != XDC_IR_STORE) return true;
        xdc_memory_address at;
        if (!xdc_memory_resolve_address(memory, m->inputs[1], &at) || at.kind != XDC_MEMORY_STACK_RELATIVE || !(at.offset >> (at.bits ? at.bits - 1 : 63))) return true;
        token = m->inputs[0];
    }
    xdc_ir_id *inputs = malloc(2 * sizeof(*inputs));
    if (!inputs) {
        *error = "private rewrite allocation failed";
        return false;
    }
    inputs[0] = g->nodes[second].inputs[0];
    inputs[1] = g->nodes[xdc_ir_resolve(g, low)].inputs[1];
    rewrite->op = XDC_IR_LOAD;
    rewrite->input = inputs;
    rewrite->input_count = 2;
    rewrite->active = true;
    (void)load;
    return true;
}
static bool private_phi(xdc_memory *memory, xdc_ir_id load, const xdc_memory_proof *proof, private_rewrite *rewrite, xdc_private_lowering *out, size_t *work,
                        const char **error)
{
    const xdc_ir_graph *g = memory->graph;
    const xdc_ir_node *n = g->nodes + load;
    if (!proof->initialized || n->type.kind != XDC_IR_INTEGER || !n->block || n->block >= g->block_count) return true;
    const xdc_ir_block *block = g->blocks + n->block;
    const xdc_ir_node *entry = g->nodes + n->inputs[0];
    /* Single-predecessor carrier PHIs pass one memory state on unchanged: a
     * read there sees the slot value merged at the join it came from. */
    if (entry->op != XDC_IR_PHI || entry->block != n->block || entry->input_count == 1) {
        xdc_ir_id root = memory_root(memory, n->inputs[0], &proof->address, n->type.bits);
        for (size_t k = 0; root != XDC_IR_NONE && k < out->phi_count; k++) {
            const xdc_private_phi_slot *slot = out->phis + k;
            if (slot->root != proof->address.base || slot->offset != proof->address.offset || slot->bits != n->type.bits ||
                memory_root(memory, g->nodes[slot->value].inputs[0], &proof->address, n->type.bits) != root ||
                !xdc_ir_dominates(g, g->nodes[slot->value].block, n->block))
                continue;
            xdc_ir_id *source = malloc(sizeof(*source));
            if (!source) {
                *error = "private phi allocation failed";
                return false;
            }
            *source = slot->value;
            rewrite->op = XDC_IR_COPY;
            rewrite->input = source;
            rewrite->input_count = 1;
            rewrite->active = true;
            return true;
        }
        return true;
    }
    if (entry->op != XDC_IR_PHI || entry->block != n->block || entry->input_count != block->predecessor_count || block->predecessor_count < 2) return true;
    size_t count = block->predecessor_count;
    xdc_ir_id *values = malloc(count * sizeof(*values)), *stores = malloc(count * sizeof(*stores));
    unsigned char *active = calloc(g->node_count, 1);
    bool complete = true;
    if (!values || !stores || !active) {
        *error = "private phi allocation failed";
        complete = false;
        goto done;
    }
    xdc_ir_id fallback = XDC_IR_NONE;
    for (size_t i = 0; i < count; i++) {
        values[i] = stores[i] = XDC_IR_NONE;
        uint32_t predecessor = block->predecessors[i];
        if (!g->blocks[predecessor].reachable) continue;
        stores[i] = private_last_writer(memory, entry->inputs[i], &proof->address, n->type.bits, active, work, 0, error);
        if (stores[i] == XDC_IR_NONE) {
            complete = false;
            break;
        }
        values[i] = g->nodes[stores[i]].inputs[2];
        const xdc_ir_node *value = g->nodes + values[i];
        if (value->type.kind != XDC_IR_INTEGER || value->type.bits != n->type.bits ||
            (value->block != XDC_IR_NONE && value->block != predecessor && !xdc_ir_dominates(g, value->block, predecessor))) {
            complete = false;
            break;
        }
        fallback = values[i];
    }
    if (fallback == XDC_IR_NONE) complete = false;
    if (complete) {
        for (size_t i = 0; i < count; i++)
            if (values[i] == XDC_IR_NONE) values[i] = fallback;
        xdc_private_phi_slot *slots = realloc(out->phis, (out->phi_count + 1) * sizeof(*slots));
        if (!slots) {
            *error = "private phi metadata allocation failed";
            complete = false;
            goto done;
        }
        out->phis = slots;
        slots[out->phi_count++] = (xdc_private_phi_slot){load, proof->address.base, proof->address.offset, n->type.bits, stores, count};
        stores = NULL;
        rewrite->op = XDC_IR_PHI;
        rewrite->input = values;
        rewrite->input_count = count;
        rewrite->active = true;
        values = NULL;
    }
done:
    free(values);
    free(stores);
    free(active);
    return !*error;
}
/* Values reaching an effect, condition or result through operations whose
 * results are not already known constants. A dead read observes nothing. */
static unsigned char *private_live_values(const xdc_ir_graph *g)
{
    unsigned char *live = calloc(g->node_count, 1);
    xdc_ir_id *work = malloc(g->node_count * sizeof(*work));
    size_t tail = 0;
    if (!live || !work) {
        free(work);
        free(live);
        return NULL;
    }
#define PRIVATE_MARK(x)                        \
    do {                                       \
        xdc_ir_id m_ = xdc_ir_resolve(g, (x)); \
        if (m_ < g->node_count && !live[m_]) { \
            live[m_] = 1;                      \
            work[tail++] = m_;                 \
        }                                      \
    } while (0)
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (reachable(g, n) && (n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || (n->op == XDC_IR_LOAD && (n->effects & XDC_IR_EFFECT_VOLATILE))))
            PRIVATE_MARK((xdc_ir_id)i);
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (g->blocks[b].condition != XDC_IR_NONE) PRIVATE_MARK(g->blocks[b].condition);
            if (g->blocks[b].result != XDC_IR_NONE) PRIVATE_MARK(g->blocks[b].result);
        }
    while (tail) {
        const xdc_ir_node *n = g->nodes + work[--tail];
        if (n->op != XDC_IR_STORE && n->op != XDC_IR_CALL && n->type.kind != XDC_IR_MEMORY && n->facts_reached && xdc_pc_bits_constant(n->facts)) continue;
        for (size_t a = 0; a < n->input_count; a++) PRIVATE_MARK(n->inputs[a]);
    }
#undef PRIVATE_MARK
    free(work);
    return live;
}
bool xdc_private_lower_retaining(xdc_ir_graph *g, const xdc_stack_proof *stack, const xdc_memory_binding *bindings, size_t binding_count,
                                 const unsigned char *retain_loads, xdc_private_lowering *out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!g || !g->finalized || g->error || !stack || stack->graph != g || stack->error || !stack->accesses)
        return private_error(out, "private lowering requires a current proven stack allocation");
    out->node_count = g->node_count;
    out->private_store = calloc(g->node_count, 1);
    private_rewrite *rewrites = calloc(g->node_count, sizeof(*rewrites));
    xdc_memory memory = {0};
    private_read *reads = calloc(g->node_count, sizeof(*reads));
    size_t read_count = 0;
    unsigned char *hideable = calloc(g->node_count, 1);
    omw_cache omw = {calloc(g->node_count, 1), calloc(g->node_count, sizeof(uint32_t)), malloc(g->node_count * sizeof(xdc_ir_id)), 0};
    unsigned char *live = g->external_objects ? private_live_values(g) : NULL;
    const char *error = NULL;
    bool ok = out->private_store && rewrites && reads && hideable, suppress = true;
    size_t phi_work = 1000000;
    if (!ok) error = "private lowering allocation failed";
    if (ok && !xdc_memory_init_with_frames(&memory, g, bindings, binding_count, stack->has_frame ? &stack->frame : NULL, stack->has_frame ? 1 : 0, 4000000)) {
        ok = false;
        error = memory.error;
    }
    if (ok) out->stack_escaped = memory.stack_escaped;
    suppress = ok && stack->has_frame && !memory.stack_escaped && !memory.frame_exposed;
    /* C object model with an exposed frame: a callee may observe C objects,
     * but never a prologue spill of an incoming register. Only such spills
     * stay hideable, still subject to the remaining-read overlap check. */
    /* An escaped frame (an object address stored or returned) under the C
     * object model also exposes objects only: saves stay hideable. */
    bool saved_only = ok && !suppress && (stack->has_frame ? (memory.frame_exposed || memory.stack_escaped) : true) && g->external_objects;
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        bool retained = retain_loads && retain_loads[i];
        if (retained && (!reachable(g, n) || n->op != XDC_IR_LOAD)) {
            ok = false;
            error = "retained private mask does not select a reachable load";
            break;
        }
        if (!reachable(g, n)) continue;
        if (n->op == XDC_IR_LOAD) {
            xdc_memory_proof proof;
            if (!retained && !stack->accesses[i].allocated) {
                memset(&proof, 0, sizeof(proof));
                if (!xdc_memory_resolve_address(&memory, n->inputs[1], &proof.address)) {
                    ok = false;
                    error = memory.error;
                    break;
                }
            } else if (!xdc_memory_load(&memory, (xdc_ir_id)i, &proof)) {
                ok = false;
                error = memory.error;
                break;
            }
            bool private_access = stack->accesses[i].allocated && proof.private_frame && !proof.stack_escaped;
            bool pure_effect = !(n->effects & ~XDC_IR_EFFECT_READ);
            /* Mask value 2 marks an implicit DISPLAY frame slot, which may be
             * read before any write on some path (an indeterminate value);
             * 3 a bitfield storage unit, whose untouched members may be. */
            /* C object model: an escaped object address reaches objects only;
             * a retained read of an allocated frame slot stays frame data. */
            bool object_model_frame = g->external_objects && stack->accesses[i].allocated && proof.private_frame;
            if (retained && ((!private_access && !object_model_frame) || (!proof.initialized && retain_loads[i] != 2 && retain_loads[i] != 3))) {
                ok = false;
                error = "retained private load is not proven initialized frame data";
                break;
            }
            /* The exact byte sources prove the concatenation even in a call
             * argument area below the frame shared by every call. */
            if (!private_access && pure_effect && !retained && stack->accesses[i].allocated && n->type.kind == XDC_IR_FLOAT && n->type.bits == 80 &&
                !concatenated_load(&memory, (xdc_ir_id)i, &proof, rewrites + i, &error)) {
                ok = false;
                break;
            }
            if (private_access && pure_effect && !retained && n->type.kind == XDC_IR_FLOAT && n->type.bits == 80 &&
                !concatenated_load(&memory, (xdc_ir_id)i, &proof, rewrites + i, &error)) {
                ok = false;
                break;
            }
            if (private_access && pure_effect && !retained && !rewrites[i].active) {
                private_rewrite *r = rewrites + i;
                if (proof.forwarded_value != XDC_IR_NONE) {
                    xdc_ir_id source = xdc_ir_resolve(g, proof.forwarded_value);
                    /* A whole x87 value is copied, never shifted through
                     * the 64-bit machinery for extracting integer pieces. */
                    const bool extended = source < g->node_count && !proof.forwarded_bit_offset && n->type.kind == XDC_IR_FLOAT && n->type.bits == 80 &&
                                          g->nodes[source].type.kind == XDC_IR_FLOAT && g->nodes[source].type.bits == 80;
                    if (source >= g->node_count || (!extended && (proof.forwarded_bit_offset > 64 || n->type.bits > 64 - proof.forwarded_bit_offset)) ||
                        proof.forwarded_bit_offset + n->type.bits > g->nodes[source].type.bits || !dominates_load(g, source, (xdc_ir_id)i)) {
                        ok = false;
                        error = "forwarded private value does not dominate its load";
                        break;
                    }
                    r->input = malloc(sizeof(*r->input));
                    if (!r->input) {
                        ok = false;
                        error = "private rewrite allocation failed";
                        break;
                    }
                    r->input_count = 1;
                    *r->input = source;
                    r->op = !proof.forwarded_bit_offset && n->type.bits == g->nodes[source].type.bits ? XDC_IR_COPY : XDC_IR_EXTRACT;
                    r->immediate = proof.forwarded_bit_offset;
                    r->active = true;
                } else if (proof.initialized && xdc_pc_bits_constant(proof.facts)) {
                    r->op = XDC_IR_CONSTANT;
                    r->immediate = proof.facts.value;
                    r->active = true;
                } else if (n->type.kind == XDC_IR_INTEGER && (n->type.bits == 8 || n->type.bits == 16 || n->type.bits == 32 || n->type.bits == 64)) {
                    size_t count = n->type.bits / 8;
                    bool complete = true;
                    for (size_t b = 0; b < count; b++)
                        if (proof.bytes[b].source == XDC_IR_NONE) complete = false;
                    if (complete) {
                        r->input = malloc(count * sizeof(*r->input));
                        if (!r->input) {
                            ok = false;
                            error = "private rewrite allocation failed";
                            break;
                        }
                        for (size_t b = 0; b < count; b++) {
                            xdc_memory_byte_source byte = proof.bytes[b];
                            xdc_ir_id source = xdc_ir_resolve(g, byte.source);
                            if (source >= g->node_count || byte.byte_offset >= 8 ||
                                (g->nodes[source].type.kind != XDC_IR_INTEGER && g->nodes[source].type.kind != XDC_IR_POINTER) ||
                                g->nodes[source].type.bits < (byte.byte_offset + 1) * 8 || !dominates_load(g, source, (xdc_ir_id)i)) {
                                ok = false;
                                error = "joined private byte source does not dominate its load";
                                break;
                            }
                            r->input[b] = source;
                            r->immediate |= (uint64_t)byte.byte_offset << (b * 3);
                        }
                        if (!ok) break;
                        r->input_count = count;
                        r->op = XDC_IR_BYTE_JOIN;
                        r->active = true;
                    }
                }
                if (!r->active && !private_phi(&memory, (xdc_ir_id)i, &proof, r, out, &phi_work, &error)) {
                    ok = false;
                    break;
                }
            }
            /* C object model: a reload of an incoming-register save (the
             * epilogue restore) is that register's incoming value. */
            if (!rewrites[i].active && !retained && g->external_objects && stack->accesses[i].allocated && proof.address.kind == XDC_MEMORY_STACK_RELATIVE &&
                n->type.kind == XDC_IR_INTEGER && pure_effect) {
                xdc_ir_id store = object_model_writer(&memory, n->inputs[0], &proof.address, n->type.bits / 8, &omw);
                xdc_ir_id value = store != XDC_IR_NONE ? xdc_ir_resolve(g, g->nodes[store].inputs[2]) : XDC_IR_NONE;
                const bool saved = entry_register_value(g, value, (g->placed_by_bytes && memory.stack_escaped) || xdc_memory_exposed(&memory, proof.address, n->type.bits / 8));
                if (saved && g->nodes[value].type.bits == n->type.bits) {
                    private_rewrite *r = rewrites + i;
                    r->input = malloc(sizeof(*r->input));
                    if (!r->input) {
                        ok = false;
                        error = "private rewrite allocation failed";
                        break;
                    }
                    r->input_count = 1;
                    *r->input = value;
                    r->op = XDC_IR_COPY;
                    r->active = true;
                }
            }
            /* Under the explicit C object model a read through an address
             * with no stack provenance cannot observe this activation's frame. */
            bool external = false;
            if (!rewrites[i].active && g->external_objects && proof.address.kind != XDC_MEMORY_STACK_RELATIVE) {
                bool stack_value = true;
                if (!xdc_memory_may_be_stack(&memory, n->inputs[1], &stack_value)) {
                    ok = false;
                    error = memory.error;
                    break;
                }
                external = !stack_value;
            }
            /* Under the C object model a dead read (an argument cleanup pop) observes nothing. */
            if (!rewrites[i].active && g->external_objects && live && !live[i]) {
            } else if (!rewrites[i].active && !external && stack->accesses[i].indexed) {
                /* A dynamic index addresses only its declared object. */
                xdc_memory_address object = {XDC_MEMORY_STACK_RELATIVE, stack->address_bits, stack->root, SIZE_MAX, stack->accesses[i].object_offset};
                reads[read_count++] = (private_read){object, (unsigned)stack->accesses[i].object_size, false, XDC_IR_NONE};
            } else if (!rewrites[i].active && !external) {
                xdc_memory_address anchor = {0};
                bool anchored = g->external_objects && proof.address.kind != XDC_MEMORY_STACK_RELATIVE && xdc_memory_frame_anchor(&memory, n->inputs[1], &anchor);
                /* Derived from a declared object: the read stays within it. */
                size_t object = SIZE_MAX;
                uint64_t mask = xdc_pc_width_mask(anchor.bits ? anchor.bits : stack->address_bits);
                for (size_t k = 0; anchored && k < g->object_count; k++)
                    if (xdc_ir_resolve(g, g->objects[k].base) == xdc_ir_resolve(g, anchor.base) && ((anchor.offset - g->objects[k].offset) & mask) < g->objects[k].size)
                        object = k;
                if (object != SIZE_MAX) {
                    xdc_memory_address extent = {XDC_MEMORY_STACK_RELATIVE, stack->address_bits, stack->root, SIZE_MAX, g->objects[object].offset};
                    reads[read_count++] = (private_read){extent, (unsigned)g->objects[object].size, false, XDC_IR_NONE};
                } else reads[read_count++] = (private_read){proof.address, n->type.bits / 8, anchored || (proof.address.kind != XDC_MEMORY_STACK_RELATIVE && xdc_memory_foreign_pointer(&memory, n->inputs[1])), (xdc_ir_id)i};
            }
        } else if (n->op == XDC_IR_STORE && stack->accesses[i].allocated && !(n->effects & ~XDC_IR_EFFECT_WRITE)) {
            unsigned bits = g->nodes[n->inputs[2]].type.bits;
            xdc_memory_proof proof;
            if (bits && (bits <= 64 || (bits == 80 && g->nodes[n->inputs[2]].type.kind == XDC_IR_FLOAT)) && !(bits % 8)) {
                if (!xdc_memory_range(&memory, (xdc_ir_id)i, n->inputs[1], bits / 8, &proof)) {
                    ok = false;
                    error = memory.error;
                    break;
                }
                /* A call may read an exposed object: its writes stay visible,
                 * except prologue spills of incoming registers (C object model). */
                xdc_ir_id value = xdc_ir_resolve(g, n->inputs[2]);
                const bool saved = g->external_objects && entry_register_value(g, value, (g->placed_by_bytes && memory.stack_escaped) || xdc_memory_exposed(&memory, proof.address, bits / 8));
                /* A call argument area below the frame shared by every call:
                 * declared callee stack arguments are explicit reads, so only
                 * the remaining-read overlap check below can keep it visible. */
                bool argument_area = g->external_objects && !proof.private_frame && proof.address.kind == XDC_MEMORY_STACK_RELATIVE &&
                                     (proof.address.offset >> (proof.address.bits ? proof.address.bits - 1 : 63)) && !proof.stack_escaped &&
                                     !xdc_memory_exposed(&memory, proof.address, bits / 8);
                out->private_store[i] =
                    (proof.private_frame && !proof.stack_escaped && (saved || !xdc_memory_exposed(&memory, proof.address, bits / 8))) ||
                    (saved && g->external_objects && proof.address.kind == XDC_MEMORY_STACK_RELATIVE) || /* An escaped object address never reaches a register save. */
                    argument_area;
                if (argument_area || saved) hideable[i] = 1;
            }
        }
    }
    if (ok && saved_only) {
        /* Register saves and call argument areas stay hideable (C object model). */
        for (size_t i = 0; i < g->node_count; i++)
            if (out->private_store[i] && !hideable[i]) out->private_store[i] = 0;
        suppress = true;
    }
    if (ok && suppress) {
        /* The memory graph keeps its STORE nodes. Rendering may hide only a
         * store that no remaining read can observe. Compare exact modular byte
         * ranges within the same frame; an unbound external read remains a
         * conservative alias of every candidate. Bound work before mutation. */
        size_t comparisons = 0;
        for (size_t i = 0; ok && i < g->node_count; i++)
            if (out->private_store[i]) {
                const xdc_stack_access *access = stack->accesses + i;
                xdc_memory_frame range = {stack->root, access->offset, access->bytes};
                xdc_ir_id stored = xdc_ir_resolve(g, g->nodes[i].inputs[2]);
                const bool spill = g->external_objects && entry_register_value(g, stored, (g->placed_by_bytes && memory.stack_escaped) || xdc_memory_exposed(&memory, stack->accesses[i].allocated ? (xdc_memory_address){XDC_MEMORY_STACK_RELATIVE, stack->address_bits, stack->root, SIZE_MAX, access->offset} : (xdc_memory_address){0}, access->bytes));
                for (size_t j = 0; j < read_count; j++) {
                    if (comparisons++ >= 1000000) {
                        ok = false;
                        error = "private read overlap proof limit exceeded";
                        break;
                    }
                    if (spill && reads[j].anchored) continue;
                    if (!reads[j].bytes || (!disjoint_from_frame(&memory, &range, &reads[j].address, reads[j].bytes) && !reads_another(&memory, reads + j, (xdc_ir_id)i, &omw))) {
                        out->private_store[i] = 0;
                        break;
                    }
                }
            }
    }
    xdc_memory_free(&memory);
    if (ok) {
        if (!suppress) memset(out->private_store, 0, g->node_count);
        for (size_t i = 0; i < g->node_count; i++)
            if (rewrites[i].active) {
                xdc_ir_node *n = g->nodes + i;
                private_rewrite *r = rewrites + i;
                free(n->inputs);
                n->inputs = r->input;
                r->input = NULL;
                n->input_count = r->input_count;
                n->op = r->op;
                n->immediate = r->immediate;
                n->effects = r->op == XDC_IR_LOAD ? XDC_IR_EFFECT_READ : 0;
                out->loads_lowered++;
            }
        if (out->loads_lowered) {
            /* Generic LOAD facts assume defined runtime memory. A saved
             * incoming register may be undefined: start propagation afresh. */
            if (!xdc_ir_refresh(g)) {
                ok = false;
                error = g->error ? g->error : "private scalar propagation failed";
            }
        }
    }
    if (rewrites)
        for (size_t i = 0; i < g->node_count; i++) free(rewrites[i].input);
    free(reads);
    free(rewrites);
    free(hideable);
    free(omw.active);
    free(omw.stamp);
    free(omw.val);
    free(live);
    return ok ? true : private_error(out, error ? error : "private memory proof failed");
}
bool xdc_private_lower(xdc_ir_graph *g, const xdc_stack_proof *stack, const xdc_memory_binding *bindings, size_t binding_count, xdc_private_lowering *out)
{
    return xdc_private_lower_retaining(g, stack, bindings, binding_count, NULL, out);
}
