/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_binding.h"
#include "xxdecompiler_python_creation.h"
#include "xxdecompiler_python_binding_provenance.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_legacy_comp65.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool tick(py_source *s)
{
    if (!s->print_work) return false;
    --s->print_work;
    return true;
}
/* A fused NULL global lookup depends on the compiler import symbol flag.
 * Runtime assignments, star imports and handlers do not erase that flag.
 * The opaque module prelude reproduces it with an explicitly dead import. */
static bool module_binding(py_source *s, py_code *c, const py_expr *root)
{
    if (!root || root->kind != PE_NAME || !(root->flags & 0x100)
        || root->first_op >= c->norm.count || c->norm.ops[root->first_op].id != OP(LOAD_GLOBAL)
        || !py_binding_import_symbol(s, root->text))
    {
        py_reason(c->result, NULL, "detached fused NULL attribute call has no explicit module import symbol");
        return false;
    }
    if (!py_binding_import_history(s, c)) return false;
    c->detached_binding_rewrite = true;
    return true;
}
bool py_binding_module_import(py_source *s, py_code *c, const py_expr *root)
{
    return py_binding_preserved_import(s, c, root);
}
/* Reuse only slot zero: None, a function docstring or class qualification. An existing
 * first constant can be visited again without changing first-use order.
 * Both short-circuit spellings fold before bytecode emission. */
