/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_plain.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_compose.h"
#include <string.h>
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_k53.h"
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_values314.h"
#include "xxdecompiler_python_k67.h"
#include "xxdecompiler_python_k80.h"
#include "xxdecompiler_python_k95.h" /* K95 */
#define OP(n) XXBYTE_PYTHON_ID_##n
#define TEST_CAP 64

static bool supported(const py_code *c)
{
    return !c->exception_count && !c->norm.generator
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13);
}
static bool chain_region_protected(const py_code *c, uint32_t first, uint32_t last)
{
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if ((e->target >= first && e->target < last) || (e->first < last && e->end > first)) return true;
    }
    return false;
}
static bool pop_test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)
        || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
/* Only an interruptible jump is a source loop edge or branch join here:
 * these unprotected proofs never print a send loop or a protected exit. */
static bool jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->id != OP(JUMP_BACKWARD_NO_INTERRUPT);
}
/* RETURN_CONST is normalized into LOAD_CONST, RETURN_VALUE. A raw pair is a
 * different compiler history (a late-folded value) and never a copy of it. */
static bool same_raw(const py_op *a, const py_op *b)
{
    return a->raw_opcode == b->raw_opcode && a->raw_arg == b->raw_arg;
}
static bool compiler_none_exit(const py_code *c, const py_op *load)
{
    return c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || (load->raw.id == OP(RETURN_CONST) && load[1].raw.id == OP(RETURN_CONST));
}
bool py_plain_value_entry(py_source *s, const py_code *c, uint32_t first, uint32_t pc, uint32_t join)
{
    if ((!supported(c) && !py314_unprotected_input(s, (py_code *)c)) || first > pc || pc >= join || join >= c->norm.count
        || c->norm.ops[join].id != OP(RETURN_VALUE)) return false;
    for (uint32_t j = 0; j < first; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if ((p->flags & PY_JUMP) && p->target > first && p->target < join) return false;
    }
    return true;
}
static void part(py_code *p, const py_code *c)
{
    *p = *c; p->first = p->last = NULL; p->seen_return = false; p->return_value = NULL;
}
static bool expression_op(const py_op *p)
{
    if (p->flags & (PY_JUMP | PY_STOP)) return false;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK): case OP(LOAD_DEREF):
    case OP(LOAD_GLOBAL): case OP(LOAD_NAME): case OP(LOAD_ATTR): case OP(LOAD_METHOD):
    case OP(PUSH_NULL): case OP(CALL): case OP(CALL_KW): case OP(CALL_FUNCTION):
    case OP(CALL_METHOD): case OP(CALL_FUNCTION_KW): case OP(PRECALL): case OP(KW_NAMES):
    case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(UNARY_NOT): case OP(UNARY_NEGATIVE):
    case OP(UNARY_POSITIVE): case OP(UNARY_INVERT): case OP(TO_BOOL): case OP(COMPARE_OP):
    case OP(IS_OP): case OP(CONTAINS_OP): case OP(BUILD_TUPLE):
    case OP(BUILD_SLICE): case OP(BINARY_SLICE): /* K95: slices in a cloned decision */
        return true;
    default: return false;
    }
}
static py_expr *combine(py_source *s, py_expr_kind kind, py_expr *a, py_expr *b, const char *text)
{
    py_expr *e = py_new_expr(s, kind);
    if (e) { e->a = a; e->b = b; e->text = text; e->first_op = a->first_op; }
    return e;
}
/* A duplicated tail has no loads or stores. Factoring it cannot move a name,
 * local or constant first use across the two operand arms. */
