/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* K95: source spellings of cloned function exits on 3.10-3.13.
 *
 * K91 respells "if t: A; return X" + "B; return X" as "if t: A" / "else: B"
 * + "return X" on 3.14, where the compiler copies every small exit into each
 * jump that reaches it. On 3.10-3.13 the copies depend on the statement
 * shape: an unconditional jump to an exit block of at most four
 * instructions is replaced by a copy of the block (MAX_COPY_SIZE), a
 * conditional jump keeps its target, and an exit without a line of its own
 * (the implicit "return None") is copied for every jump that reaches it.
 * The K91 spellings were tried there and accepted three spellings whose
 * conditional jumps reach another copy than the input's (lib2to3
 * fixer_util._is_import_binding on 3.10 and 3.12, ctypes/_aix.get_legacy on
 * 3.13): the table-order proof accepted them, but the instructions differ.
 *
 * Exit layout proof. A merge removes printed returns. Each removed return R
 * is reached in the new spelling through the end of an if/else arm, whose
 * unconditional jump the compiler replaces by a copy of the exit F the arm
 * now reaches (the kept "return X" after the if/else, or the implicit
 * return at the end of the function body), or by falling into F directly.
 * The input has the same instructions exactly when:
 *   - R is a straight block of at most four instructions that ends with the
 *     return and contains no other jump, stop or setup;
 *   - nothing jumps to R and no exception entry starts there, and the
 *     instruction before R falls through into it (a jump to R would reach
 *     another copy, or the shared exit, in the new spelling);
 *   - R repeats F instruction by instruction (for the implicit return: R is
 *     "return None"), and F is at most four instructions.
 * Merges only happen in the if/elif chains of the function body itself (not
 * inside loops, try, with or match), so no block-stack or exception-table
 * unwinding is part of R or F. Only then the unchanged table-order proof
 * (py_scope_order) decides, and every later proof runs on the respelled
 * tree. Every rewrite is a syntactic equivalence: no instruction is
 * transformed and nothing is admitted here. */
