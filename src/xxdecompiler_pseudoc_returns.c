/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_returns.h"
#include "xxdecompiler_pseudoc_memory.h"
#include <stdlib.h>
#include <string.h>

typedef struct return_links {
    const xdc_ir_graph *graph;
    xdc_memory memory;
    unsigned char *state, *call_links;
    xdc_ir_id entry;
    unsigned bits;
    bool exact_entry;
    size_t work;
    const char *error;
} return_links;
/* C object model: the store that last wrote exactly this frame slot on every
 * path. Calls and stores without stack provenance reach C objects only, never
 * a register save; frame stores must not overlap it. */
static xdc_ir_id save_writer(return_links *p, xdc_ir_id token, const xdc_memory_address *slot, unsigned bytes)
{
    const xdc_ir_graph *g = p->graph;
    xdc_ir_id writer = XDC_IR_NONE;
    unsigned char *seen = calloc(g->node_count, 1);
    xdc_ir_id *queue = malloc(g->node_count * sizeof(*queue));
    size_t count = 0;
    /* Every state of memory reaching the load, each once: one already seen
     * adds no writer. All ways must come to the same one. */
    bool ok = seen && queue && token < g->node_count;
    if (ok) seen[token] = 1, queue[count++] = token;
    for (size_t head = 0; ok && head < count; head++) {
        const xdc_ir_id at_token = queue[head];
        const xdc_ir_node *n = g->nodes + at_token;
        bool through = false;
        if (!p->work || n->type.kind != XDC_IR_MEMORY) {
            ok = false;
            break;
        }
        p->work--;
        if (n->op == XDC_IR_PHI && n->block < g->block_count && n->block) {
            const xdc_ir_block *block = g->blocks + n->block;
            if (n->input_count != block->predecessor_count) ok = false;
            for (size_t i = 0; ok && i < n->input_count; i++) {
                const xdc_ir_id next = n->inputs[i];
                if (!g->blocks[block->predecessors[i]].reachable) continue;
                if (next >= g->node_count) ok = false;
                else if (!seen[next]) seen[next] = 1, queue[count++] = next;
            }
            continue;
        }
        if (n->op == XDC_IR_COPY || n->op == XDC_IR_MEMORY_CLOBBER || n->op == XDC_IR_CALL) through = true;
        else if (n->op == XDC_IR_STORE && !(n->effects & ~XDC_IR_EFFECT_WRITE)) {
            xdc_memory_address at;
            unsigned written = g->nodes[n->inputs[2]].type.bits / 8;
            bool stack_value = true;
            if (xdc_memory_resolve_address(&p->memory, n->inputs[1], &at) && at.kind == XDC_MEMORY_STACK_RELATIVE &&
                xdc_ir_resolve(g, at.base) == xdc_ir_resolve(g, slot->base)) {
                uint64_t mask = xdc_pc_width_mask(at.bits ? at.bits : 64);
                if (at.offset == slot->offset && written == bytes) {
                    ok = writer == XDC_IR_NONE || writer == at_token;
                    writer = at_token;
                    continue;
                }
                through = ((at.offset - slot->offset) & mask) >= bytes && ((slot->offset - at.offset) & mask) >= written;
            } else if (g->fold_stack) {
                /* Microsoft C: an address that is no constant displacement is an
                 * element of a C object, and no object holds a register save. */
                through = true;
            } else through = (xdc_memory_may_be_stack(&p->memory, n->inputs[1], &stack_value) && !stack_value) || (at.kind != XDC_MEMORY_STACK_RELATIVE && xdc_memory_foreign_pointer(&p->memory, n->inputs[1]));
        }
        if (!through || !n->input_count || n->inputs[0] >= g->node_count) ok = false;
        else if (!seen[n->inputs[0]]) seen[n->inputs[0]] = 1, queue[count++] = n->inputs[0];
    }
    free(seen);
    free(queue);
    return ok ? writer : XDC_IR_NONE;
}
static bool link_value(return_links *p, xdc_ir_id value, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (depth > 512 || !p->work) {
        p->error = "return-link proof limit exceeded";
        return false;
    }
    p->work--;
    value = xdc_ir_resolve(g, value);
    if (value >= g->node_count) return false;
    const xdc_ir_node *n = g->nodes + value;
    if (n->type.bits != p->bits || n->type.kind == XDC_IR_MEMORY) return false;
    if (value == p->entry && (p->exact_entry || (n->op == XDC_IR_UNDEFINED && !n->input_count))) return true;
    if (p->state[value] == 1 || p->state[value] == 2) return true;
    if (p->state[value] == 3) return false;
    p->state[value] = 1;
    bool valid = false;
    if (p->call_links && p->call_links[value]) valid = link_value(p, n->inputs[0], depth + 1);
    else if (n->op == XDC_IR_PHI) {
        const xdc_ir_block *block = g->blocks + n->block;
        valid = true;
        bool any = false;
        for (size_t i = 0; valid && i < n->input_count; i++) {
            if (!(n->block == 0 && i == 0) && !g->blocks[block->predecessors[i - (n->block == 0)]].reachable) continue;
            any = true;
            valid = link_value(p, n->inputs[i], depth + 1);
        }
        valid = valid && any;
    } else if (n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT)
        valid = g->nodes[n->inputs[0]].type.bits == p->bits && link_value(p, n->inputs[0], depth + 1);
    else if (n->op == XDC_IR_SELECT) valid = link_value(p, n->inputs[1], depth + 1) && link_value(p, n->inputs[2], depth + 1);
    else if (n->op == XDC_IR_LOAD) {
        xdc_memory_proof proof;
        if (!xdc_memory_load(&p->memory, value, &proof)) p->error = p->memory.error ? p->memory.error : "return-link memory proof failed";
        else if (proof.address.kind == XDC_MEMORY_STACK_RELATIVE && proof.forwarded_value != XDC_IR_NONE && proof.forwarded_bit_offset == 0 &&
                 g->nodes[proof.forwarded_value].type.bits == p->bits)
            valid = link_value(p, proof.forwarded_value, depth + 1);
        else if (g->external_objects && proof.address.kind == XDC_MEMORY_STACK_RELATIVE) {
            const xdc_ir_id store = save_writer(p, n->inputs[0], &proof.address, p->bits / 8);
            if (store != XDC_IR_NONE && g->nodes[store].input_count > 2) valid = link_value(p, g->nodes[store].inputs[2], depth + 1);
        }
    }
    p->state[value] = valid ? 2 : 3;
    return valid;
}
bool xdc_return_links_validate_with_frames(const xdc_ir_graph *g, unsigned reg, const xdc_memory_frame *frames, size_t frame_count, const xdc_memory_binding *bindings,
                                           size_t binding_count, xdc_ir_id *failed_value, uint32_t *failed_block, const char **error)
{
    if (failed_value) *failed_value = XDC_IR_NONE;
    if (failed_block) *failed_block = XDC_IR_NONE;
    if (error) *error = NULL;
    if (!g || !g->finalized || g->error || reg >= g->variable_count || (g->variable_bits[reg] != 32 && g->variable_bits[reg] != 64)) {
        if (error) *error = "invalid return-link proof input";
        return false;
    }
    return_links p = {0};
    p.graph = g;
    p.entry = xdc_ir_resolve(g, g->initial[reg]);
    p.bits = g->variable_bits[reg];
    p.work = 1000000;
    p.state = calloc(g->node_count, 1);
    p.call_links = calloc(g->node_count, 1);
    xdc_ir_id *last_call = malloc(g->block_count * sizeof(*last_call));
    bool valid = p.state && p.call_links && last_call;
    if (!valid) p.error = "return-link proof allocation failed";
    if (valid && !xdc_memory_init_with_frames(&p.memory, g, bindings, binding_count, frames, frame_count, 4000000)) {
        valid = false;
        p.error = p.memory.error;
    }
    if (valid) {
        for (size_t i = 0; i < g->block_count; i++) last_call[i] = XDC_IR_NONE;
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->block == XDC_IR_NONE) continue;
            if (n->op == XDC_IR_CALL) last_call[n->block] = (xdc_ir_id)i;
            else if (n->op == XDC_IR_UNDEFINED && n->input_count == 1 && n->origin.operand == reg) {
                xdc_ir_id call = last_call[n->block];
                p.call_links[i] = call != XDC_IR_NONE && n->inputs[0] < call && g->nodes[call].origin.address == n->origin.address;
            }
        }
        for (size_t i = 0; valid && i < g->block_count; i++)
            if (g->blocks[i].reachable && g->blocks[i].terminator == XDC_IR_RETURN) {
                /* A cycle is checked coinductively, but every reachable dependency
                 * must pass before this root succeeds. Never carry provisional
                 * results from one return root into another root's proof. */
                memset(p.state, 0, g->node_count);
                xdc_ir_id value = g->blocks[i].output[reg];
                valid = link_value(&p, value, 0);
                if (!valid) {
                    if (failed_value) *failed_value = value;
                    if (failed_block) *failed_block = (uint32_t)i;
                    if (!p.error) p.error = "return link is not a proven incoming ABI continuation";
                }
            }
    }
    if (error) *error = p.error;
    xdc_memory_free(&p.memory);
    free(last_call);
    free(p.state);
    free(p.call_links);
    return valid;
}
bool xdc_return_links_validate(const xdc_ir_graph *g, unsigned reg, xdc_ir_id *failed_value, uint32_t *failed_block, const char **error)
{
    return xdc_return_links_validate_with_frames(g, reg, NULL, 0, NULL, 0, failed_value, failed_block, error);
}

