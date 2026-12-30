/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_protected_flow.h"
#include "xxdecompiler_python_cleanup.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

bool py_protected_flow_uniform(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    const py_exception *transfer = NULL;
    if (first >= end || end > c->norm.count
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return false;
    if (!c->exception_count) return true;
    for (uint32_t pc = first; pc < end; pc++)
    {
        const py_exception *entry = NULL;
        const py_op *op = c->norm.ops + pc;
        if ((op->flags & (PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP))
            || (c->exc_skip && c->exc_skip[pc]) || op->id == OP(POP_BLOCK)
            || op->id == OP(POP_EXCEPT) || op->id == OP(PUSH_EXC_INFO)) return false;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (e->first <= pc && pc < e->end)
            {
                if (entry) return false;
                entry = e;
            }
            /* An exceptional entry into a reduced expression is an alternate
             * entry, even when no ordinary jump targets its interior. */
            if (e->target >= first && e->target < end) return false;
        }
        if (pc == first) transfer = entry;
        else if ((entry == NULL) != (transfer == NULL)
            || (entry && (entry->target != transfer->target || entry->depth != transfer->depth
                || entry->lasti != transfer->lasti || entry->handler_items != transfer->handler_items))) return false;
    }
    return true;
}

/* A table fragment may end at an ordinary control edge inside the same
 * protected suite. It is not necessarily a finally copy entrance. Only the
 * release's non-raising compiler edges can bridge such a gap; every route
 * must re-enter the identical protected transfer before an effect or exit. */
static bool internal_gap(py_source *s, const py_code *c, const py_exception *from,
    uint32_t pc, uint32_t *path, unsigned depth, unsigned *steps)
{
    if (!*steps || depth == 32 || pc >= c->norm.count || pc >= from->target) return false;
    --*steps;
    if (!s->work) return false;
    --s->work;
    for (unsigned i = 0; i < depth; i++) if (path[i] == pc) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->first <= pc && pc < e->end)
            return e->target == from->target && e->depth == from->depth
                && e->lasti == from->lasti && e->handler_items == from->handler_items;
    }
    if (c->norm.generator || (c->exc_skip && c->exc_skip[pc])) return false;
    const py_op *op = c->norm.ops + pc;
    path[depth] = pc;
    if (op->id == OP(NOP)) return internal_gap(s, c, from, pc + 1, path, depth + 1, steps);
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) return false;
    if ((op->flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && (op->id == OP(JUMP_FORWARD) || op->id == OP(JUMP_BACKWARD)))
        return internal_gap(s, c, from, op->target, path, depth + 1, steps);
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && (op->flags & PY_POP)
        && (op->id == OP(POP_JUMP_IF_FALSE) || op->id == OP(POP_JUMP_IF_TRUE)
            || op->id == OP(POP_JUMP_IF_NONE) || op->id == OP(POP_JUMP_IF_NOT_NONE)))
    {
        xxbyte_python_stack_info fall, taken;
        if (xxbyte_python_stack_effect(c->view.mode, &op->raw, 0, &fall) != XXBYTE_STATUS_OK
            || xxbyte_python_stack_effect(c->view.mode, &op->raw, 1, &taken) != XXBYTE_STATUS_OK
            || fall.net != -1 || taken.net != -1 || fall.minimum_depth != 1 || taken.minimum_depth != 1) return false;
        return internal_gap(s, c, from, pc + 1, path, depth + 1, steps)
            && internal_gap(s, c, from, op->target, path, depth + 1, steps);
    }
    return false;
}

bool py_protected_flow_internal(py_source *s, const py_code *c, const py_exception *from, uint32_t pc)
{
    uint32_t path[32];
    unsigned steps = 64;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !from || !c->exception_count) return false;
    /* Normalizing a 3.14 NOT_TAKEN marker can leave adjacent table
     * ranges at a conditional fallthrough. For generators internal_gap
     * must match the next transfer directly, without crossing a gap. */
    if (c->norm.generator && (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !pc || pc >= c->norm.count
        || pc != from->end || !(c->norm.ops[pc - 1].flags & PY_COND))) return false;
    return internal_gap(s, c, from, pc, path, 0, &steps);
}


/* An inlined comprehension restores its saved locals before reraising
 * into the enclosing with. Its filter branches may be outside the table,
 * but both outcomes must re-enter the same restoration region. The
 * comprehension pass still verifies the saved locals and both restores. */
static bool manager_filter(py_source *s, const py_code *c,
    const struct py_cleanup_region *r, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    uint32_t back = ops[pc].id == OP(JUMP_BACKWARD) ? pc : pc + 1;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || back <= r->body_first || back + 1 >= r->body_end
        || ops[back].id != OP(JUMP_BACKWARD) || ops[back].target < r->body_first || ops[back].target >= back - 1
        || ops[ops[back].target].id != OP(FOR_ITER)
        || (ops[back - 1].id != OP(POP_JUMP_IF_TRUE) && ops[back - 1].id != OP(POP_JUMP_IF_FALSE))
        || ops[back - 1].target != back + 1) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *inner = c->exceptions + i;
        if (inner->first > ops[back].target || inner->end <= ops[back].target) continue;
        uint32_t handler = inner->target;
        if (inner->lasti || inner->depth <= r->depth + 1 || handler <= back + 1
            || handler >= r->dispatch || r->dispatch - handler < 5
            || ops[handler].id != OP(SWAP) || ops[handler].arg != 2 || ops[handler + 1].id != OP(POP_TOP)
            || ops[handler + 2].id != OP(SWAP) || ops[handler + 2].arg != inner->depth - r->depth) return false;
        for (size_t j = 0; j < c->exception_count; j++)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *outer = c->exceptions + j;
            if (outer->target == r->dispatch && outer->depth == r->depth && outer->lasti
                && outer->first <= handler && handler < outer->end
                && outer->end - handler >= inner->depth - r->depth + 3)
                return py_protected_flow_internal(s, c, inner, back - 1)
                    && py_protected_flow_internal(s, c, inner, back)
                    && py_protected_flow_internal(s, c, inner, back + 1);
        }
        return false;
    }
    return false;
}

