/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* K91: source spellings of cloned function exits.
 *
 * The compiler copies a small exit block ("return X", or the last store of a
 * statement followed by the return) into every jump that reaches it. Region
 * recovery then sees "if test: A; return X" followed by "B; return X". That
 * spelling is always equivalent, but it generates X (and the names and
 * constants of B) in another order than the statement the compiler saw.
 * When the name/local/constant order proof refuses the recovered spelling,
 * the equivalent spellings below are tried (3.14 only: the 3.10-3.13 order
 * proof does not check constants everywhere and accepted three wrong
 * spellings in the standard library); the unchanged order proof must
 * accept one, and every later proof runs on the respelled tree.
 *
 *   if test: A; return X        if test: A
 *   B; return X            ->   else: B
 *                               return X          (omitted for the implicit None)
 *   if test: T = a              T = a if test else b
 *   else: T = b            ->
 *
 * Every rewrite is a syntactic equivalence: no instruction is transformed and
 * nothing is admitted here. */
#include "xxdecompiler_python_k91.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_flow314.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define K91_UNDO 96u
#define K91_DEPTH 48u
typedef struct k91_undo { py_stmt *st; py_stmt saved; } k91_undo;
typedef struct k91
{
    py_source *s;
    py_code *c;
    k91_undo log[K91_UNDO];
    unsigned count, merges, ternaries;
    py_stmt *made[K91_UNDO];
    unsigned made_count;
    bool failed;
    bool none_exit; /* A merge removed a "return None" (the printed suite reaches an implicit or shared None exit). */
} k91;
static bool tick(k91 *k)
{
    if (!k->s->work) { k->failed = true; return false; }
    --k->s->work;
    return true;
}
static bool touch(k91 *k, py_stmt *st)
{
    for (unsigned i = 0; i < k->count; i++) if (k->log[i].st == st) return true;
    if (k->count == K91_UNDO) { k->failed = true; return false; }
    k->log[k->count].st = st;
    k->log[k->count++].saved = *st;
    return true;
}
static void undo(k91 *k)
{
    for (unsigned i = k->count; i; i--) *k->log[i - 1].st = k->log[i - 1].saved;
    k->count = k->merges = k->ternaries = k->made_count = 0;
    k->none_exit = false;
}
static bool none_value(py_source *s, const py_expr *e)
{
    xxbyte_python_object_desc d;
    if (!e) return true;
    if (e->kind == PE_NAME) return e->text && (e->flags & 1) && !strcmp(e->text, "None");
    return e->kind == PE_CONST && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
/* Structural identity of two printed expressions. Scopes, comprehensions and
 * every node with clause or type data never compare equal. */
static bool same_expr(k91 *k, const py_expr *a, const py_expr *b, unsigned depth)
{
    if (!a || !b) return a == b;
    if (depth > K91_DEPTH || !tick(k)) return false;
    if (a->kind != b->kind || a->flags != b->flags || a->arg != b->arg || a->count != b->count || a->object != b->object
        || a->clauses || b->clauses || a->type_params || b->type_params || a->deferred_annotations || b->deferred_annotations
        || a->code != b->code || (a->text == NULL) != (b->text == NULL) || (a->text && strcmp(a->text, b->text))
        || (a->items == NULL) != (b->items == NULL)) return false;
    switch (a->kind)
    {
    case PE_FUNCTION: case PE_CLASS: case PE_BUILD_CLASS: case PE_CLOSURE: case PE_GENEXPR: case PE_GEN_FOR: case PE_GEN_IF:
    case PE_GEN_INPUT: case PE_COMPREHENSION: case PE_PATTERN: case PE_TYPE_PARAM: case PE_TYPE_ALIAS: case PE_GENERIC_BASE:
    case PE_TYPE_DEFAULT: case PE_CLASSDICT: case PE_TEMPLATE: case PE_INTERPOLATION: case PE_ANNOTATION: case PE_FOLDED314:
    case PE_RENDERED: case PE_WALRUS: case PE_YIELD: case PE_YIELD_FROM: case PE_AWAIT: case PE_ITERATOR: case PE_IMPORT:
    case PE_IMPORT_FROM: case PE_NULL: case PE_ASSERT_ERROR:
        return false;
    default:
        break;
    }
    if (!same_expr(k, a->a, b->a, depth + 1) || !same_expr(k, a->b, b->b, depth + 1) || !same_expr(k, a->c, b->c, depth + 1))
        return false;
    if (a->items)
        for (size_t i = 0; i < a->count; i++) if (!same_expr(k, a->items[i], b->items[i], depth + 1)) return false;
    return true;
}
static bool same_value(k91 *k, const py_expr *a, const py_expr *b)
{
    bool an = none_value(k->s, a), bn = none_value(k->s, b);
    if (an || bn) return an && bn;
    return same_expr(k, a, b, 0);
}
static py_stmt *last_of(py_stmt *st, py_stmt **prev)
{
    *prev = NULL;
    while (st->next) *prev = st, st = st->next;
    return st;
}
/* No path of the suite reaches its end. */
static bool terminal(const py_stmt *st, unsigned depth)
{
    if (!st || depth > K91_DEPTH) return false;
    while (st->next) st = st->next;
    if (st->kind == PS_RETURN || st->kind == PS_RAISE) return true;
    return st->kind == PS_IF && st->orelse && terminal(st->body, depth + 1) && terminal(st->orelse, depth + 1);
}
/* follow: the value returned when control reaches the end of the suite
 * (follow_none: the implicit None of the function end). */
static void merge(k91 *k, py_stmt *st, const py_expr *follow, unsigned depth)
{
    if (depth > K91_DEPTH) { k->failed = true; return; }
    for (; st && !k->failed; st = st->next)
    {
        if (!tick(k)) return;
        if (st->kind != PS_IF || !st->body) continue;
        py_stmt *body_prev, *body_last = last_of(st->body, &body_prev);
        if (st->orelse)
        {
            /* An existing if/else that ends the suite: both arms keep the
             * follow value; with one final return after it, that value. */
            if (!st->next) { merge(k, st->body, follow, depth + 1); merge(k, st->orelse, follow, depth + 1); }
            else if (!st->next->next && st->next->kind == PS_RETURN)
            {
                merge(k, st->body, st->next->a, depth + 1);
                merge(k, st->orelse, st->next->a, depth + 1);
            }
            continue;
        }
        if (!st->next || !body_prev || body_last->kind != PS_RETURN) continue;
        py_stmt *tail = st->next, *tail_prev, *tail_last = last_of(tail, &tail_prev);
        const py_expr *value = body_last->a;
        if (tail_last->kind == PS_RETURN && same_value(k, value, tail_last->a))
        {
            bool drop = same_value(k, value, follow);
            if (drop && none_value(k->s, value)) k->none_exit = true;
            if (!touch(k, st) || !touch(k, body_prev) || (tail_prev && !touch(k, tail_prev))) return;
            body_prev->next = NULL;
            if (tail_prev)
            {
                tail_prev->next = NULL;
                st->orelse = tail;
            }
            st->next = drop ? NULL : tail_last;
            ++k->merges;
            if (k->made_count < K91_UNDO) k->made[k->made_count++] = st;
            merge(k, st->body, value, depth + 1);
            merge(k, st->orelse, value, depth + 1);
            return;
        }
        if (same_value(k, value, follow) && !k->failed)
        {
            /* The tail raises, returns elsewhere, or reaches the same end. */
            if (none_value(k->s, value)) k->none_exit = true;
            if (!touch(k, st) || !touch(k, body_prev)) return;
            body_prev->next = NULL;
            st->orelse = tail;
            st->next = NULL;
            ++k->merges;
            if (k->made_count < K91_UNDO) k->made[k->made_count++] = st;
            merge(k, st->body, follow, depth + 1);
            merge(k, st->orelse, follow, depth + 1);
            return;
        }
    }
}
/* "if test: T = a" / "else: T = b" made by merge: one conditional value. */
static void ternaries(k91 *k)
{
    for (unsigned i = k->made_count; i && !k->failed; i--)
    {
        py_stmt *st = k->made[i - 1], *a = st->body, *b = st->orelse;
        if (st->kind != PS_IF || !a || !b || a->next || b->next || a->kind != PS_ASSIGN || b->kind != PS_ASSIGN
            || a->flags != b->flags || a->c || b->c || !a->a || !a->b || !b->b || a->body || b->body
            || a->b->kind == PE_WALRUS || b->b->kind == PE_WALRUS
            || (a->b->kind == PE_BINARY && (a->b->flags & PY_INPLACE)) || (b->b->kind == PE_BINARY && (b->b->flags & PY_INPLACE))
            || a->b->kind == PE_UNPACK || b->b->kind == PE_UNPACK || a->b->kind == PE_FUNCTION || b->b->kind == PE_FUNCTION
            || a->b->kind == PE_CLASS || b->b->kind == PE_CLASS || a->b->kind == PE_IMPORT || b->b->kind == PE_IMPORT
            || a->b->kind == PE_IMPORT_FROM || b->b->kind == PE_IMPORT_FROM
            || !same_expr(k, a->a, b->a, 0)) continue;
        py_expr *value = py_new_expr(k->s, PE_CONDITIONAL);
        if (!value || !touch(k, st)) { k->failed = true; return; }
        value->a = st->a;
        value->b = a->b;
        value->c = b->b;
        value->first_op = st->a->first_op;
        py_stmt *next = st->next;
        uint32_t identity = st->identity;
        *st = *a;
        st->b = value;
        st->next = next;
        st->identity = identity;
        ++k->ternaries;
    }
}
/* A removed "return None" is printed as the end of a suite. Without a line
 * of its own that exit is copied by the 3.14 compiler into every jump that
 * reaches it (and the fall-through keeps the original), so each
 * "LOAD_CONST None; RETURN_VALUE" exit of compiled code has one predecessor.
 * Two predecessors (two jumps, or a jump and the fall-through) are a layout
 * the printed suites do not generate: the merges are refused. */
static bool shared_none_exit(k91 *k)
{
    const py_op *ops = k->c->norm.ops;
    size_t n = k->c->norm.count;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    uint8_t *preds = n ? (uint8_t *)xdc_arena_alloc(&k->s->arena, n) : NULL;
    if (!preds) return n != 0;
    memset(preds, 0, n);
    /* Work is charged per jump and per candidate exit only. */
    for (size_t j = 0; j < n; j++)
        if ((ops[j].flags & PY_JUMP) && !(ops[j].flags & PY_SETUP))
        {
            if (!tick(k)) return true;
            if (ops[j].target < n && preds[ops[j].target] < 2) ++preds[ops[j].target];
        }
    for (size_t i = 0; i + 1 < n; i++)
    {
        if (ops[i].id != OP(LOAD_CONST) || ops[i + 1].id != OP(RETURN_VALUE)) continue;
        if (!tick(k)) return true;
        unsigned count = preds[i] + (i && !(ops[i - 1].flags & PY_STOP) && (ops[i - 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP ? 1u : 0u);
        if (count < 2) continue;
        if (xxbyte_python_object_child(k->s->file, k->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[i].arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(k->s->file, object, &d) != XXBYTE_STATUS_OK || d.kind == XXBYTE_PYTHON_OBJECT_NONE) return true;
    }
    return false;
}
static bool proven(k91 *k)
{
    xxdecompiler_unit_code_result saved = *k->c->result;
    bool ok = !k->failed && !(k->none_exit && shared_none_exit(k)) && py_scope_order(k->s, k->c);
    *k->c->result = saved;
    return ok;
}
bool py_k91_tails(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->class_body || c == s->codes + s->root || !c->first) return false;
    if (c->view.metadata.flags & 0x200u) return false;
    k91 *k = (k91 *)xdc_arena_alloc(&s->arena, sizeof(*k));
    if (!k) return false;
    memset(k, 0, sizeof(*k));
    k->s = s;
    k->c = c;
    /* 0: merges; 1: merges and conditional values. */
    for (unsigned variant = 0; variant < 2 && !k->failed; variant++)
    {
        merge(k, c->first, NULL, 0);
        if (variant == 1) ternaries(k);
        if ((variant == 0 ? k->merges != 0 : k->ternaries != 0) && proven(k))
        {
            c->last = NULL;
            for (py_stmt *x = c->first; x; x = x->next) c->last = x;
            return true;
        }
        undo(k);
    }
    undo(k);
    return false;
}
/* "while 1:" generates the constant 1 (kept only as slot zero) where
 * "while True:" generates True. Both loops are the same instructions. */
#define K91_LOOPS 16u
typedef struct k91_loops { py_stmt *st[K91_LOOPS]; py_expr *test[K91_LOOPS]; unsigned count; bool failed; } k91_loops;
static void while_ones(py_source *s, k91_loops *l, py_stmt *st, unsigned depth)
{
    if (depth > K91_DEPTH) { l->failed = true; return; }
    for (; st && !l->failed; st = st->next)
    {
        if (!s->work) { l->failed = true; return; }
        --s->work;
        if (st->kind == PS_WHILE && st->a && st->a->kind == PE_NAME && (st->a->flags & 1) && st->a->text && !strcmp(st->a->text, "True"))
        {
            py_expr *one = l->count < K91_LOOPS ? py_new_expr(s, PE_SMALL_INT) : NULL;
            if (!one) { l->failed = true; return; }
            one->arg = 1;
            one->first_op = st->a->first_op;
            l->st[l->count] = st;
            l->test[l->count++] = st->a;
            st->a = one;
        }
        while_ones(s, l, st->body, depth + 1);
        while_ones(s, l, st->orelse, depth + 1);
        while_ones(s, l, st->finalbody, depth + 1);
        for (py_handler *h = st->handlers; h && !l->failed; h = h->next) while_ones(s, l, h->body, depth + 1);
    }
}
bool py_k91_order(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->result->reason[0] || !s->work || s->arena.status != XXDECOMPILER_OK
        || s->k91_folds) return false;
    xxdecompiler_unit_code_result saved = *c->result;
    k91_loops *loops = (k91_loops *)xdc_arena_alloc(&s->arena, sizeof(*loops));
    if (!loops) return false;
    memset(loops, 0, sizeof(*loops));
    s->k91_folds = true;
    bool ok = false;
    for (unsigned ones = 0; ones < 2 && !ok; ones++)
    {
        if (ones)
        {
            while_ones(s, loops, c->first, 0);
            if (!loops->count || loops->failed) break;
        }
        *c->result = saved;
        ok = py_scope_order(s, c);
        if (!ok)
        {
            *c->result = saved;
            ok = py_k91_tails(s, c);
        }
    }
    if (!ok) for (unsigned i = loops->count; i; i--) loops->st[i - 1]->a = loops->test[i - 1];
    s->k91_folds = false;
    if (!ok) *c->result = saved;
    return ok;
}
/* 3.14 borrow flags of a conditional return.
 *
 * "return a if t else b" keeps the join block of the conditional: the else
 * value is loaded in the block before it, so a bare local there stays a
 * strong LOAD_FAST. "if t: return a" / "return b" are the same instructions
 * with LOAD_FAST_BORROW. When the borrow model refuses the two statements
 * and the else value is such a strong load between two RETURN_VALUE
 * instructions, the conditional spelling is tried: the join is recorded
 * exactly as py_plain_value_tail records it, and the unchanged table and
 * borrow proofs decide. */
static void returns(k91 *k, py_stmt *st, unsigned depth)
{
    const py_op *ops = k->c->norm.ops;
    if (depth > K91_DEPTH) { k->failed = true; return; }
    for (; st && !k->failed; st = st->next)
    {
        if (!tick(k)) return;
        returns(k, st->body, depth + 1);
        returns(k, st->orelse, depth + 1);
        returns(k, st->finalbody, depth + 1);
        for (py_handler *h = st->handlers; h && !k->failed; h = h->next) returns(k, h->body, depth + 1);
        py_stmt *tail = st->next, *body = st->body;
        if (st->kind != PS_IF || st->orelse || !tail || tail->next || tail->kind != PS_RETURN || !tail->a
            || !body || body->next || body->kind != PS_RETURN || !body->a || !st->a) continue;
        const py_expr *b = tail->a;
        uint32_t load = b->first_op;
        if (b->kind != PE_NAME || !(b->flags & 0x200) || load == 0 || k->c->norm.count < 2 || load >= k->c->norm.count - 1
            || ops[load].id != OP(LOAD_FAST) || ops[load].raw.id != OP(LOAD_FAST) || ops[load].arg != b->arg
            || ops[load + 1].id != OP(RETURN_VALUE) || ops[load - 1].id != OP(RETURN_VALUE)) continue;
        py_expr *value = py_new_expr(k->s, PE_CONDITIONAL);
        if (!value || !touch(k, st)) { k->failed = true; return; }
        value->a = st->a;
        value->b = body->a;
        value->c = tail->a;
        value->first_op = st->a->first_op;
        if (!py314_value_join_record(k->s, k->c, value, load - 1, load + 1, 1)) { k->failed = true; return; }
        st->kind = PS_RETURN;
        st->a = value;
        st->body = NULL;
        st->next = NULL;
        ++k->ternaries;
        return; /* The suite ended here. */
    }
}
/* 3.14 line layout of an inlined comprehension.
 *
 * "STORE_FAST target" and the local load that follows it form one
 * STORE_FAST_LOAD_FAST when both are on one source line. Two separate
 * instructions therefore prove a line break between the for clause and the
 * next read: before the following clause (a filter or a nested for), or,
 * when the element is read next, between the element and the first clause.
 * The clause is printed on a new line; the borrow model gives it a line
 * group and proves every superinstruction and flag of that layout. */
#define K91_BREAKS 32u
typedef struct k91_layout
{
    py_comp_clause *clause[K91_BREAKS];
    uint32_t stores[K91_BREAKS];
    unsigned count, store_count;
    bool failed;
} k91_layout;
static bool has_load(k91 *k, const py_expr *e, uint32_t pc, unsigned depth)
{
    if (!e || depth > K91_DEPTH || !tick(k)) return false;
    if (e->kind == PE_NAME && (e->flags & 0x200) && e->first_op == pc) return true;
    if (has_load(k, e->a, pc, depth + 1) || has_load(k, e->b, pc, depth + 1) || has_load(k, e->c, pc, depth + 1)) return true;
    if (e->items)
        for (size_t i = 0; i < e->count; i++) if (has_load(k, e->items[i], pc, depth + 1)) return true;
    for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
        if (has_load(k, cl->target, pc, depth + 1) || has_load(k, cl->value, pc, depth + 1)) return true;
    return false;
}
static void layout_break(k91 *k, k91_layout *l, py_comp_clause *cl, const py_expr *target, uint32_t store)
{
    py_k91_break *b = (py_k91_break *)xdc_arena_alloc(&k->s->arena, sizeof(*b));
    if (!b || (l->count == K91_BREAKS && !cl->line_break)) { l->failed = true; return; }
    if (!cl->line_break)
    {
        l->clause[l->count++] = cl;
        cl->line_break = true;
    }
    b->next = k->c->release314->k91_breaks;
    b->store = store;
    b->identity = target->identity;
    k->c->release314->k91_breaks = b;
}
static void layout_expr(k91 *k, k91_layout *l, py_expr *e, unsigned depth)
{
    const py_op *ops = k->c->norm.ops;
    if (!e || l->failed) return;
    if (depth > K91_DEPTH || !tick(k)) { l->failed = true; return; }
    if (e->kind == PE_FUNCTION || e->kind == PE_CLASS || e->kind == PE_GENEXPR || e->kind == PE_ANNOTATION) return;
    if (e->kind == PE_COMPREHENSION && !(e->flags & 1u) && !(e->flags & 4u))
        for (py_comp_clause *cl = e->clauses; cl && !l->failed; cl = cl->next)
        {
            const py_expr *target = cl->target && cl->target->kind == PE_UNPACK ? cl->target->a : cl->target;
            if (cl->filter || cl->asynchronous || !target || target->kind != PE_NAME || !(target->flags & 0x200)) continue;
            /* Each unfused store directly after a FOR_ITER whose next read is in this comprehension. */
            for (unsigned n = 0; n < l->store_count && !l->failed; n++)
            {
                uint32_t store = l->stores[n];
                if (ops[store].arg != target->arg) continue;
                if (cl->next && has_load(k, cl->next->value, store + 1, 0)) layout_break(k, l, cl->next, target, store);
                else if (has_load(k, e->a, store + 1, 0) || has_load(k, e->b, store + 1, 0))
                    layout_break(k, l, e->clauses, target, store); /* Every clause moves below the element. */
            }
        }
    layout_expr(k, l, e->a, depth + 1);
    layout_expr(k, l, e->b, depth + 1);
    layout_expr(k, l, e->c, depth + 1);
    if (e->items)
        for (size_t i = 0; i < e->count; i++) layout_expr(k, l, e->items[i], depth + 1);
    for (py_comp_clause *cl = e->clauses; cl && !l->failed; cl = cl->next)
    {
        layout_expr(k, l, cl->target, depth + 1);
        layout_expr(k, l, cl->value, depth + 1);
    }
}
static void layout_suite(k91 *k, k91_layout *l, py_stmt *st, unsigned depth)
{
    if (depth > K91_DEPTH) { l->failed = true; return; }
    for (; st && !l->failed; st = st->next)
    {
        if (!tick(k)) { l->failed = true; return; }
        layout_expr(k, l, st->a, 0);
        layout_expr(k, l, st->b, 0);
        layout_expr(k, l, st->c, 0);
        layout_suite(k, l, st->body, depth + 1);
        layout_suite(k, l, st->orelse, depth + 1);
        layout_suite(k, l, st->finalbody, depth + 1);
        for (py_handler *h = st->handlers; h && !l->failed; h = h->next)
        {
            layout_expr(k, l, h->type, 0);
            layout_suite(k, l, h->body, depth + 1);
        }
    }
}
bool py_k91_borrow_check(py_source *s, py_code *c, bool single_line)
{
    if (py314_borrow_check(s, c, single_line)) return true;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || single_line || c->class_body || c == s->codes + s->root || !c->first
        || !c->release314 || !s->work || s->arena.status != XXDECOMPILER_OK) return false;
    xxdecompiler_unit_code_result failure = *c->result;
    k91 *k = (k91 *)xdc_arena_alloc(&s->arena, sizeof(*k));
    k91_layout *layout = (k91_layout *)xdc_arena_alloc(&s->arena, sizeof(*layout));
    if (!k || !layout) return false;
    memset(k, 0, sizeof(*k));
    memset(layout, 0, sizeof(*layout));
    k->s = s;
    k->c = c;
    struct py314_value_join *joins = c->release314->value_joins;
    size_t join_count = c->release314->value_join_count;
    bool lines = c->release314->layout_lines;
    /* Inner suites first: an elif chain of returns nests its conditionals. */
    for (unsigned round = 0; round < 8 && !k->failed; round++)
    {
        unsigned before = k->ternaries;
        returns(k, c->first, 0);
        if (before == k->ternaries) break;
    }
    for (uint32_t i = 1; i + 1 < c->norm.count && !k->failed; i++)
    {
        const py_op *p = c->norm.ops + i;
        if (!tick(k)) break;
        if (p->id != OP(STORE_FAST) || p->raw.id != OP(STORE_FAST) || p[-1].id != OP(FOR_ITER) || p[1].id != OP(LOAD_FAST)
            || p->arg >= 16 || p[1].arg >= 16 || p[1].offset == p->offset) continue;
        if (layout->store_count == K91_BREAKS) { layout->store_count = 0; break; }
        layout->stores[layout->store_count++] = i;
    }
    if (!k->failed && layout->store_count) layout_suite(k, layout, c->first, 0);
    bool ok = false;
    if ((k->ternaries || layout->count) && !k->failed && !layout->failed)
    {
        c->result->reason[0] = 0;
        c->last = NULL;
        for (py_stmt *x = c->first; x; x = x->next) c->last = x;
        bool positions = true;
        if (layout->count && !c->release314->positions)
        {
            /* The line-wise model reads instruction positions (as py314_line_prepare loads them). */
            size_t count = 0;
            positions = xxbyte_python_view_positions(&c->view, NULL, 0, &count) == XXBYTE_STATUS_OK && count && count <= 32768u;
            if (positions)
            {
                c->release314->positions = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, count * sizeof(xxbyte_python_position));
                positions = c->release314->positions && xxbyte_python_view_positions(&c->view, c->release314->positions, count,
                    &c->release314->position_count) == XXBYTE_STATUS_OK && c->release314->position_count == count;
                if (!positions) c->release314->positions = NULL, c->release314->position_count = 0;
            }
        }
        if (layout->count && positions) c->release314->layout_lines = true;
        ok = positions && py_scope_order(s, c) && !c->result->reason[0] && py314_borrow_check(s, c, false);
    }
    if (!ok)
    {
        undo(k);
        for (unsigned i = layout->count; i; i--) layout->clause[i - 1]->line_break = false;
        c->release314->k91_breaks = NULL;
        c->release314->layout_lines = lines;
        c->release314->value_joins = joins;
        c->release314->value_join_count = join_count;
        c->last = NULL;
        for (py_stmt *x = c->first; x; x = x->next) c->last = x;
        *c->result = failure;
    }
    return ok;
}
/* 3.14 copies an exit block of at most four instructions into the jump that
 * reaches it, before constants are folded and before LOAD_GLOBAL absorbs its
 * PUSH_NULL. Such a continuation of a try statement is part of the protected
 * suite's last block: the borrow pass visits it. True when the operations
 * from first to the next return or raise form such a block outside every
 * protected range. */
