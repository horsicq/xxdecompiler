/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include "xxdecompiler_pseudoc_memory.h"
#include <stdlib.h>
#include <string.h>

typedef struct mem_byte {
    unsigned char defined, known, value, written;
    xdc_ir_id source;
    unsigned source_byte;
} mem_byte;
typedef struct mem_state {
    bool reached;
    mem_byte bytes[16];
} mem_state; /* Up to 16-byte (x87) accesses. */
typedef struct mem_assumption {
    xdc_ir_id phi;
    xdc_memory_address address;
    const struct mem_assumption *next;
} mem_assumption;
typedef struct mem_query {
    const mem_assumption *assumed;
    xdc_memory *owner;
    size_t remaining;
    unsigned depth;
    unsigned char *address_active, *scalar_state, *load_active, *stack_active;
    xdc_pc_bitvector *scalar;
    bool target_external; /* Current range query has no stack provenance (C model). */
    /* Answers of mem_stack_value(). A negative one that relied on a value still
     * being searched is provisional: stack_cut names the outermost such value,
     * and the trail drops the answer when that value turns out positive. */
    unsigned char *stack_answer;
    uint32_t *stack_cut, *stack_position, *stack_trail;
    uint32_t trail_count, position, cut;
    bool stack_tainted; /* An enclosing load proof was open: remember nothing. */
} mem_query;
enum { MEM_STACK_UNKNOWN, MEM_STACK_NO, MEM_STACK_NO_YET };
#define MEM_NO_CUT UINT32_MAX

static bool mem_error(xdc_memory *m, const char *error)
{
    if (m && !m->error) m->error = error;
    return false;
}
static bool mem_step(mem_query *q)
{
    if (q->owner->error) return false;
    if (!q->remaining) return mem_error(q->owner, "memory proof work limit exceeded");
    q->remaining--;
    return true;
}
static bool mem_enter(mem_query *q)
{
    if (!mem_step(q)) return false;
    if (q->depth >= 256) return mem_error(q->owner, "memory proof recursion limit exceeded");
    q->depth++;
    return true;
}
static xdc_memory_address mem_unknown(unsigned bits)
{
    xdc_memory_address a = {XDC_MEMORY_UNKNOWN, bits, XDC_IR_NONE, SIZE_MAX, 0};
    return a;
}
static bool mem_same_address(xdc_memory_address a, xdc_memory_address b)
{
    return a.kind == b.kind && a.bits == b.bits && a.base == b.base && a.binding == b.binding && a.offset == b.offset;
}
static bool mem_reachable(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    return n->block == XDC_IR_NONE || g->blocks[n->block].reachable;
}
static bool mem_phi_input(const xdc_ir_graph *g, const xdc_ir_node *n, size_t i)
{
    if (n->block == XDC_IR_NONE || n->block >= g->block_count) return false;
    if (n->block == 0 && i == 0) return true;
    const xdc_ir_block *b = g->blocks + n->block;
    size_t p = i - (n->block == 0);
    return p < b->predecessor_count && g->blocks[b->predecessors[p]].reachable;
}
static xdc_pc_bitvector mem_scalar(mem_query *, xdc_ir_id);
/* Address of a phi reached only through cycles under evaluation. */
#define MEM_UNCONSTRAINED (SIZE_MAX - 1)
static bool mem_range(mem_query *, xdc_ir_id, xdc_ir_id, unsigned, xdc_memory_proof *);
static bool mem_stack_value(mem_query *, xdc_ir_id);
static xdc_memory_address mem_address(mem_query *, xdc_ir_id);
static bool mem_anchor(mem_query *, xdc_ir_id, xdc_memory_address *, unsigned);
/* Index of the declared object whose exact base address this value is. */
static size_t mem_object_base(mem_query *q, xdc_ir_id value)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (!g->objects || !g->object_count || g->object_count > 64) return SIZE_MAX;
    xdc_memory_address a = mem_address(q, value);
    if (a.kind != XDC_MEMORY_STACK_RELATIVE) return SIZE_MAX;
    for (size_t i = 0; i < g->object_count; i++)
        if (xdc_ir_resolve(g, g->objects[i].base) == a.base && g->objects[i].offset == a.offset) return i;
    return SIZE_MAX;
}
static bool mem_in_frame(const xdc_memory *, xdc_memory_address, unsigned);
/* True when any requested byte lies in an exposed declared object. */
static bool mem_exposed(const xdc_memory *m, xdc_memory_address target, unsigned bytes)
{
    const xdc_ir_graph *g = m->graph;
    if (m->frame_exposed && mem_in_frame(m, target, bytes)) return true;
    if (!m->exposed_objects || target.kind != XDC_MEMORY_STACK_RELATIVE) return false;
    for (size_t i = 0; i < g->object_count && i < 64; i++)
        if (m->exposed_objects & (UINT64_C(1) << i)) {
            if (xdc_ir_resolve(g, g->objects[i].base) != target.base) continue;
            uint64_t mask = xdc_pc_width_mask(target.bits);
            for (unsigned b = 0; b < bytes; b++)
                if (((target.offset + b - g->objects[i].offset) & mask) < g->objects[i].size) return true;
        }
    return false;
}

static xdc_memory_address mem_address(mem_query *q, xdc_ir_id id)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (id >= g->node_count) {
        mem_error(q->owner, "invalid memory address value");
        return mem_unknown(0);
    }
    id = xdc_ir_resolve(g, id);
    const xdc_ir_node *n = g->nodes + id;
    xdc_memory_address out = mem_unknown(n->type.bits);
    if (!mem_enter(q)) return out;
    if (q->address_active[id]) {
        q->depth--;
        for (const mem_assumption *a = q->assumed; a; a = a->next)
            if (a->phi == id) return a->address;
        return out;
    }
    q->address_active[id] = 1;
    if (!xdc_ir_address_bits(g, n->type.bits)) goto done;
    for (size_t i = 0; i < q->owner->binding_count; i++)
        if (xdc_ir_resolve(g, q->owner->bindings[i].base) == id) {
            out.kind = XDC_MEMORY_BOUND_OBJECT;
            out.base = id;
            out.binding = i;
            goto done;
        }
    if (n->op == XDC_IR_PHI && n->type.kind != XDC_IR_MEMORY) {
        /* A phi whose every reachable non-cyclic input names one address
         * (for example a frame pointer carried unchanged around a loop). */
        bool any = false, conflict = false;
        for (size_t i = 0; i < n->input_count; i++) {
            if (!mem_phi_input(g, n, i)) continue;
            xdc_ir_id input = xdc_ir_resolve(g, n->inputs[i]);
            if (input == id || (input < g->node_count && q->address_active[input])) continue;
            xdc_memory_address a = mem_address(q, input);
            if (a.kind == XDC_MEMORY_UNKNOWN && a.binding == MEM_UNCONSTRAINED) continue; /* Only cyclic inputs below. */
            if (a.kind == XDC_MEMORY_UNKNOWN ||
                (any && (a.kind != out.kind || a.base != out.base || a.binding != out.binding || a.offset != out.offset || a.bits != out.bits))) {
                conflict = true;
                break;
            }
            out = a;
            any = true;
        }
        if (conflict && g->external_objects && !q->assumed && !q->owner->error) {
            /* Induction: if the inputs that do not depend on the phi name one
             * stack address, and every input names it once the phi is assumed
             * to, the phi holds that address (SP around a loop that pushes
             * and releases). */
            mem_assumption step = {id, mem_unknown(n->type.bits), NULL};
            for (size_t i = 0; i < n->input_count && step.address.kind == XDC_MEMORY_UNKNOWN; i++)
                if (mem_phi_input(g, n, i)) step.address = mem_address(q, n->inputs[i]);
            if (step.address.kind == XDC_MEMORY_STACK_RELATIVE) {
                q->assumed = &step;
                conflict = false;
                for (size_t i = 0; i < n->input_count && !conflict; i++)
                    if (mem_phi_input(g, n, i) && !mem_same_address(mem_address(q, n->inputs[i]), step.address)) conflict = true;
                q->assumed = NULL;
                out = step.address;
            }
        }
        if (conflict) out = mem_unknown(n->type.bits);
        else if (!any) {
            out = mem_unknown(n->type.bits);
            out.binding = MEM_UNCONSTRAINED;
        }
    } else if (n->op == XDC_IR_STACK_ADDRESS) {
        out.kind = XDC_MEMORY_STACK_RELATIVE;
        out.base = id;
    } else if (n->op == XDC_IR_CONSTANT) {
        out.kind = XDC_MEMORY_ABSOLUTE;
        out.offset = n->immediate & xdc_pc_width_mask(out.bits);
    } else if ((n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) && n->input_count == 1 &&
               g->nodes[n->inputs[0]].type.bits == n->type.bits)
        out = mem_address(q, n->inputs[0]);
    else if (n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) {
        xdc_pc_bitvector c = mem_scalar(q, n->inputs[1]);
        if (xdc_pc_bits_constant(c)) {
            out = mem_address(q, n->inputs[0]);
            if (out.kind != XDC_MEMORY_UNKNOWN) out.offset = (n->op == XDC_IR_ADD ? out.offset + c.value : out.offset - c.value) & xdc_pc_width_mask(out.bits);
        } else if (n->op == XDC_IR_ADD && xdc_pc_bits_constant(c = mem_scalar(q, n->inputs[0]))) {
            out = mem_address(q, n->inputs[1]);
            if (out.kind != XDC_MEMORY_UNKNOWN) out.offset = (out.offset + c.value) & xdc_pc_width_mask(out.bits);
        }
    } else if (n->op == XDC_IR_SELECT) {
        xdc_pc_bitvector cond = mem_scalar(q, n->inputs[0]);
        if (xdc_pc_bits_constant(cond)) out = mem_address(q, n->inputs[cond.value ? 1 : 2]);
        else if (cond.defined == xdc_pc_width_mask(cond.width)) {
            xdc_memory_address a = mem_address(q, n->inputs[1]), b = mem_address(q, n->inputs[2]);
            if (mem_same_address(a, b)) out = a;
        }
    } else if (n->op == XDC_IR_PHI) {
        bool found = false;
        for (size_t i = 0; i < n->input_count; i++)
            if (mem_phi_input(g, n, i)) {
                xdc_memory_address a = mem_address(q, n->inputs[i]);
                if (!found) {
                    out = a;
                    found = true;
                } else if (!mem_same_address(out, a)) {
                    out = mem_unknown(n->type.bits);
                    break;
                }
            }
    }
