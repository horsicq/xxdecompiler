/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_parameter_coalesce.h"
#include <stdlib.h>
#include <string.h>
#define PARAMETER_MAX 128
static bool spend(size_t *work, size_t count)
{
    if (count > *work) return false;
    *work -= count;
    return true;
}
static bool scalar(xdc_ir_type type)
{
    return type.bits && type.bits <= 64 &&
           (type.kind == XDC_IR_INTEGER || (type.kind == XDC_IR_FLOAT && (type.bits == 32 || type.bits == 64)) || (type.kind == XDC_IR_POINTER && type.pointee_bits));
}
static bool compatible(xdc_ir_type local, xdc_ir_type parameter, bool signed_view)
{
    return scalar(local) && scalar(parameter) && local.bits == parameter.bits && local.kind == parameter.kind && local.pointee_bits == parameter.pointee_bits &&
           local.pointee_signed == parameter.pointee_signed && (local.is_signed == parameter.is_signed || (signed_view && local.kind == XDC_IR_INTEGER));
}
static bool uses_ast(const xdc_ast *ast, xdc_ast_id id, const unsigned char *index, const unsigned char *inline_load, unsigned char *used, size_t *work, unsigned depth)
{
    if (!spend(work, 1) || depth > 512 || id >= ast->count) return false;
    const xdc_ast_expression *e = ast->expressions + id;
    if (e->op == XDC_AST_LEAF) {
        if (e->source >= ast->graph->node_count) return false;
        if (index[e->source] != 255) used[index[e->source]] = 1;
        return true;
    }
    /* The address of a materialized load is used at the load statement. */
    if (e->op == XDC_IR_LOAD && (!inline_load || !inline_load[e->source])) return true;
    for (unsigned i = 0; i < e->input_count; i++)
        if (!uses_ast(ast, e->inputs[i], index, inline_load, used, work, depth + 1)) return false;
    return true;
}
static xdc_ast_id edge_ast(xdc_ast *ast, xdc_flow *flow, uint32_t from, uint32_t to, xdc_ir_id value, xdc_ir_type local)
{
    xdc_ast_id id = xdc_ast_value_on_edge(ast, flow, from, to, value);
    if (id != XDC_IR_NONE && local.bits && local.bits < ast->expressions[id].type.bits) id = xdc_ast_narrow(ast, id, local.bits);
    if (id != XDC_IR_NONE && local.kind == XDC_IR_FLOAT && ast->expressions[id].type.kind != XDC_IR_FLOAT) id = xdc_ast_reinterpret(ast, id, local);
    return id;
}
/* The narrowed AST usually eliminates register-width extensions. This also
 * recognizes the same exact low bits through explicit integer view nodes,
 * never a narrowing of a wider parameter or a float/integer reinterpretation. */
