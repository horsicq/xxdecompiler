/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static py_expr *inverse(py_source *s, py_expr *test)
{
    if (test && test->kind == PE_UNARY && test->text && !strcmp(test->text, "not ")) return test->a;
    py_expr *e = py_new_expr(s, PE_UNARY);
    if (e) { e->text = "not "; e->a = test; if (test) e->first_op = test->first_op; }
    return e;
}
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
/* The assertion test is the negated raise guard. Cancelling an explicit
 * not and exchanging and/or keeps every operand's jump; a leaf needing a new
 * not is reported, because older compilers fold or keep that not differently. */
static py_expr *negated(py_source *s, py_expr *test, unsigned depth, bool *wrapped)
{
    if (!test || depth > 64) return NULL;
    if (test->kind == PE_UNARY && test->text && !strcmp(test->text, "not ")) return test->a;
    if (test->kind == PE_BOOL && !(test->flags & 16) && test->text
        && (!strcmp(test->text, "and") || !strcmp(test->text, "or")))
    {
        py_expr *a = negated(s, test->a, depth + 1, wrapped), *b = negated(s, test->b, depth + 1, wrapped);
        py_expr *e = a && b ? py_new_expr(s, PE_BOOL) : NULL;
        if (!e) return NULL;
        *e = *test; /* Keep the identity that owns the region's jumps. */
        e->text = strcmp(test->text, "and") ? "and" : "or";
        e->a = a;
        e->b = b;
        return e;
    }
    *wrapped = true;
    return inverse(s, test);
}
/* 3.7 and 3.8 emit a line-table entry at the beginning of a separate raise
 * statement, even with zero line delta in a one-line suite. Preserve that
 * statement under -O. A compiler-generated assertion shares the test line. */
bool py_legacy_explicit_raise(py_source *s, const py_code *c, const py_op *load)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 7) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8)
        || !(c->view.metadata.flags & 1u)) return false;
    size_t address = 0;
    for (size_t i = 0; i + 1 < c->view.line_table_size; i += 2)
    {
        if (!tick(s)) return true;
        address += c->view.line_table[i];
        if (address >= load->offset) return address == load->offset;
    }
    return !c->view.line_table_size;
}
static bool statements(py_source *s, py_code *c, py_stmt *first, unsigned depth)
{
    if (depth > 64) return false;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!tick(s) || !statements(s, c, st->body, depth + 1) || !statements(s, c, st->orelse, depth + 1)
            || !statements(s, c, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!tick(s) || !statements(s, c, h->body, depth + 1)) return false;
        if (st->kind != PS_IF || !st->body || st->body->next) continue;
        if (st->orelse && (c->view.mode < XXBYTE_PYTHON_MODE(3, 7)
                || st->orelse->kind != PS_PASS || st->orelse->next)) continue;
        py_stmt *body = st->body;
        if (body->kind == PS_RAISE && !body->b)
        {
            py_expr *call = body->a, *error = call, *message = NULL;
            if (call && call->kind == PE_CALL)
            {
                if (call->count != 1 || !call->items || !call->items[0] || call->items[0]->kind == PE_STAR || call->items[0]->kind == PE_DSTAR) continue;
                error = call->a;
                message = call->items[0];
            }
            if (!error || error->kind != PE_NAME || !error->text || strcmp(error->text, "AssertionError")
                || error->first_op >= c->norm.count || c->norm.ops[error->first_op].raw.id != OP(LOAD_GLOBAL)) continue;
            if (py_legacy_explicit_raise(s, c, c->norm.ops + error->first_op)) continue;
            size_t raise = SIZE_MAX;
            for (size_t i = 0; i < c->norm.count; i++)
            {
                if (!tick(s)) return false;
                if (c->owners[i] == body->identity && c->norm.ops[i].id == OP(RAISE_VARARGS) && c->norm.ops[i].arg == 1) { raise = i; break; }
            }
            if (raise == SIZE_MAX || (!message && error->first_op + 1 != raise)
                || (message && (!raise || c->norm.ops[raise - 1].raw.id != OP(CALL_FUNCTION) || c->norm.ops[raise - 1].raw_arg != 1))) continue;
            /* A separate raise has its own line entry, checked above.
             * An assertion has no else suite to own a trailing dead jump. */
            if (st->orelse)
            {
                py_reason(c->result, c->norm.ops + raise, "legacy assertion cannot own an empty else jump");
                return false;
            }
            bool wrapped = false;
            py_expr *test = negated(s, st->a, 0, &wrapped);
            if (!test) return false;
            py_expr *guard = NULL;
            if (wrapped && st->a->kind == PE_BOOL && !(st->a->flags & 16) && st->a->text && !strcmp(st->a->text, "and"))
            {
                /* if guard and not test: raise is if guard: assert test, the
                 * same jumps on every release, including a 3.6 value not. */
                bool inner = false;
                py_expr *right = negated(s, st->a->b, 0, &inner);
                if (!right) return false;
                if (!inner) { guard = st->a->a; test = right; wrapped = false; }
            }
            /* 3.7+ compiles a negated Boolean test as jumps; there the whole
             * guard may be negated. 3.6 keeps that not as a value operation. */
            if (wrapped && c->view.mode >= XXBYTE_PYTHON_MODE(3, 7)) test = inverse(s, st->a);
            else if (wrapped) continue;
            if (!test) return false;
            c->norm.ops[error->first_op].id = OP(LOAD_ASSERTION_ERROR);
            if (guard)
            {
                body->kind = PS_ASSERT;
                body->a = test;
                body->b = message;
                body->flags = 0;
                st->a = guard;
                for (size_t i = 0; i < c->norm.count; i++)
                {
                    if (!tick(s)) return false;
                    if (c->owners[i] == call->identity || c->owners[i] == error->identity) c->owners[i] = body->identity;
                }
                continue;
            }
            st->kind = PS_ASSERT;
            st->a = test;
            st->b = message;
            st->body = NULL;
            st->flags = 0;
            for (size_t i = 0; i < c->norm.count; i++)
            {
                if (!tick(s)) return false;
                if (c->owners[i] == body->identity || c->owners[i] == call->identity || c->owners[i] == error->identity) c->owners[i] = st->identity;
            }
        }
    }
    return true;
}
bool py_legacy_assert_finish(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8)) return true;
    if (statements(s, c, c->first, 0)) return true;
    py_reason(c->result, NULL, "legacy assertion Boolean-region proof exceeds its work/depth limit");
    return false;
}
