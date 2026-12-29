/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_support.h"
#include <stdlib.h>
#include <string.h>
#define AT(m, a, b) ((m)[(a) * n + (b)])
#define TICK()                                                                                                                             \
    do                                                                                                                                     \
    {                                                                                                                                      \
        if (++g->work > UINT64_C(268435456))                                                                                               \
            return g->status = XXDECOMPILER_LIMIT_REACHED;                                                                                 \
    } while (0)
xxdecompiler_status xdc_graph_init(xdc_graph *g, size_t n, size_t entry)
{
    memset(g, 0, sizeof(*g));
    if (!n || entry >= n)
        return g->status = XXDECOMPILER_INVALID_ARGUMENT;
    if (n > XDC_GRAPH_MAX_BLOCKS)
        return g->status = XXDECOMPILER_LIMIT_REACHED;
    g->edges = (uint8_t *)calloc(n * n * 4 + n * 2, 1);
    g->loop_parent = (size_t *)malloc(n * sizeof(size_t));
    if (!g->edges || !g->loop_parent)
    {
        xdc_graph_free(g);
        return g->status = XXDECOMPILER_OUT_OF_MEMORY;
    }
    g->count = n;
    g->entry = entry;
    g->dom = g->edges + n * n;
    g->postdom = g->dom + n * n;
    g->loops = g->postdom + n * n;
    g->reachable = g->loops + n * n;
    g->exiting = g->reachable + n;
    return XXDECOMPILER_OK;
}
bool xdc_graph_edge(xdc_graph *g, size_t from, size_t to)
{
    if (!g || g->status != XXDECOMPILER_OK)
        return false;
    if (from >= g->count || to >= g->count)
    {
        g->status = XXDECOMPILER_INVALID_ARGUMENT;
        return false;
    }
    g->edges[from * g->count + to] = 1;
    g->analyzed = false;
    return true;
}
xxdecompiler_status xdc_graph_analyze(xdc_graph *g)
{
    size_t n = g->count, a, b, c, h;
    bool changed;
    size_t indegree[XDC_GRAPH_MAX_BLOCKS], queue[XDC_GRAPH_MAX_BLOCKS], head = 0, tail = 0, seen = 0, reachable = 0;
    if (g->status != XXDECOMPILER_OK)
        return g->status;
    if (!n)
        return g->status = XXDECOMPILER_INVALID_ARGUMENT;
    if (n > XDC_GRAPH_ITERATIVE_MAX_BLOCKS)
        return g->status = XXDECOMPILER_LIMIT_REACHED;
    g->work = 0;
    g->analyzed = false;
    memset(g->dom, 0, n * n * 3 + n * 2);
    g->reachable[g->entry] = 1;
    do
    {
        changed = false;
        for (a = 0; a < n; ++a)
            for (b = 0; b < n; ++b)
            {
                TICK();
                if (g->reachable[a] && AT(g->edges, a, b) && !g->reachable[b])
                {
                    g->reachable[b] = 1;
                    changed = true;
                }
            }
    } while (changed);
    for (a = 0; a < n; ++a)
        if (g->reachable[a])
        {
            bool exit = true;
            ++reachable;
            for (b = 0; b < n; ++b)
                if (AT(g->edges, a, b))
                    exit = false;
            g->exiting[a] = (uint8_t)exit;
        }
    do
    {
        changed = false;
        for (a = 0; a < n; ++a)
            for (b = 0; b < n; ++b)
            {
                TICK();
                if (g->reachable[a] && AT(g->edges, a, b) && g->exiting[b] && !g->exiting[a])
                {
                    g->exiting[a] = 1;
                    changed = true;
                }
            }
    } while (changed);
    for (a = 0; a < n; ++a)
        for (b = 0; b < n; ++b)
        {
            AT(g->dom, a, b) = g->reachable[a] && (a == g->entry ? b == a : g->reachable[b]);
            AT(g->postdom, a, b) = g->exiting[a] ? g->exiting[b] : a == b;
        }
    do
    {
        changed = false;
        for (a = 0; a < n; ++a)
            for (b = 0; b < n; ++b)
                if (g->reachable[a] && a != g->entry && a != b)
                {
                    uint8_t value = g->reachable[b];
                    for (c = 0; c < n && value; ++c)
                    {
                        TICK();
                        if (g->reachable[c] && AT(g->edges, c, a) && !AT(g->dom, c, b))
                            value = 0;
                    }
                    if (AT(g->dom, a, b) != value)
                    {
                        AT(g->dom, a, b) = value;
                        changed = true;
                    }
                }
    } while (changed);
    do
    {
        changed = false;
        for (a = 0; a < n; ++a)
            for (b = 0; b < n; ++b)
                if (g->exiting[a] && a != b)
                {
                    uint8_t value = g->exiting[b];
                    bool successor = false;
                    for (c = 0; c < n; ++c)
                    {
                        TICK();
                        if (AT(g->edges, a, c))
                        {
                            successor = true;
                            if (!AT(g->postdom, c, b))
                                value = 0;
                        }
                    }
                    if (!successor)
                        value = 0;
                    if (AT(g->postdom, a, b) != value)
                    {
                        AT(g->postdom, a, b) = value;
                        changed = true;
                    }
                }
    } while (changed);
    /* Natural loops merge all backedges with the same dominating header. */
    for (a = 0; a < n; ++a)
        for (h = 0; h < n; ++h)
            if (g->reachable[a] && AT(g->edges, a, h) && AT(g->dom, a, h))
            {
                AT(g->loops, h, h) = AT(g->loops, h, a) = 1;
                do
                {
                    changed = false;
                    for (b = 0; b < n; ++b)
                        if (b != h && AT(g->loops, h, b))
                            for (c = 0; c < n; ++c)
                            {
                                TICK();
                                if (g->reachable[c] && AT(g->edges, c, b) && !AT(g->loops, h, c))
                                {
                                    AT(g->loops, h, c) = 1;
                                    changed = true;
                                }
                            }
                } while (changed);
            }
    for (h = 0; h < n; ++h)
    {
        size_t best = n + 1;
        g->loop_parent[h] = SIZE_MAX;
        if (!AT(g->loops, h, h))
            continue;
        for (a = 0; a < n; ++a)
            if (a != h && AT(g->loops, a, h))
            {
                bool contains = true, strict = false;
                size_t size = 0;
                for (b = 0; b < n; ++b)
                {
                    TICK();
                    size += AT(g->loops, a, b);
                    if (AT(g->loops, h, b) && !AT(g->loops, a, b))
                        contains = false;
                    if (AT(g->loops, a, b) && !AT(g->loops, h, b))
                        strict = true;
                }
                if (contains && strict && size < best)
                {
                    g->loop_parent[h] = a;
                    best = size;
                }
            }
    }
    /* Removing domination backedges must leave a DAG for reducibility. */
    memset(indegree, 0, n * sizeof(*indegree));
    for (a = 0; a < n; ++a)
        for (b = 0; b < n; ++b)
            if (g->reachable[a] && AT(g->edges, a, b) && !AT(g->dom, a, b))
                ++indegree[b];
    for (a = 0; a < n; ++a)
        if (g->reachable[a] && !indegree[a])
            queue[tail++] = a;
    while (head < tail)
    {
        a = queue[head++];
        ++seen;
        for (b = 0; b < n; ++b)
            if (AT(g->edges, a, b) && !AT(g->dom, a, b) && !--indegree[b])
                queue[tail++] = b;
    }
    g->reducible = seen == reachable;
    g->analyzed = true;
    return XXDECOMPILER_OK;
}
void xdc_graph_free(xdc_graph *g)
{
    if (!g)
        return;
    free(g->edges);
    free(g->loop_parent);
    memset(g, 0, sizeof(*g));
}
#undef AT
#undef TICK
