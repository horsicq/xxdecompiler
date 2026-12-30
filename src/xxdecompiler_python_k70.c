/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k70.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_legacy_tests.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool none(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    return pc < c->norm.count && c->norm.ops[pc].raw.id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].raw_arg, &o) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, o, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
bool py_k70_async(const py_norm *n, const py_legacy_cleanup *r)
{
    return r && r->first >= 4 && r->first < n->count && n->ops[r->first].raw.id == OP(SETUP_ASYNC_WITH);
}
/* 3.6-3.8 retain one shared __aexit__ suite. It receives either a NULL
 * normal marker or the interpreter's pending exception/return state. The
 * original SETUP_ASYNC_WITH owns the block; BEFORE_ASYNC_WITH owns the source
 * header. The two await triples are proved separately by py_gen_prepare.
 * Do not contract any stack slot until the entire protocol is established. */
bool py_k70_async_plan(py_source *s, py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(8)) return true;
    if (!c->norm.generator) return true; /* Unclaimed cleanup machinery is refused by the legacy planner. */
    py_norm *n = &c->norm;
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    unsigned count = 0;
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        if (!tick(s)) goto refuse;
        if (n->ops[pc].raw.id != OP(SETUP_ASYNC_WITH)) continue;
        uint32_t h = n->ops[pc].target;
        if (!facts || ++count > 64 || pc < 4 || h <= pc + 1 || h >= n->count
            || n->count - h < 6 || py_legacy_cleanup_erased(n)) goto refuse;
        const py_op *p = n->ops;
        if (!n->generator || !(c->view.metadata.flags & (0x80u | 0x200u))
            || p[pc - 4].raw.id != OP(BEFORE_ASYNC_WITH) || p[pc - 3].raw.id != OP(GET_AWAITABLE)
            || !(p[pc - 3].flags & PY_GEN_EXPR) || !none(s, c, pc - 2) || p[pc - 1].raw.id != OP(YIELD_FROM)
            || p[h].raw.id != OP(WITH_CLEANUP_START) || p[h + 1].raw.id != OP(GET_AWAITABLE)
            || !(p[h + 1].flags & PY_GEN_EXPR) || !none(s, c, h + 2) || p[h + 3].raw.id != OP(YIELD_FROM)
            || p[h + 4].raw.id != OP(WITH_CLEANUP_FINISH) || p[h + 5].raw.id != OP(END_FINALLY)) goto refuse;
        bool normal = h >= pc + 3 && p[h - 2].raw.id == OP(POP_BLOCK)
            && (c->view.mode < PY(8) ? none(s, c, h - 1) : p[h - 1].raw.id == OP(BEGIN_FINALLY));
        /* 3.8 terminal return in an async with: body leaves its return value
         * on the stack, then an inline normal copy of the exit await runs
         * between POP_BLOCK and the shared final suite:
         * POP_BLOCK, ROT_TWO, BEGIN_FINALLY, WITH_CLEANUP_START, GET_AWAITABLE,
         * LOAD None, YIELD_FROM, WITH_CLEANUP_FINISH, POP_FINALLY, RETURN.
         * Neither return form preserves a value above the cleanup state:
         * ROT_TWO moved it below, or the constant is loaded afterwards. */
        bool return_copy = c->view.mode == PY(8) && !normal && h >= pc + 11
            && p[h - 10].raw.id == OP(POP_BLOCK) && p[h - 9].raw.id == OP(ROT_TWO)
            && p[h - 8].raw.id == OP(BEGIN_FINALLY) && p[h - 7].raw.id == OP(WITH_CLEANUP_START)
            && p[h - 6].raw.id == OP(GET_AWAITABLE) && (p[h - 6].flags & PY_GEN_EXPR)
            && none(s, c, h - 5) && p[h - 4].raw.id == OP(YIELD_FROM)
            && p[h - 3].raw.id == OP(WITH_CLEANUP_FINISH) && p[h - 2].raw.id == OP(POP_FINALLY) && !p[h - 2].raw_arg
            && p[h - 1].raw.id == OP(RETURN_VALUE);
        /* A constant return in a 3.8 async with loads the constant after the
         * inline normal exit cleanup and then returns it. */
        bool return_const = c->view.mode == PY(8) && !normal && h >= pc + 11
            && p[h - 10].raw.id == OP(POP_BLOCK) && p[h - 9].raw.id == OP(BEGIN_FINALLY)
            && p[h - 8].raw.id == OP(WITH_CLEANUP_START) && p[h - 7].raw.id == OP(GET_AWAITABLE)
            && (p[h - 7].flags & PY_GEN_EXPR) && none(s, c, h - 6)
            && p[h - 5].raw.id == OP(YIELD_FROM) && p[h - 4].raw.id == OP(WITH_CLEANUP_FINISH)
            && p[h - 3].raw.id == OP(POP_FINALLY) && !p[h - 3].raw_arg && p[h - 2].raw.id == OP(LOAD_CONST)
            && p[h - 1].raw.id == OP(RETURN_VALUE);
        if (!normal && !return_copy && !return_const
            && (c->view.mode >= PY(8) || p[h - 1].raw.id != OP(RETURN_VALUE))) goto refuse;
        uint32_t entry = pc - 4;
        uint32_t body_end = normal ? h - 2 : (return_copy || return_const) ? h - 10 : h, end = h + 5;
        for (uint32_t j = 0; j < n->count; ++j)
        {
            if (!tick(s)) goto refuse;
            const py_op *q = p + j;
            if (!(q->flags & PY_JUMP)) continue;
            uint32_t t = q->target;
            if ((j < entry || j > end) && t > entry && t <= end) goto refuse;
            if (j > pc && j < body_end && (t <= pc || t > body_end)) goto refuse;
            if (j >= body_end && j <= end) goto refuse;
        }
        py_legacy_cleanup *r = xdc_arena_alloc(&s->arena, sizeof(*r));
        if (!r) goto refuse;
        *r = (py_legacy_cleanup){pc, body_end, h, end, true, false, false, 0, facts->regions};
        if (return_copy) r->async_return = true, r->return_tail = h - 1;
        else if (return_const) r->async_return = true, r->return_tail = h - 2;
        facts->regions = r;
        if (!facts->roles)
        {
            facts->roles = xdc_arena_alloc(&s->arena, n->count);
            if (!facts->roles) goto refuse;
            memset(facts->roles, 0, n->count);
        }
        facts->roles[pc] = 1; /* preserve the exit/result pair at setup */
        if (normal)
        {
            facts->roles[body_end] = 2; /* drop the proven exit slot at POP_BLOCK */
            facts->roles[h - 1] = 1;
        }
        else if (return_copy)
        {
            for (uint32_t j = body_end; j < h; ++j) facts->roles[j] = 1;
        }
        else if (return_const)
        {
            for (uint32_t j = body_end; j < h - 2; ++j) facts->roles[j] = 1;
        }
        for (uint32_t j = h; j <= end; ++j) facts->roles[j] = 1;
        n->ops[end].flags &= ~PY_STOP;
    }
    return true;
