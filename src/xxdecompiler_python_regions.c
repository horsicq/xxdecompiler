/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k75.h"
#include "xxdecompiler_python_k78.h"
#include "xxdecompiler_python_tail_k33.h"
#include "xxdecompiler_python_def_layout.h"
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_assert_literal.h"
#include "xxdecompiler_python_tables.h"
#include "xxdecompiler_python_exception_tail.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_k80.h"
#include "xxdecompiler_python_k82.h"
#include "xxdecompiler_python_protected_loops.h"
#include "xxdecompiler_python_k71.h"
#include "xxdecompiler_python_open_spans.h"
#include "xxdecompiler_python_branches.h"
#include "xxdecompiler_python_skeleton.h"
#include "xxdecompiler_python_plain.h"
#include "xxdecompiler_python_values.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_damaged.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_module314.h"
#include "xxdecompiler_python_fold314.h"
#include "xxdecompiler_python_with_loop314.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_values314.h"
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_legacy_latch.h"
#include "xxdecompiler_python_legacy_while.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_legacy_control.h"
#include "xxdecompiler_python_legacy_branches57.h"
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_k53.h"
#include "xxdecompiler_python_legacy_comp65.h"
#include "xxdecompiler_python_k67.h"
#include "xxdecompiler_python_k68.h"
#include "xxdecompiler_python_k66.h"
#include "xxdecompiler_python_r6.h"
#include "xxdecompiler_python_k72.h"
#include "xxdecompiler_python_k76.h"
#include "xxdecompiler_python_r8.h"
#include "xxdecompiler_python_r9.h"
#include "xxdecompiler_python_k77.h"
#include "xxdecompiler_python_k79.h"
#include "xxdecompiler_python_k81.h"
#include "xxdecompiler_python_k83.h" /* K83 */
#include "xxdecompiler_python_k84.h"
#include "xxdecompiler_python_k87.h"
#include "xxdecompiler_python_k89.h"
#include "xxdecompiler_python_f1.h" /* F1 */
#include "xxdecompiler_python_k86.h" /* K86 */
#include "xxdecompiler_python_k85.h" /* K85 */
#include "xxdecompiler_python_k91.h" /* K91 */
#include "xxdecompiler_python_k93.h" /* K93 */
#include "xxdecompiler_python_k95.h" /* K95 */
#include "xxdecompiler_python_k94.h" /* K94 */
#include "xxdecompiler_python_k96.h" /* K96 */
#include "xxdecompiler_python_k97.h" /* K97 */
#include "xxdecompiler_python_k98.h" /* K98 */
#include "xxdecompiler_python_k100.h" /* K100 */
#include "xxdecompiler_python_k101.h" /* K101 */
#include <string.h>
#include <stdio.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
py_expr *py_new_expr(py_source *s, py_expr_kind kind)
{
    py_expr *e;
    if (!s->work)
        return NULL;
    --s->work;
    e = (py_expr *)xdc_arena_alloc(&s->arena, sizeof(*e));
    if (e)
    {
        memset(e, 0, sizeof(*e));
        e->kind = kind;
        e->identity = ++s->next_value;
        e->effect = e->identity;
        e->first_op = PY_NO_INDEX;
        e->creation_op = PY_NO_INDEX;
    }
    return e;
}
py_expr **py_items(py_source *s, size_t n)
{
    if (n > PY_MAX_OPS)
        return NULL;
    return (py_expr **)xdc_arena_alloc(&s->arena, (n ? n : 1) * sizeof(py_expr *));
}
py_expr *py_constant(py_source *s, xxbyte_python_object o)
{
    py_expr *e = py_new_expr(s, PE_CONST);
    if (e)
        e->object = o;
    return e;
}
py_expr *py_name(py_source *s, const py_code *c, xxbyte_python_code_field field, uint32_t index)
{
    xxbyte_python_object o = 0;
    const char *name;
    py_expr *e;
    bool local = field == XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES;
    if ((local ? (!c->locals || index >= c->view.metadata.fast_count ? true : (o = c->locals[index], false))
               : xxbyte_python_object_child(s->file, c->view.members[field], index, &o) != XXBYTE_STATUS_OK)
        || (name = py_text(s, o, false)) == NULL
        || (!py_identifier(name) && !(local && !index && (c->genexpr || py_legacy_comp_input(s, c))) && !((c->type_scope || c->type_class)
            && (!strcmp(name, ".type_params") || !strcmp(name, ".generic_base")
                || !strcmp(name, ".defaults") || !strcmp(name, ".kwdefaults")))))
    {
        py_reason(c->result, NULL, "identifier needs release-specific Unicode/keyword handling");
        return NULL;
    }
    if (c->genexpr && local && !index)
    {
        if (strcmp(name, ".0")) return NULL;
        py_expr *input = py_new_expr(s, PE_GEN_INPUT);
        e = py_new_expr(s, PE_ITERATOR);
        if (e) e->a = input;
        if (e)
            for (size_t pc = 0; pc < c->norm.count; pc++)
                if (c->norm.ops[pc].id == OP(FOR_ITER))
                {
                    if (c->norm.ops[pc].flags & PY_ASYNC_FOR) e->flags |= 1;
                    break;
                }
        return input ? e : NULL;
    }
    e = py_new_expr(s, PE_NAME);
    if (e)
    {
        e->text = name;
        if (field == XXBYTE_PYTHON_CODE_NAMES) e->flags |= 0x100;
        if (field == XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES) e->flags |= 0x200;
        e->arg = index;
    }
    return e;
}
static py_stmt *stmt(py_source *s, py_code *c, py_stmt_kind kind, py_expr *a, py_expr *b)
{
    py_stmt *st = (py_stmt *)xdc_arena_alloc(&s->arena, sizeof(*st));
    if (!st)
        return NULL;
    st->kind = kind;
    st->a = a;
    st->b = b;
    st->c = NULL;
    st->identity = ++s->next_value;
    st->flags = 0;
    st->next = NULL;
    st->body = st->orelse = st->finalbody = NULL;
    st->handlers = NULL;
    if (c->last)
        c->last->next = st;
    else
        c->first = st;
    c->last = st;
    return st;
}
static bool is_none(py_source *s, py_expr *e)
{
    xxbyte_python_object_desc d;
    return e && e->kind == PE_CONST && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
py_stmt *py_add_stmt(py_source *s, py_code *c, py_stmt_kind kind, py_expr *a, py_expr *b)
{
    return stmt(s, c, kind, a, b);
}
static bool constant_contains(py_source *s, xxbyte_python_object root, xxbyte_python_object wanted, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (root == wanted)
        return true;
    if (depth > 64 || !s->work)
        return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, root, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET && d.kind != XXBYTE_PYTHON_OBJECT_SLICE))
        return false;
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, root, i, &child) == XXBYTE_STATUS_OK && constant_contains(s, child, wanted, depth + 1))
            return true;
    }
    return false;
}
/* Only the outer display can be folded to a frozenset by its consumer.
 * A nested display would instead construct a mutable (unhashable) set. */
static bool display_constants(py_source *s, xxbyte_python_object root, const xxbyte_python_object_desc *d, unsigned depth)
{
    if (d->kind != XXBYTE_PYTHON_OBJECT_TUPLE && d->kind != XXBYTE_PYTHON_OBJECT_FROZENSET
        && d->kind != XXBYTE_PYTHON_OBJECT_SLICE) return true;
    if (depth > 64) return false;
    for (uint32_t i = 0; i < d->count; ++i)
    {
        xxbyte_python_object child;
        xxbyte_python_object_desc part;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, root, i, &child) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, child, &part) != XXBYTE_STATUS_OK
            || part.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || !display_constants(s, child, &part, depth + 1)) return false;
    }
    return true;
}
static py_expr *binary(py_source *s, py_expr_kind kind, py_expr *a, py_expr *b)
{
    py_expr *e = py_new_expr(s, kind);
    if (e)
    {
        e->a = a;
        e->b = b;
    }
    return e;
}
static bool extend(py_source *s, py_expr *e, py_expr **items, size_t count)
{
    return py_shape_extend(s, e, items, count);
}

/* Share the member nodes used by SET_UPDATE and the 3.14 membership
 * and iteration displays. Only SET_UPDATE needs padding to three items. */
static bool display_items(py_source *s, py_expr *e, xxbyte_python_object object, uint32_t count)
{
    if (count > PY_MAX_OPS - e->count) return false;
    for (uint32_t j = 0; j < count; ++j)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, j, &child) != XXBYTE_STATUS_OK) return false;
        py_expr *item = py_constant(s, child);
        if (!item || !extend(s, e, &item, 1)) return false;
        item->flags |= 0x800;
    }
    return true;
}

static bool same_target(py_expr *a, py_expr *b)
{
    if (a == b)
        return true;
    if (!a || !b || a->kind != b->kind)
        return false;
    if (a->kind == PE_NAME)
        return !strcmp(a->text, b->text);
    if (a->kind == PE_ATTR)
        return a->a == b->a && !strcmp(a->text, b->text);
    if (a->kind == PE_SUB)
        return a->a == b->a
            && (a->b == b->b
                || (a->b && b->b && a->b->kind == PE_SLICE && b->b->kind == PE_SLICE && a->b->a == b->b->a && a->b->b == b->b->b
                    && a->b->c == b->b->c));
    if (a->kind == PE_SLICE)
        return a->a == b->a && a->b == b->b && a->c == b->c;
    return false;
}
static bool dead_truthy(py_source *s, const py_expr *e)
{
    if (!e) return false;
    if (e->kind == PE_NAME && (e->flags & 1u) && e->text && !strcmp(e->text, "True")) return true;
    if (e->kind != PE_CONST) return false;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return false;
    return d.kind == XXBYTE_PYTHON_OBJECT_TRUE
        || ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value);
}
static bool dead_break(const py_stmt *st, unsigned depth)
{
    if (!st || depth > 64) return false;
    for (; st; st = st->next)
    {
        if (st->kind == PS_BREAK) return true;
        if (st->kind == PS_WHILE || st->kind == PS_FOR) continue;
        if (dead_break(st->body, depth + 1) || dead_break(st->orelse, depth + 1)
            || dead_break(st->finalbody, depth + 1)) return true;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (dead_break(h->body, depth + 1)) return true;
    }
    return false;
}
static bool dead_tail(py_source *s, const py_stmt *st, unsigned depth)
{
    if (!st || depth > 64) return false;
    if (st->kind == PS_RETURN || st->kind == PS_RAISE) return true;
    if (st->kind == PS_WHILE && !st->orelse && dead_truthy(s, st->a) && !dead_break(st->body, 0)) return true;
    if (st->kind == PS_IF && st->orelse)
        return dead_tail(s, st->body, depth + 1) && dead_tail(s, st->orelse, depth + 1);
    return false;
}
bool py_leading_true_if(py_source *s, const py_code *c, uint32_t first)
{
    if (!s || !c || first >= c->norm.count
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || c->norm.generator || c->class_body || c->view.metadata.const_count == 0
        || c->norm.ops[first].id != OP(NOP) || first + 1 >= c->norm.count
        || c->norm.ops[first + 1].id == OP(NOP)) return false;
    for (uint32_t i = 0; i < first; ++i)
    {
        const py_op *p = c->norm.ops + i;
        if ((p->flags & PY_GEN_SKIP) || p->id == OP(RESUME) || p->id == OP(MAKE_CELL)
            || p->id == OP(COPY_FREE_VARS)) continue;
        return false;
    }
    for (size_t i = 0; i < c->norm.count; ++i)
    {
        if (!(c->norm.ops[i].flags & PY_JUMP)) continue;
        if (c->norm.ops[i].target == first || c->norm.ops[i].target <= i) return false;
    }
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    return d.kind == XXBYTE_PYTHON_OBJECT_TRUE
        || ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value);
}
static bool leading_true_if_apply(py_source *s, py_code *c)
{
    py_stmt *marker = NULL;
    for (py_stmt *st = c->first; st; st = st->next)
        if (st->flags & PY_STMT_FOLDED_LEADING_IF) { marker = st; break; }
    if (!marker) return true;
    if (marker->kind != PS_PASS || marker->a || marker->body) return false;
    py_stmt *inner = marker->next;
    if (!inner) return false;
    if (inner->kind != PS_ASSIGN && inner->kind != PS_EXPR && inner->kind != PS_DELETE
        && inner->kind != PS_RETURN && inner->kind != PS_RAISE && inner->kind != PS_ASSERT
        && inner->kind != PS_IMPORT && inner->kind != PS_ANNOTATE && inner->kind != PS_TYPE_ALIAS
        && inner->kind != PS_BREAK && inner->kind != PS_CONTINUE && inner->kind != PS_DEF) return false;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (c->view.metadata.const_count == 0
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (!(d.kind == XXBYTE_PYTHON_OBJECT_TRUE
        || ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value))) return false;
    py_expr *condition = py_new_expr(s, PE_CONST);
    if (!condition) return false;
    condition->object = object;
    marker->kind = PS_IF;
    marker->a = condition;
    marker->b = NULL;
    marker->c = NULL;
    marker->body = inner;
    marker->next = inner->next;
    inner->next = NULL;
    if (c->last == inner) c->last = marker;
    /* Reconstruct folded dead-else references: constants first encountered
     * out of bytecode order before a later load belonged to that dead suite. */
    uint32_t const_count = c->view.metadata.const_count;
    if (const_count)
    {
        uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)const_count + 1);
        uint32_t *holes = (uint32_t *)xdc_arena_alloc(&s->arena, (size_t)const_count * sizeof(uint32_t));
        if (!seen || !holes) return false;
        memset(seen, 0, (size_t)const_count + 1);
        seen[0] = 1;
        size_t hole_count = 0;
        for (size_t pc = 0; pc < c->norm.count; ++pc)
        {
            const py_op *op = c->norm.ops + pc;
            if (op->id != OP(LOAD_CONST) && op->id != OP(KW_NAMES)) continue;
            if (op->arg >= const_count) continue;
            xxbyte_python_object loaded;
            xxbyte_python_object_desc d;
            if (!s->work) return false;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &loaded) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, loaded, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET
                || d.kind == XXBYTE_PYTHON_OBJECT_SLICE || d.kind == XXBYTE_PYTHON_OBJECT_CODE) { seen[op->arg] = 1; continue; }
            for (uint32_t slot = 0; slot < op->arg; ++slot)
            {
                if (seen[slot]) continue;
                xxbyte_python_object prior;
                xxbyte_python_object_desc pd;
                if (!s->work) return false;
                --s->work;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &prior) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, prior, &pd) != XXBYTE_STATUS_OK) return false;
                if (pd.kind == XXBYTE_PYTHON_OBJECT_CODE || pd.kind == XXBYTE_PYTHON_OBJECT_NONE
                    || pd.kind == XXBYTE_PYTHON_OBJECT_TUPLE || pd.kind == XXBYTE_PYTHON_OBJECT_FROZENSET
                    || pd.kind == XXBYTE_PYTHON_OBJECT_SLICE) continue;
                holes[hole_count++] = slot;
                seen[slot] = 1;
            }
            seen[op->arg] = 1;
        }
        if (hole_count && c->dead_names)
        {
            py_code dead_else = {0};
            size_t names_count = c->dead_names->count;
            for (size_t i = 0; i < hole_count; ++i)
            {
                if (i >= names_count) return false;
                py_expr *source_name = c->dead_names->items[i];
                py_expr *target = py_new_expr(s, PE_NAME), *value = py_new_expr(s, PE_CONST);
                if (!target || !value) return false;
                target->text = source_name->text;
                target->flags = source_name->flags;
                target->arg = source_name->arg;
                xxbyte_python_object hole;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], holes[i], &hole) != XXBYTE_STATUS_OK)
                    return false;
                value->object = hole;
                if (!stmt(s, &dead_else, PS_ASSIGN, target, value)) return false;
            }
            for (size_t i = hole_count; i < names_count; ++i)
            {
                py_expr *source_name = c->dead_names->items[i];
                py_expr *target = py_new_expr(s, PE_NAME);
                if (!target) return false;
                target->text = source_name->text;
                target->flags = source_name->flags;
                target->arg = source_name->arg;
                if (!stmt(s, &dead_else, PS_EXPR, target, NULL)) return false;
            }
            marker->orelse = dead_else.first;
        }
    }
    return true;
}
static py_stmt *find_named_assert(py_stmt *st, const char *name)
{
    for (; st; st = st->next)
    {
        if (st->kind == PS_ASSERT && st->a && st->a->kind == PE_NAME && st->a->text && !strcmp(st->a->text, name))
            return st;
        py_stmt *inner = find_named_assert(st->body, name);
        if (!inner) inner = find_named_assert(st->orelse, name);
        if (!inner) inner = find_named_assert(st->finalbody, name);
        for (const py_handler *h = st->handlers; !inner && h; h = h->next)
            inner = find_named_assert(h->body, name);
        if (inner) return inner;
    }
    return NULL;
}
static bool false_seed_assert_apply(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || c->class_body || !c->table_seeds) return true;
    xxbyte_python_object false_obj = 0;
    bool needed = false;
    for (uint32_t slot = 0; slot < c->view.metadata.const_count; ++slot)
    {
        if (!c->table_seeds[slot]) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_FALSE) { false_obj = object; needed = true; }
    }
    if (!needed) return true;
    py_stmt *assertion = find_named_assert(c->first, "__name__");
    if (!assertion) return true;
    py_expr *false_node = py_new_expr(s, PE_CONST);
    py_expr *fold = py_new_expr(s, PE_BOOL);
    if (!false_node || !fold) return false;
    false_node->object = false_obj;
    fold->a = assertion->a;
    fold->b = false_node;
    fold->text = "or";
    fold->first_op = assertion->a->first_op;
    assertion->a = fold;
    return true;
}
static bool bool_fold_apply(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || c->class_body || c->exception_count || c->norm.generator) return true;
    py_stmt *first = c->first, *second = first ? first->next : NULL;
    if (!first || !second || second->next || first->kind != PS_EXPR || second->kind != PS_EXPR
        || !first->a || !second->a || first->a->kind != PE_CONST || second->a->kind != PE_CONST) return true;
    xxbyte_python_object first_obj = first->a->object, second_obj = second->a->object;
    uint32_t first_slot = UINT32_MAX, second_slot = UINT32_MAX;
    for (uint32_t slot = 0; slot < c->view.metadata.const_count; ++slot)
    {
        xxbyte_python_object value;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &value) != XXBYTE_STATUS_OK) return false;
        if (value == first_obj) first_slot = slot;
        if (value == second_obj) second_slot = slot;
    }
    if (first_slot == UINT32_MAX || second_slot == UINT32_MAX || second_slot >= first_slot) return true;
    xxbyte_python_object_desc td, fd;
    if (xxbyte_python_object_info(s->file, second_obj, &td) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, first_obj, &fd) != XXBYTE_STATUS_OK) return false;
    bool truthy = td.kind == XXBYTE_PYTHON_OBJECT_TRUE
        || ((td.kind == XXBYTE_PYTHON_OBJECT_INT || td.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (td.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && td.int64_value);
    bool falsey = fd.kind == XXBYTE_PYTHON_OBJECT_FALSE
        || ((fd.kind == XXBYTE_PYTHON_OBJECT_INT || fd.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (fd.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && !fd.int64_value);
    if (!truthy || !falsey) return true;
    py_expr *t1 = py_new_expr(s, PE_CONST), *f1 = py_new_expr(s, PE_CONST);
    py_expr *t2 = py_new_expr(s, PE_CONST), *f2 = py_new_expr(s, PE_CONST);
    py_expr *and_expr = py_new_expr(s, PE_BOOL), *or_expr = py_new_expr(s, PE_BOOL);
    if (!t1 || !f1 || !t2 || !f2 || !and_expr || !or_expr) return false;
    t1->object = t2->object = second_obj;
    f1->object = f2->object = first_obj;
    and_expr->a = t1; and_expr->b = f1; and_expr->text = "and"; and_expr->first_op = first->a->first_op;
    or_expr->a = t2; or_expr->b = f2; or_expr->text = "or"; or_expr->first_op = second->a->first_op;
    first->a = and_expr;
    second->a = or_expr;
    return true;
}
static py_stmt *find_empty_branch(py_stmt *st)
{
    for (; st; st = st->next)
    {
        if (st->kind == PS_IF && st->body
            && (!st->orelse || (st->orelse->kind == PS_PASS && !st->orelse->next)))
            return st;
        py_stmt *inner = find_empty_branch(st->body);
        if (!inner) inner = find_empty_branch(st->orelse);
        if (!inner) inner = find_empty_branch(st->finalbody);
        for (const py_handler *h = st->handlers; !inner && h; h = h->next)
            inner = find_empty_branch(h->body);
        if (inner) return inner;
    }
    return NULL;
}
static bool seed_assert_else_apply(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 11)
        || c->class_body || !c->table_seeds) return true;
    xxbyte_python_object truth = 0, message = 0;
    uint32_t truth_slot = UINT32_MAX;
    bool needed = false;
    for (uint32_t slot = 0; slot < c->view.metadata.const_count; ++slot)
    {
        if (!c->table_seeds[slot]) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE) { truth = object; truth_slot = slot; needed = true; }
    }
    if (!needed) return true;
    for (uint32_t slot = truth_slot + 1; slot < c->view.metadata.const_count && !message; ++slot)
    {
        if (!c->table_seeds[slot]) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_STR) message = object;
    }
    py_stmt *branch = find_empty_branch(c->first);
    if (!branch || !branch->body) return true;
    py_stmt *tail = branch->body;
    while (tail->next) tail = tail->next;
    if (!message && tail->kind != PS_ASSERT) return true;
    py_expr *test = py_new_expr(s, PE_CONST);
    if (!test) return false;
    test->object = truth;
    py_expr *msg = NULL;
    if (message)
    {
        msg = py_new_expr(s, PE_CONST);
        if (!msg) return false;
        msg->object = message;
    }
    py_code holder = {0};
    py_stmt *assertion = stmt(s, &holder, PS_ASSERT, test, msg);
    if (!assertion) return false;
    branch->orelse = assertion;
    return true;
}
static bool seed_empty_apply(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || c->first || !c->table_seeds) return true;
    for (uint32_t slot = 0; slot < c->view.metadata.const_count; ++slot)
    {
        if (!c->table_seeds[slot]) continue;
        bool loaded = false;
        for (size_t pc = 0; pc < c->norm.count && !loaded; ++pc)
        {
            const py_op *op = c->norm.ops + pc;
            if ((op->id == OP(LOAD_CONST) || op->id == OP(KW_NAMES)) && op->arg == slot) loaded = true;
        }
        if (loaded) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
            || d.kind == XXBYTE_PYTHON_OBJECT_NONE || d.kind == XXBYTE_PYTHON_OBJECT_FALSE
            || ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
                && (!(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || !d.int64_value))) continue;
        py_expr *dead = NULL;
        if (c->dead_names)
        {
            if (c->dead_names->count != 1) continue;
            py_expr *source_name = c->dead_names->items[0];
            dead = py_new_expr(s, PE_NAME);
            if (!dead) return false;
            dead->text = source_name->text;
            dead->flags = source_name->flags;
            dead->arg = source_name->arg;
        }
        py_expr *test = py_new_expr(s, PE_CONST), *body = py_new_expr(s, PE_CONST), *other = py_new_expr(s, PE_CONST);
        py_expr *fold = py_new_expr(s, PE_CONDITIONAL);
        if (!test || !body || !other || !fold) return false;
        test->object = body->object = other->object = object;
        fold->a = test;
        fold->b = body;
        fold->c = dead ? dead : other;
        if (!stmt(s, c, PS_EXPR, fold, NULL)) return false;
        if (dead) c->dead_names = NULL;
    }
    return true;
}
typedef struct dead_name_scan
{
    py_source *s;
    const py_code *c;
    uint8_t *present;
} dead_name_scan;
static bool dead_name_text(dead_name_scan *scan, const char *text)
{
    if (!text) return true;
    uint32_t count = scan->c->view.metadata.name_count;
    for (uint32_t i = 0; i < count; ++i)
    {
        xxbyte_python_object object;
        const char *name;
        if (!scan->s->work) return false;
        --scan->s->work;
        if (xxbyte_python_object_child(scan->s->file, scan->c->view.members[XXBYTE_PYTHON_CODE_NAMES], i, &object) != XXBYTE_STATUS_OK
            || !(name = py_text(scan->s, object, false))) return false;
        if (!strcmp(name, text)) { scan->present[i] = 1; break; }
    }
    return true;
}
static bool dead_name_expr(dead_name_scan *scan, const py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || !scan->s->work) return false;
    --scan->s->work;
    if ((e->kind == PE_NAME || e->kind == PE_ATTR) && !dead_name_text(scan, e->text)) return false;
    if (!dead_name_expr(scan, e->a, depth + 1) || !dead_name_expr(scan, e->b, depth + 1)
        || !dead_name_expr(scan, e->c, depth + 1)) return false;
    for (size_t i = 0; i < e->count && e->items; ++i)
        if (!dead_name_expr(scan, e->items[i], depth + 1)) return false;
    for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
        if (!dead_name_expr(scan, cl->target, depth + 1) || !dead_name_expr(scan, cl->value, depth + 1)) return false;
    return true;
}
static bool dead_name_stmt(dead_name_scan *scan, const py_stmt *st, unsigned depth)
{
    if (!st || depth > 64 || !scan->s->work) return false;
    --scan->s->work;
    if (!dead_name_expr(scan, st->a, depth + 1) || !dead_name_expr(scan, st->b, depth + 1)
        || !dead_name_expr(scan, st->c, depth + 1)) return false;
    if (st->body && !dead_name_stmt(scan, st->body, depth + 1)) return false;
    if (st->orelse && !dead_name_stmt(scan, st->orelse, depth + 1)) return false;
    if (st->finalbody && !dead_name_stmt(scan, st->finalbody, depth + 1)) return false;
    for (const py_handler *h = st->handlers; h; h = h->next)
    {
        if (!dead_name_expr(scan, h->type, depth + 1) || !dead_name_expr(scan, h->name, depth + 1)
            || !dead_name_stmt(scan, h->body, depth + 1)) return false;
    }
    return true;
}
static bool dead_names_place_holes(py_source *s, py_code *c)
{
    /* An initial NOP can carry a folded suite without adding instructions.
     * Keep an unused prefix of co_names together in its original order. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
        && c->first && c->first->kind == PS_PASS && !c->first->flags && c->first->next)
    {
        size_t count = c->dead_names->count;
        size_t i = 0;
        while (i < count && c->dead_names->items[i]->arg == i) ++i;
        if (i == count)
        {
            py_expr *test = py_new_expr(s, PE_NAME);
            if (!test) return false;
            test->text = "False";
            test->flags = 1 | PY_EXPR_FOLDED_DEAD_TEST;
            py_code body = {0};
            for (i = 0; i < count; ++i)
                if (!stmt(s, &body, PS_EXPR, c->dead_names->items[i], NULL)) return false;
            c->first->kind = PS_IF;
            c->first->flags = PY_STMT_DEAD_NAMES_GUARD;
            c->first->a = test;
            c->first->body = body.first;
            return true;
        }
    }
    uint32_t name_count = c->view.metadata.name_count;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)name_count + 1);
    uint8_t *present = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)name_count + 1);
    if (!seen || !present) return false;
    memset(seen, 0, (size_t)name_count + 1);
    for (size_t index = 0; index < c->dead_names->count; ++index)
    {
        py_expr *item = c->dead_names->items[index];
        uint32_t dead_slot = item->arg;
        py_stmt **link = &c->first;
        bool placed = false;
        while (*link)
        {
            memset(present, 0, (size_t)name_count + 1);
            dead_name_scan scan = {s, c, present};
            if (!dead_name_stmt(&scan, *link, 0)) return false;
            if (present[dead_slot])
            {
                for (uint32_t slot = 0; slot < name_count; ++slot)
                    if (present[slot]) seen[slot] = 1;
                placed = true;
                break;
            }
            bool has_greater = false, unseen_lower = false;
            for (uint32_t slot = 0; slot < name_count; ++slot)
            {
                if (!present[slot]) continue;
                if (slot > dead_slot) has_greater = true;
                if (slot < dead_slot && !seen[slot]) unseen_lower = true;
            }
            if (has_greater)
            {
                if (unseen_lower) return false;
                py_stmt *target = *link;
                py_expr **slot = NULL;
                if ((target->kind == PS_RAISE || target->kind == PS_RETURN || target->kind == PS_EXPR) && target->a)
                    slot = &target->a;
                else if (target->kind == PS_ASSIGN && target->b)
                    slot = &target->b;
                if (!slot) return false;
                py_expr *test = py_new_expr(s, PE_NAME);
                py_expr *fold = py_new_expr(s, PE_CONDITIONAL);
                if (!test || !fold) return false;
                test->text = "None"; test->flags = 1 | PY_EXPR_FOLDED_DEAD_TEST;
                fold->a = test; fold->b = item; fold->c = *slot;
                *slot = fold;
                placed = true;
                break;
            }
            for (uint32_t slot = 0; slot < name_count; ++slot)
                if (present[slot]) seen[slot] = 1;
            link = &(*link)->next;
        }
        if (!placed) return false;
        seen[dead_slot] = 1;
    }
    return true;
}
static bool dead_names_append(py_source *s, py_code *c)
{
    bool has_names = c->dead_names && c->dead_names->count;
    if (!has_names && !c->dead_none_guard) return true;
    if (c->dead_none_guard && (!c->last || !dead_tail(s, c->last, 0))) return false;
    if (has_names)
    {
        if (c->dead_name_holes)
        {
            if (!dead_names_place_holes(s, c)) return false;
        }
        else if (c->last && dead_tail(s, c->last, 0))
        {
            for (size_t i = 0; i < c->dead_names->count; ++i)
                if (!stmt(s, c, PS_EXPR, c->dead_names->items[i], NULL)) return false;
        }
        else
        {
            /* Without a terminal last statement, bare dead-name expressions would
             * add load/pop bytecode. An always-false `if None:` guard still records
             * the names in symtable/co_names order, while the compiler folds the
             * branch away without emitting code or allocating another constant. */
            xxbyte_python_object none = 0;
            bool have_none = false;
            for (uint32_t slot = 0; slot < c->view.metadata.const_count && !have_none; ++slot)
            {
                xxbyte_python_object value;
                xxbyte_python_object_desc d;
                if (!s->work) return false;
                --s->work;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &value) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, value, &d) != XXBYTE_STATUS_OK) return false;
                if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) { none = value; have_none = true; }
            }
            if (!have_none) return false;
            py_expr *condition = py_new_expr(s, PE_CONST);
            if (!condition) return false;
            condition->object = none;
            py_code body = {0};
            for (size_t i = 0; i < c->dead_names->count; ++i)
                if (!stmt(s, &body, PS_EXPR, c->dead_names->items[i], NULL)) return false;
            py_stmt *branch = stmt(s, c, PS_IF, condition, NULL);
            if (!branch) return false;
            branch->flags |= PY_STMT_DEAD_NAMES_GUARD;
            branch->body = body.first;
        }
    }
    if (c->dead_none_guard)
    {
        xxbyte_python_object none = 0;
        bool have_none = false;
        for (uint32_t slot = 0; slot < c->view.metadata.const_count && !have_none; ++slot)
        {
            xxbyte_python_object value;
            xxbyte_python_object_desc d;
            if (!s->work) return false;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &value) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, value, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) { none = value; have_none = true; }
        }
        if (!have_none) return false;
        py_expr *condition = py_new_expr(s, PE_CONST);
        if (!condition) return false;
        condition->object = none;
        py_code body = {0};
        if (!stmt(s, &body, PS_PASS, NULL, NULL)) return false;
        py_stmt *branch = stmt(s, c, PS_IF, condition, NULL);
        if (!branch) return false;
        branch->flags |= PY_STMT_DEAD_NAMES_GUARD;
        branch->body = body.first;
    }
    return true;
}
/* 3.6 spells `import a.b.c as alias` as IMPORT_NAME 'a.b.c' followed by a
 * LOAD_ATTR chain for the dotted suffix and one STORE_NAME for the alias. */