static bool continuation_op(const py_op *p)
{
    switch (p->id)
    {
    case OP(CALL): case OP(CALL_FUNCTION): case OP(CALL_METHOD): case OP(PRECALL):
    case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(UNARY_NEGATIVE):
    case OP(UNARY_POSITIVE): case OP(UNARY_INVERT): case OP(RETURN_VALUE):
    /* K48: a display or f-string built around the value. */
    case OP(BUILD_TUPLE): case OP(BUILD_LIST): case OP(BUILD_SET): case OP(BUILD_STRING):
    case OP(FORMAT_VALUE): case OP(FORMAT_SIMPLE):
        return true;
    default: return false;
    }
}
int py_plain_value_tail(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if ((!supported(c) && !py314_unprotected_input(s, c) && !py_k80_plain_candidate(c))
        || depth >= 64 || *top < 2 || pc >= end || end > c->norm.count
        || !pop_test(ops + pc)) return 0;
    /* A kept Boolean or comparison middle value is an existing expression
     * protocol, not a pending call/operator prefix for this tail proof. */
    if (stack[*top - 1] == stack[*top - 2]
        || (stack[*top - 1]->kind == PE_COMPARE && stack[*top - 2] == stack[*top - 1]->b)) return 0;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && ops[pc].id == OP(POP_JUMP_IF_TRUE)
        && stack[*top - 1]->kind == PE_COMPARE && stack[*top - 1]->text
        && (!strcmp(stack[*top - 1]->text, "is") || !strcmp(stack[*top - 1]->text, "is not")
            || !strcmp(stack[*top - 1]->text, "in") || !strcmp(stack[*top - 1]->text, "not in"))) return 0;
    uint32_t target = ops[pc].target;
    if (target <= pc + 2 || target + 1 >= end) return 0;
    bool raise_value = ops[target - 1].id == OP(RAISE_VARARGS) && ops[target - 1].arg == 1
        && py314_value_input(s, c);
    if (ops[target - 1].id != OP(RETURN_VALUE) && !raise_value) return 0;
    uint32_t finish = target;
    while (finish < end && !(ops[finish].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work; ++finish;
    }
    if (finish >= end || ops[finish].id != ops[target - 1].id || ops[finish].arg != ops[target - 1].arg) return 0;
    ++finish;
    if (c->exception_count && !py_k80_plain_tail(s, c, pc, finish, loop)) return 0;
    /* A duplicated ** call merges exactly one mapping into the pending
     * keywords. Keep the merge and call together, after the selected
     * operand, so neither branch mutates that shared dictionary. */
    bool expanded = !c->exception_count && !raise_value && target > pc + 4 && finish > target + 3
        && stack[*top - 2]->kind == PE_DICT
        && ops[target - 2].id == OP(CALL_FUNCTION_EX)
        && (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) || ops[target - 2].raw_arg == 1)
        && ops[target - 3].id == OP(DICT_MERGE) && ops[target - 3].arg == 1;
    uint32_t length = 0;
    while (length < target - pc - 2 && length < finish - target - 1 && (!expanded || length < 3))
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *a = ops + target - length - 1, *b = ops + finish - length - 1;
        if (!(continuation_op(a) || expanded || (raise_value && a->id == OP(RAISE_VARARGS) && a->arg == 1)
                || py_k53_tail_op(s, c, a, length)) /* K53 */
            || a->id != b->id || a->arg != b->arg || a->flags != b->flags || !same_raw(a, b)) break;
        ++length;
    }
    if (!length || (expanded && length != 3)) return 0;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && length > 4) return 0;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if ((ops[j].flags & PY_JUMP) && ops[j].target > pc && ops[j].target < finish
            && !(j == pc && ops[j].target == target)) return 0;
    }
    size_t base = *top - 1, lt = base, rt = base;
    py_expr **left = py_items(s, PY_MAX_STACK), **right = py_items(s, PY_MAX_STACK);
    py_code l, r, tail;
    part(&l, c); part(&r, c); part(&tail, c);
    if (!left || !right) return -1;
    memcpy(left, stack, base * sizeof(*left)); memcpy(right, stack, base * sizeof(*right));
    if (!py_recover_range(s, &l, index, pc + 1, target - length, left, &lt, loop, depth + 1)
        || !py_recover_range(s, &r, index, target, finish - length, right, &rt, loop, depth + 1)
        || l.first || r.first || lt != base + 1 || rt != base + 1) return -1;
    for (size_t j = 0; j < base; ++j) if (left[j] != stack[j] || right[j] != stack[j]) return -1;
    py_expr *test = stack[base], *value;
    test = py_branch_condition(s, ops + pc, test);
    value = test ? combine(s, PE_CONDITIONAL, test, left[base], NULL) : NULL;
    if (value) value->c = right[base];
    if (!value) return -1;
    left[base] = value; lt = base + 1;
    if (!py_recover_range(s, &tail, index, target - length, target, left, &lt, loop, depth + 1)
        || !tail.seen_return || lt) return -1;
    if (!py314_value_join_record(s, c, value, target - length, finish - length, length))
    {
        py_reason(c->result, ops + pc, "3.14 duplicated conditional continuation or join budget is not proven");
        return -1;
    }
    if (c->last) c->last->next = tail.first; else c->first = tail.first;
    c->last = tail.last; c->seen_return = true; c->return_value = tail.return_value;
    for (uint32_t j = 0; j < length; ++j) c->owners[finish - length + j] = c->owners[target - length + j];
    c->owners[pc] = value->identity;
    *top = 0; *after = finish;
    return 1;
}

typedef struct decision
{
    uint32_t first, test, yes, no;
    py_expr *value;
} decision;

int py_plain_for_guard(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if ((!supported(c) && !(c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !c->exception_count && !c->norm.generator))
        || depth >= 64 || !loop || loop->form != 1 || pc + 2 >= end
        || loop->latch == PY_NO_INDEX || end != loop->latch + 1
        || !test || test->kind != PE_COMPARE || !test->text
        || (strcmp(test->text, "is") && strcmp(test->text, "is not")
            && strcmp(test->text, "in") && strcmp(test->text, "not in"))
        || ops[pc].id != OP(POP_JUMP_IF_TRUE) || ops[pc].target != pc + 2
        || !jump(ops + pc + 1) || ops[pc + 1].target != loop->header
        || (ops[end - 1].id != OP(RETURN_VALUE) && ops[end - 1].id != OP(RAISE_VARARGS))) return 0;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
        for (uint32_t j = pc; j < end; j++)
        {
            if (!s->work) return -1;
            --s->work;
            if (!py314_test_input(c, j)) return 0;
        }
    py_code body; part(&body, c);
    py_expr **stack = py_items(s, PY_MAX_STACK); size_t top = 0;
    if (!stack || !py_recover_range(s, &body, index, pc + 2, end, stack, &top, loop, depth + 1)
        || top || !body.first || !(body.seen_return || (body.last && body.last->kind == PS_BREAK))) return -1; /* K42: break + cloned exit */
    py_stmt *st = py_add_stmt(s, c, PS_IF, test, NULL);
    if (!st) return -1;
    st->body = body.first;
    c->owners[pc] = c->owners[pc + 1] = st->identity;
    c->edges[pc + 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    return 1;
}

/* A straight-line block of at most four compiler instructions that ends
 * the scope. PUSH_NULL is still a separate instruction when the 3.13
 * compiler copies such blocks. Returns -1 when the work budget ends. */
static int small_exit(py_source *s, const py_op *ops, uint32_t first, uint32_t end)
{
    uint32_t size = 0;
    for (uint32_t j = first; j < end; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        size += (ops[j].flags & PY_NULL) ? 2u : 1u;
        if (size > 4 || (ops[j].flags & PY_JUMP)) return 0;
        if (ops[j].flags & PY_STOP) return 1;
    }
    return 0;
}
/* Short terminal suites are copied into more than one edge of a chain.
 * Keep raw instruction identity, including RETURN_CONST versus LOAD_CONST
 * followed by RETURN_VALUE, and account for a compiler jump placeholder. */
bool py_plain_chain_copy(const py_code *c, uint32_t copy, uint32_t stop, uint32_t original, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (copy >= stop || stop > end || original >= end) return false;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && ops[copy].id == OP(NOP)) ++copy;
    uint32_t length = stop - copy;
    if (!length || length > 4 || length > end - original || ops[stop - 1].id != OP(RETURN_VALUE)) return false;
    for (uint32_t j = 0; j < length; j++)
    {
        const py_op *a = ops + copy + j, *b = ops + original + j;
        if ((a->flags & PY_JUMP) || a->id != b->id || a->arg != b->arg || a->flags != b->flags || !same_raw(a, b)) return false;
    }
    return true;
}

