/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_values.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_k99.h" /* K99 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define VALUE_CAP 4096u
#define LEAF_CAP 64u

static bool supported(const py_code *c)
{
    return !c->exception_count && !c->norm.generator
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14);
}
static bool test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)
        || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
static bool valid_test(const py_code *c, uint32_t pc)
{
    const py_op *p = c->norm.ops + pc;
    if (!test(p) || !py_proof_test(c, pc)) return false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 13)) return true;
    if (!pc) return false;
    const py_op *value = p - 1;
    if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
        return value->id != OP(TO_BOOL);
    return value->id == OP(TO_BOOL) || value->id == OP(IS_OP) || value->id == OP(CONTAINS_OP)
        || (value->id == OP(COMPARE_OP) && (value->flags & PY_BOOL));
}
static bool expression(const py_op *p)
{
    if (p->flags & (PY_JUMP | PY_STOP | PY_GEN_SKIP | PY_GEN_EXPR)) return false;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK): case OP(LOAD_DEREF):
    case OP(LOAD_GLOBAL): case OP(LOAD_NAME): case OP(LOAD_ATTR): case OP(LOAD_METHOD):
    case OP(PUSH_NULL): case OP(CALL): case OP(CALL_KW): case OP(CALL_FUNCTION):
    case OP(CALL_METHOD): case OP(CALL_FUNCTION_KW): case OP(PRECALL): case OP(KW_NAMES):
    case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(BINARY_SLICE): case OP(BUILD_SLICE):
    case OP(UNARY_NOT): case OP(UNARY_NEGATIVE): case OP(UNARY_POSITIVE): case OP(UNARY_INVERT):
    case OP(TO_BOOL): case OP(COMPARE_OP): case OP(IS_OP): case OP(CONTAINS_OP):
    case OP(BUILD_TUPLE): case OP(BUILD_LIST): case OP(BUILD_SET): case OP(BUILD_MAP):
    case OP(BUILD_CONST_KEY_MAP): case OP(FORMAT_VALUE): case OP(FORMAT_SIMPLE):
    case OP(FORMAT_WITH_SPEC): case OP(BUILD_STRING): case OP(CONVERT_VALUE):
        return true;
    default: return false;
    }
}
static bool continuation(const py_op *p)
{
    return expression(p) || p->id == OP(STORE_FAST) || p->id == OP(STORE_NAME)
        || p->id == OP(STORE_GLOBAL) || p->id == OP(STORE_DEREF)
        || p->id == OP(STORE_SUBSCR) || p->id == OP(STORE_ATTR) || p->id == OP(POP_TOP);
}
static bool boolean_copy(const py_code *c, uint32_t pc, uint32_t end)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || pc >= end
        || c->norm.ops[pc].id != OP(COPY) || c->norm.ops[pc].arg != 1) return false;
    uint32_t next = pc + 1;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13))
    {
        if (next >= end || c->norm.ops[next].id != OP(TO_BOOL)) return false;
        ++next;
    }
    return next + 1 < end && (c->norm.ops[next].id == OP(POP_JUMP_IF_FALSE)
        || c->norm.ops[next].id == OP(POP_JUMP_IF_TRUE)) && c->norm.ops[next + 1].id == OP(POP_TOP);
}
static bool same(const py_code *c, const py_op *a, const py_op *b)
{
    /* 3.13's validated fused local loads have the same canonical operands.
     * A suffix can start at the second load; printing lets CPython fuse it
     * with each arm again. No store fusion or borrowed-load row is admitted. */
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && a->id == OP(LOAD_FAST) && b->id == OP(LOAD_FAST)
        && a->arg == b->arg && (a->flags & ~PY_RELEASE_SPLIT) == (b->flags & ~PY_RELEASE_SPLIT)
        && (a->raw.id == OP(LOAD_FAST) || a->raw.id == OP(LOAD_FAST_LOAD_FAST))
        && (b->raw.id == OP(LOAD_FAST) || b->raw.id == OP(LOAD_FAST_LOAD_FAST))) return true;
    return a->id == b->id && a->arg == b->arg && a->flags == b->flags
        && a->raw_opcode == b->raw_opcode && a->raw_arg == b->raw_arg;
}
static void part(py_code *p, const py_code *c)
{
    *p = *c; p->first = p->last = NULL; p->seen_return = false; p->return_value = NULL;
}
typedef struct value_copy { const py_expr *source; py_expr *copy; } value_copy;
/* Preserve sharing within a private probe without lending it mutable nodes
 * from the established statement tree. Complex protocols are not part of
 * this forward value proof and decline before the probe runs. */