done:
    /* Only a phi itself may report a purely cyclic (unconstrained) address. */
    if (n->op != XDC_IR_PHI && out.kind == XDC_MEMORY_UNKNOWN && out.binding == MEM_UNCONSTRAINED) out = mem_unknown(n->type.bits);
    q->address_active[id] = 0;
    q->depth--;
    return out;
}
static bool mem_in_binding(const xdc_memory *m, xdc_memory_address a, unsigned bytes)
{
    if (a.kind != XDC_MEMORY_BOUND_OBJECT || a.binding >= m->binding_count) return false;
    const xdc_memory_binding *b = m->bindings + a.binding;
    uint64_t delta = (a.offset - b->offset) & xdc_pc_width_mask(a.bits);
    return delta < b->size && bytes <= b->size - delta;
}
static bool mem_in_frame(const xdc_memory *m, xdc_memory_address a, unsigned bytes)
{
    if (a.kind != XDC_MEMORY_STACK_RELATIVE) return false;
    for (size_t i = 0; i < m->frame_count; i++) {
        const xdc_memory_frame *f = m->frames + i;
        if (xdc_ir_resolve(m->graph, f->base) != a.base) continue;
        uint64_t delta = (a.offset - f->offset) & xdc_pc_width_mask(a.bits);
        if (delta < f->size && bytes <= f->size - delta) return true;
    }
    return false;
}
/* Relative to a frame's incoming-SP base, at any offset (an element index
 * may carry a constant adjustment past the object's first byte). */
