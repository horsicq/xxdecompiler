/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k96.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_while.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_k82.h"
#include "xxdecompiler_python_branches.h"
#include "xxdecompiler_python_compose.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool spend(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
/* The constant in slot `slot` of the code object is None. */
static bool none_const(py_source *s, const py_code *c, uint32_t slot)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}
bool py_k96_body_exit(py_source *s, const py_code *c)
{
    if (!legacy(c) || (c->view.metadata.flags & 1u) || !c->first || c->exception_count) return false;
    const py_stmt *last = c->first;
    while (last->next)
    {
        if (!spend(s)) return false;
        last = last->next;
    }
    if (last->kind != PS_WHILE) return false;
    uint32_t end = py_legacy_infinite_end(s, c, last);
    /* The implicit exit follows the loop's end directly and is inaccessible. */
    if (end == PY_NO_INDEX || end + 3 != c->norm.count) return false;
    const py_op *load = c->norm.ops + end + 1, *ret = c->norm.ops + end + 2;
    return (load->flags & PY_LEGACY_DEAD) && load->raw.id == OP(LOAD_CONST) && none_const(s, c, load->raw_arg)
        && ret->raw.id == OP(RETURN_VALUE);
}
uint32_t py_k96_empty_latch(py_source *s, const py_code *c, const py_stmt *loop)
{
    if (!legacy(c) || !loop || loop->kind != PS_WHILE || !c->owners || loop->orelse) return PY_NO_INDEX;
    if (!loop->body || loop->body->kind != PS_PASS || loop->body->next) return PY_NO_INDEX;
    uint32_t found = PY_NO_INDEX;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return PY_NO_INDEX;
        if (c->owners[pc] != loop->identity) continue;
        const py_op *op = c->norm.ops + pc;
        /* Only the latch: a test, setup or any other owned instruction is
         * some other loop shape. */
        if (found != PY_NO_INDEX || (op->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || op->raw.id != OP(JUMP_ABSOLUTE)
            || op->target != pc) return PY_NO_INDEX;
        found = pc;
    }
    return found;
}
/* Every handler covering `a` covers `b` as often, and the reverse. */
static bool same_protection(py_source *s, const py_code *c, uint32_t a, uint32_t b)
{
    if (c->exception_count > 256) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        bool in_a = e->first <= a && a < e->end, in_b = e->first <= b && b < e->end;
        if (!in_a && !in_b) continue;
        size_t count_a = 0, count_b = 0;
        for (size_t j = 0; j < c->exception_count; j++)
        {
            if (!spend(s)) return false;
            const py_exception *f = c->exceptions + j;
            if (f->target != e->target) continue;
            count_a += f->first <= a && a < f->end;
            count_b += f->first <= b && b < f->end;
        }
        if (count_a != count_b) return false;
    }
    return true;
}
bool py_k96_empty_arm(py_source *s, py_code *c, py_code *yes, py_expr *test, uint32_t pc, uint32_t body, uint32_t target,
    uint32_t yes_end, uint32_t join, const struct py_loop *loop)
{
    if (!legacy(c) || !c->exception_count || !c->exceptions || c->norm.generator || yes->first || pc >= c->norm.count
        || body != pc + 1 || target != body + 1 || yes_end != body || join <= target || join >= c->norm.count
        /* Outside a loop the values below the statement are the protocol
         * items of the enclosing with/handler/finally blocks; inside one,
         * K82's iterator rule stands. */
        || (loop && !py_k82_empty_arm_loop(c, loop, pc, body, join))) return false;
    const py_op *condition = c->norm.ops + pc, *jump = c->norm.ops + body;
    if (condition->raw.id != OP(POP_JUMP_IF_FALSE) || condition->id != OP(POP_JUMP_IF_FALSE) || condition->target != target
        || jump->raw.id != OP(JUMP_FORWARD) || jump->id != OP(JUMP_FORWARD) || jump->target != join
        || (jump->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || !py_proof_test(c, pc) || !py_legacy_test_operand(s, c, test))
        return false;
    if (condition->raw.operand_count != 1 || condition->raw.operands[0].type != XXBYTE_OPERAND_BRANCH
        || condition->raw.operands[0].value != c->norm.ops[target].offset
        || jump->raw.operand_count != 1 || jump->raw.operands[0].type != XXBYTE_OPERAND_BRANCH
        || jump->raw.operands[0].value != c->norm.ops[join].offset) return false;
    if (!same_protection(s, c, pc, body) || !same_protection(s, c, pc, target)) return false;
    for (uint32_t i = 0; i < c->norm.count; ++i)
    {
        if (!spend(s)) return false;
        const py_op *p = c->norm.ops + i;
        if (p->raw.operand_count && p->raw.operands[0].type == XXBYTE_OPERAND_BRANCH
            && p->raw.operands[0].value == jump->offset) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        if (c->exceptions[i].target == body || c->exceptions[i].target == target) return false;
    }
    if (!py_add_stmt(s, yes, PS_PASS, NULL, NULL)) return false;
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    return true;
}
bool py_k96_local_join(py_source *s, const py_code *c, uint32_t pc, uint32_t end, uint32_t join)
{
    if (!legacy(c) || !c->exception_count || !c->exceptions || c->norm.generator || pc >= c->norm.count || join <= pc + 1
        || join > end || join >= c->norm.count || join - pc > 4096) return false;
    const py_op *test = c->norm.ops + pc;
    if (!(test->flags & PY_COND) || (test->flags & PY_SETUP) || test->target != join) return false;
    for (uint32_t j = pc; j < join; j++)
    {
        if (!spend(s)) return false;
        const py_op *op = c->norm.ops + j;
        /* Straight forward code: every jump stays in (j, join]; no setup,
         * no exit of the frame, no hidden generator machinery. */
        if ((op->flags & (PY_SETUP | PY_STOP | PY_GEN_SKIP | PY_GEN_EXPR)) || op->id == OP(YIELD_VALUE)) return false;
        if ((op->flags & (PY_JUMP | PY_COND)) && (op->target <= j || op->target > join)) return false;
        if (j > pc && !same_protection(s, c, pc, j)) return false;
    }
    if (!same_protection(s, c, pc, join)) return false;
    /* Nothing outside [pc, join) enters (pc, join]: neither a jump nor a setup
     * nor an exception entry; the join itself may be named from outside. */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!spend(s)) return false;
        if (j >= pc && j < join) continue;
        const py_op *op = c->norm.ops + j;
        if ((op->flags & (PY_JUMP | PY_COND | PY_SETUP)) && op->target > pc && op->target < join) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        if (c->exceptions[i].target > pc && c->exceptions[i].target < join) return false;
    }
    return true;
}
/* The try region of the loop body [header, end) whose handler block holds pc. */
static const py_try_region *island(py_source *s, const py_code *c, uint32_t header, uint32_t end, uint32_t pc)
{
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!spend(s)) return NULL;
        if (r->first > header && r->first < end && pc >= r->dispatch && pc < r->after) return r;
    }
    return NULL;
}
bool py_k96_for_terminal(py_source *s, const py_code *c, uint32_t header)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 10)
        || !c->exception_count || c->norm.generator || c->cleanups || c->stars || header >= c->norm.count) return false;
    const py_op *ops = c->norm.ops;
    uint32_t end = ops[header].target;
    if (ops[header].id != OP(FOR_ITER) || ops[header].raw.id != OP(FOR_ITER) || (ops[header].flags & PY_ASYNC_FOR)
        || end <= header + 1 || end >= c->norm.count || end - header > 2048) return false;
    /* Every try statement that starts in the body ends in it. */
    bool any = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!spend(s)) return false;
        if (r->first <= header || r->first >= end) continue;
        if (r->first >= r->protected_end || r->protected_end > r->dispatch || r->dispatch >= r->after || r->after > end) return false;
        any = true;
    }
    if (!any) return false;
    /* No exception entry of the body unwinds outside it, and nothing outside
     * the body enters it except through the header. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        const py_exception *e = c->exceptions + i;
        if (e->first < end && e->end > header + 1 && (e->first <= header || e->end > end || e->target <= header || e->target >= end))
            return false;
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!spend(s)) return false;
        if (pc > header && pc < end) continue;
        if ((ops[pc].flags & (PY_JUMP | PY_COND | PY_SETUP)) && ops[pc].target > header && ops[pc].target < end) return false;
    }
    uint8_t *good = (uint8_t *)xdc_arena_alloc(&s->arena, end - header);
    if (!good) return false;
    memset(good, 0, end - header);
    for (uint32_t pc = end; pc-- > header + 1;)
    {
        if (!spend(s)) return false;
        const py_op *p = ops + pc;
        if (p->flags & (PY_GEN_SKIP | PY_GEN_EXPR)) return false;
        if (p->id == OP(FOR_ITER) || p->id == OP(YIELD_VALUE)) return false;
        const py_try_region *r = island(s, c, header, end, pc);
        if (r)
        {
            /* Handler blocks: a continue (the jump to the header), a jump
             * forward inside the block or to the statement's end, a re-raise,
             * return or raise. The try recovery proves the rest. */
            if ((p->flags & (PY_JUMP | PY_COND)) && p->target != header
                && (p->target <= pc || p->target > r->after || (p->target == r->after && r->after < end && !good[r->after - header])
                    || p->target == end)) return false;
            if (p->flags & PY_SETUP) return false;
            good[pc - header] = 1;
            continue;
        }
        bool exit = (p->flags & PY_STOP) != 0;
        if (p->flags & PY_SETUP)
        {
            /* The setup of a try statement of the body: its dispatch is its
             * handler block. */
            bool own = false;
            for (const py_try_region *t = c->tries; t; t = t->next)
            {
                if (!spend(s)) return false;
                if (t->first > header && t->first < end && t->dispatch == p->target && pc == t->first) own = true;
            }
            if (!own) return false;
            exit = pc + 1 < end && good[pc + 1 - header];
        }
        else if (p->flags & (PY_JUMP | PY_COND))
        {
            if (p->target <= pc || p->target >= end || !good[p->target - header]) return false;
            exit = !(p->flags & PY_COND) || (pc + 1 < end && good[pc + 1 - header]);
        }
        else if (!exit) exit = pc + 1 < end && good[pc + 1 - header];
        good[pc - header] = (uint8_t)exit;
    }
    return good[1] != 0;
}
bool py_k96_handler_continue(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 10)
        || !loop || loop->form != 1 || pc >= c->norm.count || loop->header >= c->norm.count
        || c->norm.ops[pc].target != loop->header || (c->norm.ops[pc].flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP) return false;
    uint32_t end = c->norm.ops[loop->header].target;
    if (pc <= loop->header || pc >= end || !island(s, c, loop->header, end, pc)) return false;
    return py_k96_for_terminal(s, c, loop->header);
}
bool py_k96_for_return(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9) || !loop || loop->form != 1
        || c->expression_base != 1 || !c->exception_count || !c->exceptions || c->exception_count > 1024 || c->norm.generator
        || c->cleanups || c->stars || !pc || pc >= end || end > c->norm.count || end - pc < 3 || pc + 3 > loop->normal_exit
        || loop->header >= pc || !c->loops || !c->block_at || !c->block_count) return false;
    const py_op *ops = c->norm.ops, *p = ops + pc;
    if (p[0].id != OP(SWAP) || p[0].arg != 2 || p[0].raw.id != OP(ROT_TWO) || p[0].flags
        || p[1].id != OP(POP_TOP) || p[1].raw.id != OP(POP_TOP) || p[1].flags
        || p[2].id != OP(RETURN_VALUE) || p[2].raw.id != OP(RETURN_VALUE) || p[2].flags != PY_STOP
        || ops[loop->header].id != OP(FOR_ITER) || ops[loop->header].raw.id != OP(FOR_ITER)) return false;
    /* The value comes from the statement itself, not from an unwinding
     * protocol (a return out of a try body, handler, with or finally block
     * spells its own block exits in front of the rotation). */
    switch (ops[pc - 1].raw.id)
    {
    case OP(POP_BLOCK): case OP(POP_EXCEPT): case OP(POP_FINALLY): case OP(CALL_FINALLY): case OP(BEGIN_FINALLY):
    case OP(END_FINALLY): case OP(RERAISE): case OP(WITH_CLEANUP_START): case OP(WITH_CLEANUP_FINISH): case OP(POP_TOP):
    case OP(ROT_TWO): case OP(ROT_THREE): case OP(ROT_FOUR): case OP(SETUP_FINALLY): case OP(SETUP_WITH):
    case OP(SETUP_ASYNC_WITH):
        return false;
    default:
        break;
    }
    /* No protected suite holds the return, no handler starts in it. */
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        const py_exception *e = c->exceptions + i;
        if ((e->first < pc + 3 && e->end > pc - 1) || (e->target >= pc && e->target < pc + 3)) return false;
    }
    for (uint32_t at = 0; at < c->norm.count; at++)
    {
        if (!spend(s)) return false;
        if ((ops[at].flags & (PY_JUMP | PY_COND | PY_SETUP)) && ops[at].target > pc && ops[at].target < pc + 3) return false;
    }
    /* The FOR_ITER heads a loop of the normal flow graph, or the protected
     * for loop of py_k96_for_terminal. */
    return c->loops[(size_t)c->block_at[loop->header] * c->block_count + c->block_at[loop->header]]
        || py_k96_for_terminal(s, c, loop->header);
}
/* No exception entry covers or enters [lo, hi) and no protected block opens
 * in it: the normal flow graph describes every path through the range. */