static py_expr *copy_value(py_source *s, const py_expr *e, value_copy *map,
    size_t *used, unsigned depth)
{
    if (!e) return NULL;
    if (depth >= 64 || !s->work) return NULL;
    --s->work;
    for (size_t i = 0; i < *used; i++)
    {
        if (!s->work) return NULL;
        --s->work;
        if (map[i].source == e) return map[i].copy;
    }
    if (*used == VALUE_CAP || e->clauses || e->type_params || e->deferred_annotations
        || e->kind == PE_FUNCTION || e->kind == PE_CLASS || e->kind == PE_COMPREHENSION
        || e->count > VALUE_CAP || (e->count && !e->items)) return NULL;
    py_expr *copy = (py_expr *)xdc_arena_alloc(&s->arena, sizeof(*copy));
    if (!copy) return NULL;
    *copy = *e; copy->items = NULL; copy->capacity = e->count;
    map[(*used)++] = (value_copy){e, copy};
    if (e->a && !(copy->a = copy_value(s, e->a, map, used, depth + 1))) return NULL;
    if (e->b && !(copy->b = copy_value(s, e->b, map, used, depth + 1))) return NULL;
    if (e->c && !(copy->c = copy_value(s, e->c, map, used, depth + 1))) return NULL;
    if (e->count)
    {
        copy->items = py_items(s, e->count);
        if (!copy->items) return NULL;
        /* py_items does not clear its storage; a NULL item is a sentinel
         * (the key of a {**m} pair) and is copied as NULL. */
        for (size_t i = 0; i < e->count; i++)
        {
            copy->items[i] = NULL;
            if (e->items[i] && !(copy->items[i] = copy_value(s, e->items[i], map, used, depth + 1))) return NULL;
        }
    }
    return copy;
}
static bool copy_stack(py_source *s, py_expr **out, py_expr *const *stack, size_t top)
{
    value_copy *map = (value_copy *)xdc_arena_alloc(&s->arena, VALUE_CAP * sizeof(*map));
    size_t used = 0;
    if (!map) return false;
    for (size_t i = 0; i < top; i++)
        if (!(out[i] = copy_value(s, stack[i], map, &used, 0))) return false;
    return true;
}

/* The original graph and its instruction provenance stay immutable. This view
 * replaces only proven identical terminal copies by forward join edges. */
