/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_r9.h"
#include "xxdecompiler_python_binding.h"
#include "xxdecompiler_python_binding_provenance.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

/* Every reader of block_at, block_first, input_depths, loops, dominators and
 * postdominators runs under py_recover (or on a copy of its code made there).
 * source.c retains those tables only for a reducible graph whose analysis
 * succeeded; a preparation step that failed without a diagnostic once let
 * recovery run without them (H12: py_tail_condition read a NULL loops). */
bool py_r9_graph(py_code *c)
{
    if (c->block_count && c->block_at && c->block_first && c->input_depths && c->loops && c->dominators
        && c->postdominators) return true; /* I13: input_depths is allocated with the others (source.c) */
    py_reason(c->result, NULL, "normal-flow region facts are unavailable after graph preparation");
    return false;
}

static bool tick(py_source *s, py_code *c)
{
    if (s->work) { --s->work; return true; }
    py_reason(c->result, NULL, "source spelling proof work limit");
    return false;
}
static bool equal(py_source *s, py_code *c, xxbyte_python_object a, xxbyte_python_object b, unsigned depth)
{
    xxbyte_python_object_desc x, y;
    if (!tick(s, c) || depth > 64) return false;
    if (a == b) return true;
    if (xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK || x.kind != y.kind) return false;
    if (x.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return py_legacy_constant_match(s, a, b);
    if (x.count != y.count) return false;
    for (uint32_t i = 0; i < x.count; ++i)
    {
        xxbyte_python_object left, right;
        if (xxbyte_python_object_child(s->file, a, i, &left) != XXBYTE_STATUS_OK
            || xxbyte_python_object_child(s->file, b, i, &right) != XXBYTE_STATUS_OK
            || !equal(s, c, left, right, depth + 1)) return false;
    }
    return true;
}
static bool same_lambda(py_source *s, py_code *c, size_t a, size_t b)
{
    if (a >= s->count || b >= s->count) return false;
    const xxbyte_python_code_view *x = &s->codes[a].view, *y = &s->codes[b].view;
    if (x->metadata.first_line == y->metadata.first_line || x->metadata.code_size != y->metadata.code_size
        || x->metadata.argcount != y->metadata.argcount || x->metadata.posonlyargcount != y->metadata.posonlyargcount
        || x->metadata.kwonlyargcount != y->metadata.kwonlyargcount || x->metadata.flags != y->metadata.flags
        || x->metadata.stacksize != y->metadata.stacksize || x->line_table_size != y->line_table_size) return false;
    if (x->metadata.code_size > s->work || x->line_table_size > s->work - (size_t)x->metadata.code_size)
    {
        s->work = 0;
        py_reason(c->result, NULL, "anonymous function spelling comparison work limit");
        return false;
    }
    s->work -= (size_t)x->metadata.code_size + x->line_table_size;
    if (memcmp(x->code, y->code, x->metadata.code_size)
        || (x->line_table_size && memcmp(x->line_table, y->line_table, x->line_table_size))) return false;
    for (unsigned field = XXBYTE_PYTHON_CODE_CONSTS; field <= XXBYTE_PYTHON_CODE_FREEVARS; ++field)
        if (!equal(s, c, x->members[field], y->members[field], 0)) return false;
    return true;
}
/* Before 3.11, equal anonymous code objects on the same printed line merge
 * into one constant. Their distinct source lines are therefore an input fact. */
typedef struct lambda_group { size_t code[64]; unsigned count; } lambda_group;
static bool contains(py_source *s, py_code *c, xxbyte_python_object container, xxbyte_python_object value, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (!tick(s, c) || depth > 64) return false;
    if (container == value) return true;
    if (xxbyte_python_object_info(s->file, container, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET)) return false;
    for (uint32_t i = 0; i < d.count; ++i)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, container, i, &child) != XXBYTE_STATUS_OK) return false;
        if (contains(s, c, child, value, depth + 1)) return true;
    }
    return false;
}
static bool pool_prefix(py_source *s, py_code *c, const uint8_t *seen, bool tuples, uint32_t *prefix)
{
    while (*prefix < c->view.metadata.const_count)
    {
        if (!tick(s, c)) return false;
        if (!(seen[*prefix] & 2u))
        {
            if (!tuples) break;
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], *prefix, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE) break;
        }
        ++*prefix;
    }
    return true;
}
/* A constant-key dictionary allocates its keys as one tuple. Merely being a
 * member of that tuple does not allocate another standalone tuple slot. Do
 * not extend this rule to arbitrary containers: defaults and older optimizer
 * histories can deliberately retain their operands in the pool. */
