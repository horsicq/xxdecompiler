/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_precedence.h"
#include "xxdecompiler_python_values.h"
#include "xxdecompiler_python_k97.h" /* K97 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define REDIRECT_LIMIT 256u
#define POSITION_LIMIT (1024u * 1024u)

/* `LOAD_CONST None; RETURN_VALUE` at `at`: the implicit function exit that
 * CPython 3.10/3.11 copy once per predecessor. */
static bool none_exit(py_source *s, const py_code *c, uint32_t at)
{
    const py_norm *n = &c->norm;
    if (at + 1 >= n->count) return false;
    const py_op *load = n->ops + at, *ret = n->ops + at + 1;
    if (load->id != OP(LOAD_CONST) || load->raw.id != OP(LOAD_CONST) || ret->id != OP(RETURN_VALUE)
        || ret->raw.id != OP(RETURN_VALUE)
        || ((load->flags | ret->flags) & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP | PY_LEGACY_DEAD))) return false;
    xxbyte_python_object value;
    xxbyte_python_object_desc d;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], load->arg, &value) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, value, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool same_block(const py_norm *n, uint32_t a, uint32_t b)
{
    for (uint32_t k = 0; k < 2; k++)
    {
        const py_op *x = n->ops + a + k, *y = n->ops + b + k;
        if (x->id != y->id || x->arg != y->arg || x->flags != y->flags || x->raw_opcode != y->raw_opcode
            || x->raw_arg != y->raw_arg || x->raw.id != y->raw.id) return false;
    }
    return true;
}
/* The op before a copy must not fall into it. */
static bool closed_entry(const py_norm *n, uint32_t at)
{
    if (!at) return false;
    const py_op *p = n->ops + at - 1;
    return (p->flags & PY_STOP) || ((p->flags & PY_JUMP) && !(p->flags & PY_COND));
}
static bool entering(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_SETUP)) != 0;
}
/* Source line of every normalized op; -1 when absent. */
static int32_t *op_lines(py_source *s, py_code *c)
{
    size_t count = 0;
    py_norm *n = &c->norm;
    if (xxbyte_python_view_positions(&c->view, NULL, 0, &count) != XXBYTE_STATUS_OK || count > POSITION_LIMIT
        || count > s->work) return NULL;
    s->work -= count;
    xxbyte_python_position *positions = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, (count ? count : 1) * sizeof(*positions));
    int32_t *lines = (int32_t *)xdc_arena_alloc(&s->arena, n->count * sizeof(*lines));
    if (!positions || !lines || xxbyte_python_view_positions(&c->view, positions, count, &count) != XXBYTE_STATUS_OK) return NULL;
    size_t at = 0;
    for (size_t j = 0; j < n->count; j++)
    {
        uint32_t offset = n->ops[j].offset;
        while (at < count && positions[at].end <= offset) ++at;
        lines[j] = at < count && positions[at].start <= offset ? positions[at].line : -1;
    }
    return lines;
}
/* An implicit exit copy carries the line of each of its predecessors; an
 * explicit `return None` statement carries its own line. */
