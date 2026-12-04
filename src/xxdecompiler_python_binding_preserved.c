/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_binding.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool tick(py_source *s)
{
    if (!s->print_work) return false;
    --s->print_work;
    return true;
}
static const char *op_name(py_source *s, const py_code *c, const py_op *op)
{
    xxbyte_python_object object;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], op->arg, &object) != XXBYTE_STATUS_OK)
        return NULL;
    return py_text(s, object, false);
}
static bool global_write(uint32_t id)
{
    return id == OP(STORE_NAME) || id == OP(STORE_GLOBAL) || id == OP(DELETE_NAME) || id == OP(DELETE_GLOBAL);
}
/* A static, single module binding. Its store must be in the linear entry
 * prefix, outside every protected interval. Check the entire stream for
 * rebinding/deletion and star imports, even if body recovery failed. This is
 * compiler provenance, not a claim about values after arbitrary Python calls.
 * Enclosing function locals are not replaced with module bindings. */
bool py_binding_preserved_import(py_source *s, py_code *c, const py_expr *root)
{
    py_code *module = s->codes + s->root;
    size_t store = SIZE_MAX;
    bool shadow;
    if (!root || root->kind != PE_NAME || !(root->flags & 0x100)
        || root->first_op >= c->norm.count || c->norm.ops[root->first_op].id != OP(LOAD_GLOBAL))
    {
        py_reason(c->result, NULL, "detached call receiver has no proven module-global lookup");
        return false;
    }
    if (!py_scope_global_shadow(s, c, root->arg, &shadow) || shadow)
    {
        py_reason(c->result, NULL, "detached binding conflicts with an enclosing lexical local");
        return false;
    }
    size_t ancestor = (size_t)(c - s->codes);
    for (unsigned depth = 0; ancestor < s->count && ancestor != s->root; depth++)
    {
        if (depth > 64 || !tick(s)) return false;
        const py_code *scope = s->codes + ancestor;
        for (size_t i = 0; i < scope->norm.count; i++)
        {
            const py_op *op = scope->norm.ops + i;
            if (!tick(s)) return false;
            bool class_write = !(scope->view.metadata.flags & 1u) && global_write(op->id);
            if (!class_write && op->id != OP(STORE_GLOBAL) && op->id != OP(DELETE_GLOBAL)) continue;
            const char *name = op_name(s, scope, op);
            if (!name) return false;
            if (!strcmp(name, root->text))
            {
                py_reason(c->result, NULL, "detached module binding conflicts with an enclosing global/class write");
                return false;
            }
        }
        ancestor = scope->parent;
    }
    for (size_t i = 0; i < module->norm.count; i++)
    {
        const py_op *op = module->norm.ops + i;
        if (!tick(s)) return false;
        if (op->id == OP(IMPORT_STAR))
        {
            py_reason(c->result, NULL, "detached binding is ambiguous after a module star import");
            return false;
        }
        if (!global_write(op->id)) continue;
        const char *name = op_name(s, module, op);
        if (!name) return false;
        if (strcmp(name, root->text)) continue;
        if (store != SIZE_MAX || op->id == OP(DELETE_NAME) || op->id == OP(DELETE_GLOBAL))
        {
            py_reason(c->result, NULL, "detached module binding has multiple writes or a deletion");
            return false;
        }
        store = i;
    }
    if (store == SIZE_MAX)
    {
        py_reason(c->result, NULL, "detached module binding is absent from the raw instruction stream");
        return false;
    }
    for (size_t i = 0; i < store; i++)
    {
        const py_op *op = module->norm.ops + i;
        if (!tick(s)) return false;
        if (op->flags & (PY_JUMP | PY_STOP | PY_SETUP))
        {
            /* Retain the established diagnostic for an omitted conditional
             * binding, including the existing detached safety snapshots. */
            py_reason(c->result, NULL, "detached attribute call requires the enclosing import binding");
            return false;
        }
    }
    for (size_t i = 0; i < module->exception_count; i++)
    {
        if (!tick(s)) return false;
        if (module->exceptions[i].first <= store && store < module->exceptions[i].end)
        {
            py_reason(c->result, NULL, "detached module binding store has an enclosing exception handler");
            return false;
        }
    }
    if ((!store || (module->norm.ops[store - 1].id != OP(IMPORT_NAME)
            && module->norm.ops[store - 1].id != OP(IMPORT_FROM))))
    {
        py_reason(c->result, NULL, "detached module receiver is not a single direct import binding");
        return false;
    }
    return true;
}
