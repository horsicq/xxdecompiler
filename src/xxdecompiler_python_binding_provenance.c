/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_binding_provenance.h"
#include "xxdecompiler_python_creation.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool tick(py_source *s)
{
    if (!s->print_work) return false;
    --s->print_work;
    return true;
}
static const char *name_at(py_source *s, const py_code *c, uint32_t slot)
{
    xxbyte_python_object object;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], slot, &object) != XXBYTE_STATUS_OK)
        return NULL;
    return py_text(s, object, false);
}
bool py_binding_import_symbol(py_source *s, const char *name)
{
    const py_code *module = s->codes + s->root;
    for (size_t i = 1; i < module->norm.count; i++)
    {
        const py_op *op = module->norm.ops + i;
        if (!tick(s)) return false;
        if ((op->id != OP(STORE_NAME) && op->id != OP(STORE_GLOBAL))
            || (module->norm.ops[i - 1].id != OP(IMPORT_NAME) && module->norm.ops[i - 1].id != OP(IMPORT_FROM))) continue;
        const char *binding = name_at(s, module, op->arg);
        if (!binding) return false;
        if (!strcmp(binding, name)) return true;
    }
    return false;
}
bool py_binding_shared_history(py_source *s, py_code *c)
{
    /* A shared effectful tail immediately before two implicit None returns
     * has an unresolved nested-arm history. Spelling the factored branch
     * with explicit returns can cause CPython to clone that tail per arm. */
    for (size_t r = 0; r + 3 < c->norm.count; r++)
    {
        if (!tick(s)) return false;
        const py_op *op = c->norm.ops + r;
        if (op->id != OP(LOAD_CONST) || c->norm.ops[r + 1].id != OP(RETURN_VALUE)
            || c->norm.ops[r + 2].id != OP(LOAD_CONST) || c->norm.ops[r + 3].id != OP(RETURN_VALUE)
            || op->arg != c->norm.ops[r + 2].arg) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_NONE) continue;
        for (size_t j = 0; j < r; j++)
        {
            if (!tick(s)) return false;
            const py_op *jump = c->norm.ops + j;
            if (!(jump->flags & PY_JUMP) || (jump->flags & PY_COND) || jump->target <= j || jump->target >= r) continue;
            bool linear = true;
            for (size_t k = jump->target; k < r; k++)
            {
                if (!tick(s)) return false;
                if (c->norm.ops[k].flags & (PY_JUMP | PY_SETUP | PY_STOP)) linear = false;
            }
            if (!linear) continue;
            for (size_t k = j + 1; k < jump->target; k++)
            {
                if (!tick(s)) return false;
                const py_op *other = c->norm.ops + k;
                if ((other->flags & PY_JUMP) && !(other->flags & PY_COND) && other->target == jump->target)
                {
                    py_reason(c->result, op, "detached imported call has a shared effectful tail before adjacent implicit returns");
                    return false;
                }
            }
        }
    }
    return true;
}
bool py_binding_import_history(py_source *s, py_code *c)
{
    if (!py_binding_shared_history(s, c)) return false;
    /* A newly exposed imported call must not publish the separate, unproven
     * history where a conditional arm factors normal/handler None returns
     * into a common statement. That region proof belongs to cleanup recovery.
     * Keep the exact raw shape as a refusal until that proof is available. */
    if (!c->exception_count) return true;
    for (size_t i = 0; i + 2 < c->norm.count; i++)
    {
        if (!tick(s)) return false;
        const py_op *op = c->norm.ops + i;
        if (op->id != OP(LOAD_CONST) || c->norm.ops[i + 1].id != OP(RETURN_VALUE)
            || c->norm.ops[i + 2].id != OP(PUSH_EXC_INFO)) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_NONE) continue;
        for (size_t j = 0; j < i; j++)
        {
            if (!tick(s)) return false;
            const py_op *branch = c->norm.ops + j;
            if ((branch->flags & PY_COND) && branch->target > i + 2)
            {
                py_reason(c->result, op, "detached imported call crosses protected None-return copies before a later branch continuation");
                return false;
            }
        }
    }
    return true;
}
bool py_binding_import_prelude(py_source *s, xdc_writer *w)
{
    py_code *module = s->codes + s->root;
    if (module->view.mode != XXBYTE_PYTHON_MODE(3, 11) && module->view.mode != XXBYTE_PYTHON_MODE(3, 12)
        && module->view.mode != XXBYTE_PYTHON_MODE(3, 14))
        return py_creation_prelude(s, w, s->root);
    uint32_t count = module->view.metadata.name_count;
    if (!module->creation_imports)
    {
        module->creation_imports = (uint8_t *)xdc_arena_alloc(&s->arena, count ? count : 1);
        if (!module->creation_imports) return false;
        memset(module->creation_imports, 0, count);
    }
    for (size_t code = 0; code < s->count; code++)
    {
        const py_code *c = s->codes + code;
        if (c->state != 2) continue;
        for (size_t i = 0; i + 1 < c->norm.count; i++)
        {
            const py_op *op = c->norm.ops + i;
            if (!tick(s)) return false;
            if (op->id != OP(LOAD_GLOBAL) || c->norm.ops[i + 1].id != OP(LOAD_ATTR)
                || (module->view.mode == XXBYTE_PYTHON_MODE(3, 14) ? (c->norm.ops[i + 1].flags & PY_METHOD) != 0 : !(op->flags & PY_NULL))) continue;
            const char *name = name_at(s, c, op->arg);
            if (!name || !py_identifier(name)) continue;
            /* The symbol-table import flag survives conditional execution,
             * deletion and rebinding. It says nothing about the live value.
             * Reproduce only that flag in the uncredited module wrapper. */
            for (uint32_t slot = 0; slot < count; slot++)
            {
                if (!tick(s)) return false;
                const char *other = name_at(s, module, slot);
                if (!other) return false;
                if (strcmp(name, other)) continue;
                if (!py_binding_import_symbol(s, name)) break;
                module->creation_imports[slot] = 1;
                break;
            }
        }
    }
    return py_creation_prelude(s, w, s->root);
}
static bool slot_referenced(py_source *s, const py_code *c, uint32_t slot, bool *referenced)
{
    *referenced = false;
    const char *name = py_text(s, c->locals[slot], false);
    if (!name) return false;
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *op = c->norm.ops + i;
        if (!tick(s)) return false;
        if (op->arg == slot && (op->id == OP(LOAD_DEREF) || op->id == OP(STORE_DEREF) || op->id == OP(DELETE_DEREF)
                || op->id == OP(LOAD_CLOSURE) || op->id == OP(LOAD_CLASSDEREF) || op->id == OP(LOAD_FROM_DICT_OR_DEREF)
                || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && (op->id == OP(LOAD_FAST) || op->id == OP(LOAD_FAST_CHECK)))))
            *referenced = true;
        /* super's implicit class capture has its own recovery protocol. */
        if (!strcmp(name, "__class__") && (op->id == OP(LOAD_GLOBAL) || op->id == OP(LOAD_NAME)
                || op->id == OP(LOAD_FAST) || op->id == OP(LOAD_FAST_CHECK) || op->id == OP(LOAD_DEREF)))
        {
            const char *other;
            if (op->id == OP(LOAD_GLOBAL) || op->id == OP(LOAD_NAME)) other = name_at(s, c, op->arg);
            else other = op->arg < c->view.metadata.fast_count ? py_text(s, c->locals[op->arg], false) : NULL;
            if (!other) return false;
            if (!strcmp(other, "super")) *referenced = true;
        }
    }
    return true;
}
bool py_binding_metadata_nonlocals(py_source *s, py_code *c, xdc_writer *w)
{
    /* Generator recovery already owns erased closure references. */
    if (c->norm.generator) return true;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    for (uint32_t slot = 0; slot < c->view.metadata.fast_count; slot++)
    {
        if (!tick(s)) return false;
        if (!c->kinds || !(c->kinds[slot] & 128u)) continue;
        bool referenced;
        if (!slot_referenced(s, c, slot, &referenced)) return false;
        if (referenced) continue;
        const char *name = py_text(s, c->locals[slot], false);
        const char *code_name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!name || !code_name || !py_identifier(name) || !(c->view.metadata.flags & 1u)
            || !strcmp(code_name, "<lambda>") || c->parent >= s->count)
        {
            py_reason(c->result, NULL, "metadata-only free variable requires a named lexical function for a nonlocal directive");
            return false;
        }
        const py_code *parent = s->codes + c->parent;
        bool bound = false;
        for (uint32_t j = 0; j < parent->view.metadata.fast_count; j++)
        {
            if (!tick(s)) return false;
            if (!parent->kinds || !(parent->kinds[j] & (64u | 128u))) continue;
            const char *other = py_text(s, parent->locals[j], false);
            if (!other) return false;
            if (!strcmp(name, other)) bound = true;
        }
        if (!bound)
        {
            py_reason(c->result, NULL, "metadata-only nonlocal has no enclosing cell or free binding");
            return false;
        }
        if (w)
        {
            py_expr *e = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, slot);
            if (!e || !xdc_writer_write(w, "nonlocal ") || !py_print_expr(s, w, e, 0) || !xdc_writer_write(w, "\n")) return false;
        }
    }
    return true;
}
