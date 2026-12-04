/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* CPython 3.14 all()/any()/tuple() fast paths.
 *
 * For a call of the name all, any or tuple with one generator-expression
 * argument the 3.14 code generator emits an inlined loop guarded by an
 * identity test against the builtin:
 *
 *     LOAD_GLOBAL f; COPY 1; LOAD_COMMON_CONSTANT k; IS_OP 0; POP_JUMP_IF_FALSE S; NOT_TAKEN; POP_TOP
 *     [BUILD_LIST 0]  <generator creation>  FOR_ITER ... (inlined reduction) ... <tails>
 *  S: PUSH_NULL <generator creation> CALL 1  J: <continuation>
 *
 * The slow path S is the ordinary call. This pass proves the whole fast path
 * operation by operation (the guard, the identical generator creation, the
 * exact loop, the constants it loads, and tails that either jump to J or are
 * exact copies of the continuation ending in a return), then marks it as
 * compiler machinery so the slow call is recovered as f(<genexpr>). The
 * printed call regenerates the same fast path; the constant-order model adds
 * its two Boolean constants, and any such call shape that was not proven
 * here is refused there, so a call without the fast path is never printed in
 * a spelling that would gain one. */
#include "xxdecompiler_python_releases.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
#define MAX_TAIL 16u

static const char *const builtin[] = {NULL, NULL, "tuple", "all", "any"};

static bool same(const py_op *a, const py_op *b)
{
    return a->id == b->id && a->raw.id == b->raw.id && a->arg == b->arg && a->raw_arg == b->raw_arg && a->flags == b->flags
        && !(a->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR));
}
static bool constant_kind(py_source *s, const py_code *c, const py_op *p, xxbyte_python_object_kind kind)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return p->id == OP(LOAD_CONST) && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == kind;
}
static bool callee(py_source *s, const py_code *c, const py_op *p, const char *name)
{
    xxbyte_python_object object;
    const char *text;
    if (p->id == OP(LOAD_GLOBAL) ? (p->raw_arg & 1) != 0 : p->id != OP(LOAD_NAME)) return false;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], p->arg, &object) == XXBYTE_STATUS_OK
        && (text = py_text(s, object, false)) && !strcmp(text, name);
}
/* A fast-path tail ending at end: a jump to the join, or an exact copy of
 * the join's code up to and including a return. */
static bool tail(const py_code *c, uint32_t first, uint32_t end, uint32_t join)
{
    const py_op *ops = c->norm.ops;
    if (first >= end) return false;
    if (end - first == 1 && ops[first].id == OP(JUMP_FORWARD) && (ops[first].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && ops[first].target == join) return true;
    uint32_t n = end - first;
    if (n > MAX_TAIL || join + n > c->norm.count) return false;
    for (uint32_t k = 0; k < n; k++)
    {
        const py_op *a = ops + first + k, *b = ops + join + k;
        if (k + 1 == n)
        {
            if (a->id != OP(RETURN_VALUE) || b->id != OP(RETURN_VALUE) || a->raw.id != b->raw.id) return false;
        }
        else if (!same(a, b) || (a->flags & PY_STOP)) return false;
    }
    return true;
}

static bool same_owner(const py_exception *a, const py_exception *b)
{
    return (!a || !b) ? a == b : a->target == b->target && a->depth == b->depth && a->lasti == b->lasti;
}
/* Check the original graph facts before any instruction becomes silent.
 * NOT_TAKEN and the inlined loop's backward transfer are the compiler's
 * only permitted holes in an otherwise uniform protected fast path.
 * Copied exit tails instead keep the owner of each corresponding join op. */
static bool provenance(py_source *s, const py_code *c, uint32_t first, uint32_t slow, uint32_t call,
    uint32_t loop, uint32_t back, uint32_t a, uint32_t b, uint32_t d, uint32_t e,
    const py_exception *entries, size_t count, const py_exception *const *owners)
{
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        const py_op *op = c->norm.ops + j;
        if (!s->work) return false;
        --s->work;
        if ((op->flags & (PY_JUMP | PY_SETUP)) && op->target > first && op->target < slow
            && (j < first || j >= slow)) return false;
    }
    for (size_t j = 0; j < count; j++)
    {
        const py_exception *entry = entries + j;
        if (!s->work) return false;
        --s->work;
        if (entry->target > first && entry->target < slow) return false;
        uint32_t bounds[2] = {entry->first, entry->end};
        for (size_t k = 0; k < 2; k++)
        {
            uint32_t x = bounds[k];
            if (x <= first || x >= slow || x == first + 5 || x == back || x == back + 1) continue;
            /* A tail can cross a boundary only where its join copy does. */
            uint32_t start = x >= a && x < b ? a : x >= d && x < e ? d : PY_NO_INDEX;
            bool mirrored = false;
            if (start != PY_NO_INDEX)
                for (size_t m = 0; m < count; m++)
                {
                    if (!s->work) return false;
                    --s->work;
                    if ((k ? entries[m].end : entries[m].first) == call + 1 + x - start)
                        mirrored = true;
                }
            if (!mirrored) return false;
        }
    }
    for (uint32_t j = first; j <= call; j++)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t start = j >= a && j < b ? a : j >= d && j < e ? d : PY_NO_INDEX;
        if (start != PY_NO_INDEX)
        {
            if (c->norm.ops[j].id == OP(JUMP_FORWARD))
            {
                if (!same_owner(owners[j], owners[call])) return false;
            }
            else if (!same_owner(owners[j], owners[call + 1 + j - start])) return false;
        }
        else if (j != back || owners[j])
        {
            if (!same_owner(owners[j], owners[call])) return false;
        }
    }
    (void)loop;
    return true;
}

