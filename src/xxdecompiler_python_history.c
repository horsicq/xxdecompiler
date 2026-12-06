/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_k53.h"
#include "xxdecompiler_python_k67.h"
#include "xxdecompiler_python_k68.h"
#include "xxdecompiler_python_k70.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py_history_constant(py_source *s, const py_code *c, uint32_t pc, uint32_t slot)
{
    if (py_k70_final_constant(s, c, pc, slot)) return true;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return false;
        --s->work;
        if ((c->norm.ops[j].flags & PY_JUMP) && c->norm.ops[j].target <= j) return false;
    }
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (pc < r->protected_end || pc >= r->dispatch) continue;
        bool terminal_handlers = true;
        for (const exception_handler *h = r->handlers; h; h = h->following)
            if (h->pop != PY_NO_INDEX) terminal_handlers = false;
        if (!terminal_handlers) continue;
        for (const exception_handler *h = r->handlers; h; h = h->following)
            for (uint32_t j = h->type_first; j < h->end; j++)
            {
                if (!s->work) return false;
                --s->work;
                if (c->norm.ops[j].id == OP(LOAD_CONST) && c->norm.ops[j].arg == slot) return true;
            }
    }
    return false;
}

static bool terminal(py_source *s, const py_stmt *st, unsigned depth)
{
    if (!st || depth > 64) return false;
    for (; st->next; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
    }
    if (st->kind == PS_RETURN || st->kind == PS_RAISE) return true;
    return st->kind == PS_IF && terminal(s, st->body, depth + 1) && terminal(s, st->orelse, depth + 1);
}
static bool none_return(py_source *s, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    return st && st->kind == PS_RETURN && !st->next && st->a && st->a->kind == PE_CONST
        && xxbyte_python_object_info(s->file, st->a->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool scalar_suite(py_source *s, py_stmt *st, py_stmt ***tail)
{
    if (!st) return false;
    for (; st->next; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind != PS_EXPR && st->kind != PS_ASSIGN && st->kind != PS_DELETE && st->kind != PS_PASS) return false;
        *tail = &st->next;
    }
    if (none_return(s, st)) return true;
    *tail = NULL;
    return st->kind == PS_EXPR || st->kind == PS_ASSIGN || st->kind == PS_DELETE || st->kind == PS_PASS;
}
static void implicit_exit(py_source *s, py_code *c, py_stmt **link, uint32_t owner)
{
    py_stmt *st = *link;
    for (uint32_t j = 0; j < c->norm.count && s->work; j++, --s->work)
        if (c->owners[j] == st->identity || (st->a && c->owners[j] == st->a->identity)) c->owners[j] = owner;
    *link = NULL;
}
static void legacy_terminal_branch(py_source *s, py_code *c)
{
    /* 3.10 and 3.12 can retain a jump to cloned implicit function exits.
     * 3.10 places these after POP_BLOCK. Explicit source returns let its jump
     * optimizer thread that edge. Restore the terminal if/else suite and
     * leave those exits implicit. Only a proven literal-tail region and
     * scalar suites qualify; no early return or cleanup can be moved. */
    py_stmt *outer = c->first;
    while (outer && !(outer->kind == PS_IF && outer->body && outer->body->kind == PS_TRY && (outer->body->flags & 8)))
    {
        if (!s->work) return;
        --s->work;
        outer = outer->next;
    }
    if ((c->view.mode != XXBYTE_PYTHON_MODE(3, 10) && c->view.mode != XXBYTE_PYTHON_MODE(3, 12))
        || c->class_body || !(c->view.metadata.flags & 1)
        || !outer || outer->kind != PS_IF || outer->orelse || !outer->next) return;
    py_stmt *tr = outer->body;
    if (!tr || tr->next || tr->kind != PS_TRY || !(tr->flags & 8) || tr->orelse || tr->finalbody
        || !tr->handlers || tr->handlers->next || tr->handlers->type) return;
    py_stmt *branch = tr->body;
    if (!branch || branch->kind != PS_IF || !none_return(s, branch->next)) return;
    py_stmt **a = &branch->body, **b = &branch->orelse, **h = &tr->handlers->body;
    if (!scalar_suite(s, *a, &a) || !scalar_suite(s, *b, &b) || !scalar_suite(s, *h, &h)) return;
    if (a) implicit_exit(s, c, a, outer->identity);
    if (b) implicit_exit(s, c, b, outer->identity);
    if (h) implicit_exit(s, c, h, outer->identity);
    implicit_exit(s, c, &branch->next, outer->identity);
    outer->orelse = outer->next;
    outer->next = NULL;
    c->last = outer;
}
typedef struct history_change
{
    py_stmt *st, *last, *next, *otherwise;
} history_change;
static bool continuations(py_source *s, py_stmt *st, unsigned depth, bool bounded,
    history_change *changes, size_t *count)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (!continuations(s, st->body, depth + 1, bounded, changes, count)
            || !continuations(s, st->orelse, depth + 1, bounded, changes, count)
            || !continuations(s, st->finalbody, depth + 1, bounded, changes, count)) return false;
        bool exits = st->handlers != NULL;
        for (py_handler *h = st->handlers; h; h = h->next)
        {
            if (!continuations(s, h->body, depth + 1, bounded, changes, count)) return false;
            exits &= terminal(s, h->body, 0);
        }
        if (st->kind == PS_TRY && !(st->flags & 2) && exits && !st->finalbody && st->orelse
            && (!bounded || (st->flags & 4)))
        {
            /* With terminal handlers, this unprotected suite can be an else
             * or an ordinary following continuation. CPython schedules both
             * before out-of-line handlers, but allocates their tables in
             * different source traversal orders. The complete scope proof
             * below checks the chosen source traversal. A continuation cut
             * at an enclosing branch boundary is tried before an else suite. */
            py_stmt *last = st->orelse;
            while (last->next)
            {
                if (!s->work) return false;
                --s->work;
                last = last->next;
            }
            if (*count == 64) return false;
            changes[(*count)++] = (history_change){st, last, st->next, st->orelse};
            last->next = st->next;
            st->next = st->orelse;
            st->orelse = NULL;
        }
    }
    return true;
}
bool py_history_order(py_source *s, py_code *c)
{
    if (!py_legacy_terminal_history(s, c)) return false;
    legacy_terminal_branch(s, c);
    bool original = py_scope_order(s, c);
    if (!original && !c->result->reason[0] && s->work) original = py_k48_value_spelling(s, c); /* K48 */
    if (!original && !c->result->reason[0] && s->work) original = py_k53_try_else(s, c); /* K53 */
    if (!original && !c->result->reason[0] && s->work) original = py_k67_handler_returns(s, c); /* K67 */
    if (!original && !c->result->reason[0] && s->work) original = py_k68_table_order(s, c);
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || !c->tries || c->result->reason[0]) return original;
    history_change changes[64];
    size_t count = 0, available = s->work, cap = available < 262144u ? available : 262144u;
    s->work = cap;
    bool collected = continuations(s, c->first, 0, original, changes, &count);
    bool alternate = collected && count && py_scope_order(s, c);
    bool limited = !s->work || s->arena.status != XXDECOMPILER_OK;
    s->work = available - (cap - s->work);
    if (!alternate)
        for (size_t i = count; i; i--)
        {
            history_change *h = changes + i - 1;
            h->last->next = NULL;
            h->st->next = h->next;
            h->st->orelse = h->otherwise;
        }
    c->last = NULL;
    for (py_stmt *st = c->first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        c->last = st;
    }
    return !limited && (alternate || original);
}
