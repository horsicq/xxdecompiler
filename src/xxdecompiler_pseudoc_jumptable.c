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
/* Unsigned comparison against zero cannot borrow. A compiler may
 * still branch on that borrow before comparing the low word. */
bool xdc_jumptable_false_branch(const xdc_ir_graph *g, const xdc_ir_block *block)
{
    if (block->terminator != XDC_IR_BRANCH || block->condition >= g->node_count || block->successor_count != 2) return false;
    const xdc_ir_node *c = g->nodes + xdc_ir_resolve(g, block->condition);
    if (c->op == XDC_IR_CONSTANT) return !c->immediate;
    if (c->op != XDC_IR_SUB_BORROW || c->input_count != 2) return false;
    const xdc_ir_node *right = g->nodes + xdc_ir_resolve(g, c->inputs[1]);
    return right->op == XDC_IR_CONSTANT && !right->immediate;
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
            if (!e && xdc_jumptable_false_branch(q->g, b)) continue;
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
/* An earlier branch lets only a selector of at least a constant come to the
 * block (LCC tests both ends in turn). The greatest such constant is the first
 * index; one below zero counts down to -XDC_JUMPTABLE_MAX_CASES. */
static bool lower_bound(table_query *q, xdc_ast_id selector, uint32_t block, uint64_t *first)
{
    const xdc_ir_graph *g = q->g;
    bool found = false;
    int64_t best = 0;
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
            if (e.op == XDC_IR_SLT) {
                if (low == minus_one >> 1) continue;
                low = (low + 1) & minus_one;
            }
            if (low > minus_one >> 1 && minus_one - low >= XDC_JUMPTABLE_MAX_CASES) continue;
            const int64_t least = low > minus_one >> 1 ? (int64_t)(low | ~minus_one) : (int64_t)low;
            if (found && least <= best) continue;
            if (!same_value(q, e.inputs[1], selector, 0) && !same_value(q, forwarded(q, e.inputs[1]), forwarded(q, selector), 0)) continue;
            if (edge_dominates(q, (uint32_t)b, guard->successors[arm], block)) best = least, found = true, *first = low;
            if (q->error) return false;
        }
    }
    return found;
}
static bool never_negative(table_query *q, xdc_ast_id id)
{
    uint64_t minimum = 0, maximum = 0;
    const size_t work = q->work < 4096 ? q->work : 4096;
    return id < q->ast.count && work && spend(q, work) && xdc_ast_unsigned_range(&q->ast, id, &minimum, &maximum, work) && maximum <= xdc_pc_width_mask(q->ast.expressions[id].type.bits) >> 1;
}
/* id = base + offset in its own width. */
static xdc_ast_id linear(const table_query *q, xdc_ast_id id, uint64_t *offset)
{
    *offset = 0;
    for (unsigned depth = 0; depth < 4 && id < q->ast.count; depth++) {
        const xdc_ast_expression *e = q->ast.expressions + id;
        uint64_t c;
        xdc_ast_id other;
        if (split_constant(&q->ast, id, XDC_IR_ADD, &c, &other)) *offset += c;
        else if (e->op == XDC_IR_SUB && e->input_count == 2 && constant(&q->ast, e->inputs[1], &c)) *offset -= c, other = e->inputs[0];
        else break;
        id = other;
    }
    return id;
}
/* The guard bounds x + c, the selector is x + d: then it lies as far above
 * d - c as x + c lies above zero (lea eax, [ecx - 1]; cmp eax, 5; the table
 * read by ecx). */
