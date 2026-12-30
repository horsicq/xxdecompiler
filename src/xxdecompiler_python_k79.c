/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k79.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_k71.h"
#include <string.h>

#define OP(n) XXBYTE_PYTHON_ID_##n
/* The 3.10-3.13 compilers copy an exit block of at most this many
 * instructions into every unconditional jump that targets it. */
#define K79_MAX_COPY 4u

static bool k79_release(const py_code *c, unsigned low, unsigned high)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, low) && c->view.mode <= XXBYTE_PYTHON_MODE(3, high);
}
static bool k79_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
/* Index of the code object in the unit, also for the partial views of
 * recover_range (they share the result record). */
static bool k79_index(const py_source *s, const py_code *c, size_t *index)
{
    if (!s->result || !c->result || c->result < s->result->code_objects) return false;
    *index = (size_t)(c->result - s->result->code_objects);
    return *index < s->count;
}
static bool k79_mark(py_source *s, const py_code *c)
{
    size_t index;
    if (!k79_index(s, c, &index)) return false;
    if (!s->k79_marks)
    {
        s->k79_marks = (uint8_t *)xdc_arena_alloc(&s->arena, s->count ? s->count : 1);
        if (!s->k79_marks) return false;
        memset(s->k79_marks, 0, s->count ? s->count : 1);
    }
    s->k79_marks[index] = 1;
    return true;
}
bool py_k79_admit(py_source *s, const py_code *c)
{
    return k79_mark(s, c);
}
void py_k79_begin(py_source *s, const py_code *c)
{
    size_t index;
    if (s->k79_marks && k79_index(s, c, &index)) s->k79_marks[index] = 0;
}
static bool k79_marked(const py_source *s, const py_code *c)
{
    size_t index;
    return s->k79_marks && k79_index(s, c, &index) && s->k79_marks[index];
}

bool py_k79_none_origin(py_source *s, const py_code *c, uint32_t pc, uint32_t origin)
{
    const py_op *ops = c->norm.ops;
    if (!k79_release(c, 12, 13) || !c->exception_count || c->norm.generator || pc >= c->norm.count
        || origin == PY_NO_INDEX || origin >= pc
        || (ops[pc].id != OP(POP_JUMP_IF_NONE) && ops[pc].id != OP(POP_JUMP_IF_NOT_NONE))
        || ops[pc].target <= pc + 1) return false;
    uint32_t length = pc - origin;
    /* Only the entry test of a rotated loop: its body ends with the cloned
     * operand, the same raw None test and the interruptible latch. */
    for (uint32_t latch = pc + 2 + length; latch < ops[pc].target && latch < c->norm.count; latch++)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[latch].id != OP(JUMP_BACKWARD) || ops[latch].raw.id != OP(JUMP_BACKWARD) || !k79_jump(ops + latch)
            || ops[latch].target != pc + 1) continue;
        const py_op *test = ops + latch - 1;
        if (test->id != ops[pc].id || test->raw.id != ops[pc].raw.id || test->target <= latch) return false;
        for (uint32_t k = 0; k < length; k++)
        {
            const py_op *a = ops + origin + k, *b = ops + latch - 1 - length + k;
            if (!s->work) return false;
            --s->work;
            if (a->id != b->id || a->arg != b->arg || a->flags != b->flags || a->raw.id != b->raw.id
                || a->raw_arg != b->raw_arg || (a->flags & (PY_JUMP | PY_STOP | PY_SETUP))) return false;
        }
        return k79_mark(s, c);
    }
    return false;
}

bool py_k79_cloned_exits(py_source *s, const py_code *c, uint32_t first, uint32_t body, uint32_t tail,
    uint32_t latch, uint32_t normal, uint32_t finish)
{
    const py_op *ops = c->norm.ops;
    if (!k79_release(c, 12, 13)) return true;
    if (finish > c->norm.count || normal > finish || ((finish - normal) & 1u)) return false;
    /* One incoming edge per copy. */
    for (uint32_t copy = normal; copy < finish; copy += 2)
    {
        unsigned edges = 0;
        for (uint32_t pc = 0; pc < c->norm.count; pc++)
        {
            if (!s->work) return false;
            --s->work;
            if (!(ops[pc].flags & PY_JUMP)) continue;
            if (ops[pc].target == copy + 1) return false;
            if (ops[pc].target != copy) continue;
            if (!(ops[pc].flags & PY_COND) || ++edges > 1) return false;
            if (!((pc >= first && pc < body) || (pc >= tail && pc <= latch))) return false;
        }
        if (edges != 1) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!s->work) return false;
        --s->work;
        if ((e->target >= normal && e->target < finish) || (e->first < finish && e->end > normal)) return false;
    }
    return true;
}