static bool key_pool(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 7) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    bool keys = false;
    for (uint32_t pc = 1; pc < c->norm.count; ++pc)
        if (!tick(s, c)) return false; /* I13: charge the first scan */
        else if (c->norm.ops[pc].id == OP(BUILD_CONST_KEY_MAP)
            || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && c->norm.ops[pc].id == OP(BUILD_MAP)))
        { keys = true; break; }
    if (!keys) return true;
    uint32_t count = c->view.metadata.const_count;
    uint8_t *direct = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)count + 1);
    if (!direct) return false;
    memset(direct, 0, (size_t)count + 1);
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->id == OP(LOAD_CONST) || p->id == OP(KW_NAMES)) && p->arg < count) direct[p->arg] = 1;
    }
    bool tuple_order = c->view.mode == XXBYTE_PYTHON_MODE(3, 14);
    bool ordered = (c->view.metadata.flags & 1u)
        && !c->exception_count && !c->class_body && (!c->table_seeds || tuple_order) && !c->gen_dead_constant;
    for (uint32_t pc = 0; ordered && pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_SETUP)) || p->id == OP(MAKE_FUNCTION) || p->id == OP(IMPORT_NAME)
            || p->id == OP(CALL_FUNCTION_EX) || (tuple_order && (p->id == OP(CALL) || p->id == OP(CALL_KW)))) ordered = false;
    }
    if (ordered)
    {
        uint32_t prefix = tuple_order || !count ? 0u : 1u; /* before 3.14: docstring / None */
        if (!pool_prefix(s, c, direct, tuple_order, &prefix)) return false;
        for (uint32_t pc = 0; pc < c->norm.count; ++pc)
        {
            if (!tick(s, c)) return false;
            const py_op *p = c->norm.ops + pc;
            if (p->id != OP(LOAD_CONST) && p->id != OP(KW_NAMES)) continue;
            if (p->arg >= count) return false;
            if (tuple_order)
            {
                xxbyte_python_object object;
                xxbyte_python_object_desc d;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
                if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) continue;
            }
            if (p->arg > prefix)
            {
                py_reason(c->result, p, "straight dictionary first-use allocation skips a constant slot");
                return false;
            }
            direct[p->arg] |= 2u;
            if (!pool_prefix(s, c, direct, tuple_order, &prefix)) return false;
        }
        if (prefix != count)
        {
            py_reason(c->result, NULL, "straight dictionary has a constant slot allocated only inside a folded key tuple");
            return false;
        }
    }
    for (uint32_t pc = 1; pc < c->norm.count; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        if (!tick(s, c)) return false;
        if (p->id != OP(BUILD_CONST_KEY_MAP) || p[-1].id != OP(LOAD_CONST)) continue;
        xxbyte_python_object tuple;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p[-1].arg, &tuple) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, tuple, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return false;
        for (uint32_t i = 0; i < d.count; ++i)
        {
            xxbyte_python_object key;
            xxbyte_python_object_desc kd;
            uint32_t slot;
            if (!tick(s, c) || xxbyte_python_object_child(s->file, tuple, i, &key) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, key, &kd) != XXBYTE_STATUS_OK) return false;
            if (kd.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !kd.count) continue;
            int found = py_shape_constant_slot(s, c, key, &slot);
            if (found < 0) return false;
            if (!found || !slot || (direct[slot] & 1u)) continue;
            bool other = false;
            for (uint32_t j = 0; j < c->norm.count; ++j)
            {
                if (!tick(s, c)) return false;
                const py_op *load = c->norm.ops + j;
                if (load->id != OP(LOAD_CONST) || (j + 1 < c->norm.count && c->norm.ops[j + 1].id == OP(BUILD_CONST_KEY_MAP))) continue;
                xxbyte_python_object object;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], load->arg, &object) != XXBYTE_STATUS_OK) return false;
                if (contains(s, c, object, key, 0)) { other = true; break; }
            }
            if (!other)
            {
                py_reason(c->result, p, "dictionary key tuple retains an unallocated standalone tuple constant slot");
                return false;
            }
        }
    }
    return true;
}
bool py_r9_call(py_source *s, py_code *c, const py_expr *e)
{
    if ((e->flags & PY_BIND_PLAIN_CALL) && (s->detached_depth || (e->flags & PY_BIND_SOURCE_CALL))) return true;
    const py_expr *a = e->a;
    if ((e->flags & 8u) || !a || a->kind != PE_ATTR || a->creation_op >= c->norm.count || e->creation_op >= c->norm.count
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    const py_op *origin = c->norm.ops + a->creation_op, *call = c->norm.ops + e->creation_op;
    if (origin->id != OP(LOAD_ATTR) || (origin->flags & PY_METHOD)
        || call->id == OP(CALL_FUNCTION_EX) || (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && call->id == OP(CALL_FUNCTION_KW))
        || (e->flags & PY_BIND_SOURCE_CALL)) return true;
    const py_expr *root = a->a;
    /* Imported symbols deliberately select plain attribute calls. The root
     * may have a dotted attribute suffix, but cannot be a computed receiver. */
    for (unsigned depth = 0; root && root->kind == PE_ATTR && depth < 64; ++depth)
    {
        if (!tick(s, c)) return false;
        root = root->a;
    }
    if (root && root->kind == PE_NAME && root->text)
    {
        /* 3.11+ also consult the module's import symbol when a parameter
         * shadows that name (for example a local named result). */
        if ((c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) || (root->flags & 0x100u))
            && py_binding_import_symbol(s, root->text)) return true;
        for (uint32_t i = 1; i < c->norm.count; ++i)
        {
            if (!tick(s, c)) return false;
            if (root->first_op < c->norm.count && c->norm.ops[i].arg == root->arg
                && (c->norm.ops[i].id == OP(STORE_FAST) || c->norm.ops[i].id == OP(STORE_NAME))
                && (c->norm.ops[i - 1].id == OP(IMPORT_NAME) || c->norm.ops[i - 1].id == OP(IMPORT_FROM))) return true;
        }
    }
    py_reason(c->result, origin, "plain attribute call loses its folded receiver spelling");
    return false;
}
static bool call_pool(py_source *s, py_code *c, const py_expr *e)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || e->creation_op >= c->norm.count || c->norm.ops[e->creation_op].id != OP(CALL_FUNCTION_EX)) return true;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        /* Defaults, keyword defaults and annotations allocate their operands
         * (I13: only a function carrying one of them; a plain nested def or
         * closure allocates nothing in this pool). */
        const py_op *p = c->norm.ops + pc;
        if ((p->id == OP(MAKE_FUNCTION) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 12) && (p->arg & 7u))
            || (p->id == OP(SET_FUNCTION_ATTRIBUTE) && (p->arg & 7u))) return true;
    }
    for (size_t arg = 0; arg < e->count; ++arg)
    {
        const py_expr *star = e->items[arg];
        if (!tick(s, c)) return false; /* I13 */
        if (star->kind != PE_STAR || !star->a || star->a->kind != PE_CONST) continue;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, star->a->object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) continue;
        for (uint32_t i = 0; i < d.count; ++i)
        {
            xxbyte_python_object item;
            uint32_t slot;
            if (!tick(s, c) || xxbyte_python_object_child(s->file, star->a->object, i, &item) != XXBYTE_STATUS_OK) return false;
            int found = py_shape_constant_slot(s, c, item, &slot);
            if (found < 0) return false;
            if (!found || !slot || (c->table_seeds && c->table_seeds[slot])
                || (c->gen_dead_constant && slot == 1) || c->constant_loop) continue;
            bool direct = false;
            for (uint32_t pc = 0; pc < c->norm.count; ++pc)
            {
                if (!tick(s, c)) return false;
                if (c->norm.ops[pc].id == OP(LOAD_CONST) && c->norm.ops[pc].arg == slot) { direct = true; break; }
            }
            if (!direct)
            {
                py_reason(c->result, NULL, "expanded call tuple spelling drops a retained positional constant slot");
                return false;
            }
        }
    }
    return true;
}
static bool flat_call_lines(py_source *s, py_code *c, const py_expr *e)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 8) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || !c->exception_count || !e->a || e->a->kind != PE_NAME || e->a->first_op >= c->norm.count
        || e->creation_op >= c->norm.count) return true;
    const py_op *first = c->norm.ops + e->a->first_op, *call = c->norm.ops + e->creation_op;
    if (call->raw.id != OP(CALL_FUNCTION) || call->offset < first->offset
        || (uint64_t)call->offset + call->raw.size - first->offset < 255) return true;
    for (size_t i = 0; i < e->count; ++i)
    {
        if (!tick(s, c)) return false;
        if (e->items[i]->kind != PE_NAME && e->items[i]->kind != PE_CONST) return true;
    }
    if (c->view.line_table_size > s->work) return false;
    s->work -= c->view.line_table_size;
    if (c->view.line_table_size && memchr(c->view.line_table, 255, c->view.line_table_size)) return true;
    for (uint32_t pc = 1; pc + 1 < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        if (c->norm.ops[pc - 1].raw.id == OP(POP_EXCEPT) && c->norm.ops[pc].raw.id == OP(RETURN_VALUE)
            && (c->norm.ops[pc + 1].raw.id == OP(END_FINALLY) || c->norm.ops[pc + 1].raw.id == OP(RERAISE)))
        {
            py_reason(c->result, call, "flat protected call loses legacy peephole line-table eligibility");
            return false;
        }
    }
    return true;
}
static bool expression(py_source *s, py_code *c, const py_expr *e, unsigned depth, lambda_group *group)
{
    if (!e) return true;
    if (depth > 64 || !tick(s, c)) return false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 14) && e->kind == PE_UNARY && e->text && !strcmp(e->text, "not "))
    {
        /* The AST optimizer folds each `not` over an in/is comparison into the
         * inverse operator, innermost first. An even chain of `not`s folds
         * back to the comparison it negates; only an odd chain changes it. */
        unsigned nots = 0;
        const py_expr *x = e;
        while (x && x->kind == PE_UNARY && x->text && !strcmp(x->text, "not ") && nots < 64) { ++nots; x = x->a; }
        if ((nots & 1u) && x && x->kind == PE_COMPARE && x->text
            && !(x->b && x->b->kind == PE_NAME && x->b->flags == 1u && x->b->text && !strcmp(x->b->text, "None"))
            && (!strcmp(x->text, "in") || !strcmp(x->text, "not in") || !strcmp(x->text, "is") || !strcmp(x->text, "is not")))
        {
            py_reason(c->result, NULL, "decision negates an identity or membership comparison that the compiler folds");
            return false;
        }
        return expression(s, c, x, depth + 1, group);
    }
    if (e->kind == PE_CALL && (!call_pool(s, c, e) || !flat_call_lines(s, c, e))) return false;
    if ((e->kind == PE_FUNCTION || (e->kind == PE_GENEXPR && c->view.mode == XXBYTE_PYTHON_MODE(3, 10)))
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 6)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 10) && e->code < s->count)
    {
        const char *name = py_text(s, s->codes[e->code].view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (name && (!strcmp(name, "<lambda>") || !strcmp(name, "<genexpr>")))
        {
            for (unsigned i = 0; i < group->count; ++i)
                if (same_lambda(s, c, group->code[i], e->code))
                {
                    py_reason(c->result, NULL, "equal anonymous functions on distinct source lines would share a printed constant slot");
                    return false;
                }
            if (group->count == 64)
            { py_reason(c->result, NULL, "source lambda spelling proof limit"); return false; }
            group->code[group->count++] = e->code;
        }
    }
    /* Lifted comprehension expressions have instruction origins in another
     * code object. Their own recovered tree is checked with that owner. */
    if (e->kind == PE_COMPREHENSION && (e->flags & 1u))
        return !e->clauses || expression(s, c, e->clauses->value, depth + 1, group);
    if (e->kind == PE_GENEXPR) return expression(s, c, e->b, depth + 1, group);
    if (e->kind == PE_ANNOTATION)
        return e->code < s->count && expression(s, s->codes + e->code, e->a, depth + 1, group);
    if (!expression(s, c, e->a, depth + 1, group) || !expression(s, c, e->b, depth + 1, group)
        || !expression(s, c, e->c, depth + 1, group)) return false;
    for (size_t i = 0; i < e->count; ++i)
        if (!expression(s, c, e->items[i], depth + 1, group)) return false;
    return expression(s, c, e->type_params, depth + 1, group)
        && expression(s, c, e->deferred_annotations, depth + 1, group);
}
static bool root_expression(py_source *s, py_code *c, const py_expr *e)
{
    lambda_group group = {{0}, 0};
    return expression(s, c, e, 0, &group);
}
/* -1: compound exit protocol, 0: cannot fall through, 1: can fall through. */
static int falls_through(py_source *s, py_code *c, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return -1;
    if (!st) return 1;
    while (st->next) { if (!tick(s, c)) return -1; st = st->next; }
    switch (st->kind)
    {
    case PS_RETURN: case PS_RAISE: case PS_BREAK: case PS_CONTINUE: return 0;
    case PS_IF:
    {
        int a = falls_through(s, c, st->body, depth + 1), b = falls_through(s, c, st->orelse, depth + 1);
        return a == 1 || b == 1 ? 1 : a == 0 && b == 0 ? 0 : -1;
    }
    case PS_ASSIGN: case PS_EXPR: case PS_DELETE: case PS_PASS: case PS_DEF: case PS_IMPORT: case PS_ANNOTATE: return 1;
    default: return -1;
    }
}
static uint32_t expression_first(py_source *s, py_code *c, const py_expr *e, unsigned depth)
{
    if (!e) return PY_NO_INDEX;
    if (depth > 64 || !tick(s, c)) return PY_NO_INDEX;
    uint32_t first = e->first_op, at;
    at = expression_first(s, c, e->a, depth + 1); if (at < first) first = at;
    at = expression_first(s, c, e->b, depth + 1); if (at < first) first = at;
    if (e->kind == PE_GENEXPR || e->kind == PE_COMPREHENSION || e->kind == PE_ANNOTATION) return first;
    at = expression_first(s, c, e->c, depth + 1); if (at < first) first = at;
    for (size_t i = 0; i < e->count; ++i)
    { at = expression_first(s, c, e->items[i], depth + 1); if (at < first) first = at; }
    return first;
}
static bool else_jump(py_source *s, py_code *c, const py_stmt *st)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 11) || st->kind != PS_IF || !st->orelse
        || falls_through(s, c, st->body, 0) != 1) return true;
    const py_stmt *last = st->body;
    while (last && last->next) { if (!tick(s, c)) return false; last = last->next; }
    if (!last || last->kind != PS_IF || last->orelse || !last->a
        || falls_through(s, c, last->body, 0) != 0) return true;
    uint32_t from = expression_first(s, c, last->a, 0);
    if (from >= c->norm.count) return true;
    if (c->loops && c->block_at)
        for (size_t block = 0; block < c->block_count; ++block)
        {
            if (!tick(s, c)) return false;
            if (c->loops[block * c->block_count + c->block_at[from]]) return true;
        }
    const py_stmt *first = st->orelse;
    uint32_t at = PY_NO_INDEX;
    uint32_t candidate = expression_first(s, c, first->a, 0); if (candidate < at) at = candidate;
    candidate = expression_first(s, c, first->b, 0); if (candidate < at) at = candidate;
    candidate = expression_first(s, c, first->c, 0); if (candidate < at) at = candidate;
    if (at >= c->norm.count) return true;
    for (uint32_t pc = from; pc < at; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->target > at) return true;
    }
    py_reason(c->result, c->norm.ops + at, "falling-through if arm has no compiler jump over its else suite");
    return false;
}
static bool with_returns(py_source *s, py_code *c, const py_stmt *st)
{
    if (st->kind != PS_WITH || !c->cleanups) return true;
    const py_stmt *last = st->body;
    while (last && last->next) { if (!tick(s, c)) return false; last = last->next; }
    bool empty = !last || (last == st->body && last->kind == PS_PASS);
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!tick(s, c)) return false;
        if (!r->with || r->first >= c->norm.count || c->owners[r->first] != st->identity) continue;
        if (empty && c->view.mode == XXBYTE_PYTHON_MODE(3, 9))
            for (uint32_t pc = r->body_first; pc < r->dispatch && pc < c->norm.count; ++pc)
            {
                if (!tick(s, c)) return false;
                if (c->norm.ops[pc].id == OP(RETURN_VALUE))
                {
                    py_reason(c->result, c->norm.ops + pc, "empty manager suite drops a return before its suppression handler");
                    return false;
                }
            }
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || !last || last->kind != PS_RETURN || !last->a || last->a->kind != PE_CONST
            || last->a->first_op >= c->norm.count) continue;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, last->a->object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) continue;
        for (const cleanup_copy *copy = r->copies; copy; copy = copy->next)
        {
            if (!tick(s, c)) return false;
            if (copy->pending == EXIT_NORMAL && copy->end == last->a->first_op && copy->first
                && c->norm.ops[copy->first - 1].raw.id != OP(NOP))
            {
                py_reason(c->result, c->norm.ops + copy->first, "constant return in a manager suite lacks its return-line marker");
                return false;
            }
        }
    }
    return true;
}
/* Every compiler removes a constant expression statement (a NOP at most).
 * An input that loads a constant only to discard it (3.14 folds
 * `None if None else None` that way) has no such source spelling. */
