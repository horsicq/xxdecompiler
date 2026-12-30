/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* CPython 3.14 borrowed local loads.
 *
 * 3.14 rewrites LOAD_FAST to LOAD_FAST_BORROW per basic block of the
 * compiler's flow graph, before some blocks are merged or duplicated. The
 * final instruction stream therefore records hidden compiler structure:
 * source lines (superinstructions form only within one line), the end label
 * of a try statement whose handlers never fall through, joins removed by
 * return duplication. Recovered source compiles to the same instructions
 * but must also reproduce every borrow flag.
 *
 * This file models the borrow pass over the final layout plus the hidden
 * structure that the recovered statement tree implies, and compares the
 * prediction with the actual flags. Where a try statement's else/outside
 * spelling is the only freedom, the flags choose the split. Any remaining
 * disagreement refuses the code object: plausible but different bytecode is
 * never printed. */
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_lines314.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_k91.h"
#include "xxdecompiler_python_k94.h"
#include "xxdecompiler_python_k98.h" /* K98 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define NONE UINT32_MAX
#define F_KILLED 1u
#define F_STORED 2u
#define F_UNCONSUMED 4u
#define MAX_CONT 64u
#define MAX_TREE_DEPTH 200u

typedef struct pair { uint32_t identity, group; } pair;
typedef struct ref { uint32_t instr, local; } ref;
typedef struct walker
{
    py_source *s;
    pair *pairs;
    size_t count, cap;
    uint32_t next_group;
    uint32_t current_group;
    bool linewise;
    bool ok;
} walker;
typedef struct model
{
    py_source *s;
    py_code *c;
    size_t n;
    uint8_t *half;      /* 1 first half, 2 second half of a split superinstruction */
    uint8_t *load;      /* plain LOAD_FAST family */
    uint8_t *actual;    /* actual borrow flag */
    uint32_t *group;    /* printed line group, 0 unknown */
    uint8_t *leader, *cut, *cut_jump, *flags, *convertible;
    uint32_t *depth;    /* block start depth, NONE when not visited */
    uint32_t *mi;       /* model instruction of each op after fusion */
    uint32_t *work_list;
    ref *stack;
} model;

static void add(walker *w, uint32_t identity, uint32_t group)
{
    if (!w->ok || !identity || identity == NONE) return;
    if (w->count == w->cap || !w->s->work) { w->ok = false; return; }
    --w->s->work;
    w->pairs[w->count].identity = identity;
    w->pairs[w->count++].group = group;
}
static void walk_expr(walker *w, const py_expr *e, uint32_t group, unsigned depth)
{
    if (!e || !w->ok) return;
    if (depth > MAX_TREE_DEPTH) { w->ok = false; return; }
    if (w->linewise)
    {
        if (e->layout_break) w->current_group = ++w->next_group;
        group = w->current_group;
    }
    add(w, e->identity, group);
    /* Annotation values belong to the separate __annotate__ code object. */
    if (e->kind == PE_ANNOTATION) return;
    if (w->linewise && e->kind == PE_CONDITIONAL)
    {
        walk_expr(w, e->b, group, depth + 1);
        walk_expr(w, e->a, group, depth + 1);
        walk_expr(w, e->c, group, depth + 1);
        return;
    }
    walk_expr(w, e->a, group, depth + 1);
    walk_expr(w, e->b, group, depth + 1);
    walk_expr(w, e->c, group, depth + 1);
    for (size_t i = 0; i < e->count && e->items && w->ok; i++) walk_expr(w, e->items[i], group, depth + 1);
    for (const py_comp_clause *k = e->clauses; k && w->ok; k = k->next)
    {
        /* K91: a clause printed on its own line starts a line group. */
        if (w->linewise && e->kind == PE_COMPREHENSION && (k->line_break || (e->flags & 4u))) w->current_group = ++w->next_group;
        walk_expr(w, k->target, group, depth + 1);
        walk_expr(w, k->value, group, depth + 1);
    }
    walk_expr(w, e->type_params, group, depth + 1);
    walk_expr(w, e->deferred_annotations, group, depth + 1);
}
static void walk_stmts(walker *w, const py_stmt *st, uint32_t fixed, unsigned depth, bool one);
static void walk_stmt(walker *w, const py_stmt *st, uint32_t fixed, unsigned depth, bool handlers)
{
    if (!st || !w->ok) return;
    if (depth > MAX_TREE_DEPTH) { w->ok = false; return; }
    uint32_t group = fixed ? fixed : ++w->next_group;
    w->current_group = group;
    add(w, st->identity, group);
    walk_expr(w, st->a, group, depth + 1);
    walk_expr(w, st->b, group, depth + 1);
    walk_expr(w, st->c, group, depth + 1);
    if (st->kind == PS_WITH && (st->flags & 2))
    {
        /* Grouped items print on the outer header line. */
        const py_stmt *item = st->body;
        for (unsigned items = 0; item && item->kind == PS_WITH && w->ok; items++)
        {
            if (items > 64) { w->ok = false; return; }
            add(w, item->identity, group);
            walk_expr(w, item->a, group, depth + 1);
            walk_expr(w, item->b, group, depth + 1);
            if (!(item->flags & 2)) { walk_stmts(w, item->body, fixed, depth + 1, false); return; }
            item = item->body;
        }
        w->ok = false;
        return;
    }
    walk_stmts(w, st->body, st->kind == PS_CASE && st->a && (st->a->flags & 4) ? group : fixed, depth + 1, false);
    walk_stmts(w, st->orelse, fixed, depth + 1, false);
    walk_stmts(w, st->finalbody, fixed, depth + 1, false);
    if (handlers)
        for (const py_handler *h = st->handlers; h && w->ok; h = h->next)
        {
            uint32_t line = fixed ? fixed : ++w->next_group;
            w->current_group = line;
            walk_expr(w, h->type, line, depth + 1);
            walk_expr(w, h->name, line, depth + 1);
            walk_stmts(w, h->body, fixed, depth + 1, false);
        }
}
static void walk_stmts(walker *w, const py_stmt *st, uint32_t fixed, unsigned depth, bool one)
{
    for (; st && w->ok; st = st->next)
    {
        uint32_t group = fixed ? fixed : (st->flags & PY_STMT_INLINE_JOIN) ? w->current_group : 0;
        walk_stmt(w, st, group, depth, true);
        if (one) break;
    }
}
static int by_identity(const void *a, const void *b)
{
    uint32_t x = ((const pair *)a)->identity, y = ((const pair *)b)->identity;
    return x < y ? -1 : x > y;
}
static uint32_t lookup(const walker *w, uint32_t identity)
{
    size_t first = 0, end = w->count;
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (w->pairs[middle].identity == identity) return w->pairs[middle].group;
        if (w->pairs[middle].identity < identity) first = middle + 1;
        else end = middle;
    }
    return 0;
}
static bool walker_init(walker *w, py_source *s, py_code *c)
{
    memset(w, 0, sizeof(*w));
    w->s = s;
    w->linewise = c->release314->layout_lines;
    w->ok = true;
    w->cap = c->norm.count * 8 + 256;
    w->pairs = (pair *)xdc_arena_alloc(&s->arena, w->cap * sizeof(pair));
    return w->pairs != NULL;
}
static void walker_finish(walker *w)
{
    if (w->ok && w->count) qsort(w->pairs, w->count, sizeof(pair), by_identity);
}

