/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_support.h"
#include <stdlib.h>
#include <string.h>
/* MSVC's C11 mode does not provide max_align_t. This union supplies the
 * fundamental scalar alignment on our C11 targets, including long double. */
typedef union xdc_alignment
{
    long double real;
    void *pointer;
    uint64_t integer;
} xdc_alignment;
struct xdc_arena_chunk
{
    struct xdc_arena_chunk *next;
    xdc_alignment alignment;
};
void xdc_arena_init(xdc_arena *a, size_t cap)
{
    memset(a, 0, sizeof(*a));
    a->limit = cap;
}
void *xdc_arena_alloc(xdc_arena *a, size_t size)
{
    xdc_arena_chunk *c;
    if (!a || a->status != XXDECOMPILER_OK)
        return NULL;
    if (!size)
    {
        a->status = XXDECOMPILER_INVALID_ARGUMENT;
        return NULL;
    }
    if (a->used > a->limit || sizeof(*c) > a->limit - a->used || size > a->limit - a->used - sizeof(*c))
    {
        a->status = XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    c = (xdc_arena_chunk *)malloc(sizeof(*c) + size);
    if (!c)
    {
        a->status = XXDECOMPILER_OUT_OF_MEMORY;
        return NULL;
    }
    c->next = a->chunks;
    a->chunks = c;
    a->used += sizeof(*c) + size;
#ifdef XDC_ARENA_DEBUG_FILL
    /* Test builds: fresh storage is never zero, so a read of an unwritten
     * pointer or count is not hidden by a lucky zero page. */
    memset(c + 1, 0xA5, size);
#endif
    return c + 1;
}
void xdc_arena_free(xdc_arena *a)
{
    xdc_arena_chunk *c, *next;
    if (!a)
        return;
    for (c = a->chunks; c; c = next)
    {
        next = c->next;
        free(c);
    }
    memset(a, 0, sizeof(*a));
}
