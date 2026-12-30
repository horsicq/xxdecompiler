/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_k70.h"
#include "xxdecompiler_python_k74.h"
#include "xxdecompiler_python_k77.h"
#include "xxdecompiler_python_k89.h"
#include "xxdecompiler_python_k92.h" /* K92 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
#define HIDDEN 1u
#define WITH_POP 2u
py_legacy_cleanup_facts *py_legacy_cleanup_facts_at(const py_norm *n)
{
    if (!n->legacy_state || !n->offsets || !n->units || n->units > PY_MAX_OPS) return NULL;
    return (py_legacy_cleanup_facts *)(n->offsets + ((n->units + 1) & ~(size_t)1));
}
const py_legacy_cleanup *py_legacy_cleanup_regions(const py_norm *n)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    return f ? f->regions : NULL;
}
bool py_legacy_cleanup_erased(const py_norm *n)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    return f && f->erased;
}
bool py_legacy_cleanup_extended(const py_norm *n)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    return f && f->extended;
}
void py_legacy_cleanup_note_erased(py_norm *n)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    if (f) f->erased = true;
}
void py_legacy_cleanup_note_extended(py_norm *n)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    if (f) f->extended = true;
}
static bool spend(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool none(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    return pc < c->norm.count && c->norm.ops[pc].raw.id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &o) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, o, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
const py_legacy_cleanup *py_legacy_cleanup_setup(const py_norm *n, uint32_t pc)
{
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(n); r; r = r->next) if (r->first == pc || (py_k70_async(n, r) && pc == r->first - 4)) return r;
    return NULL;
}
const py_legacy_cleanup *py_legacy_cleanup_target(const py_norm *n, uint32_t pc)
{
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(n); r; r = r->next) if (r->dispatch == pc) return r;
    return NULL;
}
bool py_legacy_cleanup_effect(const py_norm *n, uint32_t pc, xxbyte_python_stack_info *effect)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    if (!f || !f->roles || pc >= n->count || !f->roles[pc]) return false;
    memset(effect, 0, sizeof(*effect));
    if (f->roles[pc] == WITH_POP) effect->minimum_depth = 1, effect->net = -1;
    return true;
}
bool py_legacy_cleanup_plan(py_source *s, py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(8)) return true;
    if (!py_k70_async_plan(s, c)) return false;
    py_norm *n = &c->norm;
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    if (!facts) { py_reason(c->result, NULL, "legacy cleanup has no normalized origin facts"); return false; }
    if (!py_k92_with_unwind(s, c)) goto refuse; /* K92 */
    unsigned count = 0;
    for (uint32_t pc = (uint32_t)n->count; pc;)
    {
        --pc;
        py_op *p = n->ops + pc;
        bool manager = p->raw.id == OP(SETUP_WITH);
        bool final = p->raw.id == OP(SETUP_FINALLY)
            && (c->view.mode < PY(8) || (p->target < n->count && n->ops[p->target].id != OP(COPY)
                && n->ops[p->target].id != OP(POP_TOP)))
            && !py_k89_async_for(c, pc); /* K89: 3.8 async for */
        if (!manager && !final) continue;
        if (py_legacy_cleanup_erased(n)) goto refuse;
        if (!spend(s) || ++count > 64 || (c->view.metadata.flags & (0x20u | 0x80u | 0x200u) && !py_k77_suspended_plan(c))) goto refuse; /* K77 */
        uint32_t h = p->target, end = h;
        bool terminal = false;
        if (h <= pc + 1 || h >= n->count) goto refuse;
        if (manager)
        {
            if (h + 3 > n->count || n->ops[h].raw.id != OP(WITH_CLEANUP_START)
                || n->ops[h + 1].raw.id != OP(WITH_CLEANUP_FINISH) || n->ops[h + 2].raw.id != OP(END_FINALLY)) goto refuse;
            end = h + 2;
        }
        else
        {
            unsigned k77_open = 0; /* K77: try/except statements inside the suite */
            while (end < n->count && (n->ops[end].raw.id != OP(END_FINALLY) || k77_open))
            {
                if (!spend(s)) goto refuse;
                if (py_k77_suite_try(c, end, &k77_open) || py_k89_suite_try(c, end, &k77_open)) { ++end; continue; } /* K89: 3.8 */
                const py_legacy_cleanup *inner = py_legacy_cleanup_setup(n, end);
                if (inner) { end = inner->end + 1; continue; }
                /* A cleanup which changes the pending exit needs a separate
                 * why-state proof. Its first END_FINALLY cannot be guessed. */
                if (n->ops[end].id == OP(RETURN_VALUE) && c->view.mode <= PY(7) && end + 1 == n->count)
                { terminal = true; break; }
                if ((n->ops[end].flags & PY_SETUP) || n->ops[end].id == OP(RETURN_VALUE)
                    || n->ops[end].raw.id == OP(POP_FINALLY) || n->ops[end].id == OP(YIELD_VALUE)
                    || n->ops[end].raw.id == OP(CALL_FINALLY)) goto refuse;
                ++end;
            }
            if (end >= n->count) goto refuse;
        }
        if (terminal)
            for (uint32_t j = h; j < end; ++j)
            {
                if (!spend(s) || n->ops[j].raw.id == OP(NOP)) goto refuse;
            }
        bool binding = !manager && pc >= 3 && h + 4 <= n->count
            && n->ops[pc - 3].id == OP(POP_TOP) && n->ops[pc - 1].id == OP(POP_TOP)
            && none(s, c, h) && n->ops[h + 1].id == n->ops[pc - 2].id
            && n->ops[h + 1].arg == n->ops[pc - 2].arg
            && ((n->ops[h + 1].id == OP(STORE_FAST) && n->ops[h + 2].id == OP(DELETE_FAST))
                || (n->ops[h + 1].id == OP(STORE_NAME) && n->ops[h + 2].id == OP(DELETE_NAME))
                || (n->ops[h + 1].id == OP(STORE_GLOBAL) && n->ops[h + 2].id == OP(DELETE_GLOBAL))
                || (n->ops[h + 1].id == OP(STORE_DEREF) && n->ops[h + 2].id == OP(DELETE_DEREF)))
            && n->ops[h + 2].arg == n->ops[h + 1].arg && end == h + 3;
        bool normal36 = binding && c->view.mode == PY(6) && h >= pc + 4
            && n->ops[h - 3].id == OP(POP_BLOCK) && n->ops[h - 2].id == OP(POP_EXCEPT) && none(s, c, h - 1);
        bool normal = h >= pc + 3 && n->ops[h - 2].id == OP(POP_BLOCK)
            && (c->view.mode < PY(8) ? none(s, c, h - 1) : n->ops[h - 1].raw.id == OP(BEGIN_FINALLY));
        uint32_t body_end = normal36 ? h - 3 : normal ? h - 2 : h;
        normal |= normal36;
        /* I16: K92 marks its 3.8 return chains first (py_k92_with_unwind); a
         * try/finally return call it did not mark keeps K89's terminal body. */
        size_t k92_units = 0; /* K92: a 3.8 with body that ends in an admitted return chain */
        if (!normal && !py_k89_terminal_body(c, h) /* K89 */
            && !(manager && c->view.mode == PY(8) && (py_k92_with_return(n, h - 1, &k92_units) || py_pending_manager(c)))
            && !(binding && c->view.mode == PY(8) && py_k92_call_return(n, h - 1))
            && !(!manager && !binding && c->view.mode == PY(8) && py_k92_finally_return(n, h - 1))
            && (c->view.mode >= PY(8) || (n->ops[h - 1].id != OP(RETURN_VALUE)
                && n->ops[h - 1].id != OP(RAISE_VARARGS)))) goto refuse;
        /* All ordinary entries/exits respect the source suites. The setup's
         * exceptional edge is the sole non-normal entry to the cleanup. */
        for (uint32_t j = 0; j < n->count; ++j)
        {
            if (!spend(s)) goto refuse;
            const py_op *q = n->ops + j;
            if (!(q->flags & PY_JUMP)) continue;
            uint32_t t = q->target;
            bool inside = j > pc && j <= end;
            if (!inside && t > pc && t <= end) goto refuse;
            if (j > pc && j < body_end && (t <= pc || t > body_end) && !py_k74_exit(n, j) && !py_k89_call_shape(c, j)
                && !(q->raw.id == OP(CALL_FINALLY) && py_pending_finally(c))) goto refuse; /* K74 replays a loop exit; K89 3.8 call */
            if (j >= h && j < end && (t < h || t > end)) goto refuse;
            if (j >= body_end && j < h) goto refuse;
        }
        py_legacy_cleanup *r = (py_legacy_cleanup *)xdc_arena_alloc(&s->arena, sizeof(*r));
        if (!r) goto refuse;
        *r = (py_legacy_cleanup){pc, body_end, h, end, manager, binding, terminal, binding && c->view.mode == PY(6) ? 3u : 0u, facts->regions};
        facts->regions = r;
        if (!facts->roles)
        {
            facts->roles = (uint8_t *)xdc_arena_alloc(&s->arena, n->count);
            if (!facts->roles) goto refuse;
            memset(facts->roles, 0, n->count);
        }
        if (normal)
        {
            if (manager) facts->roles[body_end] = WITH_POP;
            facts->roles[h - 1] = HIDDEN;
        }
        /* A pending return in a protected manager uses a second inline
         * cleanup before the outer POP_BLOCK in 3.8. */
        if (manager && c->view.mode == PY(8) && h >= 7 && py_pending_manager(c))
        {
            /* Preserve ROT_TWO so the validated exit slot is on top. */
            for (uint32_t j = h - 6; j < h - 2; ++j) facts->roles[j] = HIDDEN;
            facts->roles[h - 4] = WITH_POP;
        }
        if (manager) facts->roles[h] = facts->roles[h + 1] = HIDDEN;
        if (!terminal)
        {
            facts->roles[end] = HIDDEN;
            n->ops[end].flags &= ~PY_STOP;
        }
    }
    if (c->view.mode == PY(8) && facts->roles && py_pending_finally(c))
        for (uint32_t j = 0; j < n->count; ++j)
            if (n->ops[j].raw.id == OP(CALL_FINALLY))
            {
                facts->roles[j] = HIDDEN;
                n->ops[j].flags &= ~(PY_JUMP | PY_COND);
            }
    if (!py_k89_calls(s, c, facts, HIDDEN)) goto refuse; /* K89 */
    /* BEGIN/CALL/POP_FINALLY and WITH_CLEANUP have no independent source
     * spelling. A role is permission only from a proved whole protocol. */
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        uint32_t id = n->ops[pc].raw.id;
        if ((id == OP(BEGIN_FINALLY) || id == OP(CALL_FINALLY) || id == OP(POP_FINALLY)
                || id == OP(WITH_CLEANUP_START) || id == OP(WITH_CLEANUP_FINISH))
            && (!facts->roles || !facts->roles[pc])) goto refuse;
    }
    return true;
