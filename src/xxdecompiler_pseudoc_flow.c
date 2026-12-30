/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_flow.h"
#include "xxdecompiler_pseudoc_loops.h"
#include <stdlib.h>
#include <string.h>

#define FLOW_UNKNOWN (UINT32_MAX - 1)
#define FLOW_DEPTH 512
typedef struct flow_assignment {
    xdc_ir_id value;
    uint64_t constant;
} flow_assignment;
typedef struct flow_edge {
    uint32_t from, to;
    flow_assignment assignments[6];
    unsigned count;
    uint64_t *dominates;
} flow_edge;
typedef struct flow_assigned {
    uint32_t edge;
    uint64_t constant;
} flow_assigned;
typedef struct flow_answer {
    uint32_t block, from, to; /* block NONE: free. */
    xdc_ir_id id;
    xdc_pc_bitvector facts;
} flow_answer;
typedef struct flow_state {
    flow_edge *edges;
    size_t edge_count, words;
    uint32_t *joins;
    /* Natural loops, for the loop membership the cyclic join test needs. An
     * irreducible CFG, or any failure here, leaves `loops_ready` false and that
     * test is then not run at all: without loop membership the relaxation is
     * not justified, and the bounded acyclic answer stands. */
    xdc_loops loops;
    bool loops_ready;
    /* The assignments of each value, in the order of the edges: those of value
     * v are assigned[first[v]] to assigned[first[v + 1]]. */
    uint32_t *first;
    flow_assigned *assigned;
    /* Storage of one value query; `visited` is zero between queries. */
    xdc_pc_bitvector *facts;
    unsigned char *visited;
    uint32_t *touched, touched_count;
    /* Answers already given: the graph does not change while this lives. */
    flow_answer *answers;
    size_t answer_count, answer_room; /* A power of two, or 0. */
} flow_state;
typedef struct flow_query {
    xdc_flow *flow;
    size_t budget;
    uint32_t block, from, to;
    bool feasible;
} flow_query;
static bool flow_error(xdc_flow *f, const char *error)
{
    if (!f->error) f->error = error;
    return false;
}
static bool charge(flow_query *q, size_t amount)
{
    if (amount > q->budget) return flow_error(q->flow, "flow query work limit exceeded");
    q->budget -= amount;
    return true;
}
static bool full(xdc_pc_bitvector v)
{
    return v.width && v.defined == xdc_pc_width_mask(v.width);
}
static bool constant(xdc_pc_bitvector v)
{
    return xdc_pc_bits_constant(v);
}
static bool scalar(const xdc_ir_node *n)
{
    return n->type.bits && (n->type.kind == XDC_IR_INTEGER || n->type.kind == XDC_IR_POINTER);
}
/* A branch equality can refine the compared value only if the branch consumes
 * a fully defined scalar. This cannot legitimize an undefined register read. */
static bool equality(const xdc_ir_graph *g, xdc_ir_id id, bool truth, flow_assignment *out, unsigned depth)
{
    if (depth > 32 || (id = xdc_ir_resolve(g, id)) == XDC_IR_NONE) return false;
    const xdc_ir_node *n = g->nodes + id;
    if (!full(n->facts)) return false;
    if ((n->op == XDC_IR_XOR || n->op == XDC_IR_EQ || n->op == XDC_IR_NE) && n->input_count == 2) {
        xdc_ir_id left = xdc_ir_resolve(g, n->inputs[0]), right = xdc_ir_resolve(g, n->inputs[1]);
        if (left == XDC_IR_NONE || right == XDC_IR_NONE) return false;
        const xdc_ir_node *x = g->nodes + left, *y = g->nodes + right;
        if (constant(x->facts)) {
            const xdc_ir_node *temp = x;
            x = y;
            y = temp;
            xdc_ir_id t = left;
            left = right;
            right = t;
        }
        if (!constant(y->facts) || !scalar(x) || !full(x->facts)) return false;
        bool equal = truth;
        if (n->op == XDC_IR_XOR) {
            if (x->type.bits != 1 || y->type.bits != 1) return false;
            return equality(g, left, truth != (y->facts.value != 0), out, depth + 1);
        }
        if (n->op == XDC_IR_NE) equal = !equal;
        if (x->type.bits == 1) {
            bool required = equal ? (y->facts.value != 0) : (y->facts.value == 0);
            if (equality(g, left, required, out, depth + 1)) return true;
            out->value = left;
            out->constant = required;
            return true;
        }
        if (!equal) return false;
        out->value = left;
        out->constant = y->facts.value;
        return true;
    }
    return false;
}
/* An equality on an invertible modular function of one value also fixes that
 * value: x+k, x-k, k-x and x^k at one width, and exact zero/sign extensions
 * whose constant lies in the extension's range. */