static bool mem_frame_rooted(const xdc_memory *m, xdc_memory_address a)
{
    if (a.kind != XDC_MEMORY_STACK_RELATIVE) return false;
    for (size_t i = 0; i < m->frame_count; i++)
        if (xdc_ir_resolve(m->graph, m->frames[i].base) == a.base) return true;
    return false;
}
/* Exact overlap only when both coordinates have the same proven base. */
static bool mem_same_base(xdc_memory_address a, xdc_memory_address b)
{
    if (a.kind == XDC_MEMORY_UNKNOWN || a.kind != b.kind || a.bits != b.bits) return false;
    if (a.kind == XDC_MEMORY_ABSOLUTE) return true;
    return a.base == b.base && a.binding == b.binding;
}
static bool mem_disjoint_contract(const xdc_memory *m, xdc_memory_address a, unsigned a_bytes, xdc_memory_address b, unsigned b_bytes)
{
    if (a.kind == XDC_MEMORY_BOUND_OBJECT && b.kind == XDC_MEMORY_BOUND_OBJECT && a.binding != b.binding) {
        uint32_t group = m->bindings[a.binding].disjoint_group;
        return mem_in_binding(m, a, a_bytes) && mem_in_binding(m, b, b_bytes) && group && group == m->bindings[b.binding].disjoint_group;
    }
    if (a.kind == XDC_MEMORY_BOUND_OBJECT && b.kind == XDC_MEMORY_STACK_RELATIVE)
        return mem_in_binding(m, a, a_bytes) && mem_in_frame(m, b, b_bytes) && m->bindings[a.binding].disjoint_from_private;
    if (b.kind == XDC_MEMORY_BOUND_OBJECT && a.kind == XDC_MEMORY_STACK_RELATIVE)
        return mem_in_binding(m, b, b_bytes) && mem_in_frame(m, a, a_bytes) && m->bindings[b.binding].disjoint_from_private;
    /* A frame contract denotes storage allocated by this activation below its
     * incoming SP. A constant address embedded in code designates static
     * storage fixed before that allocation, so it cannot name this interval.
     * Addresses derived from parameters or loaded values remain unproven. */
    if (a.kind == XDC_MEMORY_ABSOLUTE && b.kind == XDC_MEMORY_STACK_RELATIVE) return mem_in_frame(m, b, b_bytes);
    if (b.kind == XDC_MEMORY_ABSOLUTE && a.kind == XDC_MEMORY_STACK_RELATIVE) return mem_in_frame(m, a, a_bytes);
    return false;
}
static mem_byte mem_empty_byte(void)
{
    mem_byte b = {0, 0, 0, 0, XDC_IR_NONE, 0};
    return b;
}
static mem_state mem_empty_state(bool reached)
{
    mem_state s;
    memset(&s, 0, sizeof(s));
    s.reached = reached;
    for (unsigned i = 0; i < 16; i++) s.bytes[i] = mem_empty_byte();
    return s;
}
static mem_state mem_meet(mem_state a, mem_state b, unsigned bytes)
{
    if (!a.reached) return b;
    if (!b.reached) return a;
    for (unsigned i = 0; i < bytes; i++) {
        mem_byte *x = a.bytes + i, *y = b.bytes + i;
        x->defined &= y->defined;
        x->known &= y->known & (unsigned char)~(x->value ^ y->value);
        x->known &= x->defined;
        x->value &= x->known;
        x->written &= y->written;
        if (x->source != y->source || x->source_byte != y->source_byte) {
            x->source = XDC_IR_NONE;
            x->source_byte = 0;
        }
    }
    return a;
}
static bool mem_state_equal(mem_state a, mem_state b, unsigned bytes)
{
    if (a.reached != b.reached) return false;
    for (unsigned i = 0; i < bytes; i++) {
        mem_byte x = a.bytes[i], y = b.bytes[i];
        if (x.defined != y.defined || x.known != y.known || x.value != y.value || x.written != y.written || x.source != y.source || x.source_byte != y.source_byte)
            return false;
    }
    return true;
}
static bool mem_full(xdc_pc_bitvector a)
{
    return a.width && a.defined == xdc_pc_width_mask(a.width);
}
static bool mem_contains(xdc_pc_bitvector a, xdc_pc_bitvector original)
{
    return a.width == original.width && (a.defined & original.defined) == original.defined && (a.known & original.known) == original.known &&
           !((a.value ^ original.value) & original.known);
}
static xdc_pc_bitvector mem_scalar(mem_query *q, xdc_ir_id id)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (id >= g->node_count) {
        mem_error(q->owner, "invalid memory source value");
        return (xdc_pc_bitvector){0};
    }
    id = xdc_ir_resolve(g, id);
    const xdc_ir_node *n = g->nodes + id;
    unsigned w = n->type.bits;
    uint64_t mask = xdc_pc_width_mask(w);
    xdc_pc_bitvector out = xdc_pc_bits(w, 0, 0, 0), a[8] = {{0}};
    if (q->scalar_state[id] == 2) return q->scalar[id];
    if (!mem_enter(q)) return out;
    if (q->scalar_state[id] == 1) {
        /* A memory-carried cycle (C object model): definedness has no source
         * inside it, so assume the greatest fixed point; contents unknown. */
        if (g->external_objects && w) out = xdc_pc_bits(w, mask, 0, 0);
        q->depth--;
        return out;
    }
    q->scalar_state[id] = 1;
    if (!w || !mem_reachable(g, n)) goto done;
    if (n->op == XDC_IR_LOAD) {
        if (!q->load_active[id]) {
            xdc_memory_proof p;
            q->load_active[id] = 1;
            if (w % 8 == 0 && mem_range(q, n->inputs[0], n->inputs[1], w / 8, &p)) {
                out = p.facts;
                if (n->effects & XDC_IR_EFFECT_VOLATILE) {
                    out.known = 0;
                    out.value = 0;
                }
            }
            q->load_active[id] = 0;
        } else if (g->external_objects) {
            /* Re-entering this load while its own proof is open (a loop
             * counter update): definedness has no source inside the cycle,
             * so the greatest fixed point holds; contents stay unknown. */
            out = xdc_pc_bits(w, mask, 0, 0);
        }
        goto done;
    }
    if (n->op == XDC_IR_PHI) {
        bool found = false;
        for (size_t i = 0; i < n->input_count; i++)
            if (mem_phi_input(g, n, i)) {
                xdc_pc_bitvector f = mem_scalar(q, n->inputs[i]);
                out = found ? xdc_pc_bits_join(out, f) : f;
                found = true;
            }
        goto done;
    }
    if (n->op == XDC_IR_CALL || !n->input_count) {
        out = n->facts;
        goto done;
    }
    bool original_safe = true;
    for (size_t i = 0; i < n->input_count; i++) {
        xdc_pc_bitvector f = mem_scalar(q, n->inputs[i]);
        if (i < 8) a[i] = f;
        if (!mem_contains(f, g->nodes[n->inputs[i]].facts)) original_safe = false;
    }
    if (original_safe) out = n->facts;
    switch (n->op) {
        case XDC_IR_COPY:
        case XDC_IR_BITCAST:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT: {
            uint64_t defined = a[0].defined, known = a[0].known, value = a[0].value;
            uint64_t high = mask & ~xdc_pc_width_mask(a[0].width);
            if (n->op == XDC_IR_ZEXT) {
                defined |= high;
                known |= high;
            }
            if (n->op == XDC_IR_SEXT && a[0].width) {
                uint64_t sign = UINT64_C(1) << (a[0].width - 1);
                if (defined & sign) defined |= high;
                if (known & sign) {
                    known |= high;
                    if (value & sign) value |= high;
                }
            }
            out = xdc_pc_bits(w, defined, known, value);
            break;
        }
        case XDC_IR_EXTRACT: out = xdc_pc_bits(w, a[0].defined >> n->immediate, a[0].known >> n->immediate, a[0].value >> n->immediate); break;
        case XDC_IR_INSERT: {
            uint64_t field = xdc_pc_width_mask(a[1].width) << n->immediate;
            out = xdc_pc_bits(w, (a[0].defined & ~field) | (a[1].defined << n->immediate), (a[0].known & ~field) | (a[1].known << n->immediate),
                              (a[0].value & ~field) | (a[1].value << n->immediate));
            break;
        }
        case XDC_IR_AND:
        case XDC_IR_OR:
        case XDC_IR_XOR: out = xdc_pc_bits_logic(a[0], a[1], n->op == XDC_IR_AND ? '&' : n->op == XDC_IR_OR ? '|' : '^'); break;
        case XDC_IR_FP_F_TO_I: out = xdc_pc_bits(w, mem_full(a[1]) ? mask : 0, 0, 0); break;
        case XDC_IR_FP_DIV: out = xdc_pc_bits_x86_fp_div(a[1], a[2]); break;
        case XDC_IR_SDIV: out = n->immediate ? xdc_pc_bits_checked_div(a[0], a[1], true) : xdc_pc_bits_sdiv(a[0], a[1]); break;
        case XDC_IR_UDIV: out = xdc_pc_bits_checked_div(a[0], a[1], false); break;
        case XDC_IR_BYTE_JOIN: out = xdc_pc_bits_byte_join(w, a, (unsigned)n->input_count, n->immediate); break;
        case XDC_IR_SELECT: out = xdc_pc_bits_constant(a[0]) ? a[a[0].value ? 1 : 2] : mem_full(a[0]) ? xdc_pc_bits_join(a[1], a[2]) : xdc_pc_bits(w, 0, 0, 0); break;
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL:
            if (xdc_pc_bits_constant(a[0]) && xdc_pc_bits_constant(a[1])) {
                uint64_t value = n->op == XDC_IR_ADD ? a[0].value + a[1].value : n->op == XDC_IR_SUB ? a[0].value - a[1].value : a[0].value * a[1].value;
                out = xdc_pc_bits(w, mask, mask, value);
            }
            break;
        default: break;
    }
