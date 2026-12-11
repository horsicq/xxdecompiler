/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_protected.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_k92.h" /* K92 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define GRAPH_LIMIT 4096u
typedef struct pair { uint32_t exceptional, normal; } pair;
bool py_cleanup_graph_trim(py_source *s, py_code *c, py_stmt **link, unsigned depth, bool loop)
{
    if (depth > 64) return false;
    while (*link)
    {
        if (!s->work) return false;
        --s->work;
        py_stmt *st = *link;
        if (st->kind == PS_RETURN)
        {
            xxbyte_python_object_desc d;
            if (loop || !st->a || st->a->kind != PE_CONST
                || xxbyte_python_object_info(s->file, st->a->object, &d) != XXBYTE_STATUS_OK
                || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
            *link = st->next;
            continue;
        }
        if (!py_cleanup_graph_trim(s, c, &st->body, depth + 1, loop || st->kind == PS_FOR || st->kind == PS_WHILE)
            || !py_cleanup_graph_trim(s, c, &st->orelse, depth + 1, loop)) return false;
        link = &st->next;
    }
    return true;
}
static bool none_exit(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return pc + 1 < c->norm.count && c->norm.ops[pc].id == OP(LOAD_CONST)
        && c->norm.ops[pc + 1].id == OP(RETURN_VALUE)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
/* pending: a normal RETURN_VALUE stub paired with the terminal re-raise is a
 * return value held below the cleanup (exception-tail proof). Otherwise such
 * a stub can only be the single common continuation (protected proof). */
static int graph_prepare(py_source *s, py_code *c, uint32_t dispatch, bool pending)
{
    const py_op *ops = c->norm.ops;
    bool legacy = c->view.mode == XXBYTE_PYTHON_MODE(3, 10) || py_k92_graph39(c); /* K92 */
    uint32_t clean = dispatch + (legacy ? 0u : 1u);
    if ((c->view.mode < XXBYTE_PYTHON_MODE(3, 10) && !py_k92_graph39(c)) || clean >= c->norm.count
        || (!legacy && ops[dispatch].id != OP(PUSH_EXC_INFO))) return 0;
    if (ops[clean].id == OP(POP_TOP) || ops[clean].id == OP(COPY)
        || ops[clean].id == OP(WITH_EXCEPT_START)) return 0;
    for (uint32_t j = clean; j < c->norm.count && !(ops[j].flags & (PY_JUMP | PY_STOP)); j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].id == OP(CHECK_EXC_MATCH) || ops[j].id == OP(CHECK_EG_MATCH)) return 0;
    }
    uint32_t unwind = legacy ? (uint32_t)c->norm.count : PY_NO_INDEX;
    uint32_t body_first = dispatch, body_end = 0, depth = PY_NO_INDEX;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (!legacy && e->first <= dispatch && e->end > dispatch && e->lasti) unwind = e->target;
        if (e->target != dispatch || e->lasti) continue;
        if (depth != PY_NO_INDEX && depth != e->depth) return 0;
        depth = e->depth;
        if (e->first < body_first) body_first = e->first;
        /* Suspension cleanup is an out-of-line protocol, not a source exit. */
        if (!py_gen_unreachable(&c->norm, e->first, e->end) && e->end > body_end) body_end = e->end;
    }
    if (unwind > c->norm.count || unwind <= clean || unwind - dispatch > GRAPH_LIMIT
        || body_first >= body_end || body_end >= dispatch) return 0;
    if (legacy)
    {
        if (dispatch && (ops[dispatch - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP
            && ops[dispatch - 1].target > dispatch && ops[dispatch - 1].target <= c->norm.count)
            unwind = ops[dispatch - 1].target;
        if (ops[unwind - 1].id != OP(RERAISE) || ops[unwind - 1].arg
            || !body_first || ops[body_first - 1].id != OP(SETUP_FINALLY)
            || ops[body_first - 1].target != dispatch || ops[body_end - 1].id != OP(POP_BLOCK)) return 0;
    }
    else if (unwind + 3 > c->norm.count || ops[unwind].id != OP(COPY) || ops[unwind].arg != 3
        || ops[unwind + 1].id != OP(POP_EXCEPT) || ops[unwind + 2].id != OP(RERAISE) || ops[unwind + 2].arg != 1) return 0;
    uint32_t normal = body_end;
    if ((ops[normal].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && ops[normal].target >= body_first && ops[normal].target < body_end) ++normal;
    if (normal >= dispatch || dispatch - normal > GRAPH_LIMIT) return 0;
    uint32_t clean_count = unwind - clean;
    uint32_t *map = (uint32_t *)xdc_arena_alloc(&s->arena, clean_count * sizeof(*map));
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, dispatch - normal);
    pair *queue = (pair *)xdc_arena_alloc(&s->arena, (2u * clean_count + 1u) * sizeof(*queue));
    if (!map || !seen || !queue) return -1;
    for (uint32_t i = 0; i < clean_count; i++) map[i] = PY_NO_INDEX;
    memset(seen, 0, dispatch - normal);
    size_t head = 0, tail = 1;
    queue[0] = (pair){clean, normal};
    uint32_t normal_end = normal, continuation = PY_NO_INDEX;
    bool branch = false;
    unsigned terminal_kind = 0;
    uint32_t pending_return = PY_NO_INDEX;
    bool threaded = false; /* K92 */
    while (head < tail)
    {
        if (!s->work) return -1;
        --s->work;
        pair p = queue[head++];
        uint32_t a = p.exceptional, b = p.normal;
        if (py_k92_threaded_exit(c, a, b, clean, dispatch, unwind)) /* K92 */
        {
            if (map[a - clean] == PY_NO_INDEX) map[a - clean] = b;
            threaded = true;
            continue;
        }
        if (a < clean || a >= unwind || b < normal || b >= dispatch) return 0;
        if (ops[a].id == OP(RERAISE) && !ops[a].arg
            && (none_exit(s, c, b) || (pending && ops[b].id == OP(RETURN_VALUE))))
        {
            unsigned kind = ops[b].id == OP(RETURN_VALUE) ? 2u : 1u;
            uint32_t length = kind == 2 ? 1u : 2u;
            if ((terminal_kind && terminal_kind != kind) || length > dispatch - b) return 0;
            terminal_kind = kind;
            if (kind == 2 && b < pending_return) pending_return = b;
            /* A terminal re-raise may correspond to several normal return
             * stubs. It has no effects or successors to duplicate. */
            if (map[a - clean] == PY_NO_INDEX) map[a - clean] = b;
            for (uint32_t j = 0; j < length; j++) seen[b + j - normal] = 1;
            if (b + length > normal_end) normal_end = b + length;
            continue;
        }
        /* A re-raise is the exceptional exit of the cleanup graph. On
         * normal completion all corresponding paths must reach one common
         * continuation, after every copied effect. The continuation itself
         * is recovered outside the finally suite. */
        if (ops[a].id == OP(RERAISE) && !ops[a].arg
            && (!legacy || ((ops[b].flags & (PY_JUMP | PY_COND)) == PY_JUMP && ops[b].target == unwind)))
        {
            if (continuation != PY_NO_INDEX && continuation != b) return 0;
            continuation = b;
            map[a - clean] = b;
            continue;
        }
        if (map[a - clean] != PY_NO_INDEX)
        {
            if (map[a - clean] != b) return 0;
            continue;
        }
        if (seen[b - normal]) return 0;
        map[a - clean] = b;
        seen[b - normal] = 1;
        if (ops[a].id != ops[b].id || ops[a].flags != ops[b].flags
            || ops[a].flags & (PY_SETUP | PY_STOP) || ops[a].id == OP(CHECK_EXC_MATCH)) return 0;
        if (ops[a].flags & PY_JUMP)
        {
            branch = true;
            if (tail >= 2u * clean_count + 1u) return 0;
            queue[tail++] = (pair){ops[a].target, ops[b].target};
            if (!(ops[a].flags & PY_COND)) continue;
        }
        else if (ops[a].arg != ops[b].arg) return 0;
        if (tail >= 2u * clean_count + 1u) return 0;
        queue[tail++] = (pair){a + 1, b + 1};
    }
    if (threaded && continuation == PY_NO_INDEX) return 0; /* K92 */
    if (continuation != PY_NO_INDEX)
    {
        if (normal_end != normal || continuation <= normal || continuation >= dispatch) return 0;
        if (!py_protected_cleanup_body(s, c, body_first, body_end, dispatch))
        {
            /* Leave established pending-exit templates available. Failure of
             * this new single-exit proof does not disprove those protocols. */
            return 0;
        }
        normal_end = continuation;
    }
    if (!branch || normal_end <= normal) return 0;
    /* The printed finally restores unwinding for the whole exceptional copy. */
    if (!legacy)
    {
        int covered = py_proof_cleanup_coverage(s, c, dispatch, unwind, depth);
        if (covered <= 0) return covered;
    }
    for (uint32_t i = 0; i < clean_count; i++) if (map[i] == PY_NO_INDEX) return 0;
    for (uint32_t i = normal; i < normal_end; i++) if (!seen[i - normal]) return 0;
    /* No branch may enter a cleanup copy below its common entry. */
    for (uint32_t i = 0; i < normal; i++)
    {
        if (!s->work) return -1;
        --s->work;
        if ((ops[i].flags & PY_JUMP) && ops[i].target > normal && ops[i].target < normal_end) return 0;
    }
    if (terminal_kind == 2 && normal_end != dispatch) return 0;
    bool forward = true, conditional = false;
    for (uint32_t pc = clean; pc < unwind; pc++)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[pc].flags & PY_JUMP)) continue;
        if (ops[pc].target <= pc) forward = false;
        if (ops[pc].flags & PY_COND)
        {
            conditional = true;
            if (!(ops[pc].flags & PY_POP)) forward = false;
        }
    }
    /* A pending return is printed only from a forward conditional cleanup
     * suite. Decline before registration so the caller can try the common
     * continuation reading of the same stub. */
    if (terminal_kind == 2 && !(forward && conditional)) return 0;
    if (!py_cleanup_graph_register(s, c, body_first, normal, normal_end, dispatch, unwind)) return -1;
    if (forward && conditional)
    {
        c->cleanups->graph_tail = true;
        c->cleanups->cleanup_first = clean; c->cleanups->cleanup_end = unwind;
    }
    if (terminal_kind == 2)
    {
        struct py_cleanup_region *r = c->cleanups;
        r->graph_pending = true;
        r->normal_tail = pending_return;
        r->cleanup_first = clean; r->cleanup_end = unwind;
        r->after = r->handler_end;
    }
    for (uint32_t i = 0; i < clean_count; i++)
        if (ops[clean + i].flags & PY_JUMP)
        {
            c->edges[clean + i] = (py_edge_annotation){PY_EDGE_CLONED_EXIT, map[i], 0};
            if (!legacy && (ops[clean + i].flags & (PY_JUMP | PY_COND)) == PY_JUMP && ops[clean + i].target < clean + i)
            {
                bool covered = false;
                for (size_t j = 0; j < c->exception_count; j++)
                {
                    if (!s->work) return -1;
                    --s->work;
                    const py_exception *e = c->exceptions + j;
                    if (e->first <= clean + i && clean + i < e->end && e->target == unwind) covered = true;
                }
                if (!covered)
                {
                    c->norm.ops[map[i]].cleanup_gap = c->norm.ops[clean + i].cleanup_gap = true;
                    c->norm.ops[map[i]].cleanup_copy_gap = c->norm.ops[clean + i].cleanup_copy_gap = true;
                }
            }
        }
    return 1;
}
/* One owner for a matched finally graph: the pending-return reading first,
 * then the established single-continuation reading of the same region. */
int py_cleanup_graph_prepare(py_source *s, py_code *c, uint32_t dispatch)
{
    int result = graph_prepare(s, c, dispatch, true);
    return result ? result : graph_prepare(s, c, dispatch, false);
}