static bool shifted_guard(table_query *q, xdc_ast_id tested, xdc_ast_id selector, uint64_t *first)
{
    if (tested >= q->ast.count || selector >= q->ast.count || q->ast.expressions[tested].type.bits != q->ast.expressions[selector].type.bits) return false;
    uint64_t c, d;
    const xdc_ast_id x = linear(q, tested, &c), y = linear(q, selector, &d);
    if (c == d || q->ast.expressions[x].type.kind != XDC_IR_INTEGER || !same_value(q, x, y, 0)) return false;
    *first = (d - c) & xdc_pc_width_mask(q->ast.expressions[selector].type.bits);
    return true;
}
/* Past what leaves the low `bits` bits of a value alone. */
static xdc_ast_id low_view(const table_query *q, xdc_ast_id id, unsigned bits)
{
    const uint64_t low = xdc_pc_width_mask(bits);
    for (unsigned depth = 0; depth < 16 && id < q->ast.count; depth++) {
        const xdc_ast_expression *e = q->ast.expressions + id;
        uint64_t c;
        if (e->type.kind != XDC_IR_INTEGER) break;
        if ((e->op == XDC_IR_TRUNC || e->op == XDC_IR_ZEXT || e->op == XDC_IR_SEXT) && q->ast.expressions[e->inputs[0]].type.bits >= bits) id = e->inputs[0];
        else if (e->op == XDC_IR_INSERT && e->immediate >= bits) id = e->inputs[0];
        else if (e->op == XDC_IR_INSERT && !e->immediate && q->ast.expressions[e->inputs[1]].type.bits >= bits) id = e->inputs[1];
        else if (e->op == XDC_IR_AND || e->op == XDC_IR_OR) {
            xdc_ast_id next = XDC_IR_NONE;
            for (unsigned side = 0; side < 2 && next == XDC_IR_NONE; side++) {
                const xdc_ast_expression *o = q->ast.expressions + e->inputs[side];
                uint64_t by;
                const bool known = constant(&q->ast, e->inputs[side], &c);
                const bool above = o->op == XDC_IR_SHL && o->input_count == 2 && constant(&q->ast, o->inputs[1], &by) && by >= bits && by < o->type.bits;
                if (e->op == XDC_IR_AND ? known && (c & low) == low : above || (known && !(c & low))) next = e->inputs[side ^ 1];
            }
            if (next == XDC_IR_NONE) break;
            id = next;
        } else break;
    }
    return id;
}
/* The low `bits` bits of two values are the same: sums, products and bitwise
 * operations have low bits made of nothing but their operands' low bits. */
static bool same_low(table_query *q, xdc_ast_id a, xdc_ast_id b, unsigned bits, unsigned depth)
{
    a = low_view(q, a, bits);
    b = low_view(q, b, bits);
    if (a >= q->ast.count || b >= q->ast.count || depth > 8 || !spend(q, 1)) return false;
    const xdc_ast_expression x = q->ast.expressions[a], y = q->ast.expressions[b];
    uint64_t c, d;
    if (x.type.kind != XDC_IR_INTEGER || y.type.kind != XDC_IR_INTEGER || x.type.bits < bits || y.type.bits < bits) return false;
    if (constant(&q->ast, a, &c) && constant(&q->ast, b, &d)) return ((c ^ d) & xdc_pc_width_mask(bits)) == 0;
    if (same_value(q, a, b, 0)) return true;
    if (x.op != y.op || x.input_count != 2 || y.input_count != 2) return false;
    const bool either = x.op == XDC_IR_ADD || x.op == XDC_IR_MUL || x.op == XDC_IR_AND || x.op == XDC_IR_OR || x.op == XDC_IR_XOR;
    if (!either && x.op != XDC_IR_SUB) return false;
    return (same_low(q, x.inputs[0], y.inputs[0], bits, depth + 1) && same_low(q, x.inputs[1], y.inputs[1], bits, depth + 1)) ||
           (either && same_low(q, x.inputs[0], y.inputs[1], bits, depth + 1) && same_low(q, x.inputs[1], y.inputs[0], bits, depth + 1));
}
/* The guard tests a byte of a selector that is never larger than that byte
 * holds (and eax, 7; cmp al, 6). */
static bool narrow_guard(table_query *q, xdc_ast_id tested, xdc_ast_id selector)
{
    uint64_t minimum = 0, maximum = 0;
    if (tested >= q->ast.count || selector >= q->ast.count || q->ast.expressions[tested].type.bits >= q->ast.expressions[selector].type.bits) return false;
    const size_t work = q->work < 4096 ? q->work : 4096;
    return same_low(q, tested, selector, q->ast.expressions[tested].type.bits, 0) && work && spend(q, work) && xdc_ast_unsigned_range(&q->ast, selector, &minimum, &maximum, work) &&
           maximum <= xdc_pc_width_mask(q->ast.expressions[tested].type.bits);
}
/* The value `id` extends, when it is one: SEXT(y), ZEXT(y), or the low part of
 * an extension that still holds all of y. */
