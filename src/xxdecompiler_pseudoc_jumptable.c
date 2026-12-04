/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_jumptable.h"
#include "xxdecompiler_pseudoc_readonly.h"
#include <stdlib.h>
#include <string.h>
typedef struct table_query {
    const xdc_ir_graph *g;
    xdc_ast ast;
    size_t work;
    uint32_t dispatch, load_block;
    const char *error;
} table_query;
static bool spend(table_query *q, size_t n)
{
    if (n > q->work) {
        q->error = "jump-table proof work limit";
        return false;
    }
    q->work -= n;
    return true;
}
static bool fail(table_query *q, const char *error)
{
    if (!q->error) q->error = error;
    return false;
}
static bool constant(const xdc_ast *a, xdc_ast_id id, uint64_t *value)
{
    if (id >= a->count) return false;
    const xdc_ast_expression *e = a->expressions + id;
    if (e->op == XDC_IR_CONSTANT) {
        *value = e->immediate;
        return true;
    }
    /* A preserved phi leaf (for example a loop-invariant table base) whose
     * all-path SSA facts are one constant denotes that constant. */
    if (e->op == XDC_AST_LEAF && e->source < a->graph->node_count) {
        const xdc_ir_node *n = a->graph->nodes + e->source;
        if (n->op == XDC_IR_PHI && n->facts_reached && xdc_pc_bits_constant(n->facts) && n->type.bits == e->type.bits) {
            *value = n->facts.value;
            return true;
        }
    }
    return false;
}
static bool split_constant(const xdc_ast *a, xdc_ast_id id, unsigned op, uint64_t *value, xdc_ast_id *other)
{
    if (id >= a->count) return false;
    const xdc_ast_expression *e = a->expressions + id;
    if (e->op != op || e->input_count != 2) return false;
    for (unsigned side = 0; side < 2; side++)
        if (constant(a, e->inputs[side], value)) {
            *other = e->inputs[side ^ 1];
            return true;
        }
    return false;
}
/* Removing the guarding edge must make dispatch unreachable. Ordinary block
 * dominance alone is insufficient if the other arm can rejoin dispatch. */
static bool edge_dominates(table_query *q, uint32_t from, uint32_t to, uint32_t target)
{
    if (!spend(q, q->g->block_count)) return false;
    unsigned char *seen = calloc(q->g->block_count, 1);
    uint32_t *queue = malloc(q->g->block_count * sizeof(*queue));
    if (!seen || !queue) {
        free(seen);
        free(queue);
        return fail(q, "jump-table reachability allocation");
    }
    size_t head = 0, tail = 1;
    queue[0] = 0;
    seen[0] = 1;
    bool ok = true;
    while (head < tail && !seen[target]) {
        uint32_t block = queue[head++];
        const xdc_ir_block *b = q->g->blocks + block;
        if (!spend(q, 1 + b->successor_count)) {
            ok = false;
            break;
        }
        for (unsigned e = 0; e < b->successor_count; e++) {
            uint32_t next = b->successors[e];
            if (block == from && next == to) continue;
            if (!seen[next]) {
                seen[next] = 1;
                queue[tail++] = next;
            }
        }
    }
    ok = ok && !seen[target];
    free(seen);
    free(queue);
    return ok;
}
/* Structural value equality. Two LOADs agree only when they read the same
 * resolved memory version at an equal address: no write can intervene. */
