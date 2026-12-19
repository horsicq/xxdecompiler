/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_exception_tail.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_protected_loops.h"
#include "xxdecompiler_python_k69.h"
#include "xxdecompiler_python_k87.h" /* K87 */
#include "xxdecompiler_python_k97.h" /* K97 */
#define OP(n) XXBYTE_PYTHON_ID_##n
#define TAIL_LIMIT 256u
#define COPY_LIMIT 64u
static bool spend(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool supported(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13);
}
bool py_tail_cleanup_overlap(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (!c->cleanups) return false;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 8))
        return py_k69_overlap(s, c, first, end);
    if (!supported(c) || first >= end || end > c->norm.count) return true;
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!spend(s)) return true;
        if (r->first >= first && r->handler_end <= end) continue;
        /* Handler islands of an earlier try may lie between a cleanup's
         * normal body and its exceptional dispatch. That gap is not pending
         * cleanup state. Retain the actual body, dispatch and copy spans.
         * A range fully inside the protected body (such as a nested handler
         * that stays protected by the enclosing finally) does not itself
         * cross a pending cleanup copy or dispatch. */
        if ((r->first < end && first < r->body_end && (first < r->first || end > r->body_end))
            || (r->dispatch < end && first < r->handler_end)
            || (r->cleanup_first < r->cleanup_end && r->cleanup_first < end && first < r->cleanup_end)) return true;
        for (const cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (!spend(s)) return true;
            if (m->first < end && first < m->end) return true;
        }
    }
    return false;
}
static bool jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
static bool loop_target(const py_code *c, uint32_t first, uint32_t target)
{
    if (!c->block_count || !c->loops || first >= c->norm.count || target >= c->norm.count) return false;
    size_t b = c->block_at[first], t = c->block_at[target];
    return c->loops[t * c->block_count + t] && c->loops[t * c->block_count + b];
}
bool py_tail_bare_loop(py_source *s, const py_code *c, const py_try_region *r, const exception_handler *h)
{
    uint32_t k87_join = supported(c) ? py_k87_bare_while_join(s, c, r) : PY_NO_INDEX; /* K87 */
    bool return_tail = py_bare_handler_return_tail(s, c, r, h);
    if (!supported(c) || !c->block_count
        || !c->loops || !c->block_first || !h->bare || h->first >= h->end || h->end > c->norm.count
        || (h->effectful_tail && !return_tail) || h->pop == PY_NO_INDEX - 1
        || py_tail_cleanup_overlap(s, c, h->first, h->end)) return false;
    /* A for header supplies an exact iterator/latch boundary. While headers
     * and erased loop prologues need a separate source scheduling proof. */
    bool enclosing = false;
    for (size_t header = 0; header < c->block_count; header++)
    {
        if (!spend(s)) return false;
        if (!c->loops[header * c->block_count + c->block_at[r->first]]) continue;
        enclosing = true;
        if (c->norm.ops[c->block_first[header]].id != OP(FOR_ITER) && k87_join == PY_NO_INDEX) return false;
    }
    if (!enclosing) return false;
    for (uint32_t pc = r->first; pc < r->protected_end; pc++)
    {
        if (!spend(s)) return false;
        if (pc != r->first && (c->norm.ops[pc].id == OP(SETUP_FINALLY)
                || c->norm.ops[pc].id == OP(PUSH_EXC_INFO))) return false;
    }
    for (uint32_t pc = h->first; pc < h->end; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if (p->id == OP(SETUP_FINALLY) && c->view.mode != XXBYTE_PYTHON_MODE(3, 10)) return false;
        if (p->id == OP(PUSH_EXC_INFO))
        {
            bool nested = false;
            for (const py_try_region *nr = c->tries; nr; nr = nr->next)
                if (nr->dispatch == pc && nr->depth >= r->depth
                    && nr->first >= h->first && nr->after <= h->end)
                {
                    nested = true;
                    break;
                }
            if (!nested) return false;
        }
        if (!(p->flags & PY_JUMP) || (p->target >= h->first && p->target < h->end)) continue;
        bool forward = c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && jump(p)
            && p->target > h->end && p->target < c->norm.count;
        if (!jump(p) || (p->target != r->after && p->target != k87_join && !loop_target(c, r->first, p->target)
            && !forward)) return false;
    }
    return true;
}
uint32_t py_tail_legacy_handler_bound(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || first >= end || end > c->norm.count) return end;
    for (uint32_t pc = first; pc + 1 < end; pc++)
    {
        if (!spend(s)) return end;
        const py_op *p = c->norm.ops + pc;
        bool back = p[1].target < r->first && p[1].target < c->norm.count
            && c->norm.ops[p[1].target].id == OP(FOR_ITER)
            && c->norm.ops[p[1].target].raw.id == OP(FOR_ITER)
            && c->norm.ops[p[1].target].target == pc + 2;
        if (p->id != OP(POP_EXCEPT) || p->restore_target != r->dispatch || !jump(p + 1)
            || (!back && !loop_target(c, r->first, p[1].target))) continue;
        uint32_t bound = pc + 2;
        bool closed = true;
        for (uint32_t j = first; j < bound; j++)
        {
            if (!spend(s)) return end;
            if ((c->norm.ops[j].flags & (PY_JUMP | PY_SETUP)) && c->norm.ops[j].target >= bound) closed = false;
        }
        if (closed && !py_tail_cleanup_overlap(s, c, first, bound)) return bound;
    }
    return end;
}
/* The tail is an expression evaluated on an empty ordinary stack. In
 * particular, RETURN_VALUE alone is a pending value, not a continuation. */
