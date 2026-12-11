/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_protected.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_latch.h"
#include "xxdecompiler_python_k69.h"
#include "xxdecompiler_python_k74.h"
#include "xxdecompiler_python_k82.h" /* K82 */
#include "xxdecompiler_python_k93.h" /* K93 */
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
bool py_legacy_protected_uniform(const py_code *c, uint32_t first, uint32_t end)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || first > end || end >= c->norm.count
        || end - first > 4096 || c->exception_count > 64) return false;
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        const py_exception *e = c->exceptions + i;
        if (e->first > end || e->end <= first) continue;
        if (e->first > first || e->end <= end) return false;
    }
    for (uint32_t pc = first; pc <= end; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        /* Pre-3.8 jump threading can retain an EXTENDED_ARG/line-layout
         * history. This extension has no spelling proof for that boundary. */
        if (c->view.mode <= PY(7) && p->raw.size != 2) return false;
        if ((p->flags & (PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR)) || p->id == OP(POP_BLOCK)
            || p->id == OP(POP_EXCEPT) || p->raw.id == OP(END_FINALLY) || p->id == OP(RERAISE)
            || p->raw.id == OP(CALL_FINALLY) || p->raw.id == OP(POP_FINALLY)
            || p->raw.id == OP(BEGIN_FINALLY)) return false;
    }
    return true;
}
bool py_legacy_protected_latches(const py_norm *n, const uint32_t *scope, uint32_t setup,
    uint32_t end, size_t *work)
{
    uint32_t header = PY_NO_INDEX;
    if (!n->ops || !scope || !work || setup >= end || end > n->count) return false;
    for (uint32_t pc = setup + 1; pc < end; ++pc)
    {
        if (!*work) return false;
        --*work;
        const py_op *p = n->ops + pc;
        if (scope[pc] != setup || !(p->flags & PY_JUMP) || p->target <= setup || p->target > pc
            || scope[p->target] != setup) continue;
        bool plain = p->raw.id == OP(JUMP_ABSOLUTE)
            && (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP;
        bool test = (p->raw.id == OP(POP_JUMP_IF_FALSE) || p->raw.id == OP(POP_JUMP_IF_TRUE))
            && p->id == p->raw.id && (p->flags & (PY_JUMP | PY_COND | PY_POP | PY_SETUP)) == (PY_JUMP | PY_COND | PY_POP);
        if (!plain && !test && p->raw.id != OP(CONTINUE_LOOP)) return false; /* K74 checks the unwind's target */
        if (header != PY_NO_INDEX && header != p->target) return false;
        header = p->target;
    }
    return header != PY_NO_INDEX;
}
static bool tick(py_source *s, const py_code *c)
{
    if (!s->work) { py_reason(c->result, NULL, "legacy protected epilogue proof work limit"); return false; }
    --s->work;
    return true;
}
bool py_legacy_protected_tuple(py_source *s, py_code *c, uint32_t pc, xxbyte_python_object value)
{
    xxbyte_python_object_desc d;
    xxbyte_python_object original;
    if (c->view.mode != PY(7) || pc >= c->norm.count || py_legacy_cleanup_erased(&c->norm)
        || c->norm.ops[pc].raw.id != OP(LOAD_CONST)
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &original) != XXBYTE_STATUS_OK
        || original != value || xxbyte_python_object_info(s->file, value, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !d.count || d.count > 64) return false;
    for (uint32_t i = 0; i < d.count; ++i)
    {
        xxbyte_python_object child;
        xxbyte_python_object_desc item;
        if (!tick(s, c) || xxbyte_python_object_child(s->file, value, i, &child) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, child, &item) != XXBYTE_STATUS_OK) return false;
        switch (item.kind)
        {
        case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
        case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG: case XXBYTE_PYTHON_OBJECT_FLOAT:
        case XXBYTE_PYTHON_OBJECT_COMPLEX: case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
            break;
        default: return false;
        }
    }
    py_legacy_cleanup_note_extended(&c->norm);
    return true;
}
static bool plain(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP;
}
bool py_legacy_protected_loop_tail(const py_code *c, const py_loop *loop, uint32_t dispatch, uint32_t after)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !loop || (loop->form != 1 && loop->form != 2)
        || !dispatch || loop->header >= dispatch || dispatch >= after || after >= c->norm.count || after != loop->latch
        || c->norm.generator) return false;
    const py_op *normal = c->norm.ops + dispatch - 1, *latch = c->norm.ops + after;
    return normal->raw.id == OP(JUMP_ABSOLUTE) && plain(normal) && normal->target == loop->header
        && latch->raw.id == OP(JUMP_ABSOLUTE) && plain(latch) && latch->target == loop->header
        && (latch->flags & PY_LEGACY_DEAD) && latch[-1].id == OP(RERAISE)
        && latch[-1].raw.id == (c->view.mode <= PY(8) ? OP(END_FINALLY) : OP(RERAISE))
        && !latch[-1].arg && (latch[-1].restore_target == dispatch || py_k69_bare_restore(c, dispatch, after));
}
static bool trim(py_source *s, py_code *suite, py_stmt **head, uint32_t header, unsigned depth)
{
    if (depth > 64) return false;
    py_stmt *last = *head, *previous = NULL;
    while (last && last->next)
    {
        if (!tick(s, suite)) return false;
        previous = last;
        last = last->next;
    }
    if (!last) return true;
    if (last->kind == PS_CONTINUE)
    {
        for (uint32_t pc = 0; pc < suite->norm.count; ++pc)
        {
            if (!tick(s, suite)) return false;
            if (suite->owners[pc] != last->identity) continue;
            if (!plain(suite->norm.ops + pc) || suite->norm.ops[pc].target != header) return false;
            suite->owners[pc] = PY_NO_INDEX;
        }
        if (previous) previous->next = NULL;
        else last->kind = PS_PASS;
    }
    else if (last->kind == PS_IF)
    {
        if (!trim(s, suite, &last->body, header, depth + 1)
            || !trim(s, suite, &last->orelse, header, depth + 1)) return false;
    }
    return true;
}
bool py_legacy_protected_else(py_source *s, const py_code *c, const py_try_region *r,
    const py_loop *loop, uint32_t end)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !loop || loop->form != 1 || !r->dispatch
        || loop->latch >= c->norm.count || end != loop->latch + 1 || r->after >= loop->latch || r->dispatch >= r->after
        || !r->handlers || c->norm.generator) return false;
    const py_op *ops = c->norm.ops;
    if (ops[r->dispatch - 1].raw.id != OP(JUMP_FORWARD) || !plain(ops + r->dispatch - 1)
        || ops[r->dispatch - 1].target != r->after) return false;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!tick(s, c)) return false;
        if (h->name || h->tail == PY_NO_INDEX || h->tail >= h->end || h->end > r->after || h->tail + 1 != h->end
            || h->pop >= h->tail || h->pop + 1 != h->tail || ops[h->pop].raw.id != OP(POP_EXCEPT)
            || ops[h->pop].restore_target != r->dispatch || ops[h->tail].raw.id != OP(JUMP_ABSOLUTE)
            || !plain(ops + h->tail) || ops[h->tail].target != loop->header) return false;
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        if (pc >= r->after && pc < loop->latch) continue;
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP)) && ops[pc].target >= r->after && ops[pc].target < loop->latch
            && pc != r->dispatch - 1) return false;
    }
    return py_legacy_threaded_join(s, c, r->after, loop->latch);
}
bool py_legacy_protected_trim(py_source *s, const py_code *c, py_code *suite, const py_loop *loop,
    const py_try_region *r, uint32_t end)
{
    if (!py_legacy_protected_loop_tail(c, loop, r->dispatch, r->after)
        && !py_legacy_protected_else(s, c, r, loop, end) && !py_k82_threaded_try(s, c, r, loop, end) /* K82 */
        && !py_k93_loop_tail(s, c, loop, r->dispatch, r->after)) return true; /* K93 */
    if (!trim(s, suite, &suite->first, loop->header, 0))
    {
        py_reason(c->result, NULL, "legacy threaded handler tail requires exact terminal jump ownership");
        return false;
    }
    suite->last = NULL;
    for (py_stmt *st = suite->first; st; st = st->next)
    {
        if (!tick(s, suite)) return false;
        suite->last = st;
    }
    return true;
}
static bool protected_statements(py_source *s, const py_code *c, const py_stmt *first, bool protected, unsigned depth)
{
    if (!first) return true;
    if (depth > 64) return false;
    for (const py_stmt *st = first; st; st = st->next)
    {
        if (!tick(s, c)) return false;
        if (protected && st->kind == PS_CONTINUE)
        {
            py_reason(c->result, NULL, "legacy protected continue needs source-suite placement before POP_BLOCK/POP_EXCEPT");
            return false;
        }
        bool body = protected || st->kind == PS_TRY || st->kind == PS_WITH || st->kind == PS_FINALLY;
        /* Continuing a loop opened inside a protected suite does not leave
         * that outer suite. Its else suite resumes the outer block context. */
        if (st->kind == PS_FOR || st->kind == PS_WHILE) body = false;
        if (!protected_statements(s, c, st->body, body, depth + 1)
            || !protected_statements(s, c, st->orelse, protected, depth + 1)
            || !protected_statements(s, c, st->finalbody, true, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!protected_statements(s, c, h->body, true, depth + 1)) return false;
    }
    return true;
}
bool py_legacy_protected_statements(py_source *s, const py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return true;
    if (!py_k74_threaded(s, c)) return false; /* K74: review finding 1.3; I11: every 3.6-3.9 code object */
    if (c->view.mode > PY(7) || !c->exception_count) return true;
    if (py_k74_recorded(&c->norm)) return py_k74_statements(s, c); /* K74: exact unwind ownership instead */
    if (protected_statements(s, c, c->first, false, 0)) return true;
    py_reason(c->result, NULL, "legacy protected continue placement exceeds its work/depth limit");
    return false;
}
bool py_legacy_protected_return(py_source *s, const py_code *c, const py_loop *loop, uint32_t pc, uint32_t end)
{
    const py_norm *n = &c->norm;
    if (c->view.mode < PY(8) || c->view.mode > PY(9) || !loop || loop->parent || loop->form != 1
        || c->expression_base != 1 || !(c->view.metadata.flags & 1u) || pc < 2 || pc >= end || end > n->count
        || end - pc != 3 || end > loop->normal_exit || loop->header >= n->count
        || n->ops[loop->header].id != OP(FOR_ITER) || n->ops[loop->header].target != loop->normal_exit) return false;
    if (n->ops[pc - 2].raw.id != OP(ROT_FOUR) || n->ops[pc - 1].raw.id != OP(POP_EXCEPT)
        || n->ops[pc].raw.id != OP(ROT_TWO) || n->ops[pc].id != OP(SWAP) || n->ops[pc].arg != 2
        || n->ops[pc + 1].raw.id != OP(POP_TOP) || n->ops[pc + 2].raw.id != OP(RETURN_VALUE)) return false;
    bool handler = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!tick(s, c)) return false;
        if (r->active && r->dispatch == n->ops[pc - 1].restore_target)
            for (const exception_handler *h = r->handlers; h; h = h->following)
            {
                if (!tick(s, c)) return false;
                if (!h->name && h->tail == pc && h->pop == pc - 1 && h->end == end && h->first < pc - 2) handler = true;
            }
    }
    if (!handler) return false;
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        if (!tick(s, c)) return false;
        const py_exception *e = c->exceptions + i;
        if ((e->first < end && e->end > pc) || (e->target >= pc && e->target < end)) return false;
    }
    for (uint32_t i = 0; i < n->count; ++i)
    {
        if (!tick(s, c)) return false;
        const py_op *p = n->ops + i;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target >= pc && p->target < end) return false;
    }
    return true;
}
static bool triple(const py_norm *n, uint32_t pc)
{
    return pc + 3 <= n->count && n->ops[pc].raw.id == OP(POP_TOP)
        && n->ops[pc + 1].raw.id == OP(POP_TOP) && n->ops[pc + 2].raw.id == OP(POP_TOP);
}
/* Locate the exact unbound typed clause, including its next-header edge.
 * The block-state solver has already attached this dispatch to the raise. */