refuse:
    py_reason(c->result, NULL, "legacy shared cleanup entry, pending exit or suite boundary is not proven");
    return false;
}
bool py_legacy_cleanup_return(const xxbyte_python_code_view *v, const py_norm *n, uint32_t pc,
    const py_value *values, size_t count)
{
    if (v->mode == PY(8))
    {
        if (!py_legacy_cleanup_regions(n)) return false;
        if (py_k92_cleanup_return(n, pc, values, count)) return true; /* K92 */
        for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(n); r; r = r->next)
            if (r->async_return && (r->return_tail == pc
                    || (r->return_tail + 1 == pc && r->return_tail < n->count
                        && n->ops[r->return_tail].raw.id == OP(LOAD_CONST)))
                && count == 1 && values[0].type == PY_WITH_EXIT && values[0].effect == r->first - 4) return true;
        return false;
    }
    if (v->mode < PY(6) || v->mode > PY(7) || !py_legacy_cleanup_regions(n)) return false;
    uint32_t previous = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (i && values[i].effect <= previous) return false;
        previous = values[i].effect;
        if (values[i].type == PY_ITERATOR && values[i].effect < n->count && n->ops[values[i].effect].id == OP(GET_ITER)) continue;
        if (values[i].type != PY_WITH_EXIT) return false;
        const py_legacy_cleanup *r = py_legacy_cleanup_setup(n, values[i].effect);
        if (!r || !r->with || pc <= r->first || pc >= r->body_end) return false;
    }
    return count != 0;
}
/* 3.7+ compiler stack depths use the maximum entry at a join. This is a
 * separate raw compiler graph: no hidden-slot contraction participates in
 * the metadata proof. Literal folding remains the older pool proof's job. */