static const py_op *discarded_load(const py_code *c, const py_stmt *st)
{
    if (st->kind != PS_EXPR || !st->a || (st->a->kind != PE_CONST && st->a->kind != PE_SMALL_INT)) return NULL;
    uint32_t origins[2] = {st->a->creation_op, st->a->first_op};
    for (unsigned i = 0; i < 2; ++i)
    {
        uint32_t pc = origins[i];
        if (pc >= c->norm.count || c->norm.count - pc < 2) continue;
        const py_op *p = c->norm.ops + pc;
        if ((p->id == OP(LOAD_CONST) || p->id == OP(LOAD_SMALL_INT)) && p[1].id == OP(POP_TOP)) return p;
    }
    return NULL;
}
/* I13: 3.6-3.11 keep the load of a placeholder-free f-string statement
 * anywhere in a body (3.12+ remove it like any string statement). The printer
 * spells such a retained string load as an f-string; a plain string literal
 * would be dropped, or become a docstring. */
bool py_r9_retained_string(py_source *s, const py_code *c, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 11)
        && st && st->a && st->a->kind == PE_CONST && discarded_load(c, st)
        && xxbyte_python_object_info(s->file, st->a->object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_STR;
}
static bool constant_statement(py_source *s, py_code *c, const py_stmt *st)
{
    const py_op *p = discarded_load(c, st);
    if (!p || py_r9_retained_string(s, c, st)) return true;
    py_reason(c->result, p, "discarded constant load has no expression-statement spelling");
    return false;
}
static size_t continues(py_source *s, py_code *c, const py_stmt *st, unsigned depth)
{
    size_t count = 0;
    if (depth > 64) return SIZE_MAX;
    for (; st; st = st->next)
    {
        if (!tick(s, c)) return SIZE_MAX;
        size_t parts[3] = {continues(s, c, st->body, depth + 1), continues(s, c, st->orelse, depth + 1),
                           continues(s, c, st->finalbody, depth + 1)};
        for (unsigned i = 0; i < 3; ++i) { if (parts[i] == SIZE_MAX) return SIZE_MAX; count += parts[i]; }
        for (const py_handler *h = st->handlers; h; h = h->next)
        {
            if (!tick(s, c)) return SIZE_MAX; /* I13 */
            size_t part = continues(s, c, h->body, depth + 1);
            if (part == SIZE_MAX) return SIZE_MAX;
            count += part;
        }
        count += st->kind == PS_CONTINUE;
    }
    return count;
}
static const py_stmt *find_statement(py_source *s, py_code *c, const py_stmt *st, uint32_t identity, unsigned depth)
{
    if (depth > 64) return NULL;
    for (; st; st = st->next)
    {
        if (!tick(s, c)) return NULL;
        if (st->identity == identity) return st;
        const py_stmt *found = find_statement(s, c, st->body, identity, depth + 1);
        if (!found) found = find_statement(s, c, st->orelse, identity, depth + 1);
        if (!found) found = find_statement(s, c, st->finalbody, identity, depth + 1);
        for (const py_handler *h = st->handlers; h && !found; h = h->next)
            found = find_statement(s, c, h->body, identity, depth + 1);
        if (found) return found;
    }
    return NULL;
}
/* Printed continue statements that belong to this loop: inner loop bodies
 * are skipped (their continues belong to them), their else suites are not. */