static bool import_attr_alias(py_source *s, const py_code *c, py_expr **value)
{
    if (!c || c->view.mode != XXBYTE_PYTHON_MODE(3, 6) || !value || !*value || (*value)->kind != PE_ATTR)
        return false;
    const char *parts[64];
    unsigned count = 0;
    py_expr *cur = *value;
    while (cur && cur->kind == PE_ATTR)
    {
        if (!cur->text || count == 64) return false;
        parts[count++] = cur->text;
        cur = cur->a;
    }
    if (!cur || cur->kind != PE_IMPORT || cur->arg || !is_none(s, cur->b) || !cur->text) return false;
    const char *dot = strchr(cur->text, '.');
    if (!dot) return false;
    const char *suffix = dot + 1;
    size_t suffix_len = strlen(suffix), pos = 0;
    for (unsigned i = 0; i < count; ++i)
    {
        if (i)
        {
            if (pos >= suffix_len || suffix[pos] != '.') return false;
            ++pos;
        }
        const char *part = parts[count - 1 - i];
        size_t length = strlen(part);
        if (length > suffix_len - pos || memcmp(suffix + pos, part, length) != 0) return false;
        pos += length;
    }
    if (pos != suffix_len) return false;
    *value = cur;
    cur->flags |= 4;
    return true;
}
static bool assign(py_source *s, py_code *c, py_expr *target, py_expr *value, py_expr **stack, size_t top)
{
    if (c->parallel_assignment) return py_shape_parallel_store(s, c, target, value, top);

    if (!target || !value)
        return false;
    if (value->kind == PE_UNPACK)
    {
        if (value->a)
            return false;
        value->a = target;
        return true;
    }
    if (value->kind == PE_BINARY && (value->flags & PY_INPLACE) && !same_target(target, value->a))
        return false;
    if (value->kind == PE_ATTR) (void)import_attr_alias(s, c, &value);
    if (value->kind == PE_IMPORT_FROM && top == 1 && stack[0] == value->a)
        top = 0;
    py_expr *import_root = value;
    for (unsigned level = 0; import_root->kind == PE_IMPORT_FROM && level < 64; level++)
        import_root = import_root->a;
    if (value->kind == PE_IMPORT_FROM && import_root->kind == PE_IMPORT && is_none(s, import_root->b))
    {
        /* import package.member as alias uses IMPORT_FROM with a None
         * from-list. It is distinct from a from-import. */
        if (value->code != strlen(import_root->text))
            return false;
        value = import_root;
        value->flags |= 4;
    }
    /* A chain holds only the same value identity below the current store. */
    for (size_t i = 0; i < top; i++)
        if (stack[i] != value)
            return false;
    if (c->last && c->last->kind == PS_ASSIGN)
    {
        /* Stack copies of one expression become one assignment chain. A
         * chain crossing an unpack target wraps the remaining value in
         * assignment-name walruses; absorb only wrappers beyond the frontier
         * already flattened, reversing outer->inner order to source order. */
        py_expr *front = c->chain_stmt == c->last ? c->chain_value : c->last->b;
        py_expr *tail = value, *names[64];
        size_t count = 0;
        bool matched = value == front;
        if (!matched && value->kind == PE_WALRUS)
        {
            matched = true;
            while (tail != front && tail->kind == PE_WALRUS)
            {
                if (count == 64 || !tail->a || tail->a->kind != PE_NAME)
                {
                    matched = false;
                    break;
                }
                names[count++] = tail->a;
                tail = tail->b;
            }
            if (tail != front)
                matched = false;
        }
        if (matched)
        {
            if (c->last->a->kind != PE_CHAIN)
            {
                py_expr *chain = py_new_expr(s, PE_CHAIN);
                if (!chain || !extend(s, chain, &c->last->a, 1))
                    return false;
                c->last->a = chain;
            }
            while (count)
                if (!extend(s, c->last->a, &names[--count], 1))
                    return false;
            if (!extend(s, c->last->a, &target, 1))
                return false;
            c->chain_stmt = c->last;
            c->chain_value = value;
            return true;
        }
    }
    py_stmt_kind kind = value->kind == PE_TYPE_ALIAS ? PS_TYPE_ALIAS
        : value->kind == PE_FUNCTION || value->kind == PE_CLASS ? PS_DEF
        : value->kind == PE_IMPORT || value->kind == PE_IMPORT_FROM           ? PS_IMPORT
                                                                              : PS_ASSIGN;
    if (value->kind == PE_FUNCTION)
    {
        const char *name = py_text(s, s->codes[value->code].view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (name && !strcmp(name, "<lambda>"))
            kind = PS_ASSIGN;
    }
    if (kind == PS_DEF && target->kind != PE_NAME)
        return false;
    if (kind == PS_DEF && !py_def_layout_claim(s, c, value))
        return false;
    if (value->kind == PE_IMPORT_FROM)
    {
        if (c->last && c->last->kind == PS_IMPORT && c->last->b->kind == PE_TUPLE && c->last->b->a == value->a)
            return extend(s, c->last->a, &target, 1) && extend(s, c->last->b, &value, 1);
        py_expr *targets = py_new_expr(s, PE_TUPLE), *imports = py_new_expr(s, PE_TUPLE);
        if (!targets || !imports || !extend(s, targets, &target, 1) || !extend(s, imports, &value, 1))
            return false;
        imports->a = value->a;
        return stmt(s, c, PS_IMPORT, targets, imports) != NULL;
    }
    if (kind == PS_ASSIGN && !c->first && target->kind == PE_NAME && !strcmp(target->text, "__doc__") && value->kind == PE_CONST
        && (c == s->codes + s->root || c->class_body))
    {
        /* K27: only a string constant has a docstring spelling. */
        xxbyte_python_object_desc doc;
        if (xxbyte_python_object_info(s->file, value->object, &doc) != XXBYTE_STATUS_OK || doc.kind != XXBYTE_PYTHON_OBJECT_STR)
            return false;
        return stmt(s, c, PS_EXPR, value, NULL) != NULL;
    }
    py_stmt *created = stmt(s, c, kind, target, value);
    if (created && kind == PS_ASSIGN)
    {
        c->chain_stmt = created;
        c->chain_value = value;
    }
    return created != NULL;
}
static bool recover_range(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr **, size_t *, py_loop *, unsigned);
static bool unconditional(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
static bool natural_member(const py_code *c, uint32_t header, uint32_t pc)
{
    return c->loops && header < c->norm.count && pc < c->norm.count
        && c->loops[(size_t)c->block_at[header] * c->block_count + c->block_at[pc]];
}
/* 3.10-3.13: a for loop whose protected suite breaks/returns on the normal
 * path and whose handler path jumps back to the FOR_ITER header also lacks
 * natural-loop membership because the normal CFG omits the exception edge.
 * Require the protected SETUP_FINALLY immediately after the target store and
 * an unconditional handler back edge to the FOR_ITER header. */

/* 3.11-3.13: a for loop whose body is only a terminal try/except (all paths
 * return or raise) has no back edge to the FOR_ITER header. The handler may
 * be an out-of-line island before or after the loop exit. */
static bool exception_terminal_for(py_source *s, const py_code *c, uint32_t header)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !c->tries || header >= c->norm.count || ops[header].id != OP(FOR_ITER)
        || (ops[header].flags & PY_ASYNC_FOR)) return false;
    uint32_t end = ops[header].target;
    if (end <= header + 1 || end > c->norm.count) return false;
    bool found = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->first <= header || r->first >= end) continue;
        if (r->dispatch >= r->after || r->after > c->norm.count) return false;
        found = true;
    }
    if (!found) return false;
    uint8_t *good = (uint8_t *)xdc_arena_alloc(&s->arena, end - header);
    if (!good) return false;
    memset(good, 0, end - header);
    for (uint32_t pc = end; pc-- > header + 1;)
    {
        if (!s->work) return false;
        --s->work;
        bool island = false;
        for (const py_try_region *r = c->tries; r; r = r->next)
        {
            if (!s->work) return false;
            --s->work;
            if (r->first > header && r->first < end && pc >= r->dispatch && pc < r->after)
                island = true;
        }
        if (island) { good[pc - header] = 1; continue; }
        const py_op *p = ops + pc;
        bool exit = p->id == OP(RETURN_VALUE) || p->id == OP(RETURN_CONST) || p->id == OP(RAISE_VARARGS);
        if (p->id == OP(FOR_ITER) || p->id == OP(YIELD_VALUE) || (p->flags & (PY_SETUP | PY_COND | PY_JUMP))) return false;
        if (!exit) exit = pc + 1 < end && good[pc + 1 - header];
        good[pc - header] = (uint8_t)exit;
    }
    return good[1] != 0;
}

static bool exception_region_island(const py_code *c, uint32_t header, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (header >= c->norm.count || ops[header].id != OP(FOR_ITER)) return false;
    uint32_t end = ops[header].target;
    for (const py_try_region *r = c->tries; r; r = r->next)
        if (r->first > header && r->first < end && pc >= r->dispatch && pc < r->after) return true;
    return false;
}
static bool handler_for_header(const py_code *c, uint32_t pc, uint32_t normal)
{
    if (!c || c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || pc + 2 >= normal || normal > c->norm.count
        || c->norm.ops[pc].id != OP(FOR_ITER) || c->norm.ops[pc].raw.id != OP(FOR_ITER)) return false;
    uint32_t setup = pc + 2;
    uint32_t store = c->norm.ops[pc + 1].id;
    if (store != OP(STORE_FAST) && store != OP(STORE_NAME) && store != OP(STORE_GLOBAL)
        && store != OP(STORE_DEREF)) return false;
    if (c->norm.ops[setup].id != OP(SETUP_FINALLY)) return false;
    uint32_t dispatch = c->norm.ops[setup].target;
    if (dispatch <= setup || dispatch >= normal) return false;
    for (uint32_t j = dispatch; j < normal; j++)
    {
        const py_op *p = c->norm.ops + j;
        if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->target == pc) return true;
    }
    return false;
}
/* 3.10-3.13: a leading `while True:` whose try body leaves the loop
 * (break or return) and whose only back edge comes from the handler's
 * normal path has no natural-loop block membership: the normal CFG omits
 * the implicit exception edge. The NOP header, the SETUP_FINALLY body and
 * an unconditional back edge to the protected body still prove the header
 * candidate; the usual loop recovery and exit proofs judge the rest.
 * A module needs an explicit forward break jump in the protected body;
 * returning None there is left to the established refusal. */
static bool handler_loop_header(const py_code *c, uint32_t pc, uint32_t end)
{
    if (!c || c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || pc + 1 >= end || pc + 1 >= c->norm.count || end > c->norm.count
        || c->norm.ops[pc].id != OP(NOP) || c->norm.ops[pc].raw.id != OP(NOP)
        || c->norm.ops[pc + 1].id != OP(SETUP_FINALLY)) return false;
    bool back = false, forward = false;
    uint32_t setup_target = c->norm.ops[pc + 1].target;
    for (uint32_t j = pc + 2; j < end; j++)
    {
        const py_op *p = c->norm.ops + j;
        if ((p->flags & (PY_JUMP | PY_COND)) != PY_JUMP) continue;
        if (p->target == pc || p->target == pc + 1) back = true;
        else if (j < setup_target && p->target >= setup_target) forward = true;
    }
    return back && ((c->view.metadata.flags & 1u) || forward);
}
/* 3.10-3.13: a constant `while 1:` whose every path leaves the loop by a
 * break, raise or return has no back edge and therefore no natural-loop
 * entry. The compiler still leaves the header NOP marker. Recognize the
 * terminal-only shape and return the common forward break target. */
static bool latchless_const_loop(const py_code *c, uint32_t pc, uint32_t end, uint32_t *exit)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || c->exception_count || c->norm.generator || pc + 2 >= end || end > c->norm.count
        || c->norm.ops[pc].id != XXBYTE_PYTHON_ID_NOP || c->norm.ops[pc].raw.id != XXBYTE_PYTHON_ID_NOP)
        return false;
    const py_op *last = c->norm.ops + end - 1;
    if (!(last->flags & PY_STOP)) return false;
    uint32_t target = PY_NO_INDEX;
    for (uint32_t j = pc + 1; j < end; j++)
    {
        const py_op *p = c->norm.ops + j;
        if (!(p->flags & (PY_JUMP | PY_COND))) continue;
        if (p->target <= pc || p->target > c->norm.count) return false;
        if ((p->flags & PY_JUMP) && !(p->flags & PY_COND))
        {
            if (p->target < end || p->target >= c->norm.count) return false;
            if (target != PY_NO_INDEX && target != p->target) return false;
            target = p->target;
        }
        else if (p->target >= end) return false;
    }
    if (target == PY_NO_INDEX) return false;
    if (exit) *exit = target;
    return true;
}
/* 3.12/3.13 retarget the break of a terminal inner constant loop to the
 * enclosing branch's join. All paths of the arm then stop or reach that one
 * forward target, which skips the false suite. */
static bool latchless_loop_join(py_source *s, const py_code *c, uint32_t first, uint32_t target, uint32_t end, uint32_t *join)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || c->exception_count || c->norm.generator || first >= target || target >= end || end > c->norm.count)
        return false;
    uint32_t candidate = PY_NO_INDEX;
    for (uint32_t j = first; j < target; j++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if ((p->flags & (PY_JUMP | PY_COND)) != PY_JUMP) continue;
        if (p->target <= target || p->target > end) continue;
        if (candidate != PY_NO_INDEX && candidate != p->target) return false;
        candidate = p->target;
    }
    if (candidate == PY_NO_INDEX || candidate <= target) return false;
    /* The false suite must be a real terminal else block, not a loop latch
     * or another control-flow edge back to the enclosing loop. */
    const py_op *rest_last = c->norm.ops + candidate - 1;
    if (!(rest_last->flags & PY_STOP)) return false;
    for (uint32_t j = target; j < candidate; j++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->norm.ops[j].flags & (PY_JUMP | PY_COND | PY_SETUP)) return false;
    }
    uint8_t seen[4096];
    uint32_t queue[4096];
    size_t count = target - first, head = 0, tail = 1;
    if (!count || count > sizeof(seen)) return false;
    memset(seen, 0, count);
    queue[0] = first;
    seen[0] = 1;
    bool reached = false;
    while (head < tail)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t at = queue[head++];
        const py_op *p = c->norm.ops + at;
        if (p->flags & PY_STOP) continue;
        uint32_t next[2] = {at + 1, PY_NO_INDEX};
        if (p->flags & (PY_JUMP | PY_COND))
        {
            next[0] = p->target;
            if (p->flags & PY_COND) next[1] = at + 1;
        }
        for (unsigned edge = 0; edge < 2; edge++)
        {
            uint32_t to = next[edge];
            if (to == PY_NO_INDEX) continue;
            if (to == candidate) { reached = true; continue; }
            if (to < first || to >= target) return false;
            if (!seen[to - first])
            {
                if (tail == count) return false;
                seen[to - first] = 1;
                queue[tail++] = to;
            }
        }
    }
    if (!reached) return false;
    *join = candidate;
    return true;
}
/* Source spelling of the constant while test: pre-3.12 chooses the first
 * TRUE or nonzero integer in the pool; 3.12/3.13 keep True (current
 * behavior) and only select an integer literal when the pool has no TRUE. */
static int loop_test_literal(py_source *s, py_code *c, size_t index, uint32_t pc, py_expr **out)
{
    py_expr *a = py_new_expr(s, PE_NAME);
    if (!a) return 0;
    a->text = "True";
    a->flags = 1;
    xxbyte_python_object chosen = 0, integer_object = 0;
    uint32_t integer_slot = UINT32_MAX;
    bool other_constant = false, has_true = false;
    for (uint32_t j = index == s->root ? 0 : 1; j < c->view.metadata.const_count; j++)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) return 0;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK)
            return 0;
        if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE)
        {
            has_true = true;
            chosen = object;
            if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) break;
        }
        other_constant |= d.kind != XXBYTE_PYTHON_OBJECT_NONE;
        if (!chosen && (d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value)
        {
            chosen = object;
            integer_object = object;
            integer_slot = j;
        }
    }
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12))
    {
        if (chosen)
        {
            a->kind = PE_CONST;
            a->object = chosen;
        }
        else if (other_constant && !py_loop_literal_trimmed(s, c, pc, index != s->root && !c->class_body))
        {
            py_reason(c->result, c->norm.ops + pc, "constant-loop literal is not proven by the pool");
            return -1;
        }
    }
    else if (chosen && !has_true)
    {
        bool referenced = false;
        for (uint32_t j = 0; j < c->norm.count; j++)
        {
            if (!s->work) return 0;
            --s->work;
            const py_op *p = c->norm.ops + j;
            if ((p->id == XXBYTE_PYTHON_ID_LOAD_CONST || p->id == XXBYTE_PYTHON_ID_KW_NAMES)
                && p->arg == integer_slot) referenced = true;
        }
        if (integer_slot != UINT32_MAX && !referenced)
        {
            a->kind = PE_CONST;
            a->object = integer_object;
        }
    }
    *out = a;
    return 1;
}
static bool handler_tail_continue(py_source *s, const py_code *c, const py_loop *loop, uint32_t pc)
{
    if (!loop || loop->form != 1 || loop->header >= c->norm.count || pc >= c->norm.count
        || (c->norm.ops[pc].flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || c->norm.ops[pc].target != loop->header) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->first <= loop->header || r->first >= loop->normal_exit) continue;
        uint32_t pe = r->protected_end;
        uint32_t jump_at = PY_NO_INDEX;
        if (pe < c->norm.count && (c->norm.ops[pe].flags & (PY_JUMP | PY_COND)) == PY_JUMP)
            jump_at = pe;
        else if (pe > r->first && pe <= c->norm.count
            && (c->norm.ops[pe - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP)
            jump_at = pe - 1;
        if (jump_at != PY_NO_INDEX)
        {
            const py_op *normal = c->norm.ops + jump_at;
            /* The try must leave the loop directly (latch or break). A jump to
             * a continuation inside the loop body keeps an explicit `continue`. */
            if (normal->target != loop->header && normal->target < loop->normal_exit
                && normal->target != loop->exit && normal->target >= r->first) continue;
        }
        else
        {
            /* A suite ending in a return or raise has no loop fallthrough. */
            bool stop = pe > r->first && pe <= c->norm.count && (c->norm.ops[pe - 1].flags & PY_STOP);
            if (!stop && pe < c->norm.count) stop = (c->norm.ops[pe].flags & PY_STOP) != 0;
            if (!stop) continue;
        }
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!s->work) return false;
            --s->work;
            if (h->tail != pc) continue;
            bool covered = true;
            for (uint32_t j = pc + 1; j < h->end && covered; j++)
            {
                if (!s->work) return false;
                --s->work;
                covered = c->exc_skip && c->exc_skip[j];
            }
            if (!covered) continue;
            /* The compiler attributes an implicit handler latch to the last
             * statement line of the handler (or to no line for cleanup
             * epilogues). A distinct line on the shared POP_EXCEPT/jump is an
             * explicit source `continue` that must stay in the output. */
            int tail_line = py_f1_same_line(s, c, pc, pc);
            if (tail_line < 0) return false;
            if (tail_line)
            {
                uint32_t stop = h->pop != PY_NO_INDEX && h->pop != PY_NO_INDEX - 1 && h->pop < pc ? h->pop : pc;
                uint32_t last_line = PY_NO_INDEX;
                for (uint32_t j = stop; j-- > h->first;)
                {
                    int has_line = py_f1_same_line(s, c, j, j);
                    if (has_line < 0) return false;
                    if (has_line) { last_line = j; break; }
                }
                if (last_line != PY_NO_INDEX)
                {
                    int same = py_f1_same_line(s, c, pc, last_line);
                    if (same < 0) return false;
                    if (!same) continue;
                }
            }
            return true;
        }
    }
    return false;
}
static bool handler_continue(py_source *s, const py_code *c, const py_loop *loop, uint32_t pc)
{
    if (!loop || loop->form != 3 || loop->latch >= c->norm.count
        || c->norm.ops[pc].target != loop->header) return false;
    /* A handler is absent from the normal-flow loop forest. Its proven
     * protected body supplies membership; the source marker and compiler
     * latch may use adjacent NOP headers for the same infinite loop. */
    uint32_t header = c->norm.ops[loop->latch].target;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->active && r->first >= loop->header && r->first <= loop->latch
            && natural_member(c, header, r->first))
            for (const exception_handler *h = r->handlers; h; h = h->following)
            {
                if (!s->work) return false;
                --s->work;
                if (h->tail == pc && pc < h->end) return true;
            }
    }
    return false;
}
static bool dominated(const py_code *c, uint32_t header, uint32_t pc)
{
    return c->dominators && header < c->norm.count && pc < c->norm.count
        && c->dominators[(size_t)c->block_at[pc] * c->block_count + c->block_at[header]];
}
bool py_exception_loop_latch(py_code *c, py_loop *loop, uint32_t pc)
{
    if (!loop || pc >= c->norm.count || !unconditional(c->norm.ops + pc) || c->norm.ops[pc].target != loop->header
        || (!natural_member(c, loop->header, pc) && loop->form != 2)) return false;
    c->owners[pc] = PY_NO_INDEX;
    c->edges[pc] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, PY_NO_INDEX};
    return true;
}
bool py_exception_loop_exit(const py_code *c, const py_loop *loop, uint32_t pc)
{
    return loop && pc < c->norm.count && unconditional(c->norm.ops + pc)
        && c->norm.ops[pc].target == loop->exit;
}
static bool postdominated(const py_code *c, uint32_t pc, uint32_t join)
{
    return c->postdominators && pc < c->norm.count && join < c->norm.count
        && c->postdominators[(size_t)c->block_at[pc] * c->block_count + c->block_at[join]];
}
static bool terminal_suite(py_source *s, const py_code *c)
{
    return c->seen_return || (c->last && (c->last->kind == PS_BREAK || c->last->kind == PS_CONTINUE))
        || (c->last && dead_tail(s, c->last, 0));
}
static void part_code(py_code *part, const py_code *c)
{
    *part = *c;
    part->first = part->last = NULL;
    part->seen_return = false;
    part->return_value = NULL;
}
static bool subrange(py_source *s, py_code *part, size_t index, uint32_t first, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth)
{
    return recover_range(s, part, index, first, end, stack, top, loop, depth + 1);
}
/* K95: a copied exit ending a chained-comparison range is claimed by the
 * comparison expression until its source continuation is recovered. Keep
 * the copied operations' ownership attached to the real continuation so
 * 3.14 line groups and borrowed-load flags match the printed statements. */
static bool chain_copy_record(py_source *s, py_code *c, uint32_t first, uint32_t copy, uint32_t length)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return true;
    if (!c->release314 || !length || first >= copy || length > copy - first
        || copy > c->norm.count || length > c->norm.count - copy) return false;
    if (c->release314->chain_copy_count >= 64) return false;
    py314_chain_copy *rec = (py314_chain_copy *)xdc_arena_alloc(&s->arena, sizeof(*rec));
    if (!rec) return false;
    rec->next = c->release314->chain_copies;
    rec->first = first;
    rec->copy = copy;
    rec->length = length;
    c->release314->chain_copies = rec;
    ++c->release314->chain_copy_count;
    return true;
}
/* 3.12/3.13 compile an assertion at the end of a loop body with its true
 * path as the backward jump and the failure block after it. Recover the
 * original assert statement instead of keeping the split continue/raise
 * spelling that would allocate a synthetic False constant in the scope. */
