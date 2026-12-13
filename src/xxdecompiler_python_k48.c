/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_k99.h" /* K99 */
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_tables.h"
#include "xxdecompiler_python_flow314.h"
#include <string.h>

#define K48_SUITE_CAP 4096u
#define K48_LOG_CAP 4096u
#define K48_DEPTH 64u

/* Every rewritten statement is saved first, so a declined retry restores the
 * established tree exactly. */
typedef struct k48_saved { py_stmt *st; py_stmt copy; } k48_saved;
typedef struct k48_rewrite
{
    py_source *s;
    const py_code *c;
    k48_saved *log;
    size_t used;
    bool failed;
    unsigned changes;
} k48_rewrite;

static bool save(k48_rewrite *r, py_stmt *st)
{
    if (r->used == K48_LOG_CAP) { r->failed = true; return false; }
    r->log[r->used].st = st;
    r->log[r->used++].copy = *st;
    return true;
}
static bool charge(k48_rewrite *r)
{
    if (!r->s->work) { r->failed = true; return false; }
    --r->s->work;
    return true;
}

/* Structural identity of two recovered expressions. Definitions, closures,
 * comprehensions and other expressions that own code objects or clauses are
 * never treated as equal (each copy would own its own creation site). */
static bool same_expr(k48_rewrite *r, const py_expr *a, const py_expr *b, unsigned depth)
{
    if (a == b) return !a || !(a->flags & PY_TABLE_FOLD);
    if (!a || !b || depth >= K48_DEPTH || !charge(r)) return false;
    /* A table-order fold stands for compiler allocation history, not for
     * source that a copy can share. */
    if ((a->flags | b->flags) & PY_TABLE_FOLD) return false;
    if (a->kind != b->kind || a->flags != b->flags || a->arg != b->arg || a->object != b->object
        || a->count != b->count || a->code != b->code || a->clauses || b->clauses || a->type_params || b->type_params
        || a->deferred_annotations || b->deferred_annotations || a->layout_break != b->layout_break
        || a->layout_defaults != b->layout_defaults || a->layout_annotations != b->layout_annotations) return false;
    switch (a->kind)
    {
    case PE_FUNCTION: case PE_CLASS: case PE_BUILD_CLASS: case PE_CLOSURE: case PE_COMPREHENSION:
    case PE_GENEXPR: case PE_GEN_INPUT: case PE_GEN_FOR: case PE_GEN_IF: case PE_TYPE_PARAM:
    case PE_TYPE_ALIAS: case PE_GENERIC_BASE: case PE_TYPE_DEFAULT: case PE_ANNOTATION: case PE_FOLDED314:
    case PE_TEMPLATE: case PE_INTERPOLATION: case PE_PATTERN: case PE_RENDERED: case PE_YIELD:
    case PE_YIELD_FROM: case PE_AWAIT: case PE_WALRUS: case PE_ITERATOR:
        return false;
    default:
        break;
    }
    if ((a->text == NULL) != (b->text == NULL) || (a->text && strcmp(a->text, b->text))) return false;
    if (a->count && (!a->items || !b->items)) return false;
    for (size_t i = 0; i < a->count; i++)
        if (!same_expr(r, a->items[i], b->items[i], depth + 1)) return false;
    return same_expr(r, a->a, b->a, depth + 1) && same_expr(r, a->b, b->b, depth + 1)
        && same_expr(r, a->c, b->c, depth + 1);
}
/* Only simple statements belong to a copied tail. */
static bool same_stmt(k48_rewrite *r, const py_stmt *a, const py_stmt *b)
{
    if (!charge(r) || a->kind != b->kind || a->flags != b->flags || a->body || b->body || a->orelse || b->orelse
        || a->finalbody || b->finalbody || a->handlers || b->handlers) return false;
    if (a->kind != PS_EXPR && a->kind != PS_ASSIGN && a->kind != PS_RETURN && a->kind != PS_RAISE
        && a->kind != PS_DELETE) return false;
    return same_expr(r, a->a, b->a, 0) && same_expr(r, a->b, b->b, 0) && same_expr(r, a->c, b->c, 0);
}
static bool none_return(py_source *s, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    return st->kind == PS_RETURN && (!st->a || (st->a->kind == PE_NAME && st->a->text && !strcmp(st->a->text, "None"))
        || (st->a->kind == PE_CONST && xxbyte_python_object_info(s->file, st->a->object, &d) == XXBYTE_STATUS_OK
            && d.kind == XXBYTE_PYTHON_OBJECT_NONE));
}
static bool terminal_stmt(const py_stmt *st)
{
    return st->kind == PS_RETURN || st->kind == PS_RAISE;
}
/* Collect a suite into an arena array; NULL on the suite cap or no memory. */
static py_stmt **collect(k48_rewrite *r, py_stmt *first, size_t *count)
{
    size_t n = 0;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!charge(r)) return NULL;
        if (++n > K48_SUITE_CAP) { r->failed = true; return NULL; }
    }
    *count = n;
    py_stmt **items = (py_stmt **)xdc_arena_alloc(&r->s->arena, (n ? n : 1) * sizeof(*items));
    if (!items) { r->failed = true; return NULL; }
    n = 0;
    for (py_stmt *st = first; st; st = st->next) items[n++] = st;
    return items;
}
/* Length of the identical terminal suffix of two suites (each keeps at least
 * one statement in front of it). */