/* A chained while test has two ways to fail. The first discards the
 * duplicated middle operand. A bottom-tested loop repeats that cleanup,
 * with a true edge back to the body. In 3.14 the body jumps to the header. */
static bool chain_loop_tail(py_source *s, const py_code *c, uint32_t first, uint32_t pc,
    uint32_t final, uint32_t body, uint32_t failure, uint32_t end, uint32_t *tail, uint32_t *latch)
{
    const py_op *ops = c->norm.ops;
    if (first >= pc || body + 1 >= failure || failure >= end) return false;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
    {
        if (!jump(ops + failure - 1) || ops[failure - 1].target != first) return false;
    }
    else if (ops[failure - 1].id != OP(POP_TOP)) return false;
    uint32_t test = body;
    while (test < failure && !(ops[test].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return false;
        --s->work; ++test;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
    {
        if (test + 1 != failure) return false;
        *tail = *latch = test;
        return true;
    }
    if (test - body <= pc - first || final - pc >= failure - test) return false;
    uint32_t clone = test - (pc - first), last = clone + (final - first);
    for (uint32_t j = first; j < final; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *a = ops + j, *b = ops + clone + (j - first);
        if (a->id != b->id || a->flags != b->flags) return false;
        if (a->flags & PY_JUMP)
        {
            if (a->id != OP(POP_JUMP_IF_FALSE) || a->target != ops[pc].target || b->target != failure - 1) return false;
        }
        else if (a->arg != b->arg || !same_raw(a, b)) return false;
    }
    uint32_t back = last;
    if (ops[last].id == OP(POP_JUMP_IF_FALSE))
    {
        if (last + 2 >= failure || ops[last].target != last + 2 || !jump(ops + last + 1)) return false;
        ++back;
    }
    else if (ops[last].id != OP(POP_JUMP_IF_TRUE)) return false;
    if (ops[back].target != body || back + 1 >= failure - 1) return false;
    uint32_t copy = back + 1;
    if (!(copy + 1 == failure - 1 && jump(ops + copy) && ops[copy].target == failure)
        && !py_plain_chain_copy(c, copy, failure - 1, failure, end)) return false;
    *tail = clone; *latch = back;
    return true;
}

int py_plain_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if ((!supported(c) && !py314_unprotected_input(s, c)) || depth >= 64 || *top != 2 || pc >= end || end > c->norm.count
        || ops[pc].id != OP(POP_JUMP_IF_FALSE) || stack[1]->kind != PE_COMPARE
        || stack[0] != stack[1]->b) return 0;
    uint32_t cleanup = ops[pc].target;
    if (cleanup <= pc + 2 || cleanup + 1 >= end || ops[cleanup].id != OP(POP_TOP)) return 0;
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), **values = py_items(s, PY_MAX_STACK);
    if (!chain || !values || !(chain->items = py_items(s, TEST_CAP))) return -1;
    chain->items[chain->count++] = stack[1]; chain->first_op = stack[1]->first_op;
    values[0] = stack[0]; size_t vt = 1;
    uint32_t at = pc + 1, final = PY_NO_INDEX;
    uint32_t tests[TEST_CAP]; unsigned count = 0;
    while (at < cleanup && chain->count < TEST_CAP)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == cleanup || ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
        py_expr *middle = values[0]; py_code term; part(&term, c);
        if (!py_recover_range(s, &term, index, at, next, values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        tests[count++] = next;
        if (!vt) { final = next; break; }
        if (vt != 1 || values[0] != comparison->b || ops[next].target != cleanup) return 0;
        at = next + 1;
    }
    if (final == PY_NO_INDEX || final + 1 >= cleanup || !jump(ops + final + 1)) return 0;
    uint32_t body = ops[final + 1].target, failure = ops[final].target;
    if (body <= cleanup + 1 || body >= failure || (failure >= end && !py_k95_chain_end(c, failure, end))) return 0; /* K95 */
    uint32_t copy = cleanup + 1, length = 0;
    bool stub = jump(ops + copy) && ops[copy].target == failure && copy + 1 == body;
    /* K48: inside a loop the failure block can itself be the latch; the
     * cleanup then carries a copy of that backward jump. */
    if (!stub && loop && jump(ops + copy) && copy + 1 == body && jump(ops + failure)
        && ops[copy].target == loop->header && ops[failure].target == loop->header) stub = true;
    /* A true suite ending in a forward jump past the false target is the
     * joined if/else layout (`if C: X else: Y` then a continuation), not this
     * no-else proof. Leave it for py_plain_chain_branch. */
    if (stub)
        for (uint32_t j = body; j < failure; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            if (jump(ops + j) && ops[j].target > failure && ops[j].target <= end) return 0;
        }
    /* This proof spells no else suite. A module or class body cannot spell
     * a terminal return of the true suite, so the continuation would wrongly
     * follow it. The 3.13 compiler copies a small scope-leaving block over a
     * jump to it: without an else suite a small terminal true suite would
     * directly follow the tests and a small continuation would replace the
     * cleanup jump. A jump stub around either is therefore the if/else
     * layout. Leave both to other proofs. */
    if (ops[failure - 1].flags & PY_STOP)
    {
        if (!(c->view.metadata.flags & 1u)) return 0;
        if (stub && c->view.mode >= XXBYTE_PYTHON_MODE(3, 13))
        {
            int small = small_exit(s, ops, body, failure);
            if (!small) small = small_exit(s, ops, failure, end);
            if (small) return small < 0 ? -1 : 0;
        }
    }
    if (!stub)
    {
        length = body - copy;
        /* K48: a copied raise suffix ends the frame as well. */
        if (length > (failure < end ? end : c->norm.count) - failure || !length /* K95: failure may be the end */
            || (ops[body - 1].id != OP(RETURN_VALUE) && ops[body - 1].id != OP(RAISE_VARARGS))) return 0;
        for (uint32_t j = 0; j < length; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            const py_op *a = ops + copy + j, *b = ops + failure + j;
            if ((a->flags & PY_JUMP) || a->id != b->id || a->arg != b->arg || a->flags != b->flags || !same_raw(a, b)) return 0;
            /* 3.12 and 3.13 clone a constant return only as RETURN_CONST. */
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) && j && a->id == OP(RETURN_VALUE) /* K98: 3.14 has no RETURN_CONST */
                && a->raw.id != OP(RETURN_CONST) && a[-1].id == OP(LOAD_CONST)) return 0;
        }
    }
    uint32_t tail = failure, latch = PY_NO_INDEX;
    bool repeated = chain_loop_tail(s, c, chain->first_op, pc, final, body, failure, end, &tail, &latch);
    for (uint32_t j = body; j < tail; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].id == OP(FOR_ITER) || ((ops[j].flags & PY_JUMP) && ops[j].target <= j)) return 0;
    }
    if (!stub && length == 2 && ops[copy].id == OP(LOAD_CONST)
        && ops[copy + 1].id == OP(RETURN_VALUE) && (loop || end != c->norm.count) && failure != end)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[copy].arg, &object)
                != XXBYTE_STATUS_OK || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return -1;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) return 0;
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        if (ops[j].target >= pc + 1 && ops[j].target < body
            && !(j >= pc && j <= final && pop_test(ops + j) && ops[j].target == cleanup)) return 0;
        if (repeated && (j < chain->first_op || j >= failure)
            && ops[j].target > chain->first_op && ops[j].target < failure) return 0;
    }
    py_code inner; part(&inner, c); vt = 0;
    py_loop child = {chain->first_op, failure, failure, latch, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, loop};
    if (!py_recover_range(s, &inner, index, body, tail, values, &vt, repeated ? &child : loop, depth + 1)
        || vt || !inner.first) return -1;
    py_stmt *st = py_add_stmt(s, c, repeated ? PS_WHILE : PS_IF, chain, NULL);
    if (!st) return -1;
    st->body = inner.first;
    c->owners[pc] = c->owners[final + 1] = c->owners[cleanup] = st->identity;
    for (unsigned j = 0; j < count; ++j) c->owners[tests[j]] = st->identity;
    for (uint32_t j = copy; j < body; ++j) c->owners[j] = st->identity;
    if (repeated)
    {
        for (uint32_t j = tail; j < failure; ++j) c->owners[j] = st->identity;
        c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, ops[latch].target, st->identity};
    }
    *top = 0; *after = failure;
    /* A cloned terminal None instead of a jump to the common continuation
     * proves the compiler's implicit falloff spelling. An explicit trailing
     * return None changes that cleanup edge on 3.11. Consume only the exact
     * final two-op continuation, never an enclosing or loop continuation. */
    if (!loop && end == c->norm.count && !stub && length == 2 && failure + 2 == end
        && ops[failure].id == OP(LOAD_CONST) && ops[failure + 1].id == OP(RETURN_VALUE)
        && compiler_none_exit(c, ops + failure) && py_k95_chain_falloff(c, failure)) /* K95 */
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[failure].arg, &object)
                != XXBYTE_STATUS_OK || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return -1;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE)
        {
            c->owners[failure] = c->owners[failure + 1] = st->identity;
            c->return_value = py_constant(s, object);
            if (!c->return_value) return -1;
            c->seen_return = true; *after = end;
        }
    }
    return 1;
}


