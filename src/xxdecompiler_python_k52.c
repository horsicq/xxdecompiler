/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k52.h"
#include "xxdecompiler_python_cleanup.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
#define K52_TAIL_LIMIT 4096u

static bool spend(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool plain(const py_op *p)
{
    return !(p->flags & (PY_GEN_SKIP | PY_GEN_EXPR | PY_SETUP | PY_ASYNC_FOR)) && !p->gen_gap && !p->cleanup_gap
        && !p->cleanup_copy_gap;
}
static bool constant_return(const py_code *c, uint32_t pc, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    return pc + 1 < end && (ops[pc].id == OP(LOAD_CONST)
            || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && ops[pc].id == OP(LOAD_SMALL_INT)))
        && !(ops[pc].flags & (PY_JUMP | PY_COND | PY_STOP))
        && ops[pc + 1].id == OP(RETURN_VALUE) && !(ops[pc + 1].flags & (PY_JUMP | PY_COND))
        && plain(ops + pc) && plain(ops + pc + 1) && !c->exc_skip[pc] && !c->exc_skip[pc + 1];
}
static bool none_at(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return s->file && pc < c->norm.count && c->norm.ops[pc].id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
/* An entry of the try itself (not an enclosing one) covers pc. */
static bool piece_at(py_source *s, const py_code *c, const py_try_region *r, uint32_t pc)
{
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false; /* out of work: the caller refuses */
        const py_exception *e = c->exceptions + i;
        if (e->target == r->dispatch && !e->lasti && pc >= e->first && pc < e->end) return true;
    }
    return false;
}
uint32_t py_k52_try_tail(py_source *s, const py_code *c, const py_try_region *r, uint32_t protected_end,
    uint32_t normal_end, uint32_t *marker)
{
    const py_op *ops = c->norm.ops;
    *marker = PY_NO_INDEX;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !c->exc_skip || r->first >= protected_end || protected_end >= normal_end || normal_end > c->norm.count
        || normal_end > r->dispatch || normal_end - protected_end > K52_TAIL_LIMIT) return protected_end;
    uint32_t reach = protected_end;
    bool latch = false, joined = false;
    for (uint32_t pc = r->first; pc < protected_end; pc++)
    {
        if (!spend(s)) return protected_end;
        if (!(ops[pc].flags & PY_JUMP) || c->exc_skip[pc]) continue;
        if (ops[pc].target > reach && ops[pc].target < normal_end) reach = ops[pc].target;
        else if (ops[pc].target == normal_end) joined = true;
    }
    /* A jump to the end of the normal range itself is the join the
     * established recovery already knows, with the marker in front of it.
     * This proof is needed there only for exits it does not place: the
     * constant return of an arm, or the latch of a loop that ends the suite
     * in front of the join that out-of-line handlers share. */
    bool direct = reach == protected_end, run_marker = false;
    unsigned exits = 0;
    if (direct)
    {
        /* R3: a join on a NOP is a marker that the handlers share with the
         * suite; no source spells it. */
        if (!joined || (normal_end < c->norm.count && ops[normal_end].id == OP(NOP))) return protected_end;
        reach = normal_end;
    }
    /* R3: the compiler gives the end of the try suite (its POP_BLOCK) the
     * line of a lone predecessor and keeps it as a marker NOP; two or more
     * jumps into it leave it without a line and it disappears. */
    unsigned edges = 0;
    for (uint32_t pc = r->first; pc < protected_end; pc++)
    {
        if (!spend(s)) return protected_end;
        if ((ops[pc].flags & PY_JUMP) && !c->exc_skip[pc] && ops[pc].target == reach) ++edges;
    }
    for (uint32_t pc = protected_end; pc < reach; pc++)
    {
        if (!spend(s)) return protected_end;
        const py_op *p = ops + pc;
        if (c->exc_skip[pc] || !plain(p)) return protected_end;
        if (p->id == OP(NOP))
        {
            if (direct) return protected_end;
            run_marker = true;
            continue;
        }
        if (constant_return(c, pc, reach)) { ++pc; ++exits; continue; }
        /* The value of a returning arm is computed inside the protected range. */
        if (p->id == OP(RETURN_VALUE) && !(p->flags & (PY_JUMP | PY_COND))) { ++exits; continue; }
        if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->target >= r->first && p->target < protected_end)
        {
            latch = true;
            continue;
        }
        return protected_end;
    }
    if (latch && (!direct || normal_end == r->dispatch)) return protected_end;
    if (direct && !latch && !exits) return protected_end;
    if (direct && !latch && edges < 2) return protected_end;
    uint32_t end = reach, found = PY_NO_INDEX;
    if (reach < normal_end && ops[reach].id == OP(NOP) && plain(ops + reach) && !c->exc_skip[reach])
    {
        if (edges != 1) return protected_end;
        /* An explicit `return None` behind the marker is a source statement.
         * The exception recovery would drop it as the implicit exit. */
        if (reach + 3 <= normal_end && constant_return(c, reach + 1, normal_end) && none_at(s, c, reach + 1))
            return protected_end;
        found = reach;
        end = reach + 1;
    }
    else if (reach < normal_end && constant_return(c, reach, normal_end))
    {
        /* Without a marker the reached constant return is a statement of the
         * suite. Only a final `return None` can be the implicit exit that the
         * suite shares with its handlers: when no handler continues behind
         * the statement, both spellings compile to the same instructions. */
        bool implicit = reach + 2 == normal_end && normal_end == r->dispatch && none_at(s, c, reach);
        for (const exception_handler *h = r->handlers; implicit && h; h = h->following)
        {
            if (!spend(s)) return protected_end;
            if (h->end <= h->first || h->end > c->norm.count || !(ops[h->end - 1].flags & PY_STOP)) implicit = false;
        }
        if (!implicit) end = reach + 2;
    }
    /* 3.11 keeps the suite's exit jump either way; only its line differs.
     * A target inside a later piece of the suite (an else arm) is no end,
     * and a marker inside the run is the end that another arm falls into.
     * A NOP at the target that other machinery claimed is still a marker. */
    else if (!direct && edges < 2 && !run_marker && ops[reach].id != OP(NOP) && !piece_at(s, c, r, reach)
        && (ops[reach].flags & (PY_JUMP | PY_COND)) != PY_JUMP) return protected_end;
    /* Only the suite enters the run; a handler or an outer branch that joins
     * inside it would make these instructions a continuation, not exits. */
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return protected_end;
        if (pc >= r->first && pc < end) continue;
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP)) && ops[pc].target >= protected_end && ops[pc].target < end)
            return protected_end;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return protected_end;
        const py_exception *e = c->exceptions + i;
        bool touches = e->first < end && e->end > protected_end;
        bool target = e->target >= protected_end && e->target < end;
        if (target || (touches && (e->target == r->dispatch || e->first > r->first || e->end < end)))
            return protected_end;
    }
    *marker = found;
    return end;
}
/* The unwind epilogue `COPY 3; POP_EXCEPT; RERAISE 1` at pc. */
static bool unwind_at(const py_code *c, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    return pc + 3 <= c->norm.count && ops[pc].id == OP(COPY) && ops[pc].arg == 3 && ops[pc + 1].id == OP(POP_EXCEPT)
        && ops[pc + 2].id == OP(RERAISE) && ops[pc + 2].arg == 1;
}
uint32_t py_k52_with_nested_exit(py_source *s, const py_code *c, uint32_t body_first, uint32_t handler, uint32_t depth,
    size_t *cursor, uint32_t *dispatch)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || handler >= c->norm.count || c->exception_count > K52_TAIL_LIMIT) return PY_NO_INDEX;
    while (*cursor < c->exception_count)
    {
        const py_exception *x = c->exceptions + (*cursor)++;
        if (!spend(s)) return PY_NO_INDEX;
        if (x->lasti || x->target == handler || x->first < body_first || x->end >= handler || x->target >= handler
            || x->target <= x->first || x->depth != depth || ops[x->target].id != OP(PUSH_EXC_INFO)) continue;
        bool nested = false;
        for (size_t i = 0; i < c->exception_count && !nested; i++)
        {
            if (!spend(s)) return PY_NO_INDEX;
            const py_exception *inner = c->exceptions + i;
            if (!inner->lasti || inner->first != x->target || inner->depth != x->depth + 1 || !unwind_at(c, inner->target)) continue;
            for (size_t j = 0; j < c->exception_count; j++)
            {
                if (!spend(s)) return PY_NO_INDEX;
                const py_exception *outer = c->exceptions + j;
                if (outer->target == handler && outer->lasti && outer->depth == depth && outer->first <= inner->target
                    && outer->end >= inner->target + 3) nested = true;
            }
        }
        /* The try's protected range ends here: a later piece (the handler
         * island of an inner manager, a suspension island) would leave the
         * try recovery with a continuation behind the exit call. */
        for (size_t i = 0; i < c->exception_count && nested; i++)
        {
            if (!spend(s)) return PY_NO_INDEX;
            const py_exception *piece = c->exceptions + i;
            if (piece->target == x->target && !piece->lasti && piece->end > x->end) nested = false;
        }
        if (nested) { *dispatch = x->target; return x->end; }
    }
    return PY_NO_INDEX;
}
bool py_k52_with_final_exit(py_source *s, const py_code *c, uint32_t begin, uint32_t dispatch, uint32_t handler, uint32_t depth)
{
    if (begin >= dispatch || dispatch >= handler) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        const py_exception *e = c->exceptions + i;
        if (e->target == handler && e->lasti && e->depth == depth && e->end > begin && e->first < dispatch) return false;
    }
    return true;
}
bool py_k52_with_return_resume(py_source *s, const py_code *c, uint32_t first, uint32_t handler, uint32_t tail)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || first >= handler || tail <= handler || tail >= c->norm.count || c->exc_skip[tail] || !plain(ops + tail)) return false;
    /* The resumed statement is entered by the epilogue alone, or it is a
     * join that ordinary code behind the manager shares; nothing of the
     * manager's own suite may reach it. */
    for (uint32_t pc = first; pc < handler; pc++)
    {
        if (!spend(s)) return false;
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP)) && ops[pc].target == tail) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        if (c->exceptions[i].target == tail) return false;
    }
    return true;
}
bool py_k52_with_resume_jump(py_source *s, const py_code *c, uint32_t tail, uint32_t target)
{
    const py_op *ops = c->norm.ops;
    /* 3.11 lays blocks out in source order: a forward epilogue jump may join warm code. */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) return true;
    if (tail >= c->norm.count || target <= tail || target >= c->norm.count || !(ops[target - 1].flags & PY_STOP)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return false;
        if (pc != tail && (ops[pc].flags & (PY_JUMP | PY_SETUP))
            && (ops[pc].target == tail || (pc < target && ops[pc].target >= target))) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        if (c->exceptions[i].target == tail) return false;
    }
    return true;
}
bool py_k52_finally_resume(py_source *s, const py_code *c, const struct py_cleanup_region *r, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14) || r->with
        || !end || end >= r->dispatch || r->dispatch > c->norm.count || c->exception_count > K52_TAIL_LIMIT) return false;
    /* The handler of a nested try returns into the protected suite. */
    if ((ops[end - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP && !(ops[end - 1].flags & PY_GEN_SKIP))
    {
        uint32_t target = ops[end - 1].target;
        if (target < r->body_first || target >= r->dispatch) return false;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!spend(s)) return false;
            const py_exception *e = c->exceptions + i;
            if (e->target == r->dispatch && !e->lasti && e->depth == r->depth && target >= e->first && target < e->end)
                return true;
        }
        return false;
    }
    /* The protected range of a nested try begins here, behind its marker. */
    uint32_t first = end;
    if (ops[first].id == OP(NOP) && plain(ops + first) && first + 1 < r->dispatch) ++first;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        const py_exception *x = c->exceptions + i;
        if (x->first == first && x->depth == r->depth && x->target != r->dispatch
            && py_cleanup_nested_protection(s, c, r, x)) return true;
    }
    return false;
}
