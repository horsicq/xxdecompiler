/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_epilogues.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
static bool tick(py_source *s, py_code *c)
{
    if (!s->work) { py_reason(c->result, NULL, "legacy bare epilogue proof work limit"); return false; }
    --s->work;
    return true;
}
static bool triple(const py_norm *n, uint32_t pc)
{
    return pc + 3 <= n->count && n->ops[pc].raw.id == OP(POP_TOP)
        && n->ops[pc + 1].raw.id == OP(POP_TOP) && n->ops[pc + 2].raw.id == OP(POP_TOP);
}
/* Follow only actual exception-match false edges. The complete dataflow
 * solver checked their operands, stack and saved block-state beforehand. */
static uint32_t bare(py_source *s, py_code *c, uint32_t dispatch, uint32_t end)
{
    const py_norm *n = &c->norm;
    for (unsigned count = 0; count < 64 && dispatch < end; ++count)
    {
        if (!tick(s, c)) return PY_NO_INDEX;
        if (triple(n, dispatch)) return dispatch + 3;
        if (n->ops[dispatch].raw.id != OP(DUP_TOP) || n->ops[dispatch].id != OP(COPY)
            || n->ops[dispatch].arg != 1) return PY_NO_INDEX;
        uint32_t pc = dispatch + 1;
        while (pc < end)
        {
            if (!tick(s, c)) return PY_NO_INDEX;
            const py_op *p = n->ops + pc;
            if (c->view.mode <= PY(8) ? p->raw.id == OP(COMPARE_OP) && p->raw_arg == 10
                                     : p->raw.id == OP(JUMP_IF_NOT_EXC_MATCH)) break;
            if (p->flags & (PY_JUMP | PY_SETUP | PY_STOP)) return PY_NO_INDEX;
            ++pc;
        }
        if (pc >= end) return PY_NO_INDEX;
        if (c->view.mode <= PY(8))
        {
            ++pc;
            if (pc >= end || n->ops[pc].raw.id != OP(POP_JUMP_IF_FALSE)
                || n->ops[pc].id != OP(POP_JUMP_IF_FALSE)) return PY_NO_INDEX;
        }
        const py_op *branch = n->ops + pc;
        if (!(branch->flags & PY_COND) || branch->target <= pc + 3 || branch->target >= end
            || !triple(n, pc + 1)) return PY_NO_INDEX;
        dispatch = branch->target;
    }
    return PY_NO_INDEX;
}
static bool no_entry(py_source *s, py_code *c, uint32_t first, uint32_t end)
{
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target >= first && p->target < end) return false;
    }
    return true;
}
static bool dispatch_owned(py_source *s, py_code *c, const py_cfg *g, uint32_t dispatch)
{
    for (size_t i = 0; i < g->exception_count; ++i)
    {
        if (!tick(s, c)) return false;
        const py_exception *e = g->exceptions + i;
        if (e->target != dispatch || e->handler_items != 6 || !e->first) continue;
        const py_op *p = c->norm.ops + e->first - 1;
        if (p->raw.id == (uint32_t)(c->view.mode <= PY(7) ? OP(SETUP_EXCEPT) : OP(SETUP_FINALLY))
            && (p->flags & PY_SETUP) && p->target == dispatch) return true;
    }
    return false;
}
static bool none_tail(py_source *s, py_code *c, uint32_t pc)
{
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    return pc + 2 == c->norm.count && c->norm.ops[pc].raw.id == OP(LOAD_CONST)
        && c->norm.ops[pc + 1].raw.id == OP(RETURN_VALUE)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &o) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, o, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
/* Value returns rotate the saved triple away; literal returns restore it
 * before loading the constant. These are distinct compiler schedules. */
