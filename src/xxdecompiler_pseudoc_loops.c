/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_loops.h"
#include <stdlib.h>
#include <string.h>

typedef struct loop_state {
    xdc_loop *loops;
    size_t count, words;
    uint64_t *members;
    uint32_t *by_header, *innermost;
} loop_state;
typedef struct loop_work {
    xdc_loops *result;
    size_t left;
} loop_work;

static bool fail(xdc_loops *a, const char *error)
{
    if (!a->error) a->error = error;
    return false;
}
static bool charge(loop_work *w, size_t amount)
{
    if (amount > w->left) return fail(w->result, "natural loop work limit exceeded");
    w->left -= amount;
    return true;
}
static void state_free(loop_state *s)
{
    if (!s) return;
    for (size_t i = 0; s->loops && i < s->count; i++) {
        free((void *)s->loops[i].members);
        free((void *)s->loops[i].backedges);
        free((void *)s->loops[i].entries);
        free((void *)s->loops[i].exits);
    }
    free(s->loops);
    free(s->members);
    free(s->by_header);
    free(s->innermost);
    free(s);
}
void xdc_loops_free(xdc_loops *a)
{
    if (!a) return;
    state_free(a->state);
    memset(a, 0, sizeof(*a));
}
static bool has(const loop_state *s, size_t loop, uint32_t block)
{
    return !!(s->members[loop * s->words + block / 64] & (UINT64_C(1) << (block % 64)));
}
static void include(loop_state *s, size_t loop, uint32_t block)
{
    s->members[loop * s->words + block / 64] |= UINT64_C(1) << (block % 64);
}
bool xdc_loops_contains(const xdc_loops *a, uint32_t loop, uint32_t block)
{
    return a && !a->error && a->reducible && a->state && loop < a->loop_count && block < a->graph->block_count && has(a->state, loop, block);
}
uint32_t xdc_loops_by_header(const xdc_loops *a, uint32_t block)
{
    return a && !a->error && a->reducible && a->state && block < a->graph->block_count ? ((loop_state *)a->state)->by_header[block] : XDC_IR_NONE;
}
uint32_t xdc_loops_innermost(const xdc_loops *a, uint32_t block)
{
    return a && !a->error && a->reducible && a->state && block < a->graph->block_count ? ((loop_state *)a->state)->innermost[block] : XDC_IR_NONE;
}
static bool validate(loop_work *w, const xdc_ir_graph *g)
{
    if (!g || !g->finalized || g->error || !g->blocks || !g->dominators || !g->block_count || g->block_count > 65536 || !g->blocks[0].reachable ||
        g->dominator_words != (g->block_count + 63) / 64)
        return fail(w->result, "natural loops require a valid finalized CFG");
    if (!charge(w, g->block_count)) return false;
    for (size_t i = 0; i < g->block_count; i++) {
        const xdc_ir_block *b = g->blocks + i;
        if (b->successor_count > 2 || b->predecessor_count > 2 * g->block_count || (b->predecessor_count && !b->predecessors))
            return fail(w->result, "invalid natural loop CFG edges");
        if (!charge(w, b->successor_count + b->predecessor_count)) return false;
        for (unsigned e = 0; e < b->successor_count; e++)
            if (b->successors[e] >= g->block_count || (b->reachable && !g->blocks[b->successors[e]].reachable))
                return fail(w->result, "invalid natural loop CFG successor");
        for (size_t p = 0; p < b->predecessor_count; p++)
            if (b->predecessors[p] >= g->block_count) return fail(w->result, "invalid natural loop CFG predecessor");
    }
    return true;
}
/* The residual graph is acyclic iff every cycle has a dominance backedge.
 * This catches irreducible cycles even when an unrelated natural loop exists. */