bool xdc_registers_preserved_validate_with_frames(const xdc_ir_graph *g, uint64_t mask, const xdc_memory_frame *frames, size_t frame_count,
                                                  const xdc_memory_binding *bindings, size_t binding_count, xdc_ir_id *failed_value, uint32_t *failed_block,
                                                  const char **error)
{
    if (failed_value) *failed_value = XDC_IR_NONE;
    if (failed_block) *failed_block = XDC_IR_NONE;
    if (error) *error = NULL;
    if (!g || !g->finalized || g->error || (g->variable_count < 64 && (mask >> g->variable_count))) {
        if (error) *error = "invalid preserved-register proof input";
        return false;
    }
    for (unsigned reg = 0; reg < 64; reg++)
        if (mask & (UINT64_C(1) << reg))
            if (!xdc_ir_address_bits(g, g->variable_bits[reg])) {
                if (error) *error = "preserved register is not full-width physical scalar storage";
                return false;
            }
    return_links p = {0};
    p.graph = g;
    p.exact_entry = true;
    p.work = 1000000;
    p.state = calloc(g->node_count, 1);
    bool valid = p.state != NULL;
    if (!valid) p.error = "preserved-register proof allocation failed";
    if (valid && !xdc_memory_init_with_frames(&p.memory, g, bindings, binding_count, frames, frame_count, 4000000)) {
        valid = false;
        p.error = p.memory.error;
    }
    for (unsigned reg = 0; valid && reg < 64; reg++)
        if (mask & (UINT64_C(1) << reg)) {
            p.entry = xdc_ir_resolve(g, g->initial[reg]);
            p.bits = g->variable_bits[reg];
            for (size_t i = 0; valid && i < g->block_count; i++)
                if (g->blocks[i].reachable && g->blocks[i].terminator == XDC_IR_RETURN) {
                    memset(p.state, 0, g->node_count);
                    xdc_ir_id value = g->blocks[i].output[reg];
                    valid = link_value(&p, value, 0);
                    if (!valid) {
                        if (failed_value) *failed_value = value;
                        if (failed_block) *failed_block = (uint32_t)i;
                        if (!p.error) p.error = "callee body changes a register promised preserved";
                    }
                }
        }
    if (error) *error = p.error;
    xdc_memory_free(&p.memory);
    free(p.state);
    return valid;
}
