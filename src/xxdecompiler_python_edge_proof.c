/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
/* A conditional jump to an implicit loop latch cannot be replaced with a
 * continue before a protected suite. The compiler retains different branch
 * polarity, latch placement and handler targets. Keep this boundary closed
 * until region recovery supplies a source-level exit proof for that edge. */
bool py_source_edge_proof(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || !c->exception_count)
        return true;
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        const py_exception *e = c->exceptions + i;
        if (e->lasti || !e->end || e->end + 2 >= c->norm.count) continue;
        const py_op *p = c->norm.ops + e->end;
        if (p[0].id != OP(LOAD_FAST) || p[1].id != OP(RETURN_VALUE)
            || p[-1].id != OP(STORE_FAST) || p[-1].arg != p[0].arg) continue;
        for (size_t j = i + 1; j < c->exception_count; ++j)
        {
            if (!s->work) goto limit;
            --s->work;
            const py_exception *next = c->exceptions + j;
            if (next->first == e->end + 2 && next->target == e->target && next->depth == e->depth && !next->lasti)
            {
                bool branched = false;
                for (uint32_t pc = e->first; pc < e->end; ++pc)
                {
                    if (!s->work) goto limit;
                    --s->work;
                    if ((c->norm.ops[pc].flags & PY_COND) && c->norm.ops[pc].target == next->first) branched = true;
                }
                if (!branched) continue;
                py_reason(c->result, p, "protected branch duplicates an unprotected variable return without continuation provenance");
                return false;
            }
        }
    }
    for (uint32_t pc = 0; pc + 2 < c->norm.count; pc++)
    {
        if (!s->work) goto limit;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        if (!(p->flags & PY_COND) || p->target <= pc + 2 || p->target >= c->norm.count
            || c->norm.ops[pc + 1].id != OP(NOP)) continue;
        const py_op *tail = c->norm.ops + p->target;
        if ((tail->flags & (PY_JUMP | PY_COND)) != PY_JUMP || tail->target >= pc) continue;
        /* A distinct backward latch directly before the target is the split
         * branch-exit latch whose placement and handler edges remain unproven.
         * When the protected suite's own normal continuation falls through
         * into the shared loop latch, the branch simply skips that suite. */
        const py_op *before = c->norm.ops + p->target - 1;
        if ((before->flags & (PY_JUMP | PY_COND)) != PY_JUMP) continue;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!s->work) goto limit;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (!e->lasti && e->first == pc + 2 && e->end <= p->target)
            {
                py_reason(c->result, p, "conditional loop latch crosses a protected suite without exit provenance");
                return false;
            }
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "conditional edge proof work limit");
    return false;
}