bool py_k79_forever_try(py_source *s, const py_code *c, const py_try_region *r, const py_loop *loop,
    uint32_t bound, uint32_t end)
{
    if (!k79_release(c, 12, 13) || !c->exception_count || c->norm.generator || c->cleanups || c->stars
        || !loop || loop->form != 3 || !end || end > c->norm.count || loop->latch + 1 != end || r->dispatch != end
        || r->first <= loop->header || bound <= r->first || bound > loop->latch || !r->handlers
        || r->depth != c->expression_base || r->after > c->norm.count || r->after <= r->dispatch) return false;
    const py_op *ops = c->norm.ops;
    uint32_t target = ops[end - 1].target;
    if (ops[end - 1].id != OP(JUMP_BACKWARD) || ops[end - 1].raw.id != OP(JUMP_BACKWARD) || !k79_jump(ops + end - 1)
        || (target != loop->header && (target != loop->header + 1 || ops[loop->header].id != OP(NOP)))
        || ops[r->dispatch].id != OP(PUSH_EXC_INFO)) return false;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!s->work) return false;
        --s->work;
        if (h->end <= h->first || h->end > r->after || h->effectful_tail) return false;
        bool leaves = ops[h->end - 1].id == OP(RETURN_VALUE) || ops[h->end - 1].id == OP(RAISE_VARARGS);
        bool again = h->pop != PY_NO_INDEX && h->pop != PY_NO_INDEX - 1 && h->tail + 1 == h->end
            && ops[h->tail].id == OP(JUMP_BACKWARD) && ops[h->tail].raw.id == OP(JUMP_BACKWARD)
            && k79_jump(ops + h->tail) && ops[h->tail].target == loop->header;
        if (!leaves && !again) return false;
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (!(ops[pc].flags & PY_JUMP)) continue;
        bool inside = pc >= r->dispatch && pc < r->after;
        bool into = ops[pc].target >= r->dispatch && ops[pc].target < r->after;
        if (inside == into) continue;
        if (!inside) return false; /* The handler block is entered through the table only. */
        if (!k79_jump(ops + pc) || ops[pc].id != OP(JUMP_BACKWARD) || ops[pc].target != loop->header) return false;
    }
    return k79_mark(s, c);
}

bool py_k79_try_return(py_source *s, py_code *c, const py_try_region *r, const py_loop *loop, uint32_t pc, uint32_t end)
{
    if (!k79_release(c, 12, 13) || !loop || !r || r->depth != 1 || r->protected_end != pc || r->first <= loop->header
        || r->dispatch < pc + 3 || !py_k71_for_return(s, c, loop, pc, end)) return false;
    bool boundary = false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!s->work) return false;
        --s->work;
        if (e->end == pc && e->target == r->dispatch && !e->lasti && e->depth == 1 && e->first >= r->first) boundary = true;
    }
    /* A jump behind the triple is the statement's own exit jump: the
     * compiler emitted it without a line and threads every unconditional
     * jump through it (a handler exit, the end of an if arm in front of the
     * try). Only conditional jumps of ordinary code reach it; nothing in
     * the handler block does. */
    const py_op *ops = c->norm.ops;
    if (pc + 3 < c->norm.count && k79_jump(ops + pc + 3))
        for (uint32_t at = 0; at < c->norm.count; at++)
        {
            if (!s->work) return false;
            --s->work;
            if (!(ops[at].flags & PY_JUMP) || ops[at].target != pc + 3) continue;
            if (k79_jump(ops + at) || (at >= r->dispatch && at < r->after)) return false;
        }
    return boundary && k79_mark(s, c);
}

