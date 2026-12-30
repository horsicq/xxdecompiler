/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k98.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_k86.h"
#include "xxdecompiler_python_k91.h"
#include <stdlib.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

/* ---- K98: indexed 3.14 table-order policy ---------------------------------- */

typedef struct k98_entry { uint64_t hash; uint32_t slot; } k98_entry;
struct k98_pool
{
    py_source *s;
    py_code *c;
    uint32_t n;
    xxbyte_python_object *objects;
    k98_entry *entries;   /* sorted by (hash, slot) */
    uint8_t *mark;        /* per slot: marked by the current load */
    uint32_t *marked;     /* slots marked by the current load */
    uint32_t marked_count;
};
typedef struct k98_pool k98_pool;

static bool tick(py_source *s) { if (!s->work) return false; --s->work; return true; }
static uint64_t mix(uint64_t h, uint64_t v)
{
    h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    return h * 0xFF51AFD7ED558CCDull;
}
static bool is_int(xxbyte_python_object_kind k) { return k == XXBYTE_PYTHON_OBJECT_INT || k == XXBYTE_PYTHON_OBJECT_LONG; }
enum { TAG_INT = 1000, TAG_BIGINT, TAG_IDENTITY, TAG_FAIL };

/* Shallow value hash: equal under py314_same_value implies equal hash. Scalars
 * hash their value, containers only kind and length, every other kind (and an
 * unreadable object) its identity, since py314_same_value equates those only
 * when they are the same object. */
static uint64_t shallow(py_source *s, xxbyte_python_object o, xxbyte_python_object_desc *d, bool *ok)
{
    *ok = xxbyte_python_object_info(s->file, o, d) == XXBYTE_STATUS_OK;
    if (!*ok) return mix(TAG_FAIL, o);
    if (is_int(d->kind))
        return (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) ? mix(TAG_INT, (uint64_t)d->int64_value) : (uint64_t)TAG_BIGINT;
    switch (d->kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS: return (uint64_t)d->kind;
    case XXBYTE_PYTHON_OBJECT_FLOAT: return mix((uint64_t)d->kind, d->real_bits);
    case XXBYTE_PYTHON_OBJECT_COMPLEX: return mix(mix((uint64_t)d->kind, d->real_bits), d->imag_bits);
    case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        uint64_t h = mix((uint64_t)d->kind, d->count);
        const uint8_t *p;
        if (d->count && xxbyte_python_string_bytes(s->file, o, 0, d->count, &p) == XXBYTE_STATUS_OK)
            for (uint32_t i = 0; i < d->count; i++) h = (h ^ p[i]) * 0x100000001B3ull;
        return h;
    }
    case XXBYTE_PYTHON_OBJECT_TUPLE: case XXBYTE_PYTHON_OBJECT_FROZENSET: return mix((uint64_t)d->kind, d->count);
    default: return mix(TAG_IDENTITY, o);
    }
}
/* Value hash: a tuple or frozenset adds the shallow hashes of its items. */
static bool value_hash(py_source *s, xxbyte_python_object o, uint64_t *hash, xxbyte_python_object_desc *d, bool *readable)
{
    if (!tick(s)) return false;
    uint64_t h = shallow(s, o, d, readable);
    if (*readable && (d->kind == XXBYTE_PYTHON_OBJECT_TUPLE || d->kind == XXBYTE_PYTHON_OBJECT_FROZENSET))
    {
        uint64_t items = h;
        for (uint32_t i = 0; i < d->count; i++)
        {
            xxbyte_python_object child;
            xxbyte_python_object_desc x;
            bool ok;
            if (!tick(s)) return false;
            if (xxbyte_python_object_child(s->file, o, i, &child) != XXBYTE_STATUS_OK) { items = h; break; }
            items = mix(items, shallow(s, child, &x, &ok));
        }
        h = items;
    }
    *hash = h;
    return true;
}
static int entry_compare(const void *a, const void *b)
{
    const k98_entry *x = (const k98_entry *)a, *y = (const k98_entry *)b;
    if (x->hash != y->hash) return x->hash < y->hash ? -1 : 1;
    return x->slot < y->slot ? -1 : x->slot > y->slot;
}
static int first_entry(k98_pool *p, uint64_t h, uint32_t *at);
static void mark(k98_pool *p, uint32_t slot)
{
    if (p->mark[slot]) return;
    p->mark[slot] = 1;
    p->marked[p->marked_count++] = slot;
}
/* Marks every slot that the scan's constant_contains or py314_contains_value
 * finds in node (at nesting depth depth below the loaded constant): identity
 * up to depth 65, value equality up to depth 64, parts of tuples, frozensets
 * and slices up to depth 64. false on exhausted work. */
