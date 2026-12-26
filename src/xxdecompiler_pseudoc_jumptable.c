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
/* What a load reads when the write just before it filled exactly its place. */
static xdc_ast_id forwarded(table_query *q, xdc_ast_id id)
{
    for (unsigned depth = 0; depth < 8 && id < q->ast.count; depth++) {
        const xdc_ast_expression e = q->ast.expressions[id];
        if (e.op == XDC_IR_ZEXT) {
            id = e.inputs[0];
            continue;
        }
        if (e.op != XDC_IR_LOAD || e.source >= q->g->node_count || q->g->nodes[e.source].op != XDC_IR_LOAD || (q->g->nodes[e.source].effects & XDC_IR_EFFECT_VOLATILE)) break;
        const xdc_ir_node *load = q->g->nodes + e.source;
        const xdc_ir_id memory = xdc_ir_resolve(q->g, load->inputs[0]);
        if (memory >= q->g->node_count) break;
        const xdc_ir_node *store = q->g->nodes + memory;
        if (store->op != XDC_IR_STORE || (store->effects & XDC_IR_EFFECT_VOLATILE) || q->g->nodes[store->inputs[2]].type.bits != load->type.bits ||
            !same_value(q, xdc_ast_value(&q->ast, store->inputs[1]), xdc_ast_value(&q->ast, load->inputs[1]), 0))
            break;
        const xdc_ast_id value = xdc_ast_value(&q->ast, store->inputs[2]);
        if (value >= q->ast.count) break;
        id = value;
    }
    return id;
}
/* An earlier branch lets only selector >= 0 come to the block: beside it a
 * signed upper bound is an unsigned one (LCC tests both ends in turn). */
static bool not_negative(table_query *q, xdc_ast_id selector, uint32_t block)
{
    const xdc_ir_graph *g = q->g;
    for (size_t b = 0; b < g->block_count; b++) {
        if (!spend(q, 1)) return false;
        const xdc_ir_block *guard = g->blocks + b;
        if (b == block || !guard->reachable || guard->terminator != XDC_IR_BRANCH || guard->successor_count != 2 || guard->successors[0] == guard->successors[1] ||
            !xdc_ir_dominates(g, (uint32_t)b, block))
            continue;
        for (unsigned arm = 0; arm < 2; arm++) {
            const xdc_ast_id condition = xdc_ast_condition(&q->ast, guard->condition, arm != 0);
            if (condition >= q->ast.count) return false;
            const xdc_ast_expression e = q->ast.expressions[condition];
            uint64_t low;
            if ((e.op != XDC_IR_SLT && e.op != XDC_IR_SLE) || !constant(&q->ast, e.inputs[0], &low)) continue;
            const uint64_t minus_one = xdc_pc_width_mask(q->ast.expressions[e.inputs[0]].type.bits);
            if (!(low <= minus_one >> 1 || (e.op == XDC_IR_SLT && low == minus_one))) continue;
            if (!same_value(q, e.inputs[1], selector, 0) && !same_value(q, forwarded(q, e.inputs[1]), forwarded(q, selector), 0)) continue;
            if (edge_dominates(q, (uint32_t)b, guard->successors[arm], block)) return true;
            if (q->error) return false;
        }
    }
    return false;
}
/* `narrow` is the low part of `wide`, bit for bit. */
static bool low_part(table_query *q, xdc_ast_id narrow, xdc_ast_id wide, unsigned depth)
{
    if (narrow >= q->ast.count || wide >= q->ast.count || depth > 8 || !spend(q, 1)) return false;
    const xdc_ast_expression n = q->ast.expressions[narrow], w = q->ast.expressions[wide];
    uint64_t a, b;
    if (n.type.kind != XDC_IR_INTEGER || w.type.kind != XDC_IR_INTEGER || n.type.bits > w.type.bits) return false;
    if (n.type.bits == w.type.bits) return same_value(q, narrow, wide, 0);
    if (constant(&q->ast, narrow, &a) && constant(&q->ast, wide, &b)) return ((a ^ b) & xdc_pc_width_mask(n.type.bits)) == 0;
    if (n.op == XDC_IR_TRUNC && same_value(q, n.inputs[0], wide, 0)) return true;
    if ((w.op == XDC_IR_ZEXT || w.op == XDC_IR_SEXT) && q->ast.expressions[w.inputs[0]].type.bits >= n.type.bits) return low_part(q, narrow, w.inputs[0], depth + 1);
    if (n.op == XDC_IR_AND && w.op == XDC_IR_AND)
        return (low_part(q, n.inputs[0], w.inputs[0], depth + 1) && low_part(q, n.inputs[1], w.inputs[1], depth + 1)) ||
               (low_part(q, n.inputs[0], w.inputs[1], depth + 1) && low_part(q, n.inputs[1], w.inputs[0], depth + 1));
    return false;
}
/* The guard tests a byte of a selector that is never larger than that byte
 * holds (and eax, 7; cmp al, 6). */
