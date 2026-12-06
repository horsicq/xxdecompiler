/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k72.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_protected_flow.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_skeleton.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

bool py_k72_loop_candidate(const py_code *c)
{
    return c && c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && c->exception_count
        && c->exception_count <= 1024 && c->exceptions && !c->norm.generator
        && c->norm.ops && c->norm.count && c->norm.count <= 32768
        && c->block_count && c->block_count <= XDC_GRAPH_MAX_BLOCKS && c->block_at
        && c->block_first && c->loops && c->dominators && c->postdominators;
}

/* A newly recovered loop admits the entire code object, including earlier
 * statements and cold handlers. Validate their erased predicate spellings
 * too. Protected checked-local binding needs a separate proof. */
static bool code_tests(py_source *s, py_code *c)
{
    static const uint8_t masks[6] = {2, 10, 8, 7, 4, 12};
    const py_op *ops = c->norm.ops;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = ops + j;
        if (p->id == OP(LOAD_FAST_CHECK))
        {
            py_reason(c->result, p, "3.14 protected-loop checked local needs a whole-code binding proof");
            return false;
        }
        if (p->id == OP(COMPARE_OP))
        {
            bool decision = j + 1 < c->norm.count && (p[1].id == OP(POP_JUMP_IF_FALSE) || p[1].id == OP(POP_JUMP_IF_TRUE));
            if (p->arg >= 6 || p->raw.id != OP(COMPARE_OP)
                || p->raw_arg != ((p->arg << 5) | masks[p->arg] | ((p->flags & PY_BOOL) ? 16u : 0u))
                || ((p->flags & PY_BOOL) != 0) != decision)
            {
                py_reason(c->result, p, "3.14 protected-loop whole-code comparison flags are not compiler-proven");
                return false;
            }
        }
        if (p->id == OP(TO_BOOL))
        {
            uint32_t previous = j ? p[-1].id : 0;
            if (p->raw.id != OP(TO_BOOL) || p->raw_arg || previous == OP(COMPARE_OP)
                || previous == OP(IS_OP) || previous == OP(CONTAINS_OP) || previous == OP(UNARY_NOT)
                || previous == OP(CHECK_EXC_MATCH) || previous == OP(MATCH_MAPPING) || previous == OP(MATCH_SEQUENCE))
            {
                py_reason(c->result, p, "3.14 protected-loop truth conversion has no whole-code compiler spelling");
                return false;
            }
        }
        if (p->id != OP(POP_JUMP_IF_TRUE) && p->id != OP(POP_JUMP_IF_FALSE)) continue;
        if (j && p[-1].id == OP(CHECK_EXC_MATCH) && p[-1].raw.id == OP(CHECK_EXC_MATCH)
            && !p[-1].raw_arg && p->id == OP(POP_JUMP_IF_FALSE) && p->raw.id == p->id
            && p->flags == (PY_JUMP | PY_POP | PY_COND)) continue;
        if (!py314_test_input(c, j))
        {
            py_reason(c->result, p, "3.14 protected-loop predicate has no whole-code Boolean producer proof");
            return false;
        }
        uint32_t value = j ? j - 1 : 0;
        if (value && ops[value].id == OP(TO_BOOL)) --value;
        if (ops[value].id == OP(LOAD_CONST) || ops[value].id == OP(LOAD_SMALL_INT) || ops[value].id == OP(UNARY_NOT))
        {
            py_reason(c->result, p, "3.14 protected-loop predicate retains a folded constant or explicit negation");
            return false;
        }
    }
    return true;
}