static bool residual_acyclic(loop_work *w, const xdc_ir_graph *g, uint32_t *queue, uint32_t *indegrees, bool *acyclic)
{
    size_t reachable = 0, head = 0, tail = 0;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            reachable++;
            const xdc_ir_block *block = g->blocks + b;
            if (!charge(w, 1 + block->successor_count)) return false;
            for (unsigned e = 0; e < block->successor_count; e++) {
                uint32_t to = block->successors[e];
                if (!xdc_ir_dominates(g, to, (uint32_t)b)) indegrees[to]++;
            }
        }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && !indegrees[b]) queue[tail++] = (uint32_t)b;
    while (head < tail) {
        uint32_t id = queue[head++];
        const xdc_ir_block *b = g->blocks + id;
        if (!charge(w, 1 + b->successor_count)) return false;
        for (unsigned e = 0; e < b->successor_count; e++) {
            uint32_t to = b->successors[e];
            if (!xdc_ir_dominates(g, to, id) && !--indegrees[to]) queue[tail++] = to;
        }
    }
    *acyclic = tail == reachable;
    return true;
}
static bool reverse_members(loop_work *w, const xdc_ir_graph *g, loop_state *s, size_t index, uint32_t *queue, bool *reducible)
{
    xdc_loop *loop = s->loops + index;
    size_t head = 0, tail = 0;
    include(s, index, loop->header);
    for (size_t e = 0; e < loop->backedge_count; e++) {
        uint32_t from = loop->backedges[e].from;
        if (!has(s, index, from)) {
            include(s, index, from);
            queue[tail++] = from;
        }
    }
    while (head < tail) {
        uint32_t id = queue[head++];
        const xdc_ir_block *b = g->blocks + id;
        if (!charge(w, 1 + b->predecessor_count)) return false;
        for (size_t p = 0; p < b->predecessor_count; p++) {
            uint32_t pred = b->predecessors[p];
            if (!g->blocks[pred].reachable) continue;
            if (!xdc_ir_dominates(g, loop->header, pred)) {
                *reducible = false;
                return true;
            }
            if (!has(s, index, pred)) {
                include(s, index, pred);
                queue[tail++] = pred;
            }
        }
    }
    if (!charge(w, g->block_count)) return false;
    for (size_t b = 0; b < g->block_count; b++)
        if (has(s, index, (uint32_t)b)) loop->member_count++;
    uint32_t *members = malloc(loop->member_count * sizeof(*members));
    if (!members) return fail(w->result, "cannot allocate natural loop members");
    loop->members = members;
    size_t next = 0;
    for (size_t b = 0; b < g->block_count; b++)
        if (has(s, index, (uint32_t)b)) members[next++] = (uint32_t)b;
    return true;
}
/* A second pass populates exact edge arrays after counting. Both passes retain
 * duplicate edges, rather than confusing edge identity with block identity. */
