/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_k83.h"
#include "xxdecompiler_python_history55.h"
#include "xxdecompiler_python_history62.h"
#include "xxdecompiler_python_legacy_placement.h"
#include "xxdecompiler_python_r6.h"
#include "xxdecompiler_python_legacy_while.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_k75.h"
#include <string.h>
#include "xxdecompiler_python_k82.h"
#include "xxdecompiler_python_k87.h" /* K87 */
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py_legacy_constant_match(py_source *s, xxbyte_python_object a, xxbyte_python_object b)
{
    xxbyte_python_object_desc x, y;
    if (a == b) return true;
    if (!s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK || x.kind != y.kind) return false;
    switch (x.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
        return true;
    case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG:
        return (x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && x.int64_value == y.int64_value;
    case XXBYTE_PYTHON_OBJECT_FLOAT: case XXBYTE_PYTHON_OBJECT_COMPLEX:
        return (x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT)
            && x.real_bits == y.real_bits && x.imag_bits == y.imag_bits;
    case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        const uint8_t *left, *right;
        if (x.count != y.count || x.count > s->work
            || ((x.flags ^ y.flags) & XXBYTE_PYTHON_OBJECT_LATIN1)) return false;
        s->work -= x.count;
        return xxbyte_python_string_bytes(s->file, a, 0, x.count, &left) == XXBYTE_STATUS_OK
            && xxbyte_python_string_bytes(s->file, b, 0, y.count, &right) == XXBYTE_STATUS_OK
            && (!x.count || !memcmp(left, right, x.count));
    }
    default: return false;
    }
}
static uint32_t literal_peak(py_source *s, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work) return 0;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return 0;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return 1;
    if (d.count >= PY_MAX_STACK) return 0;
    uint32_t peak = 1;
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK) return 0;
        uint32_t nested = literal_peak(s, child, depth + 1);
        if (!nested || i + nested >= PY_MAX_STACK) return 0;
        if (i + nested > peak) peak = i + nested;
    }
    return peak;
}
static uint32_t literal_width(py_source *, xxbyte_python_object, unsigned);
bool py_legacy_literal_history(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 6)) return true;
    /* A comprehension's protocol adapter can rewrite its instruction vector.
     * Its accumulator and synthetic scope need their own history proof. */
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (name && py_comprehension_name(name)) return true;
    uint32_t *peaks = (uint32_t *)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(uint32_t));
    if (!peaks) goto limit;
    bool folded = false, tuple_literals = false;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        xxbyte_python_object object;
        peaks[i] = 0;
        if (!s->work) goto limit;
        --s->work;
        if (c->norm.ops[i].id == OP(LOAD_CONST))
        {
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[i].arg, &object) != XXBYTE_STATUS_OK
                || !(peaks[i] = literal_peak(s, object, 0))) goto limit;
            /* Keyword-name tuples are inserted directly by code generation,
             * rather than assembled from source operands before folding. */
            if (i + 1 < c->norm.count && (c->norm.ops[i + 1].raw.id == OP(CALL_FUNCTION_KW)
                    || c->norm.ops[i + 1].raw.id == OP(BUILD_CONST_KEY_MAP)
                    || c->norm.ops[i + 1].id == OP(IMPORT_NAME))) peaks[i] = 1;
            xxbyte_python_object_desc literal;
            if (xxbyte_python_object_info(s->file, object, &literal) != XXBYTE_STATUS_OK) goto limit;
            bool protocol = i + 1 < c->norm.count && (c->norm.ops[i + 1].raw.id == OP(CALL_FUNCTION_KW)
                || c->norm.ops[i + 1].raw.id == OP(BUILD_CONST_KEY_MAP) || c->norm.ops[i + 1].id == OP(IMPORT_NAME));
            tuple_literals |= !protocol && literal.kind == XXBYTE_PYTHON_OBJECT_TUPLE && literal.count != 0;
            folded |= peaks[i] > 1;
        }
    }
    /* The 3.6 peephole pass is skipped when one line's code reaches 255
     * bytes. Without a line-layout proof, the replayed (unfolded) unit stays
     * well below that; larger units keep the stack-history fallback. */
    uint32_t width = 0;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        uint32_t unit = 1;
        if (c->norm.ops[i].id == OP(LOAD_CONST))
        {
            xxbyte_python_object object;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[i].arg, &object) != XXBYTE_STATUS_OK) goto limit;
            unit = literal_width(s, object, 0);
        }
        width += unit;
        if (width > 120) break;
    }
    if (folded && width > 120 && (c->norm.count > 4096 || c->view.metadata.const_count > 255)) return true;
    if (tuple_literals && !py_history55_slots(s, c, peaks)) return false;
    if (!py_history62_frozen_prepare(s, c, peaks)) return false;
    c->norm.legacy_literal_peaks = peaks;
    return true;