static size_t common_tail(k48_rewrite *r, py_stmt **a, size_t na, py_stmt **b, size_t nb, bool whole_b)
{
    size_t k = 0;
    while (k + 1 < na && (whole_b ? k < nb : k + 1 < nb) && same_stmt(r, a[na - 1 - k], b[nb - 1 - k])) ++k;
    if (!k || !terminal_stmt(a[na - 1])) return 0;
    return k;
}
static bool simple_target(const py_expr *e)
{
    return e && (e->kind == PE_NAME || e->kind == PE_ATTR || e->kind == PE_SUB);
}
static bool plain_assign(const py_stmt *st)
{
    return st && st->kind == PS_ASSIGN && !st->next && !st->flags && !st->c && !st->body && !st->orelse
        && simple_target(st->a) && st->b && st->b->kind != PE_WALRUS
        && !(st->b->kind == PE_BINARY && (st->b->flags & PY_INPLACE));
}
/* The compiler copies a jumped-to exit block only when it has at most four
 * instructions (MAX_COPY_SIZE in CPython 3.10-3.13). A copied tail is
 * measured by the instructions its recovered statements own. */
#define K48_COPY_SIZE 4u
#define K48_IDS 256u
typedef struct k48_ids { uint32_t items[K48_IDS]; size_t count; } k48_ids;
static bool add_id(k48_rewrite *r, k48_ids *ids, uint32_t id)
{
    if (ids->count == K48_IDS) { r->failed = true; return false; }
    ids->items[ids->count++] = id;
    return true;
}
static bool expr_ids(k48_rewrite *r, k48_ids *ids, const py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth >= K48_DEPTH || !charge(r) || !add_id(r, ids, e->identity)) return false;
    for (size_t i = 0; i < e->count; i++)
        if (e->items && !expr_ids(r, ids, e->items[i], depth + 1)) return false;
    return expr_ids(r, ids, e->a, depth + 1) && expr_ids(r, ids, e->b, depth + 1) && expr_ids(r, ids, e->c, depth + 1);
}
static bool member(const k48_ids *ids, uint32_t id)
{
    for (size_t i = 0; i < ids->count; i++)
        if (ids->items[i] == id) return true;
    return false;
}
/* Length of the contiguous run of instructions owned by `ids` that ends just
 * before `limit` (or, with limit == UINT32_MAX, at the last owned
 * instruction); *start receives its first instruction. */
static size_t run(k48_rewrite *r, const k48_ids *ids, uint32_t limit, uint32_t *start)
{
    uint32_t pc = limit == UINT32_MAX ? (uint32_t)r->c->norm.count : limit;
    if (limit == UINT32_MAX)
        while (pc && !member(ids, r->c->owners[pc - 1]))
        {
            if (!charge(r)) return 0;
            --pc;
        }
    size_t n = 0;
    while (pc && member(ids, r->c->owners[pc - 1]))
    {
        if (!charge(r)) return 0;
        --pc;
        /* A RETURN_CONST is one compiler instruction, normalized as two. */
        const py_op *op = r->c->norm.ops + pc;
        if (!(op->id == XXBYTE_PYTHON_ID_LOAD_CONST && op->raw.id == XXBYTE_PYTHON_ID_RETURN_CONST)) ++n;
        /* 3.13 still copies PUSH_NULL as its own instruction (see small_exit). */
        if (r->c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && (op->flags & PY_NULL)) ++n;
    }
    *start = pc;
    return n;
}
/* Instructions of a straight-line tail (its last copy); SIZE_MAX when unknown. */
static size_t tail_ops(k48_rewrite *r, const py_stmt *first, uint32_t *start, const py_stmt *prev)
{
    k48_ids ids; ids.count = 0;
    for (const py_stmt *st = first; st; st = st->next)
        if (!add_id(r, &ids, st->identity) || !expr_ids(r, &ids, st->a, 0) || !expr_ids(r, &ids, st->b, 0)
            || !expr_ids(r, &ids, st->c, 0)) return SIZE_MAX;
    /* Measure the whole span from the first to the last instruction owned
     * by the tail: helper instructions inside it (keyword-name tuples and the
     * like) count as well, and a second copy that shares the identities
     * makes the span too long, never too short. */
    uint32_t low = UINT32_MAX, high = 0;
    for (uint32_t pc = 0; pc < r->c->norm.count; pc++)
    {
        if (!charge(r)) return SIZE_MAX;
        if (!member(&ids, r->c->owners[pc])) continue;
        if (low == UINT32_MAX) low = pc;
        high = pc;
    }
    if (low == UINT32_MAX) return SIZE_MAX;
    size_t n = 0;
    for (uint32_t pc = low; pc <= high; pc++)
    {
        const py_op *op = r->c->norm.ops + pc;
        if (!(op->id == XXBYTE_PYTHON_ID_LOAD_CONST && op->raw.id == XXBYTE_PYTHON_ID_RETURN_CONST)) ++n;
        if (r->c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && (op->flags & PY_NULL)) ++n;
    }
    *start = low;
    if (n <= K48_COPY_SIZE || !prev) return n;
    /* Copies sharing identities (redirected exit copies): measure the last
     * copy as one contiguous run, accepted only when it is closed by the
     * statement in front of the tail and holds every tail statement. */
    uint32_t begin = 0;
    size_t m = run(r, &ids, UINT32_MAX, &begin);
    if (!m || r->failed || !begin) return SIZE_MAX;
    k48_ids before; before.count = 0;
    if (!add_id(r, &before, prev->identity) || !expr_ids(r, &before, prev->a, 0) || !expr_ids(r, &before, prev->b, 0)
        || !expr_ids(r, &before, prev->c, 0) || !member(&before, r->c->owners[begin - 1])) return SIZE_MAX;
    for (const py_stmt *st = first; st; st = st->next)
    {
        bool seen = false;
        for (uint32_t pc = begin; pc < r->c->norm.count && member(&ids, r->c->owners[pc]) && !seen; pc++)
        {
            if (!charge(r)) return SIZE_MAX;
            seen = r->c->owners[pc] == st->identity;
        }
        if (!seen) return SIZE_MAX;
    }
    *start = begin;
    return m;
}
static bool suite(k48_rewrite *r, py_stmt **link, unsigned depth, py_stmt *cont);
/* if C: t = A / else: t = B  ->  t = A if C else B, only for an if whose
 * tail was just factored: the store and the copied tail form the join block
 * the compiler copied into the first arm. */
