/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_tables.h"
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_r4.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool installed(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13);
}
static bool seedable(py_source *, py_code *, uint32_t);
static bool references(py_source *s, py_code *c)
{
    if (c->table_references) return true;
    size_t count = (size_t)c->view.metadata.const_count + 1;
    if (count > s->work) return false;
    s->work -= count;
    uint8_t *uses = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    if (!uses) return false;
    memset(uses, 0, count);
    bool region = c->exception_count != 0, none_test = false, backedge = false;
    for (size_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + i;
        region |= (p->flags & PY_JUMP) != 0;
        backedge |= (p->flags & PY_JUMP) && p->target <= i;
        if (p->id == OP(LOAD_CONST) || p->id == OP(KW_NAMES))
        {
            if (p->arg >= c->view.metadata.const_count) return false;
            uses[p->arg] = 1;
        }
        if ((p->flags & PY_GEN_SKIP) && p->raw.id == OP(LOAD_CONST))
        {
            if (p->raw_arg >= c->view.metadata.const_count) return false;
            uses[p->raw_arg] = 1;
        }
        none_test |= c->view.mode == XXBYTE_PYTHON_MODE(3, 11)
            && (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE));
    }
    if (none_test)
        for (uint32_t i = 0; i < c->view.metadata.const_count; i++)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!s->work) return false;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) uses[i] = 1;
        }
    c->table_references = uses;
    c->table_reference_region = region;
    c->table_reference_backedge = backedge;
    return true;
}
bool py_tables_referenced(py_source *s, py_code *c, uint32_t slot, bool source_order)
{
    if (!installed(c) || slot >= c->view.metadata.const_count || !references(s, c)) return false;
    bool recovered = c->table_references[slot] ? (!source_order || c->table_reference_region) : seedable(s, c, slot);
    if (recovered)
    {
        c->table_gain = true;
        if (!c->table_preflight_available)
        {
            size_t cap = s->work / 4;
            if (cap > 262144u) cap = 262144u;
            if (!cap) return false;
            c->table_preflight_available = s->work;
            c->table_preflight_cap = cap;
            s->work = cap;
        }
    }
    return recovered;
}
bool py_tables_preflight_done(py_source *s, py_code *c)
{
    if (!c->table_preflight_available) return true;
    bool limited = !s->work;
    s->work = c->table_preflight_available - (c->table_preflight_cap - s->work);
    c->table_preflight_available = c->table_preflight_cap = 0;
    if (limited) py_reason(c->result, NULL, "constant allocation preflight work limit");
    return !limited;
}
/* The constant-loop literal the pool chooser prints for this code object:
 * the first TRUE constant, otherwise the first nonzero integer constant. */