static bool invert_equality(const xdc_ir_graph *g, const flow_assignment *in, flow_assignment *out)
{
    const xdc_ir_node *n = g->nodes + in->value;
    if (n->input_count == 1 && (n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT)) {
        xdc_ir_id inner = xdc_ir_resolve(g, n->inputs[0]);
        if (inner == XDC_IR_NONE || !scalar(g->nodes + inner) || !full(g->nodes[inner].facts)) return false;
        unsigned bits = g->nodes[inner].type.bits;
        if (!bits || bits >= n->type.bits) return false;
        uint64_t low = in->constant & xdc_pc_width_mask(bits), wide = low;
        if (n->op == XDC_IR_SEXT && (low >> (bits - 1))) wide |= xdc_pc_width_mask(n->type.bits) & ~xdc_pc_width_mask(bits);
        if (wide != in->constant) return false;
        out->value = inner;
        out->constant = low;
        return true;
    }
    if (n->input_count == 1 && n->op == XDC_IR_EXTRACT) {
        /* A slice exactly covering an inserted field is that field. */
        xdc_ir_id whole = xdc_ir_resolve(g, n->inputs[0]);
        if (whole == XDC_IR_NONE) return false;
        const xdc_ir_node *w = g->nodes + whole;
        if (w->op != XDC_IR_INSERT || w->input_count != 2 || w->immediate != n->immediate) return false;
        xdc_ir_id field = xdc_ir_resolve(g, w->inputs[1]);
        if (field == XDC_IR_NONE || !scalar(g->nodes + field) || !full(g->nodes[field].facts) || g->nodes[field].type.bits != n->type.bits) return false;
        out->value = field;
        out->constant = in->constant;
        return true;
    }
    if (n->input_count != 2 || (n->op != XDC_IR_ADD && n->op != XDC_IR_SUB && n->op != XDC_IR_XOR)) return false;
    xdc_ir_id left = xdc_ir_resolve(g, n->inputs[0]), right = xdc_ir_resolve(g, n->inputs[1]);
    if (left == XDC_IR_NONE || right == XDC_IR_NONE) return false;
    bool left_constant = constant(g->nodes[left].facts), right_constant = constant(g->nodes[right].facts);
    if (left_constant == right_constant) return false;
    xdc_ir_id value = left_constant ? right : left;
    uint64_t k = g->nodes[left_constant ? left : right].facts.value;
    const xdc_ir_node *x = g->nodes + value;
    if (!scalar(x) || !full(x->facts) || x->type.bits != n->type.bits) return false;
    uint64_t c = in->constant, mask = xdc_pc_width_mask(n->type.bits), r;
    if (n->op == XDC_IR_XOR) r = c ^ k;
    else if (n->op == XDC_IR_ADD) r = c - k;
    else r = left_constant ? k - c : c + k;
    out->value = value;
    out->constant = r & mask;
    return true;
}
bool xdc_flow_init(xdc_flow *f, const xdc_ir_graph *g, size_t limit)
{
    if (!f) return false;
    memset(f, 0, sizeof(*f));
    f->graph = g;
    f->work_limit = limit ? limit : 1048576;
    if (!g || !g->finalized || g->error || !g->block_count || g->block_count > 65536 || g->node_count > UINT32_MAX)
        return flow_error(f, "flow requires a valid analyzed graph");
    for (size_t i = 0; i < g->node_count; i++)
        if ((g->nodes[i].block == XDC_IR_NONE || g->blocks[g->nodes[i].block].reachable) && !g->nodes[i].facts_reached)
            return flow_error(f, "flow requires completed SSA analysis");
    flow_state *s = calloc(1, sizeof(*s));
    if (!s) return flow_error(f, "cannot allocate flow state");
    f->state = s;
    s->words = (g->block_count + 63) / 64;
    s->edges = calloc(g->block_count * 2, sizeof(*s->edges));
    s->joins = malloc(g->block_count * sizeof(*s->joins));
    if (!s->edges || !s->joins) return flow_error(f, "cannot allocate flow tables");
    for (size_t b = 0; b < g->block_count; b++) {
        s->joins[b] = FLOW_UNKNOWN;
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_BRANCH || block->successor_count != 2) continue;
        xdc_ir_id condition = xdc_ir_resolve(g, block->condition);
        if (condition == XDC_IR_NONE || !full(g->nodes[condition].facts)) continue;
        for (unsigned orientation = 0; orientation < 2; orientation++) {
            flow_edge *e = s->edges + s->edge_count++;
            e->from = (uint32_t)b;
            e->to = block->successors[orientation];
            e->assignments[e->count++] = (flow_assignment){condition, orientation == 0};
            flow_assignment a;
            if (equality(g, condition, orientation == 0, &a, 0) && a.value != condition) {
                e->assignments[e->count++] = a;
                flow_assignment inner;
                while (e->count < 6 && invert_equality(g, &e->assignments[e->count - 1], &inner) && inner.value != condition) e->assignments[e->count++] = inner;
            }
        }
    }
    s->first = calloc(g->node_count + 1, sizeof(*s->first));
    s->facts = malloc(g->node_count * sizeof(*s->facts));
    s->visited = calloc(g->node_count, 1);
    s->touched = malloc(g->node_count * sizeof(*s->touched));
    s->assigned = malloc((s->edge_count * 6 + 1) * sizeof(*s->assigned));
    if (!s->first || !s->facts || !s->visited || !s->touched || !s->assigned) return flow_error(f, "cannot allocate flow tables");
    for (size_t i = 0; i < s->edge_count; i++)
        for (unsigned j = 0; j < s->edges[i].count; j++) s->first[s->edges[i].assignments[j].value]++;
    for (size_t i = 0, at = 0; i <= g->node_count; i++) {
        at += s->first[i];
        s->first[i] = (uint32_t)at;
    }
    for (size_t i = s->edge_count; i--;) /* Backwards: first[v] moves from the end of v's to their start. */
        for (unsigned j = s->edges[i].count; j--;) {
            const flow_assignment *a = s->edges[i].assignments + j;
            s->assigned[--s->first[a->value]] = (flow_assigned){(uint32_t)i, a->constant};
        }
    s->loops_ready = xdc_loops_init(&s->loops, g, 0) && s->loops.reducible && !s->loops.error && s->loops.graph == g;
    return true;
}
void xdc_flow_free(xdc_flow *f)
{
    if (!f) return;
    flow_state *s = f->state;
    if (s) {
        for (size_t i = 0; i < s->edge_count; i++) free(s->edges[i].dominates);
        free(s->edges);
        free(s->joins);
        free(s->first);
        free(s->assigned);
        free(s->facts);
        free(s->visited);
        free(s->touched);
        free(s->answers);
        xdc_loops_free(&s->loops);
        free(s);
    }
    memset(f, 0, sizeof(*f));
}
/* Removing an edge gives a direct edge-dominance proof. A successor's ordinary
 * block dominance is insufficient when the other branch can rejoin it. */