static bool is_borrow(uint32_t id)
{
    return id == OP(LOAD_FAST_BORROW) || id == OP(LOAD_FAST_BORROW_LOAD_FAST_BORROW);
}
static bool is_store(const py_op *p)
{
    return p->id == OP(STORE_FAST) && (p->raw.id == OP(STORE_FAST) || p->raw.id == OP(STORE_FAST_LOAD_FAST)
        || p->raw.id == OP(STORE_FAST_STORE_FAST));
}
static bool push(model *m, size_t *top, uint32_t instr, uint32_t local)
{
    if (*top >= PY_MAX_STACK) return false;
    m->stack[*top].instr = instr;
    m->stack[(*top)++].local = local;
    return true;
}
static ref pop(model *m, size_t *top)
{
    ref r = { NONE, NONE };
    if (*top) r = m->stack[--*top];
    return r;
}
static void kill(model *m, size_t top, uint32_t local)
{
    for (size_t i = 0; i < top; i++)
        if (m->stack[i].local == local && m->stack[i].instr != NONE) m->flags[m->stack[i].instr] |= F_KILLED;
}
static bool reach(model *m, size_t *pending, uint32_t target, size_t depth)
{
    if (target >= m->n) return false;
    if (m->depth[target] != NONE) return true;
    m->depth[target] = (uint32_t)depth;
    m->work_list[(*pending)++] = target;
    return true;
}

/* Returns the number of loads whose predicted flag differs; first gets the
 * first such operation. -1 on a malformed stream or work exhaustion. */