static xdc_ast_id extended(const table_query *q, xdc_ast_id id)
{
    if (id >= q->ast.count) return id;
    const xdc_ast_expression *e = q->ast.expressions + id;
    if (e->op == XDC_IR_TRUNC && e->inputs[0] < q->ast.count) {
        const xdc_ast_expression *w = q->ast.expressions + e->inputs[0];
        if ((w->op == XDC_IR_SEXT || w->op == XDC_IR_ZEXT) && q->ast.expressions[w->inputs[0]].type.bits <= e->type.bits) e = w;
    }
    return (e->op == XDC_IR_SEXT || e->op == XDC_IR_ZEXT) && q->ast.expressions[e->inputs[0]].type.kind == XDC_IR_INTEGER ? e->inputs[0] : id;
}
/* A guard on an extension of the selector, below the selector's sign bit: a
 * negative selector extends to a value past the bound under either sign, so
 * the selector itself is under it, and equals its extensions there. */
static bool extended_guard(table_query *q, xdc_ast_id tested, xdc_ast_id selector, uint64_t bound)
{
    const xdc_ast_id core = extended(q, tested);
    return core != tested && core < q->ast.count && q->ast.expressions[core].type.bits >= 8 && bound <= UINT64_C(1) << (q->ast.expressions[core].type.bits - 1) &&
           same_value(q, core, selector, 0);
}
/* The value of `id` as a function of the one narrow value `core`; false when
 * it reads anything else. */
static bool evaluate(table_query *q, unsigned char *cores, xdc_ast_id id, xdc_ast_id core, uint64_t value, uint64_t *out, unsigned depth)
{
    if (id >= q->ast.count || depth > 24) return false;
    if (!cores[id]) {
        const bool same = same_value(q, id, core, 0) || (q->ast.expressions[id].op == XDC_IR_LOAD && q->ast.expressions[id].type.bits == q->ast.expressions[core].type.bits &&
                                                         same_value(q, forwarded(q, id), forwarded(q, core), 0));
        if (q->error || id >= q->ast.count) return false;
        cores[id] = same ? 1 : 2;
    }
    if (cores[id] == 1) {
        *out = value;
        return true;
    }
    if (constant(&q->ast, id, out)) return true;
    const xdc_ast_expression e = q->ast.expressions[id];
    const unsigned bits = e.type.bits;
    if (!e.input_count || e.input_count > 2 || !bits || bits > 64 || (e.type.kind != XDC_IR_INTEGER && e.type.kind != XDC_IR_POINTER)) return false;
    const unsigned in = q->ast.expressions[e.inputs[0]].type.bits;
    uint64_t a, b = 0;
    if (!in || in > 64 || !evaluate(q, cores, e.inputs[0], core, value, &a, depth + 1) || (e.input_count == 2 && !evaluate(q, cores, e.inputs[1], core, value, &b, depth + 1))) return false;
    const int64_t x = (int64_t)(a << (64 - in)) >> (64 - in), y = (int64_t)(b << (64 - in)) >> (64 - in);
    switch (e.op) {
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT: *out = a; break;
        case XDC_IR_SEXT: *out = (uint64_t)x; break;
        case XDC_IR_ADD: *out = a + b; break;
        case XDC_IR_SUB: *out = a - b; break;
        case XDC_IR_AND: *out = a & b; break;
        case XDC_IR_OR: *out = a | b; break;
        case XDC_IR_XOR: *out = a ^ b; break;
        case XDC_IR_EQ: *out = a == b; break;
        case XDC_IR_NE: *out = a != b; break;
        case XDC_IR_ULT: *out = a < b; break;
        case XDC_IR_ULE: *out = a <= b; break;
        case XDC_IR_SLT: *out = x < y; break;
        case XDC_IR_SLE: *out = x <= y; break;
        default: return false;
    }
    *out &= xdc_pc_width_mask(bits);
    return true;
}
/* The one value of at most 16 bits an index is computed from. */
static xdc_ast_id narrow_core(const table_query *q, xdc_ast_id id, bool masked)
{
    for (unsigned depth = 0; depth < 16 && id < q->ast.count; depth++) {
        const xdc_ast_expression *e = q->ast.expressions + id;
        uint64_t unused;
        if (e->op == XDC_IR_SEXT || e->op == XDC_IR_ZEXT || (e->op == XDC_IR_TRUNC && q->ast.expressions[e->inputs[0]].type.bits <= 16)) id = e->inputs[0];
        else if ((e->op == XDC_IR_ADD || e->op == XDC_IR_SUB) && constant(&q->ast, e->inputs[1], &unused)) id = e->inputs[0];
        else if ((e->op == XDC_IR_ADD || e->op == XDC_IR_SUB) && constant(&q->ast, e->inputs[0], &unused)) id = e->inputs[1];
        else if (masked && (e->op == XDC_IR_AND || e->op == XDC_IR_OR || e->op == XDC_IR_XOR) && constant(&q->ast, e->inputs[1], &unused)) id = e->inputs[0];
        else return (e->type.bits == 8 || e->type.bits == 16) && e->type.kind == XDC_IR_INTEGER ? id : XDC_IR_NONE;
    }
    return XDC_IR_NONE;
}
/* (low | x << n) & ((1 << n) - 1) is low where low has no bits from n up:
 * what mov dl, v; xor dh, dh; leaves of DX. */
