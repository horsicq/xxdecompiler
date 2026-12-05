/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_else64.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}

uint32_t py_legacy_else64(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    /* Reject ordinary continuations before any whole-input scan. The parsed
     * region and shared original-input admission are prerequisites, not a
     * substitute for the original jump spelling and restored handler state. */
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !r->handlers || first != r->after
        || first >= end || end > c->norm.count || !r->dispatch || r->dispatch >= first
        || r->cleanup >= c->norm.count || r->cleanup + 1 != first
        || (c->view.mode < PY(9) ? ops[r->cleanup].raw.id != OP(END_FINALLY) : ops[r->cleanup].raw.id != OP(RERAISE))
        || (c->view.mode == PY(9) && ops[r->cleanup].raw_arg)
        || ops[r->dispatch - 1].raw.id != OP(JUMP_FORWARD)
        || (ops[r->dispatch - 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || ops[r->dispatch - 1].target != first) return 0;
    uint32_t join = 0;
    unsigned clauses = 0;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!tick(s) || ++clauses > 63 || h->bare || h->name || h->end > r->cleanup
            || h->first >= h->end) return 0;
        /* A value return restores the saved handler state either implicitly
         * before 3.8, or with the exact ROT_FOUR/POP_EXCEPT schedule in 3.8/3.9.
         * It cannot supply the continuation; another clause must skip else. */
        if (ops[h->end - 1].raw.id == OP(RETURN_VALUE))
        {
            if (c->view.mode < PY(8))
            {
                if (ops[h->end - 1].restore_target != r->dispatch) return 0;
            }
            else
            {
                if (h->end < h->first + 3) return 0;
                bool value = h->pop == h->end - 2 && ops[h->end - 3].raw.id == OP(ROT_FOUR)
                    && ops[h->end - 2].raw.id == OP(POP_EXCEPT)
                    && ops[h->end - 2].restore_target == r->dispatch;
                bool literal = h->pop == h->end - 3 && ops[h->end - 3].raw.id == OP(POP_EXCEPT)
                    && ops[h->end - 3].restore_target == r->dispatch && ops[h->end - 2].raw.id == OP(LOAD_CONST);
                if (!value && !literal) return 0;
            }
            continue;
        }
        if (h->pop == PY_NO_INDEX || h->pop >= h->end
            || h->tail != h->pop + 1 || h->tail + 1 != h->end
            || ops[h->pop].raw.id != OP(POP_EXCEPT) || ops[h->pop].restore_target != r->dispatch
            || ops[h->tail].raw.id != OP(JUMP_FORWARD)
            || (ops[h->tail].flags & (PY_JUMP | PY_COND)) != PY_JUMP
            || ops[h->tail].target <= first || ops[h->tail].target > end
            || (join && join != ops[h->tail].target)) return 0;
        join = ops[h->tail].target;
    }
    if (!join) return 0;
    /* Nested protected suites are allowed only when their bodies and dispatch
     * are wholly inside the else. Outer/overlapping coverage needs a separate
     * ownership proof and cannot acquire permission here. */
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        if (!tick(s)) return 0;
        const py_exception *e = c->exceptions + i;
        if (e->first < join && e->end > first)
        {
            if (e->first < first || e->end > join || e->target < first || e->target >= join) return 0;
        }
        else if (e->target >= first && e->target < join) return 0;
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return 0;
        const py_op *p = ops + pc;
        if (!(p->flags & (PY_JUMP | PY_SETUP))) continue;
        bool inside = pc >= first && pc < join;
        /* Source arm joins are forward-relative. Accepting a forward absolute
         * edge here would let the newly exposed else change its raw spelling.
         * Threaded absolute joins need a separate compiler-history proof. */
        if (inside && (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP
            && p->target > pc && p->raw.id == OP(JUMP_ABSOLUTE)) return 0;
        if (!inside && p->target >= first && p->target < join
            && !(pc + 1 == r->dispatch && p->raw.id == OP(JUMP_FORWARD) && p->target == first)) return 0;
        if (inside && (p->target < first || p->target > join)) return 0;
    }
    return join;
}
