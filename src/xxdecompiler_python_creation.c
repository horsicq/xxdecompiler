/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_creation.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_legacy_creation.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool tick(py_source *s)
{
    if (!s->print_work) return false;
    --s->print_work;
    return true;
}
static const char *table_name(py_source *s, const py_code *c, uint32_t slot)
{
    xxbyte_python_object object;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], slot, &object) != XXBYTE_STATUS_OK)
        return NULL;
    return py_text(s, object, true);
}
/* DEF_IMPORT is a compiler symbol-table property, including imports under
 * branches, protected suites and later rebindings. It does not assert a
 * runtime value. Preserve precisely that property, using a dead import whose
 * module is never imported. IMPORT_FROM also sets the same property. */
static bool import_store(const py_code *c, size_t i)
{
    return i && c->norm.ops[i].id == OP(STORE_NAME)
        && (c->norm.ops[i - 1].id == OP(IMPORT_NAME) || c->norm.ops[i - 1].id == OP(IMPORT_FROM));
}
/* The opaque prelude also reproduces the flag for a module import stored
 * with STORE_GLOBAL (a nested `global` directive changes only the store
 * opcode). Only the binding-tail proof marks such slots. */
static bool prelude_store(const py_code *c, size_t i)
{
    return import_store(c, i) || (i && c->norm.ops[i].id == OP(STORE_GLOBAL)
        && (c->norm.ops[i - 1].id == OP(IMPORT_NAME) || c->norm.ops[i - 1].id == OP(IMPORT_FROM)));
}
bool py_creation_cell(py_source *s, const py_code *parent, uint32_t slot)
{
    if (py_legacy_creation_cell(s, parent, slot)) return true;
    if (parent == s->codes + s->root) return false;
    if (parent->view.mode < XXBYTE_PYTHON_MODE(3, 10) || parent->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return false;
    if (parent->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !py_input_proof(s, (py_code *)parent)) return false;
    if (!parent->kinds || slot >= parent->view.metadata.fast_count || !(parent->kinds[slot] & 64u)) return false;
    const char *name = py_text(s, parent->locals[slot], true);
    if (!name) return false;
    if (!(parent->view.metadata.flags & 1u)) return !strcmp(name, "__class__");
    for (size_t i = 0; i < parent->norm.count; i++)
    {
        if (!tick(s)) return false;
        const py_op *op = parent->norm.ops + i;
        if (op->arg == slot && (op->id == OP(LOAD_CLOSURE)
            || (parent->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && op->id == OP(LOAD_FAST)))) return true;
    }
    return false;
}
bool py_creation_prelude(py_source *s, xdc_writer *w, size_t index)
{
    py_code *c = s->codes + index;
    bool comment = false;
    /* Limit the new compiler proof to releases checked by our oracle. */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14))
        return py_legacy_creation_prelude(s, w, index);
    if (index == s->root)
    {
        uint32_t count = c->view.metadata.name_count;
        uint8_t *emitted = (uint8_t *)xdc_arena_alloc(&s->arena, count ? count : 1);
        if (!emitted) return false;
        memset(emitted, 0, count);
        for (size_t i = 0; i < c->norm.count; i++)
        {
            if (!tick(s)) return false;
            if (!prelude_store(c, i) || !c->creation_imports || c->norm.ops[i].arg >= c->view.metadata.name_count
                || !c->creation_imports[c->norm.ops[i].arg] || emitted[c->norm.ops[i].arg]) continue;
            const char *name = table_name(s, c, c->norm.ops[i].arg);
            if (!name) continue;
            if (!comment && !xdc_writer_comment(w, "opaque compiler bindings only; imports and values are not recovered source")) return false;
            comment = true;
            if (!xdc_writer_write(w, "if False:\n") || !xdc_writer_indent(w, 1)
                || !xdc_writer_write(w, "import _ as ") || !xdc_writer_write(w, name)
                || !xdc_writer_write(w, "\n") || !xdc_writer_indent(w, -1)) return false;
            c->creation_imports[c->norm.ops[i].arg] = 2;
            emitted[c->norm.ops[i].arg] = 1;
        }
    }
    if (c->view.metadata.flags & 1u)
        for (uint32_t slot = 0; slot < c->view.metadata.fast_count; slot++)
        {
            if (!tick(s)) return false;
            if (!py_creation_cell(s, c, slot)) continue;
            const char *name = py_text(s, c->locals[slot], true);
            if (!name) return false;
            if (!comment && !xdc_writer_comment(w, "opaque compiler bindings only; cell values and creation facts remain unknown")) return false;
            comment = true;
            if (!xdc_writer_write(w, "if False:\n") || !xdc_writer_indent(w, 1)
                || !xdc_writer_write(w, name) || !xdc_writer_write(w, " = None\n") || !xdc_writer_indent(w, -1)) return false;
        }
    c->creation_context = true;
    return w->text.status == XXDECOMPILER_OK;
}
static bool imported_history(py_source *s, py_code *c)
{
    if (c->creation_history) return c->creation_history == 1;
    c->creation_history = 2;
    /* New binding credit must not expose the parallel control-flow
     * lanes' still-unproved terminal histories. */
    bool branch = false, none_return = false;
    for (size_t j = 0; j < c->norm.count; j++)
    {
        if (!tick(s)) return false;
        branch |= (c->norm.ops[j].flags & PY_COND) != 0;
        if (j + 1 < c->norm.count && c->norm.ops[j].id == OP(LOAD_CONST)
            && c->norm.ops[j + 1].id == OP(RETURN_VALUE))
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[j].arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
            none_return |= d.kind == XXBYTE_PYTHON_OBJECT_NONE;
        }
    }
    if (branch && none_return && c->exception_count)
    {
        c->result->reason[0] = 0;
        c->result->opcode[0] = 0;
        c->result->offset = 0;
        py_reason(c->result, NULL, "detached imported binding exposes an unproven protected implicit-None exit");
        return false;
    }
    uint32_t *incoming = (uint32_t *)xdc_arena_alloc(&s->arena, (c->norm.count ? c->norm.count : 1) * sizeof(*incoming));
    if (!incoming) return false;
    memset(incoming, 0, c->norm.count * sizeof(*incoming));
    for (size_t j = 0; j < c->norm.count; j++)
    {
        const py_op *op = c->norm.ops + j;
        if (!tick(s)) return false;
        if ((op->flags & (PY_JUMP | PY_COND)) != PY_JUMP || op->target <= j || op->target >= c->norm.count) continue;
        ++incoming[op->target];
    }
    for (size_t j = 0; j < c->norm.count; j++)
    {
        if (!tick(s)) return false;
        if (incoming[j] < 2) continue;
        for (size_t k = j; k < c->norm.count; k++)
        {
            if (!tick(s)) return false;
            const py_op *tail = c->norm.ops + k;
            if (tail->flags & (PY_JUMP | PY_STOP)) break;
            if (tail->id == OP(STORE_ATTR) || tail->id == OP(STORE_SUBSCR))
            {
                c->result->reason[0] = 0;
                py_reason(c->result, tail, "detached imported binding exposes an unproven shared effectful branch tail");
                return false;
            }
        }
    }
    c->creation_history = 1;
    return true;
}
bool py_creation_imported(py_source *s, py_code *c, const py_expr *root)
{
    py_code *module = s->codes + s->root;
    if (!module->creation_context || module->published != 1 || !root || root->kind != PE_NAME
        || root->first_op >= c->norm.count || c->norm.ops[root->first_op].id != OP(LOAD_GLOBAL)) return false;
    for (size_t i = 0; i < module->norm.count; i++)
    {
        if (!tick(s)) return false;
        if (!import_store(module, i) || !module->creation_imports || module->norm.ops[i].arg >= module->view.metadata.name_count
            || module->creation_imports[module->norm.ops[i].arg] != 2) continue;
        const char *name = table_name(s, module, module->norm.ops[i].arg);
        if (name && root->text && !strcmp(name, root->text))
        {
            if (!imported_history(s, c)) return false;
            /* Selection must retain the emitted binding context too. */
            c->detached_binding_rewrite = true;
            return true;
        }
    }
    return false;
}
/* Repeated names are identified by their code handles and constant slots.
 * The unchanged oracle consumes equal-name candidates in constant order.
 * Admit a group only when every member can at least print an opaque wrapper,
 * so a refused first member cannot shift a later member's identity. */