static bool collapse(k48_rewrite *r, py_stmt *st, size_t tail, uint32_t start)
{
    if (tail == SIZE_MAX || st->kind != PS_IF || st->flags || !st->a || !plain_assign(st->body) || !plain_assign(st->orelse)
        || !same_expr(r, st->body->a, st->orelse->a, 0)) return !r->failed;
    k48_ids ids; ids.count = 0;
    if (!add_id(r, &ids, st->orelse->identity) || !expr_ids(r, &ids, st->orelse->a, 0)) return false;
    uint32_t first = 0;
    size_t store = run(r, &ids, start, &first);
    if (r->failed || !store || store + tail > K48_COPY_SIZE) return !r->failed;
    py_expr *e = py_new_expr(r->s, PE_CONDITIONAL);
    if (!e) { r->failed = true; return false; }
    e->a = st->a; e->b = st->body->b; e->c = st->orelse->b;
    e->first_op = st->a->first_op;
    py_stmt *assign = st->body;
    if (!save(r, st)) return false;
    st->kind = PS_ASSIGN;
    st->a = assign->a; st->b = e; st->c = NULL;
    st->body = st->orelse = NULL;
    ++r->changes;
    return true;
}
static bool factor(k48_rewrite *r, py_stmt *st, size_t *tail, uint32_t *start, py_stmt *cont)
{
    *tail = SIZE_MAX;
    if (st->kind != PS_IF || st->flags || !st->body) return !r->failed;
    size_t nb = 0, nr = 0;
    py_stmt **body = collect(r, st->body, &nb);
    if (!body) return false;
    if (!st->orelse && cont && terminal_stmt(body[nb - 1]))
    {
        /* if C: X; T / R, where the suite continues with T (cont) once R
         * falls off its end  ->  if C: X else: R (or just if C: X). A rest
         * ending in the same statement is case A below. */
        size_t nk = 0, k = 0;
        py_stmt **after = collect(r, cont, &nk);
        if (!after) return false;
        py_stmt *last = st->next;
        while (last && last->next) last = last->next;
        bool shared = last && same_stmt(r, body[nb - 1], last);
        for (size_t want = nk < nb - 1 ? nk : nb - 1; !shared && want && !k; want--)
        {
            if (!terminal_stmt(after[want - 1])) continue;
            bool equal = true;
            for (size_t j = 0; j < want && equal; j++) equal = same_stmt(r, body[nb - want + j], after[j]);
            if (equal) k = want;
        }
        if (r->failed) return false;
        if (k && !(k == 1 && none_return(r->s, body[nb - 1])))
        {
            uint32_t first_op = 0;
            size_t size = tail_ops(r, body[nb - k], &first_op, body[nb - 1 - k]);
            if (r->failed) return false;
            if (size <= K48_COPY_SIZE)
            {
                py_stmt *x = body[nb - 1 - k];
                if (!save(r, st) || !save(r, x)) return false;
                x->next = NULL;
                st->orelse = st->next;
                st->next = NULL;
                ++r->changes;
                return true;
            }
        }
    }
    if (!st->orelse && st->next)
    {
        py_stmt **rest = collect(r, st->next, &nr);
        if (!rest) return false;
        size_t k = common_tail(r, body, nb, rest, nr, true);
        if (r->failed) return false;
        if (!k && terminal_stmt(rest[nr - 1]) && terminal_stmt(body[nb - 1]))
        {
            /* if C: X; T / Z (Z ends the frame)  ->  if C: X else: Z / T.
             * T is the longest simple suffix that fits one copied block. */
            k = 0;
            while (k + 1 < nb && same_stmt(r, body[nb - 1 - k], body[nb - 1 - k])) ++k;
            if (r->failed) return false;
            while (k)
            {
                uint32_t first_op = 0;
                size_t size = tail_ops(r, body[nb - k], &first_op, body[nb - 1 - k]);
                if (r->failed) return false;
                if (size <= K48_COPY_SIZE) break;
                --k;
            }
            if (!k) return true;
            py_stmt *x = body[nb - 1 - k];
            if (!save(r, st) || !save(r, x)) return false;
            st->orelse = st->next;
            st->next = x->next;
            x->next = NULL;
            ++r->changes;
            return true;
        }
        if (!k) return true;
        py_stmt *x = body[nb - 1 - k], *y = k < nr ? rest[nr - 1 - k] : NULL;
        size_t size = tail_ops(r, y ? y->next : st->next, start, y ? y : NULL);
        if (r->failed) return false;
        if (size > K48_COPY_SIZE) return true;
        if (!save(r, st) || !save(r, x) || (y && !save(r, y))) return false;
        x->next = NULL;
        if (y)
        {
            /* if C: X; T / Y; T  ->  if C: X else: Y / T */
            *tail = size;
            st->orelse = st->next;
            st->next = y->next;
            y->next = NULL;
        }
        /* if C: X; T / T  ->  if C: X / T (st->next is already T) */
        ++r->changes;
        return true;
    }
    if (st->orelse && !st->next)
    {
        py_stmt **other = collect(r, st->orelse, &nr);
        if (!other) return false;
        size_t k = common_tail(r, body, nb, other, nr, false);
        if (r->failed) return false;
        if (!k) return true;
        py_stmt *x = body[nb - 1 - k], *y = other[nr - 1 - k];
        size_t size = tail_ops(r, x->next, start, x);
        if (r->failed) return false;
        if (size > K48_COPY_SIZE) return true;
        if (!save(r, st) || !save(r, x) || !save(r, y)) return false;
        *tail = size;
        st->next = x->next;
        x->next = NULL;
        y->next = NULL;
        ++r->changes;
        return true;
    }
    return true;
}
/* Children first, then the statements of this suite from its end, so a
 * later if (an elif in source) is already rewritten when an earlier one
 * takes the rest of the suite as its else. */