done:
    q->scalar_state[id] = 2;
    q->scalar[id] = out;
    q->depth--;
    return out;
}
/* Extracts contiguous saved scalar provenance; it never upgrades definedness. */
static void mem_source(const xdc_ir_graph *g, xdc_ir_id *source, unsigned *offset)
{
    size_t steps = 0;
    *source = xdc_ir_resolve(g, *source);
    while (*source < g->node_count && steps++ < g->node_count) {
        const xdc_ir_node *n = g->nodes + *source;
        if (n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC) *source = xdc_ir_resolve(g, n->inputs[0]);
        else if (n->op == XDC_IR_EXTRACT && n->immediate % 8 == 0) {
            *offset += (unsigned)n->immediate / 8;
            *source = xdc_ir_resolve(g, n->inputs[0]);
        } else break;
    }
}
static bool mem_saved_entry(const xdc_ir_graph *g, xdc_ir_id value)
{
    if (value == XDC_IR_NONE) return false;
    for (size_t i = 0; i < g->variable_count; i++)
        if (g->variable_bits[i] && xdc_ir_resolve(g, g->initial[i]) == value) return true;
    return false;
}
static mem_state mem_store(mem_query *q, mem_state prior, const xdc_ir_node *n, xdc_memory_address target, unsigned bytes)
{
    if (!prior.reached) return prior;
    xdc_memory_address dest = mem_address(q, n->inputs[1]);
    unsigned bits = q->owner->graph->nodes[n->inputs[2]].type.bits;
    if (bits % 8 || !bits || bits > 128 || (n->effects & XDC_IR_EFFECT_VOLATILE)) return mem_empty_state(true);
    if (mem_disjoint_contract(q->owner, target, bytes, dest, bits / 8)) return prior;
    if (!mem_same_base(target, dest)) {
        /* Under the explicit C object model a store through an address with
         * no stack provenance cannot reach storage this activation owns. */
        if (q->owner->graph->external_objects && mem_in_frame(q->owner, target, bytes) && dest.kind != XDC_MEMORY_STACK_RELATIVE && !mem_stack_value(q, n->inputs[1]))
            return prior;
        /* Symmetrically, a write into this frame cannot reach an object the
         * query addresses without stack provenance. */
        if (q->target_external && mem_in_frame(q->owner, dest, bits / 8)) return prior;
        /* A store derived from a frame object (index arithmetic) stays in
         * that C object; a prologue spill belongs to none. */
        if (q->owner->graph->external_objects && mem_in_frame(q->owner, target, bytes)) {
            bool saved = true;
            for (unsigned b = 0; saved && b < bytes; b++)
                if (!prior.bytes[b].written || !mem_saved_entry(q->owner->graph, prior.bytes[b].source)) saved = false;
            xdc_memory_address anchor;
            if (saved && mem_anchor(q, n->inputs[1], &anchor, 0) && mem_frame_rooted(q->owner, anchor)) return prior;
        }
        return mem_empty_state(true);
    }
    xdc_pc_bitvector facts = mem_scalar(q, n->inputs[2]);
    xdc_ir_id source = n->inputs[2];
    unsigned source_offset = 0;
    mem_source(q->owner->graph, &source, &source_offset);
    uint64_t mask = xdc_pc_width_mask(target.bits);
    for (unsigned i = 0; i < bytes; i++) {
        uint64_t delta = (target.offset + i - dest.offset) & mask;
        if (delta < bits / 8) {
            const unsigned place = q->owner->graph->big_endian ? bits / 8 - 1 - (unsigned)delta : (unsigned)delta, shift = place * 8;
            mem_byte *b = prior.bytes + i;
            /* Bits beyond the 64-bit fact domain (an x87 value) are defined
             * encodings without tracked scalar facts. */
            bool wide = bits > 64;
            b->defined = wide ? (q->owner->graph->nodes[n->inputs[2]].type.kind == XDC_IR_FLOAT ? 255 : 0) : (unsigned char)(facts.defined >> shift);
            b->known = wide ? 0 : (unsigned char)(facts.known >> shift);
            b->value = wide ? 0 : (unsigned char)(facts.value >> shift);
            b->written = 1;
            b->source = source;
            b->source_byte = source_offset + place;
        }
    }
    return prior;
}
static mem_state mem_call(mem_query *q, mem_state prior, const xdc_ir_node *call, xdc_memory_address target, unsigned bytes)
{
    if (!prior.reached) return prior;
    const xdc_ir_call_summary *summary = call ? xdc_ir_get_call_summary(q->owner->graph, (xdc_ir_id)(call - q->owner->graph->nodes)) : NULL;
    if (summary) {
        if (!summary->preserves_other_memory) prior = mem_empty_state(true);
        for (size_t i = 0; i < summary->write_count; i++) {
            if (!mem_step(q)) return mem_empty_state(true);
            const xdc_ir_call_write *w = summary->writes + i;
            xdc_ir_id inputs[] = {XDC_IR_NONE, w->address, w->value};
            xdc_ir_node store = {0};
            store.op = XDC_IR_STORE;
            store.inputs = inputs;
            store.input_count = 3;
            store.effects = XDC_IR_EFFECT_WRITE;
            prior = mem_store(q, prior, &store, target, bytes);
        }
        return prior;
    }
    if (call && !(call->effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE))) return prior;
    if (call && mem_in_frame(q->owner, target, bytes) && !q->owner->stack_escaped) {
        if (!mem_exposed(q->owner, target, bytes)) return prior;
        /* C object model: a saved incoming register (prologue spill) is not
         * part of any C object whose address could have been passed. */
        if (q->owner->graph->external_objects && q->owner->frame_exposed) {
            bool saved = true;
            for (unsigned b = 0; saved && b < bytes; b++)
                if (!prior.bytes[b].written || !mem_saved_entry(q->owner->graph, prior.bytes[b].source)) saved = false;
            if (saved) return prior;
        }
        /* The callee received this object's address: its bytes become
         * defined runtime contents of unknown value, never constants. */
        mem_state s = mem_empty_state(true);
        for (unsigned b = 0; b < bytes; b++) {
            s.bytes[b].defined = 255;
            s.bytes[b].written = 1;
        }
        return s;
    }
    return mem_empty_state(true);
}
static void mem_clear_proof(xdc_memory_proof *out)
{
    memset(out, 0, sizeof(*out));
    out->forwarded_value = out->saved_entry_value = XDC_IR_NONE;
    for (unsigned i = 0; i < 16; i++) out->bytes[i].source = XDC_IR_NONE;
}
static bool mem_range(mem_query *q, xdc_ir_id memory, xdc_ir_id address, unsigned bytes, xdc_memory_proof *out)
{
    const xdc_ir_graph *g = q->owner->graph;
    bool ok = false;
    mem_state *states = NULL;
    unsigned char *needed = NULL;
    xdc_ir_id *pending = NULL;
    mem_clear_proof(out);
    if (memory >= g->node_count || g->nodes[memory].type.kind != XDC_IR_MEMORY || !bytes || bytes > 16) return mem_error(q->owner, "invalid memory proof query");
    if (!mem_enter(q)) return false;
    bool saved_external = q->target_external;
    xdc_memory_address target = mem_address(q, address);
    if (q->owner->error) {
        q->target_external = saved_external;
        goto done;
    }
    q->target_external = g->external_objects && target.kind != XDC_MEMORY_STACK_RELATIVE && !q->owner->stack_escaped && !mem_stack_value(q, address);
    states = (mem_state *)malloc(g->node_count * sizeof(*states)); /* Set below, for the nodes needed. */
    needed = (unsigned char *)calloc(g->node_count, 1);
    pending = (xdc_ir_id *)calloc(g->node_count, sizeof(*pending));
    if (!states || !needed || !pending) {
        mem_error(q->owner, "memory proof allocation failed");
        goto done;
    }
    /* A query only visits its memory ancestors. Looking at future stores would
     * create artificial recursive LOAD dependencies and unnecessary work. */
    size_t pending_count = 1;
    pending[0] = memory;
    needed[memory] = 1;
    while (pending_count) {
        xdc_ir_id id = pending[--pending_count];
        const xdc_ir_node *n = g->nodes + id;
        if (!mem_step(q)) goto done;
        for (size_t p = 0; p < n->input_count; p++) {
            xdc_ir_id input = n->inputs[p];
            if (n->op == XDC_IR_PHI && !mem_phi_input(g, n, p)) continue;
            if (g->nodes[input].type.kind == XDC_IR_MEMORY && !needed[input]) {
                needed[input] = 1;
                pending[pending_count++] = input;
            }
        }
    }
    size_t needed_count = 0;
    for (size_t i = 0; i < g->node_count; i++)
        if (needed[i]) {
            states[i] = mem_empty_state(false);
            pending[needed_count++] = (xdc_ir_id)i;
        }
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t k = 0; k < needed_count; k++) {
            const size_t i = pending[k];
            const xdc_ir_node *n = g->nodes + i;
            if (!needed[i] || n->type.kind != XDC_IR_MEMORY || !mem_reachable(g, n)) continue;
            if (!mem_step(q)) goto done;
            mem_state next = mem_empty_state(false);
            switch (n->op) {
                case XDC_IR_MEMORY_ENTRY:
                    next.reached = true;
                    if (mem_in_binding(q->owner, target, bytes) && q->owner->bindings[target.binding].entry_defined)
                        for (unsigned b = 0; b < bytes; b++) next.bytes[b].defined = 255;
                    /* C object model: storage outside this activation that a valid
                     * access reaches is an existing object with defined contents. */
                    else if (g->external_objects && target.kind != XDC_MEMORY_STACK_RELATIVE)
                        for (unsigned b = 0; b < bytes; b++) next.bytes[b].defined = 255;
                    break;
                case XDC_IR_PHI:
                    for (size_t p = 0; p < n->input_count; p++)
                        if (mem_phi_input(g, n, p)) next = mem_meet(next, states[n->inputs[p]], bytes);
                    break;
                case XDC_IR_STORE: next = mem_store(q, states[n->inputs[0]], n, target, bytes); break;
                case XDC_IR_COPY: next = states[n->inputs[0]]; break;
                case XDC_IR_CALL:
                    if (n->input_count && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY) next = mem_call(q, states[n->inputs[0]], n, target, bytes);
                    break;
                case XDC_IR_MEMORY_CLOBBER: {
                    const xdc_ir_node *call = n->input_count > 1 ? g->nodes + n->inputs[1] : NULL;
                    if (call && call->op != XDC_IR_CALL) call = NULL;
                    next = mem_call(q, states[n->inputs[0]], call, target, bytes);
                    break;
                }
                default: next = mem_empty_state(true); break;
            }
            if (q->owner->error) goto done;
            if (!mem_state_equal(states[i], next, bytes)) {
                states[i] = next;
                changed = true;
            }
        }
    }
    out->address = target;
    out->entry_bound = mem_in_binding(q->owner, target, bytes);
    out->stack_escaped = q->owner->stack_escaped;
    out->private_frame = mem_in_frame(q->owner, target, bytes);
    out->facts = xdc_pc_bits(bytes > 8 ? 64 : bytes * 8, 0, 0, 0);
    mem_state state = states[memory];
    bool wide_defined = false;
    if (state.reached) {
        /* Bytes are kept in the order of memory and reported in that of the value. */
        const unsigned turn = g->big_endian ? bytes - 1 : 0;
        xdc_ir_id source = state.bytes[turn].source;
        unsigned offset = state.bytes[turn].source_byte;
        bool contiguous = source != XDC_IR_NONE;
        bool every = true;
        for (unsigned i = 0; i < bytes; i++) {
            mem_byte b = state.bytes[turn ? turn - i : i];
            unsigned shift = i * 8;
            if (b.defined != 255) every = false;
            if (shift < 64) {
                out->facts.defined |= (uint64_t)b.defined << shift;
                out->facts.known |= (uint64_t)b.known << shift;
                out->facts.value |= (uint64_t)b.value << shift;
            }
            if (state.bytes[i].written) out->written_bytes |= 1u << i;
            out->bytes[i] = (xdc_memory_byte_source){b.source, b.source_byte};
            if (b.source != source || b.source_byte != offset + i) contiguous = false;
        }
        if (contiguous) {
            out->forwarded_value = source;
            out->forwarded_bit_offset = offset * 8;
            if (mem_saved_entry(g, source)) out->saved_entry_value = source;
        }
        wide_defined = bytes > 8 && every;
    }
    out->initialized = bytes > 8 ? wide_defined : mem_full(out->facts);
    ok = true;
