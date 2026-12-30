/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_k84.h" /* K84 */
#include "xxdecompiler_python_tables.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define FOLD_STACK 8u
#define FOLD_TUPLE 64u
#define FOLD_SLOTS 4096u
#define FOLD_BUDGET 4000000u
#define FOLD_DESCENT 1024u
enum { FN_LEAF, FN_UNARY, FN_BINARY, FN_TUPLE };
enum { U_NEGATIVE, U_INVERT, U_POSITIVE, U_COUNT };
/* An operand that the table has not used yet is the likelier source form. */
enum { PASS_FRESH, PASS_SEEN, PASS_COUNT };
/* BINARY_OP numbering shared with the expression printer. */
enum { B_ADD = 0, B_AND = 1, B_FLOOR = 2, B_LSHIFT = 3, B_MUL = 5, B_REM = 6, B_OR = 7, B_POW = 8, B_RSHIFT = 9, B_SUB = 10, B_TRUE = 11, B_XOR = 12 };
static const uint8_t binary_ops[] = { B_MUL, B_ADD, B_SUB, B_POW, B_LSHIFT, B_TRUE, B_OR, B_AND, B_FLOOR, B_REM, B_RSHIFT, B_XOR };
typedef struct fold_node
{
    uint8_t kind, op;
    uint32_t slot, a, b, first, count, depth;
} fold_node;
struct py_fold36
{
    uint32_t base, slots, node_count, node_limit, child_count, child_limit;
    uint32_t *roots;
    fold_node *nodes;
    uint32_t *children;
    xxbyte_python_object *objects;
    xxbyte_python_object_desc *descs;
};
typedef struct fold_ctx
{
    py_source *s;
    py_code *c;
    struct py_fold36 *f;
    uint8_t *seen;
    uint32_t *undo, *candidates;
    uint32_t undo_count, base, candidate_count, depth_limit;
    bool positive; /* A unary plus explains any equal slot: the last resort. */
    size_t budget;
} fold_ctx;
typedef struct fold_number
{
    int kind; /* 0 none, 1 int, 2 float, 3 complex */
    int64_t i;
    double f, im;
} fold_number;
static bool spend(fold_ctx *x)
{
    if (!x->budget || !x->s->work) return false;
    --x->budget;
    return true;
}
static fold_number number(const xxbyte_python_object_desc *d)
{
    fold_number v = {0, 0, 0.0, 0.0};
    if ((d->kind == XXBYTE_PYTHON_OBJECT_INT || d->kind == XXBYTE_PYTHON_OBJECT_LONG) && (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64))
        v.kind = 1, v.i = d->int64_value;
    else if (d->kind == XXBYTE_PYTHON_OBJECT_FLOAT && (d->flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT))
    {
        v.kind = 2;
        memcpy(&v.f, &d->real_bits, sizeof(v.f));
    }
    else if (d->kind == XXBYTE_PYTHON_OBJECT_COMPLEX && (d->flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT))
    {
        v.kind = 3;
        memcpy(&v.f, &d->real_bits, sizeof(v.f));
        memcpy(&v.im, &d->imag_bits, sizeof(v.im));
    }
    return v;
}
static bool number_is(const fold_number *v, const xxbyte_python_object_desc *d)
{
    fold_number want = number(d);
    if (!v->kind || v->kind != want.kind) return false;
    if (v->kind == 1) return v->i == want.i;
    uint64_t bits, imag;
    memcpy(&bits, &v->f, sizeof(bits));
    if (bits != d->real_bits) return false;
    if (v->kind == 2) return true;
    memcpy(&imag, &v->im, sizeof(imag));
    return imag == d->imag_bits;
}
static bool add64(int64_t a, int64_t b, int64_t *r)
{
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) return false;
    *r = a + b;
    return true;
}
static bool mul64(int64_t a, int64_t b, int64_t *r)
{
    if (!a || !b) { *r = 0; return true; }
    if ((a == -1 && b == INT64_MIN) || (b == -1 && a == INT64_MIN)) return false;
    int64_t product = (int64_t)((uint64_t)a * (uint64_t)b);
    if (product / b != a) return false;
    *r = product;
    return true;
}
static bool floor64(int64_t a, int64_t b, int64_t *quotient, int64_t *remainder)
{
    if (!b || (a == INT64_MIN && b == -1)) return false;
    int64_t q = a / b, m = a % b;
    if (m && ((m < 0) != (b < 0))) { --q; m += b; }
    *quotient = q;
    *remainder = m;
    return true;
}
static bool exact_double(int64_t v, double *out)
{
    if (v > INT64_C(9007199254740992) || v < -INT64_C(9007199254740992)) return false;
    *out = (double)v;
    return true;
}
static bool unary_value(unsigned op, const fold_number *a, fold_number *r)
{
    *r = *a;
    if (a->kind == 1)
    {
        if (op == U_NEGATIVE) { if (a->i == INT64_MIN) return false; r->i = -a->i; }
        else if (op == U_INVERT) r->i = ~a->i;
        return true;
    }
    if (a->kind == 2)
    {
        if (op == U_INVERT) return false;
        if (op == U_NEGATIVE) r->f = -a->f;
        return true;
    }
    if (a->kind == 3)
    {
        if (op == U_INVERT) return false;
        if (op == U_NEGATIVE) { r->f = -a->f; r->im = -a->im; }
        return true;
    }
    return false;
}
static bool binary_value(unsigned op, const fold_number *a, const fold_number *b, fold_number *r)
{
    if (!a->kind || !b->kind) return false;
    if (a->kind == 1 && b->kind == 1)
    {
        int64_t x = a->i, y = b->i, q, m;
        r->kind = 1;
        switch (op)
        {
        case B_ADD: return add64(x, y, &r->i);
        case B_SUB: return y != INT64_MIN && add64(x, -y, &r->i);
        case B_MUL: return mul64(x, y, &r->i);
        case B_AND: r->i = x & y; return true;
        case B_OR: r->i = x | y; return true;
        case B_XOR: r->i = x ^ y; return true;
        case B_FLOOR: if (!floor64(x, y, &q, &m)) return false; r->i = q; return true;
        case B_REM: if (!floor64(x, y, &q, &m)) return false; r->i = m; return true;
        case B_LSHIFT: return y >= 0 && y < 63 && mul64(x, INT64_C(1) << y, &r->i);
        case B_RSHIFT:
            if (y < 0) return false;
            if (y >= 63) { r->i = x < 0 ? -1 : 0; return true; }
            if (!floor64(x, INT64_C(1) << y, &q, &m)) return false;
            r->i = q;
            return true;
        case B_POW:
        {
            if (y < 0 || y > 4096) return false;
            int64_t value = 1;
            for (int64_t n = 0; n < y; n++)
            {
                if (!mul64(value, x, &value)) return false;
                if (value == 0 || (value == 1 && x == 1)) break;
            }
            r->i = value;
            return true;
        }
        case B_TRUE:
        {
            double p, d;
            if (!y || !exact_double(x, &p) || !exact_double(y, &d)) return false;
            r->kind = 2;
            r->f = p / d;
            return true;
        }
        default: return false;
        }
    }
    if (a->kind == 3 || b->kind == 3)
    {
        double ar, ai, br, bi;
        if (a->kind == 3) ar = a->f, ai = a->im;
        else if (a->kind == 2) ar = a->f, ai = 0.0;
        else if (!exact_double(a->i, &ar)) return false; else ai = 0.0;
        if (b->kind == 3) br = b->f, bi = b->im;
        else if (b->kind == 2) br = b->f, bi = 0.0;
        else if (!exact_double(b->i, &br)) return false; else bi = 0.0;
        r->kind = 3;
        switch (op)
        {
        case B_ADD: r->f = ar + br; r->im = ai + bi; return true;
        case B_SUB: r->f = ar - br; r->im = ai - bi; return true;
        case B_MUL: r->f = ar * br - ai * bi; r->im = ar * bi + ai * br; return true;
        default: return false;
        }
    }
    double p, d;
    if (a->kind == 2) p = a->f; else if (!exact_double(a->i, &p)) return false;
    if (b->kind == 2) d = b->f; else if (!exact_double(b->i, &d)) return false;
    r->kind = 2;
    switch (op)
    {
    case B_ADD: r->f = p + d; return true;
    case B_SUB: r->f = p - d; return true;
    case B_MUL: r->f = p * d; return true;
    case B_TRUE: if (d == 0.0) return false; r->f = p / d; return true;
    default: return false;
    }
}
static bool text_kind(const xxbyte_python_object_desc *d)
{
    return d->kind == XXBYTE_PYTHON_OBJECT_STR || d->kind == XXBYTE_PYTHON_OBJECT_BYTES;
}
/* An operand's stored bytes keep their meaning inside the result. */
static bool text_part(fold_ctx *x, uint32_t part, uint32_t whole, const uint8_t **bytes)
{
    const xxbyte_python_object_desc *p = x->f->descs + part, *w = x->f->descs + whole;
    if (p->kind != w->kind || p->count > x->budget) return false;
    x->budget -= p->count;
    if (xxbyte_python_string_bytes(x->s->file, x->f->objects[part], 0, p->count, bytes) != XXBYTE_STATUS_OK) return false;
    if (p->kind == XXBYTE_PYTHON_OBJECT_BYTES || !((p->flags ^ w->flags) & XXBYTE_PYTHON_OBJECT_LATIN1)) return true;
    for (uint32_t i = 0; i < p->count; i++) if ((*bytes)[i] >= 0x80) return false;
    return true;
}
static bool text_binary(fold_ctx *x, unsigned op, uint32_t a, uint32_t b, uint32_t r)
{
    const xxbyte_python_object_desc *da = x->f->descs + a, *db = x->f->descs + b, *dr = x->f->descs + r;
    const uint8_t *whole, *left, *right;
    if (!text_kind(dr) || dr->count > x->budget) return false;
    x->budget -= dr->count;
    if (xxbyte_python_string_bytes(x->s->file, x->f->objects[r], 0, dr->count, &whole) != XXBYTE_STATUS_OK) return false;
    if (op == B_ADD)
    {
        if (!text_kind(da) || !text_kind(db) || (uint64_t)da->count + db->count != dr->count
            || !text_part(x, a, r, &left) || !text_part(x, b, r, &right)) return false;
        return (!da->count || !memcmp(whole, left, da->count)) && (!db->count || !memcmp(whole + da->count, right, db->count));
    }
    if (op != B_MUL) return false;
    uint32_t text = text_kind(da) ? a : b;
    fold_number times = number(x->f->descs + (text == a ? b : a));
    const xxbyte_python_object_desc *dt = x->f->descs + text;
    if (!text_kind(dt) || times.kind != 1 || times.i < 0 || (uint64_t)times.i * dt->count != dr->count
        || (dt->count && (uint64_t)times.i > dr->count) || !text_part(x, text, r, &left)) return false;
    for (uint32_t at = 0; at < dr->count; at += dt->count)
        if (!dt->count || memcmp(whole + at, left, dt->count)) return false;
    return true;
}
static bool unary_ok(fold_ctx *x, unsigned op, uint32_t a, uint32_t r)
{
    fold_number value = number(x->f->descs + a), result;
    return unary_value(op, &value, &result) && number_is(&result, x->f->descs + r);
}
static bool binary_ok(fold_ctx *x, unsigned op, uint32_t a, uint32_t b, uint32_t r)
{
    fold_number left = number(x->f->descs + a), right = number(x->f->descs + b), result = {0};
    if (left.kind && right.kind) return binary_value(op, &left, &right, &result) && number_is(&result, x->f->descs + r);
    return text_binary(x, op, a, b, r);
}
/* Source literals are never negative: a negative constant is itself a fold. */
static bool operand_leaf(const fold_ctx *x, uint32_t slot)
{
    const xxbyte_python_object_desc *d = x->f->descs + slot;
    fold_number v = number(d);
    if (slot >= x->base) return false;
    if (v.kind == 1) return v.i >= 0;
    if (v.kind == 2) return !(d->real_bits >> 63) && v.f == v.f;
    if (v.kind == 3) return !d->real_bits && !(d->imag_bits >> 63) && v.im == v.im;
    return text_kind(d);
}
static bool element_leaf(const fold_ctx *x, uint32_t slot)
{
    const xxbyte_python_object_desc *d = x->f->descs + slot;
    if (slot >= x->base) return false;
    if (d->kind == XXBYTE_PYTHON_OBJECT_NONE || d->kind == XXBYTE_PYTHON_OBJECT_TRUE || d->kind == XXBYTE_PYTHON_OBJECT_FALSE
        || d->kind == XXBYTE_PYTHON_OBJECT_ELLIPSIS) return true;
    if (d->kind == XXBYTE_PYTHON_OBJECT_COMPLEX)
        return (d->flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && !d->real_bits && !(d->imag_bits >> 63);
    return operand_leaf(x, slot);
}
static bool same_value(fold_ctx *x, xxbyte_python_object a, xxbyte_python_object b, unsigned depth)
{
    xxbyte_python_object_desc da, db;
    if (a == b) return true;
    if (depth > 8 || !spend(x) || xxbyte_python_object_info(x->s->file, a, &da) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(x->s->file, b, &db) != XXBYTE_STATUS_OK || da.kind != db.kind) return false;
    if (da.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return py_legacy_constant_match(x->s, a, b);
    if (da.count != db.count) return false;
    for (uint32_t i = 0; i < da.count; i++)
    {
        xxbyte_python_object p, q;
        if (xxbyte_python_object_child(x->s->file, a, i, &p) != XXBYTE_STATUS_OK
            || xxbyte_python_object_child(x->s->file, b, i, &q) != XXBYTE_STATUS_OK || !same_value(x, p, q, depth + 1)) return false;
    }
    return true;
}
static uint32_t new_node(fold_ctx *x, unsigned kind, unsigned op, uint32_t slot, uint32_t a, uint32_t b)
{
    struct py_fold36 *f = x->f;
    if (f->node_count == f->node_limit) return PY_NO_INDEX;
    fold_node *n = f->nodes + f->node_count;
    memset(n, 0, sizeof(*n));
    n->kind = (uint8_t)kind;
    n->op = (uint8_t)op;
    n->slot = slot;
    n->a = a;
    n->b = b;
    if (kind == FN_LEAF) n->depth = 1;
    else if (kind == FN_UNARY) n->depth = f->nodes[a].depth;
    else if (kind == FN_BINARY)
        n->depth = f->nodes[a].depth > f->nodes[b].depth + 1 ? f->nodes[a].depth : f->nodes[b].depth + 1;
    return f->node_count++;
}
static bool skipped_kind(const fold_ctx *x, uint32_t slot)
{
    xxbyte_python_object_kind kind = x->f->descs[slot].kind;
    /* K84: a comprehension has no reserved None slot; its None is in first-use order. */
    if (kind == XXBYTE_PYTHON_OBJECT_NONE && py_k84_comprehension_scope(x->s, x->c)) return false;
    return kind == XXBYTE_PYTHON_OBJECT_CODE || kind == XXBYTE_PYTHON_OBJECT_NONE || kind == XXBYTE_PYTHON_OBJECT_TRUE;
}
static bool first_use(fold_ctx *x, uint32_t slot)
{
    uint32_t limit = slot < x->base ? slot : x->base;
    for (uint32_t i = 0; i < limit; i++)
    {
        if (!spend(x)) return false;
        if (!x->seen[i] && !skipped_kind(x, i)) return false;
    }
    return true;
}
static bool leaves_walk(fold_ctx *x, uint32_t node, unsigned depth)
{
    const fold_node *n = x->f->nodes + node;
    if (depth > 64 || !spend(x)) return false;
    switch (n->kind)
    {
    case FN_LEAF:
        /* The code generator shares equal source constants: a value stored
         * twice below the first appended slot disproves that boundary. */
        for (uint32_t slot = 0; slot < x->base; slot++)
        {
            if (!spend(x)) return false;
            if (slot != n->slot && x->f->descs[slot].kind == x->f->descs[n->slot].kind
                && x->f->descs[slot].kind != XXBYTE_PYTHON_OBJECT_TUPLE
                && same_value(x, x->f->objects[slot], x->f->objects[n->slot], 0)) return false;
        }
        if (x->seen[n->slot]) return true;
        if (!skipped_kind(x, n->slot) && !first_use(x, n->slot)) return false;
        x->seen[n->slot] = 1;
        x->undo[x->undo_count++] = n->slot;
        return true;
    case FN_UNARY: return leaves_walk(x, n->a, depth + 1);
    case FN_BINARY: return leaves_walk(x, n->a, depth + 1) && leaves_walk(x, n->b, depth + 1);
    default:
        for (uint32_t i = 0; i < n->count; i++)
            if (!leaves_walk(x, x->f->children[n->first + i], depth + 1)) return false;
        return true;
    }
}
/* The operands, left to right, obey the first-use order of the source table. */
static bool leaves_ok(fold_ctx *x, uint32_t root)
{
    x->undo_count = 0;
    if (leaves_walk(x, root, 0)) return true;
    while (x->undo_count) x->seen[x->undo[--x->undo_count]] = 0;
    return false;
}
static uint32_t find_leaf(fold_ctx *x, xxbyte_python_object value)
{
    for (uint32_t slot = 0; slot < x->base; slot++)
    {
        if (!spend(x)) return PY_NO_INDEX;
        if (element_leaf(x, slot) && same_value(x, x->f->objects[slot], value, 0)) return slot;
    }
    return PY_NO_INDEX;
}
static bool parse(fold_ctx *x, uint32_t at, uint32_t last, const uint32_t *incoming, uint32_t depth, uint32_t *root)
{
    struct py_fold36 *f = x->f;
    uint32_t stack[FOLD_STACK];
    uint32_t nodes = f->node_count, children = f->child_count;
    if (!spend(x)) return false;
    if (at > last)
    {
        if (depth != 1 || f->nodes[incoming[0]].depth > x->depth_limit || !leaves_ok(x, incoming[0])) return false;
        *root = incoming[0];
        return true;
    }
    if (depth) memcpy(stack, incoming, depth * sizeof(*stack));
#define RETRY() (f->node_count = nodes, f->child_count = children)
#define ATTEMPT(used, node_expr) \
    do { \
        uint32_t made = (node_expr); \
        if (made != PY_NO_INDEX && depth - (used) < FOLD_STACK) \
        { \
            uint32_t next[FOLD_STACK]; \
            if (depth - (used)) memcpy(next, stack, (depth - (used)) * sizeof(*next)); \
            next[depth - (used)] = made; \
            if (parse(x, at + 1, last, next, depth - (used) + 1, root)) return true; \
        } \
        RETRY(); \
    } while (0)
    const xxbyte_python_object_desc *want = f->descs + at;
    if (want->kind == XXBYTE_PYTHON_OBJECT_TUPLE)
    {
        uint32_t kids[FOLD_TUPLE], used = 0;
        if (want->count > FOLD_TUPLE || f->child_limit - f->child_count < want->count) return false;
        for (uint32_t i = want->count; i--;)
        {
            xxbyte_python_object item;
            if (xxbyte_python_object_child(x->s->file, f->objects[at], i, &item) != XXBYTE_STATUS_OK) { RETRY(); return false; }
            if (used < depth && same_value(x, item, f->objects[f->nodes[stack[depth - used - 1]].slot], 0))
                kids[i] = stack[depth - ++used];
            else
            {
                uint32_t slot = find_leaf(x, item);
                if (slot == PY_NO_INDEX || (kids[i] = new_node(x, FN_LEAF, 0, slot, 0, 0)) == PY_NO_INDEX) { RETRY(); return false; }
            }
        }
        uint32_t made = new_node(x, FN_TUPLE, 0, at, 0, 0);
        if (made == PY_NO_INDEX) { RETRY(); return false; }
        fold_node *n = f->nodes + made;
        n->first = f->child_count;
        n->count = want->count;
        n->depth = 1;
        for (uint32_t i = 0; i < want->count; i++)
        {
            f->children[f->child_count++] = kids[i];
            if (i + f->nodes[kids[i]].depth > n->depth) n->depth = i + f->nodes[kids[i]].depth;
        }
        if (depth - used < FOLD_STACK)
        {
            uint32_t next[FOLD_STACK];
            if (depth - used) memcpy(next, stack, (depth - used) * sizeof(*next));
            next[depth - used] = made;
            if (parse(x, at + 1, last, next, depth - used + 1, root)) return true;
        }
        RETRY();
        return false;
    }
    if (!number(want).kind && !text_kind(want)) return false;
    uint32_t top = depth ? f->nodes[stack[depth - 1]].slot : 0;
    if (depth)
        for (unsigned op = 0; op < (unsigned)(x->positive ? U_COUNT : U_POSITIVE); op++)
            if (unary_ok(x, op, top, at)) ATTEMPT(1, new_node(x, FN_UNARY, op, at, stack[depth - 1], 0));
    if (depth >= 2)
        for (size_t i = 0; i < sizeof(binary_ops); i++)
            if (binary_ok(x, binary_ops[i], f->nodes[stack[depth - 2]].slot, top, at))
                ATTEMPT(2, new_node(x, FN_BINARY, binary_ops[i], at, stack[depth - 2], stack[depth - 1]));
    if (depth)
        for (uint32_t k = 0; k < x->candidate_count; k++)
        {
            uint32_t slot = x->candidates[k];
            if (!spend(x)) return false;
            for (size_t i = 0; i < sizeof(binary_ops); i++)
            {
                if (binary_ok(x, binary_ops[i], top, slot, at))
                {
                    uint32_t leaf = new_node(x, FN_LEAF, 0, slot, 0, 0);
                    ATTEMPT(1, leaf == PY_NO_INDEX ? leaf : new_node(x, FN_BINARY, binary_ops[i], at, stack[depth - 1], leaf));
                }
                if (binary_ok(x, binary_ops[i], slot, top, at))
                {
                    uint32_t leaf = new_node(x, FN_LEAF, 0, slot, 0, 0);
                    ATTEMPT(1, leaf == PY_NO_INDEX ? leaf : new_node(x, FN_BINARY, binary_ops[i], at, leaf, stack[depth - 1]));
                }
            }
        }
    /* The shallowest history first: it needs the least stack, and the stack
     * size recorded before folding is checked against it afterwards. The
     * candidate list holds unused source constants before used ones. */
    for (uint32_t k = 0; k < x->candidate_count; k++)
    {
        uint32_t slot = x->candidates[k];
        if (!spend(x)) return false;
        for (unsigned op = 0; op < U_POSITIVE; op++)
            if (unary_ok(x, op, slot, at))
            {
                uint32_t leaf = new_node(x, FN_LEAF, 0, slot, 0, 0);
                ATTEMPT(0, leaf == PY_NO_INDEX ? leaf : new_node(x, FN_UNARY, op, at, leaf, 0));
            }
    }
    for (unsigned pass = 0; pass < PASS_COUNT; pass++)
    {
        for (uint32_t ka = 0; ka < x->candidate_count; ka++)
        {
            uint32_t a = x->candidates[ka];
            if (!spend(x)) return false;
            for (uint32_t kb = 0; kb < x->candidate_count; kb++)
            {
                uint32_t b = x->candidates[kb];
                if (!spend(x)) return false;
                if ((pass == PASS_FRESH) != (!x->seen[a] || !x->seen[b])) continue;
                for (size_t i = 0; i < sizeof(binary_ops); i++)
                    if (binary_ok(x, binary_ops[i], a, b, at))
                    {
                        uint32_t left = new_node(x, FN_LEAF, 0, a, 0, 0);
                        uint32_t right = left == PY_NO_INDEX ? left : new_node(x, FN_LEAF, 0, b, 0, 0);
                        ATTEMPT(0, right == PY_NO_INDEX ? right : new_node(x, FN_BINARY, binary_ops[i], at, left, right));
                    }
            }
        }
    }
    /* A unary plus explains any equal slot; it is the last resort. */
    for (uint32_t k = 0; k < x->candidate_count; k++)
    {
        uint32_t slot = x->candidates[k];
        if (!spend(x)) return false;
        if (x->positive && unary_ok(x, U_POSITIVE, slot, at))
        {
            uint32_t leaf = new_node(x, FN_LEAF, 0, slot, 0, 0);
            ATTEMPT(0, leaf == PY_NO_INDEX ? leaf : new_node(x, FN_UNARY, U_POSITIVE, at, leaf, 0));
        }
    }
    return false;
#undef ATTEMPT
#undef RETRY
}
static bool mark_object(fold_ctx *x, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !spend(x) || xxbyte_python_object_info(x->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    for (uint32_t slot = 0; slot < x->f->slots; slot++)
    {
        if (!spend(x)) return false;
        if (x->f->objects[slot] == object) x->seen[slot] = 1;
    }
    if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET)
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(x->s->file, object, i, &child) != XXBYTE_STATUS_OK || !mark_object(x, child, depth + 1)) return false;
        }
    return true;
}
/* An operand is either already allocated or one of the next source constants:
 * the first-use proof rejects every other choice. Fresh ones are tried first. */
