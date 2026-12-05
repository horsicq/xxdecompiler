/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_creation.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_legacy_comp65.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define SITE_OP_CAP 4096u
#define CELL_CAP 256u

typedef struct legacy_creation_row
{
    uint8_t site, cells_ready, new_binding_used;
    uint8_t *cells;
} legacy_creation_row;
struct py_legacy_creation
{
    legacy_creation_row *rows;
};
static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}
static bool tick(py_source *s)
{
    if (!s->print_work) return false;
    --s->print_work;
    return true;
}
static legacy_creation_row *row(py_source *s, const py_code *c)
{
    if (!s->codes || (uintptr_t)c < (uintptr_t)s->codes || !tick(s)) return NULL;
    uintptr_t delta = (uintptr_t)c - (uintptr_t)s->codes;
    size_t index = (size_t)(delta / sizeof(*c));
    if (delta % sizeof(*c) || index >= s->count || s->count > SIZE_MAX / sizeof(legacy_creation_row)) return NULL;
    if (!s->legacy_creation)
    {
        if (s->count > s->print_work) return NULL;
        s->print_work -= s->count;
        s->legacy_creation = xdc_arena_alloc(&s->arena, sizeof(*s->legacy_creation));
        if (!s->legacy_creation) return NULL;
        s->legacy_creation->rows = xdc_arena_alloc(&s->arena, s->count * sizeof(legacy_creation_row));
        if (!s->legacy_creation->rows) return NULL;
        memset(s->legacy_creation->rows, 0, s->count * sizeof(legacy_creation_row));
    }
    return s->legacy_creation->rows ? s->legacy_creation->rows + index : NULL;
}
static bool constant(py_source *s, const py_code *c, uint32_t slot, xxbyte_python_object *value)
{
    return slot < c->view.metadata.const_count && tick(s)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, value) == XXBYTE_STATUS_OK;
}
static bool enters(const py_op *p, const py_op *first, const py_op *last)
{
    return p->raw.operand_count && p->raw.operands[0].type == XXBYTE_OPERAND_BRANCH
        && p->raw.operands[0].value > first->offset && p->raw.operands[0].value <= last->offset;
}
/* Exactly one physical code load, its qualname, and MAKE_FUNCTION. Every
 * freevar is supplied by the corresponding raw LOAD_CLOSURE in an adjacent
 * BUILD_TUPLE. Alternate control entries into the sequence are excluded.
 * Shared admission sees the original parent and child before this proof. */
