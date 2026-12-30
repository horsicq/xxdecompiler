// Copyright (c) 2026 hors<horsicq@gmail.com>
// SPDX-License-Identifier: MIT
/* K85 successor check. The recovered statement tree says where every jump
 * of an if statement's body may go: an `if test: body else: other` compiles
 * as the test, the body, a jump over the other arm (threaded onward), the
 * other arm. No jump owned by a statement of the body lands on the else
 * arm's first instruction. A recovery that prints that shape prints
 * different control flow, so the object is refused.
 *
 * Arm membership comes from instruction owners: statement and expression
 * identities are given bottom-up, so an arm owns the identity range from the
 * end of what precedes it (the test, or the body) to its last statement. The
 * check is skipped for an if statement where that order does not hold, and
 * for releases whose layout it has not been proven on (3.6-3.9: see
 * docs/PYTHON_K85.md). Work is charged to the source budget. */
#include "xxdecompiler_python_k85.h"
#include <stdint.h>

#define OP(name) XXBYTE_PYTHON_ID_##name
#define PY(minor) XXBYTE_PYTHON_MODE(3, minor)
#define K85_ARMS 128

typedef struct k85_arms
{
    const py_stmt *st;
    uint32_t body_lo, body_hi, else_lo, else_hi; /* else_lo > else_hi: no else arm */
} k85_arms;

