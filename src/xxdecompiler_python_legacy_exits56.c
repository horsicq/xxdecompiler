/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_exits56.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_tests.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
typedef struct py_legacy_exit56
{
    uint32_t first, dispatch, boundary;
    unsigned kind;
    bool used;
    struct py_legacy_exit56 *next;
} py_legacy_exit56;

static bool tick(py_source *s, const py_code *c)
{
    if (!s->work) { py_reason(c->result, NULL, "legacy protected exit ownership work limit"); return false; }
    --s->work;
    return true;
}
static bool plain(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP;
}
static bool no_entry(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t allowed)
{
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + pc;
        if (pc != allowed && (pc < first || pc >= end) && (p->flags & (PY_JUMP | PY_SETUP))
            && p->target >= first && p->target < end) return false;
    }
    return true;
}
static bool record(py_source *s, py_code *c, uint32_t first, uint32_t dispatch, uint32_t boundary, unsigned kind)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    py_legacy_exit56 *r = (py_legacy_exit56 *)xdc_arena_alloc(&s->arena, sizeof(*r));
    if (!f || !r) { py_reason(c->result, NULL, "legacy protected exit ownership allocation limit"); return false; }
    *r = (py_legacy_exit56){first, dispatch, boundary, kind, false, f->exits56};
    f->exits56 = r;
    py_legacy_test_lines_mark(c);
    return true;
}
static bool triple(const py_norm *n, uint32_t pc)
{
    return pc + 3 <= n->count && n->ops[pc].raw.id == OP(POP_TOP)
        && n->ops[pc + 1].raw.id == OP(POP_TOP) && n->ops[pc + 2].raw.id == OP(POP_TOP);
}
/* Typed, unbound clauses only. The block solver has checked every saved
 * triple; recheck the release-local header and terminal restore spelling. */