static long run(model *m, uint32_t *first)
{
    py_code *c = m->c;
    const py_op *ops = c->norm.ops;
    size_t n = m->n, pending = 0;
    long deviations = 0;
    *first = NONE;
    for (size_t i = 0; i < n; i++)
    {
        m->depth[i] = NONE;
        m->flags[i] = 0;
        m->mi[i] = (uint32_t)i;
        m->convertible[i] = m->load[i];
    }
    if (!n) return 0;
    /* Line-dependent superinstructions of the recovered spelling, greedy as
     * in the compiler and within one block of the modelled graph. */
    for (size_t i = 0; i + 1 < n; i++)
    {
        const py_op *a = ops + i, *b = ops + i + 1;
        bool la = m->load[i] != 0, lb = m->load[i + 1] != 0, sa = is_store(a), sb = is_store(b);
        if (m->leader[i + 1] || !m->group[i] || m->group[i] != m->group[i + 1] || a->arg >= 16 || b->arg >= 16) continue;
        if (sa && py_k98_restore_store(m->s, c, i)) continue; /* K98: STORE_FAST_MAYBE_NULL */
        if (la && lb) { m->mi[i + 1] = (uint32_t)i; ++i; }
        else if (sa && lb) { m->mi[i + 1] = (uint32_t)i; m->convertible[i] = 0; ++i; }
        else if (sa && sb) ++i;
    }
    m->depth[0] = 0;
    m->work_list[pending++] = 0;
    while (pending)
    {
        uint32_t start = m->work_list[--pending];
        size_t top = 0;
        bool fall = true;
        for (uint32_t k = 0; k < m->depth[start]; k++)
            if (!push(m, &top, NONE, NONE)) return -1;
        size_t i = start;
        for (; i < n && (i == start || !m->leader[i]); i++)
        {
            const py_op *p = ops + i;
            uint32_t id = m->half[i] ? 0 : p->raw.id;
            if (!m->s->work) return -1;
            --m->s->work;
            if (p->flags & PY314_FAST_PATH)
            {
                /* The fast path's guard branch ends the block: references
                 * below the callee are unconsumed. Its own loads repeat the
                 * slow path's (proven identical) and are not modelled. */
                if (i == start || !(ops[i - 1].flags & PY314_FAST_PATH))
                    for (size_t k = 0; k < top; k++)
                        if (m->stack[k].instr != NONE) m->flags[m->stack[k].instr] |= F_UNCONSUMED;
                continue;
            }
            if (m->load[i]) { if (!push(m, &top, m->mi[i], p->arg)) return -1; continue; }
            if (is_store(p))
            {
                ref r = pop(m, &top);
                kill(m, top, p->arg);
                if (r.instr != NONE) m->flags[r.instr] |= F_STORED;
                continue;
            }
            if (m->half[i]) return -1;
            if (py314_with_fused(p))
            {
                /* LOAD_SPECIAL keeps the manager as the exit method's self. */
                ref manager = pop(m, &top);
                if (!push(m, &top, NONE, NONE) || !push(m, &top, manager.instr, manager.local) || !push(m, &top, NONE, NONE)) return -1;
                /* async with awaits __aenter__() at once: its SEND ends the block. */
                if (p->id == OP(BEFORE_ASYNC_WITH) && manager.instr != NONE) m->flags[manager.instr] |= F_UNCONSUMED;
                continue;
            }
            switch (id)
            {
            case OP(LOAD_FAST_AND_CLEAR):
                kill(m, top, p->arg);
                if (!push(m, &top, NONE, NONE)) return -1;
                continue;
            case OP(DELETE_FAST):
                kill(m, top, p->arg);
                continue;
            case OP(COPY):
                if (!p->arg || p->arg > top) { if (!push(m, &top, NONE, NONE)) return -1; }
                else if (!push(m, &top, m->stack[top - p->arg].instr, m->stack[top - p->arg].local)) return -1;
                continue;
            case OP(SWAP):
                if (p->arg >= 2 && p->arg <= top)
                {
                    ref t = m->stack[top - 1];
                    m->stack[top - 1] = m->stack[top - p->arg];
                    m->stack[top - p->arg] = t;
                }
                continue;
            case OP(LOAD_ATTR):
            {
                ref self = pop(m, &top);
                if (!push(m, &top, NONE, NONE)) return -1;
                if ((p->raw_arg & 1) && !push(m, &top, self.instr, self.local)) return -1;
                continue;
            }
            case OP(FOR_ITER):
                if (!reach(m, &pending, p->target, top + 1) || !push(m, &top, NONE, NONE)) return -1;
                continue;
            case OP(SEND):
                if (!reach(m, &pending, p->target, top)) return -1;
                (void)pop(m, &top);
                if (!push(m, &top, NONE, NONE)) return -1;
                /* SEND is a jump of the compiler's graph even where the await
                 * protocol is folded: references still on the stack (a with
                 * statement's self) end its block unconsumed. */
                if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && (p->flags & PY_GEN_SKIP))
                    for (size_t k = 0; k < top; k++)
                        if (m->stack[k].instr != NONE) m->flags[m->stack[k].instr] |= F_UNCONSUMED;
                continue;
            case OP(CHECK_EXC_MATCH):
                (void)pop(m, &top);
                if (!push(m, &top, NONE, NONE)) return -1;
                continue;
            case OP(END_SEND): case OP(SET_FUNCTION_ATTRIBUTE):
            {
                ref tos = pop(m, &top);
                (void)pop(m, &top);
                if (!push(m, &top, tos.instr, tos.local)) return -1;
                continue;
            }
            default: break;
            }
            xxbyte_python_stack_info info, taken;
            if (xxbyte_python_stack_effect(c->view.mode, &p->raw, 0, &info) != XXBYTE_STATUS_OK) return -1;
            int64_t popped = (int64_t)info.minimum_depth, pushed = (int64_t)info.minimum_depth + info.net;
            switch (id)
            {
            case OP(GET_LEN): case OP(IMPORT_FROM): case OP(MATCH_MAPPING): case OP(MATCH_SEQUENCE):
            case OP(MATCH_KEYS): case OP(GET_ANEXT): case OP(WITH_EXCEPT_START): case OP(GET_YIELD_FROM_ITER):
                popped = 0, pushed = info.net;
                break;
            case OP(LIST_APPEND): case OP(SET_ADD): case OP(MAP_ADD): case OP(LIST_EXTEND):
            case OP(SET_UPDATE): case OP(DICT_UPDATE): case OP(DICT_MERGE):
                popped = -info.net, pushed = 0;
                break;
            default: break;
            }
            if (popped < 0 || pushed < 0 || pushed > (int64_t)PY_MAX_STACK) return -1;
            for (int64_t k = 0; k < popped; k++) (void)pop(m, &top);
            for (int64_t k = 0; k < pushed; k++) if (!push(m, &top, NONE, NONE)) return -1;
            if (p->flags & PY_JUMP)
            {
                size_t target_depth = top;
                if (xxbyte_python_stack_effect(c->view.mode, &p->raw, 1, &taken) != XXBYTE_STATUS_OK) return -1;
                if (taken.net != info.net)
                {
                    int64_t d = (int64_t)top + taken.net - info.net;
                    if (d < 0) return -1;
                    target_depth = (size_t)d;
                }
                if (!m->cut_jump[i] && !(p->flags & PY_ASYNC_FOR)
                    && !reach(m, &pending, p->target, target_depth)) return -1;
                if (!(p->flags & PY_COND)) { fall = false; ++i; break; }
            }
            if (p->flags & PY_STOP) { fall = false; ++i; break; }
        }
        if (fall && i < n && !m->cut[i] && !reach(m, &pending, (uint32_t)i, top)) return -1;
        for (size_t k = 0; k < top; k++)
            if (m->stack[k].instr != NONE) m->flags[m->stack[k].instr] |= F_UNCONSUMED;
    }
    /* Visitation of each op follows its block leader. */
    bool visited = false;
    for (size_t i = 0; i < n; i++)
    {
        if (m->leader[i]) visited = m->depth[i] != NONE;
        if (!m->load[i]) continue;
        uint32_t x = m->mi[i];
        bool predicted = visited && m->convertible[x] && !m->flags[x];
        if (predicted != (m->actual[i] != 0))
        {
            if (*first == NONE) *first = (uint32_t)i;
            ++deviations;
        }
    }
    deviations += py_k94_fusion(c, m->load, m->half, m->mi, m->group, n, first); /* K94 */
    return deviations;
}