/* Structural equality for the simple statements that the compiler copies as
 * a shared continuation tail. Complex/definition expressions are excluded. */
static bool chain_same_expr(const py_expr *a, const py_expr *b, unsigned depth)
{
    if (a == b) return true;
    if (!a || !b || depth >= 32 || a->kind != b->kind || a->flags != b->flags || a->arg != b->arg
        || a->object != b->object || a->count != b->count || a->code != b->code
        || a->clauses || b->clauses || a->type_params || b->type_params
        || a->deferred_annotations || b->deferred_annotations) return false;
    if ((a->text == NULL) != (b->text == NULL) || (a->text && strcmp(a->text, b->text))) return false;
    switch (a->kind)
    {
    case PE_FUNCTION: case PE_CLASS: case PE_BUILD_CLASS: case PE_CLOSURE: case PE_COMPREHENSION:
    case PE_GENEXPR: case PE_GEN_INPUT: case PE_GEN_FOR: case PE_GEN_IF: case PE_TYPE_PARAM:
    case PE_TYPE_ALIAS: case PE_GENERIC_BASE: case PE_TYPE_DEFAULT: case PE_ANNOTATION: case PE_FOLDED314:
    case PE_TEMPLATE: case PE_INTERPOLATION: case PE_PATTERN: case PE_RENDERED: case PE_YIELD:
    case PE_YIELD_FROM: case PE_AWAIT: case PE_WALRUS: case PE_ITERATOR:
        return false;
    default: break;
    }
    for (size_t i = 0; i < a->count; ++i)
        if (!a->items || !b->items || !chain_same_expr(a->items[i], b->items[i], depth + 1)) return false;
    return chain_same_expr(a->a, b->a, depth + 1) && chain_same_expr(a->b, b->b, depth + 1)
        && chain_same_expr(a->c, b->c, depth + 1);
}
static bool chain_same_stmt(const py_stmt *a, const py_stmt *b)
{
    if (!a || !b || a->kind != b->kind || a->flags != b->flags || a->body || b->body || a->orelse || b->orelse
        || a->finalbody || b->finalbody || a->handlers || b->handlers) return false;
    if (a->kind != PS_EXPR && a->kind != PS_ASSIGN && a->kind != PS_RETURN && a->kind != PS_RAISE
        && a->kind != PS_DELETE) return false;
    return chain_same_expr(a->a, b->a, 0) && chain_same_expr(a->b, b->b, 0) && chain_same_expr(a->c, b->c, 0);
}
static void chain_map_owner_expr(py_code *c, const py_expr *from, const py_expr *to)
{
    if (!from || !to) return;
    for (uint32_t j = 0; j < c->norm.count; ++j)
        if (c->owners[j] == from->identity) c->owners[j] = to->identity;
    for (size_t i = 0; i < from->count; ++i) chain_map_owner_expr(c, from->items[i], to->items[i]);
    chain_map_owner_expr(c, from->a, to->a);
    chain_map_owner_expr(c, from->b, to->b);
    chain_map_owner_expr(c, from->c, to->c);
}
static void chain_map_owner_stmt(py_code *c, const py_stmt *from, const py_stmt *to)
{
    for (uint32_t j = 0; j < c->norm.count; ++j)
        if (c->owners[j] == from->identity) c->owners[j] = to->identity;
    chain_map_owner_expr(c, from->a, to->a);
    chain_map_owner_expr(c, from->b, to->b);
    chain_map_owner_expr(c, from->c, to->c);
}
/* Both terminal arms end in the compiler's copy of one shared continuation.
 * Detach that simple statement suffix from both arms and return it for
 * printing once after the if statement. */
