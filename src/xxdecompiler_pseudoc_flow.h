/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_FLOW_H
#define XXDECOMPILER_PSEUDOC_FLOW_H
#include "xxdecompiler_pseudoc_graph.h"

/* Read-only, graph-specific control-flow facts. The graph must remain unchanged
 * from successful analysis until flow_free. Limits bound each public query. */
typedef struct xdc_flow {
    const xdc_ir_graph *graph;
    void *state;
    size_t work_limit;
    const char *error;
} xdc_flow;
typedef struct xdc_flow_select {
    uint32_t branch, join;
    xdc_ir_id condition, when_true, when_false;
    uint32_t true_predecessor, false_predecessor;
} xdc_flow_select;
bool xdc_flow_init(xdc_flow *, const xdc_ir_graph *, size_t work_limit);
void xdc_flow_free(xdc_flow *);
/* Block facts hold throughout this block, and never modify global SSA facts.
 * Edge facts additionally assume this particular from->to transfer is taken. */
bool xdc_flow_facts(xdc_flow *, uint32_t block, xdc_ir_id, xdc_pc_bitvector *);
bool xdc_flow_edge_facts(xdc_flow *, uint32_t from, uint32_t to, xdc_ir_id, xdc_pc_bitvector *);
/* Nearest reconvergence reached by every path in both branch arms. An early
 * exit before it yields NONE. A cycle after it is fine. A cycle before it is
 * fine when the branch itself does not lie in that loop, and yields NONE when
 * it does: taking a backedge of one of the branch's own loops need never be
 * left, so nothing past it is a point every path arrives at. Loop membership
 * comes from the natural loops of the graph; an irreducible CFG falls back to
 * the bounded acyclic answer, which yields NONE for any cycle at all. */
uint32_t xdc_flow_join(xdc_flow *, uint32_t branch);
/* A two-predecessor phi, backed by a pure acyclic diamond. No arm performs
 * memory access/calls, and every speculated scalar operation must be defined.
 * Returns false for an ordinary non-collapsible phi without setting error. */
bool xdc_flow_phi_select(xdc_flow *, xdc_ir_id phi, xdc_flow_select *);
#endif