static xdc_ast_id masked_low(table_query *q, xdc_ast_id id)
{
    uint64_t mask, other;
    if (id >= q->ast.count || q->ast.expressions[id].input_count != 2 || !constant(&q->ast, q->ast.expressions[id].inputs[1], &mask)) return id;
    const xdc_ast_id joined = q->ast.expressions[id].inputs[0];
    if (q->ast.expressions[id].op == XDC_IR_INSERT && !mask && q->ast.expressions[id].type.bits == 16 && q->ast.expressions[id].immediate == 8 &&
        q->ast.expressions[q->ast.expressions[id].inputs[1]].type.bits == 8) mask = 0xff;
    else if (q->ast.expressions[id].op != XDC_IR_AND || !mask || (mask & (mask + 1))) return id;
    if (joined >= q->ast.count || q->ast.expressions[joined].op != XDC_IR_OR) return id;
    for (unsigned i = 0; i < 2; i++) {
        const xdc_ast_id low = q->ast.expressions[joined].inputs[i], high = q->ast.expressions[joined].inputs[i ^ 1];
        if (low >= q->ast.count || high >= q->ast.count) return id;
        const xdc_ast_expression *l = q->ast.expressions + low, *h = q->ast.expressions + high;
        if (h->op != XDC_IR_SHL || !constant(&q->ast, h->inputs[1], &other) || other >= 64 || mask >> other) continue;
        if ((l->op == XDC_IR_ZEXT && !(xdc_pc_width_mask(q->ast.expressions[l->inputs[0]].type.bits) & ~mask)) ||
            (l->op == XDC_IR_AND && constant(&q->ast, l->inputs[1], &other) && !(other & ~mask))) {
            /* The AND of the byte itself is the value the program computed. */
            const xdc_ast_id wide = l->inputs[0];
            const xdc_ast_id byte = l->op == XDC_IR_AND && other < 256 && wide < q->ast.count && q->ast.expressions[wide].op == XDC_IR_ZEXT ? q->ast.expressions[wide].inputs[0] : XDC_IR_NONE;
            for (size_t k = 0; byte < q->ast.count && q->ast.expressions[byte].type.bits == 8 && k < q->g->node_count; k++) {
                const xdc_ir_node *n = q->g->nodes + k;
                uint64_t kept;
                if (n->op != XDC_IR_AND || n->type.bits != 8 || n->replacement != XDC_IR_NONE || n->block == XDC_IR_NONE || !spend(q, 1)) continue;
                const xdc_ast_id value = xdc_ast_value(&q->ast, (xdc_ir_id)k);
                if (value < q->ast.count && q->ast.expressions[value].op == XDC_IR_AND && q->ast.expressions[value].inputs[0] == byte && constant(&q->ast, q->ast.expressions[value].inputs[1], &kept) && kept == other)
                    return value;
            }
            return low;
        }
    }
    return id;
}
/* Every branch that lets control come to the dispatch only one way, and whose
 * condition reads nothing but the narrow value the index is made of: try all
 * its values. Those that pass all of them give the index its range. */
