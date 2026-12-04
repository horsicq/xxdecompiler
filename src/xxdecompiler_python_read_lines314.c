/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A second, bounded physical-line plan for expressions containing conditional
 * values. Read leaves are visited in printed order. Position data chooses
 * whitespace only; the unchanged borrow model must then prove every flag. */
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define READ_CAP 512u
typedef struct read_line { py_expr *node; bool old; } read_line;
typedef struct read_plan
{
    py_source *s;
    py_code *c;
    read_line *reads;
    size_t count, breaks, visited;
    int32_t previous;
} read_plan;
static int32_t line(const py_code *c, uint32_t offset)
{
    size_t lo = 0, hi = c->release314->position_count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        const xxbyte_python_position *p = c->release314->positions + mid;
        if (offset < p->start) hi = mid;
        else if (offset >= p->end) lo = mid + 1;
        else return p->line;
    }
    return -1;
}
static bool expression(read_plan *p, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || ++p->visited > 16384 || !p->s->work) return false;
    --p->s->work;
    if (e->kind == PE_FUNCTION || e->kind == PE_CLASS || e->kind == PE_GENEXPR || e->kind == PE_COMPREHENSION
        || e->kind == PE_ANNOTATION) return true;
    if (e->kind == PE_TEMPLATE || e->kind == PE_COMPARE_CHAIN || e->kind == PE_PATTERN) return false;
    if (e->kind == PE_NAME && (e->flags & 0x200u) && e->first_op < p->c->norm.count
        && p->c->norm.ops[e->first_op].id == OP(LOAD_FAST) && p->c->owners[e->first_op] == e->identity)
    {
        if (p->count == READ_CAP) return false;
        for (size_t i = 0; i < p->count; i++)
        {
            if (!p->s->work || p->reads[i].node == e) return false;
            --p->s->work;
        }
        int32_t current = line(p->c, p->c->norm.ops[e->first_op].offset);
        if (current < 0) return false;
        p->reads[p->count++] = (read_line){e, e->layout_break};
        e->layout_break = p->previous >= 0 && current != p->previous;
        p->breaks += e->layout_break;
        p->previous = current;
    }
    if (e->kind == PE_CONDITIONAL)
        return !e->count && expression(p, e->b, depth + 1) && expression(p, e->a, depth + 1)
            && expression(p, e->c, depth + 1);
    if (!expression(p, e->a, depth + 1) || !expression(p, e->b, depth + 1) || !expression(p, e->c, depth + 1)) return false;
    for (size_t i = 0; i < e->count && e->items; i++) if (!expression(p, e->items[i], depth + 1)) return false;
    return true;
}
static bool suite(read_plan *p, py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        p->previous = -1;
        if (!p->s->work) return false;
        --p->s->work;
        if (!expression(p, st->a, 0) || !expression(p, st->b, 0) || !expression(p, st->c, 0)
            || !suite(p, st->body, depth + 1) || !suite(p, st->orelse, depth + 1) || !suite(p, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!expression(p, h->type, 0) || !expression(p, h->name, 0) || !suite(p, h->body, depth + 1)) return false;
    }
    return true;
}
bool py314_read_lines(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->release314 || c->release314->layout_reads
        || c->exception_count || c->view.exception_table_size || c->norm.generator || !c->first
        || c->norm.count > 4096 || c->view.metadata.const_count > 512 || s->work < 1048576u
        || !py_input_proof(s, c)) return false;
    c->release314->layout_reads = true;
    if (!c->release314->positions)
    {
        size_t count = 0;
        if (xxbyte_python_view_positions(&c->view, NULL, 0, &count) != XXBYTE_STATUS_OK || !count || count > 32768) return false;
        c->release314->positions = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, count * sizeof(xxbyte_python_position));
        if (!c->release314->positions || xxbyte_python_view_positions(&c->view, c->release314->positions, count,
                &c->release314->position_count) != XXBYTE_STATUS_OK || c->release314->position_count != count) return false;
    }
    read_plan p = {0}; p.s = s; p.c = c; p.previous = -1;
    p.reads = (read_line *)xdc_arena_alloc(&s->arena, READ_CAP * sizeof(*p.reads));
    if (!p.reads) return false;
    if (!suite(&p, c->first, 0) || !p.breaks || p.breaks > 256)
    {
        for (size_t i = 0; i < p.count; i++) p.reads[i].node->layout_break = p.reads[i].old;
        return false;
    }
    c->release314->layout_lines = true;
    return true;
}
