/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_LOOPS_H
#define XXDECOMPILER_PSEUDOC_LOOPS_H
#include "xxdecompiler_pseudoc_graph.h"

/* Structural facts over an immutable finalized CFG. No branch feasibility,
 * memory purity, induction variable, or permission to move code is inferred.
 * Duplicate branch edges are retained, including their successor slots. */
typedef struct xdc_loop_edge {
    uint32_t from, to;
    unsigned successor_index; /* BRANCH: zero=true, one=false. */
} xdc_loop_edge;
typedef struct xdc_loop {
    uint32_t header;
    uint32_t parent;         /* Index in analysis.loops, or NONE. */
    unsigned depth;          /* Outermost loop has depth one. */
    const uint32_t *members; /* Sorted block IDs; includes the header. */
    size_t member_count;
    const xdc_loop_edge *backedges, *entries, *exits;
    size_t backedge_count, entry_count, exit_count;
    uint32_t outside_predecessor; /* Unique reachable outside block, or NONE. */
    uint32_t preheader;           /* Outside predecessor with exactly one successor. */
    bool entry_header;            /* Header is graph entry: implicit entry is not an edge. */
} xdc_loop;
typedef struct xdc_loops {
    const xdc_ir_graph *graph;
    const xdc_loop *loops; /* Owned; stable until free. Header order. */
    size_t loop_count;
    bool reducible;
    const char *error;
    void *state;
} xdc_loops;

/* Dominance-backed natural loops, merging every backedge to the same header.
 * Reverse-predecessor closure verifies single entry. Nested loops must form a
 * containment tree. The reachable CFG without dominance backedges must be a
 * DAG, including cycles with no exit. Unreachable predecessors are ignored.
 *
 * Irreducible control flow returns true with reducible=false, no error and no
 * loop records; callers can use their existing goto rendering. Allocation,
 * malformed-input or work-limit failure returns false with no usable records.
 * Zero work_limit chooses a bounded default. Graph analysis is not required.
 * Call free after either success or failure; do not mutate graph before free. */
bool xdc_loops_init(xdc_loops *, const xdc_ir_graph *, size_t work_limit);
void xdc_loops_free(xdc_loops *);
uint32_t xdc_loops_by_header(const xdc_loops *, uint32_t header);
uint32_t xdc_loops_innermost(const xdc_loops *, uint32_t block);
bool xdc_loops_contains(const xdc_loops *, uint32_t loop, uint32_t block);
#endif