static void operand_candidates(fold_ctx *x)
{
    uint32_t fresh = 0;
    x->candidate_count = 0;
    for (uint32_t slot = 0; slot < x->base && fresh < 4; slot++)
        if (!x->seen[slot] && operand_leaf(x, slot)) x->candidates[x->candidate_count++] = slot, ++fresh;
    for (uint32_t slot = 0; slot < x->base; slot++)
        if (x->seen[slot] && operand_leaf(x, slot)) x->candidates[x->candidate_count++] = slot;
}
static bool plain_tuple(const struct py_fold36 *f, uint32_t root)
{
    const fold_node *n = f->nodes + root;
    if (n->kind != FN_TUPLE) return false;
    for (uint32_t i = 0; i < n->count; i++)
        if (f->nodes[f->children[n->first + i]].kind != FN_LEAF) return false;
    return true;
}
/* 1: the table is explained with this first appended slot, 0: it is not.
 * With base == slot count this is the ordinary first-use preflight and *fail
 * receives the first slot that violates it. */
static int simulate(fold_ctx *x, uint32_t base, uint32_t *fail)
{
    struct py_fold36 *f = x->f;
    const py_code *c = x->c;
    uint32_t previous = base - 1;
    x->base = base;
    f->node_count = f->child_count = 0;
    memset(x->seen, 0, f->slots + 1);
    memset(f->roots, 0, c->norm.count * sizeof(*f->roots));
    if ((c->view.metadata.flags & 1u) && f->slots && !py_k84_comprehension_scope(x->s, c)) x->seen[0] = 1; /* K84 */
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *op = c->norm.ops + pc;
        if (!spend(x)) return 0;
        if (op->id != OP(LOAD_CONST)) continue;
        if (op->arg >= f->slots) return 0;
        const xxbyte_python_object_desc *d = f->descs + op->arg;
        if (op->arg >= base)
        {
            uint32_t root = PY_NO_INDEX;
            if (previous != base - 1 && op->arg <= previous) return 0;
            if (op->arg - previous > FOLD_STACK) return 0;
            operand_candidates(x);
            /* The shallowest history wins: the stack size recorded before
             * folding is compared with it afterwards. */
            bool parsed = false;
            for (unsigned plus = 0; plus < 2 && !parsed; plus++)
            {
                x->positive = plus != 0;
                for (x->depth_limit = 1; x->depth_limit <= 6u && !parsed; x->depth_limit++)
                    parsed = parse(x, previous + 1, op->arg, NULL, 0, &root);
            }
            if (!parsed) return 0;
            if (plain_tuple(f, root))
            {
                /* The established tuple-display proofs own this literal. */
                while (x->undo_count) x->seen[x->undo[--x->undo_count]] = 0;
                if (!mark_object(x, f->objects[op->arg], 0)) return 0;
            }
            else f->roots[pc] = root + 1;
            for (uint32_t slot = previous + 1; slot <= op->arg; slot++) x->seen[slot] = 1;
            previous = op->arg;
            continue;
        }
        if (d->kind != XXBYTE_PYTHON_OBJECT_TUPLE && d->kind != XXBYTE_PYTHON_OBJECT_FROZENSET && d->kind != XXBYTE_PYTHON_OBJECT_CODE
            && !first_use(x, op->arg))
        {
            if (fail) *fail = op->arg;
            return 0;
        }
        if (!mark_object(x, f->objects[op->arg], 0)) return 0;
    }
    if (base != f->slots && previous != f->slots - 1) return 0;
    /* Every source constant has a use: a wrong operand choice leaves one. */
    for (uint32_t slot = 0; slot < base; slot++)
        if (!x->seen[slot] && !skipped_kind(x, slot))
        {
            if (fail && *fail == PY_NO_INDEX) *fail = f->slots - 1;
            return 0;
        }
    return 1;
}
/* The history of a code object. Range recovery works on stack copies of a
 * code object; those are addressed by index or share its operations. */
