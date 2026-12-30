/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k80.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_protected_flow.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_flow314.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define K80_MAX_OPS 32768u

static bool acyclic(py_source *s, const py_code *c)
{
    if (!c->loops || !c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS) return false;
    if (s->work < c->block_count) return false;
    s->work -= c->block_count;
    for (size_t i = 0; i < c->block_count; i++)
        if (c->loops[i * c->block_count + i]) return false;
    return true;
}
static bool candidate(const py_code *c)
{
    return c->exception_count && c->exception_count <= 1024 && c->norm.count <= K80_MAX_OPS
        && (c->view.metadata.flags & 1u) && !c->class_body && !c->type_scope && !c->type_class
        && !c->norm.generator && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14);
}
static const py_exception *transfer(py_source *s, const py_code *c, uint32_t pc)
{
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return NULL;
        --s->work;
        if (c->exceptions[i].first <= pc && pc < c->exceptions[i].end) return c->exceptions + i;
    }
    return NULL;
}
static bool same_transfer(const py_exception *a, const py_exception *b)
{
    return a && b && a->target == b->target && a->depth == b->depth
        && a->lasti == b->lasti && a->handler_items == b->handler_items;
}
bool py_k80_plain_candidate(const py_code *c)
{
    return candidate(c);
}
bool py_k80_plain_tail(py_source *s, py_code *c, uint32_t first, uint32_t end, const py_loop *loop)
{
    if (!py_k80_plain_candidate(c) || loop || first >= end || end > c->norm.count
        || !c->block_at || !c->loops || !c->block_count
        || c->loops[(size_t)c->block_at[first] * c->block_count + c->block_at[first]]) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->active) return false;
    }
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->active) return false;
    }
    if (s->work < c->exception_count + end - first) return false;
    s->work -= c->exception_count + end - first;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if ((e->first < end && first < e->end) || (e->target >= first && e->target < end)) return false;
    }
    for (uint32_t pc = first; pc < end; pc++)
        if ((c->exc_skip && c->exc_skip[pc])
            || c->norm.ops[pc].flags & (PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP)
            || !py314_test_input(c, pc)) return false;
    return py_input_proof(s, c);
}
static bool marker_line(py_source *s, const py_code *c, uint32_t marker, bool prologue)
{
    size_t count = 0;
    if (!marker || marker + 1 >= c->norm.count
        || xxbyte_python_view_positions(&c->view, NULL, 0, &count) != XXBYTE_STATUS_OK
        || count > 1048576u || count > s->work) return false;
    s->work -= count;
    xxbyte_python_position *positions = xdc_arena_alloc(&s->arena, (count ? count : 1) * sizeof(*positions));
    if (!positions || xxbyte_python_view_positions(&c->view, positions, count, &count) != XXBYTE_STATUS_OK) return false;
    int32_t lines[3] = {-1, -1, -1};
    for (size_t i = 0; i < count; i++)
        for (unsigned j = 0; j < 3; j++)
        {
            uint32_t offset = c->norm.ops[marker + j - 1].offset;
            if (positions[i].start <= offset && offset < positions[i].end) lines[j] = (int32_t)positions[i].line;
        }
    return lines[0] > 0 && (prologue ? lines[1] > lines[0] : lines[1] == lines[0]) && lines[2] > lines[1];
}
bool py_k80_next_try(py_source *s, py_code *c, const py_try_region *r, uint32_t at)
{
    const py_op *ops = c->norm.ops;
    if (!candidate(c) || c->cleanups || at >= r->dispatch || at + 1 >= c->norm.count
        || ops[at].raw.id != OP(NOP) || ops[at].id != OP(NOP)
        || ops[at].flags || ops[at].raw_arg || !r->handlers || !r->handlers->bare
        || r->handlers->following) return false;
    const py_try_region *next = NULL;
    for (const py_try_region *p = c->tries; p; p = p->next)
    {
        if (!s->work) return false;
        --s->work;
        if (p != r && p->first == at + 1 && p->dispatch > r->dispatch && p->depth == r->depth) next = p;
    }
    const exception_handler *h = r->handlers;
    if (!next || h->end < h->first + 2 || h->end > c->norm.count
        || ops[h->end - 1].id != OP(RETURN_VALUE) || ops[h->end - 1].raw.id != OP(RETURN_CONST)
        || ops[h->end - 2].id != OP(LOAD_CONST) || ops[h->end - 2].raw.id != OP(RETURN_CONST)
        || !acyclic(s, c) || !marker_line(s, c, at, true) || !py_input_proof(s, c)) return false;
    /* No edge may enter the prologue or either protected suite from the
     * middle. Recovery and K61 retain all original table/protocol checks. */
    if (s->work < c->norm.count) return false;
    s->work -= c->norm.count;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
        if ((ops[pc].flags & PY_JUMP) && (ops[pc].target == at || ops[pc].target == at + 1)) return false;
    return true;
}