static bool clause(py_source *s, py_code *c, uint32_t dispatch, uint32_t tail)
{
    const py_norm *n = &c->norm;
    for (unsigned clauses = 0; clauses < 64 && dispatch < tail; ++clauses)
    {
        if (!tick(s, c)) return false;
        if (n->ops[dispatch].raw.id != OP(DUP_TOP) || n->ops[dispatch].id != OP(COPY)
            || n->ops[dispatch].arg != 1) return false;
        uint32_t match = dispatch + 1;
        while (match < tail)
        {
            if (!tick(s, c)) return false;
            const py_op *p = n->ops + match;
            if (p->id == OP(JUMP_IF_NOT_EXC_MATCH) || (p->raw.id == OP(COMPARE_OP) && p->raw_arg == 10)) break;
            if (p->flags & (PY_JUMP | PY_SETUP | PY_STOP)) return false;
            ++match;
        }
        if (match >= tail) return false;
        uint32_t branch = match;
        if (c->view.mode <= PY(8))
        {
            if (n->ops[match].raw.id != OP(COMPARE_OP) || n->ops[match].raw_arg != 10) return false;
            branch = match + 1;
            if (branch >= tail || n->ops[branch].id != OP(POP_JUMP_IF_FALSE)) return false;
        }
        else if (n->ops[match].raw.id != OP(JUMP_IF_NOT_EXC_MATCH)) return false;
        uint32_t next = n->ops[branch].target;
        if (next <= branch + 3 || next > tail || !triple(n, branch + 1)) return false;
        if (next == tail) return true;
        dispatch = next;
    }
    return false;
}
static bool no_entry(py_source *s, py_code *c, uint32_t first, uint32_t end)
{
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target >= first && p->target < end) return false;
    }
    return true;
}
static bool protected_raise(py_source *s, py_code *c, const py_cfg *g, uint32_t pc)
{
    const py_norm *n = &c->norm;
    if (pc + 2 >= n->count || n->ops[pc].raw.id != OP(POP_BLOCK)
        || n->ops[pc - 1].id != OP(RAISE_VARARGS) || n->ops[pc - 1].arg > 2
        || !plain(n->ops + pc + 1) || n->ops[pc + 1].raw.id != OP(JUMP_FORWARD)
        || n->ops[pc + 1].target <= pc + 2 || (!triple(n, pc + 2)
            && !(n->ops[pc + 2].raw.id == OP(DUP_TOP) && n->ops[pc + 2].arg == 1))) return false;
    bool covered = false, setup = false;
    for (size_t i = 0; i < g->exception_count; ++i)
    {
        if (!tick(s, c)) return false;
        const py_exception *e = g->exceptions + i;
        if (e->first <= pc - 1 && e->end > pc - 1 && e->target == pc + 2 && e->handler_items == 6) covered = true;
    }
    for (uint32_t i = 0; covered && i < pc; ++i)
    {
        if (!tick(s, c)) return false;
        const py_op *p = n->ops + i;
        if ((p->flags & PY_SETUP) && p->target == pc + 2
            && p->raw.id == (c->view.mode <= PY(7) ? OP(SETUP_EXCEPT) : OP(SETUP_FINALLY))) setup = true;
    }
    return setup && no_entry(s, c, pc, pc + 2);
}
static uint32_t shared_raise(py_source *s, py_code *c, const py_cfg *g, uint32_t pc)
{
    const py_norm *n = &c->norm;
    if (c->view.mode > PY(8) || n->ops[pc].raw.id != OP(POP_BLOCK)
        || n->ops[pc - 1].id != OP(RAISE_VARARGS) || n->ops[pc - 1].arg > 2) return pc;
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(n); r; r = r->next)
    {
        if (!tick(s, c)) return pc;
        if (r->body_end != pc || r->dispatch <= pc || r->dispatch - pc > 3) continue;
        bool covered = false;
        for (size_t i = 0; i < g->exception_count; ++i)
        {
            if (!tick(s, c)) return pc;
            const py_exception *e = g->exceptions + i;
            if (e->first <= pc - 1 && e->end > pc - 1 && e->target == r->dispatch && !e->handler_items) covered = true;
        }
        /* The complete shared planner has already proved the None/BEGIN
         * marker and the 3.6 binding POP_EXCEPT timing. Recheck their exact
         * roles rather than discard any payload from an inaccessible block. */
        if (!covered || !no_entry(s, c, pc, r->dispatch)) continue;
        for (uint32_t j = pc + 1; j < r->dispatch; ++j)
        {
            xxbyte_python_stack_info effect;
            if (j + 1 < r->dispatch)
            {
                if (!r->binding || c->view.mode != PY(6) || n->ops[j].raw.id != OP(POP_EXCEPT)) return pc;
            }
            else if (!py_legacy_cleanup_effect(n, j, &effect) || effect.net || effect.minimum_depth) return pc;
        }
        return r->dispatch;
    }
    return pc;
}
/* A for/while compiler leaves its latch after the unmatched reraiser,
 * although that edge is unreachable. The ordinary try exit proves the
 * continuation; the graph must independently prove that header is live. */