static bool visit(k98_pool *p, xxbyte_python_object node, unsigned depth)
{
    uint64_t h;
    xxbyte_python_object_desc d;
    bool readable;
    if (!value_hash(p->s, node, &h, &d, &readable)) return false;
    uint32_t lo;
    if (first_entry(p, h, &lo) < 0) return false;
    for (; lo < p->n && p->entries[lo].hash == h; lo++)
    {
        uint32_t slot = p->entries[lo].slot;
        if (!tick(p->s)) return false;
        if (p->mark[slot]) continue;
        if (p->objects[slot] == node || (depth <= 64 && py314_same_value(p->s, node, p->objects[slot], 0))) mark(p, slot);
    }
    if (depth > 64 || !readable
        || (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET && d.kind != XXBYTE_PYTHON_OBJECT_SLICE))
        return true;
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(p->s->file, node, i, &child) == XXBYTE_STATUS_OK && !visit(p, child, depth + 1)) return false;
        if (!p->s->work) return false;
    }
    return true;
}
/* Slots the constant in slot arg uses (see visit); the marks stay until clear(). */
static bool uses(k98_pool *p, uint32_t arg)
{
    return arg < p->n && visit(p, p->objects[arg], 0);
}
static void clear(k98_pool *p)
{
    for (uint32_t i = 0; i < p->marked_count; i++) p->mark[p->marked[i]] = 0;
    p->marked_count = 0;
}
/* Source line of the instruction at offset (3.14 positions), -1 when unknown. */
static int32_t k98_line(const py_code *c, uint32_t offset)
{
    size_t lo = 0, hi = c->release314->position_count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        const xxbyte_python_position *q = c->release314->positions + mid;
        if (offset < q->start) hi = mid;
        else if (offset >= q->end) lo = mid + 1;
        else return q->line;
    }
    return -1;
}
static bool constant_load(const py_op *op)
{
    return op->id == OP(LOAD_CONST) || op->id == OP(KW_NAMES) || ((op->flags & PY314_FAST_PATH) && op->raw.id == OP(LOAD_CONST));
}

/* The cached value index of c's pool; NULL with *exhausted when the work
 * budget ran out, NULL alone when it does not apply (allocation, oversized). */
static k98_pool *pool_index(py_source *s, py_code *c, bool *exhausted)
{
    *exhausted = false;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->release314) return NULL;
    if (c->release314->k98_pool) return c->release314->k98_pool->s == s ? c->release314->k98_pool : NULL;
    uint32_t n = c->view.metadata.const_count;
    if (n > PY_MAX_OPS) return NULL;
    k98_pool *p = (k98_pool *)xdc_arena_alloc(&s->arena, sizeof(*p));
    if (!p) return NULL;
    memset(p, 0, sizeof(*p));
    p->s = s; p->c = c; p->n = n;
    size_t m = n ? n : 1;
    p->objects = (xxbyte_python_object *)xdc_arena_alloc(&s->arena, m * sizeof(*p->objects));
    p->entries = (k98_entry *)xdc_arena_alloc(&s->arena, m * sizeof(*p->entries));
    p->mark = (uint8_t *)xdc_arena_alloc(&s->arena, m);
    p->marked = (uint32_t *)xdc_arena_alloc(&s->arena, m * sizeof(*p->marked));
    if (!p->objects || !p->entries || !p->mark || !p->marked) return NULL;
    memset(p->mark, 0, m);
    for (uint32_t i = 0; i < n; i++)
    {
        xxbyte_python_object_desc d;
        bool readable;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &p->objects[i]) != XXBYTE_STATUS_OK)
            return NULL;
        if (!value_hash(s, p->objects[i], &p->entries[i].hash, &d, &readable)) { *exhausted = true; return NULL; }
        p->entries[i].slot = i;
    }
    /* Charge a comparison-sort upper bound, independent of the C runtime. */
    size_t levels = 0;
    for (uint32_t i = n; i; i >>= 1) ++levels;
    if (n && levels > s->work / n) { *exhausted = true; return NULL; }
    s->work -= (size_t)n * levels;
    if (n) qsort(p->entries, n, sizeof(*p->entries), entry_compare);
    c->release314->k98_pool = p;
    return p;
}
/* First candidate position of hash h in the sorted entries; n when absent. */
static int first_entry(k98_pool *p, uint64_t h, uint32_t *at)
{
    uint32_t lo = 0, hi = p->n;
    while (lo < hi)
    {
        if (!tick(p->s)) return -1;
        uint32_t mid = lo + (hi - lo) / 2;
        if (p->entries[mid].hash < h) lo = mid + 1; else hi = mid;
    }
    *at = lo;
    return 0;
}

