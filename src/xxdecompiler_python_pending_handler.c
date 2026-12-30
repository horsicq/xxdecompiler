/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_table_proof.h"
#include <string.h>

#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

/* Terminal try/except with pending returns. The normal path keeps its
 * result across cleanup. The handled path produces a literal afterwards.
 * Verify the whole protocol, including the unmatched and exceptional paths,
 * before assigning a single source owner to the copies of the finalizer. */
typedef struct pending {
    const py_code *code;
    uint32_t pc, mode, body, handler, literal, cleanup, manager;
} pending;

static bool take(pending *r, uint32_t op)
{
    if (r->pc >= r->code->norm.count || r->code->norm.ops[r->pc].id != op) return false;
    ++r->pc;
    return true;
}
static bool arg(pending *r, uint32_t op, uint32_t value)
{
    return take(r, op) && r->code->norm.ops[r->pc - 1].arg == value;
}
static bool name_call(pending *r, uint32_t *slot)
{
    const py_norm *n = &r->code->norm;
    uint32_t pc = r->pc;
    if (!take(r, OP(LOAD_GLOBAL)) || !!(n->ops[pc].flags & PY_NULL) != (r->mode >= PY(11))) return false;
    if (r->mode == PY(11) && !arg(r, OP(PRECALL), 0)) return false;
    if (!arg(r, r->mode == PY(10) ? OP(CALL_FUNCTION) : OP(CALL), 0)) return false;
    *slot = pc;
    return true;
}
static bool cleanup_call(pending *r)
{
    uint32_t slot;
    if (!name_call(r, &slot) || !take(r, OP(POP_TOP))) return false;
    if (r->cleanup == PY_NO_INDEX) r->cleanup = slot;
    return r->code->norm.ops[slot].arg == r->code->norm.ops[r->cleanup].arg;
}
static bool literal_return(pending *r)
{
    r->literal = r->pc;
    return take(r, OP(LOAD_CONST)) && take(r, OP(RETURN_VALUE));
}
static bool cleanup_exit(pending *r)
{
    return arg(r, OP(COPY), 3) && take(r, OP(POP_EXCEPT)) && arg(r, OP(RERAISE), 1);
}
static bool covers(const py_code *c, size_t index, uint32_t first, uint32_t end, uint32_t target, uint32_t depth, uint32_t lasti)
{
    if (index >= c->exception_count) return false;
    const py_exception *e = c->exceptions + index;
    return e->first == first && e->end == end && e->target == target && e->depth == depth && e->lasti == lasti;
}
static bool modern_finally(pending *r)
{
    const py_code *c = r->code;
    const py_op *ops = c->norm.ops;
    if (c->exception_count != 6 || !arg(r, OP(RESUME), 0) || !take(r, OP(NOP)) || !name_call(r, &r->body)) return false;
    if (!cleanup_call(r) || !take(r, OP(RETURN_VALUE))) return false;
    uint32_t handler = r->pc;
    if (!take(r, OP(PUSH_EXC_INFO))) return false;
    r->handler = r->pc;
    if (!take(r, OP(LOAD_GLOBAL)) || ops[r->handler].flags & PY_NULL || !take(r, OP(CHECK_EXC_MATCH))) return false;
    uint32_t jump = r->pc;
    if (!take(r, OP(POP_JUMP_IF_FALSE)) || !take(r, OP(POP_TOP)) || !take(r, OP(POP_EXCEPT))) return false;
    uint32_t handled = r->pc;
    if (!cleanup_call(r) || !literal_return(r)) return false;
    uint32_t unmatched = r->pc;
    if (ops[jump].target != unmatched || !arg(r, OP(RERAISE), 0) || !cleanup_exit(r)) return false;
    uint32_t exceptional = r->pc;
    if (!take(r, OP(PUSH_EXC_INFO)) || !cleanup_call(r) || !arg(r, OP(RERAISE), 0)) return false;
    uint32_t tail = r->pc;
    return cleanup_exit(r) && r->pc == c->norm.count &&
           covers(c, 0, r->body, r->cleanup, handler, 0, 0) &&
           covers(c, 1, handler, handled - 1, unmatched + 1, 1, 1) &&
           covers(c, 2, handled - 1, handled, exceptional, 0, 0) &&
           covers(c, 3, unmatched, unmatched + 1, unmatched + 1, 1, 1) &&
           covers(c, 4, unmatched + 1, exceptional, exceptional, 0, 0) &&
           covers(c, 5, exceptional, tail, tail, 1, 1);
}

