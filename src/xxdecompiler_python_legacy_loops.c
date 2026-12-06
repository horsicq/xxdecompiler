/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_k75.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

/* Recover only loop blocks, never exception/with blocks. Lexical intervals
 * must agree with every ordinary control-flow edge. BREAK_LOOP unwinds the
 * iterator of the innermost for block; protected or pending-value exits are
 * deliberately outside this adapter's contract. Raw origins stay intact. */
bool py_legacy_loops(py_norm *n, xdc_arena *arena, size_t *work, xxdecompiler_unit_code_result *r)
{
    bool loop = false, protected_code = false;
    for (size_t i = 0; i < n->count; i++)
    {
        loop |= n->ops[i].id == OP(SETUP_LOOP);
        protected_code |= (n->ops[i].flags & PY_SETUP) != 0;
    }
    if (!loop && protected_code) return true;
    if (protected_code) return py_legacy_protected_loops(n, arena, work, r);
    uint32_t active[64], depth = 0;
    uint32_t *scope = (uint32_t *)xdc_arena_alloc(arena, n->count * sizeof(uint32_t));
    uint32_t *pop = (uint32_t *)xdc_arena_alloc(arena, n->count * sizeof(uint32_t));
    if (!scope || !pop) goto limit;
    for (size_t i = 0; i < n->count; ++i) pop[i] = PY_NO_INDEX;
    for (uint32_t i = 0; i < n->count; ++i)
    {
        py_op *p = n->ops + i;
        if (!*work) goto limit;
        --*work;
        while (depth && py_k75_latchless_close(n, active[depth - 1], i)) --depth; /* K75 */
        scope[i] = depth ? active[depth - 1] : PY_NO_INDEX;
        if (p->id == OP(SETUP_LOOP))
        {
            if (depth == 64 || p->target <= i + 1) goto shape;
            if (depth && p->target > n->ops[active[depth - 1]].target) goto shape;
            active[depth++] = i;
        }
        else if (p->id == OP(POP_BLOCK))
        {
            if (!depth || i >= n->ops[active[depth - 1]].target) goto shape;
            pop[active[--depth]] = i;
        }
        else if ((p->raw.id == OP(BREAK_LOOP) || p->id == OP(CONTINUE_LOOP)) && !depth)
            goto shape;
    }
    if (depth) goto shape;
    for (uint32_t i = 0; i < n->count; ++i)
    {
        py_op *p = n->ops + i;
        if (!*work) goto limit;
        --*work;
        uint32_t block = scope[i];
        if (p->id == OP(SETUP_LOOP))
        {
            uint32_t close = pop[i] != PY_NO_INDEX ? pop[i] : p->target; /* K75 */
            if ((pop[i] == PY_NO_INDEX && !py_k75_latchless_close(n, i, p->target)) || scope[p->target] != scope[i]) goto shape;
            bool cycle = false;
            for (uint32_t j = i + 1; j < close; ++j)
            {
                if (!*work) goto limit;
                --*work;
                const py_op *edge = n->ops + j;
                if (scope[j] == i && (edge->flags & PY_JUMP) && edge->target > i && edge->target <= j
                    && scope[edge->target] == i) cycle = true;
            }
            if (!cycle && !py_k75_terminal_loop(n, i, close)) goto shape; /* K75 */
            p->id = OP(NOP);
            p->flags = PY_LEGACY_LOOP;
        }
        else if (p->id == OP(POP_BLOCK))
        {
            p->id = OP(NOP);
            p->flags = PY_LEGACY_LOOP;
        }
        else if (p->raw.id == OP(BREAK_LOOP))
        {
            if (block == PY_NO_INDEX || i + 1 >= n->count || n->ops[i + 1].raw.id != OP(BREAK_LOOP)) goto shape;
            bool iterator = false;
            uint32_t close = pop[block] != PY_NO_INDEX ? pop[block] : n->ops[block].target; /* K75 */
            for (uint32_t j = block + 1; j < close; ++j)
            {
                if (!*work) goto limit;
                --*work;
                if (scope[j] == block && n->ops[j].id == OP(FOR_ITER) && n->ops[j].target == pop[block])
                    iterator = true;
            }
            p->id = iterator ? OP(POP_TOP) : OP(NOP);
            p->flags = PY_LEGACY_LOOP;
            py_op *jump = n->ops + ++i;
            jump->id = OP(JUMP_FORWARD);
            jump->flags = PY_LEGACY_LOOP | PY_JUMP;
            jump->target = n->ops[block].target;
        }
        else if (p->id == OP(CONTINUE_LOOP))
        {
            if (block == PY_NO_INDEX || p->target <= block || p->target >= i || scope[p->target] != block) goto shape;
            p->id = OP(JUMP_ABSOLUTE);
            p->flags = PY_LEGACY_LOOP | PY_JUMP;
        }
        else if (p->flags & PY_JUMP)
        {
            /* A branch may target SETUP_LOOP or its POP_BLOCK, but may not
             * cross a live block boundary. Breaks were handled above. */
            if (scope[p->target] != block) goto shape;
        }
    }
    return true;
shape:
    py_reason(r, NULL, "legacy loop block/exit shape is not safely representable");
    return false;
limit:
    py_reason(r, NULL, "legacy loop allocation/work limit");
    return false;
}