static bool edge_dominance(flow_query *q, flow_edge *e)
{
    if (e->dominates) return true;
    const xdc_ir_graph *g = q->flow->graph;
    flow_state *s = q->flow->state;
    unsigned char *seen = calloc(g->block_count, 1);
    uint32_t *queue = malloc(g->block_count * sizeof(*queue));
    uint64_t *bits = calloc(s->words, sizeof(*bits));
    if (!seen || !queue || !bits) {
        free(seen);
        free(queue);
        free(bits);
        return flow_error(q->flow, "cannot allocate flow reachability");
    }
    bool ok = true;
    size_t head = 0, tail = 1;
    seen[0] = 1;
    queue[0] = 0;
    while (head < tail && ok) {
        uint32_t id = queue[head++];
        const xdc_ir_block *b = g->blocks + id;
        ok = charge(q, 1 + b->successor_count);
        for (unsigned i = 0; ok && i < b->successor_count; i++) {
            uint32_t next = b->successors[i];
            if (id == e->from && next == e->to) continue;
            if (!seen[next]) {
                seen[next] = 1;
                queue[tail++] = next;
            }
        }
    }
    if (ok)
        for (size_t i = 0; i < g->block_count; i++)
            if (g->blocks[i].reachable && !seen[i]) bits[i / 64] |= UINT64_C(1) << (i % 64);
    free(seen);
    free(queue);
    if (ok) e->dominates = bits;
    else free(bits);
    return ok;
}
static bool active(flow_query *q, flow_edge *e)
{
    if (e->from == q->from && e->to == q->to) return true;
    if (!xdc_ir_dominates(q->flow->graph, e->from, q->block)) return false;
    if (!edge_dominance(q, e)) return false;
    return !!(e->dominates[q->block / 64] & (UINT64_C(1) << (q->block % 64)));
}
static xdc_pc_bitvector merge(xdc_pc_bitvector base, xdc_pc_bitvector extra)
{
    if (base.width != extra.width || ((base.value ^ extra.value) & base.known & extra.known)) return base;
    return xdc_pc_bits(base.width, base.defined | extra.defined, base.known | extra.known, base.value | extra.value);
}
static xdc_pc_bitvector fold(const xdc_ir_node *n, const xdc_pc_bitvector *a)
{
    unsigned w = n->type.bits;
    uint64_t mask = xdc_pc_width_mask(w);
    xdc_pc_bitvector x = a[0], y = a[1];
    switch (n->op) {
        case XDC_IR_COPY:
        case XDC_IR_BITCAST:
        case XDC_IR_TRUNC: return xdc_pc_bits(w, x.defined, x.known, x.value);
        case XDC_IR_ZEXT: {
            uint64_t high = mask & ~xdc_pc_width_mask(x.width);
            return xdc_pc_bits(w, x.defined | high, x.known | high, x.value);
        }
        case XDC_IR_SEXT: {
            uint64_t sign = UINT64_C(1) << (x.width - 1), high = mask & ~xdc_pc_width_mask(x.width);
            return xdc_pc_bits(w, x.defined | ((x.defined & sign) ? high : 0), x.known | ((x.known & sign) ? high : 0), x.value | ((x.value & sign) ? high : 0));
        }
        case XDC_IR_RBIT:
        case XDC_IR_CLZ: return xdc_pc_bits(w, x.defined == mask ? mask : 0, 0, 0);
        case XDC_IR_EXTRACT: return xdc_pc_bits(w, x.defined >> n->immediate, x.known >> n->immediate, x.value >> n->immediate);
        case XDC_IR_INSERT: {
            uint64_t field = xdc_pc_width_mask(y.width) << n->immediate;
            return xdc_pc_bits(w, (x.defined & ~field) | (y.defined << n->immediate), (x.known & ~field) | (y.known << n->immediate),
                               (x.value & ~field) | (y.value << n->immediate));
        }
        case XDC_IR_AND:
        case XDC_IR_OR:
        case XDC_IR_XOR: return xdc_pc_bits_logic(x, y, n->op == XDC_IR_AND ? '&' : n->op == XDC_IR_OR ? '|' : '^');
        case XDC_IR_FP_F_TO_I: return xdc_pc_bits(w, y.defined == xdc_pc_width_mask(y.width) ? mask : 0, 0, 0);
        case XDC_IR_FP_DIV: return xdc_pc_bits_x86_fp_div(a[1], a[2]);
        case XDC_IR_SDIV: return n->immediate ? xdc_pc_bits_checked_div(x, y, true) : xdc_pc_bits_sdiv(x, y);
        case XDC_IR_UDIV: return xdc_pc_bits_checked_div(x, y, false);
        case XDC_IR_UMULH:
        case XDC_IR_UREM128: return xdc_pc_bits_wide_unsigned(a, (unsigned)n->input_count);
        case XDC_IR_BYTE_JOIN: return xdc_pc_bits_byte_join(w, a, (unsigned)n->input_count, n->immediate);
        case XDC_IR_SELECT:
            if (constant(x)) return x.value ? a[1] : a[2];
            return n->facts;
        default: break;
    }
    if (constant(x) && constant(y)) {
        uint64_t v;
        switch (n->op) {
            case XDC_IR_ADD: v = x.value + y.value; break;
            case XDC_IR_SUB: v = x.value - y.value; break;
            case XDC_IR_MUL: v = x.value * y.value; break;
            case XDC_IR_SHL:
                if (y.value >= w) return n->facts;
                v = x.value << y.value;
                break;
            case XDC_IR_LSHR:
                if (y.value >= w) return n->facts;
                v = x.value >> y.value;
                break;
            case XDC_IR_ASHR:
                if (y.value >= w) return n->facts;
                v = x.value >> y.value;
                if (y.value && (x.value & (UINT64_C(1) << (w - 1)))) v |= mask & ~xdc_pc_width_mask(w - (unsigned)y.value);
                break;
            case XDC_IR_EQ: v = x.value == y.value; break;
            case XDC_IR_NE: v = x.value != y.value; break;
            case XDC_IR_ULT: v = x.value < y.value; break;
            case XDC_IR_ULE: v = x.value <= y.value; break;
            case XDC_IR_SLT: v = (x.value ^ (UINT64_C(1) << (x.width - 1))) < (y.value ^ (UINT64_C(1) << (y.width - 1))); break;
            case XDC_IR_SLE: v = (x.value ^ (UINT64_C(1) << (x.width - 1))) <= (y.value ^ (UINT64_C(1) << (y.width - 1))); break;
            default: return n->facts;
        }
        return xdc_pc_bits(w, mask, mask, v);
    }
    return n->facts;
}
static bool evaluate(flow_query *q, xdc_ir_id id, unsigned depth, xdc_pc_bitvector *out)
{
    const xdc_ir_graph *g = q->flow->graph;
    if (depth > FLOW_DEPTH) return flow_error(q->flow, "flow value recursion limit exceeded");
    id = xdc_ir_resolve(g, id);
    if (id == XDC_IR_NONE) return flow_error(q->flow, "invalid flow value identity");
    const xdc_ir_node *n = g->nodes + id;
    flow_state *s = q->flow->state;
    if (s->visited[id]) {
        *out = s->visited[id] == 2 ? s->facts[id] : n->facts;
        return true;
    }
    if (!charge(q, 1)) return false;
    s->visited[id] = 1;
    s->touched[s->touched_count++] = id;
    xdc_pc_bitvector result = n->facts;
    if ((scalar(n) || n->op == XDC_IR_BITCAST || n->op == XDC_IR_FP_DIV) && n->op != XDC_IR_PHI && n->op != XDC_IR_LOAD && n->op != XDC_IR_CALL && n->input_count <= 8) {
        xdc_pc_bitvector args[8] = {{0}};
        for (size_t i = 0; i < n->input_count; i++)
            if (!evaluate(q, n->inputs[i], depth + 1, args + i)) return false;
        result = merge(result, fold(n, args));
    }
    if (!charge(q, s->edge_count)) return false;
    for (uint32_t i = s->first[id]; i < s->first[id + 1] && q->feasible; i++) {
        if (active(q, s->edges + s->assigned[i].edge)) {
            uint64_t bits = s->assigned[i].constant, mask = xdc_pc_width_mask(n->type.bits);
            if ((result.value ^ bits) & result.known) q->feasible = false;
            else result = xdc_pc_bits(n->type.bits, mask, mask, bits);
        }
        if (q->flow->error) return false;
    }
    s->facts[id] = result;
    s->visited[id] = 2;
    *out = result;
    return true;
}
/* Where the answer of this question is or belongs; the table has a free place. */
static flow_answer *answer_place(const flow_state *s, uint32_t block, uint32_t from, uint32_t to, xdc_ir_id id)
{
    const uint64_t mix = (((uint64_t)block << 32 | id) ^ (((uint64_t)from << 32 | to) * UINT64_C(0x9e3779b97f4a7c15))) * UINT64_C(0xff51afd7ed558ccd);
    size_t at = (size_t)(mix >> 32) & (s->answer_room - 1);
    for (;; at = (at + 1) & (s->answer_room - 1)) {
        flow_answer *a = s->answers + at;
        if (a->block == XDC_IR_NONE || (a->block == block && a->from == from && a->to == to && a->id == id)) return a;
    }
}
/* Without room the question is worked out again. */
static void answer_keep(flow_state *s, const flow_answer *answer)
{
    if (s->answer_count * 2 >= s->answer_room) {
        flow_state larger = *s;
        larger.answer_room = s->answer_room ? s->answer_room * 2 : 256;
        if (larger.answer_room > ((size_t)1 << 20)) return;
        larger.answers = malloc(larger.answer_room * sizeof(*larger.answers));
        if (!larger.answers) return;
        for (size_t i = 0; i < larger.answer_room; i++) larger.answers[i].block = XDC_IR_NONE;
        for (size_t i = 0; i < s->answer_room; i++) {
            const flow_answer *a = s->answers + i;
            if (a->block != XDC_IR_NONE) *answer_place(&larger, a->block, a->from, a->to, a->id) = *a;
        }
        free(s->answers);
        s->answers = larger.answers;
        s->answer_room = larger.answer_room;
    }
    *answer_place(s, answer->block, answer->from, answer->to, answer->id) = *answer;
    s->answer_count++;
}
static bool query(xdc_flow *f, uint32_t block, uint32_t from, uint32_t to, xdc_ir_id id, xdc_pc_bitvector *out)
{
    if (out) memset(out, 0, sizeof(*out));
    if (!f || !f->state || f->error || !out) return false;
    const xdc_ir_graph *g = f->graph;
    if (block >= g->block_count || id >= g->node_count || !g->blocks[block].reachable) return flow_error(f, "invalid flow query");
    flow_query q = {f, f->work_limit, block, from, to, true};
    flow_state *s = f->state;
    if (s->answer_room) {
        const flow_answer *known = answer_place(s, block, from, to, id);
        if (known->block != XDC_IR_NONE) {
            *out = known->facts;
            return true;
        }
    }
    if (!charge(&q, g->node_count)) return false;
    bool ok = evaluate(&q, id, 0, out);
    if (!q.feasible) *out = g->nodes[id].facts;
    while (s->touched_count) s->visited[s->touched[--s->touched_count]] = 0;
    if (ok) {
        const flow_answer answer = {block, from, to, id, *out};
        answer_keep(s, &answer);
    }
    return ok;
}
bool xdc_flow_facts(xdc_flow *f, uint32_t block, xdc_ir_id id, xdc_pc_bitvector *out)
{
    return query(f, block, XDC_IR_NONE, XDC_IR_NONE, id, out);
}
bool xdc_flow_edge_facts(xdc_flow *f, uint32_t from, uint32_t to, xdc_ir_id id, xdc_pc_bitvector *out)
{
    if (!f || !f->state || f->error) return false;
    const xdc_ir_graph *g = f->graph;
    bool edge = false;
    if (from < g->block_count)
        for (unsigned i = 0; i < g->blocks[from].successor_count; i++)
            if (g->blocks[from].successors[i] == to) edge = true;
    if (!edge) return flow_error(f, "invalid flow edge query");
    return query(f, from, from, to, id, out);
}
static bool distances(flow_query *q, uint32_t start, uint32_t *distance)
{
    const xdc_ir_graph *g = q->flow->graph;
    uint32_t *queue = malloc(g->block_count * sizeof(*queue));
    if (!queue) return flow_error(q->flow, "cannot allocate flow distance queue");
    for (size_t i = 0; i < g->block_count; i++) distance[i] = XDC_IR_NONE;
    size_t head = 0, tail = 1;
    queue[0] = start;
    distance[start] = 0;
    bool ok = true;
    while (head < tail && ok) {
        uint32_t id = queue[head++];
        const xdc_ir_block *b = g->blocks + id;
        ok = charge(q, 1 + b->successor_count);
        for (unsigned i = 0; ok && i < b->successor_count; i++)
            if (distance[b->successors[i]] == XDC_IR_NONE) {
                distance[b->successors[i]] = distance[id] + 1;
                queue[tail++] = b->successors[i];
            }
    }
    free(queue);
    return ok;
}
static bool reaches(flow_query *q, uint32_t block, uint32_t join, unsigned char *state, unsigned depth)
{
    if (block == join) return true;
    if (depth > FLOW_DEPTH || state[block] == 1) return false;
    if (state[block]) return state[block] == 2;
    if (!charge(q, 1)) return false;
    state[block] = 1;
    const xdc_ir_block *b = q->flow->graph->blocks + block;
    bool yes = b->successor_count > 0;
    for (unsigned i = 0; yes && i < b->successor_count; i++) yes = reaches(q, b->successors[i], join, state, depth + 1);
    state[block] = yes ? 2 : 3;
    return yes;
}
/* Backedges of every natural loop that CONTAINS the branch, as a per-block mask
 * over successor slots.
 *
 * These are the edges a reconvergence proof may not cross. Taking one of them
 * continues an iteration of a loop the branch itself lies in, which may be
 * taken any number of times and need never be left, so no block after that
 * edge is a point every path from the branch arrives at. This is exactly the
 * case that makes a plain relaxation of the escape test wrong: a branch inside
 * a loop whose one arm continues the loop and whose other leaves it has no
 * reconvergence, however reliably the loop's own exits reach the candidate.
 *
 * A backedge of a loop the branch does NOT lie in is a different matter: such
 * a loop lies wholly inside one arm, every path through it eventually leaves it
 * (or never terminates, which is handled by requiring the candidate to stay
 * reachable), and the block it leaves to is the arm's own continuation. */