static py_stmt *chain_factor_tail(py_code *c, py_code *yes, py_code *no)
{
    enum { CAP = 128 };
    py_stmt *ya[CAP], *na[CAP];
    size_t ny = 0, nn = 0;
    for (py_stmt *st = yes->first; st; st = st->next) { if (ny == CAP) return NULL; ya[ny++] = st; }
    for (py_stmt *st = no->first; st; st = st->next) { if (nn == CAP) return NULL; na[nn++] = st; }
    if (!ny || !nn || (ya[ny - 1]->kind != PS_RETURN && ya[ny - 1]->kind != PS_RAISE)) return NULL;
    size_t k = 0;
    while (k + 1 < ny && k + 1 < nn && chain_same_stmt(ya[ny - 1 - k], na[nn - 1 - k])) ++k;
    if (!k) return NULL;
    ya[ny - k - 1]->next = NULL;
    na[nn - k - 1]->next = NULL;
    for (size_t i = 0; i < k; ++i) chain_map_owner_stmt(c, na[nn - k + i], ya[ny - k + i]);
    return ya[ny - k];
}
/* A positive chained comparison used as a statement condition:
 *   if a < b < c: ... else: ...
 * Every test before the last jumps to one cleanup `POP_TOP`; the false path
 * from that cleanup reaches the else suite, either by falling through or by
 * one forward jump. The true suite either ends the enclosing scope (copied
 * terminal continuation) or jumps to the join after the else suite. Earlier
 * handlers own the no-else layouts; this one only adds the if/else shape. */