static bool site(py_source *s, const py_code *child, uint8_t *cells)
{
    if (!legacy(child) || child->parent >= s->count) return false;
    if (child->state == 2 && child->exception_count) return false;
    py_code *parent = s->codes + child->parent;
    legacy_creation_row *cached = row(s, child);
    if (!cached) return false;
    if (cached->site == 1 && !cells) return true;
    if (cached->site == 2) return false;
    if (!parent->norm.count || parent->norm.count > SITE_OP_CAP || !parent->kinds || !parent->locals
        || parent->view.metadata.fast_count > CELL_CAP || child->view.metadata.free_count > CELL_CAP
        || child->damaged_refused || child->proof_refused || parent->damaged_refused || parent->proof_refused
        || !py_input_proof(s, parent) || !py_input_proof(s, (py_code *)child)) return false;
    cached->site = 2;
    const py_op *ops = parent->norm.ops;
    uint32_t load = PY_NO_INDEX, matches = 0;
    for (uint32_t pc = 0; pc < parent->norm.count; ++pc)
    {
        if (!tick(s)) return false;
        if (ops[pc].raw.id != OP(LOAD_CONST)) continue;
        xxbyte_python_object value;
        if (!constant(s, parent, ops[pc].raw_arg, &value)) return false;
        if (value == child->view.object) { load = pc; ++matches; }
    }
    if (matches != 1 || load + 2 >= parent->norm.count || ops[load].id != OP(LOAD_CONST)
        || ops[load + 1].raw.id != OP(LOAD_CONST) || ops[load + 1].id != OP(LOAD_CONST)
        || ops[load + 2].raw.id != OP(MAKE_FUNCTION) || ops[load + 2].id != OP(MAKE_FUNCTION)
        || ops[load].arg != ops[load].raw_arg || ops[load + 1].arg != ops[load + 1].raw_arg
        || ops[load + 2].arg != ops[load + 2].raw_arg
        || ops[load + 2].raw_arg > 15u) return false;
    if (child->genexpr && (ops[load + 2].raw_arg & ~8u)) return false;
    xxbyte_python_object qualified;
    if (!constant(s, parent, ops[load + 1].raw_arg, &qualified)) return false;
    const char *name = py_text(s, qualified, false);
    const char *expected = py_legacy_site_qualname(s, (py_code *)child);
    if (!name || !expected || strcmp(name, expected)) return false;
    uint32_t count = child->view.metadata.free_count;
    if (!count)
    {
        if (ops[load + 2].raw_arg) return false;
        for (uint32_t pc = 0; pc < parent->norm.count; ++pc)
        {
            if (!tick(s)) return false;
            if (enters(ops + pc, ops + load, ops + load + 2)) return false;
        }
        cached->site = 1;
        return true;
    }
    if (!(ops[load + 2].raw_arg & 8u) || load <= count || ops[load - 1].raw.id != OP(BUILD_TUPLE)
        || ops[load - 1].id != OP(BUILD_TUPLE) || ops[load - 1].raw_arg != count
        || ops[load - 1].arg != count) return false;
    uint32_t first = load - count - 1;
    const char *prior_name = NULL;
    for (uint32_t i = 0; i < count; ++i)
    {
        const py_op *p = ops + first + i;
        xxbyte_python_object freevar;
        if (!tick(s) || p->raw.id != OP(LOAD_CLOSURE) || p->id != OP(LOAD_CLOSURE)
            || p->arg >= parent->view.metadata.fast_count || !(parent->kinds[p->arg] & (64u | 128u))
            || xxbyte_python_object_child(s->file, child->view.members[XXBYTE_PYTHON_CODE_FREEVARS], i, &freevar) != XXBYTE_STATUS_OK)
            return false;
        const char *a = py_text(s, parent->locals[p->arg], true), *b = py_text(s, freevar, true);
        if (!a || !b || !strcmp(a, "__debug__") || strcmp(a, b)) return false;
        if (prior_name && strcmp(prior_name, b) >= 0) return false;
        prior_name = b;
        if (!(parent->view.metadata.flags & 1u) && (parent->kinds[p->arg] & 64u) && strcmp(a, "__class__")) return false;
    }
    for (uint32_t pc = 0; pc < parent->norm.count; ++pc)
    {
        if (!tick(s)) return false;
        if (enters(ops + pc, ops + first, ops + load + 2)) return false;
    }
    if (cells)
        for (uint32_t i = 0; i < count; ++i)
            if (parent->kinds[ops[first + i].arg] & 64u) cells[ops[first + i].arg] = 1;
    cached->site = 1;
    return true;
}
/* K65: the same creation-site proof for an implicit comprehension child. */
bool py_legacy_creation_site(py_source *s, const py_code *child)
{
    return site(s, child, NULL);
}
bool py_legacy_creation_cell(py_source *s, const py_code *parent, uint32_t slot)
{
    if (!legacy(parent) || parent == s->codes + s->root || !parent->kinds
        || slot >= parent->view.metadata.fast_count || !(parent->kinds[slot] & 64u)
        || parent->view.metadata.fast_count > CELL_CAP) return false;
    legacy_creation_row *cached = row(s, parent);
    if (!cached) return false;
    if (!cached->cells_ready)
    {
        cached->cells_ready = 1;
        cached->cells = xdc_arena_alloc(&s->arena, (size_t)parent->view.metadata.fast_count + 1);
        if (!cached->cells) return false;
        memset(cached->cells, 0, (size_t)parent->view.metadata.fast_count + 1);
        size_t count = 0;
        for (size_t i = parent->detached_first; i < s->count; i = s->codes[i].detached_next)
        {
            if (!tick(s) || ++count > s->count) return false;
            if (s->codes[i].view.metadata.free_count) (void)site(s, s->codes + i, cached->cells);
        }
    }
    return cached->cells && cached->cells[slot] != 0;
}
bool py_legacy_creation_closure(py_source *s, const py_code *child, const py_code *parent)
{
    if (!legacy(child) || !child->view.metadata.free_count || !child->kinds || !parent->kinds) return true;
    bool local = false;
    for (uint32_t i = 0; i < child->view.metadata.fast_count; ++i)
    {
        if (!tick(s)) return false;
        if (!(child->kinds[i] & 128u)) continue;
        const char *name = py_text(s, child->locals[i], true);
        if (!name) return false;
        for (uint32_t j = 0; j < parent->view.metadata.fast_count; ++j)
        {
            if (!tick(s)) return false;
            if (!(parent->kinds[j] & 64u)) continue;
            const char *other = py_text(s, parent->locals[j], true);
            if (other && !strcmp(name, other)) local = true;
        }
    }
    if (!local) return true;
    if (child->state == 2 && child->exception_count)
    {
        py_reason(child->result, NULL, "legacy opaque-parent capture would expose a protected child; protected admission is pending");
        return false;
    }
    legacy_creation_row *cached = row(s, child);
    bool ok = cached && (cached->site == 1 || site(s, child, NULL));
    if (ok) cached->new_binding_used = 1;
    if (!ok) py_reason(child->result, NULL, "legacy opaque-parent closure creation sequence is not proven");
    return ok;
}
bool py_legacy_creation_context(py_source *s, const py_code *c)
{
    if (!legacy(c) || c->state != 2 || !c->exception_count || !s->legacy_creation || !s->legacy_creation->rows) return true;
    size_t at = c->parent;
    for (unsigned depth = 0; at < s->count; ++depth)
    {
        if (depth == 64 || !tick(s)) return false;
        if (s->legacy_creation->rows[at].new_binding_used)
        {
            py_reason(c->result, NULL, "legacy opaque-parent capture would expose a protected descendant; protected admission is pending");
            return false;
        }
        at = s->codes[at].parent;
    }
    return true;
}
bool py_legacy_creation_prelude(py_source *s, xdc_writer *w, size_t index)
{
    py_code *c = s->codes + index;
    if (!legacy(c) || !(c->view.metadata.flags & 1u)) return true;
    bool comment = false;
    for (uint32_t slot = 0; slot < c->view.metadata.fast_count; ++slot)
    {
        if (!tick(s)) return false;
        if (!py_legacy_creation_cell(s, c, slot)) continue;
        const char *name = py_text(s, c->locals[slot], true);
        if (!name) return false;
        if (!comment && !xdc_writer_comment(w, "opaque compiler bindings only; cell values and creation facts remain unknown")) return false;
        comment = true;
        if (!xdc_writer_write(w, "if False:\n") || !xdc_writer_indent(w, 1) || !xdc_writer_write(w, name)
            || !xdc_writer_write(w, " = None\n") || !xdc_writer_indent(w, -1)) return false;
    }
    return w->text.status == XXDECOMPILER_OK;
}
/* A generator expression is already recovered and admitted independently.
 * Supply only its proven lexical creation and an explicitly opaque iterable,
 * through the established generator printer and detached-context checks. */
