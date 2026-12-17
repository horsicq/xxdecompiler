/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_binding.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

/* Arena arrays retain their old backing stores. Geometric growth bounds the
 * retained allocation and copied work by a constant multiple of item count. */
bool py_shape_extend(py_source *s, py_expr *e, py_expr **items, size_t count)
{
    if (e->count > PY_MAX_OPS || count > PY_MAX_OPS - e->count || count > s->work) return false;
    size_t needed = e->count + count;
    if (needed > e->capacity)
    {
        size_t capacity = e->capacity ? e->capacity : 8;
        while (capacity < needed) capacity = capacity > PY_MAX_OPS / 2 ? PY_MAX_OPS : capacity * 2;
        if (e->count > s->work - count) return false;
        py_expr **array = py_items(s, capacity);
        if (!array) return false;
        if (e->count) memcpy(array, e->items, e->count * sizeof(*array));
        s->work -= e->count;
        e->items = array;
        e->capacity = capacity;
    }
    if (count) memmove(e->items + e->count, items, count * sizeof(*items));
    s->work -= count;
    e->count = needed;
    return true;
}

/* The pre-3.11 creation string is a fact of the creation bytecode even when
 * recovery stopped earlier in the enclosing body. Accept only the adjacent,
 * unique LOAD_CONST(code), LOAD_CONST(str), MAKE_FUNCTION protocol. */
bool py_shape_qualnames(py_source *s)
{
    for (size_t i = 0; i < s->count; i++)
    {
        py_code *parent = s->codes + i;
        if (parent->view.mode != XXBYTE_PYTHON_MODE(3, 10)) continue;
        for (size_t pc = 2; pc < parent->norm.count; pc++)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *ops = parent->norm.ops + pc;
            if (ops->id != OP(MAKE_FUNCTION) || ops[-1].id != OP(LOAD_CONST) || ops[-2].id != OP(LOAD_CONST)) continue;
            xxbyte_python_object object, qualobject;
            if (xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[-2].arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[-1].arg, &qualobject) != XXBYTE_STATUS_OK) return false;
            for (size_t j = parent->detached_first; j < s->count; j = s->codes[j].detached_next)
            {
                if (!s->work) return false;
                --s->work;
                py_code *child = s->codes + j;
                if (child->view.object != object) continue;
                const char *qual = py_text(s, qualobject, false);
                if (qual && !child->qualname) child->qualname = qual;
                else if (qual && strcmp(qual, child->qualname))
                    py_reason(child->result, ops, "legacy creation sites disagree on qualified name");
            }
        }
    }
    /* Class creation strings are short names on 3.10. Prove the lexical
     * prologue before recovering descendants, so nested class qualification
     * does not depend on completing the parent's body first. */
    for (size_t i = 0; i < s->count; i++)
    {
        py_code *c = s->codes + i;
        if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || i == s->root
            || (c->view.metadata.flags & 1u) || c->norm.count < 4) continue;
        const py_op *p = c->norm.ops;
        if (p[0].id != OP(LOAD_NAME) || p[1].id != OP(STORE_NAME)
            || p[2].id != OP(LOAD_CONST) || p[3].id != OP(STORE_NAME)) continue;
        xxbyte_python_object object;
        const char *names[3];
        uint32_t slots[3] = {p[0].arg, p[1].arg, p[3].arg};
        for (size_t j = 0; j < 3; j++)
        {
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], slots[j], &object) != XXBYTE_STATUS_OK) return false;
            names[j] = py_text(s, object, false);
        }
        if (!names[0] || !names[1] || !names[2] || strcmp(names[0], "__name__")
            || strcmp(names[1], "__module__") || strcmp(names[2], "__qualname__")) continue;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p[2].arg, &object) != XXBYTE_STATUS_OK) return false;
        const char *qual = py_text(s, object, false);
        if (qual && py_legacy_class_qualname(s, c, qual)) c->qualname = qual;
    }

    return true;
}