#include "xxdecompiler_python_k95.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_precedence.h"
#include "xxdecompiler_python_k42.h" /* py_clone_map */
#include "xxdecompiler_python_legacy_history.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define K95_UNDO 96u
#define K95_EXITS 96u
#define K95_DEPTH 48u
#define K95_COPY 4u
typedef struct k95_undo { py_stmt *st; py_stmt saved; } k95_undo;
typedef struct k95_exit { const py_stmt *removed, *follow; } k95_exit; /* follow NULL: the implicit return of the body. */
typedef struct k95
{
    py_source *s;
    py_code *c;
    k95_undo log[K95_UNDO];
    k95_exit exits[K95_EXITS];
    unsigned count, merges, exit_count;
    bool failed;
} k95;
static bool tick(k95 *k)
{
    if (!k->s->work) { k->failed = true; return false; }
    --k->s->work;
    return true;
}
static bool touch(k95 *k, py_stmt *st)
{
    for (unsigned i = 0; i < k->count; i++) if (k->log[i].st == st) return true;
    if (k->count == K95_UNDO) { k->failed = true; return false; }
    k->log[k->count].st = st;
    k->log[k->count++].saved = *st;
    return true;
}
static void undo(k95 *k)
{
    for (unsigned i = k->count; i; i--) *k->log[i - 1].st = k->log[i - 1].saved;
    k->count = k->merges = k->exit_count = 0;
}
static void removed(k95 *k, const py_stmt *ret, const py_stmt *follow)
{
    if (k->exit_count == K95_EXITS) { k->failed = true; return; }
    k->exits[k->exit_count].removed = ret;
    k->exits[k->exit_count++].follow = follow;
}
static bool none_value(py_source *s, const py_expr *e)
{
    xxbyte_python_object_desc d;
    if (!e) return true;
    if (e->kind == PE_NAME) return e->text && (e->flags & 1) && !strcmp(e->text, "None");
    return e->kind == PE_CONST && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
/* Structural identity of two printed expressions (as K91). */
static bool same_expr(k95 *k, const py_expr *a, const py_expr *b, unsigned depth)
{
    if (!a || !b) return a == b;
    if (depth > K95_DEPTH || !tick(k)) return false;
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
static bool same_value(k95 *k, const py_expr *a, const py_expr *b)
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
/* follow: the printed return the end of the suite reaches (NULL: the
 * implicit return None of the body). */
static void merge(k95 *k, py_stmt *st, py_stmt *follow, unsigned depth)
{
    if (depth > K95_DEPTH) { k->failed = true; return; }
    const py_expr *fvalue = follow ? follow->a : NULL;
    for (; st && !k->failed; st = st->next)
    {
        if (!tick(k)) return;
        if (st->kind != PS_IF || !st->body) continue;
        py_stmt *body_prev, *body_last = last_of(st->body, &body_prev);
        if (st->orelse)
        {
            if (!st->next) { merge(k, st->body, follow, depth + 1); merge(k, st->orelse, follow, depth + 1); }
            else if (!st->next->next && st->next->kind == PS_RETURN)
            {
                merge(k, st->body, st->next, depth + 1);
                merge(k, st->orelse, st->next, depth + 1);
            }
            continue;
        }
        if (!st->next || !body_prev || body_last->kind != PS_RETURN) continue;
        py_stmt *tail = st->next, *tail_prev, *tail_last = last_of(tail, &tail_prev);
        const py_expr *value = body_last->a;
        if (tail_last->kind == PS_RETURN && same_value(k, value, tail_last->a))
        {
            bool drop = same_value(k, value, fvalue) && (follow || none_value(k->s, value));
            if (!touch(k, st) || !touch(k, body_prev) || (tail_prev && !touch(k, tail_prev))) return;
            body_prev->next = NULL;
            if (tail_prev)
            {
                tail_prev->next = NULL;
                st->orelse = tail;
            }
            st->next = drop ? NULL : tail_last;
            py_stmt *kept = drop ? follow : tail_last;
            removed(k, body_last, kept);
            if (drop) removed(k, tail_last, follow);
            ++k->merges;
            merge(k, st->body, kept, depth + 1);
            if (tail_prev) merge(k, st->orelse, kept, depth + 1);
            return;
        }
        if (same_value(k, value, fvalue) && (follow || none_value(k->s, value)) && !k->failed)
        {
            /* The tail raises, returns elsewhere, or reaches the same end. */
            if (!touch(k, st) || !touch(k, body_prev)) return;
            body_prev->next = NULL;
            st->orelse = tail;
            st->next = NULL;
            removed(k, body_last, follow);
            ++k->merges;
            merge(k, st->body, follow, depth + 1);
            merge(k, st->orelse, follow, depth + 1);
            return;
        }
    }
}
/* The instructions of a printed return: [*first, *ret]. */
static bool exit_range(k95 *k, const py_stmt *st, uint32_t *first, uint32_t *ret)
{
    const py_code *c = k->c;
    const py_op *ops = c->norm.ops;
    uint32_t found = PY_NO_INDEX;
    if (!st || st->kind != PS_RETURN || !c->owners) return false;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        if (ops[i].id != OP(RETURN_VALUE) || (c->owners[i] != st->identity && !(st->a && c->owners[i] == st->a->identity))) continue;
        if (!tick(k) || found != PY_NO_INDEX) return false; /* One return instruction per printed return. */
        found = i;
    }
    if (found == PY_NO_INDEX) return false;
    uint32_t start = found;
    if (ops[found].raw.id != OP(RETURN_CONST))
    {
        if (!st->a || none_value(k->s, st->a))
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!found || ops[found - 1].id != OP(LOAD_CONST)
                || xxbyte_python_object_child(k->s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[found - 1].arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(k->s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
            start = found - 1;
        }
        else
        {
            start = st->a->first_op;
            if (start == PY_NO_INDEX || start >= found) return false;
        }
    }
    /* A normalized instruction may stand for several operations at one
     * offset (RETURN_CONST is LOAD_CONST + RETURN_VALUE): count instructions. */
    while (start && ops[start - 1].offset == ops[start].offset) --start;
    unsigned instructions = 0;
    for (uint32_t i = start; i <= found; i++)
        if (i == start || ops[i].offset != ops[i - 1].offset) ++instructions;
    if (instructions > K95_COPY) return false;
    for (uint32_t i = start; i < found; i++)
        if ((ops[i].flags & (PY_JUMP | PY_COND | PY_STOP | PY_SETUP)) || ops[i].id == OP(RETURN_VALUE) || ops[i].id == OP(POP_BLOCK)
            || ops[i].id == OP(POP_EXCEPT) || ops[i].id == OP(YIELD_VALUE)) return false;
    *first = start;
    *ret = found;
    return true;
}
/* The exit layout proof of every removed return (see the file comment). */
static bool layout(k95 *k)
{
    const py_code *c = k->c;
    const py_op *ops = c->norm.ops;
    size_t n = c->norm.count;
    if (!n) return false;
    for (unsigned e = 0; e < k->exit_count; e++)
    {
        uint32_t first, ret, ffirst = 0, fret = 0;
        if (!exit_range(k, k->exits[e].removed, &first, &ret) || first == 0) return false;
        /* Falls through from the instruction before it. */
        const py_op *before = ops + first - 1;
        if ((before->flags & PY_STOP) || (before->flags & (PY_JUMP | PY_COND)) == PY_JUMP || (before->flags & PY_SETUP)) return false;
        /* A line marker before the exit is the remains of an unconditional
         * jump with a line of its own that was replaced by a copy of an
         * explicit return: the printed spelling would not keep it. */
        if (before->id == OP(NOP) || before->raw.id == OP(NOP)) return false;
        /* No jump and no exception entry reaches it. Work per jump and per entry. */
        for (size_t j = 0; j < n; j++)
            if (ops[j].flags & (PY_JUMP | PY_SETUP))
            {
                if (!tick(k)) return false;
                if (ops[j].target >= first && ops[j].target <= ret) return false;
            }
        for (size_t j = 0; j < c->exception_count; j++)
        {
            if (!tick(k)) return false;
            if (c->exceptions[j].target >= first && c->exceptions[j].target <= ret) return false;
            if (c->exceptions[j].first > first && c->exceptions[j].first <= ret) return false;
            if (c->exceptions[j].end > first && c->exceptions[j].end <= ret) return false;
        }
        if (!k->exits[e].follow)
        {
            if (!none_value(k->s, k->exits[e].removed->a)) return false;
            continue;
        }
        if (!exit_range(k, k->exits[e].follow, &ffirst, &fret) || fret - ffirst != ret - first) return false;
        for (uint32_t i = 0; i <= ret - first; i++)
        {
            const py_op *a = ops + first + i, *b = ops + ffirst + i;
            if (!tick(k)) return false;
            if (a->id != b->id || a->raw.id != b->raw.id || a->raw_arg != b->raw_arg || a->arg != b->arg || a->flags != b->flags) return false;
        }
    }
    return true;
}
static bool proven(k95 *k)
{
    xxdecompiler_unit_code_result saved = *k->c->result;
    bool ok = !k->failed && layout(k) && !k->failed && py_scope_order(k->s, k->c);
    *k->c->result = saved;
    return ok;
}
/* ---- implicit exit copies without redirected jumps (3.10, 3.11) ----
 *
 * K42 proves the implicit-return spelling of a 3.10/3.11 code object from
 * its exit copies, but records the proof only when it redirected a jump. A
 * nested "if" whose arms fall off the end of the function then keeps every
 * terminal "return None" explicit (print_tidy.c), which allocates None
 * before later constants and fails the table-order proof. Last order retry:
 * when every "LOAD_CONST None; RETURN_VALUE" of the code object is an
 * implicit copy by the K42 line rule (its two instructions and every edge
 * into it carry one line, so it has no source line of its own), record the
 * copies like K42 does. The unchanged K42 spelling proof (py_clone_spelling:
 * every copy is a dropped terminal return, every dropped return a copy) and
 * py_scope_order must then both accept, else the record is removed again. */
static bool copy_none(py_source *s, const py_code *c, uint32_t at)
{
    const py_norm *n = &c->norm;
    if (at + 1 >= n->count) return false;
    const py_op *load = n->ops + at, *ret = n->ops + at + 1;
    if (load->id != OP(LOAD_CONST) || load->raw.id != OP(LOAD_CONST) || ret->id != OP(RETURN_VALUE)
        || ret->raw.id != OP(RETURN_VALUE)) return false;
    xxbyte_python_object value;
    xxbyte_python_object_desc d;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], load->arg, &value) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, value, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool copy_closed(const py_norm *n, uint32_t at)
{
    if (!at) return false;
    const py_op *p = n->ops + at - 1;
    return (p->flags & PY_STOP) || ((p->flags & PY_JUMP) && !(p->flags & PY_COND));
}
static int32_t *copy_lines(py_source *s, const py_code *c)
{
    size_t count = 0;
    const py_norm *n = &c->norm;
    if (xxbyte_python_view_positions(&c->view, NULL, 0, &count) != XXBYTE_STATUS_OK || count > 1024u * 1024u
        || count + n->count > s->work) return NULL;
    s->work -= count + n->count;
    xxbyte_python_position *positions = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, (count ? count : 1) * sizeof(*positions));
    int32_t *lines = (int32_t *)xdc_arena_alloc(&s->arena, n->count * sizeof(*lines));
    if (!positions || !lines || xxbyte_python_view_positions(&c->view, positions, count, &count) != XXBYTE_STATUS_OK) return NULL;
    size_t at = 0;
    for (size_t j = 0; j < n->count; j++)
    {
        uint32_t offset = n->ops[j].offset;
        while (at < count && positions[at].end <= offset) ++at;
        lines[j] = at < count && positions[at].start <= offset ? positions[at].line : -1;
    }
    return lines;
}
/* 1: implicit copy, 0: not, -1: work limit. */
static int copy_implicit(py_source *s, const py_code *c, const int32_t *lines, uint32_t at)
{
    const py_norm *n = &c->norm;
    int32_t line = lines[at];
    bool entered = !copy_closed(n, at);
    if ((n->ops[at].flags | n->ops[at + 1].flags) & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP | PY_LEGACY_DEAD)) return 0;
    if (line < 0 || lines[at + 1] != line || (entered && (!at || lines[at - 1] != line))) return 0;
    for (uint32_t j = 0; j < n->count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = n->ops + j;
        if (!(p->flags & (PY_JUMP | PY_SETUP))) continue;
        if (p->target == at + 1) return 0;
        if (p->target != at) continue;
        if (lines[j] != line) return 0;
        entered = true;
    }
    return entered ? 1 : 0;
}
static bool copies(py_source *s, py_code *c)
{
    const py_norm *n = &c->norm;
    if ((c->view.mode != XXBYTE_PYTHON_MODE(3, 10) && c->view.mode != XXBYTE_PYTHON_MODE(3, 11))
        || py_clone_map(s, c) || c->view.exception_table_size || c->exception_count || n->generator
        || (c->view.metadata.flags & (0x20u | 0x80u | 0x200u)) || n->count < 4 || n->count > PY_MAX_OPS
        || n->count > s->work) return false;
    s->work -= n->count;
    unsigned found = 0;
    for (uint32_t j = 0; j < n->count; j++)
        if (n->ops[j].flags & (PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR | PY_ASYNC_FOR)) return false;
    int32_t *lines = copy_lines(s, c);
    if (!lines) return false;
    for (uint32_t j = 0; j + 1 < n->count; j++)
    {
        if (!s->work) return false;
        --s->work;
        if (!copy_none(s, c, j)) continue;
        int r = copy_implicit(s, c, lines, j);
        /* An explicit "return None" of the source: no claim. */
        if (r <= 0) return false;
        ++found;
        ++j;
    }
    if (found < 2) return false;
    if (!s->k95_copies)
    {
        s->k95_copies = (const py_op **)xdc_arena_alloc(&s->arena, (s->count ? s->count : 1) * sizeof(*s->k95_copies));
        if (!s->k95_copies) return false;
    }
    if (s->k95_copy_count >= s->count) return false;
    s->k95_copies[s->k95_copy_count++] = n->ops;
    return true;
}
bool py_k95_copies(const py_source *s, const py_code *c)
{
    for (size_t i = 0; s->k95_copies && i < s->k95_copy_count; i++)
        if (s->k95_copies[i] == c->norm.ops) return true;
    return false;
}
static bool copies_order(py_source *s, py_code *c)
{
    xxdecompiler_unit_code_result saved = *c->result;
    if (!copies(s, c)) { *c->result = saved; return false; }
    if (py_scope_order(s, c))
    {
        c->result->reason[0] = 0;
        c->result->opcode[0] = 0;
        c->result->offset = 0;
        return true;
    }
    --s->k95_copy_count;
    *c->result = saved;
    return false;
}
bool py_k95_order(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || c->class_body
        || c == s->codes + s->root || !c->first || c->type_scope || c->type_class || !s->work || s->arena.status != XXDECOMPILER_OK)
        return false;
    if (c->view.metadata.flags & 0x200u) return false;
    k95 *k = (k95 *)xdc_arena_alloc(&s->arena, sizeof(*k));
    if (!k) return false;
    memset(k, 0, sizeof(*k));
    k->s = s;
    k->c = c;
    xxdecompiler_unit_code_result saved = *c->result;
    merge(k, c->first, NULL, 0);
    if (k->merges && proven(k))
    {
        c->last = NULL;
        for (py_stmt *x = c->first; x; x = x->next) c->last = x;
        c->result->reason[0] = 0;
        c->result->opcode[0] = 0;
        c->result->offset = 0;
        return true;
    }
    undo(k);
    c->last = NULL;
    for (py_stmt *x = c->first; x; x = x->next) c->last = x;
    *c->result = saved;
    return copies_order(s, c);
}
/* py_plain_chain's final continuation "LOAD_CONST None; RETURN_VALUE" at
 * failure. 3.10, 3.12 and 3.13 copy the implicit return of the body into the
 * true suite (and into the cleanup); an explicit "return None" after the if
 * has a line of its own, is not copied for the conditional false edge, and
 * the suite falls into it. */