static xdc_ir_id parameter_identity(const xdc_ast *ast, xdc_ast_id id, unsigned bits, xdc_ir_type_class kind, size_t *work, unsigned depth)
{
    if (!spend(work, 1) || depth > 512 || id >= ast->count) return XDC_IR_NONE;
    const xdc_ast_expression *e = ast->expressions + id;
    if (e->op == XDC_AST_LEAF && e->source < ast->graph->node_count) {
        const xdc_ir_node *n = ast->graph->nodes + e->source;
        return n->op == XDC_IR_PARAMETER && n->type.bits == bits && n->type.kind == kind ? e->source : XDC_IR_NONE;
    }
    if (kind == XDC_IR_INTEGER && e->type.kind == XDC_IR_INTEGER && e->type.bits >= bits && e->input_count == 1 &&
        (e->op == XDC_IR_TRUNC || e->op == XDC_IR_ZEXT || e->op == XDC_IR_SEXT || e->op == XDC_IR_COPY))
        return parameter_identity(ast, e->inputs[0], bits, kind, work, depth + 1);
    return XDC_IR_NONE;
}
bool xdc_parameter_coalesce(const xdc_ir_graph *g, xdc_ast *ast, xdc_flow *flow, const unsigned char *needed, const xdc_ir_type *locals, const xdc_ir_id *groups,
                            const unsigned char *inline_load, const unsigned char *private_stores, bool signed_view, xdc_ir_id *result, size_t limit, const char **error)
{
    if (error) *error = NULL;
    if (!g || !g->finalized || g->error || !ast || ast->graph != g || ast->error || !flow || flow->graph != g || flow->error || !needed || !locals || !groups ||
        !result) {
        if (error) *error = "invalid parameter storage coalescing input";
        return false;
    }
    size_t work = limit ? limit : 1000000, parameter_count = 0, group_count = 0;
    bool ok = true;
    xdc_ir_id parameters[PARAMETER_MAX], representatives[PARAMETER_MAX], selected[PARAMETER_MAX];
    unsigned char valid[PARAMETER_MAX], taken[PARAMETER_MAX];
    if (g->block_count > 8192 || !spend(&work, g->node_count)) return true;
    for (size_t i = 0; i < g->node_count; i++) {
        if (groups[i] >= g->node_count || groups[groups[i]] != groups[i] || result[i] != XDC_IR_NONE) {
            if (error) *error = "invalid parameter coalescing groups or result";
            return false;
        }
        if (g->nodes[i].op == XDC_IR_PARAMETER && scalar(g->nodes[i].type)) {
            if (parameter_count == PARAMETER_MAX) return true;
            parameters[parameter_count++] = (xdc_ir_id)i;
        }
        if (needed[i] && groups[i] == i && g->nodes[i].op == XDC_IR_PHI && g->nodes[i].block < g->block_count && g->blocks[g->nodes[i].block].reachable &&
            scalar(locals[i])) {
            if (group_count == PARAMETER_MAX) return true;
            representatives[group_count++] = (xdc_ir_id)i;
        }
    }
    if (!parameter_count || !group_count) return true;
    unsigned char *index = malloc(g->node_count), *uses = calloc(g->block_count, parameter_count), *live = calloc(g->block_count, parameter_count),
                  *copies = calloc(group_count, parameter_count);
    uint32_t *queue = malloc(g->block_count * sizeof(*queue));
    if (!index || !uses || !live || !copies || !queue) goto done;
    memset(index, 255, g->node_count);
    memset(taken, 0, sizeof(taken));
    memset(valid, 1, sizeof(valid));
    for (size_t i = 0; i < parameter_count; i++) index[parameters[i]] = (unsigned char)i;
    for (size_t a = 0; a < group_count; a++) selected[a] = XDC_IR_NONE;
    /* A mixed group (for example a materialized FP operation plus a PHI) has
     * definitions outside entry blocks and needs a stronger event-level proof. */
    for (size_t i = 0; i < g->node_count; i++)
        if (needed[i]) {
            if (!spend(&work, group_count)) goto done;
            for (size_t a = 0; a < group_count; a++)
                if (groups[i] == representatives[a] &&
                    (g->nodes[i].op != XDC_IR_PHI || g->nodes[i].block >= g->block_count || !compatible(locals[i], locals[representatives[a]], signed_view)))
                    valid[a] = 0;
        }
    for (size_t i = 0; i < g->node_count; i++) {
        if (!spend(&work, 1)) goto done;
        const xdc_ir_node *n = g->nodes + i;
        if (n->block >= g->block_count || !g->blocks[n->block].reachable ||
            (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE && n->op != XDC_IR_CALL && !xdc_ir_is_fp_operation(n->op) &&
             (n->op == XDC_IR_PHI || !ast->materialized || !ast->materialized[i])) ||
            (n->op == XDC_IR_STORE && private_stores && private_stores[i]))
            continue;
        /* A value kept in a variable reads its first operand too. */
        for (size_t a = n->input_count && g->nodes[n->inputs[0]].type.kind != XDC_IR_MEMORY ? 0 : 1; a < n->input_count; a++)
            if (!uses_ast(ast, xdc_ast_value_at(ast, flow, n->block, n->inputs[a]), index, inline_load, uses + n->block * parameter_count, &work, 0)) goto done;
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (!spend(&work, 1)) goto done;
            const xdc_ir_block *block = g->blocks + b;
            unsigned char *used = uses + b * parameter_count;
            if (block->condition != XDC_IR_NONE &&
                !uses_ast(ast, xdc_ast_condition_at(ast, flow, (uint32_t)b, block->condition, false), index, inline_load, used, &work, 0))
                goto done;
            if (block->result != XDC_IR_NONE && !uses_ast(ast, xdc_ast_value_at(ast, flow, (uint32_t)b, block->result), index, inline_load, used, &work, 0)) goto done;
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
                    if (error) *error = "parameter coalescing invalid edge";
                    goto done;
                }
                incoming += next == 0;
                for (size_t v = 0; v < g->variable_count; v++) {
                    if (!spend(&work, 1)) goto done;
                    xdc_ir_id phi = join->entry[v];
                    if (!needed[phi]) continue;
                    xdc_ast_id value = edge_ast(ast, flow, (uint32_t)b, next, g->nodes[phi].inputs[incoming], locals[phi]);
                    if (!uses_ast(ast, value, index, inline_load, used, &work, 0)) goto done;
                    xdc_ir_id parameter = parameter_identity(ast, value, locals[phi].bits, locals[phi].kind, &work, 0);
                    if (parameter == XDC_IR_NONE || index[parameter] == 255) continue;
                    if (!spend(&work, group_count)) goto done;
                    for (size_t a = 0; a < group_count; a++)
                        if (groups[phi] == representatives[a] && valid[a] && compatible(locals[phi], g->nodes[parameter].type, signed_view))
                            copies[a * parameter_count + index[parameter]] = 1;
                }
            }
        }
    /* Parameters have no redefinition in SSA. Backward reachability from every
     * old-value use is their liveness, including uses reached next iteration.
     * Edge RHS uses belong to the predecessor, before parallel assignments. */
    for (size_t a = 0; a < parameter_count; a++) {
        if (!spend(&work, g->block_count)) goto done;
        size_t head = 0, tail = 0;
        for (size_t b = 0; b < g->block_count; b++)
            if (uses[b * parameter_count + a]) {
                live[b * parameter_count + a] = 1;
                queue[tail++] = (uint32_t)b;
            }
        while (head < tail) {
            const xdc_ir_block *block = g->blocks + queue[head++];
            for (size_t p = 0; p < block->predecessor_count; p++) {
                if (!spend(&work, 1)) goto done;
                uint32_t from = block->predecessors[p];
                if (g->blocks[from].reachable && !live[from * parameter_count + a]) {
                    live[from * parameter_count + a] = 1;
                    queue[tail++] = from;
                }
            }
        }
    }
    for (size_t a = 0; a < group_count; a++)
        if (valid[a])
            for (size_t p = 0; p < parameter_count; p++) {
                if (!spend(&work, 1)) goto done;
                if (taken[p] || !copies[a * parameter_count + p]) continue;
                bool safe = true;
                for (size_t i = 0; i < g->node_count; i++) {
                    if (!spend(&work, 1)) goto done;
                    if (needed[i] && groups[i] == representatives[a] &&
                        (!compatible(locals[i], g->nodes[parameters[p]].type, signed_view) || live[g->nodes[i].block * parameter_count + p]))
                        safe = false;
                }
                if (safe) {
                    selected[a] = parameters[p];
                    taken[p] = 1;
                    break;
                }
            }
    if (g->node_count > work / group_count || !spend(&work, g->node_count * group_count)) goto done;
    for (size_t i = 0; i < g->node_count; i++)
        if (needed[i])
            for (size_t a = 0; a < group_count; a++)
                if (groups[i] == representatives[a]) result[i] = selected[a];
done:
    if (ast->error || flow->error) {
        ok = false;
        if (error) *error = ast->error ? ast->error : flow->error;
    }
    free(index);
    free(uses);
    free(live);
    free(copies);
    free(queue);
    return ok;
}