/* Block-stack versions encode the protected ranges with SETUP and
 * POP_BLOCK. 3.8 calls a shared cleanup, 3.9 retains a dead normal copy. */
static bool legacy_finally(pending *r)
{
    const py_op *ops = r->code->norm.ops;
    bool shared = r->mode == PY(8);
    if (!take(r, OP(SETUP_FINALLY)) || !take(r, OP(SETUP_FINALLY)) || !name_call(r, &r->body) ||
        !take(r, OP(POP_BLOCK)) || !take(r, OP(POP_BLOCK))) return false;
    if (shared ? !take(r, OP(CALL_FINALLY)) || ops[r->pc - 1].target != ops[0].target : !cleanup_call(r)) return false;
    if (!take(r, OP(RETURN_VALUE)) || r->pc != ops[1].target || !arg(r, OP(COPY), 1)) return false;
    r->handler = r->pc;
    if (!take(r, OP(LOAD_GLOBAL)) || (shared && !arg(r, OP(COMPARE_OP), 10))) return false;
    uint32_t jump = r->pc;
    if (!take(r, shared ? OP(POP_JUMP_IF_FALSE) : OP(JUMP_IF_NOT_EXC_MATCH)) ||
        !take(r, OP(POP_TOP)) || !take(r, OP(POP_TOP)) || !take(r, OP(POP_TOP)) ||
        !take(r, OP(POP_EXCEPT)) || !take(r, OP(POP_BLOCK))) return false;
    if (shared ? !take(r, OP(CALL_FINALLY)) || ops[r->pc - 1].target != ops[0].target : !cleanup_call(r)) return false;
    if (!literal_return(r) || r->pc != ops[jump].target || !take(r, OP(RERAISE))) return false;
    uint32_t skip = PY_NO_INDEX;
    if (r->mode <= PY(9)) {
        if (!take(r, OP(POP_BLOCK))) return false;
        if (shared) {
            if (!take(r, OP(BEGIN_FINALLY))) return false;
        } else {
            if (!cleanup_call(r) || !take(r, OP(JUMP_FORWARD))) return false;
            skip = ops[r->pc - 1].target;
        }
    }
    if (r->pc != ops[0].target || !cleanup_call(r) || !take(r, OP(RERAISE))) return false;
    if (r->mode <= PY(9) && ((!shared && r->pc != skip) || !arg(r, OP(LOAD_CONST), 0) || !take(r, OP(RETURN_VALUE)))) return false;
    return r->pc == r->code->norm.count;
}

static bool match(const py_code *c, pending *r)
{
    if (c->view.mode < PY(8) || c->view.mode > PY(14) || c->norm.count > 64 || c->norm.count < 20 ||
        c->norm.generator || !(c->view.metadata.flags & 1)) return false;
    *r = (pending){.code = c, .mode = c->view.mode, .cleanup = PY_NO_INDEX};
    return r->mode >= PY(11) ? modern_finally(r) : legacy_finally(r);
}
bool py_pending_finally(const py_code *c)
{
    pending r;
    return match(c, &r);
}

/* A return from inside a manager is pending until __exit__ has run.
 * Its normal cleanup can still reach the outer except. Suppression has
 * a separate implicit None return outside both protected scopes. */
