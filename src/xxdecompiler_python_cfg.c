/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_norm.h"
#include "xxdecompiler_python_k86.h" /* K86 */
#include <string.h>
static bool varint(const uint8_t *bytes, size_t size, size_t *at, uint32_t *value)
{
    uint32_t x = 0;
    unsigned steps = 0;
    uint8_t b;
    do
    {
        if (*at >= size || ++steps > 6 || x > (UINT32_MAX >> 6))
            return false;
        b = bytes[(*at)++];
        x = (x << 6) | (b & 63);
    } while (b & 64);
    *value = x;
    return true;
}
/* I14: the raw handler (target, depth/lasti word) that covers one code unit; false when none does. */
static bool raw_handler(const xxbyte_python_code_view *v, uint32_t unit, uint32_t *target, uint32_t *dl)
{
    size_t at = 0;
    while (at < v->exception_table_size)
    {
        uint32_t start, length, t, d;
        if (!varint(v->exception_table, v->exception_table_size, &at, &start)
            || !varint(v->exception_table, v->exception_table_size, &at, &length)
            || !varint(v->exception_table, v->exception_table_size, &at, &t)
            || !varint(v->exception_table, v->exception_table_size, &at, &d)) return false;
        if (unit >= start && unit - start < length) { *target = t; *dl = d; return true; }
    }
    return false;
}
bool py_exception_entries(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *a,
    py_exception **entries, size_t *count, xxdecompiler_unit_code_result *r)
{
    size_t at = 0, ecap = v->exception_table_size / 4 + 1;
    *count = 0;
    if (ecap > SIZE_MAX / sizeof(py_exception)) return false;
    *entries = (py_exception *)xdc_arena_alloc(a, ecap * sizeof(py_exception));
    if (!*entries)
    {
        py_reason(r, NULL, "graph allocation limit");
        return false;
    }
    while (at < v->exception_table_size)
    {
        uint32_t start, length, target, dl;
        py_exception *e = *entries + *count;
        if (!varint(v->exception_table, v->exception_table_size, &at, &start)
            || !varint(v->exception_table, v->exception_table_size, &at, &length)
            || !varint(v->exception_table, v->exception_table_size, &at, &target)
            || !varint(v->exception_table, v->exception_table_size, &at, &dl) || !length || start >= n->units
            || length > n->units - 1 - start || target >= n->units - 1 || n->offsets[start] == PY_NO_INDEX
            || n->offsets[start + length] == PY_NO_INDEX || n->offsets[target] == PY_NO_INDEX)
        {
            py_reason(r, NULL, "exception graph invalid ordered entry");
            return false;
        }
        e->first = n->offsets[start];
        e->end = n->offsets[start + length];
        e->target = n->offsets[target];
        e->depth = dl >> 1;
        e->lasti = dl & 1;
        e->handler_items = 1;
        if (e->depth + 1 + e->lasti > (uint32_t)v->metadata.stacksize)
        {
            py_reason(r, NULL, "exception handler stack exceeds stacksize");
            return false;
        }
        ++*count;
    }
    /* I14: 3.14 NOT_TAKEN cannot raise, and normalization aliases it to the next instruction, so a handler of its own
     * vanishes from the graph. Between a branch and a next instruction that share one handler, the assembler gives
     * the marker that handler or none (other neighbourhoods also occur, e.g. finally copies, and are not judged). */
    if (v->mode == XXBYTE_PYTHON_MODE(3, 14) && *count)
        for (uint32_t unit = 1; unit + 1 < n->units; unit++)
        {
            uint32_t t, d, bt, bd, nt, nd, branch;
            if (strcmp(xxbyte_python_opname(v->mode, v->code[unit * 2u]), "NOT_TAKEN") || n->offsets[unit] == PY_NO_INDEX
                || !n->offsets[unit] || n->offsets[unit] >= n->count || !raw_handler(v, unit, &t, &d)) continue;
            branch = (uint32_t)(n->ops[n->offsets[unit] - 1].offset / 2u);
            if (!raw_handler(v, branch, &bt, &bd) || !raw_handler(v, unit + 1, &nt, &nd) || bt != nt || bd != nd) continue;
            if (t != bt || d != bd)
            {
                py_reason(r, NULL, "3.14 NOT_TAKEN marker has a handler its branch and successor do not share");
                return false;
            }
        }
    return py_k86_not_taken(v, n, r) && py_k86_else_zone(v, n, *entries, *count, r) && py_k86_entry_resume(v, r); /* K86 */
}
/* Ordered trees, such as a sequence of tests with early returns, have
 * exactly one predecessor per non-entry block. Dominators are the parent
 * path. A split has no common postdominator below it because the branches
 * do not rejoin. Two passes suffice to populate the existing dense tables. */