static bool same_value(table_query *q, xdc_ast_id a, xdc_ast_id b, unsigned depth)
{
    if (a == b) return true;
    if (a >= q->ast.count || b >= q->ast.count || depth > 32 || !spend(q, 1)) return false;
    const xdc_ast_expression *x = q->ast.expressions + a, *y = q->ast.expressions + b;
    if (x->op != y->op || x->input_count != y->input_count || x->immediate != y->immediate || x->type.bits != y->type.bits || x->type.kind != y->type.kind ||
        x->type.is_signed != y->type.is_signed)
        return false;
    if (x->op == XDC_IR_LOAD) {
        const xdc_ir_graph *g = q->g;
        if (x->source >= g->node_count || y->source >= g->node_count) return false;
        const xdc_ir_node *m = g->nodes + x->source, *n = g->nodes + y->source;
        if (m->op != XDC_IR_LOAD || n->op != XDC_IR_LOAD || ((m->effects | n->effects) & XDC_IR_EFFECT_VOLATILE) ||
            xdc_ir_resolve(g, m->inputs[0]) != xdc_ir_resolve(g, n->inputs[0]))
            return false;
    } else if (!x->input_count) return false;
    for (unsigned i = 0; i < x->input_count; i++)
        if (!same_value(q, x->inputs[i], y->inputs[i], depth + 1)) return false;
    return true;
}
static bool find_guard(table_query *q, xdc_ast_id selector, unsigned *count, uint32_t *guard, uint32_t *fallback)
{
    const xdc_ir_graph *g = q->g;
    for (size_t b = 0; b < g->block_count; b++) {
        if (!spend(q, 1)) return false;
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_BRANCH || block->successor_count != 2 || block->successors[0] == block->successors[1] ||
            !xdc_ir_dominates(g, (uint32_t)b, q->dispatch))
            continue;
        for (unsigned arm = 0; arm < 2; arm++) {
            xdc_ast_id condition = xdc_ast_condition(&q->ast, block->condition, arm != 0);
            if (condition >= q->ast.count) return false;
            const xdc_ast_expression e = q->ast.expressions[condition];
            uint64_t bound;
            if ((e.op != XDC_IR_ULT && e.op != XDC_IR_ULE) || !same_value(q, e.inputs[0], selector, 0) || !constant(&q->ast, e.inputs[1], &bound)) continue;
            if (e.op == XDC_IR_ULE) {
                if (bound == UINT64_MAX) continue;
                bound++;
            }
            if (!bound || bound > XDC_JUMPTABLE_MAX_CASES) continue;
            if (edge_dominates(q, (uint32_t)b, block->successors[arm], q->dispatch) && edge_dominates(q, (uint32_t)b, block->successors[arm], q->load_block)) {
                *count = (unsigned)bound;
                *guard = (uint32_t)b;
                *fallback = block->successors[arm ^ 1];
                return true;
            }
            if (q->error) return false;
        }
    }
    return false;
}
/* Canonical AST nodes can lose the source ID during algebraic rewrites. Find
 * the exact typed SSA value in the address's dependency slice, not by spelling
 * or by a register name. The chosen value must dominate the dispatch site. */