bool py_tables_constant_loop_literal(py_source *s, const py_code *c, uint32_t slot)
{
    if (!c->constant_loop || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)
        || slot >= c->view.metadata.const_count) return false;
    uint32_t start = c == s->codes + s->root ? 0 : 1, integer = UINT32_MAX;
    for (uint32_t j = start; j < c->view.metadata.const_count; j++)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE) return slot == j;
        if (integer == UINT32_MAX && (d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value) integer = j;
    }
    return integer != UINT32_MAX && slot == integer;
}
bool py_tables_unused(py_source *s, py_code *c, uint32_t slot)
{
    /* Preserve the established constant-loop exception without treating it
     * as a new history admission or spending its budget on an alternative. */
    if (py_tables_constant_loop_literal(s, c, slot)) return true;
    return py_tables_referenced(s, c, slot, false);
}
bool py_tables_constant(py_source *s, py_code *c, uint32_t pc, uint32_t slot)
{
    if (!installed(c)) return py_history_constant(s, c, pc, slot);
    if (!references(s, c)) return false;
    /* Preserve K4's terminal-handler proof, using the cached loop fact.
     * Rescanning the complete instruction stream for each missing slot can
     * exhaust the whole unit before an unsupported large parent declines. */
    if (!c->table_reference_backedge)
        for (const py_try_region *r = c->tries; r; r = r->next)
        {
            if (!s->work) return false;
            --s->work;
            if (pc < r->protected_end || pc >= r->dispatch) continue;
            bool terminal = true;
            for (const exception_handler *h = r->handlers; h; h = h->following)
            {
                if (!s->work) return false;
                --s->work;
                if (h->pop != PY_NO_INDEX) terminal = false;
            }
            if (!terminal) continue;
            for (const exception_handler *h = r->handlers; h; h = h->following)
                for (uint32_t i = h->type_first; i < h->end; i++)
                {
                    if (!s->work) return false;
                    --s->work;
                    if (c->norm.ops[i].id == OP(LOAD_CONST) && c->norm.ops[i].arg == slot) return true;
                }
        }
    return py_tables_referenced(s, c, slot, true);
}
static bool implicit_none(py_source *s, const py_code *c, unsigned depth, const py_table_visitor *v)
{
    xxbyte_python_object found = 0;
    for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE)
        {
            if (found) return false;
            found = object;
        }
    }
    return found && v->constant(v->context, found, depth + 1);
}
int py_tables_expression(py_source *s, const py_code *c, py_expr *e, unsigned depth, const py_table_visitor *v)
{
    if (!installed(c)) return 0;
    if (depth > 100 || !s->work) return -1;
    --s->work;
    if (e->kind == PE_CONDITIONAL && (e->flags & PY_TABLE_FOLD))
        return v->expression(v->context, e->a, depth + 1)
            && v->expression(v->context, e->arg ? e->b : e->c, depth + 1) ? 1 : -1;
    if (e->kind == PE_SLICE)
        return (e->a ? v->expression(v->context, e->a, depth + 1) : implicit_none(s, c, depth, v))
            && (e->b ? v->expression(v->context, e->b, depth + 1) : implicit_none(s, c, depth, v))
            && v->expression(v->context, e->c, depth + 1) ? 1 : -1;
    if (e->kind == PE_YIELD_FROM || e->kind == PE_AWAIT)
        return v->expression(v->context, e->a, depth + 1) && implicit_none(s, c, depth, v) ? 1 : -1;
    if (e->kind == PE_DICT && e->object)
    {
        xxbyte_python_object_desc keys;
        if (xxbyte_python_object_info(s->file, e->object, &keys) != XXBYTE_STATUS_OK
            || keys.kind != XXBYTE_PYTHON_OBJECT_TUPLE || keys.count > e->count / 2) return -1;
        /* BUILD_CONST_KEY_MAP visits values, then its synthetic key tuple.
         * The key strings are not independently allocated source literals.
         * Later MAP_ADD / DICT_UPDATE pieces keep their ordinary traversal. */
        for (uint32_t i = 0; i < keys.count; i++)
        {
            if (!s->work) return -1;
            --s->work;
            if (!v->expression(v->context, e->items[(size_t)i * 2 + 1], depth + 1)) return -1;
        }
        if (!v->constant(v->context, e->object, depth + 1)) return -1;
        for (size_t i = (size_t)keys.count * 2; i < e->count; i++)
        {
            if (!s->work) return -1;
            --s->work;
            if (!v->expression(v->context, e->items[i], depth + 1)) return -1;
        }
        return 1;
    }
    return 0;
}
bool py_tables_annotation(py_source *s, const py_code *c, const py_stmt *st, unsigned depth, const py_table_visitor *v)
{
    if (!installed(c)) return true;
    if ((c->view.metadata.flags & 1) || (!c->class_body && c != s->codes + s->root))
    {
        py_reason(c->result, NULL, "annotation table store has no module/class source scope");
        return false;
    }
    if (!st->a || st->a->kind != PE_NAME || !st->a->text || depth > 64) return false;
    if (py_future_annotations(c) && !v->expression(v->context, st->b, depth + 1)) return false;
    size_t length = strlen(st->a->text);
    if (length > s->work) return false;
    s->work -= length;
    xxbyte_python_object key = 0;
    for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_STR && d.count == length)
        {
            const uint8_t *bytes;
            if (length > s->work) return false;
            s->work -= length;
            if (xxbyte_python_string_bytes(s->file, object, 0, length, &bytes) != XXBYTE_STATUS_OK) return false;
            if (!memcmp(bytes, st->a->text, length))
            {
                if (key)
                {
                    py_reason(c->result, NULL, "annotation target key has duplicate constant slots");
                    return false;
                }
                key = object;
            }
        }
    }
    /* The annotation value precedes its synthetic target-key literal.
     * Future annotation values are string constants, not runtime name reads. */
    return key && v->constant(v->context, key, depth + 1);
}
py_expr *py_tables_folded_return(py_source *s, py_code *c, py_expr *value)
{
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    bool ordinary = name && (name[0] != '<' || !strcmp(name, "<lambda>"));
    if ((c->view.metadata.flags & 1) && ordinary && !c->type_scope && !c->type_class && !c->genexpr)
    {
        xxbyte_python_object doc;
        xxbyte_python_object_desc d;
        if (!c->view.metadata.const_count
            || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &doc) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, doc, &d) != XXBYTE_STATUS_OK
            || (d.kind != XXBYTE_PYTHON_OBJECT_NONE && d.kind != XXBYTE_PYTHON_OBJECT_STR)
            /* A lambda prints no docstring: only None reproduces its slot. */
            || (d.kind == XXBYTE_PYTHON_OBJECT_STR && name[0] == '<'))
        {
            py_reason(c->result, NULL, "late-folded return has an unrepresentable function docstring slot");
            return NULL;
        }
    }
    py_expr *test = py_new_expr(s, PE_NAME), *unused = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_CONDITIONAL);
    if (!test || !unused || !e) return NULL;
    test->text = "True"; test->flags = 1;
    unused->text = "None"; unused->flags = 1;
    e->a = test; e->b = value; e->c = unused;
    e->flags = PY_TABLE_FOLD; e->arg = 1;
    return e;
}

