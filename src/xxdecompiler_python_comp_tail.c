/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_comp_tail.h"
#include "xxdecompiler_python_tail_k33.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
/* Extend only closed value regions. The ordinary expression reducer proves
 * stack identities, effects and the postdominating join afterwards. */
uint32_t py_comp_value_join(const py_code *c, uint32_t pc, uint32_t end)
{
    const py_op *ops = c->norm.ops, *p = ops + pc;
    if (!(p->flags & PY_COND) || p->target <= pc + 1 || p->target >= end) return pc;
    if (p->id == OP(JUMP_IF_FALSE_OR_POP) || p->id == OP(JUMP_IF_TRUE_OR_POP)) return p->target;
    uint32_t previous = pc;
    if (previous && ops[previous - 1].id == OP(TO_BOOL)) --previous;
    if (previous && ops[previous - 1].id == OP(COPY) && ops[previous - 1].arg == 1
        && ops[pc + 1].id == OP(POP_TOP)) return p->target;
    /* A chained comparison filter also places an unconditional body jump
     * before its cleanup POP_TOP, but that cleanup jumps to the loop latch or
     * header rather than joining a value: leave the test for the filter proof. */
    if (ops[p->target].id == OP(POP_TOP) && p->target + 1 < end)
    {
        const py_op *cleanup = ops + p->target + 1;
        if ((cleanup->flags & (PY_JUMP | PY_COND)) == PY_JUMP
            && (cleanup->target == end - 1 || cleanup->target <= pc
                || (cleanup->target < end && cleanup->target < c->norm.count
                    && (ops[cleanup->target].flags & (PY_JUMP | PY_COND)) == PY_JUMP
                    && ops[cleanup->target].target <= pc))) return pc;
    }
    const py_op *tail = ops + p->target - 1;
    if ((tail->flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && tail->target > p->target && tail->target < end)
        return tail == p + 1 ? pc : tail->target;
    return pc;
}
/* An OR filter has forward success edges to one body entry, and exactly
 * one rejection edge to this loop header. No arbitrary jump is consumed. */
int py_comp_or_filter(py_source *s, py_code *c, size_t index, uint32_t branch,
    uint32_t header, uint32_t end, py_expr *left, py_expr **out, uint32_t *after, unsigned depth)
{
    const py_op *ops = c->norm.ops, *p = ops + branch;
    uint32_t accept = p->target, at = branch + 1;
    if (!py_comp_truth_test(p) || accept <= at || accept >= end) return 0;
    uint32_t last = accept - 1;
    bool explicit_reject = (ops[last].flags & (PY_JUMP | PY_COND)) == PY_JUMP && ops[last].target == header;
    if (explicit_reject) {
        if (last == at) return 0;
        --last;
    }
    bool latch_reject = !explicit_reject && end > 0 && end <= c->norm.count && last < end - 1
        && ops[last].target == end - 1 && (ops[end - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && ops[end - 1].target == header;
    if (!py_comp_truth_test(ops + last)
        || ops[last].target != (explicit_reject ? accept : latch_reject ? end - 1 : header)) return 0;
    py_expr *value = py_comp_or_term(s, p, left, true);
    if (!value) return -1;
    uint32_t claimed = branch;
    while (at <= last) {
        if (!s->work || depth > 64) return -1;
        --s->work;
        uint32_t split = at;
        while (split < last && !(ops[split].flags & PY_JUMP)) {
            if (!s->work) return -1;
            --s->work;
            ++split;
        }
        if (split != last && (!py_comp_truth_test(ops + split) || ops[split].target != accept)) return -1;
        py_code part = *c;
        part.first = part.last = NULL;
        part.seen_return = false;
        part.return_value = NULL;
        py_expr **values = py_items(s, PY_MAX_STACK);
        size_t count = 0;
        if (!values || !py_recover_range(s, &part, index, at, split, values, &count, NULL, depth + 1)
            || part.first || part.seen_return || count != 1) return -1;
        py_expr *combined = py_new_expr(s, PE_BOOL);
        if (!combined) return -1;
        combined->a = value;
        combined->b = py_comp_or_term(s, ops + split, values[0], split != last || explicit_reject);
        if (!combined->b) return -1;
        combined->text = "or";
        value = combined;
        c->owners[claimed] = c->owners[split] = value->identity;
        claimed = split;
        at = split + 1;
    }
    if (explicit_reject) c->owners[accept - 1] = value->identity;
    *out = value;
    *after = accept;
    return 1;
}
