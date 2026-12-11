/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* K94: CPython 3.14 unverified objects of real compiled code (docs/PYTHON_K94.md). */
#include "xxdecompiler_python_k94.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_k91.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool k94_release(const py_code *c)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 14);
}

static const py_try_region *k94_body_try(const py_code *c, uint32_t body, uint32_t latch, uint32_t j)
{
    for (const py_try_region *r = c->tries; r; r = r->next)
        if (r->first >= body && r->first < latch && r->dispatch >= latch && j >= r->dispatch && j < r->after) return r;
    return NULL;
}

static bool k94_varint(const uint8_t *bytes, size_t size, size_t *at, uint32_t *value)
{
    uint32_t x = 0;
    unsigned steps = 0;
    uint8_t b;
    do
    {
        if (*at >= size || ++steps > 6 || x > (UINT32_MAX >> 6)) return false;
        b = bytes[(*at)++];
        x = (x << 6) | (b & 63);
    } while (b & 64);
    *value = x;
    return true;
}

/* The raw exception entry (index in table order) covering a code unit; -1 none, -2 malformed. */
static long k94_raw_entry(const py_code *c, uint32_t unit)
{
    size_t at = 0;
    long index = 0;
    while (at < c->view.exception_table_size)
    {
        uint32_t start, length, target, word;
        if (!k94_varint(c->view.exception_table, c->view.exception_table_size, &at, &start)
            || !k94_varint(c->view.exception_table, c->view.exception_table_size, &at, &length)
            || !k94_varint(c->view.exception_table, c->view.exception_table_size, &at, &target)
            || !k94_varint(c->view.exception_table, c->view.exception_table_size, &at, &word)) return -2;
        if (unit >= start && unit - start < length) return index;
        ++index;
    }
    return -1;
}

/* The lasti bit of the raw entry covering unit (false when none). */
static bool k94_raw_lasti(const py_code *c, uint32_t unit)
{
    size_t at = 0;
    while (at < c->view.exception_table_size)
    {
        uint32_t start, length, target, word;
        if (!k94_varint(c->view.exception_table, c->view.exception_table_size, &at, &start)
            || !k94_varint(c->view.exception_table, c->view.exception_table_size, &at, &length)
            || !k94_varint(c->view.exception_table, c->view.exception_table_size, &at, &target)
            || !k94_varint(c->view.exception_table, c->view.exception_table_size, &at, &word)) return false;
        if (unit >= start && unit - start < length) return (word & 1u) != 0;
    }
    return false;
}

bool py_k94_loop_exit_ranges(py_source *s, const py_code *c)
{
    if (!k94_release(c) || !c->view.exception_table_size) return true;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        const py_op *p = c->norm.ops + j;
        if (p->id != OP(END_FOR) || p->raw.size != 2) continue;
        if (!s->work) return false;
        --s->work;
        uint32_t unit = p->offset / 2;
        long a = k94_raw_entry(c, unit), b = k94_raw_entry(c, unit + 1);
        if (a == -2 || a != b) return false;
    }
    /* A None test (POP_JUMP_IF_NONE / POP_JUMP_IF_NOT_NONE) protected by a
     * try body's entry (no lasti) keeps its NOT_TAKEN in that entry (after a
     * TO_BOOL branch either spelling occurs); the normalized ranges alias the
     * NOT_TAKEN to the next operation, so the printed try could not tell. */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        const py_op *p = c->norm.ops + j;
        if (p->id != OP(POP_JUMP_IF_NONE) && p->id != OP(POP_JUMP_IF_NOT_NONE)) continue;
        if (!s->work) return false;
        --s->work;
        uint32_t unit = (p->offset + p->raw.size) / 2;
        long branch = k94_raw_entry(c, unit - 1);
        if (branch == -2) return false;
        if (branch >= 0 && !k94_raw_lasti(c, unit - 1) && k94_raw_entry(c, unit) != branch) return false;
    }
    return true;
}

