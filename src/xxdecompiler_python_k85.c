/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k85.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_r8.h"
#include "xxdecompiler_python_f1.h"
#include <string.h>
#include <stdint.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

/* K85 review (after F1): refusals of jumps the compiler never aims where the
 * recovered statement tree says (docs/PYTHON_K85.md). Each rule refuses the
 * whole code object with its own reason; none changes the recovery.
 *   S 3.10+     successor check (xxdecompiler_python_k85_succ.c): a jump from one if arm into the other.
 *   D 3.6-3.9   a jump to an unconditional jump whose only threading witness
 *               is a printed continue.
 *   N 3.12+     an unconditional jump to END_FOR (only FOR_ITER aims there).
 *   Y 3.10+     an unconditional jump to the next instruction.
 *   R 3.13/3.14 an unconditional jump to a bare return None block.
 *   X 3.10+     a forward jump that skips one backward jump to reach an equal one
 *               (not a handler's exit, not past the end of an else arm).
 *   A 3.10/3.11 a conditional jump to a for loop header (not in comprehensions).
 *   W 3.10/3.11 a backward jump to a while loop's entry test without a continue.
 *   B 3.10/3.11 a backward jump to another jump.
 *   J 3.10/3.11 two exits of one try statement joined through different jumps
 *               (not when one exit aims at a printed continue/break/pass).
 *   G 3.11+     a finally entry marker with a line its entries do not give.
 *   F 3.11+     the only jump (3.13+: a conditional one) into a finally normal copy (from its protected body)
 *               without a line marker.
 *   C, E 3.10/3.11 a with statement's normal exit that does not reach where
 *               its printed continue or its cleanup handler goes. */

static const py_stmt *k85_find(py_source *s, const py_stmt *st, uint32_t identity, unsigned depth)
{
    if (depth > 64) return NULL;
    for (; st; st = st->next)
    {
        if (!s->work) return NULL;
        --s->work;
        if (st->identity == identity) return st;
        const py_stmt *found = k85_find(s, st->body, identity, depth + 1);
        if (!found) found = k85_find(s, st->orelse, identity, depth + 1);
        if (!found) found = k85_find(s, st->finalbody, identity, depth + 1);
        for (const py_handler *h = st->handlers; h && !found; h = h->next)
            found = k85_find(s, h->body, identity, depth + 1);
        if (found) return found;
    }
    return NULL;
}
/* 1 when `stmt` is the last statement of some statement's else part
 * (an if's or a try's orelse), 0 when not, -1 on a work limit. */
static int k85_else_tail(py_source *s, const py_stmt *st, const py_stmt *stmt, unsigned depth)
{
    if (depth > 64) return 0;
    for (; st; st = st->next)
    {
        if (!s->work) return -1;
        --s->work;
        const py_stmt *last = st->orelse;
        for (unsigned n = 0; last && last->next && n < 4096; ++n)
        {
            if (!s->work) return -1;
            --s->work;
            last = last->next;
        }
        if (last && last == stmt) return 1;
        int found = k85_else_tail(s, st->body, stmt, depth + 1);
        if (!found) found = k85_else_tail(s, st->orelse, stmt, depth + 1);
        if (!found) found = k85_else_tail(s, st->finalbody, stmt, depth + 1);
        for (const py_handler *h = st->handlers; h && !found; h = h->next)
            found = k85_else_tail(s, h->body, stmt, depth + 1);
        if (found) return found;
    }
    return 0;
}
static bool k85_unconditional(const py_op *p)
{
    return p->raw.id == OP(JUMP_FORWARD) || p->raw.id == OP(JUMP_ABSOLUTE);
}
/* Rule D (3.6-3.9). */
static bool k85_legacy(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP) || (p->flags & PY_SETUP) || p->raw.id == OP(FOR_ITER) || p->target >= c->norm.count
            || p->target == j) continue;
        if (!s->work) goto limit;
        --s->work;
        const py_op *t = ops + p->target;
        if (!k85_unconditional(t) || t->target >= c->norm.count) continue;
        bool witness = false, other = false;
        for (uint32_t q = 0; q < c->norm.count && !other; ++q)
        {
            const py_op *w = ops + q;
            if (q == j || q == p->target || !k85_unconditional(w)) continue;
            if (!s->work) goto limit;
            --s->work;
            if (w->target != p->target && !(w->target == t->target && py_r8_late_witness(c, j, p->target, q, (uint64_t)ops[t->target].offset))) continue;
            uint32_t own = c->owners[q];
            const py_stmt *st = own && own != PY_NO_INDEX ? k85_find(s, c->first, own, 0) : NULL;
            if (!s->work) goto limit;
            witness = true;
            other = !st || st->kind != PS_CONTINUE;
        }
        if (witness && !other)
        {
            py_reason(c->result, p, "legacy jump to an unconditional jump is witnessed only by a printed continue (a continue never names the jump it was threaded through)");
            return false;
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
/* No fall-through into the next instruction. */
static bool k85_stops(const py_op *p)
{
    return (p->flags & PY_STOP) || ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && p->id != OP(SEND));
}
/* Where control lands after `pc`: unconditional jumps are followed, at most
 * eight steps. Line-marker NOPs are not passed: a loop header's marker and the
 * try marker after it are different statements (forever_handler_for, 3.11). */