bool py_k79_else_latch(py_source *s, const py_code *c, const py_try_region *r, const py_loop *loop,
    uint32_t protected_end, uint32_t normal_end, uint32_t end)
{
    if (!k79_release(c, 11, 11) || !c->exception_count || c->norm.generator || c->cleanups || c->stars
        || !loop || (loop->form != 1 && loop->form != 2) || !r || !r->handlers
        || normal_end != r->dispatch || protected_end + 1 >= normal_end || protected_end <= r->first
        || r->first <= loop->header || r->after != end || end > c->norm.count
        || r->depth != c->expression_base) return false;
    const py_op *ops = c->norm.ops, *latch = ops + normal_end - 1;
    if (latch->id != OP(JUMP_BACKWARD) || latch->raw.id != OP(JUMP_BACKWARD) || !k79_jump(latch)
        || latch->target != loop->header || ops[r->dispatch].id != OP(PUSH_EXC_INFO)) return false;
    /* I13: a 3.11 `while` loop is rotated: its body ends at the copied
     * bottom test, never with an unconditional jump back to the entry test.
     * Only a loop whose recovered latch is this very jump (a `for` loop, or
     * a while form that owns its backward latch) has this layout (found by
     * R9's full-fixture sweep: k66/src/blocks.py `while_try` jump 17 -> 1). */
    if (loop->form != 1 && loop->latch != normal_end - 1) return false;
    /* The else suite is ordinary code of this loop body: no entry of this
     * try covers it and nothing outside the statement jumps into it. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!s->work) return false;
        --s->work;
        if (e->target == r->dispatch && e->end > protected_end) return false;
        if (e->target >= protected_end && e->target < normal_end) return false;
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (!(ops[pc].flags & PY_JUMP)) continue;
        /* The exit jump of the statement carries no line when jumps are
         * threaded: an unconditional jump to it (the end of an if arm, a
         * handler exit) is threaded to the loop header. Conditional jumps
         * carry a line and keep targeting it on 3.11. */
        if (k79_jump(ops + pc) && ops[pc].target == normal_end - 1) return false;
        /* An inline handler falling through to an explicit continue
         * after the try would also bring the else arm to that continue.
         * Here the else arm is known to jump directly to the header. */
        if (pc >= r->dispatch && pc < r->after && r->after == loop->latch
            && k79_jump(ops + pc) && ops[pc].target == r->after) return false;
        if (pc >= r->first && pc < r->after) continue;
        if (ops[pc].target > r->first && ops[pc].target < r->after) return false;
    }
    return k79_mark(s, c);
}

bool py_k79_for_break(py_source *s, const py_code *c, uint32_t header, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (!k79_release(c, 11, 13) || header >= c->norm.count || pc <= header + 1 || pc >= c->norm.count
        || ops[header].id != OP(FOR_ITER)) return false;
    uint32_t end = ops[header].target, after = end;
    if (end >= c->norm.count || pc >= end) return false;
    if (ops[after].id == OP(END_FOR)) ++after;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && after < c->norm.count && ops[after].id == OP(POP_TOP)) ++after;
    if (!k79_jump(ops + pc) || ops[pc].raw.id != OP(JUMP_FORWARD) || ops[pc].target < after || ops[pc].target > c->norm.count
        || ops[pc - 1].id != OP(POP_TOP) || ops[pc - 1].raw.id != OP(POP_TOP)) return false;
    /* The pop is reached only by falling through: a jump to the exit jump
     * itself would skip the iterator pop. */
    for (uint32_t at = 0; at < c->norm.count; at++)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[at].flags & PY_JUMP) && ops[at].target == pc) return false;
    }
    /* The compiler ends every protected suite of the loop body (its
     * POP_BLOCK) in front of the iterator pop: no entry that starts inside
     * the loop covers the pop or the jump. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!s->work) return false;
        --s->work;
        if (e->first > header && e->first < pc + 1 && e->end > pc - 1 && e->target <= end) return false;
    }
    return true; /* The caller marks the code object when its proof succeeds (py_k79_admit). */
}

/* An unconditional jump that the tree spells `break` lands on the block the
 * compiler would have copied in its place when that block is a short frame
 * exit. Such a jump is not compiler output: the source statement compiles to
 * the inlined copy. On 3.12/3.13 the same holds for every unconditional
 * jump of ordinary code (the end of an if arm, the jump over an else arm);
 * only the jump that ends an out-of-line handler legitimately targets a
 * short exit, so jumps inside handler blocks and the exits of `with`
 * cleanups (a jump behind POP_EXCEPT) are judged as break edges only, as is
 * generator plumbing. Round 3: a code object with cleanup regions is no
 * longer exempt as a whole. The length is counted in normalized instructions
 * (RETURN_CONST is LOAD_CONST, RETURN_VALUE), as the compiler counts before
 * it fuses them. */