bool py_legacy_cleanup_stacksize(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *a)
{
    if (!py_legacy_cleanup_regions(n)) return false;
    if (v->mode == PY(6)) return py_legacy_handler_stacksize(v, n, a) || py_legacy_literal_handler_stacksize(v, n, a);
    if (v->mode != PY(7) && v->mode != PY(8)) return false;
    int32_t *depths = (int32_t *)xdc_arena_alloc(a, n->count * sizeof(*depths));
    if (!depths) return false;
    for (size_t i = 0; i < n->count; ++i) depths[i] = -1;
    depths[0] = 0;
    size_t work = 0, peak = 0;
    bool pending = true, replay = v->mode == PY(7) && py_k74_used(n);
    while (pending)
    {
        pending = false;
        for (uint32_t pc = 0; pc < n->count; ++pc)
        {
            if (depths[pc] < 0) continue;
            if (++work > 8388608u) return false;
            const py_op *p = n->ops + pc;
            int64_t depth = depths[pc], normal = depth, taken = depth;
            xxbyte_python_stack_info e;
            switch (p->raw.id)
            {
            case OP(SETUP_LOOP):
                /* K74: the 3.7 compiler gives the loop exit the depth at SETUP_LOOP;
                 * BREAK_LOOP and CONTINUE_LOOP end their path without an edge. */
                if (replay && p->target < n->count && depth > depths[p->target]) depths[p->target] = (int32_t)depth, pending = true;
                break;
            case OP(POP_BLOCK): break;
            case OP(SETUP_EXCEPT): case OP(SETUP_FINALLY): taken += 6; break;
            case OP(SETUP_WITH): ++normal; taken += 6; break;
            case OP(SETUP_ASYNC_WITH): taken += 5; break;
            case OP(BEGIN_FINALLY): normal += 6; break;
            case OP(WITH_CLEANUP_START): normal += 2; break;
            case OP(WITH_CLEANUP_FINISH): normal -= 3; break;
            case OP(END_FINALLY): normal -= 6; break;
            default:
                if (xxbyte_python_stack_effect(v->mode, &p->raw, 0, &e) != XXBYTE_STATUS_OK) return false;
                normal += e.net;
                if (p->flags & PY_JUMP)
                {
                    if (xxbyte_python_stack_effect(v->mode, &p->raw, 1, &e) != XXBYTE_STATUS_OK) return false;
                    taken += e.net;
                }
                break;
            }
            if (normal > PY_MAX_STACK || taken > PY_MAX_STACK) return false;
            if (normal > (int64_t)peak) peak = (size_t)normal;
            if ((p->flags & (PY_JUMP | PY_SETUP)) && taken > (int64_t)peak) peak = (size_t)taken;
            if ((p->flags & (PY_JUMP | PY_SETUP)) && !(replay && py_k74_exit(n, pc)))
            {
                if (p->target >= n->count) return false;
                if (taken > depths[p->target]) depths[p->target] = (int32_t)taken, pending = true;
            }
            bool stop = p->raw.id == OP(RETURN_VALUE) || p->raw.id == OP(RAISE_VARARGS)
                || (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
            if (!stop && pc + 1 < n->count && normal > depths[pc + 1]) depths[pc + 1] = (int32_t)normal, pending = true;
        }
    }
    return peak == (size_t)v->metadata.stacksize;
}
bool py_legacy_cleanup_prepare(py_source *s, py_code *c)
{
    py_k92_unwind_prepare(c); /* K92 */
    for (const py_legacy_cleanup *p = py_legacy_cleanup_regions(&c->norm); p; p = p->next)
    {
        if (p->binding)
        {
            for (size_t j = 0; j < c->exception_count; ++j)
                if (c->exceptions[j].target == p->dispatch) c->exception_claimed[j] = 1;
            continue;
        }
        struct py_cleanup_region *r = (struct py_cleanup_region *)xdc_arena_alloc(&s->arena, sizeof(*r));
        if (!r || !spend(s)) return false;
        memset(r, 0, sizeof(*r));
        r->first = p->first; r->body_first = p->first + 1; r->body_end = p->body_end;
        r->dispatch = p->dispatch; r->handler_end = p->end + 1;
        r->cleanup_first = p->dispatch; r->cleanup_end = p->end;
        r->normal_tail = r->after = p->end + 1; r->cleanup_return = p->terminal ? p->end : PY_NO_INDEX;
        if (p->async_return)
        {
            r->normal_tail = p->return_tail;
            if (p->return_tail + 1 < c->norm.count && c->norm.ops[p->return_tail].raw.id == OP(LOAD_CONST)
                && c->norm.ops[p->return_tail + 1].raw.id == OP(RETURN_VALUE)) r->return_constant = true;
            else r->async_return_copy = true;
        }
        r->with = p->with; r->next = c->cleanups; c->cleanups = r;
        if (py_k70_async(&c->norm, p))
        {
            r->first = p->first - 4;
            r->asynchronous = true;
        }
        for (size_t j = 0; j < c->exception_count; ++j)
        {
            if (!spend(s)) return false;
            const py_exception *e = c->exceptions + j;
            if (e->target != p->dispatch) continue;
            if (e->handler_items || e->lasti || e->first <= p->first || e->end > p->dispatch) return false;
            r->depth = e->depth; c->exception_claimed[j] = 1;
        }
        if (!py_k89_copies(s, c, p, r)) return false; /* K89 */
        c->owners[p->first] = PY_NO_INDEX;
        for (uint32_t pc = p->body_end; pc < p->dispatch; ++pc)
        {
            if (p->async_return && (pc == p->return_tail
                || (r->return_constant && pc == p->return_tail + 1))) continue;
            c->exc_skip[pc] = 1, c->owners[pc] = PY_NO_INDEX;
        }
        for (uint32_t pc = p->dispatch; pc <= p->end; ++pc)
            if (p->with || (pc == p->end && !p->terminal)) c->exc_skip[pc] = 1, c->owners[pc] = PY_NO_INDEX;
    }
    return true;
}

bool py_legacy_cleanup_binding(const py_code *c, uint32_t setup, uint32_t bound, const py_expr *name)
{
    const py_legacy_cleanup *r = py_legacy_cleanup_setup(&c->norm, setup);
    if (!r || !r->binding || !name || c->norm.ops[r->dispatch + 1].arg != name->arg) return false;
    const py_op *ops = c->norm.ops;
    uint32_t tail = r->end + 1;
    if (c->view.mode >= PY(7))
    {
        if (tail >= bound || ops[tail++].id != OP(POP_EXCEPT)) return false;
    }
    return tail + 1 == bound && (ops[tail].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && ops[tail].target == bound + 1 && ops[bound].id == OP(RERAISE) && !ops[bound].arg;
}
