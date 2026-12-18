/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_placement.h"
#include "xxdecompiler_python_legacy_while.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_k96.h" /* K96 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
enum { SLOT_NONE, SLOT_ELSE, SLOT_LATCH, SLOT_EXIT, SLOT_PASS_ELSE };
typedef struct placement
{
    py_source *s;
    py_code *c;
    uint8_t *explained;
    const char *why;
} placement;
static bool tick(placement *p)
{
    if (!p->s->work) { p->why = "legacy placement proof exceeds its work limit"; return false; }
    --p->s->work;
    return true;
}
static bool refuse(placement *p, const char *why)
{
    if (!p->why) p->why = why;
    return false;
}
static bool dead(const placement *p, uint32_t pc)
{
    return pc < p->c->norm.count && (p->c->norm.ops[pc].flags & PY_LEGACY_DEAD);
}
static py_stmt *last_of(placement *p, py_stmt *st)
{
    while (st && st->next)
    {
        if (!tick(p)) return NULL;
        st = st->next;
    }
    return st;
}
static bool simple_terminal(const py_stmt *st)
{
    return st->kind == PS_RETURN || st->kind == PS_RAISE || st->kind == PS_BREAK || st->kind == PS_CONTINUE;
}
/* 1: the suite cannot fall through, 0: it can, -1: limit. */
static int terminal(placement *p, py_stmt *suite, unsigned depth)
{
    py_stmt *last = last_of(p, suite);
    if (p->why || depth > 64) return -1;
    if (!last) return 0;
    if (simple_terminal(last)) return 1;
    if (last->kind == PS_WHILE) return py_legacy_infinite_end(p->s, p->c, last) != PY_NO_INDEX;
    if (last->kind != PS_IF || !last->orelse) return 0;
    int body = terminal(p, last->body, depth + 1);
    if (body <= 0) return body;
    return terminal(p, last->orelse, depth + 1);
}
/* The single terminal instruction a simple statement owns. */
static uint32_t statement_pc(placement *p, const py_stmt *st)
{
    const py_code *c = p->c;
    uint32_t found = PY_NO_INDEX;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!tick(p)) return PY_NO_INDEX;
        if (c->owners[pc] != st->identity) continue;
        const py_op *op = c->norm.ops + pc;
        bool match = false;
        if (st->kind == PS_RETURN) match = op->id == OP(RETURN_VALUE);
        else if (st->kind == PS_RAISE || st->kind == PS_ASSERT) match = op->id == OP(RAISE_VARARGS); /* K75: assert */
        else if (st->kind == PS_BREAK || st->kind == PS_CONTINUE)
            match = (op->flags & (PY_JUMP | PY_COND)) == PY_JUMP || op->raw.id == OP(BREAK_LOOP)
                || op->raw.id == OP(CONTINUE_LOOP);
        if (!match) continue;
        if (found != PY_NO_INDEX) return PY_NO_INDEX;
        found = pc;
    }
    return found;
}
/* The last instruction of a suite when its final statements are simple
 * terminals reached through if suites; PY_NO_INDEX otherwise. */
static uint32_t suite_end(placement *p, py_stmt *suite, unsigned depth)
{
    py_stmt *last = last_of(p, suite);
    if (!last || p->why || depth > 64) return PY_NO_INDEX;
    if (simple_terminal(last)) return statement_pc(p, last);
    /* K75: a final assert ends with its owned raise; the latch or join that
     * its passing test was threaded past survives right behind it. That
     * threading is peephole history: the recovered lines must keep the pass. */
    if (last->kind == PS_ASSERT)
    {
        py_legacy_test_lines_mark(p->c);
        return statement_pc(p, last);
    }
    if (last->kind == PS_WHILE) return py_legacy_infinite_end(p->s, p->c, last);
    if (last->kind != PS_IF) return PY_NO_INDEX;
    return suite_end(p, last->orelse ? last->orelse : last->body, depth + 1);
}
/* How the body of an if that receives an else suite ends:
 * 1: its forward jump is deleted or survives exactly as the code shows,
 * 2: its final continue is the threaded else jump itself, 0: neither. */