bool py_legacy_creation_prepare(py_source *s)
{
    if (s->root >= s->count || !legacy(s->codes + s->root)) return true;
    for (size_t i = 0; i < s->count; ++i)
    {
        py_code *c = s->codes + i;
        if (!tick(s)) return false;
        if (!legacy(c) || i == s->root || c->parent >= s->count || c->creation_expression
            || c->state != 2 || !c->genexpr || !c->gen_value || !c->gen_clauses || c->exception_count
            || c->result->reason[0] || c->view.metadata.argcount != 1 || c->view.metadata.posonlyargcount
            || c->view.metadata.kwonlyargcount || c->view.metadata.flags & (4u | 8u | 0x80u | 0x200u)) continue;
        py_code *parent = s->codes + c->parent;
        if (parent->state == 2 && !parent->print_declined && !(s->creation_retry && c->parent == s->root)) continue;
        bool predicates = true;
        size_t clauses = 0;
        for (const py_expr *cl = c->gen_clauses; cl; cl = cl->c)
        {
            if (!tick(s) || ++clauses > 64) { predicates = false; break; }
            if (cl->kind == PE_GEN_IF && !py_legacy_test_operand(s, c, cl->a)) predicates = false;
        }
        if (!predicates) continue;
        if (!site(s, c, NULL) || !py_legacy_site_qualname(s, c)) continue;
        if (c->parent != s->root && !py_legacy_site_qualname(s, parent)) continue;
        py_expr *fn = py_new_expr(s, PE_FUNCTION), *iterator = py_new_expr(s, PE_ITERATOR);
        py_expr *empty = py_new_expr(s, PE_TUPLE), *call = py_new_expr(s, PE_CALL);
        if (!fn || !iterator || !empty || !call || !(call->items = py_items(s, 1))) return false;
        fn->code = i;
        iterator->a = empty;
        call->a = fn; call->count = 1; call->items[0] = iterator;
        c->creation_expression = py_gen_call(s, parent, call);
    }
    return py_legacy_comp65_prepare(s);
}
