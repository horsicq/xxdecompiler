/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_allocation.h"
#include "xxdecompiler_python_precedence.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_values.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define K59_CAP 64u

typedef struct allocation_edit
{
    py_stmt *statement;
    py_stmt saved;
} allocation_edit;
typedef struct allocation_retry
{
    py_source *s;
    py_code *c;
    allocation_edit *edits;
    unsigned count, returns;
} allocation_retry;
static bool charge(allocation_retry *r)
{
    if (!r->s->work) return false;
    --r->s->work;
    return true;
}
static bool save(allocation_retry *r, py_stmt *st)
{
    if (!charge(r) || r->count == K59_CAP) return false;
    r->edits[r->count++] = (allocation_edit){st, *st};
    return true;
}
static bool terminal(allocation_retry *r, const py_stmt *st, unsigned depth)
{
    if (!st || depth >= 64) return false;
    while (st->next)
    {
        if (!charge(r)) return false;
        st = st->next;
    }
    return st->kind == PS_RETURN || st->kind == PS_RAISE
        || (st->kind == PS_IF && terminal(r, st->body, depth + 1) && terminal(r, st->orelse, depth + 1));
}
static bool literal_test(allocation_retry *r, const py_expr *e, unsigned depth)
{
    if (!e || depth >= 64 || !charge(r)) return true;
    if (e->kind == PE_CONST || e->kind == PE_SMALL_INT || (e->kind == PE_NAME && (e->flags & 1u))) return true;
    if (e->kind == PE_UNARY) return literal_test(r, e->a, depth + 1);
    if (e->kind == PE_BINARY) return literal_test(r, e->a, depth + 1) && literal_test(r, e->b, depth + 1);
    return false;
}
static bool reshape(allocation_retry *r, py_stmt *st, unsigned depth)
{
    if (depth >= 64) return false;
    for (; st; st = st->next)
    {
        if (!charge(r)) return false;
        if (st->kind != PS_IF) continue;
        if (literal_test(r, st->a, 0)) return false;
        if (!st->orelse && st->next && terminal(r, st->body, 0) && terminal(r, st->next, 0))
        {
            if (!save(r, st)) return false;
            st->orelse = st->next;
            st->next = NULL;
        }
        if (!reshape(r, st->body, depth + 1) || !reshape(r, st->orelse, depth + 1)) return false;
    }
    return true;
}
static bool mark(allocation_retry *r, py_stmt *st, unsigned depth, bool end)
{
    if (depth >= 64) return false;
    for (; st; st = st->next)
    {
        if (!charge(r)) return false;
        if (end && !st->next && py_print_none_return(r->s, st))
        {
            bool found = false;
            /* 3.14 uses LOAD_CONST/RETURN_VALUE, unlike 3.12/3.13's
             * RETURN_CONST. Check both raw instructions and their operand. */
            for (uint32_t j = 0; j < r->c->norm.count; ++j)
            {
                if (!charge(r)) return false;
                const py_op *p = r->c->norm.ops + j;
                if (p->id != OP(RETURN_VALUE) || r->c->owners[j] != st->identity) continue;
                if (!j || p->raw.id != OP(RETURN_VALUE) || p->raw_arg || p->flags != PY_STOP
                    || p[-1].id != OP(LOAD_CONST) || p[-1].raw.id != OP(LOAD_CONST)
                    || p[-1].raw_arg != p[-1].arg || p[-1].flags
                    || p[-1].arg >= r->c->view.metadata.const_count) return false;
                xxbyte_python_object object;
                if (xxbyte_python_object_child(r->s->file, r->c->view.members[XXBYTE_PYTHON_CODE_CONSTS],
                        p[-1].arg, &object) != XXBYTE_STATUS_OK || object != st->a->object) return false;
                found = true;
            }
            if (!found || !save(r, st)) return false;
            st->flags |= PY_ALLOCATION_RETURN;
            ++r->returns;
        }
        bool branch = end && !(st->flags & PY_VALUES_EXPLICIT_RETURN)
            && (!st->next || (!st->next->next && py_print_none_return(r->s, st->next)));
        if (st->kind == PS_IF && (!mark(r, st->body, depth + 1, branch)
            || !mark(r, st->orelse, depth + 1, branch))) return false;
    }
    return true;
}
bool py_k59_original(py_source *s, const py_code *c)
{
    for (size_t j = 0; j < s->count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        if (s->codes[j].view.object == c->view.object)
            return s->codes[j].norm.ops == c->norm.ops && s->codes[j].norm.count == c->norm.count;
    }
    return false;
}
bool py_k59_constants(py_source *s, py_code *c)
{
    if (!py_allocation_constants(s, c)) return false;
    size_t n = c->view.metadata.const_count;
    uint8_t *used = (uint8_t *)xdc_arena_alloc(&s->arena, n ? n : 1);
    if (!used || n > s->work) return false;
    s->work -= n;
    memset(used, 0, n);
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if (p->id == OP(LOAD_CONST))
        {
            if (p->arg >= n) return false;
            used[p->arg] = 1;
        }
    }
    /* Only slot zero survives unused constant removal in 3.14. A later
     * unreferenced slot is not compiler allocation history. */
    for (size_t j = 1; j < n; ++j)
    {
        if (!s->work) return false;
        --s->work;
        if (!used[j]) return false;
    }
    return true;
}
bool py_k59_allocation(py_source *s, py_code *c, bool (*proof)(py_source *, py_code *, bool, bool))
{
    if (!s || !c || c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->exception_count || c->view.exception_table_size
        || c->tries || c->cleanups || c->class_body || c->norm.generator || (c->view.metadata.flags & 3u) != 3u
        || (c->view.metadata.flags & (0x20u | 0x80u | 0x200u)) || c->result->reason[0]
        || !py_input_proof(s, c) || !py_k59_original(s, c) || !py_k59_constants(s, c)) return false;
    allocation_retry r = {0};
    r.s = s; r.c = c;
    r.edits = (allocation_edit *)xdc_arena_alloc(&s->arena, K59_CAP * sizeof(*r.edits));
    if (!r.edits) return false;
    bool ok = reshape(&r, c->first, 0) && py_print_implicit_returns(s, c)
        && mark(&r, c->first, 0, true) && r.returns && proof(s, c, false, false);
    if (!ok)
        while (r.count)
        {
            allocation_edit *e = r.edits + --r.count;
            *e->statement = e->saved;
        }
    else
    {
        c->last = c->first;
        while (c->last && c->last->next)
        {
            if (!charge(&r)) return false;
            c->last = c->last->next;
        }
    }
    return ok;
}
