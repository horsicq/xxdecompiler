/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_fp_return.h"
#include <stdlib.h>

typedef struct fp_return_query {
    const xdc_ir_graph *g;
    xdc_memory *memory;
    unsigned char *active, *done, *formats;
    size_t work;
    const char *error;
} fp_return_query;
static bool fp_return_fail(fp_return_query *q, const char *error)
{
    if (!q->error) q->error = error;
    return false;
}
static bool fp_return_value(fp_return_query *q, xdc_ir_id value, unsigned *format, unsigned depth)
{
    if (depth > 512 || !q->work--) return fp_return_fail(q, "floating return provenance limit exceeded");
    value = xdc_ir_resolve(q->g, value);
    if (value >= q->g->node_count) return fp_return_fail(q, "invalid floating return value");
    if (q->done[value]) {
        *format = q->formats[value];
        return true;
    }
    if (q->active[value]) return fp_return_fail(q, "cyclic floating return representation");
    q->active[value] = 1;
    const xdc_ir_node *n = q->g->nodes + value;
    unsigned found = 0;
    bool ok = true;
    if (n->type.kind == XDC_IR_FLOAT && (xdc_ir_is_fp_operation(n->op) || (n->op == XDC_IR_CALL && n->name && *n->name))) found = n->type.bits;
    else if (n->op == XDC_IR_BITCAST) ok = fp_return_value(q, n->inputs[0], &found, depth + 1);
    else if (n->op == XDC_IR_PHI) {
        const xdc_ir_block *b = q->g->blocks + n->block;
        for (size_t i = 0; ok && i < n->input_count; i++) {
            if (!(n->block == 0 && i == 0) && !q->g->blocks[b->predecessors[i - (n->block == 0)]].reachable) continue;
            unsigned incoming = 0;
            ok = fp_return_value(q, n->inputs[i], &incoming, depth + 1);
            if (ok && found && incoming && found != incoming) ok = fp_return_fail(q, "conflicting floating return formats");
            if (incoming) found = incoming;
        }
    } else if (n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) {
        ok = fp_return_value(q, n->inputs[0], &found, depth + 1);
        if (ok && found > n->type.bits) ok = fp_return_fail(q, "truncated floating return encoding");
    } else if (n->op == XDC_IR_INSERT && !n->immediate) {
        ok = fp_return_value(q, n->inputs[1], &found, depth + 1);
        if (ok && !found && !xdc_pc_bits_constant(n->facts)) ok = fp_return_fail(q, "modified floating return encoding");
    } else if (n->op == XDC_IR_LOAD && q->memory) {
        xdc_memory_proof proof;
        if (!xdc_memory_load(q->memory, value, &proof)) ok = fp_return_fail(q, q->memory->error ? q->memory->error : "floating return memory proof");
        else if (proof.forwarded_value != XDC_IR_NONE && !proof.forwarded_bit_offset) {
            ok = fp_return_value(q, proof.forwarded_value, &found, depth + 1);
            if (ok && found > n->type.bits) ok = fp_return_fail(q, "partial floating return spill");
        } else if (!xdc_pc_bits_constant(proof.facts)) ok = fp_return_fail(q, "untyped floating return memory");
    } else if (!xdc_pc_bits_constant(n->facts)) ok = fp_return_fail(q, "untyped or undefined floating return storage");
    q->active[value] = 0;
    if (ok) {
        q->done[value] = 1;
        q->formats[value] = (unsigned char)found;
        *format = found;
    }
    return ok;
}
bool xdc_fp_return_type(const xdc_ir_graph *g, unsigned variable, xdc_memory *memory, xdc_ir_type *type, const char **error)
{
    if (error) *error = NULL;
    if (type) *type = (xdc_ir_type){0};
    fp_return_query q = {0};
    q.g = g;
    q.memory = memory;
    q.work = 1000000;
    if (!g || !g->finalized || g->error || !type || variable >= g->variable_count || g->variable_bits[variable] != 64) {
        if (error) *error = "invalid floating return query";
        return false;
    }
    q.active = calloc(g->node_count, 1);
    q.done = calloc(g->node_count, 1);
    q.formats = calloc(g->node_count, 1);
    bool ok = q.active && q.done && q.formats;
    unsigned format = 0;
    bool returning = false;
    if (!ok) fp_return_fail(&q, "floating return proof allocation failed");
    for (size_t b = 0; ok && b < g->block_count; b++)
        if (g->blocks[b].reachable && g->blocks[b].terminator == XDC_IR_RETURN) {
            unsigned incoming = 0;
            returning = true;
            ok = fp_return_value(&q, g->blocks[b].output[variable], &incoming, 0);
            if (ok && format && incoming && format != incoming) ok = fp_return_fail(&q, "conflicting floating return formats");
            if (incoming) format = incoming;
        }
    if (ok && (!returning || !format)) ok = fp_return_fail(&q, "no typed floating return representation");
    if (ok) *type = (xdc_ir_type){format, XDC_IR_FLOAT, false, 0, false};
    else if (error) *error = q.error ? q.error : "floating return proof failed";
    free(q.active);
    free(q.done);
    free(q.formats);
    return ok;
}