static uint32_t return_dispatch(const py_code *c, uint32_t pc)
{
    const py_norm *n = &c->norm;
    if (n->ops[pc].raw.id != OP(RETURN_VALUE)) return PY_NO_INDEX;
    if (c->view.mode <= PY(7)) return n->ops[pc].restore_target;
    if (pc >= 2 && n->ops[pc - 1].raw.id == OP(POP_EXCEPT) && n->ops[pc - 2].raw.id == OP(ROT_FOUR))
        return n->ops[pc - 1].restore_target;
    if (pc >= 2 && n->ops[pc - 1].raw.id == OP(LOAD_CONST) && n->ops[pc - 2].raw.id == OP(POP_EXCEPT))
        return n->ops[pc - 2].restore_target;
    return PY_NO_INDEX;
}
/* Find the typed clause whose false-match edge ends exactly at `end`.
 * Earlier clauses are traversed only by their explicit next-header edge. */
static bool typed_clause(py_source *s, py_code *c, uint32_t dispatch, uint32_t end)
{
    const py_norm *n = &c->norm;
    for (unsigned count = 0; count < 64 && dispatch < end; ++count)
    {
        if (!tick(s, c)) return false;
        if (n->ops[dispatch].raw.id != OP(DUP_TOP) || n->ops[dispatch].id != OP(COPY)
            || n->ops[dispatch].arg != 1) return false;
        uint32_t pc = dispatch + 1;
        while (pc < end)
        {
            if (!tick(s, c)) return false;
            const py_op *p = n->ops + pc;
            if (c->view.mode <= PY(8) ? p->raw.id == OP(COMPARE_OP) && p->raw_arg == 10
                                     : p->raw.id == OP(JUMP_IF_NOT_EXC_MATCH)) break;
            if (p->flags & (PY_JUMP | PY_SETUP | PY_STOP)) return false;
            ++pc;
        }
        if (pc >= end) return false;
        if (c->view.mode <= PY(8))
        {
            ++pc;
            if (pc >= end || n->ops[pc].raw.id != OP(POP_JUMP_IF_FALSE)
                || n->ops[pc].id != OP(POP_JUMP_IF_FALSE)) return false;
        }
        const py_op *p = n->ops + pc;
        if (!(p->flags & PY_COND) || p->target <= pc + 3 || p->target > end || !triple(n, pc + 1)) return false;
        if (p->target == end) return true;
        dispatch = p->target;
    }
    return false;
}
static bool terminal_epilogues(py_source *s, py_code *c, const py_cfg *g)
{
    py_norm *n = &c->norm;
    for (uint32_t pc = 1; pc + 2 < n->count; ++pc)
    {
        if (!tick(s, c)) return false;
        py_op *p = n->ops + pc, *jump = p + 1;
        if (p->raw.id != OP(POP_EXCEPT) || (p->flags & PY_LEGACY_DEAD)
            || g->flow_reachable[g->block_at[pc]] || !g->flow_reachable[g->block_at[pc - 1]]
            || n->ops[pc - 1].raw.id != OP(RETURN_VALUE) || jump->raw.id != OP(JUMP_FORWARD)
            || (jump->flags & (PY_JUMP | PY_COND)) != PY_JUMP || jump->target <= pc + 2) continue;
        uint32_t dispatch = return_dispatch(c, pc - 1);
        if (dispatch == PY_NO_INDEX || !dispatch || dispatch >= pc || !dispatch_owned(s, c, g, dispatch)) continue;
        const py_op *normal = n->ops + dispatch - 1;
        bool continuation = normal->raw.id == OP(JUMP_FORWARD)
            && (normal->flags & (PY_JUMP | PY_COND)) == PY_JUMP && normal->target == jump->target;
        bool terminal = normal->raw.id == OP(RETURN_VALUE) && jump->target == pc + 3
            && n->ops[pc + 2].id == OP(RERAISE) && !n->ops[pc + 2].arg
            && n->ops[pc + 2].restore_target == dispatch && none_tail(s, c, jump->target);
        if ((!continuation && !terminal) || !typed_clause(s, c, dispatch, pc + 2)
            || !no_entry(s, c, pc, pc + 2)) continue;
        p->restore_target = dispatch;
        p->flags |= PY_LEGACY_DEAD;
        jump->flags |= PY_LEGACY_DEAD;
    }
    return !c->result->reason[0];
}
bool py_legacy_bare_epilogues(py_source *s, py_code *c, const py_cfg *g)
{
    py_norm *n = &c->norm;
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !g->exception_count || py_legacy_cleanup_erased(n)) return true;
    for (uint32_t pc = 1; pc < n->count; ++pc)
    {
        if (!tick(s, c)) return false;
        py_op *p = n->ops + pc;
        if (g->flow_reachable[g->block_at[pc]] || (p->flags & PY_LEGACY_DEAD)) continue;
        uint32_t dispatch = PY_NO_INDEX, exit = pc - 1;
        bool cleanup = p->raw.id == (uint32_t)(c->view.mode <= PY(8) ? OP(END_FINALLY) : OP(RERAISE))
            && p->id == OP(RERAISE) && !p->arg;
        if (cleanup && pc >= 2 && n->ops[exit].raw.id == OP(JUMP_FORWARD)
            && (n->ops[exit].flags & (PY_JUMP | PY_COND)) == PY_JUMP && n->ops[exit].target > pc)
        {
            --exit;
            if (n->ops[exit].raw.id == OP(POP_EXCEPT)) dispatch = n->ops[exit].restore_target;
        }
        else if (cleanup && n->ops[exit].raw.id == OP(RETURN_VALUE))
        {
            dispatch = return_dispatch(c, exit);
        }
        else if (!cleanup && c->view.mode <= PY(7) && none_tail(s, c, pc)
            && n->ops[exit].raw.id == OP(RETURN_VALUE)) dispatch = n->ops[exit].restore_target;
        if (dispatch == PY_NO_INDEX || dispatch >= exit || !g->flow_reachable[g->block_at[exit]]
            || !dispatch_owned(s, c, g, dispatch)) continue;
        uint32_t body = bare(s, c, dispatch, exit + 1);
        if (body == PY_NO_INDEX || body > exit || !no_entry(s, c, pc, pc + 1)) continue;
        if (cleanup) p->flags |= PY_LEGACY_DEAD;
        uint32_t tail = cleanup ? pc + 1 : pc;
        if (none_tail(s, c, tail) && !g->flow_reachable[g->block_at[tail]]
            && no_entry(s, c, tail, tail + 2))
        {
            n->ops[tail].flags |= PY_LEGACY_DEAD;
            n->ops[tail + 1].flags |= PY_LEGACY_DEAD;
        }
    }
    return !c->result->reason[0] && terminal_epilogues(s, c, g);
}