int py_plain_chain_branch(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    bool protected_input = c->exception_count && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14);
    if ((!supported(c) && !py314_unprotected_input(s, c) && !protected_input) || depth >= 64 || *top != 2
        || pc >= end || end > c->norm.count || ops[pc].id != OP(POP_JUMP_IF_FALSE) || !stack[1]
        || stack[1]->kind != PE_COMPARE || stack[0] != stack[1]->b) return 0;
    uint32_t cleanup = ops[pc].target;
    if (cleanup <= pc + 2 || cleanup + 1 >= end || ops[cleanup].id != OP(POP_TOP)) return 0;
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), **values = py_items(s, PY_MAX_STACK);
    if (!chain || !values || !(chain->items = py_items(s, TEST_CAP))) return -1;
    chain->items[chain->count++] = stack[1]; chain->first_op = stack[1]->first_op;
    values[0] = stack[0]; size_t vt = 1;
    uint32_t at = pc + 1, final = PY_NO_INDEX, tests[TEST_CAP]; unsigned count = 0;
    while (at < cleanup && chain->count < TEST_CAP)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == cleanup || ops[next].id != OP(POP_JUMP_IF_FALSE)) return 0;
        py_expr *middle = values[0]; py_code term; part(&term, c);
        if (!py_recover_range(s, &term, index, at, next, values, &vt, loop, depth + 1) || term.first
            || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        tests[count++] = next;
        if (!vt) { final = next; break; }
        if (vt != 1 || values[0] != comparison->b || ops[next].target != cleanup) return 0;
        at = next + 1;
    }
    if (final == PY_NO_INDEX || final + 1 >= cleanup) return 0;
    uint32_t else_start = ops[final].target;
    if (else_start <= cleanup || else_start >= end) return 0;
    bool jumped_body = jump(ops + final + 1) && ops[final + 1].target > final + 1 && ops[final + 1].target < else_start;
    uint32_t body = jumped_body ? ops[final + 1].target : final + 1;
    uint32_t true_end = else_start, no_end = end, join = end, tail_jump = PY_NO_INDEX;
    if (jumped_body)
    {
        if (cleanup + 1 >= body || !jump(ops + cleanup + 1) || ops[cleanup + 1].target != else_start) return 0;
    }
    else
    {
        if (cleanup + 1 != else_start || body >= cleanup) return 0;
        true_end = cleanup;
    }
    if (true_end <= body) return 0;
    if (jumped_body && ops[else_start - 1].id != OP(NOP)
        && jump(ops + else_start - 1) && ops[else_start - 1].target > else_start && ops[else_start - 1].target <= end)
    {
        tail_jump = else_start - 1;
        true_end = tail_jump;
        join = ops[tail_jump].target;
        no_end = join;
        if (true_end < body || no_end <= else_start) return 0;
    }
    else if (!(ops[true_end - 1].flags & PY_STOP) || !(ops[end - 1].flags & PY_STOP))
        return 0;
    if (protected_input && chain_region_protected(c, pc, join)) return 0;
    /* In 3.13+ a terminal true arm falls through a NOP left by the
     * removed jump around the comparison cleanup. The compiler inserts
     * it even if the body starts with a separate source pass. */
    bool marker = !jumped_body && c->view.mode >= XXBYTE_PYTHON_MODE(3, 13)
        && body + 1 < true_end && ops[body].id == OP(NOP);
    if (protected_input && c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !marker) return 0;
    if (marker) ++body;
    /* No outside edge may enter the chain operand region, cleanup block, or
     * either suite. Internal loop/branch edges inside a suite stay local. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & (PY_JUMP | PY_SETUP))) continue;
        uint32_t t = ops[j].target;
        if (j >= body && j < true_end && t >= body && t <= true_end) continue;
        if (j >= else_start && j < no_end && t >= else_start && t <= no_end) continue;
        bool known = j == pc || j == final || j == cleanup;
        for (unsigned k = 0; k < count; ++k) known |= j == tests[k];
        known |= jumped_body && j == final + 1 && t == body;
        known |= jumped_body && j == cleanup + 1 && t == else_start;
        known |= tail_jump != PY_NO_INDEX && j == tail_jump && t == join;
        if (known) continue;
        bool test_target = j == pc || j == final;
        for (unsigned k = 0; k < count; ++k) test_target |= j == tests[k];
        if (test_target && t == cleanup) continue;
        if (j == final && t == else_start) continue;
        if (j >= join)
        {
            if (t >= pc && t < join) return 0;
            continue;
        }
        if (j < pc || j >= end) continue;
        return 0;
    }
    py_expr **stack_yes = py_items(s, PY_MAX_STACK), **stack_no = py_items(s, PY_MAX_STACK);
    py_code yes, no; part(&yes, c); part(&no, c);
    if (!stack_yes || !stack_no) return -1;
    size_t yes_top = 0, no_top = 0;
    bool empty_body = true_end == body;
    if ((!empty_body && (!py_recover_range(s, &yes, index, body, true_end, stack_yes, &yes_top, loop, depth + 1)
            || yes_top || !yes.first))
        || (empty_body && !py_add_stmt(s, &yes, PS_PASS, NULL, NULL))) return -1;
    if (!py_recover_range(s, &no, index, else_start, no_end, stack_no, &no_top, loop, depth + 1)
        || no_top || !no.first) return -1;
    py_stmt *suffix = (tail_jump == PY_NO_INDEX && join == end && yes.seen_return && no.seen_return)
        ? chain_factor_tail(c, &yes, &no) : NULL;
    py_stmt *st = py_add_stmt(s, c, PS_IF, chain, NULL);
    if (!st) return -1;
    st->body = yes.first; st->orelse = no.first;
    if (suffix)
    {
        st->next = suffix;
        py_stmt *last = suffix;
        while (last->next) last = last->next;
        c->last = last;
        c->seen_return = true;
    }
    c->owners[pc] = c->owners[final] = st->identity;
    for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = st->identity;
    c->owners[cleanup] = st->identity;
    if (marker) c->owners[body - 1] = st->identity;
    if (jumped_body)
    {
        c->owners[final + 1] = c->owners[cleanup + 1] = st->identity;
        c->edges[cleanup + 1] = (py_edge_annotation){PY_EDGE_THREADED, else_start, st->identity};
    }
    if (tail_jump != PY_NO_INDEX)
    {
        c->owners[tail_jump] = st->identity;
        c->edges[tail_jump] = (py_edge_annotation){PY_EDGE_THREADED, join, st->identity};
    }
    if (!suffix && yes.seen_return && no.seen_return && join == end) c->seen_return = true;
    *top = 0; *after = join;
    return 1;
}

static uint32_t destination(uint32_t pc, uint32_t first, uint32_t body, uint32_t exit)
{
    if (pc == body) return UINT32_MAX;
    if (pc == exit) return UINT32_MAX - 1;
    return pc >= first && pc < body ? pc - first : UINT32_MAX - 2;
}
/* Match the complete cloned decision region, including its edge polarity.
 * The final taken edge can replace a final test plus unconditional backedge. */
