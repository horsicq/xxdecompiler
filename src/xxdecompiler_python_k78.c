/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k78.h"
#include "xxdecompiler_python_k69.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_k74.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_k77.h"
#include "xxdecompiler_python_k82.h"
#include "xxdecompiler_python_k93.h" /* K93 */
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
static bool raw_triple(const py_norm *, uint32_t, bool);
static bool legacy(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(8) && !c->norm.generator;
}
/* K93: the protected constant loop whose first statement is a try (and the
 * try header / handler tail facts of that route) on 3.9 as well. */
static bool legacy_loop(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(9) && !c->norm.generator;
}
static bool jump(const py_op *p)
{
    return p->raw.id == OP(JUMP_ABSOLUTE)
        && (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP;
}
bool py_k78_try_header(const py_code *c, const py_try_region *r, const py_loop *loop,
    uint32_t control, uint32_t normal_end)
{
    if (!legacy_loop(c) /* K93 */ || !loop || loop->form != 2 || loop->header != r->first
        || normal_end != r->dispatch || !control || control + 1 != normal_end
        || normal_end >= c->norm.count || r->protected_end > control) return false;
    const py_op *ops = c->norm.ops;
    return ops[r->first].raw.id == (uint32_t)(c->view.mode <= PY(7) ? OP(SETUP_EXCEPT) : OP(SETUP_FINALLY))
        && ops[r->first].target == r->dispatch && ops[control - 1].raw.id == OP(POP_BLOCK)
        && jump(ops + control) && ops[control].target == loop->header;
}
static uint32_t return_end(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    if (!legacy(c) || c->view.mode > PY(7) || !(c->view.metadata.flags & 1u) || first >= end
        || end > c->norm.count || first < 3 || !raw_triple(&c->norm, first - 3, false)
        || !r->dispatch || r->dispatch >= c->norm.count || r->first >= c->norm.count
        || !c->block_count || !c->loops || !c->block_at || !c->block_first
        || c->block_at[r->first] >= c->block_count) return 0;
    const py_op *ops = c->norm.ops;
    const py_op *normal = ops + r->dispatch - 1;
    uint32_t header = normal->target;
    if (!jump(normal) || header >= r->first || header >= c->norm.count || ops[header].raw.id != OP(FOR_ITER)) return 0;
    uint32_t pop = ops[header].target;
    if (pop <= first + 2 || pop >= c->norm.count || ops[pop].raw.id != OP(POP_BLOCK)
        || !(ops[pop].flags & PY_LEGACY_LOOP) || !jump(ops + pop - 1) || ops[pop - 1].target != header
        || !(ops[pop - 1].flags & PY_LEGACY_DEAD) || ops[pop - 2].raw.id != OP(RETURN_VALUE)
        || ops[pop - 2].restore_target != r->dispatch || pop - 1 > end) return 0;
    bool enclosing = false;
    for (size_t block = 0; block < c->block_count; ++block)
    {
        if (!s->work) return 0;
        --s->work;
        if (!c->loops[block * c->block_count + c->block_at[r->first]]) continue;
        enclosing = true;
        if (c->block_first[block] != header) return 0;
    }
    if (!enclosing || py_k69_overlap(s, c, first, pop - 1)) return 0;
    for (uint32_t j = first; j < pop - 2; ++j)
    {
        if (!s->work) return 0;
        --s->work;
        if ((ops[j].flags & (PY_SETUP | PY_STOP)) || ops[j].raw.id == OP(POP_BLOCK) || ops[j].raw.id == OP(POP_EXCEPT)
            || ((ops[j].flags & PY_JUMP) && (ops[j].target < first || ops[j].target >= pop - 1))) return 0;
    }
    return pop - 1;
}
static bool bare_tail(py_source *s, const py_code *c, const py_try_region *r,
    uint32_t first, uint32_t end, uint32_t pop)
{
    if (!legacy(c) || first >= pop || pop + 3 != end || end >= c->norm.count
        || first < 3 || !raw_triple(&c->norm, first - 3, false)
        || !r->dispatch || r->dispatch >= c->norm.count || r->first >= c->norm.count
        || !c->block_count || !c->loops || !c->block_first || !c->block_at
        || c->block_at[r->first] >= c->block_count) return false;
    const py_op *ops = c->norm.ops, *normal = ops + r->dispatch - 1, *tail = ops + pop + 1;
    if (ops[pop].raw.id != OP(POP_EXCEPT) || ops[end - 1].raw.id != OP(END_FINALLY)
        || !(ops[end - 1].flags & PY_LEGACY_DEAD)
        || (ops[pop].restore_target != r->dispatch && !(ops[pop].flags & PY_LEGACY_DEAD))
        || (normal->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP
        || (tail->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP
        || (normal->raw.id != OP(JUMP_FORWARD) && normal->raw.id != OP(JUMP_ABSOLUTE))
        || normal->raw.id != tail->raw.id || normal->target != tail->target) return false;
    if (c->view.mode == PY(8) && ops[pop].restore_target != r->dispatch) return false;
    uint32_t header = PY_NO_INDEX;
    for (size_t block = 0; block < c->block_count; ++block)
    {
        if (!s->work) return false;
        --s->work;
        if (!c->loops[block * c->block_count + c->block_at[r->first]]) continue;
        if (header != PY_NO_INDEX) return false;
        header = c->block_first[block];
    }
    if (header == PY_NO_INDEX || (tail->target != header && (tail->raw.id != OP(JUMP_FORWARD) || tail->target != end))
        || py_k69_overlap(s, c, first, end)) return false;
    if (header + 1 < c->norm.count && ops[header].raw.id == OP(LOAD_CONST)
        && (ops[header + 1].flags & (PY_JUMP | PY_COND | PY_POP)) == (PY_JUMP | PY_COND | PY_POP)) return false;
    for (uint32_t pc = first; pc < pop; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = ops + pc;
        if ((p->flags & PY_SETUP) || p->raw.id == OP(POP_BLOCK) || p->raw.id == OP(POP_EXCEPT)) return false;
        if (p->raw.id == OP(BREAK_LOOP) || p->raw.id == OP(CONTINUE_LOOP))
        {
            uint32_t loop = py_k74_loop(&c->norm, pc);
            if (!py_k74_exit(&c->norm, pc) || loop >= header || ops[loop].raw.id != OP(SETUP_LOOP)
                || (ops[header].raw.id != OP(FOR_ITER) && loop + 1 != header)) return false;
            continue;
        }
        if ((p->flags & PY_JUMP) && (p->target < first || p->target > pop)) return false;
    }
    return true;
}
uint32_t py_k78_handler_bound(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    uint32_t bound = return_end(s, c, r, first, end);
    if (bound) return bound;
    if (!legacy(c) || first >= end || end > c->norm.count) return end;
    for (uint32_t pc = first; pc + 3 <= end; ++pc)
    {
        if (!s->work)
        {
            py_reason(c->result, NULL, "legacy handler boundary proof work limit");
            return PY_NO_INDEX;
        }
        --s->work;
        if (c->norm.ops[pc].raw.id == OP(POP_EXCEPT) && bare_tail(s, c, r, first, pc + 3, pc)) return pc + 3;
    }
    return end;
}
bool py_k78_return_latch(py_source *s, const py_code *c, uint32_t pc)
{
    if (!legacy(c) || c->view.mode > PY(7) || !pc || pc >= c->norm.count
        || c->norm.ops[pc - 1].raw.id != OP(RETURN_VALUE) || !jump(c->norm.ops + pc)) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        const exception_handler *h = r->handlers;
        if (!h || !h->bare || h->following || h->name || h->end != pc) continue;
        if (return_end(s, c, r, h->first, h->end) == pc) return true;
    }
    return false;
}
bool py_k78_return_loop_tail(py_source *s, const py_code *c, const py_try_region *r, const py_loop *loop)
{
    return loop && loop->form == 1 && r->after == loop->latch && py_k78_return_latch(s, c, r->after);
}
bool py_k78_handler_tails(py_source *s, py_code *c, py_stmt *st, const py_try_region *r, const py_loop *loop)
{
    if ((c->view.mode != PY(8) && c->view.mode != PY(9)) || !loop || loop->form != 2 || loop->header != r->first) return true; /* K93: 3.9 */
    const py_op *ops = c->norm.ops;
    py_handler *out = st->handlers;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!s->work || !out) return false;
        --s->work;
        py_stmt *last = out->body, *before = NULL;
        while (last && last->next)
        {
            if (!s->work) return false;
            --s->work;
            before = last;
            last = last->next;
        }
        /* An implicit restored handler tail has one POP_EXCEPT. A source
         * continue has its own restored exit and leaves a second, dead
         * compiler cleanup. Its source statement must remain explicit. */
        if (last && last->kind == PS_CONTINUE && h->pop < h->end && h->tail == h->pop + 1
            && h->tail < c->norm.count && c->owners[h->tail] == last->identity
            && ops[h->pop].raw.id == OP(POP_EXCEPT) && ops[h->pop].restore_target == r->dispatch
            && jump(ops + h->tail) && ops[h->tail].target == loop->header)
        {
            if (before) before->next = NULL;
            else last->kind = PS_PASS;
            c->owners[h->tail] = PY_NO_INDEX;
            c->edges[h->tail] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
        }
        out = out->next;
    }
    return !out;
}
bool py_k78_bare_loop(py_source *s, const py_code *c, const py_try_region *r, const exception_handler *h)
{
    bool ok = h->bare && !h->name && return_end(s, c, r, h->first, h->end) == h->end;
    ok = ok || (h->bare && !h->name && !h->effectful_tail && h->pop < h->end && h->tail == h->pop + 1
        && bare_tail(s, c, r, h->first, h->end, h->pop));
    if (ok) py_legacy_test_lines_mark(c);
    return ok;
}
bool py_k78_cleanup_none(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(7);
}
bool py_k78_handler_none(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(8);
}
bool py_k78_cleanup_constants(py_source *s, const py_code *c)
{
    if (!py_k78_cleanup_none(c) || ((c->view.metadata.flags & 1u) && !c->class_body)) return true;
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(&c->norm); r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->terminal)
        {
            py_reason(c->result, r->end < c->norm.count ? c->norm.ops + r->end : NULL,
                "legacy module cleanup requires its END_FINALLY boundary");
            return false;
        }
    }
    return true;
}
static bool raw_triple(const py_norm *n, uint32_t first, bool bound)
{
    if (first >= n->count || n->count - first < 3) return false;
    const py_op *p = n->ops + first;
    return p[0].raw.id == OP(POP_TOP) && p[2].raw.id == OP(POP_TOP)
        && (p[1].raw.id == OP(POP_TOP) || (bound && (p[1].raw.id == OP(STORE_FAST)
            || p[1].raw.id == OP(STORE_NAME) || p[1].raw.id == OP(STORE_DEREF) || p[1].raw.id == OP(STORE_GLOBAL))));
}
static bool raw_headers(const py_norm *n, uint32_t first, uint32_t end, size_t *work)
{
    for (uint32_t j = first; j < end; ++j)
    {
        if (!*work) return false;
        --*work;
        const py_op *p = n->ops + j;
        if (p->raw.id == OP(COMPARE_OP) && p->raw_arg == 10
            && (end - j < 5 || p[1].raw.id != OP(POP_JUMP_IF_FALSE) || !raw_triple(n, j + 2, true))) return false;
        if ((p->raw.id == OP(SETUP_EXCEPT) || p->raw.id == OP(SETUP_FINALLY))
            && p->target < n->count && n->ops[p->target].raw.id == OP(POP_TOP)
            && !raw_triple(n, p->target, false)) return false;
    }
    return true;
}
int py_k78_protected_loop(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_loop *outer, unsigned depth, uint32_t *after)
{
    if (!legacy_loop(c) /* K93 */ || !c->exception_count || pc >= end || end > c->norm.count || depth >= 64) return 0;
    if (c->view.mode == PY(9) && !py_k93_threaded_tests(s, c)) return 0; /* K93 */
    const py_op *ops = c->norm.ops;
    uint32_t header = pc, latch = PY_NO_INDEX, exit = PY_NO_INDEX, pop = PY_NO_INDEX;
    if (c->view.mode <= PY(7))
    {
        if (ops[pc].raw.id != OP(SETUP_LOOP) || !(ops[pc].flags & PY_LEGACY_LOOP)) return 0;
        header = pc + 1;
        exit = ops[pc].target;
        if (exit > end) /* K82: SETUP_LOOP threaded through the suite end jump behind its POP_BLOCK */
        {
            uint32_t threaded = py_k82_threaded_pop(s, c, pc, end);
            if (threaded == PY_NO_INDEX) return s->work ? 0 : -1;
            exit = threaded + 1;
        }
        if (exit <= header + 2 || exit > end || ops[exit - 1].raw.id != OP(POP_BLOCK)
            || !(ops[exit - 1].flags & PY_LEGACY_LOOP)) return 0;
        pop = exit - 1;
        latch = pop - 1;
        /* I12: K77's fact for the same construct: nothing jumps to the
         * inaccessible loop POP_BLOCK (py_k77_loop_pop). */
        if (py_k77_loop_pop(s, c, pc, end) != pop) return s->work ? 0 : -1;
    }
    else
    {
        if (ops[pc].raw.id != OP(SETUP_FINALLY) || (outer && outer->header == pc)
            || !c->block_count || !c->loops || !c->block_at) return 0;
        if (!c->loops[(size_t)c->block_at[pc] * c->block_count + c->block_at[pc]])
        {
            /* A try that returns has no normal back edge. Its restored
             * handler jumps to SETUP_FINALLY and leaves a dead latch. */
            bool retry = false;
            for (const py_try_region *r = c->tries; r; r = r->next)
            {
                if (!s->work) return -1;
                --s->work;
                const exception_handler *h = r->handlers;
                if (r->first == pc && r->dispatch && r->dispatch < end && r->after < end
                    && h && !h->following && h->end <= end
                    && ops[r->dispatch - 1].id == OP(RETURN_VALUE) && (ops[r->after].flags & PY_LEGACY_DEAD)
                    && jump(ops + r->after) && ops[r->after].target == pc && h->tail < h->end
                    && h->pop < h->tail && ops[h->pop].raw.id == OP(POP_EXCEPT)
                    && jump(ops + h->tail) && ops[h->tail].target == pc) retry = true;
            }
            if (!retry) return 0;
        }
        for (uint32_t j = pc + 1; j < end; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            if (jump(ops + j) && ops[j].target == pc) latch = j;
        }
        if (latch == PY_NO_INDEX) return 0;
        exit = latch + 1;
    }
    if (!jump(ops + latch) || ops[latch].target != header || (outer && outer->header == header)) return 0;
    bool found = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (r->first == header && r->after <= latch) found = true;
    }
    if (!found) return 0;
    if (!raw_headers(&c->norm, header, latch, &s->work)) return s->work ? 0 : -1;
    for (uint32_t j = header; j < latch; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP) || (p->flags & PY_SETUP) || (p->target >= header && p->target <= latch)) continue;
        if (p->target != exit || (p->flags & PY_COND)
            || p->raw.id != (uint32_t)(c->view.mode <= PY(7) ? OP(BREAK_LOOP) : OP(JUMP_ABSOLUTE))) return 0;
    }
    py_loop child = {header, exit, exit, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, outer};
    py_code body = *c;
    body.first = body.last = NULL;
    body.seen_return = false;
    body.return_value = NULL;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!stack || !py_recover_range(s, &body, index, header, latch, stack, &top, &child, depth + 1) || top
        || !body.first || body.first->kind != PS_TRY) return -1;
    py_expr *test = py_new_expr(s, PE_NAME);
    if (!test) return -1;
    test->text = c->view.mode <= PY(7) ? "1" : "True";
    test->flags = 1;
    py_stmt *loop = py_add_stmt(s, c, PS_WHILE, test, NULL);
    if (!loop) return -1;
    loop->body = body.first;
    /* A setup is the first source operation of its try statement. Giving
     * that operation to the compound node also preserves K63's loop header
     * label, which would otherwise start at the first protected expression. */
    c->owners[header] = body.first->identity;
    loop->flags |= UINT32_C(0x10000);
    if (c->view.mode <= PY(7)) c->owners[pc] = c->owners[pop] = PY_NO_INDEX;
    c->owners[latch] = loop->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, header, loop->identity};
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    *after = exit;
    return 1;
}
bool py_k78_loop_facts(py_source *s, py_code *c, uint32_t setup, uint32_t exit)
{
    /* I12: K78's raw facts on a protected 3.6/3.7 constant loop that K77's
     * route (py_legacy_infinite_loop) admitted: every exception-match and
     * handler header in the body keeps its raw pops, and the loop admission
     * runs the shared physical-line proof. */
    if (!legacy(c) || c->view.mode > PY(7) || !c->exception_count) return true;
    if (exit < setup + 3 || exit > c->norm.count) return false;
    if (!raw_headers(&c->norm, setup + 1, exit - 2, &s->work))
    {
        if (!s->work) return false;
        py_reason(c->result, c->norm.ops + setup, "legacy protected constant loop handler header lacks its raw compiler pops");
        return false;
    }
    py_legacy_test_lines_mark(c);
    return true;
}
bool py_k78_protected_else(const py_norm *n, const uint32_t *scope, const uint32_t *pop,
    uint32_t setup, size_t *work)
{
    if (!n || !scope || !pop || !work || setup >= n->count) return false;
    const py_op *ops = n->ops;
    uint32_t close = pop[setup], end = ops[setup].target, header = PY_NO_INDEX;
    if (ops[setup].raw.id != OP(SETUP_LOOP) || close <= setup + 2 || close >= n->count
        || end <= close + 1 || end >= n->count || end - close > 65
        || ops[close].raw.id != OP(POP_BLOCK) || !jump(ops + close - 1)
        || scope[close + 1] != scope[setup]) return false;
    for (uint32_t j = setup + 1; j < close; ++j)
    {
        if (!*work) return false;
        --*work;
        if (scope[j] != setup || ops[j].raw.id != OP(FOR_ITER)) continue;
        if (header != PY_NO_INDEX || ops[j].target != close) return false;
        header = j;
    }
    if (header == PY_NO_INDEX || ops[close - 1].target != header) return false;
    if (!raw_headers(n, setup + 1, close, work)) return false;
    for (uint32_t j = close + 1; j < end; ++j)
    {
        if (!*work) return false;
        --*work;
        const py_op *p = ops + j;
        if (scope[j] != scope[setup] || (p->flags & (PY_JUMP | PY_SETUP))
            || p->raw.id == OP(POP_BLOCK) || p->raw.id == OP(POP_EXCEPT)
            || p->raw.id == OP(END_FINALLY) || p->raw.id == OP(BREAK_LOOP) || p->raw.id == OP(CONTINUE_LOOP)
            || ((p->flags & PY_STOP) && j + 1 != end)) return false;
    }
    return true;
}
/* A protected test still goes through CPython's constant-folding pass. A
 * multi-op literal test cannot be printed as that expression: its compiler
 * spelling would lose operations, or the test itself. Synthetic constant
 * loops have no expression origin and are proved by their raw loop shape. */
