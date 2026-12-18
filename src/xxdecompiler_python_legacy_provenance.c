/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_provenance.h"
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_placement.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_k78.h"
#include "xxdecompiler_python_k87.h" /* K87 */
#include "xxdecompiler_python_k96.h" /* K96 */
#include <stdlib.h>
#include <string.h>
#ifdef PY_PROVENANCE_TRACE
#include <stdio.h>
#define TRACE(...) (getenv("PY_PROVENANCE_TRACE") ? fprintf(stderr, __VA_ARGS__) : 0)
#else
#define TRACE(...) ((void)0)
#endif
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
#define WHY "unreachable compiler block requires scope/exit provenance"
/* The same refusal for a code object whose inaccessible instructions were all
 * marked by the older epilogue proofs. */
#define OLDER "inaccessible compiler epilogue is not the predicted suite boundary"
/* PS_WHILE.flags of a constant-test loop (legacy_while.c). */
#define LEGACY_INFINITE UINT32_C(0x10000)
#define PV_DEPTH 64u
#define PV_REPAIRS 64u
#define PV_NODES 262144u
/* The suite of its owner that a statement belongs to. */
enum { R_TOP, R_IF_BODY, R_IF_ELSE, R_LOOP_BODY, R_LOOP_ELSE, R_TRY_BODY, R_HANDLER, R_TRY_ELSE, R_WITH_BODY, R_FIN_BODY, R_FIN_FINAL, R_OTHER };
/* Results of one proof step. */
enum { PV_FAIL, PV_OK, PV_REPAIRED };
/* Labels a predicted jump can name. */
enum { L_AFTER, L_HEADER, L_ELSE, L_END };
typedef struct pv_node
{
    py_stmt *st;
    py_handler *handler;
    uint32_t parent, prev, next;
    uint32_t first, last; /* instructions owned by the subtree, PY_NO_INDEX without any */
    uint8_t role;
} pv_node;
typedef struct pv_id
{
    uint32_t identity, node;
    const py_handler *tag; /* header expression of this handler */
    uint8_t part;          /* 0 statement, 1..3 its expressions a, b, c */
} pv_id;
typedef struct pv_pos
{
    uint32_t pc;
    /* The instruction in front is a RETURN_VALUE and no jump target of the
     * unoptimized code lies in between: the peephole pass removed what the
     * code generator emitted here. */
    bool open;
} pv_pos;
typedef struct pv
{
    py_source *s;
    py_code *c;
    uint8_t *pending, *explained, *marks;
    pv_node *nodes;
    pv_id *ids;
    size_t node_count, id_count, node_cap, id_cap;
    unsigned repairs;
    uint32_t relabel; /* node whose deleted epilogue is present: it needs a label */
    uint32_t extend, extend_to; /* try statement whose handler exit lies behind its end: it has an else suite */
    bool limit;
    bool handlers_only; /* stop a handler tail in front of the finally entry of its statement */
    /* K87: where the last successful run stopped climbing (the next suite end
     * of its chain), keyed by the run's start. */
    bool resume;
    uint32_t resume_start_node, resume_start_owner, resume_node, resume_owner;
    const py_handler *resume_start_handler, *resume_handler;
    uint8_t resume_role;
    pv_pos resume_pos;
} pv;
static bool legacy(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(9);
}
static bool tick(pv *m)
{
    if (!m->s->work) { m->limit = true; return false; }
    --m->s->work;
    return true;
}
static bool vocabulary(uint32_t raw)
{
    switch (raw)
    {
    case OP(POP_BLOCK): case OP(POP_EXCEPT): case OP(JUMP_FORWARD): case OP(JUMP_ABSOLUTE): case OP(LOAD_CONST):
    case OP(RETURN_VALUE): case OP(END_FINALLY): case OP(RERAISE): case OP(BEGIN_FINALLY): case OP(POP_TOP):
    case OP(DUP_TOP): case OP(CALL_FUNCTION): case OP(STORE_FAST): case OP(STORE_NAME): case OP(STORE_DEREF):
    case OP(STORE_GLOBAL): case OP(DELETE_FAST): case OP(DELETE_NAME): case OP(DELETE_DEREF): case OP(DELETE_GLOBAL):
        return true;
    default:
        return false;
    }
}
/* The graph reaches the dispatch of an empty finally (3.6/3.7) through the
 * exceptional edge although its protected suite always leaves: the END_FINALLY
 * never falls through, so the source behind it is dead just as behind a
 * return. The legacy cleanup facts prove the suite terminal and the cleanup
 * empty; only the setup itself may name the dispatch. */