static bool k79_copied_exit(py_source *s, const py_code *c, uint32_t target)
{
    const py_op *ops = c->norm.ops;
    uint32_t length = 0;
    while (target + length < c->norm.count && length < K79_MAX_COPY)
    {
        const py_op *p = ops + target + length;
        if (!s->work) return true;
        --s->work;
        if (p->flags & (PY_JUMP | PY_SETUP | PY_GEN_SKIP)) return false;
        if (p->id == OP(FOR_ITER) || p->id == OP(NOP)) return false;
        ++length;
        if (p->flags & PY_STOP) return p->id == OP(RETURN_VALUE) || p->id == OP(RAISE_VARARGS);
    }
    return false;
}

/* 3.13: an else suite whose last statement is an `if` without else and with
 * a body that leaves joins the end of the try statement through the false
 * edge alone. The compiler keeps the jump over the handlers as a line marker
 * (NOP) at that join; region recovery reads the marker as a trailing pass of
 * the suite. Without it these statements are not an else suite of the try,
 * whatever the handlers do (K76 judges only the case where they all leave
 * and a statement follows). */
static bool k79_leaves(const py_stmt *st)
{
    return st && (st->kind == PS_RETURN || st->kind == PS_RAISE || st->kind == PS_BREAK || st->kind == PS_CONTINUE);
}
static bool k79_else_markers(py_source *s, py_code *c, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_TRY && st->orelse && st->handlers)
        {
            const py_stmt *last = st->orelse;
            while (last->next)
            {
                if (!s->work) return false;
                --s->work;
                last = last->next;
            }
            /* An elif chain without a final else joins through its last false edge as well. */
            for (unsigned links = 0; last->kind == PS_IF && last->orelse && last->orelse->kind == PS_IF && !last->orelse->next
                && links < 64; links++)
            {
                if (!s->work) return false;
                --s->work;
                last = last->orelse;
            }
            if (last->kind == PS_IF && !last->orelse && last->body)
            {
                const py_stmt *tail = last->body;
                while (tail->next)
                {
                    if (!s->work) return false;
                    --s->work;
                    tail = tail->next;
                }
                if (k79_leaves(tail))
                {
                    py_reason(c->result, NULL, "else suite ends with a leaving branch but has no try-end line marker (3.13 keeps one)");
                    return false;
                }
            }
        }
        if (!k79_else_markers(s, c, st->body, depth + 1) || !k79_else_markers(s, c, st->orelse, depth + 1)
            || !k79_else_markers(s, c, st->finalbody, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
        {
            if (!s->work) return false;
            --s->work;
            if (!k79_else_markers(s, c, h->body, depth + 1)) return false;
        }
    }
    return true;
}
/* Decision shapes whose jump routing the existing reducers do not prove in
 * code that owns exception entries. An edited input in which one conditional
 * jump of an if/elif/else or of a boolean chain was retargeted is printed by
 * them as one of these forms although the printed source compiles to other
 * jumps (measured with the K79 probe grammar on 3.11-3.13, also for code the
 * base recovers). A code object recovered through a K79 admission that
 * prints one of them is refused:
 *  - an `if` whose body ends with an `if` or `assert` while the outer or
 *    that inner statement has an else/elif arm (the routing of the inner
 *    false edge around the outer arm end is what the edits change);
 *  - `not` applied to a single in / not in comparison, or to an is / is not
 *    comparison with another right operand than None (the compiler folds
 *    the negation into the comparison; only the None tests, which have
 *    their own jump opcodes, are printed that way for compiler output:
 *    measured on every verified statement test of the 3.11-3.13 library);
 *  - 3.11: a boolean value (not a statement test) whose first operand is a
 *    chain of the same operator (3.11 threads the inner jump, the flat chain
 *    is the output; in a statement test the same tree is how nested ifs are
 *    joined and is proven by the reducers). */
