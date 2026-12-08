/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k77.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_tests.h"
#include <string.h>
#include "xxdecompiler_python_k82.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
#define K77_SPAN 16384u
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
/* 0: no boundary in [first, end]; 1: all of them in (first, end]; 2: mixed. */
static unsigned side(const uint32_t *bounds, size_t count, uint32_t first, uint32_t end)
{
    size_t inside = 0, strict = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (bounds[i] >= first && bounds[i] <= end) ++inside;
        if (bounds[i] > first && bounds[i] <= end) ++strict;
    }
    return !inside ? 0u : strict == count ? 1u : 2u;
}
bool py_k77_balanced(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || first >= end || end >= c->norm.count
        || end - first > K77_SPAN || !c->exception_count || c->exception_count > 256) return false;
    size_t entries = 0;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!tick(s) || ++entries > 256) return false;
        /* The statement ends at `after`; an end equal to the region end is
         * the statement directly in front of the jump at `end`. */
        uint32_t bounds[4] = {r->first, r->protected_end, r->dispatch, r->after ? r->after - 1 : 0};
        if (r->first >= r->protected_end || r->protected_end > r->dispatch || r->dispatch >= r->after) return false;
        if (side(bounds, 4, first, end) == 2) return false;
    }
    for (const py_legacy_cleanup *r = py_legacy_cleanup_regions(&c->norm); r; r = r->next)
    {
        if (!tick(s) || ++entries > 256) return false;
        uint32_t bounds[4] = {r->first, r->body_end, r->dispatch, r->end};
        if (side(bounds, 4, first, end) == 2) return false;
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        if (!tick(s)) return false;
        if (pc >= first && pc <= end) continue;
        if ((p->flags & PY_JUMP) && p->target > first && p->target <= end) return false;
    }
    return true;
}
uint32_t py_k77_threaded_target(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end)
{
    if (!loop || c->view.mode < PY(6) || c->view.mode > PY(7) || !c->exception_count || c->genexpr
        || pc >= c->norm.count) return PY_NO_INDEX;
    const py_op *p = c->norm.ops + pc;
    if ((p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) || p->raw.id != p->id) return PY_NO_INDEX;
    if ((loop->form != 1 && loop->form != 2) || p->target != loop->header || p->target > pc
        || loop->latch == PY_NO_INDEX || loop->latch >= c->norm.count || loop->latch <= pc + 1 || loop->latch > end) return PY_NO_INDEX;
    const py_op *latch = c->norm.ops + loop->latch;
    if ((latch->flags & (PY_JUMP | PY_COND)) != PY_JUMP || latch->target != loop->header
        || (latch->flags & (PY_GEN_SKIP | PY_SETUP)) || latch->raw.id != OP(JUMP_ABSOLUTE)) return PY_NO_INDEX;
    if (!py_k77_balanced(s, c, pc, loop->latch)) return PY_NO_INDEX;
    /* The threading is peephole history: the printed lines must keep the pass. */
    py_legacy_test_lines_mark(c);
    return loop->latch;
}
bool py_k77_suspended_plan(const py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(8) || c->genexpr || c->norm.count > PY_MAX_OPS) return false;
    /* The code object must suspend. A generator or coroutine flag on a body
     * without YIELD_VALUE/YIELD_FROM (an `async def` that never awaits, or a
     * flag edited onto a plain function) keeps the older refusal. */
    for (size_t pc = 0; pc < c->norm.count; ++pc)
        if (c->norm.ops[pc].raw.id == OP(YIELD_VALUE) || c->norm.ops[pc].raw.id == OP(YIELD_FROM)) return true;
    return false;
}
bool py_k77_suspension(py_source *s, const py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(8) || c->genexpr || !c->norm.generator
        || !c->exception_count || !c->exception_claimed || !py_legacy_cleanup_regions(&c->norm)) return false;
    for (size_t i = 0; i < c->exception_count; ++i)
        if (!tick(s) || !c->exception_claimed[i]) return false;
    return true;
}
static uint32_t final_target(const py_code *c, uint32_t pc)
{
    for (unsigned hops = 0; hops < 16 && pc < c->norm.count; hops++)
    {
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_COND)) != PY_JUMP || (p->flags & (PY_GEN_SKIP | PY_SETUP)) || p->target == pc) break;
        pc = p->target;
    }
    return pc;
}
bool py_k77_threaded_join(py_source *s, const py_code *c, uint32_t first, uint32_t join)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool reached = false;
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || !c->exception_count || c->genexpr
        || first >= join || join >= c->norm.count || !c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS
        || !c->block_at || !c->block_first) return false;
    const py_op *skip = c->norm.ops + join;
    if ((skip->flags & (PY_JUMP | PY_COND)) != PY_JUMP || (skip->flags & (PY_GEN_SKIP | PY_SETUP))
        || skip->raw.id != OP(JUMP_ABSOLUTE) || !py_k77_balanced(s, c, first, join)) return false;
    uint32_t through = final_target(c, skip->target);
    /* The test itself must carry the threaded target: a test that still names
     * `join` is the spelling the pass would have rewritten. */
    const py_op *test = c->norm.ops + first;
    if ((test->raw.id != OP(POP_JUMP_IF_FALSE) && test->raw.id != OP(POP_JUMP_IF_TRUE)) || test->id != test->raw.id
        || test->target != through || through >= first) return false;
    queue[tail++] = c->block_at[first];
    seen[queue[0]] = 1;
    /* Handlers of the statements inside are entered by the unwinder only. */
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!tick(s)) return false;
        if (r->first <= first || r->first > join || r->dispatch >= c->norm.count) continue;
        uint32_t block = c->block_at[r->dispatch];
        if (seen[block]) continue;
        if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
        seen[block] = 1; queue[tail++] = block;
    }
    while (head < tail)
    {
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!tick(s) || !next) return false;
        const py_op *op = c->norm.ops + next - 1;
        if (op->flags & PY_STOP)
        {
            if (op->id != OP(RETURN_VALUE) && op->id != OP(RAISE_VARARGS) && op->raw.id != OP(END_FINALLY)) return false;
            continue;
        }
        uint32_t successors[2] = {next, PY_NO_INDEX};
        if ((op->flags & PY_JUMP) && !(op->flags & PY_SETUP))
        {
            successors[0] = op->target;
            if (op->flags & PY_COND) successors[1] = next;
        }
        for (unsigned i = 0; i < 2; ++i)
        {
            uint32_t pc = successors[i];
            if (pc == PY_NO_INDEX) continue;
            if (pc == join || (pc < c->norm.count && final_target(c, pc) == through)) { reached = true; continue; }
            if (pc < first || pc > join) return false;
            uint32_t target = c->block_at[pc];
            if (!seen[target])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[target] = 1; queue[tail++] = target;
            }
        }
    }
    if (reached) py_legacy_test_lines_mark(c);
    return reached;
}
static bool for_shape(const py_code *c, uint32_t header, uint32_t *exit)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || !c->exception_count || c->genexpr
        || header >= c->norm.count || !c->loops || !c->block_at || !c->block_count) return false;
    const py_op *ops = c->norm.ops;
    uint32_t end = ops[header].target;
    if (ops[header].id != OP(FOR_ITER) || ops[header].raw.id != OP(FOR_ITER) || (ops[header].flags & PY_ASYNC_FOR)
        || end <= header + 2 || end >= c->norm.count || end - header > K77_SPAN
        || ops[end].raw.id != OP(POP_BLOCK)) return false;
    /* A natural loop keeps its established recovery. */
    if (c->loops[(size_t)c->block_at[header] * c->block_count + c->block_at[header]]) return false;
    const py_op *latch = ops + end - 1;
    if ((latch->flags & (PY_JUMP | PY_COND)) != PY_JUMP || latch->target != header
        || latch->raw.id != OP(JUMP_ABSOLUTE)) return false;
    *exit = end;
    return true;
}
bool py_k77_for(py_source *s, const py_code *c, uint32_t header)
{
    uint32_t end = 0;
    if (!for_shape(c, header, &end)) return false;
    const py_op *ops = c->norm.ops;
    size_t entries = 0;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!tick(s) || ++entries > 256) return false;
        if (r->first <= header || r->first >= end) continue;
        if (r->first >= r->protected_end || r->protected_end > r->dispatch || r->dispatch >= r->after
            || r->after > end) return false;
    }
    /* The loop block is entered at its FOR_ITER only. */
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return false;
        if (pc > header && pc < end) continue;
        if ((ops[pc].flags & PY_JUMP) && pc != header && ops[pc].target > header && ops[pc].target < end) return false;
    }
    return true;
}
bool py_k77_for_member(py_source *s, const py_code *c, uint32_t header, uint32_t pc)
{
    uint32_t end = 0;
    if (pc <= header || !for_shape(c, header, &end) || pc >= end) return false;
    if (pc + 1 == end) return true;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!tick(s)) return false;
        if (r->first > header && r->first < end && pc >= r->dispatch && pc < r->after) return true;
    }
    return false;
}
bool py_k77_same_exit(const py_code *c, uint32_t tail, uint32_t join)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || tail >= join || join >= c->norm.count) return false;
    const py_op *t = c->norm.ops + tail, *j = c->norm.ops + join;
    if ((t->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) != PY_JUMP || t->raw.id != OP(JUMP_ABSOLUTE)
        || (j->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) != PY_JUMP || j->raw.id != OP(JUMP_ABSOLUTE)
        || t->target != j->target || j->target >= tail) return false;
    py_legacy_test_lines_mark(c);
    return true;
}
bool py_k77_infinite_scope(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(7) && c->exception_count && !c->genexpr;
}
uint32_t py_k77_loop_pop(py_source *s, const py_code *c, uint32_t setup, uint32_t end)
{
    if (!py_k77_infinite_scope(c) || setup >= c->norm.count) return PY_NO_INDEX;
    const py_op *ops = c->norm.ops;
    uint32_t exit = ops[setup].target;
    if (exit > end) return py_k82_threaded_pop(s, c, setup, end); /* K82 */
    if (ops[setup].raw.id != OP(SETUP_LOOP) || exit <= setup + 2 || exit > end || exit > c->norm.count
        || ops[exit - 1].raw.id != OP(POP_BLOCK)) return PY_NO_INDEX;
    const py_op *latch = ops + exit - 2;
    if ((latch->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || latch->raw.id != OP(JUMP_ABSOLUTE)
        || latch->target != setup + 1) return PY_NO_INDEX;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return PY_NO_INDEX;
        if ((ops[pc].flags & (PY_JUMP | PY_SETUP)) && ops[pc].target == exit - 1) return PY_NO_INDEX;
    }
    return exit - 1;
}
bool py_k77_suite_try(const py_code *c, uint32_t pc, unsigned *open)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || pc >= c->norm.count) return false;
    const py_op *p = c->norm.ops + pc;
    if (p->raw.id == OP(SETUP_EXCEPT) && (p->flags & PY_SETUP) && *open < 16u && p->target > pc + 1 && p->target < c->norm.count)
    {
        ++*open;
        return true;
    }
    if (p->raw.id == OP(END_FINALLY) && *open)
    {
        --*open;
        return true;
    }
    return false;
}
#define K77_NOTS 256u
typedef struct k77_nots
{
    py_source *s;
    uint32_t identity[K77_NOTS];
    uint8_t seen[K77_NOTS];
    size_t count;
    bool limit;
} k77_nots;
static void nots_expr(k77_nots *m, const py_expr *e, unsigned depth)
{
    if (!e || m->limit) return;
    if (depth > 96 || !tick(m->s)) { m->limit = true; return; }
    if (e->kind == PE_UNARY)
        for (size_t i = 0; i < m->count; ++i)
            if (m->identity[i] == e->identity) m->seen[i] = 1;
    nots_expr(m, e->a, depth + 1);
    nots_expr(m, e->b, depth + 1);
    nots_expr(m, e->c, depth + 1);
    nots_expr(m, e->type_params, depth + 1);
    for (size_t i = 0; i < e->count && e->items; ++i) nots_expr(m, e->items[i], depth + 1);
    for (const py_comp_clause *cl = e->clauses; cl && !m->limit; cl = cl->next)
    {
        nots_expr(m, cl->target, depth + 1);
        nots_expr(m, cl->value, depth + 1);
    }
}
static void nots_suite(k77_nots *m, const py_stmt *st, unsigned depth)
{
    if (depth > 96) { m->limit = true; return; }
    for (; st && !m->limit; st = st->next)
    {
        if (!tick(m->s)) { m->limit = true; return; }
        nots_expr(m, st->a, 0);
        nots_expr(m, st->b, 0);
        nots_expr(m, st->c, 0);
        nots_suite(m, st->body, depth + 1);
        nots_suite(m, st->orelse, depth + 1);
        nots_suite(m, st->finalbody, depth + 1);
        for (const py_handler *h = st->handlers; h && !m->limit; h = h->next)
        {
            nots_expr(m, h->type, 0);
            nots_expr(m, h->name, 0);
            nots_suite(m, h->body, depth + 1);
        }
    }
}
bool py_k77_not_owned(py_source *s, const py_code *c)
{
    if (c->view.mode != PY(6) || !c->owners || !c->exception_count || c->genexpr) return true;
    k77_nots *m = (k77_nots *)xdc_arena_alloc(&s->arena, sizeof(*m));
    if (!m) return false;
    memset(m, 0, sizeof(*m));
    m->s = s;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return false;
        if (c->norm.ops[pc].id != OP(UNARY_NOT) || c->norm.ops[pc].raw.id != OP(UNARY_NOT)) continue;
        if (m->count == K77_NOTS || c->owners[pc] == PY_NO_INDEX || !c->owners[pc])
        {
            py_reason(c->result, c->norm.ops + pc, "3.6 UNARY_NOT has no recovered not expression that owns it");
            return false;
        }
        m->identity[m->count++] = c->owners[pc];
    }
    if (!m->count) return true;
    nots_suite(m, c->first, 0);
    nots_expr(m, c->return_value, 0);
    nots_expr(m, c->gen_value, 0);
    nots_expr(m, c->gen_clauses, 0);
    if (m->limit) return false;
    for (size_t i = 0; i < m->count; ++i)
        if (!m->seen[i])
        {
            py_reason(c->result, NULL, "3.6 UNARY_NOT has no recovered not expression that owns it");
            return false;
        }
    return true;
}
bool py_k77_unthreaded_exit(py_source *s, const py_code *c, uint32_t tail, uint32_t join)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || tail >= join || join >= c->norm.count) return false;
    const py_op *t = c->norm.ops + tail, *j = c->norm.ops + join;
    if ((t->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) != PY_JUMP || t->target != join
        || (t->raw.id != OP(JUMP_FORWARD) && t->raw.id != OP(JUMP_ABSOLUTE))
        || (j->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) != PY_JUMP || j->raw.id != OP(JUMP_ABSOLUTE)
        || j->target >= tail) return false;
    /* The pass keeps the width of the instruction: the absolute address of
     * the final target must fit the operand bytes the exit already has. */
    uint64_t room = t->raw.size >= 8 ? UINT64_C(0xffffffff) : t->raw.size == 6 ? UINT64_C(0xffffff)
        : t->raw.size == 4 ? UINT64_C(0xffff) : UINT64_C(0xff);
    if (c->norm.ops[j->target].offset > room) return false;
    for (size_t i = 0; i < c->view.line_table_size; ++i)
    {
        if (!tick(s)) return true;
        if (c->view.line_table[i] == 255) return false; /* compiled without the pass */
    }
    return true;
}
static int ascending(py_source *s, const py_code *c, xxbyte_python_code_field field, uint32_t count)
{
    const char *previous = NULL;
    for (uint32_t i = 0; i < count; ++i)
    {
        xxbyte_python_object name;
        if (!tick(s)) return -1;
        if (xxbyte_python_object_child(s->file, c->view.members[field], i, &name) != XXBYTE_STATUS_OK) return 0;
        const char *text = py_text(s, name, false);
        if (!text || (previous && strcmp(previous, text) >= 0)) return 0;
        previous = text;
    }
    return 1;
}
bool py_k77_cell_order(py_source *s, const py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return true;
    uint32_t frees = c->view.metadata.free_count, cells = c->view.metadata.cell_count;
    if (frees < 2 && cells < 2) return true;
    int order = frees > 1 ? ascending(s, c, XXBYTE_PYTHON_CODE_FREEVARS, frees) : 1;
    if (order > 0 && cells > 1) order = ascending(s, c, XXBYTE_PYTHON_CODE_CELLVARS, cells);
    if (order > 0) return true;
    py_reason(c->result, NULL, order < 0 ? "legacy cell table proof exceeds its work limit"
        : "legacy cell or free variables are not in compiler (sorted) order");
    return false;
}
