/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_allocation.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define FOLD_CAP 64u

typedef struct fold_edit { py_expr *expression; py_expr saved; } fold_edit;
typedef struct fold_retry
{
    py_source *s;
    py_code *c;
    fold_edit *edits;
    unsigned count;
    xxbyte_python_object result;
    uint32_t operand;
} fold_retry;
static bool tick(fold_retry *r)
{
    if (!r->s->work) return false;
    --r->s->work;
    return true;
}
static bool expression(fold_retry *r, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth >= 64 || !tick(r)) return false;
    if (e->kind == PE_CONST && e->object == r->result && !e->flags)
    {
        if (r->count == FOLD_CAP) return false;
        py_expr *number = py_new_expr(r->s, PE_SMALL_INT), *negative = py_new_expr(r->s, PE_UNARY),
            *invert = py_new_expr(r->s, PE_UNARY);
        if (!number || !negative || !invert) return false;
        number->arg = r->operand;
        negative->a = number; negative->text = "-";
        invert->a = negative; invert->text = "~";
        r->edits[r->count++] = (fold_edit){e, *e};
        e->kind = PE_FOLDED314; e->a = invert; e->flags = PY_K59_FOLDED;
        return true;
    }
    /* Implicit child bodies and creation/signature protocols retain their
     * own allocation proof. Only ordinary value expressions are changed. */
    if (e->kind == PE_FUNCTION || e->kind == PE_CLASS || e->kind == PE_COMPREHENSION
        || e->kind == PE_FOLDED314 || e->kind == PE_ANNOTATION) return true;
    if (!expression(r, e->a, depth + 1) || !expression(r, e->b, depth + 1)
        || !expression(r, e->c, depth + 1)) return false;
    if (e->items)
        for (size_t j = 0; j < e->count; ++j)
            if (!expression(r, e->items[j], depth + 1)) return false;
    return true;
}
static bool suite(fold_retry *r, py_stmt *st, unsigned depth)
{
    if (depth >= 64) return false;
    for (; st; st = st->next)
    {
        if (!tick(r)) return false;
        if (st->kind == PS_MATCH || st->kind == PS_CASE) return false;
        if (st->kind == PS_DEF || st->kind == PS_TYPE_ALIAS || st->kind == PS_ANNOTATE) continue;
        if (!expression(r, st->a, depth + 1) || !expression(r, st->b, depth + 1)
            || !expression(r, st->c, depth + 1) || !suite(r, st->body, depth + 1)
            || !suite(r, st->orelse, depth + 1)) return false;
    }
    return true;
}
/* Source ~( -(value + 1) ) folds to value with exact integer arithmetic.
 * Neither intermediate is allowed to be another retained table entry.
 * Its magnitude is at most 32 bits, below the compiler folding limit. */
static bool candidate(fold_retry *r, uint32_t slot)
{
    xxbyte_python_object_desc d;
    if (slot >= r->c->view.metadata.const_count || (r->c->late_constants && r->c->late_constants[slot])
        || xxbyte_python_object_child(r->s->file, r->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &r->result) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(r->s->file, r->result, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_INT && d.kind != XXBYTE_PYTHON_OBJECT_LONG)
        || !(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || d.int64_value <= 255 || d.int64_value >= UINT32_MAX) return false;
    r->operand = (uint32_t)d.int64_value + 1u;
    for (uint32_t j = 0; j < r->c->view.metadata.const_count; ++j)
    {
        xxbyte_python_object object;
        if (!tick(r) || xxbyte_python_object_child(r->s->file, r->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(r->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
            && (d.int64_value == r->operand || d.int64_value == -(int64_t)r->operand)) return false;
    }
    return true;
}
bool py_k59_fold_tables(py_source *s, py_code *c, bool (*proof)(py_source *, py_code *, bool, bool))
{
    if (!s || !c || c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->exception_count || c->view.exception_table_size
        || c->cleanups || c->tries || c->class_body || c->norm.generator || !c->release314
        || c->result->reason[0] || c->table_failure != 1 || c->table_expected >= c->table_actual
        || c->view.metadata.const_count > 256 || !py_input_proof(s, c) || !py_k59_original(s, c) || !py_k59_constants(s, c)) return false;
    fold_retry r = {0}; r.s = s; r.c = c;
    r.edits = (fold_edit *)xdc_arena_alloc(&s->arena, FOLD_CAP * sizeof(*r.edits));
    uint8_t *saved = c->late_constants;
    uint8_t *late = (uint8_t *)xdc_arena_alloc(&s->arena, c->view.metadata.const_count);
    if (!r.edits || !late) return false;
    if (saved) memcpy(late, saved, c->view.metadata.const_count);
    else memset(late, 0, c->view.metadata.const_count);
    c->late_constants = late;
    bool ok = false;
    for (unsigned attempt = 0; attempt < 32 && !ok; ++attempt)
    {
        uint32_t slot = c->table_actual;
        unsigned before = r.count;
        if (c->table_failure != 1 || c->table_expected >= slot || !candidate(&r, slot)) break;
        if (!suite(&r, c->first, 0) || !expression(&r, c->return_value, 0) || r.count == before) break;
        late[slot] = 3; /* Scalar recipe: checked by the K68 allocation ledger. */
        ok = proof(s, c, false, false);
        if (c->result->reason[0] || s->arena.status != XXDECOMPILER_OK || !s->work) break;
    }
    if (!ok)
    {
        while (r.count)
        {
            fold_edit *e = r.edits + --r.count;
            *e->expression = e->saved;
        }
        c->late_constants = saved;
    }
    return ok;
}