int py_values_tail(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    uint8_t *reached;
    uint32_t leaves[LEAF_CAP], count = 0, finish = pc, conditions = 0;
    if (c->values_disabled || !(supported(c) || py_k99_values_supported(c)) /* K99 */ || depth >= 56 || !*top || *top >= PY_MAX_STACK
        || pc >= end || end > c->norm.count || c->value_graph
        || (!test(ops + pc) && ops[pc].id != OP(JUMP_IF_FALSE_OR_POP)
            && ops[pc].id != OP(JUMP_IF_TRUE_OR_POP))) return 0;
    /* COPY/compare protocols retain a distinct middle-value contract. */
    bool duplicate = *top > 1 && stack[*top-1] == stack[*top-2];
    if (duplicate)
    {
        uint32_t copy = pc;
        if (copy && ops[copy-1].id == OP(TO_BOOL)) --copy;
        if (!copy || !boolean_copy(c, copy-1, end) || pc + 1 >= end || ops[pc+1].id != OP(POP_TOP)) return 0;
    }
    if (*top > 1 && !duplicate && stack[*top-1]->kind == PE_COMPARE
        && stack[*top-1]->b == stack[*top-2]) return 0;
    size_t merged_top = *top - (duplicate ? 1u : 0u);
    if (!py_k99_values_prescan(s, c, pc, end)) return 0; /* K99 */
    reached = (uint8_t *)xdc_arena_alloc(&s->arena, VALUE_CAP);
    if (!reached || s->work < VALUE_CAP) return -1;
    s->work -= VALUE_CAP;
    memset(reached, 0, VALUE_CAP);
    reached[0] = 1;
    for (uint32_t j = pc; j < end && j - pc < VALUE_CAP; ++j)
    {
        if (!reached[j-pc])
        {
            if (j >= finish) break;
            return 0;
        }
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        /* K42: a copied raise suffix is a terminal continuation as well. */
        if (p->id == OP(RETURN_VALUE) || (p->id == OP(RAISE_VARARGS) && p->arg == 1))
        {
            if (p->raw.id != p->id || count == LEAF_CAP) return 0;
            leaves[count++] = j;
            if (j + 1 > finish) finish = j + 1;
            continue;
        }
        if (p->flags & PY_JUMP)
        {
            if (p->target <= j || p->target >= end || p->target - pc >= VALUE_CAP
                || (!test(p) && p->id != OP(JUMP_IF_FALSE_OR_POP) && p->id != OP(JUMP_IF_TRUE_OR_POP)
                    && p->id != OP(JUMP_FORWARD) && p->id != OP(JUMP_ABSOLUTE))) return 0;
            if (test(p)) { if (!valid_test(c, j)) return 0; ++conditions; }
            reached[p->target-pc] = 1;
            if (p->target + 1 > finish) finish = p->target + 1;
            if (!(p->flags & PY_COND)) continue;
        }
        else if (!continuation(p) && !boolean_copy(c, j, end) && !py_k99_values_chain(c, j, end)) return 0; /* K99 */
        if (j + 1 >= end || j + 1 - pc >= VALUE_CAP) return 0;
        reached[j+1-pc] = 1;
    }
    if (count < 2 || finish > end || finish - pc >= VALUE_CAP || leaves[count-1] + 1 != finish) return 0;
    /* K42: every leaf ends the frame the same way (all returns or all raises). */
    for (uint32_t i = 1; i < count; ++i)
        if (ops[leaves[i]].id != ops[leaves[0]].id || ops[leaves[i]].arg != ops[leaves[0]].arg) return 0;
    /* Find the longest identical continuation, but never absorb an arm entry
     * or a branch. Prefix preservation below proves its expression boundary. */
    uint32_t length = 1;
    for (;;)
    {
        bool equal = true;
        for (uint32_t i = 0; i < count; ++i)
        {
            if (leaves[i] <= pc + length || !continuation(ops + leaves[i] - length)
                || !same(c, ops + leaves[0] - length, ops + leaves[i] - length)) { equal = false; break; }
        }
        if (!equal) break;
        ++length;
    }
    /* Keep successful established two-arm spellings, including the older
     * load-free copied-tail proof. The extension is for compound or nested
     * decisions and tails with loads/formatting that that proof cannot factor. */
    bool extended = count > 2 || conditions > 1 || !test(ops + pc) || ops[leaves[0]].id == OP(RAISE_VARARGS);
    for (uint32_t j = leaves[0] + 1 - length; j < leaves[0]; ++j)
        if (ops[j].id == OP(LOAD_CONST) || ops[j].id == OP(LOAD_FAST) || ops[j].id == OP(LOAD_FAST_CHECK)
            || ops[j].id == OP(LOAD_DEREF) || ops[j].id == OP(LOAD_GLOBAL) || ops[j].id == OP(LOAD_ATTR)
            || ops[j].id == OP(FORMAT_VALUE) || ops[j].id == OP(FORMAT_SIMPLE)
            || ops[j].id == OP(BUILD_STRING)) extended = true;
    for (uint32_t j = pc + 1; j < finish; ++j)
    {
        if (expression(ops + j) || (ops[j].flags & (PY_JUMP | PY_STOP)) || boolean_copy(c, j, finish)
            || py_k99_values_chain(c, j, finish)) continue; /* K99 */
        if (ops[j].id == OP(POP_TOP) && (j == pc + 1 && duplicate)) continue;
        bool suffix = false;
        for (uint32_t i = 0; i < count; ++i)
            if (j >= leaves[i] + 1 - length && j <= leaves[i]) suffix = true;
        if (!suffix) return 0;
    }
    if (!extended) return 0;
    /* Keep an already recoverable history exactly. The probe has private
     * statements and diagnostics; a declined probe restores all claims. No
     * child creation or exceptional protocol occurs in this graph. */
    py_code established = *c;
    xxdecompiler_unit_code_result saved_result = *c->result;
    established.result = &saved_result;
    established.values_disabled = true;
    established.first = established.last = NULL;
    size_t saved_count = finish - pc, et = *top;
    uint32_t *saved_owners = (uint32_t *)xdc_arena_alloc(&s->arena, saved_count * sizeof(uint32_t));
    py_edge_annotation *saved_edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, saved_count * sizeof(py_edge_annotation));
    py_expr **existing = py_items(s, PY_MAX_STACK);
    if (!saved_owners || !saved_edges || !existing) return -1;
    memcpy(saved_owners, c->owners + pc, saved_count * sizeof(uint32_t));
    memcpy(saved_edges, c->edges + pc, saved_count * sizeof(py_edge_annotation));
    if (!copy_stack(s, existing, stack, et))
        return s->work && s->arena.status == XXDECOMPILER_OK ? 0 : -1;
    if (py_recover_range(s, &established, index, pc, finish, existing, &et, loop, depth + 1)
        && !et && established.seen_return)
    {
        py_stmt *added = established.first;
        py_stmt *first = c->first, *last = c->last;
        xxdecompiler_unit_code_result *result = c->result;
        bool disabled = c->values_disabled;
        *c = established; c->result = result; c->values_disabled = disabled;
        c->first = first ? first : added;
        if (last) last->next = added;
        c->last = c->first;
        while (c->last && c->last->next)
        {
            if (!s->work) return -1;
            --s->work;
            c->last = c->last->next;
        }
        *top = 0; *after = finish;
        return 1;
    }
    memcpy(c->owners + pc, saved_owners, saved_count * sizeof(uint32_t));
    memcpy(c->edges + pc, saved_edges, saved_count * sizeof(py_edge_annotation));
    uint32_t join = finish - length;
    /* A copy has one entry, exactly at the start of the full suffix. No
     * external edge may enter the contracted value graph or any copied tail. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        if (py_k99_unthreaded(c, j)) return 0; /* K99 */
        if ((j < pc || j >= finish) && ops[j].target > pc && ops[j].target < finish) return 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            uint32_t first = leaves[i] + 1 - length;
            if (ops[j].target > first && ops[j].target <= leaves[i]) return 0;
            if (i + 1 < count && ops[j].target == first && py_k99_values_supported(c)) return 0; /* K99: 3.6-3.9 never name a copy */
            /* Mixing copied tails with an ordinary shared statement tail
             * retains an enclosing if/else history. A Boolean keep edge is
             * the one proven value edge that may share the terminal suffix. */
            if (ops[j].target == first && ops[j].id != OP(JUMP_IF_FALSE_OR_POP)
                && ops[j].id != OP(JUMP_IF_TRUE_OR_POP))
            {
                uint32_t copy = j;
                if (copy && ops[copy-1].id == OP(TO_BOOL)) --copy;
                if (!test(ops + j) || !copy || !boolean_copy(c, copy-1, finish)) return 0;
            }
        }
    }
    xxdecompiler_unit_code_result original_result = *c->result;
    py_code view;
    part(&view, c);
    /* Forward-only contraction preserves all original entries and backedges.
     * The original code already passed reducibility, flow and reachability;
     * a copied suffix has no interior entry and every replacement targets
     * the later identical suffix. Charge the complete private graph view. */
    if (s->work < c->norm.count) return -1;
    s->work -= c->norm.count;
    view.norm.ops = (py_op *)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(py_op));
    if (!view.norm.ops) return -1;
    memcpy(view.norm.ops, ops, c->norm.count * sizeof(py_op));
    for (uint32_t i = 0; i + 1 < count; ++i)
    {
        uint32_t first = leaves[i] + 1 - length;
        for (uint32_t j = first; j < leaves[i]; ++j)
        {
            view.norm.ops[j].id = OP(NOP); view.norm.ops[j].flags = PY_GEN_SKIP;
        }
        view.norm.ops[leaves[i]].id = OP(JUMP_FORWARD);
        view.norm.ops[leaves[i]].flags = PY_JUMP;
        view.norm.ops[leaves[i]].target = join;
        for (uint32_t j = pc; j < finish; ++j)
            if ((view.norm.ops[j].flags & PY_JUMP) && view.norm.ops[j].target == first)
                view.norm.ops[j].target = join;
    }
    py_cfg graph;
    if (!py_graphs(&c->view, &view.norm, &s->arena, &graph, c->result))
    { xdc_graph_free(&graph.normal); return -1; }
    /* R9: region facts are defined only for a reducible graph. */
    if (!graph.normal.reducible) { xdc_graph_free(&graph.normal); return -1; }
    size_t blocks = graph.normal.count;
    view.block_at = graph.block_at; view.block_count = blocks;
    view.block_first = (uint32_t *)xdc_arena_alloc(&s->arena, blocks * sizeof(uint32_t));
    view.loops = graph.normal.loops; view.dominators = graph.normal.dom; view.postdominators = graph.normal.postdom;
    if (!view.block_first) { xdc_graph_free(&graph.normal); return -1; }
    for (size_t j = 0; j < blocks; ++j) view.block_first[j] = graph.blocks[j].first;
    size_t vt = *top;
    py_expr **values = py_items(s, PY_MAX_STACK);
    bool ok = values != NULL;
    if (ok)
    {
        ok = copy_stack(s, values, stack, vt);
        /* A private sentinel enables the two-exit predicate reducer. */
        view.value_graph = true;
        ok = ok && py_recover_range(s, &view, index, pc, join, values, &vt, loop, depth + 1)
            && !view.first && vt == merged_top;
        for (size_t j = 0; ok && j + 1 < merged_top; ++j)
            ok = values[j]->identity == stack[j]->identity && values[j]->kind == stack[j]->kind;
        view.value_graph = false;
        if (ok) ok = py_recover_range(s, &view, index, join, finish, values, &vt, loop, depth + 1)
            && !vt && view.seen_return;
    }
    xdc_graph_free(&graph.normal);
    if (!ok)
    {
        memcpy(c->owners + pc, saved_owners, saved_count * sizeof(uint32_t));
        memcpy(c->edges + pc, saved_edges, saved_count * sizeof(py_edge_annotation));
        *c->result = original_result;
        return s->work && s->arena.status == XXDECOMPILER_OK ? 0 : -1;
    }
    if (c->last) c->last->next = view.first; else c->first = view.first;
    c->last = view.last; c->seen_return = true; c->return_value = view.return_value;
    for (uint32_t i = 0; i + 1 < count; ++i)
        for (uint32_t j = 0; j < length; ++j)
            c->owners[leaves[i] + 1 - length + j] = c->owners[join + j];
    *top = 0; *after = finish;
    return 1;
}

