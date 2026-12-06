/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_creation.h"
#include "xxdecompiler_python_binding.h"
#include "xxdecompiler_python_legacy_creation.h"
#include "xxdecompiler_python_k69.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool imports(py_source *s)
{
    py_code *module = s->codes + s->root;
    if (module->state == 2) return true;
    if (module->view.mode < XXBYTE_PYTHON_MODE(3, 11) || module->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return true;
    uint32_t count = module->view.metadata.name_count;
    module->creation_imports = (uint8_t *)xdc_arena_alloc(&s->arena, count ? count : 1);
    if (!module->creation_imports) return false;
    memset(module->creation_imports, 0, count);
    bool nonlinear = false;
    for (size_t i = 0; i < module->norm.count; i++)
    {
        if (!tick(s)) return false;
        const py_op *store = module->norm.ops + i;
        nonlinear |= (store->flags & (PY_JUMP | PY_SETUP)) != 0;
        if (!i || store->id != OP(STORE_NAME) || store->arg >= count
            || (module->norm.ops[i - 1].id != OP(IMPORT_NAME) && module->norm.ops[i - 1].id != OP(IMPORT_FROM))) continue;
        bool protected_store = false;
        for (size_t entry = 0; entry < module->exception_count; entry++)
        {
            if (!tick(s)) return false;
            const py_exception *region = module->exceptions + entry;
            protected_store |= region->first <= i && i < region->end;
        }
        if (module->view.mode == XXBYTE_PYTHON_MODE(3, 13) && !nonlinear && !protected_store) continue;
        xxbyte_python_object object;
        if (xxbyte_python_object_child(s->file, module->view.members[XXBYTE_PYTHON_CODE_NAMES], store->arg, &object) != XXBYTE_STATUS_OK) return false;
        const char *name = py_text(s, object, true);
        if (!name) continue;
        for (size_t child = 0; child < s->count && !module->creation_imports[store->arg]; child++)
        {
            const py_code *c = s->codes + child;
            if (!tick(s)) return false;
            if (child == s->root || c->state != 2) continue;
            for (size_t j = 0; j + 1 < c->norm.count; j++)
            {
                if (!tick(s)) return false;
                const py_op *load = c->norm.ops + j, *attr = load + 1;
                if (load->id != OP(LOAD_GLOBAL) || attr->id != OP(LOAD_ATTR) || (attr->flags & PY_METHOD)
                    || (module->view.mode <= XXBYTE_PYTHON_MODE(3, 12) && !(load->flags & PY_NULL))) continue;
                xxbyte_python_object target;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], load->arg, &target) != XXBYTE_STATUS_OK) return false;
                const char *other = py_text(s, target, true);
                if (other && !strcmp(name, other)) module->creation_imports[store->arg] = 1;
            }
        }
    }
    return true;
}
/* A raw code-constant load followed by MAKE_FUNCTION proves the expression's
 * lexical creation. The outer iterable, defaults and execution are not proved
 * here. In particular no expression from the opaque parent is evaluated. */
