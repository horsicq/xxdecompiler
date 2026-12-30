/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_namespace.h"
#include "xxdecompiler_python_syntax.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool parameters(py_expr *e)
{
    if (!e || e->kind != PE_TUPLE || !e->count || e->count > 256) return false;
    for (size_t i = 0; i < e->count; i++)
    {
        if (!e->items[i] || e->items[i]->kind != PE_TYPE_PARAM || !py_identifier(e->items[i]->text)) return false;
        for (size_t j = 0; j < i; j++) if (!strcmp(e->items[i]->text, e->items[j]->text)) return false;
    }
    return true;
}
bool py_types_init(py_source *s, py_code *c)
{
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name) return false;
    c->type_scope = !strncmp(name, "<generic parameters of ", 23);
    for (uint32_t i = 0; i < c->view.metadata.fast_count; i++)
    {
        const char *local = py_text(s, c->locals[i], false);
        if (local && !strcmp(local, ".type_params") && (c->kinds[i] & 128)) c->type_class = true;
    }
    if (c->type_scope)
    {
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.metadata.argcount > 2
            || c->view.metadata.kwonlyargcount || (c->view.metadata.flags & (4u | 8u))) return false;
        c->type_locals = py_items(s, c->view.metadata.fast_count);
        if (!c->type_locals) return false;
        memset(c->type_locals, 0, c->view.metadata.fast_count * sizeof(*c->type_locals));
    }
    return true;
}
static int refuse(py_code *c, const py_op *p, const char *why)
{
    py_reason(c->result, p, why);
    return -1;
}
static py_expr *local_name(py_source *s, py_code *c, const py_op *p)
{
    return py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, p->arg);
}
int py_types_op(py_source *s, py_code *c, size_t index, uint32_t *pc, py_expr **stack, size_t *top, unsigned depth)
{
    int namespace_op = py_class_namespace_op(s, c, *pc, stack, top);
    if (namespace_op) return namespace_op;
    const py_op *p = c->norm.ops + *pc;
    py_expr *e = NULL;
    size_t n = *top;
    bool handled = false;
    (void)index;
    (void)depth;
    /* The annotation in *args: *Ts unpacks one value directly after
     * the parameter key. Keep normal destructuring on its own path. */
    if (p->id == OP(UNPACK_SEQUENCE) && p->arg == 1 && *pc >= 2 && n >= 2
        && stack[n - 2]->kind == PE_CONST && stack[n - 1]->kind == PE_NAME
        && c->norm.ops[*pc - 2].id == OP(LOAD_CONST)
        && ((c->type_scope && c->norm.ops[*pc - 1].id == OP(LOAD_FAST))
            || (c->annotation_owner && c->parent < s->count && s->codes[c->parent].type_scope
                && c->norm.ops[*pc - 1].id == OP(LOAD_DEREF))))
    {
        e = py_new_expr(s, PE_STAR);
        if (!e) return -1;
        e->a = stack[n - 1];
        stack[n - 1] = e;
        handled = true;
    }
    else if (c->type_scope && (p->id == OP(STORE_FAST) || p->id == OP(STORE_DEREF)))
    {
        py_expr *name = local_name(s, c, p);
        if (!n || !name || p->arg >= c->view.metadata.fast_count || c->type_locals[p->arg])
            return refuse(c, p, "PEP 695 scope has a repeated or invalid compiler binding");
        e = stack[n - 1];
        if (e->kind == PE_TYPE_PARAM)
        {
            if (n < 2 || stack[n - 2] != e || strcmp(e->text, name->text) || !*pc
                || c->norm.ops[*pc - 1].id != OP(COPY) || c->norm.ops[*pc - 1].arg != 1)
                return refuse(c, p, "PEP 695 type parameter capture does not retain its identity");
        }
        else if (!strcmp(name->text, ".type_params") && parameters(e)) c->type_parameters = e;
        else if (strcmp(name->text, ".generic_base") || e->kind != PE_GENERIC_BASE)
            return refuse(c, p, "PEP 695 annotation scope contains an unmodelled store");
        c->type_locals[p->arg] = e;
        --n;
        handled = true;
    }
    else if (c->type_scope && (p->id == OP(LOAD_FAST) || p->id == OP(LOAD_FAST_CHECK) || p->id == OP(LOAD_DEREF)))
    {
        if (p->arg < c->view.metadata.fast_count && c->type_locals[p->arg])
        {
            e = c->type_locals[p->arg];
            if (p->id == OP(LOAD_FAST) && (c->kinds[p->arg] & (64 | 128)))
            {
                e = local_name(s, c, p);
                if (e) e->kind = PE_CLOSURE;
            }
            else if (e->kind == PE_TYPE_PARAM) e = local_name(s, c, p);
            if (!e || n >= PY_MAX_STACK) return refuse(c, p, "PEP 695 local load limit");
            stack[n++] = e;
            handled = true;
        }
    }
    else if (c->type_class && p->id == OP(LOAD_LOCALS)
        && !(c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && *pc + 1 < c->norm.count
            && c->norm.ops[*pc + 1].id == OP(STORE_DEREF)))
    {
        e = py_new_expr(s, PE_TYPE_DEFAULT);
        if (!e || n >= PY_MAX_STACK) return refuse(c, p, "PEP 695 class namespace limit");
        e->flags = 2;
        stack[n++] = e;
        handled = true;
    }
    else if (c->type_class && p->id == OP(LOAD_FROM_DICT_OR_DEREF))
    {
        if (!n || stack[n - 1]->kind != PE_TYPE_DEFAULT || stack[n - 1]->flags != 2)
            return refuse(c, p, "PEP 695 class lookup lacks its namespace identity");
        e = local_name(s, c, p);
        if (!e) return -1;
        stack[n - 1] = e;
        handled = true;
    }
    else if (c->type_class && p->id == OP(STORE_NAME))
    {
        py_expr *name = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, p->arg);
        if (name && !strcmp(name->text, "__type_params__"))
        {
            py_stmt *prologue = c->first;
            for (unsigned i = 0; i < (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) ? 2u : 1u) && prologue; i++) prologue = prologue->next;
            if (!n || stack[n - 1]->kind != PE_NAME || strcmp(stack[n - 1]->text, ".type_params")
                || *pc < 2 || c->norm.ops[*pc - 1].id != OP(LOAD_FROM_DICT_OR_DEREF)
                || c->norm.ops[*pc - 2].id != OP(LOAD_LOCALS) || c->type_class_ready || !prologue || prologue != c->last)
                return refuse(c, p, "PEP 695 class type parameter prologue differs");
            c->type_class_ready = true;
            --n;
            handled = true;
        }
    }
    if (p->id == OP(CALL_INTRINSIC_1) && p->raw_arg >= 7 && p->raw_arg <= 11)
    {
        if (!n) return refuse(c, p, "PEP 695 intrinsic stack underflow");
        py_expr *a = stack[n - 1];
        if (p->raw_arg <= 9)
        {
            const char *name = a->kind == PE_CONST ? py_text(s, a->object, true) : NULL;
            if (!c->type_scope || !name) return refuse(c, p, "PEP 695 type constructor outside a checked annotation scope");
            e = py_new_expr(s, PE_TYPE_PARAM);
            if (!e) return -1;
            e->text = name;
            e->arg = p->raw_arg;
        }
        else if (p->raw_arg == 10)
        {
            if (!c->type_scope || !parameters(a)) return refuse(c, p, "PEP 695 generic base lacks its type parameter tuple");
            e = py_new_expr(s, PE_GENERIC_BASE);
            if (!e) return -1;
            e->a = a;
        }
        else
        {
            if (a->kind != PE_TUPLE || a->count != 3 || a->items[0]->kind != PE_CONST
                || a->items[2]->kind != PE_FUNCTION) return refuse(c, p, "PEP 695 type alias intrinsic tuple differs");
            const char *name = py_text(s, a->items[0]->object, true);
            py_expr *params = a->items[1], *fn = a->items[2];
            xxbyte_python_object_desc d;
            const char *child_name = fn->code < s->count ? py_text(s, s->codes[fn->code].view.members[XXBYTE_PYTHON_CODE_NAME], false) : NULL;
            bool guard_scope = fn->code < s->count && c->view.mode == XXBYTE_PYTHON_MODE(3, 14)
                && s->codes[fn->code].state == 2 && s->codes[fn->code].annotation_owner;
            if (!name || fn->code >= s->count
                || (!guard_scope && s->codes[fn->code].view.metadata.argcount)
                || !child_name || strcmp(name, child_name)) return refuse(c, p, "PEP 695 alias annotation scope name or signature differs");
            if (!parameters(params))
            {
                if (params->kind != PE_CONST || xxbyte_python_object_info(s->file, params->object, &d) != XXBYTE_STATUS_OK
                    || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return refuse(c, p, "PEP 695 alias type parameter layout differs");
                params = NULL;
            }
            e = py_new_expr(s, PE_TYPE_ALIAS);
            if (!e) return -1;
            e->a = fn;
            e->text = name;
            e->object = a->items[0]->object;
            e->type_params = params;
        }
        stack[n - 1] = e;
        handled = true;
    }
    else if (p->id == OP(CALL_INTRINSIC_2))
    {
        if (!n || n < 2 || !c->type_scope) return refuse(c, p, "PEP 695 binary intrinsic outside a checked annotation scope");
        py_expr *a = stack[n - 2], *b = stack[n - 1];
        if (p->raw_arg == 2 || p->raw_arg == 3)
        {
            const char *name = a->kind == PE_CONST ? py_text(s, a->object, true) : NULL;
            bool guard_scope = b->kind == PE_FUNCTION && b->code < s->count && c->view.mode == XXBYTE_PYTHON_MODE(3, 14)
                && s->codes[b->code].state == 2 && s->codes[b->code].annotation_owner;
            if (!name || b->kind != PE_FUNCTION || b->code >= s->count
                || (!guard_scope && s->codes[b->code].view.metadata.argcount))
                return refuse(c, p, "PEP 695 bound or constraint annotation scope differs");
            const char *child_name = py_text(s, s->codes[b->code].view.members[XXBYTE_PYTHON_CODE_NAME], false);
            if (!child_name || strcmp(name, child_name)) return refuse(c, p, "PEP 695 bound annotation scope name differs");
            py_expr *value = s->codes[b->code].return_value;
            if (s->codes[b->code].state == 2 && value)
            {
                bool tuple = value->kind == PE_TUPLE;
                xxbyte_python_object_desc d;
                if (value->kind == PE_CONST && xxbyte_python_object_info(s->file, value->object, &d) == XXBYTE_STATUS_OK)
                    tuple = d.kind == XXBYTE_PYTHON_OBJECT_TUPLE;
                if (tuple != (p->raw_arg == 3))
                    return refuse(c, p, "PEP 695 bound/constraint expression would change its intrinsic");
            }
            e = py_new_expr(s, PE_TYPE_PARAM);
            if (!e) return -1;
            e->text = name;
            e->arg = 7;
            e->flags = p->raw_arg;
            e->a = b;
        }
        else if (p->raw_arg == 4 && a->kind == PE_FUNCTION && parameters(b))
        {
            e = a;
            e->type_params = b;
        }
        else if (p->raw_arg == 5 && a->kind == PE_TYPE_PARAM && b->kind == PE_FUNCTION && b->code < s->count && !a->b)
        {
            const char *child_name = py_text(s, s->codes[b->code].view.members[XXBYTE_PYTHON_CODE_NAME], false);
            if (!child_name || !a->text || strcmp(a->text, child_name))
                return refuse(c, p, "PEP 696 default annotation scope name differs");
            e = a;
            e->b = b;
        }
        else return refuse(c, p, "PEP 695 intrinsic is not modelled (including type parameter defaults)");
        stack[--n - 1] = e;
        handled = true;
    }
    if (handled)
    {
        c->owners[*pc] = e ? e->identity : PY_NO_INDEX;
        *top = n;
        return 1;
    }
    return 0;
}
bool py_types_call(py_source *s, py_code *c, py_expr **value, unsigned depth)
{
    py_expr *call = *value;
    if (call->kind != PE_CALL || call->a->kind != PE_FUNCTION) return true;
    py_expr *fn = call->a;
    py_code *scope = s->codes + fn->code;
    if (!scope->type_scope) return true;
    if (call->object || call->count != (size_t)scope->view.metadata.argcount || scope->state)
    {
        py_reason(c->result, NULL, "PEP 695 generic scope invocation layout differs");
        return false;
    }
    for (uint32_t i = 0; i < (uint32_t)scope->view.metadata.argcount; i++)
    {
        const char *name = py_text(s, scope->locals[i], false);
        if (!name || (strcmp(name, ".defaults") && strcmp(name, ".kwdefaults"))) return false;
        scope->type_locals[i] = call->items[i];
    }
    if (!py_recover(s, fn->code, false, depth + 1) || !scope->return_value)
    {
        py_reason(c->result, NULL, scope->result->reason[0] ? scope->result->reason : "PEP 695 scope recovery did not produce its return value");
        return false;
    }
    *value = scope->return_value;
    const char *scope_name = py_text(s, scope->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    const char *name = (*value)->kind == PE_TYPE_ALIAS ? (*value)->text
        : py_text(s, s->codes[(*value)->code].view.members[XXBYTE_PYTHON_CODE_NAME], false);
    size_t length = name ? strlen(name) : 0;
    if (!scope_name || !name || strlen(scope_name) != length + 24 || strncmp(scope_name + 23, name, length)
        || scope_name[length + 23] != '>')
    {
        py_reason(c->result, NULL, "PEP 695 generic scope name differs from its definition");
        return false;
    }
    (*value)->type_scope = fn->code + 1;
    return true;
}
bool py_types_finish(py_source *s, py_code *c)
{
    if (c->type_class && !c->type_class_ready)
    {
        py_reason(c->result, NULL, "PEP 695 class is missing its type parameter prologue");
        return false;
    }
    if (!c->type_scope) return true;
    py_expr *e = c->return_value;
    if (!e || (e->kind != PE_FUNCTION && e->kind != PE_CLASS && e->kind != PE_TYPE_ALIAS)
        || !parameters(e->type_params) || !c->first || c->first != c->last || c->first->kind != PS_RETURN)
    {
        py_reason(c->result, NULL, "PEP 695 annotation scope has unaccounted statements or type parameters");
        return false;
    }
    if (e->kind == PE_FUNCTION && e->c && e->c->kind == PE_TUPLE)
    {
        py_code *fn = s->codes + e->code;
        for (size_t i = 1; i < e->c->count; i += 2)
        {
            if (!s->work) return false;
            --s->work;
            py_expr *value = e->c->items[i], *key = e->c->items[i - 1];
            if (value->kind == PE_ANNOTATION) value = value->a;
            if (value->kind != PE_STAR) continue;
            uint32_t slot = (uint32_t)fn->view.metadata.argcount + (uint32_t)fn->view.metadata.kwonlyargcount;
            const char *name = key->kind == PE_CONST ? py_text(s, key->object, true) : NULL;
            const char *vararg = (fn->view.metadata.flags & 4) && fn->locals && slot < fn->view.metadata.fast_count
                ? py_text(s, fn->locals[slot], true) : NULL;
            if (!name || !vararg || strcmp(name, vararg))
            {
                py_reason(c->result, NULL, "starred annotation does not name the variadic positional parameter");
                return false;
            }
        }
    }
    size_t bound_count = 0;
    for (uint32_t i = 0; i < c->view.metadata.fast_count; i++)
        if (c->type_locals[i] && c->type_locals[i]->kind == PE_TYPE_PARAM)
        {
            if (s->work < e->type_params->count)
            {
                py_reason(c->result, NULL, "PEP 695 binding identity proof work limit");
                return false;
            }
            s->work -= e->type_params->count;
            bool present = false;
            ++bound_count;
            for (size_t j = 0; j < e->type_params->count; j++) present |= e->type_params->items[j] == c->type_locals[i];
            if (!present)
            {
                py_reason(c->result, NULL, "PEP 695 scope retains an unused type parameter binding");
                return false;
            }
        }
    if (bound_count != e->type_params->count)
    {
        py_reason(c->result, NULL, "PEP 695 parameter tuple differs from its checked bindings");
        return false;
    }
    for (uint32_t i = c->view.metadata.argcount; i < c->view.metadata.fast_count; i++)
        if (!(c->kinds[i] & 128) && !c->type_locals[i])
        {
            const char *name = py_text(s, c->locals[i], false);
            if (name && i < 2 && (!strcmp(name, ".defaults") || !strcmp(name, ".kwdefaults"))) continue;
            py_reason(c->result, NULL, "PEP 695 scope has an unmodelled local");
            return false;
        }
    (void)s;
    return true;
}
bool py_type_expression_print(py_source *s, xdc_writer *w, py_expr *fn, unsigned depth)
{
    if (!fn || fn->kind != PE_FUNCTION || fn->code >= s->count || depth > 64) return false;
    py_code *c = s->codes + fn->code;
    xxbyte_python_object doc;
    xxbyte_python_object_desc d;
    if (c->state != 2 || !c->first || c->first != c->last || c->first->kind != PS_RETURN || !c->return_value
        || c->dead_locals) return false;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
    {
        if (!c->annotation_owner) return false;
    }
    else if (c->view.metadata.argcount || c->view.metadata.kwonlyargcount || (c->view.metadata.flags & (4u | 8u))
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &doc) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, doc, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
    c->published = 2;
    return py_print_expr(s, w, c->return_value, depth + 1);
}
bool py_type_parameters_print(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    if ((e->type_scope || e->type_params)
        && !py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 12), "release syntax: generic parameters require Python 3.12")) return false;
    if (e->type_scope)
    {
        size_t i = e->type_scope - 1;
        if (i >= s->count || !s->codes[i].type_scope || s->codes[i].state != 2) return false;
        s->codes[i].published = 2;
    }
    py_expr *params = e->type_params;
    if (!params) return true;
    if (!parameters(params) || depth > 64 || !xdc_writer_write(w, "[")) return false;
    for (size_t i = 0; i < params->count; i++)
    {
        py_expr *p = params->items[i];
        if ((i && !xdc_writer_write(w, ", ")) || !xdc_writer_write(w, p->arg == 8 ? "**" : p->arg == 9 ? "*" : "")
            || !xdc_writer_write(w, p->text)) return false;
        if (p->a && (!xdc_writer_write(w, ": ") || !py_type_expression_print(s, w, p->a, depth + 1))) return false;
        if (p->b && (!xdc_writer_write(w, " = ") || !py_type_expression_print(s, w, p->b, depth + 1))) return false;
    }
    return xdc_writer_write(w, "]");
}
bool py_type_alias_print(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    return e && e->kind == PE_TYPE_ALIAS
        && py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 12), "release syntax: type statement requires Python 3.12")
        && xdc_writer_write(w, "type ") && xdc_writer_write(w, e->text)
        && py_type_parameters_print(s, w, e, depth + 1) && xdc_writer_write(w, " = ")
        && py_type_expression_print(s, w, e->a, depth + 1) && xdc_writer_write(w, "\n");
}