bool py_k94_loop_tries(py_source *s, const py_code *c, uint32_t first, uint32_t body, uint32_t latch, uint32_t exit)
{
    if (!k94_release(c) || !s || c->norm.generator || !c->exception_count || !c->exceptions
        || first >= body || body >= latch || latch + 1 != exit || exit > c->norm.count) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->first < exit && e->end > first)
        {
            /* Only try statements of the body: never the decision or the latch. */
            if (e->first < body || e->end > latch || e->depth != c->expression_base)
            {
                bool cleanup = false;
                for (const py_try_region *r = c->tries; r; r = r->next)
                    if (r->first >= body && r->first < latch && e->first >= r->dispatch && e->end <= r->after) cleanup = true;
                if (!cleanup) return false;
            }
        }
        else if (e->target >= first && e->target < exit) return false;
    }
    /* The normalized ranges alias a NOT_TAKEN to the operation after it, and
     * whether the compiler protects it depends on the block it starts. Only
     * a NOT_TAKEN with the protection of the branch before it and of the
     * operation after it has one spelling; anything else is not admitted. */
    for (uint32_t j = 0; j + 1 < c->norm.count; j++)
    {
        const py_op *p = c->norm.ops + j;
        if (!(p->flags & PY_COND) || p->id == OP(FOR_ITER) || p->id == OP(SEND)) continue;
        if (!s->work) return false;
        --s->work;
        uint32_t unit = (p->offset + p->raw.size) / 2;
        long branch = k94_raw_entry(c, unit - 1), marker = k94_raw_entry(c, unit), next = k94_raw_entry(c, unit + 1);
        if (branch == -2 || branch != marker || marker != next) return false;
    }
    /* 3.14 threads a conditional jump that reaches an unconditional jump
     * to that jump's target: a branch aimed at one is not compiler output
     * (its recovered source would thread it). */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        const py_op *p = c->norm.ops + j;
        if (!(p->flags & PY_COND) || !(p->flags & PY_JUMP) || p->id == OP(FOR_ITER) || p->id == OP(SEND)
            || p->target >= c->norm.count) continue;
        if (!s->work) return false;
        --s->work;
        if ((c->norm.ops[p->target].flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP) return false;
    }
    /* 3.14 copies a small exit block into every unconditional jump that
     * reaches it: such a jump out of the loop (a handler's break) is not
     * compiler output, and its source spelling would differ. */
    for (uint32_t j = first; j < c->norm.count; j++)
    {
        const py_op *p = c->norm.ops + j;
        if (!(p->flags & PY_JUMP) || (p->flags & PY_COND) || p->target < exit || p->target >= c->norm.count) continue;
        if (!s->work) return false;
        --s->work;
        if (py_k91_small_exit(s, c, p->target)) return false;
    }
    /* Every region of the body starts and is protected inside it. */
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->first < exit && r->protected_end > first
            && (r->first < body || r->protected_end > latch)) return false;
    }
    return true;
}

bool py_k94_loop_entry(const py_code *c, uint32_t body, uint32_t latch, uint32_t j, uint32_t target)
{
    if (!k94_release(c)) return false;
    const py_try_region *r = k94_body_try(c, body, latch, j);
    /* A handler that completes resumes at the try statement's join: the end
     * of its protected suite, before the latch (a try that ends the body
     * resumes at the loop header instead). */
    return r && target > r->first && target == r->protected_end && target < latch;
}

#define K94_LINE_CAP 256u
typedef struct k94_lines
{
    py_source *s;
    py_code *c;
    uint32_t ops[K94_LINE_CAP];
    py_expr *nodes[K94_LINE_CAP];
    bool statement[K94_LINE_CAP]; /* the store belongs to a statement: separate lines already */
    size_t count;
    bool ok;
} k94_lines;

static int32_t k94_line_at(const py_code *c, uint32_t offset)
{
    size_t lo = 0, hi = c->release314->position_count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        const xxbyte_python_position *p = c->release314->positions + mid;
        if (offset < p->start) hi = mid;
        else if (offset >= p->end) lo = mid + 1;
        else return p->line;
    }
    return -1;
}

static void k94_lines_expr(k94_lines *l, py_expr *e, unsigned depth)
{
    if (!e || !l->ok) return;
    if (depth > 100 || !l->s->work) { l->ok = false; return; }
    --l->s->work;
    /* Independent bodies and other printed orders keep their own layouts. */
    if (e->kind == PE_FUNCTION || e->kind == PE_CLASS || e->kind == PE_GENEXPR || e->kind == PE_COMPREHENSION
        || e->kind == PE_ANNOTATION) return;
    if (e->kind == PE_NAME && (e->flags & 0x200u))
        for (size_t i = 0; i < l->count; i++)
        {
            if (!l->s->work) { l->ok = false; return; }
            --l->s->work;
            if (e->first_op == l->ops[i] && l->c->owners[l->ops[i]] == e->identity && !l->nodes[i]) l->nodes[i] = e;
        }
    k94_lines_expr(l, e->a, depth + 1);
    k94_lines_expr(l, e->b, depth + 1);
    k94_lines_expr(l, e->c, depth + 1);
    for (size_t i = 0; i < e->count && e->items; i++) k94_lines_expr(l, e->items[i], depth + 1);
}