static bool terminal_headers(py_source *s, const py_code *c, uint32_t dispatch, uint32_t reraiser, bool require_terminal)
{
    const py_norm *n = &c->norm;
    uint32_t header = dispatch;
    for (unsigned count = 0; count < 64 && header < reraiser; ++count)
    {
        if (!tick(s, c) || n->ops[header].raw.id != OP(DUP_TOP)
            || n->ops[header].id != OP(COPY) || n->ops[header].arg != 1) return false;
        uint32_t pc = header + 1;
        while (pc < reraiser)
        {
            if (!tick(s, c)) return false;
            const py_op *p = n->ops + pc;
            if (c->view.mode <= PY(8) ? p->raw.id == OP(COMPARE_OP) && p->raw_arg == 10
                                     : p->raw.id == OP(JUMP_IF_NOT_EXC_MATCH)) break;
            if (p->flags & (PY_JUMP | PY_SETUP | PY_STOP)) return false;
            ++pc;
        }
        if (pc >= reraiser) return false;
        if (c->view.mode <= PY(8))
        {
            ++pc;
            if (pc >= reraiser || n->ops[pc].raw.id != OP(POP_JUMP_IF_FALSE)
                || n->ops[pc].id != OP(POP_JUMP_IF_FALSE)) return false;
        }
        const py_op *branch = n->ops + pc;
        uint32_t next = branch->target;
        if (!(branch->flags & PY_COND) || next <= pc + 4 || next > reraiser || !triple(n, pc + 1)) return false;
        const py_op *last = n->ops + next - 1;
        if (!require_terminal) { header = next; continue; }
        if (last->raw.id == OP(RETURN_VALUE))
        {
            if (c->view.mode <= PY(7))
            {
                if (last->restore_target != dispatch) return false;
            }
            else if (!((next >= 3 && n->ops[next - 2].raw.id == OP(POP_EXCEPT)
                    && n->ops[next - 2].restore_target == dispatch && n->ops[next - 3].raw.id == OP(ROT_FOUR))
                || (next >= 3 && n->ops[next - 2].raw.id == OP(LOAD_CONST)
                    && n->ops[next - 3].raw.id == OP(POP_EXCEPT) && n->ops[next - 3].restore_target == dispatch))) return false;
        }
        else if (last->raw.id != OP(RAISE_VARARGS) || last->raw_arg > 2 || last->restore_target != dispatch) return false;
        header = next;
    }
    return header == reraiser;
}
static uint32_t terminal_else(py_source *s, const py_code *c, const py_exception *entries, size_t count,
    uint32_t setup, uint32_t *dispatch_out)
{
    const py_norm *n = &c->norm;
    if (n->count < 8 || setup >= n->count || !(c->view.metadata.flags & 1u)
        || c->view.metadata.flags & (0x20u | 0x80u | 0x200u)) return 0;
    uint32_t tail = (uint32_t)n->count - 2, dispatch = n->ops[setup].target;
    if (n->ops[setup].raw.id != (uint32_t)(c->view.mode <= PY(7) ? OP(SETUP_EXCEPT) : OP(SETUP_FINALLY))
        || !(n->ops[setup].flags & PY_SETUP) || dispatch <= setup + 3 || dispatch >= tail
        || n->ops[dispatch - 2].raw.id != OP(POP_BLOCK) || n->ops[dispatch - 1].raw.id != OP(JUMP_FORWARD)
        || !plain(n->ops + dispatch - 1)) return 0;
    uint32_t first = n->ops[dispatch - 1].target;
    if (first <= dispatch + 1 || first >= tail || n->ops[first - 1].id != OP(RERAISE)
        || n->ops[first - 1].raw.id != (uint32_t)(c->view.mode <= PY(8) ? OP(END_FINALLY) : OP(RERAISE))
        || n->ops[first - 1].arg || n->ops[first - 1].restore_target != dispatch
        || n->ops[tail - 1].raw.id != OP(RETURN_VALUE)
        || n->ops[tail].raw.id != OP(LOAD_CONST) || n->ops[tail + 1].raw.id != OP(RETURN_VALUE)) return 0;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], n->ops[tail].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return 0;
    bool owned = false;
    for (size_t i = 0; i < count; ++i)
    {
        if (!tick(s, c)) return 0;
        const py_exception *e = entries + i;
        if (e->first == setup + 1 && e->target == dispatch && e->handler_items == 6 && !e->depth && !e->lasti) owned = true;
        if ((e->first < tail + 2 && e->end > first) || (e->target >= first && e->target < tail + 2)) return 0;
    }
    if (!owned || !terminal_headers(s, c, dispatch, first - 1, true)
        || !no_entry(s, c, first, tail + 2, dispatch - 1)) return 0;
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        if (!tick(s, c)) return 0;
        const py_op *p = n->ops + pc;
        /* R1: a forward absolute jump is not an interchangeable spelling
         * of a conditional-value arm or normal try exit. */
        if (p->raw.id == OP(JUMP_ABSOLUTE) && p->target > pc) return 0;
        if (pc < first || pc >= tail) continue;
        if ((p->flags & (PY_SETUP | PY_LEGACY_DEAD | PY_GEN_SKIP | PY_GEN_EXPR))
            || p->raw.id == OP(POP_BLOCK) || p->raw.id == OP(POP_EXCEPT) || p->id == OP(RERAISE)
            || (p->flags & PY_STOP && pc + 1 != tail)
            || ((p->flags & PY_JUMP) && (p->target <= pc || p->target >= tail))) return 0;
    }
    *dispatch_out = dispatch;
    return first;
}
static uint32_t break_header(py_source *s, const py_code *c, const py_cfg *g, uint32_t pc)
{
    const py_norm *n = &c->norm;
    if (pc < 3 || pc >= n->count || n->ops[pc].raw.id != OP(JUMP_ABSOLUTE)
        || !plain(n->ops + pc) || n->ops[pc].target >= pc) return PY_NO_INDEX;
    uint32_t header = n->ops[pc].target;
    if (n->ops[header].raw.id != OP(FOR_ITER) || n->ops[header].target <= pc
        || n->ops[header].target >= n->count) return PY_NO_INDEX;
    const py_op *jump = n->ops + pc - 1, *pop = jump - 1;
    if (c->view.mode <= PY(7))
    {
        if (jump->raw.id != OP(BREAK_LOOP) || pop->raw.id != OP(BREAK_LOOP)
            || !(jump->flags & PY_LEGACY_LOOP) || !(pop->flags & PY_LEGACY_LOOP)
            || jump->target != n->ops[header].target + 1
            || n->ops[n->ops[header].target].raw.id != OP(POP_BLOCK)) return PY_NO_INDEX;
    }
    else if (jump->raw.id != OP(JUMP_ABSOLUTE) || pop->raw.id != OP(POP_TOP)
        || jump->target != n->ops[header].target) return PY_NO_INDEX;
    if (!plain(jump) || pop->id != OP(POP_TOP) || jump->target <= pc
        || !g->flow_reachable[g->block_at[pc - 1]] || g->flow_reachable[g->block_at[pc]]
        || !g->normal.loops[(size_t)g->block_at[header] * g->normal.count + g->block_at[header]]
        || !no_entry(s, c, pc, pc + 1, PY_NO_INDEX)) return PY_NO_INDEX;
    for (size_t i = 0; i < g->exception_count; ++i)
    {
        if (!tick(s, c)) return PY_NO_INDEX;
        const py_exception *e = g->exceptions + i;
        if ((e->first < pc + 1 && e->end > pc - 2) || (e->target >= pc - 2 && e->target <= pc)) return PY_NO_INDEX;
    }
    for (uint32_t i = 0; i < n->count; ++i)
    {
        if (!tick(s, c)) return PY_NO_INDEX;
        if (i != pc - 1 && n->ops[i].raw.id == OP(JUMP_ABSOLUTE) && n->ops[i].target > i) return PY_NO_INDEX;
    }
    return header;
}
/* A straight raising true arm retains the source if-else jump. Its
 * false edge alone enters the resumed else suite, with identical protection.
 * The inaccessible jump stays in the graph for the region's physical bound. */
