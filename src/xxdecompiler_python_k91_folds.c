/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* K91: 3.14 constants folded after code generation, without a retained operand.
 *
 * The 3.14 compiler generates the operands of "'-' * 40", "1 << 16" or
 * "1 / 3" as constants, folds the operation in the flow graph, appends the
 * result to the pool and removes the operands that are no longer used (slot
 * zero is always kept). The result therefore sits after every generated
 * constant. A printed literal would be generated in place, so the recovered
 * source needs an operation that folds to exactly the pool value.
 *
 * K68 recovers a suffix derived from one retained seed. This retry covers
 * the remaining suffixes: each late slot gets a single folded operation
 * whose operands are small integers, pool constants, or new string, bytes
 * or float literals that are no pool value. The unchanged table proof (scopes.c with the K68
 * pool ledger) must accept the generation and folding order; the original
 * instructions are never touched. */
#include "xxdecompiler_python_k91.h"
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_k68.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_releases.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define EDIT_CAP 64u
#define TEXT_CAP 1024u
enum { BIN_ADD = 0, BIN_LSHIFT = 3, BIN_MUL = 5, BIN_DIV = 11 };
typedef struct fold_edit { py_expr *expression; py_expr saved; } fold_edit;
typedef struct fold_retry
{
    py_source *s;
    py_code *c;
    fold_edit edits[EDIT_CAP];
    unsigned count;
    xxbyte_python_object result;
    py_expr *value;
    uint32_t slot;
    bool seeded;
} fold_retry;
static bool tick(fold_retry *r)
{
    if (!r->s->work) return false;
    --r->s->work;
    return true;
}
static bool pool_object(fold_retry *r, uint32_t slot, xxbyte_python_object *object, xxbyte_python_object_desc *d)
{
    return tick(r) && xxbyte_python_object_child(r->s->file, r->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(r->s->file, *object, d) == XXBYTE_STATUS_OK;
}
static bool is_int(const xxbyte_python_object_desc *d)
{
    return (d->kind == XXBYTE_PYTHON_OBJECT_INT || d->kind == XXBYTE_PYTHON_OBJECT_LONG) && (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64);
}
/* An integer operand: the pool constant of that value, else a new literal. */
static py_expr *number(fold_retry *r, uint64_t n)
{
    if (n > UINT32_MAX) return NULL;
    for (uint32_t j = 0; j < r->c->view.metadata.const_count; ++j)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!pool_object(r, j, &object, &d)) return NULL;
        if (is_int(&d) && d.int64_value >= 0 && (uint64_t)d.int64_value == n) return py_constant(r->s, object);
    }
    py_expr *e = py_new_expr(r->s, PE_SMALL_INT);
    if (e) e->arg = (uint32_t)n;
    return e;
}
static py_expr *binary(fold_retry *r, uint32_t op, py_expr *a, py_expr *b)
{
    py_expr *e = py_new_expr(r->s, PE_BINARY);
    if (!e || !a || !b) return NULL;
    e->arg = op; e->a = a; e->b = b;
    return e;
}
static bool plain_text(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        if (p[i] >= 0x7f || (p[i] < 0x20 && p[i] != '\n' && p[i] != '\t')) return false;
    return true;
}
/* A string operand: the pool constant with these bytes, else a new literal. */
static py_expr *piece(fold_retry *r, const uint8_t *p, size_t n, bool bytes)
{
    if (!n || n > TEXT_CAP || (!bytes && !plain_text(p, n))) return NULL;
    for (uint32_t j = 0; j < r->c->view.metadata.const_count; ++j)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        const uint8_t *q;
        if (!pool_object(r, j, &object, &d)) return NULL;
        if (d.kind != (bytes ? XXBYTE_PYTHON_OBJECT_BYTES : XXBYTE_PYTHON_OBJECT_STR) || d.count != n) continue;
        if (xxbyte_python_string_bytes(r->s->file, object, 0, n, &q) != XXBYTE_STATUS_OK) return NULL;
        if (!memcmp(p, q, n)) return py_constant(r->s, object);
    }
    char *text = (char *)xdc_arena_alloc(&r->s->arena, n * 4 + 4);
    py_expr *e = py_new_expr(r->s, PE_K91_LITERAL);
    if (!text || !e) return NULL;
    size_t at = 0;
    if (bytes) text[at++] = 'b';
    text[at++] = '\'';
    for (size_t i = 0; i < n; ++i)
    {
        if (bytes && (p[i] < 0x20 || p[i] >= 0x7f))
        {
            static const char hex[] = "0123456789abcdef";
            text[at++] = '\\'; text[at++] = 'x'; text[at++] = hex[p[i] >> 4]; text[at++] = hex[p[i] & 15];
        }
        else if (p[i] == '\n') { text[at++] = '\\'; text[at++] = 'n'; }
        else if (p[i] == '\t') { text[at++] = '\\'; text[at++] = 't'; }
        else
        {
            if (p[i] == '\'' || p[i] == '\\') text[at++] = '\\';
            text[at++] = (char)p[i];
        }
    }
    text[at++] = '\'';
    text[at] = 0;
    e->text = text;
    return e;
}
/* Position of the single set bit of a positive integer below 2**128. */
static uint32_t power(fold_retry *r, xxbyte_python_object object, const xxbyte_python_object_desc *d)
{
    if (d->kind != XXBYTE_PYTHON_OBJECT_INT && d->kind != XXBYTE_PYTHON_OBJECT_LONG) return UINT32_MAX;
    if (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
    {
        if (d->int64_value <= 0) return UINT32_MAX;
        uint64_t n = (uint64_t)d->int64_value;
        if (n & (n - 1)) return UINT32_MAX;
        uint32_t bit = 0;
        while (n > 1) { n >>= 1; ++bit; }
        return bit;
    }
    uint16_t digits[9]; size_t count = 0; int negative = 0;
    if (xxbyte_python_long_digits(r->s->file, object, 0, digits, 9, &count, &negative) != XXBYTE_STATUS_OK
        || negative || !count || count > 9) return UINT32_MAX;
    uint32_t bit = UINT32_MAX;
    for (size_t j = 0; j < count; ++j)
    {
        uint32_t n = digits[j], shift = 0;
        if (!n) continue;
        if ((n & (n - 1)) || bit != UINT32_MAX) return UINT32_MAX;
        while (n > 1) { n >>= 1; ++shift; }
        bit = (uint32_t)j * 15u + shift;
    }
    return bit < 128 ? bit : UINT32_MAX;
}
/* One folded operation for the late pool value. With seeded, the first
 * operand is the value of slot zero where that is possible. */
static bool candidate(fold_retry *r, uint32_t slot)
{
    xxbyte_python_object first;
    xxbyte_python_object_desc d, f;
    r->value = NULL;
    r->slot = slot;
    if (!pool_object(r, slot, &r->result, &d) || !pool_object(r, 0, &first, &f)) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
    {
        uint32_t bit = power(r, r->result, &d);
        uint64_t seed = r->seeded && is_int(&f) && f.int64_value > 0 && f.int64_value <= UINT32_MAX ? (uint64_t)f.int64_value : 0;
        if (is_int(&d) && d.int64_value > 255 && seed)
        {
            uint64_t value = (uint64_t)d.int64_value;
            uint32_t shift = 0;
            while (shift < 63 && (seed << shift) < value && ((seed << shift) >> shift) == seed) ++shift;
            if (shift && shift < 63 && (seed << shift) == value) r->value = binary(r, BIN_LSHIFT, number(r, seed), number(r, shift));
            else if (seed > 1 && value % seed == 0 && value / seed <= UINT32_MAX) r->value = binary(r, BIN_MUL, number(r, seed), number(r, value / seed));
            else if (value > seed && value - seed <= UINT32_MAX) r->value = binary(r, BIN_ADD, number(r, seed), number(r, value - seed));
        }
        else if (r->seeded) return false;
        else if (bit != UINT32_MAX && bit >= 8) r->value = binary(r, BIN_LSHIFT, number(r, 1), number(r, bit));
        else if (is_int(&d) && d.int64_value > 255)
        {
            uint64_t value = (uint64_t)d.int64_value, odd = value;
            uint32_t shift = 0;
            while (!(odd & 1)) odd >>= 1, ++shift;
            if (odd < 256 && shift >= 8) r->value = binary(r, BIN_LSHIFT, number(r, odd), number(r, shift));
            else if (value - 1 <= UINT32_MAX) r->value = binary(r, BIN_ADD, number(r, value - 1), number(r, 1));
        }
        return r->value != NULL;
    }
    if (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT))
    {
        /* p / q on small integers is exact IEEE division, as in the compiler. */
        double value = d.real;
        if (!(value > 0.0)) return false;
        uint32_t want = r->seeded && is_int(&f) && f.int64_value > 0 && f.int64_value < 256 ? (uint32_t)f.int64_value : 0;
        if (r->seeded && !want) return false;
        for (uint32_t q = 1; q < 256; ++q)
        {
            double p = value * (double)q;
            uint32_t n = (uint32_t)p;
            double check;
            if (!(p >= 1.0) || p > 255.0 || (double)n != p) continue;
            check = (double)n / (double)q;
            if (memcmp(&check, &value, sizeof(value)) || (want && n != want)) continue;
            r->value = binary(r, BIN_DIV, number(r, n), number(r, q));
            return r->value != NULL;
        }
        /* (2 * value) / 2 is exact away from the overflow and subnormal ranges. */
        double twice = value * 2.0, half = twice / 2.0;
        char buffer[40];
        if (r->seeded || value < 1e-300 || value > 1e300 || memcmp(&half, &value, sizeof(value))) return false;
        int length = snprintf(buffer, sizeof(buffer), "%.17g", twice);
        double parsed = 0.0;
        if (length <= 0 || length > 30 || sscanf(buffer, "%lf", &parsed) != 1 || memcmp(&parsed, &twice, sizeof(twice))) return false;
        if (!strchr(buffer, '.') && !strchr(buffer, 'e')) { buffer[length++] = '.'; buffer[length++] = '0'; buffer[length] = 0; }
        for (uint32_t j = 0; j < r->c->view.metadata.const_count; ++j)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc o;
            if (!pool_object(r, j, &object, &o)) return false;
            if (o.kind == XXBYTE_PYTHON_OBJECT_FLOAT && (o.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && !memcmp(&o.real, &twice, sizeof(twice)))
                return false;
        }
        char *text = (char *)xdc_arena_alloc(&r->s->arena, (size_t)length + 1);
        py_expr *e = py_new_expr(r->s, PE_K91_LITERAL);
        if (!text || !e) return false;
        memcpy(text, buffer, (size_t)length + 1);
        e->text = text;
        r->value = binary(r, BIN_DIV, e, number(r, 2));
        return r->value != NULL;
    }
    if ((d.kind == XXBYTE_PYTHON_OBJECT_STR || d.kind == XXBYTE_PYTHON_OBJECT_BYTES) && d.count >= 2 && d.count <= TEXT_CAP)
    {
        bool bytes = d.kind == XXBYTE_PYTHON_OBJECT_BYTES;
        const uint8_t *p, *q = NULL;
        size_t n = d.count, unit = 0;
        if (xxbyte_python_string_bytes(r->s->file, r->result, 0, n, &p) != XXBYTE_STATUS_OK || (!bytes && !plain_text(p, n))) return false;
        if (r->seeded)
        {
            if (f.kind != d.kind || !f.count || f.count >= n
                || xxbyte_python_string_bytes(r->s->file, first, 0, f.count, &q) != XXBYTE_STATUS_OK || memcmp(p, q, f.count)) return false;
            unit = f.count;
        }
        else
        {
            unit = 1;
            for (size_t i = 1; i < n && unit; ++i) if (p[i] != p[0]) unit = 0;
            if (!unit) unit = n / 2;
        }
        bool repeated = n % unit == 0;
        for (size_t i = unit; i < n && repeated; ++i) repeated = p[i] == p[i % unit];
        if (repeated && n / unit >= 2 && (unit == 1 || r->seeded)) r->value = binary(r, BIN_MUL, piece(r, p, unit, bytes), number(r, n / unit));
        else r->value = binary(r, BIN_ADD, piece(r, p, unit, bytes), piece(r, p + unit, n - unit, bytes));
        return r->value != NULL;
    }
    return false;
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
        /* Every use owns its operation nodes. */
        if (!r->value && !candidate(r, r->slot)) return false;
        r->edits[r->count++] = (fold_edit){e, *e};
        e->kind = PE_FOLDED314; e->a = r->value; e->flags = PY_K59_FOLDED;
        r->value = NULL;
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
static void restore(fold_retry *r)
{
    while (r->count) { fold_edit *e = r->edits + --r->count; *e->expression = e->saved; }
}
bool py_k91_fold_tables(py_source *s, py_code *c, bool (*proof)(py_source *, py_code *, bool, bool))
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->release314 || c->class_body || c->result->reason[0]
        || (c->norm.generator && !c->genexpr) || (c->view.metadata.flags & (0x80u | 0x200u))
        || c->view.metadata.const_count < 2 || c->view.metadata.const_count > 256 || c->norm.count > 32768) return false;
    /* The failure of the plain traversal names the slot generated too early. */
    if (proof(s, c, false, false)) return true;
    if (c->result->reason[0] || c->table_failure != 1 || c->table_expected >= c->table_actual
        || c->table_actual >= c->view.metadata.const_count) return false;
    uint32_t count = c->view.metadata.const_count, first_late = c->table_actual;
    fold_retry *r = xdc_arena_alloc(&s->arena, sizeof(*r));
    uint8_t *saved = c->late_constants, *late = xdc_arena_alloc(&s->arena, count);
    if (!r || !late || count - first_late > 32) return false;
    memset(r, 0, sizeof(*r)); r->s = s; r->c = c;
    /* Cheap test of the first slot before any whole-input proof. */
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (!pool_object(r, first_late, &object, &d)
        || (d.kind != XXBYTE_PYTHON_OBJECT_INT && d.kind != XXBYTE_PYTHON_OBJECT_LONG && d.kind != XXBYTE_PYTHON_OBJECT_FLOAT
            && d.kind != XXBYTE_PYTHON_OBJECT_STR && d.kind != XXBYTE_PYTHON_OBJECT_BYTES)
        || !py_k59_original(s, c) || !py_input_proof(s, c) || !py_k59_constants(s, c)) return false;
    bool ok = false;
    /* Slot zero as first operand (0), new operands (1); then one earlier start
     * of the suffix when the proof names an earlier folded slot. */
    for (unsigned attempt = 0; attempt < 6 && !ok && s->work && s->arena.status == XXDECOMPILER_OK; ++attempt)
    {
        r->seeded = !(attempt & 1);
        if (saved) memcpy(late, saved, count);
        else memset(late, 0, count);
        c->late_constants = late;
        bool complete = true, any = false;
        for (uint32_t slot = first_late; complete && slot < count; ++slot)
        {
            unsigned previous = r->count;
            if (late[slot]) continue; /* An intrinsic fold recovered earlier. */
            /* Folded tuples, sets and negations are appended as well; the
             * table proof generates their parts in place. */
            if (!pool_object(r, slot, &object, &d)) { complete = false; break; }
            if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || py314_negative(s, object)) continue;
            bool seeded = r->seeded;
            if (!candidate(r, slot))
            {
                /* Only the first folded operation can start with slot zero. */
                r->seeded = false;
                if (!seeded || !candidate(r, slot)) complete = false;
            }
            if (complete && (!suite(r, c->first, 0) || !expression(r, c->return_value, 0) || previous == r->count)) complete = false;
            r->seeded = seeded;
            if (complete) late[slot] = 2, any = true; /* scopes.c also proves the appended suffix order. */
        }
        if (complete && any) ok = proof(s, c, false, false);
        if (ok) break;
        restore(r);
        c->late_constants = saved;
        if (c->result->reason[0]) break;
        if ((attempt & 1) && complete && any)
        {
            if (c->table_failure != 1 || c->table_actual >= first_late || c->table_expected >= c->table_actual
                || count - c->table_actual > 32) break;
            first_late = c->table_actual;
        }
        else if ((attempt & 1)) break;
    }
    return ok;
}