done:
    q->target_external = saved_external;
    free(states);
    free(needed);
    free(pending);
    q->depth--;
    if (!ok) mem_clear_proof(out);
    return ok;
}
static bool mem_query_init(mem_query *q, xdc_memory *m)
{
    memset(q, 0, sizeof(*q));
    q->owner = m;
    q->remaining = m->work_limit;
    size_t count = m->graph->node_count;
    q->address_active = (unsigned char *)calloc(count, 1);
    q->scalar_state = (unsigned char *)calloc(count, 1);
    q->load_active = (unsigned char *)calloc(count, 1);
    q->scalar = (xdc_pc_bitvector *)calloc(count, sizeof(*q->scalar));
    q->stack_active = (unsigned char *)calloc(count, 1);
    q->stack_answer = (unsigned char *)calloc(count, 1);
    q->stack_cut = (uint32_t *)calloc(count, sizeof(uint32_t));
    q->stack_position = (uint32_t *)calloc(count, sizeof(uint32_t));
    q->stack_trail = (uint32_t *)calloc(count, sizeof(uint32_t));
    q->cut = MEM_NO_CUT;
    if (!q->address_active || !q->scalar_state || !q->load_active || !q->scalar || !q->stack_active || !q->stack_answer || !q->stack_cut || !q->stack_position ||
        !q->stack_trail) return mem_error(m, "memory proof allocation failed");
    return true;
}
static void mem_query_free(mem_query *q)
{
    free(q->address_active);
    free(q->scalar_state);
    free(q->load_active);
    free(q->scalar);
    free(q->stack_active);
    free(q->stack_answer);
    free(q->stack_cut);
    free(q->stack_position);
    free(q->stack_trail);
}
/* Common SSA identity is stronger than the escape question requires. At a
 * memory join, distinct scalar stores can all be independent of the frame.
 * Walk each still-demanded byte backwards to every reaching writer. An active
 * memory edge only closes a cycle; no false result is cached across roots.
 * The caller separately requires complete initialized private storage, so an
 * uninitialized cycle cannot manufacture a value. Unknown aliasing, entry
 * memory and observable/unknown call writes remain conservative barriers. */
static bool mem_stack_value(mem_query *, xdc_ir_id);
static bool mem_stack_contents(mem_query *q, xdc_ir_id memory, xdc_memory_address target, unsigned needed, unsigned char *active)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (!needed) return false;
    if (memory >= g->node_count || g->nodes[memory].type.kind != XDC_IR_MEMORY || !mem_enter(q)) return true;
    unsigned prior_active = active[memory];
    needed &= ~prior_active;
    if (!needed) {
        q->depth--;
        return false;
    }
    active[memory] = (unsigned char)(prior_active | needed);
    const xdc_ir_node *n = g->nodes + memory;
    bool result = true;
    if (n->op == XDC_IR_PHI) {
        bool found = false;
        result = false;
        for (size_t i = 0; i < n->input_count; i++)
            if (mem_phi_input(g, n, i)) {
                found = true;
                if (mem_stack_contents(q, n->inputs[i], target, needed, active)) {
                    result = true;
                    break;
                }
            }
        if (!found) result = true;
    } else if (n->op == XDC_IR_COPY) result = mem_stack_contents(q, n->inputs[0], target, needed, active);
    else if (n->op == XDC_IR_STORE) {
        xdc_memory_address dest = mem_address(q, n->inputs[1]);
        unsigned bits = g->nodes[n->inputs[2]].type.bits;
        if (bits && bits <= 64 && !(bits % 8) && !(n->effects & ~XDC_IR_EFFECT_WRITE)) {
            unsigned extent = 8;
            while (extent && !(needed & (1u << (extent - 1)))) extent--;
            if (mem_disjoint_contract(q->owner, target, extent, dest, bits / 8) ||
                (g->external_objects && mem_in_frame(q->owner, target, extent) && dest.kind != XDC_MEMORY_STACK_RELATIVE && !mem_stack_value(q, n->inputs[1])))
                result = mem_stack_contents(q, n->inputs[0], target, needed, active);
            else if (mem_same_base(target, dest)) {
                unsigned covered = 0;
                uint64_t mask = xdc_pc_width_mask(target.bits);
                for (unsigned i = 0; i < 8; i++)
                    if ((needed & (1u << i)) && ((target.offset + i - dest.offset) & mask) < bits / 8) covered |= 1u << i;
                result = (covered && mem_stack_value(q, n->inputs[2])) || mem_stack_contents(q, n->inputs[0], target, needed & ~covered, active);
            }
        }
    } else if (n->op == XDC_IR_CALL || n->op == XDC_IR_MEMORY_CLOBBER) {
        const xdc_ir_node *call = n->op == XDC_IR_CALL ? n : n->input_count > 1 ? g->nodes + n->inputs[1] : NULL;
        unsigned extent = 8;
        while (extent && !(needed & (1u << (extent - 1)))) extent--;
        if (call && call->op == XDC_IR_CALL && !(call->effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE)))
            result = mem_stack_contents(q, n->inputs[0], target, needed, active);
        /* C object model: a callee cannot reach unexposed bytes of this frame. */
        else if (g->external_objects && mem_in_frame(q->owner, target, extent) && !q->owner->stack_escaped && !mem_exposed(q->owner, target, extent))
            result = mem_stack_contents(q, n->inputs[0], target, needed, active);
    } else if (n->op == XDC_IR_MEMORY_ENTRY && g->external_objects && mem_in_frame(q->owner, target, 1)) {
        /* Frame bytes before any store hold no address of this activation. */
        result = false;
    }
    active[memory] = (unsigned char)prior_active;
    q->depth--;
    return result;
}
/* This deliberately over-approximates frame escape across the whole function.
 * Private stack-to-stack pointer saves are not escapes. An exact forwarded LOAD
 * follows its stored source, distinguishing ordinary scalar spills from saved
 * frame pointers. Distinct reaching writers may instead be proved jointly.
 * A private LOAD without a complete source proof remains an escape candidate
 * even when its scalar type is integer. Cyclic scalar dependencies
 * are an existential reachability problem: a backedge adds no new root, while
 * every other incoming dependency must still be searched. A false result is
 * remembered for good only once nothing it relied on is still open, so a later
 * root cannot reuse an incompletely traversed SCC.
 * Separate active marks keep nested memory/address queries independent. */