bool py_k80_nop_try_marker(py_source *s, py_code *c, const py_try_region *r, uint32_t at)
{
    const py_op *ops = c->norm.ops;
    if (!c->exception_count || c->exception_count > 1024 || c->norm.count > K80_MAX_OPS
        || c->norm.generator || c->class_body || c->type_scope || c->type_class
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !at || !r || at >= r->dispatch || at + 1 >= c->norm.count
        || ops[at].raw.id != OP(NOP) || ops[at].id != OP(NOP) || ops[at].flags || ops[at].raw_arg
        || !r->handlers || !r->handlers->bare || r->handlers->following) return false;
    const py_try_region *next = NULL;
    for (const py_try_region *p = c->tries; p; p = p->next)
    {
        if (!s->work) return false;
        --s->work;
        if (p != r && p->first == at + 1 && p->dispatch > r->dispatch && p->depth == r->depth) next = p;
    }
    if (!next) return false;
    /* The NOP is the line-marked gap between this bare try/except and the
     * following try statement. Acyclic source, input-table and line-table
     * checks keep the marker spelling exact. */
    return acyclic(s, c) && marker_line(s, c, at, true) && py_input_proof(s, c);
}

bool py_k80_nested_try_marker(py_source *s, py_code *c, const py_try_region *r, uint32_t at)
{
    const py_op *ops = c->norm.ops;
    if (!s || !c || !r || !c->exception_count || c->exception_count > 1024 || c->norm.count > K80_MAX_OPS
        || c->norm.generator || c->class_body || c->type_scope || c->type_class || c->cleanups
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !at || at >= r->dispatch || at + 1 >= c->norm.count
        || ops[at].raw.id != OP(NOP) || ops[at].id != OP(NOP) || ops[at].flags || ops[at].raw_arg
        || !r->handlers || !r->handlers->bare || r->handlers->following) return false;
    bool next = false;
    for (size_t i = 0; i < c->exception_count && !next; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        next = !e->lasti && e->first == at + 1 && e->depth == r->depth && e->target > at + 1
            && e->target < c->norm.count && e->target != r->dispatch
            && ops[e->target].id == OP(PUSH_EXC_INFO);
    }
    if (!next) return false;
    /* The NOP is the line of the nested try statement, between the previous
     * statement's line and the first statement of that try's suite. */
    return acyclic(s, c) && marker_line(s, c, at, true) && py_input_proof(s, c);
}
static bool k80_return_value(const py_op *ops, uint32_t first, uint32_t end, uint32_t count,
    bool *constant, uint32_t *slot)
{
    if (first >= end || end > count) return false;
    if (end - first == 1 && ops[first].raw.id == OP(RETURN_CONST))
    {
        *constant = true;
        *slot = ops[first].raw_arg;
        return true;
    }
    if (end - first == 2 && ops[first + 1].id == OP(RETURN_VALUE))
    {
        if (ops[first].id == OP(LOAD_CONST))
        {
            *constant = true;
            *slot = ops[first].arg;
            return true;
        }
        if (ops[first].id == OP(LOAD_FAST) || ops[first].id == OP(LOAD_FAST_CHECK))
        {
            *constant = false;
            *slot = ops[first].arg;
            return true;
        }
    }
    return false;
}
bool py_k80_return_tail_marker(py_source *s, py_code *c, const py_try_region *r, uint32_t at)
{
    const py_op *ops = c->norm.ops;
    if (!s || !c || !r || !c->exception_count || c->exception_count > 1024 || c->norm.count > K80_MAX_OPS
        || c->norm.generator || c->class_body || c->type_scope || c->type_class || c->cleanups
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || at != r->protected_end || at >= r->dispatch || at + 1 >= c->norm.count
        || ops[at].raw.id != OP(NOP) || ops[at].id != OP(NOP) || ops[at].flags || ops[at].raw_arg
        || !r->handlers || !r->handlers->bare || r->handlers->following) return false;
    bool normal_constant = false, handler_constant = false;
    uint32_t normal_slot = 0, handler_slot = 0;
    if (!k80_return_value(ops, at + 1, r->dispatch, c->norm.count, &normal_constant, &normal_slot)) return false;
    const exception_handler *h = r->handlers;
    if (h->pop == PY_NO_INDEX || h->pop >= h->end || h->end > c->norm.count) return false;
    uint32_t first = h->pop + 1;
    if (first < h->end && ops[first].id == OP(NOP)) ++first;
    if (!k80_return_value(ops, first, h->end, c->norm.count, &handler_constant, &handler_slot)
        || normal_constant != handler_constant || normal_slot != handler_slot) return false;
    return acyclic(s, c) && marker_line(s, c, at, true) && py_input_proof(s, c);
}
bool py_k80_return_end(py_source *s, py_code *c, uint32_t at, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (!candidate(c) || c->cleanups || !at || at >= end || end > c->norm.count
        || ops[at].id != OP(RETURN_VALUE) || ops[at].raw.id != OP(RETURN_VALUE)
        || ops[at - 1].id != OP(CALL) || !acyclic(s, c)) return false;
    const py_exception *from = transfer(s, c, at - 1);
    /* A following NOP can be a protected-exit line marker. Leave that
     * continuation to the existing marker proof. */
    return from && !from->lasti && from->end == at && !transfer(s, c, at)
        && at + 1 < c->norm.count && ops[at + 1].id != OP(NOP) && s->work;
}
int py_k80_value_tail(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (!candidate(c) || c->cleanups || loop || depth >= 64 || *top < 2 || pc >= end || end > c->norm.count
        || (ops[pc].id != OP(POP_JUMP_IF_FALSE) && ops[pc].id != OP(POP_JUMP_IF_TRUE)
            && ops[pc].id != OP(POP_JUMP_IF_NONE) && ops[pc].id != OP(POP_JUMP_IF_NOT_NONE))
        || !py_proof_test(c, pc) || !py314_test_input(c, pc)
        || stack[*top - 1] == stack[*top - 2]
        || (stack[*top - 1]->kind == PE_COMPARE && stack[*top - 2] == stack[*top - 1]->b)) return 0;
    uint32_t target = ops[pc].target;
    if (target <= pc + 2 || target + 1 >= end || ops[target - 1].id != OP(RETURN_VALUE)) return 0;
    uint32_t finish = target;
    while (finish < end && !(ops[finish].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work; ++finish;
    }
    if (finish >= end || ops[finish].id != OP(RETURN_VALUE)) return 0;
    ++finish;
    uint32_t length = 0;
    while (length < 4 && length < target - pc - 2 && length < finish - target - 1)
    {
        const py_op *a = ops + target - length - 1, *b = ops + finish - length - 1;
        if ((a->id != OP(CALL) && a->id != OP(PRECALL) && a->id != OP(RETURN_VALUE))
            || a->id != b->id || a->arg != b->arg || a->flags != b->flags
            || a->raw_opcode != b->raw_opcode || a->raw_arg != b->raw_arg) break;
        ++length;
    }
    if (length < 2 || !acyclic(s, c) || !py_input_proof(s, c)) return 0;
    const py_exception *expected = transfer(s, c, pc + 1);
    if (!expected || expected->lasti || expected->target < finish) return 0;
    for (uint32_t j = pc; j < finish; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if ((j != pc && (p->flags & (PY_JUMP | PY_SETUP))) || (c->exc_skip && c->exc_skip[j])
            || (p->flags & (PY_GEN_SKIP | PY_GEN_EXPR)) || p->id == OP(POP_EXCEPT) || p->id == OP(POP_BLOCK)) return 0;
        const py_exception *actual = transfer(s, c, j);
        if (!same_transfer(expected, actual)
            && !(p->id == OP(RETURN_VALUE) && !actual)
            && !(j == pc && !actual && py_protected_flow_internal(s, c, expected, j))) return 0;
    }
    if (s->work < c->norm.count + c->exception_count) return -1;
    s->work -= c->norm.count + c->exception_count;
    for (uint32_t j = 0; j < c->norm.count; j++)
        if ((ops[j].flags & PY_JUMP) && ops[j].target > pc && ops[j].target < finish
            && !(j == pc && ops[j].target == target)) return 0;
    for (size_t j = 0; j < c->exception_count; j++)
        if (c->exceptions[j].target > pc && c->exceptions[j].target < finish) return 0;
    size_t base = *top - 1, lt = base, rt = base;
    py_expr **left = py_items(s, PY_MAX_STACK), **right = py_items(s, PY_MAX_STACK);
    py_code *l = py_part_code(s, c), *r = py_part_code(s, c), *tail = py_part_code(s, c);
    if (!left || !right || !l || !r || !tail) return -1;
    memcpy(left, stack, base * sizeof(*left)); memcpy(right, stack, base * sizeof(*right));
    if (!py_recover_range(s, l, index, pc + 1, target - length, left, &lt, NULL, depth + 1)
        || !py_recover_range(s, r, index, target, finish - length, right, &rt, NULL, depth + 1)
        || l->first || r->first || lt != base + 1 || rt != base + 1) return -1;
    for (size_t j = 0; j < base; j++) if (left[j] != stack[j] || right[j] != stack[j]) return -1;
    py_expr *test = py_branch_condition(s, ops + pc, stack[base]);
    py_expr *value = test ? py_new_expr(s, PE_CONDITIONAL) : NULL;
    if (!value) return -1;
    value->a = test; value->b = left[base]; value->c = right[base]; value->first_op = test->first_op;
    left[base] = value; lt = base + 1;
    if (!py_recover_range(s, tail, index, target - length, target, left, &lt, NULL, depth + 1)
        || !tail->seen_return || lt) return -1;
    if (!py314_value_join_record(s, c, value, target - length, finish - length, length)) return -1;
    if (c->last) c->last->next = tail->first; else c->first = tail->first;
    c->last = tail->last; c->seen_return = true; c->return_value = tail->return_value;
    for (uint32_t j = 0; j < length; j++) c->owners[finish - length + j] = c->owners[target - length + j];
    c->owners[pc] = value->identity;
    *top = 0; *after = finish;
    return 1;
}
/* K80 round 2: an else suite that ends with a nested try defers that try's
 * shared terminal suffix (the copy the inner handlers also end with). The
 * outer try factors it exactly like a deferred body suffix: the shared
 * handler-copy comparison and every later proof still apply. */
static bool terminal_tail(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (end <= first || end > c->norm.count || end - first > 64 || ops[end - 1].id != OP(RETURN_VALUE)
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return false;
    for (uint32_t pc = first; pc < end; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR)) || (pc + 1 < end && (ops[pc].flags & PY_STOP)))
            return false;
    }
    return true;
}
/* Two equally long instruction ranges have identical exception coverage,
 * position by position, and no handler starts inside either. */
