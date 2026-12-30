/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_protected_loops.h"
#include "xxdecompiler_python_exception_tail.h"
#include "xxdecompiler_python_k80.h"
#include "xxdecompiler_python_k79.h"
#include "xxdecompiler_python_k97.h" /* K97 */
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
int py_compose_latch_if(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    int history = py_loop_history_if(s, c, index, pc, end, test, loop, depth);
    if (history) return history;
    if (!loop || loop->form != 1 || pc + 2 >= end
        || ops[pc].id != OP(POP_JUMP_IF_TRUE) || ops[pc].target != pc + 2
        || !jump(ops + pc + 1) || ops[pc + 1].target != loop->header) return 0;
    /* When the true arm discards the async iterator, only the false
     * arm has a latch. The suspension cleanup follows the true arm. */
    bool async_exit = loop->header < pc && (ops[loop->header].flags & PY_ASYNC_FOR)
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && ops[pc + 1].id == OP(JUMP_BACKWARD)
        && ops[pc + 2].id == OP(POP_TOP);
    if (!async_exit && (loop->latch + 1 != end || !jump(ops + end - 1) || ops[end - 1].target != loop->header)) return 0;
    bool gap = async_exit;
    for (size_t i = 1; !gap && i < c->exception_count; i++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_exception *a = c->exceptions + i - 1, *b = c->exceptions + i;
        if (a->target != b->target || a->depth != b->depth || a->lasti != b->lasti
            || b->first != pc + 2 || (a->end != pc && a->end != pc + 1)) continue;
        gap = true;
    }
    if (!gap) return 0;
    /* A positive final if and an inverted continue have the same normal
     * instructions. Their exception coverage differs. The compiler's uncovered
     * false latch selects the positive suite, retaining the implicit back edge. */
    py_code body = *c;
    body.first = body.last = NULL;
    body.seen_return = false;
    body.return_value = NULL;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!stack || !py_recover_range(s, &body, index, pc + 2, async_exit ? end : end - 1, stack, &top, loop, depth + 1)
        || top || !body.first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, test, NULL);
    if (!st) return -1;
    st->body = body.first;
    c->owners[pc] = c->owners[pc + 1] = st->identity;
    c->edges[pc + 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    if (!async_exit)
    {
        c->owners[end - 1] = st->identity;
        c->edges[end - 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    }
    return 1;
}
bool py_compose_legacy_exits(py_source *s, py_code *c, py_try_region *r)
{
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = r->first; pc + 1 < r->protected_end; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[pc].id != OP(POP_BLOCK) || ops[pc + 1].id == OP(LOAD_CONST)) continue;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && pc + 3 < r->protected_end
            && ops[pc + 1].id == OP(POP_TOP) && ops[pc + 2].id == OP(LOAD_CONST)
            && ops[pc + 3].id == OP(RETURN_VALUE)) continue;
        bool value = false;
        for (uint32_t at = pc + 1; at < r->protected_end; at++)
        {
            if (!s->work) return false;
            --s->work;
            if (ops[at].flags & PY_JUMP) break;
            if (ops[at].flags & PY_STOP)
            {
                if (value && ops[at].id == OP(RETURN_VALUE))
                {
                    if (py_tail_legacy_copies(s, c, r)) return true;
                    py_reason(c->result, ops + pc, "legacy protected branch contains cloned unprotected return-value evaluation");
                    return false;
                }
                break;
            }
            value |= ops[at].id != OP(NOP) && ops[at].id != OP(POP_BLOCK) && ops[at].raw.id != OP(CALL_FINALLY);
        }
    }
    return true;
}
bool py_compose_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool reached = false;
    if (first >= end || end > c->norm.count || join >= c->norm.count || !c->block_count
        || c->block_count > XDC_GRAPH_MAX_BLOCKS) return false;
    queue[tail++] = c->block_at[first];
    seen[queue[0]] = 1;
    while (head < tail)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!next) return false;
        if (join >= c->block_first[block] && join < next)
        {
            reached = true;
            continue;
        }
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
        for (unsigned i = 0; i < 2; i++)
        {
            uint32_t pc = successors[i];
            if (pc == PY_NO_INDEX) continue;
            if (pc == join) { reached = true; continue; }
            if (pc == end && join > end)
            {
                bool marker = true;
                for (uint32_t j = end; j < join; j++)
                {
                    if (!s->work) return false;
                    --s->work;
                    if (c->norm.ops[j].id != OP(NOP) && (!c->exc_skip || !c->exc_skip[j])) marker = false;
                }
                if (marker) { reached = true; continue; }
            }
            if (pc < first || pc >= end) return false;
            uint32_t target = c->block_at[pc];
            if (!seen[target])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[target] = 1;
                queue[tail++] = target;
            }
        }
    }
    return reached;
}
/* From 3.12 a loop's except suite can follow the loop in bytecode.
 * When both the normal exit and the handler jump straight to FOR_ITER,
 * they share the implicit latch. An explicit continue after the try would
 * make the handler jump to that continue instead. */