static bool mem_stack_search(mem_query *q, xdc_ir_id id);
static bool mem_stack_value(mem_query *q, xdc_ir_id id)
{
    id = xdc_ir_resolve(q->owner->graph, id);
    if (q->stack_active[id]) {
        if (q->stack_position[id] < q->cut) q->cut = q->stack_position[id];
        return !mem_step(q);
    }
    if (!q->assumed && q->stack_answer[id] != MEM_STACK_UNKNOWN) {
        if (q->stack_answer[id] == MEM_STACK_NO_YET && q->stack_cut[id] < q->cut) q->cut = q->stack_cut[id];
        return !mem_step(q);
    }
    const uint32_t outer_cut = q->cut, mark = q->trail_count, position = q->position++;
    const bool outer_tainted = q->stack_tainted;
    q->cut = MEM_NO_CUT;
    q->stack_tainted = false;
    q->stack_position[id] = position;
    const bool result = mem_stack_search(q, id), tainted = q->stack_tainted || q->assumed || q->owner->error;
    const uint32_t cut = q->cut < position ? q->cut : MEM_NO_CUT;
    q->position = position;
    if (result || tainted || cut == MEM_NO_CUT) {
        /* What relied on this value is now settled with it, or void. */
        while (q->trail_count > mark) q->stack_answer[q->stack_trail[--q->trail_count]] = result || tainted ? MEM_STACK_UNKNOWN : MEM_STACK_NO;
        /* A positive answer may only be this proof's caution, made inside
         * others still open: asked again on its own it can turn out negative. */
        if (!tainted && !result) q->stack_answer[id] = MEM_STACK_NO;
    } else {
        q->stack_answer[id] = MEM_STACK_NO_YET;
        q->stack_cut[id] = cut;
        for (uint32_t i = mark; i < q->trail_count; i++)
            if (q->stack_cut[q->stack_trail[i]] > cut) q->stack_cut[q->stack_trail[i]] = cut;
        q->stack_trail[q->trail_count++] = id;
    }
    /* A positive answer stands by itself; a negative one hands its reliance on. */
    q->cut = result || cut > outer_cut ? outer_cut : cut;
    q->stack_tainted = outer_tainted || (tainted && !result);
    return result;
}
/* The frame became observable: earlier negative answers may no longer hold. */
static void mem_stack_forget(mem_query *q)
{
    memset(q->stack_answer, 0, q->owner->graph->node_count);
    q->trail_count = 0;
}
static bool mem_stack_search(mem_query *q, xdc_ir_id id)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (!mem_enter(q)) return true;
    const xdc_ir_node *n = g->nodes + id;
    bool result = false;
    q->stack_active[id] = 1;
    /* C object model: an integer narrower than the stack pointer cannot
     * carry a usable address of this activation. */
    unsigned pointer_bits = q->owner->frame_count ? g->nodes[xdc_ir_resolve(g, q->owner->frames[0].base)].type.bits : 0;
    if (g->external_objects && pointer_bits && n->type.kind == XDC_IR_INTEGER && n->type.bits < pointer_bits) result = false;
    /* A floating value is never an address (its bits reach memory only as data). */
    else if (n->type.kind == XDC_IR_FLOAT) result = false;
    else if (n->op == XDC_IR_STACK_ADDRESS) result = true;
    else if (n->op == XDC_IR_LOAD && q->load_active[id] && g->external_objects) {
        /* Stack provenance is a least fixed point: a load reached again
         * while its own proof is open adds no new source on this cycle. */
        q->stack_tainted = true;
        result = false;
    } else if (n->op == XDC_IR_LOAD) {
        xdc_memory_proof p = {0};
        bool proven = false, forwarded = false;
        if (!q->load_active[id] && n->type.bits && n->type.bits % 8 == 0) {
            q->load_active[id] = 1;
            proven = mem_range(q, n->inputs[0], n->inputs[1], n->type.bits / 8, &p);
            if (n->effects & XDC_IR_EFFECT_VOLATILE) proven = false;
            forwarded = proven && p.forwarded_value != XDC_IR_NONE && p.forwarded_value != id;
            q->load_active[id] = 0;
        }
        if (proven && xdc_pc_bits_constant(p.facts)) result = false;
        else if (forwarded) result = mem_stack_value(q, p.forwarded_value);
        else {
            bool complete = proven && !(n->effects & XDC_IR_EFFECT_VOLATILE);
            for (unsigned i = 0; complete && i < n->type.bits / 8; i++) {
                xdc_memory_byte_source byte = p.bytes[i];
                if (byte.source >= g->node_count || byte.source == id || byte.byte_offset >= 8 || g->nodes[byte.source].type.bits < (byte.byte_offset + 1) * 8)
                    complete = false;
            }
            if (complete) {
                for (unsigned i = 0; i < n->type.bits / 8; i++)
                    if (mem_stack_value(q, p.bytes[i].source)) {
                        result = true;
                        break;
                    }
            } else if (proven && p.private_frame && p.initialized && n->type.bits <= 64 && p.written_bytes == ((1u << (n->type.bits / 8)) - 1)) {
                unsigned char *active = calloc(g->node_count, 1);
                if (!active) {
                    mem_error(q->owner, "memory escape proof allocation failed");
                    result = true;
                } else {
                    result = mem_stack_contents(q, n->inputs[0], p.address, p.written_bytes, active);
                    free(active);
                }
            } else if (proven && g->external_objects && p.address.kind == XDC_MEMORY_STACK_RELATIVE &&
                       !(p.address.offset >> (p.address.bits ? p.address.bits - 1 : 63)) && !p.written_bytes) {
                /* Unwritten caller-area contents (incoming arguments) predate
                 * this activation and cannot hold its addresses. */
                result = false;
            } else if (proven && p.private_frame && q->owner->graph->external_objects && n->type.bits <= 64) {
                /* Bytes no store of this activation reaches are indeterminate
                 * pre-entry contents under the C object model; only written
                 * bytes can carry this frame's address. */
                result = false;
                if (p.written_bytes) {
                    unsigned char *active = calloc(g->node_count, 1);
                    if (!active) {
                        mem_error(q->owner, "memory escape proof allocation failed");
                        result = true;
                    } else {
                        result = mem_stack_contents(q, n->inputs[0], p.address, p.written_bytes, active);
                        free(active);
                    }
                }
            } else result = mem_address(q, n->inputs[1]).kind == XDC_MEMORY_STACK_RELATIVE;
        }
    } else
        for (size_t i = 0; i < n->input_count; i++)
            if (g->nodes[n->inputs[i]].type.kind != XDC_IR_MEMORY && mem_stack_value(q, n->inputs[i])) {
                result = true;
                break;
            }
    q->stack_active[id] = 0;
    q->depth--;
    return result;
}
bool xdc_memory_init_with_frames(xdc_memory *m, const xdc_ir_graph *g, const xdc_memory_binding *bindings, size_t count, const xdc_memory_frame *frames,
                                 size_t frame_count, size_t limit)
{
    if (!m) return false;
    memset(m, 0, sizeof(*m));
    m->graph = g;
    m->bindings = bindings;
    m->binding_count = count;
    m->frames = frames;
    m->frame_count = frame_count;
    if (!g || g->error || !g->finalized || !g->node_count || (count && !bindings) || (frame_count && !frames))
        return mem_error(m, "invalid memory proof graph or bindings");
    if (g->node_count > SIZE_MAX / sizeof(mem_state) || g->node_count > SIZE_MAX / sizeof(xdc_pc_bitvector)) return mem_error(m, "memory proof graph size overflow");
    m->work_limit = limit ? limit : g->node_count > 131072 ? 16777216 : g->node_count * 128 + 65536;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (mem_reachable(g, n) && !n->facts_reached) return mem_error(m, "memory proof graph is not analyzed");
    }
    for (size_t i = 0; i < count; i++) {
        const xdc_memory_binding *b = bindings + i;
        if (b->base >= g->node_count || !b->size) return mem_error(m, "invalid memory object binding");
        unsigned bits = g->nodes[b->base].type.bits;
        if (!xdc_ir_address_bits(g, bits) || b->size > xdc_pc_width_mask(bits) || b->offset > xdc_pc_width_mask(bits)) return mem_error(m, "invalid memory object range");
        for (size_t j = 0; j < i; j++)
            if (xdc_ir_resolve(g, b->base) == xdc_ir_resolve(g, bindings[j].base)) return mem_error(m, "duplicate memory object base");
        if (g->nodes[xdc_ir_resolve(g, b->base)].op == XDC_IR_STACK_ADDRESS) return mem_error(m, "private stack cannot be an external binding");
    }
    for (size_t i = 0; i < frame_count; i++) {
        const xdc_memory_frame *f = frames + i;
        if (f->base >= g->node_count || !f->size) return mem_error(m, "invalid private frame binding");
        const xdc_ir_node *n = g->nodes + xdc_ir_resolve(g, f->base);
        if (n->op != XDC_IR_STACK_ADDRESS || !xdc_ir_address_bits(g, n->type.bits) || f->size > xdc_pc_width_mask(n->type.bits) ||
            f->offset > xdc_pc_width_mask(n->type.bits))
            return mem_error(m, "invalid private frame range");
    }
    mem_query q;
    bool ok = mem_query_init(&q, m), escaped = m->stack_escaped, exposed = m->frame_exposed;
    uint64_t objects = m->exposed_objects;
    if (ok)
        for (size_t i = 0; i < g->node_count && !m->error; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (!mem_reachable(g, n)) continue;
            if (!mem_step(&q)) break;
            if (m->stack_escaped != escaped || m->frame_exposed != exposed || m->exposed_objects != objects) {
                mem_stack_forget(&q);
                escaped = m->stack_escaped, exposed = m->frame_exposed, objects = m->exposed_objects;
            }
            if (n->op == XDC_IR_STORE) {
                xdc_memory_address dest = mem_address(&q, n->inputs[1]);
                unsigned bits = g->nodes[n->inputs[2]].type.bits;
                if ((bits % 8 || !mem_in_frame(m, dest, bits / 8)) && mem_stack_value(&q, n->inputs[2])) m->stack_escaped = true;
            } else if (n->op == XDC_IR_CALL) {
                const xdc_ir_call_summary *summary = xdc_ir_get_call_summary(g, (xdc_ir_id)i);
                /* A noncapturing write-only summary exposes precisely its writes.
                 * Unknown read ranges still make private storage observable, so
                 * retain the conservative whole-frame escape barrier for them. */
                if (!summary || !summary->noncapturing || summary->reads_memory)
                    for (size_t p = 0; p < n->input_count; p++)
                        if (g->nodes[n->inputs[p]].type.kind != XDC_IR_MEMORY && mem_stack_value(&q, n->inputs[p])) {
                            size_t object = mem_object_base(&q, n->inputs[p]);
                            xdc_memory_address argument = mem_address(&q, n->inputs[p]);
                            if (object < 64) m->exposed_objects |= UINT64_C(1) << object;
                            else if (g->external_objects && argument.kind == XDC_MEMORY_STACK_RELATIVE && mem_in_frame(m, argument, 1)) m->frame_exposed = true;
                            else m->stack_escaped = true;
                        }
                if (summary)
                    for (size_t w = 0; w < summary->write_count; w++) {
                        const xdc_ir_call_write *write = summary->writes + w;
                        if ((summary->reads_memory || !summary->noncapturing) && mem_stack_value(&q, write->address)) m->stack_escaped = true;
                        xdc_memory_address dest = mem_address(&q, write->address);
                        if (!mem_in_frame(m, dest, write->bits / 8) && mem_stack_value(&q, write->value)) m->stack_escaped = true;
                    }
            }
        }
    if (ok)
        for (size_t i = 0; i < g->block_count && !m->error; i++) {
            const xdc_ir_block *b = g->blocks + i;
            /* Under the C object model the frame is dead once it returns: a
             * returned address cannot reach this activation's storage. */
            if (b->reachable && b->terminator == XDC_IR_RETURN && b->result != XDC_IR_NONE && !g->external_objects && mem_stack_value(&q, b->result))
                m->stack_escaped = true;
        }
    mem_query_free(&q);
    return ok && !m->error;
}
bool xdc_memory_init(xdc_memory *m, const xdc_ir_graph *g, const xdc_memory_binding *bindings, size_t count, size_t limit)
{
    return xdc_memory_init_with_frames(m, g, bindings, count, NULL, 0, limit);
}
void xdc_memory_free(xdc_memory *m)
{
    if (m) memset(m, 0, sizeof(*m));
}
bool xdc_memory_may_be_stack(xdc_memory *m, xdc_ir_id value, bool *result)
{
    if (result) *result = true;
    if (!m || !result || m->error || !m->graph || value >= m->graph->node_count) return false;
    mem_query q;
    bool ok = mem_query_init(&q, m);
    if (ok) *result = mem_stack_value(&q, value);
    mem_query_free(&q);
    if (m->error) {
        *result = true;
        return false;
    }
    return ok;
}
/* C object model provenance: the frame address an access is derived from
 * when the remaining terms are non-address integers (an index), looking
 * through exactly forwarded loads of spilled pointers. */