static size_t loop_continues(py_source *s, py_code *c, const py_stmt *st, unsigned depth)
{
    size_t count = 0;
    if (depth > 64) return SIZE_MAX;
    for (; st; st = st->next)
    {
        if (!tick(s, c)) return SIZE_MAX;
        bool inner = st->kind == PS_FOR || st->kind == PS_WHILE;
        size_t parts[3] = {inner ? 0 : loop_continues(s, c, st->body, depth + 1), loop_continues(s, c, st->orelse, depth + 1),
                           loop_continues(s, c, st->finalbody, depth + 1)};
        for (unsigned i = 0; i < 3; ++i) { if (parts[i] == SIZE_MAX) return SIZE_MAX; count += parts[i]; }
        for (const py_handler *h = st->handlers; h; h = h->next)
        {
            if (!tick(s, c)) return SIZE_MAX;
            size_t part = loop_continues(s, c, h->body, depth + 1);
            if (part == SIZE_MAX) return SIZE_MAX;
            count += part;
        }
        count += st->kind == PS_CONTINUE;
    }
    return count;
}
static int32_t position_line(const xxbyte_python_position *p, size_t count, uint32_t offset)
{
    size_t lo = 0, hi = count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (offset < p[mid].start) hi = mid;
        else if (offset >= p[mid].end) lo = mid + 1;
        else return p[mid].line;
    }
    return -1;
}
/* 3.12/3.13 give an implicit for-loop backedge no location; it inherits a
 * line only from a single predecessor. A backward jump entered both by
 * fall-through and by a with-statement suppression exit yet starting its own
 * line is an explicit `continue`; without it the compiler threads the
 * suppression exit straight to the loop header. */
