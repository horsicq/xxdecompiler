/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k83.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_history.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

/* The 3.6/3.7 compiler (compiler_async_for, and compiler_async_comprehension_generator
 * for an async comprehension) emits exactly:
 *
 *     [SETUP_LOOP end; <iterable>; GET_AITER; (3.6: LOAD_CONST None; YIELD_FROM)]
 *                                       or, as the outer comprehension loop, LOAD_FAST .0
 *   head: SETUP_EXCEPT handler
 *     GET_ANEXT; LOAD_CONST None; YIELD_FROM
 *     <target store>
 *     POP_BLOCK
 *     JUMP_FORWARD body          (threaded to JUMP_ABSOLUTE x when the body starts with JUMP_ABSOLUTE x)
 *   handler: DUP_TOP; LOAD_GLOBAL StopAsyncIteration; COMPARE_OP exception-match;
 *     POP_JUMP_IF_TRUE cleanup; END_FINALLY
 *   body: ...; JUMP_ABSOLUTE head
 *   cleanup: POP_TOP; POP_TOP; POP_TOP; POP_EXCEPT; POP_TOP
 *     [POP_BLOCK; <else suite>]
 *   end:
 *
 * The instructions outside the target store and the body are protocol machinery;
 * GET_ANEXT stands for the iteration step (an async FOR_ITER whose exhaustion edge
 * leads behind the cleanup). Nothing else is accepted. */