static int else_body(placement *p, py_stmt *body, bool loop_tail, unsigned depth)
{
    py_stmt *tail = last_of(p, body);
    if (!tail || p->why) return 0;
    uint32_t at = suite_end(p, body, depth + 1);
    if (p->why || at == PY_NO_INDEX) return 0;
    if (tail->kind == PS_RETURN) return !dead(p, at + 1);
    if (dead(p, at + 1)) return 1;
    return tail->kind == PS_CONTINUE && loop_tail ? 2 : 0;
}
/* A compiler else jump that lands on the instruction directly behind it
 * belongs to an empty else suite: with the suite optimized away only the
 * zero-width jump survives. Printing `else: pass` recreates that jump. */
static bool empty_else(placement *p, py_stmt *st)
{
    if (!st || st->kind != PS_IF || st->orelse || !st->body || p->why) return false;
    uint32_t at = suite_end(p, st->body, 1);
    if (p->why || at == PY_NO_INDEX) return false;
    uint32_t edge = at + 1;
    if (edge >= p->c->norm.count || !dead(p, edge) || p->explained[edge]) return false;
    const py_op *op = p->c->norm.ops + edge;
    return (op->flags & (PY_JUMP | PY_COND)) == PY_JUMP && op->target == edge + 1;
}
static bool fix(placement *p, py_stmt **head, int slot, bool loop_tail, unsigned depth)
{
    if (depth > 64) return refuse(p, "legacy placement proof exceeds its nesting limit");
    if (!*head) return true;
    py_stmt *last = last_of(p, *head);
    if (!last) return false;
    if (slot != SLOT_NONE && last->kind == PS_RETURN)
    {
        uint32_t at = statement_pc(p, last);
        if (p->why) return false;
        if (at == PY_NO_INDEX) return refuse(p, "legacy multi-test dead edge requires a source-suite placement proof");
        if (dead(p, at + 1))
        {
            /* The surviving instruction proves an else suite: the nearest
             * preceding if that cannot fall through, and whose own boundary
             * agrees with the code, receives the tail. */
            py_stmt *owner = NULL;
            int owner_form = 0;
            for (py_stmt *st = *head; st != last; st = st->next)
            {
                if (!tick(p)) return false;
                if (st->kind != PS_IF || st->orelse) continue;
                int ends = terminal(p, st->body, depth + 1);
                if (ends < 0) return refuse(p, "legacy placement proof exceeds its nesting limit");
                if (!ends) continue;
                int form = else_body(p, st->body, loop_tail, depth);
                if (p->why) return false;
                if (form) { owner = st; owner_form = form; }
            }
            if (!owner)
            {
                if (slot != SLOT_PASS_ELSE) return refuse(p, "legacy multi-test dead edge requires a source-suite placement proof");
                if (p->explained[at + 1]) return refuse(p, "legacy multi-test dead edge requires a source-suite placement proof");
                p->explained[at + 1] = 1;
            }
            else
            {
                owner->orelse = owner->next;
                owner->next = NULL;
                last = owner;
                if (owner_form == 2)
                {
                    /* One jump cannot be both a continue and the else jump that
                     * follows it. At the loop tail the two mean the same, and
                     * the compiler threads the else jump to the loop header. */
                    py_stmt *tail = last_of(p, owner->body);
                    if (!tail) return false;
                    if (tail == owner->body) tail->kind = PS_PASS;
                    else
                    {
                        py_stmt *before = owner->body;
                        while (before->next != tail)
                        {
                            if (!tick(p)) return false;
                            before = before->next;
                        }
                        before->next = NULL;
                    }
                }
            }
        }
    }
    else if (slot != SLOT_NONE && (last->kind == PS_RAISE || last->kind == PS_BREAK || last->kind == PS_CONTINUE))
    {
        /* After these the boundary instruction always survives. */
        uint32_t at = statement_pc(p, last);
        if (p->why) return false;
        if (at == PY_NO_INDEX || !dead(p, at + 1))
            return refuse(p, "legacy multi-test dead edge requires a source-suite placement proof");
    }
    if (slot != SLOT_NONE)
    {
        if (slot == SLOT_LATCH && last->kind == PS_WHILE)
        {
            uint32_t latch = py_legacy_while_latch(p->s, p->c, last);
            if (latch != PY_NO_INDEX)
            {
                if (p->explained[latch]) return refuse(p, "legacy nested while latch has multiple suite owners");
                p->explained[latch] = 1;
            }
        }
        int ends = terminal(p, last, depth + 1);
        if (ends < 0) return refuse(p, "legacy placement proof exceeds its nesting limit");
        uint32_t at = suite_end(p, last, depth + 1);
        if (p->why) return false;
        if (((last->kind == PS_IF && last->orelse) || last->kind == PS_WHILE) && ends)
        {
            /* Both arms leave: the boundary instruction survives unreachable. */
            if (at == PY_NO_INDEX || !dead(p, at + 1))
                return refuse(p, "legacy multi-test dead edge requires a source-suite placement proof");
        }
        if (at != PY_NO_INDEX && dead(p, at + 1) && last->kind != PS_RETURN)
        {
            if (p->explained[at + 1]) return refuse(p, "legacy multi-test dead edge requires a source-suite placement proof");
            p->explained[at + 1] = 1;
        }
    }
    for (py_stmt *st = *head; st; st = st->next)
    {
        if (!tick(p)) return false;
        bool tail = loop_tail && !st->next;
        switch (st->kind)
        {
        case PS_IF:
        {
            bool injected = false;
            if (!st->orelse && empty_else(p, st))
            {
                py_code empty = *p->c;
                empty.first = empty.last = NULL;
                py_stmt *pass = py_add_stmt(p->s, &empty, PS_PASS, NULL, NULL);
                if (!pass) return false;
                st->orelse = pass;
                injected = true;
            }
            int body_slot = st->orelse ? (injected ? SLOT_PASS_ELSE : SLOT_ELSE) : SLOT_NONE;
            if (!fix(p, &st->body, body_slot, tail, depth + 1)
                || !fix(p, &st->orelse, SLOT_NONE, tail, depth + 1)) return false;
            break;
        }
        case PS_WHILE:
        case PS_FOR:
            if (!fix(p, &st->body, SLOT_LATCH, true, depth + 1)
                || !fix(p, &st->orelse, SLOT_NONE, false, depth + 1)) return false;
            break;
        case PS_TRY:
        case PS_WITH:
        case PS_FINALLY:
        case PS_MATCH:
        case PS_CASE:
            return refuse(p, "legacy multi-test dead edge requires a source-suite placement proof");
        default:
            break;
        }
    }
    return true;
}
bool py_legacy_placement(py_source *s, py_code *c)
{
    bool lines_checked = py_legacy_test_lines_used(c);
    placement p = {s, c, NULL, NULL};
    size_t count = c->norm.count;
    if (!count || !c->owners || c->exception_count)
    {
        py_reason(c->result, NULL, "legacy multi-test dead edge requires a source-suite placement proof");
        return false;
    }
    p.explained = (uint8_t *)xdc_arena_alloc(&s->arena, count + 2);
    if (!p.explained)
    {
        py_reason(c->result, NULL, "legacy placement proof exceeds its work limit");
        return false;
    }
    memset(p.explained, 0, count + 2);
    /* Only a function body ends with a compiler exit that a final return
     * suppresses; module and class bodies always keep theirs reachable. */
    bool function = (c->view.metadata.flags & 1u) != 0;
    bool ok = fix(&p, &c->first, function || py_k96_body_exit(s, c) /* K96 */ ? SLOT_EXIT : SLOT_NONE, false, 0);
    for (uint32_t pc = 0; ok && pc < count; pc++)
    {
        const py_op *op = c->norm.ops + pc;
        if (!tick(&p)) { ok = false; break; }
        if (!(op->flags & PY_LEGACY_DEAD) || p.explained[pc]) continue;
        /* The anchor of a constant-test loop belongs to that statement. */
        if (op->raw.id == OP(POP_BLOCK)) continue;
        /* The second half of the implicit exit follows its owned first half. */
        if (pc && op->id == OP(RETURN_VALUE) && p.explained[pc - 1] && (c->norm.ops[pc - 1].flags & PY_LEGACY_DEAD)) continue;
        ok = refuse(&p, op->id == OP(LOAD_CONST)
            ? "legacy multi-test implicit exit requires a source-suite placement proof"
            : "legacy multi-test dead edge requires a source-suite placement proof");
    }
    if (!ok)
    {
        const py_op *first = NULL;
        for (uint32_t pc = 0; pc < count && !first; pc++)
            if (c->norm.ops[pc].flags & PY_LEGACY_DEAD) first = c->norm.ops + pc;
        py_reason(c->result, first, p.why ? p.why : "legacy multi-test dead edge requires a source-suite placement proof");
        return false;
    }
    c->last = NULL;
    for (py_stmt *st = c->first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        c->last = st;
    }
    return lines_checked || !py_legacy_test_lines_used(c) || py_legacy_proof_lines(s, c);
}