static int loop_assert_recover(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (!loop || c->exception_count || c->norm.generator || depth >= 64
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || pc >= end || end > c->norm.count || !test || ops[pc].id != OP(POP_JUMP_IF_FALSE)) return 0;
    uint32_t target = ops[pc].target;
    if (target != pc + 2 || target >= end || !unconditional(ops + pc + 1) || ops[pc + 1].target >= pc
        || ops[target].id != OP(LOAD_ASSERTION_ERROR)) return 0;
    uint32_t raise_at = target + 1;
    for (; raise_at < end; ++raise_at)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + raise_at;
        if (p->flags & (PY_JUMP | PY_SETUP | PY_GEN_SKIP)) return 0;
        if (p->id == OP(RAISE_VARARGS))
        {
            if (p->arg != 1) return 0;
            break;
        }
        if (p->flags & PY_STOP) return 0;
    }
    if (raise_at >= end) return 0;
    py_expr *message = NULL;
    uint32_t call_at = PY_NO_INDEX;
    if (raise_at > target + 1)
    {
        call_at = raise_at - 1;
        if (ops[call_at].id != OP(CALL) && ops[call_at].id != OP(CALL_FUNCTION)
            && ops[call_at].id != OP(CALL_KW)) return 0;
        py_code part;
        part_code(&part, c);
        py_expr **mstack = py_items(s, PY_MAX_STACK);
        size_t mtop = 0;
        if (!mstack || !py_recover_range(s, &part, index, target + 1, call_at, mstack, &mtop, loop, depth + 1)
            || part.first || mtop != 1) return -1;
        message = mstack[0];
    }
    py_stmt *st = py_add_stmt(s, c, PS_ASSERT, test, message);
    if (!st) return -1;
    c->owners[pc] = c->owners[pc + 1] = st->identity;
    for (uint32_t j = target; j <= raise_at; j++)
        if (j != call_at && j != raise_at) c->owners[j] = c->owners[j] ? c->owners[j] : st->identity;
    c->owners[target] = c->owners[raise_at] = st->identity;
    if (call_at != PY_NO_INDEX) c->owners[call_at] = st->identity;
    *after = raise_at;
    return 1;
}
static void chain_copy_apply(py_code *c)
{
    if (!c->release314) return;
    for (py314_chain_copy *rec = c->release314->chain_copies; rec; rec = rec->next)
        for (uint32_t j = 0; j < rec->length; j++)
            if (rec->first + j < c->norm.count && rec->copy + j < c->norm.count)
                c->owners[rec->first + j] = c->owners[rec->copy + j];
}
bool py_recover(py_source *s, size_t index, bool class_body, unsigned depth)
{
    py_code *c = s->codes + index;
    py_expr **stack;
    size_t top = 0;
    bool expanded_call = false;
    if (depth > 64 || c->state == 1)
    {
        py_reason(c->result, NULL, "definition recursion limit");
        return false;
    }
    if (c->state == 2)
        return c->class_body == class_body;
    if (c->result->reason[0])
        return false;
    if (!py_r9_graph(c)) return false;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
    {
        int type_scope = py314_type_scope_expression(s, c, index, depth);
        if (type_scope < 0) return false;
        if (type_scope > 0) return true;
    }
    if (!py_legacy_proof_prepare(s, c)) return false;
    c->class_body = class_body;
    c->state = 1;
    py_k79_begin(s, c);
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
    {
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (name && (!strcmp(name, "__annotate__") || !strcmp(name, "<annotate>"))
            && (strcmp(name, "__annotate__") || !py314_explicit_annotate(s, c)))
        {
            py_reason(c->result, NULL, "3.14 deferred annotations require __annotate__ scope recovery");
            return false;
        }
    }
    c->owners = (uint32_t *)xdc_arena_alloc(&s->arena, (c->norm.count ? c->norm.count : 1) * sizeof(uint32_t));
    if (!c->owners)
        goto resource;
    memset(c->owners, 0, c->norm.count * sizeof(uint32_t));
    for (size_t i = 0; i < c->norm.count; i++)
        if (c->norm.ops[i].flags & (PY_GEN_SKIP | PY_LEGACY_DEAD)) c->owners[i] = PY_NO_INDEX;
    c->edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, (c->norm.count ? c->norm.count : 1) * sizeof(*c->edges));
    if (!c->edges)
        goto resource;
    memset(c->edges, 0, c->norm.count * sizeof(*c->edges));
    c->layout_nops = (uint8_t *)xdc_arena_alloc(&s->arena, c->norm.count ? c->norm.count : 1);
    if (!c->layout_nops)
        goto resource;
    memset(c->layout_nops, 0, c->norm.count);
    if (!py_exception_prepare(s, c))
    {
        py_reason(c->result, NULL, "exception protocol allocation/shape limit");
        return false;
    }
    if (!py_input_proof(s, c)) return false;
    if (!py314_module_prepare(s, c, index, depth)) return false;
    if (!py314_fold_prepare(s, c)) return false;
    {
        bool expanded = false;
        unsigned empty_tuples = 0;
        for (size_t i = 0; i < c->norm.count; i++) expanded |= c->norm.ops[i].id == OP(CALL_FUNCTION_EX);
        /* Older compiler rows retain their established tuple-pool order.
         * The stricter expanded-call allocation history starts at 3.10. */
        expanded_call = expanded && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10);
        if (expanded)
            for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
            {
                xxbyte_python_object object;
                xxbyte_python_object_desc d;
                if (!s->work) goto resource;
                --s->work;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto resource;
                if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && !d.count && ++empty_tuples > 1)
                {
                    py_reason(c->result, NULL, "duplicate empty-tuple slots retain expanded-call compiler history");
                    return false;
                }
            }
    }
    int k98_pool = py_k98_pool314(s, c, index, class_body, expanded_call); /* K98: indexed 3.14 table order */
    if (k98_pool < 0) goto resource;
    if (!k98_pool) return false;
    if (k98_pool == 1) {}
    else if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
    {
        {
            uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)c->view.metadata.const_count + 1);
            if (!seen)
                goto resource;
            memset(seen, 0, (size_t)c->view.metadata.const_count + 1);
            if (index != s->root && !class_body)
                seen[0] = 1;
            if (c->release314->folded) seen[0] = 1;
            if (c->gen_dead_constant && c->view.metadata.const_count > 1) seen[1] = 1;
            for (size_t i = 0; i < c->norm.count; i++)
            {
                const py_op *op = c->norm.ops + i;
                if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && op->id == OP(LOAD_SMALL_INT))
                {
                    uint32_t slot = py314_small_index(s, c, op->arg);
                    if (c->result->reason[0]) return false;
                    if (slot != UINT32_MAX) seen[slot] = 1;
                    continue;
                }
                if (op->id != OP(LOAD_CONST) && op->id != OP(KW_NAMES)
                    && !((op->flags & PY314_FAST_PATH) && op->raw.id == OP(LOAD_CONST)))
                    continue;
                /* 3.14 allocates the implicit return None last and clones it
                 * into earlier exits; those copies prove no source order. */
                if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && i + 1 < c->norm.count && c->norm.ops[i + 1].raw.id == OP(RETURN_VALUE)
                    && py314_none_slot(s, c, op->arg))
                    continue;
                xxbyte_python_object loaded;
                xxbyte_python_object_desc d;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &loaded) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, loaded, &d) != XXBYTE_STATUS_OK)
                    goto resource;
                for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
                {
                    if (!s->work)
                        goto resource;
                    --s->work;
                    xxbyte_python_object value;
                    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &value) != XXBYTE_STATUS_OK)
                        goto resource;
                    if (constant_contains(s, loaded, value, 0)
                        || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && py314_contains_value(s, loaded, value, 0)))
                        seen[slot] = 1;
                    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && slot < op->arg && !seen[slot]
                        && (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || d.kind == XXBYTE_PYTHON_OBJECT_SLICE))
                        (void)py314_late_constant(s, c, op->arg);
                    if (slot < op->arg && !seen[slot] && (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || (expanded_call && d.count)) && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET
                        && d.kind != XXBYTE_PYTHON_OBJECT_CODE)
                    {
                        xxbyte_python_object_desc prior;
                        if (xxbyte_python_object_info(s->file, value, &prior) != XXBYTE_STATUS_OK)
                            goto resource;
                        if (py_tables_constant_loop_literal(s, c, slot))
                        {
                            seen[slot] = 1;
                            continue;
                        }
                        if (prior.kind != XXBYTE_PYTHON_OBJECT_CODE && prior.kind != XXBYTE_PYTHON_OBJECT_NONE)
                        {
                            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && py314_late_constant(s, c, op->arg)) continue;
                            if (py_history_constant(s, c, (uint32_t)i, slot)) continue;
                            /* The 3.14 generation-order model proves cold-block allocation. */
                            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !class_body && !c->type_scope && !c->type_class
                                && c->view.metadata.const_count <= 256) continue;
                            py_reason(c->result, op, "constant first-use order retains optimizer history");
                            return false;
                        }
                    }
                }
            }
        }
        for (uint32_t constant = 0; constant < c->view.metadata.const_count; constant++)
        {
            bool used = false;
            if (constant == 0 && index != s->root && !class_body)
                used = true;
            if (!constant && c->release314 && c->release314->folded) used = true;
            if (constant == 1 && c->gen_dead_constant) used = true;
            for (size_t i = 0; i < c->norm.count; i++)
            {
                const py_op *op = c->norm.ops + i;
                if (!s->work)
                    goto resource;
                --s->work;
                if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && op->id == OP(LOAD_SMALL_INT)
                    && py314_small_index(s, c, op->arg) == constant) used = true;
                if (op->id == OP(LOAD_CONST) || op->id == OP(KW_NAMES)
                    || ((op->flags & PY314_FAST_PATH) && op->raw.id == OP(LOAD_CONST)) || py_k91_suspension_none(c, op))
                {
                    xxbyte_python_object loaded, wanted;
                    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &loaded) != XXBYTE_STATUS_OK
                        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], constant, &wanted)
                            != XXBYTE_STATUS_OK)
                        goto resource;
                    if (constant_contains(s, loaded, wanted, 0)
                        || (!constant && !used && c->view.mode == XXBYTE_PYTHON_MODE(3, 14)
                            && py314_set_negation_zero(s, c, i, loaded))
                        || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && py314_contains_value(s, loaded, wanted, 0)))
                        used = true;
                }
            }
            if (!used)
            {
                if (py_tables_constant_loop_literal(s, c, constant))
                    continue;
                py_reason(c->result, NULL, "unused constant slot requires optimizer-history recovery");
                return false;
            }
        }
        for (uint32_t name = 0; name < c->view.metadata.name_count; name++)
        {
            bool used = false;
            for (size_t i = 0; i < c->norm.count; i++)
            {
                if (!s->work)
                    goto resource;
                --s->work;
                const py_op *op = c->norm.ops + i;
                if (op->raw.operand_count && op->raw.operands[0].type == XXBYTE_OPERAND_INDEX && op->raw.operands[0].kind == XXBYTE_INDEX_NAME
                    && op->arg == name)
                    used = true;
            }
            if (!used)
            {
                py_reason(c->result, NULL, "unused name slot requires optimizer-history recovery");
                return false;
            }
        }
        if (!py_k86_pool_elements(s, c)) return false; /* K86 */
    }
    else
    {
        bool pool_ok = py_shape_pool(s, c, index, class_body, expanded_call);
        if (!py_tables_preflight_done(s, c) || !pool_ok) return false;
    }
    if (!s->recovery_stacks[depth]) s->recovery_stacks[depth] = py_items(s, PY_MAX_STACK);
    stack = s->recovery_stacks[depth];
    if (!stack)
        goto resource;
    /* Dead stores can leave a local in metadata even when only its load is
     * present. Printing that load alone would turn it into a global. */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10))
    {
        if (!py_release_scope(s, c))
            return false;
    }
    else
    {
        const uint8_t *kinds;
        uint32_t parameters = (uint32_t)c->view.metadata.argcount + (uint32_t)c->view.metadata.kwonlyargcount
            + ((c->view.metadata.flags & 4) ? 1u : 0u) + ((c->view.metadata.flags & 8) ? 1u : 0u);
        kinds = c->kinds;
        if (!kinds)
            goto resource;
        for (uint32_t slot = parameters; slot < c->view.metadata.fast_count; slot++)
            if ((kinds[slot] & 32) && !(kinds[slot] & 128) && !c->type_scope)
            {
                bool bound = false;
                for (size_t i = 0; i < c->norm.count; i++)
                {
                    if (!s->work)
                        goto resource;
                    --s->work;
                    if (c->norm.ops[i].arg == slot
                        && (c->norm.ops[i].id == OP(STORE_FAST) || c->norm.ops[i].id == OP(DELETE_FAST)
                            || c->norm.ops[i].id == OP(STORE_DEREF) || c->norm.ops[i].id == OP(DELETE_DEREF)))
                        bound = true;
                }
                if (!bound)
                {
                    size_t nops = 0;
                    for (size_t i = 0; i < c->norm.count; i++)
                        nops += c->norm.ops[i].id == OP(NOP);
                    if (nops > 1)
                    {
                        py_reason(c->result, NULL, "metadata-only local has ambiguous dead-block position");
                        return false;
                    }
                    if (!c->dead_locals)
                        c->dead_locals = py_new_expr(s, PE_TUPLE);
                    py_expr *name = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, slot);
                    if (!c->dead_locals || !name || !extend(s, c->dead_locals, &name, 1))
                        goto resource;
                }
            }
    }
    if (!py_source_edge_proof(s, c)
        || !((py_pending_finally(c) || py_pending_manager(c)) ? py_pending_body(s, c) : recover_range(s, c, index, 0, (uint32_t)c->norm.count, stack, &top, NULL, depth))
        || !leading_true_if_apply(s, c) || !seed_empty_apply(s, c) || !seed_assert_else_apply(s, c)
        || !bool_fold_apply(s, c) || !false_seed_assert_apply(s, c))
        return false;
    if ((c->dead_names || c->dead_none_guard) && !dead_names_append(s, c))
    {
        py_reason(c->result, NULL, "unused name slot requires optimizer-history recovery");
        return false;
    }
    if (c->dead_constant_guard)
    {
        py_expr *value = py_constant(s, c->dead_constant);
        if (!c->last || !value || !stmt(s, c, PS_RETURN, value, NULL))
        {
            py_reason(c->result, NULL, "unused constant slot requires optimizer-history recovery");
            return false;
        }
    }
    chain_copy_apply(c);
    py_exception_returns(s, c);
    py_exc_factor_if_try_none(s, c);
    if (!py_open_span_guards(s, c)) return false; /* K47 */
    if (!py_legacy_proof_finish(s, c)) return false;
    if (c->result->reason[0]) return false;
    if (!py_def_layout_closed(s, c)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
        if ((c->norm.ops[pc].gen_gap || c->norm.ops[pc].cleanup_copy_gap
                || (c->norm.ops[pc].cleanup_gap && c->edges[pc].kind == PY_EDGE_CONTINUE
                    && c->norm.ops[pc].target < c->norm.count && c->norm.ops[c->norm.ops[pc].target].id == OP(FOR_ITER)))
            && c->edges[pc].kind != PY_EDGE_LATCH
            && !(c->edges[pc].kind == PY_EDGE_THREADED && py_async_else_header(c, pc) != PY_NO_INDEX)
            && !(c->edges[pc].kind == PY_EDGE_CLONED_EXIT && c->edges[pc].target < c->norm.count
                && c->edges[c->edges[pc].target].kind == PY_EDGE_LATCH)
            && !(c->edges[pc].kind == PY_EDGE_CONTINUE && c->norm.ops[pc].target < c->norm.count
                && c->norm.ops[c->norm.ops[pc].target].id == OP(FOR_ITER)))
        {
            py_reason(c->result, c->norm.ops + pc, c->norm.ops[pc].gen_gap
                ? "generator wrapper has unproven line-dependent loop-jump coverage"
                : "protected suite has unproven line-dependent loop-jump coverage");
            return false;
        }
    /* 3.12/3.13 assertions inside optimized loops may jump straight to the
     * loop latch. The recovered loop and assertion shapes are verified by
     * the surrounding proofs, so no blanket history rejection is needed. */
    /* Module terminal branches retain their else through recover_range.
     * Class bodies still require a separate implicit-return proof. */
    if (class_body)
        for (uint32_t pc = 0; pc + 1 < c->norm.count; pc++)
            if (c->norm.ops[pc].id == OP(RETURN_VALUE) && !c->exc_skip)
                for (uint32_t j = pc + 1; j < c->norm.count; j++)
                {
                    if (!s->work) goto resource;
                    --s->work;
                    if (c->norm.ops[j].id == OP(RETURN_VALUE) || c->owners[j] == PY_NO_INDEX) continue;
                    if (c->norm.ops[j].id == OP(LOAD_CONST))
                    {
                        xxbyte_python_object object;
                        xxbyte_python_object_desc d;
                        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[j].arg, &object) != XXBYTE_STATUS_OK
                            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto resource;
                        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) continue;
                    }
                    py_reason(c->result, c->norm.ops + pc, "module/class implicit return separates source branches that cannot be flattened");
                    return false;
                }
    {
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (name && c->view.mode < XXBYTE_PYTHON_MODE(3, 12))
            for (uint32_t pc = 0; pc < c->norm.count; pc++)
            {
                const py_op *p = c->norm.ops + pc;
                if ((p->id == OP(JUMP_IF_FALSE_OR_POP) && c->norm.ops[p->target].id == OP(JUMP_IF_TRUE_OR_POP))
                    || (p->id == OP(JUMP_IF_TRUE_OR_POP) && c->norm.ops[p->target].id == OP(JUMP_IF_FALSE_OR_POP)))
                {
                    py_reason(c->result, p, "mixed boolean threading retains line-dependent compiler history");
                    return false;
                }
            }
    }
    if (top)
    {
        py_reason(c->result, NULL, "unconsumed stack/protocol state");
        return false;
    }
    if (!py_k72_markers(s, c)) return false;
    if (c->gen_dead_final && c->first && c->first->kind == PS_IF && c->first->next == c->last
        && c->last->kind == PS_RETURN && is_none(s, c->last->a))
    {
        c->first->next = NULL;
        c->last = c->first;
    }
    /* Exact class prologue. The class name and qualname are checked against
     * their code metadata; no arbitrary stores are silently stripped. */
    if (class_body)
    {
        py_stmt *a = c->first, *b = a ? a->next : NULL;
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) && !c->legacy_qualname)
            c->legacy_qualname = py_legacy_site_qualname(s, c);
        const char *qual = c->view.mode < XXBYTE_PYTHON_MODE(3, 10) ? c->legacy_qualname : c->qualname;
        const char *value = b && b->b && b->b->kind == PE_CONST ? py_text(s, b->b->object, false) : NULL;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && qual && value && strcmp(qual, value)
            && py_legacy_class_qualname(s, c, value)) qual = c->qualname = value;
        if (!a || !b || a->kind != PS_ASSIGN || b->kind != PS_ASSIGN || a->a->kind != PE_NAME || b->a->kind != PE_NAME
            || strcmp(a->a->text, "__module__") || strcmp(b->a->text, "__qualname__") || a->b->kind != PE_NAME
            || strcmp(a->b->text, "__name__") || !qual || !value || strcmp(qual, value))
        {
            py_reason(c->result, NULL, "class plumbing does not match exact __module__/__qualname__ prologue");
            return false;
        }
        c->class_qual_constant = b->b->object;
        c->first = b->next;
        if (c->last == b)
            c->last = NULL;
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13))
        {
            py_stmt *line = c->first;
            xxbyte_python_object_desc d;
            if (!line || line->kind != PS_ASSIGN || line->a->kind != PE_NAME || strcmp(line->a->text, "__firstlineno__")
                || !((line->b->kind == PE_CONST && xxbyte_python_object_info(s->file, line->b->object, &d) == XXBYTE_STATUS_OK
                    && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value == c->view.metadata.first_line)
                    || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && line->b->kind == PE_SMALL_INT
                        && (int64_t)line->b->arg == c->view.metadata.first_line)))
                goto resource;
            c->class_line_constant = line->b->object;
            c->first = line->next;
            size_t line_uses = 0;
            for (size_t i = 0; i < c->norm.count; i++)
                if (c->norm.ops[i].id == OP(LOAD_CONST))
                {
                    xxbyte_python_object line_constant;
                    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[i].arg, &line_constant)
                        != XXBYTE_STATUS_OK)
                        goto resource;
                    xxbyte_python_object_desc literal;
                    if (xxbyte_python_object_info(s->file, line_constant, &literal) != XXBYTE_STATUS_OK)
                        goto resource;
                    line_uses += (literal.kind == XXBYTE_PYTHON_OBJECT_INT || literal.kind == XXBYTE_PYTHON_OBJECT_LONG)
                        && (literal.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && literal.int64_value == c->view.metadata.first_line;
                }
            /* Only the prologue owns this store. Other loads of the same
             * pooled integer remain ordinary expressions in the body. */
            c->shared_class_line = line->b->kind == PE_CONST && line_uses > 1;
            py_stmt **link = &c->first;
            while (*link)
            {
                py_stmt *current = *link;
                if (current->kind == PS_ASSIGN && current->a->kind == PE_NAME && !strcmp(current->a->text, "__static_attributes__"))
                {
                    if (current->next || current->b->kind != PE_CONST
                        || xxbyte_python_object_info(s->file, current->b->object, &d) != XXBYTE_STATUS_OK
                        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE)
                    {
                        py_reason(c->result, NULL, "class static-attribute plumbing shape is ambiguous");
                        return false;
                    }
                    *link = current->next;
                    c->static_attributes = current->b->object;
                    break;
                }
                link = &current->next;
            }
            c->last = NULL;
            for (py_stmt *current = c->first; current; current = current->next)
                c->last = current;
            if (!py314_class_annotations(s, c, index, depth)) return false;
        }
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14)) py314_match_shared_return(s, c);
    for (size_t i = 0; i < c->norm.count; i++)
        if (!c->owners[i])
        {
            py_reason(c->result, c->norm.ops + i, "reachable instruction has no source or machinery claim");
            return false;
        }
    if (!py_proof_class_bindings(s, c)) return false;
    if (!py_proof_cells(s, c)) return false;
    if (c->genexpr && !py_genexpr_recover(s, c))
    {
        py_reason(c->result, NULL, "generator expression clauses are not proven");
        return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
        if (!c->exception_claimed[i])
        {
            py_reason(c->result, c->norm.ops + c->exceptions[i].first, "exception entry has no exact protocol claim");
            return false;
        }
    if (!py_cleanup_finish(s, c)) return false;
    if (!py_legacy_finish(s, c)) return false;
    c->state = 2;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !c->type_scope && !c->type_class)
    {
        xxdecompiler_unit_code_result saved = *c->result;
        if (!py_scope_order(s, c) && !py314_return_tails(s, c)) (void)py_k91_tails(s, c);
        *c->result = saved;
    }
    if (!py_types_finish(s, c) || (!c->type_scope && !c->type_class && !py_history_order(s, c) && !py_k91_order(s, c)
        && !py_k95_order(s, c))) /* K95 */
    {
        c->state = 1;
        if ((c->table_gain || c->table_failure == 4) && s->work && s->arena.status == XXDECOMPILER_OK) py_tables_diagnostic(c);
        py_reason(c->result, NULL, !s->work || s->arena.status != XXDECOMPILER_OK
            ? "source table-order proof work/allocation limit" : c->dict_scope_pending
                ? "dictionary key-tuple allocation intersects an unproven protected continuation"
                : "source traversal would change name/local/constant table order");
        return false;
    }
    if (!py_shape_assert_history(s, c))
    {
        c->state = 1;
        py_reason(c->result, NULL, !s->work || s->arena.status != XXDECOMPILER_OK
            ? "source node/allocation/work limit" : "source exit history is not faithfully representable");
        return false;
    }
    if (!py_tables_finish(s, c)) { c->state = 1; return false; }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !py_k91_borrow_check(s, c, c->genexpr))
    {
        c->state = 1;
        return false;
    }
    if (!py_clone_spelling(s, c)) { c->state = 1; return false; } /* K42 */
    if (!py_k68_source_facts(s, c)) { c->state = 1; return false; }
    if (!py_table_tree_proof(s, c)) { c->state = 1; return false; }
    if (!py_k76_block_order(s, c)) { c->state = 1; return false; } /* K76: handler blocks in source emission order */
    if (!py_k76_pass_markers(s, c)) { c->state = 1; return false; } /* K76: a try-end line marker is not a source pass */
    if (!py_r8_tree_review(s, c)) { c->state = 1; return false; } /* R8: table entries, 3.11 handler exits */
    if (!py_k79_final(s, c)) { c->state = 1; return false; } /* K79: exits of loops around protected code */
    if (!py_k66_input(s, c)) { c->state = 1; return false; } /* K66: block-stack admission, after named guards */
    if (!py_r6_input(s, c)) { c->state = 1; return false; } /* R6: raw facts the wave-8 proofs relied on */
    if (!py_k78_input(s, c)) { c->state = 1; return false; }
    if (!py_r9_tree(s, c)) { c->state = 1; return false; }
    if (!py_f1_review(s, c)) { c->state = 1; return false; } /* F1: an entered latch is a printed continue */
    if (!py_k85_review(s, c)) { c->state = 1; return false; } /* K85: jumps aimed at a loop header or latch */
    return true;
resource:
    py_tables_preflight_done(s, c);
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}

static int mixed_value_and(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *first_value, size_t *top, py_loop *loop, unsigned depth, py_expr **result)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 11)
        || c->exception_count || c->norm.generator || loop || index != s->root || c->class_body
        || depth >= 60 || pc >= end || end > c->norm.count || *top != 0 || !first_value
        || ops[pc].id != OP(POP_JUMP_IF_TRUE)) return 0;
    uint32_t target = ops[pc].target;
    if (target <= pc + 2 || target >= end) return 0;
    /* `(a or x and y or z) and right`: the second or-clause is a two-term
     * POP_JUMP_IF_FALSE/POP_JUMP_IF_TRUE conjunction whose failure enters the
     * final JUMP_IF_FALSE_OR_POP clause. */
    uint32_t first_test = pc + 1;
    while (first_test < target && !(ops[first_test].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work; ++first_test;
    }
    if (first_test < target && first_test > pc + 1 && ops[first_test].id == OP(POP_JUMP_IF_FALSE))
    {
        uint32_t clause3 = ops[first_test].target;
        if (clause3 <= first_test + 1 || clause3 >= target) return 0;
        uint32_t second_test = first_test + 1;
        while (second_test < target && !(ops[second_test].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++second_test;
        }
        if (second_test >= target || second_test == first_test + 1
            || ops[second_test].id != OP(POP_JUMP_IF_TRUE)
            || ops[second_test].target != target || second_test + 1 != clause3) return 0;
        uint32_t third_test = clause3;
        while (third_test < target && !(ops[third_test].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++third_test;
        }
        if (third_test != target - 1 || ops[third_test].id != OP(JUMP_IF_FALSE_OR_POP)) return 0;
        uint32_t join = ops[third_test].target;
        if (join <= target || join >= c->norm.count) return 0;
        for (uint32_t j = target; j < join; j++)
        {
            if (!s->work) return -1;
            --s->work;
            if (ops[j].flags & (PY_JUMP | PY_COND | PY_STOP | PY_SETUP)) return 0;
        }
        uint32_t known_tests[4] = {pc, first_test, second_test, third_test};
        for (uint32_t j = 0; j < c->norm.count; j++)
        {
            if (!s->work) return -1;
            --s->work;
            const py_op *p = ops + j;
            if (!(p->flags & (PY_JUMP | PY_SETUP))) continue;
            bool known = false;
            for (unsigned i = 0; i < 4; i++) if (j == known_tests[i]) known = true;
            if (known) continue;
            if (p->target > pc && p->target <= join) return 0;
        }
        py_expr **values = py_items(s, PY_MAX_STACK), *terms[4];
        if (!values) return -1;
        uint32_t starts[3] = {pc + 1, first_test + 1, clause3};
        uint32_t stops[3] = {first_test, second_test, third_test};
        for (unsigned i = 0; i < 3; i++)
        {
            py_code part;
            part_code(&part, c);
            size_t value_top = 0;
            if (!py_recover_range(s, &part, index, starts[i], stops[i], values, &value_top, loop, depth + 1)
                || part.first || value_top != 1) return -1;
            terms[i] = values[0];
        }
        py_code right;
        part_code(&right, c);
        size_t right_top = 0;
        if (!py_recover_range(s, &right, index, target, join, values, &right_top, loop, depth + 1)
            || right.first || right_top != 1) return -1;
        py_expr *conjunction = binary(s, PE_BOOL, terms[0], terms[1]);
        if (!conjunction) return -1;
        conjunction->text = "and";
        conjunction->first_op = terms[0]->first_op;
        py_expr *left = binary(s, PE_BOOL, first_value, conjunction);
        if (!left) return -1;
        left->text = "or";
        left->first_op = first_value->first_op;
        py_expr *outer_left = binary(s, PE_BOOL, left, terms[2]);
        if (!outer_left) return -1;
        outer_left->text = "or";
        outer_left->first_op = first_value->first_op;
        py_expr *value = binary(s, PE_BOOL, outer_left, values[0]);
        if (!value) return -1;
        value->text = "and";
        value->first_op = first_value->first_op;
        for (unsigned i = 0; i < 4; i++) c->owners[known_tests[i]] = value->identity;
        *result = value;
        return (int)join;
    }
    uint32_t join = PY_NO_INDEX, firsts[64], tests[64];
    unsigned count = 0;
    uint32_t at = pc + 1;
    while (at < target)
    {
        if (count == 64) return 0;
        uint32_t stop = at;
        while (stop < target && !(ops[stop].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++stop;
        }
        if (stop == at || stop >= target) return 0;
        const py_op *q = ops + stop;
        if (q->id != OP(JUMP_IF_FALSE_OR_POP) || q->target <= target || q->target > end) return 0;
        if (join == PY_NO_INDEX) join = q->target;
        else if (join != q->target) return 0;
        firsts[count] = at; tests[count] = stop; ++count;
        at = stop + 1;
    }
    if (!count || at != target || tests[count - 1] != target - 1 || join <= target || join >= c->norm.count)
        return 0;
    for (uint32_t j = target; j < join; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].flags & (PY_JUMP | PY_COND | PY_STOP | PY_SETUP)) return 0;
    }
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & (PY_JUMP | PY_SETUP)) || j == pc) continue;
        bool known = false;
        for (unsigned i = 0; i < count; i++) if (j == tests[i]) known = true;
        if (known) continue;
        if (p->target > pc && p->target <= join) return 0;
    }
    py_expr **values = py_items(s, PY_MAX_STACK), *terms[64];
    if (!values) return -1;
    for (unsigned i = 0; i < count; i++)
    {
        py_code part;
        part_code(&part, c);
        size_t value_top = 0;
        if (!py_recover_range(s, &part, index, firsts[i], tests[i], values, &value_top, loop, depth + 1)
            || part.first || value_top != 1) return -1;
        terms[i] = values[0];
    }
    py_code right;
    part_code(&right, c);
    size_t right_top = 0;
    if (!py_recover_range(s, &right, index, target, join, values, &right_top, loop, depth + 1)
        || right.first || right_top != 1) return -1;
    py_expr *fallthrough = terms[0];
    for (unsigned i = 1; i < count; i++)
    {
        py_expr *e = binary(s, PE_BOOL, fallthrough, terms[i]);
        if (!e) return -1;
        e->text = "and";
        e->first_op = fallthrough->first_op;
        fallthrough = e;
    }
    py_expr *left = binary(s, PE_BOOL, first_value, fallthrough);
    if (!left) return -1;
    left->text = "or";
    left->first_op = first_value->first_op;
    py_expr *value = binary(s, PE_BOOL, left, values[0]);
    if (!value) return -1;
    value->text = "and";
    value->first_op = first_value->first_op;
    c->owners[pc] = value->identity;
    for (unsigned i = 0; i < count; i++) c->owners[tests[i]] = value->identity;
    *result = value;
    return (int)join;
}

/* In `if A or (B == C == D): suite` the first OR test jumps straight
 * to the suite, while the fallthrough contains a chained comparison whose
 * middle value is duplicated on the stack. Its first test jumps to a cleanup
 * POP_TOP and the second test jumps directly to the join. Short terminal
 * suites can be copied over both of the compiler's forward jumps. */