static void analyze_tree(xdc_graph *g, const size_t *parent, const size_t *only_child)
{
    size_t n = g->count;
    for (size_t i = 0; i < n; ++i)
    {
        g->reachable[i] = g->exiting[i] = 1;
        g->loop_parent[i] = SIZE_MAX;
        if (i) memcpy(g->dom + i * n, g->dom + parent[i] * n, n);
        g->dom[i * n + i] = 1;
    }
    for (size_t i = n; i-- > 0;)
    {
        if (only_child[i] != SIZE_MAX) memcpy(g->postdom + i * n, g->postdom + only_child[i] * n, n);
        g->postdom[i * n + i] = 1;
    }
    g->work = 2 * n;
    g->analyzed = g->reducible = true;
}

bool py_graphs(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *a, py_cfg *g, xxdecompiler_unit_code_result *r)
{
    uint8_t *split;
    size_t blocks = 0;
    memset(g, 0, sizeof(*g));
    split = (uint8_t *)xdc_arena_alloc(a, n->count + 1);
    g->block_at = (uint32_t *)xdc_arena_alloc(a, (n->count + 1) * sizeof(uint32_t));
    if (!split || !g->block_at || !py_exception_entries(v, n, a, &g->exceptions, &g->exception_count, r))
    {
        py_reason(r, NULL, "graph allocation limit");
        return false;
    }
    memset(split, 0, n->count + 1);
    split[0] = split[n->count] = 1;
    for (size_t i = 0; i < n->count; i++)
    {
        const py_op *p = n->ops + i;
        if (p->flags & (PY_JUMP | PY_SETUP)) split[p->target] = 1;
        if (p->flags & (PY_JUMP | PY_STOP)) split[i + 1] = 1;
    }
    for (size_t i = 0; i < g->exception_count; i++)
    {
        const py_exception *e = g->exceptions + i;
        split[e->first] = split[e->end] = split[e->target] = 1;
    }
    if (v->mode >= XXBYTE_PYTHON_MODE(3, 6) && v->mode <= XXBYTE_PYTHON_MODE(3, 10))
    {
        bool protected_code = false;
        for (size_t i = 0; i < n->count; i++) protected_code |= (n->ops[i].flags & PY_SETUP) != 0;
        if (protected_code && !py_legacy_exceptions(v, n, a, g, r)) return false;
        for (size_t i = 0; i < g->exception_count; i++)
        {
            const py_exception *e = g->exceptions + i;
            split[e->first] = split[e->end] = split[e->target] = 1;
        }
    }
    for (size_t i = 0; i < n->count; i++)
        blocks += split[i] != 0;
    if (!blocks || blocks > XDC_GRAPH_MAX_BLOCKS)
    {
        py_reason(r, NULL, "normal graph exceeds 1024 block analysis limit");
        return false;
    }
    g->blocks = (py_block *)xdc_arena_alloc(a, blocks * sizeof(*g->blocks));
    g->flow_reachable = (uint8_t *)xdc_arena_alloc(a, blocks);
    g->input_depths = (int32_t *)xdc_arena_alloc(a, blocks * sizeof(int32_t));
    if (!g->blocks || !g->flow_reachable || !g->input_depths || xdc_graph_init(&g->normal, blocks, 0) != XXDECOMPILER_OK)
    {
        py_reason(r, NULL, "normal graph allocation limit");
        return false;
    }
    blocks = 0;
    memset(g->flow_reachable, 0, g->normal.count);
    for (uint32_t i = 0; i < n->count; i++)
    {
        if (split[i])
        {
            if (blocks)
                g->blocks[blocks - 1].end = i;
            g->blocks[blocks++].first = i;
        }
        g->block_at[i] = (uint32_t)blocks - 1;
    }
    g->blocks[blocks - 1].end = (uint32_t)n->count;
    g->block_at[n->count] = (uint32_t)blocks;
    bool tree = true;
    size_t parent[XDC_GRAPH_MAX_BLOCKS], only_child[XDC_GRAPH_MAX_BLOCKS];
    for (size_t i = 0; i < blocks; ++i) parent[i] = SIZE_MAX;
    for (size_t i = 0; i < blocks; i++)
    {
        const py_op *p = n->ops + g->blocks[i].end - 1;
        size_t targets[2], count = 0;
        if (p->flags & PY_JUMP)
            targets[count++] = g->block_at[p->target];
        if (!(p->flags & PY_STOP) && (!(p->flags & PY_JUMP) || (p->flags & PY_COND)) && i + 1 < blocks
            && (!count || targets[0] != i + 1))
            targets[count++] = i + 1;
        if (i && parent[i] == SIZE_MAX) tree = false;
        only_child[i] = count == 1 ? targets[0] : SIZE_MAX;
        for (size_t j = 0; j < count; ++j)
        {
            size_t to = targets[j];
            if (!xdc_graph_edge(&g->normal, i, to) || to <= i || parent[to] != SIZE_MAX) tree = false;
            else parent[to] = i;
        }
    }
    if (tree)
        analyze_tree(&g->normal, parent, only_child);
    else if (blocks > XDC_GRAPH_ITERATIVE_MAX_BLOCKS)
    {
        py_reason(r, NULL, "normal graph exceeds 512 block iterative analysis limit");
        return false;
    }
    else if (xdc_graph_analyze(&g->normal) != XXDECOMPILER_OK)
    {
        py_reason(r, NULL, "normal graph analysis work limit");
        return false;
    }
    return true;
}