static bool exits(const py_stmt *st, unsigned depth)
{
    const py_stmt *last = st;
    if (!st || depth > 64) return false;
    while (last->next) last = last->next;
    if (last->kind == PS_RETURN || last->kind == PS_RAISE || last->kind == PS_BREAK || last->kind == PS_CONTINUE) return true;
    return last->kind == PS_IF && last->orelse && exits(last->body, depth + 1) && exits(last->orelse, depth + 1);
}

typedef struct try_site
{
    py_stmt *st;
    py_stmt *cont[MAX_CONT];
    size_t count, current;
} try_site;

/* The compiler's end label of a try with exiting handlers is entered only
 * through its unconditional end jump, which the borrow pass does not follow.
 * Cut the fallthrough (or that forward jump) that leaves the protected suite
 * and the first k continuation statements. */
static bool place_cut(model *m, try_site *t, size_t k)
{
    walker w;
    if (!walker_init(&w, m->s, m->c)) return false;
    add(&w, t->st->identity, 1);
    walk_stmts(&w, t->st->body, 1, 0, false);
    for (size_t j = 0; j < k; j++) walk_stmt(&w, t->cont[j], 1, 0, true);
    if (!w.ok) return false;
    walker_finish(&w);
    size_t first = NONE;
    for (size_t i = 0; i < m->n && first == NONE; i++)
        if (m->c->owners[i] != PY_NO_INDEX && lookup(&w, m->c->owners[i]) && m->c->owners[i] != t->st->identity) first = i;
    if (first == NONE) return false;
    size_t i = first;
    while (i < m->n && (m->c->owners[i] == PY_NO_INDEX || !m->c->owners[i] || lookup(&w, m->c->owners[i])
        || py_k94_machinery(m->c, m->group, i))) /* K94 */
    {
        if (!m->s->work) return false;
        --m->s->work;
        ++i;
    }
    if (i >= m->n || i == 0) return true;
    if (m->c->owners[i - 1] != PY_NO_INDEX && m->c->owners[i - 1] && lookup(&w, m->c->owners[i - 1])
        && py_k91_small_exit(m->s, m->c, (uint32_t)i)) { m->leader[i] = 1; return true; } /* K91: copied into the suite's block */
    if (py_k94_no_fallthrough(m->c, (uint32_t)first, (uint32_t)i)) return true; /* K94 */
    m->cut[i] = 1;
    m->leader[i] = 1;
    const py_op *p = m->c->norm.ops + i - 1;
    if ((p->flags & PY_JUMP) && !(p->flags & PY_COND) && p->target > i - 1) m->cut_jump[i - 1] = 1;
    return true;
}

static bool collect_tries(py_source *s, py_stmt *st, try_site *sites, size_t *count, size_t cap, unsigned depth)
{
    if (depth > MAX_TREE_DEPTH) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_TRY && st->handlers && !(st->flags & 1))
        {
            bool exiting = true;
            for (py_handler *h = st->handlers; h; h = h->next)
                if (!exits(h->body, 0)) exiting = false;
            if (exiting || py_k98_try_cut(st)) /* K98 */
            {
                if (*count == cap) return false;
                try_site *t = sites + (*count)++;
                memset(t, 0, sizeof(*t));
                t->st = st;
                for (py_stmt *x = st->orelse; x; x = x->next)
                {
                    if (t->count == MAX_CONT) return false;
                    t->cont[t->count++] = x;
                }
                t->current = t->count;
                if (!st->finalbody)
                    for (py_stmt *x = st->next; x; x = x->next)
                    {
                        if (t->count == MAX_CONT) return false;
                        t->cont[t->count++] = x;
                    }
            }
        }
        if (!collect_tries(s, st->body, sites, count, cap, depth + 1) || !collect_tries(s, st->orelse, sites, count, cap, depth + 1)
            || !collect_tries(s, st->finalbody, sites, count, cap, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!collect_tries(s, h->body, sites, count, cap, depth + 1)) return false;
    }
    return true;
}

/* An empty handler before an else suite and a following return or raise:
 * the compiler may have cloned that exit into the handler while the true
 * source exited there; the line-number NOPs of both spellings differ. */
