/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_static_attributes.h"
#include "xxdecompiler_python_damaged.h"
#include "xxdecompiler_python_precedence.h"
#include "xxdecompiler_python_comp_tail.h"
#include "xxdecompiler_python_comp_filters.h"
#include "xxdecompiler_python_tail_k33.h"
#include "xxdecompiler_python_syntax.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_comp65.h"
#include "xxdecompiler_python_r6.h"
#include "xxdecompiler_python_legacy_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py_legacy_class_qualname(py_source *s, py_code *c, const char *value)
{
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name || !c->qualname || strcmp(name, c->qualname) || c->parent >= s->count) return false;
    py_code *parent = s->codes + c->parent;
    if (parent == s->codes + s->root) return !strcmp(name, value);
    if (!parent->qualname) return false;
    const char *separator = !(parent->view.metadata.flags & 1u) ? "." : ".<locals>.";
    size_t n = strlen(parent->qualname), m = strlen(separator);
    return strlen(value) == n + m + strlen(name) && !strncmp(value, parent->qualname, n)
        && !strncmp(value + n, separator, m) && !strcmp(value + n + m, name);
}

/* Comprehension clauses are recovered in evaluation order. The enclosing
 * expression stack is never used as a statement stack for the implicit loop. */
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
static bool expression(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_expr **values, size_t *count, unsigned depth)
{
    py_code part = *c;
    part.first = part.last = NULL;
    part.seen_return = false;
    part.return_value = NULL;
    if (!py_recover_range(s, &part, index, first, end, values, count, NULL, depth + 1) || part.first || part.seen_return)
        return false;
    return true;
}
static py_comp_clause *clause(py_source *s, py_expr *e, bool filter)
{
    py_comp_clause *p = (py_comp_clause *)xdc_arena_alloc(&s->arena, sizeof(*p));
    if (!p || !tick(s)) return NULL;
    memset(p, 0, sizeof(*p));
    p->filter = filter;
    py_comp_clause **link = &e->clauses;
    while (*link)
    {
        if (!tick(s)) return NULL;
        link = &(*link)->next;
    }
    *link = p;
    return p;
}
static py_expr *negate(py_source *s, py_expr *a)
{
    if (a && a->kind == PE_COMPARE && a->text
        && (!strcmp(a->text, "is") || !strcmp(a->text, "is not")
            || !strcmp(a->text, "in") || !strcmp(a->text, "not in"))) return NULL;
    py_expr *e = py_new_expr(s, PE_UNARY);
    if (e) e->a = a, e->text = "not ";
    return e;
}
static bool target(py_source *s, py_code *c, size_t index, uint32_t *pc, uint32_t end,
    py_expr **out, bool *line_nop, unsigned depth)
{
    py_expr *value = py_new_expr(s, PE_UNPACK);
    py_expr **stack = py_items(s, PY_MAX_STACK);
    py_code part = *c;
    size_t top = 1;
    if (!value || !stack) return false;
    stack[0] = value;
    part.first = part.last = NULL;
    part.seen_return = false;
    bool started = false;
    if (line_nop) *line_nop = false;
    /* Reuse the ordinary unpacking semantics, but stop exactly when the
     * iteration value has been bound. No arbitrary body stores are removed.
     * A 3.11 line marker before the binding proves the multiline clause
     * layout; subscript and attribute targets evaluate their container or
     * index expressions before the store. */
    while (*pc < end && top)
    {
        const py_op *p = c->norm.ops + *pc;
        if (p->flags & PY_GEN_SKIP) { c->owners[*pc] = PY_NO_INDEX; ++*pc; continue; }
        if (p->id == OP(NOP) && !started && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11)
            && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13))
        {
            if (line_nop) *line_nop = true;
            ++*pc;
            continue;
        }
        if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_STOP | PY_GEN_EXPR)) || p->id == OP(NOP)
            || p->id == OP(YIELD_VALUE) || p->id == OP(RETURN_VALUE) || p->id == OP(RAISE_VARARGS)
            || !py_recover_range(s, &part, index, *pc, *pc + 1, stack, &top, NULL, depth + 1)
            || part.first || part.seen_return) return false;
        started = true;
        ++*pc;
    }
    if (top || !value->a) return false;
    *out = value;
    return true;
}
/* A conditional expression used as a comprehension filter whose true arm is
 * a truthy constant is compiled as a truthiness branch: the constant arm
 * jumps straight to the loop body and the other arm is evaluated and tested.
 * Rebuild the elided source expression with canonical True. */