static int constant_test(py_source *s, const py_expr *e, unsigned depth)
{
    if (!e || depth >= 64 || !s->work) return -1;
    --s->work;
    if (e->kind == PE_CONST || (e->kind == PE_NAME && (e->flags & 1u))) return 1;
    int a = e->a ? constant_test(s, e->a, depth + 1) : 0;
    int b = e->b ? constant_test(s, e->b, depth + 1) : 0;
    int d = e->c ? constant_test(s, e->c, depth + 1) : 0;
    if (a < 0 || b < 0 || d < 0) return -1;
    bool items = true;
    for (size_t j = 0; j < e->count; ++j)
    {
        int item = constant_test(s, e->items[j], depth + 1);
        if (item < 0) return -1;
        if (!item) items = false;
    }
    if ((e->kind == PE_UNARY && a) || (e->kind == PE_BINARY && a && b)
        || (e->kind == PE_BOOL && (a || b)) || (e->kind == PE_TUPLE && items)
        || (e->kind == PE_CONDITIONAL && a)) return -1;
    return 0;
}
static bool break_spelling(py_source *s, const py_code *c, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_WHILE && st->a && st->a->first_op != PY_NO_INDEX
            && constant_test(s, st->a, 0) != 0)
        {
            py_reason(c->result, NULL, "legacy protected while test would be constant-folded");
            return false;
        }
        if (c->view.mode == PY(8) && st->kind == PS_BREAK)
        {
            uint32_t jumps = 0;
            for (uint32_t pc = 0; pc < c->norm.count; ++pc)
            {
                if (!s->work) return false;
                --s->work;
                if (c->owners[pc] != st->identity || !(c->norm.ops[pc].flags & PY_JUMP)) continue;
                if (!jump(c->norm.ops + pc) || ++jumps != 1) return false;
            }
            if (jumps != 1) return false;
        }
        if (!break_spelling(s, c, st->body, depth + 1) || !break_spelling(s, c, st->orelse, depth + 1)
            || !break_spelling(s, c, st->finalbody, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!break_spelling(s, c, h->body, depth + 1)) return false;
    }
    return true;
}
bool py_k78_input(py_source *s, const py_code *c)
{
    if (!legacy(c) || !c->exception_count) return true;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        if (p->raw.id == OP(FOR_ITER) && p->target && p->target < c->norm.count
            && c->norm.ops[p->target - 1].raw.id == OP(END_FINALLY))
        {
            py_reason(c->result, p, "legacy protected for lacks its compiler latch after END_FINALLY");
            return false;
        }
    }
    if (!break_spelling(s, c, c->first, 0))
    {
        py_reason(c->result, NULL, "legacy protected break requires its absolute jump spelling");
        return false;
    }
    return true;
}