py_expr *py_shape_assert(py_source *s, const py_op *p, py_expr *value)
{
    if (p->id == OP(POP_JUMP_IF_TRUE)) return value;
    py_expr *test;
    if (p->id == OP(POP_JUMP_IF_FALSE))
    {
        test = py_new_expr(s, PE_UNARY);
        if (test) test->a = value, test->text = "not ";
        return test;
    }
    if (p->id != OP(POP_JUMP_IF_NONE) && p->id != OP(POP_JUMP_IF_NOT_NONE)) return NULL;
    py_expr *none = py_new_expr(s, PE_NAME);
    test = py_new_expr(s, PE_COMPARE);
    if (!none || !test) return NULL;
    none->text = "None";
    none->flags = 1;
    test->a = value;
    test->b = none;
    test->text = p->id == OP(POP_JUMP_IF_NONE) ? "is" : "is not";
    return test;
}

/* Two/three-value assignment uses a compiler permutation instead of a
 * materialized tuple. Snapshot the evaluation order before the permutation;
 * accept each target only when its store consumes that exact value identity. */
int py_shape_parallel_start(py_source *s, py_code *c, py_expr **stack, size_t count)
{
    if (c->parallel_assignment || (count != 2 && count != 3)) return 0;
    for (size_t i = 0; i < count; i++)
    {
        py_expr *v = stack[i];
        if (!v || (v->kind != PE_CONST && v->kind != PE_NAME && v->kind != PE_ATTR
                && v->kind != PE_SUB && v->kind != PE_CALL && v->kind != PE_BINARY
                && v->kind != PE_UNARY && v->kind != PE_LIST && v->kind != PE_TUPLE)
            || (i && stack[i - 1]->effect >= v->effect)) return 0;
    }
    py_expr *targets = py_new_expr(s, PE_TUPLE), *values = py_new_expr(s, PE_TUPLE);
    if (!targets || !values || !py_shape_extend(s, values, stack, count)) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_ASSIGN, targets, values);
    if (!st) return -1;
    c->parallel_assignment = st;
    c->parallel_next = 0;
    return 1;
}
bool py_shape_parallel_store(py_source *s, py_code *c, py_expr *target, py_expr *value, size_t remaining)
{
    py_stmt *st = c->parallel_assignment;
    if (target && target->kind == PE_TUPLE && c->exception_count)
    {
        py_reason(c->result, NULL, "parallel unpack in a protected suite has unproven cloned terminal continuations");
        return false;
    }
    if (!st || c->last != st || c->parallel_next >= st->b->count
        || remaining != st->b->count - c->parallel_next - 1 || st->b->items[c->parallel_next] != value
        || !py_shape_extend(s, st->a, &target, 1)) return false;
    if (++c->parallel_next == st->b->count) c->parallel_assignment = NULL;
    return true;
}

int py_shape_fast_parallel(py_source *s, py_code *c, uint32_t pc, uint32_t end, py_expr **stack)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || pc + 3 > end || c->parallel_assignment) return 0;
    for (size_t i = 0; i < 3; i++)
        if (c->norm.ops[pc + i].id != OP(STORE_FAST) || !stack[i]
            || (i && stack[i - 1]->effect >= stack[i]->effect)
            || stack[i]->kind == PE_NULL || stack[i]->kind == PE_FUNCTION || stack[i]->kind == PE_CLASS
            || stack[i]->kind == PE_ITERATOR || stack[i]->kind == PE_UNPACK) return 0;
    /* The compiler removes its SWAP only for distinct targets: a repeated
     * slot keeps the last source target, the reversed stores keep the first. */
    if (c->norm.ops[pc].arg == c->norm.ops[pc + 1].arg || c->norm.ops[pc].arg == c->norm.ops[pc + 2].arg
        || c->norm.ops[pc + 1].arg == c->norm.ops[pc + 2].arg)
    {
        py_reason(c->result, c->norm.ops + pc, "reversed parallel stores repeat a destination slot");
        return -1;
    }
    py_expr *targets = py_new_expr(s, PE_TUPLE), *values = py_new_expr(s, PE_TUPLE);
    py_expr *names[3];
    for (size_t i = 0; i < 3; i++)
    {
        names[2 - i] = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, c->norm.ops[pc + i].arg);
        if (!names[2 - i]) return -1;
    }
    if (!targets || !values || !py_shape_extend(s, targets, names, 3) || !py_shape_extend(s, values, stack, 3)) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_ASSIGN, targets, values);
    if (!st) return -1;
    for (size_t i = 0; i < 3; i++) c->owners[pc + i] = st->identity;
    return 1;
}