static bool empty_finally_dispatch(py_source *s, const py_code *c, const py_cfg *g, size_t block)
{
    const py_norm *n = &c->norm;
    uint32_t first = g->blocks[block].first, end = g->blocks[block].end;
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || first >= end || end > n->count || !g->flow_reachable[block])
        return false;
    const py_op *p = n->ops + first;
    if (p->raw.id != OP(END_FINALLY)
        || (p->flags & (PY_JUMP | PY_SETUP | PY_STOP | PY_GEN_SKIP | PY_GEN_EXPR | PY_LEGACY_DEAD))) return false;
    const py_legacy_cleanup *r = NULL;
    for (const py_legacy_cleanup *q = py_legacy_cleanup_regions(n); q; q = q->next)
    {
        if (!s->work) return false;
        --s->work;
        if (!q->with && q->first < q->dispatch && q->dispatch == first && q->end == first
            && q->body_end == q->dispatch)
        {
            r = q;
            break;
        }
    }
    if (!r || !r->dispatch) return false;
    const py_op *before = n->ops + r->dispatch - 1;
    if (before->raw.id != OP(RETURN_VALUE) && before->raw.id != OP(RAISE_VARARGS)) return false;
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *q = n->ops + pc;
        if (pc != r->first && (q->flags & (PY_JUMP | PY_SETUP)) && q->target == first) return false;
    }
    return true;
}
static bool candidate(py_source *s, const py_code *c, const py_cfg *g, size_t block)
{
    uint32_t first = g->blocks[block].first, end = g->blocks[block].end;
    if (g->flow_reachable[block] && !empty_finally_dispatch(s, c, g, block)) return false;
    return first < end && !(c->norm.ops[first].flags & PY_LEGACY_DEAD)
        && !(first == 2 && end == 4 && py_legacy_folded_true_return(s, c, 1))
        && !(end == first + 1 && first >= 2 && py_legacy_folded_true_stmt(s, c, first - 2, NULL))
        && !py_gen_unreachable(&c->norm, first, end) && !py_star_orphan(c, first, end)
        && !py_legacy_finally_exit_epilogue(s, c, g, first, end);
}
bool py_legacy_provenance_dead(py_source *s, py_code *c, const py_cfg *g)
{
    py_norm *n = &c->norm;
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    if (!legacy(c) || !f || !n->count) return true;
    bool any = false;
    for (size_t block = 0; block < g->normal.count; ++block)
    {
        if (!s->work) return false;
        --s->work;
        if (!candidate(s, c, g, block)) continue;
        any = true;
        uint32_t split = py_k87_dead_split(s, c, g->blocks[block].first, g->blocks[block].end); /* K87: dead source behind */
        for (uint32_t pc = g->blocks[block].first; pc < split; ++pc)
        {
            if (!s->work) return false;
            --s->work;
            /* Anything else is source the compiler could not reach; it has
             * no epilogue owner and keeps the fallback. */
            if (!vocabulary(n->ops[pc].raw.id) || (n->ops[pc].flags & (PY_GEN_SKIP | PY_GEN_EXPR | PY_SETUP | PY_COND)))
            {
                TRACE("== dead pass leaves %s: op %u %s flags %x\n", py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false), pc, n->ops[pc].raw.mnemonic, n->ops[pc].flags);
                return true;
            }
        }
    }
    if (!any) return true;
    /* An address step of 255 in the line table switches the peephole pass
     * off; the model below describes its output. */
    for (size_t i = 0; i < c->view.line_table_size; i += 2)
    {
        if (!s->work) return false;
        --s->work;
        if (c->view.line_table[i] == 255) return true;
    }
    uint8_t *pending = (uint8_t *)xdc_arena_alloc(&s->arena, n->count);
    if (!pending) return false;
    memset(pending, 0, n->count);
    for (size_t block = 0; block < g->normal.count; ++block)
    {
        if (!candidate(s, c, g, block)) continue;
        uint32_t split = py_k87_dead_split(s, c, g->blocks[block].first, g->blocks[block].end); /* K87 */
        py_k87_dead_source_note(s, c, split, g->blocks[block].end);
        for (uint32_t pc = g->blocks[block].first; pc < split; ++pc)
            if (!(n->ops[pc].flags & PY_LEGACY_DEAD))
            {
                n->ops[pc].flags |= PY_LEGACY_DEAD;
                pending[pc] = 1;
            }
    }
    f->provenance63 = pending;
    n->ops[0].flags |= PY_LEGACY_RECOVERED;
    return true;
}
/* ---- statement index ---------------------------------------------------- */
static int id_order(const void *a, const void *b)
{
    uint32_t x = ((const pv_id *)a)->identity, y = ((const pv_id *)b)->identity;
    return x < y ? -1 : x > y;
}
static const pv_id *find(const pv *m, uint32_t identity)
{
    size_t low = 0, high = m->id_count;
    while (low < high)
    {
        size_t middle = low + (high - low) / 2;
        if (m->ids[middle].identity < identity) low = middle + 1;
        else high = middle;
    }
    return low < m->id_count && m->ids[low].identity == identity ? m->ids + low : NULL;
}
static bool add_expr(pv *m, const py_expr *e, uint32_t node, uint8_t part, const py_handler *tag, unsigned depth, bool count)
{
    if (!e) return true;
    if (depth > PV_DEPTH * 4u || !tick(m)) return false;
    if (count) ++m->id_cap;
    else
    {
        if (m->id_count == m->id_cap) return false;
        m->ids[m->id_count++] = (pv_id){e->identity, node, tag, part};
    }
    for (size_t i = 0; e->items && i < e->count; ++i)
        if (!add_expr(m, e->items[i], node, part, tag, depth + 1, count)) return false;
    for (const py_comp_clause *clause = e->clauses; clause; clause = clause->next)
    {
        if (!tick(m)) return false;
        if (!add_expr(m, clause->target, node, part, tag, depth + 1, count)
            || !add_expr(m, clause->value, node, part, tag, depth + 1, count)) return false;
    }
    return add_expr(m, e->a, node, part, tag, depth + 1, count) && add_expr(m, e->b, node, part, tag, depth + 1, count)
        && add_expr(m, e->c, node, part, tag, depth + 1, count);
}
static bool collect(pv *m, py_stmt *suite, uint32_t parent, uint8_t role, py_handler *handler, unsigned depth, bool count)
{
    uint32_t previous = PY_NO_INDEX;
    if (depth > PV_DEPTH) return false;
    for (py_stmt *st = suite; st; st = st->next)
    {
        if (!tick(m)) return false;
        uint32_t node = (uint32_t)(count ? m->node_cap : m->node_count);
        if (count)
        {
            if (++m->node_cap > PV_NODES) return false;
            ++m->id_cap;
        }
        else
        {
            if (m->node_count == m->node_cap || m->id_count == m->id_cap) return false;
            m->nodes[m->node_count++] = (pv_node){st, handler, parent, previous, PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX, role};
            if (previous != PY_NO_INDEX) m->nodes[previous].next = node;
            m->ids[m->id_count++] = (pv_id){st->identity, node, NULL, 0};
        }
        previous = node;
        if (!add_expr(m, st->a, node, 1, NULL, 0, count) || !add_expr(m, st->b, node, 2, NULL, 0, count)
            || !add_expr(m, st->c, node, 3, NULL, 0, count)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
        {
            if (!tick(m)) return false;
            if (!add_expr(m, h->type, node, 0, h, 0, count) || !add_expr(m, h->name, node, 0, h, 0, count)) return false;
        }
        uint8_t body = R_OTHER, other = R_OTHER;
        switch (st->kind)
        {
        case PS_IF: body = R_IF_BODY; other = R_IF_ELSE; break;
        case PS_WHILE: case PS_FOR: body = R_LOOP_BODY; other = R_LOOP_ELSE; break;
        case PS_TRY: body = R_TRY_BODY; other = R_TRY_ELSE; break;
        case PS_WITH: body = R_WITH_BODY; break;
        case PS_FINALLY: body = R_FIN_BODY; other = R_FIN_FINAL; break;
        default: break;
        }
        if (!collect(m, st->body, node, body, NULL, depth + 1, count)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!collect(m, h->body, node, R_HANDLER, h, depth + 1, count)) return false;
        if (!collect(m, st->orelse, node, other, NULL, depth + 1, count)
            || !collect(m, st->finalbody, node, st->kind == PS_TRY ? R_FIN_FINAL : R_OTHER, NULL, depth + 1, count)) return false;
    }
    return true;
}
static bool build(pv *m)
{
    py_code *c = m->c;
    m->node_cap = m->id_cap = m->node_count = m->id_count = 0;
    if (!collect(m, c->first, PY_NO_INDEX, R_TOP, NULL, 0, true) || !m->node_cap) return false;
    m->nodes = (pv_node *)xdc_arena_alloc(&m->s->arena, m->node_cap * sizeof(*m->nodes));
    m->ids = (pv_id *)xdc_arena_alloc(&m->s->arena, m->id_cap * sizeof(*m->ids));
    if (!m->nodes || !m->ids) { m->limit = true; return false; }
    if (!collect(m, c->first, PY_NO_INDEX, R_TOP, NULL, 0, false)) return false;
    if (m->s->work < m->id_count) { m->limit = true; return false; }
    m->s->work -= m->id_count;
    qsort(m->ids, m->id_count, sizeof(*m->ids), id_order);
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(m)) return false;
        uint32_t owner = py_k87_owner(c, pc);
        const pv_id *id = owner && owner != PY_NO_INDEX ? find(m, owner) : NULL;
        if (!id) continue;
        pv_node *node = m->nodes + id->node;
        if (node->first == PY_NO_INDEX) node->first = pc;
        node->last = pc;
    }
    for (size_t i = m->node_count; i-- > 1;)
    {
        const pv_node *node = m->nodes + i;
        if (node->parent == PY_NO_INDEX || node->first == PY_NO_INDEX) continue;
        pv_node *parent = m->nodes + node->parent;
        if (parent->first == PY_NO_INDEX || node->first < parent->first) parent->first = node->first;
        if (parent->last == PY_NO_INDEX || node->last > parent->last) parent->last = node->last;
    }
    return true;
}
static uint32_t node_of(const pv *m, const py_stmt *st)
{
    const pv_id *id = st ? find(m, st->identity) : NULL;
    return id && !id->part && !id->tag && m->nodes[id->node].st == st ? id->node : PY_NO_INDEX;
}
static uint32_t last_in(pv *m, const py_stmt *suite)
{
    while (suite && suite->next)
    {
        if (!tick(m)) return PY_NO_INDEX;
        suite = suite->next;
    }
    return node_of(m, suite);
}
static bool compound(const py_stmt *st)
{
    return st->kind == PS_IF || st->kind == PS_WHILE || st->kind == PS_FOR || st->kind == PS_TRY || st->kind == PS_WITH
        || st->kind == PS_FINALLY || st->kind == PS_MATCH || st->kind == PS_CASE;
}
/* The suite a compound statement emits last. */
static const py_stmt *final_suite(const py_stmt *st, py_handler **handler)
{
    *handler = NULL;
    switch (st->kind)
    {
    case PS_IF: case PS_WHILE: case PS_FOR: return st->orelse ? st->orelse : st->body;
    case PS_WITH: return st->body;
    case PS_FINALLY: return st->orelse;
    case PS_TRY:
        if (!st->handlers) return NULL;
        if (st->finalbody) return st->finalbody;
        if (st->orelse) return st->orelse;
        for (*handler = st->handlers; (*handler)->next;) *handler = (*handler)->next;
        return (*handler)->body;
    default: return NULL;
    }
}
static bool dead(const pv *m, uint32_t pc)
{
    return pc < m->c->norm.count && (m->c->norm.ops[pc].flags & PY_LEGACY_DEAD);
}
static bool plain_jump(const py_op *op)
{
    return (op->raw.id == OP(JUMP_FORWARD) || op->raw.id == OP(JUMP_ABSOLUTE)) && (op->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
static bool is_none(pv *m, uint32_t slot)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return xxbyte_python_object_child(m->s->file, m->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(m->s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool breaks(pv *m, const py_stmt *st, unsigned depth)
{
    for (; st; st = st->next)
    {
        if (depth > PV_DEPTH || !tick(m)) return true;
        if (st->kind == PS_BREAK) return true;
        if (st->kind == PS_WHILE || st->kind == PS_FOR)
        {
            if (breaks(m, st->orelse, depth + 1)) return true;
            continue;
        }
        if (breaks(m, st->body, depth + 1) || breaks(m, st->orelse, depth + 1) || breaks(m, st->finalbody, depth + 1)) return true;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (breaks(m, h->body, depth + 1)) return true;
    }
    return false;
}
/* ---- positions ---------------------------------------------------------- */
static bool after(pv *m, uint32_t node, pv_pos *pos, unsigned depth);
static bool tail(pv *m, uint32_t node, pv_pos *pos, bool seek, bool *done, unsigned depth);
static bool tail_role(pv *m, uint32_t owner, uint8_t role, const py_handler *h, uint32_t node, pv_pos *pos, bool seek, bool *done,
    unsigned depth);
static bool label(pv *m, int kind, uint32_t node, uint32_t *pc, unsigned depth);
static bool constant_loop(pv *m, uint32_t node, uint32_t *test)
{
    const py_code *c = m->c;
    const pv_node *loop = m->nodes + node;
    *test = PY_NO_INDEX;
    if (loop->st->kind != PS_WHILE) return false;
    for (uint32_t pc = loop->first; loop->first != PY_NO_INDEX && pc <= loop->last; ++pc)
    {
        if (!tick(m)) return false;
        const pv_id *id = py_k87_owner(c, pc) && py_k87_owner(c, pc) != PY_NO_INDEX ? find(m, py_k87_owner(c, pc)) : NULL;
        if (id && id->node == node && id->part == 1) { *test = pc; return false; }
    }
    return !m->limit;
}
/* The first instruction of a loop iteration: the target of its latch. */
static bool header(pv *m, uint32_t node, uint32_t *pc)
{
    const py_code *c = m->c;
    const pv_node *loop = m->nodes + node;
    uint32_t body = node_of(m, loop->st->body), test;
    if (body != PY_NO_INDEX && m->nodes[body].first == PY_NO_INDEX /* K96: `while 1: pass` */
        && (*pc = py_k96_empty_latch(m->s, c, loop->st)) != PY_NO_INDEX) return true;
    if (body == PY_NO_INDEX || m->nodes[body].first == PY_NO_INDEX) return false;
    if (loop->st->kind == PS_FOR)
    {
        if ((loop->st->flags & 1) && c->view.mode > PY(7)) return false; /* K83: 3.6/3.7 async for steps at GET_ANEXT */
        for (uint32_t at = m->nodes[body].first; at-- > 0 && loop->first != PY_NO_INDEX && at >= loop->first;)
        {
            if (!tick(m)) return false;
            if (c->norm.ops[at].raw.id != OP(FOR_ITER)
                && !((loop->st->flags & 1) && c->norm.ops[at].raw.id == OP(GET_ANEXT) && c->norm.ops[at].id == OP(FOR_ITER))) continue;
            *pc = at;
            return true;
        }
        return false;
    }
    if (loop->st->kind != PS_WHILE) return false;
    bool constant = constant_loop(m, node, &test);
    if (m->limit) return false;
    *pc = constant ? m->nodes[body].first : test;
    return true;
}
/* The loop a break or continue at this statement belongs to. */
static uint32_t loop_of(pv *m, uint32_t node)
{
    for (unsigned depth = 0; node != PY_NO_INDEX && depth <= PV_DEPTH; ++depth)
    {
        if (!tick(m)) return PY_NO_INDEX;
        if (m->nodes[node].role == R_LOOP_BODY) return m->nodes[node].parent;
        node = m->nodes[node].parent;
    }
    return PY_NO_INDEX;
}
/* Position behind the three exception pops of a handler header that starts
 * at `pc`, and behind the binding block setup of a bound name. */
static bool handler_start(pv *m, const py_stmt *st, const py_handler *h, uint32_t pc, uint32_t *start)
{
    const py_code *c = m->c;
    const py_op *ops = c->norm.ops;
    uint32_t count = (uint32_t)c->norm.count;
    if (h->type)
    {
        if (pc >= count || ops[pc].raw.id != OP(DUP_TOP)) return false;
        uint32_t last = PY_NO_INDEX;
        for (uint32_t at = pc + 1; at < count; ++at)
        {
            if (!tick(m)) return false;
            const pv_id *id = py_k87_owner(c, at) && py_k87_owner(c, at) != PY_NO_INDEX ? find(m, py_k87_owner(c, at)) : NULL;
            if (id && id->tag == h) { last = at; continue; }
            if (ops[at].raw.id == OP(JUMP_IF_NOT_EXC_MATCH)
                || (ops[at].raw.id == OP(POP_JUMP_IF_FALSE) && ops[at - 1].raw.id == OP(COMPARE_OP) && ops[at - 1].raw_arg == 10))
            {
                last = at;
                break;
            }
            if (ops[at].raw.id == OP(COMPARE_OP) && ops[at].raw_arg == 10) continue;
            return false;
        }
        if (last == PY_NO_INDEX) return false;
        pc = last + 1;
    }
    else if (h->name || h->next) return false;
    if (pc + 3 > count || ops[pc].raw.id != OP(POP_TOP) || ops[pc + 2].raw.id != OP(POP_TOP)) return false;
    if (!h->name)
    {
        if (ops[pc + 1].raw.id != OP(POP_TOP)) return false;
        *start = pc + 3;
        return true;
    }
    if (pc + 4 > count || ops[pc + 3].raw.id != OP(SETUP_FINALLY)) return false;
    (void)st;
    *start = pc + 4;
    return true;
}
/* A suite without instructions: nothing, or a lone pass. */
static bool empty_suite(const pv *m, const py_stmt *suite)
{
    if (!suite) return true;
    if (suite->kind != PS_PASS || suite->next) return false;
    uint32_t node = node_of(m, suite);
    return node != PY_NO_INDEX && m->nodes[node].first == PY_NO_INDEX;
}
/* Position of the first body instruction of a handler: behind the epilogue
 * of the suite in front of it and its own header. */
static bool handler_entry(pv *m, uint32_t owner, const py_handler *handler, pv_pos *pos, unsigned depth);
/* Position behind the last statement of a suite; an empty handler suite
 * (its lone pass owns no instruction) ends where it starts. */
static bool suite_end(pv *m, uint32_t owner, uint8_t role, const py_handler *handler, pv_pos *pos, unsigned depth)
{
    if (owner == PY_NO_INDEX || depth > PV_DEPTH || !tick(m)) return false;
    const py_stmt *st = m->nodes[owner].st;
    const py_stmt *suite = role == R_HANDLER ? (handler ? handler->body : NULL) : role == R_TRY_BODY ? st->body : NULL;
    if (role != R_HANDLER && role != R_TRY_BODY) return false;
    if (!empty_suite(m, suite)) return after(m, last_in(m, suite), pos, depth + 1);
    return role == R_HANDLER && handler && handler_entry(m, owner, handler, pos, depth + 1);
}
static bool handler_entry(pv *m, uint32_t owner, const py_handler *handler, pv_pos *pos, unsigned depth)
{
    const py_stmt *st = m->nodes[owner].st;
    const py_handler *before = NULL;
    if (st->kind != PS_TRY || depth > PV_DEPTH) return false;
    for (const py_handler *h = st->handlers; h && h != handler; h = h->next)
    {
        if (!tick(m)) return false;
        before = h;
    }
    pv_pos entry;
    bool done = false;
    if (!suite_end(m, owner, before ? R_HANDLER : R_TRY_BODY, before, &entry, depth + 1)
        || !tail_role(m, owner, before ? R_HANDLER : R_TRY_BODY, before, PY_NO_INDEX, &entry, true, &done, depth + 1) || !done) return false;
    if (!handler_start(m, st, handler, entry.pc, &pos->pc)) return false;
    pos->open = false;
    return true;
}
/* Position right behind a statement. */
static bool after(pv *m, uint32_t node, pv_pos *pos, unsigned depth)
{
    if (node == PY_NO_INDEX || depth > PV_DEPTH || !tick(m)) return false;
    const py_code *c = m->c;
    const pv_node *n = m->nodes + node;
    const py_stmt *st = n->st;
    if (!compound(st))
    {
        if (n->first == PY_NO_INDEX && n->role == R_LOOP_BODY && n->prev == PY_NO_INDEX && n->next == PY_NO_INDEX /* K96 */
            && (pos->pc = py_k96_empty_latch(m->s, c, m->nodes[n->parent].st)) != PY_NO_INDEX)
        {
            pos->open = false;
            return true;
        }
        if (n->first == PY_NO_INDEX) return false;
        uint32_t at = n->last;
        /* A latch that recovery credited to the last body statement. */
        while (st->kind != PS_BREAK && st->kind != PS_CONTINUE && at > n->first && plain_jump(c->norm.ops + at))
        {
            if (!tick(m)) return false;
            --at;
        }
        /* A terminal statement ends with its own instruction; machinery that
         * recovery credited to the last statement lies behind it. */
        if (st->kind == PS_RETURN || st->kind == PS_RAISE || st->kind == PS_BREAK || st->kind == PS_CONTINUE)
        {
            for (at = n->last + 1; at-- > n->first;)
            {
                if (!tick(m)) return false;
                const py_op *op = c->norm.ops + at;
                const pv_id *id = py_k87_owner(c, at) && py_k87_owner(c, at) != PY_NO_INDEX ? find(m, py_k87_owner(c, at)) : NULL;
                if (!id || id->node != node) continue;
                if (st->kind == PS_RETURN ? op->raw.id == OP(RETURN_VALUE) : st->kind == PS_RAISE ? op->raw.id == OP(RAISE_VARARGS)
                        : plain_jump(op) || op->raw.id == OP(BREAK_LOOP) || op->raw.id == OP(CONTINUE_LOOP)) break;
            }
            if (at < n->first || at == PY_NO_INDEX) return false;
        }
        pos->pc = at + 1;
        pos->open = c->norm.ops[at].raw.id == OP(RETURN_VALUE);
        return true;
    }
    if (st->kind == PS_FINALLY && c->view.mode == PY(9))
    {
        /* The exceptional copy of the finally suite ends the statement; its
         * RERAISE is followed by the exit label of the normal path. */
        if (n->last == PY_NO_INDEX || n->last + 1 >= c->norm.count || c->norm.ops[n->last + 1].raw.id != OP(RERAISE)) return false;
        pos->pc = n->last + 2;
        pos->open = false;
        return true;
    }
    py_handler *handler;
    const py_stmt *suite = final_suite(st, &handler);
    bool done = true;
    if (handler)
    {
        if (!suite_end(m, node, R_HANDLER, handler, pos, depth + 1)
            || !tail_role(m, node, R_HANDLER, handler, PY_NO_INDEX, pos, true, &done, depth + 1)) return false;
        return !done;
    }
    uint32_t last = last_in(m, suite);
    if (last == PY_NO_INDEX || !after(m, last, pos, depth + 1) || !tail(m, last, pos, true, &done, depth + 1)) return false;
    return !done;
}
/* The label a try body leaves through: behind the unmatched reraise. */
static bool else_label(pv *m, uint32_t node, uint32_t *pc, unsigned depth)
{
    const py_stmt *st = m->nodes[node].st;
    if (st->kind != PS_TRY || !st->handlers) return false;
    const py_handler *h = st->handlers;
    while (h->next)
    {
        if (!tick(m)) return false;
        h = h->next;
    }
    pv_pos pos;
    bool done = false, keep = m->handlers_only;
    if (!suite_end(m, node, R_HANDLER, h, &pos, depth + 1)) return false;
    m->handlers_only = true;
    bool ok = tail_role(m, node, R_HANDLER, h, PY_NO_INDEX, &pos, true, &done, depth + 1);
    m->handlers_only = keep;
    if (!ok) return false;
    /* With an else suite the handler tail stops in front of it; without one
     * it is the end of the statement, the same position. */
    *pc = pos.pc;
    return true;
}
static bool label(pv *m, int kind, uint32_t node, uint32_t *pc, unsigned depth)
{
    pv_pos pos;
    if (depth > PV_DEPTH) return false;
    if (kind == L_HEADER) return header(m, node, pc);
    if (kind == L_END)
    {
        /* The end of the handler part of a try statement. A finally suite
         * of the same statement follows it. */
        const py_stmt *st = m->nodes[node].st;
        if (st->kind != PS_TRY) return false;
        if (!st->finalbody) kind = L_AFTER;
        else if (!st->orelse) kind = L_ELSE;
        else
        {
            if (!after(m, last_in(m, st->orelse), &pos, depth)) return false;
            *pc = pos.pc;
            return true;
        }
    }
    if (kind == L_ELSE) return else_label(m, node, pc, depth);
    if (!after(m, node, &pos, depth)) return false;
    *pc = pos.pc;
    return true;
}
/* The label the unconditional jump at a label position was emitted for
 * (the peephole pass threads through it before it is threaded itself). */
static bool origin(pv *m, int kind, uint32_t node, uint32_t *pc, unsigned depth)
{
    if (depth > PV_DEPTH || node == PY_NO_INDEX || !tick(m)) return false;
    const pv_node *n = m->nodes + node;
    uint32_t follower = PY_NO_INDEX;
    if (kind == L_END)
    {
        if (n->st->finalbody) return false;
        kind = L_AFTER;
    }
    if (kind == L_ELSE)
    {
        if (n->st->orelse) follower = node_of(m, n->st->orelse);
        else return origin(m, L_AFTER, node, pc, depth + 1);
    }
    else if (kind != L_AFTER) return false;
    else if (n->next != PY_NO_INDEX) follower = n->next;
    if (kind == L_ELSE && follower == PY_NO_INDEX) return false;
    if (follower != PY_NO_INDEX)
    {
        const py_stmt *st = m->nodes[follower].st;
        uint32_t loop = loop_of(m, follower);
        if (loop == PY_NO_INDEX) return false;
        if (st->kind == PS_CONTINUE) return label(m, L_HEADER, loop, pc, depth + 1);
        if (st->kind == PS_BREAK && m->c->view.mode >= PY(8)) return label(m, L_AFTER, loop, pc, depth + 1);
        return false;
    }
    if (n->parent == PY_NO_INDEX) return false;
    const py_stmt *owner = m->nodes[n->parent].st;
    switch (n->role)
    {
    case R_IF_BODY:
        if (owner->orelse) return label(m, L_AFTER, n->parent, pc, depth + 1);
        return origin(m, L_AFTER, n->parent, pc, depth + 1);
    case R_IF_ELSE: case R_LOOP_ELSE: case R_TRY_ELSE:
        return origin(m, L_AFTER, n->parent, pc, depth + 1);
    case R_LOOP_BODY:
        return label(m, L_HEADER, n->parent, pc, depth + 1);
    default:
        return false;
    }
}
/* ---- predicted instructions --------------------------------------------- */
/* Consume the instruction at the position when it is the predicted one. */
static const py_op *take(pv *m, pv_pos *pos, bool seek, uint32_t raw)
{
    const py_code *c = m->c;
    if (pos->pc >= c->norm.count || !tick(m)) return NULL;
    const py_op *op = c->norm.ops + pos->pc;
    if (op->raw.id != raw) return NULL;
    if (dead(m, pos->pc) && m->marks[pos->pc]) return NULL; /* a compiler epilogue never starts a line */
    if (!seek && m->pending[pos->pc])
    {
        if (m->explained[pos->pc]) return NULL;
        m->explained[pos->pc] = 1;
    }
    ++pos->pc;
    return op;
}
/* An epilogue instruction the peephole pass removed is still present: the
 * statement in front of it needs a label, that is an else suite. */
static void present(pv *m, const pv_pos *pos, bool seek, uint32_t raw, uint32_t node)
{
    if (!seek && pos->pc < m->c->norm.count && m->pending[pos->pc] && !m->explained[pos->pc]
        && m->c->norm.ops[pos->pc].raw.id == raw && m->relabel == PY_NO_INDEX) m->relabel = node;
}
static bool plain(pv *m, pv_pos *pos, bool seek, uint32_t raw, uint32_t node)
{
    /* The 3.8 pass leaves an END_FINALLY in place and stops removing there;
     * the 3.9 pass does the same for RERAISE. */
    if (pos->open && ((raw == OP(RERAISE) && m->c->view.mode == PY(9)) || (raw == OP(END_FINALLY) && m->c->view.mode == PY(8))))
        pos->open = false;
    if (pos->open)
    {
        present(m, pos, seek, raw, node);
        return m->relabel == PY_NO_INDEX || seek;
    }
    return take(m, pos, seek, raw) != NULL;
}
static bool none(pv *m, pv_pos *pos, bool seek, uint32_t node)
{
    if (pos->open)
    {
        present(m, pos, seek, OP(LOAD_CONST), node);
        return m->relabel == PY_NO_INDEX || seek;
    }
    uint32_t at = pos->pc;
    const py_op *op = take(m, pos, seek, OP(LOAD_CONST));
    if (!op || !is_none(m, op->raw_arg)) return false;
    /* The compiler has one None constant. */
    for (uint32_t slot = 0; dead(m, at) && slot < op->raw_arg; ++slot)
    {
        if (!tick(m)) return false;
        if (is_none(m, slot)) return false;
    }
    return true;
}
static bool jump(pv *m, pv_pos *pos, bool seek, bool backward, int kind, uint32_t target, uint32_t node, unsigned depth)
{
    const py_code *c = m->c;
    if (pos->open)
    {
        present(m, pos, seek, backward ? OP(JUMP_ABSOLUTE) : OP(JUMP_FORWARD), node);
        if (m->relabel == PY_NO_INDEX && !seek && pos->pc < c->norm.count && !backward) present(m, pos, seek, OP(JUMP_ABSOLUTE), node);
        return m->relabel == PY_NO_INDEX || seek;
    }
    if (pos->pc >= c->norm.count) return false;
    const py_op *op = c->norm.ops + pos->pc;
    if (!plain_jump(op)) return false;
    if (!seek && dead(m, pos->pc))
    {
        uint32_t to, through;
        if (!label(m, kind, target, &to, depth + 1) || to >= c->norm.count) return false;
        const py_op *there = c->norm.ops + to;
        if (backward)
        {
            /* A latch whose header is itself a jump would be threaded. */
            if (plain_jump(there) || op->raw.id != OP(JUMP_ABSOLUTE) || op->target != to || to > pos->pc) return false;
        }
        else if (plain_jump(there))
        {
            if (!origin(m, kind, target, &through, depth + 1) || through >= c->norm.count) return false;
            /* The pass keeps the width of the instruction: it threads only
             * when the absolute address of the final target fits. The final
             * address is a lower bound of the one the pass saw. */
            uint32_t address = c->norm.ops[through].offset;
            bool fits = op->raw.size >= 6 || (op->raw.size == 4 ? address <= 0xffffu : address <= 0xffu);
            if (!(op->raw.id == OP(JUMP_ABSOLUTE) && op->target == through)
                && !(op->raw.id == OP(JUMP_FORWARD) && op->target == to && to > pos->pc && !fits)) return false;
        }
        else if (there->raw.id == OP(RETURN_VALUE) || op->raw.id != OP(JUMP_FORWARD) || op->target != to || to <= pos->pc)
        {
            /* A handler exit that passes the end of its try statement
             * proves an else suite in between. */
            const py_stmt *st = m->nodes[target].st;
            if (kind == L_END && st->kind == PS_TRY && !st->orelse && !st->finalbody && m->pending[pos->pc]
                && there->raw.id != OP(RETURN_VALUE) && (op->raw.id == OP(JUMP_ABSOLUTE) || op->target > to))
            {
                m->extend = target;
                m->extend_to = op->raw.id == OP(JUMP_FORWARD) ? op->target : PY_NO_INDEX;
            }
            return false;
        }
    }
    return take(m, pos, seek, op->raw.id) != NULL;
}
static bool store_family(uint32_t store, uint32_t erase)
{
    return (store == OP(STORE_FAST) && erase == OP(DELETE_FAST)) || (store == OP(STORE_NAME) && erase == OP(DELETE_NAME))
        || (store == OP(STORE_DEREF) && erase == OP(DELETE_DEREF)) || (store == OP(STORE_GLOBAL) && erase == OP(DELETE_GLOBAL));
}
/* `LOAD_CONST None; STORE name; DELETE name` of a bound handler name. */
static bool unbind(pv *m, pv_pos *pos, bool seek, uint32_t node, const py_op **store)
{
    if (pos->open)
    {
        present(m, pos, seek, OP(LOAD_CONST), node);
        return m->relabel == PY_NO_INDEX || seek;
    }
    if (!none(m, pos, seek, node) || pos->pc + 2 > m->c->norm.count) return false;
    const py_op *first = m->c->norm.ops + pos->pc, *second = first + 1;
    if (!store_family(first->raw.id, second->raw.id) || first->raw_arg != second->raw_arg) return false;
    if (*store && ((*store)->raw.id != first->raw.id || (*store)->raw_arg != first->raw_arg)) return false;
    *store = first;
    return take(m, pos, seek, first->raw.id) && take(m, pos, seek, second->raw.id);
}
/* The binding in the handler header whose block ends at `cleanup`. */
static bool bound_header(pv *m, uint32_t cleanup, const py_op *store)
{
    const py_op *ops = m->c->norm.ops;
    for (uint32_t pc = cleanup; pc-- > 3;)
    {
        if (!tick(m)) return false;
        if (ops[pc].raw.id != OP(SETUP_FINALLY) || ops[pc].target != cleanup) continue;
        return store && ops[pc - 1].raw.id == OP(POP_TOP) && ops[pc - 3].raw.id == OP(POP_TOP)
            && ops[pc - 2].raw.id == store->raw.id && ops[pc - 2].raw_arg == store->raw_arg;
    }
    return false;
}
/* Epilogue of the suite that ends with statement `node`, up to the end of
 * the owning statement (*done false) or to its next suite (*done true). */
static bool tail(pv *m, uint32_t node, pv_pos *pos, bool seek, bool *done, unsigned depth)
{
    const pv_node *n = m->nodes + node;
    return tail_role(m, n->parent, n->role, n->handler, node, pos, seek, done, depth);
}
/* Normal entry of a finally suite behind its try body (3.6-3.8). */
static bool fin_items(pv *m, pv_pos *pos, bool seek, uint32_t node)
{
    uint32_t mode = m->c->view.mode;
    if (mode == PY(9))
    {
        /* The normal exit is a copy of the finally suite: source. Only a
         * returning body, whose copy the peephole pass removed, has an
         * epilogue without it. */
        if (!pos->open) return false;
        pos->open = false;
        return true;
    }
    if (!plain(m, pos, seek, OP(POP_BLOCK), node)) return false;
    if (mode == PY(8) ? !plain(m, pos, seek, OP(BEGIN_FINALLY), node) : !none(m, pos, seek, node)) return false;
    pos->open = false;
    return true;
}
static bool tail_items(pv *m, uint32_t owner, uint8_t role, const py_handler *h, uint32_t node, pv_pos *pos, bool seek, bool *done,
    unsigned depth);
/* The same for the suite `role` of `owner`; `node` is its last statement or
 * PY_NO_INDEX for an empty handler suite. */
static bool tail_role(pv *m, uint32_t owner, uint8_t role, const py_handler *h, uint32_t node, pv_pos *pos, bool seek, bool *done,
    unsigned depth)
{
    pv_pos entry = *pos;
    if (tail_items(m, owner, role, h, node, pos, seek, done, depth)) return true;
    /* Recovery writes a break or continue for a suite exit that the peephole
     * pass threaded to the loop. That jump is the epilogue jump itself: the
     * epilogue starts in front of the statement, not behind it. An explicit
     * statement is followed by the epilogue and was accepted above. */
    if (node == PY_NO_INDEX || owner == PY_NO_INDEX || m->limit || m->relabel != PY_NO_INDEX || m->extend != PY_NO_INDEX
        || pos->pc != entry.pc) return false;
    const py_stmt *st = m->nodes[node].st, *own = m->nodes[owner].st;
    if (st->kind != PS_CONTINUE && st->kind != PS_BREAK) return false;
    uint32_t back = (role == R_HANDLER && h && !h->name) || role == R_TRY_BODY ? 2u : role == R_IF_BODY && own->orelse ? 1u : 0u;
    if (!back || entry.pc < back || !plain_jump(m->c->norm.ops + entry.pc - 1)) return false;
    *pos = (pv_pos){entry.pc - back, false};
    return tail_items(m, owner, role, h, node, pos, seek, done, depth);
}
static bool tail_items(pv *m, uint32_t owner, uint8_t role, const py_handler *h, uint32_t node, pv_pos *pos, bool seek, bool *done,
    unsigned depth)
{
    const py_code *c = m->c;
    uint32_t mode = c->view.mode;
    const py_stmt *st = owner == PY_NO_INDEX ? NULL : m->nodes[owner].st;
    const py_op *store = NULL;
    uint32_t test;
    if (depth > PV_DEPTH || !tick(m)) return false;
    *done = false;
    switch (role)
    {
    case R_TOP:
        if (!none(m, pos, seek, node) || !plain(m, pos, seek, OP(RETURN_VALUE), node) || pos->pc != c->norm.count) return false;
        *done = true;
        return true;
    case R_IF_BODY:
        if (st->orelse)
        {
            if (!jump(m, pos, seek, false, L_AFTER, owner, node, depth)) return false;
            *done = true;
        }
        pos->open = false;
        return true;
    case R_IF_ELSE:
        pos->open = false;
        return true;
    case R_LOOP_BODY:
    {
        if (st->kind == PS_FOR && (st->flags & 1) && mode > PY(7)) return false;
        if (!jump(m, pos, seek, true, L_HEADER, owner, node, depth)) return false;
        bool constant = constant_loop(m, owner, &test);
        if (m->limit) return false;
        if (!constant) pos->open = false;
        /* K83: the five-instruction StopAsyncIteration cleanup of a 3.6/3.7 async for. */
        if (st->kind == PS_FOR && (st->flags & 1)
            && (!plain(m, pos, seek, OP(POP_TOP), node) || !plain(m, pos, seek, OP(POP_TOP), node) || !plain(m, pos, seek, OP(POP_TOP), node)
                || !plain(m, pos, seek, OP(POP_EXCEPT), node) || !plain(m, pos, seek, OP(POP_TOP), node))) return false;
        if (mode <= PY(7) && !plain(m, pos, seek, OP(POP_BLOCK), node)) return false;
        if (st->orelse) { *done = true; return true; }
        if (mode <= PY(7) || (pos->open && breaks(m, st->body, 0))) pos->open = false;
        return !m->limit;
    }
    case R_LOOP_ELSE:
        if (mode <= PY(7) || (pos->open && breaks(m, st->body, 0))) pos->open = false;
        return !m->limit;
    case R_TRY_BODY:
        if (!st->handlers || (st->flags & 2)) return false;
        if (!plain(m, pos, seek, OP(POP_BLOCK), node) || !jump(m, pos, seek, false, L_ELSE, owner, node, depth)) return false;
        pos->open = false;
        *done = true;
        return true;
    case R_HANDLER:
    {
        if (!h || (st->flags & 2) || (h->name && !h->type)) return false;
        if (!h->type && !h->name && !h->next && !st->orelse && !st->finalbody
            && pos->open && (py_k78_return_latch(m->s, c, pos->pc) || py_k87_return_latch(m->s, c, pos->pc))) /* K87 */
        {
            pos->open = false;
            return true;
        }
        if (!h->name)
        {
            if (!plain(m, pos, seek, OP(POP_EXCEPT), node) || !jump(m, pos, seek, false, L_END, owner, node, depth)) return false;
        }
        else
        {
            if (!plain(m, pos, seek, OP(POP_BLOCK), node)) return false;
            if (mode == PY(9))
            {
                if (!plain(m, pos, seek, OP(POP_EXCEPT), node) || !unbind(m, pos, seek, node, &store)
                    || !jump(m, pos, seek, false, L_END, owner, node, depth)) return false;
            }
            else if (mode == PY(8) ? !plain(m, pos, seek, OP(BEGIN_FINALLY), node)
                : ((mode == PY(6) && !plain(m, pos, seek, OP(POP_EXCEPT), node)) || !none(m, pos, seek, node))) return false;
            /* The cleanup entry is the target of the binding block. */
            pos->open = false;
            uint32_t cleanup = pos->pc;
            if (!unbind(m, pos, seek, node, &store) || (!seek && !bound_header(m, cleanup, store))) return false;
            if (mode == PY(9))
            {
                if (!plain(m, pos, seek, OP(RERAISE), node)) return false;
            }
            else if (!plain(m, pos, seek, OP(END_FINALLY), node) || (mode >= PY(7) && !plain(m, pos, seek, OP(POP_EXCEPT), node))
                || !jump(m, pos, seek, false, L_END, owner, node, depth)) return false;
        }
        if (h->type) pos->open = false;
        if (h->next) { *done = true; return true; }
        if (!plain(m, pos, seek, mode <= PY(8) ? OP(END_FINALLY) : OP(RERAISE), node)) return false;
        pos->open = false;
        if (st->orelse || m->handlers_only) *done = true;
        else if (st->finalbody)
        {
            if (!fin_items(m, pos, seek, node)) return false;
            *done = true;
        }
        return true;
    }
    case R_TRY_ELSE:
        if (st->flags & 2) return false;
        pos->open = false;
        if (st->finalbody)
        {
            if (!fin_items(m, pos, seek, node)) return false;
            *done = true;
        }
        return true;
    case R_WITH_BODY:
        if (st->flags & 1) return false;
        if (!plain(m, pos, seek, OP(POP_BLOCK), node)) return false;
        if (mode == PY(9))
        {
            if (!none(m, pos, seek, node) || !plain(m, pos, seek, OP(DUP_TOP), node) || !plain(m, pos, seek, OP(DUP_TOP), node)) return false;
            if (!pos->open && (pos->pc >= c->norm.count || c->norm.ops[pos->pc].raw_arg != 3)) return false;
            if (!plain(m, pos, seek, OP(CALL_FUNCTION), node) || !plain(m, pos, seek, OP(POP_TOP), node)) return false;
            /* The normal exit skips the eight instructions of the exceptional one. */
            if (!pos->open)
            {
                const py_op *op = pos->pc < c->norm.count ? c->norm.ops + pos->pc : NULL;
                if (!op || pos->pc + 9 > c->norm.count) return false;
                if (dead(m, pos->pc) && !seek && (op->raw.id != OP(JUMP_FORWARD) || op->target != pos->pc + 9
                        || plain_jump(c->norm.ops + pos->pc + 9) || c->norm.ops[pos->pc + 9].raw.id == OP(RETURN_VALUE))) return false;
                if (!plain_jump(op) || !take(m, pos, seek, op->raw.id)) return false;
            }
            else present(m, pos, seek, OP(JUMP_FORWARD), node);
            if (m->relabel != PY_NO_INDEX && !seek) return false;
            pos->open = false;
            if (pos->pc >= c->norm.count || c->norm.ops[pos->pc].raw.id != OP(WITH_EXCEPT_START)) return false;
            uint32_t exit = pos->pc + 8;
            if (!plain(m, pos, seek, OP(WITH_EXCEPT_START), node) || pos->pc >= c->norm.count
                || c->norm.ops[pos->pc].target != pos->pc + 2 || !plain(m, pos, seek, OP(POP_JUMP_IF_TRUE), node)
                || !plain(m, pos, seek, OP(RERAISE), node) || !plain(m, pos, seek, OP(POP_TOP), node)
                || !plain(m, pos, seek, OP(POP_TOP), node) || !plain(m, pos, seek, OP(POP_TOP), node)
                || !plain(m, pos, seek, OP(POP_EXCEPT), node) || !plain(m, pos, seek, OP(POP_TOP), node) || pos->pc != exit) return false;
            return true;
        }
        if (mode == PY(8) ? !plain(m, pos, seek, OP(BEGIN_FINALLY), node) : !none(m, pos, seek, node)) return false;
        pos->open = false;
        return plain(m, pos, seek, OP(WITH_CLEANUP_START), node) && plain(m, pos, seek, OP(WITH_CLEANUP_FINISH), node)
            && plain(m, pos, seek, OP(END_FINALLY), node);
    case R_FIN_BODY:
        if (!fin_items(m, pos, seek, node)) return false;
        *done = true;
        return true;
    case R_FIN_FINAL:
        if (mode != PY(9)) return plain(m, pos, seek, OP(END_FINALLY), node);
        if (!plain(m, pos, seek, OP(RERAISE), node)) return false;
        pos->open = false;
        return true;
    default:
        return false;
    }
}
/* ---- repairs ------------------------------------------------------------- */
/* The inaccessible jump behind an if statement without an else suite is the
 * end of its body: the statements up to the jump target are the else suite. */
static int repair_jump(pv *m, uint32_t node, const pv_pos *pos)
{
    pv_node *n = m->nodes + node;
    py_stmt *st = n->st;
    const py_code *c = m->c;
    if (st->kind != PS_IF || st->orelse || n->next == PY_NO_INDEX || pos->pc >= c->norm.count || !m->pending[pos->pc]
        || m->explained[pos->pc] || !plain_jump(c->norm.ops + pos->pc) || m->repairs >= PV_REPAIRS) return PV_FAIL;
    const py_op *op = c->norm.ops + pos->pc;
    py_stmt *last = NULL;
    for (uint32_t at = n->next; at != PY_NO_INDEX; at = m->nodes[at].next)
    {
        if (!tick(m)) return PV_FAIL;
        /* A threaded jump leaves through the end of the enclosing suite. */
        if (op->raw.id == OP(JUMP_FORWARD) && (m->nodes[at].first == PY_NO_INDEX || m->nodes[at].first >= op->target)) break;
        last = m->nodes[at].st;
    }
    if (!last) return PV_FAIL;
    st->orelse = st->next;
    st->next = last->next;
    last->next = NULL;
    ++m->repairs;
    TRACE("repair: else suite behind the jump at %u\n", pos->pc);
    return PV_REPAIRED;
}
/* 1 when the suite can reach its end, 0 when it cannot, -1 on a limit. Only
 * the forms the repairs rely on count as leaving. */
static int falls(pv *m, const py_stmt *suite, unsigned depth)
{
    if (!suite) return 1;
    if (depth > PV_DEPTH) return -1;
    while (suite->next)
    {
        if (!tick(m)) return -1;
        suite = suite->next;
    }
    if (suite->kind == PS_RETURN || suite->kind == PS_RAISE || suite->kind == PS_BREAK || suite->kind == PS_CONTINUE) return 0;
    if (suite->kind != PS_IF || !suite->orelse) return 1;
    int body = falls(m, suite->body, depth + 1);
    return body ? body : falls(m, suite->orelse, depth + 1);
}
/* A compiler exit or jump that follows a return survives only behind a jump
 * target: the return ends the else suite of the nearest preceding statement
 * that supplies one, an if statement whose body ends with a return or a try
 * statement none of whose handlers reaches its end. Either placement of the
 * following statements compiles to the same instructions. */
static int repair_label(pv *m, uint32_t node)
{
    pv_node *n = m->nodes + node;
    if (m->repairs >= PV_REPAIRS) return PV_FAIL;
    for (uint32_t at = n->prev; at != PY_NO_INDEX; at = m->nodes[at].prev)
    {
        if (!tick(m)) return PV_FAIL;
        py_stmt *st = m->nodes[at].st;
        if (st->orelse) continue;
        if (st->kind == PS_IF)
        {
            pv_pos pos;
            uint32_t last = last_in(m, st->body);
            if (last == PY_NO_INDEX || !after(m, last, &pos, 0) || !pos.open) continue;
        }
        else if (st->kind == PS_TRY && st->handlers && !st->finalbody && !(st->flags & 2))
        {
            bool leaves = true;
            for (const py_handler *h = st->handlers; h && leaves; h = h->next)
            {
                if (!tick(m)) return PV_FAIL;
                leaves = falls(m, h->body, 0) == 0;
            }
            if (!leaves) continue;
        }
        else continue;
        st->orelse = st->next;
        st->next = NULL;
        ++m->repairs;
        TRACE("repair: else suite in front of the surviving epilogue\n");
        return PV_REPAIRED;
    }
    return PV_FAIL;
}
/* No handler of the try statement reaches its end and its exits pass the
 * following statements: those up to the exit target are its else suite. */
static int repair_else(pv *m, uint32_t node, uint32_t target)
{
    pv_node *n = m->nodes + node;
    py_stmt *st = n->st, *last = NULL;
    if (st->kind != PS_TRY || st->orelse || st->finalbody || !st->handlers || n->next == PY_NO_INDEX || m->repairs >= PV_REPAIRS) return PV_FAIL;
    for (const py_handler *h = st->handlers; h; h = h->next)
    {
        if (!tick(m) || falls(m, h->body, 0) != 0) return PV_FAIL;
    }
    for (uint32_t at = n->next; at != PY_NO_INDEX; at = m->nodes[at].next)
    {
        if (!tick(m)) return PV_FAIL;
        if (target != PY_NO_INDEX && (m->nodes[at].first == PY_NO_INDEX || m->nodes[at].first >= target)) break;
        last = m->nodes[at].st;
    }
    if (!last) return PV_FAIL;
    st->orelse = st->next;
    st->next = last->next;
    last->next = NULL;
    ++m->repairs;
    TRACE("repair: else suite of the try statement\n");
    return PV_REPAIRED;
}
/* ---- proof --------------------------------------------------------------- */
static bool settled(const pv *m, uint32_t pc, uint32_t run)
{
    return pc > run && (pc == m->c->norm.count || !dead(m, pc));
}
typedef struct pv_start
{
    uint32_t node, owner; /* last statement of the suite, or PY_NO_INDEX and the owner of an empty handler suite */
    const py_handler *handler;
} pv_start;
static int climb(pv *m, const pv_start *start, uint32_t run)
{
    pv_pos pos;
    uint32_t node = start->node, owner = start->owner;
    uint8_t role = R_HANDLER;
    m->relabel = m->extend = PY_NO_INDEX;
    const py_handler *handler = start->handler;
    if (node != PY_NO_INDEX)
    {
        owner = m->nodes[node].parent;
        role = m->nodes[node].role;
        handler = m->nodes[node].handler;
    }
    if (!(node != PY_NO_INDEX ? after(m, node, &pos, 0) : handler_entry(m, owner, handler, &pos, 0)) || pos.pc > run)
    {
        TRACE("no position behind node %d for run %u\n", (int)node, run);
        return PV_FAIL;
    }
    TRACE("run %u: from node %d at %u open %d\n", run, (int)node, pos.pc, pos.open);
    /* K87: a later run behind the same suite end (a statement whose last
     * statement is a nested try: each level leaves its own dead END_FINALLY)
     * continues the chain where the previous run settled; the instructions in
     * between were explained by that run. */
    bool resumed = m->resume && m->resume_start_node == start->node && m->resume_start_owner == start->owner
        && m->resume_start_handler == start->handler && m->resume_pos.pc > pos.pc && m->resume_pos.pc < run;
    if (resumed)
    {
        pos = m->resume_pos;
        node = m->resume_node;
        owner = m->resume_owner;
        role = m->resume_role;
        handler = m->resume_handler;
        TRACE("  resume at node %d pc %u\n", (int)node, pos.pc);
    }
    m->resume = false;
    for (unsigned depth = 0; depth <= 4u * PV_DEPTH; ++depth)
    {
        if (!tick(m)) return PV_FAIL;
        if (settled(m, pos.pc, run))
        {
            m->resume = true; /* K87 */
            m->resume_start_node = start->node;
            m->resume_start_owner = start->owner;
            m->resume_start_handler = start->handler;
            m->resume_pos = pos;
            m->resume_node = node;
            m->resume_owner = owner;
            m->resume_role = role;
            m->resume_handler = handler;
            return PV_OK;
        }
        if (node != PY_NO_INDEX && m->nodes[node].next != PY_NO_INDEX)
        {
            /* Reachable source cannot follow here: only an else suite can. */
            return pos.pc >= run ? repair_jump(m, node, &pos) : PV_FAIL;
        }
        bool done = false;
        m->relabel = m->extend = PY_NO_INDEX;
        if (!tail_role(m, owner, role, handler, node, &pos, false, &done, 0))
        {
            TRACE("tail of node %d (role %u) fails at %u\n", (int)node, role, pos.pc);
            if (m->relabel != PY_NO_INDEX && !m->limit) return repair_label(m, m->relabel);
            if (m->extend != PY_NO_INDEX && !m->limit) return repair_else(m, m->extend, m->extend_to);
            return PV_FAIL;
        }
        TRACE("  tail of node %d role %u -> %u open %d done %d\n", (int)node, role, pos.pc, pos.open, done);
        if (done)
        {
            if (settled(m, pos.pc, run)) return PV_OK;
            /* K87: the try suite of a finally statement ends at the finally
             * entry. A finally suite that cannot reach its end leaves its
             * END_FINALLY behind it unreachable: the live instructions up to
             * the run are the finally suite, the run continues behind it. */
            const py_stmt *fin = owner == PY_NO_INDEX ? NULL : m->nodes[owner].st;
            if (role == R_FIN_BODY && fin && fin->kind == PS_FINALLY && fin->orelse && pos.pc < run
                && m->c->norm.ops[run].raw.id == OP(END_FINALLY) && falls(m, fin->orelse, 0) == 0)
            {
                bool entry = false, live = true;
                for (uint32_t at = 0; at < pos.pc && tick(m); ++at)
                    entry = entry || (m->c->norm.ops[at].raw.id == OP(SETUP_FINALLY) && m->c->norm.ops[at].target == pos.pc);
                for (uint32_t at = pos.pc; at < run && live && tick(m); ++at) live = !dead(m, at);
                uint32_t last = last_in(m, fin->orelse);
                if (m->limit || !entry || !live || last == PY_NO_INDEX) return PV_FAIL;
                pos = (pv_pos){run, false};
                node = last;
                role = R_FIN_FINAL;
                handler = NULL;
                continue;
            }
            /* Inside an unreachable run the next suite can only be a handler
             * without statements. */
            const py_stmt *st = owner == PY_NO_INDEX ? NULL : m->nodes[owner].st;
            const py_handler *next = !st ? NULL : role == R_TRY_BODY ? st->handlers : role == R_HANDLER && handler ? handler->next : NULL;
            if (!next || !empty_suite(m, next->body) || !handler_start(m, st, next, pos.pc, &pos.pc)) return PV_FAIL;
            pos.open = false;
            role = R_HANDLER;
            handler = next;
            node = PY_NO_INDEX;
            continue;
        }
        if (owner == PY_NO_INDEX) return PV_FAIL;
        node = owner;
        owner = m->nodes[node].parent;
        role = m->nodes[node].role;
        handler = m->nodes[node].handler;
    }
    return PV_FAIL;
}
/* The suite end that the instructions in front of an unreachable run belong
 * to: its last statement, or the empty handler whose header they are. */
static bool anchor(pv *m, uint32_t run, pv_start *start)
{
    const py_code *c = m->c;
    const pv_id *id = NULL;
    for (uint32_t pc = run; pc-- > 0 && !id;)
    {
        if (!tick(m)) return false;
        if (py_k87_owner(c, pc) && py_k87_owner(c, pc) != PY_NO_INDEX && !(id = find(m, py_k87_owner(c, pc)))) return false;
    }
    if (!id) return false;
    uint32_t node = id->node;
    *start = (pv_start){PY_NO_INDEX, node, id->tag};
    if (id->tag) return empty_suite(m, id->tag->body);
    /* A latch belongs to its loop: the run follows the loop body. The
     * closing instructions of another statement belong to its end. */
    bool own = !id->part && compound(m->nodes[node].st);
    for (unsigned depth = 0; depth <= PV_DEPTH && compound(m->nodes[node].st); ++depth)
    {
        const py_stmt *st = m->nodes[node].st;
        py_handler *handler = NULL;
        if (own ? st->kind != PS_WHILE && st->kind != PS_FOR : st->kind == PS_FINALLY && c->view.mode == PY(9)) break;
        const py_stmt *suite = own ? st->body : final_suite(st, &handler);
        own = false;
        if (handler && empty_suite(m, suite))
        {
            *start = (pv_start){PY_NO_INDEX, node, handler};
            return true;
        }
        node = last_in(m, suite);
        if (node == PY_NO_INDEX) return false;
    }
    start->node = node;
    return true;
}
static bool line_marks(pv *m)
{
    const py_code *c = m->c;
    uint32_t address = 0;
    for (size_t i = 0; i + 1 < c->view.line_table_size; i += 2)
    {
        if (!tick(m)) return false;
        address += c->view.line_table[i];
        if (!c->view.line_table[i + 1]) continue;
        if (address / 2 >= c->norm.units) return false;
        /* A marker inside an instruction belongs to that instruction. */
        uint32_t at = address / 2;
        while (at && c->norm.offsets[at] == PY_NO_INDEX) --at;
        if (c->norm.offsets[at] == PY_NO_INDEX || c->norm.offsets[at] >= c->norm.count) return false;
        m->marks[c->norm.offsets[at]] = 1;
    }
    return !(c->view.line_table_size & 1);
}
#ifdef PY_PROVENANCE_TRACE
static void dump(const pv *m)
{
    static const char *roles[] = {"top", "if", "else", "loop", "loop-else", "try", "handler", "try-else", "with", "fin", "final", "other"};
    for (size_t i = 0; i < m->node_count; ++i)
        TRACE("node %zu kind %d role %s parent %d prev %d next %d pcs %d..%d\n", i, (int)m->nodes[i].st->kind, roles[m->nodes[i].role],
            (int)m->nodes[i].parent, (int)m->nodes[i].prev, (int)m->nodes[i].next, (int)m->nodes[i].first, (int)m->nodes[i].last);
    for (uint32_t pc = 0; pc < m->c->norm.count; ++pc)
    {
        const pv_id *id = py_k87_owner(m->c, pc) && py_k87_owner(m->c, pc) != PY_NO_INDEX ? find(m, py_k87_owner(m->c, pc)) : NULL;
        TRACE("%4u %-22s arg %-4u target %-5d owner %-10u node %d part %d%s%s%s\n", pc, m->c->norm.ops[pc].raw.mnemonic, m->c->norm.ops[pc].raw_arg,
            (int)m->c->norm.ops[pc].target, py_k87_owner(m->c, pc), id ? (int)id->node : -1, id ? (int)id->part : -1,
            id && id->tag ? " handler" : "", m->pending[pc] ? " PENDING" : dead(m, pc) ? " dead" : "", m->marks[pc] ? " line" : "");
    }
}
#endif
bool py_legacy_provenance_finish(py_source *s, py_code *c)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    if (!legacy(c) || !f) return true;
    if (!py_k87_dead_source_owned(c)) /* K87 */
    {
        py_reason(c->result, NULL, "unreachable source instructions are not owned by a recovered statement");
        return false;
    }
    size_t count = c->norm.count;
    /* Instructions that the older epilogue proofs marked get the same
     * provenance proof: one model owns every inaccessible instruction. */
    bool own = f->provenance63 != NULL, any = own;
    for (uint32_t pc = 0; !any && pc < count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        any = (c->norm.ops[pc].flags & PY_LEGACY_DEAD) != 0;
    }
    /* A body without candidates of this proof whose inaccessible jumps the
     * K40 suite-placement proof owns keeps that proof: it places them after
     * its own repairs of the tree. */
    if (!any || (!own && (c->norm.ops[0].flags & PY_LEGACY_MULTI))) return true;
    uint8_t *pending = f->provenance63 ? f->provenance63 : (uint8_t *)xdc_arena_alloc(&s->arena, count);
    if (!pending) return false;
    for (uint32_t pc = 0; pc < count; ++pc) pending[pc] = (c->norm.ops[pc].flags & PY_LEGACY_DEAD) != 0;
    pv m = {s, c, pending, NULL, NULL, NULL, NULL, 0, 0, 0, 0, 0, PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX, false, false};
    uint32_t failed = PY_NO_INDEX;
    bool ok = c->owners && c->first && count;
    /* A protected closure below a body that already fell back is not
     * admitted as a detached child (legacy_creation.c); recovering it here
     * would only withdraw the placement of its own children. */
    if (ok && own && c->exception_count && c->view.metadata.free_count && c->parent < s->count && s->codes[c->parent].result
        && s->codes[c->parent].result->reason[0]) ok = false;
    /* The peephole pass keeps the length of a jump it retargets: a prefix
     * that the final argument no longer needs records jumps it deleted in
     * front of the target (an if/elif chain of returns). The flat suites
     * recovered here would not reproduce it. */
    for (uint32_t pc = 0; ok && own && pc < count; ++pc)
    {
        const py_op *op = c->norm.ops + pc;
        if (!s->work) { m.limit = true; ok = false; break; }
        --s->work;
        uint32_t size = op->raw_arg > 0xffffffu ? 8u : op->raw_arg > 0xffffu ? 6u : op->raw_arg > 0xffu ? 4u : 2u;
        if (op->raw.size != size) ok = false;
    }
    if (ok)
    {
        m.explained = (uint8_t *)xdc_arena_alloc(&s->arena, count);
        m.marks = (uint8_t *)xdc_arena_alloc(&s->arena, count);
        ok = m.explained && m.marks;
        if (ok) memset(m.marks, 0, count);
        ok = ok && line_marks(&m);
    }
    TRACE("== %s first line %u\n", py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false), (unsigned)c->view.metadata.first_line);
    bool rebuild = true;
    for (uint32_t pc = 0; ok && pc < count;)
    {
        if (rebuild)
        {
            memset(m.explained, 0, count);
            m.resume = false; /* K87 */
            if (!build(&m)) { ok = false; break; }
#ifdef PY_PROVENANCE_TRACE
            if (getenv("PY_PROVENANCE_TRACE")) dump(&m);
#endif
            rebuild = false;
            pc = 0;
        }
        if (!tick(&m)) { ok = false; break; }
        if (!m.pending[pc] || m.explained[pc]) { ++pc; continue; }
        pv_start start;
        int result = anchor(&m, pc, &start) ? climb(&m, &start, pc) : PV_FAIL;
        if (result == PV_REPAIRED) { rebuild = true; continue; }
        if (result != PV_OK || !m.explained[pc]) { ok = false; failed = pc; break; }
        ++pc;
    }
    TRACE("== result %d failed %d own %d multi %d protected %d\n", (int)ok, (int)failed, (int)own,
        (int)((c->norm.ops[0].flags & 0x80000u) != 0), (int)(c->exception_count != 0));
    if (!ok)
    {
        for (uint32_t pc = 0; failed == PY_NO_INDEX && pc < count; ++pc)
            if (m.pending[pc]) failed = pc;
        py_reason(c->result, failed == PY_NO_INDEX ? NULL : c->norm.ops + failed,
            m.limit || s->arena.status != XXDECOMPILER_OK ? "unreachable compiler block provenance proof exceeds its work limit"
            : own ? WHY : OLDER);
        return false;
    }
    c->last = NULL;
    for (py_stmt *st = c->first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        c->last = st;
    }
    return true;
}
bool py_legacy_provenance_within(const py_code *c, uint32_t first, uint32_t end)
{
    const py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    if (!legacy(c) || !f || !f->provenance63 || end > c->norm.count) return false;
    for (uint32_t pc = first; pc < end; ++pc)
        if (f->provenance63[pc]) return true;
    return false;
}
