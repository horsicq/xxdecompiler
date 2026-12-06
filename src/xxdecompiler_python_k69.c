/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k69.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_creation.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool legacy(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(8)
        && !py_legacy_cleanup_erased(&c->norm);
}
static bool jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
        && (p->raw.id == OP(JUMP_FORWARD) || p->raw.id == OP(JUMP_ABSOLUTE));
}
bool py_k69_overlap(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (!legacy(c) || first >= end || end > c->norm.count) return true;
    unsigned count = 0;
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(&c->norm); r; r = r->next)
    {
        if (!tick(s) || ++count > 64 || r->first >= r->body_end || r->body_end > r->dispatch
            || r->dispatch > r->end || r->end >= c->norm.count) return true;
        /* Disjoint, an enclosing protected body (no pending exit yet), or a
         * whole nested protocol. A partial delayed suite is never hidden. */
        if (end <= r->first || first > r->end) continue;
        if (first > r->first && end <= r->body_end) continue;
        if (first <= r->first && end > r->end) continue;
        return true;
    }
    return false;
}
bool py_k69_binding(py_source *s, const py_code *c, uint32_t setup, uint32_t bound, const py_expr *name)
{
    if (!legacy(c) || !name || bound >= c->norm.count) return false;
    const py_legacy_cleanup *r = py_legacy_cleanup_setup(&c->norm, setup);
    const py_op *ops = c->norm.ops;
    if (!r || !r->binding || r->terminal || r->with || r->unwind_slots != (c->view.mode == PY(6) ? 3u : 0u)
        || r->end + (c->view.mode == PY(6) ? 2u : 3u) != bound
        || r->body_end + (c->view.mode == PY(6) ? 3u : 2u) != r->dispatch
        || ops[setup].raw.id != OP(SETUP_FINALLY) || ops[setup].target != r->dispatch
        || ops[r->body_end].raw.id != OP(POP_BLOCK)
        || ops[c->view.mode == PY(6) ? r->body_end + 1 : r->end + 1].raw.id != OP(POP_EXCEPT)
        || (c->view.mode == PY(6) ? ops[r->body_end + 1].restore_target : ops[r->end + 1].restore_target) == PY_NO_INDEX
        || ops[r->end].raw.id != OP(END_FINALLY) || ops[r->end].raw_arg
        || ops[r->dispatch + 1].raw_arg != name->arg || !jump(ops + bound - 1)) return false;
    /* Its normal path restores the handler before entering the shared name
     * cleanup. The exception path restores it while reraising. Both copies
     * of the binding name were checked by the cleanup planner. */
    if (ops[bound - 1].target >= c->norm.count || ops[bound - 1].target == bound) return false;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return false;
        const py_op *p = ops + pc;
        if (!(p->flags & (PY_SETUP | PY_JUMP))) continue;
        if (pc >= setup && pc < bound) continue;
        if (p->target > setup && p->target < bound) return false;
    }
    return true;
}
bool py_k69_same_label(const py_code *c, uint32_t target, uint32_t label)
{
    return legacy(c) && label < c->norm.count && jump(c->norm.ops + label)
        && (c->norm.ops[label].flags & PY_LEGACY_DEAD) && c->norm.ops[label].raw.id == OP(JUMP_FORWARD)
        && target > label
        && c->norm.ops[label].target == target;
}
uint32_t py_k69_label(py_source *s, const py_code *c, const py_try_region *r, uint32_t normal_end)
{
    if (!legacy(c) || !normal_end || normal_end > c->norm.count || r->after >= c->norm.count
        || r->after <= r->dispatch || r->cleanup + 1 != r->after
        || c->norm.ops[r->cleanup].raw.id != OP(END_FINALLY)) return PY_NO_INDEX;
    const py_op *ops = c->norm.ops, *p = ops + normal_end - 1, *label = ops + r->after;
    if (p->raw.id == OP(JUMP_FORWARD) && jump(p) && p->target > r->after && p->target < c->norm.count
        && jump(label) && label->raw.id == OP(JUMP_FORWARD) && label->target == p->target
        && (label->flags & PY_LEGACY_DEAD))
    {
        uint64_t address = ops[p->target].offset;
        unsigned units = 1;
        while (address > 255) { address >>= 8; ++units; }
        if (units * 2 <= p->raw.size) return PY_NO_INDEX - 1;
    }
    if (p->raw.id != OP(JUMP_ABSOLUTE) || !jump(p) || p->target <= r->after
        || !jump(label) || label->raw.id != OP(JUMP_FORWARD) || label->target != p->target
        || !(label->flags & PY_LEGACY_DEAD)) return PY_NO_INDEX;
    unsigned clauses = 0;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!tick(s) || ++clauses > 63 || h->name || h->bare || h->end <= h->first
            || h->end > r->cleanup || h->pop >= h->end || h->tail >= h->end
            || h->pop + 2 != h->end || h->tail + 1 != h->end
            || ops[h->pop].raw.id != OP(POP_EXCEPT) || ops[h->pop].restore_target != r->dispatch
            || ops[h->tail].raw.id != OP(JUMP_ABSOLUTE) || !jump(ops + h->tail)
            || ops[h->tail].target != p->target) return PY_NO_INDEX;
    }
    if (!clauses) return PY_NO_INDEX;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return PY_NO_INDEX;
        const py_op *q = ops + pc;
        if (!(q->flags & (PY_JUMP | PY_SETUP))) continue;
        if (pc < r->first || pc >= r->after)
            if (q->target >= r->dispatch && q->target <= r->after) return PY_NO_INDEX;
    }
    return r->after;
}
uint32_t py_k69_handler_bound(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    if (!legacy(c) || first >= end || end > c->norm.count) return end;
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = first; end - pc >= 3; ++pc)
    {
        if (!tick(s)) return end;
        if (ops[pc].raw.id != OP(POP_EXCEPT) || ops[pc].restore_target != r->dispatch
            || !jump(ops + pc + 1) || ops[pc + 2].raw.id != OP(END_FINALLY)
            || !(ops[pc + 2].flags & PY_LEGACY_DEAD)) continue;
        if (py_k69_overlap(s, c, first, pc + 3)) return end;
        /* No edge inside the clause can enter or pass its unmatched reraiser.
         * The one restored source continuation is the sole leaving edge. */
        for (uint32_t j = first; j <= pc; ++j)
        {
            if (!tick(s)) return end;
            if ((ops[j].flags & (PY_JUMP | PY_SETUP)) && (ops[j].target < first || ops[j].target > pc)) return end;
        }
        return pc + 3;
    }
    return end;
}
bool py_k69_bare_loop(py_source *s, const py_code *c, const py_try_region *r, const exception_handler *h)
{
    if (!legacy(c) || !h->bare || h->name || h->effectful_tail || h->first >= h->end
        || h->end > c->norm.count || h->pop >= h->end || h->tail >= h->end
        || h->pop + 1 != h->tail || h->tail + 2 != h->end
        || !c->block_count || !c->loops || !c->block_first) return false;
    const py_op *ops = c->norm.ops;
    uint32_t target = ops[h->tail].target;
    if (ops[h->pop].raw.id != OP(POP_EXCEPT) || ops[h->pop].restore_target != r->dispatch
        || ops[h->tail].raw.id != OP(JUMP_ABSOLUTE) || !jump(ops + h->tail)
        || ops[h->end - 1].raw.id != OP(END_FINALLY) || !(ops[h->end - 1].flags & PY_LEGACY_DEAD)
        || target >= r->first || target >= c->norm.count || ops[target].raw.id != OP(FOR_ITER)
        || !r->dispatch || ops[r->dispatch - 1].raw.id != OP(JUMP_ABSOLUTE)
        || !jump(ops + r->dispatch - 1) || ops[r->dispatch - 1].target != target) return false;
    bool enclosing = false;
    for (size_t header = 0; header < c->block_count; ++header)
    {
        if (!tick(s)) return false;
        if (!c->loops[header * c->block_count + c->block_at[r->first]]) continue;
        enclosing = true;
        if (c->block_first[header] != target) return false;
    }
    return enclosing && !py_k69_overlap(s, c, h->first, h->end);
}
bool py_k69_bare_restore(const py_code *c, uint32_t dispatch, uint32_t after)
{
    if (!legacy(c) || after >= c->norm.count || dispatch >= after || after - dispatch < 6) return false;
    const py_op *ops = c->norm.ops;
    return ops[dispatch].raw.id == OP(POP_TOP) && ops[dispatch + 1].raw.id == OP(POP_TOP)
        && ops[dispatch + 2].raw.id == OP(POP_TOP) && ops[after - 3].raw.id == OP(POP_EXCEPT)
        && ops[after - 3].restore_target == dispatch && jump(ops + after - 2)
        && ops[after - 2].target == ops[after].target
        && (ops[after - 1].flags & PY_LEGACY_DEAD);
}
uint32_t py_k69_else(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (!legacy(c) || first != r->after || first >= end || end > c->norm.count
        || !r->dispatch || r->cleanup + 1 != first || ops[r->cleanup].raw.id != OP(END_FINALLY)
        || ops[r->dispatch - 1].raw.id != OP(JUMP_FORWARD) || !jump(ops + r->dispatch - 1)
        || ops[r->dispatch - 1].target != first) return 0;
    uint32_t join = 0;
    bool binding = false;
    unsigned clauses = 0;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!tick(s) || ++clauses > 63 || h->bare || h->first >= h->end || h->end > r->cleanup
            || h->pop >= h->end || h->tail >= h->end || h->tail + 1 != h->end
            || ops[h->pop].raw.id != OP(POP_EXCEPT) || ops[h->pop].restore_target != r->dispatch
            || ops[h->tail].raw.id != OP(JUMP_FORWARD) || !jump(ops + h->tail)
            || ops[h->tail].target <= first || ops[h->tail].target > end
            || (join && join != ops[h->tail].target)) return 0;
        if (h->name)
        {
            if (!h->first || !py_k69_binding(s, c, h->first - 1, h->end, h->name)) return 0;
            binding = true;
        }
        else if (h->pop + 1 != h->tail) return 0;
        join = ops[h->tail].target;
    }
    if (!binding || !join) return 0;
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
        if (!inside && p->target >= first && p->target < join
            && !(pc + 1 == r->dispatch && p->raw.id == OP(JUMP_FORWARD) && p->target == first)) return 0;
        if (inside && (p->target < first || p->target > join
                || (p->raw.id == OP(JUMP_ABSOLUTE) && p->target > pc))) return 0;
    }
    return join;
}
bool py_k69_creation_prepare(py_source *s)
{
    if (s->root >= s->count || !legacy(s->codes + s->root)) return true;
    for (size_t i = 0; i < s->count; ++i)
    {
        if (!tick(s)) return false;
        py_code *c = s->codes + i;
        if (!legacy(c) || c->state != 2 || !c->exception_count || !c->view.metadata.free_count
            || c->parent >= s->count || c->print_declined) continue;
        py_code *parent = s->codes + c->parent;
        if (parent->state == 2 && !parent->print_declined) continue;
        if (!py_legacy_creation_closure(s, c, parent))
        {
            /* This body was already going to be refused by the printer. It
             * cannot own its implicit children's only publication route.
             * Keep the original instructions, analysis and admission flags;
             * discard only its structured-body claim. The established site
             * proof still re-admits both original parent and child. */
            c->state = 0;
            c->print_declined = true;
        }
    }
    return true;
}