static xdc_ir_id selector_source(table_query *q, xdc_ir_id address, xdc_ast_id selector)
{
    const xdc_ir_graph *g = q->g;
    unsigned bits = q->ast.expressions[selector].type.bits;
    unsigned char *seen = calloc(g->node_count, 1);
    xdc_ir_id *queue = malloc(g->node_count * sizeof(*queue));
    if (!seen || !queue) {
        free(seen);
        free(queue);
        fail(q, "jump-table slice allocation");
        return XDC_IR_NONE;
    }
    size_t head = 0, tail = 1;
    queue[0] = address;
    seen[address] = 1;
    xdc_ir_id result = XDC_IR_NONE;
    while (head < tail) {
        if (!spend(q, 1)) break;
        xdc_ir_id id = queue[head++];
        const xdc_ir_node *n = g->nodes + id;
        if (n->type.bits == bits && n->type.kind == XDC_IR_INTEGER && (n->block == XDC_IR_NONE || xdc_ir_dominates(g, n->block, q->dispatch)) &&
            xdc_ast_value(&q->ast, id) == selector) {
            result = id;
            break;
        }
        if (!spend(q, n->input_count)) break;
        for (size_t i = 0; i < n->input_count; i++)
            if (!seen[n->inputs[i]]) {
                seen[n->inputs[i]] = 1;
                queue[tail++] = n->inputs[i];
            }
    }
    free(seen);
    free(queue);
    return result;
}
static bool read_element(table_query *q, const xxdecompiler_pseudoc_readonly *regions, size_t count, uint64_t address, unsigned bytes, uint64_t *value)
{
    *value = 0;
    for (unsigned b = 0; b < bytes; b++) {
        bool found = false;
        for (size_t r = 0; r < count; r++) {
            if (!spend(q, 1)) return false;
            if (address + b >= regions[r].address && address + b - regions[r].address < regions[r].size) {
                *value |= (uint64_t)regions[r].data[(size_t)(address + b - regions[r].address)] << (8 * b);
                found = true;
                break;
            }
        }
        if (!found) return fail(q, "jump-table element is not fully readonly mapped");
    }
    return true;
}
static bool recover(const xdc_ir_graph *g, uint32_t dispatch, xdc_ir_id target, const xxdecompiler_pseudoc_readonly *regions, size_t region_count, size_t limit,
                    bool signature_probe, xdc_jumptable_proof *out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->selector = out->load = XDC_IR_NONE;
    out->guard = out->default_block = XDC_IR_NONE;
    table_query q = {0};
    q.g = g;
    q.dispatch = dispatch;
    q.work = limit ? limit : 1000000;
    const char *error = NULL;
    bool ok = false;
    if (!g || !g->finalized || g->error || dispatch >= g->block_count || !g->blocks[dispatch].reachable || target >= g->node_count || g->nodes[target].type.bits != 64 ||
        !xdc_readonly_validate(regions, region_count, 64, &error)) {
        q.error = error ? error : "invalid jump-table proof input";
        goto done;
    }
    if (!xdc_ast_init(&q.ast, g, 100000)) {
        q.error = q.ast.error;
        goto done;
    }
    q.ast.preserve_scalar_phis = true;
    xdc_ast_id expression = xdc_ast_value(&q.ast, target), loaded = expression;
    uint64_t relative_base = 0;
    bool relative = false;
    if (expression < q.ast.count && q.ast.expressions[expression].op == XDC_IR_ADD) {
        if (!split_constant(&q.ast, expression, XDC_IR_ADD, &relative_base, &loaded)) {
            q.error = "indirect target is not a bounded table expression";
            goto done;
        }
        if (loaded >= q.ast.count || q.ast.expressions[loaded].op != XDC_IR_SEXT) {
            q.error = "relative jump-table offset is not sign extended";
            goto done;
        }
        loaded = q.ast.expressions[loaded].inputs[0];
        relative = true;
    }
    if (loaded >= q.ast.count || q.ast.expressions[loaded].op != XDC_IR_LOAD || q.ast.expressions[loaded].type.bits != (relative ? 32u : 64u)) {
        q.error = "indirect target has no supported table load";
        goto done;
    }
    const xdc_ast_expression load = q.ast.expressions[loaded];
    out->load = load.source;
    q.load_block = load.source < g->node_count ? g->nodes[load.source].block : XDC_IR_NONE;
    if (q.load_block >= g->block_count || load.source >= g->node_count || (g->nodes[load.source].effects & XDC_IR_EFFECT_VOLATILE)) {
        q.error = "volatile jump table";
        goto done;
    }
    /* Table bytes and relative target arithmetic are interpreted in the
     * 64-bit address space. A narrower LOAD address could wrap independently
     * even when the proposed 64-bit table interval does not. */
    if (g->nodes[g->nodes[load.source].inputs[1]].type.bits != 64 || q.ast.expressions[load.inputs[0]].type.bits != 64) {
        q.error = "jump-table address must use 64-bit arithmetic";
        goto done;
    }
    xdc_ast_id scaled, index;
    uint64_t base, stride;
    if (!split_constant(&q.ast, load.inputs[0], XDC_IR_ADD, &base, &scaled)) {
        q.error = "table address has no constant base";
        goto done;
    }
    if (!split_constant(&q.ast, scaled, XDC_IR_MUL, &stride, &index)) {
        if (scaled >= q.ast.count || q.ast.expressions[scaled].op != XDC_IR_SHL || !constant(&q.ast, q.ast.expressions[scaled].inputs[1], &stride) || stride >= 64) {
            q.error = "unsupported jump-table stride";
            goto done;
        }
        index = q.ast.expressions[scaled].inputs[0];
        stride = UINT64_C(1) << stride;
    }
    if (stride != (relative ? 4u : 8u)) {
        q.error = "jump-table stride differs from element size";
        goto done;
    }
    if (index < q.ast.count && q.ast.expressions[index].op == XDC_IR_ZEXT) index = q.ast.expressions[index].inputs[0];
    if (index >= q.ast.count || q.ast.expressions[index].type.kind != XDC_IR_INTEGER) goto done;
    /* Retain an existing guarding-edge proof first: its bound can be tighter
     * than a global mask/range and need fewer mapped elements. Otherwise a
     * global unsigned interval can replace the missing guard. Definedness is
     * checked separately, including after a non-emitting signature probe. */
    if (!find_guard(&q, index, &out->count, &out->guard, &out->default_block)) {
        if (q.error) goto done;
        uint64_t minimum = 0, maximum = 0;
        size_t range_work = q.work < 4096 ? q.work : 4096;
        bool intrinsic = range_work && spend(&q, range_work) && xdc_ast_unsigned_range(&q.ast, index, &minimum, &maximum, range_work) && minimum == 0 &&
                         maximum < XDC_JUMPTABLE_MAX_CASES;
        if (!intrinsic) {
            q.error = "unsigned table bound does not dominate dispatch and has no intrinsic range";
            goto done;
        }
        out->count = (unsigned)maximum + 1;
    }
    out->selector = selector_source(&q, g->nodes[load.source].inputs[1], index);
    if (out->selector == XDC_IR_NONE || (!signature_probe && g->nodes[out->selector].facts.defined != xdc_pc_width_mask(g->nodes[out->selector].type.bits))) {
        q.error = "table selector is not a fully defined dominating SSA value";
        goto done;
    }
    if (base > UINT64_MAX - (uint64_t)out->count * stride) {
        q.error = "jump-table address range wraps";
        goto done;
    }
    out->table_base = base;
    out->target_base = relative_base;
    out->element_bits = (unsigned)stride * 8;
    for (unsigned i = 0; i < out->count; i++) {
        uint64_t value;
        if (!read_element(&q, regions, region_count, base + i * stride, (unsigned)stride, &value)) goto done;
        out->values[i] = value;
        if (relative && (value & UINT64_C(0x80000000))) value |= UINT64_C(0xffffffff00000000);
        out->targets[i] = relative ? relative_base + value : value;
        if (out->targets[i] >= base && out->targets[i] - base < out->count * stride) {
            q.error = "jump target overlaps table data";
            goto done;
        }
    }
    ok = true;
done:
    if (q.ast.error) {
        ok = false;
        q.error = q.ast.error;
    }
    xdc_ast_free(&q.ast);
    if (!ok) {
        memset(out, 0, sizeof(*out));
        out->selector = out->load = XDC_IR_NONE;
        out->guard = out->default_block = XDC_IR_NONE;
        out->error = q.error ? q.error : "unsupported jump-table expression";
    }
    return ok;
}

bool xdc_jumptable_recover(const xdc_ir_graph *g, uint32_t dispatch, xdc_ir_id target, const xxdecompiler_pseudoc_readonly *regions, size_t region_count, size_t limit,
                           xdc_jumptable_proof *out)
{
    return recover(g, dispatch, target, regions, region_count, limit, false, out);
}
bool xdc_jumptable_recover_probe(const xdc_ir_graph *g, uint32_t dispatch, xdc_ir_id target, const xxdecompiler_pseudoc_readonly *regions, size_t region_count,
                                 size_t limit, xdc_jumptable_proof *out)
{
    return recover(g, dispatch, target, regions, region_count, limit, true, out);
}
