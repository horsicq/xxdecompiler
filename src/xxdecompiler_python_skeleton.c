/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_skeleton.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_k42.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool supported(const py_code *c)
{
    return !c->exception_count && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14);
}
static bool jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && p->id != OP(JUMP_BACKWARD_NO_INTERRUPT);
}
static bool member(const py_code *c, uint32_t header, uint32_t pc)
{
    return c->loops && header < c->norm.count && pc < c->norm.count
        && c->loops[(size_t)c->block_at[header] * c->block_count + c->block_at[pc]];
}
/* Traverse complete blocks. Every boundary edge must reach the requested join,
 * a source return/raise, or the exact enclosing loop's continue/break edge.
 * Internal cycles require a natural header dominating their backedge. Region
 * recovery still has to print those loops and account for every instruction. */
bool py_skeleton_join(py_source *s, const py_code *c, uint32_t first, uint32_t end,
    uint32_t join, const py_loop *loop)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool reached = false, exited = false;
    if (!supported(c) || first >= end || end > c->norm.count || join > c->norm.count
        || !c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS || !c->dominators) return false;
    queue[tail++] = c->block_at[first]; seen[queue[0]] = 1;
    while (head < tail)
    {
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!s->work || !next || next > end) return false;
        --s->work;
        const py_op *p = c->norm.ops + next - 1;
        if (p->flags & PY_STOP)
        {
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS)) return false;
            /* A None exit can be compiler falloff copied across a branch or
             * loop. Its spelling needs a separate terminal-history proof. */
            if (p->id == OP(RETURN_VALUE) && next >= 2 && c->norm.ops[next - 2].id == OP(LOAD_CONST))
            {
                xxbyte_python_object value;
                xxbyte_python_object_desc d;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS],
                        c->norm.ops[next - 2].arg, &value) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, value, &d) != XXBYTE_STATUS_OK
                    || d.kind == XXBYTE_PYTHON_OBJECT_NONE) return false;
            }
            exited = true; continue;
        }
        uint32_t edges[2] = {next, PY_NO_INDEX};
        if (p->flags & PY_JUMP)
        {
            if (p->id == OP(JUMP_BACKWARD_NO_INTERRUPT)) return false;
            edges[0] = p->target;
            if (p->flags & PY_COND) edges[1] = next;
        }
        for (unsigned i = 0; i < 2; ++i)
        {
            uint32_t to = edges[i];
            if (to == PY_NO_INDEX) continue;
            if (to == join) { reached = true; continue; }
            if (loop && jump(p) && (to == loop->exit || to == loop->header || to == loop->latch)) { exited = true; continue; }
            if (to < first || to >= end) return false;
            uint32_t dest = c->block_at[to];
            if (to < next && (!member(c, to, next - 1)
                    || !c->dominators[(size_t)block * c->block_count + dest])) return false;
            if (!seen[dest])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[dest] = 1; queue[tail++] = dest;
            }
        }
    }
    return reached || exited;
}
bool py_skeleton_guard(py_source *s, const py_code *c, uint32_t pc, uint32_t target,
    uint32_t end, const py_loop *loop)
{
    if (!supported(c) || !loop || loop->form != 3 || loop->header >= c->norm.count
        || c->norm.ops[loop->header].id != OP(NOP) || pc + 1 >= target || target > end
        || loop->exit > end || end > c->norm.count) return false;
    /* The fallthrough arm may contain nested alternatives, but all paths must
     * leave it. A forward jump to target is a real arm join as well. */
    return py_skeleton_join(s, c, pc + 1, target, target, loop);
}
int py_skeleton_positive(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (!supported(c) || c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || !pc
        || (ops[pc - 1].id != OP(IS_OP) && ops[pc - 1].id != OP(CONTAINS_OP))
        || c->genexpr || !loop || loop->form != 1 || depth >= 64
        || pc + 2 >= end || end > c->norm.count || ops[pc].id != OP(POP_JUMP_IF_TRUE)
        || ops[pc].target != pc + 2 || !jump(ops + pc + 1) || ops[pc + 1].target != loop->header
        || !member(c, loop->header, pc + 1) || !test || test->kind != PE_COMPARE || !test->text
        || (strcmp(test->text, "is") && strcmp(test->text, "is not")
            && strcmp(test->text, "in") && strcmp(test->text, "not in"))) return 0;
    uint32_t finish = end;
    bool latch = end - 1 == loop->latch && jump(ops + end - 1) && ops[end - 1].target == loop->header;
    /* An enclosing positive suite can already own the final latch. A
     * shortened arm is safe only when its boundary is that exact backedge,
     * never an outer elif or another statement. */
    bool shared_latch = end == loop->latch && end < c->norm.count
        && jump(ops + end) && ops[end].target == loop->header;
    /* K42: a last positive suite that never falls through needs no latch. */
    if (!latch && !shared_latch)
    {
        int terminal = py_k42_terminal_suite(s, c, pc + 2, end, loop);
        if (terminal <= 0) return terminal;
    }
    if (latch) --finish;
    if (finish <= pc + 2) return 0;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP) || (j >= pc && j < end)) continue;
        if (ops[j].target > pc && ops[j].target < end) return 0;
    }
    py_code body = *c;
    body.first = body.last = NULL; body.seen_return = false; body.return_value = NULL;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!stack || !py_recover_range(s, &body, index, pc + 2, finish, stack, &top, loop, depth + 1)
        || top || !body.first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, test, NULL);
    if (!st) return -1;
    st->body = body.first;
    c->owners[pc] = c->owners[pc + 1] = st->identity;
    c->edges[pc + 1] = (py_edge_annotation){PY_EDGE_CONTINUE, loop->header, st->identity};
    if (latch)
    {
        c->owners[end - 1] = st->identity;
        c->edges[end - 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    }
    return 1;
}
uint32_t py_skeleton_condition_first(const py_code *c, const py_expr *test)
{
    uint32_t first = test->first_op;
    if (supported(c) && first && first < c->norm.count && c->norm.ops[first - 1].id == OP(PUSH_NULL)
        && c->block_at[first - 1] == c->block_at[first]) --first;
    return first;
}