bool py_k91_small_exit(py_source *s, const py_code *c, uint32_t first)
{
    uint32_t count = 0;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return false;
    /* Inside another protected block the exit also pops that block. */
    for (size_t j = 0; j < c->exception_count; j++)
    {
        if (!s->work) return false;
        --s->work;
        if (first >= c->exceptions[j].first && first < c->exceptions[j].end) return false;
    }
    for (uint32_t i = first; i < c->norm.count; i++)
    {
        const py_op *p = c->norm.ops + i;
        if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) || p->id == OP(NOP) || p->id == OP(NOT_TAKEN)) return false;
        if (p->id == OP(LOAD_CONST))
        {
            /* A folded container, negation or operation was several instructions. */
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!s->work) return false;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || d.kind == XXBYTE_PYTHON_OBJECT_SLICE
                || d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || py314_negative(s, object)
                || (c->late_constants && p->arg < c->view.metadata.const_count && c->late_constants[p->arg])) return false;
        }
        count += p->id == OP(LOAD_GLOBAL) && (p->raw_arg & 1) ? 2u : 1u;
        if (count > 4) return false;
        if (p->id == OP(RETURN_VALUE) || p->id == OP(RAISE_VARARGS)) return true;
        if (p->flags & PY_STOP) return false;
    }
    return false;
}
/* The local loads of a closure tuple belong to the function expression that
 * follows them, not to the statement before. */
