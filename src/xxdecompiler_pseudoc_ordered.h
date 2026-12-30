/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ORDERED_H
#define XXDECOMPILER_PSEUDOC_ORDERED_H
#include "xxdecompiler_pseudoc_graph.h"
#include "xxdecompiler_pseudoc_intrinsic.h"

/* An indivisible update participates in the same memory chain as loads,
 * stores and calls, even if its result is dead. */
static xdc_ir_id xdc_ordered_update(xdc_ir_graph *g, unsigned memory, unsigned id, unsigned bits,
                                    xdc_ir_id address, xdc_ir_id value, xdc_ir_origin origin)
{
    if (bits && (address == XDC_IR_NONE || value == XDC_IR_NONE)) return XDC_IR_NONE;
    xdc_ir_type type = {0}, token = {0};
    type.bits = bits;
    token.kind = XDC_IR_MEMORY;
    const xdc_ir_id args[] = {xdc_ir_read(g, memory), address, value};
    xdc_ir_id old = xdc_ir_make(g, XDC_IR_CALL, bits ? type : token, args, bits ? 3 : 1, XDC_INTRINSIC_ADDRESS + id, origin);
    if (old == XDC_IR_NONE || !xdc_ir_name(g, old, xdc_intrinsic_name(id))) return XDC_IR_NONE;
    g->nodes[old].intrinsic = (unsigned char)id;
    g->nodes[old].effects = XDC_IR_EFFECT_READ | XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN;
    const xdc_ir_id deps[] = {args[0], old};
    origin.sequence++;
    if (!xdc_ir_write(g, memory, xdc_ir_make(g, XDC_IR_MEMORY_CLOBBER, token, deps, 2, 0, origin))) return XDC_IR_NONE;
    return old;
}
#endif