static bool leading_anchor(py_source *s, py_code *c)
{
    if (py_proof_anchor(s, c)) return true;
    py_reason(c->result, NULL, "detached call spelling has no reusable leading compiler-folded constant");
    return false;
}
static bool binding_expr(py_source *, py_code *, py_expr *, unsigned);
static bool call_context(py_source *s, py_code *c, py_expr *e)
{
    py_expr *attribute = e->a;
    if (!attribute || attribute->kind != PE_ATTR || attribute->creation_op >= c->norm.count) return true;
    const py_op *origin = c->norm.ops + attribute->creation_op;
    if (origin->id != OP(LOAD_ATTR) || (origin->flags & PY_METHOD)) return true;
    /* Expanded and keyword calls on 3.10 use LOAD_ATTR independently of the
     * enclosing import facts. Their normal source already preserves it. */
    if (e->creation_op < c->norm.count
        && (c->norm.ops[e->creation_op].id == OP(CALL_FUNCTION_EX)
            || (c->view.mode == XXBYTE_PYTHON_MODE(3, 10)
                && c->norm.ops[e->creation_op].id == OP(CALL_FUNCTION_KW)))) return true;
    const py_expr *receiver = attribute->a;
    bool fused = c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 12)
        && receiver && receiver->first_op < c->norm.count && (c->norm.ops[receiver->first_op].flags & PY_NULL);
    /* A retained compiler symbol does not prove a 3.12 shared return tail.
     * Keep that history guard ahead of every binding-context alternative. */
    if (fused && c->view.mode == XXBYTE_PYTHON_MODE(3, 12) && !py_binding_shared_history(s, c)) return false;
    if (fused)
    {
        xxdecompiler_unit_code_result saved = *c->result;
        if (py_binding_preserved_import(s, c, receiver)
            && (s->root_printing || py_binding_import_retained(s, c, receiver)))
        {
            if (!s->root_printing) c->detached_binding_rewrite = true;
            e->flags &= ~PY_BIND_PLAIN_CALL;
            return true;
        }
        *c->result = saved;
        if (py_creation_imported(s, c, receiver))
        {
            e->flags &= ~PY_BIND_PLAIN_CALL;
            return true;
        }
        *c->result = saved;
    }
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 12))
    {
        const py_expr *root = attribute->a;
        if (root && root->first_op < c->norm.count && (c->norm.ops[root->first_op].flags & PY_NULL))
        {
            return module_binding(s, c, root);
        }
    }
    /* K65: 3.6 has no LOAD_METHOD, and 3.7-3.9 choose it from the call
     * spelling alone (positional, unstarred, no keywords), never from
     * enclosing import facts. The same source spelling keeps LOAD_ATTR. */
    if (py_legacy_comp65_attribute_call(c, e)) return true;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14))
        return false;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
    {
        xxdecompiler_unit_code_result saved = *c->result;
        if (py_input_proof(s, c) && py_input_proof(s, s->codes + s->root)
            && (py_creation_imported(s, c, receiver) || py314_live_import(s, c, receiver)) && py_binding_import_history(s, c))
        {
            e->flags &= ~PY_BIND_PLAIN_CALL;
            return true;
        }
        *c->result = saved;
    }
    if (!leading_anchor(s, c)) return false;
    e->flags |= PY_BIND_PLAIN_CALL;
    c->detached_binding_rewrite = true;
    return true;
}
static bool attribute_context(py_source *s, py_code *c, py_expr *e)
{
    py_expr *call = e->a;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || e->creation_op >= c->norm.count || c->norm.ops[e->creation_op].id != OP(LOAD_ATTR)
        || !call || call->kind != PE_CALL || !call->a || call->a->kind != PE_NAME || strcmp(call->a->text, "super"))
        return true;
    /* A real LOAD_SUPER_ATTR is left as super(...).attr. A plain LOAD_ATTR
     * following CALL must retain its unspecialized call and lookup. */
    /* Folding the receiver expression prevents LOAD_SUPER_ATTR selection.
     * The lookup and all arguments still evaluate once, in their raw order.
     * This spelling is independent of whether super is a builtin or rebound. */
    if (!leading_anchor(s, c)) return false;
    e->flags |= PY_BIND_SUPER_BASE;
    c->detached_binding_rewrite = true;
    return true;
}
static bool binding_expr(py_source *s, py_code *c, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || !tick(s)) return false;
    if (e->kind == PE_ANNOTATION)
        return e->code < s->count && binding_expr(s, s->codes + e->code, e->a, depth + 1);
    /* A child comprehension owns its target, filters and result, while its
     * first iterable belongs to the enclosing code. Their instruction indexes
     * are separate even when the lifted expressions share a printed tree. */
    if (e->kind == PE_COMPREHENSION && (e->flags & 1u))
    {
        if (e->code >= s->count || !e->clauses) return false;
        py_code *child = s->codes + e->code;
        if (!binding_expr(s, child, e->a, depth + 1) || !binding_expr(s, child, e->b, depth + 1)) return false;
        bool first = true;
        for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
        {
            if (!tick(s) || !binding_expr(s, child, cl->target, depth + 1)
                || !binding_expr(s, first ? c : child, cl->value, depth + 1)) return false;
            first = false;
        }
        return true;
    }
    if (e->kind == PE_GENEXPR)
    {
        if (e->code >= s->count || !binding_expr(s, c, e->a, depth + 1) || !binding_expr(s, c, e->b, depth + 1)) return false;
        py_code *child = s->codes + e->code;
        if (!binding_expr(s, child, e->c, depth + 1)) return false;
        for (size_t i = 0; i < e->count; i++)
            if (!binding_expr(s, child, e->items[i], depth + 1)) return false;
        return true;
    }
    if ((e->kind == PE_CALL && !call_context(s, c, e)) || (e->kind == PE_ATTR && !attribute_context(s, c, e))) return false;
    if (!binding_expr(s, c, e->a, depth + 1) || !binding_expr(s, c, e->b, depth + 1) || !binding_expr(s, c, e->c, depth + 1))
        return false;
    for (size_t i = 0; i < e->count; i++)
        if (!binding_expr(s, c, e->items[i], depth + 1)) return false;
    for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
        if (!tick(s) || !binding_expr(s, c, cl->target, depth + 1) || !binding_expr(s, c, cl->value, depth + 1)) return false;
    return true;
}
static bool binding_suite(py_source *s, py_code *c, py_stmt *first, unsigned depth)
{
    if (depth > 64) return false;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!tick(s) || !binding_expr(s, c, st->a, depth + 1) || !binding_expr(s, c, st->b, depth + 1)
            || !binding_expr(s, c, st->c, depth + 1) || !binding_suite(s, c, st->body, depth + 1)
            || !binding_suite(s, c, st->orelse, depth + 1) || !binding_suite(s, c, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!tick(s) || !binding_expr(s, c, h->type, depth + 1) || !binding_expr(s, c, h->name, depth + 1)
                || !binding_suite(s, c, h->body, depth + 1)) return false;
    }
    return true;
}
bool py_binding_context(py_source *s, py_code *c)
{
    /* These binding spellings cover the installed compiler releases. Older
     * release adapters retain their existing normalized-call protocol and
     * presentation-only coverage, without an unproved neighbouring rule. */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    return binding_suite(s, c, c->first, 0) && binding_expr(s, c, c->return_value, 0)
        && binding_expr(s, c, c->gen_clauses, 0) && binding_expr(s, c, c->gen_value, 0);
}
bool py_binding_creation_expression(py_source *s, py_code *parent, py_expr *expr)
{
    return binding_expr(s, parent, expr, 0);
}
static bool print_anchor(py_source *s, xdc_writer *w, const py_expr *target, unsigned depth)
{
    if (s->current_code >= s->count) return false;
    py_code *c = s->codes + s->current_code;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    /* 3.14 load-borrow analysis is per basic block. An anchor with a live
     * prefix needs a separate model of its folded branch boundaries. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 14) && !py314_neutral_anchor(s, c, target))
    {
        py_reason(c->result, NULL, "3.14 detached plain-call binding has no block-neutral spelling");
        return false;
    }
    /* Every caller validated the anchor; never print an unvalidated one. */
    return py_proof_anchor(s, c)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK
        && xdc_writer_write(w, "(") && py_print_literal(s, w, object, depth + 1)
        && xdc_writer_write(w, d.kind == XXBYTE_PYTHON_OBJECT_STR && d.count ? " and " : " or ");
}
int py_binding_call_target(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    if (!(e->flags & PY_BIND_PLAIN_CALL) || (!s->detached_depth && !(e->flags & PY_BIND_SOURCE_CALL))) return 0;
    return print_anchor(s, w, e->a, depth) && py_print_expr(s, w, e->a, depth + 1) && xdc_writer_write(w, ")") ? 1 : -1;
}
int py_binding_attribute_base(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    if (!s->detached_depth || !(e->flags & PY_BIND_SUPER_BASE)) return 0;
    return print_anchor(s, w, e->a, depth) && py_print_expr(s, w, e->a, depth + 1) && xdc_writer_write(w, ")") ? 1 : -1;
}
