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
    /* mem_range() leaves out what a further pass would only repeat. Its steps
     * count as a debt, never too low: when the work limit might not have
     * allowed for them, the query is made again with every step (`exact`). */
    size_t debt;
    size_t once; /* Steps, taken or owed, for scalars now remembered: a repetition would not take them. */
    bool exact;
    uint32_t stack_queries;
} mem_query;
/* Working storage of one mem_range() call, by nesting depth. States and marks
 * are kept for the graph's memory versions only. */
typedef struct mem_frame {
    mem_state *states;
    const mem_state **at; /* Where the state of a version is: its own place, or that of the version it leaves as it was. */
    unsigned char *needed;
    uint32_t *pending;
    uint32_t *changed, *evaluated, *cost; /* Set for the versions needed; cost: steps of the last evaluation. */
} mem_frame;
#define MEM_REPEAT UINT32_MAX /* A cost: always evaluate again. */
/* An address made of constants only: the same in every query. */
typedef struct mem_fixed {
    unsigned char known, height;    /* known: 1 no, 2 yes. */
    unsigned short steps, scalars; /* Steps mem_address() takes for it; scalars: only the first time in a query. */
    xdc_memory_address address;
} mem_fixed;
/* What all queries of one xdc_memory share. The graph and the contracts are
 * immutable while it lives and every public query starts afresh, so an answer
 * given once holds for the next caller. The arrays of a query are zero between
 * queries: `touched` names the entries a query set. */
struct xdc_memory_cache {
    mem_query arrays;
    size_t count; /* Nodes of the graph. */
    bool no_stack_stored; /* No memory value can carry this activation's address. */
    unsigned char *mark;
    uint32_t *touched, touched_count;
    uint32_t *index, *versions, version_count; /* Memory versions, in the order of their identifiers. */
    unsigned char *entry_value;                /* Nonzero: some variable's incoming value. */
    unsigned char *bound;                      /* Nonzero: the base of some binding. */
    unsigned char *read_back;                  /* By memory version: one not after it reads it. */
    mem_fixed *fixed;
    unsigned char *charged; /* This query has taken the scalar steps of the fixed address. */
    mem_frame frames[256];
    unsigned nesting;
    xdc_memory_proof **loads;
    unsigned char *located, *stack; /* Answers known: xdc_memory_resolve_address(), xdc_memory_may_be_stack() (1 no, 2 yes). */
    xdc_memory_address *locations;
    size_t limit; /* The work limit these answers were found with. */
};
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

/* The scalar mem_scalar() finds for a constant node. */
static bool mem_constant(const xdc_ir_graph *g, xdc_ir_id id, xdc_pc_bitvector *out)
{
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count || g->nodes[id].op != XDC_IR_CONSTANT || g->nodes[id].input_count || !g->nodes[id].type.bits || !mem_reachable(g, g->nodes + id)) return false;
    *out = g->nodes[id].facts;
    return xdc_pc_bits_constant(*out);
}
/* The address of a resolved value when no query can find another one. */
static const mem_fixed *mem_fixed_address(xdc_memory *m, xdc_ir_id id, unsigned depth)
{
    const xdc_ir_graph *g = m->graph;
    mem_fixed *f = m->cache->fixed + id;
    if (f->known) return f->known == 2 ? f : NULL;
    f->known = 1;
    const xdc_ir_node *n = g->nodes + id;
    mem_fixed out = {2, 1, 1, 0, mem_unknown(n->type.bits)};
    const mem_fixed *inner = NULL;
    xdc_pc_bitvector c;
    if (depth > 64 || n->op == XDC_IR_PHI || n->op == XDC_IR_SELECT) return NULL;
    if (xdc_ir_address_bits(g, n->type.bits) && !m->cache->bound[id]) {
        if (n->op == XDC_IR_STACK_ADDRESS) {
            out.address.kind = XDC_MEMORY_STACK_RELATIVE;
            out.address.base = id;
        } else if (n->op == XDC_IR_CONSTANT) {
            out.address.kind = XDC_MEMORY_ABSOLUTE;
            out.address.offset = n->immediate & xdc_pc_width_mask(out.address.bits);
        } else if ((n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) && n->input_count == 1 &&
                   g->nodes[n->inputs[0]].type.bits == n->type.bits) {
            inner = mem_fixed_address(m, xdc_ir_resolve(g, n->inputs[0]), depth + 1);
            if (!inner) return NULL;
            out.address = inner->address;
        } else if (n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) {
            if (n->input_count != 2 || !mem_constant(g, n->inputs[1], &c)) return NULL;
            inner = mem_fixed_address(m, xdc_ir_resolve(g, n->inputs[0]), depth + 1);
            if (!inner) return NULL;
            out.address = inner->address;
            if (out.address.kind != XDC_MEMORY_UNKNOWN)
                out.address.offset = (n->op == XDC_IR_ADD ? out.address.offset + c.value : out.address.offset - c.value) & xdc_pc_width_mask(out.address.bits);
            out.scalars = 1;
            out.height = 2;
        }
    } else if (m->cache->bound[id]) return NULL;
    if (inner) {
        if (inner->height >= out.height) out.height = (unsigned char)(inner->height + 1);
        out.steps = (unsigned short)(out.steps + inner->steps);
        out.scalars = (unsigned short)(out.scalars + inner->scalars);
    }
    *f = out;
    return f;
}
static void mem_touch(mem_query *q, xdc_ir_id id);
static xdc_memory_address mem_address(mem_query *q, xdc_ir_id id)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (id >= g->node_count) {
        mem_error(q->owner, "invalid memory address value");
        return mem_unknown(0);
    }
    id = xdc_ir_resolve(g, id);
    const xdc_ir_node *n = g->nodes + id;
    if (!q->exact && !q->owner->error) {
        const mem_fixed *f = mem_fixed_address(q->owner, id, 0);
        if (f && q->depth + f->height <= 256) {
            q->debt += f->steps;
            if (f->scalars && !q->owner->cache->charged[id]) {
                mem_touch(q, id);
                q->owner->cache->charged[id] = 1;
                q->debt += f->scalars;
                q->once += f->scalars;
            }
            return f->address;
        }
    }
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
    for (size_t i = 0; q->owner->cache->bound[id] && i < q->owner->binding_count; i++)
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
/* A state holds the queried bytes only, and only if reached; the rest of the
 * array is not set. */