static bool raw(const py_code *c, uint32_t pc, uint32_t id)
{
    return pc < c->norm.count && c->norm.ops[pc].raw.id == id;
}
/* LOAD_CONST of the compiler's one None constant: the first None slot of co_consts. */
static bool none_at(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (!raw(c, pc, OP(LOAD_CONST))) return false;
    uint32_t slot = c->norm.ops[pc].raw_arg;
    for (uint32_t k = 0; k <= slot; ++k)
    {
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], k, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) return k == slot;
    }
    return false;
}
static bool named(py_source *s, const py_code *c, uint32_t members, uint32_t slot, const char *want)
{
    xxbyte_python_object object;
    if (xxbyte_python_object_child(s->file, c->view.members[members], slot, &object) != XXBYTE_STATUS_OK) return false;
    const char *text = py_text(s, object, false);
    return text && !strcmp(text, want);
}
static bool jump_to(const py_code *c, uint32_t pc, uint32_t id, uint32_t target)
{
    const py_op *p = c->norm.ops + pc;
    return raw(c, pc, id) && (p->flags & PY_JUMP) && p->target == target;
}
/* Bytes of an instruction (with EXTENDED_ARG prefixes) whose argument is `arg`. */
static uint32_t arg_size(uint32_t arg)
{
    return arg <= 0xFFu ? 2u : arg <= 0xFFFFu ? 4u : arg <= 0xFFFFFFu ? 6u : 8u;
}
static bool comprehension(py_source *s, const py_code *c)
{
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    return name && c->view.metadata.argcount == 1 && !c->view.metadata.kwonlyargcount
        && (!strcmp(name, "<genexpr>") || !strcmp(name, "<listcomp>") || !strcmp(name, "<setcomp>") || !strcmp(name, "<dictcomp>"));
}
bool py_k83_legacy_anext(py_source *s, py_code *c, uint32_t anext, uint32_t limit, uint8_t *hidden, uint32_t *finish)
{
    const py_op *ops = c->norm.ops;
    uint32_t count = (uint32_t)c->norm.count, mode = c->view.mode;
    *finish = PY_NO_INDEX;
    if (mode != XXBYTE_PYTHON_MODE(3, 6) && mode != XXBYTE_PYTHON_MODE(3, 7)) return false;
    if (anext < 2 || anext + 3 >= count || !raw(c, anext, OP(GET_ANEXT)) || !none_at(s, c, anext + 1) || !raw(c, anext + 2, OP(YIELD_FROM)))
        return false;
    uint32_t head = anext - 1;
    if (!raw(c, head, OP(SETUP_EXCEPT)) || !(ops[head].flags & (PY_JUMP | PY_SETUP))) return false;
    uint32_t handler = ops[head].target;
    /* The await triple, at least one target instruction, POP_BLOCK and the jump. */
    if (handler < anext + 6 || handler + 5 >= count) return false;
    uint32_t pop = handler - 2, leave = handler - 1, body = handler + 5;
    if (!raw(c, pop, OP(POP_BLOCK))) return false;
    for (uint32_t pc = anext + 3; pc < pop; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t id = ops[pc].raw.id;
        if ((ops[pc].flags & (PY_JUMP | PY_COND | PY_SETUP)) || id == OP(RETURN_VALUE) || id == OP(RAISE_VARARGS)
            || id == OP(YIELD_VALUE) || id == OP(YIELD_FROM) || id == OP(POP_BLOCK) || id == OP(POP_EXCEPT)
            || id == OP(END_FINALLY) || id == OP(BREAK_LOOP) || id == OP(CONTINUE_LOOP)) return false;
    }
    /* Handler: only StopAsyncIteration ends the loop; anything else is reraised. */
    if (!raw(c, handler, OP(DUP_TOP)) || !raw(c, handler + 1, OP(LOAD_GLOBAL))
        || !named(s, c, XXBYTE_PYTHON_CODE_NAMES, ops[handler + 1].raw_arg, "StopAsyncIteration")
        || !raw(c, handler + 2, OP(COMPARE_OP)) || ops[handler + 2].raw_arg != 10
        || !raw(c, handler + 3, OP(POP_JUMP_IF_TRUE)) || !(ops[handler + 3].flags & PY_JUMP)
        || !raw(c, handler + 4, OP(END_FINALLY))) return false;
    /* The try body leaves to the loop body; the peephole pass threads it
     * through a leading unconditional jump of the body (and only then). */
    bool body_jump = raw(c, body, OP(JUMP_ABSOLUTE)) || raw(c, body, OP(JUMP_FORWARD));
    if (body_jump)
    {
        if (!(ops[body].flags & PY_JUMP) || ops[body].target >= count) return false;
        /* The pass keeps the width of the jump (two bytes: it skips the five
         * handler instructions): it stays unthreaded exactly when the absolute
         * target offset does not fit its operand byte. */
        if (!(jump_to(c, leave, OP(JUMP_ABSOLUTE), ops[body].target) && ops[leave].raw.size == 2u)
            && !(jump_to(c, leave, OP(JUMP_FORWARD), body) && arg_size(ops[ops[body].target].offset) > ops[leave].raw.size))
            return false;
    }
    else if (!jump_to(c, leave, OP(JUMP_FORWARD), body)) return false;
    uint32_t cleanup = ops[handler + 3].target;
    if (cleanup <= body || cleanup + 5 >= count || !raw(c, cleanup, OP(POP_TOP)) || !raw(c, cleanup + 1, OP(POP_TOP))
        || !raw(c, cleanup + 2, OP(POP_TOP)) || !raw(c, cleanup + 3, OP(POP_EXCEPT)) || !raw(c, cleanup + 4, OP(POP_TOP)))
        return false;
    /* The compiler's latch closes the body; it is the jump in front of the cleanup. */
    if (!jump_to(c, cleanup - 1, OP(JUMP_ABSOLUTE), head)) return false;
    /* What the iterator came from: GET_AITER (3.6 awaits its result) or the
     * implicit argument of a comprehension. */
    uint32_t await_from = PY_NO_INDEX, aiter = PY_NO_INDEX;
    if (mode == XXBYTE_PYTHON_MODE(3, 6) && anext >= 4 && raw(c, anext - 2, OP(YIELD_FROM)) && none_at(s, c, anext - 3)
        && raw(c, anext - 4, OP(GET_AITER)))
        await_from = anext - 3, aiter = anext - 4;
    else if (mode == XXBYTE_PYTHON_MODE(3, 7) && raw(c, anext - 2, OP(GET_AITER)))
        aiter = anext - 2;
    else if (!(raw(c, anext - 2, OP(LOAD_FAST)) && ops[anext - 2].raw_arg == 0 && comprehension(s, c)
                 && (anext - 2 == 0 || (anext - 2 == 1 && ops[0].raw_arg == 0
                     && (raw(c, 0, OP(BUILD_LIST)) || raw(c, 0, OP(BUILD_SET)) || raw(c, 0, OP(BUILD_MAP)))))))
        return false;
    /* No other jump may enter the machinery: only the loop body returns to
     * the head, nothing but the head's own block names the step, the target
     * store or the handler, and only the handler test names the cleanup. */
    for (uint32_t pc = 0; pc < count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        if (!(ops[pc].flags & (PY_JUMP | PY_SETUP)) || pc == leave) continue;
        uint32_t target = ops[pc].target;
        if (target == head && (pc < body || pc >= cleanup)) return false;
        if (target > head && target < body && pc != head) return false;
        if (target >= cleanup && target < cleanup + 5 && pc != handler + 3) return false;
    }
    /* An empty body (pass) is the latch alone; the threaded try-body jump
     * already loops back, so it is the back edge and the latch is dead. Any
     * other body that starts with a jump back to the head (continue) leaves
     * dead user code the protocol cannot place. */
    bool empty = body_jump && ops[body].target == head;
    if (empty && body + 1 != cleanup) return false;
    /* The legacy loop adapter ran before this protocol was known: a break of
     * this loop must also drop the async iterator, like a for-loop break. The
     * statement's SETUP_LOOP directly precedes the iterable (no jumps inside
     * it), targets behind the cleanup and pairs with the POP_BLOCK right
     * behind the cleanup (both turned into loop markers by the adapter).
     * Without that POP_BLOCK the GET_AITER is an inner clause of an
     * asynchronous comprehension. */
    uint32_t setup = PY_NO_INDEX;
    if (aiter != PY_NO_INDEX)
    {
        if (!raw(c, cleanup + 5, OP(POP_BLOCK)))
        {
            if (!comprehension(s, c)) return false;
        }
        else
        {
            for (uint32_t pc = aiter; pc-- > 0;)
            {
                if (!s->work) return false;
                --s->work;
                if (raw(c, pc, OP(SETUP_LOOP))) { setup = pc; break; }
                if (ops[pc].flags & (PY_JUMP | PY_COND | PY_SETUP | PY_LEGACY_LOOP)) return false;
            }
            if (setup == PY_NO_INDEX || ops[setup].target <= cleanup + 5 || ops[setup].id != OP(NOP) || !(ops[setup].flags & PY_LEGACY_LOOP)
                || ops[cleanup + 5].id != OP(NOP) || !(ops[cleanup + 5].flags & PY_LEGACY_LOOP)) return false;
        }
    }
    if (cleanup + 5 >= limit) return false;
    /* Validate every break before the first change: a refusal leaves the code untouched. */
    for (uint32_t pc = body; setup != PY_NO_INDEX && pc + 1 < cleanup; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = ops + pc;
        if (p->raw.id != OP(BREAK_LOOP) || p->flags != PY_LEGACY_LOOP || ops[pc + 1].raw.id != OP(BREAK_LOOP)
            || ops[pc + 1].target != ops[setup].target) continue;
        if (p->id != OP(NOP)) return false;
        ++pc;
    }
    if (s->work < 2u * (size_t)(cleanup - body) + 2u) return false;
    s->work -= 2u * (size_t)(cleanup - body);
    for (uint32_t pc = body; setup != PY_NO_INDEX && pc + 1 < cleanup; ++pc)
    {
        py_op *p = c->norm.ops + pc;
        if (p->raw.id != OP(BREAK_LOOP) || p->flags != PY_LEGACY_LOOP || ops[pc + 1].raw.id != OP(BREAK_LOOP)
            || ops[pc + 1].target != ops[setup].target) continue;
        p->id = OP(POP_TOP);
        ++pc;
    }
    hidden[head] = 1;
    hidden[pop] = 1;
    hidden[empty ? body : leave] = 1;
    for (uint32_t pc = handler; pc < body; ++pc) hidden[pc] = 1;
    for (uint32_t pc = cleanup; pc < cleanup + 5; ++pc) hidden[pc] = 1;
    if (await_from != PY_NO_INDEX) hidden[await_from] = hidden[await_from + 1] = 1;
    for (uint32_t pc = body; pc < cleanup; ++pc)
        if ((c->norm.ops[pc].flags & PY_JUMP) && c->norm.ops[pc].target == head) c->norm.ops[pc].target = anext;
    if (body_jump) c->norm.ops[leave].target = anext;
    *finish = cleanup + 5;
    return true;
}
bool py_k83_async_stacksize(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *a, uint64_t *work)
{
    bool any = false;
    if (v->mode != XXBYTE_PYTHON_MODE(3, 6)) return false;
    for (size_t i = 0; i < n->count && !any; ++i)
    {
        if (++*work > UINT64_C(8388608)) return false;
        any = (n->ops[i].flags & PY_ASYNC_FOR) != 0
            || (n->ops[i].raw.id == OP(GET_AITER) && i + 1 < n->count && (n->ops[i + 1].flags & PY_GEN_SKIP));
    }
    return any && py_legacy_handler_stacksize(v, n, a);
}
bool py_k83_async_latch(py_source *s, const py_code *c, uint32_t header, uint32_t latch)
{
    const py_op *ops = c->norm.ops;
    if (!s->work || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)) return false;
    --s->work;
    if (header >= c->norm.count || ops[header].id != OP(FOR_ITER) || !(ops[header].flags & PY_ASYNC_FOR)
        || ops[header].raw.id != OP(GET_ANEXT)) return false;
    uint32_t exit = ops[header].target;
    /* 3.8 and 3.9 leave the latch immediately before END_ASYNC_FOR.
     * Earlier releases have five hidden cleanup instructions there. */
    uint32_t distance = c->view.mode >= XXBYTE_PYTHON_MODE(3, 8) ? 1 : 6;
    if (exit < header + distance + 1 || exit > c->norm.count) return false;
    if (distance == 1 && (exit == c->norm.count || ops[exit].raw.id != OP(END_ASYNC_FOR))) return false;
    bool located = latch == PY_NO_INDEX;
    if (located) latch = exit - distance;
    if (latch != exit - distance) return false;
    for (uint32_t pc = latch + 1; pc < exit; ++pc)
        if (!(ops[pc].flags & PY_GEN_SKIP)) return false;
    const py_op *p = ops + latch;
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->raw.id == OP(JUMP_ABSOLUTE) && p->target == header
        && (!located || (p->flags & PY_LEGACY_DEAD));
}
void py_k83_dead_async_latches(py_source *s, py_code *c, const py_cfg *g)
{
    py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)) return;
    for (size_t block = 0; block < g->normal.count; ++block)
    {
        if (!s->work) return;
        --s->work;
        uint32_t first = g->blocks[block].first, end = g->blocks[block].end;
        if (g->flow_reachable[block] || !first || first >= c->norm.count || (end != first + 1 && end != first + 6)
            || !py_k83_async_latch(s, c, ops[first].target, first)) continue;
        const py_op *before = ops + first - 1;
        if (before->id != OP(RETURN_VALUE) && before->id != OP(RAISE_VARARGS) && (before->flags & (PY_JUMP | PY_COND)) != PY_JUMP)
            continue;
        uint32_t header = ops[first].target;
        /* The 3.6/3.7 pass removes everything behind RETURN_VALUE up to the
         * next block start: the latch survives only as the target of a jump
         * (since threaded to the step) or of an inner loop's SETUP_LOOP. */
        bool named = before->id != OP(RETURN_VALUE);
        for (uint32_t pc = header + 1; !named && pc + 1 < first; ++pc)
        {
            if (!s->work) return;
            --s->work;
            named = ((ops[pc].flags & PY_JUMP) && ops[pc].target == header) || (ops[pc].raw.id == OP(SETUP_LOOP) && ops[pc].target == first);
        }
        if (named && g->flow_reachable[g->block_at[header]] && g->blocks[g->block_at[header]].first == header)
            ops[first].flags |= PY_LEGACY_DEAD;
    }
}
bool py_k83_suspension_except(py_source *s, const py_code *c)
{
    uint32_t mode = c->view.mode;
    if (mode < XXBYTE_PYTHON_MODE(3, 6) || mode > XXBYTE_PYTHON_MODE(3, 8) || !c->norm.generator || !c->exception_count) return false;
    bool except = false, suspends = false;
    for (size_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        uint32_t id = p->raw.id;
        if (id == OP(SETUP_WITH) || id == OP(SETUP_ASYNC_WITH) || id == OP(WITH_CLEANUP_START) || id == OP(WITH_CLEANUP_FINISH)
            || id == OP(BEGIN_FINALLY) || id == OP(CALL_FINALLY) || id == OP(POP_FINALLY)) return false;
        if (id == OP(SETUP_FINALLY))
        {
            /* 3.8 spells try/except with SETUP_FINALLY: its handler starts with
             * the exception match (DUP_TOP) or the three pops of a bare
             * handler; a finally suite starts with neither, and its normal
             * entry (BEGIN_FINALLY, CALL_FINALLY) is refused above. */
            if (mode != XXBYTE_PYTHON_MODE(3, 8) || p->target >= c->norm.count) return false;
            uint32_t first = c->norm.ops[p->target].raw.id;
            if (first != OP(DUP_TOP) && first != OP(POP_TOP)) return false;
            except = true;
        }
        if (id == OP(SETUP_EXCEPT)) except = true;
        suspends |= id == OP(YIELD_VALUE) || id == OP(YIELD_FROM);
    }
    /* A flagged body that never suspends keeps K69's refusal. */
    return except && suspends;
}
bool py_k83_aiter_await(py_source *s, const py_code *c, uint32_t aiter)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && (c->view.metadata.flags & (0x80u | 0x200u))
        && raw(c, aiter, OP(GET_AITER)) && none_at(s, c, aiter + 1) && raw(c, aiter + 2, OP(YIELD_FROM));
}
bool py_k83_aiter_unawaited(const py_code *c, uint32_t pc)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && raw(c, pc, OP(GET_AITER))
        && !(pc + 2 < c->norm.count && (c->norm.ops[pc + 1].flags & PY_GEN_SKIP) && (c->norm.ops[pc + 2].flags & PY_GEN_SKIP));
}
bool py_k83_protected_else(const py_norm *n, const uint32_t *scope, const uint32_t *pop, uint32_t setup, size_t *work)
{
    if (!n || !scope || !pop || !work || setup >= n->count) return false;
    const py_op *ops = n->ops;
    uint32_t close = pop[setup], end = ops[setup].target;
    /* SETUP_LOOP; ...; head: SETUP_EXCEPT; GET_ANEXT ...; latch; five-instruction
     * cleanup; POP_BLOCK (close); else suite; end. The protocol itself is proven
     * by py_k83_legacy_anext; here only the else suite's block facts. */
    if (ops[setup].raw.id != OP(SETUP_LOOP) || close <= setup + 8 || close >= n->count || end <= close + 1 || end >= n->count
        || end - close > 65 || ops[close].raw.id != OP(POP_BLOCK) || scope[close + 1] != scope[setup]
        || ops[close - 1].raw.id != OP(POP_TOP) || ops[close - 2].raw.id != OP(POP_EXCEPT) || ops[close - 3].raw.id != OP(POP_TOP)
        || ops[close - 4].raw.id != OP(POP_TOP) || ops[close - 5].raw.id != OP(POP_TOP)) return false;
    const py_op *latch = ops + close - 6;
    if (latch->raw.id != OP(JUMP_ABSOLUTE) || (latch->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || latch->target <= setup
        || latch->target + 1 >= close || ops[latch->target].raw.id != OP(SETUP_EXCEPT) || ops[latch->target + 1].raw.id != OP(GET_ANEXT))
        return false;
    for (uint32_t j = close + 1; j < end; ++j)
    {
        if (!*work) return false;
        --*work;
        const py_op *p = ops + j;
        if (scope[j] != scope[setup] || (p->flags & (PY_JUMP | PY_SETUP))
            || p->raw.id == OP(POP_BLOCK) || p->raw.id == OP(POP_EXCEPT)
            || p->raw.id == OP(END_FINALLY) || p->raw.id == OP(BREAK_LOOP) || p->raw.id == OP(CONTINUE_LOOP)
            || ((p->flags & PY_STOP) && j + 1 != end)) return false;
    }
    return true;
}