static bool implicit_copy(py_source *s, const py_code *c, const int32_t *lines, uint32_t at, bool *limit)
{
    const py_norm *n = &c->norm;
    int32_t line = lines[at];
    bool entered = !closed_entry(n, at);
    if (line < 0 || lines[at + 1] != line || (entered && (!at || lines[at - 1] != line))) return false;
    for (uint32_t j = 0; j < n->count; j++)
    {
        if (!s->work) { *limit = true; return false; }
        --s->work;
        const py_op *p = n->ops + j;
        if (!entering(p)) continue;
        if (p->target == at + 1) return false;
        if (p->target != at) continue;
        if (lines[j] != line) return false;
        entered = true;
    }
    return entered;
}
static bool revalidate(const xxbyte_python_code_view *view, const py_norm *n)
{
    xdc_arena scratch;
    py_cfg graph;
    xxdecompiler_unit_code_result probe;
    memset(&probe, 0, sizeof(probe));
    xdc_arena_init(&scratch, 64u * 1024u * 1024u);
    bool ok = py_graphs(view, n, &scratch, &graph, &probe);
    if (ok) ok = py_dataflow(view, n, &graph, &scratch, &probe) && !graph.exception_count && graph.normal.reducible;
    if (ok)
        for (size_t j = 0; j < graph.normal.count; j++)
            if (!graph.flow_reachable[j] && !(n->ops[graph.blocks[j].first].flags & PY_LEGACY_DEAD)) ok = false;
    xdc_graph_free(&graph.normal);
    xdc_arena_free(&scratch);
    return ok && !probe.reason[0];
}
bool py_clone_exits(py_source *s, py_code *c, const xxbyte_python_code_view *view)
{
    py_norm *n = &c->norm;
    uint32_t sources[REDIRECT_LIMIT], targets[REDIRECT_LIMIT], marked[REDIRECT_LIMIT];
    unsigned count = 0, marks = 0;
    bool limit = false;
    bool k97 = view->exception_table_size != 0; /* K97: protected code, revalidated by py_k97_clone_revalidate */
    if ((c->view.mode != XXBYTE_PYTHON_MODE(3, 10) && c->view.mode != XXBYTE_PYTHON_MODE(3, 11))
        || n->generator || (c->view.metadata.flags & (0x20u | 0x80u | 0x200u))
        || n->count < 4 || n->count > PY_MAX_OPS) return true;
    unsigned candidates = 0;
    for (uint32_t j = 0; j < n->count; j++)
    {
        if (!s->work) return false;
        --s->work;
        if (n->ops[j].flags & (PY_GEN_SKIP | PY_GEN_EXPR | PY_ASYNC_FOR)) return true;
        if (n->ops[j].flags & PY_SETUP) k97 = true; /* K97 */
        candidates += n->ops[j].id == OP(RETURN_VALUE);
    }
    if (candidates < 2) return true;
    int32_t *lines = op_lines(s, c);
    uint8_t *implicit = (uint8_t *)xdc_arena_alloc(&s->arena, n->count);
    if (!lines || !implicit) return false;
    memset(implicit, 0, n->count);
    for (uint32_t j = 0; j + 1 < n->count; j++)
    {
        if (!s->work) return false;
        --s->work;
        if (none_exit(s, c, j) && implicit_copy(s, c, lines, j, &limit)) implicit[j] = implicit[j + 1] = 1;
        if (limit) return false;
    }
    for (uint32_t j = 0; j < n->count && count < REDIRECT_LIMIT; j++)
    {
        const py_op *p = n->ops + j;
        if (!s->work) { limit = true; goto undo; }
        --s->work;
        if (((p->flags & (PY_JUMP | PY_COND)) != (PY_JUMP | PY_COND) && !(p->id == OP(FOR_ITER) && (p->flags & PY_JUMP)))
            || p->target <= j + 1 || p->target + 1 >= n->count || !implicit[p->target] || !closed_entry(n, p->target)) continue;
        /* Walk back over consecutive identical implicit copies to the
         * outermost enclosing arm exit: a test at t < j whose own target is
         * that copy, so that j lies inside the arm [t + 1, copy). */
        uint32_t copy = p->target, chosen = PY_NO_INDEX;
        for (uint32_t prior = copy; prior >= 2 && implicit[prior - 2] && closed_entry(n, prior - 2) && same_block(n, prior - 2, prior);)
        {
            prior -= 2;
            for (uint32_t t = 0; t < j; t++)
            {
                if (!s->work) { limit = true; goto undo; }
                --s->work;
                const py_op *q = n->ops + t;
                if ((q->flags & (PY_JUMP | PY_COND)) == (PY_JUMP | PY_COND) && q->target == prior && prior > j)
                    chosen = prior;
            }
        }
        if (chosen == PY_NO_INDEX) continue;
        /* K48: an entry test of a rotated while loop (the loop's backward
         * conditional latch returns to the instruction after this test run)
         * keeps its own exit copy: the loop proofs pair each entry test with
         * its cloned latch test and exit. */
        if (py_k48_rotated_entry(s, n, j, copy)) continue;
        /* A different stack prefix at the two copies (for example a jump out
         * of a loop body) is refused by the dataflow revalidation below. */
        sources[count] = j;
        targets[count++] = copy;
        n->ops[j].target = chosen;
    }
    if (!count) return true;
    /* Copies left without any entry are compiler machinery now. */
    for (unsigned i = 0; i < count; i++)
    {
        uint32_t copy = targets[i];
        bool entered = false;
        if (n->ops[copy].flags & PY_LEGACY_DEAD) continue;
        for (uint32_t j = 0; j < n->count && !entered; j++)
        {
            if (!s->work) { limit = true; break; }
            --s->work;
            if (entering(n->ops + j) && n->ops[j].target == copy) entered = true;
        }
        if (limit) break;
        if (entered) continue;
        n->ops[copy].flags |= PY_LEGACY_DEAD;
        n->ops[copy + 1].flags |= PY_LEGACY_DEAD;
        marked[marks++] = copy;
    }
    if (!limit && (k97 ? py_k97_clone_revalidate(view, n, implicit, sources, targets, count) : revalidate(view, n))) /* K97 */
    {
        if (!s->k42_clones)
        {
            s->k42_clones = (py_k42_clone *)xdc_arena_alloc(&s->arena, (s->count ? s->count : 1) * sizeof(*s->k42_clones));
            if (!s->k42_clones) { limit = true; goto undo; }
        }
        if (s->k42_clone_count >= s->count) { limit = true; goto undo; }
        s->k42_clones[s->k42_clone_count++] = (py_k42_clone){n->ops, implicit};
        return true;
    }
undo:
    for (unsigned i = 0; i < count; i++) n->ops[sources[i]].target = targets[i];
    for (unsigned i = 0; i < marks; i++)
    {
        n->ops[marked[i]].flags &= ~PY_LEGACY_DEAD;
        n->ops[marked[i] + 1].flags &= ~PY_LEGACY_DEAD;
    }
    return !limit;
}
static bool none_statement(py_source *s, const py_stmt *st)
{
    return st && py_print_none_return(s, st);
}
/* Mirrors the printer's terminal propagation (print_statements/print_if):
 * every implicit exit copy must be a dropped terminal `return None`. */