static uint32_t raise_join(py_source *s, const py_code *c, const py_cfg *g, uint32_t pc)
{
    const py_norm *n = &c->norm;
    if (!pc || pc + 1 >= n->count || n->ops[pc].raw.id != OP(JUMP_FORWARD)
        || !plain(n->ops + pc) || n->ops[pc].target <= pc + 1 || n->ops[pc].target >= n->count
        || n->ops[pc - 1].raw.id != OP(RAISE_VARARGS) || n->ops[pc - 1].raw_arg > 2
        || !g->flow_reachable[g->block_at[pc - 1]] || g->flow_reachable[g->block_at[pc]]
        || g->exception_count > 64 || !no_entry(s, c, pc, pc + 1, PY_NO_INDEX)) return PY_NO_INDEX;
    uint32_t condition = PY_NO_INDEX, end = n->ops[pc].target;
    for (uint32_t i = 0; i < n->count; ++i)
    {
        if (!tick(s, c)) return PY_NO_INDEX;
        const py_op *p = n->ops + i;
        if (p->raw.id == OP(JUMP_ABSOLUTE) && p->target > i) return PY_NO_INDEX;
        if (!(p->flags & (PY_JUMP | PY_SETUP)) || p->target != pc + 1) continue;
        if (i >= pc || p->raw.id != OP(POP_JUMP_IF_FALSE) || p->id != OP(POP_JUMP_IF_FALSE)
            || (p->flags & (PY_JUMP | PY_COND | PY_POP | PY_SETUP)) != (PY_JUMP | PY_COND | PY_POP)
            || condition != PY_NO_INDEX) return PY_NO_INDEX;
        condition = i;
    }
    if (condition == PY_NO_INDEX || end - condition > 4096
        || !g->flow_reachable[g->block_at[condition]] || !g->flow_reachable[g->block_at[pc + 1]]
        || !no_entry(s, c, pc + 1, end, condition)) return PY_NO_INDEX;
    const py_exception *reference = NULL;
    for (uint32_t at = condition; at < end; ++at)
    {
        if (at == pc) continue; /* The inaccessible, non-raising compiler edge. */
        const py_exception *cover = NULL;
        for (size_t i = 0; i < g->exception_count; ++i)
        {
            if (!tick(s, c)) return PY_NO_INDEX;
            const py_exception *e = g->exceptions + i;
            if (e->target >= condition && e->target < end) return PY_NO_INDEX;
            if (e->first > at || e->end <= at) continue;
            if (cover) return PY_NO_INDEX;
            cover = e;
        }
        if (at == condition) reference = cover;
        else if (!!reference != !!cover || (reference && (reference->target != cover->target
            || reference->depth != cover->depth || reference->lasti != cover->lasti
            || reference->handler_items != cover->handler_items))) return PY_NO_INDEX;
    }
    for (uint32_t i = condition + 1; i < end; ++i)
    {
        if (!tick(s, c)) return PY_NO_INDEX;
        const py_op *p = n->ops + i;
        if (p->flags & (PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR | PY_LEGACY_LOOP | PY_LEGACY_DEAD)
            || p->raw.id == OP(POP_BLOCK) || p->raw.id == OP(POP_EXCEPT) || p->id == OP(RERAISE)
            || p->raw.id == OP(BEGIN_FINALLY) || p->raw.id == OP(CALL_FINALLY)
            || p->raw.id == OP(POP_FINALLY) || p->id == OP(YIELD_VALUE)) return PY_NO_INDEX;
        if (i + 1 < pc && p->flags & (PY_JUMP | PY_STOP)) return PY_NO_INDEX;
        if (i > pc && (p->flags & PY_JUMP) && (p->target < pc + 1 || p->target > end)) return PY_NO_INDEX;
    }
    return condition;
}
/* Both raising arms leave their handler's normal restore inaccessible.
 * The new if-else edge is its only entry; it is compiler machinery too,
 * rather than an arbitrary outside jump into cleanup. */
