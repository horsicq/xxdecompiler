/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k75.h"
#include "xxdecompiler_python_legacy_while.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_k83.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool plain_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
bool py_k75_dead_latch(py_source *s, const py_code *c, const py_cfg *g, uint32_t latch)
{
    if (!s->work || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || g->exception_count || !latch || latch + 1 >= c->norm.count) return false;
    --s->work;
    const py_op *ops = c->norm.ops, *jump = ops + latch, *before = ops + latch - 1;
    if (!plain_jump(jump) || jump->raw.id != OP(JUMP_ABSOLUTE) || jump->target >= latch) return false;
    /* The latch block is that one instruction and nothing reaches it. */
    uint32_t block = g->block_at[latch];
    if (g->flow_reachable[block] || g->blocks[block].first != latch || g->blocks[block].end != latch + 1) return false;
    if (before->id != OP(RETURN_VALUE) && before->id != OP(RAISE_VARARGS) && !plain_jump(before)) return false;
    /* A for loop: the latch is the instruction just before the FOR_ITER
     * exit and returns to that reachable FOR_ITER. */
    const py_op *header = ops + jump->target;
    /* I11: the peephole pass threads every jump, inaccessible or not, that
     * names an unconditional jump; such a latch was edited. */
    if (plain_jump(header) && (header->raw.id == OP(JUMP_ABSOLUTE) || header->raw.id == OP(JUMP_FORWARD))) return false;
    if (header->id == OP(FOR_ITER))
        return ((!(header->flags & PY_ASYNC_FOR) && header->target == latch + 1) || py_k83_async_latch(s, c, jump->target, latch)) /* K83 */
            && g->flow_reachable[g->block_at[jump->target]] && g->blocks[g->block_at[jump->target]].first == jump->target;
    /* 3.8 and 3.9 keep no loop block: the header is the latch target, which
     * must itself be reachable; py_k75_dead_header names it for recovery. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 8))
        return g->flow_reachable[g->block_at[jump->target]] && g->blocks[g->block_at[jump->target]].first == jump->target;
    /* SETUP_LOOP before the header, targeting the instruction after the
     * inaccessible POP_BLOCK that follows the latch (no else suite). */
    if (!py_legacy_infinite_anchor(c, latch + 1)) return false;
    uint32_t pop_block = g->block_at[latch + 1];
    return !g->flow_reachable[pop_block] && g->blocks[pop_block].first == latch + 1;
}
bool py_k75_dead_header(py_source *s, const py_code *c, uint32_t pc, uint32_t end)
{
    /* A dead backedge needs a separate unreachable block. */
    if (c->block_count == 1) return false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9) || end > c->norm.count) return false;
    for (uint32_t j = pc + 1; j < end; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if (plain_jump(p) && p->raw.id == OP(JUMP_ABSOLUTE) && p->target == pc && (p->flags & PY_LEGACY_DEAD)) return true;
    }
    return false;
}
bool py_k75_for_latch(py_source *s, const py_code *c, uint32_t header)
{
    const py_op *ops = c->norm.ops;
    if (!s->work) return false;
    if (py_k83_async_latch(s, c, header, PY_NO_INDEX)) return true; /* K83 */
    if (!s->work || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || c->exception_count || header >= c->norm.count || ops[header].id != OP(FOR_ITER)
        || (ops[header].flags & PY_ASYNC_FOR) || ops[header].target < header + 3 || ops[header].target > c->norm.count) return false;
    --s->work;
    const py_op *latch = ops + ops[header].target - 1;
    return plain_jump(latch) && latch->raw.id == OP(JUMP_ABSOLUTE) && latch->target == header && (latch->flags & PY_LEGACY_DEAD);
}
bool py_k75_leading_loop(py_source *s, const py_code *c, uint32_t first)
{
    (void)s;
    /* py_legacy_loops admitted this block (PY_LEGACY_LOOP): its POP_BLOCK or
     * terminal close, its scope and its breaks are proven. Without a live
     * back edge it is a loop whose body always leaves it, or one whose
     * latch is inaccessible. */
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 7)
        && first < c->norm.count && c->norm.ops[first].raw.id == OP(SETUP_LOOP)
        && (c->norm.ops[first].flags & PY_LEGACY_LOOP) && c->norm.ops[first].target > first + 1;
}
bool py_k75_latchless_close(const py_norm *n, uint32_t setup, uint32_t at)
{
    if (setup >= n->count || n->ops[setup].raw.id != OP(SETUP_LOOP) || at != n->ops[setup].target
        || at <= setup + 1 || at > n->count) return false;
    /* Only a RETURN_VALUE makes the peephole pass delete what follows it in
     * its basic block (the latch and POP_BLOCK); after raise, break or a
     * jump both survive (Gemini review hole 3). */
    return n->ops[at - 1].raw.id == OP(RETURN_VALUE);
}
bool py_k75_terminal_loop(const py_norm *n, uint32_t setup, uint32_t close)
{
    /* A for block whose body always leaves it: no edge returns to FOR_ITER
     * (the latch after a final return was deleted). Only the for statement
     * consumes FOR_ITER and recreates SETUP_LOOP, so the block cannot be
     * dropped silently. A while block without back edge keeps the refusal:
     * nothing would own its SETUP_LOOP. */
    if (setup >= n->count || n->ops[setup].raw.id != OP(SETUP_LOOP) || close <= setup + 2 || close >= n->count
        || n->ops[close].raw.id != OP(POP_BLOCK) || n->ops[close - 1].raw.id != OP(RETURN_VALUE)) return false;
    for (uint32_t j = setup + 1; j < close; ++j)
        if (n->ops[j].id == OP(FOR_ITER) && n->ops[j].target == close && !(n->ops[j].flags & PY_ASYNC_FOR)) return true;
    return false;
}
bool py_k75_negated_header(const py_code *c, const py_op *p, const py_expr *a)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || p->id != OP(POP_JUMP_IF_TRUE) || !a) return false;
    /* `not a is b` and `a is not b` (likewise in) compile alike; that
     * inversion keeps its own proof. */
    return !(a->kind == PE_COMPARE && a->text && (!strcmp(a->text, "is") || !strcmp(a->text, "is not")
        || !strcmp(a->text, "in") || !strcmp(a->text, "not in")));
}
bool py_k75_latchless_while(const py_code *c, uint32_t header, uint32_t test, uint32_t exit)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 7) || c->exception_count
        || !header || header > test || test + 2 > exit || exit >= c->norm.count) return false;
    /* SETUP_LOOP right before the header test, targeting the instruction
     * after the POP_BLOCK that the test leaves to; the body ends with a
     * return, so its latch and nothing else was deleted. */
    const py_op *setup = ops + header - 1, *last = ops + exit - 1;
    return setup->raw.id == OP(SETUP_LOOP) && (setup->flags & PY_LEGACY_LOOP) && setup->target == exit + 1
        && ops[exit].raw.id == OP(POP_BLOCK) && ops[test].target == exit
        && last->id == OP(RETURN_VALUE);
}
bool py_k75_line_marked(py_source *s, const py_code *c, uint32_t pc, bool *marked)
{
    uint32_t address = 0;
    *marked = false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || pc >= c->norm.count || (c->view.line_table_size & 1)) return false;
    for (size_t i = 0; i + 1 < c->view.line_table_size; i += 2)
    {
        if (!s->work) return false;
        --s->work;
        address += c->view.line_table[i];
        if (!c->view.line_table[i + 1]) continue;
        if (address / 2 >= c->norm.units) return false;
        /* A marker inside an instruction belongs to that instruction. */
        uint32_t at = address / 2;
        while (at && c->norm.offsets[at] == PY_NO_INDEX) --at;
        if (c->norm.offsets[at] == PY_NO_INDEX || c->norm.offsets[at] >= c->norm.count) return false;
        if (c->norm.offsets[at] == pc) *marked = true;
    }
    return true;
}
bool py_k75_threaded_assert(py_source *s, const py_code *c, uint32_t raise, uint32_t target)
{
    bool marked = true;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 9) || c->exception_count || raise + 1 >= c->norm.count) return false;
    /* A compiler jump never starts a line; a marked one is a source statement
     * (for example a continue after the assertion). */
    if (!py_k75_line_marked(s, c, raise + 1, &marked) || marked) return false;
    const py_op *next = c->norm.ops + raise + 1;
    if (!plain_jump(next) || !(next->flags & PY_LEGACY_DEAD) || target >= c->norm.count
        || (next->raw.id != OP(JUMP_ABSOLUTE) && next->raw.id != OP(JUMP_FORWARD))) return false;
    /* Either the passing jump was threaded to the same place, or it still
     * reaches the jump whose target the threaded inaccessible jump names. */
    /* The passing jump first aimed at the inaccessible jump's original target:
     * either the same place, or the later JUMP_ABSOLUTE the inaccessible jump
     * was threaded through. Either way that place is the last jump back to
     * the shared destination; another one later means the assertion was
     * aimed at an earlier latch or past its own join (Gemini review hole 1). */
    uint32_t from;
    if (next->target == target) from = raise + 1;
    else if (plain_jump(c->norm.ops + target) && c->norm.ops[target].raw.id == OP(JUMP_ABSOLUTE)
        && c->norm.ops[target].target == next->target && target > raise + 1) from = target;
    else return false;
    for (uint32_t j = from + 1; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        if (plain_jump(c->norm.ops + j) && c->norm.ops[j].target == next->target) return false;
    }
    return true;
}
