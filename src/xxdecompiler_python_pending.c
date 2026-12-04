/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_releases.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

/* K47: 3.12 and 3.13 spell one source load of a local as LOAD_FAST where the
 * compiler proved it bound and as LOAD_FAST_CHECK where it did not (the
 * exceptional copy of a finally suite), and 3.13 fuses adjacent plain loads
 * into one instruction. Both are the same source effect. */
static bool local_load(const py_op *p)
{
    return p->id == XXBYTE_PYTHON_ID_LOAD_FAST || p->id == XXBYTE_PYTHON_ID_LOAD_FAST_CHECK;
}
bool py_cleanup_effect_equal(const py_op *a, const py_op *b)
{
    if (local_load(a) && local_load(b) && a->raw.id != XXBYTE_PYTHON_ID_LOAD_FAST_AND_CLEAR
        && b->raw.id != XXBYTE_PYTHON_ID_LOAD_FAST_AND_CLEAR
        && (a->id != b->id || ((a->flags ^ b->flags) & PY_RELEASE_SPLIT)))
        return a->arg == b->arg && !((a->flags ^ b->flags) & ~(uint32_t)PY_RELEASE_SPLIT)
            && !(a->flags & (PY_JUMP | PY_SETUP | PY_GEN_SKIP));
    if (a->id != b->id || a->flags != b->flags) return false;
    /* Suspension plumbing is already checked by the generator protocol.
     * Only its relative jump operand can differ between equal copies. */
    if ((a->flags & (PY_GEN_SKIP | PY_JUMP)) == (PY_GEN_SKIP | PY_JUMP)) return true;
    return a->arg == b->arg && !(a->flags & (PY_JUMP | PY_SETUP));
}

bool py_cleanup_effect_boundary(const py_op *p)
{
    return !(p->flags & PY_GEN_SKIP) && (p->flags & (PY_JUMP | PY_SETUP | PY_STOP));
}

bool py_cleanup_suspension_only(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (first >= end || end > c->norm.count) return false;
    for (uint32_t pc = first; pc < end; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (!(c->norm.ops[pc].flags & PY_GEN_SKIP)) return false;
    }
    return true;
}

bool py_cleanup_protected_resume(py_source *s, const py_code *c, const struct py_cleanup_region *r, uint32_t end)
{
    uint32_t pc = end;
    while (pc < r->dispatch && (c->norm.ops[pc].flags & PY_GEN_SKIP))
    {
        if (!s->work) return false;
        --s->work;
        ++pc;
    }
    if (pc == end || pc >= r->dispatch) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->target == r->dispatch && !e->lasti && e->depth == r->depth && pc >= e->first && pc < e->end) return true;
    }
    return false;
}

bool py_cleanup_match_suite(py_source *s, const py_code *c, uint32_t first, uint32_t end,
    uint32_t candidate, uint32_t limit, uint32_t *tail)
{
    if (first >= end || end > c->norm.count || candidate >= limit || limit > c->norm.count) return false;
    bool effect = false;
    for (uint32_t pc = first; pc < end; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->norm.ops[pc].flags & PY_GEN_SKIP) continue;
        while (candidate < limit && (c->norm.ops[candidate].flags & PY_GEN_SKIP))
        {
            if (!s->work) return false;
            --s->work;
            ++candidate;
        }
        if (candidate >= limit || !py_cleanup_effect_equal(c->norm.ops + pc, c->norm.ops + candidate)) return false;
        effect = true;
        ++candidate;
    }
    if (!effect) return false;
    while (candidate < limit && (c->norm.ops[candidate].flags & PY_GEN_SKIP))
    {
        if (!s->work) return false;
        --s->work;
        ++candidate;
    }
    *tail = candidate;
    return true;
}