/* A dead unmatched reraiser lies after the bare suite's actual exit jump.
 * It must not hide that jump from the existing region-boundary logic. */
uint32_t py_legacy_bare_suite_end(const py_code *c, const exception_handler *h)
{
    uint32_t end = h->end;
    if (c->view.mode >= PY(6) && c->view.mode <= PY(9) && h->bare && end > h->first
        && c->norm.ops[end - 1].id == OP(RERAISE) && (c->norm.ops[end - 1].flags & PY_LEGACY_DEAD)) --end;
    return end;
}
/* The normal exit jumps to an out-of-line else suite; every nonterminal
 * handler jumps over that suite to the same continuation. No other edge or
 * protected entry may enter the else interval. */
uint32_t py_legacy_bare_else(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || first != r->after || first >= end
        || !r->handlers) return 0;
    uint32_t join = 0;
    bool bare_last = false;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!s->work) return 0;
        --s->work;
        uint32_t stop = py_legacy_bare_suite_end(c, h);
        if (h->name || stop <= h->first || h->tail == PY_NO_INDEX || h->tail <= h->first
            || h->tail + 1 != stop
            || ops[h->tail - 1].raw.id != OP(POP_EXCEPT) || ops[h->tail - 1].restore_target != r->dispatch
            || ops[h->tail].raw.id != OP(JUMP_FORWARD)
            || (ops[h->tail].flags & (PY_JUMP | PY_COND)) != PY_JUMP
            || ops[h->tail].target <= first || ops[h->tail].target > end) return 0;
        if (join && join != ops[h->tail].target) return 0;
        join = ops[h->tail].target;
        if (h->bare && !h->following && stop + 1 == h->end) bare_last = true;
    }
    if (!bare_last || !join) return 0;
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        if (!s->work) return 0;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if ((e->first < join && e->end > first) || (e->target >= first && e->target < join)) return 0;
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return 0;
        --s->work;
        const py_op *p = ops + pc;
        if (!(p->flags & (PY_JUMP | PY_SETUP))) continue;
        if (p->target >= first && p->target < join && (pc < first || pc >= join)
            && !(pc + 1 == r->dispatch && p->raw.id == OP(JUMP_FORWARD) && p->target == first)) return 0;
        if (pc >= first && pc < join && (p->target < first || p->target > join)) return 0;
    }
    return join;
}