static bool empty_handler_tail(py_source *s, const py_code *c, const py_stmt *st, unsigned depth)
{
    if (depth > MAX_TREE_DEPTH) return true;
    for (; st; st = st->next)
    {
        if (!s->work) return true;
        --s->work;
        if (st->kind == PS_TRY && st->orelse && st->next && (st->next->kind == PS_RETURN || st->next->kind == PS_RAISE))
        {
            const py_try_region *r = py_table_statement_try(s, c, st);
            const exception_handler *raw = r ? r->handlers : NULL;
            for (const py_handler *h = st->handlers; h; h = h->next)
            {
                /* A direct forward edge from POP_EXCEPT to the
                 * continuation proves there was no cloned exit. */
                if ((!h->body || (h->body->kind == PS_PASS && !h->body->next))
                    && !(raw && raw->first == raw->pop && raw->tail == raw->pop + 1
                        && raw->tail < c->norm.count && c->norm.ops[raw->tail].raw.id == OP(JUMP_FORWARD)
                        && c->norm.ops[raw->tail].target == r->after))
                    return true;
                if (raw) raw = raw->following;
            }
        }
        if (empty_handler_tail(s, c, st->body, depth + 1) || empty_handler_tail(s, c, st->orelse, depth + 1)
            || empty_handler_tail(s, c, st->finalbody, depth + 1)) return true;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (empty_handler_tail(s, c, h->body, depth + 1)) return true;
    }
    return false;
}

static void relink(try_site *t, size_t k)
{
    py_stmt *st = t->st;
    st->orelse = k ? t->cont[0] : NULL;
    for (size_t j = 0; j + 1 < k; j++) t->cont[j]->next = t->cont[j + 1];
    if (k) t->cont[k - 1]->next = NULL;
    st->next = k < t->count ? t->cont[k] : NULL;
    for (size_t j = k; j + 1 < t->count; j++) t->cont[j]->next = t->cont[j + 1];
    if (k < t->count) t->cont[t->count - 1]->next = NULL;
    t->current = k;
}

static bool refuse(py_code *c, const char *why, uint32_t at)
{
    char text[160];
    if (at != NONE && at < c->norm.count)
    {
        snprintf(text, sizeof(text), "%s (offset %u)", why, (unsigned)c->norm.ops[at].offset);
        py_reason(c->result, c->norm.ops + at, text);
    }
    else py_reason(c->result, NULL, why);
    return false;
}

/* Printed line groups of the recovered tree. 1 on success, 0 on a tree or
 * work limit, -1 on allocation failure. */
static int line_groups(model *m, bool single_line)
{
    py_code *c = m->c;
    walker lines;
    if (!walker_init(&lines, m->s, c)) return -1;
    if (!single_line)
    {
        walk_stmts(&lines, c->first, 0, 0, false);
        /* A lambda body is one line; a function's return value is already
         * a statement of the tree. */
        if (!c->first) walk_expr(&lines, c->return_value, ++lines.next_group, 0);
    }
    if (!lines.ok) return 0;
    walker_finish(&lines);
    /* A source conditional retains the fallthrough arm's join before the
     * borrow pass. Its terminal continuation is copied into the first arm,
     * whose loads are then in that copied tail's block. Only facts whose
     * exact conditional node is still printed may add the remaining leader. */
    for (py314_value_join *j = c->release314->value_joins; j; j = j->next)
    {
        if (!m->s->work || j->first >= m->n || j->copy >= m->n) return 0;
        --m->s->work;
        if (lookup(&lines, j->identity)) m->leader[j->copy] = 1;
    }
    for (size_t i = 0; i < m->n; i++)
        m->group[i] = single_line ? 1u : c->owners[i] == PY_NO_INDEX ? 0u : lookup(&lines, c->owners[i]);
    if (single_line) py_k94_gen_groups(c, m->group, m->n); /* K94 */
    /* Local loads and stores claimed as machinery or by an identity outside
     * the printed tree (a comprehension target) print with their statement. */
    if (!single_line) py_k91_closure_groups(c, m->load, m->group, m->n); /* K91 */
    /* K91: the store of a comprehension target is printed with its clause. */
    for (const py_k91_break *b = single_line ? NULL : c->release314->k91_breaks; b; b = b->next)
    {
        uint32_t g = b->store < m->n ? lookup(&lines, b->identity) : 0;
        if (g) m->group[b->store] = g;
    }
    if (!single_line) py_k98_exit_copy_groups(m->s, c, m->group, m->n); /* K98 */
    for (size_t i = 1; i < m->n; i++)
        if (!m->group[i] && (m->load[i] || is_store(c->norm.ops + i))) m->group[i] = m->group[i - 1];
    return 1;
}

/* Nested with statements print as one header ("with a as x, b:") or as
 * separate headers; the bytecode differs only in line-dependent
 * superinstructions. Choose the header grouping the borrow flags require. */