bool py_creation_siblings(py_source *s, size_t index)
{
    const py_code *c = s->codes + index;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return false;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && (!py_input_proof(s, s->codes + index)
            || c->parent >= s->count || !py_input_proof(s, s->codes + c->parent))) return false;
    if (c->parent >= s->count) return false;
    const py_code *parent = s->codes + c->parent;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name || (!py_identifier(name) && strcmp(name, "<lambda>"))) return false;
    uint32_t previous = 0;
    bool have_previous = false;
    bool nested = false;
    for (size_t ancestor = c->parent; ancestor < s->count; ancestor = s->codes[ancestor].parent)
    {
        if (!tick(s)) return false;
        nested |= (s->codes[ancestor].view.metadata.flags & 1u) != 0;
    }
    for (size_t child = parent->detached_first; child < s->count; child = s->codes[child].detached_next)
    {
        if (!tick(s)) return false;
        const py_code *other = s->codes + child;
        const char *other_name = py_text(s, other->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!other_name || strcmp(name, other_name)) continue;
        if (other->result->outcome == XXDECOMPILER_CODE_FAILED || other->type_scope || other->type_class) return false;
        if ((other->view.metadata.flags & 1u) && nested != ((other->view.metadata.flags & 0x10u) != 0)) return false;
        if (other->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && parent->qualname && other->qualname)
        {
            const char *prefix = c->parent == s->root ? "" : parent->qualname;
            const char *separator = c->parent == s->root ? "" : parent->view.metadata.flags & 1u ? ".<locals>." : ".";
            size_t a = strlen(prefix), b = strlen(separator);
            if (strlen(other->qualname) != a + b + strlen(name) || strncmp(other->qualname, prefix, a)
                || strncmp(other->qualname + a, separator, b) || strcmp(other->qualname + a + b, name)) return false;
        }
        /* Lambda wrappers need a valid signature too; implicit iterator
         * parameters are deliberately excluded rather than renamed. */
        size_t parameters = (size_t)other->view.metadata.argcount + other->view.metadata.kwonlyargcount
            + ((other->view.metadata.flags & 4u) != 0) + ((other->view.metadata.flags & 8u) != 0);
        if (parameters > other->view.metadata.fast_count) return false;
        /* Every member needs a compilable wrapper signature. */
        if (!py_proof_parameters(s, other, &s->print_work)) return false;
        for (uint32_t slot = 0; slot < other->view.metadata.fast_count; slot++)
        {
            if (!tick(s)) return false;
            if (slot < parameters && !py_text(s, other->locals[slot], true)) return false;
            if (!(other->kinds[slot] & 128u)) continue;
            const char *free_name = py_text(s, other->locals[slot], true);
            bool bound = false;
            if (!free_name) return false;
            for (uint32_t p = 0; p < parent->view.metadata.fast_count; p++)
            {
                if (!tick(s)) return false;
                const char *parent_name = py_text(s, parent->locals[p], true);
                if (parent_name && !strcmp(parent_name, free_name)
                    && ((parent->kinds[p] & 128u) || py_creation_cell(s, parent, p))) bound = true;
            }
            if (!bound) return false;
        }
        uint32_t found = UINT32_MAX;
        for (uint32_t slot = 0; slot < parent->view.metadata.const_count; slot++)
        {
            xxbyte_python_object object;
            if (!tick(s) || xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK) return false;
            if (object == other->view.object)
            {
                if (found != UINT32_MAX) return false;
                found = slot;
            }
        }
        if (found == UINT32_MAX || (have_previous && found <= previous)) return false;
        previous = found;
        have_previous = true;
        size_t loads = 0;
        for (size_t i = 0; i < parent->norm.count; i++)
        {
            if (!tick(s)) return false;
            if (parent->norm.ops[i].id == OP(LOAD_CONST) && parent->norm.ops[i].arg == found)
            {
                size_t make = i + (parent->view.mode == XXBYTE_PYTHON_MODE(3, 10) ? 2 : 1);
                if (make >= parent->norm.count || parent->norm.ops[make].id != OP(MAKE_FUNCTION)) return false;
                ++loads;
            }
        }
        if (loads != 1) return false;
    }
    return true;
}