static bool unprotected(py_source *s, const py_code *c, uint32_t lo, uint32_t hi)
{
    if (lo >= hi || hi > c->norm.count) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!spend(s)) return false;
        const py_exception *e = c->exceptions + i;
        if ((e->first < hi && e->end > lo) || (e->target >= lo && e->target < hi)) return false;
    }
    for (uint32_t pc = lo; pc < hi; pc++)
    {
        if (!spend(s)) return false;
        switch (c->norm.ops[pc].raw.id)
        {
        case OP(SETUP_EXCEPT): case OP(SETUP_FINALLY): case OP(SETUP_WITH): case OP(SETUP_ASYNC_WITH):
        case OP(POP_EXCEPT): case OP(END_FINALLY): case OP(RERAISE): case OP(POP_FINALLY): case OP(CALL_FINALLY):
        case OP(BEGIN_FINALLY): case OP(WITH_CLEANUP_START): case OP(WITH_CLEANUP_FINISH):
            return false;
        default:
            break;
        }
    }
    return true;
}
bool py_k96_plain_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const struct py_loop *loop)
{
    if (!legacy(c) || !c->exception_count || !c->exceptions || c->norm.generator || c->cleanups || c->stars
        || first >= end || end > c->norm.count || join >= c->norm.count) return false;
    uint32_t lo = first, hi = end > join + 1 ? end : join + 1;
    if (loop)
    {
        if (loop->header >= c->norm.count || loop->latch >= c->norm.count) return false;
        if (loop->header < lo) lo = loop->header;
        if (loop->latch + 1 > hi) hi = loop->latch + 1;
    }
    if (!unprotected(s, c, lo, hi)) return false;
    /* The plain-graph proofs on a view without exception entries. */
    py_code plain = *c;
    plain.exception_count = 0;
    return py_branches_join(s, &plain, first, end, join) || py_shape_loop_join(s, &plain, first, end, join, loop)
        || py_k82_break_join(s, &plain, first, end, join, loop);
}
bool py_k96_open_arm(const py_code *c, uint32_t body, uint32_t target, bool orelse)
{
    if (!legacy(c) || !orelse || target <= body || target > c->norm.count) return false;
    uint32_t id = c->norm.ops[target - 1].raw.id;
    return id == OP(END_FINALLY) || id == OP(RERAISE);
}