static bool flow_branch_cuts(flow_query *q, uint32_t branch, unsigned char *cut)
{
    flow_state *s = q->flow->state;
    const xdc_ir_graph *g = q->flow->graph;
    memset(cut, 0, g->block_count);
    if (!s->loops_ready) return false;
    uint32_t loop = xdc_loops_innermost(&s->loops, branch);
    for (size_t guard = 0; loop != XDC_IR_NONE && guard <= s->loops.loop_count; guard++) {
        if (loop >= s->loops.loop_count) return false;
        const xdc_loop *l = s->loops.loops + loop;
        if (!charge(q, 1 + l->backedge_count)) return false;
        for (size_t e = 0; e < l->backedge_count; e++) {
            const xdc_loop_edge *back = l->backedges + e;
            if (back->from >= g->block_count || back->successor_index >= 2) return false;
            cut[back->from] |= (unsigned char)(1u << back->successor_index);
        }
        loop = l->parent;
    }
    return loop == XDC_IR_NONE;
}
/* Reconvergence that may pass through a cycle, for the branches the bounded
 * acyclic test cannot answer.
 *
 * `holds[x]` is true when every path leaving x arrives at `join` or stays
 * forever among blocks from which `join` is still reachable, without crossing
 * a cut edge. It is the greatest such assignment, which is what makes a cycle
 * admissible at all: the least one (what `reaches` computes by failing on an
 * in-progress block) is false for every block a cycle can re-enter.
 *
 * Three things make a block fail, and falseness then propagates backwards to
 * every predecessor that has it as a successor, since the condition is a
 * conjunction over successors:
 *   - it leaves the function (no successor), an early exit before reconvergence;
 *   - it carries a cut edge, so an iteration of one of the branch's own loops
 *     can be taken from it;
 *   - `join` is not reachable from it at all, which rules out a cycle with no
 *     way out as well as a region that only returns.
 * Only `join` itself is exempt: a path that arrives there has reconverged, and
 * what the block does afterwards belongs to the code after the branch. */