/* A newly admitted None assertion can reveal a shared, nonterminal exit
 * tail whose source spelling changes CPython's small-block cloning. Keep
 * that unproven branch history opaque until its continuation is recovered. */
static bool none_expr(py_source *s, const py_expr *e)
{
    xxbyte_python_object_desc d;
    return e && e->kind == PE_CONST && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool bare_nested_none(py_source *s, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        const py_stmt *body = st->body;
        if (st->kind == PS_IF && st->next && !st->orelse && body && body->kind == PS_TRY && !body->finalbody
            && body->handlers && !body->handlers->type && !body->handlers->next
            && body->next && body->next->kind == PS_RETURN && !body->next->next && none_expr(s, body->next->a)) return true;
        if (bare_nested_none(s, st->body, depth + 1) || bare_nested_none(s, st->orelse, depth + 1)
            || bare_nested_none(s, st->finalbody, depth + 1)) return true;
    }
    return false;
}
static bool fused_bare_none(py_source *s, const py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 11) || !c->tries) return false;
    bool fused = false, copy = false;
    for (uint32_t pc = 0; pc + 1 < c->norm.count; pc++)
        if (c->norm.ops[pc].id == OP(LOAD_GLOBAL) && (c->norm.ops[pc].flags & PY_NULL)
            && c->norm.ops[pc + 1].id == OP(LOAD_ATTR) && !(c->norm.ops[pc + 1].flags & PY_METHOD)) fused = true;
    if (!fused) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        uint32_t pc = r->protected_end;
        if (pc + 2 != r->dispatch || pc + 1 >= c->norm.count || c->norm.ops[pc].id != OP(LOAD_CONST)
            || c->norm.ops[pc + 1].id != OP(RETURN_VALUE) || !r->handlers->bare || r->handlers->following) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) == XXBYTE_STATUS_OK
            && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE) copy = true;
    }
    return copy && bare_nested_none(s, c->first, 0);
}
bool py_shape_assert_history(py_source *s, py_code *c)
{
    if (fused_bare_none(s, c))
    {
        py_reason(c->result, NULL, "bare-handler implicit None copies require an unfactored enclosing else");
        return false;
    }
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) return true;
    for (uint32_t i = 0; i + 1 < c->norm.count; i++)
    {
        const py_op *p = c->norm.ops + i;
        if ((p->flags & (PY_JUMP | PY_COND)) != PY_JUMP || p->target <= i + 1 || p->target >= c->norm.count) continue;
        uint32_t target = p->target;
        if (c->norm.ops[target].id == OP(RETURN_VALUE) || (target + 1 < c->norm.count
                && c->norm.ops[target].id == OP(LOAD_CONST) && c->norm.ops[target + 1].id == OP(RETURN_VALUE))) continue;
        for (uint32_t j = i + 1; j + 1 < target; j++)
        {
            if (!s->work) return false;
            --s->work;
            if ((c->norm.ops[j].id == OP(POP_JUMP_IF_NONE) || c->norm.ops[j].id == OP(POP_JUMP_IF_NOT_NONE))
                && c->norm.ops[j + 1].id == OP(LOAD_ASSERTION_ERROR))
            {
                py_reason(c->result, c->norm.ops + j, "None assertion arm shares an unproven nonterminal implicit-exit tail");
                return false;
            }
        }
    }
    return true;
}