static bool every_value(table_query *q, xdc_ast_id index, bool is_signed, bool masked, unsigned *count, uint64_t *first)
{
    const xdc_ir_graph *g = q->g;
    const xdc_ast_id core = narrow_core(q, index, masked);
    if (core == XDC_IR_NONE) return false;
    xdc_ast_id tests[8];
    unsigned test_count = 0;
    /* Conditions are built first: they may add expressions. */
    for (size_t b = 0; b < g->block_count && test_count < 8; b++) {
        if (!spend(q, 1)) return false;
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_BRANCH || block->successor_count != 2 || block->successors[0] == block->successors[1] ||
            !xdc_ir_dominates(g, (uint32_t)b, q->dispatch) || !xdc_ir_dominates(g, (uint32_t)b, q->load_block))
            continue;
        for (unsigned arm = 0; arm < 2; arm++) {
            if (!edge_dominates(q, (uint32_t)b, block->successors[arm], q->dispatch) || !edge_dominates(q, (uint32_t)b, block->successors[arm], q->load_block)) {
                if (q->error) return false;
                continue;
            }
            const xdc_ast_id condition = xdc_ast_condition(&q->ast, block->condition, arm != 0);
            if (condition < q->ast.count) tests[test_count++] = condition;
            break;
        }
    }
    const size_t room = q->ast.count + 4096;
    unsigned char *cores = calloc(room, 1);
    if (!cores) return fail(q, "jump-table proof allocation");
    uint64_t v;
    unsigned kept = 0;
    bool ok = evaluate(q, cores, index, core, 0, &v, 0);
    for (unsigned k = 0; ok && k < test_count; k++)
        if (evaluate(q, cores, tests[k], core, 0, &v, 0)) tests[kept++] = tests[k];
        else if (q->error) ok = false;
    ok = ok && kept && q->ast.count <= room;
    const unsigned bits = ok ? q->ast.expressions[core].type.bits : 0;
    const uint64_t mask = ok ? xdc_pc_width_mask(q->ast.expressions[index].type.bits) : 0;
    ok = ok && spend(q, (size_t)1 << bits);
    /* The index reads as its extension to the address does. */
    int64_t low = INT64_MAX, high = INT64_MIN;
    for (uint64_t value = 0; ok && value < UINT64_C(1) << bits; value++) {
        bool passes = true;
        for (unsigned k = 0; ok && passes && k < kept; k++) {
            ok = evaluate(q, cores, tests[k], core, value, &v, 0);
            passes = v != 0;
        }
        if (!ok || !passes) continue;
        ok = evaluate(q, cores, index, core, value, &v, 0);
        const int64_t s = is_signed && (v & (mask ^ mask >> 1)) ? (int64_t)(v | ~mask) : (int64_t)v;
        if (s < low) low = s;
        if (s > high) high = s;
    }
    free(cores);
    if (!ok || low > high || (uint64_t)high - (uint64_t)low >= XDC_JUMPTABLE_MAX_CASES) return false;
    *first = (uint64_t)low & mask;
    *count = (unsigned)(high - low) + 1;
    return true;
}
/* SUB limit, lo; SBB zero, hi. The no-borrow edge requires both
 * hi < 1 and (limit < lo) <= (0 - hi). Substituting hi = 0 leaves
 * lo <= limit. Keep the high-word test in the actual control flow. */