static bool cloned(py_source *s, const py_code *c, uint32_t first, uint32_t body,
    uint32_t tail, uint32_t latch, uint32_t exit)
{
    const py_op *ops = c->norm.ops;
    uint32_t length = body - first;
    uint32_t positions[512], cursor = tail;
    if (length > 512) return false;
    for (uint32_t k = 0; k < length; ++k)
    {
        if (!s->work || cursor > latch) return false;
        --s->work;
        positions[k] = cursor++;
        if (pop_test(ops + first + k) && cursor <= latch && jump(ops + cursor)
            && ops[cursor].target == body) ++cursor;
    }
    if (cursor != latch + 1) return false;
    for (uint32_t k = 0; k < length; ++k)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *a = ops + first + k, *b = ops + positions[k];
        if (!pop_test(a))
        {
            if (!expression_op(a) || a->id != b->id || a->arg != b->arg || a->flags != b->flags || !same_raw(a, b)) return false;
            continue;
        }
        if (!pop_test(b)) return false;
        bool atruth = a->id == OP(POP_JUMP_IF_TRUE), btruth = b->id == OP(POP_JUMP_IF_TRUE);
        bool abool = a->id == OP(POP_JUMP_IF_TRUE) || a->id == OP(POP_JUMP_IF_FALSE);
        bool bbool = b->id == OP(POP_JUMP_IF_TRUE) || b->id == OP(POP_JUMP_IF_FALSE);
        if (abool != bbool || (!abool && a->id != b->id)) return false;
        uint32_t ay = atruth ? a->target : first + k + 1, an = atruth ? first + k + 1 : a->target;
        uint32_t by = btruth ? b->target : positions[k] + 1, bn = btruth ? positions[k] + 1 : b->target;
        uint32_t mapped[2];
        uint32_t successors[2] = {by, bn};
        for (unsigned j = 0; j < 2; ++j)
        {
            uint32_t at = successors[j];
            if (at >= tail && at <= latch && jump(ops + at) && ops[at].target == body) at = body;
            mapped[j] = at == body ? UINT32_MAX : at == exit ? UINT32_MAX - 1 : UINT32_MAX - 2;
            for (uint32_t m = 0; m < length; ++m)
            {
                if (!s->work) return false;
                --s->work;
                if (positions[m] == at) mapped[j] = m;
            }
        }
        if (destination(ay, first, body, exit) != mapped[0] || destination(an, first, body, exit) != mapped[1]) return false;
    }
    return true;
}