static bool site(py_source *s, py_code *child, xxbyte_python_object *qualname, bool implicit)
{
    if (child->parent >= s->count) return false;
    const py_code *parent = s->codes + child->parent;
    size_t matches = 0;
    for (size_t i = 0; i < parent->norm.count; i++)
    {
        xxbyte_python_object object;
        if (!tick(s)) return false;
        if (parent->norm.ops[i].id != OP(LOAD_CONST)) continue;
        if (xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS], parent->norm.ops[i].arg, &object) != XXBYTE_STATUS_OK) return false;
        if (object != child->view.object) continue;
        size_t next = i + 1;
        if (parent->view.mode == XXBYTE_PYTHON_MODE(3, 10))
        {
            if (next >= parent->norm.count || parent->norm.ops[next].id != OP(LOAD_CONST)
                || xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS], parent->norm.ops[next].arg, qualname) != XXBYTE_STATUS_OK) return false;
            ++next;
        }
        if (next >= parent->norm.count || parent->norm.ops[next].id != OP(MAKE_FUNCTION)) return false;
        /* Defaults/annotations cannot belong to implicit iterator scopes. */
        if (implicit && (parent->norm.ops[next].arg & ~8u)) return false;
        ++matches;
    }
    return matches == 1;
}
bool py_creation_prepare(py_source *s)
{
    for (size_t i = 0; i < s->count; i++)
    {
        py_code *c = s->codes + i;
        if (!tick(s)) return false;
        if (i == s->root || c->parent >= s->count || !c->norm.count || !c->locals
            || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) continue;
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        bool generator = name && !strcmp(name, "<genexpr>");
        bool comprehension = name && py_comprehension_name(name) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11);
        if (!generator && !comprehension) continue;
        if (s->codes[c->parent].state == 2 && !s->codes[c->parent].print_declined
            && !(s->creation_retry && c->parent == s->root)) continue;
        if (c->creation_expression) continue;
        if (c->view.metadata.argcount != 1 || c->view.metadata.kwonlyargcount
            || c->view.metadata.flags & (4u | 8u | 0x80u | 0x200u)) continue;
        xxbyte_python_object qualname = 0;
        if (!site(s, c, &qualname, true)) continue;
        if (qualname)
        {
            const char *text = py_text(s, qualname, false);
            if (!text) continue;
            c->qualname = text;
        }
        py_code *parent = s->codes + c->parent;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && c->parent != s->root && !parent->qualname)
        {
            xxbyte_python_object parent_qualname = 0;
            if (!site(s, parent, &parent_qualname, false) || !parent_qualname) continue;
            parent->qualname = py_text(s, parent_qualname, false);
            if (!parent->qualname) continue;
        }
        py_expr *fn = py_new_expr(s, PE_FUNCTION), *iterator = py_new_expr(s, PE_ITERATOR), *empty = py_new_expr(s, PE_TUPLE);
        if (!fn || !iterator || !empty) return false;
        fn->code = i;
        fn->object = qualname;
        iterator->a = empty;
        if (generator)
        {
            if (c->state != 2 || !c->genexpr || !c->gen_value || !c->gen_clauses) continue;
            py_expr *call = py_new_expr(s, PE_CALL);
            if (!call || !(call->items = py_items(s, 1))) return false;
            call->a = fn;
            call->count = 1;
            call->items[0] = iterator;
            c->creation_expression = py_gen_call(s, s->codes + c->parent, call);
        }
        else
        {
            /* A declining parent can already have recovered this child.
             * Rebuild its independent expression with the opaque iterable,
             * rather than retaining the unpublished parent's expression.
             * Other child refusals still require their own protocol proof. */
            if (c->result->reason[0]
                && strcmp(c->result->reason, "identifier needs release-specific Unicode/keyword handling")) continue;
            py_code saved = *c;
            xxdecompiler_unit_code_result saved_result = *c->result;
            c->state = 0;
            c->first = c->last = NULL;
            c->return_value = NULL;
            c->result->reason[0] = 0;
            py_expr *expr = py_comprehension_child(s, fn, iterator, 0);
            if (!expr)
            {
                *c = saved;
                *c->result = saved_result;
            }
            else c->creation_expression = expr;
        }
    }
    return py_k69_creation_prepare(s) && py_legacy_creation_prepare(s) && imports(s);
}
bool py_creation_declined(py_source *s)
{
    bool any = false;
    for (size_t i = 0; i < s->count; i++)
    {
        py_code *c = s->codes + i;
        if (!tick(s)) return false;
        if (i == s->root || c->parent >= s->count || c->parent == s->root || !c->norm.count || !c->locals
            || c->published == 2 || c->creation_expression
            || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) continue;
        py_code *parent = s->codes + c->parent;
        if (parent->state != 2 || parent->published == 2 || parent->print_declined || !parent->result->reason[0]) continue;
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!name || (strcmp(name, "<genexpr>")
                && !(py_comprehension_name(name) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11)))) continue;
        any = true;
    }
    if (any)
        for (size_t i = 0; i < s->count; i++)
        {
            py_code *c = s->codes + i;
            if (i != s->root && c->state == 2 && c->published != 2 && c->result->reason[0]) c->print_declined = true;
        }
    return any;
}
bool py_creation_implicit(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    py_code *c = s->codes + index;
    if (!c->creation_expression || depth > 64) return false;
    if (!py_binding_creation_expression(s, s->codes + c->parent, c->creation_expression)) return false;
    if (!xdc_writer_comment(w, "detached implicit child; outer iterable is unknown; () is an opaque placeholder")) return false;
    size_t previous = s->current_code;
    s->current_code = c->parent;
    ++s->detached_depth;
    bool ok = py_print_expr(s, w, c->creation_expression, depth + 1) && xdc_writer_write(w, "\n");
    --s->detached_depth;
    s->current_code = previous;
    if (ok) c->detached = 1;
    return ok;
}
bool py_creation_opaque_implicit(py_source *s, xdc_writer *w, size_t index)
{
    py_code *c = s->codes + index;
    if (c->parent >= s->count || c->result->outcome == XXDECOMPILER_CODE_FAILED) return false;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    const char *text = name && !strcmp(name, "<genexpr>") ? "(None for _opaque_item in ())\n"
        : name && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11) && !strcmp(name, "<listcomp>") ? "[None for _opaque_item in ()]\n"
        : name && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11) && !strcmp(name, "<setcomp>") ? "{None for _opaque_item in ()}\n"
        : name && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11) && !strcmp(name, "<dictcomp>") ? "{None: None for _opaque_item in ()}\n" : NULL;
    if (!text) return false;
    bool sibling = false;
    for (size_t i = s->codes[c->parent].detached_first; i < s->count; i = s->codes[i].detached_next)
    {
        if (!s->print_work) return false;
        --s->print_work;
        const char *other = py_text(s, s->codes[i].view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (i != index && other && !strcmp(name, other) && s->codes[i].creation_expression) sibling = true;
    }
    if (!sibling) return false;
    py_reason(c->result, NULL, "detached implicit child has no independently printable creation expression");
    if (!xdc_writer_comment(w, "FALLBACK implicit child placeholder; preserves sibling identity only; body and creation facts unknown")
        || !xdc_writer_comment(w, c->result->reason)) return false;
    py_disassemble(w, s->file, &c->view, &s->print_work);
    if (!xdc_writer_write(w, text)) return false;
    c->published = 1;
    c->detached = 1;
    return true;
}