static bool mem_anchor(mem_query *q, xdc_ir_id id, xdc_memory_address *out, unsigned depth)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (depth > 32 || id >= g->node_count) return false;
    id = xdc_ir_resolve(g, id);
    const xdc_ir_node *n = g->nodes + id;
    xdc_memory_address a = mem_address(q, id);
    if (a.kind == XDC_MEMORY_STACK_RELATIVE) {
        *out = a;
        return true;
    }
    if ((n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) && n->input_count == 2) {
        for (unsigned side = 0; side < (n->op == XDC_IR_ADD ? 2u : 1u); side++) {
            if (mem_stack_value(q, n->inputs[side]) && !mem_stack_value(q, n->inputs[side ^ 1])) return mem_anchor(q, n->inputs[side], out, depth + 1);
        }
        return false;
    }
    if ((n->op == XDC_IR_COPY || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT || n->op == XDC_IR_TRUNC) && n->input_count == 1 &&
        g->nodes[n->inputs[0]].type.bits == n->type.bits)
        return mem_anchor(q, n->inputs[0], out, depth + 1);
    if (n->op == XDC_IR_LOAD && n->type.bits && n->type.bits % 8 == 0 && !(n->effects & XDC_IR_EFFECT_VOLATILE)) {
        xdc_memory_proof p;
        if (mem_range(q, n->inputs[0], n->inputs[1], n->type.bits / 8, &p) && p.forwarded_value != XDC_IR_NONE && p.forwarded_value != id && !p.forwarded_bit_offset)
            return mem_anchor(q, p.forwarded_value, out, depth + 1);
    }
    return false;
}
/* Linear form of an address: frame root count, constant and per-atom
 * coefficients, looking through exactly forwarded loads. */