static bool own_line_latches(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 12) && c->view.mode != XXBYTE_PYTHON_MODE(3, 13)) return true;
    size_t latches = 0, count = 0;
    xxbyte_python_position *positions = NULL;
    for (uint32_t pc = 1; pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + pc, *previous = p - 1;
        if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || p->target >= pc
            || c->norm.ops[p->target].id != OP(FOR_ITER) /* a constant-true while latch keeps its header line */
            || (previous->flags & PY_STOP) || (previous->flags & (PY_JUMP | PY_COND)) == PY_JUMP) continue;
        bool entered = false;
        for (uint32_t j = 0; j < c->norm.count && !entered; ++j)
        {
            if (!tick(s, c)) return false;
            /* Only a with-statement suppression exit (POP_EXCEPT, POP_TOP,
             * POP_TOP, jump): a constant-true while gives its latch the
             * header line, so other entries prove nothing. */
            entered = j >= 3 && j != pc && (c->norm.ops[j].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP
                && c->norm.ops[j].target == pc && c->norm.ops[j - 3].id == OP(POP_EXCEPT)
                && c->norm.ops[j - 2].id == OP(POP_TOP) && c->norm.ops[j - 1].id == OP(POP_TOP);
        }
        if (!entered) continue;
        if (!positions)
        {
            if (xxbyte_python_view_positions(&c->view, NULL, 0, &count) != XXBYTE_STATUS_OK || !count
                || count > PY_MAX_OPS * 4u) return false;
            if (count > s->work) { s->work = 0; return false; } /* I13: charge the position decoding */
            s->work -= count;
            positions = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, count * sizeof(*positions));
            size_t again = 0;
            if (!positions || xxbyte_python_view_positions(&c->view, positions, count, &again) != XXBYTE_STATUS_OK
                || again != count) return false;
        }
        int32_t line = position_line(positions, count, p->offset);
        if (line < 0 || line == position_line(positions, count, previous->offset)) continue;
        /* I13: judge each latch by the statement that owns it. A printed
         * continue owning it satisfies it; the loop statement owning it as its
         * implicit backedge means no continue was printed for this loop (an
         * unrelated continue elsewhere must not count). Other owners fall back
         * to the count over the whole tree. */
        const py_stmt *owner = NULL;
        if (c->owners && c->owners[pc] && c->owners[pc] != PY_NO_INDEX)
        {
            owner = find_statement(s, c, c->first, c->owners[pc], 0);
            if (!s->work) return false;
        }
        if (owner && owner->kind == PS_CONTINUE) continue;
        const py_stmt *loop = NULL;
        if (c->owners && c->owners[p->target] && c->owners[p->target] != PY_NO_INDEX)
        {
            loop = find_statement(s, c, c->first, c->owners[p->target], 0);
            if (!s->work) return false;
        }
        size_t own = 1;
        if (loop && loop->kind == PS_FOR && (own = loop_continues(s, c, loop->body, 0)) == SIZE_MAX) return false;
        if ((owner && (owner->kind == PS_FOR || owner->kind == PS_WHILE)) || (loop && loop->kind == PS_FOR && !own))
        {
            py_reason(c->result, p, "backward jump with its own line has no printed continue");
            return false;
        }
        if (!loop || loop->kind != PS_FOR) ++latches;
    }
    if (!latches) return true;
    size_t printed = continues(s, c, c->first, 0);
    if (printed == SIZE_MAX) return false;
    if (printed >= latches) return true;
    py_reason(c->result, NULL, "backward jump with its own line has no printed continue");
    return false;
}
static bool suite(py_source *s, py_code *c, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!tick(s, c) || !constant_statement(s, c, st) || !else_jump(s, c, st) || !with_returns(s, c, st)
            || !root_expression(s, c, st->a) || !root_expression(s, c, st->b)
            || !root_expression(s, c, st->c) || !suite(s, c, st->body, depth + 1)
            || !suite(s, c, st->orelse, depth + 1) || !suite(s, c, st->finalbody, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!tick(s, c) || !root_expression(s, c, h->type) || !root_expression(s, c, h->name)
                || !suite(s, c, h->body, depth + 1)) return false;
    }
    return true;
}
typedef struct local_flow
{
    py_source *s;
    py_code *c;
    uint64_t *in;
    uint8_t *reached, *pending;
    size_t words;
} local_flow;
static bool local_merge(local_flow *f, uint32_t pc, const uint64_t *state)
{
    if (pc >= f->c->norm.count) return false;
    uint32_t block = f->c->block_at[pc];
    if (block >= f->c->block_count) return false;
    bool changed = !f->reached[block];
    uint64_t *dest = f->in + (size_t)block * f->words;
    for (size_t i = 0; i < f->words; ++i)
    {
        if (!tick(f->s, f->c)) return false;
        uint64_t fresh = dest[i] | state[i];
        changed |= fresh != dest[i]; dest[i] = fresh;
    }
    f->reached[block] = 1;
    if (changed) f->pending[block] = 1;
    return true;
}
/* A plain 3.14 fast-local load requires a binding on every incoming path.
 * LOAD_FAST_CHECK establishes that binding on its successful edge. Keep
 * exceptional edges too: a handler can be entered before a protected store.
 * Restoration of a possibly-unbound comprehension local needs a separate
 * transfer and is deliberately left to its existing protocol proof. */