static bool k79_same_bool(const py_expr *e, const py_expr *inner)
{
    return inner && inner->kind == PE_BOOL && !(e->flags & 16) && !(inner->flags & 16) && e->text && inner->text
        && !strcmp(e->text, inner->text);
}
static bool k79_expr_shapes(py_source *s, py_code *c, const py_expr *e, unsigned depth, bool test)
{
    if (!e) return true;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (e->kind == PE_UNARY && e->text && !strncmp(e->text, "not", 3) && e->a && e->a->kind == PE_COMPARE && e->a->text
        && (!strcmp(e->a->text, "in") || !strcmp(e->a->text, "not in")
            || ((!strcmp(e->a->text, "is") || !strcmp(e->a->text, "is not"))
                && !(e->a->b && e->a->b->text && !strcmp(e->a->b->text, "None")))))
    {
        py_reason(c->result, NULL, "negated membership or identity test beside loop-protected code: the compiler folds the negation");
        return false;
    }
    test = test && (e->kind == PE_BOOL || (e->kind == PE_UNARY && e->text && !strncmp(e->text, "not", 3)));
    if (!test && c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && e->kind == PE_BOOL && k79_same_bool(e, e->a))
    {
        py_reason(c->result, NULL, "left-nested boolean chain beside loop-protected code: 3.11 threads it into the flat chain");
        return false;
    }
    if (!k79_expr_shapes(s, c, e->a, depth + 1, test || e->kind == PE_CONDITIONAL) || !k79_expr_shapes(s, c, e->b, depth + 1, test)
        || !k79_expr_shapes(s, c, e->c, depth + 1, false)) return false;
    if (e->items)
        for (size_t i = 0; i < e->count; i++)
            if (!k79_expr_shapes(s, c, e->items[i], depth + 1, false)) return false;
    return true;
}
static bool k79_decision_shapes(py_source *s, py_code *c, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        const py_stmt *last = st->kind == PS_IF ? st->body : NULL;
        while (last && last->next)
        {
            if (!s->work) return false;
            --s->work;
            last = last->next;
        }
        if (last && (last->kind == PS_IF || last->kind == PS_ASSERT) && (st->orelse || last->orelse))
        {
            py_reason(c->result, NULL, "nested conditional with an else arm beside loop-protected code: its jump routing is not proven");
            return false;
        }
        bool test = st->kind == PS_IF || st->kind == PS_WHILE || st->kind == PS_ASSERT;
        if (!k79_expr_shapes(s, c, st->a, 0, test) || !k79_expr_shapes(s, c, st->b, 0, false)
            || !k79_expr_shapes(s, c, st->c, 0, false)) return false;
        if (!k79_decision_shapes(s, c, st->body, depth + 1) || !k79_decision_shapes(s, c, st->orelse, depth + 1)
            || !k79_decision_shapes(s, c, st->finalbody, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
        {
            if (!s->work) return false;
            --s->work;
            if (!k79_expr_shapes(s, c, h->type, 0, false) || !k79_decision_shapes(s, c, h->body, depth + 1)) return false;
        }
    }
    return true;
}
/* Source line per instruction (-1 without one), for the threading rule. */
#define K79_MAX_POSITIONS (1024u * 1024u)
static int32_t *k79_lines(py_source *s, const py_code *c)
{
    const py_norm *n = &c->norm;
    size_t count = 0;
    if (xxbyte_python_view_positions(&c->view, NULL, 0, &count) != XXBYTE_STATUS_OK
        || count > K79_MAX_POSITIONS || count > s->work || n->count > s->work - count) return NULL;
    s->work -= count + n->count;
    xxbyte_python_position *positions =
        (xxbyte_python_position *)xdc_arena_alloc(&s->arena, (count ? count : 1) * sizeof(*positions));
    int32_t *lines = (int32_t *)xdc_arena_alloc(&s->arena, (n->count ? n->count : 1) * sizeof(*lines));
    if (!positions || !lines
        || xxbyte_python_view_positions(&c->view, positions, count, &count) != XXBYTE_STATUS_OK) return NULL;
    size_t at = 0;
    for (size_t j = 0; j < n->count; j++)
    {
        uint32_t offset = n->ops[j].offset;
        while (at < count && positions[at].end <= offset) ++at;
        lines[j] = at < count && positions[at].start <= offset ? (int32_t)positions[at].line : -1;
    }
    return lines;
}
/* A jump the compiler emitted without a line of its own (the jump over the
 * handlers, a handler's fall-through, the end of an if arm, a `for` latch)
 * has no line in the final table, or the line of the instruction it follows
 * in its block. */
static bool k79_lineless(const py_code *c, const int32_t *lines, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (lines[pc] < 0) return true;
    return pc && !(ops[pc - 1].flags & PY_STOP) && !k79_jump(ops + pc - 1) && lines[pc - 1] == lines[pc];
}
/* Jump threading (3.11-3.13): an unconditional jump to an unconditional
 * jump is replaced by a jump to the final target when the second jump
 * carries no line (3.12, 3.13) or when neither does (3.11). An input that
 * still has such a pair is not compiler output; its source compiles to the
 * threaded form. */
static bool k79_threaded(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    int32_t *lines = NULL;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && (ops[pc].flags & PY_COND) && (ops[pc].flags & PY_JUMP)
            && ops[pc].target < pc && ops[ops[pc].target].id == OP(FOR_ITER))
        {
            /* 3.11: a conditional jump reaches a `for` header backward only by
             * being threaded through a jump with its own line (a `continue`
             * on the line of the test). The loop's jump behind it is where an
             * untaken branch joins; when that jump has no line or another
             * line, the conditional jump targets it, not the header. */
            uint32_t header = ops[pc].target, end = ops[header].target;
            for (uint32_t at = pc + 1; at < end && at < c->norm.count; at++)
            {
                if (!s->work) return false;
                --s->work;
                if (!k79_jump(ops + at) || ops[at].target != header) continue;
                if (!lines && !(lines = k79_lines(s, c))) return false;
                if (lines[at] < 0 || lines[at] != lines[pc])
                {
                    py_reason(c->result, ops + pc, "conditional jump targets the for header past a jump it is not threaded through");
                    return false;
                }
                break;
            }
            continue;
        }
        if (!k79_jump(ops + pc) || (ops[pc].flags & PY_SETUP) || ops[pc].target >= c->norm.count) continue;
        uint32_t target = ops[pc].target;
        if (!k79_jump(ops + target) || (ops[target].flags & PY_SETUP) || ops[target].target == target
            || ops[target].target == ops[pc].target) continue;
        if (!lines && !(lines = k79_lines(s, c))) return false;
        if (!k79_lineless(c, lines, target)) continue;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && !k79_lineless(c, lines, pc)) continue;
        py_reason(c->result, ops + pc, "jump targets a line-less jump that the compiler threads through");
        return false;
    }
    return true;
}
/* A NOP survives in compiler output only as the carrier of a line that no
 * neighbour has: a NOP directly followed by an instruction of its own line
 * is removed (none in the 3.11-3.13 library, scan_nop.py). An input with
 * such a pair is a respelled instruction padded to its old size. */