bool py_shape_parallel_candidate(const py_code *c, uint32_t first, uint32_t end)
{
    for (uint32_t pc = first; pc < end && pc - first < 64; pc++)
    {
        const py_op *p = c->norm.ops + pc;
        if (p->id == OP(STORE_FAST) || p->id == OP(STORE_NAME) || p->id == OP(STORE_DEREF)
            || p->id == OP(STORE_GLOBAL) || p->id == OP(STORE_ATTR) || p->id == OP(STORE_SUBSCR)) return true;
        if ((p->flags & (PY_JUMP | PY_STOP)) || p->id == OP(COPY) || p->id == OP(SWAP)
            || p->id == OP(DUP_TOP_TWO) || p->id == OP(POP_TOP) || p->id == OP(POP_EXCEPT)
            || p->id == OP(RETURN_VALUE)) return false;
    }
    return false;
}

bool py_shape_raised_exit(py_source *s, const py_stmt *st)
{
    if (!st || st->kind != PS_IF || st->orelse || !st->body) return false;
    const py_stmt *last = st->body;
    while (last->next)
    {
        if (!s->work) return false;
        --s->work;
        last = last->next;
    }
    return last->kind == PS_RAISE;
}

/* The canonical empty bare handler has a POP_EXCEPT followed by a constant
 * return. Distinct integer/None exits cannot be copies of one constant
 * finally-return suite. No effectful or branching handler is admitted here. */
bool py_shape_except_return(py_source *s, const py_code *c, const py_try_region *r, uint32_t normal)
{
    const py_op *ops = c->norm.ops;
    uint32_t at = r->dispatch;
    if (c->cleanups || at > c->norm.count || c->norm.count - at < 5
        || ops[at].id != OP(PUSH_EXC_INFO) || ops[at + 1].id != OP(POP_TOP)
        || ops[at + 2].id != OP(POP_EXCEPT) || ops[at + 3].id != OP(LOAD_CONST)
        || ops[at + 4].id != OP(RETURN_VALUE)) return false;
    xxbyte_python_object a, b;
    xxbyte_python_object_desc x, y;
    if (!s->work) return false;
    --s->work;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[normal].arg, &a) != XXBYTE_STATUS_OK
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[at + 3].arg, &b) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK) return false;
    bool xi = (x.kind == XXBYTE_PYTHON_OBJECT_INT || x.kind == XXBYTE_PYTHON_OBJECT_LONG) && (x.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64);
    bool yi = (y.kind == XXBYTE_PYTHON_OBJECT_INT || y.kind == XXBYTE_PYTHON_OBJECT_LONG) && (y.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64);
    bool xb = x.kind == XXBYTE_PYTHON_OBJECT_TRUE || x.kind == XXBYTE_PYTHON_OBJECT_FALSE;
    bool yb = y.kind == XXBYTE_PYTHON_OBJECT_TRUE || y.kind == XXBYTE_PYTHON_OBJECT_FALSE;
    return (xi && ((yi && x.int64_value != y.int64_value) || y.kind == XXBYTE_PYTHON_OBJECT_NONE))
        || (xb && yb && x.kind != y.kind);
}

/* FOR_ITER remains a source loop when every body path terminates before a
 * backedge. Prove this forward DAG instead of requiring a natural-loop latch. */
