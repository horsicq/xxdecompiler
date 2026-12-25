/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_fp_coalesce.h"
#include <stdlib.h>
#include <string.h>
#define COALESCE_MAX 128
static bool spend(size_t *work, size_t count)
{
    if (count > *work) return false;
    *work -= count;
    return true;
}
static bool uses_ast(const xdc_ast *ast, xdc_ast_id id, const unsigned char *index, unsigned char *uses, size_t *work, unsigned depth)
{
    if (!spend(work, 1) || depth > 512 || id >= ast->count) return false;
    const xdc_ast_expression *e = ast->expressions + id;
    if (e->op == XDC_AST_LEAF) {
        if (e->source >= ast->graph->node_count) return false;
        if (index[e->source] != 255) uses[index[e->source]] = 1;
        return true;
    }
    /* Loads are materialized during this phase. Their address is used at
     * the load statement, not again where the loaded scalar is consumed. */
    if (e->op == XDC_IR_LOAD) return true;
    for (unsigned i = 0; i < e->input_count; i++)
        if (!uses_ast(ast, e->inputs[i], index, uses, work, depth + 1)) return false;
    return true;
}
static xdc_ast_id edge_ast(xdc_ast *ast, xdc_flow *flow, uint32_t from, uint32_t to, xdc_ir_id value, xdc_ir_type local)
{
    xdc_ast_id id = xdc_ast_value_on_edge(ast, flow, from, to, value);
    if (id != XDC_IR_NONE && local.bits && local.bits < ast->expressions[id].type.bits) id = xdc_ast_narrow(ast, id, local.bits);
    if (id != XDC_IR_NONE && local.kind == XDC_IR_FLOAT && ast->expressions[id].type.kind != XDC_IR_FLOAT) id = xdc_ast_reinterpret(ast, id, local);
    return id;
}
bool xdc_fp_coalesce(const xdc_ir_graph *g, xdc_ast *ast, xdc_flow *flow, const unsigned char *needed, const xdc_ir_type *locals, xdc_ir_id *groups, size_t limit,
                     const char **error)
{
    if (error) *error = NULL;
    if (!g || !g->finalized || g->error || !ast || ast->graph != g || ast->error || !flow || flow->graph != g || flow->error || !needed || !locals || !groups) {
        if (error) *error = "invalid floating storage coalescing input";
        return false;
    }
    size_t work = limit ? limit : 1000000, count = 0;
    bool ok = true;
    xdc_ir_id values[COALESCE_MAX], selected[COALESCE_MAX];
    xdc_ir_type types[COALESCE_MAX];
    if (g->block_count > 8192 || !spend(&work, g->node_count)) return true;
    for (size_t i = 0; i < g->node_count; i++)
        if (needed[i]) {
            const xdc_ir_node *n = g->nodes + i;
            xdc_ir_type type = n->op == XDC_IR_PHI ? locals[i] : n->type;
            if ((n->op != XDC_IR_PHI && !xdc_ir_is_fp_operation(n->op)) || type.kind != XDC_IR_FLOAT || (type.bits != 32 && type.bits != 64) || n->block == XDC_IR_NONE ||
                !g->blocks[n->block].reachable)
                continue;
            if (count == COALESCE_MAX || groups[i] != i) return true;
            values[count] = selected[count] = (xdc_ir_id)i;
            types[count++] = type;
        }
    if (!count) return true;
    unsigned char *index = malloc(g->node_count), *uses = calloc(g->block_count, count), *live = calloc(g->block_count, 1), *conflict = calloc(count, count),
                  *copies = calloc(count, count);
    uint32_t *queue = malloc(g->block_count * sizeof(*queue)), *degree = calloc(g->block_count, sizeof(*degree));
    if (!index || !uses || !live || !conflict || !copies || !queue || !degree) goto done;
    memset(index, 255, g->node_count);
    for (size_t i = 0; i < count; i++) index[values[i]] = (unsigned char)i;
    /* Cycles are conservatively left to the existing loop coalescer. */
    size_t head = 0, tail = 0, reachable = 0;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (!spend(&work, 1 + g->blocks[b].successor_count)) goto done;
            reachable++;
            const xdc_ir_block *block = g->blocks + b;
            for (unsigned e = 0; e < block->successor_count; e++) degree[block->successors[e]]++;
        }
    if (!spend(&work, g->block_count)) goto done;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && !degree[b]) queue[tail++] = (uint32_t)b;
    while (head < tail) {
        const xdc_ir_block *b = g->blocks + queue[head++];
        if (!spend(&work, 1 + b->successor_count)) goto done;
        for (unsigned e = 0; e < b->successor_count; e++)
            if (!--degree[b->successors[e]]) queue[tail++] = b->successors[e];
    }
    if (tail != reachable) goto done;
    for (size_t i = 0; i < g->node_count; i++) {
        if (!spend(&work, 1)) goto done;
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable ||
            (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE && n->op != XDC_IR_CALL && !xdc_ir_is_fp_operation(n->op) &&
             (n->op == XDC_IR_PHI || !ast->materialized || !ast->materialized[i])))
            continue;
        for (size_t a = n->input_count && g->nodes[n->inputs[0]].type.kind != XDC_IR_MEMORY ? 0 : 1; a < n->input_count; a++)
            if (!uses_ast(ast, xdc_ast_value_at(ast, flow, n->block, n->inputs[a]), index, uses + n->block * count, &work, 0)) goto done;
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (!spend(&work, 1)) goto done;
            const xdc_ir_block *block = g->blocks + b;
            unsigned char *used = uses + b * count;
            if (block->condition != XDC_IR_NONE && !uses_ast(ast, xdc_ast_condition_at(ast, flow, (uint32_t)b, block->condition, false), index, used, &work, 0))
                goto done;
            if (block->result != XDC_IR_NONE && !uses_ast(ast, xdc_ast_value_at(ast, flow, (uint32_t)b, block->result), index, used, &work, 0)) goto done;
            for (unsigned e = 0; e < block->successor_count; e++) {
                uint32_t next = block->successors[e];
                const xdc_ir_block *join = g->blocks + next;
                size_t incoming = 0;
                while (incoming < join->predecessor_count && join->predecessors[incoming] != b) {
                    if (!spend(&work, 1)) goto done;
                    incoming++;
                }
                if (incoming == join->predecessor_count) {
                    ok = false;
                    if (error) *error = "floating coalescing invalid edge";
                    goto done;
                }
                incoming += next == 0;
                for (size_t v = 0; v < g->variable_count; v++) {
                    if (!spend(&work, 1)) goto done;
                    xdc_ir_id phi = join->entry[v];
                    if (!needed[phi]) continue;
                    xdc_ast_id value = edge_ast(ast, flow, (uint32_t)b, next, g->nodes[phi].inputs[incoming], locals[phi]);
                    if (!uses_ast(ast, value, index, used, &work, 0)) goto done;
                    unsigned target = index[phi];
                    if (target == 255 || value >= ast->count) continue;
                    const xdc_ast_expression *expression = ast->expressions + value;
                    if (expression->op != XDC_AST_LEAF || expression->source >= g->node_count || !xdc_ir_is_fp_operation(g->nodes[expression->source].op)) continue;
                    unsigned source = index[expression->source];
                    if (source != 255 && types[target].bits == types[source].bits && types[source].kind == XDC_IR_FLOAT) copies[target * count + source] = 1;
                }
            }
        }
    for (size_t a = 0; a < count; a++) {
        if (!spend(&work, g->block_count + count)) goto done;
        memset(live, 0, g->block_count);
        head = tail = 0;
        for (size_t b = 0; b < g->block_count; b++)
            if (uses[b * count + a]) {
                live[b] = 1;
                queue[tail++] = (uint32_t)b;
            }
        while (head < tail) {
            uint32_t b = queue[head++];
            if (b == g->nodes[values[a]].block) continue;
            const xdc_ir_block *block = g->blocks + b;
            for (size_t p = 0; p < block->predecessor_count; p++) {
                if (!spend(&work, 1)) goto done;
                uint32_t from = block->predecessors[p];
                if (g->blocks[from].reachable && !live[from]) {
                    live[from] = 1;
                    queue[tail++] = from;
                }
            }
        }
        for (size_t b = 0; b < count; b++)
            if (a != b && (live[g->nodes[values[b]].block] || g->nodes[values[a]].block == g->nodes[values[b]].block))
                conflict[a * count + b] = conflict[b * count + a] = 1;
    }
    /* Simulate merges before committing any array changes. Group-member
     * checks prevent individually safe merges from creating a later conflict,
     * and a work-limit refusal still leaves every caller group unchanged. */
    for (size_t a = 0; a < count; a++)
        if (g->nodes[values[a]].op == XDC_IR_PHI)
            for (size_t b = 0; b < count; b++) {
                if (!spend(&work, 1)) goto done;
                if (!copies[a * count + b]) continue;
                xdc_ir_id left = selected[a], right = selected[b];
                if (left == right) continue;
                bool compatible = true;
                for (size_t i = 0; i < count; i++) {
                    if (!spend(&work, 1)) goto done;
                    if (selected[i] != left) continue;
                    for (size_t j = 0; j < count; j++) {
                        if (!spend(&work, 1)) goto done;
                        if (selected[j] == right && conflict[i * count + j]) compatible = false;
                    }
                }
                if (!compatible) continue;
                xdc_ir_id representative = g->nodes[right].op == XDC_IR_PHI && right < left ? right : left;
                if (!spend(&work, count)) goto done;
                for (size_t i = 0; i < count; i++)
                    if (selected[i] == left || selected[i] == right) selected[i] = representative;
            }
    for (size_t i = 0; i < count; i++) groups[values[i]] = selected[i];
done:
    if (ast->error || flow->error) {
        ok = false;
        if (error) *error = ast->error ? ast->error : flow->error;
    }
    free(index);
    free(uses);
    free(live);
    free(conflict);
    free(copies);
    free(queue);
    free(degree);
    return ok;
}