static int ifexp_filter(py_source *s, py_code *c, size_t index, py_expr *e, uint32_t c1,
    uint32_t header, uint32_t stop, py_expr *cond_value, unsigned depth,
    py_expr **out_test, uint32_t *out_body, uint32_t *out_branch)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !cond_value || c1 >= stop) return 0;
    const py_op *p = ops + c1;
    if ((p->flags & PY_COND) != PY_COND
        || (p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_NOT_NONE))) return 0;
    uint32_t else_start = p->target, body;
    if (else_start != c1 + 2 || else_start >= stop || !jump(ops + c1 + 1)) return 0;
    body = ops[c1 + 1].target;
    if (body <= else_start || body >= stop) return 0;
    uint32_t c2 = else_start;
    while (c2 < stop && !(ops[c2].flags & (PY_JUMP | PY_STOP)))
    {
        if (!tick(s)) return -1;
        ++c2;
    }
    if (c2 == else_start || c2 >= stop || !(ops[c2].flags & PY_COND)) return 0;
    py_expr **values = py_items(s, PY_MAX_STACK);
    size_t count = 0;
    if (!values || !expression(s, c, index, else_start, c2, values, &count, depth)
        || count != 1 || !values[0]) return 0;
    py_expr *else_value = values[0];
    const py_op *q = ops + c2;
    if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 11))
    {
        if (q->id != OP(POP_JUMP_IF_FALSE) || q->target != header || body != c2 + 1) return 0;
    }
    else
    {
        if (q->id != OP(POP_JUMP_IF_TRUE) || q->target != body || body != c2 + 2
            || !jump(ops + c2 + 1) || ops[c2 + 1].target != header) return 0;
    }
    py_expr *cond = py_branch_condition(s, p, cond_value);
    py_expr *truth = py_new_expr(s, PE_NAME), *fold = py_new_expr(s, PE_CONDITIONAL);
    if (!cond || !truth || !fold) return -1;
    truth->text = "True"; truth->flags = 1;
    fold->a = cond; fold->b = truth; fold->c = else_value;
    fold->first_op = cond_value->first_op;
    c->owners[c1] = c->owners[c1 + 1] = c->owners[c2] = e->identity;
    c->norm.ops[c1 + 1].comp_filter_jump = true;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12))
    {
        c->owners[c2 + 1] = e->identity;
        c->edges[c2 + 1] = (py_edge_annotation){PY_EDGE_LATCH, header, e->identity};
    }
    *out_test = fold;
    *out_body = body;
    *out_branch = c2;
    return 1;
}
/* A chained comparison used directly as a comprehension filter keeps its
 * middle value on the stack between tests. Every earlier failed test jumps to
 * one cleanup POP_TOP block; the last test rejects through a backward edge to
 * the loop header while acceptance reaches the same body as plain filters.
 * This is the comprehension counterpart of the statement chain proof. */