static bool boundaries(loop_work *w, const xdc_ir_graph *g, loop_state *s, size_t index, bool *reducible)
{
    xdc_loop *loop = s->loops + index;
    for (unsigned pass = 0; pass < 2; pass++) {
        size_t entries = 0, exits = 0;
        for (size_t b = 0; b < g->block_count; b++)
            if (g->blocks[b].reachable) {
                const xdc_ir_block *block = g->blocks + b;
                bool from = has(s, index, (uint32_t)b);
                if (!charge(w, 1 + block->successor_count)) return false;
                for (unsigned e = 0; e < block->successor_count; e++) {
                    uint32_t to = block->successors[e];
                    bool into = has(s, index, to);
                    xdc_loop_edge edge = {(uint32_t)b, to, e};
                    if (!from && into) {
                        if (to != loop->header) {
                            *reducible = false;
                            return true;
                        }
                        if (pass) ((xdc_loop_edge *)loop->entries)[entries] = edge;
                        entries++;
                    } else if (from && !into) {
                        if (pass) ((xdc_loop_edge *)loop->exits)[exits] = edge;
                        exits++;
                    }
                }
            }
        if (!pass) {
            loop->entry_count = entries;
            loop->exit_count = exits;
            if (entries && !(loop->entries = malloc(entries * sizeof(*loop->entries)))) return fail(w->result, "cannot allocate natural loop entries");
            if (exits && !(loop->exits = malloc(exits * sizeof(*loop->exits)))) return fail(w->result, "cannot allocate natural loop exits");
        }
    }
    if (loop->entry_count) {
        uint32_t outside = loop->entries[0].from;
        for (size_t e = 1; e < loop->entry_count; e++)
            if (loop->entries[e].from != outside) {
                outside = XDC_IR_NONE;
                break;
            }
        loop->outside_predecessor = outside;
        if (outside != XDC_IR_NONE && g->blocks[outside].successor_count == 1) loop->preheader = outside;
    }
    return true;
}
static bool nesting(loop_work *w, const xdc_ir_graph *g, loop_state *s, bool *reducible)
{
    for (size_t a = 0; a < s->count; a++)
        for (size_t b = a + 1; b < s->count; b++) {
            bool overlap = false, a_in_b = true, b_in_a = true;
            if (!charge(w, s->words)) return false;
            for (size_t n = 0; n < s->words; n++) {
                uint64_t x = s->members[a * s->words + n], y = s->members[b * s->words + n];
                overlap |= (x & y) != 0;
                a_in_b &= (x & ~y) == 0;
                b_in_a &= (y & ~x) == 0;
            }
            if (!overlap) continue;
            if (a_in_b == b_in_a) {
                *reducible = false;
                return true;
            }
            size_t child = a_in_b ? a : b, parent = a_in_b ? b : a;
            uint32_t old = s->loops[child].parent;
            if (old == XDC_IR_NONE || s->loops[parent].member_count < s->loops[old].member_count) s->loops[child].parent = (uint32_t)parent;
        }
    for (size_t a = 0; a < s->count; a++) {
        uint32_t parent = s->loops[a].parent;
        s->loops[a].depth = 1;
        while (parent != XDC_IR_NONE) {
            if (!charge(w, 1)) return false;
            s->loops[a].depth++;
            parent = s->loops[parent].parent;
        }
        if (!charge(w, s->loops[a].member_count)) return false;
        for (size_t m = 0; m < s->loops[a].member_count; m++) {
            uint32_t block = s->loops[a].members[m], old = s->innermost[block];
            if (old == XDC_IR_NONE || s->loops[a].member_count < s->loops[old].member_count) s->innermost[block] = (uint32_t)a;
        }
    }
    (void)g;
    return true;
}
bool xdc_loops_init(xdc_loops *a, const xdc_ir_graph *g, size_t limit)
{
    if (!a) return false;
    memset(a, 0, sizeof(*a));
    a->graph = g;
    loop_work work = {a, limit ? limit : 4194304};
    if (!validate(&work, g)) return false;
    loop_state *s = calloc(1, sizeof(*s));
    uint32_t *queue = NULL, *counts = NULL;
    bool ok = false, reducible = true;
    if (!s) return fail(a, "cannot allocate natural loop state");
    s->words = (g->block_count + 63) / 64;
    s->by_header = malloc(g->block_count * sizeof(*s->by_header));
    s->innermost = malloc(g->block_count * sizeof(*s->innermost));
    queue = malloc(g->block_count * sizeof(*queue));
    counts = calloc(g->block_count, sizeof(*counts));
    if (!s->by_header || !s->innermost || !queue || !counts) {
        fail(a, "cannot allocate natural loop CFG tables");
        goto done;
    }
    for (size_t b = 0; b < g->block_count; b++) s->by_header[b] = s->innermost[b] = XDC_IR_NONE;
    if (!residual_acyclic(&work, g, queue, counts, &reducible)) goto done;
    if (!reducible) {
        ok = true;
        goto done;
    }
    memset(counts, 0, g->block_count * sizeof(*counts));
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            const xdc_ir_block *block = g->blocks + b;
            if (!charge(&work, 1 + block->successor_count)) goto done;
            for (unsigned e = 0; e < block->successor_count; e++) {
                uint32_t to = block->successors[e];
                if (xdc_ir_dominates(g, to, (uint32_t)b)) counts[to]++;
            }
        }
    for (size_t b = 0; b < g->block_count; b++)
        if (counts[b]) s->by_header[b] = (uint32_t)s->count++;
    if (s->count) {
        if (s->count > SIZE_MAX / s->words || s->count * s->words > SIZE_MAX / sizeof(*s->members) || !charge(&work, s->count * s->words)) {
            if (!a->error) fail(a, "natural loop table size overflow");
            goto done;
        }
        s->loops = calloc(s->count, sizeof(*s->loops));
        s->members = calloc(s->count * s->words, sizeof(*s->members));
        /* state_free must not inspect loop records if their allocation failed. */
        if (!s->loops) {
            s->count = 0;
            fail(a, "cannot allocate natural loop records");
            goto done;
        }
        if (!s->members) {
            fail(a, "cannot allocate natural loop membership");
            goto done;
        }
        for (size_t b = 0; b < g->block_count; b++)
            if (counts[b]) {
                xdc_loop *loop = s->loops + s->by_header[b];
                loop->header = (uint32_t)b;
                loop->entry_header = b == 0;
                loop->parent = loop->outside_predecessor = loop->preheader = XDC_IR_NONE;
                loop->backedges = malloc(counts[b] * sizeof(*loop->backedges));
                if (!loop->backedges) {
                    fail(a, "cannot allocate natural loop backedges");
                    goto done;
                }
            }
        for (size_t b = 0; b < g->block_count; b++)
            if (g->blocks[b].reachable) {
                const xdc_ir_block *block = g->blocks + b;
                if (!charge(&work, 1 + block->successor_count)) goto done;
                for (unsigned e = 0; e < block->successor_count; e++) {
                    uint32_t to = block->successors[e];
                    if (xdc_ir_dominates(g, to, (uint32_t)b)) {
                        xdc_loop *loop = s->loops + s->by_header[to];
                        ((xdc_loop_edge *)loop->backedges)[loop->backedge_count++] = (xdc_loop_edge){(uint32_t)b, to, e};
                    }
                }
            }
        for (size_t n = 0; n < s->count; n++) {
            if (!reverse_members(&work, g, s, n, queue, &reducible)) goto done;
            if (!reducible) {
                ok = true;
                goto done;
            }
            if (!boundaries(&work, g, s, n, &reducible)) goto done;
            if (!reducible) {
                ok = true;
                goto done;
            }
        }
        if (!nesting(&work, g, s, &reducible)) goto done;
    }
    ok = true;
done:
    free(queue);
    free(counts);
    if (ok && reducible) {
        a->state = s;
        a->loops = s->loops;
        a->loop_count = s->count;
        a->reducible = true;
    } else state_free(s);
    return ok;
}