static bool narrow_guard(table_query *q, xdc_ast_id tested, xdc_ast_id selector)
{
    uint64_t minimum = 0, maximum = 0;
    if (tested >= q->ast.count || selector >= q->ast.count || q->ast.expressions[tested].type.bits >= q->ast.expressions[selector].type.bits) return false;
    const size_t work = q->work < 4096 ? q->work : 4096;
    return low_part(q, tested, selector, 0) && work && spend(q, work) && xdc_ast_unsigned_range(&q->ast, selector, &minimum, &maximum, work) &&
           maximum <= xdc_pc_width_mask(q->ast.expressions[tested].type.bits);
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
            bool from_zero = false;
            if ((e.op == XDC_IR_SLT || e.op == XDC_IR_SLE) && constant(&q->ast, e.inputs[1], &bound) && bound <= XDC_JUMPTABLE_MAX_CASES &&
                bound <= xdc_pc_width_mask(q->ast.expressions[e.inputs[1]].type.bits) >> 1)
                from_zero = not_negative(q, selector, (uint32_t)b);
            if (q->error) return false;
            if ((e.op != XDC_IR_ULT && e.op != XDC_IR_ULE && !from_zero) || (!same_value(q, e.inputs[0], selector, 0) && !same_value(q, forwarded(q, e.inputs[0]), forwarded(q, selector), 0) &&
                 (from_zero || !narrow_guard(q, e.inputs[0], selector))) || !constant(&q->ast, e.inputs[1], &bound)) continue;
            if (e.op == XDC_IR_ULE || e.op == XDC_IR_SLE) {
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
/* base + index * stride, the stride being a constant multiplier or shift. */
static bool table_address(table_query *q, xdc_ast_id address, uint64_t *base, uint64_t *stride, xdc_ast_id *index)
{
    xdc_ast_id scaled;
    if (!split_constant(&q->ast, address, XDC_IR_ADD, base, &scaled)) return fail(q, "table address has no constant base");
    if (split_constant(&q->ast, scaled, XDC_IR_MUL, stride, index)) return true;
    if (scaled < q->ast.count && q->ast.expressions[scaled].op == XDC_IR_SHL && constant(&q->ast, q->ast.expressions[scaled].inputs[1], stride)) {
        if (*stride >= 64) return fail(q, "unsupported jump-table stride");
        *index = q->ast.expressions[scaled].inputs[0];
        *stride = UINT64_C(1) << *stride;
        return true;
    }
    *index = scaled;
    *stride = 1;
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
    if (!g || !g->finalized || g->error || dispatch >= g->block_count || !g->blocks[dispatch].reachable || target >= g->node_count || (g->nodes[target].type.bits != 64 && g->nodes[target].type.bits != 32 && g->nodes[target].type.bits != 16) ||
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
    bool relative = false, zero_extended = false;
    const unsigned address_bits = g->nodes[target].type.bits;
    bool subtracted = false; /* GCC's position-independent x86-32 code: base - table[index]. */
    if (address_bits == 32 && expression < q.ast.count && q.ast.expressions[expression].op == XDC_IR_SUB &&
        constant(&q.ast, q.ast.expressions[expression].inputs[0], &relative_base) && q.ast.expressions[expression].inputs[1] < q.ast.count &&
        q.ast.expressions[q.ast.expressions[expression].inputs[1]].op == XDC_IR_LOAD) {
        loaded = q.ast.expressions[expression].inputs[1];
        relative_base = (uint32_t)relative_base;
        relative = subtracted = true;
    } else if (expression < q.ast.count && q.ast.expressions[expression].op == XDC_IR_ADD) {
        if (!split_constant(&q.ast, expression, XDC_IR_ADD, &relative_base, &loaded)) {
            q.error = "indirect target is not a bounded table expression";
            goto done;
        }
        zero_extended = loaded < q.ast.count && q.ast.expressions[loaded].op == XDC_IR_ZEXT;
        /* On x86-32 the offset is as wide as the address and wraps. */
        const bool whole = address_bits == 32 && loaded < q.ast.count && q.ast.expressions[loaded].op == XDC_IR_LOAD && q.ast.expressions[loaded].type.bits == 32;
        if (whole) relative_base = (uint32_t)relative_base;
        else if (loaded >= q.ast.count || (q.ast.expressions[loaded].op != XDC_IR_SEXT && !zero_extended)) {
            q.error = "relative jump-table offset is not sign extended";
            goto done;
        }
        if (!whole) loaded = q.ast.expressions[loaded].inputs[0];
        relative = true;
    }
    if (loaded >= q.ast.count || q.ast.expressions[loaded].op != XDC_IR_LOAD || q.ast.expressions[loaded].type.bits != (relative ? 32u : address_bits)) {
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
     * full address space. A narrower LOAD address could wrap independently
     * even when the proposed 64-bit table interval does not. */
    if (g->nodes[g->nodes[load.source].inputs[1]].type.bits != address_bits || q.ast.expressions[load.inputs[0]].type.bits != address_bits) {
        q.error = "jump-table address must use full-width arithmetic";
        goto done;
    }
    xdc_ast_id index;
    uint64_t base, stride, index_base = 0;
    if (!table_address(&q, load.inputs[0], &base, &stride, &index)) goto done;
    if (stride != (relative ? 4u : address_bits / 8)) {
        q.error = "jump-table stride differs from element size";
        goto done;
    }
    if (index < q.ast.count && q.ast.expressions[index].op == XDC_IR_ZEXT) index = q.ast.expressions[index].inputs[0];
    /* A byte table maps the guarded index to an element of the target table. */
    bool mapped = false;
    xdc_ir_id slice = g->nodes[load.source].inputs[1];
    if (index < q.ast.count && q.ast.expressions[index].op == XDC_IR_LOAD && q.ast.expressions[index].type.bits == 8) {
        const xdc_ast_expression inner = q.ast.expressions[index];
        uint64_t inner_stride, probe;
        xdc_ast_id inner_index;
        if (inner.source < g->node_count && !(g->nodes[inner.source].effects & XDC_IR_EFFECT_VOLATILE) && g->nodes[inner.source].block < g->block_count &&
            g->nodes[g->nodes[inner.source].inputs[1]].type.bits == address_bits && table_address(&q, inner.inputs[0], &index_base, &inner_stride, &inner_index) &&
            inner_stride == 1 && read_element(&q, regions, region_count, index_base, 1, &probe)) {
            mapped = true;
            index = inner_index;
            slice = g->nodes[inner.source].inputs[1];
            q.load_block = g->nodes[inner.source].block;
            if (index < q.ast.count && q.ast.expressions[index].op == XDC_IR_ZEXT) index = q.ast.expressions[index].inputs[0];
        } else q.error = NULL;
    }
    /* Below a guard far under its sign bit, a sign-extended index is itself. */
    bool sign_extended = false;
    if (index < q.ast.count && q.ast.expressions[index].op == XDC_IR_SEXT && q.ast.expressions[q.ast.expressions[index].inputs[0]].type.bits >= 16) {
        index = q.ast.expressions[index].inputs[0];
        sign_extended = true;
    }
    if (index >= q.ast.count || q.ast.expressions[index].type.kind != XDC_IR_INTEGER) goto done;
    /* Retain an existing guarding-edge proof first: its bound can be tighter
     * than a global mask/range and need fewer mapped elements. Otherwise a
     * global unsigned interval can replace the missing guard. Definedness is
     * checked separately, including after a non-emitting signature probe. */
    if (!find_guard(&q, index, &out->count, &out->guard, &out->default_block)) {
        if (q.error) goto done;
        if (sign_extended) {
            q.error = "sign-extended table index has no dominating unsigned bound";
            goto done;
        }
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
    out->selector = selector_source(&q, slice, index);
    if (out->selector == XDC_IR_NONE || (!signature_probe && g->nodes[out->selector].facts.defined != xdc_pc_width_mask(g->nodes[out->selector].type.bits))) {
        q.error = "table selector is not a fully defined dominating SSA value";
        goto done;
    }
    uint64_t selected[XDC_JUMPTABLE_MAX_CASES];
    out->entries = out->count;
    if (mapped) {
        if (index_base > xdc_pc_width_mask(address_bits) - out->count) {
            q.error = "jump-table address range wraps";
            goto done;
        }
        out->entries = 0;
        for (unsigned i = 0; i < out->count; i++) {
            if (!read_element(&q, regions, region_count, index_base + i, 1, &selected[i])) goto done;
            if (selected[i] >= out->entries) out->entries = (unsigned)selected[i] + 1;
        }
    }
    out->keep_load = mapped || address_bits == 32;
    if (base > xdc_pc_width_mask(address_bits) - (uint64_t)out->entries * stride) {
        q.error = "jump-table address range wraps";
        goto done;
    }
    out->table_base = base;
    out->target_base = relative_base;
    out->element_bits = (unsigned)stride * 8;
    for (unsigned i = 0; i < out->count; i++) {
        uint64_t value;
        if (!read_element(&q, regions, region_count, base + (mapped ? selected[i] : i) * stride, (unsigned)stride, &value)) goto done;
        out->values[i] = value;
        if (relative && !zero_extended && (value & UINT64_C(0x80000000))) value |= UINT64_C(0xffffffff00000000);
        out->targets[i] = subtracted ? relative_base - value : relative ? relative_base + value : value;
        out->targets[i] &= xdc_pc_width_mask(address_bits);
        if (out->targets[i] >= base && out->targets[i] - base < out->entries * stride) {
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