static uint32_t k85_chain_hi(const py_stmt *st)
{
    uint32_t hi = 0;
    for (; st; st = st->next)
        if (st->identity > hi) hi = st->identity;
    return hi;
}
static uint32_t k85_chain_lo(const py_stmt *st)
{
    uint32_t lo = UINT32_MAX;
    for (; st; st = st->next)
        if (st->identity < lo) lo = st->identity;
    return lo;
}
/* false on a work limit */
static bool k85_collect(py_source *s, const py_stmt *st, k85_arms *out, unsigned *n, unsigned depth)
{
    if (depth > 64) return true;
    for (; st; st = st->next)
    {
        /* I15: a linear walk over the recovered statements (each was charged
         * when it was built); only an exhausted budget stops it. */
        if (!s->work) return false;
        if (st->kind == PS_IF && st->a && st->body && *n < K85_ARMS
            && !(st->orelse && !st->orelse->next && st->orelse->kind == PS_PASS))
        {
            k85_arms a = { st, st->a->identity + 1, k85_chain_hi(st->body), 1, 0 };
            bool ok = a.body_lo <= k85_chain_lo(st->body) && a.body_hi >= a.body_lo && a.body_hi < st->identity;
            if (ok && st->orelse)
            {
                a.else_lo = a.body_hi + 1;
                a.else_hi = k85_chain_hi(st->orelse);
                ok = k85_chain_lo(st->orelse) > a.body_hi && a.else_hi < st->identity;
            }
            if (ok) out[(*n)++] = a;
        }
        if (!k85_collect(s, st->body, out, n, depth + 1) || !k85_collect(s, st->orelse, out, n, depth + 1)
            || !k85_collect(s, st->finalbody, out, n, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!k85_collect(s, h->body, out, n, depth + 1)) return false;
    }
    return true;
}
static int k85_arm(const k85_arms *a, uint32_t owner)
{
    if (!owner || owner == PY_NO_INDEX) return 0;
    if (owner >= a->body_lo && owner <= a->body_hi) return 1;
    if (a->else_lo <= a->else_hi && owner >= a->else_lo && owner <= a->else_hi) return 2;
    return 0;
}
/* The statement with `identity` inside chain `st` (statements only). */
static const py_stmt *k85_stmt_in(py_source *s, const py_stmt *st, uint32_t identity, unsigned depth)
{
    if (depth > 64) return NULL;
    for (; st; st = st->next)
    {
        if (!s->work) return NULL;
        --s->work;
        if (st->identity == identity) return st;
        const py_stmt *found = k85_stmt_in(s, st->body, identity, depth + 1);
        if (!found) found = k85_stmt_in(s, st->orelse, identity, depth + 1);
        if (!found) found = k85_stmt_in(s, st->finalbody, identity, depth + 1);
        for (const py_handler *h = st->handlers; h && !found; h = h->next)
            found = k85_stmt_in(s, h->body, identity, depth + 1);
        if (found) return found;
    }
    return NULL;
}
int py_k85_successors(py_source *s, py_code *c)
{
    if (!c || !c->owners || !c->first || c->view.mode < PY(10) || c->view.mode > PY(14)) return 0;
    const py_op *ops = c->norm.ops;
    if (c->view.mode >= PY(12))
    {
        /* A forward jump to a small exit block: 3.12+ copy a `return <load>`
         * block into a forward jump (stdlib: no survivor, probe/exitjump.py; a
         * RETURN_CONST block can survive, os._spawnvef). */
        for (uint32_t j = 0; j < c->norm.count; ++j)
        {
            /* I15: the linear scan is not charged; the nested scan below is. */
            const py_op *p = ops + j;
            if (p->raw.id != OP(JUMP_FORWARD) || p->target <= j || p->target >= c->norm.count) continue;
            uint32_t t = p->target, id = ops[t].raw.id;
            /* 3.12 copies a bare return block on both exits. A jump
             * immediately behind the test in place of its true suite
             * cannot stand for a pass followed by the shared return. */
            if (c->view.mode == PY(12) && j && t == j + 3 && id == OP(RETURN_CONST)
                && ops[j + 1].raw.id == OP(RETURN_CONST) && (ops[j - 1].flags & PY_COND)
                && ops[j - 1].target == j + 1 && c->owners[j] == c->owners[j - 1])
            {
                py_reason(c->result, p, "empty branch jumps to the second of two constant returns");
                return 1;
            }
            bool exit = false;
            if (t + 1 < c->norm.count && ops[t + 1].raw.id == OP(RETURN_VALUE)
                && (id == OP(LOAD_FAST) || id == OP(LOAD_FAST_BORROW) || id == OP(LOAD_CONST) || id == OP(LOAD_SMALL_INT)
                    || id == OP(LOAD_GLOBAL) || id == OP(LOAD_DEREF) || id == OP(LOAD_NAME)))
            {
                exit = true;
                for (uint32_t q = 0; q < c->norm.count && exit; ++q)
                {
                    if (!s->work) return -1;
                    --s->work;
                    if ((ops[q].flags & PY_JUMP) && ops[q].target == t + 1) exit = false;
                }
            }
            if (exit)
            {
                py_reason(c->result, p, "3.12+ forward jump aims at a small return block (the compiler copies that block into the jump)");
                return 1;
            }
        }
    }
    k85_arms arms[K85_ARMS];
    uint32_t entries[K85_ARMS];
    unsigned n = 0, open = 0;
    if (!k85_collect(s, c->first, arms, &n, 0)) return -1;
    /* The else arm's entry: its first owned instruction. Only that one
     * instruction is judged: identities of a few expressions (assignment
     * targets) are made after their statement, so a target inside the else
     * range need not belong to the else arm (C14NWriterTarget._qname).
     * I15: all entries are found in one pass and every jump is compared with
     * them in a second; work is charged per arm and per jump that reaches an
     * entry (the plain comparisons are bounded by norm.count * K85_ARMS), so a
     * wide module pays what F1 left for it (r8 width_history on 3.14). */
    for (unsigned k = 0; k < n; ++k)
    {
        if (!s->work) return -1;
        --s->work;
        entries[k] = PY_NO_INDEX;
        if (arms[k].else_lo <= arms[k].else_hi) ++open;
    }
    for (uint32_t j = 0; j < c->norm.count && open; ++j)
        for (unsigned k = 0; k < n; ++k)
            if (entries[k] == PY_NO_INDEX && k85_arm(arms + k, c->owners[j]) == 2)
            {
                entries[k] = j;
                --open;
            }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP) || (p->flags & PY_SETUP) || p->id == OP(FOR_ITER) || p->id == OP(SEND)
            || p->target >= c->norm.count) continue;
        uint32_t own = c->owners[j];
        if (!own || own == PY_NO_INDEX) continue;
        for (unsigned k = 0; k < n; ++k)
        {
            /* An inner if ending the first arm in a continue leaves a
             * separate forward jump around the outer else for its false
             * edge. It cannot reach a later continue directly. */
            if (c->view.mode == PY(13) && (p->flags & PY_COND) && entries[k] < p->target && j < entries[k]
                && arms[k].st->next && arms[k].st->next->kind == PS_CONTINUE
                && c->owners[p->target] == arms[k].st->next->identity && ops[entries[k] - 1].raw.id == OP(JUMP_BACKWARD)
                && k85_arm(arms + k, own) == 1)
            {
                const py_stmt *inner = k85_stmt_in(s, arms[k].st->body, own, 0);
                if (!s->work) return -1;
                if (inner && inner->kind == PS_IF && !inner->next && !inner->orelse)
                {
                    py_reason(c->result, p, "inner test skips the jump over its enclosing else arm");
                    return 1;
                }
            }
            if (p->target != entries[k] || own == arms[k].st->identity) continue;
            if (!s->work) return -1;
            --s->work;
            const py_stmt *in = k85_stmt_in(s, arms[k].st->body, own, 0);
            if (!s->work) return -1;
            if (in)
            {
                py_reason(c->result, p, "a jump from inside an if statement's body aims at its else part (the compiler jumps over the else part)");
                return 1;
            }
        }
    }
    return 0;
}