static bool protected_return_join(py_source *s, const py_code *c, uint32_t pc)
{
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        bool cloned = false, enclosed = false;
        if (!r->with) continue;
        for (const cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (!s->work) return true;
            --s->work;
            if (pc + 3 > m->first && pc < m->end) cloned = true;
        }
        if (!cloned) continue;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            if (!s->work) return true;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (!e->lasti && r->first >= e->first && r->first < e->end && !py_cleanup_target(c, e->target)) enclosed = true;
        }
        if (!enclosed) continue;
        for (uint32_t edge = 0; edge < r->first; edge++)
        {
            if (!s->work) return true;
            --s->work;
            if ((c->norm.ops[edge].flags & PY_COND) && c->norm.ops[edge].target >= pc + 3) return true;
        }
    }
    return false;
}

bool py_cleanup_ordinary_returns(py_source *s, const py_code *c, uint32_t pc)
{
    if (pc >= c->norm.count || c->norm.count - pc < 3) return false;
    /* A cloned terminal in a protected arm can require an else header to
     * retain exception coverage. Leave that join to handler composition. */
    if (protected_return_join(s, c, pc)) return false;
    /* A return already mapped to a proven copy is not a second source exit. */
    if (c->exc_skip[pc] || c->exc_skip[pc + 2]) return true;
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if ((pc + 3 > r->first && pc < r->body_end)
            || (pc + 3 > r->dispatch && pc < r->handler_end)) return false;
        for (const cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (!s->work) return false;
            --s->work;
            if (pc + 3 > m->first && pc < m->end) return false;
        }
    }
    return true;
}

uint32_t py_cleanup_loop_resume(const py_code *c, uint32_t first, uint32_t pc)
{
    uint32_t seen[4];
    for (unsigned step = 0; step < 4; step++)
    {
        if (pc >= c->norm.count || (c->norm.ops[pc].flags & (PY_JUMP | PY_COND)) != PY_JUMP) return PY_NO_INDEX;
        for (unsigned i = 0; i < step; i++) if (seen[i] == pc) return PY_NO_INDEX;
        seen[step] = pc;
        uint32_t target = c->norm.ops[pc].target;
        if (target < first) return pc;
        pc = target;
    }
    return PY_NO_INDEX;
}

bool py_cleanup_shared_backedge(py_source *s, const py_code *c, uint32_t first, uint32_t normal, uint32_t suppressed)
{
    /* Handler continuations belong to exception/loop composition. Do not
     * infer their provenance from an otherwise matching with backedge. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (first >= e->first && first < e->end && !py_cleanup_target(c, e->target)) return false;
    }
    uint32_t a_pc = py_cleanup_loop_resume(c, first, normal), b_pc = py_cleanup_loop_resume(c, first, suppressed);
    if (a_pc == PY_NO_INDEX || b_pc == PY_NO_INDEX) return false;
    const py_op *a = c->norm.ops + a_pc, *b = c->norm.ops + b_pc;
    if (a->target != b->target) return false;
    if (!c->block_at || !c->loops || !c->dominators || c->block_count > XDC_GRAPH_MAX_BLOCKS) return false;
    uint32_t head = c->block_at[a->target], tail = c->block_at[normal];
    if (head >= c->block_count || tail >= c->block_count) return false;
    /* A backward address alone is insufficient: this must be the same
     * natural-loop backedge that the graph proved by dominance. */
    return c->dominators[(size_t)tail * c->block_count + head]
        && c->loops[(size_t)head * c->block_count + tail];
}

bool py_cleanup_completed_backedge(py_source *s, const py_code *c, const struct py_cleanup_region *r, uint32_t pc)
{
    if (!r->with || !py_cleanup_shared_backedge(s, c, r->first, r->normal_tail, pc)) return false;
    for (const cleanup_copy *m = r->copies; m; m = m->next)
    {
        if (!s->work) return false;
        --s->work;
        if (m->source == r->first && m->end == pc && m->first >= r->body_first)
            return true;
    }
    return false;
}

static bool none(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object value;
    xxbyte_python_object_desc d;
    return pc < c->norm.count && c->norm.ops[pc].id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &value) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, value, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}