static bool k79_nop_lines(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    int32_t *lines = NULL;
    for (uint32_t pc = 0; pc + 1 < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[pc].raw.id != OP(NOP) || (ops[pc].flags & PY_GEN_SKIP)) continue;
        if (!lines && !(lines = k79_lines(s, c))) return false;
        if (lines[pc] >= 0 && lines[pc] == lines[pc + 1] && ops[pc + 1].offset > ops[pc].offset)
        {
            py_reason(c->result, ops + pc, "NOP shares its line with the instruction behind it: the compiler removes it");
            return false;
        }
    }
    return true;
}
/* The jump at pc ends an exception handler or the suppressing path of a
 * `with`: it follows POP_EXCEPT, possibly behind the pops of the `with`
 * cleanup or the unbinding of a handler name (LOAD_CONST None, STORE, DELETE). */
static bool k79_handler_exit(const py_code *c, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    for (unsigned back = 1; back <= 4 && back <= pc; back++)
    {
        uint32_t id = ops[pc - back].id;
        if (id == OP(POP_EXCEPT)) return true;
        if (id != OP(POP_TOP) && id != OP(LOAD_CONST) && id != OP(STORE_FAST) && id != OP(DELETE_FAST) && id != OP(STORE_NAME)
            && id != OP(DELETE_NAME) && id != OP(STORE_DEREF) && id != OP(DELETE_DEREF) && id != OP(STORE_GLOBAL)
            && id != OP(DELETE_GLOBAL)) return false;
    }
    return false;
}
/* 3.13: the compiler spells a backward jump uninterruptible exactly where it
 * emits the exit of an exception handler or of a `with` cleanup that falls
 * through (and in generator plumbing, which K79 does not admit). A source
 * `continue`, also as the last statement of a handler, and every loop latch,
 * also of a loop inside a handler, is the interruptible spelling. The shared
 * input proof accepts either spelling in any 3.13 code object that owns
 * exception entries, and the reducers print a handler exit the same way for
 * both. Judged per jump (round 3): an uninterruptible jump must be such an
 * exit that the tree does not spell `continue`; an interruptible jump at
 * such an exit must be a printed `continue` or latch. */
