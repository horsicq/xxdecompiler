/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_allocation.h"
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_precedence.h"
#include "xxdecompiler_python_values.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool clear(py_source *s, py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_RETURN) st->flags &= ~PY_ALLOCATION_RETURN;
        if (!clear(s, st->body, depth + 1) || !clear(s, st->orelse, depth + 1)
            || !clear(s, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!clear(s, h->body, depth + 1)) return false;
    }
    return true;
}
static bool mark(py_source *s, py_code *c, py_stmt *st, unsigned depth, bool terminal, bool *found)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (terminal && !st->next && py_print_none_return(s, st))
        {
            /* On 3.12+ falling off uses RETURN_CONST. A raw LOAD_CONST /
             * RETURN_VALUE has a different provenance and must stay explicit. */
            bool proven = false;
            for (uint32_t i = 0; i < c->norm.count; i++)
            {
                if (!s->work) return false;
                --s->work;
                const py_op *p = c->norm.ops + i;
                if (p->id == OP(RETURN_VALUE) && (c->owners[i] == st->identity
                    || c->owners[i] == st->a->identity))
                {
                    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && p->raw.id != OP(RETURN_CONST)) return false;
                    proven = true;
                }
            }
            if (!proven) return false;
            st->flags |= PY_ALLOCATION_RETURN;
            *found = true;
        }
        bool branch = terminal && !(st->flags & PY_VALUES_EXPLICIT_RETURN)
            && (!st->next || (!st->next->next && py_print_none_return(s, st->next)));
        if (st->kind == PS_IF && (!mark(s, c, st->body, depth + 1, branch, found)
            || !mark(s, c, st->orelse, depth + 1, branch, found))) return false;
    }
    return true;
}
static bool implicit_returns(py_source *s, py_code *c)
{
    if (!clear(s, c->first, 0) || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || !py_print_implicit_returns(s, c)) return false;
    bool found = false;
    if (!mark(s, c, c->first, 0, true, &found))
    {
        clear(s, c->first, 0);
        return false;
    }
    return found;
}

/* Out-of-line terminal arms can be a following suite or an else suite. This
 * changes no path: the taken body already exits, and the alternative tail
 * already exits. The chosen compiler traversal must still pass every table
 * check and the existing implicit-return printer proof. */
typedef struct allocation_change { py_stmt *branch, *tail; } allocation_change;
static bool exits(py_source *s, const py_stmt *st, unsigned depth)
{
    if (!st || depth > 64) return false;
    while (st->next)
    {
        if (!s->work) return false;
        --s->work;
        st = st->next;
    }
    return st->kind == PS_RETURN || st->kind == PS_RAISE
        || (st->kind == PS_IF && exits(s, st->body, depth + 1) && exits(s, st->orelse, depth + 1));
}
static bool folded_test(py_source *s, const py_expr *e, unsigned depth)
{
    if (!e || depth > 64 || !s->work) return true;
    --s->work;
    if (e->kind == PE_CONST || (e->kind == PE_NAME && (e->flags & 1u))) return true;
    if (e->kind == PE_UNARY) return folded_test(s, e->a, depth + 1);
    if (e->kind == PE_BINARY || e->kind == PE_SUB)
        return folded_test(s, e->a, depth + 1) && folded_test(s, e->b, depth + 1);
    return false;
}
static bool reshape(py_source *s, py_stmt *st, unsigned depth, allocation_change *changes, size_t *count)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        /* A compiler-folded literal condition cannot own a real branch.
         * Hand-built constant tests must not be admitted by an allocation retry. */
        if (st->kind == PS_IF && !(st->flags & (PY_STMT_DEAD_NAMES_GUARD | PY_STMT_FOLDED_LEADING_IF))
            && folded_test(s, st->a, 0)) return false;
        if (st->kind == PS_IF && !st->orelse && st->next
            && exits(s, st->body, 0) && exits(s, st->next, 0))
        {
            if (*count == 64) return false;
            changes[(*count)++] = (allocation_change){st, st->next};
            st->orelse = st->next;
            st->next = NULL;
        }
        if (!reshape(s, st->body, depth + 1, changes, count)
            || !reshape(s, st->orelse, depth + 1, changes, count)) return false;
    }
    return true;
}
bool py_allocation_order(py_source *s, py_code *c, bool (*proof)(py_source *, py_code *, bool, bool))
{
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14)) return py_k59_allocation(s, c, proof);
    if (c->exception_count || c->tries || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || !(c->view.metadata.flags & 1u)
        || c->view.metadata.flags & (0x20u | 0x80u | 0x200u) || c->class_body) return false;
    if (!py_allocation_constants(s, c)) return false;
    allocation_change changes[64];
    size_t count = 0;
    py_stmt *last = c->last;
    bool ok = reshape(s, c->first, 0, changes, &count) && implicit_returns(s, c)
        && proof(s, c, false, false);
    if (!ok)
    {
        clear(s, c->first, 0);
        while (count)
        {
            allocation_change *change = changes + --count;
            change->branch->orelse = NULL;
            change->branch->next = change->tail;
        }
        c->last = last;
    }
    else
    {
        c->last = c->first;
        while (c->last && c->last->next)
        {
            if (!s->work) return false;
            --s->work;
            c->last = c->last->next;
        }
    }
    return ok;
}