static void k94_lines_suite(k94_lines *l, py_stmt *st, unsigned depth)
{
    if (depth > 64) { l->ok = false; return; }
    for (; st && l->ok; st = st->next)
    {
        if (!l->s->work) { l->ok = false; return; }
        --l->s->work;
        for (size_t i = 0; i < l->count; i++)
            if (l->c->owners[l->ops[i] - 1] == st->identity) l->statement[i] = true;
        k94_lines_expr(l, st->a, 0);
        k94_lines_expr(l, st->b, 0);
        k94_lines_expr(l, st->c, 0);
        k94_lines_suite(l, st->body, depth + 1);
        k94_lines_suite(l, st->orelse, depth + 1);
        k94_lines_suite(l, st->finalbody, depth + 1);
        for (py_handler *h = st->handlers; h; h = h->next)
        {
            k94_lines_expr(l, h->type, 0);
            k94_lines_expr(l, h->name, 0);
            k94_lines_suite(l, h->body, depth + 1);
        }
    }
}

bool py_k94_store_lines(py_source *s, py_code *c)
{
    if (!k94_release(c) || !c->release314 || c->release314->k94_store_lines || !c->first) return false;
    c->release314->k94_store_lines = true;
    if (!c->release314->positions)
    {
        size_t count = 0;
        if (xxbyte_python_view_positions(&c->view, NULL, 0, &count) != XXBYTE_STATUS_OK || !count || count > 32768u) return false;
        c->release314->positions = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, count * sizeof(xxbyte_python_position));
        if (!c->release314->positions || xxbyte_python_view_positions(&c->view, c->release314->positions, count,
                &c->release314->position_count) != XXBYTE_STATUS_OK || c->release314->position_count != count) return false;
    }
    k94_lines l;
    memset(&l, 0, sizeof(l));
    l.s = s; l.c = c; l.ok = true;
    for (uint32_t i = 1; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *a = c->norm.ops + i - 1, *b = a + 1;
        /* The restore of an inlined comprehension whose value stays on the
         * stack (POP_ITER; SWAP 2; STORE_FAST) and the next local read of the
         * same expression: unfused although both operands are below 16, so the
         * compiler saw two lines (STORE_FAST_LOAD_FAST forms within one line). */
        if (i < 3 || a->raw.id != OP(STORE_FAST) || b->id != OP(LOAD_FAST) || a->offset == b->offset
            || a[-1].raw.id != OP(SWAP) || a[-1].raw_arg != 2 || a[-2].raw.id != OP(POP_ITER)
            || a->arg >= 16 || b->arg >= 16 || ((a->flags | b->flags) & (PY_JUMP | PY_COND | PY_GEN_SKIP))) continue;
        int32_t first = k94_line_at(c, a->offset), second = k94_line_at(c, b->offset);
        if (first < 0 || second < 0 || first == second) continue;
        if (l.count == K94_LINE_CAP) return false;
        l.ops[l.count++] = i;
    }
    if (!l.count) return false;
    k94_lines_suite(&l, c->first, 0);
    if (!l.ok) return false;
    bool changed = false;
    for (size_t i = 0; i < l.count; i++)
        if (l.nodes[i] && !l.statement[i] && !l.nodes[i]->layout_break) l.nodes[i]->layout_break = true, changed = true;
    if (changed) c->release314->layout_lines = true;
    return changed;
}

bool py_k94_no_fallthrough(const py_code *c, uint32_t first, uint32_t i)
{
    if (!k94_release(c) || i > c->norm.count || first >= i) return false;
    for (uint32_t j = i; j-- > first;)
    {
        if (c->norm.ops[j].flags & PY_STOP)
        {
            /* No jump of the suite enters the instructions after its exit. */
            for (uint32_t k = first; k < j; k++)
                if ((c->norm.ops[k].flags & PY_JUMP) && c->norm.ops[k].target > j && c->norm.ops[k].target <= i) return false;
            return true;
        }
        if (c->owners[j] != PY_NO_INDEX && c->owners[j]) return false;
    }
    return false;
}

static uint32_t k94_gen_header(const py_code *c)
{
    uint32_t header = PY_NO_INDEX;
    unsigned loops = 0, tests = 0;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        const py_op *p = c->norm.ops + i;
        if (p->flags & PY_ASYNC_FOR) return PY_NO_INDEX;
        if (p->id == OP(FOR_ITER)) { header = i; ++loops; }
        else if (p->flags & PY_COND) ++tests;
    }
    return loops == 1 && tests == 1 ? header : PY_NO_INDEX;
}

