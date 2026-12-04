/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_tables.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py_tables_call(py_source *s, py_code *c, py_expr *e)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || e->kind != PE_CALL || !e->a || e->a->kind != PE_ATTR
        || e->a->creation_op >= c->norm.count || e->creation_op >= c->norm.count) return true;
    const py_op *attribute = c->norm.ops + e->a->creation_op, *call = c->norm.ops + e->creation_op;
    if (attribute->id != OP(LOAD_ATTR) || (attribute->flags & PY_METHOD)
        || call->id == OP(CALL_FUNCTION_EX) || call->id == OP(CALL_FUNCTION_KW)) return true;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (!c->view.metadata.const_count
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_NONE && d.kind != XXBYTE_PYTHON_OBJECT_STR))
    {
        py_reason(c->result, attribute, "plain attribute call has no proven folded leading constant");
        return false;
    }
    /* A recovered containing scope must retain the spelling that detached
     * publication already required. A constant Boolean callee folds away,
     * while keeping LOAD_ATTR/CALL_FUNCTION instead of LOAD_METHOD/CALL_METHOD. */
    py_expr *anchor = py_constant(s, object), *callee = py_new_expr(s, PE_BOOL);
    if (!anchor || !callee) return false;
    callee->a = anchor; callee->b = e->a;
    callee->text = d.kind == XXBYTE_PYTHON_OBJECT_STR && d.count ? "and" : "or";
    e->a = callee;
    return true;
}
static bool none_return(py_source *s, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    return st && st->kind == PS_RETURN && st->a && st->a->kind == PE_CONST
        && xxbyte_python_object_info(s->file, st->a->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static const py_stmt *last(py_source *s, const py_stmt *st)
{
    while (st && st->next)
    {
        if (!s->work) return NULL;
        --s->work;
        st = st->next;
    }
    return st;
}
static bool comprehension(py_source *s, const py_expr *e, unsigned depth)
{
    if (!e) return false;
    if (depth > 64 || !s->work) { s->work = 0; return false; }
    --s->work;
    if (e->kind == PE_COMPREHENSION && !(e->flags & 1)) return true;
    if (comprehension(s, e->a, depth + 1) || comprehension(s, e->b, depth + 1) || comprehension(s, e->c, depth + 1)) return true;
    for (size_t i = 0; i < e->count; i++)
        if (comprehension(s, e->items[i], depth + 1)) return true;
    return false;
}
static bool suite(py_source *s, py_code *c, py_stmt *st, unsigned depth, bool loop, bool implicit_try_exit)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_EXPR && st->a && st->a->kind == PE_CONST
            && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
            && st->a->first_op < c->norm.count && c->norm.count - st->a->first_op > 1
            && c->norm.ops[st->a->first_op].id == OP(LOAD_CONST)
            && c->norm.ops[st->a->first_op + 1].id == OP(POP_TOP))
        {
            py_expr *fold = py_tables_discarded_constant(s, c, st->a);
            if (!fold) return false;
            st->a = fold;
        }
        if (st->kind == PS_TRY && implicit_try_exit && none_return(s, st->next) && !none_return(s, last(s, st->body)))
        {
            py_reason(c->result, NULL, "implicit None before an exception handler has no source continuation proof");
            return false;
        }
        if (c->table_gain && st->kind == PS_TRY && loop && st->next && st->next->kind == PS_PASS)
        {
            py_reason(c->result, NULL, "protected loop continuation NOP has no proven source statement ownership");
            return false;
        }
        if (c->table_gain && st->kind == PS_TRY && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12))
            for (const py_stmt *tail = st->orelse; tail; tail = tail->next)
            {
                if (!s->work) return false;
                --s->work;
                if (comprehension(s, tail->a, 0) || comprehension(s, tail->b, 0))
                {
                    py_reason(c->result, NULL, "inlined comprehension in try continuation has unproven cleanup placement");
                    return false;
                }
            }
        if (c->table_gain && c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && c->exception_count
            && st->kind == PS_IF && !st->orelse && st->next && !st->next->next && none_return(s, st->next)
            && none_return(s, last(s, st->body)))
        {
            py_reason(c->result, NULL, "terminal None copies after a protected prefix need implicit source spelling");
            return false;
        }
        if (!suite(s, c, st->body, depth + 1, loop || st->kind == PS_FOR || st->kind == PS_WHILE, implicit_try_exit)
            || !suite(s, c, st->orelse, depth + 1, loop, implicit_try_exit)
            || !suite(s, c, st->finalbody, depth + 1, loop, implicit_try_exit)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!suite(s, c, h->body, depth + 1, loop, implicit_try_exit)) return false;
    }
    return true;
}
bool py_tables_finish(py_source *s, py_code *c)
{
    c->table_gain |= c->table_legacy != 2;
    if (c->table_gain && c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && c->exception_count
        && c->last && c->last->kind == PS_IF && !c->last->orelse)
    {
        py_reason(c->result, NULL, "terminal conditional after a protected prefix has an unproven None continuation");
        return false;
    }
    bool implicit_try_exit = false;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11))
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (e->lasti || e->end + 2 != e->target || e->end + 1 >= c->norm.count) continue;
            const py_op *p = c->norm.ops + e->end;
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (p[0].id == OP(LOAD_CONST) && p[1].id == OP(RETURN_VALUE)
                && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) == XXBYTE_STATUS_OK
                && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE)
                implicit_try_exit = true;
        }
    size_t available = s->work, cap = available / 4;
    if (cap > 65536u) cap = 65536u;
    if (c->table_gain)
    {
        if (!cap)
        {
            py_reason(c->result, NULL, "table history source-shape work limit");
            return false;
        }
        s->work = cap;
    }
    bool ok = suite(s, c, c->first, 0, false, implicit_try_exit);
    if (c->table_gain) s->work = available - (cap - s->work);
    if (!ok) py_reason(c->result, NULL, "table history source-shape recursion/work limit");
    return ok;
}
void py_tables_diagnostic(py_code *c)
{
    if (c->table_failure == 4)
    {
        py_reason(c->result, NULL, "table allocation alternative work limit");
        return;
    }
    const char *table = c->table_failure == 1 ? "constant" : c->table_failure == 2 ? "name" : c->table_failure == 3 ? "local" : NULL;
    if (!table) return;
    char message[144];
    snprintf(message, sizeof(message), "source traversal visits %s slot %u before slot %u; continuation allocation order is unproven",
        table, (unsigned)c->table_actual, (unsigned)c->table_expected);
    py_reason(c->result, NULL, message);
}