limit:
    py_reason(c->result, NULL, "legacy tuple literal stack-history allocation/work limit");
    return false;
}
static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && !(c->view.metadata.flags & (0x20u | 0x80u | 0x200u));
}
bool py_legacy_tuple_order(py_source *s, py_code *c, xxbyte_python_object object, const uint8_t *seen, uint32_t *position)
{
    *position = c->view.metadata.const_count;
    for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
    {
        xxbyte_python_object value;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &value) != XXBYTE_STATUS_OK) return false;
        if (value != object) continue;
        *position = slot;
        for (uint32_t prior = 0; prior < slot; prior++)
        {
            if (!s->work) return false;
            --s->work;
            if (!seen[prior]) c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
        }
        break;
    }
    return true;
}
static uint32_t literal_width(py_source *s, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work) return 121;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return 121;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET) return 1;
    if (d.count > 120) return 121;
    uint32_t width = 1;
    for (uint32_t j = 0; j < d.count; j++)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, j, &child) != XXBYTE_STATUS_OK) return 121;
        width += literal_width(s, child, depth + 1);
        if (width > 120) return 121;
    }
    return width;
}
bool py_legacy_history_preflight(py_source *s, py_code *c)
{
    if (!legacy(c)) return true;
    bool recovered = (c->norm.ops[0].flags & PY_LEGACY_RECOVERED) != 0;
    if (!recovered) return true;
    const char *why = NULL;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && c->view.metadata.const_count > 255)
        why = "3.6 folded constants cross an unproven EXTENDED_ARG/line-layout optimizer boundary";
    for (size_t j = 0; !why && j < c->norm.count; j++)
    {
        const py_op *p = c->norm.ops + j;
        if (!s->work) return false;
        --s->work;
        if (p->raw.id == OP(BUILD_TUPLE_UNPACK_WITH_CALL))
            why = "legacy compiler history crosses an unproven unpack-with-call spelling";
        /* K84: 3.6 spells every empty tuple, an implicit positional pack
         * included, as BUILD_TUPLE 0 (no AST constant folding, and the
         * peephole pass folds only non-empty constant tuples). */
        if (p->id == OP(BUILD_TUPLE) && !p->arg && c->view.mode != XXBYTE_PYTHON_MODE(3, 6))
            why = "legacy empty positional tuple needs expanded-call compiler-history recovery";
    }
    if (!why) return true;
    py_reason(c->result, NULL, why);
    return false;
}
static bool none_tail(py_source *s, const py_code *c, uint32_t at)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return at + 2 == c->norm.count && c->norm.ops[at].id == OP(LOAD_CONST)
        && c->norm.ops[at + 1].id == OP(RETURN_VALUE)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[at].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