static uint32_t k85_resolve(const py_code *c, uint32_t pc)
{
    for (unsigned step = 0; step < 8 && pc < c->norm.count; ++step)
    {
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && p->id != OP(SEND) && p->target < c->norm.count) pc = p->target;
        else break;
    }
    return pc;
}
/* The target of an unconditional jump at `pc`, PY_NO_INDEX otherwise. */
static uint32_t k85_exit(const py_code *c, uint32_t pc)
{
    if (pc >= c->norm.count) return PY_NO_INDEX;
    const py_op *p = c->norm.ops + pc;
    return (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && p->id != OP(SEND) && p->target < c->norm.count ? p->target : PY_NO_INDEX;
}
/* The constant in slot `slot` of the code object is None. */
static bool k85_none(py_source *s, const py_code *c, uint32_t slot)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
/* 3.10-3.14: `pc` starts a bare `return None` block (RETURN_CONST None, or
 * LOAD_CONST None + RETURN_VALUE with no jump into the second instruction);
 * 1 yes, 0 no, -1 on a work limit. */
static int k85_return_none(py_source *s, const py_code *c, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode == PY(12) || c->view.mode == PY(13)) return ops[pc].raw.id == OP(RETURN_CONST) && k85_none(s, c, ops[pc].raw_arg);
    if (pc + 1 >= c->norm.count || ops[pc].raw.id != OP(LOAD_CONST) || ops[pc + 1].raw.id != OP(RETURN_VALUE)
        || !k85_none(s, c, ops[pc].raw_arg)) return 0;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if ((ops[j].flags & PY_JUMP) && ops[j].target == pc + 1) return 0;
    }
    return 1;
}
bool py_k85_review(py_source *s, py_code *c)
{
    if (!c || !c->owners) return true;
    {
        int bad = py_k85_successors(s, c);
        if (bad < 0) { py_reason(c->result, NULL, "source node/allocation/work limit"); return false; }
        if (bad) return false;
    }
    if (c->view.mode >= PY(6) && c->view.mode <= PY(9)) return k85_legacy(s, c);
    if (c->view.mode < PY(10) || c->view.mode > PY(14) || c->norm.count < 2) return true;
    const py_op *ops = c->norm.ops;
    /* A comprehension or generator expression body keeps its latch on the
     * line of the filter, so the compiler threads the filter's jump to the
     * loop header there: rule A does not apply to it. */
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    bool inline_loop = !name || !strcmp(name, "<genexpr>") || py_comprehension_name(name);
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        const py_op *p = ops + j;
        if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || p->id == OP(SEND) || (p->flags & PY_GEN_SKIP)
            || p->target >= c->norm.count) continue;
        /* I15: the linear jump scans are not charged (bounded by norm.count);
         * the statement searches and rescans inside them are. */
        if (!s->work) goto limit;
        if (c->view.mode >= PY(12) && ops[p->target].raw.id == OP(END_FOR))
        {
            /* Rule N. */
            py_reason(c->result, p, "3.12+ jump aims at a for loop's END_FOR (only the loop's FOR_ITER goes there)");
            return false;
        }
        if (p->target == j + 1)
        {
            /* Rule Y. */
            py_reason(c->result, p, "unconditional jump to the next instruction (the compiler removes it)");
            return false;
        }
        {
            /* Rule R. 3.13/3.14 copy every small exit block into an
             * unconditional jump. 3.10-3.12 copy only a line-less one; it
             * shows as a return None block carrying the line of another jump
             * into it (the copy made for that jump) and not this jump's. */
            /* 3.10-3.12 (copies only line-less blocks) are not judged: the
             * strict comparator does not compare a distant line identity, so
             * a printed `return None` reproduces such a block (sweep fs-kS). */
            int none = c->view.mode >= PY(13) ? k85_return_none(s, c, p->target) : 0;
            if (none < 0) goto limit;
            if (none)
            {
                /* A chained comparison's success path jumps over its POP_TOP
                 * cleanup and that cleanup's copy of the implicit return to
                 * an empty true suite's own return block (source `if a < b: pass`). */
                bool chain_pass = j && (ops[j - 1].flags & PY_COND) && ops[j - 1].target != p->target
                    && p->target == j + 4 && ops[j + 1].id == OP(POP_TOP)
                    && ops[j + 2].id == OP(LOAD_CONST) && k85_none(s, c, ops[j + 2].arg)
                    && ops[j + 3].id == OP(RETURN_VALUE);
                if (chain_pass) continue;
                uint32_t own = c->owners ? c->owners[j] : 0;
                const py_stmt *owner = own && own != PY_NO_INDEX ? k85_find(s, c->first, own, 0) : NULL;
                if (!s->work) goto limit;
                /* A module-level break exits through the implicit module
                 * return None; 3.13 copies that return block to the jump. */
                if (owner && owner->kind == PS_BREAK) continue;
                py_reason(c->result, p, "unconditional jump aims at a bare return None block the compiler copies into it");
                return false;
            }
        }
        const py_op *t = ops + p->target;
        if (p->target > j + 1 && (t->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && t->target < p->target
            && (t[-1].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && t[-1].target == t->target && p->target - 1 > j)
        {
            /* A handler's exit skips the try's else part to the statement after
             * the try (try/except/else: continue; continue): not judged. */
            bool tail = false;
            for (const py_try_region *r = c->tries; r && !tail; r = r->next)
                for (const exception_handler *h = r->handlers; h && !tail; h = h->following)
                {
                    if (!s->work) goto limit;
                    --s->work;
                    tail = h->tail == j;
                }
            if (tail) continue;
            /* The skipped jump ends an else arm (if a: if b: x() else: y();
             * continue / continue): the inner arm's exit aims at the statement
             * after the inner if, past the else arm. Not judged. */
            uint32_t sown = c->owners[p->target - 1];
            const py_stmt *skipped = sown && sown != PY_NO_INDEX ? k85_find(s, c->first, sown, 0) : NULL;
            if (!s->work) goto limit;
            int tail_of_else = skipped ? k85_else_tail(s, c->first, skipped, 0) : 0;
            if (tail_of_else < 0) goto limit;
            if (tail_of_else) continue;
            bool skipped_handler = false;
            for (const py_try_region *r = c->tries; r && !skipped_handler; r = r->next)
                for (const exception_handler *h = r->handlers; h && !skipped_handler; h = h->following)
                    if (h->tail == p->target - 1) skipped_handler = true;
            if (skipped_handler) continue;
            /* Rule X. */
            py_reason(c->result, p, "forward jump skips one backward jump to reach an equal one behind it");
            return false;
        }
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        const py_op *p = ops + j;
        if (!(p->flags & PY_JUMP) || (p->flags & PY_SETUP) || p->id == OP(FOR_ITER) || p->id == OP(SEND)
            || (p->flags & PY_GEN_SKIP) || p->target >= c->norm.count || p->target == j) continue;
        if (!s->work) goto limit;
        const py_op *t = ops + p->target;
        if (c->view.mode <= PY(11) && (p->flags & PY_COND) && !inline_loop && (t->id == OP(FOR_ITER) || t->raw.id == OP(SETUP_FINALLY)))
        {
            /* Rule A. */
            uint32_t own = c->owners[p->target];
            const py_stmt *loop = own && own != PY_NO_INDEX ? k85_find(s, c->first, own, 0) : NULL;
            if (!s->work) goto limit;
            if (loop && loop->kind == PS_FOR && (t->id == OP(FOR_ITER) || (loop->flags & 1u)))
            {
                py_reason(c->result, p, "3.10/3.11 conditional jump aims at a for loop header (the compiler aims it at the latch or a continue)");
                return false;
            }
        }
        if (c->view.mode <= PY(11) && !(p->flags & PY_COND) && p->target < j && !(c->edges && c->edges[j].kind == PY_EDGE_CONTINUE))
        {
            /* Rule W: the entry test is the first conditional jump from the
             * target on, owned by a while statement; the loop repeats its
             * test at the end (a conditional backward jump into the body). */
            uint32_t k = p->target;
            while (k < j && k < p->target + 16u && !(ops[k].flags & PY_COND)) ++k;
            uint32_t test = k < j && (ops[k].flags & PY_COND) ? c->owners[k] : 0;
            const py_stmt *loop = test && test != PY_NO_INDEX ? k85_find(s, c->first, test, 0) : NULL;
            bool bottom = false;
            for (uint32_t x = j + 1; loop && loop->kind == PS_WHILE && x < c->norm.count && !bottom; ++x)
            {
                if (!s->work) goto limit;
                --s->work;
                if (!(ops[x].flags & PY_COND) || ops[x].target <= k || ops[x].target > j || !c->owners[x] || c->owners[x] == PY_NO_INDEX) continue;
                const py_stmt *again = k85_find(s, c->first, c->owners[x], 0);
                bottom = again && again->kind == PS_WHILE;
            }
            uint32_t own = c->owners[j];
            const py_stmt *st = bottom && own && own != PY_NO_INDEX ? k85_find(s, c->first, own, 0) : NULL;
            if (!s->work) goto limit;
            if (bottom && (!st || st->kind != PS_CONTINUE))
            {
                py_reason(c->result, p, "3.10/3.11 backward jump to a while statement's entry test without a printed continue (the loop's own latch repeats the test at its end)");
                return false;
            }
        }
        if (c->view.mode <= PY(11) && !(p->flags & PY_COND) && p->target < j
            && (t->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP && t->id != OP(SEND))
        {
            /* Rule B. */
            py_reason(c->result, p, "3.10/3.11 backward jump aims at another jump (the compiler aims every backward jump at a loop header)");
            return false;
        }
    }
    for (const py_try_region *r = c->view.mode <= PY(11) ? c->tries : NULL; r; r = r->next)
    {
        /* Rule J. */
        if (!s->work) goto limit;
        --s->work;
        uint32_t first = k85_exit(c, r->protected_end);
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!s->work) goto limit;
            --s->work;
            uint32_t other = k85_exit(c, h->tail);
            if (other == PY_NO_INDEX) continue;
            if (first == PY_NO_INDEX) { first = other; continue; }
            if (other == first || k85_resolve(c, other) != k85_resolve(c, first)) continue;
            {
                /* An exit target that is a printed continue/break/pass is a
                 * real statement after the try; the other exit's own continue
                 * skips it (except: continue / continue; ... / pass). */
                bool real = false;
                for (unsigned k = 0; k < 2 && !real; ++k)
                {
                    uint32_t hop = k ? other : first;
                    uint32_t own = c->owners[hop];
                    const py_stmt *st = own && own != PY_NO_INDEX ? k85_find(s, c->first, own, 0) : NULL;
                    if (!s->work) goto limit;
                    real = st && (st->kind == PS_CONTINUE || st->kind == PS_BREAK || st->kind == PS_PASS);
                }
                if (real) continue;
            }
            py_reason(c->result, ops + h->tail, "two exits of one try statement reach the same code through different jumps (the compiler aims both at the statement after it)");
            return false;
        }
    }
    if (c->view.mode >= PY(11))
        for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        {
            /* Rule F. */
            if (!s->work) goto limit;
            --s->work;
            uint32_t b = r->body_end;
            if (r->with || b < 2 || b >= c->norm.count) continue;
            if (ops[b - 1].id == OP(NOP) && !(ops[b - 1].flags & PY_GEN_SKIP) && b >= 3)
            {
                /* Rule G. */
                uint32_t own = c->owners[b - 1];
                const py_stmt *st = own && own != PY_NO_INDEX ? k85_find(s, c->first, own, 0) : NULL;
                if (!s->work) goto limit;
                if (!st || st->kind != PS_FINALLY) continue;
                bool entered = !k85_stops(ops + b - 2), given = false;
                if (entered)
                {
                    int same = py_f1_same_line(s, c, b - 1, b - 2), line = py_f1_same_line(s, c, b - 2, b - 2);
                    if (same < 0 || line < 0) goto limit;
                    given = same == 1 || line == 0;
                }
                for (uint32_t j = 0; j < c->norm.count && !given; ++j)
                {
                    if (!s->work) goto limit;
                    --s->work;
                    if (!(ops[j].flags & PY_JUMP) || (ops[j].flags & PY_SETUP) || ops[j].target != b - 1) continue;
                    int same = py_f1_same_line(s, c, b - 1, j), line = py_f1_same_line(s, c, j, j);
                    if (same < 0 || line < 0) goto limit;
                    entered = true;
                    given = same == 1 || line == 0;
                }
                int marked = py_f1_same_line(s, c, b - 1, b - 1);
                if (marked < 0) goto limit;
                if (entered && !given && marked == 1)
                {
                    py_reason(c->result, ops + b - 1, "a finally statement's entry marker carries a line its jumps do not give it (a statement without code is missing)");
                    return false;
                }
                continue;
            }
            if (ops[b].id == OP(NOP) || !k85_stops(ops + b - 1)) continue;
            uint32_t from = PY_NO_INDEX, entries = 0;
            for (uint32_t j = 0; j < c->norm.count && entries < 2; ++j)
            {
                if (!s->work) goto limit;
                --s->work;
                if ((ops[j].flags & PY_JUMP) && !(ops[j].flags & PY_SETUP) && ops[j].target == b) from = j, ++entries;
            }
            if (entries != 1 || from < r->body_first || from >= b) continue;
            /* 3.13+: only a conditional entry gets the marker; a lone break does not (run_forever). */
            if (c->view.mode > PY(12) && !(ops[from].flags & PY_COND)) continue;
            int own = py_f1_same_line(s, c, b, b), jump = py_f1_same_line(s, c, from, from), same = py_f1_same_line(s, c, b, from);
            if (own < 0 || jump < 0 || same < 0) goto limit;
            if (own == 1 && jump == 1 && same == 0)
            {
                py_reason(c->result, ops + from, "the only jump into a finally statement's normal copy leaves no line marker (the compiler gives that entry the jump's line)");
                return false;
            }
        }
    if (c->view.mode <= PY(11))
        for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        {
            if (!s->work) goto limit;
            --s->work;
            if (!r->with || r->normal_tail >= c->norm.count || !r->handler_end || r->handler_end >= c->norm.count
                || r->body_end <= r->body_first || r->body_end > c->norm.count) continue;
            const py_op *exit = ops + r->normal_tail;
            if ((exit->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || exit->target >= c->norm.count) continue;
            if (c->edges && c->edges[r->normal_tail].kind == PY_EDGE_BREAK) continue;
            uint32_t tgt = exit->target, own = c->owners[tgt];
            const py_stmt *loop = own && own != PY_NO_INDEX ? k85_find(s, c->first, own, 0) : NULL;
            uint32_t mown = c->owners[r->body_end - 1];
            const py_stmt *marker = ops[r->body_end - 1].id == OP(NOP) && mown && mown != PY_NO_INDEX
                ? k85_find(s, c->first, mown, 0) : NULL;
            if (!s->work) goto limit;
            bool header = loop && (loop->kind == PS_FOR || loop->kind == PS_WHILE) && tgt < r->first;
            if (marker && marker->kind == PS_CONTINUE)
            {
                /* Rule C. */
                if (header) continue;
                py_reason(c->result, exit, "with body ends in a printed continue but its normal exit does not jump to the loop header");
                return false;
            }
            /* Rule E. */
            if (tgt == r->handler_end || !(header || (ops[tgt].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP)) continue;
            py_reason(c->result, exit, "3.10/3.11 with statement's normal exit skips the code its cleanup handler falls into");
            return false;
        }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