bool py_cleanup_with_copy(py_source *s, const py_code *c, const struct py_cleanup_region *r, uint32_t pc, uint32_t *end)
{
    const py_op *ops = c->norm.ops;
    bool legacy = c->view.mode < XXBYTE_PYTHON_MODE(3, 11);
    if (pc >= r->dispatch || r->dispatch > c->norm.count) return false;
    if (ops[pc].id == OP(NOP)) ++pc;
    if (legacy)
    {
        if (pc >= r->dispatch || ops[pc++].id != OP(POP_BLOCK)) return false;
    }
    pc += py314_with_swaps(c, pc, r->dispatch);
    if (pc >= r->dispatch || !none(s, c, pc) || r->dispatch - pc < 5) return false;
    if (legacy)
    {
        if (ops[pc + 1].id != OP(COPY) || ops[pc + 1].arg != 1
            || ops[pc + 2].id != OP(COPY) || ops[pc + 2].arg != 1
            || ops[pc + 3].raw.id != OP(CALL_FUNCTION) || ops[pc + 3].raw_arg != 3) return false;
        pc += 4;
    }
    else
    {
        if (!none(s, c, pc + 1) || !none(s, c, pc + 2)) return false;
        pc += 3;
        if (pc < r->dispatch && ops[pc].id == OP(PRECALL) && ops[pc].arg == 2) ++pc;
        if (pc >= r->dispatch || ops[pc].id != OP(CALL) || ops[pc++].arg != py314_with_exit_arg(c)) return false;
    }
    if (r->asynchronous)
    {
        if (pc >= r->dispatch || ops[pc].id != OP(GET_AWAITABLE) || (!legacy && ops[pc].arg != 2)
            || !(ops[pc].flags & PY_GEN_EXPR)) return false;
        ++pc;
        while (pc < r->dispatch && (ops[pc].flags & PY_GEN_SKIP))
        {
            if (!s->work) return false;
            --s->work;
            ++pc;
        }
    }
    if (pc >= r->dispatch || ops[pc++].id != OP(POP_TOP)) return false;
    *end = pc;
    return true;
}

static uint32_t parent_exit(py_source *s, const py_code *c, const struct py_cleanup_region *inner, uint32_t pc)
{
    for (unsigned level = 0; level < 64; level++)
    {
        uint32_t next = pc;
        for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        {
            if (!r->with || r == inner || r->first >= inner->first || r->body_end <= inner->first) continue;
            for (const cleanup_copy *m = r->copies; m; m = m->next)
            {
                if (!s->work) return PY_NO_INDEX;
                --s->work;
                if (m->source == r->first && m->first == pc && m->end > pc && m->pending != EXIT_EXCEPTION)
                {
                    if (next != pc && next != m->end) return PY_NO_INDEX;
                    next = m->end;
                }
            }
        }
        if (next == pc) return pc;
        pc = next;
    }
    return PY_NO_INDEX;
}

bool py_cleanup_parent_return(py_source *s, const py_code *c, const struct py_cleanup_region *r,
    uint32_t normal, uint32_t suppressed, uint32_t *ret, uint32_t *after)
{
    uint32_t a = parent_exit(s, c, r, normal), b = suppressed;
    if (a == normal || a >= c->norm.count || c->norm.ops[a].id != OP(RETURN_VALUE)) return false;
    if (b < c->norm.count && (c->norm.ops[b].flags & (PY_JUMP | PY_COND)) == PY_JUMP) b = c->norm.ops[b].target;
    if (b < c->norm.count && c->norm.ops[b].id == OP(NOP)) ++b;
    uint32_t source_resume = b;
    b = parent_exit(s, c, r, b);
    if (b == source_resume || !none(s, c, b) || b + 1 >= c->norm.count || c->norm.ops[b + 1].id != OP(RETURN_VALUE)) return false;
    *ret = a;
    *after = source_resume;
    return true;
}