static int chain_filter(py_source *s, py_code *c, size_t index, py_expr *e, uint32_t t1,
    uint32_t header, uint32_t stop, py_expr **values, unsigned depth,
    py_expr **out_test, uint32_t *out_body, uint32_t *out_branch, bool *out_multiline)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !values || values[1]->kind != PE_COMPARE || values[0] != values[1]->b
        || t1 >= stop || stop > c->norm.count) return 0;
    const py_op *first = ops + t1;
    if ((first->flags & PY_COND) != PY_COND || first->id != OP(POP_JUMP_IF_FALSE)) return 0;
    uint32_t cleanup = first->target;
    if (cleanup <= t1 + 2 || cleanup + 2 >= stop || ops[cleanup].id != OP(POP_TOP)
        || !jump(ops + cleanup + 1)) return 0;
    uint32_t cleanup_target = ops[cleanup + 1].target, latch = stop - 1;
    if (!jump(ops + latch) || ops[latch].target != header)
    {
        /* Inline async loops keep hidden CLEANUP_THROW / resume plumbing
         * between the body latch and END_ASYNC_FOR. */
        for (uint32_t j = stop; j-- > header + 1; )
            if (jump(ops + j) && ops[j].target == header
                && (j + 1 == stop || py_gen_unreachable(&c->norm, j + 1, stop)))
            { latch = j; break; }
    }
    if (!jump(ops + latch) || ops[latch].target != header) return 0;
    if (cleanup_target != latch && cleanup_target != header) return 0;
    enum { CAP = 64 };
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN);
    if (!chain || !(chain->items = py_items(s, CAP))) return -1;
    chain->items[chain->count++] = values[1];
    chain->first_op = values[1]->first_op;
    py_expr *middle = values[0];
    uint32_t tests[CAP]; unsigned count = 0;
    tests[count++] = t1;
    uint32_t test = t1, final = PY_NO_INDEX;
    while (test < cleanup)
    {
        if (count >= CAP) return -1;
        uint32_t at = test + 1, next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!tick(s)) return -1;
            ++next;
        }
        if (next == at || next >= cleanup || !(ops[next].flags & PY_COND)) return 0;
        values[0] = middle;
        size_t vt = 1;
        if (!expression(s, c, index, at, next, values, &vt, depth) || vt != 1
            || values[0]->kind != PE_COMPARE || values[0]->a != middle) return 0;
        chain->items[chain->count++] = values[0];
        const py_op *q = ops + next;
        if (q->target == cleanup)
        {
            if (q->id != OP(POP_JUMP_IF_FALSE)) return 0;
            tests[count++] = next;
            test = next;
            continue;
        }
        final = next;
        tests[count++] = final;
        break;
    }
    if (final == PY_NO_INDEX || chain->count < 2) return 0;
    const py_op *q = ops + final;
    uint32_t body, body_jump;
    bool threaded = c->view.mode <= XXBYTE_PYTHON_MODE(3, 11)
        || (q->id == OP(POP_JUMP_IF_FALSE) && q->target == latch);
    if (threaded)
    {
        if (q->id != OP(POP_JUMP_IF_FALSE) || (q->target != header && q->target != latch)
            || cleanup != final + 2) return 0;
        body_jump = final + 1;
        if (!jump(ops + body_jump)) return 0;
        body = ops[body_jump].target;
    }
    else
    {
        if (q->id != OP(POP_JUMP_IF_TRUE) || q->target != final + 2 || cleanup != final + 3
            || !jump(ops + final + 1) || ops[final + 1].target != header) return 0;
        body_jump = final + 2;
        if (!jump(ops + body_jump)) return 0;
        body = ops[body_jump].target;
    }
    if (body != cleanup + 2 || body >= latch) return 0;
    for (unsigned i = 0; i < count; i++) c->owners[tests[i]] = e->identity;
    c->owners[cleanup] = c->owners[cleanup + 1] = chain->identity;
    c->owners[body_jump] = chain->identity;
    c->norm.ops[cleanup + 1].comp_filter_jump = true;
    c->norm.ops[body_jump].comp_filter_jump = true;
    c->norm.ops[latch].comp_filter_jump = true;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && !threaded)
    {
        c->owners[final + 1] = e->identity;
        c->edges[final + 1] = (py_edge_annotation){PY_EDGE_LATCH, header, e->identity};
    }
    if (cleanup_target == header)
        c->edges[cleanup + 1] = (py_edge_annotation){PY_EDGE_LATCH, header, e->identity};
    *out_test = chain;
    *out_body = body;
    *out_branch = final;
    *out_multiline = c->view.mode == XXBYTE_PYTHON_MODE(3, 12) && threaded;
    return 1;
}
static bool loop_body(py_source *s, py_code *c, size_t index, py_expr *e, uint32_t header,
    py_expr *iterable, uint32_t *after, unsigned level, unsigned depth)
{
    if (depth > 64 || level > 64 || header >= c->norm.count || !tick(s)) return false;
    const py_op *ops = c->norm.ops;
    uint32_t stop = ops[header].target, pc = header + 1;
    if (ops[header].id != OP(FOR_ITER) || stop <= pc || stop > c->norm.count) return false;
    bool inline_async = (ops[header].flags & PY_ASYNC_FOR) && level > 1 && stop < c->norm.count
        && (ops[stop].flags & PY_GEN_SKIP);
    bool latch_early = false;
    py_comp_clause *cl = clause(s, e, false);
    uint32_t target_first = pc;
    bool line_nop = false;
    if (!cl || !target(s, c, index, &pc, stop, &cl->target, &line_nop, depth)) return false;
    if (line_nop) cl->target_break = true;
    /* The clause target shares the comprehension expression's printed line.
     * Protocol instructions skipped by the target proof keep their sentinel. */
    for (uint32_t j = target_first; j < pc; j++)
        if (!(ops[j].flags & PY_GEN_SKIP)) c->owners[j] = e->identity;
    cl->value = iterable;
    cl->asynchronous = (ops[header].flags & PY_ASYNC_FOR) != 0;
    while (pc < stop)
    {
        if (!tick(s)) return false;
        if (ops[pc].flags & PY_GEN_SKIP) { c->owners[pc++] = PY_NO_INDEX; continue; }
        /* A final backedge belongs to this comprehension's implicit loop. */
        if (jump(ops + pc) && ops[pc].target == header)
        {
            if (pc + 1 == stop || py_gen_unreachable(&c->norm, pc + 1, stop))
            {
                c->edges[pc] = (py_edge_annotation){PY_EDGE_LATCH, header, e->identity};
                while (pc < stop) c->owners[pc++] = e->identity;
                break;
            }
            if (inline_async)
            {
                /* The inline async loop's END_ASYNC_FOR handler is out of
                 * line; its latch ends the source loop body here. */
                c->owners[pc] = e->identity;
                c->edges[pc] = (py_edge_annotation){PY_EDGE_LATCH, header, e->identity};
                ++pc;
                latch_early = true;
                break;
            }
        }
        uint32_t split = pc;
        while (split < stop && (!(ops[split].flags & PY_JUMP) || py_comp_value_join(c, split, stop) > split) && ops[split].id != OP(LIST_APPEND)
            && ops[split].id != OP(SET_ADD) && ops[split].id != OP(MAP_ADD))
        {
            if (!tick(s)) return false;
            /* An inlined nested comprehension is one expression region. */
            if (ops[split].flags & PY_JUMP) split = py_comp_value_join(c, split, stop);
            else if (ops[split].id == OP(LOAD_FAST_AND_CLEAR))
            {
                uint32_t j = split;
                while (j < stop && ops[j].id != OP(FOR_ITER)) ++j;
                if (j >= stop || ops[j].target >= stop) return false;
                j = ops[j].target;
                if (j < stop && ops[j].id == OP(END_FOR)) ++j;
                if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && j < stop && ops[j].id == OP(POP_TOP)) ++j;
                if (j >= stop || ops[j].id != OP(SWAP)) return false;
                ++j;
                while (j < stop && ops[j].id == OP(STORE_FAST)) ++j;
                split = j;
            }
            else ++split;
        }
        if (split >= stop) return false;
        py_expr **values = py_items(s, PY_MAX_STACK);
        size_t count = 0;
        if (!values || !expression(s, c, index, pc, split, values, &count, depth)) return false;
        const py_op *p = ops + split;
        if (count == 2 && (p->flags & PY_COND))
        {
            py_expr *chain_test = NULL;
            uint32_t chain_body = 0, chain_branch = 0;
            bool chain_multiline = false;
            int chained = chain_filter(s, c, index, e, split, header, stop, values, depth,
                &chain_test, &chain_body, &chain_branch, &chain_multiline);
            if (chained < 0) return false;
            if (chained > 0)
            {
                py_comp_clause *filter = clause(s, e, true);
                if (!filter) return false;
                filter->value = chain_test;
                filter->branch = chain_branch;
                filter->plain_edge = true;
                /* 3.12 chooses the threaded rejection layout when the filter
                 * starts on a later source line; the compiled edge shape is
                 * the proof of that line break. */
                if (chain_multiline) e->flags |= 4u;
                pc = chain_body;
                continue;
            }
        }
        if (count == 1 && (p->flags & PY_COND))
        {
            py_expr *fold_test = NULL;
            uint32_t fold_body = 0, fold_branch = 0;
            int folded = ifexp_filter(s, c, index, e, split, header, stop, values[0], depth,
                &fold_test, &fold_body, &fold_branch);
            if (folded < 0) return false;
            if (folded > 0)
            {
                py_comp_clause *filter = clause(s, e, true);
                if (!filter) return false;
                filter->value = fold_test;
                filter->branch = fold_branch;
                filter->plain_edge = true;
                pc = fold_body;
                continue;
            }
        }
        if (p->id == OP(FOR_ITER))
        {
            if (count != 1 || values[0]->kind != PE_ITERATOR) return false;
            if (((p->flags & PY_ASYNC_FOR) != 0) != ((values[0]->flags & 1) != 0)) return false;
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && split >= 2 && ops[split - 1].id == OP(GET_ITER)
                && ops[split - 2].id == OP(GET_ITER) && values[0]->a && values[0]->a->kind == PE_ITERATOR)
                values[0] = values[0]->a;
            uint32_t next;
            py_code nested = *c;
            ++nested.expression_base;
            if (!loop_body(s, &nested, index, e, split, values[0]->a, &next, level + 1, depth + 1)) return false;
            if (p->flags & PY_ASYNC_FOR)
            {
                /* The out-of-line END_ASYNC_FOR handler returns through the
                 * enclosing loop's latch (possibly via its shared latch). */
                uint32_t q = p->target + 1;
                while (q < c->norm.count && (ops[q].flags & PY_GEN_SKIP)) ++q;
                if (q < c->norm.count && jump(ops + q))
                {
                    uint32_t t = ops[q].target;
                    if (t == header || (t < c->norm.count && jump(ops + t) && ops[t].target == header))
                    {
                        c->owners[q] = e->identity;
                        c->edges[q] = (py_edge_annotation){PY_EDGE_LATCH, t, e->identity};
                        if (t != header && !c->owners[t])
                        {
                            c->owners[t] = e->identity;
                            c->edges[t] = (py_edge_annotation){PY_EDGE_LATCH, header, e->identity};
                        }
                    }
                }
            }
            pc = next;
            continue;
        }
        if (p->id == OP(LIST_APPEND) || p->id == OP(SET_ADD) || p->id == OP(MAP_ADD))
        {
            if (e->a || count != (e->arg == OP(BUILD_MAP) ? 2u : 1u) || p->arg != level + 1
                || p->id != (uint32_t)(e->arg == OP(BUILD_MAP) ? OP(MAP_ADD) : e->arg == OP(BUILD_SET) ? OP(SET_ADD) : OP(LIST_APPEND)))
                return false;
            e->a = values[0];
            e->b = count == 2 ? values[1] : NULL;
            /* MAP_ADD changed from value/key to key/value in CPython 3.8. */
            if (count == 2 && c->view.mode < XXBYTE_PYTHON_MODE(3, 8))
            { e->a = values[1]; e->b = values[0]; }
            c->owners[split] = e->identity;
            pc = split + 1;
            continue;
        }
        if (count == 1)
        {
            py_expr *test = NULL;
            uint32_t next;
            int latch_filter = py_comp_latch_filter(s, c, split, header, stop, values[0], &test, &next);
            if (latch_filter < 0) return false;
            if (latch_filter > 0)
            {
                if (!py_comp_filter_clause(s, e, test, p->target == stop - 1)) return false;
                e->flags |= 8u;
                for (uint32_t j = split; j < next; j++) c->owners[j] = e->identity;
                pc = next;
                continue;
            }
        }
        if (count == 1 && (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE)))
        {
            py_comp_clause *none_filter;
            bool none_latch = false;
            py_expr *accepted = py_comp_none_filter(s, c, split, header, stop, values[0], &none_latch);
            if (!accepted)
            {
                /* Not a rejection edge: the None test may open an OR filter. */
                uint32_t none_after;
                if (py_comp_or_filter(s, c, index, split, header, stop, values[0], &accepted, &none_after, depth) <= 0
                    || !(none_filter = clause(s, e, true))) return false;
                none_filter->value = accepted;
                pc = none_after;
                continue;
            }
            if (!(none_filter = clause(s, e, true))) return false;
            none_filter->value = accepted;
            none_filter->branch = split; none_filter->plain_edge = true; none_filter->latch_edge = none_latch;
            c->owners[split] = e->identity;
            pc = split + 1;
            continue;
        }
        if (count != 1 || (p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE))) return false;
        py_expr *or_value = NULL;
        uint32_t or_after;
        int combined = py_comp_or_filter(s, c, index, split, header, stop, values[0], &or_value, &or_after, depth);
        if (combined < 0) return false;
        if (combined > 0) {
            py_comp_clause *filter = clause(s, e, true);
            if (!filter) return false;
            filter->value = or_value;
            uint32_t accept = or_after;
            bool explicit_reject = accept && accept < c->norm.count
                && (ops[accept - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP && ops[accept - 1].target == header;
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
                && !explicit_reject) filter->target_break = true;
            pc = or_after;
            continue;
        }
        bool negative = p->id == OP(POP_JUMP_IF_TRUE), latch_edge = false;
        uint32_t next = split + 1;
        if (p->target == header)
        {
            /* 3.10/3.11 filter edge goes directly back to FOR_ITER. */
        }
        else if (next < stop && jump(ops + next) && ops[next].target == header && p->target == next + 1)
        {
            /* 3.12/3.13 use a small explicit rejection backedge. */
            negative = !negative;
            c->owners[next] = e->identity;
            c->edges[next] = (py_edge_annotation){PY_EDGE_LATCH, header, e->identity};
            ++next;
        }
        else if (py_comp_latch_edge(c, split, header, stop)) latch_edge = true;
        else
        {
            uint32_t t = p->target;
            if (!((ops[header].flags & PY_ASYNC_FOR) && level > 1 && t < stop && t < c->norm.count
                    && jump(ops + t) && ops[t].target == header)) return false;
        }
        /* The 3.6 peephole pass turns "UNARY_NOT; POP_JUMP_IF_FALSE" into
         * POP_JUMP_IF_TRUE, except for an operand of an and-chain. A not
         * that survived therefore belongs to "a and not b" / "not a and b":
         * separate filters would compile to the rewritten jump. */
        bool value_not = c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && !negative && split
            && ops[split - 1].id == OP(UNARY_NOT) && values[0]->kind == PE_UNARY;
        py_comp_clause *last = NULL;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6))
            for (py_comp_clause *seen = e->clauses; seen; seen = seen->next)
            {
                if (!tick(s)) return false;
                last = seen;
            }
        if (last && last->filter && !negative && ((value_not && last->legacy_join) || last->legacy_join == 1))
        {
            py_expr *both = py_new_expr(s, PE_BOOL);
            if (!both) return false;
            both->a = last->value;
            both->b = values[0];
            both->text = "and";
            last->value = both;
            last->legacy_join = 2;
        }
        else
        {
            py_comp_clause *filter = clause(s, e, true);
            if (!filter) return false;
            filter->branch = split; filter->plain_edge = true; filter->latch_edge = latch_edge;
            filter->value = negative ? negate(s, values[0]) : values[0];
            if (!filter->value) return false;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6)) filter->legacy_join = value_not ? 1 : negative ? 0 : 2;
        }
        c->owners[split] = e->identity;
        pc = next;
    }
    if (pc != stop && !latch_early) return false;
    for (py_comp_clause *pending = e->clauses; pending; pending = pending->next)
    {
        if (!tick(s)) return false;
        if (pending->legacy_join == 1)
        {
            py_reason(c->result, NULL, "3.6 comprehension filter keeps a value-level not outside an and-chain");
            return false;
        }
    }
    if (latch_early)
    {
        *after = pc;
        c->owners[header] = e->identity;
        if (level == 1 && !py_comp_latch_layout(s, c, e)) return false;
        return true;
    }
    *after = stop;
    if ((ops[header].flags & PY_ASYNC_FOR) && c->view.mode >= XXBYTE_PYTHON_MODE(3, 8)) c->owners[(*after)++] = e->identity; /* K83 */
    if (stop < c->norm.count && ops[stop].id == OP(END_FOR))
    {
        c->owners[(*after)++] = e->identity;
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13))
        {
            if (*after >= c->norm.count || ops[*after].id != OP(POP_TOP)) return false;
            c->owners[(*after)++] = e->identity;
        }
    }
    c->owners[header] = e->identity;
    if (level == 1 && !py_comp_latch_layout(s, c, e)) return false;
    return true;
}