typedef struct decision
{
    uint32_t first, op, yes, no;
    py_expr *value;
} decision;

int py_values_condition(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    uint32_t *body, uint32_t *target, py_expr **value, py_loop *loop, unsigned depth)
{
    decision rows[LEAF_CAP], reduced[LEAF_CAP];
    const py_op *ops = c->norm.ops;
    if (c->values_disabled || (!supported(c) && !py_legacy_value_tests(c)) || depth >= 60
        || pc >= end || end > c->norm.count || !valid_test(c, pc)) return 0;
    uint32_t count = 1, at = pc + 1;
    rows[0] = (decision){(*value)->first_op, pc, 0, 0, *value};
    while (count < LEAF_CAP && at < end)
    {
        uint32_t next = at;
        while (next < end && expression(ops + next))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == at || next >= end || !valid_test(c, next) || ops[next].target <= next) break;
        rows[count++] = (decision){at, next, 0, 0, NULL};
        at = next + 1;
    }
    if (count < 2) return 0;
    uint32_t outside = PY_NO_INDEX;
    for (uint32_t i = 0; i < count; ++i)
    {
        const py_op *p = ops + rows[i].op;
        if (p->target <= rows[i].op || p->target > end) return 0;
        bool internal = false;
        for (uint32_t j = i + 1; j < count; ++j) if (p->target == rows[j].first) internal = true;
        if (!internal && p->target != at)
        {
            if (outside != PY_NO_INDEX && outside != p->target) return 0;
            outside = p->target;
        }
        bool truth = p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
        rows[i].yes = truth ? p->target : rows[i].op + 1;
        rows[i].no = truth ? rows[i].op + 1 : p->target;
    }
    if (outside <= at || outside > end) return 0;
    if (!c->value_graph)
    {
        if (outside == end || (ops[outside-1].flags & (PY_JUMP | PY_COND)) != PY_JUMP
            || ops[outside-1].id != OP(JUMP_FORWARD) || ops[outside-1].target <= outside
            || ops[outside-1].target > end) return 0;
        uint32_t join = ops[outside-1].target;
        for (uint32_t j = at; j < join; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            if (expression(ops + j)) continue;
            if (!(ops[j].flags & PY_JUMP) || ops[j].target <= j || ops[j].target > join
                || (!test(ops + j) && ops[j].id != OP(JUMP_FORWARD)
                    && ops[j].id != OP(JUMP_IF_FALSE_OR_POP) && ops[j].id != OP(JUMP_IF_TRUE_OR_POP))) return 0;
        }
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        for (uint32_t i = 1; i < count; ++i)
            if (ops[j].target >= rows[i].first && ops[j].target <= rows[i].op)
            {
                bool known = false;
                for (uint32_t k = 0; k < i; ++k)
                    if (j == rows[k].op && ops[j].target == rows[i].first) known = true;
                if (!known) return 0;
            }
    }
    size_t saved_count = at - pc;
    bool legacy_lines = py_legacy_test_lines_used(c);
    uint32_t *saved = (uint32_t *)xdc_arena_alloc(&s->arena, saved_count * sizeof(uint32_t));
    py_edge_annotation *edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, saved_count * sizeof(py_edge_annotation));
    xxdecompiler_unit_code_result saved_result = *c->result;
    if (!saved || !edges) return -1;
    memcpy(saved, c->owners + pc, saved_count * sizeof(uint32_t));
    memcpy(edges, c->edges + pc, saved_count * sizeof(py_edge_annotation));
    for (uint32_t i = 0; i < count; ++i)
    {
        if (i)
        {
            py_code operand; part(&operand, c);
            py_expr **stack = py_items(s, PY_MAX_STACK); size_t top = 0;
            if (!stack || !py_recover_range(s, &operand, index, rows[i].first, rows[i].op,
                    stack, &top, loop, depth + 1) || operand.first || top != 1) goto declined;
            rows[i].value = stack[0];
        }
        if (ops[rows[i].op].id == OP(POP_JUMP_IF_NONE) || ops[rows[i].op].id == OP(POP_JUMP_IF_NOT_NONE))
        {
            py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
            if (!none || !e) return -1;
            none->text = "None"; none->flags = 1;
            e->a = rows[i].value; e->b = none; e->text = "is not"; e->first_op = e->a->first_op;
            rows[i].value = e;
        }
        if (py_legacy_value_tests(c) && !py_legacy_test_operand(s, c, rows[i].value))
        {
            py_reason(c->result, ops + rows[i].op, "legacy conditional-value operand has no constant/context folding proof");
            return -1;
        }
        reduced[i] = rows[i];
    }
    uint32_t remaining = count;
    while (remaining > 1)
    {
        bool progress = false;
        for (uint32_t i = remaining - 1; i; --i)
        {
            decision *a = reduced + i - 1, *b = reduced + i;
            unsigned incoming = 0; const char *text = NULL;
            if (!s->work) return -1;
            --s->work;
            for (uint32_t j = 0; j < remaining; ++j) incoming += (reduced[j].yes == b->first) + (reduced[j].no == b->first);
            if (incoming != 1) continue;
            if (a->yes == b->first && a->no == b->no) text = "and";
            else if (a->no == b->first && a->yes == b->yes) text = "or";
            if (!text) continue;
            py_expr *e = py_new_expr(s, PE_BOOL);
            if (!e) return -1;
            e->a = a->value; e->b = b->value; e->text = text; e->first_op = e->a->first_op;
            a->value = e; a->yes = b->yes; a->no = b->no;
            memmove(reduced + i, reduced + i + 1, (remaining - i - 1) * sizeof(*reduced));
            --remaining; progress = true; break;
        }
        if (!progress) goto declined;
    }
    if (reduced[0].yes != at || reduced[0].no != outside) goto declined;
    *value = reduced[0].value; *body = at; *target = outside;
    if (py_legacy_value_tests(c)) py_legacy_test_lines_mark(c);
    for (uint32_t i = 1; i < count; ++i) c->owners[rows[i].op] = (*value)->identity;
    return 1;