static void mem_empty_state(mem_state *s, bool reached, unsigned bytes)
{
    static const mem_byte empty = {0, 0, 0, 0, XDC_IR_NONE, 0};
    s->reached = reached;
    if (!reached) return;
    for (unsigned i = 0; i < bytes; i++) s->bytes[i] = empty;
}
static void mem_copy_state(mem_state *to, const mem_state *from, unsigned bytes)
{
    to->reached = from->reached;
    if (from->reached) memcpy(to->bytes, from->bytes, bytes * sizeof(*to->bytes));
}
static void mem_meet(mem_state *a, const mem_state *b, unsigned bytes)
{
    if (!a->reached) {
        mem_copy_state(a, b, bytes);
        return;
    }
    if (!b->reached) return;
    for (unsigned i = 0; i < bytes; i++) {
        mem_byte *x = a->bytes + i;
        const mem_byte *y = b->bytes + i;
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
}
static bool mem_state_equal(const mem_state *a, const mem_state *b, unsigned bytes)
{
    if (a->reached != b->reached) return false;
    if (!a->reached) return true;
    for (unsigned i = 0; i < bytes; i++) {
        const mem_byte x = a->bytes[i], y = b->bytes[i];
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
/* The entry of the query's arrays has to be cleared when the query ends. */
static void mem_touch(mem_query *q, xdc_ir_id id)
{
    struct xdc_memory_cache *c = q->owner->cache;
    if (c->mark[id]) return;
    c->mark[id] = 1;
    c->touched[c->touched_count++] = id;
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
    const size_t budget = q->remaining, debt = q->debt, once = q->once;
    if (!mem_enter(q)) return out;
    mem_touch(q, id);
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
        xdc_memory_proof *const *const known = w <= 64 && q->owner->cache->loads ? q->owner->cache->loads + id : NULL;
        /* A frame of single bytes has many loads: one proved on its own answers every later question. */
        if (known && *known) out = (*known)->facts;
        else if (!q->load_active[id]) {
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
        case XDC_IR_RBIT:
        case XDC_IR_CLZ: out = xdc_pc_bits(w, mem_full(a[0]) ? mask : 0, 0, 0); break;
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
        case XDC_IR_UMULH:
        case XDC_IR_UREM128: out = xdc_pc_bits_wide_unsigned(a, (unsigned)n->input_count); break;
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
    q->once = once + (budget - q->remaining) + (q->debt - debt);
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
static bool mem_saved_entry(const mem_query *q, xdc_ir_id value)
{
    return value < q->owner->graph->node_count && q->owner->cache->entry_value[value];
}
static void mem_store(mem_query *q, mem_state *prior, const xdc_ir_node *n, const xdc_memory_address target, unsigned bytes)
{
    if (!prior->reached) return;
    xdc_memory_address dest = mem_address(q, n->inputs[1]);
    unsigned bits = q->owner->graph->nodes[n->inputs[2]].type.bits;
    if (bits % 8 || !bits || bits > 128 || (n->effects & XDC_IR_EFFECT_VOLATILE)) {
        mem_empty_state(prior, true, bytes);
        return;
    }
    if (mem_disjoint_contract(q->owner, target, bytes, dest, bits / 8)) return;
    if (!mem_same_base(target, dest)) {
        /* Under the explicit C object model a store through an address with
         * no stack provenance cannot reach storage this activation owns. */
        if (q->owner->graph->external_objects && mem_in_frame(q->owner, target, bytes) && dest.kind != XDC_MEMORY_STACK_RELATIVE && !mem_stack_value(q, n->inputs[1]))
            return;
        /* Symmetrically, a write into this frame cannot reach an object the
         * query addresses without stack provenance. */
        if (q->target_external && mem_in_frame(q->owner, dest, bits / 8)) return;
        /* A store derived from a frame object (index arithmetic) stays in
         * that C object; a prologue spill belongs to none. */
        if (q->owner->graph->external_objects && mem_in_frame(q->owner, target, bytes)) {
            bool saved = true;
            for (unsigned b = 0; saved && b < bytes; b++)
                if (!prior->bytes[b].written || !mem_saved_entry(q, prior->bytes[b].source)) saved = false;
            xdc_memory_address anchor;
            if (saved && mem_anchor(q, n->inputs[1], &anchor, 0) && mem_frame_rooted(q->owner, anchor)) return;
        }
        mem_empty_state(prior, true, bytes);
        return;
    }
    uint64_t mask = xdc_pc_width_mask(target.bits);
    if (((target.offset - dest.offset) & mask) >= bits / 8 && ((dest.offset - target.offset) & mask) >= bytes) return;
    xdc_pc_bitvector facts = mem_scalar(q, n->inputs[2]);
    xdc_ir_id source = n->inputs[2];
    unsigned source_offset = 0;
    mem_source(q->owner->graph, &source, &source_offset);
    for (unsigned i = 0; i < bytes; i++) {
        uint64_t delta = (target.offset + i - dest.offset) & mask;
        if (delta < bits / 8) {
            const unsigned place = q->owner->graph->big_endian ? bits / 8 - 1 - (unsigned)delta : (unsigned)delta, shift = place * 8;
            mem_byte *b = prior->bytes + i;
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
}
static void mem_call(mem_query *q, mem_state *prior, const xdc_ir_node *call, const xdc_memory_address target, unsigned bytes)
{
    if (!prior->reached) return;
    const xdc_ir_call_summary *summary = call ? xdc_ir_get_call_summary(q->owner->graph, (xdc_ir_id)(call - q->owner->graph->nodes)) : NULL;
    if (summary) {
        if (!summary->preserves_other_memory) mem_empty_state(prior, true, bytes);
        for (size_t i = 0; i < summary->write_count; i++) {
            if (!mem_step(q)) {
                mem_empty_state(prior, true, bytes);
                return;
            }
            const xdc_ir_call_write *w = summary->writes + i;
            xdc_ir_id inputs[] = {XDC_IR_NONE, w->address, w->value};
            xdc_ir_node store = {0};
            store.op = XDC_IR_STORE;
            store.inputs = inputs;
            store.input_count = 3;
            store.effects = XDC_IR_EFFECT_WRITE;
            mem_store(q, prior, &store, target, bytes);
        }
        return;
    }
    if (call && !(call->effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE))) return;
    if (call && mem_in_frame(q->owner, target, bytes) && !q->owner->stack_escaped) {
        if (!mem_exposed(q->owner, target, bytes)) return;
        /* C object model: a saved incoming register (prologue spill) is not
         * part of any C object whose address could have been passed. */
        if (q->owner->graph->external_objects && q->owner->frame_exposed) {
            bool saved = true;
            for (unsigned b = 0; saved && b < bytes; b++)
                if (!prior->bytes[b].written || !mem_saved_entry(q, prior->bytes[b].source)) saved = false;
            if (saved) return;
        }
        /* The callee received this object's address: its bytes become
         * defined runtime contents of unknown value, never constants. */
        mem_empty_state(prior, true, bytes);
        for (unsigned b = 0; b < bytes; b++) {
            prior->bytes[b].defined = 255;
            prior->bytes[b].written = 1;
        }
        return;
    }
    mem_empty_state(prior, true, bytes);
}
static void mem_clear_proof(xdc_memory_proof *out)
{
    memset(out, 0, sizeof(*out));
    out->forwarded_value = out->saved_entry_value = XDC_IR_NONE;
    for (unsigned i = 0; i < 16; i++) out->bytes[i].source = XDC_IR_NONE;
}
/* True when mem_store() cannot change a byte of the query, wherever it is
 * evaluated: both addresses are fixed and apart. */
static bool mem_store_leaves(mem_query *q, uint32_t version, const xdc_ir_node *n, const xdc_memory_address *target, unsigned bytes)
{
    const xdc_ir_graph *g = q->owner->graph;
    const uint32_t input = q->owner->cache->index[n->inputs[0]];
    const unsigned bits = g->nodes[n->inputs[2]].type.bits;
    /* A reader that comes first has to see the state of the pass before. */
    if (input >= version || q->owner->cache->read_back[version] || n->inputs[1] >= g->node_count) return false;
    if (bits % 8 || !bits || bits > 128 || (n->effects & XDC_IR_EFFECT_VOLATILE)) return false;
    const mem_fixed *f = mem_fixed_address(q->owner, xdc_ir_resolve(g, n->inputs[1]), 0);
    if (!f || q->depth + f->height > 256) return false;
    if (mem_same_base(*target, f->address)) {
        const uint64_t mask = xdc_pc_width_mask(target->bits);
        /* Neither first byte lies in the other's range. */
        return ((target->offset - f->address.offset) & mask) >= bits / 8 && ((f->address.offset - target->offset) & mask) >= bytes;
    }
    return mem_disjoint_contract(q->owner, *target, bytes, f->address, bits / 8);
}
/* True when mem_store() overwrites every byte of the query. */
static bool mem_store_kills(mem_query *q, const xdc_ir_node *n, const xdc_memory_address *target, unsigned bytes)
{
    const xdc_ir_graph *g = q->owner->graph;
    const unsigned bits = g->nodes[n->inputs[2]].type.bits;
    if (bits % 8 || !bits || bits > 128 || (n->effects & ~XDC_IR_EFFECT_WRITE) || n->inputs[1] >= g->node_count) return false;
    const mem_fixed *f = mem_fixed_address(q->owner, xdc_ir_resolve(g, n->inputs[1]), 0);
    if (!f || q->depth + f->height > 256 || !mem_same_base(*target, f->address)) return false;
    const uint64_t mask = xdc_pc_width_mask(target->bits);
    const uint64_t delta = (target->offset - f->address.offset) & mask;
    return delta <= bits / 8 && bytes <= bits / 8 - delta;
}
/* What mem_store() asks for on the way to leaving the state as it was. */
static bool mem_store_value(mem_query *q, const xdc_ir_node *n, const xdc_memory_address *target, unsigned bytes)
{
    const xdc_memory_address dest = mem_address(q, n->inputs[1]);
    const unsigned written = q->owner->graph->nodes[n->inputs[2]].type.bits / 8;
    if (mem_same_base(*target, dest)) {
        const uint64_t mask = xdc_pc_width_mask(target->bits);
        if (((target->offset - dest.offset) & mask) >= written && ((dest.offset - target->offset) & mask) >= bytes) return !q->owner->error;
    }
    if (!mem_disjoint_contract(q->owner, *target, bytes, dest, written)) mem_scalar(q, n->inputs[2]);
    return !q->owner->error;
}
static bool mem_range(mem_query *q, xdc_ir_id memory, xdc_ir_id address, unsigned bytes, xdc_memory_proof *out)
{
    const xdc_ir_graph *g = q->owner->graph;
    struct xdc_memory_cache *c = q->owner->cache;
    const uint32_t *index = c->index;
    bool ok = false;
    size_t needed_count = 0;
    mem_clear_proof(out);
    if (memory >= g->node_count || g->nodes[memory].type.kind != XDC_IR_MEMORY || !bytes || bytes > 16) return mem_error(q->owner, "invalid memory proof query");
    if (!mem_enter(q)) return false;
    mem_frame *frame = c->frames + c->nesting++;
    bool saved_external = q->target_external;
    xdc_memory_address target = mem_address(q, address);
    if (q->owner->error) {
        q->target_external = saved_external;
        goto done;
    }
    q->target_external = g->external_objects && target.kind != XDC_MEMORY_STACK_RELATIVE && !q->owner->stack_escaped && !mem_stack_value(q, address);
    if (!frame->states) {
        frame->states = (mem_state *)malloc(c->version_count * sizeof(*frame->states)); /* Set below, for the versions needed. */
        frame->needed = (unsigned char *)calloc(c->version_count, 1);
        frame->pending = (uint32_t *)malloc(c->version_count * sizeof(*frame->pending));
        frame->changed = (uint32_t *)malloc(c->version_count * sizeof(*frame->changed));
        frame->evaluated = (uint32_t *)malloc(c->version_count * sizeof(*frame->evaluated));
        frame->cost = (uint32_t *)malloc(c->version_count * sizeof(*frame->cost));
        frame->at = (const mem_state **)malloc(c->version_count * sizeof(*frame->at));
        if (!frame->states || !frame->needed || !frame->pending || !frame->changed || !frame->evaluated || !frame->cost || !frame->at) {
            free(frame->states);
            free(frame->needed);
            free(frame->pending);
            free(frame->changed);
            free(frame->evaluated);
            free(frame->cost);
            free((void *)frame->at);
            memset(frame, 0, sizeof(*frame));
            mem_error(q->owner, "memory proof allocation failed");
            goto done;
        }
    }
    mem_state *const states = frame->states;
    const mem_state **const at = frame->at;
    unsigned char *const needed = frame->needed;
    uint32_t *const pending = frame->pending;
    /* A query only visits its memory ancestors. Looking at future stores would
     * create artificial recursive LOAD dependencies and unnecessary work. */
    size_t pending_count = 1;
    uint32_t first = index[memory], last = first;
    pending[0] = first;
    frame->changed[0] = first;
    size_t collected = 1;
    needed[first] = 1;
    while (pending_count) {
        const xdc_ir_node *n = g->nodes + c->versions[pending[--pending_count]];
        if (!mem_step(q)) break;
        if (n->op == XDC_IR_STORE && mem_store_kills(q, n, &target, bytes)) continue;
        for (size_t p = 0; p < n->input_count; p++) {
            const uint32_t input = index[n->inputs[p]];
            if (input == UINT32_MAX || needed[input] || (n->op == XDC_IR_PHI && !mem_phi_input(g, n, p))) continue;
            needed[input] = 1;
            if (input < first) first = input;
            if (input > last) last = input;
            pending[pending_count++] = input;
            frame->changed[collected++] = input;
        }
    }
    /* In the order of their identifiers; the marks are clear again. */
    if (collected <= 256) {
        for (size_t a = 1; a < collected; a++) {
            uint32_t v = frame->changed[a];
            size_t b = a;
            while (b > 0 && frame->changed[b - 1] > v) {
                frame->changed[b] = frame->changed[b - 1];
                b--;
            }
            frame->changed[b] = v;
        }
        memcpy(pending, frame->changed, collected * sizeof(*pending));
        needed_count = collected;
        for (size_t k = 0; k < needed_count; k++) {
            const uint32_t i = pending[k];
            needed[i] = 0;
            mem_empty_state(states + i, false, bytes);
            at[i] = states + i;
            frame->changed[i] = 0;
            frame->cost[i] = MEM_REPEAT;
        }
    } else {
        for (uint32_t i = first; i <= last; i++)
            if (needed[i]) {
                needed[i] = 0;
                mem_empty_state(states + i, false, bytes);
                at[i] = states + i;
                frame->changed[i] = 0;
                frame->cost[i] = MEM_REPEAT;
                pending[needed_count++] = i;
            }
    }
    if (q->owner->error) goto done;
    bool has_back_edge = false;
    for (size_t k = 0; k < needed_count && !has_back_edge; k++) {
        const uint32_t i = pending[k];
        const xdc_ir_node *n = g->nodes + c->versions[i];
        if (!mem_reachable(g, n)) continue;
        if (n->op == XDC_IR_PHI) {
            for (size_t p = 0; p < n->input_count; p++)
                if (mem_phi_input(g, n, p) && index[n->inputs[p]] >= i) {
                    has_back_edge = true;
                    break;
                }
        } else if (n->op == XDC_IR_STORE || n->op == XDC_IR_COPY || n->op == XDC_IR_CALL || n->op == XDC_IR_MEMORY_CLOBBER) {
            if (n->input_count && index[n->inputs[0]] != UINT32_MAX && index[n->inputs[0]] >= i &&
                !(n->op == XDC_IR_STORE && mem_store_kills(q, n, &target, bytes)))
                has_back_edge = true;
        }
    }
    bool changed = true;
    uint32_t clock = 0;
    while (changed) {
        changed = false;
        for (size_t k = 0; k < needed_count; k++) {
            const uint32_t i = pending[k];
            const xdc_ir_node *n = g->nodes + c->versions[i];
            if (!mem_reachable(g, n)) continue;
            if (!mem_step(q)) goto done;
            /* A store or call whose incoming state is the one it was last
             * evaluated for gives the same result: every value it asked for
             * is remembered by the query. */
            const bool writer = n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || n->op == XDC_IR_MEMORY_CLOBBER;
            if (writer && frame->cost[i] != MEM_REPEAT && !q->exact && frame->changed[index[n->inputs[0]]] < frame->evaluated[i]) {
                q->debt += frame->cost[i];
                continue;
            }
            const size_t budget = q->remaining, debt = q->debt, once = q->once;
            const uint32_t stack_queries = q->stack_queries;
            const uint32_t evaluated = at[i] == states + i ? 0 : frame->evaluated[i];
            if (evaluated && n->op == XDC_IR_COPY && frame->changed[index[n->inputs[0]]] < evaluated) continue;
            if (evaluated && n->op == XDC_IR_PHI) {
                bool any_changed = false;
                for (size_t p = 0; p < n->input_count; p++)
                    if (mem_phi_input(g, n, p) && frame->changed[index[n->inputs[p]]] >= evaluated) {
                        any_changed = true;
                        break;
                    }
                if (!any_changed) continue;
            }
            frame->evaluated[i] = ++clock;
            if (n->op == XDC_IR_STORE && !q->exact && mem_store_leaves(q, i, n, &target, bytes)) {
                /* No byte of the query is written: one state for both. */
                const uint32_t input = index[n->inputs[0]];
                if (at[input]->reached) {
                    if (!mem_store_value(q, n, &target, bytes)) goto done;
                    frame->cost[i] = stack_queries == q->stack_queries ? (uint32_t)(budget - q->remaining + (q->debt - debt) - (q->once - once)) : MEM_REPEAT;
                } else frame->cost[i] = 0;
                if (evaluated ? frame->changed[input] >= evaluated : at[input]->reached) {
                    frame->changed[i] = ++clock;
                    changed = true;
                }
                at[i] = at[input];
                continue;
            }
            mem_state next;
            switch (n->op) {
                case XDC_IR_MEMORY_ENTRY:
                    mem_empty_state(&next, true, bytes);
                    if (mem_in_binding(q->owner, target, bytes) && q->owner->bindings[target.binding].entry_defined)
                        for (unsigned b = 0; b < bytes; b++) next.bytes[b].defined = 255;
                    /* C object model: storage outside this activation that a valid
                     * access reaches is an existing object with defined contents. */
                    else if (g->external_objects && target.kind != XDC_MEMORY_STACK_RELATIVE)
                        for (unsigned b = 0; b < bytes; b++) next.bytes[b].defined = 255;
                    break;
                case XDC_IR_PHI:
                    mem_empty_state(&next, false, bytes);
                    for (size_t p = 0; p < n->input_count; p++)
                        if (mem_phi_input(g, n, p)) mem_meet(&next, at[index[n->inputs[p]]], bytes);
                    break;
                case XDC_IR_STORE:
                    if (mem_store_kills(q, n, &target, bytes)) mem_empty_state(&next, true, bytes);
                    else mem_copy_state(&next, at[index[n->inputs[0]]], bytes);
                    mem_store(q, &next, n, target, bytes);
                    break;
                case XDC_IR_COPY: mem_copy_state(&next, at[index[n->inputs[0]]], bytes); break;
                case XDC_IR_CALL:
                    if (n->input_count && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY) {
                        mem_copy_state(&next, at[index[n->inputs[0]]], bytes);
                        mem_call(q, &next, n, target, bytes);
                    } else mem_empty_state(&next, false, bytes);
                    break;
                case XDC_IR_MEMORY_CLOBBER: {
                    const xdc_ir_node *call = n->input_count > 1 ? g->nodes + n->inputs[1] : NULL;
                    if (call && call->op != XDC_IR_CALL) call = NULL;
                    mem_copy_state(&next, at[index[n->inputs[0]]], bytes);
                    mem_call(q, &next, call, target, bytes);
                    break;
                }
                default: mem_empty_state(&next, true, bytes); break;
            }
            if (q->owner->error) goto done;
            if (writer) {
                /* What mem_stack_value() answers is not always remembered. */
                const size_t cost = budget - q->remaining + (q->debt - debt) - (q->once - once);
                const bool chained = n->input_count && index[n->inputs[0]] != UINT32_MAX;
                frame->cost[i] = chained && stack_queries == q->stack_queries && cost < MEM_REPEAT ? (uint32_t)cost : MEM_REPEAT;
            }
            if (!mem_state_equal(states + i, &next, bytes)) {
                frame->changed[i] = ++clock;
                mem_copy_state(states + i, &next, bytes);
                changed = true;
            }
        }
        if (!has_back_edge) break;
    }
    out->address = target;
    out->entry_bound = mem_in_binding(q->owner, target, bytes);
    out->stack_escaped = q->owner->stack_escaped;
    out->private_frame = mem_in_frame(q->owner, target, bytes);
    out->facts = xdc_pc_bits(bytes > 8 ? 64 : bytes * 8, 0, 0, 0);
    const mem_state state = *at[index[memory]];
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
            if (mem_saved_entry(q, source)) out->saved_entry_value = source;
        }
        wide_defined = bytes > 8 && every;
    }
    out->initialized = bytes > 8 ? wide_defined : mem_full(out->facts);
    ok = true;
done:
    q->target_external = saved_external;
    c->nesting--;
    q->depth--;
    if (!ok) mem_clear_proof(out);
    return ok;
}
static void mem_cache_free(struct xdc_memory_cache *c)
{
    if (!c) return;
    free(c->arrays.address_active);
    free(c->arrays.scalar_state);
    free(c->arrays.load_active);
    free(c->arrays.scalar);
    free(c->arrays.stack_active);
    free(c->arrays.stack_answer);
    free(c->arrays.stack_cut);
    free(c->arrays.stack_position);
    free(c->arrays.stack_trail);
    free(c->mark);
    free(c->touched);
    free(c->index);
    free(c->versions);
    free(c->entry_value);
    free(c->bound);
    free(c->read_back);
    free(c->fixed);
    free(c->charged);
    for (unsigned i = 0; i < 256; i++) {
        free(c->frames[i].states);
        free(c->frames[i].needed);
        free(c->frames[i].pending);
        free(c->frames[i].changed);
        free(c->frames[i].evaluated);
        free(c->frames[i].cost);
        free((void *)c->frames[i].at);
    }
    if (c->loads)
        for (size_t i = 0; i < c->count; i++) free(c->loads[i]);
    free(c->loads);
    free(c->located);
    free(c->locations);
    free(c->stack);
    free(c);
}
/* Under the C object model no address of this frame exists on entry.
 * If one is ever loaded, its first store must have derived it without
 * loading it first. Walk the union of the stored value expressions once,
 * stopping at loads. The address *of* a spill is not its stored value.
 * Calls, volatile accesses and clobbers retain the full per-load proof. */
static bool mem_no_stack_stored(mem_query *q)
{
    const xdc_ir_graph *g = q->owner->graph;
    struct xdc_memory_cache *c = q->owner->cache;
    if (!g->external_objects || g->window16) return false;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op == XDC_IR_CALL || n->op == XDC_IR_MEMORY_CLOBBER || (n->effects & XDC_IR_EFFECT_VOLATILE)) return false;
        if (n->op == XDC_IR_STORE) mem_touch(q, n->inputs[2]);
    }
    for (uint32_t i = 0; i < c->touched_count; i++) {
        const xdc_ir_node *n = g->nodes + c->touched[i];
        if (n->op == XDC_IR_STACK_ADDRESS) return false;
        if (n->replacement != XDC_IR_NONE) mem_touch(q, n->replacement);
        if (n->op == XDC_IR_LOAD) continue;
        for (size_t k = 0; k < n->input_count; k++)
            if (g->nodes[n->inputs[k]].type.kind != XDC_IR_MEMORY) mem_touch(q, n->inputs[k]);
    }
    return true;
}
static bool mem_cache_init(xdc_memory *m)
{
    const xdc_ir_graph *g = m->graph;
    const size_t count = g->node_count;
    struct xdc_memory_cache *c = (struct xdc_memory_cache *)calloc(1, sizeof(*c));
    if (!c) return mem_error(m, "memory proof allocation failed");
    m->cache = c;
    c->count = count;
    c->limit = m->work_limit;
    mem_query *q = &c->arrays;
    q->owner = m;
    q->address_active = (unsigned char *)calloc(count, 1);
    q->scalar_state = (unsigned char *)calloc(count, 1);
    q->load_active = (unsigned char *)calloc(count, 1);
    q->scalar = (xdc_pc_bitvector *)malloc(count * sizeof(*q->scalar)); /* Read where scalar_state says so. */
    q->stack_active = (unsigned char *)calloc(count, 1);
    q->stack_answer = (unsigned char *)calloc(count, 1);
    q->stack_cut = (uint32_t *)malloc(count * sizeof(uint32_t)); /* Read where stack_answer says so. */
    q->stack_position = (uint32_t *)malloc(count * sizeof(uint32_t)); /* And here stack_active. */
    q->stack_trail = (uint32_t *)malloc(count * sizeof(uint32_t));
    c->mark = (unsigned char *)calloc(count, 1);
    c->touched = (uint32_t *)malloc(count * sizeof(uint32_t));
    c->index = (uint32_t *)malloc(count * sizeof(uint32_t));
    c->entry_value = (unsigned char *)calloc(count, 1);
    c->bound = (unsigned char *)calloc(count, 1);
    c->fixed = (mem_fixed *)calloc(count, sizeof(*c->fixed));
    c->charged = (unsigned char *)calloc(count, 1);
    c->loads = (xdc_memory_proof **)calloc(count, sizeof(*c->loads));
    c->located = (unsigned char *)calloc(count, 1);
    c->locations = (xdc_memory_address *)malloc(count * sizeof(*c->locations));
    c->stack = (unsigned char *)calloc(count, 1);
    if (!q->address_active || !q->scalar_state || !q->load_active || !q->scalar || !q->stack_active || !q->stack_answer || !q->stack_cut || !q->stack_position ||
        !q->stack_trail || !c->mark || !c->touched || !c->index || !c->entry_value || !c->bound || !c->fixed || !c->charged || !c->loads || !c->located || !c->locations || !c->stack)
        return mem_error(m, "memory proof allocation failed");
    for (size_t i = 0; i < count; i++) c->index[i] = g->nodes[i].type.kind == XDC_IR_MEMORY ? c->version_count++ : UINT32_MAX;
    c->versions = (uint32_t *)malloc((c->version_count + (size_t)1) * sizeof(uint32_t));
    c->read_back = (unsigned char *)calloc(c->version_count + (size_t)1, 1);
    if (!c->versions || !c->read_back) return mem_error(m, "memory proof allocation failed");
    for (size_t i = 0; i < count; i++)
        if (c->index[i] != UINT32_MAX) {
            c->versions[c->index[i]] = (uint32_t)i;
            for (size_t p = 0; p < g->nodes[i].input_count; p++) {
                const uint32_t input = c->index[g->nodes[i].inputs[p]];
                if (input != UINT32_MAX && input >= c->index[i]) c->read_back[input] = 1;
            }
        }
    for (size_t i = 0; i < g->variable_count; i++) {
        const xdc_ir_id value = g->variable_bits[i] ? xdc_ir_resolve(g, g->initial[i]) : XDC_IR_NONE;
        if (value != XDC_IR_NONE) c->entry_value[value] = 1;
    }
    for (size_t i = 0; i < m->binding_count; i++) {
        const xdc_ir_id base = xdc_ir_resolve(g, m->bindings[i].base);
        if (base < count) c->bound[base] = 1;
    }
    return true;
}
static void mem_query_begin(mem_query *q, xdc_memory *m)
{
    *q = m->cache->arrays;
    q->owner = m;
    q->remaining = m->work_limit;
    q->cut = MEM_NO_CUT;
}
static void mem_query_end(const mem_query *q)
{
    struct xdc_memory_cache *c = q->owner->cache;
    for (uint32_t i = 0; i < c->touched_count; i++) {
        const uint32_t id = c->touched[i];
        c->mark[id] = c->charged[id] = q->scalar_state[id] = q->stack_answer[id] = 0;
    }
    c->touched_count = 0;
}
/* The answers kept, which hold for one work limit. */
static struct xdc_memory_cache *mem_answers(xdc_memory *m)
{
    struct xdc_memory_cache *c = m->cache;
    if (c->limit != m->work_limit) {
        for (size_t i = 0; i < c->count; i++) {
            free(c->loads[i]);
            c->loads[i] = NULL;
        }
        memset(c->located, 0, c->count);
        memset(c->stack, 0, c->count);
        c->limit = m->work_limit;
    }
    return c;
}
/* True when the query has to be made again, now with every step. */
static bool mem_query_again(const mem_query *q, bool *exact)
{
    if (q->exact || q->debt <= q->remaining) return false;
    q->owner->error = NULL;
    *exact = true;
    return true;
}
/* Common SSA identity is stronger than the escape question requires. At a
 * memory join, distinct scalar stores can all be independent of the frame.
 * Walk each still-demanded byte backwards to every reaching writer. An active
 * memory edge only closes a cycle; no false result is cached across roots.
 * The caller separately requires complete initialized private storage, so an
 * uninitialized cycle cannot manufacture a value. Unknown aliasing, entry
 * memory and observable/unknown call writes remain conservative barriers. */
static bool mem_stack_value(mem_query *, xdc_ir_id);
/* A store that writes none of the bytes asked about. */
static bool mem_store_passes(mem_query *q, const xdc_ir_node *n, xdc_memory_address target, unsigned needed)
{
    const xdc_ir_graph *g = q->owner->graph;
    const unsigned bits = g->nodes[n->inputs[2]].type.bits;
    unsigned extent = 8;
    if (!bits || bits > 64 || bits % 8 || (n->effects & ~XDC_IR_EFFECT_WRITE)) return false;
    while (extent && !(needed & (1u << (extent - 1)))) extent--;
    return mem_disjoint_contract(q->owner, target, extent, mem_address(q, n->inputs[1]), bits / 8);
}
static bool mem_stack_contents(mem_query *q, xdc_ir_id memory, xdc_memory_address target, unsigned needed, unsigned char *active)
{
    const xdc_ir_graph *g = q->owner->graph;
    if (!needed) return false;
    /* A row of stores elsewhere is no nesting. (A cycle has a phi, which is marked below.) */
    while (memory < g->node_count && g->nodes[memory].op == XDC_IR_STORE && !active[q->owner->cache->index[memory]] && mem_store_passes(q, g->nodes + memory, target, needed)) {
        if (!mem_step(q)) return true;
        memory = g->nodes[memory].inputs[0];
    }
    if (memory >= g->node_count || g->nodes[memory].type.kind != XDC_IR_MEMORY || !mem_enter(q)) return true;
    unsigned char *const mark = active + q->owner->cache->index[memory];
    const unsigned prior_active = *mark;
    needed &= ~prior_active;
    if (!needed) {
        q->depth--;
        return false;
    }
    *mark = (unsigned char)(prior_active | needed);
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
    *mark = (unsigned char)prior_active;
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
    q->stack_queries++;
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
        if (!tainted && !result) {
            mem_touch(q, id);
            q->stack_answer[id] = MEM_STACK_NO;
        }
    } else {
        mem_touch(q, id);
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
    if (g->window16 && pointer_bits) pointer_bits = 8;
    const bool narrow = g->external_objects && pointer_bits && n->type.kind == XDC_IR_INTEGER && n->type.bits < pointer_bits;
    /* Whole bytes copied one by one may still be put together again. */
    if (narrow && (n->type.bits < 8 || (n->op != XDC_IR_LOAD && n->op != XDC_IR_PHI && n->op != XDC_IR_TRUNC && n->op != XDC_IR_SELECT))) result = false;
    /* A floating value is never an address (its bits reach memory only as data). */
    else if (n->type.kind == XDC_IR_FLOAT) result = false;
    else if (n->op == XDC_IR_STACK_ADDRESS) result = true;
    else if (n->op == XDC_IR_LOAD && q->owner->cache->no_stack_stored) result = false;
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
                unsigned char *active = calloc(q->owner->cache->version_count + (size_t)1, 1);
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
                    unsigned char *active = calloc(q->owner->cache->version_count + (size_t)1, 1);
                    if (!active) {
                        mem_error(q->owner, "memory escape proof allocation failed");
                        result = true;
                    } else {
                        result = mem_stack_contents(q, n->inputs[0], p.address, p.written_bytes, active);
                        free(active);
                    }
                }
            } else result = !narrow && mem_address(q, n->inputs[1]).kind == XDC_MEMORY_STACK_RELATIVE;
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
    m->work_limit = (limit ? limit : g->node_count > 131072 ? 16777216 : g->node_count * 128 + 1000000) * (g->placed_by_bytes ? 4u : 1u);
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
    if (!mem_cache_init(m)) {
        mem_cache_free(m->cache);
        m->cache = NULL;
        return false;
    }
    mem_query q;
    mem_query_begin(&q, m);
    m->cache->no_stack_stored = mem_no_stack_stored(&q);
    mem_query_end(&q);
    q.exact = true; /* One budget for all that follows. */
    bool escaped = m->stack_escaped, exposed = m->frame_exposed;
    uint64_t objects = m->exposed_objects;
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
                        const xdc_ir_id named = xdc_ir_window_address(g, n->inputs[p]);
                        size_t object = mem_object_base(&q, named);
                        xdc_memory_address argument = mem_address(&q, named);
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
    /* Whoever reaches an object follows the addresses kept in it. */
    for (bool more = true; more && !m->error && !m->stack_escaped;) {
        escaped = m->stack_escaped, exposed = m->frame_exposed, objects = m->exposed_objects;
        if (!exposed && !objects) break;
        mem_stack_forget(&q);
        for (size_t i = 0; i < g->node_count && !m->error; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->op != XDC_IR_STORE || !mem_reachable(g, n)) continue;
            if (!mem_step(&q)) break;
            const unsigned bits = g->nodes[n->inputs[2]].type.bits;
            if (!mem_exposed(m, mem_address(&q, n->inputs[1]), bits / 8) || !mem_stack_value(&q, n->inputs[2])) continue;
            const size_t object = mem_object_base(&q, n->inputs[2]);
            const xdc_memory_address kept = mem_address(&q, n->inputs[2]);
            if (object < 64) m->exposed_objects |= UINT64_C(1) << object;
            else if (g->external_objects && kept.kind == XDC_MEMORY_STACK_RELATIVE && mem_in_frame(m, kept, 1)) m->frame_exposed = true;
            else m->stack_escaped = true;
        }
        more = m->stack_escaped != escaped || m->frame_exposed != exposed || m->exposed_objects != objects;
    }
    for (size_t i = 0; i < g->block_count && !m->error; i++) {
        const xdc_ir_block *b = g->blocks + i;
        /* Under the C object model the frame is dead once it returns: a
         * returned address cannot reach this activation's storage. */
        if (b->reachable && b->terminator == XDC_IR_RETURN && b->result != XDC_IR_NONE && !g->external_objects && mem_stack_value(&q, b->result))
            m->stack_escaped = true;
    }
    mem_query_end(&q);
    if (m->error) {
        mem_cache_free(m->cache);
        m->cache = NULL;
    }
    return !m->error;
}
bool xdc_memory_init(xdc_memory *m, const xdc_ir_graph *g, const xdc_memory_binding *bindings, size_t count, size_t limit)
{
    return xdc_memory_init_with_frames(m, g, bindings, count, NULL, 0, limit);
}
void xdc_memory_free(xdc_memory *m)
{
    if (!m) return;
    mem_cache_free(m->cache);
    memset(m, 0, sizeof(*m));
}
bool xdc_memory_may_be_stack(xdc_memory *m, xdc_ir_id value, bool *result)
{
    if (result) *result = true;
    if (!m || !result || m->error || !m->graph || value >= m->graph->node_count) return false;
    unsigned char *known = mem_answers(m)->stack + value;
    if (!*known) {
        mem_query q;
        bool found, exact = false;
        do {
            mem_query_begin(&q, m);
            q.exact = exact;
            found = mem_stack_value(&q, value);
            mem_query_end(&q);
        } while (mem_query_again(&q, &exact));
        if (m->error) return false;
        *known = found ? 2 : 1;
    }
    *result = *known == 2;
    return true;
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
    mem_linear l;
    bool ok, exact = false;
    do {
        mem_query_begin(&q, m);
        q.exact = exact;
        memset(&l, 0, sizeof(l));
        ok = mem_linear_collect(&q, value, 1, &l, 0) && l.stack == 1;
        mem_query_end(&q);
    } while (mem_query_again(&q, &exact));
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
static bool mem_foreign(mem_query *q, xdc_ir_id id, xdc_ir_id *seen, unsigned *count)
{
    enum { MOST = 32 };
    const xdc_ir_graph *g = q->owner->graph;
    if (id >= g->node_count) return false;
    id = xdc_ir_resolve(g, id);
    for (unsigned i = 0; i < *count; i++)
        if (seen[i] == id) return true;
    if (*count == MOST) return false;
    seen[(*count)++] = id;
    const xdc_ir_node *n = g->nodes + id;
    if (!mem_stack_value(q, id)) return true;
    switch (n->op) {
        case XDC_IR_CALL: return true;
        case XDC_IR_LOAD: {
            /* What this function put there itself is looked at instead. */
            xdc_memory_proof p;
            if ((n->effects & XDC_IR_EFFECT_VOLATILE) || !n->type.bits || n->type.bits % 8) return false;
            const bool proven = mem_range(q, n->inputs[0], n->inputs[1], n->type.bits / 8, &p);
            if (proven && p.forwarded_value != XDC_IR_NONE && p.forwarded_value != id) return !p.forwarded_bit_offset && mem_foreign(q, p.forwarded_value, seen, count);
            /* Others have been able to fill the slot. */
            return (proven && !p.private_frame) || q->owner->stack_escaped || mem_exposed(q->owner, mem_address(q, n->inputs[1]), n->type.bits / 8);
        }
        case XDC_IR_TRUNC:
        case XDC_IR_COPY: return mem_foreign(q, n->inputs[0], seen, count);
        case XDC_IR_ADD:
            for (unsigned side = 0; side < 2; side++)
                if (!mem_stack_value(q, n->inputs[side ^ 1])) {
                    /* A narrow index written through an out-parameter is
                     * extended before adding it to a non-frame base. Trace
                     * the index itself, including any saved frame value. */
                    xdc_ir_id term = xdc_ir_resolve(g, n->inputs[side]);
                    const xdc_ir_node *index = g->nodes + term;
                    if (index->op == XDC_IR_ZEXT || index->op == XDC_IR_SEXT) term = index->inputs[0];
                    return mem_foreign(q, term, seen, count);
                }
            return false;
        case XDC_IR_SUB: return !mem_stack_value(q, n->inputs[1]) && mem_foreign(q, n->inputs[0], seen, count);
        case XDC_IR_PHI:
            for (size_t i = 0; i < n->input_count; i++)
                if (!mem_foreign(q, n->inputs[i], seen, count)) return false;
            return true;
        default: return false;
    }
}
bool xdc_memory_foreign_pointer(xdc_memory *m, xdc_ir_id value)
{
    if (!m || m->error || !m->graph || value >= m->graph->node_count || !m->graph->external_objects) return false;
    mem_query q;
    bool ok, exact = false;
    do {
        xdc_ir_id seen[32];
        unsigned count = 0;
        mem_query_begin(&q, m);
        q.exact = exact;
        ok = mem_foreign(&q, value, seen, &count);
        mem_query_end(&q);
    } while (mem_query_again(&q, &exact));
    return ok && !m->error;
}
bool xdc_memory_frame_anchor(xdc_memory *m, xdc_ir_id value, xdc_memory_address *anchor)
{
    if (anchor) *anchor = mem_unknown(0);
    if (!m || !anchor || m->error || !m->graph || value >= m->graph->node_count || !m->graph->external_objects) return false;
    mem_query q;
    bool ok, exact = false;
    do {
        mem_query_begin(&q, m);
        q.exact = exact;
        *anchor = mem_unknown(0);
        ok = mem_anchor(&q, value, anchor, 0) && mem_in_frame(m, *anchor, 1);
        mem_query_end(&q);
    } while (mem_query_again(&q, &exact));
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
    const bool known = value < m->graph->node_count && mem_answers(m)->located[value];
    if (known) *out = m->cache->locations[value];
    else {
        mem_query q;
        bool exact = false;
        do {
            mem_query_begin(&q, m);
            q.exact = exact;
            *out = mem_address(&q, value);
            mem_query_end(&q);
        } while (mem_query_again(&q, &exact));
        if (out->kind == XDC_MEMORY_UNKNOWN) *out = mem_unknown(out->bits);
        if (m->error) {
            *out = mem_unknown(0);
            return false;
        }
        m->cache->located[value] = 1;
        m->cache->locations[value] = *out;
    }
    return true;
}
bool xdc_memory_range(xdc_memory *m, xdc_ir_id memory, xdc_ir_id address, unsigned bytes, xdc_memory_proof *out)
{
    if (out) mem_clear_proof(out);
    if (!m || !out || m->error || !m->graph) return false;
    mem_query q;
    bool ok, exact = false;
    do {
        mem_query_begin(&q, m);
        q.exact = exact;
        ok = mem_range(&q, memory, address, bytes, out);
        mem_query_end(&q);
    } while (mem_query_again(&q, &exact));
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
    xdc_memory_proof **known = mem_answers(m)->loads + load;
    if (*known) {
        *out = **known;
        return true;
    }
    mem_query q;
    bool ok, exact = false;
    do {
        mem_query_begin(&q, m);
        q.exact = exact;
        q.load_active[load] = 1;
        ok = mem_range(&q, n->inputs[0], n->inputs[1], n->type.bits / 8, out);
        q.load_active[load] = 0;
        mem_query_end(&q);
    } while (mem_query_again(&q, &exact));
    if (ok && (n->effects & XDC_IR_EFFECT_VOLATILE)) {
        out->facts.known = out->facts.value = 0;
        out->forwarded_value = out->saved_entry_value = XDC_IR_NONE;
        out->forwarded_bit_offset = 0;
        for (unsigned i = 0; i < 16; i++) out->bytes[i] = (xdc_memory_byte_source){XDC_IR_NONE, 0};
    }
    if (!ok || m->error) return false;
    *known = (xdc_memory_proof *)malloc(sizeof(**known)); /* Without room it is proved again. */
    if (*known) **known = *out;
    return true;
}
bool xdc_memory_value_facts(xdc_memory *m, xdc_ir_id value, xdc_pc_bitvector *out)
{
    if (out) memset(out, 0, sizeof(*out));
    if (!m || !out || m->error || !m->graph) return false;
    mem_query q;
    bool exact = false;
    do {
        mem_query_begin(&q, m);
        q.exact = exact;
        *out = mem_scalar(&q, value);
        mem_query_end(&q);
    } while (mem_query_again(&q, &exact));
    if (m->error) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    return true;
}
