/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_demand.h"
#include <stdlib.h>
#include <string.h>

typedef struct demand_state {
    xdc_ir_graph *g;
    uint64_t *bits;       /* Bits of each integer node something depends on. */
    unsigned char *whole; /* Nodes that are not integers of at most 64 bits. */
    unsigned char *queued, *copied; /* copied: an insert nobody reads, now its base. */
    xdc_ir_id *queue;
    size_t head, count;
} demand_state;

static uint64_t low_mask(unsigned bits)
{
    return bits >= 64 ? UINT64_MAX : (UINT64_C(1) << bits) - 1;
}
/* All bits up to the highest one set: what a sum's or a product's bits need. */
static uint64_t below(uint64_t bits)
{
    for (unsigned k = 1; k < 64; k *= 2) bits |= bits >> k;
    return bits;
}
static bool plain(const xdc_ir_node *n)
{
    return n->type.kind == XDC_IR_INTEGER && n->type.bits && n->type.bits <= 64;
}
static void want(demand_state *s, xdc_ir_id id, uint64_t bits)
{
    if (id >= s->g->node_count) return;
    const xdc_ir_node *n = s->g->nodes + id;
    if (plain(n)) {
        bits &= low_mask(n->type.bits);
        if (!(bits & ~s->bits[id])) return;
        s->bits[id] |= bits;
    } else {
        if (s->whole[id] || !bits) return;
        s->whole[id] = 1;
    }
    if (s->queued[id]) return;
    s->queued[id] = 1;
    s->queue[(s->head + s->count++) % s->g->node_count] = id;
}
static bool constant_input(const demand_state *s, xdc_ir_id id, uint64_t *value)
{
    if (id >= s->g->node_count) return false;
    const xdc_ir_node *n = s->g->nodes + id;
    if (n->op != XDC_IR_CONSTANT) return false;
    *value = n->immediate;
    return true;
}
static void operands(demand_state *s, xdc_ir_id id)
{
    const xdc_ir_node *n = s->g->nodes + id;
    const uint64_t d = plain(n) ? s->bits[id] : UINT64_MAX;
    const xdc_ir_id *in = n->inputs;
    uint64_t c;
    bool integers = plain(n);
    for (size_t i = 0; i < n->input_count; i++) integers = integers && in[i] < s->g->node_count && plain(s->g->nodes + in[i]);
    if (integers)
        switch (n->op) {
            case XDC_IR_PHI:
                for (size_t i = 0; i < n->input_count; i++) want(s, in[i], d);
                return;
            case XDC_IR_COPY:
            case XDC_IR_TRUNC:
            case XDC_IR_ZEXT:
                if (n->input_count != 1) break;
                want(s, in[0], d);
                return;
            case XDC_IR_SEXT: {
                const unsigned from = n->input_count == 1 ? s->g->nodes[in[0]].type.bits : 0;
                if (!from) break;
                want(s, in[0], d | (d & ~low_mask(from) ? UINT64_C(1) << (from - 1) : 0));
                return;
            }
            case XDC_IR_AND:
            case XDC_IR_OR:
                if (n->input_count != 2) break;
                for (unsigned i = 0; i < 2; i++) want(s, in[i], constant_input(s, in[i ^ 1], &c) ? d & (n->op == XDC_IR_AND ? c : ~c) : d);
                return;
            case XDC_IR_XOR:
                if (n->input_count != 2) break;
                want(s, in[0], d);
                want(s, in[1], d);
                return;
            case XDC_IR_ADD:
            case XDC_IR_SUB:
            case XDC_IR_MUL:
                if (n->input_count != 2) break;
                want(s, in[0], below(d));
                want(s, in[1], below(d));
                return;
            case XDC_IR_SHL:
            case XDC_IR_LSHR:
            case XDC_IR_ASHR:
                if (n->input_count != 2 || !constant_input(s, in[1], &c) || c >= n->type.bits) break;
                want(s, in[1], UINT64_MAX);
                if (n->op == XDC_IR_SHL) want(s, in[0], d >> c);
                else want(s, in[0], d << c | (n->op == XDC_IR_ASHR && c && d >> (n->type.bits - c) ? UINT64_C(1) << (n->type.bits - 1) : 0));
                return;
            case XDC_IR_EXTRACT:
                if (n->input_count != 1 || n->immediate >= 64) break;
                want(s, in[0], d << n->immediate);
                return;
            case XDC_IR_INSERT: {
                if (n->input_count != 2 || n->immediate >= 64) break;
                const uint64_t inside = low_mask(s->g->nodes[in[1]].type.bits) << n->immediate;
                want(s, in[0], d & ~inside);
                want(s, in[1], (d & inside) >> n->immediate);
                return;
            }
            case XDC_IR_SELECT:
                if (n->input_count != 3) break;
                want(s, in[0], 1);
                want(s, in[1], d);
                want(s, in[2], d);
                return;
            default: break;
        }
    for (size_t i = 0; i < n->input_count; i++) want(s, in[i], UINT64_MAX);
}
/* A field taken out of a value put together from parts is a field of the part
 * that holds all of it. */
