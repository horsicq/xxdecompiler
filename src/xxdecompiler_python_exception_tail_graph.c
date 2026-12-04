/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_exception_tail.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
/* The caller has matched the exceptional cleanup effect graph to the normal
 * copies. This emits only the effects and decisions. The
 * terminal re-raises belong to exception machinery, not to the source suite. */
static bool suite(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_loop *loop, unsigned depth)
{
    if (depth > 64 || first > end || end > c->norm.count) return false;
    if (first == end) return true;
    uint32_t stop = first;
    const py_op *ops = c->norm.ops;
    while (stop < end && !(ops[stop].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return false;
        --s->work;
        ++stop;
    }
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!stack || !py_recover_range(s, c, index, first, stop, stack, &top, loop, depth + 1)) return false;
    if (stop == end) return top == 0;
    const py_op *p = ops + stop;
    if (p->id == OP(RERAISE) && !p->arg && stop + 1 == end && !top)
    {
        c->owners[stop] = PY_NO_INDEX;
        c->exc_skip[stop] = 1;
        return true;
    }
    /* A short-circuit decision may leave this sub-suite at its exclusive
     * end. The enclosing decision still owns the common continuation. */
    if (!(p->flags & PY_POP) || top != 1 || p->target <= stop + 1 || p->target > end) return false;
    py_expr *test = py_branch_condition(s, p, stack[0]);
    if (!test) return false;
    uint32_t target = p->target, yes_end = target, join = end;
    if ((ops[target - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && ops[target - 1].target >= target && ops[target - 1].target < end)
        yes_end = target - 1, join = ops[target - 1].target;
    else if (ops[target - 1].id != OP(RERAISE)) join = target;
    py_code yes = *c, no = *c;
    yes.first = yes.last = no.first = no.last = NULL;
    yes.seen_return = no.seen_return = false;
    yes.return_value = no.return_value = NULL;
    if (!suite(s, &yes, index, stop + 1, yes_end, loop, depth + 1)
        || !suite(s, &no, index, target, join, loop, depth + 1)
        || (!yes.first && !no.first)) return false;
    py_stmt *st = py_add_stmt(s, c, PS_IF, test, NULL);
    if (!st) return false;
    st->body = yes.first; st->orelse = no.first;
    c->owners[stop] = st->identity;
    if (yes_end != target)
    {
        c->owners[yes_end] = st->identity;
        c->edges[yes_end] = (py_edge_annotation){PY_EDGE_THREADED, join, st->identity};
    }
    return join == end || suite(s, c, index, join, end, loop, depth + 1);
}
bool py_tail_cleanup_suite(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_loop *loop, unsigned depth)
{
    if (suite(s, c, index, first, end, loop, depth)) return true;
    py_reason(c->result, c->norm.ops + first, "finally effect graph is not a forward conditional cleanup suite");
    return false;
}