static int dropped(py_source *s, const py_code *c, const py_stmt *first, bool terminal, unsigned depth)
{
    if (depth > 64) return 0;
    for (const py_stmt *st = first; st; st = st->next)
    {
        if (!s->print_work) return -1;
        --s->print_work;
        bool none = none_statement(s, st), implicit = none && py_clone_implicit_return(s, c, st);
        /* Dropping a suite's only statement would print `pass`. */
        if (terminal && !st->next && implicit && st != first) continue;
        if (implicit) return 0;
        bool branch = terminal && (!st->next || (!st->next->next && none_statement(s, st->next)
            && py_clone_implicit_return(s, c, st->next)));
        int a = 1, b = 1, f = 1;
        if (st->kind == PS_IF)
        {
            a = dropped(s, c, st->body, branch && !(st->flags & PY_VALUES_EXPLICIT_RETURN), depth + 1);
            b = dropped(s, c, st->orelse, branch, depth + 1);
        }
        else
        {
            for (const py_handler *h = st->handlers; h; h = h->next) /* K97: handler suites hold no dropped exit */
            {
                int x = dropped(s, c, h->body, false, depth + 1);
                if (x <= 0) return x;
            }
            a = dropped(s, c, st->body, false, depth + 1);
            b = dropped(s, c, st->orelse, (st->kind == PS_FOR || st->kind == PS_WHILE) ? branch : false, depth + 1);
            f = dropped(s, c, st->finalbody, false, depth + 1);
        }
        if (a <= 0) return a;
        if (b <= 0) return b;
        if (f <= 0) return f;
    }
    return 1;
}
const uint8_t *py_clone_map(const py_source *s, const py_code *c)
{
    for (size_t i = 0; s->k42_clones && i < s->k42_clone_count; i++)
        if (s->k42_clones[i].ops == c->norm.ops) return s->k42_clones[i].implicit;
    return NULL;
}
bool py_clone_spelling(py_source *s, py_code *c)
{
    if (!py_clone_map(s, c)) return true;
    size_t saved = s->print_work;
    bool ok = py_print_implicit_returns(s, c) && dropped(s, c, c->first, true, 0) > 0;
    s->print_work = saved;
    if (ok) return true;
    py_reason(c->result, NULL, "redirected terminal exit copies need the implicit-return spelling");
    return false;
}
bool py_clone_implicit_return(py_source *s, const py_code *c, const py_stmt *st)
{
    const uint8_t *implicit = py_clone_map(s, c);
    if (!implicit) return true;
    if (!c->owners || !st || st->kind != PS_RETURN) return false;
    bool found = false;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->print_work) return false;
        --s->print_work;
        if (c->norm.ops[j].id != OP(RETURN_VALUE) || c->owners[j] != st->identity) continue;
        if (!implicit[j]) return false;
        found = true;
    }
    return found;
}
