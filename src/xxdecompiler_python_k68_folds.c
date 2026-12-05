/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k68.h"
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define EDIT_CAP 64u
typedef struct fold_edit { py_expr *expression; py_expr saved; } fold_edit;
typedef struct fold_retry
{
    py_source *s;
    py_code *c;
    fold_edit edits[EDIT_CAP];
    unsigned count;
    xxbyte_python_object result, seed;
    uint32_t operand, kind;
} fold_retry;
static bool tick(fold_retry *r)
{
    if (!r->s->work) return false;
    --r->s->work;
    return true;
}
static uint32_t power(uint64_t n)
{
    if (!n || (n & (n - 1))) return UINT32_MAX;
    uint32_t exponent = 0;
    while (n > 1) { n >>= 1; ++exponent; }
    return exponent;
}
static bool positive(const xxbyte_python_object_desc *d, uint64_t *value)
{
    if ((d->kind != XXBYTE_PYTHON_OBJECT_INT && d->kind != XXBYTE_PYTHON_OBJECT_LONG)
        || !(d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || d->int64_value <= 0) return false;
    *value = (uint64_t)d->int64_value;
    return true;
}
static bool operands(fold_retry *r, uint32_t first_late)
{
    /* A generated operand must not prematurely retain another late result.
     * The power-minus-one intermediate is itself folded and has the same
     * constant-cache constraint. All arithmetic here fits unsigned 64 bits. */
    for (uint32_t j = first_late; j < r->c->view.metadata.const_count; ++j)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!tick(r) || xxbyte_python_object_child(r->s->file, r->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(r->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        uint64_t n;
        if (positive(&d, &n) && (n == r->operand || (r->kind == 8 && n == (UINT64_C(1) << r->operand)))) return false;
    }
    return true;
}
static bool candidate(fold_retry *r, uint32_t before, uint32_t after)
{
    xxbyte_python_object_desc a, b;
    uint64_t seed, value;
    if (before >= after || after >= r->c->view.metadata.const_count || r->c->late_constants[after]
        || xxbyte_python_object_child(r->s->file, r->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], before, &r->seed) != XXBYTE_STATUS_OK
        || xxbyte_python_object_child(r->s->file, r->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], after, &r->result) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(r->s->file, r->seed, &a) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(r->s->file, r->result, &b) != XXBYTE_STATUS_OK) return false;
    if (positive(&a, &seed) && seed <= UINT32_MAX && positive(&b, &value) && value > 255)
    {
        if (seed == 1 && power(value) != UINT32_MAX && power(value))
            r->kind = 3, r->operand = power(value);
        else if (seed == 2 && power(value + 1) != UINT32_MAX && power(value + 1))
            r->kind = 8, r->operand = power(value + 1);
        else if (value > seed && value % seed == 0 && value / seed <= UINT32_MAX)
            r->kind = 5, r->operand = (uint32_t)(value / seed);
        else return false;
        return true;
    }
    if (a.kind != XXBYTE_PYTHON_OBJECT_STR || b.kind != XXBYTE_PYTHON_OBJECT_STR || !a.count
        || b.count <= a.count || b.count > 4096 || b.count % a.count || b.count > r->s->work) return false;
    r->s->work -= b.count;
    const uint8_t *left, *right;
    if (xxbyte_python_string_bytes(r->s->file, r->seed, 0, a.count, &left) != XXBYTE_STATUS_OK
        || xxbyte_python_string_bytes(r->s->file, r->result, 0, b.count, &right) != XXBYTE_STATUS_OK) return false;
    for (size_t j = 0; j < b.count; ++j) if (right[j] != left[j % a.count]) return false;
    r->kind = 5; r->operand = (uint32_t)(b.count / a.count);
    return true;
}
static py_expr *number(fold_retry *r, uint32_t n)
{
    py_expr *e = py_new_expr(r->s, PE_SMALL_INT);
    if (e) e->arg = n;
    return e;
}
static py_expr *binary(fold_retry *r, uint32_t op, py_expr *a, py_expr *b)
{
    py_expr *e = py_new_expr(r->s, PE_BINARY);
    if (!e || !a || !b) return NULL;
    e->arg = op; e->a = a; e->b = b;
    return e;
}
static bool expression(fold_retry *r, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth >= 64 || !tick(r)) return false;
    if (e->kind == PE_CONST && e->object == r->result && !e->flags)
    {
        if (r->count == EDIT_CAP || e->first_op >= r->c->norm.count) return false;
        const py_op *p = r->c->norm.ops + e->first_op;
        if (p->id != OP(LOAD_CONST) || p->raw.id != OP(LOAD_CONST) || p->arg != p->raw_arg || p->flags) return false;
        py_expr *value = binary(r, r->kind, py_constant(r->s, r->seed), number(r, r->operand));
        if (r->kind == 8) value = binary(r, 10, value, number(r, 1));
        if (!value) return false;
        r->edits[r->count++] = (fold_edit){e, *e};
        e->kind = PE_FOLDED314; e->a = value; e->flags = PY_K59_FOLDED;
        return true;
    }
    if (e->kind == PE_FUNCTION || e->kind == PE_CLASS || e->kind == PE_COMPREHENSION
        || e->kind == PE_FOLDED314 || e->kind == PE_ANNOTATION) return true;
    if (!expression(r, e->a, depth + 1) || !expression(r, e->b, depth + 1) || !expression(r, e->c, depth + 1)) return false;
    if (e->items)
        for (size_t j = 0; j < e->count; ++j) if (!expression(r, e->items[j], depth + 1)) return false;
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
        if (!expression(r, st->a, depth + 1) || !expression(r, st->b, depth + 1) || !expression(r, st->c, depth + 1)
            || !suite(r, st->body, depth + 1) || !suite(r, st->orelse, depth + 1) || !suite(r, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!expression(r, h->type, depth + 1) || !suite(r, h->body, depth + 1)) return false;
    }
    return true;
}
bool py_k68_fold_tables(py_source *s, py_code *c, bool (*proof)(py_source *, py_code *, bool, bool))
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->release314 || c->class_body || c->result->reason[0]
        || (c->norm.generator && !c->genexpr) || (c->view.metadata.flags & (0x80u | 0x200u))
        || c->table_failure != 1 || c->table_expected >= c->table_actual || c->view.metadata.const_count > 256
        || c->norm.count > 32768) return false;
    fold_retry *r = xdc_arena_alloc(&s->arena, sizeof(*r));
    uint8_t *saved = c->late_constants, *late = xdc_arena_alloc(&s->arena, c->view.metadata.const_count);
    if (!r || !late) return false;
    memset(r, 0, sizeof(*r)); r->s = s; r->c = c;
    if (saved) memcpy(late, saved, c->view.metadata.const_count);
    else memset(late, 0, c->view.metadata.const_count);
    c->late_constants = late;
    /* Reject the overwhelmingly common non-arithmetic shapes before any
     * whole-input proof. No source or instruction is changed by this test. */
    if (!candidate(r, c->table_expected, c->table_actual)
        || !py_k59_original(s, c) || !py_input_proof(s, c) || !py_k59_constants(s, c))
    {
        c->late_constants = saved;
        return false;
    }
    bool ok = false;
    uint32_t seed_slot = c->table_expected, first_late = c->table_actual;
    /* Folding appends its results after every retained generated constant.
     * Recover the complete suffix, rather than silently moving a single
     * folded value behind later literal constants. */
    bool complete = c->view.metadata.const_count - first_late <= 32;
    for (uint32_t slot = first_late; complete && slot < c->view.metadata.const_count; ++slot)
    {
        unsigned previous = r->count;
        if (!candidate(r, seed_slot, slot) || !operands(r, first_late)
            || !suite(r, c->first, 0) || !expression(r, c->return_value, 0) || previous == r->count) complete = false;
        else late[slot] = 2; /* scopes.c also proves the appended suffix order. */
    }
    if (complete) ok = proof(s, c, false, false);
    if (!ok)
    {
        while (r->count) { fold_edit *e = r->edits + --r->count; *e->expression = e->saved; }
        c->late_constants = saved;
    }
    return ok;
}
