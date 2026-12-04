/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_summary.h"
#include <stdlib.h>
#include <string.h>

typedef struct summary_builder {
    const xdc_ir_graph *graph;
    const xdc_summary_contract *contract;
    xdc_summary *out;
    xdc_memory memory;
    uint32_t *mapped;
    unsigned char *active;
    size_t work;
    unsigned depth;
} summary_builder;
static bool summary_error(xdc_summary *s, const char *error)
{
    if (!s->error) s->error = error;
    return false;
}
void xdc_summary_free(xdc_summary *s)
{
    if (s) {
        free(s->parameter_types);
        free(s->values);
        free(s->writes);
        memset(s, 0, sizeof(*s));
    }
}
void xdc_summary_instance_free(xdc_summary_instance *s)
{
    if (s) {
        free(s->writes);
        free(s->actuals);
        memset(s, 0, sizeof(*s));
    }
}
static bool step(summary_builder *b)
{
    if (!b->work) return summary_error(b->out, "body summary work limit exceeded");
    b->work--;
    return true;
}
static bool memory_budget(summary_builder *b)
{
    size_t cost = b->graph->node_count + 64;
    if (cost > b->work) return summary_error(b->out, "body summary memory work limit exceeded");
    b->memory.work_limit = b->work;
    b->work -= cost;
    return true;
}
static uint32_t value_add(summary_builder *b, xdc_summary_value value)
{
    xdc_summary *s = b->out;
    if (s->value_count >= 65536 || s->value_count >= SIZE_MAX / sizeof(value)) {
        summary_error(s, "body summary expression limit exceeded");
        return UINT32_MAX;
    }
    xdc_summary_value *p = realloc(s->values, (s->value_count + 1) * sizeof(value));
    if (!p) {
        summary_error(s, "body summary allocation failed");
        return UINT32_MAX;
    }
    s->values = p;
    p[s->value_count] = value;
    return (uint32_t)s->value_count++;
}
static uint32_t projection(summary_builder *, xdc_ir_id, unsigned, unsigned);
static uint32_t expression(summary_builder *b, xdc_ir_id id)
{
    const xdc_ir_graph *g = b->graph;
    xdc_summary *s = b->out;
    if (id >= g->node_count || (id = xdc_ir_resolve(g, id)) >= g->node_count) {
        summary_error(s, "invalid body summary expression");
        return UINT32_MAX;
    }
    if (b->mapped[id] != UINT32_MAX) return b->mapped[id];
    if (!step(b)) return UINT32_MAX;
    if (b->depth >= 256 || b->active[id]) {
        summary_error(s, "cyclic or excessive body summary expression");
        return UINT32_MAX;
    }
    b->depth++;
    b->active[id] = 1;
    const xdc_ir_node *n = g->nodes + id;
    xdc_summary_value v = {0};
    v.type = n->type;
    v.op = n->op;
    v.immediate = n->immediate;
    uint32_t result = UINT32_MAX;
    if (n->type.kind != XDC_IR_INTEGER || !n->type.bits || n->type.bits > 64) {
        summary_error(s, "body summary value is not a scalar integer");
        goto done;
    }
    xdc_pc_bitvector facts;
    if (!memory_budget(b)) goto done;
    if (!xdc_memory_value_facts(&b->memory, id, &facts)) {
        summary_error(s, b->memory.error);
        goto done;
    }
    if (facts.defined != xdc_pc_width_mask(n->type.bits)) {
        summary_error(s, "undefined body summary result bits");
        goto done;
    }
    if (xdc_pc_bits_constant(facts)) {
        v.op = XDC_IR_CONSTANT;
        v.immediate = facts.value;
        result = value_add(b, v);
        goto done;
    }
    if (n->op == XDC_IR_PARAMETER) {
        for (size_t i = 0; i < s->parameter_count; i++)
            if (b->contract->parameters[i] == id && i != s->result_parameter) {
                v.immediate = i;
                result = value_add(b, v);
                goto done;
            }
        summary_error(s, "undeclared body summary parameter");
        goto done;
    }
    if (n->op == XDC_IR_LOAD) {
        xdc_memory_proof proof;
        if (!memory_budget(b)) goto done;
        if (!xdc_memory_load(&b->memory, id, &proof)) {
            summary_error(s, b->memory.error);
            goto done;
        }
        if (!proof.private_frame || proof.stack_escaped || proof.forwarded_value == XDC_IR_NONE) {
            summary_error(s, "body summary needs exact private load forwarding");
            goto done;
        }
        result = projection(b, proof.forwarded_value, proof.forwarded_bit_offset, n->type.bits);
        goto done;
    }
    if (n->op == XDC_IR_TRUNC || n->op == XDC_IR_EXTRACT) {
        result = projection(b, n->inputs[0], n->op == XDC_IR_EXTRACT ? (unsigned)n->immediate : 0, n->type.bits);
        goto done;
    }
    if (n->op < XDC_IR_COPY || n->op > XDC_IR_INSERT || n->input_count > 3 || n->effects) {
        summary_error(s, "unsupported body summary scalar expression");
        goto done;
    }
    v.input_count = (unsigned)n->input_count;
    for (size_t i = 0; i < n->input_count; i++) {
        v.inputs[i] = expression(b, n->inputs[i]);
        if (v.inputs[i] == UINT32_MAX) goto done;
    }
    result = value_add(b, v);
done:
    b->active[id] = 0;
    b->depth--;
    if (result != UINT32_MAX) b->mapped[id] = result;
    return result;
}
/* Select demanded bits before inspecting irrelevant undefined ABI carrier
 * bits. This is structural projection, not a definedness upgrade. */