static const struct py_fold36 *history(const py_source *s, const py_code *c)
{
    if (!s->fold36) return NULL;
    if (c >= s->codes && c < s->codes + s->count) return s->fold36[c - s->codes];
    for (size_t i = 0; i < s->count; i++)
        if (s->codes[i].norm.ops == c->norm.ops) return s->fold36[i];
    return NULL;
}
bool py_fold36_active(const py_source *s, const py_code *c)
{
    return history(s, c) != NULL;
}
bool py_fold36_prepare(py_source *s, py_code *c)
{
    uint32_t slots = c->view.metadata.const_count, fail = PY_NO_INDEX;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 6) || !slots || slots > FOLD_SLOTS || !c->norm.count) return true;
    struct py_fold36 *f = (struct py_fold36 *)xdc_arena_alloc(&s->arena, sizeof(*f));
    fold_ctx x = {s, c, f, NULL, NULL, NULL, 0, slots, 0, 0, false, FOLD_BUDGET};
    if (!f) return true;
    memset(f, 0, sizeof(*f));
    f->slots = slots;
    f->node_limit = slots * 4u + 64u;
    f->child_limit = slots * 4u + 64u;
    f->roots = (uint32_t *)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(*f->roots));
    f->nodes = (fold_node *)xdc_arena_alloc(&s->arena, f->node_limit * sizeof(*f->nodes));
    f->children = (uint32_t *)xdc_arena_alloc(&s->arena, f->child_limit * sizeof(*f->children));
    f->objects = (xxbyte_python_object *)xdc_arena_alloc(&s->arena, slots * sizeof(*f->objects));
    f->descs = (xxbyte_python_object_desc *)xdc_arena_alloc(&s->arena, slots * sizeof(*f->descs));
    x.seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)slots + 1);
    x.undo = (uint32_t *)xdc_arena_alloc(&s->arena, (f->node_limit + 1) * sizeof(*x.undo));
    x.candidates = (uint32_t *)xdc_arena_alloc(&s->arena, ((size_t)slots + 1) * sizeof(*x.candidates));
    if (!f->roots || !f->nodes || !f->children || !f->objects || !f->descs || !x.seen || !x.undo || !x.candidates) return true;
    for (uint32_t slot = 0; slot < slots; slot++)
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, f->objects + slot) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, f->objects[slot], f->descs + slot) != XXBYTE_STATUS_OK) return true;
    /* An ordinary table needs no history. */
    if (simulate(&x, slots, &fail) || fail == PY_NO_INDEX) return true;
    bool found = false;
    /* Appended results are loaded once each, in slot order. Every load that
     * repeats or precedes an earlier one therefore lies below the first
     * appended slot. The highest boundary that explains the table is taken:
     * it rebuilds the fewest constants. */
    uint32_t floor = 1, highest = 0;
    bool any = false;
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *op = c->norm.ops + pc;
        if (op->id != OP(LOAD_CONST) || op->arg >= slots) continue;
        if (any && op->arg <= highest && op->arg + 1 > floor) floor = op->arg + 1;
        if (!any || op->arg > highest) highest = op->arg;
        any = true;
    }
    for (uint32_t base = slots - 1, tries = 0; base >= floor && tries < FOLD_DESCENT && !found && x.budget && s->work; base--, tries++)
        found = simulate(&x, base, NULL) == 1;
    /* Two separately emitted scalar-then-tuple folds can have equal results.
     * The last pair alone also parses as a history, but leaves the first
     * pair as unexplained source constants. Try both pairs together only
     * when their complete result values match. The full simulator still
     * proves source operands, ordering, stack peaks and every load. */
    if (found && x.base >= 3 && x.base + 2 == slots && x.base - 2 >= floor
        && f->descs[x.base - 1].kind == XXBYTE_PYTHON_OBJECT_TUPLE
        && f->descs[x.base + 1].kind == XXBYTE_PYTHON_OBJECT_TUPLE
        && same_value(&x, f->objects[x.base - 2], f->objects[x.base], 0)
        && same_value(&x, f->objects[x.base - 1], f->objects[x.base + 1], 0))
    {
        uint32_t previous_base = x.base;
        if (!simulate(&x, previous_base - 2, NULL))
            found = simulate(&x, previous_base, NULL) == 1;
    }
    /* The search is bounded separately; the unit budget pays a fixed part. */
    size_t paid = (FOLD_BUDGET - x.budget) / 64u + 1u;
    s->work = s->work > paid ? s->work - paid : 0;
    if (!found) return true;
    f->base = x.base;
    uint32_t *peaks = c->norm.legacy_literal_peaks;
    if (!peaks)
    {
        peaks = (uint32_t *)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(*peaks));
        if (!peaks) return true;
        memset(peaks, 0, c->norm.count * sizeof(*peaks));
        c->norm.legacy_literal_peaks = peaks;
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
        if (f->roots[pc]) peaks[pc] = f->nodes[f->roots[pc] - 1].depth;
    if (c < s->codes || c >= s->codes + s->count) return true;
    if (!s->fold36)
    {
        s->fold36 = (struct py_fold36 **)xdc_arena_alloc(&s->arena, s->count * sizeof(*s->fold36));
        if (!s->fold36) return true;
        memset(s->fold36, 0, s->count * sizeof(*s->fold36));
    }
    s->fold36[c - s->codes] = f;
    return true;
}
static py_expr *build(py_source *s, const struct py_fold36 *f, uint32_t node, unsigned depth)
{
    static const char *const unary_text[U_COUNT] = { "-", "~", "+" };
    const fold_node *n = f->nodes + node;
    py_expr *e;
    if (depth > 64) return NULL;
    switch (n->kind)
    {
    case FN_LEAF: return py_constant(s, f->objects[n->slot]);
    case FN_UNARY:
        if (!(e = py_new_expr(s, PE_UNARY)) || !(e->a = build(s, f, n->a, depth + 1))) return NULL;
        e->text = unary_text[n->op];
        return e;
    case FN_BINARY:
        if (!(e = py_new_expr(s, PE_BINARY)) || !(e->a = build(s, f, n->a, depth + 1))
            || !(e->b = build(s, f, n->b, depth + 1))) return NULL;
        e->arg = n->op;
        return e;
    default:
        if (!(e = py_new_expr(s, PE_TUPLE)) || !(e->items = py_items(s, n->count))) return NULL;
        e->count = n->count;
        for (uint32_t i = 0; i < n->count; i++)
            if (!(e->items[i] = build(s, f, f->children[n->first + i], depth + 1))) return NULL;
        return e;
    }
}
py_expr *py_fold36_constant(py_source *s, size_t index, uint32_t pc, xxbyte_python_object object)
{
    const struct py_fold36 *f = s->fold36 && index < s->count ? s->fold36[index] : NULL;
    if (!f || pc >= s->codes[index].norm.count || !f->roots[pc]) return py_constant(s, object);
    return build(s, f, f->roots[pc] - 1, 0);
}
uint32_t py_fold36_extra(const py_source *s, const py_code *c, uint32_t pc)
{
    const struct py_fold36 *f = history(s, c);
    if (!f || pc >= c->norm.count || !f->roots[pc]) return 0;
    /* Every node of the history was one two-byte instruction before folding;
     * the root index bounds the node count of its group from above. */
    uint32_t first = 0;
    for (uint32_t before = pc; before--;)
        if (f->roots[before]) { first = f->roots[before]; break; }
    return (f->roots[pc] - first) * 2u;
}
bool py_fold36_appended(const py_source *s, const py_code *c, uint32_t slot)
{
    const struct py_fold36 *f = history(s, c);
    return f && slot >= f->base && slot < f->slots;
}
void py_fold36_seed(const py_source *s, const py_code *c, uint8_t *seen)
{
    const struct py_fold36 *f = history(s, c);
    if (!f || !seen) return;
    for (uint32_t slot = f->base; slot < f->slots; slot++) seen[slot] = 1;
}
static int pool_walk(py_source *s, py_code *c, const struct py_fold36 *f, uint32_t node, uint8_t *seen, unsigned depth)
{
    const fold_node *n = f->nodes + node;
    if (depth > 64 || !s->work) return -1;
    --s->work;
    if (n->kind == FN_UNARY) return pool_walk(s, c, f, n->a, seen, depth + 1);
    if (n->kind == FN_BINARY)
    {
        int left = pool_walk(s, c, f, n->a, seen, depth + 1);
        return left < 0 ? left : pool_walk(s, c, f, n->b, seen, depth + 1);
    }
    if (n->kind == FN_TUPLE)
    {
        for (uint32_t i = 0; i < n->count; i++)
            if (pool_walk(s, c, f, f->children[n->first + i], seen, depth + 1) < 0) return -1;
        return 1;
    }
    xxbyte_python_object_kind own = f->descs[n->slot].kind;
    for (uint32_t slot = 0; slot < n->slot && !seen[n->slot] && own != XXBYTE_PYTHON_OBJECT_NONE; slot++)
    {
        xxbyte_python_object_kind kind = f->descs[slot].kind;
        if (!s->work) return -1;
        --s->work;
        if (seen[slot] || kind == XXBYTE_PYTHON_OBJECT_CODE || kind == XXBYTE_PYTHON_OBJECT_NONE) continue;
        if (py_tables_constant_loop_literal(s, c, slot)) { seen[slot] = 1; continue; }
        py_reason(c->result, NULL, "constant first-use order retains optimizer history");
        return -1;
    }
    for (uint32_t slot = 0; slot < f->slots; slot++)
    {
        if (!s->work) return -1;
        --s->work;
        if (f->objects[slot] == f->objects[n->slot]) seen[slot] = 1;
    }
    return 1;
}
int py_fold36_pool(py_source *s, py_code *c, uint32_t pc, uint8_t *seen)
{
    const struct py_fold36 *f = history(s, c);
    if (!f || pc >= c->norm.count || !f->roots[pc]) return 0;
    int walked = pool_walk(s, c, f, f->roots[pc] - 1, seen, 0);
    if (walked < 0) py_reason(c->result, c->norm.ops + pc, "source node/allocation/work limit");
    return walked;
}