static bool same_cover(py_source *s, const py_code *c, uint32_t a, uint32_t b, uint32_t length)
{
    if (s->work < (size_t)length * c->exception_count + 1) return false;
    s->work -= (size_t)length * c->exception_count + 1;
    for (uint32_t j = 0; j < length; j++)
    {
        const py_exception *x = NULL, *y = NULL;
        for (size_t i = 0; i < c->exception_count; i++)
        {
            const py_exception *e = c->exceptions + i;
            if ((e->target >= a && e->target < a + length) || (e->target >= b && e->target < b + length)) return false;
            if (!x && e->first <= a + j && a + j < e->end) x = e;
            if (!y && e->first <= b + j && b + j < e->end) y = e;
        }
        if ((x == NULL) != (y == NULL) || (x && (x->target != y->target || x->depth != y->depth
                || x->lasti != y->lasti || x->handler_items != y->handler_items))) return false;
    }
    return true;
}
/* Nothing but the statement itself may reach its continuation: the factored
 * tail is inserted in front of it. */
static bool unentered(py_source *s, const py_code *c, uint32_t join)
{
    if (join >= c->norm.count) return true;
    if (s->work < c->norm.count) return false;
    s->work -= c->norm.count;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
        if ((c->norm.ops[pc].flags & PY_JUMP) && c->norm.ops[pc].target == join) return false;
    return !join || (c->norm.ops[join - 1].flags & PY_STOP);
}
bool py_k80_else_tail(py_source *s, const py_code *c, const py_code *otherwise, uint32_t protected_end,
    uint32_t normal_end, uint32_t join, uint32_t *common, uint32_t *tail_first, uint32_t *tail_end)
{
    uint32_t first = otherwise->deferred_first, end = otherwise->deferred_end;
    if (*common || end <= first || first < protected_end || end > normal_end || !otherwise->first
        || !terminal_tail(s, c, first, end) || !unentered(s, c, join)) return false;
    *common = end - first;
    *tail_first = first;
    *tail_end = end;
    return true;
}
/* 3.10/3.11 give every false edge of a decision whose suite ends the frame
 * its own copy of the implicit return. The copies follow the suite in edge
 * order, so a later test's copy lies behind the first test's copy, which is
 * the end of the enclosing arm. Both copies are identical straight terminal
 * blocks with one entry each; the later one is a cloned exit of the first.
 * Returns the arm end as the effective target, or PY_NO_INDEX. */
