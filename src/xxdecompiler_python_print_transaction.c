/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include <string.h>

/* Log only newly consumed value identities. Rollback restores the exact
 * prefix, including marks owned by an enclosing signature or expression.
 * Geometric storage is bounded by the existing identity bitmap and arena. */
bool py_print_mark(py_source *s, uint32_t identity)
{
    if (!s->printed || identity >= s->printed_count) return true;
    if (s->printed[identity]) return false;
    if (s->print_used == s->print_capacity)
    {
        size_t cap = s->print_capacity ? s->print_capacity : 64;
        if (cap > s->printed_count) cap = s->printed_count;
        if (cap <= s->print_capacity)
            cap = s->print_capacity > s->printed_count / 2 ? s->printed_count : s->print_capacity * 2;
        if (cap <= s->print_used || cap > SIZE_MAX / sizeof(uint32_t) || s->print_used > s->print_work) return false;
        uint32_t *log = (uint32_t *)xdc_arena_alloc(&s->arena, cap * sizeof(*log));
        if (!log) return false;
        if (s->print_used) memcpy(log, s->print_log, s->print_used * sizeof(*log));
        s->print_work -= s->print_used;
        s->print_log = log;
        s->print_capacity = cap;
    }
    s->print_log[s->print_used++] = identity;
    s->printed[identity] = 1;
    return true;
}
static void unpublish(py_source *s, size_t index, unsigned depth)
{
    if (index >= s->count || depth > 64) return;
    py_code *c = s->codes + index;
    c->published = c->detached = 0;
    for (size_t child = c->detached_first; child < s->count; child = s->codes[child].detached_next)
        unpublish(s, child, depth + 1);
}
void py_print_abort(py_source *s, size_t index, size_t checkpoint)
{
    /* Each popped entry was charged by an earlier print. No new expression
     * traversal or evaluation is introduced by an aborted candidate. */
    while (s->print_used > checkpoint) s->printed[s->print_log[--s->print_used]] = 0;
    unpublish(s, index, 0);
}
