/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_binding.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool tick(py_source *s) { if (!s->print_work) return false; --s->print_work; return true; }
static const char *name_at(py_source *s, const py_code *c, uint32_t slot)
{
    xxbyte_python_object object;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], slot, &object) == XXBYTE_STATUS_OK
        ? py_text(s, object, true) : NULL;
}
/* Retain only the exact absolute, single-component import protocol. Relative
 * and from imports, dotted names and imports across control/protection remain
 * for the general binding-provenance lane. */
static bool import_at(py_source *s, const py_code *c, uint32_t store, const char **module, const char **alias)
{
    const py_op *ops = c->norm.ops;
    if (store < 3 || (ops[store].id != OP(STORE_NAME) && ops[store].id != OP(STORE_GLOBAL))
        || ops[store - 1].id != OP(IMPORT_NAME) || ops[store - 2].id != OP(LOAD_CONST)
        || ops[store - 3].id != OP(LOAD_CONST)) return false;
    xxbyte_python_object level, from;
    xxbyte_python_object_desc a, b;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[store - 3].arg, &level) != XXBYTE_STATUS_OK
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[store - 2].arg, &from) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, level, &a) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, from, &b) != XXBYTE_STATUS_OK
        || !(a.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || a.int64_value || b.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
    *module = name_at(s, c, ops[store - 1].arg);
    *alias = name_at(s, c, ops[store].arg);
    return *module && *alias;
}
static uint32_t prefix_end(py_source *s, const py_code *c)
{
    uint32_t end = 0;
    for (uint32_t pc = 0; pc < c->norm.count && pc < 4096; pc++)
    {
        if (!tick(s)) break;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_STOP | PY_SETUP)) || p->id == OP(MAKE_FUNCTION)) break;
        bool protected = false;
        for (size_t j = 0; j < c->exception_count; j++)
        {
            if (!tick(s)) return end;
            if (c->exceptions[j].first <= pc && pc < c->exceptions[j].end) protected = true;
        }
        if (protected) break;
        if (p->id == OP(LOAD_CONST))
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind == XXBYTE_PYTHON_OBJECT_CODE) break;
        }
        end = pc + 1;
    }
    return end;
}
static bool supported_alias(py_source *s, const char *name, uint32_t end)
{
    py_code *root = s->codes + s->root;
    for (uint32_t pc = 3; pc < end; pc++)
    {
        const char *module, *alias;
        if (!tick(s)) return false;
        if (import_at(s, root, pc, &module, &alias) && !strcmp(alias, name)) return true;
    }
    return false;
}
static bool shared_exit(py_source *s, const py_code *c)
{
    /* A newly available import must not expose an unfactored branch suffix.
     * Several forward arms sharing effects before an implicit exit need the
     * original enclosing else to retain CPython's block-cloning decisions. */
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 12)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!tick(s)) return true;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_COND)) != PY_JUMP || p->target <= pc + 1 || p->target >= c->norm.count) continue;
        uint32_t target = p->target;
        bool effect = false, exit = false, shared = false;
        for (uint32_t j = target; j < c->norm.count && j - target < 16; j++)
        {
            if (!tick(s)) return true;
            const py_op *q = c->norm.ops + j;
            if (q->id == OP(RETURN_VALUE)) { exit = true; break; }
            if (q->flags & (PY_JUMP | PY_STOP)) break;
            if (q->id == OP(STORE_ATTR) || q->id == OP(STORE_SUBSCR) || q->id == OP(POP_TOP)) effect = true;
        }
        if (!effect || !exit) continue;
        for (uint32_t j = pc + 1; j < target; j++)
        {
            if (!tick(s)) return true;
            const py_op *q = c->norm.ops + j;
            if ((q->flags & (PY_JUMP | PY_COND)) == PY_JUMP && q->target == target) shared = true;
        }
        if (shared) return true;
    }
    return false;
}
bool py_binding_import_retained(py_source *s, py_code *c, const py_expr *root)
{
    uint32_t end = s->root_import_end;
    /* The unified opaque prelude retains the same compiler import symbol.
     * The old linear-prefix proof remains the preservation path for its
     * already supported bodies; no runtime parent value is asserted. */
    if (!end && s->codes[s->root].creation_context) end = prefix_end(s, s->codes + s->root);
    if (!end || !root || root->kind != PE_NAME || !root->text
        || !supported_alias(s, root->text, end)) return false;
    if (shared_exit(s, c))
    {
        py_reason(c->result, NULL, "retained import exposes an unproven shared effectful implicit-exit suffix");
        return false;
    }
    return true;
}
bool py_binding_emit_import_prefix(py_source *s, xdc_writer *w)
{
    py_code *root = s->codes + s->root;
    if (root->view.mode < XXBYTE_PYTHON_MODE(3, 11) || root->view.mode > XXBYTE_PYTHON_MODE(3, 12)) return true;
    size_t available = s->print_work, cap = available < 65536 ? available : 65536;
    s->print_work = cap;
    uint32_t end = prefix_end(s, root);
    bool needed = false;
    for (size_t i = 0; i < s->count && !needed && s->print_work; i++)
    {
        py_code *c = s->codes + i;
        if (i == s->root || c->state != 2 || c->exception_count || c->view.metadata.free_count
            || !(c->view.metadata.flags & 1u) || !py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], true)) continue;
        for (uint32_t pc = 0; pc + 1 < c->norm.count && !needed; pc++)
        {
            if (!tick(s)) break;
            if (c->norm.ops[pc].id != OP(LOAD_GLOBAL) || !(c->norm.ops[pc].flags & PY_NULL)
                || c->norm.ops[pc + 1].id != OP(LOAD_ATTR) || (c->norm.ops[pc + 1].flags & PY_METHOD)) continue;
            py_expr receiver = {0};
            receiver.kind = PE_NAME; receiver.flags = 0x100;
            receiver.first_op = pc; receiver.arg = c->norm.ops[pc].arg;
            receiver.text = name_at(s, c, receiver.arg);
            if (!receiver.text || !supported_alias(s, receiver.text, end)) continue;
            xxdecompiler_unit_code_result saved = *c->result;
            needed = py_binding_module_import(s, c, &receiver);
            *c->result = saved;
        }
    }
    bool limited = !s->print_work;
    s->print_work = available - (cap - s->print_work);
    if (!needed || limited) return true;
    unsigned imports = 0;
    for (uint32_t pc = 3; pc < end && imports < 64; pc++)
    {
        const char *module, *alias;
        if (!tick(s)) return false;
        if (!import_at(s, root, pc, &module, &alias)) continue;
        if (!xdc_writer_write(w, "import ") || !xdc_writer_write(w, module)
            || (strcmp(module, alias) && (!xdc_writer_write(w, " as ") || !xdc_writer_write(w, alias)))
            || !xdc_writer_write(w, "\n")) return false;
        ++imports;
        s->root_import_end = pc + 1;
    }
    return true;
}
