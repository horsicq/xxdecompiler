/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_comp_filters.h"
#include "xxdecompiler_python_allocation.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool backedge(const py_code *c, uint32_t pc, uint32_t header)
{
    if (pc >= c->norm.count) return false;
    const py_op *p = c->norm.ops + pc;
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->target == header
        && p->raw.id == (uint32_t)(c->view.mode == XXBYTE_PYTHON_MODE(3, 10) ? OP(JUMP_ABSOLUTE) : OP(JUMP_BACKWARD));
}
int py_comp_latch_filter(py_source *s, py_code *c, uint32_t split, uint32_t header, uint32_t stop,
    py_expr *value, py_expr **out, uint32_t *after)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !value || split >= stop || stop > c->norm.count || header >= split) return 0;
    const py_op *p = c->norm.ops + split;
    bool none = p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
    bool boolean = p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE);
    if ((!none && !boolean) || (p->flags & (PY_JUMP | PY_COND)) != (PY_JUMP | PY_COND)) return 0;
    bool invert = false;
    uint32_t next = split + 1;
    if (stop && p->target == stop - 1 && backedge(c, stop - 1, header))
    {
        if (c->view.mode != XXBYTE_PYTHON_MODE(3, 12)) return 0;
        /* The optimizer shares the final loop latch with one or more failed
         * filters. It executes no value or effect before the next iteration. */
    }
    else if (none && p->target == header) { }
    else if (none && next < stop && backedge(c, next, header) && p->target == next + 1)
    {
        invert = true;
        ++next;
    }
    else return 0;
    if (!py_allocation_constants(s, c))
    {
        py_reason(c->result, p, "comprehension filter constant allocation is not proven");
        return -1;
    }
    if (!s->work) return -1;
    --s->work;
    py_expr *test = value;
    if (none)
    {
        py_expr *literal = py_new_expr(s, PE_NAME);
        test = py_new_expr(s, PE_COMPARE);
        if (!literal || !test) return -1;
        literal->text = "None"; literal->flags = 1;
        test->a = value; test->b = literal;
        test->text = (p->id == OP(POP_JUMP_IF_NONE)) != invert ? "is not" : "is";
    }
    else if (p->id == OP(POP_JUMP_IF_TRUE))
    {
        if (value->kind == PE_COMPARE && value->text
            && (!strcmp(value->text, "is") || !strcmp(value->text, "is not")
                || !strcmp(value->text, "in") || !strcmp(value->text, "not in")))
        {
            py_reason(c->result, p, "comprehension comparison negation changes its opcode history");
            return -1;
        }
        test = py_new_expr(s, PE_UNARY);
        if (!test) return -1;
        test->a = value; test->text = "not ";
    }
    *out = test;
    *after = next;
    return 1;
}

bool py_comp_filter_clause(py_source *s, py_expr *e, py_expr *test, bool multiline)
{
    py_comp_clause **link = &e->clauses, *last = NULL;
    for (; *link; link = &(*link)->next)
    {
        if (!s->work) return false;
        --s->work;
        last = *link;
    }
    /* A shared rejection latch is the short-circuit failure edge of one
     * filter test. Keep its evaluations in order without adding backedges. */
    if (multiline && (e->flags & 4u) && last && last->filter)
    {
        py_expr *combined = py_new_expr(s, PE_BOOL);
        if (!combined) return false;
        combined->a = last->value; combined->b = test; combined->text = "and";
        last->value = combined;
        return true;
    }
    if (multiline)
    {
        /* Multiple loop headers and mixed filter layouts require a separate
         * line-placement proof; decline instead of changing their jumps. */
        if (!e->clauses || e->clauses->next) return false;
        e->flags |= 4u;
    }
    py_comp_clause *filter = (py_comp_clause *)xdc_arena_alloc(&s->arena, sizeof(*filter));
    if (!filter) return false;
    *filter = (py_comp_clause){0};
    filter->filter = true; filter->value = test;
    *link = filter;
    return true;
}