bool py_k95_chain_falloff(const py_code *c, uint32_t failure)
{
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 11)) return true;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return true;
    return failure && failure < c->norm.count && (c->norm.ops[failure - 1].flags & PY_STOP);
}
bool py_k95_chain_implicit(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13);
}
bool py_k95_chain_stub(py_source *s, const py_code *c, uint32_t suffix, uint32_t target, uint32_t end)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || suffix >= target || target + 2 != end || end > c->norm.count) return false;
    uint32_t length = target - suffix;
    if (length > K95_COPY + 1 || length > c->norm.count - end) return false;
    const py_op *ops = c->norm.ops;
    for (uint32_t j = 0; j < length; j++)
    {
        const py_op *x = ops + suffix + j, *y = ops + end + j;
        if ((x->flags & (PY_JUMP | PY_COND | PY_SETUP)) || x->id != y->id || x->arg != y->arg || x->flags != y->flags
            || x->raw_opcode != y->raw_opcode || x->raw_arg != y->raw_arg || x->raw.id != y->raw.id) return false;
        if (x->id != OP(STORE_FAST) && x->id != OP(LOAD_FAST) && x->id != OP(LOAD_FAST_CHECK)
            && x->id != OP(LOAD_CONST) && x->id != OP(RETURN_VALUE)) return false;
    }
    if (ops[target - 1].id != OP(RETURN_VALUE)) return false;
    /* Distinct instructions (3.12+ RETURN_CONST is two normalized ops). */
    unsigned instructions = 0;
    for (uint32_t j = suffix; j < target; j++)
        if (j == suffix || ops[j].offset != ops[j - 1].offset) ++instructions;
    if (instructions > K95_COPY) return false;
    /* Nothing enters the copy but the chain's last comparison. */
    if (c->norm.count > s->work) return false;
    s->work -= c->norm.count;
    for (uint32_t j = 0; j < c->norm.count; j++)
        if ((ops[j].flags & (PY_JUMP | PY_SETUP)) && ops[j].target > suffix && ops[j].target < target) return false;
    return true;
}
bool py_k95_chain_end(const py_code *c, uint32_t failure, uint32_t end)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14)
        && failure == end && end < c->norm.count;
}