static bool modern_manager(pending *r)
{
    const py_code *c = r->code;
    const py_op *ops = c->norm.ops;
    const bool early = r->mode == PY(11), pair = r->mode == PY(14);
    if (c->exception_count != (early ? 9u : 8u) || !arg(r, OP(RESUME), 0) || !take(r, OP(NOP))) return false;
    r->manager = r->pc;
    if (!take(r, OP(LOAD_FAST)) || !take(r, OP(BEFORE_WITH)) || !take(r, OP(POP_TOP))) return false;
    if (r->mode < PY(13) && !take(r, OP(PUSH_NULL))) return false;
    r->body = r->pc;
    if (!take(r, OP(LOAD_FAST)) || (r->mode >= PY(13) && !take(r, OP(PUSH_NULL))) ||
        (early && !arg(r, OP(PRECALL), 0)) || !arg(r, OP(CALL), 0)) return false;
    r->cleanup = r->pc;
    if ((pair && !arg(r, OP(SWAP), 3)) || !arg(r, OP(SWAP), 2) ||
        !arg(r, OP(LOAD_CONST), 0) || !arg(r, OP(LOAD_CONST), 0) || !arg(r, OP(LOAD_CONST), 0) ||
        (early && !arg(r, OP(PRECALL), 2)) || !arg(r, OP(CALL), pair ? 3 : 2) ||
        !take(r, OP(POP_TOP)) || !take(r, OP(RETURN_VALUE))) return false;
    uint32_t dispatch = r->pc;
    if (!take(r, OP(PUSH_EXC_INFO)) || !take(r, OP(WITH_EXCEPT_START)) ||
        (r->mode >= PY(13) && !take(r, OP(TO_BOOL)))) return false;
    uint32_t suppressed = r->pc;
    if (!take(r, OP(POP_JUMP_IF_TRUE)) || !arg(r, OP(RERAISE), 2)) return false;
    uint32_t restore = r->pc;
    if (early && !cleanup_exit(r)) return false;
    uint32_t accept = r->pc;
    if (ops[suppressed].target != accept || !take(r, OP(POP_TOP)) || !take(r, OP(POP_EXCEPT)) ||
        !take(r, OP(POP_TOP)) || !take(r, OP(POP_TOP)) || (pair && !take(r, OP(POP_TOP)))) return false;
    uint32_t implicit = r->pc;
    if (!arg(r, OP(LOAD_CONST), 0) || !take(r, OP(RETURN_VALUE))) return false;
    if (!early) {
        restore = r->pc;
        if (!cleanup_exit(r)) return false;
    }
    uint32_t handler = r->pc;
    if (!take(r, OP(PUSH_EXC_INFO))) return false;
    r->handler = r->pc;
    if (!take(r, OP(LOAD_GLOBAL)) || (ops[r->handler].flags & PY_NULL) || !take(r, OP(CHECK_EXC_MATCH))) return false;
    uint32_t jump = r->pc;
    if (!take(r, OP(POP_JUMP_IF_FALSE)) || !take(r, OP(POP_TOP)) || !take(r, OP(POP_EXCEPT)) || !literal_return(r)) return false;
    uint32_t unmatched = r->pc;
    if (ops[jump].target != unmatched || !arg(r, OP(RERAISE), 0) || !cleanup_exit(r) || r->pc != c->norm.count) return false;
    if (!covers(c, 0, r->manager, r->manager + 2, handler, 0, 0) ||
        !covers(c, 1, r->manager + 2, r->cleanup, dispatch, pair ? 2 : 1, 1) ||
        !covers(c, 2, r->cleanup, dispatch - 1, handler, 0, 0)) return false;
    if (early) {
        if (!covers(c, 3, dispatch, restore, restore, 3, 1) || !covers(c, 4, restore, accept, handler, 0, 0) ||
            !covers(c, 5, accept, accept + 1, restore, 3, 1) || !covers(c, 6, accept + 1, implicit, handler, 0, 0)) return false;
    } else if (!covers(c, 3, dispatch, accept + 1, restore, pair ? 4 : 3, 1) ||
               !covers(c, 4, accept + 1, implicit, handler, 0, 0) || !covers(c, 5, restore, handler, handler, 0, 0)) return false;
    return covers(c, c->exception_count - 2, handler, r->literal - 1, unmatched + 1, 1, 1) &&
           covers(c, c->exception_count - 1, unmatched, unmatched + 1, unmatched + 1, 1, 1);
}
static bool legacy_manager(pending *r)
{
    const py_op *ops = r->code->norm.ops;
    const uint32_t call = r->mode == PY(10) ? OP(CALL_FUNCTION) : OP(CALL);
    if (!take(r, OP(SETUP_FINALLY))) return false;
    r->manager = r->pc;
    if (!take(r, OP(LOAD_FAST)) || !take(r, OP(SETUP_WITH)) || !take(r, OP(POP_TOP))) return false;
    r->body = r->pc;
    if (!take(r, OP(LOAD_FAST)) || !arg(r, call, 0)) return false;
    r->cleanup = r->pc;
    if (r->mode >= PY(8)) {
        if (!take(r, OP(POP_BLOCK)) || !arg(r, OP(SWAP), 2)) return false;
        if (r->mode == PY(8)) {
            if (!take(r, OP(BEGIN_FINALLY)) || !take(r, OP(WITH_CLEANUP_START)) ||
                !take(r, OP(WITH_CLEANUP_FINISH)) || !arg(r, OP(POP_FINALLY), 0)) return false;
        } else if (!arg(r, OP(LOAD_CONST), 0) || !arg(r, OP(COPY), 1) || !arg(r, OP(COPY), 1) ||
                   !arg(r, call, 3) || !take(r, OP(POP_TOP))) return false;
        if (!take(r, OP(POP_BLOCK))) return false;
    }
    if (!take(r, OP(RETURN_VALUE)) || r->pc != ops[r->manager + 1].target) return false;
    if (r->mode <= PY(8)) {
        if (!take(r, OP(WITH_CLEANUP_START)) || !take(r, OP(WITH_CLEANUP_FINISH)) || !take(r, OP(RERAISE))) return false;
    } else {
        if (!take(r, OP(WITH_EXCEPT_START)) || !take(r, OP(POP_JUMP_IF_TRUE)) ||
            !arg(r, OP(RERAISE), r->mode == PY(10)) || ops[r->pc - 2].target != r->pc ||
            !take(r, OP(POP_TOP)) || !take(r, OP(POP_TOP)) || !take(r, OP(POP_TOP)) ||
            !take(r, OP(POP_EXCEPT)) || !take(r, OP(POP_TOP))) return false;
    }
    if (!take(r, OP(POP_BLOCK))) return false;
    uint32_t skip = r->pc;
    if (r->mode == PY(10)) {
        if (!arg(r, OP(LOAD_CONST), 0) || !take(r, OP(RETURN_VALUE))) return false;
    } else if (!take(r, OP(JUMP_FORWARD))) return false;
    if (r->pc != ops[0].target || !arg(r, OP(COPY), 1)) return false;
    r->handler = r->pc;
    if (!take(r, OP(LOAD_GLOBAL)) || (r->mode <= PY(8) && !arg(r, OP(COMPARE_OP), 10))) return false;
    uint32_t jump = r->pc;
    if (!take(r, r->mode <= PY(8) ? OP(POP_JUMP_IF_FALSE) : OP(JUMP_IF_NOT_EXC_MATCH)) ||
        !take(r, OP(POP_TOP)) || !take(r, OP(POP_TOP)) || !take(r, OP(POP_TOP)) ||
        (r->mode >= PY(8) && !take(r, OP(POP_EXCEPT))) || !literal_return(r) ||
        r->pc != ops[jump].target || !take(r, OP(RERAISE))) return false;
    if (r->mode < PY(10) && (ops[skip].target != r->pc || !arg(r, OP(LOAD_CONST), 0) || !take(r, OP(RETURN_VALUE)))) return false;
    return r->pc == r->code->norm.count;
}
static bool manager_match(const py_code *c, pending *r)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(14) || c->norm.count > 64 || c->norm.count < 20 ||
        c->norm.generator || !(c->view.metadata.flags & 1)) return false;
    *r = (pending){.code = c, .mode = c->view.mode};
    return r->mode >= PY(11) ? modern_manager(r) : legacy_manager(r);
}
bool py_pending_manager(const py_code *c)
{
    pending r;
    return manager_match(c, &r);
}