int py_plain_while(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *parent, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if ((!supported(c) && !py_k67_while_candidate(c)) || depth >= 64 || pc >= end || end > c->norm.count || !pop_test(ops + pc)
        || !test || test->first_op == PY_NO_INDEX || test->first_op > pc) return 0;
    uint32_t first = test->first_op;
    /* A separate NULL call marker precedes the callable's expression origin.
     * It belongs to the same stack-empty condition entry and must be cloned
     * and targeted by continue along with the callable and its arguments. */
    if (first && ops[first - 1].id == OP(PUSH_NULL) && c->block_at[first - 1] == c->block_at[first]) --first;
    decision tests[TEST_CAP];
    unsigned count = 1;
    tests[0] = (decision){first, pc, 0, 0, test};
    uint32_t at = pc + 1, body = 0, exit = 0, tail = 0, latch = 0;
    while (count < TEST_CAP && at < end)
    {
        uint32_t next = at;
        while (next < end && expression_op(ops + next))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == at || next == end || !pop_test(ops + next) || ops[next].target <= next) break;
        tests[count++] = (decision){at, next, 0, 0, NULL};
        at = next + 1;
        uint32_t candidate_exit = ops[next].target;
        if (candidate_exit <= at || candidate_exit > end) continue;
        if (!c->loops || !c->loops[(size_t)c->block_at[at] * c->block_count + c->block_at[at]]) continue;
        uint32_t length = at - first;
        for (uint32_t j = at; j < candidate_exit; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            bool extra = jump(ops + j);
            if (!(ops[j].flags & PY_JUMP) || ops[j].target != at || j + !extra < length
                || j + !extra - length < at) continue;
            if (j + 1 != candidate_exit) continue;
            uint32_t earliest = j + 1 > length + count ? j + 1 - length - count : at;
            if (earliest < at) earliest = at;
            for (uint32_t candidate_tail = earliest; candidate_tail <= j + 1 - length; ++candidate_tail)
                if (cloned(s, c, first, at, candidate_tail, j, candidate_exit))
                {
                    body = at; exit = candidate_exit; tail = candidate_tail; latch = j; break;
                }
            if (body) break;
        }
        if (body) break;
    }
    if (!body)
    {
        /* A top-tested loop whose body always leaves through continue/return/
         * raise has no cloned bottom test and therefore no latch at the suite
         * end. The graph still marks its header; the explicit continue edges
         * are claimed by the ordinary loop recovery below. */
        uint32_t exit = ops[pc].target;
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
            || c->exception_count
            || (ops[pc].id != OP(POP_JUMP_IF_FALSE) && ops[pc].id != OP(POP_JUMP_IF_TRUE))
            || exit <= pc + 1 || exit > end || !c->loops || !c->block_at || !c->block_count
            || !c->loops[(size_t)c->block_at[first] * c->block_count + c->block_at[pc]]) return 0;
        bool back = false;
        for (uint32_t j = pc + 1; j < exit; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            /* A bottom-tested/cloned while condition has a backward
             * conditional edge, or a forward final test followed by the
             * unconditional latch to the body entry. Both belong to the
             * established while proof; a source continue may also jump to
             * the condition entry inside the same body. */
            if ((ops[j].flags & PY_COND)
                && (ops[j].target <= j || (j + 1 < exit && jump(ops + j + 1)
                    && (ops[j + 1].target == pc + 1 || (ops[pc].target > pc + 1 && ops[j + 1].target == ops[pc].target))))) return 0;
            if (jump(ops + j) && ops[j].target == first) back = true;
        }
        const py_op *last = ops + exit - 1;
        if (!back || !(last->flags & PY_STOP)) return 0;
        py_loop child = {first, exit, exit, PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, parent};
        py_expr **fstack = py_items(s, PY_MAX_STACK);
        py_code inner; part(&inner, c); size_t top = 0;
        if (!fstack || !py_recover_range(s, &inner, index, pc + 1, exit, fstack, &top, &child, depth + 1)
            || top || !inner.first) return -1;
        py_expr *condition = test;
        if (ops[pc].id == OP(POP_JUMP_IF_TRUE))
        {
            condition = py_new_expr(s, PE_UNARY);
            if (!condition) return -1;
            condition->a = test; condition->text = "not ";
        }
        py_stmt *st = py_add_stmt(s, c, PS_WHILE, condition, NULL);
        if (!st) return -1;
        st->body = inner.first;
        c->owners[pc] = st->identity;
        *after = exit;
        return 1;
    }
    if (c->exception_count && !py_k67_while_protection(s, c, first, body, tail, latch)) return 0;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        if (ops[j].target > first && ops[j].target < body
            && !(j >= first && j < body)) return 0;
        if (ops[j].target >= tail && ops[j].target <= latch && !(j >= tail && j <= latch)
            && !py_k53_body_join(c, j, body, tail)) return 0; /* K53 */
        if (ops[j].target == body && !(j >= first && j < body) && !(j >= tail && j <= latch)) return 0;
    }
    py_expr **stack = py_items(s, PY_MAX_STACK);
    if (!stack) return -1;
    for (unsigned i = 0; i < count; ++i)
    {
        if (i)
        {
            py_code term; part(&term, c); size_t top = 0;
            if (!py_recover_range(s, &term, index, tests[i].first, tests[i].test, stack, &top, parent, depth + 1)
                || top != 1 || term.first) return -1;
            tests[i].value = stack[0];
        }
        const py_op *p = ops + tests[i].test;
        bool truth = p->id == OP(POP_JUMP_IF_TRUE);
        if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
        {
            tests[i].value = py_branch_condition(s, p, tests[i].value);
            if (!tests[i].value) return -1;
            truth = false;
        }
        tests[i].yes = truth ? p->target : tests[i].test + 1;
        tests[i].no = truth ? tests[i].test + 1 : p->target;
    }
    /* K42: a final conjunct that leaves on true is spelled `not value`; the
     * compiler folds the negation into the jump sense. */
    if (count > 1 && tests[count - 1].yes == exit && tests[count - 1].no == body
        && ops[tests[count - 1].test].id == OP(POP_JUMP_IF_TRUE))
    {
        tests[count - 1].value = combine(s, PE_UNARY, tests[count - 1].value, NULL, "not ");
        if (!tests[count - 1].value) return -1;
        tests[count - 1].yes = body; tests[count - 1].no = exit;
    }
    unsigned remaining = count;
    while (remaining > 1)
    {
        bool changed = false;
        for (unsigned i = remaining - 1; i; --i)
        {
            decision *a = tests + i - 1, *b = tests + i;
            unsigned incoming = 0;
            for (unsigned j = 0; j < remaining; ++j)
                incoming += (tests[j].yes == b->first) + (tests[j].no == b->first);
            if (incoming != 1) continue;
            const char *text = a->yes == b->first && a->no == b->no ? "and"
                : a->no == b->first && a->yes == b->yes ? "or" : NULL;
            /* K48: a negated left operand swaps its exits (never a negated
             * identity/membership/None comparison: another opcode). */
            bool negate = false;
            if (!text && py_k48_negatable_value(a->value))
            {
                if (a->no == b->first && a->yes == b->no) text = "and", negate = true;
                else if (a->yes == b->first && a->no == b->yes) text = "or", negate = true;
            }
            if (!text) continue;
            if (negate && !(a->value = combine(s, PE_UNARY, a->value, NULL, "not "))) return -1;
            a->value = combine(s, PE_BOOL, a->value, b->value, text);
            if (!a->value) return -1;
            a->yes = b->yes; a->no = b->no;
            memmove(b, b + 1, (remaining - i - 1) * sizeof(*b));
            --remaining; changed = true; break;
        }
        if (!changed) return -1;
    }
    if (tests[0].yes != body || tests[0].no != exit) return -1;
    py_loop child = {first, exit, exit, PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, parent};
    for (uint32_t j = body; j < tail; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (jump(ops + j) && ops[j].target > exit)
        {
            if (ops[j].target > end || (child.exit != exit && child.exit != ops[j].target)) return -1;
            child.exit = ops[j].target;
        }
    }
    py_code inner, otherwise; part(&inner, c); part(&otherwise, c); size_t top = 0;
    if (!py_recover_range(s, &inner, index, body, tail, stack, &top, &child, depth + 1) || top
        || !py_recover_range(s, &otherwise, index, exit, child.exit, stack, &top, parent, depth + 1) || top) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_WHILE, tests[0].value, NULL);
    if (!st) return -1;
    st->body = inner.first; st->orelse = otherwise.first;
    for (uint32_t j = pc; j < body; ++j) if (pop_test(ops + j)) c->owners[j] = st->identity;
    for (uint32_t j = tail; j <= latch; ++j) c->owners[j] = st->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, body, st->identity};
    *after = child.exit;
    return 1;
}
