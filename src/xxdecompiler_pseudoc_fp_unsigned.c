/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_fp_unsigned.h"
#include "xxdecompiler_pseudoc_ast.h"
#include <stdlib.h>
#include <string.h>
typedef struct proof {
    xdc_ir_graph *g;
    xdc_ast ast;
    xdc_flow flow;
    unsigned char *members, *seen;
    xdc_ir_id *queue;
    size_t work;
    const char *error;
    uint32_t branch, join;
    xdc_ir_id low, high, add, low_arg, after_low, after_high, after_add, u, state;
} proof;
static bool charge(proof *p, size_t n)
{
    if (n > p->work) {
        p->error = "unsigned FP recovery work limit exceeded";
        return false;
    }
    p->work -= n;
    return true;
}
static bool fp(xdc_ir_op op)
{
    return xdc_ir_is_fp_operation(op);
}
static bool arm(proof *p, uint32_t block, unsigned tag, xdc_ir_id ops[3], size_t *count)
{
    const xdc_ir_graph *g = p->g;
    *count = 0;
    for (size_t steps = 0; block != p->join; steps++) {
        if (!charge(p, 1) || steps >= g->block_count || block >= g->block_count || p->members[block]) return false;
        const xdc_ir_block *b = g->blocks + block;
        if (!xdc_ir_dominates(g, p->branch, block) || b->predecessor_count != 1 || b->terminator != XDC_IR_JUMP || b->successor_count != 1) return false;
        p->members[block] = (unsigned char)tag;
        for (size_t i = 0; i < g->node_count; i++) {
            if (!charge(p, 1)) return false;
            const xdc_ir_node *n = g->nodes + i;
            if (n->block != block) continue;
            if (fp(n->op)) {
                if (*count == 3) return false;
                ops[(*count)++] = (xdc_ir_id)i;
            } else if (n->effects || n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || n->op == XDC_IR_FP_STATE_CLOBBER) return false;
        }
        block = b->successors[0];
    }
    return true;
}
static bool is_constant(proof *p, xdc_ast_id id, uint64_t value)
{
    return id < p->ast.count && p->ast.expressions[id].op == XDC_IR_CONSTANT && p->ast.expressions[id].immediate == value;
}
static bool same_low_bit(proof *p, xdc_ast_id left, xdc_ast_id right)
{
    if (!charge(p, 1)) return false;
    xdc_ast_id l = xdc_ast_narrow(&p->ast, left, 1), r = xdc_ast_narrow(&p->ast, right, 1);
    return l != XDC_IR_NONE && l == r;
}
/* This proves the complete expression is 0 or 1, as well as its low-bit
 * identity. Sign extending a one-bit value would produce all ones and must
 * not be mistaken for the unsigned sticky bit. */
static bool low_bit(proof *p, xdc_ast_id id, xdc_ast_id u, unsigned depth)
{
    if (depth > 128 || !charge(p, 1) || id >= p->ast.count) return false;
    xdc_ast_expression e = p->ast.expressions[id];
    xdc_ast_id base = XDC_IR_NONE;
    if (e.op == XDC_IR_COPY || e.op == XDC_IR_ZEXT || e.op == XDC_IR_TRUNC) {
        if (e.op == XDC_IR_TRUNC && e.type.bits == 1) return same_low_bit(p, e.inputs[0], u);
        return low_bit(p, e.inputs[0], u, depth + 1);
    }
    if (e.op == XDC_IR_SEXT) return p->ast.expressions[e.inputs[0]].type.bits > 1 && low_bit(p, e.inputs[0], u, depth + 1);
    if (e.op == XDC_IR_AND) {
        if (is_constant(p, e.inputs[1], 1)) base = e.inputs[0];
        else if (is_constant(p, e.inputs[0], 1)) base = e.inputs[1];
    } else if (e.op == XDC_IR_EXTRACT && !e.immediate && e.type.bits == 1) base = e.inputs[0];
    return base != XDC_IR_NONE && same_low_bit(p, base, u);
}
static bool reduced(proof *p, xdc_ast_id id, xdc_ast_id u)
{
    if (id >= p->ast.count) return false;
    xdc_ast_expression e = p->ast.expressions[id];
    if (e.op != XDC_IR_OR || e.type.bits != 64) return false;
    for (unsigned order = 0; order < 2; order++) {
        xdc_ast_expression half = p->ast.expressions[e.inputs[order]];
        if (half.op == XDC_IR_LSHR && half.type.bits == 64 && half.inputs[0] == u && is_constant(p, half.inputs[1], 1) && low_bit(p, e.inputs[1 - order], u, 0))
            return true;
    }
    return false;
}
/* Return 1 if true means high unsigned half, -1 for its complement, 0 if
 * the branch does not establish precisely that partition of the same u. */