bool py_k94_gen_lines(py_source *s, py_code *c)
{
    if (!k94_release(c) || !s || !c->genexpr || !c->release314 || c->gen_filter_lines || c->release314->k94_gen_lines) return false;
    uint32_t header = k94_gen_header(c);
    if (header == PY_NO_INDEX || header + 3 >= c->norm.count) return false;
    const py_op *store = c->norm.ops + header + 1, *load = store + 1;
    /* The loop target and the filter's first read are separate instructions
     * although both operands are below 16: the filter is on another line. */
    if (store->id != OP(STORE_FAST) || store->raw.id != OP(STORE_FAST) || load->id != OP(LOAD_FAST)
        || (load->raw.id != OP(LOAD_FAST) && load->raw.id != OP(LOAD_FAST_BORROW)) || store->offset == load->offset
        || store->arg >= 16 || load->arg >= 16) return false;
    for (uint32_t i = header + 2; i < c->norm.count; i++)
    {
        const py_op *p = c->norm.ops + i;
        if (p->flags & PY_JUMP)
        {
            if (!(p->flags & PY_COND)) return false;
            break; /* the filter test reached before any other branch */
        }
    }
    c->gen_filter_lines = true;
    c->release314->k94_gen_lines = true;
    return true;
}

void py_k94_gen_groups(const py_code *c, uint32_t *group, size_t n)
{
    if (!k94_release(c) || !c->release314 || !c->release314->k94_gen_lines) return;
    uint32_t header = k94_gen_header(c);
    if (header != PY_NO_INDEX && header + 1 < n) group[header + 1] = 2; /* the for clause's own line */
}

static bool k94_checked_group(const py_code *c, uint32_t group)
{
    unsigned count = c->release314->k94_machinery;
    if (count > 4) return true;
    for (unsigned k = 0; k < count; k++)
        if (c->release314->k94_groups[k] == group) return true;
    return false;
}

long py_k94_fusion(const py_code *c, const uint8_t *load, const uint8_t *half, const uint32_t *mi, const uint32_t *group,
    size_t n, uint32_t *first)
{
    if (!k94_release(c) || !c->release314 || !c->release314->k94_machinery) return 0;
    /* Which pair fuses does not move code; the number of fused pairs moves
     * every later offset (exception table, jump targets). Compare the counts
     * per checked line group. */
    for (unsigned g = 0; g < 5; g++)
    {
        uint32_t want = g < 4 && g < c->release314->k94_machinery ? c->release314->k94_groups[g] : 0;
        if (g < 4 ? g >= c->release314->k94_machinery : c->release314->k94_machinery <= 4) continue;
        long modelled = 0, actual = 0;
        uint32_t at = PY_NO_INDEX;
        for (size_t i = 0; i + 1 < n; i++)
        {
            const py_op *a = c->norm.ops + i;
            bool store = a->id == OP(STORE_FAST) && (a->raw.id == OP(STORE_FAST) || a->raw.id == OP(STORE_FAST_LOAD_FAST)
                || a->raw.id == OP(STORE_FAST_STORE_FAST));
            if (!load[i + 1] || (!load[i] && !store) || (g < 4 && group[i + 1] != want)) continue;
            bool m = mi[i + 1] == i, x = half[i] == 1 && half[i + 1] == 2;
            modelled += m;
            actual += x;
            if (m != x && at == PY_NO_INDEX) at = (uint32_t)i;
        }
        if (modelled != actual)
        {
            if (*first == PY_NO_INDEX || *first > at) *first = at;
            return 1;
        }
    }
    return 0;
}

bool py_k94_machinery(py_code *c, const uint32_t *group, size_t i)
{
    if (!k94_release(c) || group[i] || !c->release314 || !i || i + 1 >= c->norm.count) return false;
    /* A node the printed expression absorbs (a conversion held by its
     * format, a call's keyword-name tuple, a slice's implicit None bound, the
     * iterator of a for statement): an operation between operations of one
     * line group, not a line marker or branch. */
    const py_op *p = c->norm.ops + i;
    if (!group[i - 1] || p->id == OP(NOP) || (p->flags & (PY_JUMP | PY_STOP | PY_SETUP))) return false;
    size_t j = i + 1;
    while (j < c->norm.count && j < i + 8 && !group[j]) ++j;
    if (j >= c->norm.count || group[j] != group[i - 1]) return false;
    /* The statement around the operation: the group of the operation before it. */
    uint32_t g = group[i - 1];
    if (!k94_checked_group(c, g) || !c->release314->k94_machinery)
    {
        if (c->release314->k94_machinery < 4) c->release314->k94_groups[c->release314->k94_machinery] = g;
        if (c->release314->k94_machinery <= 4) ++c->release314->k94_machinery;
    }
    return true;
}

void py_k94_super_owners(py_code *c, const py_expr *cls, const py_expr *self, const py_expr *call)
{
    if (!k94_release(c) || !c->owners || !cls || !self || !call) return;
    const py_expr *parts[2] = {cls, self};
    for (size_t j = 0; j < 2; j++)
    {
        uint32_t at = parts[j]->first_op;
        if (at < c->norm.count && c->owners[at] == parts[j]->identity) c->owners[at] = call->identity;
    }
}