bool py_comprehension_name(const char *name)
{
    return name && (!strcmp(name, "<listcomp>") || !strcmp(name, "<setcomp>") || !strcmp(name, "<dictcomp>"));
}
py_expr *py_comprehension_child(py_source *s, py_expr *function, py_expr *iterator, unsigned depth)
{
    if (!function || function->kind != PE_FUNCTION || !iterator || iterator->kind != PE_ITERATOR || depth > 64) return NULL;
    py_code attempt = s->codes[function->code];
    py_code *c = &attempt;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!py_comprehension_name(name) || c->result->reason[0] || c->state || c->view.metadata.argcount != 1
        || c->view.metadata.flags & (0x20u | 0x200u) || function->a || function->b || function->c || function->count
        || !py_input_proof(s, c))
        return NULL;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && !py_legacy_comp_input(s, c))
    {
        py_reason(c->result, NULL, "legacy comprehension requires the exact one-argument .0 scope layout");
        return NULL;
    }
    uint32_t pc = 0, after;
    c->state = 1;
    c->owners = (uint32_t *)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(uint32_t));
    c->edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(*c->edges));
    if (!c->owners || !c->edges) return NULL;
    memset(c->owners, 0, c->norm.count * sizeof(uint32_t));
    memset(c->edges, 0, c->norm.count * sizeof(*c->edges));
    while (pc < c->norm.count && ((c->norm.ops[pc].flags & PY_GEN_SKIP) || c->norm.ops[pc].id == OP(RESUME)
        || c->norm.ops[pc].id == OP(COPY_FREE_VARS) || c->norm.ops[pc].id == OP(MAKE_CELL)))
        c->owners[pc++] = PY_NO_INDEX;
    if (pc + 2 >= c->norm.count || c->norm.ops[pc].arg
        || (c->norm.ops[pc].id != OP(BUILD_LIST) && c->norm.ops[pc].id != OP(BUILD_SET) && c->norm.ops[pc].id != OP(BUILD_MAP))
        || c->norm.ops[pc + 1].id != OP(LOAD_FAST) || c->norm.ops[pc + 1].arg) return NULL;
    py_expr *e = py_new_expr(s, PE_COMPREHENSION);
    if (!e) return NULL;
    e->arg = c->norm.ops[pc].id;
    e->code = function->code;
    e->flags = 1;
    if (c->view.metadata.flags & 0x80u) e->flags |= 2;
    e->object = function->object;
    c->owners[pc] = c->owners[pc + 1] = e->identity;
    c->expression_base = 2;
    while (pc + 2 < c->norm.count && (c->norm.ops[pc + 2].flags & PY_GEN_SKIP)) c->owners[pc + 2] = PY_NO_INDEX, ++pc;
    if (!loop_body(s, c, function->code, e, pc + 2, iterator->a, &after, 1, depth + 1)
        || !e->a || after >= c->norm.count || c->norm.ops[after].id != OP(RETURN_VALUE)) return NULL;
    if (!e->clauses || e->clauses->asynchronous != ((iterator->flags & 1) != 0)) return NULL;
    c->owners[after] = e->identity;
    for (uint32_t j = after + 1; j < c->norm.count; j++)
        if (c->norm.ops[j].flags & PY_GEN_SKIP) c->owners[j] = PY_NO_INDEX;
        else return NULL;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !py314_borrow_check(s, c, true)) return NULL;
    if (!py_legacy_comp65_pool(s, c) || !py_r6_comp_tables(s, c) || !py_legacy_proof_comp_not(s, c, e)) return NULL; /* K65, R6 */
    c->state = 2;
    s->codes[function->code] = *c;
    return e;
}