bool py_protected_flow_manager(py_source *s, const py_code *c,
    const struct py_cleanup_region *r, uint32_t pc)
{
    if (!r->with || r->asynchronous || pc < r->body_first || pc >= r->body_end) return false;
    if (manager_filter(s, c, r, pc)) return true;
    /* A lasti gap is compiler machinery only at a rotated while latch.
     * An arbitrary uncovered forward edge changes the emitted table. */
    const py_op *ops = c->norm.ops;
    if (ops[pc].id == OP(JUMP_FORWARD)) return false;
    if (ops[pc].id == OP(JUMP_BACKWARD))
    {
        uint32_t header = ops[pc].target;
        if (!pc || !header || header >= pc
            || (ops[pc - 1].id != OP(POP_JUMP_IF_FALSE) && ops[pc - 1].id != OP(POP_JUMP_IF_TRUE))
            || ops[pc - 1].target != pc + 1 || ops[header - 1].id != ops[pc - 1].id
            || ops[header - 1].target != pc + 1) return false;
        uint32_t a = header - 1, b = pc - 1, count = 0;
        while (a > r->body_first && b > header && count < 32)
        {
            const py_op *x = ops + a - 1, *y = ops + b - 1;
            if (!s->work) return false;
            --s->work;
            if (x->id != y->id || x->arg != y->arg || x->flags != y->flags
                || x->raw_opcode != y->raw_opcode || x->raw_arg != y->raw_arg
                || (x->flags & (PY_JUMP | PY_STOP | PY_GEN_SKIP))) break;
            --a; --b; ++count;
        }
        if (!count || (count == 1 && ops[a].id == OP(TO_BOOL))) return false;
    }
    else if (ops[pc].id != OP(NOP))
    {
        if ((c->view.mode != XXBYTE_PYTHON_MODE(3, 13) && c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) || !pc
            || ops[pc].id != OP(POP_JUMP_IF_FALSE) || ops[pc].target <= pc
            || (ops[pc - 1].id != OP(TO_BOOL) && ops[pc - 1].id != OP(IS_OP)
                && ops[pc - 1].id != OP(CONTAINS_OP)
                && !(ops[pc - 1].id == OP(COMPARE_OP) && (ops[pc - 1].flags & PY_BOOL)))) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->target == r->dispatch && e->depth == r->depth && e->lasti
            && e->first >= r->body_first && e->end <= pc)
            return py_protected_flow_internal(s, c, e, pc);
    }
    return false;
}

bool py_protected_flow_loop(py_source *s, const py_code *c, uint32_t first, uint32_t end,
    uint32_t last, uint32_t stub, uint32_t header)
{
    const py_exception *transfer = NULL;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)
        || first >= last || last >= end || end > c->norm.count || header >= first
        || c->norm.ops[header].id != OP(FOR_ITER)) return false;
    if (!py_protected_flow_uniform(s, c, first, last)) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->exceptions[i].first <= first && first < c->exceptions[i].end) transfer = c->exceptions + i;
    }
    if (!transfer) return false;
    if (stub != PY_NO_INDEX && (stub != last + 1 || stub + 1 >= end
            || c->norm.ops[last].id != OP(POP_JUMP_IF_TRUE)
            || c->norm.ops[last].target != stub + 1
            || c->norm.ops[stub].id != OP(JUMP_BACKWARD)
            || c->norm.ops[stub].target != header)) return false;
    if (c->norm.ops[end - 1].id != OP(JUMP_BACKWARD)
        || c->norm.ops[end - 1].target != header) return false;
    /* The body is recovered recursively, including its own protected regions.
     * Only this decision and its two concrete latch edges are factored here. */
    for (unsigned edge = 0; edge < 3; edge++)
    {
        uint32_t pc = edge == 0 ? last : edge == 1 ? stub : end - 1;
        if (pc == PY_NO_INDEX) continue;
        const py_exception *entry = NULL;
        const py_op *op = c->norm.ops + pc;
        if ((op->flags & (PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP | PY_STOP))
            || (c->exc_skip && c->exc_skip[pc]) || op->id == OP(POP_BLOCK)
            || op->id == OP(POP_EXCEPT) || op->id == OP(PUSH_EXC_INFO)) return false;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (e->first <= pc && pc < e->end)
            {
                if (entry) return false;
                entry = e;
            }
            if (e->target >= first && e->target < end) return false;
        }
        if (entry)
        {
            if (entry->target != transfer->target || entry->depth != transfer->depth
                || entry->lasti != transfer->lasti || entry->handler_items != transfer->handler_items) return false;
        }
        else if ((pc != end - 1 && pc != stub && !(pc == last && stub != PY_NO_INDEX))
            || !py_protected_flow_internal(s, c, transfer, pc)) return false;
    }
    return true;
}