bool py_compose_for_exit(py_source *s, const py_code *c, const py_loop *loop, uint32_t first, uint32_t tail)
{
    const py_op *ops = c->norm.ops;
    if (!loop || loop->form != 1 || c->view.mode < XXBYTE_PYTHON_MODE(3, 12)
        || tail <= first || tail + 1 >= loop->latch || loop->latch >= c->norm.count
        || ops[tail].id != OP(JUMP_BACKWARD) || ops[tail].target != loop->header
        || ops[loop->latch].id != OP(JUMP_BACKWARD) || ops[loop->latch].target != loop->header) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->active || r->first < first || r->protected_end != tail || r->dispatch < loop->normal_exit || !r->handlers) continue;
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!s->work) return false;
            --s->work;
            if (h->tail >= h->end || h->end > c->norm.count || ops[h->tail].id != OP(JUMP_BACKWARD)
                || ops[h->tail].target != loop->header) return false;
        }
        return true;
    }
    return false;
}
bool py_compose_branch_tail(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t *tail)
{
    if (first >= end || end > c->norm.count) return false;
    const py_try_region *outer = NULL;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (!r->active && r->first >= first && r->after == end
            && r->dispatch > r->first && (!outer || r->first < outer->first)) outer = r;
    }
    /* Physical order is not source order: an if arm can end in RERAISE. */
    *tail = (outer ? outer->dispatch : end) - 1;
    uint32_t cleanup_tail;
    if (py_cleanup_branch_tail(c, first, end, &cleanup_tail)) *tail = cleanup_tail;
    return true;
}
bool py_compose_legacy_else(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (first < r->after || first >= end || end >= c->norm.count || !c->region_exit
        || !jump(ops + end) || ops[end].target != c->region_exit || c->region_exit <= end) return false;
    bool found = false;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!s->work) return false;
        --s->work;
        if (h->end <= h->first) return false;
        const py_op *tail = ops + h->end - 1;
        if (jump(tail))
        {
            if (tail->target != c->region_exit) return false;
            found = true;
        }
        else if (!(tail->flags & PY_STOP)) return false;
    }
    return found;
}
static uint32_t protected_bound(py_source *s, const py_code *c, const py_try_region *r, unsigned depth)
{
    if (depth > 64) return PY_NO_INDEX;
    uint32_t bound = r->first;
    bool targeted = false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->target != r->dispatch || e->lasti) continue;
        if (py_compose_restore_entry(c, e)) continue;
        if (py_k97_stub_entry(c, e)) continue; /* K97: await-throw stub coverage */
        targeted = true;
        bool island = false;
        for (const py_try_region *inner = c->tries; inner; inner = inner->next)
        {
            if (!s->work) return PY_NO_INDEX;
            --s->work;
            if (inner != r && inner->first >= r->first && inner->dispatch < r->dispatch
                && e->first >= inner->dispatch && e->end <= inner->after)
                island = true;
        }
        if (!island && e->end > bound) bound = e->end;
    }
    if (!targeted && r->protected_end > bound && r->protected_end <= c->norm.count) bound = r->protected_end;
    for (const py_try_region *inner = c->tries; inner; inner = inner->next)
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        if (inner != r && inner->first >= r->first && inner->dispatch < r->dispatch && inner->after <= r->dispatch)
        {
            bool covered = false;
            for (size_t i = 0; i < c->exception_count; i++)
            {
                if (!s->work) return PY_NO_INDEX;
                --s->work;
                const py_exception *e = c->exceptions + i;
                if (e->target == r->dispatch && e->first <= inner->cleanup && e->end >= inner->after) covered = true;
            }
            if (!covered) continue;
            uint32_t nested = protected_bound(s, c, inner, depth + 1);
            if (nested == PY_NO_INDEX) return nested;
            if (nested > bound) bound = nested;
        }
    }
    return bound;
}
int py_compose_try_bounds(py_source *s, py_code *c, const py_try_region *r, uint32_t end, py_loop *loop,
    uint32_t *protected_end, uint32_t *normal_end, uint32_t *join)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11)) return 0;
    const py_op *ops = c->norm.ops;
    uint32_t bound = protected_bound(s, c, r, 0);
    if (bound == PY_NO_INDEX) goto limit;
    bool loop_tail_joined = false;
    if (loop && bound < r->dispatch && bound && bound < c->norm.count
        && ops[bound].id == OP(JUMP_BACKWARD) && (ops[bound].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && ops[bound].target == loop->header && bound + 1 < r->dispatch
        && (ops[bound - 1].id == OP(END_FOR)
            || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && ops[bound - 1].id == OP(POP_TOP)
                && bound >= 2 && ops[bound - 2].id == OP(END_FOR))))
    {
        bool joined = false;
        for (uint32_t pc = r->first; pc < bound; pc++)
        {
            if (!s->work) goto limit;
            --s->work;
            if ((ops[pc].flags & PY_JUMP) && ops[pc].target == bound + 1) joined = true;
        }
        if (joined) { ++bound; loop_tail_joined = true; }
    }
    uint32_t continuation = PY_NO_INDEX;
    for (const exception_handler *h = r->handlers; h; h = h->following)
        for (uint32_t pc = h->first; pc < h->end; pc++)
        {
            if (!s->work) goto limit;
            --s->work;
            if (ops[pc].id != OP(POP_EXCEPT) || !c->exc_skip[pc]) continue;
            uint32_t tail = pc + 1;
            while (tail < h->end && c->exc_skip[tail])
            {
                if (!s->work) goto limit;
                --s->work;
                ++tail;
            }
            if (tail == h->end || !jump(ops + tail)) continue;
            uint32_t target = ops[tail].target;
            /* The outer table may cover an inner handler's cleanup island
             * beyond the normal arm. Accept a target inside that physical
             * span only when the arm ends at the logical bound and both
             * normal and handler jumps reach its proven enclosing join. */
            bool arm_join = bound == end && bound < c->norm.count && target > bound
                && target == c->region_exit && jump(ops + bound) && ops[bound].target == target;
            if ((target < r->protected_end && !arm_join) || target >= r->dispatch || py_exception_loop_exit(c, loop, tail)) continue;
            if (continuation != PY_NO_INDEX && continuation != target)
            {
                py_reason(c->result, ops + tail, "out-of-line handlers have distinct normal continuations");
                return -1;
            }
            continuation = target;
        }
    if (continuation == PY_NO_INDEX)
    {
        if (bound < end && py_k80_next_try(s, c, r, bound))
        {
            *protected_end = *normal_end = *join = bound;
            return 3;
        }
        if (bound == end && r->dispatch > end)
        {
            *protected_end = *normal_end = *join = bound;
            return 3;
        }
        bool loop_handlers = loop && r->handlers && py_cleanup_spans(c, bound, r->dispatch);
        for (uint32_t j = r->first; j < bound; j++)
            if ((ops[j].flags & PY_COND) && ops[j].target >= bound && ops[j].target < r->dispatch) loop_handlers = false;
        for (const exception_handler *h = r->handlers; h; h = h->following)
            if (h->tail == PY_NO_INDEX || h->tail >= h->end || !jump(ops + h->tail)
                || !loop || ops[h->tail].target != loop->header) loop_handlers = false;
        if (loop_handlers)
        {
            *protected_end = *normal_end = *join = bound;
            return 1;
        }
        if ((loop && r->dispatch > end && (bound == end || !loop_tail_joined))
            || py_protected_loop_continuation(s, c, r, loop, bound, end)
            || py_k79_forever_try(s, c, r, loop, bound, end)) /* K79: handlers directly behind `while True:` */
        {
            *protected_end = *normal_end = *join = bound;
            return 1;
        }
        /* An arm can terminate before its out-of-line handlers. Do not scan
         * across the other arm to look for a common terminal suffix. */
        if (r->dispatch > end)
            for (uint32_t pc = bound; pc < end; pc++)
            {
                if (!s->work) goto limit;
                --s->work;
                if (ops[pc].flags & PY_JUMP) break;
                if (ops[pc].flags & PY_STOP)
                {
                    *protected_end = bound;
                    *normal_end = pc + 1;
                    *join = end;
                    return 2;
                }
            }
        if (r->dispatch > end && bound <= end)
        {
            *protected_end = bound;
            *normal_end = *join = end;
            return 3;
        }
        return 0;
    }
    if (continuation > end && continuation != c->region_exit)
    {
        py_reason(c->result, ops + r->first, "out-of-line handler continuation crosses the enclosing region");
        return -1;
    }
    *normal_end = continuation;
    *join = continuation;
    *protected_end = continuation < bound ? continuation : bound;
    if (continuation > end && end < c->norm.count && jump(ops + end) && ops[end].target == continuation)
        *normal_end = end;
    uint32_t pc = bound;
    while (pc < continuation && c->exc_skip[pc]) ++pc;
    if (pc < c->norm.count && jump(ops + pc) && ops[pc].target == continuation)
    {
        for (uint32_t i = bound; i <= pc; i++)
            c->owners[i] = PY_NO_INDEX, c->exc_skip[i] = 1;
        *normal_end = bound;
    }
    if (*normal_end > end)
    {
        py_reason(c->result, ops + r->first, "try else suite extends beyond its enclosing branch");
        return -1;
    }
    return 1;
limit:
    py_reason(c->result, ops + r->first, "exception composition work limit");
    return -1;
}