typedef struct mem_linear {
    xdc_ir_id atom[8];
    int64_t coef[8];
    unsigned count;
    int64_t constant, stack;
    xdc_ir_id root;
} mem_linear;
static bool mem_linear_collect(mem_query *q, xdc_ir_id id, int64_t scale, mem_linear *l, unsigned depth)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (depth > 48 || id >= g->node_count) return false;
    id = xdc_ir_resolve(g, id);
    const xdc_ir_node *n = g->nodes + id;
    switch (n->op) {
        case XDC_IR_CONSTANT: {
            uint64_t raw = n->immediate & xdc_pc_width_mask(n->type.bits), sign = n->type.bits ? UINT64_C(1) << (n->type.bits - 1) : 0;
            l->constant += scale * ((raw & sign) ? (int64_t)(raw | ~xdc_pc_width_mask(n->type.bits)) : (int64_t)raw);
            return true;
        }
        case XDC_IR_STACK_ADDRESS:
            l->stack += scale;
            l->root = id;
            return true;
        case XDC_IR_ADD: return mem_linear_collect(q, n->inputs[0], scale, l, depth + 1) && mem_linear_collect(q, n->inputs[1], scale, l, depth + 1);
        case XDC_IR_SUB: return mem_linear_collect(q, n->inputs[0], scale, l, depth + 1) && mem_linear_collect(q, n->inputs[1], -scale, l, depth + 1);
        case XDC_IR_MUL:
        case XDC_IR_SHL:
            for (unsigned side = 0; side < 2; side++) {
                const xdc_ir_node *k = g->nodes + xdc_ir_resolve(g, n->inputs[side]);
                if (k->op != XDC_IR_CONSTANT || (n->op == XDC_IR_SHL && side == 0)) continue;
                int64_t factor = n->op == XDC_IR_MUL ? (int64_t)k->immediate : k->immediate < 32 ? (int64_t)1 << k->immediate : 0;
                if (!factor || factor > (INT64_C(1) << 32) || factor < -(INT64_C(1) << 32)) return false;
                return mem_linear_collect(q, n->inputs[side ^ 1], scale * factor, l, depth + 1);
            }
            break;
        case XDC_IR_COPY: return mem_linear_collect(q, n->inputs[0], scale, l, depth + 1);
        case XDC_IR_LOAD: {
            xdc_memory_proof p;
            if (!(n->effects & XDC_IR_EFFECT_VOLATILE) && n->type.bits && n->type.bits % 8 == 0 && mem_range(q, n->inputs[0], n->inputs[1], n->type.bits / 8, &p) &&
                p.forwarded_value != XDC_IR_NONE && p.forwarded_value != id && !p.forwarded_bit_offset &&
                g->nodes[xdc_ir_resolve(g, p.forwarded_value)].type.bits == n->type.bits)
                return mem_linear_collect(q, p.forwarded_value, scale, l, depth + 1);
            break;
        }
        default: break;
    }
    for (unsigned i = 0; i < l->count; i++)
        if (l->atom[i] == id) {
            l->coef[i] += scale;
            return true;
        }
    if (l->count == 8) return false;
    l->atom[l->count] = id;
    l->coef[l->count++] = scale;
    return true;
}
bool xdc_memory_address_stride(xdc_memory *m, xdc_ir_id value, xdc_memory_address *anchor, uint64_t *stride)
{
    if (anchor) *anchor = mem_unknown(0);
    if (stride) *stride = 0;
    if (!m || !anchor || !stride || m->error || !m->graph || value >= m->graph->node_count) return false;
    mem_query q;
    bool ok = mem_query_init(&q, m);
    mem_linear l;
    memset(&l, 0, sizeof(l));
    ok = ok && mem_linear_collect(&q, value, 1, &l, 0) && l.stack == 1;
    mem_query_free(&q);
    if (!ok || m->error) return false;
    uint64_t g = 0;
    for (unsigned i = 0; i < l.count; i++)
        if (l.coef[i]) {
            uint64_t c = l.coef[i] < 0 ? (uint64_t)-l.coef[i] : (uint64_t)l.coef[i];
            while (c) {
                uint64_t t = g % c;
                g = c;
                c = t;
            }
        }
    unsigned bits = m->graph->nodes[xdc_ir_resolve(m->graph, value)].type.bits;
    anchor->kind = XDC_MEMORY_STACK_RELATIVE;
    anchor->bits = bits;
    anchor->base = l.root;
    anchor->binding = SIZE_MAX;
    anchor->offset = (uint64_t)l.constant & xdc_pc_width_mask(bits);
    *stride = g;
    return true;
}
bool xdc_memory_frame_anchor(xdc_memory *m, xdc_ir_id value, xdc_memory_address *anchor)
{
    if (anchor) *anchor = mem_unknown(0);
    if (!m || !anchor || m->error || !m->graph || value >= m->graph->node_count || !m->graph->external_objects) return false;
    mem_query q;
    bool ok = mem_query_init(&q, m);
    ok = ok && mem_anchor(&q, value, anchor, 0) && mem_in_frame(m, *anchor, 1);
    mem_query_free(&q);
    return ok && !m->error;
}
bool xdc_memory_exposed(const xdc_memory *m, xdc_memory_address target, unsigned bytes)
{
    return m && m->graph && mem_exposed(m, target, bytes);
}
bool xdc_memory_resolve_address(xdc_memory *m, xdc_ir_id value, xdc_memory_address *out)
{
    if (out) *out = mem_unknown(0);
    if (!m || !out || m->error || !m->graph) return false;
    mem_query q;
    bool ok = mem_query_init(&q, m);
    if (ok) *out = mem_address(&q, value);
    mem_query_free(&q);
    if (out->kind == XDC_MEMORY_UNKNOWN) *out = mem_unknown(out->bits);
    if (m->error) {
        *out = mem_unknown(0);
        return false;
    }
    return ok;
}
bool xdc_memory_range(xdc_memory *m, xdc_ir_id memory, xdc_ir_id address, unsigned bytes, xdc_memory_proof *out)
{
    if (out) mem_clear_proof(out);
    if (!m || !out || m->error || !m->graph) return false;
    mem_query q;
    bool ok = mem_query_init(&q, m);
    if (ok) ok = mem_range(&q, memory, address, bytes, out);
    mem_query_free(&q);
    return ok && !m->error;
}
bool xdc_memory_load(xdc_memory *m, xdc_ir_id load, xdc_memory_proof *out)
{
    if (out) mem_clear_proof(out);
    if (!m || !out || m->error || !m->graph) return false;
    const xdc_ir_graph *g = m->graph;
    if (load >= g->node_count || g->nodes[load].op != XDC_IR_LOAD || !g->nodes[load].type.bits || g->nodes[load].type.bits % 8)
        return mem_error(m, "invalid memory load query");
    const xdc_ir_node *n = g->nodes + load;
    mem_query q;
    bool ok = mem_query_init(&q, m);
    if (ok) {
        q.load_active[load] = 1;
        ok = mem_range(&q, n->inputs[0], n->inputs[1], n->type.bits / 8, out);
    }
    if (ok && (n->effects & XDC_IR_EFFECT_VOLATILE)) {
        out->facts.known = out->facts.value = 0;
        out->forwarded_value = out->saved_entry_value = XDC_IR_NONE;
        out->forwarded_bit_offset = 0;
        for (unsigned i = 0; i < 16; i++) out->bytes[i] = (xdc_memory_byte_source){XDC_IR_NONE, 0};
    }
    mem_query_free(&q);
    return ok && !m->error;
}
bool xdc_memory_value_facts(xdc_memory *m, xdc_ir_id value, xdc_pc_bitvector *out)
{
    if (out) memset(out, 0, sizeof(*out));
    if (!m || !out || m->error || !m->graph) return false;
    mem_query q;
    bool ok = mem_query_init(&q, m);
    if (ok) *out = mem_scalar(&q, value);
    mem_query_free(&q);
    if (m->error) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    return ok;
}