uint32_t py_k80_crossed_exit(py_source *s, py_code *c, uint32_t pc, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (!c->exception_count || c->exception_count > 1024 || c->norm.count > K80_MAX_OPS || c->norm.generator
        || c->cleanups || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 11)
        || !(c->view.metadata.flags & 1u) || c->class_body || pc >= c->norm.count || !end || end >= c->norm.count
        || (ops[pc].flags & (PY_JUMP | PY_COND | PY_POP | PY_SETUP)) != (PY_JUMP | PY_COND | PY_POP)
        || ops[pc].target <= end || !(ops[end - 1].flags & PY_STOP) || !py_proof_test(c, pc)) return PY_NO_INDEX;
    uint32_t copy = ops[pc].target, length = 0;
    while (end + length < copy && length < 4 && !(ops[end + length].flags & (PY_JUMP | PY_STOP))) ++length;
    if (end + length >= copy || ops[end + length].id != OP(RETURN_VALUE)) return PY_NO_INDEX;
    ++length;
    if (copy + length > c->norm.count || !(ops[copy - 1].flags & PY_STOP) || !terminal_tail(s, c, end, end + length)
        || !terminal_tail(s, c, copy, copy + length)) return PY_NO_INDEX;
    for (uint32_t j = 0; j < length; j++)
    {
        const py_op *x = ops + end + j, *y = ops + copy + j;
        if (x->id != y->id || x->arg != y->arg || x->flags != y->flags || x->raw_opcode != y->raw_opcode
            || x->raw_arg != y->raw_arg || (c->exc_skip && (c->exc_skip[end + j] || c->exc_skip[copy + j]))
            || c->owners[copy + j]) return PY_NO_INDEX;
    }
    if (s->work < c->norm.count + 2 * (size_t)c->exception_count) return PY_NO_INDEX;
    s->work -= c->norm.count + 2 * c->exception_count;
    /* One entry: this test. No exceptional entry or coverage on either copy. */
    for (uint32_t j = 0; j < c->norm.count; j++)
        if ((ops[j].flags & PY_JUMP) && j != pc && ops[j].target >= copy && ops[j].target < copy + length) return PY_NO_INDEX;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if ((e->target >= copy && e->target < copy + length) || (e->target >= end && e->target < end + length)
            || (e->first < copy + length && copy < e->end) || (e->first < end + length && end < e->end)) return PY_NO_INDEX;
    }
    for (uint32_t j = 0; j < length; j++)
    {
        c->owners[copy + j] = PY_NO_INDEX;
        c->edges[copy + j] = (py_edge_annotation){PY_EDGE_CLONED_EXIT, end + j, PY_NO_INDEX};
    }
    return end;
}
/* A bare `return` inside a with suite: the return line's NOP marker, the
 * manager's normal-exit call copy and the constant None return. The manager
 * recovery claims all three as machinery, which leaves the if arm empty.
 * Restore the return pair as the arm's source return statement. */