bool py_legacy_dead_blocks(py_source *s, py_code *c, const py_cfg *g)
{
    py_k83_dead_async_latches(s, c, g); /* K83 */
    if (!legacy(c) || g->exception_count) return true;
    unsigned tests = 0;
    /* These spelling protocols are being recovered by the release/scope
     * adapters. Do not expose a newly admitted body before they are proven. */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return false;
        --s->work;
        tests += (c->norm.ops[j].flags & PY_POP) != 0;
        if (c->norm.ops[j].raw.id == OP(BUILD_TUPLE_UNPACK_WITH_CALL)) return true;
    }
    for (size_t block = 0; block < g->normal.count; ++block)
    {
        if (!s->work) return false;
        --s->work;
        if (g->flow_reachable[block]) continue;
        uint32_t first = g->blocks[block].first, end = g->blocks[block].end;
        /* K40: the POP_BLOCK of a constant-test loop is compiler machinery,
         * alone or followed only by the implicit exit that no break reaches. */
        if (py_legacy_infinite_anchor(c, first)
            && (end == first + 1 || (end == c->norm.count && none_tail(s, c, first + 1))
                || (end == first + 2 && py_k82_threaded_end(&c->norm, c->norm.ops[first - 1].target - 1, first)))) /* K82 */
        {
            for (uint32_t j = first; j < end; j++) c->norm.ops[j].flags |= PY_LEGACY_DEAD;
            c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
            if (tests > 1) c->norm.ops[0].flags |= PY_LEGACY_MULTI;
            continue;
        }
        /* The compiler emits its implicit exit even after terminal arms.
         * No scope, pool allocation, or user operation is discarded here. */
        if (first && end == c->norm.count && none_tail(s, c, first))
        {
            /* K40: several tests need the source-suite placement proof. */
            if (tests > 1) c->norm.ops[0].flags |= PY_LEGACY_MULTI;
            c->norm.ops[first].flags |= PY_LEGACY_DEAD;
            c->norm.ops[first + 1].flags |= PY_LEGACY_DEAD;
            c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
            continue;
        }
        /* An unreachable latch/join immediately after a terminal statement
         * belongs to that statement's enclosing source suite. Keep the jump
         * in the graph for branch and loop boundary recovery. */
        if (end == first + 1 && first && (c->norm.ops[first].flags & (PY_JUMP | PY_COND)) == PY_JUMP)
        {
            if (tests > 1) c->norm.ops[0].flags |= PY_LEGACY_MULTI;
            uint32_t target = g->block_at[c->norm.ops[first].target];
            if (c->norm.ops[first].target <= first && !g->normal.loops[(size_t)target * g->normal.count + target]
                && !py_k75_dead_latch(s, c, g, first))
            {
                py_reason(c->result, c->norm.ops + first, "legacy dead backward edge has no live loop-header provenance");
                return false;
            }
            const py_op *before = c->norm.ops + first - 1;
            if (before->id == OP(RETURN_VALUE) || before->id == OP(RAISE_VARARGS)
                || (before->flags & (PY_JUMP | PY_COND)) == PY_JUMP)
            {
                c->norm.ops[first].flags |= PY_LEGACY_DEAD;
                c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
            }
        }
    }
    return true;
}
static bool straight_exit(py_source *s, const py_stmt *st, bool returning)
{
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (!st->next) return st->kind == PS_RETURN || (!returning && st->kind == PS_RAISE);
        if (st->kind != PS_EXPR && st->kind != PS_ASSIGN && st->kind != PS_DELETE && st->kind != PS_PASS) return false;
    }
    return false;
}
static bool terminal_suites(py_source *s, py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_IF && !st->orelse && st->next
            && straight_exit(s, st->body, true) && straight_exit(s, st->next, false))
        {
            st->orelse = st->next;
            st->next = NULL;
        }
        if (!terminal_suites(s, st->body, depth + 1) || !terminal_suites(s, st->orelse, depth + 1)) return false;
    }
    return true;
}
void py_legacy_publication(py_source *s, bool detached)
{
    /* K40: the assignment-spelling, assertion and detached-position gates
     * that once withheld every recovered history here were waiting for the
     * release adapters. Those are integrated: a chained or augmented
     * assignment has its own pre-3.8 spelling, an assertion has one owner,
     * and a detached body is compared as its own code object. The remaining
     * preflight names the histories that still have no proof. */
    (void)detached;
    for (size_t i = 0; i < s->count; i++)
    {
        py_code *c = s->codes + i;
        if (c->state != 2 || !legacy(c) || !(c->norm.ops[0].flags & PY_LEGACY_RECOVERED)) continue;
        if (!py_legacy_history_preflight(s, c)) c->state = 1;
    }
}
bool py_legacy_terminal_history(py_source *s, py_code *c)
{
    if (legacy(c) && c->norm.count && (c->norm.ops[0].flags & PY_LEGACY_MULTI))
        return py_legacy_placement(s, c) && py_r6_multi_dead_jumps(s, c); /* R6 */
    if (!legacy(c) || c->exception_count || c->norm.count < 2
        || !(c->norm.ops[c->norm.count - 1].flags & PY_LEGACY_DEAD)) return true;
    /* A final source if/else leaves a compiler implicit exit after its two
     * terminal arms. Flattening the else changes the exact instruction tail. */
    if (!terminal_suites(s, c->first, 0)) return false;
    c->last = NULL;
    py_stmt *alternative = NULL;
    for (py_stmt *st = c->first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        c->last = st;
        if (st->kind == PS_IF && !st->orelse && st->next)
        {
            const py_stmt *tail = st->body;
            while (tail && tail->next)
            {
                if (!s->work) return false;
                --s->work;
                tail = tail->next;
            }
            if (tail && tail->kind == PS_RETURN) alternative = st;
        }
    }
    /* A body whose last statement is a return gets no compiler exit after
     * it. The unreachable exit therefore proves that the final return is the
     * else suite of a preceding returning alternative. Every such placement
     * compiles to the same instructions (no jump follows a return arm). */
    if (c->last && c->last->kind == PS_RETURN)
    {
        if (!alternative)
        {
            py_reason(c->result, NULL, "legacy implicit exit after a final return has no returning alternative");
            return false;
        }
        alternative->orelse = alternative->next;
        alternative->next = NULL;
        c->last = alternative;
    }
    return true;
}
bool py_legacy_iterator_prefix(const xxbyte_python_code_view *v, const py_norm *n, const py_value *values, size_t count)
{
    if (v->mode < XXBYTE_PYTHON_MODE(3, 6) || v->mode > XXBYTE_PYTHON_MODE(3, 7)) return false;
    for (size_t i = 0; i < count; ++i)
        if (values[i].type != PY_ITERATOR || values[i].effect >= n->count
            || (n->ops[values[i].effect].id != OP(GET_ITER)
                /* K83: the iterator of a proven 3.6/3.7 async-for (hidden protocol behind it) */
                && !(n->ops[values[i].effect].id == OP(GET_AITER) && values[i].effect + 1 < n->count
                    && (n->ops[values[i].effect + 1].flags & PY_GEN_SKIP)))) return false;
    return true;
}
bool py_legacy_loop_boundary(py_source *s, const py_code *c, uint32_t header, uint32_t normal, uint32_t end, uint32_t *exit)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 7)
        || normal >= c->norm.count || c->norm.ops[normal].raw.id != OP(POP_BLOCK)) return false;
    /* The normal adapter has already validated lexical SETUP_LOOP/POP_BLOCK
     * nesting and all edges. The closest enclosing setup supplies the else
     * boundary even when there is no break from which to infer it. */
    unsigned nesting = 0;
    for (uint32_t j = normal; j;)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + --j;
        if (p->raw.id == OP(POP_BLOCK)) ++nesting;
        if (p->raw.id == OP(SETUP_LOOP) || p->raw.id == OP(SETUP_EXCEPT)
            || p->raw.id == OP(SETUP_FINALLY) || p->raw.id == OP(SETUP_WITH)
            || p->raw.id == OP(SETUP_ASYNC_WITH))
        {
            if (py_k87_closed_setup(s, c, j, normal)) {} /* K87: a try suite that always leaves has no POP_BLOCK */
            else if (nesting) --nesting;
            else
            {
                if (p->raw.id != OP(SETUP_LOOP) || j >= header || p->target <= normal
                    || p->target >= c->norm.count || p->target > end) return false;
                *exit = p->target;
                return true;
            }
        }
    }
    return false;
}