xdc_ast_expression xdc_jumptable_borrow_bound(const xdc_ast *ast, xdc_ast_expression condition, xdc_ast_id *high)
{
    if (condition.op != XDC_IR_AND || condition.input_count != 2 || condition.type.bits != 1) return condition;
    for (unsigned i = 0; i < 2; ++i) {
        const xdc_ast_expression *hi = ast->expressions + condition.inputs[i], *lo = ast->expressions + condition.inputs[i ^ 1];
        uint64_t limit;
        if (hi->op != XDC_IR_ULT || lo->op != XDC_IR_ULE || !constant(ast, hi->inputs[1], &limit) || limit != 1) continue;
        const xdc_ast_expression *word = ast->expressions + lo->inputs[1], *bit = ast->expressions + lo->inputs[0];
        if (word->op != XDC_IR_SUB || !constant(ast, word->inputs[0], &limit) || limit ||
            word->inputs[1] != hi->inputs[0] || bit->op != XDC_IR_ZEXT) continue;
        xdc_ast_expression cmp = ast->expressions[bit->inputs[0]];
        if (cmp.op != XDC_IR_ULT || !constant(ast, cmp.inputs[0], &limit)) continue;
        cmp.op = XDC_IR_ULE;
        const xdc_ast_id value = cmp.inputs[1];
        cmp.inputs[1] = cmp.inputs[0];
        cmp.inputs[0] = value;
        if (high) *high = hi->inputs[0];
        return cmp;
    }
    return condition;
}
static bool find_guard(table_query *q, xdc_ast_id selector, unsigned *count, uint64_t *first, uint32_t *guard, uint32_t *fallback)
{
    *first = 0;
    const xdc_ir_graph *g = q->g;
    /* Block dominance is only a fast prefilter. Where a branch is
     * impossible, test reachability without the chosen guard edge. */
    bool impossible = false;
    for (size_t b = 0; !impossible && b < g->block_count; ++b)
        impossible = g->blocks[b].reachable && xdc_jumptable_false_branch(g, g->blocks + b);
    for (size_t b = 0; b < g->block_count; b++) {
        if (!spend(q, 1)) return false;
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_BRANCH || block->successor_count != 2 || block->successors[0] == block->successors[1] ||
            (!impossible && !xdc_ir_dominates(g, (uint32_t)b, q->dispatch)))
            continue;
        for (unsigned arm = 0; arm < 2; arm++) {
            xdc_ast_id condition = xdc_ast_condition(&q->ast, block->condition, arm != 0);
            if (condition >= q->ast.count) return false;
            const xdc_ast_expression e = xdc_jumptable_borrow_bound(&q->ast, q->ast.expressions[condition], NULL);
            uint64_t bound, low = 0, shift = 0;
            const xdc_ast_id tested = e.input_count == 2 ? e.inputs[0] : XDC_IR_NONE;
            const bool is_signed = e.op == XDC_IR_SLT || e.op == XDC_IR_SLE, inclusive = e.op == XDC_IR_ULE || e.op == XDC_IR_SLE;
            if ((!is_signed && e.op != XDC_IR_ULT && e.op != XDC_IR_ULE) || !constant(&q->ast, e.inputs[1], &bound)) continue;
            const uint64_t mask = xdc_pc_width_mask(q->ast.expressions[tested].type.bits);
            /* A signed upper bound is one beside a lower one: a branch's, or
             * zero where the tested value never has its sign bit set. */
            if (is_signed && (bound > mask >> 1 || (!never_negative(q, tested) && !lower_bound(q, tested, (uint32_t)b, &low)) || (low <= mask >> 1 && bound < low))) {
                if (q->error) return false;
                continue;
            }
            if (inclusive && bound == UINT64_MAX) continue;
            bound = (bound + inclusive - low) & (low ? mask : UINT64_MAX);
            if (!bound || bound > XDC_JUMPTABLE_MAX_CASES) continue;
            if (!same_value(q, tested, selector, 0) && !same_value(q, forwarded(q, tested), forwarded(q, selector), 0) && !shifted_guard(q, tested, selector, &shift) &&
                (is_signed || (!narrow_guard(q, tested, selector) && !extended_guard(q, tested, selector, bound))))
                continue;
            if (edge_dominates(q, (uint32_t)b, block->successors[arm], q->dispatch) && edge_dominates(q, (uint32_t)b, block->successors[arm], q->load_block)) {
                *count = (unsigned)bound;
                *first = (low + shift) & xdc_pc_width_mask(q->ast.expressions[selector].type.bits);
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
    /* The field displacement may be added before the table base. */
    uint64_t offset;
    while (split_constant(&q->ast, scaled, XDC_IR_ADD, &offset, &scaled)) {
        if (!spend(q, 1)) return false;
        *base = (*base + offset) & xdc_pc_width_mask(q->ast.expressions[address].type.bits);
    }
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
/* A compiler may omit the check for an unreachable default. Restrict
 * this assumption to an unguarded dispatch immediately followed by its
 * cases. A region boundary or padding must separate the final entry
 * from other data. Never truncate a table at an unknown code address. */
static unsigned local_extent(table_query *q, const xxdecompiler_pseudoc_readonly *regions, size_t count, uint64_t base, uint64_t next, uint64_t end)
{
    if (!next || next >= end || (base & 3) || !spend(q, q->g->block_count)) return 0;
    for (size_t i = 0; i < q->g->block_count; ++i) {
        const xdc_ir_block *b = q->g->blocks + i;
        if (i != q->dispatch && b->reachable && b->terminator == XDC_IR_BRANCH && xdc_ir_dominates(q->g, (uint32_t)i, q->dispatch)) return 0;
    }
    for (size_t r = 0; r < count; ++r) {
        if (base < regions[r].address || base - regions[r].address >= regions[r].size) continue;
        const size_t available = regions[r].size - (size_t)(base - regions[r].address);
        bool first = false, another = false;
        for (unsigned n = 0; n <= 128; ++n) {
            uint64_t value = 0;
            if (n * 4 != available && base + n * 4 != end && (n * 4 + 4 > available || !read_element(q, regions, count, base + n * 4, 4, &value))) return 0;
            if (!value || value == UINT32_C(0xcccccccc)) return n >= 4 && first && another ? n : 0;
            if (value < next || value >= end || (base >= next && value >= base)) return 0;
            if (value == next) first = true;
            else another = true;
        }
    }
    return 0;
}
static bool recover(const xdc_ir_graph *g, uint32_t dispatch, xdc_ir_id target, const xxdecompiler_pseudoc_readonly *regions, size_t region_count, size_t limit,
                    bool signature_probe, uint64_t next, uint64_t end, xdc_jumptable_proof *out)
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
        q.error = !relative && stride > address_bits / 8 && !(stride % (address_bits / 8))
                      ? "jump-table stride larger than a pointer"
                      : "jump-table stride differs from element size";
        goto done;
    }
    bool extended_index = false;
    for (; index < q.ast.count && q.ast.expressions[index].op == XDC_IR_ZEXT; extended_index = true) index = q.ast.expressions[index].inputs[0];
    {
        /* A bound on the whole index is tighter than what its low byte can hold. */
        const xdc_ast_id low = masked_low(&q, index);
        unsigned count;
        uint64_t first;
        uint32_t guard;
        uint32_t other;
        if (low != index && !find_guard(&q, index, &count, &first, &guard, &other)) {
            if (q.error) goto done;
            index = low;
        }
    }
    for (; index < q.ast.count && q.ast.expressions[index].op == XDC_IR_ZEXT; extended_index = true) index = q.ast.expressions[index].inputs[0];
    /* Borland reads the byte table into the low byte of the index it guarded
     * (mov al, [eax + map]): what stays above it is zero below a bound of 256. */
    xdc_ast_id above = XDC_IR_NONE;
    bool whole_index = false;
    if (index < q.ast.count && q.ast.expressions[index].op == XDC_IR_INSERT && !q.ast.expressions[index].immediate) {
        above = q.ast.expressions[index].inputs[0];
        index = q.ast.expressions[index].inputs[1];
    }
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
            if (above != XDC_IR_NONE && same_value(&q, above, index, 0)) above = XDC_IR_NONE, whole_index = true;
            extended_index = false;
            for (; index < q.ast.count && q.ast.expressions[index].op == XDC_IR_ZEXT; extended_index = true) index = q.ast.expressions[index].inputs[0];
        } else q.error = NULL;
    }
    if (above != XDC_IR_NONE) {
        q.error = "jump-table index keeps bits of another value";
        goto done;
    }
    /* Below a guard far under its sign bit, a sign-extended index is itself. */
    bool sign_extended = false;
    if (index < q.ast.count && q.ast.expressions[index].op == XDC_IR_SEXT && q.ast.expressions[q.ast.expressions[index].inputs[0]].type.bits >= 8) {
        index = q.ast.expressions[index].inputs[0];
        sign_extended = true;
    }
    if (index >= q.ast.count || q.ast.expressions[index].type.kind != XDC_IR_INTEGER) goto done;
    /* Retain an existing guarding-edge proof first: its bound can be tighter
     * than a global mask/range and need fewer mapped elements. Otherwise a
     * global unsigned interval can replace the missing guard. Definedness is
     * checked separately, including after a non-emitting signature probe. */
    const uint64_t index_mask = xdc_pc_width_mask(q.ast.expressions[index].type.bits);
    if (!find_guard(&q, index, &out->count, &out->first, &out->guard, &out->default_block) && !every_value(&q, index, !extended_index, false, &out->count, &out->first) &&
        (q.error || !every_value(&q, index, !extended_index, true, &out->count, &out->first))) {
        if (q.error) goto done;
        if (sign_extended) {
            q.error = "sign-extended table index has no dominating unsigned bound";
            goto done;
        }
        uint64_t minimum = 0, maximum = 0;
        size_t range_work = q.work < 4096 ? q.work : 4096;
        bool intrinsic = range_work && spend(&q, range_work) && xdc_ast_unsigned_range(&q.ast, index, &minimum, &maximum, range_work) && minimum == 0 &&
                         maximum < XDC_JUMPTABLE_MAX_CASES;
        if (intrinsic) out->count = (unsigned)maximum + 1;
        else {
            if (next && address_bits == 32 && !mapped && !relative && !subtracted && stride == 4 && !q.error)
                out->count = local_extent(&q, regions, region_count, base, next, end);
            if (!out->count) {
                q.error = "unsigned table bound does not dominate dispatch and has no intrinsic range";
                goto done;
            }
            out->assumed = true;
        }
    }
    /* The indices are out->first and the count - 1 after it. Extended to the
     * address they still follow each other only when none of them passes the
     * width's end (for a sign extension, its greatest signed value). */
    uint64_t before = out->first;
    if (sign_extended) {
        const uint64_t top = index_mask >> 1;
        if (out->count - 1 > ((top - out->first) & index_mask)) {
            q.error = "sign-extended table index has no dominating unsigned bound";
            goto done;
        }
        if (out->first > top) before |= ~index_mask;
    } else if (q.ast.expressions[index].type.bits != address_bits && out->count - 1 > index_mask - out->first) {
        q.error = "table index wraps below its bound";
        goto done;
    }
    if (whole_index && (out->first > 256 || out->first + out->count > 256)) {
        q.error = "jump-table index keeps bits of another value";
        goto done;
    }
    out->selector = selector_source(&q, slice, index);
    if (out->selector == XDC_IR_NONE || (!signature_probe && g->nodes[out->selector].facts.defined != xdc_pc_width_mask(g->nodes[out->selector].type.bits))) {
        q.error = "table selector is not a fully defined dominating SSA value";
        goto done;
    }
    uint64_t selected[XDC_JUMPTABLE_MAX_CASES];
    out->entries = out->count;
    if (out->first) {
        /* The table begins at the first index, and does not wrap from there on. */
        uint64_t *start = mapped ? &index_base : &base;
        *start = (*start + before * (mapped ? 1 : stride)) & xdc_pc_width_mask(address_bits);
    }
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
    return recover(g, dispatch, target, regions, region_count, limit, false, 0, 0, out);
}
bool xdc_jumptable_recover_probe(const xdc_ir_graph *g, uint32_t dispatch, xdc_ir_id target, const xxdecompiler_pseudoc_readonly *regions, size_t region_count,
                                 size_t limit, xdc_jumptable_proof *out)
{
    return recover(g, dispatch, target, regions, region_count, limit, true, 0, 0, out);
}
bool xdc_jumptable_display_x86(const xdc_ir_graph *g, uint32_t dispatch, xdc_ir_id target, const xxdecompiler_pseudoc_readonly *regions, size_t region_count,
                               bool signature_probe, uint64_t next, uint64_t end, xdc_jumptable_proof *out)
{
    return recover(g, dispatch, target, regions, region_count, 0, signature_probe, next, end, out);
}
