/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_tail_k33.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py_comp_bool_producer(const py_code *c, uint32_t pc)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 13) || pc >= c->norm.count) return false;
    const py_op *p = c->norm.ops + pc;
    /* IS_OP and CONTAINS_OP always push True or False; their operand only
     * selects the inverted form. Any other operand is not compiler output. */
    return (p->id == OP(IS_OP) || p->id == OP(CONTAINS_OP)) && p->arg <= 1;
}
static bool legacy_threading(const py_code *c)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 10) || c->view.mode == XXBYTE_PYTHON_MODE(3, 11);
}
static bool plain_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->id != OP(JUMP_BACKWARD_NO_INTERRUPT);
}
bool py_comp_latch_edge(const py_code *c, uint32_t branch, uint32_t header, uint32_t stop)
{
    const py_op *ops = c->norm.ops;
    /* The latch is exactly the last instruction of the loop body, an
     * unconditional interruptible jump to this loop's own FOR_ITER. */
    return legacy_threading(c) && stop && stop <= c->norm.count && header < branch && branch + 1 < stop - 1
        && ops[header].id == OP(FOR_ITER) && ops[header].target == stop
        && (ops[branch].flags & PY_POP) && ops[branch].target == stop - 1
        && plain_jump(ops + stop - 1) && ops[stop - 1].target == header;
}
py_expr *py_comp_none_filter(py_source *s, const py_code *c, uint32_t branch, uint32_t header, uint32_t stop,
    py_expr *value, bool *latch)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 11) || branch >= c->norm.count || !value) return NULL;
    const py_op *p = c->norm.ops + branch;
    /* Only the raw None tests of this release, and only an edge that
     * returns to this clause's own FOR_ITER, directly or through the
     * loop's final backward jump. */
    if ((p->raw.id != OP(POP_JUMP_BACKWARD_IF_NONE) && p->raw.id != OP(POP_JUMP_BACKWARD_IF_NOT_NONE)
            && p->raw.id != OP(POP_JUMP_FORWARD_IF_NONE) && p->raw.id != OP(POP_JUMP_FORWARD_IF_NOT_NONE))
        || (p->id != OP(POP_JUMP_IF_NONE) && p->id != OP(POP_JUMP_IF_NOT_NONE))
        || !(p->flags & PY_POP) || header >= branch || c->norm.ops[header].id != OP(FOR_ITER)) return NULL;
    if (p->target == header) *latch = false;
    else if (py_comp_latch_edge(c, branch, header, stop)) *latch = true;
    else return NULL;
    return py_branch_condition(s, p, value);
}
/* The compiler moves its current line to a comparison that is tested
 * directly by a filter, and does not move it back. */
