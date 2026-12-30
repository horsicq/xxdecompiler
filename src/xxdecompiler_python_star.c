/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_table_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

typedef struct star_handler
{
    uint32_t type_first, match, first, end, cleanup, next;
    py_expr *name;
    struct star_handler *following;
} star_handler;
struct py_star_region
{
    uint32_t first, protected_end, dispatch, cleanup, after, depth, pop, alternate;
    star_handler *handlers;
    struct py_star_region *next;
    bool active, wrapped, nested_inner;
    uint32_t recover_first, recover_end;
};
static bool op(const py_code *c, uint32_t i, uint32_t id, uint32_t arg)
{
    return i < c->norm.count && c->norm.ops[i].id == id && c->norm.ops[i].arg == arg;
}
static bool jump(const py_code *c, uint32_t i, uint32_t target)
{
    return i < c->norm.count && (c->norm.ops[i].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && c->norm.ops[i].target == target;
}
/* In 3.14 the compiler's borrow pass cannot follow the hidden dispatch
 * between a protected loop body and the next statement. That statement
 * is already a block leader because the group handler jumps back to it. */
void py_star_resume_cuts(const py_code *c, uint8_t *cut)
{
    for (const struct py_star_region *r = c->stars; r; r = r->next)
        if (r->depth == 1 && r->protected_end < c->norm.count
            && r->pop + 2 == r->alternate && jump(c, r->pop + 1, r->protected_end))
            cut[r->protected_end] = 1;
}
static void claim(py_code *c, uint32_t first, uint32_t end)
{
    for (uint32_t i = first; i < end; i++) c->owners[i] = PY_NO_INDEX, c->exc_skip[i] = 1;
}
static bool none(py_source *s, const py_code *c, uint32_t i)
{
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    return i < c->norm.count && c->norm.ops[i].id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[i].arg, &o) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, o, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool alias_cleanup(py_source *s, const py_code *c, uint32_t i, uint32_t bind)
{
    if (!none(s, c, i) || i + 2 >= c->norm.count) return false;
    uint32_t store = c->norm.ops[bind].id, del;
    if (store == OP(STORE_FAST)) del = OP(DELETE_FAST);
    else if (store == OP(STORE_NAME)) del = OP(DELETE_NAME);
    else if (store == OP(STORE_GLOBAL)) del = OP(DELETE_GLOBAL);
    else if (store == OP(STORE_DEREF)) del = OP(DELETE_DEREF);
    else return false;
    return op(c, i + 1, store, c->norm.ops[bind].arg) && op(c, i + 2, del, c->norm.ops[bind].arg);
}
/* Claim an exact contiguous table interval. No inferred exception edge or
 * weakened depth/lasti comparison can stand in for compiler machinery. */
static bool coverage(py_source *s, py_code *c, uint32_t first, uint32_t end,
    uint32_t target, uint32_t depth, uint32_t lasti)
{
    uint32_t at = first;
    for (size_t i = 0; i < c->exception_count && at < end; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->end <= at) continue;
        if (e->first != at || e->end > end || e->target != target || e->depth != depth || e->lasti != lasti) return false;
        c->exception_claimed[i] = 1;
        at = e->end;
    }
    return at == end;
}
bool py_star_dispatch(const py_code *c, uint32_t dispatch)
{
    for (const struct py_star_region *r = c->stars; r; r = r->next) if (r->dispatch == dispatch) return true;
    return false;
}
bool py_star_orphan(const py_code *c, uint32_t first, uint32_t end)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || first >= end || end > c->norm.count || end - first > 7) return false;
    const py_op *p = c->norm.ops;
    uint32_t at = first;
    if (p[at].id == OP(LOAD_CONST))
    {
        if (end - at < 6 || p[at + 1].id != OP(STORE_FAST) || p[at + 2].id != OP(DELETE_FAST)
            || p[at + 1].arg != p[at + 2].arg) return false;
        at += 3;
    }
    if (!op(c, at++, OP(LIST_APPEND), 3) || !op(c, at++, OP(POP_TOP), 0)) return false;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && op(c, at, OP(LIST_APPEND), 1)) ++at;
    return at + 1 == end && p[at].target > at && jump(c, at, p[at].target);
}
static bool prepare(py_source *s, py_code *c, const py_exception *x)
{
    const py_op *p = c->norm.ops;
    uint32_t count = (uint32_t)c->norm.count, pc = x->target + 1;
    bool modern = c->view.mode >= XXBYTE_PYTHON_MODE(3, 13);
    struct py_star_region *r = (struct py_star_region *)xdc_arena_alloc(&s->arena, sizeof(*r));
    if (!r) return false;
    memset(r, 0, sizeof(*r));
    r->first = x->first; r->protected_end = x->end; r->dispatch = x->target; r->depth = x->depth;
    r->cleanup = PY_NO_INDEX;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->first == r->dispatch && e->depth == r->depth + 1 && e->lasti) r->cleanup = e->target;
    }
    if (r->depth > 1 || r->cleanup >= count || count - r->cleanup < 3
        || !op(c, r->cleanup, OP(COPY), 3) || !op(c, r->cleanup + 1, OP(POP_EXCEPT), 0)
        || !op(c, r->cleanup + 2, OP(RERAISE), 1)) return false;
    r->after = r->cleanup + 3;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11))
    {
        if (!op(c, pc++, OP(COPY), 1) || !op(c, pc++, OP(BUILD_LIST), 0) || !op(c, pc++, OP(SWAP), 2)) return false;
    }
    else if (!op(c, pc++, OP(BUILD_LIST), 0) || !op(c, pc++, OP(COPY), 2)) return false;
    claim(c, r->dispatch, pc);
    uint32_t covered = r->dispatch;
    star_handler **link = &r->handlers;
    for (unsigned handlers = 0; ; handlers++)
    {
        if (handlers >= 64 || pc >= r->cleanup) return false;
        star_handler *h = (star_handler *)xdc_arena_alloc(&s->arena, sizeof(*h));
        if (!h) return false;
        memset(h, 0, sizeof(*h));
        h->type_first = pc;
        while (pc < r->cleanup && p[pc].id != OP(CHECK_EG_MATCH))
        {
            if (!s->work || p[pc].flags & (PY_JUMP | PY_STOP)) return false;
            --s->work; ++pc;
        }
        h->match = pc;
        if (pc == h->type_first || pc + 3 >= r->cleanup || !op(c, pc + 1, OP(COPY), 1)
            || p[pc + 2].id != OP(POP_JUMP_IF_NONE)) return false;
        uint32_t fail = p[pc + 2].target, bind = pc + 3;
        h->first = bind + 1;
        bool alias = p[bind].id != OP(POP_TOP);
        if (alias)
        {
            if (p[bind].id != OP(STORE_FAST) && p[bind].id != OP(STORE_NAME)
                && p[bind].id != OP(STORE_GLOBAL) && p[bind].id != OP(STORE_DEREF)) return false;
            h->name = py_name(s, c, p[bind].id == OP(STORE_NAME) || p[bind].id == OP(STORE_GLOBAL)
                ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, p[bind].arg);
            if (!h->name) return false;
        }
        if (fail <= h->first || fail >= r->cleanup || !op(c, fail, OP(POP_TOP), 0)) return false;
        h->next = fail + 1;
        bool final = modern && op(c, h->next, OP(LIST_APPEND), 1);
        if (final)
        {
            if (!op(c, h->next++, OP(LIST_APPEND), 1)) return false;
        }
        h->cleanup = PY_NO_INDEX;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            const py_exception *e = c->exceptions + i;
            if (e->first == h->first && e->depth == r->depth + 4 && e->lasti && e->target < fail)
                h->cleanup = e->target, h->end = e->end;
        }
        if (h->cleanup == PY_NO_INDEX)
        {
            /* An empty suite has no raising instruction and hence no table
             * entry. Its otherwise unreachable collector still must match. */
            uint32_t tail = final ? 4u : 3u;
            if (!modern) ++tail;
            if (alias) tail += 3;
            if (fail < tail) return false;
            h->cleanup = fail - tail;
            h->end = h->first;
        }
        uint32_t collect = h->cleanup;
        if (alias)
        {
            if (!alias_cleanup(s, c, collect, bind)) return false;
            collect += 3;
        }
        if (!op(c, collect++, OP(LIST_APPEND), 3) || !op(c, collect++, OP(POP_TOP), 0)) return false;
        if (final && !op(c, collect++, OP(LIST_APPEND), 1)) return false;
        if (!jump(c, collect++, h->next)) return false;
        uint32_t bridge = collect;
        if (!modern && bridge < fail)
        {
            if (!jump(c, bridge++, h->next)) return false;
        }
        if (bridge != fail || h->end > h->cleanup) return false;
        uint32_t normal = h->end;
        if (normal < h->cleanup)
        {
            if (alias)
            {
                if (!alias_cleanup(s, c, normal, bind)) return false;
                normal += 3;
            }
            if (final && !op(c, normal++, OP(LIST_APPEND), 1)) return false;
            if (!jump(c, normal++, modern ? h->next : fail - 1) || normal != h->cleanup) return false;
        }
        else if (h->end <= h->first || p[h->end - 1].id != OP(RAISE_VARARGS)) return false;
        if (h->first != h->end)
        {
            if (!coverage(s, c, covered, h->first, r->cleanup, r->depth + 1, 1)
                || !coverage(s, c, h->first, h->end, h->cleanup, r->depth + 4, 1)) return false;
            covered = h->end;
        }
        claim(c, h->match, h->first);
        claim(c, h->end, h->next);
        *link = h; link = &h->following;
        pc = h->next;
        if (op(c, pc, OP(LIST_APPEND), 1)) { claim(c, pc, pc + 1); ++pc; break; }
        if (modern && ((p[pc].id == OP(CALL_INTRINSIC_2) && p[pc].arg == 1))) break;
    }
    if (!(c->view.mode == XXBYTE_PYTHON_MODE(3, 11) ? op(c, pc, OP(PREP_RERAISE_STAR), 0)
            : op(c, pc, OP(CALL_INTRINSIC_2), 1)) || !op(c, pc + 1, OP(COPY), 1)
        || pc + 4 >= count || p[pc + 2].id != OP(POP_JUMP_IF_NOT_NONE)
        || !op(c, pc + 3, OP(POP_TOP), 0) || !op(c, pc + 4, OP(POP_EXCEPT), 0)) return false;
    r->pop = pc + 4; r->alternate = p[pc + 2].target;
    if (r->alternate <= r->pop || r->alternate + 3 != r->cleanup
        || !op(c, r->alternate, OP(SWAP), 2) || !op(c, r->alternate + 1, OP(POP_EXCEPT), 0)
        || !op(c, r->alternate + 2, OP(RERAISE), 0)
        || !coverage(s, c, covered, r->pop, r->cleanup, r->depth + 1, 1)
        || !coverage(s, c, r->first, r->protected_end, r->dispatch, r->depth, 0)) return false;
    claim(c, pc, r->pop + 1); claim(c, r->alternate, r->after);
    r->next = c->stars; c->stars = r;
    return true;
}
bool py_star_prepare(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *x = c->exceptions + i;
        uint32_t pc = x->target;
        if (x->lasti || !op(c, pc, OP(PUSH_EXC_INFO), 0) || py_star_dispatch(c, pc)) continue;
        bool prefix = op(c, pc + 1, OP(COPY), 1) && op(c, pc + 2, OP(BUILD_LIST), 0)
            && op(c, pc + 3, OP(SWAP), 2);
        prefix |= op(c, pc + 1, OP(BUILD_LIST), 0) && op(c, pc + 2, OP(COPY), 2);
        if (prefix && !prepare(s, c, x))
        {
            py_reason(c->result, c->norm.ops + pc, "except* split, collection, alias cleanup or reraising protocol is not proven");
            return false;
        }
    }
    for (struct py_star_region *outer = c->stars; outer; outer = outer->next)
        for (struct py_star_region *inner = c->stars; inner; inner = inner->next)
        {
            if (inner == outer || inner->dispatch >= outer->dispatch
                || inner->after > outer->dispatch || outer->first < inner->first
                || outer->first >= inner->after) continue;
            bool covered = false;
            for (size_t i = 0; i < c->exception_count; i++)
            {
                const py_exception *e = c->exceptions + i;
                if (!s->work) return false;
                --s->work;
                if (!e->lasti && e->target == outer->dispatch && e->depth == outer->depth
                    && e->first >= inner->first && e->first < inner->after
                    && e->end <= inner->after) covered = true;
            }
            if (!covered) continue;
            for (size_t i = 0; i < c->exception_count; i++)
            {
                const py_exception *e = c->exceptions + i;
                if (!e->lasti && e->target == outer->dispatch && e->depth == outer->depth
                    && e->first >= inner->first && e->end <= inner->after)
                    c->exception_claimed[i] = 1;
            }
            outer->recover_first = inner->first;
            outer->recover_end = inner->after;
            outer->wrapped = true;
            inner->nested_inner = true;
        }
    for (uint32_t i = 0; i < c->norm.count; i++)
        if (c->norm.ops[i].id == OP(CHECK_EG_MATCH) && !c->owners[i])
        {
            py_reason(c->result, c->norm.ops + i, "except* match has no proven exception-group dispatch");
            return false;
        }
    return true;
}
static void part(py_code *out, const py_code *c)
{
    *out = *c;
    out->first = out->last = NULL; out->seen_return = false; out->return_value = NULL;
    out->deferred_first = out->deferred_end = 0;
}
static bool same(const py_op *a, const py_op *b)
{
    return a->id == b->id && a->arg == b->arg && a->flags == b->flags && !(a->flags & PY_JUMP);
}
int py_star_region(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_loop *loop, unsigned depth, uint32_t *after)
{
    struct py_star_region *r = NULL;
    uint32_t start = first;
    while (start < end && c->norm.ops[start].id == OP(NOP)) ++start;
    for (struct py_star_region *p = c->stars; p; p = p->next)
        if (!p->active && (p->first == first || p->first == start
            || (p->wrapped && (p->recover_first == first || p->recover_first == start)))) { r = p; break; }
    if (!r) return 0;
    r->active = true;
    const py_op *p = c->norm.ops;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    py_code body, otherwise, continuation;
    part(&body, c); part(&otherwise, c); part(&continuation, c);
    ++body.suspension_level;
    size_t top = 0;
    uint32_t body_first = r->wrapped ? r->recover_first : r->first;
    uint32_t normal = r->wrapped ? r->recover_end : r->protected_end;
    uint32_t join = r->after, handler_tail = r->pop + 1;
    uint32_t common = 0, normal_end = r->dispatch;
    /* A for-loop leaves its iterator below both the protected suite and the
     * exception-group machinery. In 3.11 the dispatch lies inside the loop
     * range. Later compilers place it after the loop's normal exit. */
    bool in_for = r->depth == 1 && loop && loop->form == 1 && !r->wrapped;
    bool detached = in_for && normal < end && r->dispatch > end;
    bool for_tail = in_for && handler_tail + 1 == r->alternate
        && ((normal + 1 == r->dispatch && r->after == end) || (detached && normal + 1 == end))
        && jump(c, normal, loop->header) && jump(c, handler_tail, loop->header);
    if (!stack || depth > 64 || (r->depth && !in_for) || (r->after > end && !detached) || normal > r->dispatch
        || (r->wrapped && body_first >= normal)) goto refuse;
    if (!py_recover_range(s, &body, index, body_first, normal, stack, &top, loop, depth + 1)) goto refuse;
    if (top)
    {
        if (normal >= normal_end || p[normal].id != OP(RETURN_VALUE)
            || !py_recover_range(s, &body, index, normal, normal + 1, stack, &top, loop, depth + 1) || top) goto refuse;
        ++normal;
    }
    if (for_tail)
    {
        claim(c, normal, normal + 1);
        c->edges[normal] = c->edges[handler_tail] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, PY_NO_INDEX};
        join = end;
    }
    else if (detached)
    {
        /* Both paths must resume at the same in-loop continuation. */
        if (normal != r->protected_end || handler_tail + 1 != r->alternate || !jump(c, handler_tail, normal)) goto refuse;
        join = normal;
    }
    else if (normal_end > normal && (p[normal_end - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP)
    {
        uint32_t else_first = p[normal_end - 1].target;
        if (normal + 1 != normal_end || handler_tail + 1 != r->alternate || !jump(c, handler_tail, p[handler_tail].target)
            || else_first < r->after || p[handler_tail].target < else_first || p[handler_tail].target > end) goto refuse;
        join = p[handler_tail].target;
        claim(c, normal_end - 1, normal_end); claim(c, handler_tail, r->alternate);
        if (!py_recover_range(s, &otherwise, index, else_first, join, stack, &top, loop, depth + 1) || top) goto refuse;
    }
    else
    {
        uint32_t max = r->alternate - handler_tail;
        if (max > normal_end - normal) max = normal_end - normal;
        while (common < max && same(p + normal_end - 1 - common, p + r->alternate - 1 - common)) ++common;
        if (common && p[normal_end - common].id == OP(RETURN_VALUE)) common = 0;
        if (!body.seen_return && !r->wrapped && !common) goto refuse;
        if (body.seen_return || r->wrapped)
        {
            if (normal != normal_end) goto refuse;
            if (!py_recover_range(s, &continuation, index, handler_tail, r->alternate, stack, &top, loop, depth + 1) || top) goto refuse;
        }
        else
        {
            if (handler_tail + common != r->alternate) goto refuse;
            if (!py_recover_range(s, &otherwise, index, normal, normal_end - common, stack, &top, loop, depth + 1) || top) goto refuse;
            if (!r->nested_inner
                && (!py_recover_range(s, &continuation, index, handler_tail, r->alternate, stack, &top, loop, depth + 1) || top)) goto refuse;
            claim(c, normal_end - common, normal_end);
        }
        join = r->after;
    }
    py_handler *handlers = NULL, **link = &handlers;
    for (star_handler *h = r->handlers; h; h = h->following)
    {
        py_handler *out = (py_handler *)xdc_arena_alloc(&s->arena, sizeof(*out));
        py_code type, suite;
        part(&type, c); part(&suite, c);
        if (!out) goto refuse;
        memset(out, 0, sizeof(*out));
        type.expression_base = r->depth + 4;
        suite.expression_base = r->depth + 4;
        ++suite.suspension_level;
        top = 0;
        if (!py_recover_range(s, &type, index, h->type_first, h->match, stack, &top, NULL, depth + 1)
            || type.first || top != 1) goto refuse;
        out->type = stack[0]; out->name = h->name;
        top = 0;
        if (!py_recover_range(s, &suite, index, h->first, h->end, stack, &top, NULL, depth + 1) || top) goto refuse;
        out->body = suite.first; *link = out; link = &out->next;
    }
    py_stmt *st = py_add_stmt(s, c, PS_TRY, NULL, NULL);
    if (!st) goto refuse;
    st->flags = 2u | (first == body_first && !r->nested_inner ? 1u : 0u);
    st->body = body.first; st->orelse = otherwise.first; st->handlers = handlers;
    py_table_star_layout layout = {r->first, r->protected_end, r->dispatch, r->cleanup, r->after, r->depth, r->pop, r->alternate};
    if (!py_table_region_star(s, c, st, &layout)) goto refuse;
    for (const star_handler *h = r->handlers; h; h = h->following)
        if (!py_table_region_star_handler(s, c, st, h->first, h->end, h->cleanup)) goto refuse;
    for (uint32_t i = first; i < body_first; i++) c->owners[i] = st->identity;
    if (continuation.first)
    {
        if (continuation.first == continuation.last && continuation.first->kind == PS_RETURN
            && continuation.first->a && continuation.first->a->kind == PE_CONST
            && none(s, c, continuation.first->a->first_op))
            continuation.first = continuation.last = NULL;
    }
    if (continuation.first)
    {
        st->next = continuation.first; c->last = continuation.last;
        c->seen_return = continuation.seen_return; c->return_value = continuation.return_value;
    }
    /* The source range may lie inside an outer ordinary try. Its out-of-line
     * group dispatch is consumed here and skipped in that enclosing range. */
    claim(c, r->dispatch, r->after);
    r->active = false; *after = join;
    return 1;
refuse:
    r->active = false;
    py_reason(c->result, p + first, "except* source suites or continuation copies are not proven");
    return -1;
}