/* Before 3.12 the compiler keeps constants visited by its late optimizer.
 * A constant conditional expression visits its test and its selected arm,
 * then folds to exactly that arm's instructions. This supplies a generic,
 * effect-free spelling for retained scalar allocation history. */
static bool seed_truth(py_source *s, xxbyte_python_object object, bool *truth)
{
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_NONE || d.kind == XXBYTE_PYTHON_OBJECT_FALSE) { *truth = false; return true; }
    if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE) { *truth = true; return true; }
    if ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
        && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)) { *truth = d.int64_value != 0; return true; }
    return false;
}
py_expr *py_tables_discarded_constant(py_source *s, py_code *c, py_expr *value)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc literal, doc;
    /* The existing printer already uses a constant f-string for an initial
     * string expression in a function whose reserved doc slot is None. */
    if (c != s->codes + s->root && !c->class_body && c->first && c->first->a == value
        && xxbyte_python_object_info(s->file, value->object, &literal) == XXBYTE_STATUS_OK
        && literal.kind == XXBYTE_PYTHON_OBJECT_STR
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &doc) == XXBYTE_STATUS_OK && doc.kind == XXBYTE_PYTHON_OBJECT_NONE)
        return value;
    bool truth;
    if (!seed_truth(s, value->object, &truth))
    {
        py_reason(c->result, NULL, "discarded constant statement has no proven folded source spelling");
        return NULL;
    }
    if (truth && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12))
    {
        /* 3.12/3.13 elide a trailing truthy constant expression, but a
         * self boolean fold keeps its LOAD_CONST/POP_TOP without adding a
         * test slot or another constant. */
        py_expr *left = py_constant(s, value->object), *right = py_constant(s, value->object);
        py_expr *fold = py_new_expr(s, PE_BOOL);
        if (!left || !right || !fold) return NULL;
        fold->a = left; fold->b = right; fold->text = "and";
        return fold;
    }
    /* A bare literal statement is elided. A folded conditional retains its
     * selected LOAD_CONST/POP_TOP on 3.10/3.11 and for false scalar tests on
     * 3.12/3.13. Reusing the same literal in all three positions preserves
     * the already-proven pool order and introduces no retained test slot. */
    py_expr *test = py_constant(s, value->object), *unused = py_constant(s, value->object);
    py_expr *fold = py_new_expr(s, PE_CONDITIONAL);
    if (!test || !unused || !fold) return NULL;
    fold->a = test; fold->b = truth ? value : unused; fold->c = truth ? unused : value;
    fold->flags = PY_TABLE_FOLD; fold->arg = truth ? 1u : 0u;
    return fold;
}
static bool seedable(py_source *s, py_code *c, uint32_t slot)
{
    /* Since 3.12 a constant condition is folded before table allocation.
     * Spelling a missing slot with a conditional cannot retain it. */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 11)) return false;
    xxbyte_python_object object;
    bool truth;
    xxbyte_python_object_desc desc;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &desc) != XXBYTE_STATUS_OK) return false;
    if (!seed_truth(s, object, &truth))
    {
        if (desc.kind != XXBYTE_PYTHON_OBJECT_STR || !slot) return false;
        xxbyte_python_object prior;
        xxbyte_python_object_desc pd;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot - 1, &prior) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, prior, &pd) != XXBYTE_STATUS_OK
            || (pd.kind != XXBYTE_PYTHON_OBJECT_TRUE && pd.kind != XXBYTE_PYTHON_OBJECT_FALSE)) return false;
    }
    if (c->table_seeds) { c->table_seeds[slot] = 1; return true; }
    /* Existing scope padding has its own constant-allocation contract.
     * Do not mix it with this literal-only proof. */
    uint32_t parameters = (uint32_t)c->view.metadata.argcount + (uint32_t)c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4) ? 1u : 0u) + ((c->view.metadata.flags & 8) ? 1u : 0u);
    if (!c->kinds || parameters > c->view.metadata.fast_count) return false;
    for (uint32_t local = parameters; local < c->view.metadata.fast_count; local++)
    {
        if (!(c->kinds[local] & 32) || (c->kinds[local] & 128)) continue;
        bool bound = false;
        for (size_t pc = 0; pc < c->norm.count; pc++)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *p = c->norm.ops + pc;
            if (p->arg == local && (p->id == OP(STORE_FAST) || p->id == OP(DELETE_FAST)
                || p->id == OP(STORE_DEREF) || p->id == OP(DELETE_DEREF))) bound = true;
        }
        if (!bound) return false;
    }
    if (!c->table_seeds)
    {
        size_t count = (size_t)c->view.metadata.const_count + 1;
        if (count > s->work) return false;
        s->work -= count;
        c->table_seeds = (uint8_t *)xdc_arena_alloc(&s->arena, count);
        if (!c->table_seeds) return false;
        memset(c->table_seeds, 0, count);
    }
    c->table_seeds[slot] = 1;
    return true;
}
bool py_tables_bridge(py_source *s, py_code *c, py_expr *e, const uint8_t *seen)
{
    if (!c->table_seeds || !seen || e->kind != PE_CONST) return true;
    uint32_t slots[32], count = 0;
    bool present = false, preceding = true;
    for (uint32_t i = 0; i < c->view.metadata.const_count; i++)
    {
        xxbyte_python_object object;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK) return false;
        present |= object == e->object;
        if (!seen[i])
        {
            if (object == e->object) { preceding = false; continue; }
            if (preceding && c->table_seeds[i])
            {
                if (count == 32)
                {
                    py_reason(c->result, NULL, "folded literal history exceeds 32 retained constants");
                    return false;
                }
                slots[count++] = i;
            }
            else preceding = false;
        }
    }
    if (!present || !count) return true;
    if (!py_table_literal_bridge(s, c, e)) return false;
    py_expr *live = py_new_expr(s, PE_CONST);
    if (!live) return false;
    uint32_t identity = live->identity;
    *live = *e; live->identity = identity;
    for (uint32_t i = count; i; i--)
    {
        xxbyte_python_object object;
        bool truth;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slots[i - 1], &object) != XXBYTE_STATUS_OK
            || !seed_truth(s, object, &truth)) return false;
        py_expr *test = py_constant(s, object), *unused = py_constant(s, object), *fold = py_new_expr(s, PE_CONDITIONAL);
        if (!test || !unused || !fold) return false;
        fold->a = test; fold->b = truth ? live : unused; fold->c = truth ? unused : live;
        fold->flags = PY_TABLE_FOLD; fold->arg = truth ? 1u : 0u;
        live = fold;
    }
    identity = e->identity;
    uint32_t first_op = e->first_op;
    *e = *live; e->identity = identity; e->first_op = first_op;
    return true;
}
bool py_tables_complete(py_source *s, const py_code *c, const uint8_t *seen)
{
    if (!c->table_seeds) return true;
    if (!seen) return false;
    if (!py_r4_tables(s, c)) return false;
    for (uint32_t i = 0; i < c->view.metadata.const_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->table_seeds[i] && !seen[i])
        {
            py_reason(c->result, NULL, "retained scalar constant has no folded source allocation site");
            return false;
        }
    }
    return true;
}