bool py_cleanup_group_header(py_source *s, const py_code *c, const struct py_cleanup_region *r, py_stmt *st)
{
    if (!r->with || !st->body || st->body->next || st->body->kind != PS_WITH) return true;
    for (const struct py_cleanup_region *inner = c->cleanups; inner; inner = inner->next)
    {
        if (!s->work) return false;
        --s->work;
        if (!inner->parent_return || inner->first >= c->norm.count
            || c->owners[inner->first] != st->body->identity) continue;
        /* Separate headers leave a marker at the inner suppression join.
         * Its checked presence, rather than mutable line metadata, decides
         * which syntax preserves the compiler's cleanup layout. */
        if (inner->group_parent)
        {
            if ((st->flags ^ st->body->flags) & 1)
            {
                py_reason(c->result, c->norm.ops + inner->first, "mixed context-manager return lacks a separate header marker");
                return false;
            }
            st->flags |= 2;
        }
    }
    return true;
}

bool py_cleanup_nested_protection(py_source *s, const py_code *c, const struct py_cleanup_region *r, const py_exception *body)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || body->lasti || body->target >= r->dispatch
        || body->first < r->body_first || body->end >= r->dispatch
        || c->norm.ops[body->target].id != OP(PUSH_EXC_INFO)) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *handler = c->exceptions + i;
        if (!handler->lasti || handler->first != body->target || handler->target + 3 > c->norm.count) continue;
        const py_op *unwind = c->norm.ops + handler->target;
        if (unwind[0].id != OP(COPY) || unwind[0].arg != 3 || unwind[1].id != OP(POP_EXCEPT)
            || unwind[2].id != OP(RERAISE) || unwind[2].arg != 1) continue;
        for (size_t j = 0; j < c->exception_count; j++)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *outer = c->exceptions + j;
            if (outer->target == r->dispatch && !outer->lasti && outer->depth == r->depth
                && outer->first <= handler->target && outer->end >= handler->target + 3) return true;
        }
    }
    return false;
}

bool py_cleanup_cloned_loop_return(py_source *s, const py_code *c, const struct py_cleanup_region *r, uint32_t pc)
{
    uint32_t back = py_cleanup_loop_resume(c, r->first, r->normal_tail);
    if (back == PY_NO_INDEX || pc >= c->norm.count || c->norm.ops[pc].id != OP(POP_TOP)) return false;
    uint32_t head = c->norm.ops[back].target;
    if (head >= c->norm.count || c->norm.ops[head].id != OP(FOR_ITER)) return false;
    uint32_t exit = c->norm.ops[head].target;
    if (exit < c->norm.count && c->norm.ops[exit].id == OP(END_FOR))
    {
        ++exit;
        if (exit < c->norm.count && c->norm.ops[exit].id == OP(POP_TOP)) ++exit;
    }
    ++pc;
    while (pc < r->body_end && exit < c->norm.count)
    {
        if (!s->work) return false;
        --s->work;
        if (!py_cleanup_effect_equal(c->norm.ops + pc, c->norm.ops + exit)) return false;
        if (c->norm.ops[pc].id == OP(RETURN_VALUE)) return true;
        if (c->norm.ops[pc].flags & PY_STOP) return false;
        ++pc;
        ++exit;
    }
    return false;
}

bool py_cleanup_terminal_raise(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (first >= end || end > c->norm.count) return false;
    const py_op *last = NULL;
    for (uint32_t pc = first; pc < end; pc++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & PY_GEN_SKIP) || c->exc_skip[pc]) continue;
        if ((p->flags & PY_JUMP) && (p->target < first || p->target >= end)) return false;
        if ((p->flags & PY_STOP) && p->id != OP(RAISE_VARARGS) && !(p->id == OP(RERAISE) && !p->arg)) return false;
        last = p;
    }
    return last && (last->id == OP(RAISE_VARARGS) || (last->id == OP(RERAISE) && !last->arg));
}