uint32_t py_k98_pool_find(py_source *s, py_code *c, xxbyte_python_object object)
{
    bool exhausted;
    k98_pool *p = pool_index(s, c, &exhausted);
    if (!p) return exhausted ? UINT32_MAX - 1 : UINT32_MAX - 2;
    uint64_t h;
    xxbyte_python_object_desc d;
    bool readable;
    uint32_t at;
    if (!value_hash(s, object, &h, &d, &readable) || first_entry(p, h, &at) < 0) return UINT32_MAX - 1;
    /* Entries of one hash are in slot order: the first match is the lowest slot. */
    for (; at < p->n && p->entries[at].hash == h; at++)
    {
        if (!s->work) return UINT32_MAX - 1;
        if (py314_same_value(s, p->objects[p->entries[at].slot], object, 0)) return p->entries[at].slot;
    }
    return s->work ? UINT32_MAX : UINT32_MAX - 1;
}

int py_k98_pool314(py_source *s, py_code *c, size_t index, bool class_body, bool expanded_call)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->release314) return 2;
    bool exhausted;
    k98_pool *p = pool_index(s, c, &exhausted);
    if (!p) return exhausted ? -1 : 2;
    uint32_t n = p->n;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)n + 1);
    uint8_t *used = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)n + 1);
    uint8_t *names = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)c->view.metadata.name_count + 1);
    if (!seen || !used || !names) return -1;
    memset(seen, 0, (size_t)n + 1);
    memset(used, 0, (size_t)n + 1);
    memset(names, 0, (size_t)c->view.metadata.name_count + 1);

    /* First-use order (the scan's first loop). */
    if (index != s->root && !class_body) seen[0] = 1;
    if (c->release314->folded) seen[0] = 1;
    if (c->gen_dead_constant && n > 1) seen[1] = 1;
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *op = c->norm.ops + i;
        if (!tick(s)) return -1;
        if (op->id == OP(LOAD_SMALL_INT))
        {
            uint32_t slot = py314_small_index(s, c, op->arg);
            if (c->result->reason[0]) return 0;
            if (slot != UINT32_MAX) seen[slot] = 1;
            continue;
        }
        if (!constant_load(op)) continue;
        if (i + 1 < c->norm.count && c->norm.ops[i + 1].raw.id == OP(RETURN_VALUE) && py314_none_slot(s, c, op->arg)) continue;
        xxbyte_python_object_desc d;
        if (op->arg >= n || xxbyte_python_object_info(s->file, p->objects[op->arg], &d) != XXBYTE_STATUS_OK) return -1;
        if (!uses(p, op->arg)) return -1;
        for (uint32_t k = 0; k < p->marked_count; k++) seen[p->marked[k]] = 1;
        clear(p);
        bool late_checked = false;
        for (uint32_t slot = 0; slot < op->arg; slot++)
        {
            if (seen[slot]) continue;
            if (!tick(s)) return -1;
            if (!late_checked && (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET
                    || d.kind == XXBYTE_PYTHON_OBJECT_SLICE))
            {
                (void)py314_late_constant(s, c, op->arg);
                late_checked = true;
            }
            if ((d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || (expanded_call && d.count)) && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET
                && d.kind != XXBYTE_PYTHON_OBJECT_CODE)
            {
                xxbyte_python_object_desc prior;
                if (xxbyte_python_object_info(s->file, p->objects[slot], &prior) != XXBYTE_STATUS_OK) return -1;
                if (prior.kind != XXBYTE_PYTHON_OBJECT_CODE && prior.kind != XXBYTE_PYTHON_OBJECT_NONE)
                {
                    if (py314_late_constant(s, c, op->arg)) continue;
                    if (py_history_constant(s, c, (uint32_t)i, slot)) continue;
                    if (!class_body && !c->type_scope && !c->type_class && n <= 256) continue;
                    py_reason(c->result, op, "constant first-use order retains optimizer history");
                    return 0;
                }
            }
        }
    }

    /* Constant tuples and frozensets are folded by the 3.14 optimizer and
     * appended to the pool in fold order. Fold order is the flow graph's
     * block order, which the final layout and the line table both follow
     * except for moved (cold) blocks and nested parts. A folded slot whose
     * first use is earlier in both the layout and the source lines than the
     * first use of a lower folded slot cannot come from the printed literals'
     * order. Every slot a load reaches (the constant and its nested parts)
     * counts as used there. Loads the code generator adds as they are emitted
     * (a call's keyword names, an import's from-list, a class pattern's
     * attribute names, a class body's __static_attributes__) are not folds, and
     * their slots were allocated by the code generator wherever they recur. */
    if (!c->release314->positions)
    {
        size_t count = 0;
        if (xxbyte_python_view_positions(&c->view, NULL, 0, &count) == XXBYTE_STATUS_OK && count && count <= 32768u)
        {
            c->release314->positions = (xxbyte_python_position *)xdc_arena_alloc(&s->arena, count * sizeof(xxbyte_python_position));
            if (!c->release314->positions) return -1;
            if (xxbyte_python_view_positions(&c->view, c->release314->positions, count, &c->release314->position_count) != XXBYTE_STATUS_OK
                || c->release314->position_count != count)
                c->release314->positions = NULL, c->release314->position_count = 0;
        }
    }
    if (c->release314->positions && c->release314->position_count)
    {
        uint32_t *first_offset = (uint32_t *)xdc_arena_alloc(&s->arena, (n ? n : 1) * sizeof(uint32_t));
        int32_t *first_line = (int32_t *)xdc_arena_alloc(&s->arena, (n ? n : 1) * sizeof(int32_t));
        uint8_t *generated = (uint8_t *)xdc_arena_alloc(&s->arena, n ? n : 1);
        if (!first_offset || !first_line || !generated) return -1;
        memset(generated, 0, n ? n : 1);
        for (uint32_t k = 0; k < n; k++) { first_offset[k] = UINT32_MAX; first_line[k] = INT32_MAX; }
        for (size_t i = 0; i < c->norm.count; i++)
        {
            const py_op *op = c->norm.ops + i;
            if (!tick(s)) return -1;
            if (!constant_load(op) || op->arg >= n) continue;
            if (i + 1 < c->norm.count)
            {
                const py_op *next = c->norm.ops + i + 1;
                if (next->id == OP(CALL_KW) || next->id == OP(IMPORT_NAME) || next->id == OP(MATCH_CLASS)) { generated[op->arg] = 1; continue; }
                if (next->id == OP(STORE_NAME))
                {
                    xxbyte_python_object name;
                    const char *text = xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], next->arg, &name)
                        == XXBYTE_STATUS_OK ? py_text(s, name, false) : NULL;
                    if (!text) return -1;
                    if (!strcmp(text, "__static_attributes__")) { generated[op->arg] = 1; continue; }
                }
            }
            int32_t line = k98_line(c, op->offset);
            if (!uses(p, op->arg)) { clear(p); return -1; }
            for (uint32_t k = 0; k <= p->marked_count; k++)
            {
                uint32_t slot = k < p->marked_count ? p->marked[k] : op->arg;
                if (op->offset < first_offset[slot]) first_offset[slot] = op->offset;
                if (line >= 0 && line < first_line[slot]) first_line[slot] = line;
            }
            clear(p);
        }
        uint32_t *folded = (uint32_t *)xdc_arena_alloc(&s->arena, (n ? n : 1) * sizeof(uint32_t));
        uint32_t count = 0;
        if (!folded) return -1;
        for (uint32_t k = 0; k < n; k++)
        {
            xxbyte_python_object_desc d;
            if (!tick(s)) return -1;
            if (generated[k] || first_offset[k] == UINT32_MAX || first_line[k] == INT32_MAX) continue;
            if (xxbyte_python_object_info(s->file, p->objects[k], &d) != XXBYTE_STATUS_OK) return -1;
            if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET) folded[count++] = k;
        }
        for (uint32_t x = 0; x < count; x++)
            for (uint32_t y = x + 1; y < count; y++)
            {
                if (!tick(s)) return -1;
                if (first_offset[folded[y]] < first_offset[folded[x]] && first_line[folded[y]] < first_line[folded[x]])
                {
                    py_reason(c->result, NULL, "folded constant order retains optimizer history");
                    return 0;
                }
            }
    }

    /* Unused constant slots (the scan's second loop). */
    if (n && index != s->root && !class_body) used[0] = 1;
    if (n && c->release314->folded) used[0] = 1;
    if (n > 1 && c->gen_dead_constant) used[1] = 1;
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *op = c->norm.ops + i;
        if (!tick(s)) return -1;
        if (op->id == OP(LOAD_SMALL_INT))
        {
            uint32_t slot = py314_small_index(s, c, op->arg);
            if (slot < n) used[slot] = 1;
        }
        if (constant_load(op) || py_k91_suspension_none(c, op))
        {
            if (op->arg >= n || !uses(p, op->arg)) return -1;
            for (uint32_t k = 0; k < p->marked_count; k++) used[p->marked[k]] = 1;
            if (!used[0] && py314_set_negation_zero(s, c, i, p->objects[op->arg])) used[0] = 1;
            clear(p);
        }
    }
    for (uint32_t constant = 0; constant < n; constant++)
        if (!used[constant])
        {
            py_reason(c->result, NULL, "unused constant slot requires optimizer-history recovery");
            return 0;
        }

    /* Unused name slots. */
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *op = c->norm.ops + i;
        if (!tick(s)) return -1;
        if (op->raw.operand_count && op->raw.operands[0].type == XXBYTE_OPERAND_INDEX && op->raw.operands[0].kind == XXBYTE_INDEX_NAME
            && op->arg < c->view.metadata.name_count) names[op->arg] = 1;
    }
    for (uint32_t name = 0; name < c->view.metadata.name_count; name++)
        if (!names[name])
        {
            py_reason(c->result, NULL, "unused name slot requires optimizer-history recovery");
            return 0;
        }
    return py_k86_pool_elements(s, c) ? 1 : 0; /* K86 */
}
/* K98: line groups of unprinted 3.14 exit-block copies (see the header). */
static bool k98_jump_target(py_source *s, const py_code *c, uint32_t at)
{
    for (size_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return false;
        --s->work;
        if ((c->norm.ops[j].flags & PY_JUMP) && c->norm.ops[j].target == at) return true;
    }
    return false;
}
void py_k98_exit_copy_groups(py_source *s, const py_code *c, uint32_t *group, size_t n)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || n != c->norm.count) return;
    const py_op *ops = c->norm.ops;
    for (size_t i = 1; i < n; i++)
    {
        if (group[i] || (ops[i - 1].flags & (PY_JUMP | PY_STOP)) || !py_k91_small_exit(s, c, (uint32_t)i)) continue;
        size_t len = 0;
        while (i + len < n && !(ops[i + len].id == OP(RETURN_VALUE) || ops[i + len].id == OP(RAISE_VARARGS))) ++len;
        ++len;
        if (i + len > n) return;
        bool unowned = true;
        for (size_t k = 0; k < len; k++)
            if (group[i + k]) unowned = false;
        if (!unowned) { i += len - 1; continue; }
        size_t found = n;
        bool agree = true;
        for (size_t j = 0; j + len <= n && agree; j++)
        {
            if (!s->work) return;
            --s->work;
            if (j == i || !group[j]) continue;
            bool same = true;
            for (size_t k = 0; k < len && same; k++)
            {
                if (!s->work) return;
                --s->work;
                const py_op *a = ops + i + k, *b = ops + j + k;
                same = a->id == b->id && a->arg == b->arg && group[j + k];
            }
            if (!same || !k98_jump_target(s, c, (uint32_t)j)) continue;
            if (found == n) found = j;
            else
                for (size_t k = 0; k < len; k++)
                    if (group[found + k] != group[j + k]) agree = false;
        }
        if (agree && found != n)
            for (size_t k = 0; k < len; k++) group[i + k] = group[found + k];
        i += len - 1;
    }
}
/* K98: inlined-comprehension restores never fuse (see the header). */
bool py_k98_restore_store(py_source *s, const py_code *c, size_t i)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return false;
    const py_op *ops = c->norm.ops;
    for (unsigned chain = 0; chain < 64; chain++)
    {
        if (i < 2 || i >= c->norm.count || ops[i].id != OP(STORE_FAST) || ops[i].raw.id != OP(STORE_FAST)
            || ops[i - 1].id != OP(SWAP) || ops[i - 1].arg != 2) return false;
        bool saved = false;
        for (size_t j = 0; j < i && !saved; j++)
        {
            if (!s->work) return false;
            --s->work;
            saved = ops[j].id == OP(LOAD_FAST_AND_CLEAR) && ops[j].arg == ops[i].arg;
        }
        if (!saved) return false;
        uint32_t before = ops[i - 2].id;
        if (before == OP(END_FOR) || before == OP(POP_ITER) || before == OP(END_ASYNC_FOR) || before == OP(POP_TOP)) return true;
        i -= 2;
    }
    return false;
}
/* K98: try statements whose continuation the 3.14 borrow pass leaves
 * unvisited although a handler falls through (see the header). */