bool py_shape_for_terminal(py_source *s, const py_code *c, uint32_t header)
{
    const py_op *ops = c->norm.ops;
    if (header >= c->norm.count || c->exception_count || c->norm.generator
        || ops[header].id != OP(FOR_ITER) || (ops[header].flags & PY_ASYNC_FOR)) return false;
    uint32_t end = ops[header].target;
    if (end <= header + 1 || end > c->norm.count) return false;
    uint32_t break_target = end, continuation = PY_NO_INDEX;
    if (break_target < c->norm.count && ops[break_target].id == OP(END_FOR))
    {
        ++break_target;
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && break_target < c->norm.count
            && ops[break_target].id == OP(POP_TOP)) ++break_target;
        if (break_target < c->norm.count
            && (ops[break_target].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP)
            continuation = ops[break_target].target;
    }
    uint8_t *good = (uint8_t *)xdc_arena_alloc(&s->arena, end - header);
    if (!good) return false;
    memset(good, 0, end - header);
    for (uint32_t pc = end; pc-- > header + 1;)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = ops + pc;
        bool exit = p->id == OP(RETURN_VALUE) || p->id == OP(RAISE_VARARGS);
        if (p->id == OP(FOR_ITER) || p->id == OP(YIELD_VALUE)) return false;
        if (p->flags & PY_JUMP)
        {
            /* A break leaves the iterator discard/END_FOR block after the
             * FOR_ITER exit. 3.10/3.11 discard it with the loop value and fall
             * through, so the final POP_TOP itself is that terminal edge. */
            if (!(p->flags & PY_COND) && (p->target == break_target
                    || (continuation != PY_NO_INDEX && p->target == continuation)))
            {
                exit = true;
            }
            else
            {
                if (p->target <= pc || p->target >= end || !good[p->target - header]) return false;
                exit = true;
                if (p->flags & PY_COND) exit = pc + 1 < end && good[pc + 1 - header];
            }
        }
        else if (p->id == OP(POP_TOP) && pc + 1 == end)
            exit = true;
        else if (!exit) exit = pc + 1 < end && good[pc + 1 - header];
        good[pc - header] = (uint8_t)exit;
    }
    return good[1] != 0;
}

/* An async-for suite whose every visible path terminates without a latch:
 * the generator step machinery is hidden and the remaining body ends in a
 * return/break discard. */
bool py_shape_async_for_terminal(const py_code *c, uint32_t header)
{
    const py_op *ops = c->norm.ops;
    if (!c->norm.generator || header >= c->norm.count || ops[header].id != OP(FOR_ITER)
        || !(ops[header].flags & PY_ASYNC_FOR)) return false;
    uint32_t end = ops[header].target;
    if (end <= header + 1 || end >= c->norm.count || ops[end].raw.id != OP(END_ASYNC_FOR)) return false;
    bool capture = false, terminal = false;
    for (uint32_t pc = header + 1; pc < end; pc++)
    {
        const py_op *p = ops + pc;
        if (p->flags & PY_GEN_SKIP) continue;
        if (terminal) return false;
        if (p->id == OP(YIELD_VALUE) || p->id == OP(FOR_ITER) || p->id == OP(SEND)) return false;
        if (p->flags & PY_JUMP) return false;
        if (p->flags & PY_STOP)
        {
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS) && p->id != OP(RERAISE)) return false;
            terminal = true;
            continue;
        }
        if (p->flags & (PY_COND | PY_SETUP | PY_GEN_EXPR)) return false;
        if (p->id == OP(STORE_FAST) || p->id == OP(STORE_DEREF) || p->id == OP(STORE_NAME)
            || p->id == OP(STORE_GLOBAL)) capture = true;
    }
    return capture && terminal;
}

/* CPython 3.12-3.14 thread an explicit continue and the implicit latch into
 * adjacent identical backedges. Its conditional optimizer reverses the test
 * when that source is compiled again. Preserve the source orientation with
 * one extra condition negation; ordinary branch proofs remain unchanged. */
bool py_shape_empty_continue(const py_code *c, uint32_t pc, const py_loop *loop)
{
    if (!loop || c->exception_count || c->norm.generator || c->view.mode < XXBYTE_PYTHON_MODE(3, 12)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 14) || pc + 2 >= c->norm.count) return false;
    const py_op *p = c->norm.ops + pc, *a = p + 1, *b = p + 2;
    return (p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(POP_JUMP_IF_FALSE)) && p->target == pc + 2
        && (a->flags & (PY_JUMP | PY_COND)) == PY_JUMP && (b->flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && a->target == loop->header && b->target == loop->header;
}