bool py_comprehension_inline(py_source *s, py_code *c, size_t index, uint32_t first,
    py_expr *iterator, size_t incoming, py_expr **out, uint32_t *after, bool *discarded, unsigned depth)
{
    uint32_t pc = first, saved[64], count = 0, body, finish;
    const py_op *ops = c->norm.ops;
    if (discarded) *discarded = false;
    if (!iterator || iterator->kind != PE_ITERATOR || depth > 64) return false;
    while (pc < c->norm.count && ops[pc].id == OP(LOAD_FAST_AND_CLEAR))
    {
        if (count == 64) return false;
        for (uint32_t i = 0; i < count; i++) if (saved[i] == ops[pc].arg) return false;
        saved[count++] = ops[pc++].arg;
    }
    if (!count || pc + 3 >= c->norm.count || ops[pc].id != OP(SWAP) || ops[pc].arg != count + 1
        || ops[pc + 1].arg || (ops[pc + 1].id != OP(BUILD_LIST) && ops[pc + 1].id != OP(BUILD_SET)
            && ops[pc + 1].id != OP(BUILD_MAP)) || ops[pc + 2].id != OP(SWAP) || ops[pc + 2].arg != 2) return false;
    body = pc + 1;
    py_expr *e = py_new_expr(s, PE_COMPREHENSION);
    if (!e) return false;
    e->arg = ops[body].id;
    pc += 3;
    /* 3.14 no longer repeats GET_ITER after the hidden-local save. */
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && !(iterator->flags & 1))
    {
        if (ops[pc].id != OP(GET_ITER)) return false;
        ++pc;
    }
    size_t unwind_depth = c->expression_base + incoming + count;
    py_code nested = *c;
    nested.expression_base = unwind_depth + 1;
    /* 3.12 adds the comprehension's protected handler to suspension depth. */
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 12)) nested.suspension_level = c->suspension_level + 1;
    if (!loop_body(s, &nested, index, e, pc, iterator->a, &finish, 1, depth + 1) || !e->a)
    { py_reason(c->result, ops + pc, "comprehension clause, target or effect sequence is not proven"); return false; }
    if (!e->clauses || e->clauses->asynchronous != ((iterator->flags & 1) != 0)) return false;
    uint32_t restore = finish;
    if (restore < c->norm.count && jump(ops + restore) && ops[restore].target > restore)
    {
        c->norm.ops[restore].comp_filter_jump = true;
        restore = ops[restore].target;
    }
    if (restore + count + 1 > c->norm.count) return false;
    bool assignment = false;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && ops[restore].id == OP(POP_TOP))
    {
        /* 3.13+ expression-statement inlined comprehension: the POP_TOP
         * discards the result before the saved locals are restored in
         * acquisition order. */
        if (restore + 1 + count > c->norm.count) return false;
        for (uint32_t i = 0; i < count; i++)
            if (ops[restore + 1 + i].id != OP(STORE_FAST) || ops[restore + 1 + i].arg != saved[i]) return false;
        pc = restore + 1 + count;
        if (discarded) *discarded = true;
    }
    else
    {
        assignment = ops[restore].id == OP(STORE_FAST);
        if (assignment)
        {
            for (uint32_t i = 0; i < count; i++) if (ops[restore].arg == saved[i]) return false;
        }
        else if (ops[restore].id != OP(SWAP) || ops[restore].arg != count + 1) return false;
        pc = restore + 1;
        for (uint32_t i = count; i > 0; i--)
            if (ops[pc].id != OP(STORE_FAST) || ops[pc++].arg != saved[assignment ? (i > 1 ? i - 2 : count - 1) : i - 1]) return false;
    }
    /* Restoration edges can be split by filter backedges, but they all
     * retain precisely the same prefix and restore the same saved locals. */
    uint32_t handler = PY_NO_INDEX;
    for (size_t i = 0; i < c->exception_count; i++)
        if (c->exceptions[i].first == body) handler = c->exceptions[i].target;
    size_t entries = 0;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        py_exception *x = c->exceptions + i;
        if (x->first < body || x->first >= finish) continue;
        if (x->target != handler && c->exception_claimed[i]) continue;
        if (x->end > finish || x->lasti || x->depth != unwind_depth || (handler != PY_NO_INDEX && x->target != handler)) return false;
        handler = x->target;
        c->exception_claimed[i] = 1;
        ++entries;
    }
    if (!entries || handler >= c->norm.count || handler + count + 4 > c->norm.count
        || ops[handler].id != OP(SWAP) || ops[handler].arg != 2 || ops[handler + 1].id != OP(POP_TOP)
        || ops[handler + 2].id != OP(SWAP) || ops[handler + 2].arg != count + 1) return false;
    uint32_t h = handler + 3;
    for (uint32_t i = count; i > 0; i--)
        if (ops[h].id != OP(STORE_FAST) || ops[h++].arg != saved[i - 1]) return false;
    if (ops[h].id != OP(RERAISE) || ops[h].arg) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        py_exception *x = c->exceptions + i;
        if (x->target == handler && x->first >= first && x->end <= handler && x->depth == unwind_depth && !x->lasti)
        {
            bool owned = x->end <= finish;
            if (x->first >= finish)
            {
                owned = true;
                for (uint32_t j = x->first; j < x->end; j++)
                    if (!c->owners[j]) owned = false;
            }
            if (owned) c->exception_claimed[i] = 1;
        }
    }
    for (uint32_t i = body; i < finish; i++)
    {
        bool covered = false;
        for (size_t j = 0; j < c->exception_count; j++)
        {
            if (!tick(s)) return false;
            const py_exception *x = c->exceptions + j;
            if (i >= x->first && i < x->end && c->exception_claimed[j]) covered = true;
        }
        bool boolean_edge = c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && (ops[i].flags & PY_COND) && i > body
            && (ops[i].id == OP(POP_JUMP_IF_NONE) || ops[i].id == OP(POP_JUMP_IF_NOT_NONE)
                || ops[i - 1].id == OP(TO_BOOL) || ops[i - 1].id == OP(IS_OP) || ops[i - 1].id == OP(CONTAINS_OP)
                || (ops[i - 1].id == OP(COMPARE_OP) && (ops[i - 1].flags & PY_BOOL))
                || py_comp_bool_producer(c, i - 1));
        if ((e->flags & 8u) && c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && boolean_edge && covered) return false;
        if (!covered && !jump(ops + i) && !boolean_edge && !(ops[i].flags & (PY_GEN_SKIP | PY_ASYNC_FOR))) return false;
    }
    for (uint32_t i = first; i <= (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) ? body + 3 : body + 2); i++)
        c->owners[i] = e->identity;
    if (restore != finish) c->owners[finish] = e->identity;
    for (uint32_t i = restore; i < pc; i++)
    {
        c->owners[i] = e->identity;
        if (assignment && i > restore) c->exc_skip[i] = 1;
    }
    for (uint32_t i = handler; i <= h; i++)
        c->owners[i] = e->identity, c->exc_skip[i] = 1;
    *after = assignment ? restore : pc;
    *out = e;
    if (unwind_depth > PY_MAX_STACK || !py_table_region_comprehension(s, c, e, (uint32_t)body, finish,
        restore, pc, handler, h + 1, (uint32_t)unwind_depth)) return false;
    return true;
}