static bool suite(k48_rewrite *r, py_stmt **link, unsigned depth, py_stmt *cont)
{
    if (depth >= K48_DEPTH) { r->failed = true; return false; }
    size_t n = 0;
    py_stmt **items = collect(r, *link, &n);
    if (!items) return false;
    for (size_t i = 0; i < n; i++)
    {
        py_stmt *st = items[i];
        if (st->kind == PS_IF || st->kind == PS_WHILE || st->kind == PS_FOR)
        {
            /* An if suite continues with what follows the if; a loop body
             * returns to its header (no straight continuation). */
            py_stmt *next = st->kind == PS_IF ? (st->next ? st->next : cont) : NULL;
            if (!suite(r, &st->body, depth + 1, next)) return false;
            if (st->orelse && !suite(r, &st->orelse, depth + 1, st->kind == PS_IF ? next : (st->next ? st->next : cont)))
                return false;
        }
    }
    for (size_t i = n; i; i--)
    {
        py_stmt *st = items[i - 1];
        size_t tail = SIZE_MAX, mark = r->used;
        uint32_t start = 0;
        unsigned changes = r->changes;
        if (!factor(r, st, &tail, &start, cont)) return false;
        bool factored = r->changes != changes;
        if (!collapse(r, st, tail, start)) return false;
        /* A lone None return follows the compiler's line-dependent implicit
         * exit copies (see K42). Factor it only into a value spelling. */
        if (factored && r->changes == changes + 1 && st->next && !st->next->next && none_return(r->s, st->next))
        {
            while (r->used > mark) { --r->used; *r->log[r->used].st = r->log[r->used].copy; }
            r->changes = changes;
        }
    }
    return true;
}

bool py_k48_value_spelling(py_source *s, py_code *c)
{
    if (c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || c->result->reason[0] || !c->first || s->arena.status != XXDECOMPILER_OK) return false;
    k48_rewrite r;
    memset(&r, 0, sizeof(r));
    r.s = s;
    r.c = c;
    r.log = (k48_saved *)xdc_arena_alloc(&s->arena, K48_LOG_CAP * sizeof(*r.log));
    if (!r.log) return false;
    size_t available = s->work, cap = available < 262144u ? available : 262144u;
    s->work = cap;
    bool ok = suite(&r, &c->first, 0, NULL) && !r.failed && r.changes;
    if (ok)
    {
        xxdecompiler_unit_code_result saved = *c->result;
        ok = py_scope_order(s, c) && !c->result->reason[0];
        *c->result = saved;
    }
    bool limited = !s->work;
    s->work = available - (cap - s->work);
    if (!ok || limited)
    {
        for (size_t i = r.used; i; i--) *r.log[i - 1].st = r.log[i - 1].copy;
        ok = false;
    }
    c->last = NULL;
    for (py_stmt *st = c->first; st; st = st->next) c->last = st;
    return ok;
}

#define OP(n) XXBYTE_PYTHON_ID_##n
static bool k48_pop_test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)
        || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
static bool k48_identity(const py_code *c, uint32_t test)
{
    return test && (c->norm.ops[test - 1].id == OP(IS_OP) || c->norm.ops[test - 1].id == OP(CONTAINS_OP));
}
int py_k48_negated_and(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t *body, uint32_t *target,
    uint32_t end, py_expr **value, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (c->exception_count || (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) && !py_k99_negated_and(c, pc)) /* K99 */
        || (c->view.mode > XXBYTE_PYTHON_MODE(3, 13) && !py314_unprotected_input(s, c))
        || pc >= end || end > c->norm.count || ops[pc].id != OP(POP_JUMP_IF_TRUE) || !(ops[pc].flags & PY_POP)
        || *target != ops[pc].target || *target <= pc + 1 || *target >= end || *body != pc + 1
        || k48_identity(c, pc) || py_k99_identity(c, pc) /* K99 */ || !*value) return 0;
    /* The next test of this expression run must leave to the same target. */
    uint32_t test = pc + 1;
    while (test < *target && !(ops[test].flags & (PY_JUMP | PY_STOP)))
    {
        if (!s->work) return -1;
        --s->work; ++test;
    }
    if (test == pc + 1 || test >= *target || !k48_pop_test(ops + test) || !(ops[test].flags & PY_POP)
        || ops[test].target != *target) return 0;
    if (!py_k99_negated_body(c, *target)) return 0; /* K99 */
    /* Every term py_tail_condition will lift must have a faithful spelling. */
    for (uint32_t at = pc + 1; at < *target;)
    {
        uint32_t t = at;
        while (t < *target && !(ops[t].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++t;
        }
        if (t >= *target || !k48_pop_test(ops + t) || !(ops[t].flags & PY_POP) || ops[t].target != *target) break;
        if (t + 1 < end && ops[t + 1].id == OP(LOAD_ASSERTION_ERROR)) return 0;
        if (ops[t].id == OP(POP_JUMP_IF_TRUE) && (k48_identity(c, t) || py_k99_identity(c, t))) return 0; /* K99 */
        at = t + 1;
    }
    py_expr *negated = py_branch_condition(s, ops + pc, *value);
    if (!negated) return 0;
    uint32_t start = *body, exit = *target;
    int lifted = py_tail_condition(s, c, index, pc, body, target, end, &negated, loop, depth);
    if (lifted < 0) return -1;
    if (*body == start) { *target = exit; return 0; }
    *value = negated;
    return 1;
}

