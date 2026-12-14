/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k68.h"
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define K68_CAP 32u
bool py_k68_source_facts(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return true;
    for (size_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        if (p->id == OP(COMPARE_OP) && pc + 1 < c->norm.count
            && (c->norm.ops[pc + 1].id == OP(POP_JUMP_IF_TRUE)
                || c->norm.ops[pc + 1].id == OP(POP_JUMP_IF_FALSE)))
        {
            bool length = pc >= 2 && c->norm.ops[pc - 2].id == OP(GET_LEN)
                && (c->norm.ops[pc - 1].id == OP(LOAD_CONST) || c->norm.ops[pc - 1].id == OP(LOAD_SMALL_INT));
            if (((p->flags & PY_BOOL) != 0) == length)
            {
                py_reason(c->result, p, "3.14 comparison decision has wrong boolean-conversion spelling");
                return false;
            }
        }
        if (p->id != OP(LOAD_GLOBAL) || !(c->view.metadata.flags & 1u)) continue;
        xxbyte_python_object object;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], p->arg, &object) != XXBYTE_STATUS_OK) return false;
        const char *name = py_text(s, object, false);
        if (!name || !c->locals || !c->kinds) return false;
        for (uint32_t j = 0; j < c->view.metadata.fast_count; ++j)
        {
            if (!s->work) return false;
            --s->work;
            if (!(c->kinds[j] & (32u | 64u | 128u))) continue;
            const char *local = py_text(s, c->locals[j], false);
            if (!local) return false;
            if (!strcmp(name, local))
            {
                py_reason(c->result, p, "3.14 global load conflicts with local binding");
                return false;
            }
        }
    }
    return true;
}
typedef struct py_k68_handler_exit_record
{
    struct py_k68_handler_exit_record *next;
    const py_op *ops;
    py_handler *handler;
    xxbyte_python_object none;
    uint32_t load;
} py_k68_handler_exit_record;
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
bool py_k68_handler_exit(py_source *s, py_code *c, py_handler *out, const exception_handler *h)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->release314 || out->name
        || h->pop < h->first || h->pop >= h->end || h->end > c->norm.count
        || h->end - h->pop != 3) return true;
    const py_op *p = c->norm.ops + h->pop;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (p[0].id != OP(POP_EXCEPT) || p[0].raw.id != OP(POP_EXCEPT) || p[0].raw_arg || p[0].flags
        || p[1].id != OP(LOAD_CONST) || p[1].raw.id != OP(LOAD_CONST) || p[1].raw_arg != p[1].arg || p[1].flags
        || p[2].id != OP(RETURN_VALUE) || p[2].raw.id != OP(RETURN_VALUE) || p[2].raw_arg || p[2].flags != PY_STOP
        || p[1].arg >= c->view.metadata.const_count
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p[1].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return true;
    if (!tick(s)) return false;
    py_k68_handler_exit_record *r = xdc_arena_alloc(&s->arena, sizeof(*r));
    if (!r) return false;
    *r = (py_k68_handler_exit_record){c->release314->k68_handler_exits, c->norm.ops, out, object, h->pop + 1};
    c->release314->k68_handler_exits = r;
    return true;
}
typedef struct handler_change
{
    py_handler *handler;
    py_stmt *last;
    uint32_t load, owner_load, owner_return;
} handler_change;
typedef struct try_change
{
    py_stmt *statement, *last, *after, *otherwise;
} try_change;
typedef struct retry
{
    py_source *s;
    py_code *c;
    handler_change handlers[K68_CAP];
    try_change tries[K68_CAP];
    unsigned handler_count, try_count;
} retry;
static bool terminal(retry *r, const py_stmt *st, unsigned depth)
{
    if (!st || depth >= 64) return false;
    while (st->next) { if (!tick(r->s)) return false; st = st->next; }
    return st->kind == PS_RETURN || st->kind == PS_RAISE
        || (st->kind == PS_IF && terminal(r, st->body, depth + 1) && terminal(r, st->orelse, depth + 1));
}
static bool restore_exit(retry *r, py_handler *h)
{
    if (terminal(r, h->body, 0)) return true;
    if (r->handler_count == K68_CAP) return false;
    for (py_k68_handler_exit_record *e = r->c->release314->k68_handler_exits; e; e = e->next)
    {
        if (!tick(r->s)) return false;
        if (e->ops != r->c->norm.ops || e->handler != h) continue;
        py_expr *value = py_constant(r->s, e->none);
        py_stmt *st = xdc_arena_alloc(&r->s->arena, sizeof(*st));
        if (!value || !st || !tick(r->s) || r->s->next_value == UINT32_MAX) return false;
        memset(st, 0, sizeof(*st)); st->kind = PS_RETURN; st->identity = ++r->s->next_value;
        st->a = value; value->first_op = e->load;
        py_stmt *last = h->body;
        while (last && last->next) { if (!tick(r->s)) return false; last = last->next; }
        r->handlers[r->handler_count++] = (handler_change){h, last, e->load,
            r->c->owners[e->load], r->c->owners[e->load + 1]};
        if (last) last->next = st;
        else h->body = st;
        r->c->owners[e->load] = value->identity;
        r->c->owners[e->load + 1] = st->identity;
        return true;
    }
    return false;
}
static bool reshape(retry *r, py_stmt *st, unsigned depth)
{
    if (depth >= 64) return false;
    for (; st; st = st->next)
    {
        if (!tick(r->s)) return false;
        if (!reshape(r, st->body, depth + 1) || !reshape(r, st->orelse, depth + 1)
            || !reshape(r, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!reshape(r, h->body, depth + 1)) return false;
        if (st->kind != PS_TRY || (st->flags & 2) || st->finalbody || !st->handlers || !st->orelse) continue;
        bool all = true;
        for (py_handler *h = st->handlers; h && all; h = h->next) all = restore_exit(r, h);
        if (!all) continue;
        if (r->try_count == K68_CAP) return false;
        py_stmt *last = st->orelse;
        while (last->next) { if (!tick(r->s)) return false; last = last->next; }
        r->tries[r->try_count++] = (try_change){st, last, st->next, st->orelse};
        last->next = st->next; st->next = st->orelse; st->orelse = NULL;
    }
    return true;
}
bool py_k68_table_order(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->release314 || !c->release314->k68_handler_exits
        || c->result->reason[0] || !(c->view.metadata.flags & 1u) || c->class_body || !c->tries
        || !c->owners || c->norm.count > 32768 || !py_k59_original(s, c) || !py_input_proof(s, c)) return false;
    size_t available = s->work, cap = available / 4;
    if (cap > 262144u) cap = 262144u;
    if (!cap) return false;
    s->work = cap;
    retry *r = xdc_arena_alloc(&s->arena, sizeof(*r));
    if (!r) { s->work = available; return false; }
    memset(r, 0, sizeof(*r)); r->s = s; r->c = c;
    py_stmt *last = c->last;
    bool ok = reshape(r, c->first, 0) && r->handler_count && r->try_count && py_scope_order(s, c);
    if (ok)
    {
        c->last = c->first;
        while (c->last && c->last->next) { if (!tick(s)) { ok = false; break; } c->last = c->last->next; }
    }
    if (!ok)
    {
        while (r->try_count)
        {
            try_change *e = r->tries + --r->try_count;
            e->last->next = NULL; e->statement->next = e->after; e->statement->orelse = e->otherwise;
        }
        while (r->handler_count)
        {
            handler_change *e = r->handlers + --r->handler_count;
            if (e->last) e->last->next = NULL;
            else e->handler->body = NULL;
            c->owners[e->load] = e->owner_load; c->owners[e->load + 1] = e->owner_return;
        }
        c->last = last;
    }
    bool limited = !s->work;
    s->work = available - (cap - s->work);
    return ok && !limited;
}
