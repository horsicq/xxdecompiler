/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_SUPPORT_H
#define XDC_SUPPORT_H
#include "xxdecompiler_internal.h"
typedef struct xdc_arena_chunk xdc_arena_chunk;
typedef struct xdc_arena
{
    xdc_arena_chunk *chunks;
    size_t used, limit;
    xxdecompiler_status status;
} xdc_arena;
void xdc_arena_init(xdc_arena *, size_t);
/* Fundamental scalar alignment. Zero sizes are invalid. Cap includes headers. */
void *xdc_arena_alloc(xdc_arena *, size_t);
void xdc_arena_free(xdc_arena *);
typedef struct xdc_writer
{
    xdc_buffer text;
    unsigned indent;
    bool start;
} xdc_writer;
void xdc_writer_init(xdc_writer *, size_t);
bool xdc_writer_indent(xdc_writer *, int);
bool xdc_writer_write(xdc_writer *, const char *);
/* Metadata comments escape controls and all non-ASCII bytes. */
bool xdc_writer_comment(xdc_writer *, const char *);
/* Escaped comment payload, without a prefix or newline. */
bool xdc_writer_comment_text(xdc_writer *, const char *);
void xdc_writer_free(xdc_writer *);
/* Ordered trees can use a larger table without iterative analysis. */
#define XDC_GRAPH_MAX_BLOCKS 1024u
#define XDC_GRAPH_ITERATIVE_MAX_BLOCKS 512u
typedef struct xdc_graph
{
    size_t count, entry;
    uint8_t *edges, *dom, *postdom, *loops, *reachable, *exiting;
    size_t *loop_parent;
    bool reducible, analyzed;
    uint64_t work;
    xxdecompiler_status status;
} xdc_graph;
xxdecompiler_status xdc_graph_init(xdc_graph *, size_t, size_t);
bool xdc_graph_edge(xdc_graph *, size_t, size_t);
xxdecompiler_status xdc_graph_analyze(xdc_graph *);
void xdc_graph_free(xdc_graph *);
#endif