static int or_chained_compare(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *first, size_t *top, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || c->exception_count || c->norm.generator || c->class_body
        || depth >= 60 || pc >= end || end > c->norm.count || *top != 0 || !first
        || ops[pc].id != OP(POP_JUMP_IF_TRUE)) return 0;
    uint32_t body = ops[pc].target;
    if (body <= pc + 2 || body >= end) return 0;
    uint32_t t1 = pc + 1;
    while (t1 < end && !(ops[t1].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work; ++t1;
    }
    if (t1 >= end || t1 == pc + 1 || ops[t1].id != OP(POP_JUMP_IF_FALSE)) return 0;
    uint32_t cleanup = ops[t1].target;
    uint32_t t2 = t1 + 1;
    while (t2 < end && !(ops[t2].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work; ++t2;
    }
    if (t2 >= end || t2 == t1 + 1 || ops[t2].id != OP(POP_JUMP_IF_FALSE)) return 0;
    uint32_t join = ops[t2].target;
    if (t2 + 1 >= cleanup || cleanup >= body - 1 || body >= join || join > end) return 0;
    if (ops[cleanup].id != OP(POP_TOP)) return 0;
    bool copied = index != s->root && join < end
        && py_plain_chain_copy(c, t2 + 1, cleanup, body, join)
        && py_plain_chain_copy(c, cleanup + 1, body, join, end)
        && ops[join - 1].id == OP(RETURN_VALUE);
    if (!copied && (index != s->root || first->kind != PE_COMPARE || c->view.mode >= XXBYTE_PYTHON_MODE(3, 14)
        || (ops[t2 + 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP || ops[t2 + 1].target != body
        || (ops[cleanup + 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP || ops[cleanup + 1].target != join))
        return 0;
    for (uint32_t j = body; !copied && j < join; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].flags & (PY_JUMP | PY_COND | PY_STOP | PY_SETUP)) return 0;
    }
    py_expr **values = py_items(s, PY_MAX_STACK);
    if (!values) return -1;
    py_code part;
    part_code(&part, c);
    size_t value_top = 0;
    if (!py_recover_range(s, &part, index, pc + 1, t1, values, &value_top, loop, depth + 1)
        || part.first || value_top != 2 || !values[0] || !values[1]
        || values[1]->kind != PE_COMPARE || values[1]->b != values[0]) return -1;
    py_expr *middle = values[0], *first_compare = values[1];
    values[0] = middle;
    value_top = 1;
    part_code(&part, c);
    if (!py_recover_range(s, &part, index, t1 + 1, t2, values, &value_top, loop, depth + 1)
        || part.first || value_top != 1 || !values[0] || values[0]->kind != PE_COMPARE
        || values[0]->a != middle) return -1;
    py_expr *second_compare = values[0];
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN);
    if (!chain || !(chain->items = py_items(s, 2))) return -1;
    chain->items[0] = first_compare; chain->items[1] = second_compare;
    chain->count = 2; chain->first_op = first_compare->first_op;
    py_expr *cond = binary(s, PE_BOOL, first, chain);
    if (!cond) return -1;
    cond->text = "or";
    cond->first_op = first->first_op;
    py_code body_code;
    part_code(&body_code, c);
    py_expr **body_stack = py_items(s, PY_MAX_STACK);
    size_t body_top = 0;
    if (!body_stack || !py_recover_range(s, &body_code, index, body, join, body_stack, &body_top, loop, depth)
        || body_top || !body_code.first) return -1;
    if (!stmt(s, c, PS_IF, cond, NULL)) return -1;
    c->last->body = body_code.first;
    c->owners[t1] = cond->identity;
    for (uint32_t j = t2; j < body; ++j) c->owners[j] = cond->identity;
    return (int)join;
}

/* Guard proof for an infinite loop whose normal-flow skeleton lies inside
 * an exception-protected suite: the normal graph alone proves the arm
 * orientation; exception handlers are recovered separately by the protected
 * region protocol. */
static bool protected_skeleton_guard(py_source *s, const py_code *c, uint32_t pc,
    uint32_t target, uint32_t end, const py_loop *loop)
{
    if (!c->exception_count || c->exception_count > 256) return false;
    py_code plain = *c;
    plain.exception_count = 0;
    return py_skeleton_guard(s, &plain, pc, target, end, loop)
        || py_branches_loop_guard(s, &plain, pc, target, end, loop);
}

/* A retry whose try body returns has no normal-flow back edge. The
 * handler alone reaches the loop header, directly in 3.14 or through the
 * jump after the unwind island in 3.11-3.13. */
static int retry_loop(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_loop *outer, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || pc + 2 >= end || outer
        || ops[pc].raw.id != OP(NOP) || ops[pc + 1].raw.id != OP(NOP)) return 0;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return -1;
        --s->work;
        const exception_handler *h = r->handlers;
        if (r->active || r->first != pc + 2 || r->protected_end + 1 != r->dispatch || r->dispatch >= end
            || ops[r->protected_end].id != OP(RETURN_VALUE) || !h || h->following || h->tail >= h->end
            || h->end > end || h->pop >= h->tail || h->pop + 1 != h->tail || ops[h->pop].id != OP(POP_EXCEPT)) continue;
        bool direct = c->view.mode == XXBYTE_PYTHON_MODE(3, 14);
        uint32_t latch = direct ? h->tail : r->after, header = direct ? pc : pc + 1;
        if (r->after != end - (direct ? 0u : 1u) || latch >= end || ops[latch].id != OP(JUMP_BACKWARD)
            || ops[latch].target != header || (!direct && (ops[h->tail].id != OP(JUMP_FORWARD)
                || ops[h->tail].target != latch))) continue;
        py_loop loop = {pc, end, end, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 3, outer};
        py_code body;
        part_code(&body, c);
        uint32_t resume;
        if (py_exception_region(s, &body, index, pc + 1, r->after, &loop, depth + 1, &resume) != 1
            || resume != r->after || !body.first || body.first != body.last || body.first->kind != PS_TRY) return -1;
        py_expr *test = NULL;
        if (loop_test_literal(s, c, index, pc, &test) <= 0 || !stmt(s, c, PS_WHILE, test, NULL)) return -1;
        c->last->body = body.first;
        c->owners[pc] = c->owners[latch] = c->last->identity;
        c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, header, c->last->identity};
        *after = end;
        return 1;
    }
    return 0;
}
static bool recover_range(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_expr **stack, size_t *stack_depth, py_loop *loop, unsigned depth)
{
    size_t top = *stack_depth;
    py_expr *kw = NULL, *assert_test = NULL;
    uint32_t assert_target = PY_NO_INDEX;
    bool classcell = false, class_body = c->class_body;
    if (depth > 64 || first > end || end > c->norm.count)
        return false;
#define NEED(n)                                                                                                                            \
    do                                                                                                                                     \
    {                                                                                                                                      \
        if (top < (size_t)(n))                                                                                                             \
            goto shape;                                                                                                                    \
    } while (0)
#define PUSH(e)                                                                                                                            \
    do                                                                                                                                     \
    {                                                                                                                                      \
        py_expr *pushed = (e);                                                                                                             \
        if (!pushed || top >= PY_MAX_STACK)                                                                                                \
            goto resource;                                                                                                                 \
        stack[top++] = pushed;                                                                                                             \
    } while (0)
#define POP() stack[--top]
    for (size_t pc = first; pc < end; pc++)
    {
        size_t original_pc = pc;
        const py_op *p = c->norm.ops + pc;
        py_expr *a = NULL, *b = NULL, *e = NULL;
        uint32_t arg = p->arg;
        if (!s->work)
            goto resource;
        --s->work;
        if (p->flags & (PY_GEN_SKIP | PY_LEGACY_DEAD))
        {
            c->owners[pc] = PY_NO_INDEX;
            continue;
        }
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && c->exc_skip && c->exc_skip[pc]) continue;
        if (c->release314 && c->release314->module_annotations)
        {
            uint32_t next_pc = (uint32_t)pc;
            int handled = py314_module_step(s, c, &next_pc, end, top);
            if (handled < 0) goto shape;
            if (handled) { pc = next_pc; continue; }
        }
        if (pc == c->gen_dead_at && c->norm.generator)
        {
            if (top || c->seen_return) goto shape;
            a = py_new_expr(s, PE_NAME);
            e = py_new_expr(s, PE_YIELD);
            if (!a || !e) goto resource;
            if (c->view.metadata.free_count)
            {
                py_expr *references = py_new_expr(s, PE_TUPLE);
                if (!references) goto resource;
                references->items = py_items(s, c->view.metadata.free_count);
                if (!references->items) goto resource;
                for (uint32_t slot = 0; slot < c->view.metadata.fast_count; slot++)
                {
                    if (!s->work) goto resource;
                    --s->work;
                    if (c->kinds[slot] & 128)
                    {
                        if (references->count >= c->view.metadata.free_count) goto shape;
                        references->items[references->count] = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, slot);
                        if (!references->items[references->count++]) goto shape;
                    }
                }
                if (references->count != c->view.metadata.free_count) goto shape;
                e->a = references;
            }
            a->text = "False";
            a->flags = 1;
            if (!stmt(s, c, PS_IF, a, NULL)) goto resource;
            py_code *dead = py_part_code(s, c); /* Shared arena view keeps the recursive frame small. */
            if (!dead || !stmt(s, dead, PS_EXPR, e, NULL)) goto resource;
            c->last->body = dead->first;
            if (p->id == OP(NOP))
            {
                c->owners[pc] = c->last->identity;
                continue;
            }
        }
        if (!top && !kw && assert_target == PY_NO_INDEX && p->raw.id == OP(SETUP_LOOP) && py_k77_infinite_scope(c))
        {
            /* K77: a protected `while True:` owns the statements behind its SETUP_LOOP. No new local.
             * I12: one dispatch: K78's route first (constant loop whose first statement is a try,
             * with K77's POP_BLOCK fact), else K77's route with K78's raw header facts. */
            arg = 0;
            int legacy = py_k78_protected_loop(s, c, index, (uint32_t)pc, end, loop, depth, &arg);
            if (legacy < 0) return false;
            if (legacy) { pc = arg - 1; continue; }
            legacy = py_legacy_infinite_loop(s, c, index, (uint32_t)pc, end, loop, depth, &arg);
            if (legacy < 0 || (legacy && !py_k78_loop_facts(s, c, (uint32_t)pc, arg))) goto control;
            if (legacy) { pc = arg - 1; continue; }
            arg = p->arg;
        }
        if (!top && !kw && assert_target == PY_NO_INDEX && (c->exception_count || s->open_spans))
        {
            /* K47: whole statement runs inside protected code. No new local: the frame is recursive. */
            arg = py_open_span(s, c, index, (uint32_t)pc, end, stack, loop, depth);
            if (arg == PY_NO_INDEX) goto resource;
            if (arg) { pc = arg - 1; continue; }
            arg = p->arg;
        }
        if (c->cleanups)
        {
            uint32_t after;
            int recovered = py_cleanup_region(s, c, index, (uint32_t)pc, end, stack, &top, loop, depth + 1, &after);
            if (recovered < 0) return false;
            if (recovered > 0) { pc = after - 1; continue; }
        }
        if (!top && (c->tries || c->stars))
        {
            uint32_t after;
            int legacy = py_k78_protected_loop(s, c, index, (uint32_t)pc, end, loop, depth, &after);
            if (legacy < 0) return false;
            if (legacy > 0) { pc = after - 1; continue; }
            int recovered = retry_loop(s, c, index, (uint32_t)pc, end, loop, depth, &after);
            if (!recovered) recovered = py_star_region(s, c, index, (uint32_t)pc, end, loop, depth + 1, &after);
            if (!recovered) recovered = py_exception_region(s, c, index, (uint32_t)pc, end, loop, depth + 1, &after);
            if (recovered < 0) return false;
            if (recovered > 0)
            {
                pc = after - 1;
                continue;
            }
        }
        if (c->exc_skip && c->exc_skip[pc]) continue;
        if (c->seen_return && py_k89_dead_resume(c, (uint32_t)pc)) c->seen_return = false; /* K89 */
        if (c->seen_return)
        {
            if (c->owners[pc]) continue;
            py_reason(c->result, p, py_k87_dead_source(c, (uint32_t)pc) /* K87: dead source no statement placed */
                ? "unreachable compiler block requires scope/exit provenance"
                : "unreachable instructions require metadata/dead-code recovery");
            return false;
        }
        {
            uint32_t next = (uint32_t)pc;
            int handled = py_types_op(s, c, index, &next, stack, &top, depth);
            if (!handled && top == 1)
                handled = py_match_recover(s, c, index, &next, end, stack, &top, loop, depth);
            if (handled < 0) return false;
            if (handled > 0)
            {
                pc = next;
                continue;
            }
        }
        if (!top)
        {
            /* 3.10-3.13 compile a standalone `while True: pass` as a single
             * unconditional jump to itself. It has no body bytecode and no
             * enclosing loop context; keep the one-statement source loop. */
            if (index == s->root && !c->class_body && !loop && !c->genexpr && !c->norm.generator
                && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
                && (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->target == pc
                && (p->id == OP(JUMP_BACKWARD) || p->id == OP(JUMP_ABSOLUTE)))
            {
                py_expr *test = py_new_expr(s, PE_NAME);
                py_code body;
                if (!test) goto resource;
                test->text = "True";
                test->flags = 1;
                if (!stmt(s, c, PS_WHILE, test, NULL)) goto resource;
                part_code(&body, c);
                if (!py_add_stmt(s, &body, PS_PASS, NULL, NULL)) goto resource;
                c->last->body = body.first;
                c->last->flags |= PY_STMT_INLINE_PASS;
                c->owners[pc] = c->last->identity;
                c->edges[pc] = (py_edge_annotation){PY_EDGE_LATCH, (uint32_t)pc, c->last->identity};
                continue;
            }
            /* K40: `while 1:` / `while True:` of 3.6-3.9 first, then the loop-else proof. */
            uint32_t after;
            int legacy = py_legacy_infinite_loop(s, c, index, (uint32_t)pc, end, loop, depth, &after);
            if (!legacy && p->raw.id == OP(SETUP_LOOP))
                legacy = py_legacy_proof_loop(s, c, index, (uint32_t)pc, end, loop, depth, &after);
            if (legacy < 0) goto control;
            if (legacy) { pc = after - 1; continue; }
        }
        if (p->raw.id == OP(SETUP_LOOP) || p->raw.id == OP(POP_BLOCK)
            || (p->raw.id == OP(BREAK_LOOP) && p->id == OP(NOP)))
        {
            if (top || !(p->flags & PY_LEGACY_LOOP)) goto control;
            c->owners[pc] = PY_NO_INDEX;
            continue;
        }
        if (!top && p->id == OP(NOP) && !c->dead_locals && pc + 1 < end
            && (natural_member(c, (uint32_t)pc, (uint32_t)pc) || natural_member(c, (uint32_t)pc + 1, (uint32_t)pc + 1)
                || latchless_const_loop(c, (uint32_t)pc, end, NULL) || handler_loop_header(c, (uint32_t)pc, end))
            && (!loop || loop->header != pc))
        {
            uint32_t header = natural_member(c, (uint32_t)pc, (uint32_t)pc) ? (uint32_t)pc : (uint32_t)pc + 1;
            uint32_t body_first = (uint32_t)pc + 1, latch = PY_NO_INDEX;
            for (uint32_t j = body_first; j < end; j++)
            {
                if (!s->work)
                    goto resource;
                --s->work;
                if (unconditional(c->norm.ops + j) && (c->norm.ops[j].target == header || c->norm.ops[j].target == body_first)
                    && (natural_member(c, c->norm.ops[j].target, j) || handler_loop_header(c, (uint32_t)pc, end)))
                    latch = j;
            }
            /* Multiple compiler headers can share one latch, for example
             * the loop marker and an empty body. They are one source loop. */
            if (latch != PY_NO_INDEX && (!loop || loop->form != 3 || latch != loop->latch))
            {
                if (!py_r8_forever_header(s, c, (uint32_t)pc, body_first, latch)) goto control; /* R8 */
                uint32_t region_end = latch + 1;
                bool terminal_tail = false;
                for (uint32_t j = body_first; j < region_end; j++)
                    if ((c->norm.ops[j].flags & PY_COND) && c->norm.ops[j].target >= region_end)
                    {
                        if (c->norm.ops[j].target != region_end || region_end == end)
                            goto control;
                        terminal_tail = true;
                    }
                if (terminal_tail)
                {
                    uint32_t normal_limit = end;
                    while (normal_limit > region_end && c->exc_skip && c->exc_skip[normal_limit - 1]) --normal_limit;
                    for (uint32_t j = region_end; j < normal_limit; j++)
                        if ((c->norm.ops[j].flags & PY_JUMP) || ((c->norm.ops[j].flags & PY_STOP) && j + 1 != normal_limit))
                            goto control;
                    if (!(c->norm.ops[normal_limit - 1].flags & PY_STOP))
                        goto control;
                    region_end = normal_limit;
                }
                py_loop child = {(uint32_t)pc, region_end, region_end, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 3, loop};
                for (const py_try_region *r = c->tries; r; r = r->next)
                    if (r->first >= body_first && r->first < region_end)
                        for (const exception_handler *h = r->handlers; h; h = h->following)
                        {
                            if (!s->work) goto resource;
                            --s->work;
                            if (h->tail >= h->end || !unconditional(c->norm.ops + h->tail)) continue;
                            uint32_t exit = c->norm.ops[h->tail].target;
                            if (exit <= region_end || exit > end) continue;
                            if (child.exit != region_end && child.exit != exit) goto control;
                            child.exit = exit;
                        }
                for (uint32_t j = body_first; j < region_end; j++)
                    if (unconditional(c->norm.ops + j) && c->norm.ops[j].target != header
                        && c->norm.ops[j].target != child.header && c->norm.ops[j].target != body_first
                        && (c->norm.ops[j].target < header || c->norm.ops[j].target >= region_end))
                    {
                        if (child.exit != region_end && child.exit != c->norm.ops[j].target)
                            goto control;
                        if (!(loop && c->norm.ops[j].target == loop->header
                                /* I11b, 3.10/3.11 (they keep the latch of a for loop behind a break): an outer
                                 * "latch" inside this loop is an exit of it, not the latch. */
                                && ((region_end > loop->latch
                                        && (loop->latch < header || c->view.mode > XXBYTE_PYTHON_MODE(3, 11)))
                                    || (region_end < c->norm.count
                                        && unconditional(c->norm.ops + region_end)
                                        && c->norm.ops[region_end].target == loop->header)))
                            && !py_k76_loop_exit(s, c, header, c->norm.ops[j].target)) goto control; /* K76 */
                        child.exit = c->norm.ops[j].target;
                    }
                py_code body;
                part_code(&body, c);
                py_expr **inner_stack = py_items(s, PY_MAX_STACK);
                size_t inner_top = 0;
                if (!inner_stack || !subrange(s, &body, index, body_first, region_end, inner_stack, &inner_top, &child, depth)
                    || inner_top)
                    goto control;
                if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && latch < c->norm.count && !c->owners[latch]
                    && unconditional(c->norm.ops + latch)
                    && (c->norm.ops[latch].target == header || c->norm.ops[latch].target == body_first))
                {
                    uint32_t owner = c->last ? c->last->identity : PY_NO_INDEX;
                    c->owners[latch] = owner;
                    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, c->norm.ops[latch].target, owner};
                }
                if (!py_branches_loop_tail(s, c, &body, region_end, end)) goto control;
                if (!py_k76_forever_exit(s, c, body_first, region_end, end, child.exit, loop ? loop->exit : PY_NO_INDEX))
                    goto control; /* K76 */
                int literal = loop_test_literal(s, c, index, (uint32_t)pc, &a);
                if (literal < 0)
                    return false;
                if (!literal)
                    goto resource;
                if (!stmt(s, c, PS_WHILE, a, NULL))
                    goto resource;
                c->last->body = body.first;
                c->owners[original_pc] = c->last->identity;
                pc = region_end - 1;
                continue;
            }
            uint32_t latchless_exit = PY_NO_INDEX;
            if (latch == PY_NO_INDEX && latchless_const_loop(c, (uint32_t)pc, end, &latchless_exit))
            {
                py_loop child = {(uint32_t)pc, latchless_exit, end, PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 3, loop};
                py_code body;
                part_code(&body, c);
                py_expr **inner_stack = py_items(s, PY_MAX_STACK);
                size_t inner_top = 0;
                if (!inner_stack || !subrange(s, &body, index, (uint32_t)pc + 1, end, inner_stack, &inner_top, &child, depth)
                    || inner_top)
                    goto control;
                int literal = loop_test_literal(s, c, index, (uint32_t)pc, &a);
                if (literal < 0)
                    return false;
                if (!literal)
                    goto resource;
                if (!stmt(s, c, PS_WHILE, a, NULL))
                    goto resource;
                c->last->body = body.first;
                c->owners[original_pc] = c->last->identity;
                pc = end - 1;
                continue;
            }
        }
        if (p->id == OP(BUILD_LIST) && !p->arg && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)
            && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) && top && stack[top - 1]->kind == PE_ITERATOR
            && (stack[top - 1]->flags & 1))
        {
            uint32_t after;
            py_expr *comp = NULL;
            if (py_comprehension_inline_plain(s, c, index, (uint32_t)pc, stack[top - 1], top,
                &comp, &after, depth + 1))
            {
                stack[top - 1] = comp;
                pc = after - 1;
                continue;
            }
        }
        if (top == 1 && pc && p->id == OP(JUMP_FORWARD))
        {
            uint32_t condition_slot = UINT32_MAX;
            if (py_legacy_folded_true_stmt(s, c, (uint32_t)pc - 1, &condition_slot))
            {
                xxbyte_python_object condition_object, dead_object;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], condition_slot, &condition_object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], condition_slot + 2, &dead_object) != XXBYTE_STATUS_OK)
                    goto resource;
                py_expr *condition = py_constant(s, condition_object), *dead = py_constant(s, dead_object);
                py_expr *fold = py_new_expr(s, PE_CONDITIONAL);
                if (!condition || !dead || !fold) goto resource;
                fold->a = condition; fold->b = stack[top - 1]; fold->c = dead;
                fold->first_op = stack[top - 1]->first_op;
                stack[top - 1] = fold;
                c->owners[pc] = c->owners[pc + 1] = PY_NO_INDEX;
                pc = p->target - 1;
                continue;
            }
        }
        int release = (c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13))
            ? py_classdict_expr(s, c, p, stack, &top) : py_release_expr(s, c, p, stack, &top);
        if (release < 0) goto shape;
        if (release > 0) goto accounted;
        switch (p->id)
        {
        case OP(YIELD_VALUE):
        case OP(GET_YIELD_FROM_ITER):
        case OP(GET_AWAITABLE):
            if (!(p->flags & PY_GEN_EXPR)) goto unsupported;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 12)
                && (p->id == OP(YIELD_VALUE) ? p->arg != c->suspension_level
                    : pc + 3 >= c->norm.count || c->norm.ops[pc + 3].arg != c->suspension_level + 1))
            {
                py_reason(c->result, p, "suspension exception depth differs from recovered protected suites");
                return false;
            }
            NEED(1);
            a = POP();
            if (p->id == OP(GET_AWAITABLE) && a->kind == PE_COMPREHENSION && (a->flags & 2)) { PUSH(a); break; }
            PUSH(binary(s, p->id == OP(YIELD_VALUE) ? PE_YIELD : p->id == OP(GET_AWAITABLE) ? PE_AWAIT : PE_YIELD_FROM, a, NULL));
            break;
        case OP(LOAD_FAST_AND_CLEAR):
        {
            NEED(1);
            uint32_t after;
            bool discarded = false;
            if (!py_comprehension_inline(s, c, index, (uint32_t)pc, stack[top - 1], top, &e, &after, &discarded, depth + 1))
            {
                py_reason(c->result, p, "inlined comprehension save/restore protocol is not proven");
                return false;
            }
            if (discarded)
            {
                if (!py_add_stmt(s, c, PS_EXPR, e, NULL))
                    goto resource;
                --top;
            }
            else
                stack[top - 1] = e;
            pc = after - 1;
            break;
        }
        case OP(GET_AITER):
        case OP(GET_ITER):
            NEED(1);
            if (py_k83_aiter_unawaited(c, (uint32_t)pc)) /* K83 */
            {
                py_reason(c->result, p, "generator suspension/exception protocol shape is not proven");
                return false;
            }
            a = POP();
            PUSH(c->genexpr && a->kind == PE_ITERATOR ? a : binary(s, PE_ITERATOR, a, NULL));
            if (p->id == OP(GET_AITER)) stack[top - 1]->flags |= 1;
            break;
        case OP(FOR_ITER):
        {
            NEED(1);
            a = POP();
            if (a->kind != PE_ITERATOR || top || p->target <= pc + 1 || p->target > end
                || ((p->flags & PY_ASYNC_FOR) != 0) != ((a->flags & 1) != 0)
                || (!natural_member(c, (uint32_t)pc, (uint32_t)pc) && !py_shape_for_terminal(s, c, (uint32_t)pc)
                    && !py_protected_loop_for(s, c, (uint32_t)pc) && !py_k75_for_latch(s, c, (uint32_t)pc)
                    && !py_k77_for(s, c, (uint32_t)pc) && !py_k87_for_latch(s, c, (uint32_t)pc) /* K77, K87 */
                    && !py_k96_for_terminal(s, c, (uint32_t)pc)
                    && !handler_for_header(c, (uint32_t)pc, p->target)
                    && !exception_terminal_for(s, c, (uint32_t)pc)
                    && !py_shape_async_for_terminal(c, (uint32_t)pc))) /* K96 */
                goto control;
            uint32_t normal = p->target, after = normal;
            bool threaded_break = false;
            uint32_t legacy_exit = after;
            bool legacy_boundary = py_legacy_loop_boundary(s, c, (uint32_t)pc, normal, end, &legacy_exit);
            if (legacy_boundary) c->owners[after++] = PY_NO_INDEX;
            if ((p->flags & PY_ASYNC_FOR) && c->view.mode >= XXBYTE_PYTHON_MODE(3, 8)) c->owners[after++] = PY_NO_INDEX; /* K83: 3.6/3.7 have no END_ASYNC_FOR */
            if (after < c->norm.count && c->norm.ops[after].id == OP(END_FOR))
            {
                c->owners[after++] = PY_NO_INDEX;
                if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13))
                {
                    if (after >= c->norm.count || c->norm.ops[after].id != OP(POP_TOP))
                        goto control;
                    c->owners[after++] = PY_NO_INDEX;
                }
            }
            py_loop child = {(uint32_t)pc, after, after, normal - 1, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 1, loop};
            if (legacy_boundary) child.exit = legacy_exit;
            if (p->flags & PY_ASYNC_FOR)
                while (child.latch > pc && (c->norm.ops[child.latch].flags & PY_GEN_SKIP)) --child.latch;
            for (uint32_t i = (uint32_t)pc + 1; i < normal; i++)
            {
                if (!s->work)
                    goto resource;
                --s->work;
                if (!dominated(c, (uint32_t)pc, i) && !c->owners[i] && !(c->norm.ops[i].flags & PY_GEN_SKIP)
                    && !py_protected_loop_island(s, c, (uint32_t)pc, i)
                    && !py_k77_for_member(s, c, (uint32_t)pc, i) /* K77 */
                    && !py_k81_handler_exit(s, c, (uint32_t)pc, i) /* K81 */
                    && !exception_region_island(c, (uint32_t)pc, i))
                    goto control;
                if (unconditional(c->norm.ops + i) && c->norm.ops[i].target > normal)
                {
                    uint32_t exit = c->norm.ops[i].target;
                    bool region_break = c->region_exit != PY_NO_INDEX && exit == c->region_exit && exit > end;
                    if (exit < after || (exit > end && !region_break) || (child.exit != after && child.exit != exit))
                        goto control;
                    if (region_break) threaded_break = true;
                    child.exit = exit;
                }
            }
            py_code body, otherwise;
            part_code(&body, c);
            part_code(&otherwise, c);
            body.expression_base = c->expression_base + 1;
            py_expr **inner_stack = py_items(s, PY_MAX_STACK);
            e = py_new_expr(s, PE_UNPACK);
            if (!inner_stack || !e)
                goto resource;
            inner_stack[0] = e;
            size_t inner_top = 1;
            if (!subrange(s, &body, index, (uint32_t)pc + 1, normal, inner_stack, &inner_top, &child, depth)
                || inner_top || !e->a)
                goto control;
            if (body.last && body.last->kind == PS_IF && (body.last->flags & 1u))
            {
                body.last->flags &= ~1u;
                if (!stmt(s, &body, PS_PASS, NULL, NULL)) goto resource;
                body.last->flags = 1u;
                c->owners[child.latch] = body.last->identity;
                c->edges[child.latch].source_identity = body.last->identity;
            }
            inner_top = 0;
            uint32_t suite_end = child.clone_first != PY_NO_INDEX ? end : child.exit;
            /* An out-of-line async else joins the terminal at the break
             * instead of carrying a separate copy of the return. */
            bool shared = end >= 3 && py_async_else_header(c, end - 3) == pc;
            if (shared)
            {
                suite_end = end - 3;
                if (threaded_break || child.clone_first != c->norm.ops[suite_end].target
                    || child.clone_end != normal - 2) goto control;
            }
            /* A break threaded to the enclosing branch join bypasses
             * the rest of this arm. On 3.6-3.9 that suffix belongs to
             * the for-else suite, entered only on normal exhaustion. */
            bool legacy_threaded = threaded_break && c->view.mode >= XXBYTE_PYTHON_MODE(3, 6)
                && c->view.mode < XXBYTE_PYTHON_MODE(3, 10);
            if (threaded_break) suite_end = legacy_threaded ? end : after;
            if (suite_end > after && (!subrange(s, &otherwise, index, after, suite_end, inner_stack, &inner_top, loop, depth)
                    || inner_top))
                goto control;
            if (!stmt(s, c, PS_FOR, e, a->a))
                goto resource;
            c->last->body = body.first;
            c->last->orelse = otherwise.first;
            if (p->flags & PY_ASYNC_FOR) c->last->flags |= 1;
            if (c->genexpr && c->norm.generator)
            {
                uint32_t q = (uint32_t)pc + 1;
                while (q < normal && (c->norm.ops[q].flags & PY_GEN_SKIP)) ++q;
                bool target_nop = false;
                while (q < normal && c->norm.ops[q].id == OP(NOP))
                {
                    if (!s->work) goto resource;
                    --s->work;
                    c->owners[q] = c->last->identity;
                    target_nop = true;
                    ++q;
                }
                if (target_nop) c->last->flags |= 2;
            }
            /* A cloned terminal must be reattached after the loop. Without
             * a terminal else there is no proof that normal fallthrough
             * can reach that same exit. Never silently lose the clone. */
            if (child.clone_first != PY_NO_INDEX)
            {
                py_code exit_code;
                part_code(&exit_code, c);
                inner_top = 0;
                if (shared)
                {
                    if (!otherwise.first || otherwise.seen_return) goto control;
                    c->owners[suite_end] = c->last->identity;
                    c->edges[suite_end] = (py_edge_annotation){PY_EDGE_THREADED, child.clone_first, c->last->identity};
                }
                if ((!shared && !otherwise.seen_return) || !subrange(s, &exit_code, index, child.clone_first, child.clone_end,
                        inner_stack, &inner_top, loop, depth) || inner_top || !exit_code.seen_return || !exit_code.first)
                    goto control;
                c->last->next = exit_code.first;
                c->last = exit_code.last;
                c->seen_return = true;
                pc = shared ? suite_end : suite_end - 1;
            }
            else
            {
                uint32_t resume = threaded_break ? (legacy_threaded ? end : normal) : child.exit;
                pc = resume - 1;
            }
            break;
        }
        case OP(JUMP_FORWARD):
        case OP(JUMP_BACKWARD):
        case OP(JUMP_BACKWARD_NO_INTERRUPT):
        case OP(JUMP_ABSOLUTE):
            if (!loop || top)
                goto control;
            bool handler_tail = handler_tail_continue(s, c, loop, (uint32_t)pc);
            if ((p->target == loop->header || (loop->form == 3 && pc == loop->latch))
                && (natural_member(c, p->target, (uint32_t)pc) || loop->form == 2 || handler_continue(s, c, loop, (uint32_t)pc)
                    || (loop->form == 3 && (uint32_t)pc == loop->latch && handler_loop_header(c, loop->header, c->norm.count))
                    || py_protected_loop_handler(s, c, loop, (uint32_t)pc)
                    || handler_tail
                    || py_k96_handler_continue(s, c, loop, (uint32_t)pc) /* K96 */
                    || (loop->form == 1 && pc == loop->latch && py_k75_for_latch(s, c, loop->header))
                    || (loop->form == 1 && py_k77_for_member(s, c, loop->header, (uint32_t)pc) && py_k77_for(s, c, loop->header)))) /* K77 */
            {
                bool implicit = handler_tail || (pc == loop->latch
                    && (loop->form == 3 ? p->target != loop->header : depth == loop->body_depth));
                if (implicit && loop->form == 1 && !c->genexpr && !(c->last && c->last->kind == PS_IF && (c->last->flags & 1u)))
                {
                    /* F1: a for latch that another jump enters is an explicit continue. */
                    int entered = py_f1_entered_latch(s, c, (uint32_t)pc);
                    if (entered < 0) goto resource;
                    if (entered == 1) implicit = false;
                    else if (!entered && (entered = py_k86_latch311(s, c, (uint32_t)pc)) != 0) /* K86 */
                    {
                        if (entered < 0) goto resource;
                        implicit = false;
                    }
                }
                c->edges[pc].kind = implicit ? PY_EDGE_LATCH : PY_EDGE_CONTINUE;
                if (!implicit)
                {
                    /* A 3.13+ empty handler that jumps to the header with
                     * an interruptible edge has its own loop latch. An
                     * explicit continue after the try would instead be
                     * entered by JUMP_BACKWARD_NO_INTERRUPT. */
                    py_stmt *prior = c->last;
                    if (!stmt(s, c, PS_CONTINUE, NULL, NULL)) goto resource;
                    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && loop->form == 1 && pc == loop->latch
                        && prior && prior->kind == PS_TRY && !prior->orelse && prior->body)
                    {
                        const py_try_region *r = py_table_statement_try(s, c, prior);
                        const exception_handler *h = r ? r->handlers : NULL;
                        if (!s->work) goto resource;
                        if (h && !h->following && h->first == h->pop && r->protected_end == pc
                            && h->tail < c->norm.count && c->norm.ops[h->tail].raw.id == OP(JUMP_BACKWARD)
                            && c->norm.ops[h->tail].target == p->target && c->edges[h->tail].kind == PY_EDGE_LATCH)
                        {
                            py_stmt *last = prior->body;
                            while (last->next) { if (!s->work) goto resource; --s->work; last = last->next; }
                            last->next = c->last;
                            c->owners[pc] = c->last->identity;
                            c->edges[pc] = (py_edge_annotation){PY_EDGE_CONTINUE, p->target, c->last->identity};
                            prior->next = NULL;
                            c->last = prior;
                            continue;
                        }
                    }
                }
            }
            else if (p->target == loop->exit
                || (loop->form == 1 && loop->exit < c->norm.count
                    && (c->norm.ops[loop->exit].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
                    && c->norm.ops[loop->exit].target == p->target
                    && (py_shape_for_terminal(s, c, loop->header)
                        /* 3.12/3.13: a break from a nested for that is the
                         * last statement of its enclosing for pops the inner
                         * iterator and jumps directly to the enclosing
                         * header, skipping the inner END_FOR and latch. */
                        || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
                            && !c->exception_count && !c->norm.generator
                            && loop->parent && loop->parent->form == 1
                            && loop->parent->header == p->target
                            && pc > 0 && c->norm.ops[pc - 1].id == OP(POP_TOP)))))
            {
                /* I14: 3.8/3.9 compile every break to JUMP_ABSOLUTE and the
                 * peephole pass never respells an absolute jump relative, so a
                 * JUMP_FORWARD to the loop exit has no break spelling. */
                if ((c->view.mode == XXBYTE_PYTHON_MODE(3, 8) || c->view.mode == XXBYTE_PYTHON_MODE(3, 9))
                    && p->raw.id != OP(JUMP_ABSOLUTE))
                {
                    py_reason(c->result, p, "3.8/3.9 break is not spelled JUMP_ABSOLUTE");
                    return false;
                }
                /* F1 finish: a break leaves the loop. An exit that is itself
                 * an unconditional jump to a jump back to this loop's header
                 * (its latch or a continue) is no exit; the compiler never
                 * places one there. */
                if (loop->exit < c->norm.count
                    && (c->norm.ops[loop->exit].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
                    && c->norm.ops[loop->exit].target < c->norm.count && c->norm.ops[loop->exit].target != loop->exit
                    && (c->norm.ops[c->norm.ops[loop->exit].target].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
                    && c->norm.ops[c->norm.ops[loop->exit].target].target == loop->header)
                {
                    py_reason(c->result, p, "break target jumps back into its own loop");
                    return false;
                }
                c->edges[pc].kind = PY_EDGE_BREAK;
                if (!stmt(s, c, PS_BREAK, NULL, NULL))
                    goto resource;
                if (index == s->root && c->view.mode == XXBYTE_PYTHON_MODE(3, 13)
                    && p->target + 1 < c->norm.count
                    && c->norm.ops[p->target].raw.id == OP(RETURN_CONST)
                    && c->norm.ops[p->target + 1].raw.id == OP(RETURN_CONST))
                {
                    c->owners[p->target] = c->owners[p->target + 1] = c->last->identity;
                    c->edges[p->target] = c->edges[p->target + 1] =
                        (py_edge_annotation){PY_EDGE_BREAK, p->target, c->last->identity};
                }
            }
            else
                goto control;
            break;
        case OP(RESUME):
            if (p->raw_arg)
                goto shape;
            break;
        case OP(MAKE_CELL):
        case OP(COPY_FREE_VARS):
            break;
        case OP(STORE_ANNOTATION):
        {
            NEED(1);
            if (c->view.mode != XXBYTE_PYTHON_MODE(3, 6) || !c->annotations || top != 1
                || (c->view.metadata.flags & 1)) goto shape;
            a = POP();
            e = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, arg);
            if (!e) goto shape;
            if (c->last && c->last->kind == PS_ASSIGN && c->last->a->kind == PE_NAME
                && !strcmp(c->last->a->text, e->text))
            {
                c->last->kind = PS_ANNOTATE;
                c->last->c = c->last->b;
                c->last->b = a;
            }
            else if (!stmt(s, c, PS_ANNOTATE, e, a)) goto resource;
            break;
        }
        case OP(SETUP_ANNOTATIONS):
            if (c->annotations)
                goto shape;
            c->annotations = true;
            break;
        case OP(NOP):
            if (top == 1 && loop && loop->form == 1 && c->genexpr && c->norm.generator)
            {
                bool only_hidden = true;
                for (uint32_t j = loop->header + 1; j < pc; j++)
                {
                    if (!s->work) goto resource;
                    --s->work;
                    if (!(c->norm.ops[j].flags & PY_GEN_SKIP)) { only_hidden = false; break; }
                }
                uint32_t q = (uint32_t)pc + 1;
                while (q < end && (c->norm.ops[q].flags & PY_GEN_SKIP)) ++q;
                if (only_hidden && q < end && (c->norm.ops[q].id == OP(STORE_FAST) || c->norm.ops[q].id == OP(STORE_DEREF)
                    || c->norm.ops[q].id == OP(STORE_NAME) || c->norm.ops[q].id == OP(STORE_SUBSCR)
                    || c->norm.ops[q].id == OP(STORE_ATTR) || c->norm.ops[q].id == OP(STORE_SLICE)
                    || c->norm.ops[q].id == OP(UNPACK_SEQUENCE) || c->norm.ops[q].id == OP(UNPACK_EX))) break;
            }
            if (top && py_def_layout_nop(s, c, (uint32_t)pc, end))
                break;
            if (top)
            {
                py_reason(c->result, p, "NOP interleaves pending expression effects");
                return false;
            }
            if (!c->dead_locals && py_leading_true_if(s, c, (uint32_t)pc))
            {
                if (!stmt(s, c, PS_PASS, NULL, NULL))
                    goto resource;
                c->last->flags |= PY_STMT_FOLDED_LEADING_IF;
                break;
            }
            if (c->dead_locals)
            {
                a = py_new_expr(s, PE_NAME);
                if (!a)
                    goto resource;
                a->text = "False";
                a->flags = 1;
                if (!stmt(s, c, PS_IF, a, NULL))
                    goto resource;
                py_code *dead = py_part_code(s, c); /* Shared arena view keeps the recursive frame small. */
                if (!dead) goto resource;
                for (size_t i = 0; i < c->dead_locals->count; i++)
                {
                    a = py_new_expr(s, PE_NAME);
                    if (!a)
                        goto resource;
                    a->text = "None";
                    a->flags = 1;
                    if (!stmt(s, dead, PS_ASSIGN, c->dead_locals->items[i], a))
                        goto resource;
                }
                c->last->body = dead->first;
                break;
            }
            {
                py_stmt *prior = c->last;
                if (!stmt(s, c, PS_PASS, NULL, NULL))
                    goto resource;
                /* Behind a root try/finally the NOP marks the finally suite's
                 * pass; the following trailing pass is printed by the final
                 * shared-exit rule. */
                if (index == s->root && prior && prior->kind == PS_FINALLY) c->last->flags |= 4u;
            }
            break;
        case OP(PUSH_NULL):
            PUSH(py_new_expr(s, PE_NULL));
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13))
            {
                NEED(2);
                a = stack[top - 1];
                stack[top - 1] = stack[top - 2];
                stack[top - 2] = a;
            }
            break;
        case OP(LOAD_CONST):
        {
            xxbyte_python_object o;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], arg, &o) != XXBYTE_STATUS_OK)
                goto shape;
            /* A set display can produce a frozenset constant for membership,
             * iteration or a folded set update, never as a standalone value.
             * Printing a bare load as {a, b} would change its type and code. */
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 10))
            {
                xxbyte_python_object_desc d;
                if (xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK) goto shape;
                if (d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET && (pc + 1 >= c->norm.count
                    || (p[1].id != OP(CONTAINS_OP) && p[1].id != OP(GET_ITER) && p[1].id != OP(SET_UPDATE))))
                {
                    py_reason(c->result, p, "a standalone frozenset constant has no set display spelling");
                    return false;
                }
                if (!display_constants(s, o, &d, 0))
                {
                    py_reason(c->result, p, "a nested constant cannot be represented by a set display");
                    return false;
                }
                if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET && p[1].id != OP(SET_UPDATE))
                {
                    if (!d.count) goto shape;
                    e = py_new_expr(s, PE_SET);
                    if (!e || !display_items(s, e, o, d.count)) goto resource;
                    e->object = o;
                    PUSH(e);
                    break;
                }
            }
            PUSH(c->view.mode == XXBYTE_PYTHON_MODE(3, 14) ? py314_fold_load(s, c, (uint32_t)pc, o)
                : s->fold36 ? py_fold36_constant(s, index, (uint32_t)pc, o) : py_constant(s, o));
            break;
        }
        case OP(LOAD_NAME):
        case OP(LOAD_GLOBAL):
        case OP(LOAD_FAST):
        case OP(LOAD_FAST_CHECK):
        case OP(LOAD_DEREF):
        case OP(LOAD_CLOSURE):
            if (p->flags & PY_NULL)
                PUSH(py_new_expr(s, PE_NULL));
            PUSH(py_name(s, c,
                p->id == OP(LOAD_NAME) || p->id == OP(LOAD_GLOBAL) ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, arg));
            if (p->id == OP(LOAD_CLOSURE) || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13)
                    && p->id == OP(LOAD_FAST) && arg < c->view.metadata.fast_count && (c->kinds[arg] & (64 | 128))))
                stack[top - 1]->kind = PE_CLOSURE;
            
            break;
        case OP(LOAD_ATTR):
        {
            NEED(1);
            a = POP();
            e = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, arg);
            if (!e)
                goto shape;
            e->kind = PE_ATTR;
            e->a = a;
            e->creation_op = (uint32_t)pc;
            if (p->flags & PY_METHOD)
                PUSH(py_new_expr(s, PE_NULL));
            PUSH(e);
            
            break;
        }
        case OP(LOAD_SUPER_ATTR):
        {
            NEED(3);
            py_expr *self = POP(), *cls = POP(), *super = POP();
            if (super->kind != PE_NAME || strcmp(super->text, "super"))
                goto shape;
            e = py_new_expr(s, PE_CALL);
            if (!e)
                goto resource;
            e->a = super;
            if (p->raw_arg & 2)
            {
                e->count = 2;
                e->items = py_items(s, 2);
                if (!e->items)
                    goto resource;
                e->items[0] = cls;
                e->items[1] = self;
            }
            else
            {
                py_expr *parameter = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, 0);
                if (cls->kind != PE_NAME || strcmp(cls->text, "__class__") || !parameter || self->kind != PE_NAME
                    || strcmp(self->text, parameter->text))
                    goto shape;
                py_k94_super_owners(c, cls, self, e); /* K94 */
            }
            a = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, arg);
            if (!a)
                goto shape;
            a->kind = PE_ATTR;
            a->a = e;
            a->creation_op = (uint32_t)pc;
            if (p->raw_arg & 1)
                PUSH(py_new_expr(s, PE_NULL));
            PUSH(a);
            break;
        }
        case OP(BINARY_SUBSCR):
            NEED(2);
            b = POP();
            a = POP();
            PUSH(binary(s, PE_SUB, a, b));
            break;
        case OP(BUILD_SLICE):
            if (arg != 2 && arg != 3)
                goto shape;
            NEED(arg);
            e = py_new_expr(s, PE_SLICE);
            if (!e)
                goto resource;
            e->arg = arg;
            if (arg == 3)
            {
                e->c = POP();
            }
            e->b = POP();
            e->a = POP();
            if (is_none(s, e->a))
                e->a = NULL;
            if (is_none(s, e->b))
                e->b = NULL;
            PUSH(e);
            break;
        case OP(BINARY_SLICE):
            NEED(3);
            b = POP();
            a = POP();
            e = binary(s, PE_SLICE, is_none(s, a) ? NULL : a, is_none(s, b) ? NULL : b);
            if (!e)
                goto resource;
            a = POP();
            PUSH(binary(s, PE_SUB, a, e));
            break;
        case OP(UNARY_POSITIVE):
        case OP(UNARY_NEGATIVE):
        case OP(UNARY_NOT):
        case OP(UNARY_INVERT):
            NEED(1);
            a = POP();
            e = binary(s, PE_UNARY, a, NULL);
            if (!e)
                goto resource;
            e->text = p->id == OP(UNARY_POSITIVE) ? "+" : p->id == OP(UNARY_NEGATIVE) ? "-" : p->id == OP(UNARY_NOT) ? "not " : "~";
            PUSH(e);
            break;
        case OP(BINARY_OP):
        case OP(COMPARE_OP):
        case OP(IS_OP):
        case OP(CONTAINS_OP):
            NEED(2);
            b = POP();
            a = POP();
            e = binary(s, p->id == OP(BINARY_OP) ? PE_BINARY : PE_COMPARE, a, b);
            if (!e)
                goto resource;
            e->arg = arg;
            e->flags = p->flags;
            if (p->id == OP(BINARY_OP))
            {
                if (arg > 12)
                    goto shape;
            }
            else if (p->id == OP(IS_OP))
                e->text = arg ? "is not" : "is";
            else if (p->id == OP(CONTAINS_OP))
                e->text = arg ? "not in" : "in";
            else
            {
                static const char *const compare[] = { "<", "<=", "==", "!=", ">", ">=" };
                if (arg > 5)
                    goto shape;
                e->text = compare[arg];
            }
            PUSH(e);
            break;
        case OP(BUILD_TUPLE):
        case OP(BUILD_LIST):
        case OP(BUILD_SET):
        case OP(BUILD_MAP):
        case OP(BUILD_CONST_KEY_MAP):
        {
            size_t count = arg, need = arg;
            if (p->id == OP(BUILD_MAP))
                need = count *= 2;
            if (p->id == OP(BUILD_CONST_KEY_MAP))
                need = arg + 1;
            NEED(need);
            e = py_new_expr(s,
                p->id == OP(BUILD_TUPLE)      ? PE_TUPLE
                    : p->id == OP(BUILD_LIST) ? PE_LIST
                    : p->id == OP(BUILD_SET)  ? PE_SET
                                              : PE_DICT);
            if (!e)
                goto resource;
            if (p->id == OP(BUILD_CONST_KEY_MAP))
            {
                py_expr *keys = POP();
                if (keys->kind != PE_CONST)
                    goto shape;
                e->object = keys->object;
                e->items = py_items(s, (size_t)arg * 2);
                if (!e->items)
                    goto resource;
                e->count = (size_t)arg * 2;
                for (size_t i = 0; i < arg; i++)
                {
                    xxbyte_python_object key;
                    if (xxbyte_python_object_child(s->file, keys->object, (uint32_t)i, &key) != XXBYTE_STATUS_OK)
                        goto shape;
                    e->items[i * 2] = py_constant(s, key);
                    e->items[i * 2 + 1] = stack[top - arg + i];
                }
                top -= arg;
            }
            else
            {
                e->items = py_items(s, count);
                if (!e->items)
                    goto resource;
                e->count = count;
                if (count)
                    memcpy(e->items, stack + top - count, count * sizeof(*stack));
                top -= count;
            }
            PUSH(e);
            break;
        }
        case OP(STORE_MAP):
        {
            /* Until 3.5 the compiler evaluates the value before the key
             * and appends the pair to an already-created dictionary. */
            NEED(3);
            py_expr *key = POP(), *value = POP();
            e = stack[top - 1];
            py_expr *pair[2] = { key, value };
            if (e->kind != PE_DICT || !extend(s, e, pair, 2)) goto shape;
            break;
        }
        case OP(MAP_ADD):
        {
            NEED(2);
            b = POP();
            a = POP();
            NEED(arg);
            if (!arg)
                goto shape;
            e = stack[top - arg];
            if (e->kind != PE_DICT)
                goto shape;
            py_expr *pair[2] = { a, b };
            if (!extend(s, e, pair, 2))
                goto resource;
            break;
        }
        case OP(LIST_EXTEND):
        case OP(SET_UPDATE):
        case OP(DICT_UPDATE):
        case OP(DICT_MERGE):
        case OP(LIST_APPEND):
        case OP(SET_ADD):
        {
            NEED(1);
            a = POP();
            NEED(arg);
            e = stack[top - arg];
            bool dict = p->id == OP(DICT_UPDATE) || p->id == OP(DICT_MERGE);
            if (e->kind != (dict ? PE_DICT : p->id == OP(SET_UPDATE) || p->id == OP(SET_ADD) ? PE_SET : PE_LIST))
                goto shape;
            if (p->id == OP(LIST_APPEND) || p->id == OP(SET_ADD))
            {
                if (!extend(s, e, &a, 1))
                    goto resource;
            }
            else if (dict)
            {
                py_expr *pair[2] = { NULL, a };
                if (!extend(s, e, pair, 2))
                    goto resource;
                if (p->id == OP(DICT_MERGE))
                    e->flags |= 1;
            }
            else
            {
                xxbyte_python_object_desc d;
                /* A compiler-created constant tuple or non-empty set is a
                 * folded display. Duplicate set members can collapse a
                 * three-or-more element source display to one or two
                 * members; repeat a member to reach the compiler's folding
                 * threshold (three elements) without changing the set. */
                if (a->kind == PE_CONST && xxbyte_python_object_info(s->file, a->object, &d) == XXBYTE_STATUS_OK
                    && ((d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && d.count >= 3)
                        || (d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET && d.count >= 1)))
                {
                    if (e->object)
                        e->flags |= 0x400;
                    else
                        e->object = a->object;
                    if (!display_items(s, e, a->object, d.count)) goto resource;
                    if (d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET && e->count < 3)
                    {
                        xxbyte_python_object first;
                        if (xxbyte_python_object_child(s->file, a->object, 0, &first) != XXBYTE_STATUS_OK)
                            goto shape;
                        while (e->count < 3)
                        {
                            if (e->count >= PY_MAX_OPS) goto shape;
                            b = py_constant(s, first);
                            if (b) b->flags |= 0x800;
                            if (!b || !extend(s, e, &b, 1))
                                goto resource;
                        }
                    }
                }
                else
                {
                    b = binary(s, PE_STAR, a, NULL);
                    if (!b || !extend(s, e, &b, 1))
                        goto resource;
                }
            }
            break;
        }
        case OP(COPY):
            NEED(arg);
            if (!arg)
                goto shape;
            a = stack[top - arg];
            PUSH(a);
            break;
        case OP(SWAP):
            if (arg == 2 && top == 1 && loop && loop->form == 1 && (!loop->parent || py_legacy_test_parents(c, loop->parent))
                && c->expression_base == 1
                && (!c->exception_count || py_protected_loop_return(s, c, loop, (uint32_t)pc, end)
                    || py_k71_for_return(s, c, loop, (uint32_t)pc, end)
                    || py_k96_for_return(s, c, loop, (uint32_t)pc, end) /* K96 */
                    || py_k101_for_return(s, c, loop, (uint32_t)pc, end)) && pc + 2 < end /* K101 */
                && c->norm.ops[pc + 1].id == OP(POP_TOP) && c->norm.ops[pc + 2].id == OP(RETURN_VALUE)
                && pc < loop->normal_exit && dominated(c, loop->header, (uint32_t)pc))
            {
                c->owners[pc] = c->owners[pc + 1] = PY_NO_INDEX;
                ++pc;
                break;
            }
            if (arg == 2 && top == 1 && c->expression_base == 1 && py_k97_for_return(s, c, loop, (uint32_t)pc, end)) /* K97 */
            {
                c->owners[pc] = c->owners[pc + 1] = PY_NO_INDEX;
                ++pc;
                break;
            }
            /* K42: return inside nested loops pops every iterator. */
            if (arg == 2 && top == 1 && py_k42_return_claim(c, (uint32_t)pc, end, loop))
            {
                pc += 2 * (size_t)c->expression_base - 1;
                break;
            }
            NEED(arg);
            if (!arg)
                goto shape;
            if (top == 2 && arg == 2 && py_legacy_comp65_constant_pair(s, c, p, stack[0], stack[1]))
                goto shape;
            if (top == arg && (arg == 2 || arg == 3) && pc + 1 < end
                && py_shape_parallel_candidate(c, (uint32_t)pc + 1, end)
                && c->norm.ops[pc + 1].id != OP(STORE_ATTR) && c->norm.ops[pc + 1].id != OP(STORE_SUBSCR)
                && !(pc + 2 < end && c->norm.ops[pc + 1].id == OP(SWAP)
                    && c->norm.ops[pc + 2].id == OP(STORE_SUBSCR))
                && py_shape_parallel_start(s, c, stack, top) < 0) goto resource;
            a = stack[top - 1];
            stack[top - 1] = stack[top - arg];
            stack[top - arg] = a;
            break;
        case OP(DUP_TOP_TWO):
            NEED(2);
            a = stack[top - 2];
            b = stack[top - 1];
            PUSH(a);
            PUSH(b);
            break;
        case OP(ROT_THREE):
        case OP(ROT_FOUR):
        case OP(ROT_N):
            arg = p->id == OP(ROT_THREE) ? 3 : p->id == OP(ROT_FOUR) ? 4 : arg;
            NEED(arg);
            if (!arg)
                goto shape;
            if (arg == 3 && top == 3 && pc + 1 < end && c->norm.ops[pc + 1].id == OP(SWAP)
                && c->norm.ops[pc + 1].arg == 2 && pc + 2 < end && c->norm.ops[pc + 2].id != OP(STORE_SUBSCR)
                && py_shape_parallel_candidate(c, (uint32_t)pc + 2, end)
                && py_shape_parallel_start(s, c, stack, top) < 0) goto resource;
            a = stack[top - 1];
            memmove(stack + top - arg + 1, stack + top - arg, (arg - 1) * sizeof(*stack));
            stack[top - arg] = a;
            break;
        case OP(TO_BOOL):
            NEED(1);
            if (pc + 1 >= c->norm.count || (c->norm.ops[pc + 1].id != OP(UNARY_NOT)
                    && !(c->norm.ops[pc + 1].flags & PY_COND)))
                goto shape;
            break;
        case OP(KW_NAMES):
        {
            xxbyte_python_object o;
            if (kw || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], arg, &o) != XXBYTE_STATUS_OK)
                goto shape;
            kw = py_constant(s, o);
            if (!kw)
                goto resource;
            break;
        }
        case OP(CALL):
        case OP(CALL_KW):
        case OP(CALL_FUNCTION):
        case OP(CALL_FUNCTION_KW):
        case OP(CALL_METHOD):
        case OP(CALL_FUNCTION_EX):
        {
            py_op call = *p;
            if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) && p->raw.id == OP(CALL_FUNCTION) && arg > 255)
            {
                /* CALL_FUNCTION carries packed counts. Keyword names are
                 * stack constants interleaved with their values. */
                if (arg > 65535u) goto shape;
                size_t pairs = arg >> 8;
                NEED(1 + (arg & 255u) + 2 * pairs);
                py_expr *dict = py_new_expr(s, PE_DICT), *keywords = py_new_expr(s, PE_DSTAR);
                if (!dict || !keywords || !(dict->items = py_items(s, 2 * pairs))) goto resource;
                dict->flags |= 1;
                dict->count = 2 * pairs;
                top -= dict->count;
                memcpy(dict->items, stack + top, dict->count * sizeof(*stack));
                for (size_t i = 0; i < dict->count; i += 2)
                {
                    py_expr *key = dict->items[i];
                    const char *name = key->kind == PE_CONST ? py_text(s, key->object, true) : NULL;
                    if (!name) goto shape;
                    for (size_t j = 0; j < i; j += 2)
                    {
                        if (!s->work) goto resource;
                        --s->work;
                        const char *prior = py_text(s, dict->items[j]->object, true);
                        if (!prior || !strcmp(name, prior)) goto shape;
                    }
                }
                keywords->a = dict;
                PUSH(keywords);
                call.arg = (arg & 255u) + 1;
            }
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && p->id == OP(CALL_FUNCTION_EX))
            {
                NEED(4);
                call.raw_arg = 1;
                if (stack[top - 1]->kind == PE_NULL)
                {
                    --top;
                    call.raw_arg = 0;
                }
            }
            if (p->id == OP(CALL_KW) || p->id == OP(CALL_FUNCTION_KW))
            {
                NEED(1);
                if (kw || stack[top - 1]->kind != PE_CONST)
                    goto shape;
                kw = POP();
            }
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && p->id != OP(CALL_METHOD))
            {
                size_t argc = p->id == OP(CALL_FUNCTION_EX) ? 1 + (p->raw_arg & 1) : arg;
                NEED(argc + 1);
                if (top >= PY_MAX_STACK)
                    goto resource;
                size_t start = top - argc - 1;
                memmove(stack + start + 1, stack + start, (top - start) * sizeof(*stack));
                stack[start] = py_new_expr(s, PE_NULL);
                if (!stack[start])
                    goto resource;
                ++top;
            }
            if (p->id != OP(CALL_FUNCTION_EX))
                call.id = OP(CALL);
            e = py_fold_call(s, c, &call, stack, &top, &kw);
            if (!e)
                goto shape;
            e->creation_op = (uint32_t)pc;
            if (!py_shape_local_call(s, c, e)) goto resource;
            if (!py_types_call(s, c, &e, depth))
                goto shape;
            if (e->kind != PE_CALL)
            {
                PUSH(e);
                break;
            }
            if (e->a->kind == PE_FUNCTION && s->codes[e->a->code].genexpr)
            {
                e = py_gen_call(s, c, e);
                if (!e) goto shape;
                PUSH(e);
                break;
            }
            size_t argc = e->count;
            if (e->a->kind == PE_FUNCTION && py_comprehension_name(py_text(s,
                    s->codes[e->a->code].view.members[XXBYTE_PYTHON_CODE_NAME], false)))
            {
                if (argc != 1 || !(e = py_comprehension_child(s, e->a, e->items[0], depth + 1)))
                    goto child_failure;
            }
            else if (e->a->kind == PE_BUILD_CLASS)
            {
                if (argc < 2 || e->items[0]->kind != PE_FUNCTION || e->items[1]->kind != PE_CONST)
                    goto shape;
                py_expr *function = e->items[0];
                uint32_t code_slot = PY_NO_INDEX, name_slot = PY_NO_INDEX;
                for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
                {
                    xxbyte_python_object object;
                    if (!s->work)
                        goto resource;
                    --s->work;
                    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK)
                        goto shape;
                    if (object == s->codes[function->code].view.object) code_slot = slot;
                    if (object == e->items[1]->object) name_slot = slot;
                }
                if (name_slot < code_slot)
                {
                    bool prior = false;
                    for (uint32_t j = 0; j < function->creation_op && j < c->norm.count; j++)
                    {
                        if (!s->work)
                            goto resource;
                        --s->work;
                        if (c->norm.ops[j].id == OP(LOAD_CONST))
                        {
                            xxbyte_python_object object;
                            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[j].arg, &object)
                                != XXBYTE_STATUS_OK)
                                goto shape;
                            prior |= constant_contains(s, object, e->items[1]->object, 0);
                        }
                    }
                    if (!prior)
                    {
                        py_reason(c->result, p, "class name pool order predates the recovered creation site");
                        return false;
                    }
                }
                a = py_new_expr(s, PE_CLASS);
                if (!a)
                    goto resource;
                a->a = e;
                a->code = e->items[0]->code;
                const char *classname = py_text(s, e->items[1]->object, true),
                           *codename = py_text(s, s->codes[a->code].view.members[XXBYTE_PYTHON_CODE_NAME], true);
                if (!classname || !codename || strcmp(classname, codename))
                    goto child_failure;
                if (c->type_scope && s->codes[a->code].type_class)
                {
                    xxbyte_python_object_desc keys = {0};
                    if (e->object && xxbyte_python_object_info(s->file, e->object, &keys) != XXBYTE_STATUS_OK) goto shape;
                    if (keys.count >= argc || e->items[argc - keys.count - 1]->kind != PE_GENERIC_BASE)
                        goto shape;
                    size_t base = argc - keys.count - 1;
                    py_expr *generic_base = e->items[base];
                    a->type_params = generic_base->a;
                    memmove(e->items + base, e->items + base + 1, keys.count * sizeof(*e->items));
                    --e->count;
                    /* The generic base is printed as the class type parameter
                     * list; its compiler setup belongs to the class line. */
                    for (uint32_t j = 0; j < c->norm.count; j++)
                        if (c->owners[j] == generic_base->identity) c->owners[j] = a->identity;
                }
                (void)py_recover(s, a->code, true, depth + 1);
                e = a;
            }
            else if (argc == 1 && (e->items[0]->kind == PE_FUNCTION || e->items[0]->kind == PE_CLASS)
                && ((e->flags & 8) || c->view.mode <= XXBYTE_PYTHON_MODE(3, 10)))
            {
                a = e->items[0];
                if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10) && a->kind == PE_FUNCTION) /* F1: 3.10 too; a lambda is never decorated */
                {
                    const char *name = py_text(s, s->codes[a->code].view.members[XXBYTE_PYTHON_CODE_NAME], false);
                    if (!name) goto child_failure;
                    if (!strcmp(name, "<lambda>"))
                    {
                        PUSH(e);
                        break;
                    }
                }
                if (!extend(s, a, &e->a, 1))
                    goto resource;
                e = a;
            }
            PUSH(e);
            break;
        }
        case OP(PRECALL):
            /* Typed raw dataflow accounts for the 3.11 argument transfer.
             * The expression stack retains arguments until CALL folds it. */
            if (pc + 1 >= c->norm.count || c->norm.ops[pc + 1].id != OP(CALL) || c->norm.ops[pc + 1].arg != arg)
                goto shape;
            break;
        case OP(SET_FUNCTION_ATTRIBUTE):
        {
            NEED(2);
            e = POP();
            a = POP();
            if (e->kind != PE_FUNCTION)
                goto shape;
            if (arg == 1 && !e->a) e->a = a;
            else if (arg == 2 && !e->b) e->b = a;
            else if (arg == 4 && !e->c) e->c = a;
            else if (arg == 16 && c->view.mode == XXBYTE_PYTHON_MODE(3, 14)
                && py314_annotations(s, e, a, depth + 1)) { }
            else if (arg == 8 && a->kind == PE_TUPLE)
            {
                py_code *child = s->codes + e->code;
                size_t freeindex = 0;
                if (a->count != child->view.metadata.free_count)
                    goto shape;
                for (uint32_t slot = 0; slot < child->view.metadata.fast_count; slot++)
                    if (child->kinds[slot] & 128)
                    {
                        py_expr *name = py_name(s, child, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, slot);
                        if (!name || freeindex >= a->count || a->items[freeindex]->kind != PE_CLOSURE
                            || strcmp(name->text, a->items[freeindex]->text))
                            goto shape;
                        ++freeindex;
                    }
            }
            else goto shape;
            PUSH(e);
            break;
        }
        case OP(MAKE_FUNCTION):
        {
            xxbyte_python_object legacy_qualobject = 0;
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 3) && c->view.mode < XXBYTE_PYTHON_MODE(3, 10) && !py_release_qualname(s, c, stack, &top, &legacy_qualobject))
                goto shape;
            NEED(1);
            a = POP();
            const char *qualname = NULL;
            xxbyte_python_object qualobject = legacy_qualobject;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10))
            {
                qualname = a->kind == PE_CONST ? py_text(s, a->object, false) : NULL;
                qualobject = a->object;
                NEED(1);
                a = POP();
                if (!qualname)
                    goto shape;
            }
            if (a->kind != PE_CONST)
                goto shape;
            size_t ci = py_child_index(s, a->object);
            if (ci == SIZE_MAX)
                goto shape;
            if (++s->codes[ci].creation_count != 1 && !s->codes[ci].genexpr)
            {
                py_reason(c->result, p, "shared code constant has multiple creation sites");
                return false;
            }
            e = py_new_expr(s, PE_FUNCTION);
            if (!e)
                goto resource;
            e->code = ci;
            e->creation_op = a->first_op;
            e->object = qualobject;
            s->codes[ci].parent = index;
            if (qualname && !py_damaged_qualname(s, index, ci, qualname))
            {
                py_reason(c->result, p, "creation qualified name does not follow the lexical nesting");
                return false;
            }
            if (qualname && ((s->codes[ci].view.metadata.flags & 1u) || !s->codes[ci].qualname))
                s->codes[ci].qualname = qualname;
            if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6))
            {
                bool closure = p->raw.id == OP(MAKE_CLOSURE);
                if (closure != (s->codes[ci].view.metadata.free_count != 0)) goto shape;
                arg = closure ? 8u : 0u;
            }
            if (arg & 8)
            {
                NEED(1);
                b = POP();
                if (b->kind != PE_TUPLE)
                    goto shape;
                if (b->count != s->codes[ci].view.metadata.free_count)
                    goto shape;
                py_code *child = s->codes + ci;
                const uint8_t *kinds;
                kinds = child->kinds;
                if (!kinds)
                    goto shape;
                size_t freeindex = 0;
                for (uint32_t slot = 0; slot < child->view.metadata.fast_count; slot++)
                    if (kinds[slot] & 128)
                    {
                        py_expr *name = py_name(s, child, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, slot);
                        if (!name || freeindex >= b->count || b->items[freeindex]->kind != PE_CLOSURE
                            || strcmp(name->text, b->items[freeindex]->text))
                            goto shape;
                        ++freeindex;
                    }
            }
            if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6))
            {
                /* Raw defaults precede the code object. 3.4 reversed
                 * the placement of positional and keyword-only groups. */
                size_t pos = p->raw_arg & 255u, pairs = (p->raw_arg >> 8) & 255u, annotations = p->raw_arg >> 16;
                if (pos > (size_t)s->codes[ci].view.metadata.argcount || pairs > (size_t)s->codes[ci].view.metadata.kwonlyargcount)
                    goto shape;
                NEED(pos + 2 * pairs + annotations);
                if (annotations)
                {
                    py_expr *keys = POP();
                    xxbyte_python_object_desc d;
                    if (keys->kind != PE_CONST || xxbyte_python_object_info(s->file, keys->object, &d) != XXBYTE_STATUS_OK
                        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count != annotations - 1) goto shape;
                    if (!(e->c = py_new_expr(s, PE_DICT)) || !(e->c->items = py_items(s, d.count * 2))) goto resource;
                    e->c->count = d.count * 2;
                    top -= d.count;
                    for (uint32_t i = 0; i < d.count; ++i)
                    {
                        xxbyte_python_object key;
                        if (xxbyte_python_object_child(s->file, keys->object, i, &key) != XXBYTE_STATUS_OK
                            || !(e->c->items[i * 2] = py_constant(s, key))) goto shape;
                        e->c->items[i * 2 + 1] = stack[top + i];
                    }
                    if (!py_release_annotations(s, e)) goto shape;
                }
                top -= pos + 2 * pairs;
                bool kw_first = c->view.mode < XXBYTE_PYTHON_MODE(3, 4);
                if (pos)
                {
                    if (!(e->a = py_new_expr(s, PE_TUPLE)) || !(e->a->items = py_items(s, pos))) goto resource;
                    e->a->count = pos;
                    memcpy(e->a->items, stack + top + (kw_first ? pairs * 2 : 0), pos * sizeof(*stack));
                }
                if (pairs)
                {
                    if (!(e->b = py_new_expr(s, PE_DICT)) || !(e->b->items = py_items(s, pairs * 2))) goto resource;
                    e->b->count = pairs * 2;
                    memcpy(e->b->items, stack + top + (kw_first ? 0 : pos), pairs * 2 * sizeof(*stack));
                }
            }
            if (arg & 4)
            {
                NEED(1);
                e->c = POP();
                if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 9) && !py_release_annotations(s, e))
                {
                    py_reason(c->result, p, "legacy function annotations require an ordered dictionary of signature keys");
                    goto shape;
                }
            }
            if (arg & 2)
            {
                NEED(1);
                e->b = POP();
            }
            if (arg & 1)
            {
                NEED(1);
                e->a = POP();
            }
            if (arg & ~15u)
                goto shape;
            /* Class bodies are recovered after LOAD_BUILD_CLASS consumes the
             * function. Ordinary functions have CO_OPTIMIZED. */
            if ((s->codes[ci].view.metadata.flags & 1) && !s->codes[ci].type_scope
                && !py_comprehension_name(py_text(s, s->codes[ci].view.members[XXBYTE_PYTHON_CODE_NAME], false)))
                (void)py_recover(s, ci, false, depth + 1);
            PUSH(e);
            break;
        }
        case OP(LOAD_BUILD_CLASS):
            PUSH(py_new_expr(s, PE_BUILD_CLASS));
            break;
        case OP(STORE_NAME):
        case OP(STORE_FAST):
        case OP(STORE_GLOBAL):
        case OP(STORE_DEREF):
            if (top == 3)
            {
                int handled = py_shape_fast_parallel(s, c, (uint32_t)pc, end, stack);
                if (handled < 0) goto shape;
                if (handled) { top = 0; pc += 2; break; }
            }
            NEED(1);
            a = POP();
            e = py_name(s, c,
                p->id == OP(STORE_NAME) || p->id == OP(STORE_GLOBAL) ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, arg);
            if (top && stack[top - 1] == a && !(class_body && e && !strcmp(e->text, "__classcell__")) && pc + 1 < end
                && c->norm.ops[pc + 1].id != OP(STORE_NAME) && c->norm.ops[pc + 1].id != OP(STORE_FAST)
                && c->norm.ops[pc + 1].id != OP(STORE_GLOBAL) && c->norm.ops[pc + 1].id != OP(STORE_DEREF))
            {
                if (!e || e->kind != PE_NAME)
                    goto shape;
                b = binary(s, PE_WALRUS, e, a);
                if (!b)
                    goto resource;
                stack[top - 1] = b;
                break;
            }
            if (!c->parallel_assignment && top == 1 && stack[0] != a && a->kind != PE_UNPACK && a->kind != PE_IMPORT_FROM && pc + 1 < c->norm.count)
            {
                const py_op *next = c->norm.ops + pc + 1;
                if (next->id != OP(STORE_NAME) && next->id != OP(STORE_FAST) && next->id != OP(STORE_GLOBAL) && next->id != OP(STORE_DEREF))
                    goto shape;
                py_expr *target2 = py_name(s, c,
                    next->id == OP(STORE_NAME) || next->id == OP(STORE_GLOBAL) ? XXBYTE_PYTHON_CODE_NAMES
                                                                               : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES,
                    next->arg);
                py_expr *targets = py_new_expr(s, PE_TUPLE), *values = py_new_expr(s, PE_TUPLE);
                if (!e || !target2 || !targets || !values)
                    goto resource;
                targets->items = py_items(s, 2);
                values->items = py_items(s, 2);
                if (!targets->items || !values->items)
                    goto resource;
                targets->count = values->count = 2;
                bool swapped = pc && c->norm.ops[pc - 1].id == OP(SWAP) && c->norm.ops[pc - 1].arg == 2;
                /* R6/I10: 3.6-3.10 rotate a two-value assignment (ROT_TWO). */
                if (!swapped && c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 10))
                    goto shape;
                targets->items[swapped ? 0 : 1] = e;
                targets->items[swapped ? 1 : 0] = target2;
                values->items[swapped ? 0 : 1] = a;
                values->items[swapped ? 1 : 0] = stack[0];
                if (values->items[0]->effect >= values->items[1]->effect)
                    goto shape;
                if (!stmt(s, c, PS_ASSIGN, targets, values))
                    goto resource;
                c->owners[pc] = c->last->identity;
                c->owners[pc + 1] = c->last->identity;
                top = 0;
                ++pc;
                break;
            }
            if (class_body && e && !strcmp(e->text, "__classcell__"))
            {
                if (pc < 2 || pc + 1 >= c->norm.count
                    || (c->norm.ops[pc - 2].id != OP(LOAD_CLOSURE) && !(c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && c->norm.ops[pc - 2].id == OP(LOAD_FAST)))
                    || c->norm.ops[pc - 1].id != OP(COPY)
                    || c->norm.ops[pc - 1].arg != 1 || c->norm.ops[pc + 1].id != OP(RETURN_VALUE) || top != 1 || a != stack[0]
                    || a->kind != PE_CLOSURE || strcmp(a->text, "__class__"))
                    goto shape;
                classcell = true;
                break;
            }
            if (!e || !assign(s, c, e, a, stack, top))
                goto shape;
            break;
        case OP(STORE_ATTR):
            NEED(2);
            a = POP();
            b = POP();
            e = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, arg);
            if (!e)
                goto shape;
            e->kind = PE_ATTR;
            e->a = a;
            if (!assign(s, c, e, b, stack, top))
                goto shape;
            break;
        case OP(STORE_SUBSCR):
            NEED(3);
            b = POP();
            a = POP();
            e = binary(s, PE_SUB, a, b);
            a = POP();
            if (c->annotations && e && e->a->kind == PE_NAME && !strcmp(e->a->text, "__annotations__") && e->b->kind == PE_CONST)
            {
                const char *name = py_text(s, e->b->object, true);
                py_expr *target = py_new_expr(s, PE_NAME);
                if (!name || !target || top)
                    goto shape;
                target->text = name;
                if (c->last && c->last->kind == PS_ASSIGN && c->last->a->kind == PE_NAME && !strcmp(c->last->a->text, name))
                {
                    c->last->kind = PS_ANNOTATE;
                    c->last->c = c->last->b;
                    c->last->b = a;
                }
                else if (!stmt(s, c, PS_ANNOTATE, target, a))
                    goto resource;
                break;
            }
            if (!assign(s, c, e, a, stack, top))
                goto shape;
            break;
        case OP(STORE_SLICE):
        {
            NEED(4);
            b = POP();
            a = POP();
            e = binary(s, PE_SLICE, is_none(s, a) ? NULL : a, is_none(s, b) ? NULL : b);
            a = POP();
            e = binary(s, PE_SUB, a, e);
            a = POP();
            if (!assign(s, c, e, a, stack, top))
                goto shape;
            break;
        }
        case OP(UNPACK_SEQUENCE):
        case OP(UNPACK_EX):
        {
            NEED(1);
            a = POP();
            size_t count = p->id == OP(UNPACK_EX) ? (arg & 255) + (arg >> 8) + 1 : arg;
            if (count > 1024)
                goto shape;
            e = py_new_expr(s, PE_TUPLE);
            if (!e)
                goto resource;
            e->count = count;
            e->items = py_items(s, count);
            if (!e->items)
                goto resource;
            if (a->kind == PE_UNPACK)
                a->a = e;
            else
            {
                if (!assign(s, c, e, a, stack, top))
                    goto shape;
            }
            for (size_t i = 0; i < count; i++)
            {
                py_expr *leaf = py_new_expr(s, PE_UNPACK);
                if (!leaf)
                    goto resource;
                e->items[i] = leaf;
                if (p->id == OP(UNPACK_EX) && i == (arg & 255))
                {
                    b = binary(s, PE_STAR, leaf, NULL);
                    if (!b)
                        goto resource;
                    e->items[i] = b;
                }
            }
            for (size_t i = count; i > 0; i--)
            {
                b = e->items[i - 1];
                PUSH(b->kind == PE_STAR ? b->a : b);
            }
            break;
        }
        case OP(DELETE_NAME):
        case OP(DELETE_GLOBAL):
        case OP(DELETE_FAST):
        case OP(DELETE_DEREF):
            e = py_name(s, c,
                p->id == OP(DELETE_NAME) || p->id == OP(DELETE_GLOBAL) ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES,
                arg);
            if (top || !e || !stmt(s, c, PS_DELETE, e, NULL))
                goto shape;
            break;
        case OP(DELETE_ATTR):
            NEED(1);
            a = POP();
            e = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, arg);
            if (!e)
                goto shape;
            e->kind = PE_ATTR;
            e->a = a;
            if (top || !stmt(s, c, PS_DELETE, e, NULL))
                goto shape;
            break;
        case OP(DELETE_SUBSCR):
            NEED(2);
            b = POP();
            a = POP();
            e = binary(s, PE_SUB, a, b);
            if (top || !e || !stmt(s, c, PS_DELETE, e, NULL))
                goto shape;
            break;
        case OP(POP_TOP):
            if (top && py_k101_dead_store(s, c, (uint32_t)pc, stack, top)) { --top; break; } /* K101 */
            if (!top && loop && loop->form == 1)
            {
                /* Iterator-discard edge stub, proven by the surrounding for
                 * region. The raw flow already checked the actual slot. */
                c->owners[pc] = PY_NO_INDEX;
                /* If an inner break jumps here over its else: continue,
                 * this terminal discard/None is the enclosing break. Keep
                 * both jumps distinct on versions that emitted them. */
                bool outer_break = c->view.mode >= XXBYTE_PYTHON_MODE(3, 13)
                    && c->last && c->last->kind == PS_FOR && c->last->orelse
                    && c->last->orelse->kind == PS_CONTINUE && !c->last->orelse->next
                    && pc + 3 == end && pc && unconditional(c->norm.ops + pc - 1)
                    && c->norm.ops[pc - 1].target == loop->header;
                bool async_break = c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)
                    && (c->norm.ops[loop->header].flags & PY_ASYNC_FOR)
                    && pc && unconditional(c->norm.ops + pc - 1) && c->norm.ops[pc - 1].target == loop->header
                    && pc + 3 < end && (c->norm.ops[pc + 3].flags & PY_GEN_SKIP)
                    && c->norm.ops[pc + 3].raw.id == OP(CLEANUP_THROW);
                if ((index == s->root || outer_break || async_break) && !loop->parent && c->expression_base == 1 && !c->exception_count
                    && pc + 2 < end && c->norm.ops[pc + 1].id == OP(LOAD_CONST)
                    && c->norm.ops[pc + 2].id == OP(RETURN_VALUE))
                {
                    xxbyte_python_object value;
                    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS],
                            c->norm.ops[pc + 1].arg, &value) != XXBYTE_STATUS_OK) goto shape;
                    py_expr *literal = py_constant(s, value);
                    if (!literal) goto resource;
                    if (is_none(s, literal))
                    {
                        /* This terminal discard bypasses the for else and
                         * goes to the implicit module or function exit. */
                        loop->exit = (uint32_t)c->norm.count;
                        if (!stmt(s, c, PS_BREAK, NULL, NULL)) goto resource;
                        c->owners[pc + 1] = c->owners[pc + 2] = c->last->identity;
                        c->edges[pc] = (py_edge_annotation){PY_EDGE_BREAK, loop->exit, c->last->identity};
                        pc += 2;
                        break;
                    }
                }
                if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) && pc + 1 == end && end == loop->normal_exit)
                {
                    if (!stmt(s, c, PS_BREAK, NULL, NULL))
                        goto resource;
                    c->edges[pc] = (py_edge_annotation){PY_EDGE_BREAK, loop->normal_exit, c->last->identity};
                    break;
                }
                uint32_t finish = (uint32_t)pc + 1;
                while (finish < end && !(c->norm.ops[finish].flags & (PY_JUMP | PY_STOP)))
                {
                    if (!s->work)
                        goto resource;
                    --s->work;
                    ++finish;
                }
                if (finish < end && (c->norm.ops[finish].id == OP(RETURN_VALUE) || c->norm.ops[finish].id == OP(RAISE_VARARGS)))
                {
                    /* A nested return discards each live iterator. The second
                     * POP_TOP is not part of a cloned exit from the inner for.
                     * Leave the literal and RETURN_VALUE in the branch. */
                    if (index != s->root && !class_body && loop->parent && loop->parent->form == 1
                        && finish == pc + 3 && c->norm.ops[pc + 1].id == OP(POP_TOP)
                        && c->norm.ops[pc + 2].id == OP(LOAD_CONST) && c->norm.ops[finish].id == OP(RETURN_VALUE))
                        break;
                    /* 3.14 moved small literals out of the constant pool.
                     * An out-of-line handler after the loop is likewise no
                     * evidence for moving such a return past a for-else. */
                    if (index != s->root && !class_body && c->view.mode == XXBYTE_PYTHON_MODE(3, 14)
                        && finish == pc + 2 && c->norm.ops[pc + 1].id == OP(LOAD_SMALL_INT)
                        && c->norm.ops[finish].id == OP(RETURN_VALUE))
                    {
                        const py_try_region *r = c->tries;
                        for (; r; r = r->next)
                        {
                            if (!s->work) goto resource;
                            --s->work;
                            if (r->protected_end <= loop->header && r->dispatch >= loop->normal_exit)
                                break;
                        }
                        if (r) break;
                    }
                    if (c->exception_count && finish > pc + 2 && c->norm.ops[finish - 1].id == OP(LOAD_CONST)
                        && c->norm.ops[finish].id == OP(RETURN_VALUE))
                    {
                        bool restored = true;
                        for (uint32_t j = (uint32_t)pc + 1; j + 1 < finish; ++j)
                        {
                            if (!s->work) goto resource;
                            --s->work;
                            if (!c->exc_skip || !c->exc_skip[j]) restored = false;
                        }
                        /* A return immediately after proven handler restores
                         * remains inside the for body and protected suite. */
                        if (restored) break;
                    }
                    if (finish == pc + 2 && c->norm.ops[pc + 1].id == OP(LOAD_CONST)
                        && c->norm.ops[finish].id == OP(RETURN_VALUE))
                    {
                        uint32_t constant = c->norm.ops[pc + 1].arg, first_other = UINT32_MAX;
                        for (uint32_t j = loop->normal_exit; j < c->norm.count; j++)
                        {
                            if (!s->work)
                                goto resource;
                            --s->work;
                            if (c->norm.ops[j].id == OP(LOAD_CONST) && c->norm.ops[j].arg && c->norm.ops[j].arg < first_other)
                            {
                                bool before = false;
                                xxbyte_python_object wanted;
                                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[j].arg, &wanted)
                                    != XXBYTE_STATUS_OK)
                                    goto shape;
                                for (uint32_t k = 0; k < loop->header; k++)
                                {
                                    if (!s->work)
                                        goto resource;
                                    --s->work;
                                    if (c->norm.ops[k].id == OP(LOAD_CONST))
                                    {
                                        xxbyte_python_object prior;
                                        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[k].arg, &prior)
                                            != XXBYTE_STATUS_OK)
                                            goto shape;
                                        before |= constant_contains(s, prior, wanted, 0);
                                    }
                                }
                                /* An earlier try can store its handlers out
                                 * of line, after the loop's normal exit. Its
                                 * literals precede this for in source order. */
                                for (const py_try_region *r = c->tries; r && !before; r = r->next)
                                {
                                    if (!s->work) goto resource;
                                    --s->work;
                                    if (r->protected_end <= loop->header && r->dispatch <= j && j < r->after)
                                        before = true;
                                }
                                if (!before)
                                    first_other = c->norm.ops[j].arg;
                            }
                        }
                        /* A literal return can be emitted before iterator
                         * cleanup by the compiler without reordering effects.
                         * Constant-pool order distinguishes an in-body return
                         * from an exit cloned after an else suite. */
                        if (!constant || constant <= first_other)
                        {
                            const uint8_t *implicit_exit = py_clone_map(s, c);
                            if (!(implicit_exit && pc + 2 < c->norm.count
                                && implicit_exit[pc + 1] && implicit_exit[pc + 2]))
                                break;
                        }
                    }
                    if (!py_k86_cloned_exit(s, c, (uint32_t)pc, finish)) goto shape; /* K86 */
                    if (loop->clone_first != PY_NO_INDEX)
                    {
                        if (loop->clone_end - loop->clone_first != finish - pc)
                            goto control;
                        for (uint32_t j = 0; j < finish - pc; j++)
                            if (c->norm.ops[loop->clone_first + j].id != c->norm.ops[pc + 1 + j].id
                                || c->norm.ops[loop->clone_first + j].arg != c->norm.ops[pc + 1 + j].arg)
                                goto control;
                    }
                    else
                        loop->clone_first = (uint32_t)pc + 1, loop->clone_end = finish + 1;
                    if (!stmt(s, c, PS_BREAK, NULL, NULL))
                        goto resource;
                    for (uint32_t j = (uint32_t)pc + 1; j <= finish; j++)
                    {
                        c->owners[j] = c->last->identity;
                        c->edges[j] = (py_edge_annotation){PY_EDGE_CLONED_EXIT, loop->clone_first, c->last->identity};
                    }
                    pc = finish;
                }
                break;
            }
            NEED(1);
            a = POP();
            if (a->kind == PE_IMPORT)
                break;
            if (a->kind == PE_IMPORT_FROM)
            {
                py_expr *root = a;
                for (unsigned level = 0; root->kind == PE_IMPORT_FROM && level < 64; level++)
                    root = root->a;
                if (root->kind == PE_IMPORT && is_none(s, root->b))
                    break;
            }
            if (top || !stmt(s, c, PS_EXPR, a, NULL))
                goto shape;
            break;
        case OP(RETURN_VALUE):
            NEED(1);
            a = POP();
            if (a->kind == PE_CONST && py_legacy_folded_true_return(s, c, (uint32_t)pc))
            {
                xxbyte_python_object condition_object, dead_object;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 1, &condition_object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 3, &dead_object) != XXBYTE_STATUS_OK)
                    goto resource;
                py_expr *condition = py_constant(s, condition_object), *dead = py_constant(s, dead_object);
                py_expr *fold = py_new_expr(s, PE_CONDITIONAL);
                if (!condition || !dead || !fold) goto resource;
                fold->a = condition; fold->b = a; fold->c = dead;
                fold->first_op = a->first_op;
                a = fold;
                c->owners[pc + 1] = c->owners[pc + 2] = PY_NO_INDEX;
                pc += 2;
            }
            if (a->kind == PE_CONST && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)
                && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) && p->raw.id != OP(RETURN_CONST))
            {
                a = py_tables_folded_return(s, c, a);
                if (!a) goto resource;
            }
            if (top || kw)
                goto shape;
            c->return_value = a;
            c->seen_return = true;
            if (index == s->root || class_body)
            {
                if (!is_none(s, a) && !(class_body && classcell && a->kind == PE_CLOSURE && !strcmp(a->text, "__class__")))
                    goto shape;
                if (index == s->root && !top && !(c->last && c->last->kind == PS_PASS) && py_k87_root_shared_exit(s, c, (uint32_t)pc))
                {
                    if (!stmt(s, c, PS_PASS, NULL, NULL)) goto resource;
                    c->last->flags |= 4u; /* K87: a listed statement, printed once */
                }
            }
            else
            {
                const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
                if (!name)
                    goto shape;
                if (strcmp(name, "<lambda>") && !stmt(s, c, PS_RETURN, a, NULL))
                    goto resource;
            }
            break;
        case OP(RAISE_VARARGS):
            if (arg > 2)
                goto shape;
            NEED(arg);
            b = arg == 2 ? POP() : NULL;
            a = arg ? POP() : NULL;
            if (top)
                goto shape;
            if (assert_target != PY_NO_INDEX)
            {
                py_expr *message = NULL;
                if (arg != 1 || b)
                    goto shape;
                if (a->kind == PE_CALL && a->a->kind == PE_ASSERT_ERROR && a->count == 1)
                    message = a->items[0];
                else if (a->kind != PE_ASSERT_ERROR)
                    goto shape;
                if ((pc + 1 != assert_target && !py_k75_threaded_assert(s, c, (uint32_t)pc, assert_target))
                    || !stmt(s, c, PS_ASSERT, assert_test, message))
                    goto shape;
                assert_target = PY_NO_INDEX;
            }
            else
            {
                py_expr *test = NULL, *message = NULL;
                int assertion = py_assert_literal(s, c, p, a, b, &test, &message);
                if (assertion < 0 || !stmt(s, c, assertion ? PS_ASSERT : PS_RAISE,
                    assertion ? test : a, assertion ? message : b)) goto resource;
                c->seen_return = true;
                if (!assertion && c->dead_locals && pc + 1 == end)
                {
                    bool has_nop = false;
                    for (size_t j = 0; j < c->norm.count; ++j)
                        if (c->norm.ops[j].id == OP(NOP)) has_nop = true;
                    if (!has_nop)
                        for (size_t i = 0; i < c->dead_locals->count; ++i)
                        {
                            py_expr *value = py_new_expr(s, PE_NAME);
                            if (!value) goto resource;
                            value->text = "None";
                            value->flags = 1;
                            if (!stmt(s, c, PS_ASSIGN, c->dead_locals->items[i], value))
                                goto resource;
                        }
                }
            }
            break;
        case OP(LOAD_ASSERTION_ERROR):
            PUSH(py_new_expr(s, PE_ASSERT_ERROR));
            break;
        case OP(JUMP_IF_FALSE_OR_POP):
        case OP(JUMP_IF_TRUE_OR_POP):
        case OP(POP_JUMP_IF_FALSE):
        case OP(POP_JUMP_IF_NONE):
        case OP(POP_JUMP_IF_NOT_NONE):
        case OP(POP_JUMP_IF_TRUE):
        {
            NEED(1);
            if (assert_target == PY_NO_INDEX)
            {
                uint32_t after = 0;
                if (top >= 2 && !py314_value_preflight(s, c, (uint32_t)pc)) goto control;
                int plain = kw ? 0 : py314_mixed_value(s, c, index, (uint32_t)pc, end, stack, &top, loop, depth, &after);
                if (plain < 0) goto control;
                if (plain > 0) { pc = after - 1; break; }
                plain = kw ? 0 : py_values_tail(s, c, index, (uint32_t)pc, end, stack, &top, loop, depth, &after);
                if (!plain) plain = py_legacy_control_tail(s, c, index, (uint32_t)pc, end, stack, &top, loop, depth, &after);
                if (!plain) plain = py_plain_value_tail(s, c, index, (uint32_t)pc, end, stack, &top, loop, depth, &after);
                if (!plain)
                {
                    plain = py_k80_value_tail(s, c, index, (uint32_t)pc, end, stack, &top, loop, depth, &after);
                    if (plain > 0) { pc = after - 1; continue; }
                }
                /* K42: py_plain_chain, then the negated/asserted chain. */
                if (!plain) plain = py_k42_chain(s, c, index, (uint32_t)pc, end, stack, &top, loop, depth, &after);
                if (!plain && top == 1)
                    plain = py_plain_while(s, c, index, (uint32_t)pc, end, stack[0], loop, depth, &after);
                if (!plain && top == 1 && c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
                    plain = py314_top_while(s, c, index, (uint32_t)pc, end, stack[0], loop, depth, &after);
                if (!plain && top == 1 && c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
                    plain = py314_decision_while(s, c, index, (uint32_t)pc, end, stack[0], loop, depth, &after);
                if (!plain && top == 1 && c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
                    plain = py314_plain_while(s, c, index, (uint32_t)pc, end, stack[0], loop, depth, &after);
                if (!plain && top == 1 && c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
                    plain = py314_while_or(s, c, index, (uint32_t)pc, end, stack[0], loop, depth, &after);
                if (!plain && top == 1 && c->view.mode == XXBYTE_PYTHON_MODE(3, 14)) /* K101 */
                    plain = py_k101_tail_while(s, c, index, (uint32_t)pc, end, stack[0], loop, depth, &after);
                if (plain < 0) goto control;
                if (plain > 0) { top = 0; pc = after - 1; break; }
                if (top == 1)
                {
                    plain = py_plain_for_guard(s, c, index, (uint32_t)pc, end, stack[0], loop, depth);
                    if (!plain) plain = py314_for_positive(s, c, index, (uint32_t)pc, end, stack[0], loop, depth);
                    if (plain < 0) goto control;
                    if (plain > 0) { top = 0; pc = end - 1; break; }
                }
            }
            if (top == 1 && assert_target == PY_NO_INDEX && py_shape_empty_continue(c, (uint32_t)pc, loop))
            {
                e = binary(s, PE_UNARY, stack[top - 1], NULL);
                if (!e) goto resource;
                e->text = "not ";
                stack[top - 1] = e;
            }
            if (top == 1 && assert_target == PY_NO_INDEX)
            {
                uint32_t after_or_chain = 0;
                if (p->id == OP(POP_JUMP_IF_TRUE))
                {
                    int or_chain = py_k42_or_chain_if(s, c, index, (uint32_t)pc, end, stack[top - 1], loop, depth, &after_or_chain);
                    if (or_chain < 0) goto control;
                    if (or_chain > 0) { top = 0; pc = after_or_chain - 1; break; }
                }
                uint32_t after_assert = 0;
                int asserted = loop_assert_recover(s, c, index, (uint32_t)pc, end, stack[top - 1], loop, depth, &after_assert);
                if (asserted < 0) goto control;
                if (asserted > 0) { top = 0; pc = after_assert; break; }
                int lifted = py_branches_loop_if(s, c, index, (uint32_t)pc, end, stack[top - 1], loop, depth);
                if (lifted < 0) goto control;
                if (lifted > 0) { --top; pc = end - 1; break; }
                int positive = py_skeleton_positive(s, c, index, (uint32_t)pc, end, stack[top - 1], loop, depth);
                if (!positive) positive = py_k67_terminal_or(s, c, index, (uint32_t)pc, end, stack[top - 1], loop, depth);
                if (!positive) positive = py_k100_positive(s, c, index, (uint32_t)pc, end, stack[top - 1], loop, depth); /* K100 */
                if (positive < 0) goto control;
                if (positive > 0) { --top; pc = end - 1; break; }
            }
            bool truth = p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(JUMP_IF_TRUE_OR_POP);
            bool keep = p->id == OP(JUMP_IF_FALSE_OR_POP) || p->id == OP(JUMP_IF_TRUE_OR_POP);
            bool duplicate = !keep && top >= 2 && stack[top - 1] == stack[top - 2] && pc + 1 < end
                && c->norm.ops[pc + 1].id == OP(POP_TOP);
            if (!keep && !duplicate && assert_target == PY_NO_INDEX && top == 1)
            {
                /* K48: `assert a and b`: a decision ending at the assertion. */
                int chained = py_k48_assert_chain(s, c, index, (uint32_t)pc, end, stack[0], loop, depth, &assert_test, &assert_target);
                if (chained < 0) goto control;
                if (chained > 0) { --top; pc = (size_t)chained - 1; break; }
            }
            if (!keep && assert_target == PY_NO_INDEX && pc + 1 < end
                && c->norm.ops[pc + 1].id == OP(LOAD_ASSERTION_ERROR))
            {
            assert_test = py_shape_assert(s, p, POP());
            if (!assert_test) goto resource;
            if (top)
                goto control;
            assert_target = p->target;
            break;
            }
            /* K40: a legacy loop-tail test threaded to the header ends at the latch. */
            uint32_t threaded = assert_target == PY_NO_INDEX && !keep
                ? py_legacy_threaded_target(c, loop, (uint32_t)pc, end) : PY_NO_INDEX;
            if (threaded == PY_NO_INDEX && assert_target == PY_NO_INDEX && !keep) threaded = py_k77_threaded_target(s, c, loop, (uint32_t)pc, end); /* K77 */
            if (threaded == PY_NO_INDEX && assert_target == PY_NO_INDEX && !keep) threaded = py_k87_threaded_target(s, c, (uint32_t)pc, end); /* K87 */
            if (threaded == PY_NO_INDEX && assert_target == PY_NO_INDEX && !keep) threaded = py_k89_threaded_latch(s, c, loop, (uint32_t)pc, end); /* K89 */
            if (threaded == PY_NO_INDEX && assert_target == PY_NO_INDEX && !keep) threaded = py_k93_latch_target(s, c, loop, (uint32_t)pc, end); /* K93 */
            if (threaded == PY_NO_INDEX && assert_target == PY_NO_INDEX && !keep && top == 1 && p->target > end)
                threaded = py_k80_crossed_exit(s, c, (uint32_t)pc, end); /* K80 */
            if (threaded == PY_NO_INDEX && assert_target == PY_NO_INDEX && !keep && top == 1 && p->target == pc + 1
                && p->id == OP(POP_JUMP_IF_FALSE) && py_legacy_empty_if(c))
            {
                /* K40: `if test: pass` jumps to the next instruction either way. */
                a = POP();
                if (!py_legacy_guard_statement(s, c, a, PS_PASS)) goto resource;
                if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10)) c->last->flags |= PY_STMT_INLINE_PASS;
                break;
            }
            /* 3.12/3.13 elide the jump over an enclosing else suite when a
             * nested condition's failed test already jumps to the suite's
             * join. Inside that enclosing true arm the cross-join is the
             * current region exit: the arm ends at end, and execution skips
             * the out-of-line else to reach the join. */
            if (threaded == PY_NO_INDEX && assert_target == PY_NO_INDEX && !keep && !duplicate && top == 1
                && c->region_exit != PY_NO_INDEX && p->target == c->region_exit
                && p->target > end && p->target < c->norm.count
                && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
                && !c->exception_count && !c->norm.generator
                && (p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE))
                && (uint32_t)pc + 1 < end && end <= c->norm.count
                && !(c->norm.ops[end - 1].flags & PY_COND)
                && (unconditional(c->norm.ops + end - 1) || (c->norm.ops[end - 1].flags & PY_STOP)))
            {
                a = POP();
                if (truth)
                {
                    e = binary(s, PE_UNARY, a, NULL);
                    if (!e)
                        goto resource;
                    e->text = "not ";
                    a = e;
                }
                py_expr **cross_stack = py_items(s, PY_MAX_STACK);
                if (!cross_stack)
                    goto resource;
                py_code arm;
                part_code(&arm, c);
                size_t arm_top = 0;
                if (!subrange(s, &arm, index, (uint32_t)pc + 1, end, cross_stack, &arm_top, loop, depth)
                    || arm_top)
                    goto control;
                if (!stmt(s, c, PS_IF, a, NULL))
                    goto resource;
                c->last->body = arm.first;
                pc = (size_t)c->region_exit - 1;
                break;
            }
            bool keep_cross_exit = keep && assert_target == PY_NO_INDEX && p->target > end
                && c->region_exit != PY_NO_INDEX && p->target == c->region_exit && c->region_exit < c->norm.count;
            if (!keep_cross_exit && threaded == PY_NO_INDEX && (assert_target != PY_NO_INDEX || p->target <= pc + 1 || p->target > end))
            {
                if ((c->genexpr || (c->norm.generator && !c->exception_count && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11)))
                    && !keep && loop && p->target == loop->header)
                {
                    a = POP();
                    if (top) goto control;
                    if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
                    {
                        b = py_new_expr(s, PE_NAME);
                        if (!b) goto resource;
                        b->text = "None";
                        b->flags = 1;
                        a = binary(s, PE_COMPARE, a, b);
                        if (!a) goto resource;
                        a->text = p->id == OP(POP_JUMP_IF_NONE) ? "is" : "is not";
                    }
                    else if (!truth)
                    {
                        e = binary(s, PE_UNARY, a, NULL);
                        if (!e) goto resource;
                        e->text = "not ";
                        a = e;
                    }
                    /* K40: built by a helper so that this recursive frame holds
                     * one code-sized local less. */
                    if (!py_legacy_guard_statement(s, c, a, PS_CONTINUE)) goto resource;
                    break;
                }
                goto control;
            }
            a = POP();
            uint32_t target = threaded != PY_NO_INDEX ? threaded : p->target;
            uint32_t body_start = (uint32_t)pc + 1;
            if (!keep && !duplicate && assert_target == PY_NO_INDEX && threaded == PY_NO_INDEX)
            {
                int ored = or_chained_compare(s, c, index, (uint32_t)pc, end, a, &top, loop, depth);
                if (ored < 0) goto control;
                if (ored > 0) { pc = (size_t)ored - 1; break; }
                /* K84: a 3.6-3.9 and/or value whose left operands pop into the alternative. */
                int chained = py_k84_value_chain(s, c, index, (uint32_t)pc, end, a, stack, top, loop, depth, &e);
                if (chained < 0) { if (!s->work) goto resource; goto control; } /* I14: keep the work-limit reason */
                if (chained > 0) { PUSH(e); pc = (size_t)chained - 1; break; }
                int mixed = mixed_value_and(s, c, index, (uint32_t)pc, end, a, &top, loop, depth, &e);
                if (mixed < 0) goto control;
                if (mixed > 0) { PUSH(e); pc = (size_t)mixed - 1; break; }
            }
            int legacy_chain = py_legacy_chain_test(s, c, index, (uint32_t)pc, end,
                stack, &top, &a, &body_start, &target, loop, depth);
            if (legacy_chain == 2) truth = false;
            if (!legacy_chain && !top) legacy_chain = py_legacy_while_test(s, c, index, (uint32_t)pc, end,
                &a, &body_start, &target, loop, depth);
            if (legacy_chain < 0) goto control;
            if (legacy_chain == 3)
            {
                py_code empty = *c;
                empty.first = empty.last = NULL;
                if (!py_add_stmt(s, c, PS_IF, a, NULL) || !py_add_stmt(s, &empty, PS_PASS, NULL, NULL))
                    goto resource;
                c->last->body = empty.first;
                pc = target - 1;
                break;
            }
            if (!top && (c->exception_count || (c->norm.generator && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12))))
            {
                int composed = py_compose_latch_if(s, c, index, (uint32_t)pc, end, a, loop, depth);
                if (composed < 0) goto control;
                if (composed > 0) { pc = end - 1; break; }
            }
            py_expr **branch_stack = py_items(s, PY_MAX_STACK);
            if (!branch_stack)
                goto resource;
            if (duplicate)
            {
                --top;
                c->owners[pc + 1] = PY_NO_INDEX;
            }
            /* 3.12/3.13: a `while` loop at the end of an enclosing loop
             * compiles its false exit directly as a backward jump to the
             * enclosing loop header. The entry test is a positive forward
             * test to the body followed by that exit jump; the cloned tail
             * test has the opposite sense, its own exit jump to the same
             * header, and a backward latch to the body. */
            if (!top && truth && !keep && !duplicate && !legacy_chain
                && assert_target == PY_NO_INDEX && threaded == PY_NO_INDEX
                && p->id == OP(POP_JUMP_IF_TRUE) && a && a->first_op != PY_NO_INDEX
                && a->first_op <= pc && loop && loop->header < end
                && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
                && !c->exception_count && !c->norm.generator
                && target > pc + 1 && target < end
                && (uint32_t)pc + 1 < end && unconditional(c->norm.ops + pc + 1)
                && c->norm.ops[pc + 1].target == loop->header
                && c->norm.ops[pc + 1].target <= pc)
            {
                uint32_t body = target, exit_target = c->norm.ops[pc + 1].target;
                uint32_t condition_first = py_skeleton_condition_first(c, a);
                if (condition_first != PY_NO_INDEX && condition_first <= pc && condition_first >= first)
                {
                    size_t length = (size_t)pc - condition_first;
                    uint32_t tail_jump = PY_NO_INDEX;
                    for (uint32_t j = body + 1; j + 1 < end; j++)
                    {
                        if (!s->work) goto resource;
                        --s->work;
                        if (unconditional(c->norm.ops + j) && c->norm.ops[j].target == body
                            && unconditional(c->norm.ops + j + 1)
                            && c->norm.ops[j + 1].target == exit_target)
                        {
                            tail_jump = j;
                            break;
                        }
                    }
                    if (tail_jump != PY_NO_INDEX && tail_jump >= body + 1 + length)
                    {
                        uint32_t tail_test = tail_jump - 1;
                        const py_op *latch = c->norm.ops + tail_test;
                        uint32_t body_end = tail_test - (uint32_t)length;
                        bool same_condition = (latch->flags & PY_COND) && latch->id == OP(POP_JUMP_IF_FALSE)
                            && latch->target == tail_jump + 1 && body < body_end;
                        for (size_t j = 0; same_condition && j < length; j++)
                        {
                            if (!s->work) goto resource;
                            --s->work;
                            const py_op *x = c->norm.ops + condition_first + j;
                            const py_op *y = c->norm.ops + body_end + j;
                            if (x->id != y->id || x->arg != y->arg || x->flags != y->flags
                                || (condition_first != a->first_op
                                    && (x->raw_opcode != y->raw_opcode || x->raw_arg != y->raw_arg)))
                                same_condition = false;
                        }
                        if (same_condition)
                        {
                            py_loop child = {condition_first, exit_target, exit_target, PY_NO_INDEX,
                                PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, loop};
                            py_code inner_body;
                            part_code(&inner_body, c);
                            size_t inner_top = 0;
                            if (!subrange(s, &inner_body, index, body, body_end, branch_stack, &inner_top,
                                    &child, depth) || inner_top)
                                goto control;
                            if (!stmt(s, c, PS_WHILE, a, NULL))
                                goto resource;
                            py_stmt *loop_stmt = c->last;
                            loop_stmt->body = inner_body.first;
                            c->owners[pc + 1] = loop_stmt->identity;
                            for (uint32_t j = body_end; j <= tail_jump; j++)
                                c->owners[j] = loop_stmt->identity;
                            c->owners[tail_jump + 1] = loop_stmt->identity;
                            /* The two condition-false jumps leave the inner
                             * loop through the enclosing loop header; they
                             * are claimed continuation edges of that loop. */
                            c->edges[pc + 1] = (py_edge_annotation){PY_EDGE_CONTINUE, exit_target, loop_stmt->identity};
                            c->edges[tail_jump + 1] = (py_edge_annotation){PY_EDGE_CONTINUE, exit_target, loop_stmt->identity};
                            c->edges[tail_jump] = (py_edge_annotation){PY_EDGE_LATCH, body, loop_stmt->identity};
                            pc = tail_jump + 1;
                            break;
                        }
                    }
                }
            }
            if (!legacy_chain && (!truth || p->id == OP(POP_JUMP_IF_TRUE)) && !keep && !duplicate && !top && !loop
                && index != s->root && !c->class_body)
            {
                int lifted = py_tail_return(s, c, index, (uint32_t)pc, target, end, a, depth);
                if (lifted < 0) goto control;
                if (lifted > 0) { pc = end - 1; break; }
            }
            /* Chained comparisons carry the middle value below the first
             * comparison. Its identity is used again, then discarded on the
             * false edge. Print that operand only once. */
            if ((keep || duplicate) && !truth && a->kind == PE_COMPARE && top && stack[top - 1] == a->b
                && target + 1 < c->norm.count && c->norm.ops[target].id == OP(SWAP)
                && c->norm.ops[target].arg == 2 && c->norm.ops[target + 1].id == OP(POP_TOP))
            {
                e = py_new_expr(s, PE_COMPARE_CHAIN);
                if (!e || !extend(s, e, &a, 1))
                    goto resource;
                size_t base = top - 1, right_top = top;
                py_expr *middle = a->b;
                memcpy(branch_stack, stack, top * sizeof(*stack));
                uint32_t at = (uint32_t)pc + (duplicate ? 2 : 1), suffix = PY_NO_INDEX;
                while (at < target)
                {
                    uint32_t stop = at;
                    bool another = false;
                    for (; stop < target; stop++)
                    {
                        if (!s->work)
                            goto resource;
                        --s->work;
                        if (c->norm.ops[stop].flags & PY_COND)
                        {
                            if (c->norm.ops[stop].target != target)
                                goto control;
                            another = true;
                            break;
                        }
                    }
                    if (!another)
                    {
                        for (stop = at; stop < target; stop++)
                            if (c->norm.ops[stop].id == OP(COMPARE_OP) || c->norm.ops[stop].id == OP(IS_OP)
                                || c->norm.ops[stop].id == OP(CONTAINS_OP))
                                break;
                        if (stop == target)
                            goto control;
                        ++stop;
                    }
                    py_code rhs;
                    part_code(&rhs, c);
                    if (!subrange(s, &rhs, index, at, stop, branch_stack, &right_top, loop, depth)
                        || rhs.first || right_top <= base)
                        goto control;
                    b = branch_stack[right_top - 1];
                    if (b->kind != PE_COMPARE || b->a != middle || !extend(s, e, &b, 1))
                        goto control;
                    if (another)
                    {
                        bool dup = right_top >= base + 3 && branch_stack[right_top - 2] == b;
                        right_top -= dup ? 2 : 1;
                        if (right_top != base + 1 || branch_stack[base] != b->b)
                            goto control;
                        middle = b->b;
                        c->owners[stop] = e->identity;
                        at = stop + 1;
                        if (dup)
                        {
                            if (at >= target || c->norm.ops[at].id != OP(POP_TOP))
                                goto control;
                            c->owners[at++] = e->identity;
                        }
                    }
                    else
                    {
                        if (right_top != base + 1)
                            goto control;
                        suffix = stop;
                        break;
                    }
                }
                if (suffix == PY_NO_INDEX || suffix >= target)
                    goto control;
                c->owners[target] = c->owners[target + 1] = e->identity;
                top = base;
                if (unconditional(c->norm.ops + suffix) && c->norm.ops[suffix].target > target + 1
                    && c->norm.ops[suffix].target <= end)
                {
                    c->owners[suffix] = e->identity;
                    PUSH(e);
                    pc = c->norm.ops[suffix].target - 1;
                }
                else if (py_k95_chain_stub(s, c, suffix, target, end)) /* K95: the join's copied exit ends this range */
                {
                    for (uint32_t j = suffix; j < target; j++) c->owners[j] = e->identity;
                    if (!chain_copy_record(s, c, suffix, end, target - suffix)) goto resource;
                    PUSH(e);
                    pc = end - 1;
                }
                else
                {
                    uint32_t length = target - suffix, duplicate_start = target + 2;
                    if (length > c->norm.count - duplicate_start)
                        goto control;
                    for (uint32_t j = 0; j < length; j++)
                    {
                        const py_op *x = c->norm.ops + suffix + j, *y = c->norm.ops + duplicate_start + j;
                        if ((x->flags & PY_JUMP) || x->id != y->id || x->arg != y->arg || x->flags != y->flags)
                            goto control;
                        if (x->id != OP(STORE_FAST) && x->id != OP(LOAD_FAST) && x->id != OP(LOAD_FAST_CHECK)
                            && x->id != OP(LOAD_CONST) && x->id != OP(RETURN_VALUE)
                            && x->id != OP(POP_TOP) && x->id != OP(STORE_NAME))
                        {
                            py_reason(c->result, x, "chained-comparison continuation exceeds a proven exit stub");
                            return false;
                        }
                    }
                    py_code exit_code;
                    part_code(&exit_code, c);
                    branch_stack[base] = e;
                    right_top = base + 1;
                    if (!subrange(s, &exit_code, index, suffix, target, branch_stack, &right_top, loop, depth))
                        goto control;
                    if (exit_code.first)
                    {
                        if (c->last) c->last->next = exit_code.first;
                        else c->first = exit_code.first;
                        c->last = exit_code.last;
                    }
                    c->seen_return = exit_code.seen_return;
                    c->return_value = exit_code.return_value;
                    memcpy(stack, branch_stack, right_top * sizeof(*stack));
                    top = right_top;
                    for (uint32_t j = 0; j < length; j++)
                        c->owners[duplicate_start + j] = c->owners[suffix + j];
                    pc = duplicate_start + length - 1;
                }
                break;
            }
            if (keep || duplicate)
            {
                uint32_t right_end = keep && p->target > end && c->region_exit != PY_NO_INDEX
                    && p->target == c->region_exit ? end : target;
                py_code rhs;
                part_code(&rhs, c);
                size_t right_top = top;
                memcpy(branch_stack, stack, top * sizeof(*stack));
                if (!subrange(s, &rhs, index, (uint32_t)pc + (duplicate ? 2 : 1), right_end,
                        branch_stack, &right_top, loop, depth) || rhs.first || right_top != top + 1)
                    goto control;
                e = binary(s, PE_BOOL, a, branch_stack[top]);
                if (!e)
                    goto resource;
                e->text = truth ? "or" : "and";
                PUSH(e);
                pc = right_end - 1;
                break;
            }
            bool lifted_condition = legacy_chain > 0;
            {
                int lifted = kw || lifted_condition ? 0 : py_values_condition(s, c, index, (uint32_t)pc, end,
                    &body_start, &target, &a, loop, depth);
                if (lifted < 0) goto control;
                if (lifted > 0) { truth = false; lifted_condition = true; }
            }
            if (!top && !lifted_condition)
            {
                int lifted = py_branches_condition(s, c, index, (uint32_t)pc, end,
                    &body_start, &target, &a, loop, depth);
                if (lifted < 0) goto control;
                if (lifted > 0) { truth = false; lifted_condition = true; }
            }
            if (!lifted_condition)
            {
                /* K48: `a and b and ... z or d` threaded to one join (3.10/3.11). */
                memcpy(branch_stack, stack, top * sizeof(*stack));
                int lifted = py_k48_value_chain(s, c, index, (uint32_t)pc, end, a, branch_stack, top, loop, depth, &e);
                if (lifted < 0) goto control;
                if (lifted > 0) { PUSH(e); pc = (size_t)lifted - 1; break; }
            }
            if (!lifted_condition && (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE)))
            {
                b = py_new_expr(s, PE_NAME);
                if (!b)
                    goto resource;
                b->text = "None";
                b->flags = 1;
                a = binary(s, PE_COMPARE, a, b);
                if (!a)
                    goto resource;
                a->text = p->id == OP(POP_JUMP_IF_NONE) ? "is not" : "is";
                /* K33: a 3.11 None test keeps its operand's origin so the rotated-loop proofs can compare the cloned latch test. */
                /* K42: and on unprotected 3.12/3.13 (rotated None loops). */
                if (py_k42_none_origin(c) || py_k79_none_origin(s, c, (uint32_t)pc, a->a->first_op)) a->first_op = a->a->first_op; /* K79: protected 3.12/3.13 */
                truth = false;
            }
            if (truth && !top && c->exception_count && loop && loop->form == 3 && target == loop->latch)
            {
                a = py_branch_condition(s, p, a);
                if (!a) goto resource;
                truth = false;
            }
            if (!lifted_condition && truth && !top)
            {
                /* K48: `if not a and b:` starts with a true-jump term. */
                int lifted = py_k48_negated_and(s, c, index, (uint32_t)pc, &body_start, &target, end, &a, loop, depth);
                if (lifted < 0) goto control;
                if (lifted > 0) { truth = false; lifted_condition = true; }
            }
            if (!lifted_condition && !truth && !top && (p->flags & PY_POP)
                && py_tail_condition(s, c, index, (uint32_t)pc, &body_start, &target, end, &a, loop, depth) < 0)
                goto control;
            if (!truth && !top)
            {
                uint32_t after;
                int recovered = py_loop_history(s, c, index, (uint32_t)pc, body_start, target, end, a, loop, depth, &after);
                if (recovered < 0) goto control;
                if (recovered) { pc = after - 1; break; }
            }
            else if (!top && !lifted_condition && p->id == OP(POP_JUMP_IF_TRUE) && py_loop_negated_entry(c))
            {
                /* K33: `while not test:` enters through a true-jump to the cloned exit; the loop proof
                 * itself is unchanged and only receives the fallthrough predicate. */
                uint32_t after = 0;
                py_expr *negated = py_branch_condition(s, p, a);
                int recovered = negated ? py_loop_history(s, c, index, (uint32_t)pc, body_start, target, end, negated, loop, depth, &after) : 0;
                if (recovered < 0) goto control;
                if (recovered) { pc = after - 1; break; }
            }
            /* K40: the last test of a legacy loop-tail `or` is threaded to the header as well. */
            uint32_t or_exit = target > pc + 1 && target < end ? py_legacy_threaded_target(c, loop, target - 1, end) : PY_NO_INDEX;
            if (or_exit == PY_NO_INDEX && target > pc + 1 && target < end) or_exit = c->norm.ops[target - 1].target;
            if (!lifted_condition && target > pc + 1 && target < end && (c->norm.ops[target - 1].flags & PY_POP)
                && c->norm.ops[target].id != OP(LOAD_ASSERTION_ERROR)
                && or_exit > target && or_exit <= end)
            {
                py_code *rhs = py_part_code(s, c);
                if (!rhs) goto resource;
                size_t right_top = top;
                memcpy(branch_stack, stack, top * sizeof(*stack));
                if (!subrange(s, rhs, index, (uint32_t)pc + 1, target - 1, branch_stack, &right_top, loop, depth)
                    || rhs->first || right_top != top + 1)
                    goto control;
                py_expr *right = py_branch_condition(s, c->norm.ops + target - 1, branch_stack[top]);
                if (!right) goto control;
                if (!truth)
                {
                    a = binary(s, PE_UNARY, a, NULL);
                    if (!a) goto resource;
                    a->text = "not ";
                }
                a = binary(s, PE_BOOL, a, right);
                if (!a)
                    goto resource;
                a->text = "or";
                c->owners[target - 1] = a->identity;
                body_start = target;
                target = or_exit;
                truth = false;
            }
            /* 3.10/3.11 thread an and/or expression directly to its final
             * join. Lift both value regions before surrounding statements. */
            if (target > pc + 1 && (c->norm.ops[target - 1].id == OP(JUMP_IF_TRUE_OR_POP)
                    || c->norm.ops[target - 1].id == OP(JUMP_IF_FALSE_OR_POP)) && c->norm.ops[target - 1].target > target
                && c->norm.ops[target - 1].target <= end)
            {
                /* K84: only an opposite-sense jump reaches the alternative; a same-sense one has no spelling. */
                if (truth == (c->norm.ops[target - 1].id == OP(JUMP_IF_TRUE_OR_POP))) goto control;
                py_code left, right;
                part_code(&left, c);
                part_code(&right, c);
                size_t left_top = top, right_top = top;
                memcpy(branch_stack, stack, top * sizeof(*stack));
                if (!subrange(s, &left, index, (uint32_t)pc + 1, target - 1, branch_stack, &left_top, loop, depth)
                    || left.first || left_top != top + 1)
                    goto control;
                b = binary(s, PE_BOOL, a, branch_stack[top]);
                if (!b)
                    goto resource;
                b->text = truth ? "or" : "and";
                uint32_t join = c->norm.ops[target - 1].target;
                memcpy(branch_stack, stack, top * sizeof(*stack));
                if (!subrange(s, &right, index, target, join, branch_stack, &right_top, loop, depth)
                    || right.first || right_top != top + 1)
                    goto control;
                e = binary(s, PE_BOOL, b, branch_stack[top]);
                if (!e)
                    goto resource;
                e->text = c->norm.ops[target - 1].id == OP(JUMP_IF_TRUE_OR_POP) ? "or" : "and";
                c->owners[target - 1] = e->identity;
                PUSH(e);
                pc = join - 1;
                break;
            }
            /* Older compilers keep one test at the natural-loop header.
             * The backward latch must return to the expression's first op,
             * so a source continue reevaluates the whole condition. */
            if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 9) && (!truth || py_k75_negated_header(c, p, a)) && !top
                && a->first_op != PY_NO_INDEX && target > pc + 1
                && ((unconditional(c->norm.ops + target - 1)
                        && c->norm.ops[target - 1].target == a->first_op)
                    || py_k75_latchless_while(c, a->first_op, (uint32_t)pc, target)) /* K75 */
                && natural_member(c, a->first_op, (uint32_t)pc)
                /* I11: a 3.6/3.7 while header directly follows its SETUP_LOOP. */
                && (c->view.mode > XXBYTE_PYTHON_MODE(3, 7) || (a->first_op && c->norm.ops[a->first_op - 1].raw.id == OP(SETUP_LOOP)))
                /* K40: a 3.6/3.7 while loop has its own SETUP_LOOP; a test at the
                 * header of the enclosing constant-test loop is a statement of it. */
                && !(c->view.mode < XXBYTE_PYTHON_MODE(3, 8) && loop && loop->header == a->first_op))
            {
                /* K75: after a final return the latch was deleted (3.6/3.7). */
                uint32_t latch_end = py_k75_latchless_while(c, a->first_op, (uint32_t)pc, target) ? target : target - 1;
                py_loop child = {a->first_op, target, target, target - 1, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, loop};
                uint32_t legacy_exit;
                bool legacy_boundary = py_legacy_loop_boundary(s, c, a->first_op, target, end, &legacy_exit);
                if (legacy_boundary) child.exit = legacy_exit;
                for (uint32_t j = (uint32_t)pc + 1; j < latch_end; ++j)
                {
                    if (!s->work) goto resource;
                    --s->work;
                    if (unconditional(c->norm.ops + j) && c->norm.ops[j].target > target)
                    {
                        uint32_t exit = c->norm.ops[j].target;
                        if (exit > end || (child.exit != target && child.exit != exit)) goto control;
                        child.exit = exit;
                    }
                }
                py_code body, otherwise;
                part_code(&body, c);
                part_code(&otherwise, c);
                size_t inner_top = 0;
                if (!subrange(s, &body, index, body_start, latch_end, branch_stack, &inner_top, &child, depth)
                    || inner_top || !subrange(s, &otherwise, index, target + legacy_boundary, child.exit, branch_stack, &inner_top, loop, depth)
                    || inner_top) goto control;
                if (truth && !(a = py_branch_condition(s, p, a))) goto resource; /* K75: while not <test> */
                if (!stmt(s, c, PS_WHILE, a, NULL)) goto control;
                c->last->body = body.first;
                c->last->orelse = otherwise.first;
                c->owners[original_pc] = c->last->identity;
                if (latch_end != target) c->owners[target - 1] = c->last->identity;
                if (legacy_boundary) c->owners[target] = PY_NO_INDEX;
                if (latch_end != target) c->edges[target - 1] = (py_edge_annotation){PY_EDGE_LATCH, a->first_op, c->last->identity};
                pc = child.exit - 1;
                break;
            }
            /* The initial while test and its cloned latch test must have
             * identical normalized effects and operands. The natural loop
             * proves that the latch returns to this body's single entry. */
            uint32_t header = (uint32_t)pc + 1;
            if (!truth && !top) target = py_loop_history_exit(s, c, (uint32_t)pc, header, target, end);
            if (!truth && !top && target < c->norm.count && unconditional(c->norm.ops + target)
                && c->norm.ops[target].target > target && c->norm.ops[target].target <= end
                && (natural_member(c, header, header) || c->exception_count))
            {
                c->owners[target] = PY_NO_INDEX;
                if (c->exc_skip) c->exc_skip[target] = 1;
                target = c->norm.ops[target].target;
            }
            uint32_t tail_jump = target - 1;
            uint32_t tail_test = tail_jump;
            bool while_shape = false;
            if (a->first_op != PY_NO_INDEX && a->first_op <= pc && !top
                && (natural_member(c, header, header) || c->exception_count))
            {
                if (unconditional(c->norm.ops + tail_jump) && c->norm.ops[tail_jump].target == header && tail_jump)
                    tail_test = tail_jump - 1;
                const py_op *latch = c->norm.ops + tail_test;
                uint32_t condition_first = py_skeleton_condition_first(c, a);
                size_t length = pc - condition_first;
                bool same_test = latch->id == p->id;
                bool opposite_test = (latch->id == OP(POP_JUMP_IF_TRUE) && p->id == OP(POP_JUMP_IF_FALSE))
                    || (latch->id == OP(POP_JUMP_IF_FALSE) && p->id == OP(POP_JUMP_IF_TRUE))
                    || (latch->id == OP(POP_JUMP_IF_NONE) && p->id == OP(POP_JUMP_IF_NOT_NONE))
                    || (latch->id == OP(POP_JUMP_IF_NOT_NONE) && p->id == OP(POP_JUMP_IF_NONE));
                if ((latch->flags & PY_COND) && tail_test >= length && tail_test - length >= header
                    && ((tail_test == tail_jump && latch->target == header && opposite_test)
                        || (tail_test != tail_jump && latch->target == target && same_test)))
                {
                    while_shape = true;
                    for (size_t j = 0; j < length; j++)
                    {
                        const py_op *x = c->norm.ops + condition_first + j, *y = c->norm.ops + tail_test - length + j;
                        if (x->id != y->id || x->arg != y->arg || x->flags != y->flags
                            || (condition_first != a->first_op
                                && (x->raw_opcode != y->raw_opcode || x->raw_arg != y->raw_arg)))
                            while_shape = false;
                    }
                    if (while_shape)
                    {
                        py_code body;
                        part_code(&body, c);
                        /* A source continue reevaluates the condition. A
                         * compiler body header after a cloned latch test is
                         * not interchangeable with that source entry. */
                        uint32_t continue_header = py_skeleton_condition_first(c, a);
                        py_loop child = {continue_header, target, target, PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, loop};
                        for (uint32_t j = header; j < tail_test - length; j++)
                            if (unconditional(c->norm.ops + j) && c->norm.ops[j].target > target)
                            {
                                if (c->norm.ops[j].target > end || (child.exit != target && child.exit != c->norm.ops[j].target))
                                    goto control;
                                child.exit = c->norm.ops[j].target;
                            }
                        size_t inner_top = 0;
                        if (!subrange(s, &body, index, header, tail_test - (uint32_t)length,
                                branch_stack, &inner_top, &child, depth) || inner_top)
                            goto control;
                        if (truth)
                        {
                            a = binary(s, PE_UNARY, a, NULL);
                            if (!a)
                                goto resource;
                            a->text = "not ";
                        }
                        if (!stmt(s, c, PS_WHILE, a, NULL))
                            goto resource;
                        c->last->body = body.first;
                        if (child.exit > target)
                        {
                            py_code otherwise;
                            part_code(&otherwise, c);
                            if (!subrange(s, &otherwise, index, target, child.exit, branch_stack, &inner_top, loop, depth) || inner_top)
                                goto control;
                            c->last->orelse = otherwise.first;
                        }
                        for (uint32_t j = tail_test - (uint32_t)length; j < target; j++)
                            c->owners[j] = c->last->identity;
                        if (tail_test != tail_jump)
                            c->edges[tail_jump] = (py_edge_annotation){PY_EDGE_LATCH, header, c->last->identity};
                        pc = child.exit - 1;
                        break;
                    }
                }
            }
            if (truth)
            {
                if (loop && loop->form == 3
                    && !(c->exception_count && target == loop->latch && unconditional(c->norm.ops + target))
                    && !py_branches_loop_guard(s, c, (uint32_t)pc, target, end, loop)
                    && !py_skeleton_guard(s, c, (uint32_t)pc, target, end, loop)
                    && !protected_skeleton_guard(s, c, (uint32_t)pc, target, end, loop))
                {
                    py_reason(c->result, p, "infinite-loop exit orientation needs an edge proof");
                    return false;
                }
                if (a->kind == PE_COMPARE && a->text && (!strcmp(a->text, "is") || !strcmp(a->text, "is not")
                        || !strcmp(a->text, "in") || !strcmp(a->text, "not in"))
                    && !(!top && (py314_inverted_test(s, c, (uint32_t)pc, a) || py_k101_inverted_test(s, c, (uint32_t)pc, a))))
                {
                    py_reason(c->result, p, "inverted identity/membership branch needs a proven positive region");
                    return false;
                }
                a = binary(s, PE_UNARY, a, NULL);
                if (!a)
                    goto resource;
                a->text = "not ";
            }
            py_code *yes = py_part_code(s, c), *no = py_part_code(s, c);
            if (!yes || !no) goto resource;
            uint32_t yes_end = target, join = target;
            uint32_t branch_tail = target - 1;
            bool branch_join = false;
            bool factored_join = py_tail_branch_join(s, c, body_start, target, end);
            if (factored_join) join = end;
            if (loop && branch_tail > pc && branch_tail < loop->latch
                && (c->norm.ops[branch_tail].flags & PY_LEGACY_DEAD)
                && c->norm.ops[branch_tail].target == loop->header)
            {
                /* The compiler's dead latch after a terminal first arm
                 * proves an else suite. Flattening it drops that latch. */
                yes_end = branch_tail;
                join = loop->latch;
            }
            else if (target > pc + 2 && (py_legacy_else_latch(c, loop, body_start, target - 1, target, end)
                || py_k89_else_latch(s, c, loop, body_start, target - 1, target, end))) /* K89 */
            {
                /* K40: a threaded test in the body proves the else suite. */
                yes_end = branch_tail;
                join = loop->latch;
            }
            if ((c->tries || c->cleanups) && !py_compose_branch_tail(s, c, body_start, target, &branch_tail)) branch_tail = target - 1;
            bool empty_else_jump = (c->view.mode == XXBYTE_PYTHON_MODE(3, 7) || c->view.mode == XXBYTE_PYTHON_MODE(3, 8))
                && !c->exception_count && c->norm.ops[branch_tail].raw.id == OP(JUMP_FORWARD)
                && c->norm.ops[branch_tail].target == target;
            bool protected_latch = !top && !factored_join && join == target && branch_tail == target - 1
                && loop && loop->latch < end && py_compose_for_exit(s, c, loop, body_start, branch_tail);
            if (target > pc + 1 && unconditional(c->norm.ops + branch_tail)
                && (protected_latch || c->norm.ops[branch_tail].target > target || empty_else_jump
                    || (c->exception_count && c->region_exit && c->norm.ops[branch_tail].target == c->region_exit
                        && c->region_exit < first))
                && (c->norm.ops[branch_tail].target <= end || c->norm.ops[branch_tail].target == c->region_exit
                    || py_k89_latch_join(s, c, loop, branch_tail, end)) /* K89 */
                && (!loop || c->norm.ops[branch_tail].target != loop->exit))
            {
                branch_join = true;
                yes_end = branch_tail == target - 1 ? branch_tail : target;
                yes->region_exit = no->region_exit = c->norm.ops[branch_tail].target;
                c->edges[branch_tail] = (py_edge_annotation){PY_EDGE_THREADED, yes->region_exit, 0};
                join = yes->region_exit > end || yes->region_exit < target ? end : yes->region_exit;
                if (protected_latch) join = loop->latch;
            }
            /* 3.12/3.13: when a nested condition in the true arm jumps past
             * the physical else suite to its join, the compiler omitted the
             * true arm's own jump over that else. The common crossing target
             * proves the else suite [target, join) and the real join. */
            if (!branch_join && !factored_join && !top
                && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
                && !c->exception_count && !c->norm.generator
                && target > pc + 1 && target < end
                /* A terminal arm (assert raise/return) already has the
                 * K42 retargeting proof; keep that path unchanged. */
                && !(c->norm.ops[target - 1].flags & PY_STOP))
            {
                uint32_t cross_join = PY_NO_INDEX;
                for (uint32_t j = (uint32_t)pc + 1; j < target; j++)
                {
                    if (!s->work) goto resource;
                    --s->work;
                    const py_op *q = c->norm.ops + j;
                    if ((q->flags & PY_JUMP)
                        && q->target > target && q->target < end)
                    {
                        if (cross_join != PY_NO_INDEX && cross_join != q->target)
                        {
                            cross_join = PY_NO_INDEX;
                            break;
                        }
                        cross_join = q->target;
                    }
                }
                if (cross_join != PY_NO_INDEX && cross_join > target)
                {
                    join = cross_join;
                    yes->region_exit = no->region_exit = cross_join;
                }
            }
            size_t yes_top = top, no_top = top;
            memcpy(branch_stack, stack, top * sizeof(*stack));
            /* K42: an arm whose last nested test was threaded to the if/else join. */
            /* K48: or an arm whose nested jumps were threaded past its own end jump. */
            if (!py_k48_yes_arm(s, yes, index, (uint32_t)pc, body_start, target, yes_end, end,
                    !branch_join && !factored_join && join == target && yes_end == target && !top, branch_join && !top,
                    branch_stack, &yes_top, loop, depth + 1, &join))
                goto control;
            if (!top && yes_top == top && !branch_join && py_k80_with_return_arm(s, c, yes, index, body_start, yes_end, loop, depth + 1) < 0)
                goto control; /* K80 */
            py_expr *yes_value = yes_top == top + 1 ? branch_stack[top] : NULL;
            memcpy(branch_stack, stack, top * sizeof(*stack));
            if (join == target && !branch_join && latchless_loop_join(s, c, body_start, target, end, &join))
                yes->region_exit = no->region_exit = join;
            /* A try at the end of the true arm can jump back to the
             * for header before its handler table. No handler or nested
             * branch may enter the remaining arm. */
            if (join == target && !branch_join && !factored_join && !top
                && loop && loop->form == 1 && target < loop->latch && loop->latch < end
                && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11)
                && yes->last && yes->last->kind == PS_TRY && branch_tail < target - 1
                && unconditional(c->norm.ops + branch_tail) && c->norm.ops[branch_tail].target == loop->header
                && unconditional(c->norm.ops + loop->latch) && c->norm.ops[loop->latch].target == loop->header)
            {
                bool closed = (c->norm.ops[target - 1].flags & PY_STOP) != 0;
                for (uint32_t j = body_start; closed && j < target; ++j)
                {
                    if (!s->work) goto resource;
                    --s->work;
                    const py_op *edge = c->norm.ops + j;
                    if ((edge->flags & PY_JUMP) && edge->target >= target) closed = false;
                }
                if (closed)
                {
                    join = loop->latch;
                    no->region_exit = loop->header;
                }
            }
            /* Both the normal and suppressed paths of a 3.14 with
             * statement can loop directly. The code between this latch
             * and the loop's final latch belongs to the opposite arm. */
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && join == target && !branch_join && !top
                && yes->last && yes->last->kind == PS_WITH && c->exc_skip && loop && target < loop->latch && loop->latch < end
                && target > body_start && c->edges[target - 1].kind == PY_EDGE_LATCH
                && c->owners[target - 1] == yes->last->identity
                && c->norm.ops[target - 1].target == loop->header && unconditional(c->norm.ops + loop->latch)
                && c->norm.ops[loop->latch].target == loop->header)
            {
                join = loop->latch;
                no->region_exit = loop->header;
                c->exc_skip[loop->latch] = 1;
                c->owners[loop->latch] = PY_NO_INDEX;
                c->edges[loop->latch] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, PY_NO_INDEX};
            }
            if (join != target && !subrange(s, no, index, target, join, branch_stack, &no_top, loop, depth))
                goto control;
            if (empty_else_jump && branch_join && join == target && !no->first && no_top == top
                && !stmt(s, no, PS_PASS, NULL, NULL)) goto resource;
            bool implicit_exit = index == s->root;
            const uint8_t *clone_implicit = py_clone_map(s, c);
            if (!implicit_exit && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10)
                && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11) && clone_implicit
                && yes_end >= 2 && yes_end <= c->norm.count
                && clone_implicit[yes_end - 2] && clone_implicit[yes_end - 1]
                && c->norm.ops[yes_end - 2].id == XXBYTE_PYTHON_ID_LOAD_CONST
                && c->norm.ops[yes_end - 2].raw.id == XXBYTE_PYTHON_ID_LOAD_CONST
                && c->norm.ops[yes_end - 1].id == XXBYTE_PYTHON_ID_RETURN_VALUE
                && c->norm.ops[yes_end - 1].raw.id == XXBYTE_PYTHON_ID_RETURN_VALUE)
            {
                /* A rest that is only compiler exit copies is the function
                 * falloff, not a source else suite. */
                bool only_exit_copies = target < end && (end - target) % 2 == 0;
                for (uint32_t j = target; only_exit_copies && j < end; j += 2)
                {
                    if (!clone_implicit[j] || !clone_implicit[j + 1]
                        || c->norm.ops[j].id != XXBYTE_PYTHON_ID_LOAD_CONST
                        || c->norm.ops[j].raw.id != XXBYTE_PYTHON_ID_LOAD_CONST
                        || c->norm.ops[j + 1].id != XXBYTE_PYTHON_ID_RETURN_VALUE
                        || c->norm.ops[j + 1].raw.id != XXBYTE_PYTHON_ID_RETURN_VALUE)
                        only_exit_copies = false;
                }
                if (!only_exit_copies) implicit_exit = true;
            }
            if (implicit_exit && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10)
                && !loop && yes->seen_return && join == target && target < end && !top && !yes_value)
            {
                /* Implicit RETURN None exits already sit at the end of the
                 * taking arm. The taken branch still bypasses the other
                 * terminal suite, which must remain an else rather than an
                 * unconditional continuation. Before 3.10 the compiler does
                 * not copy the exit into an arm, and an else after a terminal
                 * arm keeps a dead jump: without that jump the rest is the
                 * continuation. */
                if (!subrange(s, no, index, target, end, branch_stack, &no_top, loop, depth) || !no->seen_return)
                    goto control;
                if (!no->first && index == s->root && clone_implicit && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10)
                    && target >= 4 && target + 1 < c->norm.count
                    && c->norm.ops[target].id == XXBYTE_PYTHON_ID_LOAD_CONST
                    && c->norm.ops[target + 1].id == XXBYTE_PYTHON_ID_RETURN_VALUE
                    && clone_implicit[target - 2] && clone_implicit[target - 1]
                    && clone_implicit[target - 4] && clone_implicit[target - 3]
                    && !stmt(s, no, PS_PASS, NULL, NULL))
                    goto resource;
                join = end;
            }
            if (join != target && !yes->first && !no->first && yes_value && no_top == top + 1)
            {
                if (c->exception_count && c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
                    && branch_join && c->norm.ops[branch_tail].raw.id != OP(JUMP_FORWARD))
                {
                    py_reason(c->result, c->norm.ops + branch_tail, "legacy conditional value arm exit is not JUMP_FORWARD");
                    return false;
                }
                if (!postdominated(c, (uint32_t)original_pc, yes->region_exit))
                    goto control;
                if (c->cleanups)
                    for (uint32_t op = (uint32_t)original_pc; op < join; op++)
                    {
                        if (!s->work) goto resource;
                        --s->work;
                        if (c->exc_skip[op] && c->norm.ops[op].raw.id != OP(NOP)
                            && !(c->norm.ops[op].flags & PY_GEN_SKIP))
                        {
                            py_reason(c->result, p, "conditional value crosses a pending cleanup exit");
                            return false;
                        }
                    }
                for (py_stmt *prior = c->first; prior; prior = prior->next)
                {
                    if (!s->work)
                        goto resource;
                    --s->work;
                    if (prior->kind == PS_IF && (c->cleanups || !py_tail_fallthrough(s, prior->body, 0)
                            || !py_tail_fallthrough(s, prior->orelse, 0)))
                    {
                        bool shared = c->cleanups != NULL || (!c->exception_count
                            && !py_shape_raised_exit(s, prior)
                            && !py_plain_value_entry(s, c, a->first_op, (uint32_t)original_pc, join)
                            && !py_k53_loop_exit_entry(s, c, prior, a->first_op, (uint32_t)original_pc, join) /* K53 */
                            && !py_values_entry(s, c, prior, a->first_op, (uint32_t)original_pc, join)
                            && !py_k84_value_entry(s, c, a->first_op, (uint32_t)original_pc, join)); /* K84 */
                        for (uint32_t j = 0; j < a->first_op && j < original_pc; j++)
                        {
                            if (!s->work) goto resource;
                            --s->work;
                            if ((c->norm.ops[j].flags & PY_JUMP) && c->norm.ops[j].target > a->first_op
                                && c->norm.ops[j].target < join) shared = true;
                        }
                        if (shared)
                        {
                            py_reason(c->result, p, "conditional value follows an unfactored statement exit");
                            return false;
                        }
                    }
                }
                e = binary(s, PE_CONDITIONAL, a, yes_value);
                if (!e)
                    goto resource;
                e->c = branch_stack[top];
                PUSH(e);
            }
            else
            {
                if (branch_join && loop && loop->form == 3 && join == loop->latch && yes->first)
                {
                    bool markers = true;
                    for (py_stmt *node = yes->first; node; node = node->next)
                    {
                        if (!s->work) goto resource;
                        --s->work;
                        if (node->kind != PS_PASS) markers = false;
                    }
                    if (markers && !stmt(s, yes, PS_PASS, NULL, NULL)) goto resource;
                }
                bool has_terminal = false, threaded_for_exit = false;
                for (uint32_t j = body_start; j < yes_end; j++)
                {
                    if (!s->work) goto resource;
                    --s->work;
                    if ((c->norm.ops[j].id == OP(RETURN_VALUE) || c->norm.ops[j].id == OP(RAISE_VARARGS))
                        && (!c->exc_skip || !c->exc_skip[j])) has_terminal = true;
                    /* A terminal for-else need not postdominate this arm.
                     * Its break is a proven direct edge to the branch join. */
                    if (branch_join && c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
                        && yes->last && yes->last->kind == PS_FOR && yes->last->orelse
                        && c->edges[j].kind == PY_EDGE_BREAK && c->norm.ops[j].target == yes->region_exit)
                        threaded_for_exit = true;
                }
                bool protected_skeleton = false;
                if (c->exception_count)
                {
                    bool covered = true;
                    for (size_t i = 0; i < c->exception_count; i++)
                        if (c->exceptions[i].first < yes_end && c->exceptions[i].end > body_start
                            && !c->exception_claimed[i]) covered = false;
                    if (covered)
                    {
                        py_code plain = *c;
                        plain.exception_count = 0;
                        protected_skeleton = py_skeleton_join(s, &plain, (uint32_t)original_pc, end,
                            branch_join ? yes->region_exit : join, loop);
                    }
                }
                if (!protected_skeleton && !(threaded_for_exit && has_terminal)
                    && !terminal_suite(s, yes) && !postdominated(c, (uint32_t)original_pc,
                        branch_join ? yes->region_exit : join)
                    && !py_branches_join(s, c, (uint32_t)original_pc, end,
                        branch_join ? yes->region_exit : join)
                    && !py_shape_loop_join(s, c, (uint32_t)original_pc, end,
                        branch_join ? yes->region_exit : join, loop)
                    && !factored_join
                    && !py_tail_cloned_join(s, c, (uint32_t)original_pc, end, branch_join ? yes->region_exit : join)
                    && !py_skeleton_join(s, c, (uint32_t)original_pc, end,
                        branch_join ? yes->region_exit : join, loop)
                    && !py_k67_forward_join(s, c, (uint32_t)original_pc, end,
                        branch_join ? yes->region_exit : join)
                    && !(!branch_join && py_legacy_threaded_join(s, c, (uint32_t)original_pc, join))
                    && !(!branch_join && py_k77_threaded_join(s, c, (uint32_t)original_pc, join)) /* K77 */
                    && !py_k82_break_join(s, c, (uint32_t)original_pc, end, branch_join ? yes->region_exit : join, loop) /* K82 */
                    && !py_k82_infinite_arm(s, c, yes) /* K82 */
                    && !py_k87_break_arm_join(s, c, (uint32_t)original_pc, end, branch_join ? yes->region_exit : join, loop) /* K87 */
                    && !(c->exception_count && (branch_join || has_terminal || (loop && join == loop->latch)
                            || py_cleanup_cloned_exit(s, c, body_start, yes_end))
                        && py_compose_join(s, c, (uint32_t)original_pc, end,
                            branch_join ? yes->region_exit : join))
                    && !(branch_join && py_k87_protected_join(s, c, (uint32_t)original_pc, end, yes->region_exit)) /* K87 */
                    && !(branch_join && py_k89_latch_join(s, c, loop, branch_tail, end)) /* K89 */
                    && !(!branch_join && py_k89_else_latch(s, c, loop, body_start, target - 1, target, end)
                        && py_k89_loop_join(s, c, (uint32_t)original_pc, end, join, loop)) /* K89 */
                    && !(!branch_join && py_k93_latch_join(s, c, loop, (uint32_t)original_pc, body_start, end, join)) /* K93 */
                    && !(!branch_join && py_k96_local_join(s, c, (uint32_t)original_pc, end, join)) /* K96 */
                    && !py_k96_plain_join(s, c, (uint32_t)original_pc, end, branch_join ? yes->region_exit : join, loop) /* K96 */
                    && !py_k97_latch_join(s, c, (uint32_t)original_pc, end, branch_join ? yes->region_exit : join, loop) /* K97 */
                    && !py_legacy_control_join(s, c, (uint32_t)original_pc, end,
                        branch_join ? yes->region_exit : join)
                    && !(branch_join && loop && loop->form == 3 && join == loop->latch
                        && loop->header < c->norm.count && c->norm.ops[loop->header].id == OP(NOP)))
                    goto control;
                /* On 3.6-3.9 the empty arm must first prove its original
                 * scope and descendants via K57 or its protection via K96. */
                if ((c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode >= XXBYTE_PYTHON_MODE(3, 10))
                    && !yes->first && !top && !yes_top && !no_top && branch_join && !c->exception_count
                    && yes_end == body_start && branch_tail == body_start && (c->norm.ops[branch_tail].flags & PY_JUMP))
                {
                    /* Empty true arm: the taken branch jumps over the other
                     * suite to the join (`if t: pass` followed by elif). */
                    if (!stmt(s, yes, PS_PASS, NULL, NULL)) goto resource;
                }
                if (!yes->first && !top && !yes_top && !no_top && no->first && branch_join)
                    (void)py_legacy_empty_arm57(s, c, yes, a, (uint32_t)original_pc, body_start, target, yes_end, join, loop);
                if (!yes->first && !top && !yes_top && !no_top && no->first && branch_join) /* K96 */
                    (void)py_k96_empty_arm(s, c, yes, a, (uint32_t)original_pc, body_start, target, yes_end, join, loop);
                if (py_k96_open_arm(c, body_start, target, no->first != NULL)) /* K96 */
                    goto control;
                if (!yes->first && !top && yes_top == top && no_top == top && join == end
                    && index == s->root && yes->seen_return && (!no->first || no->seen_return)
                    && !stmt(s, yes, PS_PASS, NULL, NULL))
                    goto resource;
                if (yes_top != top || no_top != top || top || !yes->first || !stmt(s, c, PS_IF, a, NULL))
                    goto control;
                c->last->body = yes->first;
                c->last->orelse = no->first;
                /* 3.12/3.13 at module level compile `if cond: break` inside a
                 * loop as the branch path's implicit RETURN None plus its line
                 * marker NOP. The root parser drops the module return and
                 * keeps the marker as pass; restore the source break. */
                if (index == s->root && loop && !no->first && yes->seen_return
                    && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
                    && yes->first && !yes->first->next && yes->first->kind == PS_PASS)
                {
                    yes->first->kind = PS_BREAK;
                    yes->first->flags = 0;
                }
                py_k80_branch_deferred(s, c, yes, no, join, end); /* K80 */
                /* The shared latch needs a source marker after this branch.
                 * Without it CPython threads the forward join into separate
                 * continues, regardless of nested-if versus elif spelling. */
                int k71_marker = py_k71_for_marker(s, c, loop, (uint32_t)original_pc, join, yes);
                if (k71_marker < 0) goto control;
                if ((branch_join && loop && loop->form == 1 && join == loop->latch
                        && yes->region_exit != loop->header) || k71_marker > 0)
                    c->last->flags |= 1u;
                if (yes->seen_return && no->seen_return && join != target)
                    c->seen_return = true;
                else if (join == target && target == end && yes->seen_return
                    && index == s->root && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10))
                    c->seen_return = true;
            }
            if (yes_end != target)
                c->owners[target - 1] = e ? e->identity : c->last->identity;
            pc = join - 1;
            break;
        }
        case OP(IMPORT_NAME):
        {
            NEED(2);
            b = POP();
            a = POP();
            xxbyte_python_object_desc level;
            memset(&level, 0, sizeof(level));
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && a->kind == PE_SMALL_INT)
                level.flags = XXBYTE_PYTHON_OBJECT_HAS_INT64, level.int64_value = a->arg;
            else if (a->kind == PE_CONST)
            {
                if (xxbyte_python_object_info(s->file, a->object, &level) != XXBYTE_STATUS_OK) goto shape;
            }
            if (!(level.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || level.int64_value < 0 || level.int64_value > 100)
                goto shape;
            xxbyte_python_object o;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], arg, &o) != XXBYTE_STATUS_OK)
                goto shape;
            e = py_new_expr(s, PE_IMPORT);
            if (!e)
                goto resource;
            e->text = py_text(s, o, false);
            e->arg = (uint32_t)level.int64_value;
            e->a = a;
            e->b = b;
            if (!e->text || strspn(e->text, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.") != strlen(e->text)
                || !py_damaged_dotted(e->text, e->arg))
                goto shape;
            PUSH(e);
            break;
        }
        case OP(IMPORT_FROM):
            NEED(1);
            a = stack[top - 1];
            if (a->kind != PE_IMPORT && a->kind != PE_IMPORT_FROM)
                goto shape;
            e = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, arg);
            if (!e)
                goto shape;
            e->kind = PE_IMPORT_FROM;
            e->a = a;
            {
                py_expr *root = a;
                for (unsigned level = 0; root->kind == PE_IMPORT_FROM && level < 64; level++)
                    root = root->a;
                if (root->kind != PE_IMPORT)
                    goto shape;
                if (is_none(s, root->b))
                {
                    size_t start = a->kind == PE_IMPORT ? strcspn(root->text, ".") + 1 : a->code + 1;
                    size_t size = strlen(root->text), part = strlen(e->text);
                    if (start > size || part > size - start || strncmp(root->text + start, e->text, part)
                        || (root->text[start + part] && root->text[start + part] != '.'))
                        goto shape;
                    e->code = start + part;
                }
            }
            PUSH(e);
            break;
        case OP(IMPORT_STAR):
            NEED(1);
            if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
                && ((c->view.metadata.flags & 1) || c->class_body))
            {
                py_reason(c->result, p, "legacy import-star requires module scope");
                return false;
            }
            e = POP();
            if (top || e->kind != PE_IMPORT)
                goto shape;
            e->flags |= 2;
            if (!stmt(s, c, PS_IMPORT, NULL, e))
                goto resource;
            break;
        case OP(CALL_INTRINSIC_1):
            if (p->raw_arg == 5)
            {
                NEED(1);
                a = POP();
                e = binary(s, PE_UNARY, a, NULL);
                if (!e)
                    goto resource;
                e->text = "+";
                PUSH(e);
                break;
            }
            if (p->raw_arg == 2)
            {
                NEED(1);
                e = stack[top - 1];
                if (e->kind != PE_IMPORT || top != 1)
                    goto shape;
                e->flags |= 2;
                if (!stmt(s, c, PS_IMPORT, NULL, e))
                    goto resource;
                break;
            }
            /* Intrinsic 6 implements LIST_TO_TUPLE; other protocols stay named. */
            if (p->raw_arg == 6)
            {
                NEED(1);
                if (stack[top - 1]->kind != PE_LIST)
                    goto shape;
                stack[top - 1]->kind = PE_TUPLE;
                stack[top - 1]->flags |= 2;
                break;
            }
            goto unsupported;
        case OP(CONVERT_VALUE):
            NEED(1);
            if (arg < 1 || arg > 3)
                goto shape;
            e = binary(s, PE_FORMAT, POP(), NULL);
            if (!e)
                goto resource;
            e->arg = arg;
            e->flags = 1;
            PUSH(e);
            break;
        case OP(FORMAT_SIMPLE):
        case OP(FORMAT_WITH_SPEC):
        case OP(FORMAT_VALUE):
            if (p->id != OP(FORMAT_VALUE))
                arg = p->id == OP(FORMAT_WITH_SPEC) ? 4 : 0;
            NEED((arg & 4) ? 2 : 1);
            b = (arg & 4) ? POP() : NULL;
            a = POP();
            if (a->kind == PE_FORMAT && (a->flags & 1))
            {
                arg |= a->arg;
                a = a->a;
            }
            e = binary(s, PE_FORMAT, a, b);
            if (!e)
                goto resource;
            e->arg = arg;
            PUSH(e);
            break;
        case OP(BUILD_STRING):
            NEED(arg);
            e = py_new_expr(s, PE_STRING);
            if (!e)
                goto resource;
            e->count = arg;
            e->items = py_items(s, arg);
            if (!e->items)
                goto resource;
            if (arg)
                memcpy(e->items, stack + top - arg, (size_t)arg * sizeof(*stack));
            top -= arg;
            PUSH(e);
            break;
        case OP(LIST_TO_TUPLE):
            NEED(1);
            if (stack[top - 1]->kind != PE_LIST)
                goto shape;
            stack[top - 1]->kind = PE_TUPLE;
            stack[top - 1]->flags |= 2;
            break;
        default:
            if (p->flags & PY_JUMP)
                goto control;
            goto unsupported;
        }
    accounted:
        /* The claim refers to the surviving value/statement identity. The
         * sentinel denotes exact, validated compiler machinery. */
        if (top && stack[top - 1]->first_op == PY_NO_INDEX)
        {
            py_expr *value = stack[top - 1];
            value->first_op = (uint32_t)original_pc;
            py_expr *children[3] = {value->a, value->b, value->c};
            for (size_t j = 0; j < 3; j++)
                if (children[j] && children[j]->first_op < value->first_op)
                    value->first_op = children[j]->first_op;
            for (size_t j = 0; j < value->count; j++)
                if (value->items[j] && value->items[j]->first_op < value->first_op)
                    value->first_op = value->items[j]->first_op;
        }
        c->owners[original_pc] = (p->id == OP(RESUME) || p->id == OP(MAKE_CELL) || p->id == OP(COPY_FREE_VARS)) ? PY_NO_INDEX
            : top                                                                                      ? stack[top - 1]->identity
            : c->last                                                                                  ? c->last->identity
                                                                                                       : PY_NO_INDEX;
        if (c->edges[original_pc].kind != PY_EDGE_NONE)
        {
            if (p->flags & PY_JUMP)
                c->edges[original_pc].target = p->target;
            c->edges[original_pc].source_identity = c->owners[original_pc];
        }
        continue;
    child_failure:
        py_reason(c->result, p, "child definition cannot be represented faithfully");
        return false;
    control:
        /* A jump no region claimed. Name the actual shape instead of a stale
         * package reference: with exception entries present the unrecovered
         * region composes branches/loops with try/except (for example a
         * module-level "try: from x import ... except ImportError: pass"
         * inside an if/elif chain); otherwise it is a plain branch/loop shape
         * that recovery does not yet cover. */
        py_reason(c->result, p, c->exception_count
            ? "control-flow region over exception-protected (try/except) code is not recovered"
            : py_branches_reason(c, p, loop, top));
        return false;
    unsupported:
        py_reason(c->result, p, "opcode protocol not implemented in P3 recovery");
        return false;
    shape:
        py_reason(c->result, p, "stack/creation-site shape is not safely representable");
        return false;
    }

    if (kw || assert_target != PY_NO_INDEX || c->parallel_assignment)
    {
        py_reason(c->result, NULL, "unconsumed region protocol state");
        return false;
    }
    if (!py_values_finish(s, c)) goto resource;
    *stack_depth = top;
    return true;
resource:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
#undef NEED
#undef PUSH
#undef POP
}

bool py_recover_range(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth)
{
    return recover_range(s, c, index, first, end, stack, top, loop, depth);
}
bool py_recover_fragment(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_expr **stack, size_t *top, void *loop, unsigned depth)
{
    return recover_range(s, c, index, first, end, stack, top, (py_loop *)loop, depth);
}