static bool with_candidates(py_stmt *st, py_stmt **list, size_t *count, size_t cap, unsigned depth)
{
    if (depth > MAX_TREE_DEPTH) return false;
    for (; st; st = st->next)
    {
        if (st->kind == PS_WITH && !(st->flags & 2) && st->body && !st->body->next && st->body->kind == PS_WITH
            && !((st->flags ^ st->body->flags) & 1))
        {
            if (*count == cap) return false;
            list[(*count)++] = st;
        }
        if (!with_candidates(st->body, list, count, cap, depth + 1) || !with_candidates(st->orelse, list, count, cap, depth + 1)
            || !with_candidates(st->finalbody, list, count, cap, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!with_candidates(h->body, list, count, cap, depth + 1)) return false;
    }
    return true;
}
static long with_headers(model *m, long deviations, uint32_t *first)
{
    py_stmt *list[64];
    size_t count = 0;
    if (!with_candidates(m->c->first, list, &count, 64, 0)) return deviations;
    for (size_t i = 0; i < count && deviations; i++)
    {
        uint32_t at = NONE;
        list[i]->flags |= 2;
        int grouped = line_groups(m, false);
        long d = grouped > 0 ? run(m, &at) : -1;
        if (d >= 0 && d < deviations)
        {
            deviations = d;
            *first = at;
            continue;
        }
        list[i]->flags &= ~2u;
        if (line_groups(m, false) <= 0) return -1;
        if (d < 0 && grouped < 0) return -1;
    }
    return deviations;
}

static bool inline_store_load_split(const py_code *c, uint32_t assign, uint32_t value)
{
    if (!c->owners || c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return false;
    for (size_t i = 0; i + 1 < c->norm.count; i++)
    {
        const py_op *a = c->norm.ops + i, *b = a + 1;
        if (a->offset != b->offset || a->raw.id != OP(STORE_FAST_LOAD_FAST) || b->raw.id != OP(STORE_FAST_LOAD_FAST)
            || a->id != OP(STORE_FAST) || b->id != OP(LOAD_FAST)) continue;
        if (c->owners[i] == assign && c->owners[i + 1] == value) return true;
    }
    return false;
}
static void mark_inline_joins(const py_code *c, py_stmt *st, unsigned depth)
{
    if (!st || depth > MAX_TREE_DEPTH) return;
    for (; st; st = st->next)
    {
        if (st->kind == PS_ASSIGN && st->next && st->next->kind == PS_RETURN && st->next->a
            && inline_store_load_split(c, st->identity, st->next->a->identity))
            st->next->flags |= PY_STMT_INLINE_JOIN;
        mark_inline_joins(c, st->body, depth + 1);
        mark_inline_joins(c, st->orelse, depth + 1);
        mark_inline_joins(c, st->finalbody, depth + 1);
        for (py_handler *h = st->handlers; h; h = h->next) mark_inline_joins(c, h->body, depth + 1);
    }
}
/* 3.14 emits an except* else suite through a hidden dispatch block the
 * borrow pass does not follow from the try suite: loads in the else suite
 * and in the continuation reached after it stay strong. Cut the fallthrough
 * into the else suite without offering an else/outside source rewrite. */
static void star_else_cuts(model *m, py_stmt *st, unsigned depth)
{
    if (!st || depth > MAX_TREE_DEPTH) return;
    for (; st; st = st->next)
    {
        if (st->kind == PS_TRY && (st->flags & 2) && st->orelse)
        {
            walker w;
            if (walker_init(&w, m->s, m->c))
            {
                walk_stmts(&w, st->orelse, 1, 0, false);
                if (w.ok)
                {
                    walker_finish(&w);
                    size_t first = NONE;
                    for (size_t i = 0; i < m->n && first == NONE; i++)
                        if (m->c->owners[i] != PY_NO_INDEX && lookup(&w, m->c->owners[i])) first = i;
                    if (first != NONE && first < m->n && first > 0)
                    {
                        m->leader[first] = 1;
                        m->cut[first] = 1;
                    }
                }
            }
        }
        star_else_cuts(m, st->body, depth + 1);
        star_else_cuts(m, st->orelse, depth + 1);
        star_else_cuts(m, st->finalbody, depth + 1);
        for (py_handler *h = st->handlers; h; h = h->next) star_else_cuts(m, h->body, depth + 1);
    }
}
bool py314_borrow_check(py_source *s, py_code *c, bool single_line)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return true;
    mark_inline_joins(c, c->first, 0);
    if (!single_line && empty_handler_tail(s, c, c->first, 0))
        return refuse(c, "3.14 empty handler before else and continuation has unproven cloned-exit line layout", NONE);
    if (single_line && c->genexpr) py_k94_gen_lines(s, c); /* K94 */
    if (!py_k94_loop_exit_ranges(s, c)) /* K94 */
        return refuse(c, "3.14 exception range separates a loop exit or branch marker from its pair", NONE);
    size_t n = c->norm.count;
    bool any = false;
    for (size_t i = 0; i < n; i++)
        if (c->norm.ops[i].raw.id == OP(LOAD_FAST) || c->norm.ops[i].raw.id == OP(LOAD_FAST_BORROW)
            || c->norm.ops[i].raw.id == OP(LOAD_FAST_LOAD_FAST) || c->norm.ops[i].raw.id == OP(LOAD_FAST_BORROW_LOAD_FAST_BORROW)
            || c->norm.ops[i].raw.id == OP(STORE_FAST_LOAD_FAST)) any = true;
    if (!any) return true;
    model m;
    memset(&m, 0, sizeof(m));
    m.s = s;
    m.c = c;
    m.n = n;
    m.half = (uint8_t *)xdc_arena_alloc(&s->arena, n * 9);
    m.group = (uint32_t *)xdc_arena_alloc(&s->arena, n * sizeof(uint32_t) * 4);
    /* Each run starts with an empty stack. A layout retry is a tail call. */
    if (!s->borrow_stack) s->borrow_stack = xdc_arena_alloc(&s->arena, PY_MAX_STACK * sizeof(ref));
    m.stack = (ref *)s->borrow_stack;
    if (!m.half || !m.group || !m.stack) return refuse(c, "3.14 borrow model allocation limit", NONE);
    memset(m.half, 0, n * 9);
    m.load = m.half + n;
    m.actual = m.load + n;
    m.leader = m.actual + n;
    m.cut = m.leader + n;
    m.cut_jump = m.cut + n;
    m.flags = m.cut_jump + n;
    m.convertible = m.flags + n;
    m.depth = m.group + n;
    m.mi = m.depth + n;
    m.work_list = m.mi + n;
    const py_op *ops = c->norm.ops;
    for (size_t i = 0; i < n; i++)
    {
        const py_op *p = ops + i;
        if ((p->flags & PY_RELEASE_SPLIT) && i + 1 < n && (ops[i + 1].flags & PY_RELEASE_SPLIT) && ops[i + 1].offset == p->offset)
        {
            m.half[i] = 1;
            m.half[i + 1] = 2;
        }
    }
    for (size_t i = 0; i < n; i++)
    {
        const py_op *p = ops + i;
        uint32_t raw = p->raw.id;
        m.load[i] = p->id == OP(LOAD_FAST) && (raw == OP(LOAD_FAST) || raw == OP(LOAD_FAST_BORROW) || raw == OP(LOAD_FAST_LOAD_FAST)
            || raw == OP(LOAD_FAST_BORROW_LOAD_FAST_BORROW) || (raw == OP(STORE_FAST_LOAD_FAST) && m.half[i] == 2));
        m.actual[i] = m.load[i] && is_borrow(raw);
        if (!i || ((p->flags & (PY_JUMP | PY_STOP)) && i + 1 < n)) m.leader[i ? i + 1 : 0] = 1;
        if ((p->flags & PY_JUMP) && p->target < n) m.leader[p->target] = 1;
    }
    for (size_t i = 0; i < c->exception_count; i++)
        if (c->exceptions[i].target < n) m.leader[c->exceptions[i].target] = 1;
    if (c->release314)
        for (size_t i = 0; i < c->release314->conditional_return_count; i++)
            if (c->release314->conditional_returns[i] < n) m.leader[c->release314->conditional_returns[i]] = 1;
    int grouped = line_groups(&m, single_line);
    if (grouped <= 0) return refuse(c, grouped < 0 ? "3.14 borrow model allocation limit" : "3.14 borrow model tree/work limit", NONE);
    try_site *sites = NULL;
    size_t site_count = 0, site_cap = 64;
    if (!single_line)
    {
        if (!s->borrow_sites) s->borrow_sites = xdc_arena_alloc(&s->arena, site_cap * sizeof(try_site));
        sites = (try_site *)s->borrow_sites;
        if (!sites || !collect_tries(s, c->first, sites, &site_count, site_cap, 0))
            return refuse(c, "3.14 borrow model try-statement limit", NONE);
    }
    uint8_t *base_leader = (uint8_t *)xdc_arena_alloc(&s->arena, n);
    if (!base_leader) return refuse(c, "3.14 borrow model allocation limit", NONE);
    memcpy(base_leader, m.leader, n);
    uint32_t first = NONE;
    long deviations = 0;
    bool moved = false;
    /* Each try with exiting handlers chooses its else/outside split. */
    for (size_t t = 0; t <= site_count; t++)
    {
        size_t lo = 0, hi = 0;
        if (t < site_count) { lo = 0; hi = sites[t].st->finalbody ? sites[t].current : sites[t].count; }
        if (t < site_count && py_k98_try_cut(sites[t].st)) hi = sites[t].current; /* K98: no else/outside choice */
        size_t best = t < site_count ? sites[t].current : 0;
        long best_deviations = -1;
        for (size_t k = t < site_count ? lo : 0; k <= hi; k++)
        {
            memcpy(m.leader, base_leader, n);
            memset(m.cut, 0, n);
            memset(m.cut_jump, 0, n);
            star_else_cuts(&m, c->first, 0);
            py_star_resume_cuts(c, m.cut);
            bool placed = true;
            for (size_t u = 0; u < site_count && placed; u++)
                placed = place_cut(&m, sites + u, u == t ? k : sites[u].current);
            if (!placed) return refuse(c, "3.14 try end label has no exact instruction boundary", NONE);
            long d = run(&m, &first);
            if (d < 0) return refuse(c, "3.14 borrow model stack/work limit", NONE);
            if (t == site_count) { deviations = d; break; }
            /* The else suite is generated before the handlers, a statement
             * after the try after them: name and constant tables decide too. */
            size_t saved_k = sites[t].current;
            xxdecompiler_unit_code_result saved_result = *c->result;
            relink(sites + t, k);
            if (!py_scope_order(s, c)) d += 1000;
            *c->result = saved_result;
            relink(sites + t, saved_k);
            size_t distance = k > sites[t].current ? k - sites[t].current : sites[t].current - k;
            size_t old = best > sites[t].current ? best - sites[t].current : sites[t].current - best;
            if (best_deviations < 0 || d < best_deviations || (d == best_deviations && distance < old))
            {
                best_deviations = d;
                best = k;
            }
        }
        if (t < site_count && best != sites[t].current)
        {
            relink(sites + t, best);
            moved = true;
            c->last = NULL;
            for (py_stmt *x = c->first; x; x = x->next) c->last = x;
            /* Later sites may now sit in a different suite: collect again.
             * Sites up to this one keep their tree-order positions. */
            site_count = 0;
            if (!collect_tries(s, c->first, sites, &site_count, site_cap, 0) || site_count <= t)
                return refuse(c, "3.14 borrow model try-statement limit", NONE);
        }
    }
    if (deviations && !single_line)
    {
        deviations = with_headers(&m, deviations, &first);
        if (deviations < 0) return refuse(c, "3.14 borrow model stack/work limit", NONE);
    }
    if (deviations && !single_line && !c->release314->layout_lines && py314_line_prepare(s, c))
        return py314_borrow_check(s, c, false);
    if (deviations && !single_line && !c->release314->layout_reads && py314_read_lines(s, c))
        return py314_borrow_check(s, c, false);
    if (deviations && !single_line && !c->release314->k94_store_lines && py_k94_store_lines(s, c)) /* K94 */
        return py314_borrow_check(s, c, false);
    if (deviations)
        return refuse(c, "3.14 borrowed-load flags disagree with the recovered statement layout", first);
    if (moved && !py_scope_order(s, c))
        return refuse(c, "3.14 try else/continuation split changes name/constant table order", NONE);
    return true;
}

/* 3.14 allocates the implicit return None after every other constant and
 * clones it into earlier exits. A recovered "if test: ...; return None"
 * followed by a suite that falls off the function end therefore has the
 * constant order of "if test: ... else: ...". When the explicit spelling
 * fails the table-order proof, try that if/else spelling once. */
typedef struct tail_change { py_stmt *st, *body_last_prev, *ret, *next, *orelse, *exit_prev, *exit; } tail_change;
static bool none_return(py_source *s, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    return st && st->kind == PS_RETURN && !st->next && (!st->a || (st->a->kind == PE_NAME && st->a->text
        && !strcmp(st->a->text, "None")) || (st->a->kind == PE_CONST
        && xxbyte_python_object_info(s->file, st->a->object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE));
}
/* The suite reaches the function end; a final None return is the recovered
 * implicit exit (returned in *exit for removal). */
static bool falls_off(py_source *s, py_stmt *st, py_stmt **exit_prev, py_stmt **exit)
{
    py_stmt *last = st, *prev = NULL;
    *exit_prev = *exit = NULL;
    if (!st) return false;
    while (last->next) prev = last, last = last->next;
    if (none_return(s, last))
    {
        if (!prev) return false;
        *exit_prev = prev;
        *exit = last;
        last = prev;
        prev->next = NULL;
        bool ok = !exits(st, 0) && last->kind != PS_WHILE && last->kind != PS_FOR && last->kind != PS_TRY
            && last->kind != PS_WITH && last->kind != PS_MATCH && last->kind != PS_FINALLY && last->kind != PS_IF;
        prev->next = *exit;
        return ok;
    }
    if (exits(st, 0)) return false;
    return last->kind != PS_WHILE && last->kind != PS_FOR && last->kind != PS_TRY && last->kind != PS_WITH
        && last->kind != PS_MATCH && last->kind != PS_FINALLY && last->kind != PS_IF;
}
bool py314_return_tails(py_source *s, py_code *c)
{
    tail_change changes[32];
    size_t count = 0;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->class_body || c == s->codes + s->root
        || (c->view.metadata.flags & (0x20u | 0x80u | 0x200u))) return false;
    /* An elif chain repeats the shape in each moved else suite. */
    py_stmt *st = c->first;
    while (st && count < 32)
    {
        if (!s->work) break;
        --s->work;
        py_stmt *exit_prev = NULL, *exit = NULL, *prev = NULL, *last = st->body;
        bool tail = false, split = false;
        if (st->kind == PS_IF && st->body)
        {
            tail = !st->orelse && st->next && falls_off(s, st->next, &exit_prev, &exit);
            split = !tail && st->orelse && !st->next && falls_off(s, st->orelse, &exit_prev, &exit);
        }
        if (tail || split)
        {
            while (last->next) prev = last, last = last->next;
            if (!prev || !none_return(s, last)) tail = split = false;
        }
        if (!tail && !split) { st = st->next; continue; }
        changes[count].st = st;
        changes[count].body_last_prev = prev;
        changes[count].ret = last;
        changes[count].next = st->next;
        changes[count].orelse = st->orelse;
        changes[count].exit_prev = exit_prev;
        changes[count++].exit = exit;
        if (exit_prev) exit_prev->next = NULL;
        prev->next = NULL;
        if (tail) st->orelse = st->next;
        st->next = NULL;
        /* The if statement now ends its suite; continue in its else. */
        st = st->orelse;
    }
    if (!count) return false;
    xxdecompiler_unit_code_result saved = *c->result;
    bool ok = py_scope_order(s, c);
    *c->result = saved;
    if (ok)
    {
        c->last = NULL;
        for (py_stmt *x = c->first; x; x = x->next) c->last = x;
        return true;
    }
    for (size_t i = count; i; i--)
    {
        tail_change *t = changes + i - 1;
        t->st->next = t->next;
        t->st->orelse = t->orelse;
        t->body_last_prev->next = t->ret;
        if (t->exit_prev) t->exit_prev->next = t->exit;
    }
    return false;
}