static bool raise_handler_tails(py_source *s, py_code *c, const py_cfg *g)
{
    py_norm *n = &c->norm;
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(n);
    for (const py_legacy_exit56 *r = f ? f->exits56 : NULL; r; r = r->next)
    {
        if (!tick(s, c)) return false;
        if (r->kind != 2) continue;
        uint32_t pc = n->ops[r->boundary].target;
        if (!pc || pc + 2 >= n->count || n->ops[pc].raw.id != OP(POP_EXCEPT)
            || n->ops[pc].flags & PY_LEGACY_DEAD || g->flow_reachable[g->block_at[pc]]
            || n->ops[pc - 1].raw.id != OP(RAISE_VARARGS) || n->ops[pc - 1].raw_arg > 2
            || !g->flow_reachable[g->block_at[pc - 1]] || n->ops[pc + 1].raw.id != OP(JUMP_FORWARD)
            || !plain(n->ops + pc + 1) || n->ops[pc + 2].id != OP(RERAISE)
            || n->ops[pc + 2].arg) continue;
        uint32_t dispatch = n->ops[pc - 1].restore_target;
        if (!dispatch || dispatch >= r->first || dispatch == PY_NO_INDEX
            || n->ops[pc + 2].restore_target != dispatch
            || n->ops[pc + 2].raw.id != (uint32_t)(c->view.mode <= PY(8) ? OP(END_FINALLY) : OP(RERAISE))
            || n->ops[dispatch - 1].raw.id != OP(JUMP_FORWARD) || !plain(n->ops + dispatch - 1)
            || n->ops[dispatch - 1].target != n->ops[pc + 1].target || n->ops[pc + 1].target <= pc + 2
            || !no_entry(s, c, pc, pc + 2, r->boundary)
            || !terminal_headers(s, c, dispatch, pc + 2, false)) continue;
        bool owned = false;
        for (size_t i = 0; i < g->exception_count; ++i)
        {
            if (!tick(s, c)) return false;
            const py_exception *e = g->exceptions + i;
            if (e->target >= pc && e->target < pc + 2)
            { py_reason(c->result, n->ops + pc, "legacy handler cleanup receives an exceptional foreign entry"); return false; }
            if (e->target == dispatch && e->handler_items == 6 && e->first && e->first <= dispatch
                && n->ops[e->first - 1].raw.id == (uint32_t)(c->view.mode <= PY(7) ? OP(SETUP_EXCEPT) : OP(SETUP_FINALLY))
                && n->ops[e->first - 1].target == dispatch) owned = true;
        }
        if (!owned) continue;
        if (!record(s, c, r->first, dispatch, pc, 3)) return false;
        n->ops[pc].restore_target = dispatch;
        n->ops[pc].flags |= PY_LEGACY_DEAD;
        n->ops[pc + 1].flags |= PY_LEGACY_DEAD;
    }
    return !c->result->reason[0];
}
bool py_legacy_exits56_dead(py_source *s, py_code *c, const py_cfg *g)
{
    py_norm *n = &c->norm;
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !g->exception_count
        || n->generator || py_legacy_cleanup_erased(n)) return true;
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        if (!tick(s, c)) return false;
        if (n->ops[pc].flags & PY_SETUP)
        {
            uint32_t tail = (uint32_t)n->count - 2, dispatch = 0;
            if (n->count >= 8 && !g->flow_reachable[g->block_at[tail]]
                && !(n->ops[tail].flags & PY_LEGACY_DEAD)
                && terminal_else(s, c, g->exceptions, g->exception_count, pc, &dispatch))
            {
                if (!record(s, c, pc, dispatch, tail, false)) return false;
                n->ops[tail].flags |= PY_LEGACY_DEAD;
                n->ops[tail + 1].flags |= PY_LEGACY_DEAD;
            }
        }
        if (!(n->ops[pc].flags & PY_LEGACY_DEAD) && !g->flow_reachable[g->block_at[pc]])
        {
            uint32_t header = break_header(s, c, g, pc);
            if (header != PY_NO_INDEX)
            {
                if (!record(s, c, header, 0, pc, true)) return false;
                n->ops[pc].flags |= PY_LEGACY_DEAD;
            }
            else
            {
                uint32_t condition = raise_join(s, c, g, pc);
                if (condition != PY_NO_INDEX)
                {
                    if (!record(s, c, condition, 0, pc, 2)) return false;
                    n->ops[pc].flags |= PY_LEGACY_DEAD;
                }
            }
        }
    }
    return !c->result->reason[0] && raise_handler_tails(s, c, g);
}
uint32_t py_legacy_exits56_else(py_source *s, const py_code *c, const py_try_region *region, uint32_t first, uint32_t end)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    for (py_legacy_exit56 *r = f ? f->exits56 : NULL; r; r = r->next)
    {
        if (!tick(s, c)) return 0;
        if (r->kind || r->first != region->first || r->dispatch != region->dispatch
            || first != region->after || r->boundary > end) continue;
        uint32_t dispatch = 0;
        /* Flags now identify the two proven implicit operations; the
         * original body and all original exceptional entries remain intact. */
        if (terminal_else(s, c, c->exceptions, c->exception_count, r->first, &dispatch) != first) return 0;
        r->used = true;
        return r->boundary;
    }
    return 0;
}
static const py_stmt *find(py_source *s, const py_code *c, const py_stmt *st, uint32_t identity, unsigned depth)
{
    if (depth > 64 || !identity || identity == PY_NO_INDEX) return NULL;
    for (; st; st = st->next)
    {
        if (!tick(s, c)) return NULL;
        if (st->identity == identity) return st;
        const py_stmt *found = find(s, c, st->body, identity, depth + 1);
        if (!found) found = find(s, c, st->orelse, identity, depth + 1);
        if (!found) found = find(s, c, st->finalbody, identity, depth + 1);
        for (const py_handler *h = st->handlers; h && !found; h = h->next)
            found = find(s, c, h->body, identity, depth + 1);
        if (found) return found;
    }
    return NULL;
}
/* A declined region attempt cannot leave a boolean permission behind:
 * the final tree must still place this exact return inside a try else. */