void py_k91_closure_groups(const py_code *c, const uint8_t *load, uint32_t *group, size_t n)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return;
    for (size_t i = 0; i < n; i++)
    {
        if (group[i] || !load[i]) continue;
        size_t j = i;
        while (j < n && load[j] && !group[j]) j++;
        if (j < n && c->norm.ops[j].id == OP(BUILD_TUPLE) && c->norm.ops[j].arg == j - i)
        {
            uint32_t found = 0;
            bool function = false;
            for (size_t k = j + 1; k < n && k < j + 8 && !found; k++)
            {
                if (c->norm.ops[k].flags & (PY_JUMP | PY_COND | PY_STOP)) break;
                function |= c->norm.ops[k].id == OP(MAKE_FUNCTION);
                if (function) found = group[k];
            }
            if (found) for (size_t k = i; k < j; k++) group[k] = found;
        }
        i = j;
    }
}
/* 3.14: the None sent into an awaitable or subiterator is loaded by an
 * instruction the suspension protocol hides. It is a use of that pool slot. */
bool py_k91_suspension_none(const py_code *c, const py_op *op)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || op < c->norm.ops) return false;
    size_t pc = (size_t)(op - c->norm.ops);
    if (pc == 0 || pc + 1 >= c->norm.count || op->id != OP(NOP) || !(op->flags & PY_GEN_SKIP) || op->raw.id != OP(LOAD_CONST)) return false;
    return op[1].raw.id == OP(SEND) && (op[-1].raw.id == OP(GET_AWAITABLE) || op[-1].raw.id == OP(GET_YIELD_FROM_ITER)
        || op[-1].raw.id == OP(GET_ANEXT));
}
/* 3.14 generators and coroutines: the only exception entries are the wrapper
 * (to the final CALL_INTRINSIC_1 3 / RERAISE 1, with lasti, at depth zero)
 * and the cleanup-throw entries of suspension protocols. Such a body has no
 * source-level protection. */