/* One proven fast path at the callee load i; returns the slow-path CALL
 * index or PY_NO_INDEX. */
static uint32_t match(py_source *s, py_code *c, uint32_t i,
    const py_exception *entries, size_t count, const py_exception *const *owners)
{
    const py_op *ops = c->norm.ops;
    size_t n = c->norm.count;
    if (i + 8 >= n || ops[i + 2].id != OP(LOAD_COMMON_CONSTANT)) return PY_NO_INDEX;
    uint32_t k = ops[i + 2].raw_arg;
    if (k < 2 || k > 4 || !callee(s, c, ops + i, builtin[k])) return PY_NO_INDEX;
    if (ops[i + 1].id != OP(COPY) || ops[i + 1].arg != 1 || ops[i + 3].id != OP(IS_OP) || ops[i + 3].raw_arg != 0
        || ops[i + 4].id != OP(POP_JUMP_IF_FALSE) || ops[i + 5].id != OP(POP_TOP)
        || ops[i + 5].offset != ops[i + 4].offset + ops[i + 4].raw.size + 2) return PY_NO_INDEX;
    uint32_t slow = ops[i + 4].target;
    if (slow <= i + 5 || slow >= n || ops[slow].id != OP(PUSH_NULL) || ops[slow].flags) return PY_NO_INDEX;
    uint32_t create = i + 6;
    if (k == 2)
    {
        if (ops[create].id != OP(BUILD_LIST) || ops[create].arg != 0) return PY_NO_INDEX;
        ++create;
    }
    /* The generator creation ends with GET_ITER; CALL 0 before FOR_ITER. */
    uint32_t loop = create;
    while (loop < slow && ops[loop].id != OP(FOR_ITER))
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        ++loop;
    }
    uint32_t length = loop - create;
    if (loop >= slow || length < 4 || ops[loop - 1].id != OP(CALL) || ops[loop - 1].raw_arg != 0 || ops[loop - 2].id != OP(GET_ITER)
        || (ops[create].id != OP(LOAD_CONST) && ops[create].id != OP(LOAD_FAST))) return PY_NO_INDEX;
    uint32_t call = slow + 1 + length;
    if (call >= n || ops[call].id != OP(CALL) || ops[call].raw.id != OP(CALL) || ops[call].raw_arg != 1 || ops[call].flags) return PY_NO_INDEX;
    bool code = false;
    for (uint32_t j = 0; j < length; j++)
    {
        if (!same(ops + create + j, ops + slow + 1 + j)) return PY_NO_INDEX;
        if (ops[create + j].id == OP(MAKE_FUNCTION))
        {
            if (code) return PY_NO_INDEX;
            code = true;
        }
    }
    if (!code) return PY_NO_INDEX;
    uint32_t join = call + 1, pc = loop, exit = ops[loop].target;
    if (!(ops[loop].flags & PY_JUMP)) return PY_NO_INDEX;
    if (k == 2)
    {
        /* FOR_ITER; LIST_APPEND 2; JUMP_BACKWARD; END_FOR; POP_ITER; CALL_INTRINSIC_1 6; tail */
        if (pc + 6 >= slow || ops[pc + 1].id != OP(LIST_APPEND) || ops[pc + 1].arg != 2
            || ops[pc + 2].id != OP(JUMP_BACKWARD) || ops[pc + 2].target != loop || exit != pc + 3
            || ops[pc + 3].raw.id != OP(END_FOR) || ops[pc + 4].raw.id != OP(POP_ITER)
            || ops[pc + 5].id != OP(CALL_INTRINSIC_1) || ops[pc + 5].arg != 6 || !tail(c, pc + 6, slow, join)) return PY_NO_INDEX;
        return provenance(s, c, i, slow, call, loop, pc + 2, pc + 6, slow, slow, slow,
            entries, count, owners) ? call : PY_NO_INDEX;
    }
    /* FOR_ITER; TO_BOOL; POP_JUMP_IF_{FALSE all, TRUE any} L2; NOT_TAKEN; JUMP_BACKWARD;
     * L2: POP_ITER; LOAD_CONST {False, True}; tail; L3: END_FOR; POP_ITER; LOAD_CONST {True, False}; tail */
    bool all = k == 3;
    if (pc + 5 >= slow || ops[pc + 1].id != OP(TO_BOOL) || ops[pc + 2].id != (all ? OP(POP_JUMP_IF_FALSE) : OP(POP_JUMP_IF_TRUE))
        || ops[pc + 3].id != OP(JUMP_BACKWARD) || ops[pc + 3].target != loop
        || ops[pc + 3].offset != ops[pc + 2].offset + ops[pc + 2].raw.size + 2) return PY_NO_INDEX;
    uint32_t found = ops[pc + 2].target;
    if (found != pc + 4 || ops[found].raw.id != OP(POP_ITER)
        || !constant_kind(s, c, ops + found + 1, all ? XXBYTE_PYTHON_OBJECT_FALSE : XXBYTE_PYTHON_OBJECT_TRUE)
        || exit <= found + 2 || exit + 3 > slow || ops[exit].raw.id != OP(END_FOR) || ops[exit + 1].raw.id != OP(POP_ITER)
        || !constant_kind(s, c, ops + exit + 2, all ? XXBYTE_PYTHON_OBJECT_TRUE : XXBYTE_PYTHON_OBJECT_FALSE)
        || !tail(c, found + 2, exit, join) || !tail(c, exit + 3, slow, join)) return PY_NO_INDEX;
    return provenance(s, c, i, slow, call, loop, pc + 3, found + 2, exit, exit + 3, slow,
        entries, count, owners) ? call : PY_NO_INDEX;
}