static bool else_owner(py_source *s, const py_code *c, const py_stmt *st, uint32_t identity, unsigned depth)
{
    if (depth > 64 || !identity || identity == PY_NO_INDEX) return false;
    for (; st; st = st->next)
    {
        if (!tick(s, c)) return false;
        if (st->kind == PS_TRY && st->orelse)
        {
            const py_stmt *last = st->orelse;
            while (last->next) { if (!tick(s, c)) return false; last = last->next; }
            if (last->kind == PS_RETURN && last->identity == identity) return true;
        }
        if (else_owner(s, c, st->body, identity, depth + 1)
            || else_owner(s, c, st->orelse, identity, depth + 1)
            || else_owner(s, c, st->finalbody, identity, depth + 1)) return true;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (else_owner(s, c, h->body, identity, depth + 1)) return true;
    }
    return false;
}
/* A source identifier must keep its raw address space. A function cannot
 * emit namespace NAME operations, and a captured parameter always uses its
 * cell slot, including reads or stores before the nested definition. */
static bool spelling56(py_source *s, const py_code *c)
{
    const py_norm *n = &c->norm;
    if (!(c->view.metadata.flags & 1u))
    {
        for (uint32_t pc = 0; pc < n->count; ++pc)
        {
            if (!tick(s, c)) return false;
            uint32_t id = n->ops[pc].raw.id;
            if (id == OP(LOAD_FAST) || id == OP(STORE_FAST) || id == OP(DELETE_FAST))
            { py_reason(c->result, n->ops + pc, "legacy protected exit uses fast access in a namespace scope"); return false; }
        }
        return true;
    }
    uint32_t locals = c->view.metadata.local_count, total = c->view.metadata.fast_count;
    if (locals > total || (total && !c->locals)) return false;
    uint8_t *captured = NULL;
    if (total > locals && locals)
    {
        captured = (uint8_t *)xdc_arena_alloc(&s->arena, locals);
        if (!captured) { py_reason(c->result, NULL, "legacy protected exit local spelling allocation limit"); return false; }
        memset(captured, 0, locals);
        for (uint32_t i = 0; i < locals; ++i)
            for (uint32_t j = locals; j < total; ++j)
            {
                if (!tick(s, c)) return false;
                xxbyte_python_object_desc a, b;
                if (xxbyte_python_object_info(s->file, c->locals[i], &a) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, c->locals[j], &b) != XXBYTE_STATUS_OK) return false;
                if (!a.count || !b.count) return false;
                if (a.count != b.count) continue;
                if (a.count > s->work) { py_reason(c->result, NULL, "legacy protected exit local spelling work limit"); return false; }
                s->work -= (size_t)a.count;
                const uint8_t *x, *y;
                if (xxbyte_python_string_bytes(s->file, c->locals[i], 0, a.count, &x) != XXBYTE_STATUS_OK
                    || xxbyte_python_string_bytes(s->file, c->locals[j], 0, b.count, &y) != XXBYTE_STATUS_OK) return false;
                if (!memcmp(x, y, (size_t)a.count)) captured[i] = 1;
            }
    }
    for (uint32_t pc = 0; pc < n->count; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = n->ops + pc;
        if (p->raw.id == OP(LOAD_NAME) || p->raw.id == OP(STORE_NAME) || p->raw.id == OP(DELETE_NAME))
        {
            py_reason(c->result, p, "legacy protected exit cannot spell a namespace opcode in an optimized function");
            return false;
        }
        if (p->raw.id != OP(LOAD_FAST) && p->raw.id != OP(STORE_FAST) && p->raw.id != OP(DELETE_FAST)) continue;
        if (p->raw_arg >= locals || (captured && captured[p->raw_arg]))
        {
            py_reason(c->result, p, "legacy protected exit uses fast access to a cell, free or absent local slot");
            return false;
        }
    }
    return true;
}
bool py_legacy_exits56_finish(py_source *s, const py_code *c)
{
    py_legacy_cleanup_facts *f = py_legacy_cleanup_facts_at(&c->norm);
    if (f && (f->exits56 || c->exception_count) && !spelling56(s, c))
    {
        py_reason(c->result, NULL, "legacy protected exit raw local spelling is not proven");
        return false;
    }
    for (const py_legacy_exit56 *r = f ? f->exits56 : NULL; r; r = r->next)
    {
        if (!tick(s, c)) return false;
        bool owned = r->used && else_owner(s, c, c->first, c->owners[r->boundary - 1], 0);
        if (r->kind == 1)
        {
            const py_stmt *loop = find(s, c, c->first, c->owners[r->first], 0);
            const py_stmt *exit = loop && loop->kind == PS_FOR
                ? find(s, c, loop->body, c->owners[r->boundary - 1], 0) : NULL;
            owned = exit && exit->kind == PS_BREAK;
        }
        else if (r->kind == 2)
        {
            const py_stmt *branch = find(s, c, c->first, c->owners[r->first], 0);
            const py_stmt *last = branch && branch->kind == PS_IF && branch->orelse ? branch->body : NULL;
            while (last && last->next) { if (!tick(s, c)) return false; last = last->next; }
            owned = last && last->kind == PS_RAISE && last->identity == c->owners[r->boundary - 1];
        }
        else if (r->kind == 3)
        {
            const py_stmt *branch = find(s, c, c->first, c->owners[r->first], 0);
            const py_stmt *last = branch && branch->kind == PS_IF ? branch->orelse : NULL;
            while (last && last->next) { if (!tick(s, c)) return false; last = last->next; }
            owned = last && last->kind == PS_RAISE && last->identity == c->owners[r->boundary - 1];
        }
        if (!owned)
        {
            py_reason(c->result, c->norm.ops + r->boundary, "legacy protected dead boundary has no matching source-suite owner");
            return false;
        }
    }
    return true;
}
bool py_legacy_exits56_break(const py_norm *n, const uint32_t *scope, const uint32_t *pop,
    uint32_t loop, uint32_t pc, size_t *work)
{
    if (loop >= pc || pc >= n->count || scope[pc] != loop || pop[loop] <= pc || pop[loop] >= n->count) return false;
    unsigned count = 0;
    for (uint32_t i = loop + 1; i < pop[loop]; ++i)
    {
        if (!*work) return false;
        --*work;
        const py_op *p = n->ops + i;
        if (scope[i] != loop || !(p->flags & PY_SETUP)) continue;
        if (++count > 64 || pop[i] == PY_NO_INDEX || pop[i] + 1 >= n->count) return false;
        if (pc < i) continue;
        uint32_t normal = pop[i] + 1;
        if (p->raw.id != OP(SETUP_EXCEPT) || n->ops[normal].raw.id != OP(JUMP_FORWARD)
            || !plain(n->ops + normal) || n->ops[normal].target <= p->target
            || n->ops[normal].target > pop[loop] || pc < n->ops[normal].target
            || n->ops[n->ops[normal].target - 1].raw.id != OP(END_FINALLY)) return false;
    }
    return count != 0;
}