/* Canonical future-annotation text (see the header). */
typedef struct k48_text { const char *p; unsigned depth; } k48_text;
static bool k48_expr(k48_text *t);
static bool k48_name(k48_text *t, bool constants)
{
    bool keyword;
    const char *start = t->p;
    if (!((*t->p >= 'a' && *t->p <= 'z') || (*t->p >= 'A' && *t->p <= 'Z') || *t->p == '_')) return false;
    while ((*t->p >= 'a' && *t->p <= 'z') || (*t->p >= 'A' && *t->p <= 'Z') || (*t->p >= '0' && *t->p <= '9') || *t->p == '_') ++t->p;
    char word[64];
    size_t n = (size_t)(t->p - start);
    if (n >= sizeof(word)) return true; /* longer than every keyword */
    memcpy(word, start, n); word[n] = 0;
    keyword = !py_identifier(word);
    if (keyword && constants && (!strcmp(word, "None") || !strcmp(word, "True") || !strcmp(word, "False"))) return true;
    return !keyword;
}
static bool k48_list(k48_text *t, char close)
{
    if (*t->p == close) return true;
    for (;;)
    {
        if (!k48_expr(t)) return false;
        if (*t->p == close) return true;
        if (t->p[0] != ',' || t->p[1] != ' ') return false;
        t->p += 2;
    }
}
static bool k48_atom(k48_text *t)
{
    if (t->p[0] == '.' && t->p[1] == '.' && t->p[2] == '.') { t->p += 3; return true; }
    if (*t->p == '-' || (*t->p >= '0' && *t->p <= '9'))
    {
        if (*t->p == '-') ++t->p;
        if (!(*t->p >= '0' && *t->p <= '9') || (t->p[0] == '0' && t->p[1] >= '0' && t->p[1] <= '9')) return false;
        while (*t->p >= '0' && *t->p <= '9') ++t->p;
        return true;
    }
    if (*t->p == '\'')
    {
        ++t->p;
        while (*t->p && *t->p != '\'')
        {
            if (*t->p < 0x20 || *t->p > 0x7e || *t->p == '\\' || *t->p == '"') return false;
            ++t->p;
        }
        if (*t->p != '\'') return false;
        ++t->p;
        return true;
    }
    if (*t->p == '[')
    {
        if (++t->depth > 32) return false;
        ++t->p;
        if (!k48_list(t, ']')) return false;
        ++t->p; --t->depth;
        return true;
    }
    return k48_name(t, true);
}
static bool k48_term(k48_text *t)
{
    if (!k48_atom(t)) return false;
    for (;;)
    {
        if (*t->p == '.')
        {
            ++t->p;
            if (!k48_name(t, false)) return false;
            continue;
        }
        if (*t->p == '[')
        {
            if (++t->depth > 32) return false;
            ++t->p;
            if (*t->p == ']' || !k48_list(t, ']')) return false;
            ++t->p; --t->depth;
            continue;
        }
        return true;
    }
}
static bool k48_expr(k48_text *t)
{
    if (++t->depth > 32) return false;
    if (!k48_term(t)) return false;
    while (t->p[0] == ' ' && t->p[1] == '|' && t->p[2] == ' ')
    {
        t->p += 3;
        if (!k48_term(t)) return false;
    }
    --t->depth;
    return true;
}
bool py_k48_annotation_text(const char *text)
{
    if (!text || !*text || strlen(text) > 1024) return false;
    k48_text t = {text, 0};
    return k48_expr(&t) && !*t.p;
}

