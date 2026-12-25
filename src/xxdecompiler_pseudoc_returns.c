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
#define SAVE_CYCLE (XDC_IR_NONE - 1)
static xdc_ir_id save_writer(return_links *p, xdc_ir_id token, const xdc_memory_address *slot, unsigned bytes, unsigned char *active, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (depth > 256 || !p->work || token >= g->node_count) return XDC_IR_NONE;
    /* Back at a state already being followed: this path adds no writer. */
    if (active[token]) return SAVE_CYCLE;
    p->work--;
    const xdc_ir_node *n = g->nodes + token;
    xdc_ir_id writer = XDC_IR_NONE;
    if (n->type.kind != XDC_IR_MEMORY) return XDC_IR_NONE;
    active[token] = 1;
    if (n->op == XDC_IR_COPY) writer = save_writer(p, n->inputs[0], slot, bytes, active, depth + 1);
    else if (n->op == XDC_IR_PHI && n->block < g->block_count && n->block) {
        const xdc_ir_block *block = g->blocks + n->block;
        bool found = false, cycle = false, failed = false;
        if (n->input_count == block->predecessor_count)
            for (size_t i = 0; i < n->input_count; i++)
                if (g->blocks[block->predecessors[i]].reachable) {
                    xdc_ir_id incoming = save_writer(p, n->inputs[i], slot, bytes, active, depth + 1);
                    if (incoming == SAVE_CYCLE) {
                        cycle = true;
                        continue;
                    }
                    if (incoming == XDC_IR_NONE || (found && incoming != writer)) {
                        writer = XDC_IR_NONE;
                        found = false;
                        failed = true;
                        break;
                    }
                    writer = incoming;
                    found = true;
                }
        if (!found) writer = cycle && writer == XDC_IR_NONE && !failed ? SAVE_CYCLE : XDC_IR_NONE;
    } else if (n->op == XDC_IR_STORE && !(n->effects & ~XDC_IR_EFFECT_WRITE)) {
        xdc_memory_address at;
        unsigned written = g->nodes[n->inputs[2]].type.bits / 8;
        bool stack_value = true;
        if (xdc_memory_resolve_address(&p->memory, n->inputs[1], &at) && at.kind == XDC_MEMORY_STACK_RELATIVE &&
            xdc_ir_resolve(g, at.base) == xdc_ir_resolve(g, slot->base)) {
            uint64_t mask = xdc_pc_width_mask(at.bits ? at.bits : 64);
            if (at.offset == slot->offset && written == bytes) writer = token;
            else if (((at.offset - slot->offset) & mask) >= bytes && ((slot->offset - at.offset) & mask) >= written)
                writer = save_writer(p, n->inputs[0], slot, bytes, active, depth + 1);
        } else if (g->fold_stack) {
            /* Microsoft C: an address that is no constant displacement is an
             * element of a C object, and no object holds a register save. */
            writer = save_writer(p, n->inputs[0], slot, bytes, active, depth + 1);
        } else if (xdc_memory_may_be_stack(&p->memory, n->inputs[1], &stack_value) && !stack_value) writer = save_writer(p, n->inputs[0], slot, bytes, active, depth + 1);
    } else if (n->op == XDC_IR_MEMORY_CLOBBER || n->op == XDC_IR_CALL) writer = save_writer(p, n->inputs[0], slot, bytes, active, depth + 1);
    active[token] = 0;
    return writer;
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
            unsigned char *active = calloc(g->node_count, 1);
            xdc_ir_id store = active ? save_writer(p, n->inputs[0], &proof.address, p->bits / 8, active, 0) : XDC_IR_NONE;
            free(active);
            if (store != XDC_IR_NONE && store != SAVE_CYCLE && g->nodes[store].input_count > 2) valid = link_value(p, g->nodes[store].inputs[2], depth + 1);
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
    if (valid && !xdc_memory_init_with_frames(&p.memory, g, bindings, binding_count, frames, frame_count, 1000000)) {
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
            if (g->variable_bits[reg] != 32 && g->variable_bits[reg] != 64) {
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
    if (valid && !xdc_memory_init_with_frames(&p.memory, g, bindings, binding_count, frames, frame_count, 1000000)) {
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
