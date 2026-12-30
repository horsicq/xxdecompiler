/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_readonly.h"
#include <stdlib.h>

static bool ro_error(const char **error, const char *message)
{
    if (error) *error = message;
    return false;
}
bool xdc_readonly_validate(const xxdecompiler_pseudoc_readonly *regions, size_t count, unsigned bits, const char **error)
{
    if (error) *error = NULL;
    if ((bits != 32 && bits != 64) || count > 128 || (count && !regions)) return ro_error(error, "invalid immutable region array");
    uint64_t mask = xdc_pc_width_mask(bits);
    size_t total = 0;
    for (size_t i = 0; i < count; i++) {
        const xxdecompiler_pseudoc_readonly *r = regions + i;
        if (!r->data || !r->size || r->size > 16u * 1024u * 1024u - total || r->address > mask || (uint64_t)r->size - 1 > mask - r->address)
            return ro_error(error, "invalid immutable region extent");
        total += r->size;
        for (size_t j = 0; j < i; j++) {
            const xxdecompiler_pseudoc_readonly *s = regions + j;
            if (r->address <= s->address ? r->size > s->address - r->address : s->size > r->address - s->address) return ro_error(error, "overlapping immutable regions");
        }
    }
    return true;
}
/* Modular guest accesses can wrap at the address-space boundary even though
 * individual regions cannot. Work bytewise so a known overlapping write is
 * caught on either side of that boundary; reads spanning it stay dynamic. */
static bool byte_region(const xxdecompiler_pseudoc_readonly *regions, size_t count, uint64_t address, uint8_t *value)
{
    for (size_t j = 0; j < count; j++)
        if (address >= regions[j].address && address - regions[j].address < regions[j].size) {
            if (value) *value = regions[j].data[(size_t)(address - regions[j].address)];
            return true;
        }
    return false;
}
bool xdc_readonly_x87(const xdc_ir_graph *g, xdc_ir_id id, const xxdecompiler_pseudoc_readonly *regions, size_t count, uint8_t bytes[10])
{
    if (!g || g->big_endian || id >= g->node_count || !count || !regions || !bytes) return false;
    const xdc_ir_node *n = g->nodes + id;
    if (n->op != XDC_IR_LOAD || n->type.kind != XDC_IR_FLOAT || n->type.bits != 80 || (n->effects & XDC_IR_EFFECT_VOLATILE)) return false;
    const xdc_ir_node *a = g->nodes + n->inputs[1];
    if (!a->facts_reached || !xdc_pc_bits_constant(a->facts)) return false;
    uint64_t mask = xdc_pc_width_mask(a->type.bits), at = a->facts.value & mask;
    if (mask - at < 9) return false;
    for (unsigned i = 0; i < 10; ++i)
        if (!byte_region(regions, count, at + i, bytes + i)) return false;
    return true;
}
bool xdc_readonly_apply(xdc_ir_graph *g, const xxdecompiler_pseudoc_readonly *regions, size_t count, unsigned bits, size_t work_limit, const char **error)
{
    return xdc_readonly_apply_slots(g, regions, count, bits, work_limit, NULL, NULL, error);
}
bool xdc_readonly_apply_slots(xdc_ir_graph *g, const xxdecompiler_pseudoc_readonly *regions, size_t count, unsigned bits, size_t work_limit,
                              xdc_function_slot slot, const void *context, const char **error)
{
    if (!xdc_readonly_validate(regions, count, bits, error)) return false;
    if (!g || !g->finalized || g->error) return ro_error(error, "immutable folding requires analyzed SSA");
    if (bits != 64) slot = NULL;
    if (!count && !slot) return true;
    if (!work_limit) work_limit = 10000000;
    uint64_t mask = xdc_pc_width_mask(bits);
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            if (!work_limit--) return ro_error(error, "immutable folding work limit exceeded");
            xdc_ir_node *n = g->nodes + i;
            if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
            xdc_ir_id address = n->inputs[1];
            const xdc_ir_node *a = g->nodes + address;
            if (a->type.bits != bits || !a->facts_reached || !xdc_pc_bits_constant(a->facts)) continue;
            unsigned width = n->op == XDC_IR_STORE ? g->nodes[n->inputs[2]].type.bits : n->type.bits;
            /* Check wide stores too. A write to any immutable byte
             * invalidates the proof used for displayed x87 literals. */
            if (!width || (width > 64 && !(width == 80 && n->op == XDC_IR_STORE)) || width % 8) continue;
            unsigned bytes = width / 8;
            uint64_t at = a->facts.value & mask, value = 0;
            bool complete = true;
            for (unsigned b = 0; b < bytes; b++) {
                uint8_t byte = 0;
                const uint64_t pos = (at + b) & mask;
                bool found = byte_region(regions, count, pos, &byte);
                if (n->op == XDC_IR_STORE) {
                    /* Check the first touched slot and each one crossed. */
                    if (!found && slot && (!b || !(pos & 7))) found = slot(context, pos & ~UINT64_C(7), &value);
                    if (found) return ro_error(error, "write overlaps immutable region");
                    continue;
                }
                complete &= found;
                value |= (uint64_t)byte << ((g->big_endian ? bytes - 1 - b : b) * 8);
            }
            if (n->op != XDC_IR_LOAD || bytes - 1 > mask - at || (n->effects & XDC_IR_EFFECT_VOLATILE)) continue;
            if (!complete && (!slot || bytes != 8 || (at & 7) || !slot(context, at, &value))) continue;
            free(n->inputs);
            n->inputs = NULL;
            n->input_count = 0;
            n->op = XDC_IR_CONSTANT;
            n->immediate = value;
            n->effects = 0;
            n->replacement = XDC_IR_NONE;
            changed = true;
        }
        if (changed && !xdc_ir_analyze(g, 0)) return ro_error(error, g->error ? g->error : "immutable scalar propagation failed");
    }
    return true;
}