bool py_k72_protected_loop(py_source *s, py_code *c, uint32_t first, uint32_t latch)
{
    if (!s || !py_k72_loop_candidate(c) || first >= latch || latch >= c->norm.count
        || c->norm.ops[latch].id != OP(JUMP_BACKWARD)
        || c->norm.ops[latch].raw.id != OP(JUMP_BACKWARD)
        || c->norm.ops[latch].flags != PY_JUMP || c->norm.ops[latch].target != first)
        return false;
    /* Reject before the whole-code admission and table scan. The shared
     * budget is never increased, even for nested candidate loops. */
    uint64_t cost = (uint64_t)(latch - first + 1) * (c->exception_count + 1) + c->norm.count;
    if (cost > 262144 || cost > s->work / 4 || !py_input_proof(s, c) || !code_tests(s, c)) return false;
    for (uint32_t j = first; j <= latch; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if (p->id == OP(LOAD_FAST_CHECK) || p->id == OP(JUMP_BACKWARD_NO_INTERRUPT)
            || !py314_test_input(c, j)) return false;
        if ((p->flags & PY_COND) && (p->raw.id != p->id
                || p->flags != (PY_JUMP | PY_COND | PY_POP))) return false;
        if (p->id == OP(TO_BOOL) && (p->raw.id != OP(TO_BOOL) || p->raw_arg)) return false;
    }
    /* Includes both decision evaluation and the interruptible latch.
     * Handler entries, mixed depth/lasti and protocol machinery are refused
     * by this existing original-table proof, including uncovered effects. */
    return py_protected_flow_uniform(s, c, first, latch + 1);
}

static int try_nop(py_source *s, py_code *c, py_stmt *st)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !st || st->kind != PS_TRY || !st->handlers
        || st->finalbody)
        return 0;
    py_stmt *last = st->body;
    while (last && last->next)
    {
        if (!s->work) return -1;
        --s->work; last = last->next;
    }
    if (!last || last->kind != PS_WHILE || last->orelse || !last->a) return 0;
    py_stmt *marker = st->orelse ? st->orelse : st->next;
    if (!marker || marker->kind != PS_PASS) return 0;
    uint32_t pc = PY_NO_INDEX;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (c->owners[j] != marker->identity) continue;
        if (pc != PY_NO_INDEX) return -1;
        pc = j;
    }
    if (!pc || pc >= c->norm.count) return 0;
    const py_op *ops = c->norm.ops;
    if (!last || last->kind != PS_WHILE || last->orelse || !last->a || ops[pc].id != OP(NOP)
        || ops[pc - 1].id != OP(JUMP_BACKWARD) || c->owners[pc - 1] != last->identity)
        return 0;
    /* With one normal exit the compiler retains POP_BLOCK's line as NOP
     * after optimization. Printing it as a pass would add another NOP.
     * Its exact original try boundary and source loop own this marker. */
    bool boundary = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (r->protected_end == pc) boundary = true;
    }
    uint32_t first = py_skeleton_condition_first(c, last->a), incoming = 0;
    if (!boundary
        || ops[pc].raw.id != OP(NOP) || ops[pc].raw_arg || ops[pc].flags
        || ops[pc - 1].raw.id != OP(JUMP_BACKWARD) || ops[pc - 1].flags != PY_JUMP
        || first >= pc - 1 || ops[pc - 1].target != first) goto refuse;
    for (size_t j = 0; j < c->exception_count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_exception *e = c->exceptions + j;
        if ((e->first <= pc && pc < e->end) || e->target == pc) goto refuse;
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP) || ops[j].target != pc) continue;
        if (j < first || j >= pc - 1 || ++incoming != 1 || !py314_test_input(c, j)
            || (ops[j].id != OP(POP_JUMP_IF_FALSE) && ops[j].id != OP(POP_JUMP_IF_TRUE) && ops[j].id != OP(POP_JUMP_IF_NONE)
                && ops[j].id != OP(POP_JUMP_IF_NOT_NONE))) goto refuse;
    }
    if (incoming != 1 || !code_tests(s, c)) goto refuse;
    if (st->orelse) st->orelse = marker->next;
    else st->next = marker->next;
    c->owners[pc] = st->identity;
    return 1;
refuse:
    py_reason(c->result, ops + pc, "3.14 protected while end marker lacks single-exit try provenance");
    return -1;
}

static bool markers(py_source *s, py_code *c, py_stmt *st, unsigned depth)
{
    if (depth >= 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_TRY && try_nop(s, c, st) < 0) return false;
        if (!markers(s, c, st->body, depth + 1) || !markers(s, c, st->orelse, depth + 1)
            || !markers(s, c, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!markers(s, c, h->body, depth + 1)) return false;
    }
    return true;
}
bool py_k72_markers(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->exception_count) return true;
    if (!markers(s, c, c->first, 0)) return false;
    c->last = NULL;
    for (py_stmt *st = c->first; st; st = st->next) c->last = st;
    return true;
}