bool py_k48_yes_arm(py_source *s, py_code *yes, size_t index, uint32_t pc, uint32_t body, uint32_t target,
    uint32_t yes_end, uint32_t end, bool eligible, bool branch_join, py_expr **stack, size_t *top, py_loop *loop,
    unsigned depth, uint32_t *join)
{
    uint32_t *threads = NULL, arm_end = target - 1, to = PY_NO_INDEX;
    unsigned count = 0;
    const py_op *ops = yes->norm.ops;
    if (branch_join && !yes->exception_count && yes->view.mode >= XXBYTE_PYTHON_MODE(3, 10)
        && (yes->view.mode <= XXBYTE_PYTHON_MODE(3, 13) || py314_unprotected_input(s, yes)) && body < arm_end && yes_end == arm_end
        && target <= yes->norm.count && (ops[arm_end].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && ops[arm_end].target > target && ops[arm_end].target <= end
        && (threads = (uint32_t *)xdc_arena_alloc(&s->arena, 16 * sizeof(uint32_t))) != NULL)
    {
        to = ops[arm_end].target;
        for (uint32_t j = body; j < arm_end; j++)
        {
            if (!s->work) return false;
            --s->work;
            if (!(ops[j].flags & PY_JUMP) || ops[j].target != to) continue;
            if (count == 16 || (ops[j].flags & PY_SETUP)) { count = 0; break; }
            threads[count++] = j;
        }
    }
    if (!count) return py_k42_yes_arm(s, yes, index, pc, body, target, yes_end, end, eligible, stack, top, loop, depth, join);
    /* A private view: retargeted copies of the instructions and the graph
     * rebuilt over them (the arm-end jump becomes a block boundary). The
     * original instructions, graph and provenance stay untouched; owners and
     * edges are shared and written by the arm's recovery as usual. */
    if (s->work < yes->norm.count) return false;
    s->work -= yes->norm.count;
    py_code *view = py_part_code(s, yes);
    py_op *copy = (py_op *)xdc_arena_alloc(&s->arena, yes->norm.count * sizeof(py_op));
    if (!view || !copy) return false;
    memcpy(copy, ops, yes->norm.count * sizeof(py_op));
    for (unsigned i = 0; i < count; i++) copy[threads[i]].target = arm_end;
    view->norm.ops = copy;
    xxdecompiler_unit_code_result saved = *yes->result;
    py_cfg graph;
    memset(&graph, 0, sizeof(graph));
    if (!py_graphs(&yes->view, &view->norm, &s->arena, &graph, yes->result))
    {
        xdc_graph_free(&graph.normal);
        *yes->result = saved;
        return false;
    }
    /* R9: region facts are defined only for a reducible graph. */
    if (!graph.normal.reducible) { xdc_graph_free(&graph.normal); return false; }
    size_t blocks = graph.normal.count;
    view->block_at = graph.block_at; view->block_count = blocks;
    view->block_first = (uint32_t *)xdc_arena_alloc(&s->arena, (blocks ? blocks : 1) * sizeof(uint32_t));
    view->loops = graph.normal.loops; view->dominators = graph.normal.dom; view->postdominators = graph.normal.postdom;
    bool ok = view->block_first != NULL;
    if (ok)
    {
        for (size_t j = 0; j < blocks; ++j) view->block_first[j] = graph.blocks[j].first;
        ok = py_k42_yes_arm(s, view, index, pc, body, target, yes_end, end, false, stack, top, loop, depth, join);
    }
    xdc_graph_free(&graph.normal);
    for (unsigned i = 0; i < count; i++)
        if (yes->edges && yes->edges[threads[i]].kind != PY_EDGE_NONE) yes->edges[threads[i]].target = to;
    if (!ok) return false;
    yes->first = view->first; yes->last = view->last;
    yes->seen_return = view->seen_return; yes->return_value = view->return_value;
    return true;
}

bool py_k48_alternative_join(py_source *s, const py_code *c, uint32_t first, uint32_t join)
{
    if (c->exception_count || first >= join || join > c->norm.count) return false;
    bool reached = false;
    for (uint32_t j = first; j < join; j++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if (p->flags & PY_SETUP) return false;
        if (!(p->flags & PY_JUMP)) continue;
        if (p->target <= j || p->target > join) return false;
        reached |= p->target == join;
    }
    return reached;
}

/* Decision rows shared by the assertion reducer. */
typedef struct k48_row { uint32_t first, op, yes, no; int tree; } k48_row;
typedef struct k48_node { int left, right; const char *text; bool negate; } k48_node;
#define K48_ROWS 32
static bool k48_valid_test(const py_code *c, uint32_t pc)
{
    const py_op *p = c->norm.ops + pc;
    if (!k48_pop_test(p) || !(p->flags & PY_POP) || !py_proof_test(c, pc)) return false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 13)) return true;
    if (!pc) return false;
    const py_op *v = p - 1;
    if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE)) return v->id != OP(TO_BOOL);
    return v->id == OP(TO_BOOL) || v->id == OP(IS_OP) || v->id == OP(CONTAINS_OP)
        || (v->id == OP(COMPARE_OP) && (v->flags & PY_BOOL));
}
static bool k48_expression(const py_op *p)
{
    return !(p->flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP));
}
static bool k48_negatable(const py_code *c, const k48_row *rows, unsigned count, int tree)
{
    if (tree >= (int)count) return true;
    const py_op *p = c->norm.ops + rows[tree].op;
    if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE)) return false;
    return !k48_identity(c, rows[tree].op);
}
int py_k48_assert_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end, py_expr *value,
    py_loop *loop, unsigned depth, py_expr **test, uint32_t *success)
{
    k48_row rows[K48_ROWS], reduced[K48_ROWS];
    k48_node nodes[2 * K48_ROWS];
    py_expr *values[2 * K48_ROWS];
    const py_op *ops = c->norm.ops;
    if (c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || (c->view.mode > XXBYTE_PYTHON_MODE(3, 13) && !py314_unprotected_input(s, c))
        || depth >= 60 || pc >= end || end > c->norm.count || !value || !k48_valid_test(c, pc)) return 0;
    /* The assertion follows the last test of a straight run of tests. */
    uint32_t fail = pc + 1;
    while (fail < end && ops[fail].id != OP(LOAD_ASSERTION_ERROR)
        && (k48_expression(ops + fail) || k48_pop_test(ops + fail)))
    {
        if (!s->work) return -1;
        --s->work; ++fail;
    }
    if (fail <= pc + 1 || fail >= end || ops[fail].id != OP(LOAD_ASSERTION_ERROR) || !k48_pop_test(ops + fail - 1)) return 0;
    /* A first test that passes to the assertion's success keeps the
     * established "if not a: assert b" spelling, unless it is an identity or
     * membership true-jump, which that spelling cannot negate. */
    if (ops[pc].target != fail && !(ops[pc].id == OP(POP_JUMP_IF_TRUE) && k48_identity(c, pc))) return 0;
    /* Rows: expression runs each ending in a test, up to the test just before
     * the assertion. */
    unsigned count = 1;
    rows[0] = (k48_row){value->first_op, pc, 0, 0, 0};
    uint32_t at = pc + 1;
    while (at < fail)
    {
        if (count == K48_ROWS) return 0;
        uint32_t t = at;
        while (t < fail && k48_expression(ops + t))
        {
            if (!s->work) return -1;
            --s->work; ++t;
        }
        if (t == at || t >= fail || !k48_valid_test(c, t)) return 0;
        rows[count] = (k48_row){at, t, 0, 0, (int)count};
        ++count;
        at = t + 1;
    }
    if (count < 2 || at != fail) return 0;
    uint32_t last = rows[count - 1].op, pass = ops[last].target;
    if (pass <= fail || pass > end) return 0;
    for (unsigned i = 0; i < count; i++)
    {
        const py_op *p = ops + rows[i].op;
        bool internal = false;
        for (unsigned j = i + 1; j < count; j++) if (p->target == rows[j].first) internal = true;
        if (!internal && p->target != fail && p->target != pass) return 0;
        bool taken = p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
        uint32_t next = i + 1 < count ? rows[i + 1].first : fail;
        rows[i].yes = taken ? p->target : next;
        rows[i].no = taken ? next : p->target;
        reduced[i] = rows[i];
    }
    /* No edge from outside enters a later row or the assertion. */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        bool known = false;
        for (unsigned i = 0; i < count; i++) if (j == rows[i].op) known = true;
        if (known) continue;
        if (ops[j].target > pc && ops[j].target <= fail) return 0;
    }
    unsigned remaining = count, used = count;
    while (remaining > 1)
    {
        bool progress = false;
        for (unsigned i = remaining - 1; i; --i)
        {
            k48_row *a = reduced + i - 1, *b = reduced + i;
            unsigned incoming = 0;
            const char *text = NULL;
            bool negate = false;
            if (!s->work) return -1;
            --s->work;
            for (unsigned j = 0; j < remaining; j++) incoming += (reduced[j].yes == b->first) + (reduced[j].no == b->first);
            if (incoming != 1) continue;
            if (a->yes == b->first && a->no == b->no) text = "and";
            else if (a->no == b->first && a->yes == b->yes) text = "or";
            else if (k48_negatable(c, rows, count, a->tree) && a->no == b->first && a->yes == b->no) text = "and", negate = true;
            else if (k48_negatable(c, rows, count, a->tree) && a->yes == b->first && a->no == b->yes) text = "or", negate = true;
            if (!text) continue;
            nodes[used] = (k48_node){a->tree, b->tree, text, negate};
            a->tree = (int)used++;
            a->yes = b->yes; a->no = b->no;
            memmove(reduced + i, reduced + i + 1, (remaining - i - 1) * sizeof(*reduced));
            --remaining; progress = true; break;
        }
        if (!progress) return 0;
    }
    bool negate_all = false;
    if (reduced[0].yes == fail && reduced[0].no == pass && k48_negatable(c, rows, count, reduced[0].tree)) negate_all = true;
    else if (reduced[0].yes != pass || reduced[0].no != fail) return 0;
    /* Leaf values: the first is on the stack; the others are recovered as
     * pure expressions (no statement, exactly one value). */
    for (unsigned i = 0; i < count; i++)
    {
        py_expr *leaf = value;
        if (i)
        {
            py_code *operand = py_part_code(s, c);
            py_expr **stack = py_items(s, PY_MAX_STACK);
            size_t top = 0;
            if (!operand || !stack) return -1;
            if (!py_recover_range(s, operand, index, rows[i].first, rows[i].op, stack, &top, loop, depth + 1)
                || operand->first || top != 1) return -1;
            leaf = stack[0];
        }
        const py_op *p = ops + rows[i].op;
        if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
        {
            py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
            if (!none || !e) return -1;
            none->text = "None"; none->flags = 1;
            e->a = leaf; e->b = none; e->first_op = leaf->first_op;
            e->text = p->id == OP(POP_JUMP_IF_NONE) ? "is" : "is not";
            leaf = e;
        }
        values[i] = leaf;
    }
    for (unsigned i = count; i < used; i++)
    {
        py_expr *left = values[nodes[i].left], *e = py_new_expr(s, PE_BOOL);
        if (!e) return -1;
        if (nodes[i].negate)
        {
            py_expr *n = py_new_expr(s, PE_UNARY);
            if (!n) return -1;
            n->a = left; n->text = "not "; n->first_op = left->first_op;
            left = n;
        }
        e->a = left; e->b = values[nodes[i].right]; e->text = nodes[i].text; e->first_op = left->first_op;
        values[i] = e;
    }
    py_expr *result = values[reduced[0].tree];
    if (negate_all)
    {
        py_expr *n = py_new_expr(s, PE_UNARY);
        if (!n) return -1;
        n->a = result; n->text = "not "; n->first_op = result->first_op;
        result = n;
    }
    for (unsigned i = 1; i < count; i++) c->owners[rows[i].op] = result->identity;
    *test = result;
    *success = pass;
    return (int)last + 1;
}

