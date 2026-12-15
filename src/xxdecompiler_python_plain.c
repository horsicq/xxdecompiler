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
    uint32_t length = 0;
    while (length < target - pc - 2 && length < finish - target - 1)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *a = ops + target - length - 1, *b = ops + finish - length - 1;
        if (!(continuation_op(a) || (raise_value && a->id == OP(RAISE_VARARGS) && a->arg == 1)
                || py_k53_tail_op(s, c, a, length)) /* K53 */
            || a->id != b->id || a->arg != b->arg || a->flags != b->flags || !same_raw(a, b)) break;
        ++length;
    }
    if (!length) return 0;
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
    /* A loop suite has its own latch/line-spelling contract. This comparison
     * proof handles only acyclic suites and must not hide that contract. */
    for (uint32_t j = body; j < failure; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[j].id == OP(FOR_ITER) || ((ops[j].flags & PY_JUMP) && ops[j].target <= j)) return 0;
    }
    if (!stub && length == 2 && ops[copy].id == OP(LOAD_CONST)
        && ops[copy + 1].id == OP(RETURN_VALUE) && (loop || end != c->norm.count))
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
        if ((ops[j].flags & PY_JUMP) && ops[j].target >= pc + 1 && ops[j].target < body
            && !(j >= pc && j <= final && pop_test(ops + j) && ops[j].target == cleanup)) return 0;
    }
    py_code inner; part(&inner, c); vt = 0;
    if (!py_recover_range(s, &inner, index, body, failure, values, &vt, loop, depth + 1)
        || vt || !inner.first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, chain, NULL);
    if (!st) return -1;
    st->body = inner.first;
    c->owners[pc] = c->owners[final + 1] = c->owners[cleanup] = st->identity;
    for (unsigned j = 0; j < count; ++j) c->owners[tests[j]] = st->identity;
    for (uint32_t j = copy; j < body; ++j) c->owners[j] = st->identity;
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
             * conditional edge and belongs to the established proof. */
            if ((ops[j].flags & PY_COND) && ops[j].target <= j) return 0;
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