static py_expr *call_expr(py_source *s, const py_code *c, uint32_t pc)
{
    py_expr *call = py_new_expr(s, PE_CALL);
    if (!call) return NULL;
    bool local = c->norm.ops[pc].id == OP(LOAD_FAST);
    call->a = py_name(s, c, local ? XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES : XXBYTE_PYTHON_CODE_NAMES, c->norm.ops[pc].arg);
    call->creation_op = pc + (c->view.mode == PY(11) || (local && c->view.mode >= PY(13)) ? 2 : 1);
    return call->a ? call : NULL;
}
static py_stmt *statement(py_source *s, py_stmt_kind kind, py_expr *value)
{
    py_stmt *st = xdc_arena_alloc(&s->arena, sizeof(*st));
    if (!st) return NULL;
    *st = (py_stmt){0};
    st->kind = kind;
    st->identity = ++s->next_value;
    st->a = value;
    return st;
}
static bool register_finally(py_source *s, py_code *c, py_stmt *st, const pending *r)
{
    const py_exception *e = c->exceptions;
    py_try_region *tr = xdc_arena_alloc(&s->arena, sizeof(*tr));
    struct py_cleanup_region *cl = xdc_arena_alloc(&s->arena, sizeof(*cl));
    exception_handler *handler = xdc_arena_alloc(&s->arena, sizeof(*handler));
    if (!tr || !cl || !handler) return false;
    *tr = (py_try_region){0};
    *cl = (struct py_cleanup_region){0};
    *handler = (exception_handler){0};
    tr->first = e[0].first;
    tr->protected_end = e[0].end;
    tr->dispatch = e[0].target;
    tr->cleanup = e[1].target;
    tr->after = tr->cleanup + 3;
    tr->handlers = handler;
    handler->type_first = r->handler;
    handler->type_end = r->handler + 1;
    handler->first = handler->pop = e[1].end;
    handler->end = handler->tail = r->literal;
    handler->next = e[3].first;
    cl->first = cl->body_first = tr->first;
    cl->body_end = cl->dispatch = e[2].target;
    cl->cleanup_first = cl->dispatch + 1;
    cl->cleanup_end = e[5].end - 1;
    cl->handler_end = cl->unwind = e[5].target;
    cl->after = (uint32_t)c->norm.count;
    cl->normal_tail = tr->dispatch - 1;
    for (uint32_t pc = tr->first; pc < tr->protected_end; ++pc) c->owners[pc] = st->body->a->identity;
    c->owners[tr->first - 1] = st->identity;
    for (uint32_t pc = r->cleanup; pc < tr->dispatch; ++pc) c->owners[pc] = st->identity;
    for (uint32_t pc = e[2].end; pc < r->literal; ++pc) c->owners[pc] = st->identity;
    c->owners[r->handler] = st->handlers->type->identity;
    c->owners[r->literal] = st->handlers->body->a->identity;
    for (uint32_t pc = cl->cleanup_first; pc < cl->cleanup_end; ++pc) c->owners[pc] = st->finalbody->a->identity;
    return py_table_region_try(s, c, st, tr, cl);
}
static bool register_manager(py_source *s, py_code *c, py_stmt *st, const pending *r)
{
    const py_exception *e = c->exceptions;
    py_try_region *tr = xdc_arena_alloc(&s->arena, sizeof(*tr));
    struct py_cleanup_region *cl = xdc_arena_alloc(&s->arena, sizeof(*cl));
    exception_handler *handler = xdc_arena_alloc(&s->arena, sizeof(*handler));
    if (!tr || !cl || !handler) return false;
    *tr = (py_try_region){0};
    *cl = (struct py_cleanup_region){0};
    *handler = (exception_handler){0};
    tr->first = e[0].first;
    tr->protected_end = e[2].end;
    tr->dispatch = e[0].target;
    tr->cleanup = e[c->exception_count - 1].target;
    tr->after = (uint32_t)c->norm.count;
    tr->handlers = handler;
    handler->type_first = r->handler;
    handler->type_end = r->handler + 1;
    handler->first = handler->pop = r->literal - 1;
    handler->end = handler->tail = r->literal;
    handler->next = e[c->exception_count - 1].first;
    cl->with = true;
    cl->first = r->manager + 1;
    cl->body_first = e[1].first;
    cl->body_end = cl->cleanup_first = r->cleanup;
    cl->dispatch = e[1].target;
    cl->depth = e[1].depth;
    cl->unwind = e[3].target;
    cl->after = cl->handler_end = tr->dispatch;
    cl->cleanup_end = cl->normal_tail = cl->dispatch - 1;
    c->owners[tr->first - 1] = st->identity;
    for (uint32_t pc = r->manager; pc < cl->body_first; ++pc) c->owners[pc] = st->body->a->identity;
    for (uint32_t pc = cl->body_first; pc < r->cleanup; ++pc) c->owners[pc] = st->body->body->a->identity;
    for (uint32_t pc = r->cleanup; pc < cl->normal_tail; ++pc) c->owners[pc] = st->body->identity;
    const py_exception *suppressed = e + (r->mode == PY(11) ? 6 : 4);
    for (uint32_t pc = suppressed->first; pc < suppressed->end; ++pc) c->owners[pc] = st->body->identity;
    c->owners[r->handler] = st->handlers->type->identity;
    c->owners[r->literal] = st->handlers->body->a->identity;
    return py_table_region_try(s, c, st, tr, NULL) && py_table_region_cleanup(s, c, st->body, cl, st->body->body);
}
bool py_pending_body(py_source *s, py_code *c)
{
    pending r;
    xxbyte_python_object value;
    bool manager = manager_match(c, &r);
    if ((!manager && !match(c, &r)) || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS],
            c->norm.ops[r.literal].arg, &value) != XXBYTE_STATUS_OK) return false;
    py_stmt *st = statement(s, PS_TRY, NULL);
    py_handler *h = xdc_arena_alloc(&s->arena, sizeof(*h));
    if (!st || !h) return false;
    *h = (py_handler){0};
    py_stmt *result = statement(s, PS_RETURN, call_expr(s, c, r.body));
    if (!result || !result->a) return false;
    if (manager) {
        xxbyte_python_object none;
        xxbyte_python_object_desc d;
        const py_op *ops = c->norm.ops;
        if (c->view.metadata.argcount < 1 || ops[r.manager].arg >= (uint32_t)c->view.metadata.argcount ||
            ops[r.body].arg >= (uint32_t)c->view.metadata.argcount ||
            xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &none) != XXBYTE_STATUS_OK ||
            xxbyte_python_object_info(s->file, none, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
        st->body = statement(s, PS_WITH, py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, ops[r.manager].arg));
        if (!st->body || !st->body->a) return false;
        st->body->body = result;
    } else {
        st->body = result;
        st->finalbody = statement(s, PS_EXPR, call_expr(s, c, r.cleanup));
        if (!st->finalbody || !st->finalbody->a) return false;
    }
    st->handlers = h;
    h->type = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, c->norm.ops[r.handler].arg);
    h->body = statement(s, PS_RETURN, py_constant(s, value));
    if (!h->type || !h->body || !h->body->a) return false;
    c->first = c->last = st;
    for (size_t i = 0; i < c->norm.count; ++i) c->owners[i] = PY_NO_INDEX;
    if (manager && r.mode < PY(11)) {
        c->owners[r.manager] = st->body->a->identity;
        c->owners[r.body] = c->owners[r.body + 1] = result->a->identity;
        c->owners[c->norm.ops[r.manager + 1].target - 1] = result->identity;
        c->owners[r.handler] = h->type->identity;
        c->owners[r.literal] = h->body->a->identity;
        c->owners[r.literal + 1] = h->body->identity;
    }
    if (r.mode >= PY(11) && !(manager ? register_manager(s, c, st, &r) : register_finally(s, c, st, &r))) return false;
    memset(c->exception_claimed, 1, c->exception_count);
    return true;
}