refuse:
    py_reason(c->result, NULL, "legacy async with shared exit, await or suite boundary is not proven");
    return false;
}

/* The legacy generator publication guard admits only the completely claimed
 * manager regions. General try/except/finally suspension keeps its refusal. */
bool py_k70_async_only(py_source *s, const py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !c->cleanups || !c->exception_count) return false;
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
        if (!tick(s) || !r->with || !r->asynchronous) return false;
    for (size_t i = 0; i < c->exception_count; ++i)
        if (!tick(s) || !c->exception_claimed[i]) return false;
    return true;
}

/* Only 3.8 emits the shared final suite before visiting its protected body
 * in the compiler. Names, locals and constants are therefore allocated in
 * that order, even though the body precedes the final suite on the wire. */
bool py_k70_finally_first(const py_code *c)
{
    return c->view.mode == PY(8);
}

/* An earlier constant belongs to the compiler-visited final suite, not an
 * erased source operand. The final source traversal still proves all table
 * slots and first-use order independently; no unused slot is excused here. */
bool py_k70_final_constant(py_source *s, const py_code *c, uint32_t pc, uint32_t slot)
{
    if (!py_k70_finally_first(c) || pc >= c->norm.count || slot >= c->view.metadata.const_count) return false;
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(&c->norm); r; r = r->next)
    {
        if (!tick(s)) return false;
        if (r->with || r->binding || pc <= r->first || pc >= r->body_end || r->end > c->norm.count) continue;
        for (uint32_t j = r->dispatch; j < r->end; ++j)
        {
            if (!tick(s)) return false;
            if (c->norm.ops[j].raw.id == OP(LOAD_CONST) && c->norm.ops[j].raw_arg == slot) return true;
        }
    }
    return false;
}

/* A conditional jump directly to an earlier loop header can be a threaded
 * suite exit. Collapsing a different, large source statement to one line
 * disables the peephole pass for the entire scope. Reuse its bounded physical
 * line proof before admitting the newly visited 3.8 final-suite allocation. */
bool py_k70_lines(py_source *s, py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return true;
    if (!py_k70_finally_first(c) && !c->norm.generator) return true;
    /* Every async-with body is newly admitted on these releases. Its whole
     * scope must retain the peephole pass, including source statements before
     * acquisition and returns after suppression. */
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!tick(s)) goto limit;
        if (r->with && r->asynchronous)
        {
            py_legacy_test_lines_mark(c);
            return true;
        }
    }
    if (!py_k70_finally_first(c)) return true;
    bool final = false;
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(&c->norm); r; r = r->next)
    {
        if (!tick(s)) goto limit;
        if (!r->with && !r->binding) { final = true; break; }
    }
    if (!final) return true;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) goto limit;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_COND)) == (PY_JUMP | PY_COND) && p->target < pc)
        {
            py_legacy_test_lines_mark(c);
            break;
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "legacy final-suite line proof exceeds its work limit");
    return false;
}

/* 3.9 has no return NOP marker. A None/RETURN pair directly before the
 * exceptional manager dispatch is the protected suite's explicit return;
 * normal fallthrough instead jumps over that dispatch. The existing manager
 * recognizer has already proved acquisition, each exit call and suppression. */
bool py_k70_with_none_return(py_source *s, const py_code *c, const struct py_cleanup_region *r,
    uint32_t normal, uint32_t tail)
{
    if (c->view.mode != PY(9) || !r->with || !r->asynchronous || normal >= c->norm.count
        || c->norm.count - normal < 2 || normal + 2 != r->dispatch || tail >= c->norm.count
        || r->body_end >= normal || c->norm.ops[r->body_end].raw.id != OP(POP_BLOCK)
        || !none(s, c, normal) || c->norm.ops[normal + 1].raw.id != OP(RETURN_VALUE)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s))
        {
            py_reason(c->result, NULL, "legacy async manager return proof exceeds its work limit");
            return false;
        }
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & PY_JUMP) && p->target >= normal && p->target < normal + 2)
        {
            py_reason(c->result, p, "legacy async manager return has an alternate entry after its exit call");
            return false;
        }
    }
    return true;
}