static bool k98_exits(const py_stmt *st, unsigned depth)
{
    const py_stmt *last = st;
    if (!st || depth > 64) return false;
    for (unsigned guard = 0; last->next; guard++)
    {
        if (guard > 100000) return false;
        last = last->next;
    }
    if (last->kind == PS_RETURN || last->kind == PS_RAISE || last->kind == PS_BREAK || last->kind == PS_CONTINUE) return true;
    return last->kind == PS_IF && last->orelse && k98_exits(last->body, depth + 1) && k98_exits(last->orelse, depth + 1);
}
static bool k98_returns(const py_stmt *st)
{
    const py_stmt *last = st;
    if (!st) return false;
    for (unsigned guard = 0; last->next; guard++)
    {
        if (guard > 100000) return false;
        last = last->next;
    }
    return last->kind == PS_RETURN || last->kind == PS_RAISE;
}
bool py_k98_try_cut(const py_stmt *st)
{
    if (!st || st->kind != PS_TRY || !st->handlers || (st->flags & 3) || st->orelse || st->finalbody) return false;
    bool all = true, any = false, bare = false;
    for (const py_handler *h = st->handlers; h; h = h->next)
    {
        if (!k98_exits(h->body, 0)) all = false;
        if (k98_returns(h->body)) any = true;
        if (!h->next) bare = h->type == NULL;
    }
    return !all && (bare || any);
}
/* K98: small exit blocks copied into their jumps (see the header). */
bool py_k98_copied_exit(py_source *s, const py_code *c, uint32_t first)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && first < c->norm.count && py_k91_small_exit(s, c, first);
}
/* K98: K53 negated last term and asserts on 3.14 (see the header). */
bool py_k98_last_not_assert(const py_code *c, uint32_t test, uint32_t target)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return false;
    for (uint32_t j = test + 1; j < target && j < c->norm.count; j++)
        if (c->norm.ops[j].id == OP(LOAD_ASSERTION_ERROR)) return true;
    return false;
}