static bool k79_no_interrupt313(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (!k79_jump(ops + pc) || ops[pc].target >= pc || ops[ops[pc].target].id == OP(SEND)) continue;
        bool exit = k79_handler_exit(c, pc);
        if (ops[pc].raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT))
        {
            if (exit && c->edges[pc].kind == PY_EDGE_NONE) continue;
            py_reason(c->result, ops + pc, "uninterruptible backward jump outside an exception handler");
            return false;
        }
        if (ops[pc].raw.id == OP(JUMP_BACKWARD) && exit && c->edges[pc].kind == PY_EDGE_NONE)
        {
            py_reason(c->result, ops + pc, "handler exit that falls through is spelled as an interruptible backward jump");
            return false;
        }
    }
    return true;
}
/* 3.11 keeps handlers inline behind the else suite: a handler leaves forward
 * (to the statement behind the try), to an enclosing loop header in front
 * of the try, or out of the frame. No jump of a handler targets the
 * protected or else suite of its own try statement; accepting one would
 * read the else suite as a continuation the handler falls into. */
static bool k79_handler_exits311(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (const py_try_region *r = c->tries; r; r = r->next)
        for (const exception_handler *h = r->handlers; h; h = h->following)
            for (uint32_t pc = h->type_first; pc < h->next && pc < c->norm.count; pc++)
            {
                if (!s->work) return false;
                --s->work;
                if ((ops[pc].flags & PY_JUMP) && !(ops[pc].flags & PY_SETUP)
                    && ops[pc].target > r->first && ops[pc].target < r->dispatch)
                {
                    py_reason(c->result, ops + pc, "inline handler jumps back into its own try statement");
                    return false;
                }
            }
    return true;
}
/* 3.12: the latch of a `for` statement carries no line, so the compiler
 * threads a conditional jump that would target it to the loop header (an
 * inverted test with its own backward jump). A conditional jump onto the
 * latch itself is not compiler output; the reducers print it as a nested
 * conditional whose false edge skips the rest of the body. Loops of inlined
 * comprehensions are not statement loops and are not judged. A jump that
 * ends a protected suite is not that latch: the block end in front of it
 * keeps the compiler from threading (the last `if` of a try body in a loop
 * legitimately targets it), so a latch at the end of an exception entry or
 * behind a frame exit is left alone. */
static bool k79_for_latch312(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (!(ops[pc].flags & PY_JUMP) || !(ops[pc].flags & PY_COND) || (ops[pc].flags & PY_SETUP)
            || ops[pc].target <= pc || ops[pc].target >= c->norm.count) continue;
        uint32_t latch = ops[pc].target;
        if (!k79_jump(ops + latch) || c->edges[latch].kind != PY_EDGE_LATCH || ops[latch].target >= latch
            || ops[ops[latch].target].id != OP(FOR_ITER) || !latch || (ops[latch - 1].flags & PY_STOP)) continue;
        bool suite_end = false;
        for (size_t i = 0; i < c->exception_count && !suite_end; i++)
        {
            if (!s->work) return false;
            --s->work;
            suite_end = c->exceptions[i].end == latch;
        }
        if (suite_end) continue;
        py_reason(c->result, ops + pc, "conditional jump targets the line-less latch of a for statement");
        return false;
    }
    return true;
}
/* 3.11 keeps a try statement in one piece (suite, else suite, exit jump,
 * handlers): it is entered at its first instruction only. A jump from
 * outside into it (onto its exit jump, into its else suite) is not compiler
 * output; region recovery would move the jumping statement into the try. */
static bool k79_try_entries311(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!r->handlers || r->after > c->norm.count || r->after <= r->first) continue;
        for (uint32_t pc = 0; pc < c->norm.count; pc++)
        {
            if (!s->work) return false;
            --s->work;
            if (pc >= r->first && pc < r->after) continue;
            if ((ops[pc].flags & PY_JUMP) && !(ops[pc].flags & PY_SETUP) && ops[pc].target > r->first && ops[pc].target < r->after)
            {
                py_reason(c->result, ops + pc, "jump from outside into an inline try statement");
                return false;
            }
        }
    }
    return true;
}
/* 3.13 folds the boolean conversion of a comparison into COMPARE_OP (operand
 * bit 16) exactly when its result is consumed by a conditional jump or by
 * `not`. The printed comparison compiles with the bit its consumer implies,
 * so an input with the other bit is not compiler output. */
static bool k79_compare_flags313(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = 0; pc + 1 < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[pc].raw.id != OP(COMPARE_OP)) continue;
        uint32_t next = ops[pc + 1].id;
        bool wants = next == OP(POP_JUMP_IF_TRUE) || next == OP(POP_JUMP_IF_FALSE) || next == OP(UNARY_NOT);
        if (((ops[pc].raw_arg & 16u) != 0) != wants)
        {
            py_reason(c->result, ops + pc, "comparison boolean-conversion flag does not match its consumer");
            return false;
        }
    }
    return true;
}
/* 3.12/3.13 remove unused constants: every slot behind the first is the
 * operand of an instruction. An input with an unreferenced slot is not
 * compiler output, and its source would compile to a shorter table. */
