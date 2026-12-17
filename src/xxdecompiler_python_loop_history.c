/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_tail_k33.h"
#include "xxdecompiler_python_k79.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
static py_expr *taken(py_source *s, const py_op *op, py_expr *value)
{
    if (op->id == OP(POP_JUMP_IF_TRUE)) return value;
    if (op->id == OP(POP_JUMP_IF_FALSE))
    {
        if (value->kind == PE_COMPARE && value->text && (!strcmp(value->text, "is") || !strcmp(value->text, "is not")
                || !strcmp(value->text, "in") || !strcmp(value->text, "not in"))) return NULL;
        py_expr *e = py_new_expr(s, PE_UNARY);
        if (!e) return NULL;
        e->a = value; e->text = "not "; e->first_op = value->first_op;
        return e;
    }
    py_expr *e = py_branch_condition(s, op, value);
    if (e && e->kind == PE_COMPARE) e->text = op->id == OP(POP_JUMP_IF_NONE) ? "is" : "is not";
    return e;
}
int py_loop_history_if(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (!loop || loop->form != 1 || loop->latch + 1 != end || !(ops[pc].flags & PY_POP)) return 0;
    uint32_t body_first = ops[pc].target;
    if (body_first <= pc + 1 || body_first >= end
        || (!ops[body_first - 1].gen_gap && !ops[body_first - 1].cleanup_gap && (c->norm.generator || c->exception_count))
        || (ops[body_first - 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || ops[body_first - 1].target != loop->header
        || (ops[end - 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP
        || ops[end - 1].target != loop->header) return 0;
    py_expr *condition = taken(s, ops + pc, test);
    py_expr **stack = py_items(s, PY_MAX_STACK);
    if (!condition || !stack) return -1;
    uint32_t at = pc + 1;
    while (at < body_first - 1)
    {
        uint32_t branch = at;
        while (branch < body_first - 1 && !(ops[branch].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++branch;
        }
        if (branch == body_first - 1 || !(ops[branch].flags & PY_POP) || ops[branch].target != body_first) return -1;
        py_code term = *c;
        term.first = term.last = NULL; term.seen_return = false; term.return_value = NULL;
        size_t top = 0;
        if (!py_recover_range(s, &term, index, at, branch, stack, &top, loop, depth + 1) || term.first || top != 1) return -1;
        py_expr *right = taken(s, ops + branch, stack[0]), *both = py_new_expr(s, PE_BOOL);
        if (!right || !both) return -1;
        both->a = condition; both->b = right; both->text = "or"; both->first_op = condition->first_op;
        condition = both;
        c->owners[branch] = condition->identity;
        at = branch + 1;
    }
    if (at != body_first - 1) return -1;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if ((j < pc || j >= end) && (ops[j].flags & PY_JUMP)
            && ops[j].target >= body_first && ops[j].target < end) return -1;
    }
    py_code body = *c;
    body.first = body.last = NULL; body.seen_return = false; body.return_value = NULL;
    size_t top = 0;
    if (!py_recover_range(s, &body, index, body_first, end - 1, stack, &top, loop, depth + 1) || top || !body.first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, condition, NULL);
    if (!st) return -1;
    st->body = body.first;
    c->owners[pc] = c->owners[body_first - 1] = c->owners[end - 1] = st->identity;
    c->edges[body_first - 1] = c->edges[end - 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    return 1;
}
static bool expression_op(uint32_t id)
{
    switch (id)
    {
    case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK): case OP(LOAD_GLOBAL): case OP(LOAD_NAME):
    case OP(LOAD_DEREF): case OP(LOAD_CONST): case OP(LOAD_ATTR): case OP(LOAD_METHOD):
    case OP(PUSH_NULL): case OP(CALL): case OP(PRECALL): case OP(KW_NAMES): case OP(CALL_KW): case OP(CALL_FUNCTION):
    case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(TO_BOOL): case OP(COMPARE_OP):
    case OP(IS_OP): case OP(CONTAINS_OP): case OP(UNARY_NOT): case OP(UNARY_NEGATIVE):
        return true;
    default: return false;
    }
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
bool py_exit_equivalent(py_source *s, const py_code *c, uint32_t a, uint32_t b)
{
    return a == b || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && none_exit(s, c, a) && none_exit(s, c, b));
}
uint32_t py_loop_history_exit(py_source *s, py_code *c, uint32_t pc, uint32_t header, uint32_t target, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (!c->exception_count || !none_exit(s, c, target) || target + 2 >= end) return target;
    for (uint32_t j = target + 2; j < end; j++)
    {
        if (!s->work) return target;
        --s->work;
        if ((ops[j].flags & (PY_JUMP | PY_COND)) != PY_JUMP || ops[j].target != header || !j
            || ops[j - 1].id != ops[pc].id || ops[j - 1].target <= j
            || !none_exit(s, c, ops[j - 1].target)) continue;
        c->owners[target] = c->owners[target + 1] = PY_NO_INDEX;
        c->exc_skip[target] = c->exc_skip[target + 1] = 1;
        return ops[j - 1].target;
    }
    return target;
}
int py_loop_history(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t body_first,
    uint32_t target, uint32_t end, py_expr *test, py_loop *parent, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || test->first_op == PY_NO_INDEX
        || test->first_op > pc || body_first < pc + 1 || target > end) return 0;
    uint32_t tests[64], count = 0, at = body_first;
    while (at < target && count < 64)
    {
        uint32_t next = at;
        while (next < target && !(ops[next].flags & (PY_JUMP | PY_STOP)) && expression_op(ops[next].id))
        {
            if (!s->work) return -1;
            --s->work;
            ++next;
        }
        if (next == target || !(ops[next].flags & PY_POP)
            || !py_exit_equivalent(s, c, ops[next].target, target)) break;
        tests[count++] = next;
        at = body_first = next + 1;
    }
    if (!count && !none_exit(s, c, target)) return 0;
    uint32_t length = body_first - test->first_op, latch = PY_NO_INDEX, tail_first = PY_NO_INDEX;
    for (uint32_t j = body_first; j < target; j++)
    {
        if (!s->work) return -1;
        --s->work;
        bool conditional = (ops[j].flags & PY_POP) && (ops[j].id == OP(POP_JUMP_IF_TRUE)
            || ops[j].id == OP(POP_JUMP_IF_FALSE) || ops[j].id == OP(POP_JUMP_IF_NONE) || ops[j].id == OP(POP_JUMP_IF_NOT_NONE));
        if (!(ops[j].flags & PY_JUMP) || ops[j].target != body_first
            || j + conditional < length || j + conditional - length < body_first) continue;
        uint32_t tail = j + conditional - length;
        bool same = true;
        for (uint32_t k = 0; k < length && same; k++)
        {
            if (!s->work) return -1;
            --s->work;
            const py_op *a = ops + test->first_op + k, *b = ops + tail + k;
            if (conditional && k + 1 == length)
            {
                same = py_loop_latch_complement(a, b);
                continue;
            }
            same = a->id == b->id && a->flags == b->flags;
            if (same && (a->flags & PY_JUMP)) same = (a->flags & PY_POP) && py_exit_equivalent(s, c, a->target, b->target);
            else if (same) same = a->arg == b->arg;
        }
        if (same) { latch = j; tail_first = tail; break; }
    }
    if (latch == PY_NO_INDEX) return 0;
    uint32_t normal = latch + 1, finish = normal;
    /* Each condition edge has its own compiler-cloned implicit None exit.
     * The run is contiguous and contains no effectful or protected operation. */
    while (finish + 1 < end && none_exit(s, c, finish)) finish += 2;
    if (finish <= target || finish - normal < 4 || !none_exit(s, c, target)) return 0;
    if (!py_k79_cloned_exits(s, c, test->first_op, body_first, tail_first, latch, normal, finish)) return -1; /* K79 */
    for (uint32_t j = test->first_op; j < body_first; j++)
        if ((ops[j].flags & PY_JUMP) && (ops[j].target < normal || ops[j].target >= finish)) return 0;
    py_code body = *c;
    body.first = body.last = NULL; body.seen_return = false; body.return_value = NULL;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    uint32_t term_first = pc + 1;
    for (uint32_t j = 0; j < count; j++)
    {
        py_code term = body;
        if (!stack || !py_recover_range(s, &term, index, term_first, tests[j], stack, &top, parent, depth + 1)
            || term.first || top != 1) return -1;
        py_expr *right = py_branch_condition(s, ops + tests[j], stack[0]), *both = py_new_expr(s, PE_BOOL);
        if (!right || !both) return -1;
        both->a = test; both->b = right; both->text = "and"; both->first_op = test->first_op;
        test = both;
        c->owners[tests[j]] = test->identity;
        term_first = tests[j] + 1;
        top = 0;
    }
    py_loop loop = {test->first_op, target, normal, PY_NO_INDEX, PY_NO_INDEX, PY_NO_INDEX, depth + 1, 2, parent};
    if (!stack || !py_recover_range(s, &body, index, body_first, tail_first, stack, &top, &loop, depth + 1) || top) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_WHILE, test, NULL);
    if (!st) return -1;
    st->body = body.first;
    for (uint32_t j = tail_first; j < finish; j++) c->owners[j] = st->identity;
    c->owners[pc] = st->identity;
    c->edges[latch] = (py_edge_annotation){PY_EDGE_LATCH, body_first, st->identity};
    *after = finish;
    return 1;
}