bool py_k91_generator_wrapper(const py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->norm.generator) return false;
    /* The generator normalizer claimed the wrapper and every suspension entry. */
    if (!c->exception_count) return true;
    if (c->exception_count > 1024 || !c->exceptions || c->norm.count < 4) return false;
    uint32_t handler = (uint32_t)c->norm.count - 2;
    const py_op *ops = c->norm.ops;
    if (ops[handler].raw.id != OP(CALL_INTRINSIC_1) || ops[handler].raw_arg != 3 || ops[handler + 1].raw.id != OP(RERAISE)
        || ops[handler + 1].raw_arg != 1) return false;
    bool wrapper = false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *x = c->exceptions + i;
        if (x->target >= c->norm.count || x->first >= x->end || x->end > c->norm.count) return false;
        if (x->target == handler)
        {
            if (!x->lasti || x->depth || x->end > handler) return false;
            wrapper = true;
        }
        else if (ops[x->target].raw.id != OP(CLEANUP_THROW)) return false;
    }
    return wrapper;
}
/* The loop from first to its latch lies in one wrapper entry: no instruction
 * of it is outside the wrapper or in a line-dependent gap. */
bool py_k91_generator_loop(const py_code *c, uint32_t first, uint32_t latch)
{
    if (!py_k91_generator_wrapper(c) || first > latch || latch >= c->norm.count) return false;
    if (!c->exception_count) return true;
    uint32_t handler = (uint32_t)c->norm.count - 2;
    for (uint32_t pc = first; pc <= latch; pc++)
    {
        bool covered = false;
        for (size_t i = 0; i < c->exception_count && !covered; i++)
        {
            const py_exception *x = c->exceptions + i;
            covered = pc >= x->first && pc < x->end && (x->target == handler || c->norm.ops[x->target].raw.id == OP(CLEANUP_THROW));
        }
        if (!covered) return false;
    }
    return true;
}
