/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_narrow.h"
#include <stdlib.h>
#include <string.h>

typedef struct demand {
    const xdc_ir_graph *g;
    uint64_t *bits;
    xdc_ir_id *queue;
    unsigned char *queued;
    size_t head, tail, size;
} demand;
static void ask(demand *d, xdc_ir_id value, uint64_t mask)
{
    value = xdc_ir_resolve(d->g, value);
    if (value >= d->g->node_count) return;
    mask &= xdc_pc_width_mask(d->g->nodes[value].type.bits);
    if (!(mask & ~d->bits[value])) return;
    d->bits[value] |= mask;
    if (d->queued[value]) return;
    d->queued[value] = 1;
    d->queue[d->tail] = value;
    d->tail = (d->tail + 1) % d->size;
}
static void ask_whole(demand *d, xdc_ir_id value)
{
    ask(d, value, UINT64_MAX);
}
/* Every bit up to the highest one asked for: a carry only goes up. */
static uint64_t below(uint64_t mask)
{
    mask |= mask >> 1;
    mask |= mask >> 2;
    mask |= mask >> 4;
    mask |= mask >> 8;
    mask |= mask >> 16;
    mask |= mask >> 32;
    return mask;
}
static void spread(demand *d, xdc_ir_id id)
{
    const xdc_ir_graph *g = d->g;
    const xdc_ir_node *n = g->nodes + id;
    const xdc_ir_id *a = n->inputs;
    const uint64_t mask = d->bits[id];
    const unsigned in_bits = n->input_count ? g->nodes[xdc_ir_resolve(g, a[0])].type.bits : 0;
    switch (n->op) {
        case XDC_IR_PHI:
            for (size_t i = 0; i < n->input_count; i++) ask(d, a[i], mask);
            return;
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
            if (n->input_count == 1) {
                ask(d, a[0], mask);
                return;
            }
            break;
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT:
            if (n->input_count != 1 || !in_bits || in_bits > 64) break;
            ask(d, a[0], (mask & xdc_pc_width_mask(in_bits)) | (n->op == XDC_IR_SEXT && (mask & ~xdc_pc_width_mask(in_bits)) ? UINT64_C(1) << (in_bits - 1) : 0));
            return;
        case XDC_IR_EXTRACT:
            if (n->input_count != 1 || n->immediate >= 64) break;
            ask(d, a[0], mask << n->immediate);
            return;
        case XDC_IR_INSERT: {
            if (n->input_count != 2 || n->immediate >= 64) break;
            const unsigned field_bits = g->nodes[xdc_ir_resolve(g, a[1])].type.bits;
            if (!field_bits || field_bits > 64) break;
            const uint64_t field = xdc_pc_width_mask(field_bits) << n->immediate;
            ask(d, a[0], mask & ~field);
            ask(d, a[1], (mask & field) >> n->immediate);
            return;
        }
        case XDC_IR_SELECT:
            if (n->input_count != 3) break;
            ask_whole(d, a[0]);
            ask(d, a[1], mask);
            ask(d, a[2], mask);
            return;
        case XDC_IR_AND:
        case XDC_IR_OR: {
            if (n->input_count != 2) break;
            /* AND with a known zero and OR with a known one do not depend on the other side. */
            const xdc_pc_bitvector x = g->nodes[xdc_ir_resolve(g, a[0])].facts, y = g->nodes[xdc_ir_resolve(g, a[1])].facts;
            ask(d, a[0], mask & ~(y.known & (n->op == XDC_IR_AND ? ~y.value : y.value)));
            ask(d, a[1], mask & ~(x.known & (n->op == XDC_IR_AND ? ~x.value : x.value)));
            /* Both known there: each was let off for the other, so one of them stays. */
            ask(d, a[0], mask & x.known & y.known);
            return;
        }
        case XDC_IR_XOR:
            if (n->input_count != 2) break;
            ask(d, a[0], mask);
            ask(d, a[1], mask);
            return;
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL:
            if (n->input_count != 2) break;
            ask(d, a[0], below(mask));
            ask(d, a[1], below(mask));
            return;
        case XDC_IR_SHL:
        case XDC_IR_LSHR:
        case XDC_IR_ASHR: {
            if (n->input_count != 2) break;
            const xdc_ir_node *count = g->nodes + xdc_ir_resolve(g, a[1]);
            if (count->op != XDC_IR_CONSTANT || count->immediate >= n->type.bits || n->type.bits > 64) break;
            const unsigned amount = (unsigned)count->immediate;
            uint64_t in = n->op == XDC_IR_SHL ? mask >> amount : mask << amount;
            if (n->op == XDC_IR_ASHR && amount && (mask & ~xdc_pc_width_mask(n->type.bits - amount))) in |= UINT64_C(1) << (n->type.bits - 1);
            ask(d, a[0], in);
            return;
        }
        default: break;
    }
    for (size_t i = 0; i < n->input_count; i++) ask_whole(d, a[i]);
}
/* A value-only operation: it has a result and nothing else. */
static bool pure(const xdc_ir_node *n)
{
    if (n->effects) return false;
    switch (n->op) {
        case XDC_IR_UNDEFINED:
        case XDC_IR_PARAMETER:
        case XDC_IR_CONSTANT:
        case XDC_IR_PHI:
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT:
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL:
        case XDC_IR_AND:
        case XDC_IR_OR:
        case XDC_IR_XOR:
        case XDC_IR_SHL:
        case XDC_IR_LSHR:
        case XDC_IR_ASHR:
        case XDC_IR_EQ:
        case XDC_IR_NE:
        case XDC_IR_ULT:
        case XDC_IR_ULE:
        case XDC_IR_SLT:
        case XDC_IR_SLE:
        case XDC_IR_ADD_CARRY:
        case XDC_IR_ADD_OVERFLOW:
        case XDC_IR_SUB_BORROW:
        case XDC_IR_SUB_OVERFLOW:
        case XDC_IR_SELECT:
        case XDC_IR_EXTRACT:
        case XDC_IR_INSERT:
        case XDC_IR_STACK_ADDRESS:
        case XDC_IR_BITCAST:
        case XDC_IR_BYTE_JOIN:
        case XDC_IR_RETURN_ADDRESS:
        case XDC_IR_SEGMENT_BASE: return true;
        default: return false; /* Memory, calls, divisions and floating point. */
    }
}
bool xdc_demand_bits(const xdc_ir_graph *g, uint64_t *demanded)
{
    if (!g || !demanded) return false;
    demand d = {g, demanded, NULL, NULL, 0, 0, g->node_count + 1};
    memset(demanded, 0, g->node_count * sizeof(*demanded));
    d.queue = malloc(d.size * sizeof(*d.queue));
    d.queued = calloc(d.size, 1);
    if (!d.queue || !d.queued) {
        free(d.queue);
        free(d.queued);
        return false;
    }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block != XDC_IR_NONE && (n->block >= g->block_count || !g->blocks[n->block].reachable)) continue;
        /* Whatever is not a pure value is observed as it stands, with all it reads. */
        if (!pure(n))
            for (size_t k = 0; k < n->input_count; k++) ask_whole(&d, n->inputs[k]);
    }
    for (size_t b = 0; b < g->block_count; b++) {
        if (!g->blocks[b].reachable) continue;
        if (g->blocks[b].condition != XDC_IR_NONE) ask_whole(&d, g->blocks[b].condition);
        if (g->blocks[b].result != XDC_IR_NONE) ask_whole(&d, g->blocks[b].result);
    }
    while (d.head != d.tail) {
        const xdc_ir_id id = d.queue[d.head];
        d.head = (d.head + 1) % d.size;
        d.queued[id] = 0;
        spread(&d, id);
    }
    free(d.queue);
    free(d.queued);
    return true;
}
void xdc_demand_restore_inserts(xdc_ir_graph *g, const xdc_ir_id *changed, size_t count)
{
    for (size_t i = 0; g && changed && i < count; i++) {
        xdc_ir_node *n = g->nodes + changed[i];
        const xdc_ir_id field = n->inputs[0];
        n->op = XDC_IR_INSERT;
        n->inputs[0] = n->inputs[1]; /* The base was kept there. */
        n->inputs[1] = field;
        n->input_count = 2;
    }
}
size_t xdc_demand_narrow_inserts(xdc_ir_graph *g, xdc_ir_id **list)
{
    if (list) *list = NULL;
    if (!g || !g->node_count || !list) return 0;
    uint64_t *demanded = malloc(g->node_count * sizeof(*demanded));
    size_t changed = 0;
    *list = malloc(g->node_count * sizeof(**list));
    if (demanded && *list && xdc_demand_bits(g, demanded))
        for (size_t i = 0; i < g->node_count; i++) {
            xdc_ir_node *n = g->nodes + i;
            if (n->op != XDC_IR_INSERT || n->input_count != 2 || n->immediate || n->effects || n->type.bits > 64 || n->replacement != XDC_IR_NONE) continue;
            if (n->block != XDC_IR_NONE && (n->block >= g->block_count || !g->blocks[n->block].reachable)) continue;
            const unsigned field_bits = g->nodes[xdc_ir_resolve(g, n->inputs[1])].type.bits;
            if (!field_bits || field_bits >= n->type.bits) continue;
            /* Nothing observes a bit the old content gave: zero stands there as well as it did. */
            if (demanded[i] & ~xdc_pc_width_mask(field_bits)) continue;
            const xdc_ir_id base = n->inputs[0];
            n->op = XDC_IR_ZEXT;
            n->inputs[0] = n->inputs[1];
            n->inputs[1] = base; /* Unused by ZEXT: kept for xdc_demand_restore_inserts. */
            n->input_count = 1;
            (*list)[changed++] = (xdc_ir_id)i;
        }
    free(demanded);
    if (!changed) {
        free(*list);
        *list = NULL;
    }
    return changed;
}