static bool expression_tail(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (first >= end || end > c->norm.count || end - first > TAIL_LIMIT
        || c->norm.ops[end - 1].id != OP(RETURN_VALUE)) return false;
    int64_t depth = 0;
    for (uint32_t pc = first; pc < end; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if (p->flags & (PY_JUMP | PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR)) return false;
        if ((p->flags & PY_STOP) && pc + 1 != end) return false;
        for (size_t e = 0; e < c->exception_count; e++)
        {
            if (!spend(s)) return false;
            if (c->exceptions[e].first <= pc && pc < c->exceptions[e].end) return false;
        }
        xxbyte_python_stack_info effect;
        switch (p->id)
        {
        case OP(LOAD_CONST): case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK): case OP(LOAD_NAME):
        case OP(LOAD_DEREF): case OP(PUSH_NULL):
            depth++;
            break;
        case OP(RETURN_VALUE):
            if (pc + 1 != end || depth != 1) return false;
            depth--;
            break;
        case OP(LOAD_GLOBAL): case OP(LOAD_ATTR): case OP(LOAD_METHOD):
        case OP(CALL): case OP(CALL_KW): case OP(CALL_FUNCTION): case OP(CALL_FUNCTION_KW): case OP(CALL_METHOD):
        case OP(CALL_FUNCTION_EX): case OP(PRECALL): case OP(KW_NAMES):
        case OP(UNARY_POSITIVE): case OP(UNARY_NEGATIVE): case OP(UNARY_INVERT): case OP(UNARY_NOT):
        case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(BUILD_TUPLE): case OP(BUILD_LIST):
        case OP(BUILD_MAP): case OP(BUILD_CONST_KEY_MAP): case OP(BUILD_SET): case OP(BUILD_SLICE):
        case OP(COMPARE_OP): case OP(IS_OP): case OP(CONTAINS_OP):
            if (xxbyte_python_stack_effect(c->view.mode, &p->raw, 0, &effect) != XXBYTE_STATUS_OK
                || effect.minimum_depth > (uint64_t)depth) return false;
            depth += effect.net;
            break;
        default: return false;
        }
        if (depth < 0 || depth > PY_MAX_STACK) return false;
    }
    return depth == 0;
}
static bool same(const py_op *a, const py_op *b)
{
    return a->id == b->id && a->arg == b->arg && a->flags == b->flags;
}
static bool equal_copy(py_source *s, const py_code *c, uint32_t first, uint32_t source, uint32_t length)
{
    if (first > c->norm.count || length > c->norm.count - first) return false;
    for (uint32_t j = 0; j < length; j++)
    {
        if (!spend(s) || !same(c->norm.ops + first + j, c->norm.ops + source + j)) return false;
    }
    if (!expression_tail(s, c, first, first + length)) return false;
    /* A copy has exactly one entry, immediately after state restoration. */
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target > first && p->target < first + length) return false;
    }
    return true;
}
static void claim_copy(py_code *c, uint32_t first, uint32_t source, uint32_t length)
{
    for (uint32_t j = 0; j < length; j++)
    {
        c->exc_skip[first + j] = 1;
        c->owners[first + j] = PY_NO_INDEX;
        c->edges[first + j] = (py_edge_annotation){PY_EDGE_CLONED_EXIT, source + j, PY_NO_INDEX};
    }
}
bool py_tail_legacy_copies(py_source *s, py_code *c, py_try_region *r)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || c->cleanups || r->protected_end >= r->dispatch
        || r->dispatch > c->norm.count || c->norm.ops[r->protected_end].id != OP(POP_BLOCK)) return false;
    unsigned conditions = 0;
    for (uint32_t pc = r->first; pc < r->protected_end; pc++)
    {
        if (!spend(s)) return false;
        if ((c->norm.ops[pc].flags & PY_JUMP) && c->norm.ops[pc].target <= pc) return false;
        if ((c->norm.ops[pc].flags & PY_COND) && ++conditions > 1) return false;
    }
    uint32_t source = r->protected_end + 1, length = r->dispatch - source;
    if (!expression_tail(s, c, source, r->dispatch)) return false;
    uint32_t copies[COPY_LIMIT], count = 0;
    for (uint32_t pc = r->first; pc < r->protected_end; pc++)
    {
        if (!spend(s)) return false;
        if (c->norm.ops[pc].id != OP(POP_BLOCK)) continue;
        bool owns = false;
        for (size_t e = 0; e < c->exception_count; e++)
        {
            if (!spend(s)) return false;
            const py_exception *x = c->exceptions + e;
            if (x->target == r->dispatch && x->depth == r->depth && x->first <= pc && pc < x->end) owns = true;
        }
        if (!owns || count == COPY_LIMIT || pc + 1 > r->protected_end
            || length > r->protected_end - pc - 1 || !equal_copy(s, c, pc + 1, source, length)) return false;
        copies[count++] = pc + 1;
        pc += length;
    }
    if (!count) return false;
    for (uint32_t i = 0; i < count; i++) claim_copy(c, copies[i], source, length);
    r->tail_first = source; r->tail_end = r->dispatch;
    return true;
}
bool py_tail_handler_copies(py_source *s, py_code *c, py_try_region *r, exception_handler *h)
{
    if (!supported(c) || c->cleanups || h->name || r->protected_end >= r->dispatch) return false;
    /* Factoring a tail out of a handler loop needs execution-count and loop
     * exit provenance beyond equal terminal expressions. Keep that boundary. */
    for (uint32_t pc = h->first; pc < h->end; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if (((p->flags & PY_JUMP) && p->target <= pc) || p->id == OP(PUSH_EXC_INFO)
            || p->id == OP(SETUP_FINALLY) || p->id == OP(CHECK_EXC_MATCH)
            || p->id == OP(JUMP_IF_NOT_EXC_MATCH)) return false;
    }
    uint32_t source = r->protected_end;
    while (source < r->dispatch && c->exc_skip[source])
    {
        if (!spend(s)) return false;
        ++source;
    }
    uint32_t limit = py_k97_tail_limit(c, source, r->dispatch); /* K97: without trailing await-throw stubs */
    uint32_t length = limit - source, copies[COPY_LIMIT], count = 0;
    if (!expression_tail(s, c, source, limit)) return false;
    for (uint32_t pc = h->first; pc < h->end; pc++)
    {
        if (!spend(s)) return false;
        if (c->norm.ops[pc].id != OP(POP_EXCEPT) || py_handler_nested_restore(s, c, r, pc)) continue;
        uint32_t tail = pc + 1;
        while (tail < h->end && c->exc_skip[tail])
        {
            if (!spend(s)) return false;
            ++tail;
        }
        if (tail >= h->end || jump(c->norm.ops + tail) || c->norm.ops[tail].id == OP(RETURN_VALUE)
            || (tail + 1 < h->end && c->norm.ops[tail].id == OP(LOAD_CONST) && c->norm.ops[tail + 1].id == OP(RETURN_VALUE))) continue;
        if (count == COPY_LIMIT || length > h->end - tail || !equal_copy(s, c, tail, source, length)) return false;
        copies[count++] = tail;
    }
    /* More than one effectful handler copy needs a logical branch-join
     * proof for the handler component, not only equality of the tails. */
    if (count != 1) return false;
    for (uint32_t i = 0; i < count; i++) claim_copy(c, copies[i], source, length);
    r->tail_first = source; r->tail_end = r->dispatch;
    h->effectful_tail = false;
    return true;
}
bool py_tail_cloned_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join)
{
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!spend(s)) return false;
        if (!r->tail_end || r->tail_first < end || r->first > first || r->protected_end < end) continue;
        for (uint32_t pc = first; pc < end; pc++)
        {
            if (!spend(s)) return false;
            if (c->exc_skip[pc] && c->edges[pc].kind == PY_EDGE_CLONED_EXIT
                && c->edges[pc].target >= r->tail_first && c->edges[pc].target < r->tail_end)
                return py_compose_join(s, c, first, end, join);
        }
    }
    return false;
}
/* An uncovered NOP run with a single entry is representable as source pass
 * statements followed by the try header. Covered/branched markers need their
 * own loop or enclosing-cleanup protocol and remain closed here. */
