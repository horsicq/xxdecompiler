/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Preserve unfused adjacent local reads across source lines. Parentheses
 * around the second read provide implicit line joining without another
 * expression or an additional compiler block. The ordinary borrow proof
 * still decides every flag after this layout has been selected. */
#include "xxdecompiler_python_lines314.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define MAX_BREAKS 256u
typedef struct line_plan
{
    py_source *s;
    py_code *c;
    uint32_t ops[MAX_BREAKS];
    py_expr *nodes[MAX_BREAKS];
    size_t count;
} line_plan;
static int32_t line_at(const py_code *c, uint32_t offset)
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
static bool expression(line_plan *p, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 100 || !p->s->work) return false;
    --p->s->work;
    /* These printers have an independent body or a different traversal
     * order. Leave their layouts to their dedicated protocols. */
    if (e->kind == PE_FUNCTION || e->kind == PE_GENEXPR || e->kind == PE_COMPREHENSION
        || e->kind == PE_ANNOTATION) return true;
    if (e->kind == PE_TEMPLATE || e->kind == PE_COMPARE_CHAIN || e->kind == PE_CONDITIONAL) return false;
    for (size_t i = 0; i < p->count; i++)
    {
        if (!p->s->work) return false;
        --p->s->work;
        uint32_t pc = p->ops[i];
        if (e->identity == p->c->owners[pc])
        {
            if (e->kind != PE_NAME || !(e->flags & 0x200) || e->first_op != pc || p->nodes[i]) return false;
            p->nodes[i] = e;
        }
    }
    if (!expression(p, e->a, depth + 1) || !expression(p, e->b, depth + 1) || !expression(p, e->c, depth + 1)) return false;
    for (size_t i = 0; i < e->count && e->items; i++)
        if (!expression(p, e->items[i], depth + 1)) return false;
    return true;
}
static bool suite(line_plan *p, py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!p->s->work) return false;
        --p->s->work;
        if (!expression(p, st->a, 0) || !expression(p, st->b, 0) || !expression(p, st->c, 0)
            || !suite(p, st->body, depth + 1) || !suite(p, st->orelse, depth + 1) || !suite(p, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!expression(p, h->type, 0) || !expression(p, h->name, 0) || !suite(p, h->body, depth + 1)) return false;
    }
    return true;
}
bool py314_line_prepare(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->release314->layout_lines || !c->first || !py_input_proof(s, c)) return false;
    if (!c->release314->positions)
    {
        size_t count = 0;
        if (xxbyte_python_view_positions(&c->view, NULL, 0, &count) != XXBYTE_STATUS_OK || !count || count > 32768u) return false;
        c->release314->positions = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, count * sizeof(xxbyte_python_position));
        if (!c->release314->positions || xxbyte_python_view_positions(&c->view, c->release314->positions, count, &c->release314->position_count) != XXBYTE_STATUS_OK
            || c->release314->position_count != count) return false;
    }
    line_plan p = {0}; p.s = s; p.c = c;
    for (uint32_t i = 1; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *a = c->norm.ops + i - 1, *b = a + 1;
        if (a->id != OP(LOAD_FAST) || b->id != OP(LOAD_FAST) || a->offset == b->offset) continue;
        if ((a->flags | b->flags) & (PY_JUMP | PY_COND | PY_GEN_SKIP)) continue;
        int32_t first = line_at(c, a->offset), second = line_at(c, b->offset);
        if (first < 0 || second < 0 || first == second) continue;
        if (p.count == MAX_BREAKS) return false;
        p.ops[p.count++] = i;
    }
    if (!p.count || !suite(&p, c->first, 0)) return false;
    for (size_t i = 0; i < p.count; i++) if (!p.nodes[i]) return false;
    for (size_t i = 0; i < p.count; i++) p.nodes[i]->layout_break = true;
    c->release314->layout_lines = true;
    return true;
}