/* The original BREAK_LOOP has one raw effect, but its normalized pair
 * explicitly discards the for iterator after the no-unwind proof. The raw
 * compiler stacksize replay remains independent of this contracted graph. */
bool py_legacy_exits56_effect(const py_norm *n, uint32_t pc, xxbyte_python_stack_info *effect)
{
    const py_op *p = n->ops + pc;
    if (p->raw.id != OP(BREAK_LOOP) || !(p->flags & PY_LEGACY_LOOP)) return false;
    if ((p->id == OP(POP_TOP) || p->id == OP(NOP)) && pc + 1 < n->count
        && n->ops[pc + 1].raw.id == OP(BREAK_LOOP) && n->ops[pc + 1].offset == p->offset
        && n->ops[pc + 1].id == OP(JUMP_FORWARD) && (n->ops[pc + 1].flags & PY_LEGACY_LOOP))
    {
        memset(effect, 0, sizeof(*effect));
        if (p->id == OP(POP_TOP)) effect->minimum_depth = 1, effect->net = -1;
        return true;
    }
    if (p->id == OP(JUMP_FORWARD) && pc && n->ops[pc - 1].raw.id == OP(BREAK_LOOP)
        && n->ops[pc - 1].offset == p->offset && (n->ops[pc - 1].flags & PY_LEGACY_LOOP)
        && (n->ops[pc - 1].id == OP(POP_TOP) || n->ops[pc - 1].id == OP(NOP)))
    {
        memset(effect, 0, sizeof(*effect));
        return true;
    }
    return false;
}