int py_k80_with_return_arm(py_source *s, py_code *c, py_code *yes, size_t index, uint32_t body,
    uint32_t arm_end, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (yes->first || !c->cleanups || !c->exc_skip || c->norm.generator || !(c->view.metadata.flags & 1u)
        || c->class_body || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || body + 4 > arm_end || arm_end > c->norm.count || ops[body].id != OP(NOP) || ops[body].raw.id != OP(NOP)
        || ops[arm_end - 1].id != OP(RETURN_VALUE) || ops[arm_end - 2].id != OP(LOAD_CONST)
        || ops[arm_end - 1].raw.id != (uint32_t)(c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) ? OP(RETURN_CONST) : OP(RETURN_VALUE))
        || ops[arm_end - 2].raw.id != (uint32_t)(c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) ? OP(RETURN_CONST) : OP(LOAD_CONST)))
        return 0;
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[arm_end - 2].arg, &o) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return 0;
    for (uint32_t pc = body; pc < arm_end; pc++)
    {
        if (!s->work) return -1;
        --s->work;
        if (!c->exc_skip[pc] || c->owners[pc] != PY_NO_INDEX) return 0;
    }
    /* The middle is exactly one recorded normal-exit copy of an active manager. */
    bool found = false;
    for (const struct py_cleanup_region *r = c->cleanups; r && !found; r = r->next)
        if (r->with && r->active)
            for (const cleanup_copy *m = r->copies; m; m = m->next)
            {
                if (!s->work) return -1;
                --s->work;
                if (m->pending == EXIT_NORMAL && m->source == r->first && m->first == body + 1 && m->end == arm_end - 2
                    && r->body_first < body && arm_end <= r->body_end) found = true;
            }
    if (!found) return 0;
    for (uint32_t pc = arm_end - 2; pc < arm_end; pc++) c->exc_skip[pc] = 0, c->owners[pc] = 0;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (stack && py_recover_range(s, yes, index, arm_end - 2, arm_end, stack, &top, loop, depth) && !top
        && yes->first && yes->first == yes->last && yes->first->kind == PS_RETURN) return 1;
    for (uint32_t pc = arm_end - 2; pc < arm_end; pc++) c->exc_skip[pc] = 1, c->owners[pc] = PY_NO_INDEX;
    yes->first = yes->last = NULL;
    yes->seen_return = false;
    yes->return_value = NULL;
    return -1;
}
static bool branch_tail(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10)) return terminal_tail(s, c, first, end);
    return end <= c->norm.count && first < end && end - first == 2 && c->norm.ops[first].raw.id == OP(LOAD_CONST)
        && c->norm.ops[first + 1].raw.id == OP(RETURN_VALUE);
}
/* An if statement that ends its range passes an arm's deferred terminal
 * suffix to the enclosing consumer. Both arms end there. */