static bool reraiser_latch(py_source *s, py_code *c, const py_cfg *g, uint32_t pc)
{
    const py_norm *n = &c->norm;
    const py_op *jump = n->ops + pc, *before = jump - 1;
    if (jump->raw.id != OP(JUMP_ABSOLUTE) || !plain(jump) || jump->target >= pc
        || before->id != OP(RERAISE) || before->arg || before->restore_target == PY_NO_INDEX) return false;
    uint32_t dispatch = before->restore_target, header = g->block_at[jump->target];
    if (!dispatch || dispatch >= pc || !plain(n->ops + dispatch - 1)
        || n->ops[dispatch - 1].target != jump->target || !g->normal.loops[(size_t)header * g->normal.count + header]) return false;
    return clause(s, c, dispatch, pc - 1) && no_entry(s, c, pc, pc + 1);
}
bool py_legacy_protected_dead(py_source *s, py_code *c, const py_cfg *g)
{
    py_norm *n = &c->norm;
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !g->exception_count
        || py_legacy_cleanup_erased(n)) return true;
    for (uint32_t pc = 1; pc + 2 < n->count; ++pc)
    {
        if (!tick(s, c)) return false;
        py_op *p = n->ops + pc;
        if (!(p->flags & PY_LEGACY_DEAD) && !g->flow_reachable[g->block_at[pc]]
            && g->flow_reachable[g->block_at[pc - 1]])
        {
            uint32_t shared_end = shared_raise(s, c, g, pc);
            if (shared_end > pc)
            {
                for (uint32_t j = pc; j < shared_end; ++j) n->ops[j].flags |= PY_LEGACY_DEAD;
            }
            else if (protected_raise(s, c, g, pc))
            {
                p->flags |= PY_LEGACY_DEAD;
                n->ops[pc + 1].flags |= PY_LEGACY_DEAD;
            }
            else if (reraiser_latch(s, c, g, pc)) p->flags |= PY_LEGACY_DEAD;
        }
        if (p->id != OP(POP_EXCEPT) || (p->flags & PY_LEGACY_DEAD)
            || g->flow_reachable[g->block_at[pc]] || !g->flow_reachable[g->block_at[pc - 1]]) continue;
        const py_op *before = p - 1, *jump = p + 1;
        uint32_t dispatch = before->restore_target;
        if (before->id != OP(RAISE_VARARGS) || before->arg > 2 || dispatch == PY_NO_INDEX
            || dispatch >= pc || !dispatch || jump->raw.id != OP(JUMP_FORWARD) || !plain(jump)
            || jump->target <= pc + 2 || jump->target >= n->count) continue;
        const py_op *normal = n->ops + dispatch - 1;
        if (!plain(normal) || normal->target != jump->target || !clause(s, c, dispatch, pc + 2)
            || !no_entry(s, c, pc, pc + 2)) continue;
        p->restore_target = dispatch;
        p->flags |= PY_LEGACY_DEAD;
        n->ops[pc + 1].flags |= PY_LEGACY_DEAD;
    }
    return !c->result->reason[0];
}