/* A source branch inside one proven natural loop can reach its join, return,
 * raise, or continue through that loop's exact header/latch. Other backedges
 * and protected regions retain their existing proofs. */
bool py_shape_loop_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const py_loop *loop)
{
    if (!loop || c->exception_count || c->norm.generator || !c->loops || first >= end
        || end > c->norm.count || join > c->norm.count || loop->header >= c->norm.count
        || !c->loops[(size_t)c->block_at[loop->header] * c->block_count + c->block_at[first]]) return false;
    size_t count = end - first, head = 0, tail = 0;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    uint32_t *queue = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*queue));
    if (!seen || !queue) return false;
    memset(seen, 0, count);
    queue[tail++] = first;
    seen[0] = 1;
    bool reached = false;
    while (head < tail)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t at = queue[head++];
        const py_op *p = c->norm.ops + at;
        if (p->flags & PY_STOP)
        {
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS)) return false;
            continue;
        }
        uint32_t next[2] = {at + 1, PY_NO_INDEX};
        if (p->flags & PY_JUMP)
        {
            next[0] = p->target;
            if (p->flags & PY_COND) next[1] = at + 1;
        }
        for (size_t edge = 0; edge < 2; edge++)
        {
            uint32_t to = next[edge];
            if (to == PY_NO_INDEX) continue;
            if (to == join) { reached = true; continue; }
            if (to == loop->header || to == loop->latch) continue;
            if (to <= at || to < first || to >= end) return false;
            if (!seen[to - first])
            {
                if (tail == count) return false;
                seen[to - first] = 1;
                queue[tail++] = to;
            }
        }
    }
    return reached;
}

/* A conditional callback can be cloned into ordinary calls on both arms by
 * the compiler. Its local attribute still requires LOAD_ATTR/CALL_FUNCTION,
 * rather than LOAD_METHOD/CALL_METHOD, even in a fully printed parent. */
bool py_shape_local_call(py_source *s, const py_code *c, py_expr *call)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || !(c->view.metadata.flags & 1u)
        || call->kind != PE_CALL || !call->a || call->a->kind != PE_ATTR
        || call->a->creation_op >= c->norm.count || call->creation_op >= c->norm.count) return true;
    const py_op *origin = c->norm.ops + call->a->creation_op;
    if (origin->id != OP(LOAD_ATTR) || (origin->flags & PY_METHOD)
        || c->norm.ops[call->creation_op].id == OP(CALL_FUNCTION_EX)
        || c->norm.ops[call->creation_op].id == OP(CALL_FUNCTION_KW)) return true;
    const py_expr *receiver = call->a->a;
    for (unsigned depth = 0; receiver && receiver->kind == PE_ATTR && depth < 64; depth++)
    {
        if (!s->work) return false;
        --s->work;
        receiver = receiver->a;
    }
        if (receiver && receiver->kind == PE_NAME && (receiver->flags & 0x200))
    {
        /* An actual local import already supplies the compiler binding. */
        for (size_t pc = 1; pc < c->norm.count; pc++)
        {
            if (!s->work) return false;
            --s->work;
            if (c->norm.ops[pc].id == OP(STORE_FAST) && c->norm.ops[pc].arg == receiver->arg
                && (c->norm.ops[pc - 1].id == OP(IMPORT_NAME) || c->norm.ops[pc - 1].id == OP(IMPORT_FROM))) return true;
        }
        /* The rewrite prints "(slot0 or callee)": only None and a string fold to the callee. */
        if (!py_proof_anchor(s, c))
        {
            py_reason(c->result, c->norm.ops + call->creation_op, "plain local call spelling has no reusable leading compiler-folded constant");
            return false;
        }
        call->flags |= PY_BIND_PLAIN_CALL | PY_BIND_SOURCE_CALL;
    }
    return true;
}
