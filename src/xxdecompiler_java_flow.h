/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_JAVA_FLOW_H
#define XXDECOMPILER_JAVA_FLOW_H
#include "xxdecompiler_internal.h"
#include <string.h>

/* Blocks in code order. A conditional jumps to target or falls through to
 * the next block. Its fallthrough condition follows its statements in text.
 * An optional loop update is a final, single statement in the latch. */
typedef struct java_block {
    enum { JAVA_NEXT, JAVA_STOP, JAVA_JUMP, JAVA_TEST } kind;
    size_t target;
    const xdc_buffer *text;
    size_t begin, end, condition_end, update;
    bool has_update;
} java_block;

static void java_indent(xdc_buffer *out, unsigned depth)
{
    while (depth--) xdc_append(out, "    ");
}
static void java_statements(xdc_buffer *out, const java_block *b, unsigned depth, unsigned margin)
{
    for (size_t pos = b->begin; pos < b->end && !out->status;) {
        const char *line = b->text->data + pos, *end = memchr(line, '\n', b->end - pos);
        size_t length = end ? (size_t)(end - line) + 1 : b->end - pos, skip = 0;
        while (skip < length && skip < margin && line[skip] == ' ') ++skip;
        java_indent(out, depth);
        xdc_append_n(out, line + skip, length - skip);
        pos += length;
    }
}
/* Validate every edge before choosing this form (out == NULL), then walk
 * the same regions to emit. Each arm can only return or enter its stated
 * successor. An unaccounted jump, a switch or a cross-edge uses dispatch. */
static bool java_region(java_block *blocks, size_t first, size_t end, size_t exit, unsigned depth, unsigned margin, xdc_buffer *out)
{
    if (depth > 64) return false;
    for (size_t i = first; i < end;) {
        java_block *b = blocks + i;
        if (b->kind != JAVA_TEST) {
            if (b->kind == JAVA_STOP) {
                if (i + 1 != end) return false;
            } else if ((b->kind == JAVA_JUMP ? b->target : i + 1) != (i + 1 == end ? exit : i + 1)) return false;
            if (out) java_statements(out, b, depth, margin);
            ++i;
            continue;
        }
        size_t split = b->target;
        if (split <= i + 1 || split > end || (split == end && exit != end)) return false;
        java_block *last = blocks + split - 1;
        const bool loop = last->kind == JAVA_JUMP && last->target == i;
        const bool both = last->kind == JAVA_JUMP && last->target > split;
        const size_t join = both ? last->target : split;
        if (join > end || (join == end && exit != end)) return false;
        if (out) {
            const char *condition = b->text->data + b->end;
            const size_t length = b->condition_end - b->end;
            if (loop && b->begin != b->end) {
                /* Re-evaluate the header statements on every iteration. */
                java_indent(out, depth);
                xdc_append(out, "while (true) {\n");
                java_statements(out, b, depth + 1, margin);
                java_indent(out, depth + 1);
                xdc_append(out, "if (!(");
                xdc_append_n(out, condition, length);
                xdc_append(out, ")) break;\n");
            } else {
                java_statements(out, b, depth, margin);
                java_indent(out, depth);
                const bool counted = loop && last->has_update && last->end > last->update + margin + 2;
                xdc_append(out, !loop ? "if (" : counted ? "for (; " : "while (");
                xdc_append_n(out, condition, length);
                if (counted) {
                    xdc_append(out, "; ");
                    xdc_append_n(out, last->text->data + last->update + margin, last->end - last->update - margin - 2);
                    last->end = last->update; /* The update now runs on the loop edge. */
                }
                xdc_append(out, ") {\n");
            }
        }
        if (!java_region(blocks, i + 1, split, loop ? i : join, depth + 1, margin, out)) return false;
        if (both) {
            if (out) {
                java_indent(out, depth);
                xdc_append(out, "} else {\n");
            }
            if (!java_region(blocks, split, join, join, depth + 1, margin, out)) return false;
        }
        if (out) {
            java_indent(out, depth);
            xdc_append(out, "}\n");
        }
        i = join;
    }
    return true;
}
#endif