static uint32_t projection(summary_builder *b, xdc_ir_id id, unsigned offset, unsigned bits)
{
    const xdc_ir_graph *g = b->graph;
    if (!step(b) || id >= g->node_count || (id = xdc_ir_resolve(g, id)) >= g->node_count || !bits || bits > 64 || offset > 64 - bits ||
        offset + bits > g->nodes[id].type.bits) {
        summary_error(b->out, "invalid body summary projection");
        return UINT32_MAX;
    }
    if (b->depth >= 256) {
        summary_error(b->out, "body summary projection limit exceeded");
        return UINT32_MAX;
    }
    b->depth++;
    const xdc_ir_node *n = g->nodes + id;
    uint32_t result = UINT32_MAX;
    if (n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC) result = projection(b, n->inputs[0], offset, bits);
    else if (n->op == XDC_IR_EXTRACT) result = projection(b, n->inputs[0], offset + (unsigned)n->immediate, bits);
    else if (n->op == XDC_IR_INSERT) {
        unsigned start = (unsigned)n->immediate, end = start + g->nodes[n->inputs[1]].type.bits;
        if (offset >= start && offset + bits <= end) result = projection(b, n->inputs[1], offset - start, bits);
        else if (offset + bits <= start || offset >= end) result = projection(b, n->inputs[0], offset, bits);
        else goto full;
    } else if ((n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) && offset + bits <= g->nodes[n->inputs[0]].type.bits) result = projection(b, n->inputs[0], offset, bits);
    else {
    full:
        result = expression(b, id);
        if (result != UINT32_MAX && (offset || bits != b->out->values[result].type.bits)) {
            xdc_summary_value value = {0};
            value.op = XDC_IR_EXTRACT;
            value.type = (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
            value.inputs[0] = result;
            value.input_count = 1;
            value.immediate = offset;
            result = value_add(b, value);
        }
    }
    b->depth--;
    return result;
}
static bool write_add(summary_builder *b, uint64_t offset, unsigned bits, xdc_ir_id value)
{
    xdc_summary *s = b->out;
    uint32_t e = expression(b, value);
    if (e == UINT32_MAX) return false;
    if (s->write_count >= 4096 || s->write_count >= SIZE_MAX / sizeof(*s->writes)) return summary_error(s, "body summary write limit exceeded");
    xdc_summary_write *p = realloc(s->writes, (s->write_count + 1) * sizeof(*p));
    if (!p) return summary_error(s, "body summary allocation failed");
    s->writes = p;
    p[s->write_count++] = (xdc_summary_write){offset, e, bits};
    return true;
}
bool xdc_summary_build(const xdc_ir_graph *g, const xdc_summary_contract *c, xdc_summary *out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    summary_builder b = {0};
    b.graph = g;
    b.contract = c;
    b.out = out;
    b.work = c && c->work_limit ? c->work_limit : 1000000;
    if (!g || !g->finalized || g->error || !c || !c->parameters || !c->parameter_count || c->parameter_count > 32 || c->result_parameter >= c->parameter_count ||
        !c->result_bytes || c->result_bytes > 1048576 || (c->stack && (c->stack->graph != g || c->stack->error || !c->stack->accesses)))
        return summary_error(out, "invalid body summary contract");
    if (b.work > 16777216 || g->node_count > b.work || g->node_count > SIZE_MAX / sizeof(*b.mapped)) return summary_error(out, "body summary resource bounds exceeded");
    out->parameter_count = c->parameter_count;
    out->result_parameter = c->result_parameter;
    out->result_bytes = c->result_bytes;
    out->parameter_types = malloc(c->parameter_count * sizeof(*out->parameter_types));
    b.mapped = malloc(g->node_count * sizeof(*b.mapped));
    b.active = calloc(g->node_count, 1);
    unsigned char *visited = calloc(g->block_count, 1), *covered = calloc((size_t)c->result_bytes, 1);
    bool ok = out->parameter_types && b.mapped && b.active && visited && covered;
    if (!ok) summary_error(out, "body summary allocation failed");
    for (size_t i = 0; ok && i < c->parameter_count; i++) {
        xdc_ir_id id = c->parameters[i];
        if (id >= g->node_count || g->nodes[id].op != XDC_IR_PARAMETER || g->nodes[id].block != XDC_IR_NONE) {
            ok = summary_error(out, "body summary formal must be an entry parameter");
            break;
        }
        xdc_ir_type type = g->nodes[id].type;
        if (i == c->result_parameter) {
            if (type.kind != XDC_IR_POINTER || (type.bits != 32 && type.bits != 64)) ok = summary_error(out, "body summary result parameter must be a pointer");
            out->address_bits = type.bits;
        } else if (type.kind != XDC_IR_INTEGER) ok = summary_error(out, "body summary only supports integer scalar parameters");
        for (size_t j = 0; j < i; j++)
            if (c->parameters[j] == id) ok = summary_error(out, "duplicate body summary formal");
        out->parameter_types[i] = type;
    }
    if (ok && c->result_bytes > xdc_pc_width_mask(out->address_bits)) ok = summary_error(out, "body summary result range overflow");
    if (ok)
        for (size_t i = 0; i < g->node_count; i++) b.mapped[i] = UINT32_MAX;
    xdc_memory_binding result = {c->parameters[c->result_parameter], 0, c->result_bytes, false, 0, true};
    if (ok && !xdc_memory_init_with_frames(&b.memory, g, &result, 1, c->stack && c->stack->has_frame ? &c->stack->frame : NULL, c->stack && c->stack->has_frame ? 1 : 0,
                                           b.work))
        ok = summary_error(out, b.memory.error);
    if (ok && b.memory.stack_escaped) ok = summary_error(out, "body summary private frame escapes");
    size_t path_count = 0;
    uint32_t block = 0;
    while (ok) {
        if (block >= g->block_count || visited[block] || !step(&b)) {
            ok = summary_error(out, "body summary requires an acyclic returning path");
            break;
        }
        visited[block] = 1;
        path_count++;
        const xdc_ir_block *bb = g->blocks + block;
        for (size_t i = 0; ok && i < g->node_count; i++) {
            if (!step(&b)) {
                ok = false;
                break;
            }
            const xdc_ir_node *n = g->nodes + i;
            if (n->block != block) continue;
            if (n->op == XDC_IR_CALL || n->op == XDC_IR_MEMORY_CLOBBER || (n->effects & XDC_IR_EFFECT_VOLATILE)) {
                ok = summary_error(out, "body summary contains a call or volatile effect");
                break;
            }
            if (n->op == XDC_IR_LOAD) {
                xdc_memory_proof p;
                if (!memory_budget(&b)) {
                    ok = false;
                    break;
                }
                if (!xdc_memory_load(&b.memory, (xdc_ir_id)i, &p)) {
                    ok = summary_error(out, b.memory.error);
                    break;
                }
                if (!c->stack || !c->stack->accesses[i].allocated || !p.private_frame || p.stack_escaped ||
                    (p.forwarded_value == XDC_IR_NONE && !xdc_pc_bits_constant(p.facts)) || (n->effects & ~XDC_IR_EFFECT_READ))
                    ok = summary_error(out, "body summary has an external or unproven load");
            } else if (n->op == XDC_IR_STORE) {
                unsigned bits = g->nodes[n->inputs[2]].type.bits;
                if (!bits || bits > 64 || bits % 8 || (n->effects & ~XDC_IR_EFFECT_WRITE)) {
                    ok = summary_error(out, "unsupported body summary store");
                    break;
                }
                xdc_memory_address address;
                if (!memory_budget(&b)) {
                    ok = false;
                    break;
                }
                if (!xdc_memory_resolve_address(&b.memory, n->inputs[1], &address)) {
                    ok = summary_error(out, b.memory.error);
                    break;
                }
                if (address.kind == XDC_MEMORY_BOUND_OBJECT && address.binding == 0 && address.offset < c->result_bytes && bits / 8 <= c->result_bytes - address.offset) {
                    ok = write_add(&b, address.offset, bits, n->inputs[2]);
                    if (ok)
                        for (unsigned j = 0; j < bits / 8; j++) covered[address.offset + j] = 1;
                } else if (!c->stack || !c->stack->accesses[i].allocated) ok = summary_error(out, "body summary writes outside its result object");
                else {
                    xdc_memory_proof p;
                    if (!memory_budget(&b)) {
                        ok = false;
                        break;
                    }
                    if (!xdc_memory_range(&b.memory, (xdc_ir_id)i, n->inputs[1], bits / 8, &p)) ok = summary_error(out, b.memory.error);
                    else if (!p.private_frame || p.stack_escaped) ok = summary_error(out, "body summary store is not private");
                }
            } else if (n->effects) ok = summary_error(out, "body summary contains an unclassified effect");
        }
        if (!ok) break;
        if (bb->terminator == XDC_IR_RETURN && bb->result == XDC_IR_NONE) break;
        if (bb->terminator != XDC_IR_JUMP || bb->successor_count != 1) {
            ok = summary_error(out, "body summary requires one void returning path");
            break;
        }
        block = bb->successors[0];
    }
    size_t reachable = 0;
    for (size_t i = 0; i < g->block_count; i++)
        if (g->blocks[i].reachable) reachable++;
    if (ok && path_count != reachable) ok = summary_error(out, "body summary has additional reachable control flow");
    if (ok) {
        out->fully_initializes_result = true;
        for (size_t i = 0; i < c->result_bytes; i++)
            if (!covered[i]) {
                out->fully_initializes_result = false;
                break;
            }
    }
    xdc_memory_free(&b.memory);
    free(b.mapped);
    free(b.active);
    free(visited);
    free(covered);
    if (!ok) {
        const char *error = out->error;
        xdc_summary_free(out);
        out->error = error ? error : "body summary failed";
    }
    return ok;
}
static bool instance_error(xdc_summary_instance *out, const char *error)
{
    xdc_summary_instance_free(out);
    out->error = error;
    return false;
}
bool xdc_summary_instantiate(xdc_ir_graph *g, const xdc_summary *s, const xdc_ir_id *actuals, size_t count, xdc_ir_origin origin, xdc_summary_instance *out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!g || g->error || g->finalized || g->current_block >= g->block_count || g->blocks[g->current_block].terminator != XDC_IR_OPEN || !s || s->error ||
        count != s->parameter_count || !count || count > 32 || !actuals || !s->parameter_types || s->value_count > 65536 || s->write_count > 4096 || !s->result_bytes ||
        s->result_bytes > 1048576 || (s->address_bits != 32 && s->address_bits != 64) || s->result_parameter >= count || (s->value_count && !s->values) ||
        (s->write_count && !s->writes))
        return instance_error(out, "invalid call summary instantiation");
    for (size_t i = 0; i < count; i++)
        if (actuals[i] >= g->node_count || g->nodes[actuals[i]].type.bits != s->parameter_types[i].bits || g->nodes[actuals[i]].type.kind != s->parameter_types[i].kind)
            return instance_error(out, "call summary actual type mismatch");
    uint32_t *values = s->value_count ? malloc(s->value_count * sizeof(*values)) : NULL;
    out->writes = s->write_count ? calloc(s->write_count, sizeof(*out->writes)) : NULL;
    out->actuals = malloc(count * sizeof(*out->actuals));
    out->actual_count = count;
    out->graph = g;
    bool ok = (!s->value_count || values) && (!s->write_count || out->writes) && out->actuals;
    if (ok) memcpy(out->actuals, actuals, count * sizeof(*actuals));
    for (size_t i = 0; ok && i < s->value_count; i++) {
        const xdc_summary_value *v = s->values + i;
        if (v->type.kind != XDC_IR_INTEGER || !v->type.bits || v->type.bits > 64 ||
            (v->op != XDC_IR_PARAMETER && v->op != XDC_IR_CONSTANT && (v->op < XDC_IR_COPY || v->op > XDC_IR_INSERT))) {
            ok = false;
            break;
        }
        if (v->op == XDC_IR_PARAMETER) {
            if (v->immediate >= count || v->immediate == s->result_parameter || v->input_count || v->type.bits != g->nodes[actuals[v->immediate]].type.bits) {
                ok = false;
                break;
            }
            values[i] = actuals[v->immediate];
            continue;
        }
        xdc_ir_id inputs[3];
        if (v->input_count > 3) {
            ok = false;
            break;
        }
        for (size_t j = 0; j < v->input_count; j++) {
            if (v->inputs[j] >= i) {
                ok = false;
                break;
            }
            inputs[j] = values[v->inputs[j]];
        }
        if (!ok) break;
        values[i] = xdc_ir_make(g, v->op, v->type, inputs, v->input_count, v->immediate, origin);
        if (values[i] == XDC_IR_NONE) ok = false;
    }
    for (size_t i = 0; ok && i < s->write_count; i++) {
        const xdc_summary_write *w = s->writes + i;
        if (w->value >= s->value_count || !w->bits || w->bits > 64 || w->bits % 8 || w->offset >= s->result_bytes || w->bits / 8 > s->result_bytes - w->offset) {
            ok = false;
            break;
        }
        xdc_ir_id address = actuals[s->result_parameter];
        if (w->offset) {
            xdc_ir_id offset = xdc_ir_constant(g, s->address_bits, w->offset), inputs[] = {address, offset};
            address = xdc_ir_make(g, XDC_IR_ADD, s->parameter_types[s->result_parameter], inputs, 2, 0, origin);
        }
        if (address == XDC_IR_NONE) {
            ok = false;
            break;
        }
        out->writes[i] = (xdc_ir_call_write){address, values[w->value], w->bits};
        out->write_count++;
    }
    free(values);
    return ok ? true : instance_error(out, g->error ? g->error : "invalid call summary expression or allocation");
}
bool xdc_summary_attach(xdc_ir_graph *g, xdc_ir_id call, const xdc_summary_instance *s)
{
    if (!g || !s || s->error || s->graph != g || call >= g->node_count || g->nodes[call].op != XDC_IR_CALL || g->nodes[call].input_count != s->actual_count + 1)
        return false;
    for (size_t i = 0; i < s->actual_count; i++)
        if (g->nodes[call].inputs[i + 1] != s->actuals[i]) return false;
    return xdc_ir_set_call_summary(g, call, true, true, false, s->writes, s->write_count);
}
