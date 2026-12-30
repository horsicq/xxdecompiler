/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_latch.h"
#include "xxdecompiler_python_legacy_protected.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
uint32_t py_legacy_latch_target(const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end)
{
    if (!loop || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || (c->exception_count && !py_legacy_protected_uniform(c, pc, loop->latch))
        || c->genexpr || pc >= c->norm.count) return PY_NO_INDEX;
    const py_op *p = c->norm.ops + pc;
    /* Only the two plain test jumps are threaded this way; a value-keeping
     * jump has another stack depth at the header. */
    if (p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) return PY_NO_INDEX;
    if ((loop->form != 1 && loop->form != 2) || p->target != loop->header || p->target > pc
        || loop->latch == PY_NO_INDEX || loop->latch >= c->norm.count || loop->latch <= pc + 1) return PY_NO_INDEX;
    /* An explicit continue can be the last instruction of the outer
     * arm. The peephole pass threads a nested test through it to the
     * loop header. End the inner suite before this shared jump. */
    if (!c->exception_count && end < loop->latch && end > pc + 2)
    {
        const py_op *tail = c->norm.ops + end - 1;
        if (tail->raw.id == OP(JUMP_ABSOLUTE) && tail->target == loop->header
            && (tail->flags & (PY_JUMP | PY_COND | PY_GEN_SKIP | PY_SETUP)) == PY_JUMP)
            return end - 1;
    }
    if (c->norm.generator || loop->latch > end) return PY_NO_INDEX;
    const py_op *latch = c->norm.ops + loop->latch;
    if ((latch->flags & (PY_JUMP | PY_COND)) != PY_JUMP || latch->target != loop->header
        || (latch->flags & (PY_GEN_SKIP | PY_SETUP))) return PY_NO_INDEX;
    return loop->latch;
}
/* Where a chain of plain unconditional jumps finally leads. The peephole pass
 * threads one hop per instruction, so equal continuations can be spelled
 * with different intermediate targets. */
static uint32_t final_target(const py_code *c, uint32_t pc)
{
    for (unsigned hops = 0; hops < 16 && pc < c->norm.count; hops++)
    {
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_COND)) != PY_JUMP || (p->flags & (PY_GEN_SKIP | PY_SETUP)) || p->target == pc) break;
        pc = p->target;
    }
    return pc;
}
uint32_t py_legacy_join_target(const py_code *c, uint32_t pc, uint32_t end)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || (c->exception_count && !py_legacy_protected_uniform(c, pc, end))
        || c->genexpr || c->norm.generator || pc >= end || end >= c->norm.count) return PY_NO_INDEX;
    const py_op *p = c->norm.ops + pc, *skip = c->norm.ops + end;
    if (p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) return PY_NO_INDEX;
    if (p->target <= end || p->target >= c->norm.count || (skip->flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || (skip->flags & (PY_GEN_SKIP | PY_SETUP)) || final_target(c, skip->target) != final_target(c, p->target)) return PY_NO_INDEX;
    return end;
}
bool py_legacy_threaded_join(py_source *s, const py_code *c, uint32_t first, uint32_t join)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool reached = false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9) 
        || (c->exception_count && !py_legacy_protected_uniform(c, first, join))
        || first >= join || join >= c->norm.count || !c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS) return false;
    const py_op *skip = c->norm.ops + join;
    if ((skip->flags & (PY_JUMP | PY_COND)) != PY_JUMP || (skip->flags & (PY_GEN_SKIP | PY_SETUP))) return false;
    uint32_t through = final_target(c, skip->target);
    queue[tail++] = c->block_at[first];
    seen[queue[0]] = 1;
    while (head < tail)
    {
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!s->work || !next) return false;
        --s->work;
        const py_op *op = c->norm.ops + next - 1;
        if (op->flags & PY_STOP)
        {
            if (op->id != OP(RETURN_VALUE) && op->id != OP(RAISE_VARARGS)) return false;
            continue;
        }
        uint32_t successors[2] = {next, PY_NO_INDEX};
        if (op->flags & PY_JUMP)
        {
            successors[0] = op->target;
            if (op->flags & PY_COND) successors[1] = next;
        }
        for (unsigned i = 0; i < 2; ++i)
        {
            uint32_t pc = successors[i];
            if (pc == PY_NO_INDEX) continue;
            /* The jump at `join` and its own target are one continuation. */
            if (pc == join || (pc < c->norm.count && final_target(c, pc) == through)) { reached = true; continue; }
            if (pc < first || pc > join) return false;
            uint32_t target = c->block_at[pc];
            if (!seen[target])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[target] = 1; queue[tail++] = target;
            }
        }
    }
    return reached;
}
bool py_legacy_else_latch(const py_code *c, const struct py_loop *loop, uint32_t body, uint32_t tail, uint32_t target, uint32_t end)
{
    if (!loop || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || (c->exception_count && !py_legacy_protected_uniform(c, body, loop->latch))
        || c->genexpr || c->norm.generator || (loop->form != 1 && loop->form != 2)
        || body >= tail || tail + 1 != target || loop->latch == PY_NO_INDEX || loop->latch <= target
        || loop->latch > end || loop->latch >= c->norm.count) return false;
    const py_op *skip = c->norm.ops + tail, *latch = c->norm.ops + loop->latch;
    if ((skip->flags & (PY_JUMP | PY_COND)) != PY_JUMP || skip->target != loop->header || (skip->flags & (PY_GEN_SKIP | PY_SETUP))
        || (latch->flags & (PY_JUMP | PY_COND)) != PY_JUMP || latch->target != loop->header
        || (latch->flags & (PY_GEN_SKIP | PY_SETUP))) return false;
    for (uint32_t pc = body; pc < tail; pc++)
    {
        const py_op *p = c->norm.ops + pc;
        if ((p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)) && p->target == loop->latch) return true;
    }
    return false;
}
bool py_legacy_empty_if(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 10)
        && !c->exception_count && !c->genexpr && !c->norm.generator;
}
bool py_legacy_guard_statement(py_source *s, py_code *c, py_expr *test, py_stmt_kind kind)
{
    /* Built here, not in the recursive range recovery: its frame must not
     * grow by another code-sized local. */
    py_stmt *branch = py_add_stmt(s, c, PS_IF, test, NULL);
    if (!branch) return false;
    py_code nothing = *c;
    nothing.first = nothing.last = NULL;
    if (!py_add_stmt(s, &nothing, kind, NULL, NULL)) return false;
    branch->body = nothing.first;
    return true;
}
uint32_t py_legacy_threaded_target(const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end)
{
    uint32_t target = py_legacy_latch_target(c, loop, pc, end);
    return target != PY_NO_INDEX ? target : py_legacy_join_target(c, pc, end);
}