static int high_condition(proof *p, xdc_ast_id id, xdc_ast_id u, unsigned depth)
{
    if (depth > 32 || !charge(p, 1) || id >= p->ast.count) return 0;
    xdc_ast_expression e = p->ast.expressions[id];
    if (e.op == XDC_AST_NOT) return -high_condition(p, e.inputs[0], u, depth + 1);
    if (e.op == XDC_IR_EXTRACT && e.type.bits == 1 && e.immediate == 63 && e.inputs[0] == u) return 1;
    if (e.op == XDC_IR_SLT && e.inputs[0] == u && is_constant(p, e.inputs[1], 0)) return 1;
    if (e.op == XDC_IR_ULT && e.inputs[0] == u && is_constant(p, e.inputs[1], UINT64_C(1) << 63)) return -1;
    if (e.op == XDC_IR_ULE && e.inputs[1] == u && is_constant(p, e.inputs[0], UINT64_C(1) << 63)) return 1;
    if (e.op == XDC_IR_EQ || e.op == XDC_IR_NE)
        for (unsigned i = 0; i < 2; i++) {
            if (is_constant(p, e.inputs[i], 0)) return (e.op == XDC_IR_EQ ? -1 : 1) * high_condition(p, e.inputs[1 - i], u, depth + 1);
            if (is_constant(p, e.inputs[i], 1)) return (e.op == XDC_IR_EQ ? 1 : -1) * high_condition(p, e.inputs[1 - i], u, depth + 1);
        }
    return 0;
}
static xdc_ir_id after(proof *p, xdc_ir_id operation)
{
    xdc_ir_id found = XDC_IR_NONE;
    for (size_t i = 0; i < p->g->node_count; i++) {
        if (!charge(p, 1)) return XDC_IR_NONE;
        const xdc_ir_node *n = p->g->nodes + i;
        if (n->op == XDC_IR_FP_STATE_AFTER && n->input_count == 2 && n->inputs[1] == operation) {
            if (found != XDC_IR_NONE || n->block != p->g->nodes[operation].block) return XDC_IR_NONE;
            found = (xdc_ir_id)i;
        }
    }
    return found;
}
static bool leaf(proof *p, xdc_ir_id value, xdc_ir_id expected)
{
    xdc_ast_id id = xdc_ast_value(&p->ast, value);
    return id < p->ast.count && p->ast.expressions[id].op == XDC_AST_LEAF && p->ast.expressions[id].source == expected;
}
static bool enqueue(proof *p, xdc_ir_id value, size_t *tail)
{
    if (value >= p->g->node_count) return false;
    if (!p->seen[value] && p->g->nodes[value].type.kind != XDC_IR_MEMORY) {
        p->seen[value] = 1;
        p->queue[(*tail)++] = value;
    }
    return true;
}
static bool no_half_observer(proof *p)
{
    const xdc_ir_graph *g = p->g;
    size_t head = 0, tail = 0;
    memset(p->seen, 0, g->node_count);
    for (size_t i = 0; i < g->node_count; i++) {
        if (!charge(p, 1)) return false;
        const xdc_ir_node *n = g->nodes + i;
        if (n->block != XDC_IR_NONE && !g->blocks[n->block].reachable) continue;
        if (i == p->add) continue;
        if (n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || fp(n->op))
            for (size_t a = 1; a < n->input_count; a++)
                if (!enqueue(p, n->inputs[a], &tail)) return false;
    }
    for (size_t i = 0; i < g->block_count; i++)
        if (g->blocks[i].reachable) {
            const xdc_ir_block *b = g->blocks + i;
            if (b->condition != XDC_IR_NONE && !enqueue(p, b->condition, &tail)) return false;
            if (b->result != XDC_IR_NONE && !enqueue(p, b->result, &tail)) return false;
        }
    for (size_t i = 0; i < g->call_summary_count; i++)
        for (size_t j = 0; j < g->call_summaries[i].write_count; j++) {
            const xdc_ir_call_write *w = g->call_summaries[i].writes + j;
            if (!enqueue(p, w->address, &tail) || !enqueue(p, w->value, &tail)) return false;
        }
    while (head < tail) {
        if (!charge(p, 1)) return false;
        xdc_ir_id id = p->queue[head++];
        if (id == p->high) return false;
        if (id == p->add) continue;
        const xdc_ir_node *n = g->nodes + id;
        for (size_t a = 0; a < n->input_count; a++)
            if (!enqueue(p, n->inputs[a], &tail)) return false;
    }
    return true;
}
static bool candidate(proof *p, unsigned fp_variable)
{
    const xdc_ir_graph *g = p->g;
    const xdc_ir_block *b = g->blocks + p->branch;
    p->join = xdc_flow_join(&p->flow, p->branch);
    if (p->join == XDC_IR_NONE || g->blocks[p->join].predecessor_count != 2) return false;
    memset(p->members, 0, g->block_count);
    xdc_ir_id ops[2][3];
    size_t counts[2];
    if (!arm(p, b->successors[0], 1, ops[0], counts) || !arm(p, b->successors[1], 2, ops[1], counts + 1)) return false;
    unsigned low = counts[0] == 1 ? 0 : 1, high = 1 - low;
    if (counts[low] != 1 || counts[high] != 2) return false;
    p->low = ops[low][0];
    p->high = ops[high][0];
    p->add = ops[high][1];
    const xdc_ir_node *l = g->nodes + p->low, *h = g->nodes + p->high, *a = g->nodes + p->add;
    if (l->op != XDC_IR_FP_I_TO_F || h->op != XDC_IR_FP_I_TO_F || a->op != XDC_IR_FP_ADD || l->type.bits != h->type.bits || l->type.bits != a->type.bits ||
        (l->type.bits != 32 && l->type.bits != 64))
        return false;
    p->low_arg = l->inputs[1];
    const xdc_ir_node *arg = g->nodes + p->low_arg;
    if (arg->op != XDC_IR_COPY || arg->input_count != 1 || arg->type.bits != 64 || arg->block >= g->block_count || p->members[arg->block] != low + 1 ||
        p->low_arg >= p->low)
        return false;
    p->u = xdc_ir_resolve(g, arg->inputs[0]);
    if (p->u >= g->node_count || g->nodes[p->u].type.kind != XDC_IR_INTEGER || g->nodes[p->u].type.bits != 64 || g->nodes[p->u].facts.defined != UINT64_MAX ||
        g->nodes[h->inputs[1]].type.bits != 64)
        return false;
    uint32_t definition = g->nodes[p->u].block;
    if (definition != XDC_IR_NONE && !xdc_ir_dominates(g, definition, p->branch)) return false;
    xdc_ast_id u = xdc_ast_value(&p->ast, p->u), reduction = xdc_ast_value(&p->ast, h->inputs[1]);
    int orientation = high_condition(p, xdc_ast_condition(&p->ast, b->condition, false), u, 0);
    if (!orientation || (orientation > 0 ? 0u : 1u) != high || !reduced(p, reduction, u) || !leaf(p, a->inputs[1], p->high) || !leaf(p, a->inputs[2], p->high))
        return false;
    p->after_low = after(p, p->low);
    p->after_high = after(p, p->high);
    p->after_add = after(p, p->add);
    if (p->after_low == XDC_IR_NONE || p->after_high == XDC_IR_NONE || p->after_add == XDC_IR_NONE) return false;
    p->state = xdc_ir_resolve(g, b->output[fp_variable]);
    if (xdc_ir_resolve(g, l->inputs[0]) != p->state || xdc_ir_resolve(g, h->inputs[0]) != p->state || xdc_ir_resolve(g, a->inputs[0]) != xdc_ir_resolve(g, p->after_high))
        return false;
    /* The retagged carrier must not impose a different signed source type on
     * an unrelated conversion. It has no architectural value of its own. */
    for (size_t i = 0; i < g->node_count; i++)
        for (size_t j = 0; j < g->nodes[i].input_count; j++) {
            if (!charge(p, 1)) return false;
            if (g->nodes[i].inputs[j] == p->low_arg && i != p->low) return false;
        }
    return no_half_observer(p);
}
static void copy_node(xdc_ir_node *n, xdc_ir_id value)
{
    /* Every replaced node already owns at least one operand slot. */
    n->op = XDC_IR_COPY;
    n->inputs[0] = value;
    n->input_count = 1;
    n->effects = 0;
    n->immediate = 0;
}
static void rewrite(proof *p, unsigned fp_variable)
{
    xdc_ir_graph *g = p->g;
    xdc_ir_node *arg = g->nodes + p->low_arg;
    arg->block = p->branch;
    arg->type.is_signed = false;
    arg->inputs[0] = p->u;
    xdc_ir_node *low = g->nodes + p->low;
    low->op = XDC_IR_FP_U_TO_F;
    low->block = p->branch;
    low->inputs[0] = p->state;
    xdc_ir_node *state = g->nodes + p->after_low;
    state->block = p->branch;
    state->inputs[0] = p->state;
    copy_node(g->nodes + p->add, p->low);
    copy_node(g->nodes + p->after_high, p->after_low);
    copy_node(g->nodes + p->after_add, p->after_low);
    xdc_ir_node *half = g->nodes + p->high;
    free(half->inputs);
    half->inputs = NULL;
    half->input_count = 0;
    half->op = XDC_IR_UNDEFINED;
    half->effects = 0;
    half->immediate = 0;
    g->blocks[p->branch].output[fp_variable] = p->after_low;
}
bool xdc_fp_unsigned_canonicalize(xdc_ir_graph *g, unsigned fp_variable, size_t limit, size_t *matches, const char **error)
{
    if (matches) *matches = 0;
    if (error) *error = NULL;
    if (!g || !g->finalized || g->error || fp_variable >= g->variable_count || g->variable_bits[fp_variable]) {
        if (error) *error = "unsigned FP recovery requires an analyzed graph and FP variable";
        return false;
    }
    proof p = {0};
    p.g = g;
    p.work = limit ? limit : 10000000;
    /* Both arms must convert a signed integer and one must add. Avoid
     * constructing an AST and flow tables per branch on integer graphs. */
    size_t conversions = 0;
    bool addition = false;
    for (size_t i = 0; i < g->node_count; ++i) {
        conversions += g->nodes[i].op == XDC_IR_FP_I_TO_F;
        addition |= g->nodes[i].op == XDC_IR_FP_ADD;
        if (conversions >= 2 && addition) break;
    }
    if (conversions < 2 || !addition) {
        if (charge(&p, g->block_count)) return true;
        if (error) *error = p.error;
        return false;
    }
    p.members = calloc(g->block_count, 1);
    p.seen = calloc(g->node_count, 1);
    p.queue = malloc(g->node_count * sizeof(*p.queue));
    bool ok = p.members && p.seen && p.queue;
    if (!ok) p.error = "unsigned FP recovery allocation failed";
    for (size_t branch = 0; ok && branch < g->block_count; branch++) {
        if (!charge(&p, 1)) {
            ok = false;
            break;
        }
        if (!g->blocks[branch].reachable || g->blocks[branch].terminator != XDC_IR_BRANCH || g->blocks[branch].successor_count != 2) continue;
        p.branch = (uint32_t)branch;
        ok = xdc_ast_init(&p.ast, g, 100000) && xdc_flow_init(&p.flow, g, p.work);
        bool match = ok && candidate(&p, fp_variable);
        if (p.ast.error || p.flow.error || p.error) {
            p.error = p.error ? p.error : p.ast.error ? p.ast.error : p.flow.error;
            ok = false;
        }
        xdc_ast_free(&p.ast);
        xdc_flow_free(&p.flow);
        if (ok && match) {
            rewrite(&p, fp_variable);
            ok = xdc_ir_refresh(g);
            if (!ok) p.error = g->error;
            if (ok && matches) (*matches)++;
        }
    }
    if (!ok && error) *error = p.error ? p.error : "unsigned FP recovery failed";
    free(p.members);
    free(p.seen);
    free(p.queue);
    return ok;
}