bool py_k48_terminal_arm(const py_code *c, uint32_t target, uint32_t end)
{
    if (c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !target || target > end || end > c->norm.count) return false;
    const py_op *tail = c->norm.ops + target - 1;
    return tail->id == OP(RETURN_VALUE) || tail->id == OP(RAISE_VARARGS);
}

int py_k48_value_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end, py_expr *value,
    py_expr **stack, size_t top, py_loop *loop, unsigned depth, py_expr **result)
{
    const py_op *ops = c->norm.ops;
    if (c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 11)
        || depth >= 60 || pc >= end || end > c->norm.count || !value || top >= PY_MAX_STACK
        || (ops[pc].id != OP(POP_JUMP_IF_FALSE) && ops[pc].id != OP(POP_JUMP_IF_TRUE))) return 0;
    uint32_t start = ops[pc].target;
    if (start <= pc + 2 || start >= end) return 0;
    const py_op *keep = ops + start - 1;
    bool or_chain = ops[pc].id == OP(POP_JUMP_IF_FALSE);
    if (keep->id != (uint32_t)(or_chain ? OP(JUMP_IF_TRUE_OR_POP) : OP(JUMP_IF_FALSE_OR_POP))
        || keep->target <= start || keep->target > end) return 0;
    uint32_t join = keep->target;
    /* Terms: expression runs ending in a test of the same kind to start; at
     * least one more test than the established two-term spelling. */
    uint32_t tests[K48_ROWS], firsts[K48_ROWS];
    unsigned count = 0;
    uint32_t at = pc + 1;
    for (;;)
    {
        uint32_t t = at;
        while (t < start - 1 && k48_expression(ops + t))
        {
            if (!s->work) return -1;
            --s->work; ++t;
        }
        if (t == at) return 0;
        if (t == start - 1) break;
        if (count == K48_ROWS || ops[t].id != ops[pc].id || ops[t].target != start || !(ops[t].flags & PY_POP)) return 0;
        firsts[count] = at; tests[count++] = t;
        at = t + 1;
    }
    if (!count) return 0;
    /* No other edge enters the terms, the kept last term or d. */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        bool known = j == pc || j == start - 1;
        for (unsigned i = 0; i < count; i++) if (j == tests[i]) known = true;
        if (known) continue;
        if (ops[j].target > pc && ops[j].target < join) return 0;
    }
    py_expr *left = value;
    for (unsigned i = 0; i <= count; i++)
    {
        uint32_t first = i < count ? firsts[i] : at, last = i < count ? tests[i] : start - 1;
        py_code *part = py_part_code(s, c);
        size_t t = top;
        if (!part) return -1;
        if (!py_recover_range(s, part, index, first, last, stack, &t, loop, depth + 1) || part->first || t != top + 1u) return -1;
        py_expr *e = py_new_expr(s, PE_BOOL);
        if (!e) return -1;
        e->a = left; e->b = stack[top]; e->text = or_chain ? "and" : "or"; e->first_op = left->first_op;
        left = e;
        if (i < count) c->owners[tests[i]] = e->identity;
    }
    py_code *part = py_part_code(s, c);
    size_t t = top;
    if (!part) return -1;
    if (!py_recover_range(s, part, index, start, join, stack, &t, loop, depth + 1) || part->first || t != top + 1u) return -1;
    py_expr *e = py_new_expr(s, PE_BOOL);
    if (!e) return -1;
    e->a = left; e->b = stack[top]; e->text = or_chain ? "or" : "and"; e->first_op = left->first_op;
    c->owners[start - 1] = e->identity;
    *result = e;
    return (int)join;
}