/* A terminal source if/else leaves the handler's dead normal epilogue.
 * Flattening its else to a following return makes CPython omit that epilogue.
 * Reattach only a terminal suffix entered by this exact owned false edge. */
static bool expression_owner(py_source *s, py_code *suite, const py_expr *e, uint32_t owner, unsigned depth)
{
    if (!e || depth > 64 || !tick(s, suite)) return false;
    if (e->identity == owner) return true;
    if (expression_owner(s, suite, e->a, owner, depth + 1)
        || expression_owner(s, suite, e->b, owner, depth + 1)
        || expression_owner(s, suite, e->c, owner, depth + 1)) return true;
    for (size_t i = 0; e->items && i < e->count; ++i)
    {
        if (!tick(s, suite)) return false;
        if (expression_owner(s, suite, e->items[i], owner, depth + 1)) return true;
    }
    return false;
}
bool py_legacy_terminal_suite(py_source *s, const py_code *c, py_code *suite,
    const exception_handler *h, uint32_t dispatch)
{
    const py_norm *n = &c->norm;
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || h->end < h->first + 2) return true;
    uint32_t dead = h->end - 2;
    if (!dead || n->ops[dead - 1].raw.id != OP(RETURN_VALUE)
        || n->ops[dead].raw.id != OP(POP_EXCEPT) || !(n->ops[dead].flags & PY_LEGACY_DEAD)
        || n->ops[dead].restore_target != dispatch || n->ops[dead + 1].raw.id != OP(JUMP_FORWARD)
        || !(n->ops[dead + 1].flags & PY_LEGACY_DEAD)) return true;
    for (py_stmt *st = suite->first; st; st = st->next)
    {
        if (!tick(s, suite)) return false;
        if (st->kind != PS_IF || st->orelse || !st->next) continue;
        py_stmt *last = st->body, *tail = st->next;
        while (last && last->next) { if (!tick(s, suite)) return false; last = last->next; }
        while (tail->next) { if (!tick(s, suite)) return false; tail = tail->next; }
        if (!last || last->kind != PS_RETURN || tail->kind != PS_RETURN) continue;
        bool edge = false;
        for (uint32_t pc = h->first; pc < dead; ++pc)
        {
            if (!tick(s, suite)) return false;
            const py_op *p = n->ops + pc;
            if (c->owners[pc] != st->identity || p->id != OP(POP_JUMP_IF_FALSE)
                || p->target <= pc || p->target >= dead) continue;
            uint32_t target = p->target;
            if (target + 2 < dead && n->ops[target].raw.id == OP(POP_EXCEPT)
                && n->ops[target].restore_target == dispatch && n->ops[target + 1].raw.id == OP(LOAD_CONST)
                && n->ops[target + 2].raw.id == OP(RETURN_VALUE)) ++target;
            if (c->owners[target] == st->next->identity
                || expression_owner(s, suite, st->next->a, c->owners[target], 0)) edge = true;
        }
        if (!edge) continue;
        st->orelse = st->next;
        st->next = NULL;
        suite->last = st;
        return true;
    }
    py_reason(suite->result, NULL, "legacy terminal handler epilogue requires an owned terminal if/else suite");
    return false;
}