/* An inline 3.12/3.13 comprehension whose loop target binds no local has no
 * LOAD_FAST_AND_CLEAR/SWAP prologue or restore handler. The iterator is
 * already on the stack before BUILD_LIST; the compiler saves it below the
 * new list with one SWAP and then enters the async FOR_ITER/GET_ANEXT. */
bool py_comprehension_inline_plain(py_source *s, py_code *c, size_t index, uint32_t first,
    py_expr *iterator, size_t incoming, py_expr **out, uint32_t *after, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || depth > 64 || !iterator || iterator->kind != PE_ITERATOR || !(iterator->flags & 1)
        || first + 2 >= c->norm.count || ops[first].id != OP(BUILD_LIST) || ops[first].arg
        || ops[first + 1].id != OP(SWAP) || ops[first + 1].arg != 2) return false;
    uint32_t header = first + 2;
    if (ops[header].id != OP(FOR_ITER) || !(ops[header].flags & PY_ASYNC_FOR)) return false;
    py_expr *e = py_new_expr(s, PE_COMPREHENSION);
    if (!e) return false;
    e->arg = OP(BUILD_LIST);
    e->flags = 16u; /* inline comprehension without saved locals */
    py_code nested = *c;
    nested.expression_base = c->expression_base + incoming + 1;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 12)) nested.suspension_level = c->suspension_level + 1;
    uint32_t finish;
    if (!loop_body(s, &nested, index, e, header, iterator->a, &finish, 1, depth + 1)
        || !e->a || !e->clauses || !e->clauses->asynchronous) return false;
    c->owners[first] = c->owners[first + 1] = e->identity;
    *out = e;
    *after = finish;
    return true;
}
bool py_print_comprehension(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    const char *left = e->arg == OP(BUILD_LIST) ? "[" : "{", *right = e->arg == OP(BUILD_LIST) ? "]" : "}";
    size_t previous = s->current_code;
    if (e->flags & 1) s->current_code = e->code;
    bool ok = (!(e->flags & 1) || py_proof_implicit_globals(s, e->code))
        && xdc_writer_write(w, left) && py_print_expr(s, w, e->a, depth + 1)
        && (e->arg != OP(BUILD_MAP) || (xdc_writer_write(w, ": ") && py_print_expr(s, w, e->b, depth + 1)));
    for (py_comp_clause *cl = e->clauses; ok && cl; cl = cl->next)
    {
        if (!s->print_work) { ok = false; break; }
        --s->print_work;
        ok = (!cl->asynchronous || py_syntax_async_comprehension(s, previous))
            && (!(e->flags & 4u) || xdc_writer_write(w, "\n"))
            && (!cl->line_break || xdc_writer_write(w, "\n"))
            && (!cl->target_break || xdc_writer_write(w, "\n"))
            && xdc_writer_write(w, cl->filter ? " if " : cl->asynchronous ? " async for " : " for ");
        if (!cl->filter) ok = ok && py_static_target(s, cl->target, 0)
            && py_print_expr(s, w, cl->target, depth + 1) && xdc_writer_write(w, " in ");
        ok = ok && py_print_operand(s, w, cl->value, depth + 1, PP_OR);
    }
    ok = ok && xdc_writer_write(w, right);
    if (ok && (e->flags & 1)) s->codes[e->code].published = 2;
    s->current_code = previous;
    return ok;
}
