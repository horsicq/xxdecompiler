/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_named_values.h"
#include <string.h>

static bool fail(xdc_named_value_identity *out, const char **error, const char *message)
{
    memset(out, 0, sizeof(*out));
    out->load = XDC_IR_NONE;
    if (error) *error = message;
    return false;
}
static bool reachable(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    return n->block < g->block_count && g->blocks[n->block].reachable;
}
bool xdc_named_value_resolve(const xdc_ir_graph *g, const xdc_stack_proof *stack, const xdc_memory_binding *bindings, size_t count, uint64_t address, uint64_t hash,
                             xdc_named_value_identity *out, const char **error)
{
    if (error) *error = NULL;
    if (!out) return false;
    if (!g || !g->finalized || g->error || !stack || stack->graph != g || stack->error || !stack->accesses || stack->address_bits != 64 || !stack->has_frame ||
        g->node_count > 1000000)
        return fail(out, error, "named root requires complete bounded immutable frame proof");
    if ((hash >> 55) || ((hash >> 44) & 31) || ((hash >> 37) & 127) != 62 || ((hash >> 32) & 31) != 31)
        return fail(out, error, "named root requires attached method0 PIECE output identity");
    xdc_ir_id load = XDC_IR_NONE;
    size_t at_address = 0;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (reachable(g, n) && n->op == XDC_IR_LOAD && n->origin.address == address) {
            load = (xdc_ir_id)i;
            at_address++;
        }
    }
    if (at_address != 1 || g->nodes[load].type.bits != 64 || g->nodes[load].type.kind != XDC_IR_INTEGER || g->nodes[load].effects != XDC_IR_EFFECT_READ)
        return fail(out, error, "named root has no complete single scalar LOAD candidate");
    const xdc_stack_access *access = xdc_stack_get_access(stack, load);
    if (!access || !access->allocated || access->bytes != 8) return fail(out, error, "named root is outside allocated private storage");
    xdc_memory memory = {0};
    xdc_memory_proof proof;
    if (!xdc_memory_init_with_frames(&memory, g, bindings, count, &stack->frame, 1, 1000000)) return fail(out, error, "named root memory proof initialization failed");
    bool ok = xdc_memory_load(&memory, load, &proof);
    if (!ok || !proof.initialized || !proof.private_frame || proof.stack_escaped || proof.written_bytes != 255 || proof.address.kind != XDC_MEMORY_STACK_RELATIVE ||
        proof.address.base != stack->root || proof.address.offset != access->offset) {
        xdc_memory_free(&memory);
        return fail(out, error, "named root lacks initialized unescaped stored-byte provenance");
    }
    bool boundary[9] = {true, false, false, false, false, false, false, false, true};
    /* Refinement is an access-boundary union, not a grouping of equal sources.
     * Unknown guest accesses could hide another stack boundary, so this first
     * projection rejects them even when scalar memory forwarding succeeded. */
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (!reachable(g, n) || (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE)) continue;
        xdc_memory_address location;
        if (n->input_count < 2 || !xdc_memory_resolve_address(&memory, n->inputs[1], &location) || location.kind == XDC_MEMORY_UNKNOWN) {
            ok = false;
            break;
        }
        if (location.kind != XDC_MEMORY_STACK_RELATIVE || location.base != stack->root) continue;
        const xdc_stack_access *other = xdc_stack_get_access(stack, (xdc_ir_id)i);
        if (!other || !other->allocated || !other->bytes || other->bytes > 8) {
            ok = false;
            break;
        }
        /* Modular comparisons avoid signed wrap at negative stack offsets. */
        uint64_t start = other->offset - access->offset, end = other->offset + other->bytes - access->offset;
        if (start < 8) boundary[start] = true;
        if (end > 0 && end < 8) boundary[end] = true;
    }
    xdc_memory_free(&memory);
    if (!ok) return fail(out, error, "named root has incomplete private access boundaries");
    unsigned starts[9], parts = 0;
    for (unsigned i = 0; i <= 8; i++)
        if (boundary[i]) starts[parts++] = i;
    parts--;
    /* Heritage can remove or reshape irregular refinements (notably 1+3).
     * Only the two complete four-byte cells are established by this bounded
     * projection. Byte-level lowering itself supports broader partitions. */
    if (parts != 2 || starts[1] != 4) return fail(out, error, "named root requires the proven 4+4 heritage partition");
    xdc_value values[16];
    xdc_value_operation operations[8];
    xdc_value_id inputs[8][2];
    memset(values, 0, sizeof(values));
    memset(operations, 0, sizeof(operations));
    for (unsigned part = 0; part < parts; part++) {
        unsigned start = starts[part], bytes = starts[part + 1] - start;
        xdc_memory_byte_source first = proof.bytes[start];
        if (first.source >= g->node_count || first.byte_offset >= 8 || first.byte_offset * 8 + bytes * 8 > g->nodes[first.source].type.bits)
            return fail(out, error, "named root piece has incomplete scalar provenance");
        for (unsigned byte = 0; byte < bytes; byte++)
            if (proof.bytes[start + byte].source != first.source || proof.bytes[start + byte].byte_offset != first.byte_offset + byte)
                return fail(out, error, "named root piece crosses a stored-value boundary");
        values[part] = (xdc_value){bytes, false, 0, true};
    }
    xdc_value_id previous = 0;
    size_t value_count = parts, operation_count = 0;
    for (unsigned part = 1; part < parts; part++) {
        xdc_value_id output = (xdc_value_id)value_count++;
        values[output] = (xdc_value){starts[part + 1], false, 0, false};
        inputs[operation_count][0] = part;
        inputs[operation_count][1] = previous;
        operations[operation_count] = (xdc_value_operation){address, (uint32_t)operation_count, (uint32_t)operation_count, 62, inputs[operation_count], 2, output};
        operation_count++;
        previous = output;
    }
    values[value_count] = (xdc_value){8, false, 0, true};
    inputs[operation_count][0] = previous;
    operations[operation_count] =
        (xdc_value_operation){address, (uint32_t)operation_count, (uint32_t)operation_count, XDC_VALUE_COPY, inputs[operation_count], 1, (xdc_value_id)value_count};
    operation_count++;
    value_count++;
    xdc_value_graph projected = {values, value_count, operations, operation_count, 8, true};
    xdc_value_identity resolved;
    if (xdc_value_resolve(&projected, address, hash, &resolved) != XDC_VALUE_OK || resolved.value != previous || resolved.operation >= operation_count ||
        operations[resolved.operation].opcode != 62 || resolved.input_slot != -1)
        return fail(out, error, "named root hash does not resolve to the complete refined LOAD value");
    *out = (xdc_named_value_identity){load, resolved, 64};
    return true;
}