declined:
    py_legacy_test_lines_restore(c, legacy_lines);
    memcpy(c->owners + pc, saved, saved_count * sizeof(uint32_t));
    memcpy(c->edges + pc, edges, saved_count * sizeof(py_edge_annotation));
    *c->result = saved_result;
    return s->work && s->arena.status == XXDECOMPILER_OK ? 0 : -1;
}

/* Every normal path must leave this scope. A body with just one nested
 * return/raise path does not permit moving its continuation into an else. */
static bool terminal(py_source *s, const py_stmt *st, unsigned depth)
{
    if (depth >= 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_RETURN || st->kind == PS_RAISE) return true;
        if (st->kind == PS_IF && terminal(s, st->body, depth + 1)
            && terminal(s, st->orelse, depth + 1)) return true;
        if (st->kind == PS_BREAK || st->kind == PS_CONTINUE || st->kind == PS_TRY
            || st->kind == PS_FOR || st->kind == PS_WHILE || st->kind == PS_WITH
            || st->kind == PS_FINALLY || st->kind == PS_MATCH) return false;
    }
    return false;
}
static bool store_result(const py_op *p)
{
    return p->id == OP(STORE_FAST) || p->id == OP(STORE_NAME) || p->id == OP(STORE_GLOBAL)
        || p->id == OP(STORE_DEREF) || p->id == OP(STORE_ATTR) || p->id == OP(STORE_SUBSCR);
}
static bool load_result(const py_op *p)
{
    return p->id == OP(LOAD_FAST) || p->id == OP(LOAD_FAST_CHECK) || p->id == OP(LOAD_NAME)
        || p->id == OP(LOAD_GLOBAL) || p->id == OP(LOAD_DEREF) || p->id == OP(LOAD_CONST);
}
bool py_values_entry(py_source *s, py_code *c, py_stmt *prior, uint32_t first, uint32_t pc, uint32_t join)
{
    if (!supported(c) || c->values_disabled || c->cleanups || !prior || prior->orelse || first > pc || pc >= join || join >= c->norm.count
        || !valid_test(c, pc) || (prior->flags & ~PY_VALUES_ENTRY) || !terminal(s, prior->body, 0)) return false;
    /* The 3.12+ optimizer may copy a later return into earlier statement
     * arms while retaining this shared store/return tail. Moving that tail
     * under else would copy it into the value arms as well. Recovering it
     * needs a separate statement-exit factoring proof. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && join + 2 < c->norm.count
        && store_result(c->norm.ops + join) && load_result(c->norm.ops + join + 1)
        && c->norm.ops[join+2].id == OP(RETURN_VALUE))
    {
        py_reason(c->result, c->norm.ops + pc, "conditional value shares an unfactored store/return continuation");
        return false;
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if ((p->flags & PY_JUMP) && (j < first || j >= join)
            && p->target > first && p->target < join) return false;
    }
    prior->flags |= PY_VALUES_ENTRY;
    return true;
}

/* A terminal statement can hide the source else boundary. Keep the recovered
 * continuation under that else, so the compiler does not copy its small exit
 * into each value arm. Marked statements have a proven single-entry tail. */
bool py_values_finish(py_source *s, py_code *c)
{
    if (c->values_disabled) return true;
    py_stmt *marked[LEAF_CAP]; unsigned count = 0;
    for (py_stmt *st = c->first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (!(st->flags & PY_VALUES_ENTRY)) continue;
        if (st->kind != PS_IF || st->orelse || !st->next || count == LEAF_CAP)
        {
            py_reason(c->result, NULL, "conditional value continuation marker has no fresh if suite");
            return false;
        }
        marked[count++] = st;
    }
    for (unsigned i = count; i; --i)
    {
        py_stmt *st = marked[i-1];
        st->orelse = st->next; st->next = NULL; st->flags &= ~PY_VALUES_ENTRY;
        st->flags |= PY_VALUES_EXPLICIT_RETURN;
    }
    if (count) c->last = marked[0];
    return true;
}