static bool comparison_test(const py_code *c, uint32_t branch)
{
    const py_op *ops = c->norm.ops;
    if (!branch || branch >= c->norm.count) return false;
    if (ops[branch].id == OP(POP_JUMP_IF_NONE) || ops[branch].id == OP(POP_JUMP_IF_NOT_NONE)) return true;
    return ops[branch - 1].id == OP(COMPARE_OP) || ops[branch - 1].id == OP(IS_OP) || ops[branch - 1].id == OP(CONTAINS_OP);
}
bool py_comp_latch_layout(py_source *s, const py_code *c, py_expr *e)
{
    unsigned loops = 0, filters = 0, latches = 0;
    bool plain = true, asynchronous = false, ordered = true;
    for (py_comp_clause *cl = e->clauses; cl; cl = cl->next)
    {
        if (!s->work) return false;
        --s->work;
        cl->line_break = false;
        if (!cl->filter) { ++loops; asynchronous = asynchronous || cl->asynchronous; continue; }
        ++filters;
        if (!cl->plain_edge) plain = false;
        if (cl->latch_edge) { if (latches + 1 != filters) ordered = false; ++latches; }
    }
    if (!latches) return true;
    /* One loop; every filter is a plain rejection edge; the latch edges are
     * a proper prefix. The first threaded filter must be a direct comparison
     * test: starting it on a new line is then the only layout difference,
     * and every later test inherits that line. */
    if (!legacy_threading(c) || !plain || !ordered || latches >= filters) return false;
    if (loops > 1 && asynchronous)
    {
        /* A nested loop comprehension moves the current line after the
         * latched prefix: 3.11 records a target NOP, while 3.10 needs the
         * explicit break before the nested clause. The threaded rejection
         * edge proves that the following clause is on a later source line. */
        py_comp_clause *after = NULL;
        unsigned seen = 0;
        for (py_comp_clause *cl = e->clauses; cl; cl = cl->next)
            if (cl->filter && ++seen == latches) { after = cl->next; break; }
        if (!after) return false;
        if (after->filter && !comparison_test(c, after->branch)) return false;
        if (!after->filter && !after->asynchronous && !after->target_break) return false;
        if (!after->line_break && !after->target_break) after->line_break = true;
        return true;
    }
    if (loops != 1 || asynchronous) return false;
    loops = 0;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->norm.ops[i].id == OP(FOR_ITER) && ++loops > 1) return false;
    }
    unsigned at = 0;
    for (py_comp_clause *cl = e->clauses; cl; cl = cl->next)
    {
        if (!cl->filter || at++ != latches) continue;
        if (!comparison_test(c, cl->branch)) return false;
        cl->line_break = true;
        return true;
    }
    return false;
}
bool py_comp_truth_test(const py_op *p)
{
    return (p->flags & PY_POP) && (p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(POP_JUMP_IF_FALSE)
        || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE));
}
py_expr *py_comp_or_term(py_source *s, const py_op *p, py_expr *value, bool accept_edge)
{
    if (!value || !py_comp_truth_test(p)) return NULL;
    if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
    {
        /* A None test has no truth test: keep it as an identity comparison
         * whose sense is the edge on which the term is true. */
        py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
        if (!none || !e) return NULL;
        none->text = "None"; none->flags = 1;
        e->a = value; e->b = none; e->first_op = value->first_op;
        e->text = (p->id == OP(POP_JUMP_IF_NONE)) == accept_edge ? "is" : "is not";
        return e;
    }
    if ((p->id == OP(POP_JUMP_IF_TRUE)) == accept_edge) return value;
    if (value->kind == PE_COMPARE && value->text
        && (!strcmp(value->text, "is") || !strcmp(value->text, "is not")
            || !strcmp(value->text, "in") || !strcmp(value->text, "not in"))) return NULL;
    py_expr *e = py_new_expr(s, PE_UNARY);
    if (!e) return NULL;
    e->a = value; e->text = "not "; e->first_op = value->first_op;
    return e;
}
bool py_loop_literal_trimmed(py_source *s, const py_code *c, uint32_t loop_pc, bool reserved_zero)
{
    const py_op *ops = c->norm.ops;
    uint32_t n = c->view.metadata.const_count;
    if (!legacy_threading(c) || loop_pc >= c->norm.count || ops[loop_pc].id != OP(NOP) || !n || n > PY_MAX_OPS) return false;
    uint8_t *before = (uint8_t *)xdc_arena_alloc(&s->arena, n);
    if (!before) return false;
    for (uint32_t i = 0; i < n; i++) before[i] = 0;
    if (reserved_zero) before[0] = 1;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        /* Every instruction with a constant operand in these releases. */
        if (ops[i].id != OP(LOAD_CONST) && ops[i].id != OP(KW_NAMES)) continue;
        if (ops[i].arg >= n) return false;
        if (i < loop_pc) before[ops[i].arg] = 1;
        else if (!before[ops[i].arg]) return false;
    }
    return true;
}
bool py_loop_negated_entry(const py_code *c)
{
    return legacy_threading(c);
}
bool py_loop_latch_complement(const py_op *entry, const py_op *latch)
{
    return (entry->id == OP(POP_JUMP_IF_FALSE) && latch->id == OP(POP_JUMP_IF_TRUE))
        || (entry->id == OP(POP_JUMP_IF_TRUE) && latch->id == OP(POP_JUMP_IF_FALSE))
        || (entry->id == OP(POP_JUMP_IF_NONE) && latch->id == OP(POP_JUMP_IF_NOT_NONE))
        || (entry->id == OP(POP_JUMP_IF_NOT_NONE) && latch->id == OP(POP_JUMP_IF_NONE));
}