static bool k79_constants(py_source *s, py_code *c)
{
    uint32_t count = c->view.metadata.const_count;
    if (count < 2) return true;
    uint8_t *used = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    if (!used) return false;
    memset(used, 0, count);
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *p = c->norm.ops + pc;
        if (!s->work) return false;
        --s->work;
        if ((p->id == OP(LOAD_CONST) || p->id == OP(KW_NAMES)) && p->arg < count) used[p->arg] = 1;
    }
    for (uint32_t slot = 1; slot < count; slot++)
    {
        if (!s->work) return false;
        --s->work;
        if (!used[slot])
        {
            py_reason(c->result, NULL, "constant slot is not the operand of any instruction (3.12/3.13 drop unused constants)");
            return false;
        }
    }
    return true;
}

bool py_k79_final(py_source *s, py_code *c)
{
    if (!k79_marked(s, c)) return true;
    const py_op *ops = c->norm.ops;
    /* A local that no instruction stores is declared from a dead block,
     * which recovery infers from the single NOP of the code object. In a
     * marked code object that NOP can be the marker of the admitted try
     * statement, so the inference is not available. */
    if (!k79_decision_shapes(s, c, c->first, 0))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "source node/allocation/work limit");
        return false;
    }
    if (c->dead_locals)
    {
        py_reason(c->result, NULL, "local without a store beside a try marker: its dead-block declaration is not proven");
        return false;
    }
    if (k79_release(c, 12, 13) && !k79_constants(s, c))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "source node/allocation/work limit");
        return false;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && !k79_else_markers(s, c, c->first, 0))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "source node/allocation/work limit");
        return false;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && !k79_compare_flags313(s, c))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "source node/allocation/work limit");
        return false;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && !k79_handler_exits311(s, c))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "source node/allocation/work limit");
        return false;
    }
    if (k79_release(c, 11, 13) && !k79_nop_lines(s, c))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "line table/allocation/work limit of the jump threading proof");
        return false;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && !k79_no_interrupt313(s, c))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "source node/allocation/work limit");
        return false;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 12) && !k79_for_latch312(s, c))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "source node/allocation/work limit");
        return false;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && !k79_try_entries311(s, c))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "source node/allocation/work limit");
        return false;
    }
    if (k79_release(c, 11, 13) && !k79_threaded(s, c))
    {
        if (!c->result->reason[0]) py_reason(c->result, NULL, "line table/allocation/work limit of the jump threading proof");
        return false;
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work)
        {
            py_reason(c->result, NULL, "source node/allocation/work limit");
            return false;
        }
        --s->work;
        if (!k79_jump(ops + pc) || ops[pc].target >= c->norm.count) continue;
        if (!(ops[pc].flags & PY_SETUP) && ops[pc].target == pc + 1)
        {
            /* The compilers remove a jump to the next instruction (none in the 3.11-3.13 library). */
            py_reason(c->result, ops + pc, "jump to the next instruction is not compiler output");
            return false;
        }
        bool ordinary = k79_release(c, 12, 13) && !c->norm.generator && !(ops[pc].flags & PY_SETUP)
            && ops[pc].target > pc && !k79_handler_exit(c, pc), dead_protected = false;
        for (const py_try_region *r = c->tries; r && (ordinary || !dead_protected); r = r->next)
        {
            if (!s->work) break;
            --s->work;
            if (pc >= r->dispatch && pc < r->after) ordinary = false;
            else if (pc >= r->first && pc < r->protected_end)
            {
                bool dead = true;
                for (size_t i = 0; i < c->exception_count; i++)
                {
                    if (!s->work) { dead = false; break; }
                    --s->work;
                    if (c->exceptions[i].target == r->dispatch && !c->exceptions[i].lasti)
                    { dead = false; break; }
                }
                if (dead) { ordinary = false; dead_protected = true; }
            }
        }
        if (!dead_protected && (c->edges[pc].kind == PY_EDGE_BREAK || ordinary) && k79_copied_exit(s, c, ops[pc].target))
        {
            py_reason(c->result, s->work ? ops + pc : NULL, s->work
                ? "loop exit jump targets a short frame exit the compiler copies in place" : "source node/allocation/work limit");
            return false;
        }
    }
    return true;
}