bool py_tail_nop_prologue(py_source *s, py_code *c, uint32_t first, uint32_t end)
{
    if (!supported(c) || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || first >= end
        || end > c->norm.count || end - first < 2 || end - first > COPY_LIMIT
        || py_tail_cleanup_overlap(s, c, first, end)) return false;
    for (uint32_t pc = first; pc < end; pc++)
    {
        if (!spend(s) || c->norm.ops[pc].id != OP(NOP)) return false;
        for (size_t e = 0; e < c->exception_count; e++)
        {
            if (!spend(s)) return false;
            if (c->exceptions[e].first <= pc && pc < c->exceptions[e].end) return false;
        }
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target > first && p->target < end) return false;
    }
    for (uint32_t pc = first; pc + 1 < end; pc++)
    {
        py_stmt *st = py_add_stmt(s, c, PS_PASS, NULL, NULL);
        if (!st) return false;
        c->owners[pc] = st->identity;
    }
    return true;
}

/* Removing an equal return tail must not turn a terminal true arm into
 * fallthrough through the false arm. The original cloned terminal proves
 * that both alternatives join outside the protected body. */
bool py_tail_branch_join(py_source *s, const py_code *c, uint32_t first, uint32_t target, uint32_t end)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || !c->tries || !c->exc_skip || !c->edges
        || first >= target || target >= end || end > c->norm.count || c->norm.ops[target - 1].id != OP(RETURN_VALUE)
        || !c->exc_skip[target - 1] || c->edges[target - 1].kind != PY_EDGE_CLONED_EXIT) return false;
    bool owns = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!spend(s)) return false;
        if (r->tail_end && r->first <= first && r->protected_end == end
            && c->edges[target - 1].target >= r->tail_first && c->edges[target - 1].target < r->tail_end) owns = true;
    }
    if (!owns) return false;
    for (uint32_t pc = first; pc < target; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && (p->target < first || p->target >= target)) return false;
    }
    return true;
}
bool py_tail_bare_cleanup_body(py_source *s, const py_code *c, const py_try_region *r, uint32_t end)
{
    if (!c->cleanups) return true;
    bool bare = false;
    for (const exception_handler *h = r->handlers; h; h = h->following) bare |= h->bare;
    if (!bare) return true;
    if (end > c->norm.count || r->first > end) return false;
    for (uint32_t pc = r->first; pc < end; pc++)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if (c->exc_skip[pc] || p->id == OP(NOP) || p->id == OP(LOAD_CONST)
            || p->id == OP(RETURN_VALUE) || (p->flags & (PY_JUMP | PY_GEN_SKIP))) continue;
        bool covered = false;
        for (size_t e = 0; e < c->exception_count; e++)
        {
            if (!spend(s)) return false;
            if (c->exceptions[e].first <= pc && pc < c->exceptions[e].end) covered = true;
        }
        if (!covered && !py_k87_setup_in_suite(s, c, pc, r->first, end)) /* K87 */
        {
            py_reason(c->result, p, "bare-handler protected suite contains an unproven unprotected continuation");
            return false;
        }
    }
    return true;
}
