/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_NARROW_H
#define XXDECOMPILER_PSEUDOC_NARROW_H
#include "xxdecompiler_pseudoc_graph.h"

/* Demanded bits: for every value, the bits that something observable may
 * depend on. Observable are memory writes and the addresses of reads, calls
 * with their arguments, operations that can trap or have an environment,
 * branch conditions and block results. A register's content at a return is
 * observable only as the block's result. Everything that is not one of the
 * listed bit-exact operations demands its inputs whole.
 * demanded has node_count entries. False on an allocation failure. */
bool xdc_demand_bits(const xdc_ir_graph *g, uint64_t *demanded);
/* A partial register write (INSERT at bit 0) whose result nobody observes
 * outside the written field becomes the zero extension of that field: the
 * bits of the old register content, which may be undefined, are gone and no
 * observable bit has changed. The node keeps its id. Returns how many nodes
 * changed and, in *changed, which (to free; NULL for none or on allocation
 * failure, when nothing is changed either). */
size_t xdc_demand_narrow_inserts(xdc_ir_graph *g, xdc_ir_id **changed);
/* Puts back what xdc_demand_narrow_inserts changed. */
void xdc_demand_restore_inserts(xdc_ir_graph *g, const xdc_ir_id *changed, size_t count);
#endif
