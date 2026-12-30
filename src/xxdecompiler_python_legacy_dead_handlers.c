/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
static bool spend(py_source *s, const py_code *c)
{
    if (!s->work) { py_reason(c->result, NULL, "legacy dead handler epilogue proof work limit"); return false; }
    --s->work;
    return true;
}
static bool reraiser(const py_code *c, uint32_t pc)
{
    const py_op *p = c->norm.ops + pc;
    return p->id == OP(RERAISE) && !p->arg && p->raw.id == (c->view.mode <= PY(8) ? OP(END_FINALLY) : OP(RERAISE));
}
static bool bare_header(const py_norm *n, uint32_t pc)
{
    return pc + 3 <= n->count && n->ops[pc].id == OP(POP_TOP) && n->ops[pc + 1].id == OP(POP_TOP)
        && n->ops[pc + 2].id == OP(POP_TOP);
}
static uint32_t header(py_source *s, py_code *c, uint32_t pc, uint32_t unwind)
{
    const py_norm *n = &c->norm;
    if (pc >= unwind) return PY_NO_INDEX;
    if (bare_header(n, pc)) return pc + 3;
    if (n->ops[pc].id != OP(COPY) || n->ops[pc].arg != 1) return PY_NO_INDEX;
    uint32_t match = pc + 1;
    while (match < unwind)
    {
        if (!spend(s, c)) return PY_NO_INDEX;
        const py_op *p = n->ops + match;
        if (p->id == OP(JUMP_IF_NOT_EXC_MATCH) || (p->raw.id == OP(COMPARE_OP) && p->raw_arg == 10)) break;
        if (p->flags & (PY_JUMP | PY_SETUP | PY_STOP)) return PY_NO_INDEX;
        ++match;
    }
    uint32_t branch = match;
    if (match >= unwind) return PY_NO_INDEX;
    if (n->ops[match].id != OP(JUMP_IF_NOT_EXC_MATCH))
    {
        branch = match + 1;
        if (branch >= unwind || n->ops[branch].id != OP(POP_JUMP_IF_FALSE)) return PY_NO_INDEX;
    }
    if (n->ops[branch].target != unwind || !bare_header(n, branch + 1)) return PY_NO_INDEX;
    return branch + 4;
}
static bool no_entry(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!spend(s, c)) return false;
        const py_op *p = c->norm.ops + j;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target >= first && p->target < end) return false;
    }
    return true;
}
/* An inner terminal try/finally leaves the enclosing try's normal
 * POP_BLOCK; JUMP_FORWARD epilogue physically behind the inner reraiser.
 * The outer handler starts immediately behind that jump and no ordinary
 * flow reaches the pair because the inner suite returned. */
bool py_legacy_finally_exit_epilogue(py_source *s, const py_code *c, const py_cfg *g,
    uint32_t first, uint32_t end)
{
    const py_norm *n = &c->norm;
    if ((c->view.mode == PY(8) || c->view.mode == PY(9)) && py_pending_finally(c))
    {
        /* Only the fallthrough cleanup and implicit None after two returns. */
        const uint32_t target = n->ops[0].target;
        if ((first >= target - (c->view.mode == PY(8) ? 2 : 5) && end <= target)
            || first >= n->count - 2) return true;
    }
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || first < 2 || first + 2 != end
        || end >= n->count || g->flow_reachable[g->block_at[first]]) return false;
    const py_op *pop = n->ops + first, *jump = n->ops + first + 1;
    if (pop->id != OP(POP_BLOCK) || !reraiser(c, first - 1)
        || (jump->raw.id != OP(JUMP_FORWARD) || (jump->flags & (PY_JUMP | PY_COND)) != PY_JUMP)
        || jump->target <= first + 1 || jump->target > n->count) return false;
    uint32_t inner = PY_NO_INDEX, outer = PY_NO_INDEX;
    for (uint32_t j = 0; j < first; ++j)
    {
        if (!spend(s, c)) return false;
        const py_op *setup = n->ops + j;
        if (setup->raw.id == OP(SETUP_FINALLY) && setup->target == first - 1) inner = j;
        else if ((setup->raw.id == OP(SETUP_FINALLY) || setup->raw.id == OP(SETUP_EXCEPT))
            && setup->target == first + 2) outer = j;
    }
    return inner != PY_NO_INDEX && outer != PY_NO_INDEX && outer < inner
        && no_entry(s, c, first, first + 2);
}

/* The old compiler emits a normal POP_EXCEPT/jump after a terminal raise,
 * and an unmatched END_FINALLY after even a bare handler. These exact dead
 * protocol operations have a source owner; arbitrary dead instructions do not. */
bool py_legacy_dead_handler_epilogues(py_source *s, py_code *c, const py_cfg *g)
{
    py_norm *n = &c->norm;
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !g->exception_count || py_legacy_cleanup_erased(n)) return true;
    for (uint32_t pc = 1; pc + 2 < n->count; ++pc)
    {
        if (!spend(s, c)) return false;
        py_op *p = n->ops + pc;
        if (p->id != OP(POP_EXCEPT) || g->flow_reachable[g->block_at[pc]] || !g->flow_reachable[g->block_at[pc - 1]]) continue;
        const py_op *raise = p - 1, *jump = p + 1;
        if (raise->id != OP(RAISE_VARARGS) || raise->arg > 2 || raise->restore_target == PY_NO_INDEX
            || jump->raw.id != OP(JUMP_FORWARD) || (jump->flags & (PY_JUMP | PY_COND)) != PY_JUMP
            || jump->target != pc + 3 || !reraiser(c, pc + 2)) continue;
        uint32_t first = header(s, c, raise->restore_target, pc + 2);
        if (first == PY_NO_INDEX || first > pc - 1) continue;
        bool straight = true;
        for (uint32_t j = first; j + 1 < pc; ++j)
        {
            if (!spend(s, c)) return false;
            if (n->ops[j].flags & (PY_JUMP | PY_SETUP | PY_STOP)) straight = false;
        }
        if (!straight || !no_entry(s, c, pc, pc + 2)) continue;
        p->restore_target = raise->restore_target;
        p->flags |= PY_LEGACY_DEAD;
        n->ops[pc + 1].flags |= PY_LEGACY_DEAD;
    }
    for (uint32_t pc = 2; pc + 1 < n->count; ++pc)
    {
        if (!spend(s, c)) return false;
        if (!reraiser(c, pc) || g->flow_reachable[g->block_at[pc]]) continue;
        const py_op *pop = n->ops + pc - 2, *jump = n->ops + pc - 1;
        uint32_t dispatch = pop->restore_target;
        if (pop->id != OP(POP_EXCEPT) || dispatch >= pc - 2 || !bare_header(n, dispatch)
            || jump->raw.id != OP(JUMP_FORWARD) || (jump->flags & (PY_JUMP | PY_COND)) != PY_JUMP
            || jump->target != pc + 1 || !no_entry(s, c, pc, pc + 1)) continue;
        if (!g->flow_reachable[g->block_at[pc - 2]] && !(pop->flags & PY_LEGACY_DEAD)) continue;
        n->ops[pc].flags |= PY_LEGACY_DEAD;
    }
    return !c->result->reason[0];
}