static bool narrow_fields(xdc_ir_graph *g)
{
    bool changed = false;
    for (size_t i = 0; i < g->node_count; i++) {
        xdc_ir_node *n = g->nodes + i;
        if ((n->op != XDC_IR_EXTRACT && n->op != XDC_IR_TRUNC) || n->input_count != 1 || !plain(n)) continue;
        uint64_t at = n->op == XDC_IR_EXTRACT ? n->immediate : 0;
        xdc_ir_id from = n->inputs[0];
        for (unsigned steps = 0; steps < 64 && from < g->node_count; steps++) {
            from = xdc_ir_resolve(g, from);
            if (from >= g->node_count) break;
            const xdc_ir_node *m = g->nodes + from;
            if (!plain(m) || !m->input_count || m->inputs[0] >= g->node_count || !plain(g->nodes + m->inputs[0])) break;
            const unsigned inner = g->nodes[m->inputs[0]].type.bits;
            if (m->op == XDC_IR_COPY && m->input_count == 1 && inner == m->type.bits) from = m->inputs[0];
            else if ((m->op == XDC_IR_ZEXT || m->op == XDC_IR_SEXT || m->op == XDC_IR_TRUNC) && m->input_count == 1 && at + n->type.bits <= inner) from = m->inputs[0];
            else if (m->op == XDC_IR_EXTRACT && m->input_count == 1 && at + m->immediate + n->type.bits <= inner) at += m->immediate, from = m->inputs[0];
            else if (m->op == XDC_IR_INSERT && m->input_count == 2 && m->inputs[1] < g->node_count && plain(g->nodes + m->inputs[1])) {
                const unsigned part = g->nodes[m->inputs[1]].type.bits;
                if (at >= m->immediate && at + n->type.bits <= m->immediate + part) at -= m->immediate, from = m->inputs[1];
                else if (at + n->type.bits <= m->immediate || at >= m->immediate + part) from = m->inputs[0];
                else break;
            } else break;
        }
        if (from >= g->node_count || from == n->inputs[0]) continue;
        n->inputs[0] = from;
        n->op = g->nodes[from].type.bits == n->type.bits ? XDC_IR_COPY : at ? XDC_IR_EXTRACT : XDC_IR_TRUNC;
        n->immediate = n->op == XDC_IR_EXTRACT ? at : 0;
        changed = true;
    }
    return changed;
}
/* The value a chain of same-width copies this pass made stands for. */
static xdc_ir_id original(const demand_state *s, xdc_ir_id id)
{
    for (size_t steps = 0; id < s->g->node_count && s->copied[id] && steps < s->g->node_count; steps++) id = s->g->nodes[id].inputs[0];
    return id;
}
bool xdc_demand_simplify(xdc_ir_graph *g, uint64_t scratch, bool fields)
{
    bool found = false, changed = false, copies = false;
    if (!g || g->error || !g->node_count) return false;
    for (size_t i = 0; i < g->node_count && !found; i++) found = g->nodes[i].op == XDC_IR_INSERT;
    if (!found) return true;
    demand_state s = {g, calloc(g->node_count, sizeof(uint64_t)), calloc(g->node_count, 1), calloc(g->node_count, 1), calloc(g->node_count, 1), malloc(g->node_count * sizeof(xdc_ir_id)), 0, 0};
    const bool room = s.bits && s.whole && s.queued && s.copied && s.queue;
    if (room) {
        /* Whatever has an effect, may fault or is not integer arithmetic. */
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (!plain(n) || n->effects || n->name || n->op == XDC_IR_CALL || n->op == XDC_IR_LOAD || n->op == XDC_IR_SDIV || n->op == XDC_IR_UDIV) want(&s, (xdc_ir_id)i, UINT64_MAX);
        }
        for (size_t b = 0; b < g->block_count; b++) {
            const xdc_ir_block *block = g->blocks + b;
            want(&s, block->condition, UINT64_MAX);
            want(&s, block->result, UINT64_MAX);
            if (block->terminator == XDC_IR_JUMP || block->terminator == XDC_IR_BRANCH || !block->output) continue;
            for (size_t v = 0; v < g->variable_count; v++)
                if (v >= 64 || !(scratch >> v & 1)) want(&s, block->output[v], UINT64_MAX);
        }
        while (s.count) {
            const xdc_ir_id id = s.queue[s.head];
            s.head = (s.head + 1) % g->node_count;
            s.count--;
            s.queued[id] = 0;
            operands(&s, id);
        }
        /* First whether there is anything to do: otherwise the graph stays as it is. */
        for (unsigned pass = 0; pass < 2 && (!pass || changed); pass++) {
            if (pass && fields) narrow_fields(g);
            for (size_t i = 0; i < g->node_count; i++) {
                xdc_ir_node *n = g->nodes + i;
                /* A bit-field update first preserves other fields. If the
                 * complete demand lies outside that mask, the preserved
                 * register bits cannot supply a parameter or a result. */
                uint64_t mask;
                if (fields && n->op == XDC_IR_AND && n->input_count == 2 && plain(n) && !n->effects && !n->name && s.bits[i] &&
                    (constant_input(&s, n->inputs[1], &mask) || constant_input(&s, n->inputs[0], &mask)) && !(s.bits[i] & mask)) {
                    changed = true;
                    if (!pass) break;
                    free(n->inputs);
                    n->inputs = NULL;
                    n->input_count = 0;
                    n->op = XDC_IR_CONSTANT;
                    n->immediate = 0;
                    n->replacement = XDC_IR_NONE;
                }
                if (n->op != XDC_IR_INSERT || n->input_count != 2 || !plain(n) || n->immediate >= 64 || !s.bits[i] || !plain(g->nodes + n->inputs[0]) || !plain(g->nodes + n->inputs[1])) continue;
                const unsigned part = g->nodes[n->inputs[1]].type.bits;
                const uint64_t inside = low_mask(part) << n->immediate;
                if (!(s.bits[i] & inside) && g->nodes[n->inputs[0]].type.bits == n->type.bits) {
                    changed = true;
                    if (!pass) break;
                    n->op = XDC_IR_COPY;
                    n->input_count = 1;
                    n->immediate = 0;
                    s.copied[i] = 1;
                    copies = true;
                } else if (!n->immediate && part < n->type.bits && !(s.bits[i] & ~inside)) {
                    changed = true;
                    if (!pass) break;
                    n->op = XDC_IR_ZEXT;
                    n->inputs[0] = n->inputs[1];
                    n->input_count = 1;
                }
            }
        }
    }
    if (room && copies) {
        for (size_t i = 0; i < g->node_count; i++)
            for (size_t k = 0; k < g->nodes[i].input_count; k++) g->nodes[i].inputs[k] = original(&s, g->nodes[i].inputs[k]);
        for (size_t b = 0; b < g->block_count; b++) {
            xdc_ir_block *block = g->blocks + b;
            block->condition = original(&s, block->condition);
            block->result = original(&s, block->result);
            for (size_t v = 0; block->output && v < g->variable_count; v++) block->output[v] = original(&s, block->output[v]);
        }
    }
    free(s.copied);
    free(s.bits);
    free(s.whole);
    free(s.queued);
    free(s.queue);
    return room && (!changed || xdc_ir_refresh(g));
}