static bool flow_must_reach(flow_query *q, uint32_t join, const unsigned char *cut, unsigned char *reach, unsigned char *holds, uint32_t *queue, uint32_t first,
                            uint32_t second)
{
    const xdc_ir_graph *g = q->flow->graph;
    size_t head = 0, tail = 0, count = g->block_count;
    if (!charge(q, count)) return false;
    memset(reach, 0, count);
    reach[join] = 1;
    queue[tail++] = join;
    while (head < tail) {
        uint32_t x = queue[head++];
        const xdc_ir_block *bx = g->blocks + x;
        if (!charge(q, 1 + bx->predecessor_count)) return false;
        for (size_t p = 0; p < bx->predecessor_count; p++) {
            uint32_t pred = bx->predecessors[p];
            if (pred < count && !reach[pred]) {
                reach[pred] = 1;
                queue[tail++] = pred;
            }
        }
    }
    head = tail = 0;
    if (!charge(q, count)) return false;
    memset(holds, 1, count);
    for (size_t i = 0; i < count; i++) {
        if ((uint32_t)i == join) continue;
        const xdc_ir_block *bi = g->blocks + i;
        if (bi->successor_count && !cut[i] && reach[i]) continue;
        holds[i] = 0;
        queue[tail++] = (uint32_t)i;
    }
    while (head < tail) {
        uint32_t x = queue[head++];
        const xdc_ir_block *bx = g->blocks + x;
        if (!charge(q, 1 + bx->predecessor_count)) return false;
        for (size_t p = 0; p < bx->predecessor_count; p++) {
            uint32_t pred = bx->predecessors[p];
            if (pred < count && pred != join && holds[pred]) {
                holds[pred] = 0;
                queue[tail++] = pred;
            }
        }
    }
    return holds[first] && holds[second];
}
uint32_t xdc_flow_join(xdc_flow *f, uint32_t branch)
{
    if (!f || !f->state || f->error) return XDC_IR_NONE;
    const xdc_ir_graph *g = f->graph;
    flow_state *s = f->state;
    if (branch >= g->block_count) {
        flow_error(f, "invalid flow branch query");
        return XDC_IR_NONE;
    }
    if (s->joins[branch] != FLOW_UNKNOWN) return s->joins[branch];
    const xdc_ir_block *b = g->blocks + branch;
    if (!b->reachable || b->terminator != XDC_IR_BRANCH || b->successor_count != 2) return s->joins[branch] = XDC_IR_NONE;
    uint32_t *a = malloc(g->block_count * sizeof(*a)), *c = malloc(g->block_count * sizeof(*c));
    uint32_t *queue = malloc(g->block_count * sizeof(*queue));
    unsigned char *states = calloc(g->block_count, 1), *tried = calloc(g->block_count, 1);
    unsigned char *cut = malloc(g->block_count), *reach = malloc(g->block_count);
    if (!a || !c || !queue || !states || !tried || !cut || !reach) {
        free(a);
        free(c);
        free(queue);
        free(states);
        free(tried);
        free(cut);
        free(reach);
        flow_error(f, "cannot allocate flow join query");
        return XDC_IR_NONE;
    }
    flow_query q = {f, f->work_limit, 0, 0, 0, true};
    uint32_t answer = XDC_IR_NONE;
    bool ranked = distances(&q, b->successors[0], a) && distances(&q, b->successors[1], c);
    if (ranked)
        for (;;) {
            uint32_t best = XDC_IR_NONE;
            uint64_t score = UINT64_MAX;
            if (!charge(&q, g->block_count)) break;
            for (size_t i = 0; i < g->block_count; i++)
                if (i != branch && !tried[i] && a[i] != XDC_IR_NONE && c[i] != XDC_IR_NONE) {
                    uint64_t next = (uint64_t)a[i] + c[i];
                    if (next < score) {
                        score = next;
                        best = (uint32_t)i;
                    }
                }
            if (best == XDC_IR_NONE) break;
            tried[best] = 1;
            memset(states, 0, g->block_count);
            if (reaches(&q, b->successors[0], best, states, 0) && reaches(&q, b->successors[1], best, states, 0)) {
                answer = best;
                break;
            }
            if (f->error) break;
        }
    /* Only where the bounded acyclic test answers nothing is the cyclic one
     * consulted, and then over the same candidates in the same nearest-first
     * order. A branch that already had a reconvergence keeps exactly the one it
     * had, so this cannot restructure anything that was being structured. */
    if (ranked && answer == XDC_IR_NONE && !f->error && flow_branch_cuts(&q, branch, cut)) {
        memset(tried, 0, g->block_count);
        for (;;) {
            uint32_t best = XDC_IR_NONE;
            uint64_t score = UINT64_MAX;
            if (!charge(&q, g->block_count)) break;
            for (size_t i = 0; i < g->block_count; i++)
                if (i != branch && !tried[i] && a[i] != XDC_IR_NONE && c[i] != XDC_IR_NONE) {
                    uint64_t next = (uint64_t)a[i] + c[i];
                    if (next < score) {
                        score = next;
                        best = (uint32_t)i;
                    }
                }
            if (best == XDC_IR_NONE) break;
            tried[best] = 1;
            if (flow_must_reach(&q, best, cut, reach, states, queue, b->successors[0], b->successors[1])) {
                answer = best;
                break;
            }
            if (f->error) break;
        }
    }
    free(a);
    free(c);
    free(queue);
    free(states);
    free(tried);
    free(cut);
    free(reach);
    if (!f->error) s->joins[branch] = answer;
    return answer;
}
static bool arm(flow_query *q, uint32_t block, uint32_t join, uint32_t branch, unsigned char *members, unsigned depth)
{
    if (block == join) return true;
    if (depth > FLOW_DEPTH || members[block]) return false;
    const xdc_ir_graph *g = q->flow->graph;
    const xdc_ir_block *b = g->blocks + block;
    if (!charge(q, 1) || !xdc_ir_dominates(g, branch, block) || b->predecessor_count != 1 || b->terminator != XDC_IR_JUMP || b->successor_count != 1) return false;
    members[block] = 1;
    if (!charge(q, g->node_count)) return false;
    for (size_t i = 0; i < g->node_count; i++)
        if (g->nodes[i].block == block) {
            const xdc_ir_node *n = g->nodes + i;
            if (!charge(q, 1)) return false;
            if (n->op == XDC_IR_PHI) continue;
            if (n->effects || !scalar(n) || !full(n->facts) || n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL || n->op == XDC_IR_UNDEFINED) return false;
        }
    return arm(q, b->successors[0], join, branch, members, depth + 1);
}
bool xdc_flow_phi_select(xdc_flow *f, xdc_ir_id phi, xdc_flow_select *out)
{
    if (out) *out = (xdc_flow_select){XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE};
    if (!f || !f->state || f->error || !out) return false;
    const xdc_ir_graph *g = f->graph;
    if (phi >= g->node_count) return flow_error(f, "invalid flow phi query");
    const xdc_ir_node *n = g->nodes + phi;
    if (n->op != XDC_IR_PHI || !scalar(n) || n->block == 0 || n->block >= g->block_count || n->input_count != 2) return false;
    uint32_t join = n->block;
    const xdc_ir_block *b = g->blocks + join;
    if (!b->reachable || b->predecessor_count != 2) return false;
    uint32_t branch = b->immediate_dominator;
    if (branch == XDC_IR_NONE || xdc_flow_join(f, branch) != join) return false;
    const xdc_ir_block *source = g->blocks + branch;
    if (!full(g->nodes[source->condition].facts)) return false;
    unsigned char *yes = calloc(g->block_count, 1), *no = calloc(g->block_count, 1);
    if (!yes || !no) {
        free(yes);
        free(no);
        return flow_error(f, "cannot allocate flow phi arms");
    }
    flow_query q = {f, f->work_limit, 0, 0, 0, true};
    bool ok = arm(&q, source->successors[0], join, branch, yes, 0) && arm(&q, source->successors[1], join, branch, no, 0);
    xdc_ir_id values[2] = {XDC_IR_NONE, XDC_IR_NONE};
    uint32_t predecessors[2] = {XDC_IR_NONE, XDC_IR_NONE};
    for (unsigned p = 0; ok && p < 2; p++) {
        uint32_t pred = b->predecessors[p];
        bool y = yes[pred] || (pred == branch && source->successors[0] == join);
        bool z = no[pred] || (pred == branch && source->successors[1] == join);
        if (y == z || !full(g->nodes[n->inputs[p]].facts)) {
            ok = false;
            break;
        }
        values[y ? 0 : 1] = n->inputs[p];
        predecessors[y ? 0 : 1] = pred;
    }
    free(yes);
    free(no);
    if (!ok || values[0] == XDC_IR_NONE || values[1] == XDC_IR_NONE) return false;
    *out = (xdc_flow_select){branch, join, source->condition, values[0], values[1], predecessors[0], predecessors[1]};
    return true;
}