bool py_k48_negatable_value(const py_expr *e)
{
    if (!e) return false;
    if (e->kind != PE_COMPARE || !e->text) return true;
    return strcmp(e->text, "is") && strcmp(e->text, "is not") && strcmp(e->text, "in") && strcmp(e->text, "not in");
}

bool py_k48_rotated_entry(py_source *s, const py_norm *n, uint32_t j, uint32_t copy)
{
    if (copy > n->count) return false;
    for (uint32_t b = j + 1; b < copy; b++)
    {
        if (!s->work) return true;
        --s->work;
        const py_op *p = n->ops + b;
        if ((p->flags & (PY_JUMP | PY_COND)) != (PY_JUMP | PY_COND) || p->target > b || p->target <= j) continue;
        bool entry = true;
        for (uint32_t k = j + 1; k < p->target && entry; k++)
        {
            const py_op *q = n->ops + k;
            if (!s->work) return true;
            --s->work;
            if ((q->flags & PY_STOP) || ((q->flags & PY_JUMP) && !(q->flags & PY_COND))) entry = false;
            switch (q->id)
            {
            case OP(STORE_FAST): case OP(STORE_NAME): case OP(STORE_GLOBAL): case OP(STORE_DEREF):
            case OP(STORE_ATTR): case OP(STORE_SUBSCR): case OP(POP_TOP): case OP(DELETE_FAST): case OP(DELETE_NAME):
                entry = false; break;
            default: break;
            }
        }
        if (entry) return true;
    }
    return false;
}