void py_k80_branch_deferred(py_source *s, py_code *c, const py_code *yes, const py_code *no, uint32_t join, uint32_t end)
{
    const py_code *from = yes->deferred_end > yes->deferred_first ? yes : no;
    if (from->deferred_end <= from->deferred_first
        || (from == yes && no->deferred_end > no->deferred_first
            && (no->deferred_first != yes->deferred_first || no->deferred_end != yes->deferred_end))
        || !branch_tail(s, c, from->deferred_first, from->deferred_end)) return;
    uint32_t length = from->deferred_end - from->deferred_first;
    /* In 3.10 an enclosing arm can stop just before the function's
     * terminal suffix. Run the same byte and protection comparison
     * against that physical continuation before claiming its clone. */
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && join == end && join <= c->norm.count
        && length == c->norm.count - join) end = (uint32_t)c->norm.count;
    if (join < end)
    {
        /* The statement's own continuation is an identical terminal copy:
         * the arm's suffix is that copy's cloned exit. */
        if (join + length > end || join < from->deferred_end || !branch_tail(s, c, join, join + length)) return;
        for (uint32_t j = 0; j < length; j++)
        {
            const py_op *a = c->norm.ops + from->deferred_first + j, *b = c->norm.ops + join + j;
            if (a->id != b->id || a->arg != b->arg || a->flags != b->flags || a->raw_opcode != b->raw_opcode
                || a->raw_arg != b->raw_arg) return;
        }
        if (!same_cover(s, c, from->deferred_first, join, length)) return;
        for (uint32_t j = 0; j < length; j++)
        {
            c->owners[from->deferred_first + j] = PY_NO_INDEX;
            c->edges[from->deferred_first + j] = (py_edge_annotation){PY_EDGE_CLONED_EXIT, join + j, PY_NO_INDEX};
        }
        return;
    }
    if (c->deferred_end > c->deferred_first) return;
    c->deferred_first = from->deferred_first;
    c->deferred_end = from->deferred_end;
}
/* A 3.10 manager exit copy entered both by a conditional test and by an
 * unconditional jump is no compiler layout: the test of an if without
 * else that skips to the manager exit gets its own copy. Loop exits and
 * breaks (FOR_ITER exhaustion) keep their established sharing. The if
 * reducers would print one shared exit for it. */
bool py_k80_legacy_exit_entries(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || !c->cleanups) return true;
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!r->with) continue;
        for (const cleanup_copy *m = r->copies; m; m = m->next)
        {
            if (m->first >= c->norm.count || ops[m->first].id != OP(POP_BLOCK)) continue;
            if (s->work < c->norm.count) return false;
            s->work -= c->norm.count;
            unsigned tests = 0, jumps = 0;
            for (uint32_t pc = 0; pc < c->norm.count; pc++)
                if ((ops[pc].flags & PY_JUMP) && !(ops[pc].flags & PY_SETUP) && ops[pc].target == m->first)
                {
                    if (ops[pc].id == OP(POP_JUMP_IF_FALSE) || ops[pc].id == OP(POP_JUMP_IF_TRUE)
                        || ops[pc].id == OP(POP_JUMP_IF_NONE) || ops[pc].id == OP(POP_JUMP_IF_NOT_NONE)) ++tests;
                    else if (!(ops[pc].flags & PY_COND)) ++jumps;
                }
            if (tests && jumps)
            {
                py_reason(c->result, ops + m->first, "3.10 manager exit copy is shared by a test and an arm jump");
                return false;
            }
        }
    }
    return true;
}