static bool local_loads(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->type_scope || c->type_class || c->genexpr
        || (c->view.metadata.flags & (0x20u | 0x80u | 0x200u)) || !c->view.metadata.fast_count
        || !c->block_count || !c->block_at || !c->block_first) return true;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        if (c->norm.ops[pc].input_restore || c->norm.ops[pc].id == OP(LOAD_FAST_AND_CLEAR)) return true;
    }
    uint32_t count = c->view.metadata.fast_count;
    size_t words = ((size_t)count + 63) / 64;
    if (c->block_count > XDC_GRAPH_MAX_BLOCKS || words > PY_MAX_OPS / 64u
        || c->block_count > SIZE_MAX / sizeof(uint64_t) / words) return false;
    local_flow f = {s, c, NULL, NULL, NULL, words};
    size_t bytes = c->block_count * words * sizeof(uint64_t);
    f.in = (uint64_t *)xdc_arena_alloc(&s->arena, bytes);
    f.reached = (uint8_t *)xdc_arena_alloc(&s->arena, c->block_count);
    f.pending = (uint8_t *)xdc_arena_alloc(&s->arena, c->block_count);
    uint64_t *state = (uint64_t *)xdc_arena_alloc(&s->arena, words * sizeof(uint64_t));
    if (!f.in || !f.reached || !f.pending || !state) return false;
    memset(f.in, 0, bytes); memset(f.reached, 0, c->block_count); memset(f.pending, 0, c->block_count);
    uint32_t parameters = (uint32_t)c->view.metadata.argcount + (uint32_t)c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4u) ? 1u : 0u) + ((c->view.metadata.flags & 8u) ? 1u : 0u);
    if (parameters > count || !c->kinds) return false;
    for (uint32_t local = parameters; local < count; ++local)
    {
        if (!tick(s, c)) return false;
        if ((c->kinds[local] & 32u) && !(c->kinds[local] & 64u)) f.in[local / 64] |= UINT64_C(1) << (local % 64);
    }
    f.reached[0] = f.pending[0] = 1;
    bool more = true;
    while (more)
    {
        more = false;
        for (uint32_t block = 0; block < c->block_count; ++block)
        {
            if (!tick(s, c)) return false; /* I13: charge blocks that are not pending too */
            if (!f.pending[block]) continue;
            f.pending[block] = 0;
            if (!tick(s, c) || words > s->work) return false;
            s->work -= words;
            memcpy(state, f.in + (size_t)block * words, words * sizeof(uint64_t));
            uint32_t first = c->block_first[block];
            uint32_t end = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
            if (first >= end || end > c->norm.count) return false;
            for (uint32_t pc = first; pc < end; ++pc)
            {
                const py_op *p = c->norm.ops + pc;
                if (!tick(s, c)) return false;
                for (size_t e = 0; e < c->exception_count; ++e)
                {
                    if (!tick(s, c)) return false;
                    if (c->exceptions[e].first <= pc && pc < c->exceptions[e].end
                        && !local_merge(&f, c->exceptions[e].target, state)) return false;
                }
                if (p->arg >= count) continue;
                uint64_t bit = UINT64_C(1) << (p->arg % 64);
                if (p->id == OP(LOAD_FAST) && (state[p->arg / 64] & bit))
                {
                    py_reason(c->result, p, "plain fast-local load has an incoming path without its binding");
                    return false;
                }
                if (p->id == OP(STORE_FAST) || p->id == OP(LOAD_FAST_CHECK)) state[p->arg / 64] &= ~bit;
                else if (p->id == OP(DELETE_FAST)) state[p->arg / 64] |= bit;
            }
            const py_op *last = c->norm.ops + end - 1;
            if ((last->flags & PY_JUMP) && !local_merge(&f, last->target, state)) return false;
            if (!(last->flags & PY_STOP) && (!(last->flags & PY_JUMP) || (last->flags & PY_COND))
                && end < c->norm.count && !local_merge(&f, end, state)) return false;
        }
        for (uint32_t block = 0; block < c->block_count; ++block)
        {
            if (!tick(s, c)) return false;
            more |= f.pending[block] != 0;
        }
    }
    return true;
}
static bool shared_assignment_exit(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) && c->view.mode != XXBYTE_PYTHON_MODE(3, 12)) return true;
    for (uint32_t r = 2; r + 3 < c->norm.count; ++r)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + r;
        if (p[-2].id != OP(LOAD_CONST) || p[-1].id != OP(STORE_FAST) || p[0].id != OP(LOAD_CONST)
            || p[1].id != OP(RETURN_VALUE) || p[2].id != OP(LOAD_CONST) || p[3].id != OP(RETURN_VALUE)
            || p[0].arg != p[2].arg) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_NONE) continue;
        unsigned incoming = 0;
        for (uint32_t pc = 0; pc + 2 < r; ++pc)
        {
            if (!tick(s, c)) return false;
            const py_op *jump = c->norm.ops + pc;
            if ((jump->flags & (PY_JUMP | PY_COND)) == PY_JUMP && jump->target == r - 2 && ++incoming == 2)
            {
                py_reason(c->result, p, "shared constant assignment before adjacent implicit returns changes exit cloning");
                return false;
            }
        }
    }
    return true;
}
static bool table_value(py_source *s, py_code *c, size_t *at, uint32_t *value)
{
    uint32_t result = 0;
    for (unsigned count = 0; count < 6; ++count)
    {
        if (!tick(s, c) || *at >= c->view.exception_table_size || result > (UINT32_MAX >> 6)) return false;
        uint8_t byte = c->view.exception_table[(*at)++];
        result = (result << 6) | (byte & 63u);
        if (!(byte & 64u)) { *value = result; return true; }
    }
    return false;
}
static bool loop_return_marker(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->loops || !c->block_at) return true;
    for (uint32_t pc = 1; pc + 2 < c->norm.count; ++pc)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + pc, *previous = p - 1;
        /* Normalization aliases NOT_TAKEN to the next semantic instruction.
         * The raw table must distinguish the two boundaries. */
        uint64_t marker = (uint64_t)previous->offset + previous->raw.size;
        if (p->id != OP(POP_EXCEPT) || !(previous->flags & PY_COND) || marker + 2 != p->offset
            || (p[1].id != OP(LOAD_CONST) && p[1].id != OP(LOAD_SMALL_INT)) || p[2].id != OP(RETURN_VALUE)) continue;
        bool loop = false;
        for (size_t block = 0; block < c->block_count; ++block)
        {
            if (!tick(s, c)) return false;
            loop |= c->loops[block * c->block_count + c->block_at[pc - 1]] != 0;
        }
        /* Handler islands need not be reachable from the normal entry.
         * Their recovered latch still supplies the loop's physical bounds. */
        if (!loop && c->edges)
            for (uint32_t j = pc + 1; j < c->norm.count; ++j)
            {
                if (!tick(s, c)) return false;
                if (c->edges[j].kind == PY_EDGE_LATCH && c->edges[j].target <= pc - 1)
                { loop = true; break; }
            }
        if (!loop) continue;
        for (size_t at = 0; at < c->view.exception_table_size;)
        {
            uint32_t first, length, handler, depth;
            if (!table_value(s, c, &at, &first) || !table_value(s, c, &at, &length)
                || !table_value(s, c, &at, &handler) || !table_value(s, c, &at, &depth)) return false;
            if (first > marker / 2 || marker / 2 - first >= length || handler >= c->norm.units) continue;
            uint32_t index = c->norm.offsets[handler];
            if (index >= c->norm.count || c->norm.count - index < 3) continue;
            const py_op *target = c->norm.ops + index;
            if ((depth & 1u) && target[0].raw.id == OP(COPY) && target[0].arg == 3
                && target[1].id == OP(POP_EXCEPT) && target[2].id == OP(RERAISE))
            {
                py_reason(c->result, c->norm.ops + pc, "handler loop return marker is covered by its exception cleanup");
                return false;
            }
        }
    }
    return true;
}
bool py_r9_tree(py_source *s, py_code *c)
{
    bool ok = c->genexpr
        ? root_expression(s, c, c->gen_clauses) && root_expression(s, c, c->gen_value)
        : suite(s, c, c->first, 0) && root_expression(s, c, c->return_value);
    ok = ok && key_pool(s, c);
    if (ok) ok = shared_assignment_exit(s, c);
    if (ok) ok = local_loads(s, c);
    if (ok) ok = loop_return_marker(s, c);
    if (ok && !c->genexpr) ok = own_line_latches(s, c);
    ok = ok && !c->result->reason[0];
    if (!ok) py_reason(c->result, NULL, "source spelling proof depth/allocation limit");
    return ok;
}