bool py314_fast_paths(py_source *s, py_code *c)
{
    if (c->view.mode != PY(14)) return true;
    py_op *ops = c->norm.ops;
    py_exception *entries = NULL;
    size_t count = 0;
    const py_exception **owners = NULL;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) { py_reason(c->result, NULL, "3.14 fast-path work limit"); return false; }
        --s->work;
        if (ops[i].id != OP(LOAD_COMMON_CONSTANT) || ops[i].raw_arg < 2) continue;
        if (!owners)
        {
            if (!py_exception_entries(&c->view, &c->norm, &s->arena, &entries, &count, c->result)) return false;
            owners = (const py_exception **)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(*owners));
            if (!owners) { py_reason(c->result, NULL, "3.14 fast-path ownership allocation limit"); return false; }
            memset(owners, 0, c->norm.count * sizeof(*owners));
            for (size_t k = 0; k < count; k++)
                for (uint32_t j = entries[k].first; j < entries[k].end; j++)
                {
                    if (!s->work) { py_reason(c->result, NULL, "3.14 fast-path ownership work limit"); return false; }
                    --s->work;
                    if (!owners[j]) owners[j] = entries + k;
                }
        }
        uint32_t call = i >= 2 ? match(s, c, i - 2, entries, count, owners) : PY_NO_INDEX;
        if (call == PY_NO_INDEX)
        {
            py_reason(c->result, ops + i, "3.14 common constant requires a proven compiler protocol");
            return false;
        }
        if (!c->fast_calls)
        {
            c->fast_calls = (uint8_t *)xdc_arena_alloc(&s->arena, c->norm.count);
            if (!c->fast_calls) { py_reason(c->result, NULL, "3.14 fast-path allocation limit"); return false; }
            memset(c->fast_calls, 0, c->norm.count);
        }
        c->fast_calls[call] = 1;
        uint32_t slow = ops[i + 2].target;
        for (uint32_t j = i - 1; j < slow; j++)
        {
            ops[j].id = OP(NOP);
            ops[j].flags = PY_GEN_SKIP | PY314_FAST_PATH;
        }
        i = slow;
    }
    return true;
}

/* The printed spelling f(<genexpr>) for f in all, any, tuple. */
int py314_fast_call(py_source *s, const py_code *c, const py_expr *e)
{
    (void)s;
    if (c->view.mode != PY(14) || !e || e->kind != PE_CALL || !e->a || e->a->kind != PE_NAME || !e->a->text
        || e->b || e->c || e->object || e->count != 1 || !e->items || !e->items[0] || e->items[0]->kind != PE_GENEXPR) return 0;
    int k = !strcmp(e->a->text, "tuple") ? 2 : !strcmp(e->a->text, "all") ? 3 : !strcmp(e->a->text, "any") ? 4 : 0;
    if (!k) return 0;
    if (!c->fast_calls || e->creation_op >= c->norm.count || !c->fast_calls[e->creation_op]) return -1;
    return k;
}
