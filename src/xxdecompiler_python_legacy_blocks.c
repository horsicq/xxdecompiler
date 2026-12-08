/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_protected.h"
#include "xxdecompiler_python_legacy_exits56.h"
#include "xxdecompiler_python_k74.h"
#include "xxdecompiler_python_k78.h"
#include "xxdecompiler_python_k82.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_k83.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

/* CPython 3.6/3.7 loops that contain protected blocks (SETUP_EXCEPT,
 * SETUP_FINALLY, SETUP_WITH, SETUP_ASYNC_WITH). One static block stack pairs
 * every POP_BLOCK with the innermost open setup, in bytecode order. Only loop
 * setups and their POP_BLOCKs become NOPs; protected pairs stay for the
 * exception graph, which then sees the 3.8 shape without SETUP_LOOP.
 *
 * BREAK_LOOP and CONTINUE_LOOP unwind the runtime block stack, including
 * protected blocks and exception-handler blocks that have no static extent.
 * A loop that contains any protected setup therefore refuses both. Every
 * ordinary branch must stay inside its innermost loop, a protected loop has
 * exactly one back edge, a protected setup
 * inside a loop must have its handler inside that loop, and a loop inside a
 * protected body must end before that body's POP_BLOCK. */
bool py_legacy_protected_loops(py_norm *n, xdc_arena *arena, size_t *work, xxdecompiler_unit_code_result *r)
{
    uint32_t active[64], loops[64], depth = 0, loop_depth = 0;
    bool k74 = false; /* An exit or block close that only the K74 replay proves. */
    uint32_t *scope = (uint32_t *)xdc_arena_alloc(arena, n->count * sizeof(uint32_t));
    uint32_t *outer = (uint32_t *)xdc_arena_alloc(arena, n->count * sizeof(uint32_t));
    uint32_t *pop = (uint32_t *)xdc_arena_alloc(arena, n->count * sizeof(uint32_t));
    uint32_t *owner = (uint32_t *)xdc_arena_alloc(arena, n->count * sizeof(uint32_t));
    uint8_t *guarded = (uint8_t *)xdc_arena_alloc(arena, n->count);
    if (!scope || !outer || !pop || !owner || !guarded) goto limit;
    for (size_t i = 0; i < n->count; ++i)
    {
        pop[i] = owner[i] = outer[i] = PY_NO_INDEX;
        guarded[i] = 0;
    }
    for (uint32_t i = 0; i < n->count; ++i)
    {
        py_op *p = n->ops + i;
        if (!*work) goto limit;
        --*work;
        /* K74: the peephole pass deletes the POP_BLOCK behind a protected
         * body that ends in RETURN_VALUE. The body still ends at its handler. */
        while (depth && n->ops[active[depth - 1]].raw.id != OP(SETUP_LOOP) && n->ops[active[depth - 1]].target <= i)
        {
            if (!py_k74_unpopped(n, active[depth - 1], i)) goto shape;
            k74 = true;
            pop[active[--depth]] = PY_NO_INDEX - 1;
        }
        scope[i] = loop_depth ? loops[loop_depth - 1] : PY_NO_INDEX;
        if (p->id == OP(SETUP_LOOP) || (p->flags & PY_SETUP))
        {
            if (depth == 64 || p->target <= i + 1 || p->target >= n->count) goto shape;
            outer[i] = depth ? active[depth - 1] : PY_NO_INDEX;
            if (p->id == OP(SETUP_LOOP))
            {
                if (loop_depth && p->target > n->ops[loops[loop_depth - 1]].target) goto shape;
                loops[loop_depth++] = i;
            }
            else
                for (uint32_t k = 0; k < loop_depth; ++k) guarded[loops[k]] = 1;
            active[depth++] = i;
        }
        else if (p->id == OP(POP_BLOCK))
        {
            if (!depth) goto shape;
            uint32_t setup = active[depth - 1];
            if (i >= n->ops[setup].target) goto shape;
            pop[setup] = i;
            owner[i] = setup;
            --depth;
            if (n->ops[setup].id == OP(SETUP_LOOP)) --loop_depth;
        }
        else if ((p->raw.id == OP(BREAK_LOOP) || p->id == OP(CONTINUE_LOOP)) && !loop_depth)
            goto shape;
    }
    if (depth) goto shape;
    for (uint32_t i = 0; i < n->count; ++i)
    {
        const py_op *p = n->ops + i;
        if (!(p->id == OP(SETUP_LOOP) || (p->flags & PY_SETUP))) continue;
        uint32_t up = outer[i];
        if (pop[i] == PY_NO_INDEX) goto shape;
        if (up == PY_NO_INDEX) continue;
        /* A loop inside a protected body ends before that body ends; a
         * protected setup inside a loop dispatches inside the loop. */
        if (p->id == OP(SETUP_LOOP) && n->ops[up].id != OP(SETUP_LOOP)
            && p->target > (pop[up] == PY_NO_INDEX - 1 ? n->ops[up].target : pop[up])) goto shape;
        if (p->id != OP(SETUP_LOOP) && scope[i] != PY_NO_INDEX && p->target >= pop[scope[i]]) goto shape;
    }
    for (uint32_t i = 0; i < n->count; ++i)
    {
        py_op *p = n->ops + i;
        if (!*work) goto limit;
        --*work;
        uint32_t block = scope[i];
        if (p->id == OP(SETUP_LOOP))
        {
            if (scope[p->target] != scope[i]) goto shape;
            uint32_t cycles = 0;
            for (uint32_t j = i + 1; j < pop[i]; ++j)
            {
                if (!*work) goto limit;
                --*work;
                const py_op *edge = n->ops + j;
                if (scope[j] == i && (edge->flags & PY_JUMP) && edge->target > i && edge->target <= j
                    && scope[edge->target] == i) ++cycles;
            }
            /* Several plain/popping exits may be threaded to one header.
             * The separate proof keeps their target and jump kinds exact;
             * the block-state solver still checks every runtime unwind. */
            if (!cycles || (guarded[i] && cycles > 1 && !py_legacy_protected_latches(n, scope, i, pop[i], work))) goto shape;
            if (guarded[i] && p->target > pop[i] + 1u && !py_k78_protected_else(n, scope, pop, i, work)
                && !py_k83_protected_else(n, scope, pop, i, work) /* K83 */
                && !py_k82_threaded_end(n, i, pop[i])) /* K82 */
            {
                py_reason(r, p, "legacy protected loop else requires a paired source-suite boundary proof");
                return false;
            }
            p->id = OP(NOP);
            p->flags = PY_LEGACY_LOOP;
            if (guarded[i] && p->target > pop[i] + 1u) py_legacy_test_lines_norm(n);
        }
        else if (p->id == OP(POP_BLOCK))
        {
            if (owner[i] == PY_NO_INDEX) goto shape;
            if (n->ops[owner[i]].flags & PY_LEGACY_LOOP)
            {
                p->id = OP(NOP);
                p->flags = PY_LEGACY_LOOP;
            }
        }
        else if (p->raw.id == OP(BREAK_LOOP))
        {
            /* K74: the block solver replays a break that unwinds protected blocks. */
            bool replay = block != PY_NO_INDEX && guarded[block] && !py_legacy_exits56_break(n, scope, pop, block, i, work);
            if (block == PY_NO_INDEX || (replay && p->raw.size != 2)
                || i + 1 >= n->count || n->ops[i + 1].raw.id != OP(BREAK_LOOP))
                goto shape;
            k74 |= replay;
            bool iterator = false;
            for (uint32_t j = block + 1; j < pop[block]; ++j)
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
            /* K74: the loop's own continue target; the unwind is replayed later. */
            if (!py_k74_continue(n, scope, pop, block, i, work)) goto shape;
            k74 = true;
            p->id = OP(JUMP_ABSOLUTE);
            p->flags = PY_LEGACY_LOOP | PY_JUMP;
        }
        else if (p->flags & PY_JUMP)
        {
            if (scope[p->target] != block) goto shape;
        }
    }
    if (!py_k74_note(n, arena, scope, pop, k74)) goto limit;
    return true;
shape:
    py_reason(r, NULL, "legacy loop and protected block interleaving is not proven");
    return false;
limit:
    py_reason(r, NULL, "legacy loop allocation/work limit");
    return false;
}
