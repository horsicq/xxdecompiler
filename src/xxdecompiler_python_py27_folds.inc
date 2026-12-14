/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Bounded inversion of scalar peephole folds, from the input's own typed
 * pool. No source or external compiler is consulted by the library. Every
 * leaf allocation and every appended fold result is checked by ordered_pool.
 * The finite candidate search has explicit pool, depth and work caps. */
static bool p27_fold_integer(const xxbyte_python_object_desc *d)
{
    return (d->kind == XXBYTE_PYTHON_OBJECT_INT || d->kind == XXBYTE_PYTHON_OBJECT_LONG)
        && (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
        && (d->kind != XXBYTE_PYTHON_OBJECT_INT || (d->int64_value >= INT32_MIN && d->int64_value <= INT32_MAX));
}
static bool p27_fold_multiply(int64_t a, int64_t b, int64_t *out)
{
    if (a > 0 ? (b > 0 ? a > INT64_MAX / b : b < INT64_MIN / a)
        : a < 0 && (b > 0 ? a < INT64_MIN / b : b < 0 && a < INT64_MAX / b)) return false;
    *out = a * b; return true;
}
static bool p27_fold_real(const xxbyte_python_object_desc *d, double *out)
{
    if (p27_fold_integer(d) && d->int64_value >= -INT64_C(9007199254740992)
        && d->int64_value <= INT64_C(9007199254740992)) *out = (double)d->int64_value;
    else if (d->kind == XXBYTE_PYTHON_OBJECT_FLOAT || d->kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT) *out = d->real;
    else return false;
    return isfinite(*out);
}
#include "xxdecompiler_python_py27_real62.inc"
static bool p27_fold_shift(p27_source *s, xxbyte_python_object result,
                          const xxbyte_python_object_desc *target,
                          const xxbyte_python_object_desc *left, const xxbyte_python_object_desc *right)
{
    if (left->int64_value <= 0 || right->int64_value < 0 || right->int64_value > 1024) return false;
    uint64_t a = (uint64_t)left->int64_value;
    unsigned shift = (unsigned)right->int64_value, bits = 0;
    for (uint64_t x = a; x; x >>= 1) ++bits;
    bool small = left->kind == XXBYTE_PYTHON_OBJECT_INT && right->kind == XXBYTE_PYTHON_OBJECT_INT && bits + shift <= 31;
    if (small) return target->kind == XXBYTE_PYTHON_OBJECT_INT && target->int64_value == (int64_t)(a << shift);
    if (target->kind != XXBYTE_PYTHON_OBJECT_LONG) return false;
    uint16_t digits[74]; size_t count = (bits + shift + 14u) / 15u, total = 0; int negative = 0;
    if (count > sizeof(digits) / sizeof(*digits) || !s->work) return false;
    --s->work;
    if (xxbyte_python_long_digits(s->file, result, 0, digits, count, &total, &negative) != XXBYTE_STATUS_OK
        || negative || total != count) return false;
    if (count * 15u > s->work) return false;
    s->work -= count * 15u;
    for (size_t i = 0; i < count; i++) {
        uint16_t expected = 0;
        for (unsigned j = 0; j < 15; j++) {
            size_t bit = i * 15 + j;
            if (bit >= shift && bit - shift < 64 && ((a >> (bit - shift)) & 1u)) expected |= (uint16_t)(1u << j);
        }
        if (digits[i] != expected) return false;
    }
    return true;
}
static bool p27_fold_match(p27_source *s, const p27_code *c, xxbyte_python_object result, xxbyte_python_object a,
                          xxbyte_python_object b, unsigned op)
{
    xxbyte_python_object_desc x, y, z;
    if (!s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, result, &z) != XXBYTE_STATUS_OK) return false;
    if (p27_fold_real62(c, &x, &y, &z, op)) return true;
    if (op <= 1 && (z.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || z.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT)) {
        double scalar, real, imag; uint64_t rb, ib;
        if ((y.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || y.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT)
            && y.real_bits == 0 && y.imag_bits != UINT64_C(0x8000000000000000)
            && isfinite(y.imag) && p27_fold_real(&x, &scalar)) {
            real = op ? scalar - y.real : scalar + y.real;
            imag = op ? 0.0 - y.imag : 0.0 + y.imag;
        } else if (!op && (x.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || x.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT)
            && x.real_bits == 0 && x.imag_bits != UINT64_C(0x8000000000000000)
            && isfinite(x.imag) && p27_fold_real(&y, &scalar)) {
            real = x.real + scalar; imag = x.imag + 0.0;
        } else return false;
        memcpy(&rb, &real, sizeof(rb)); memcpy(&ib, &imag, sizeof(ib));
        return rb == z.real_bits && ib == z.imag_bits;
    }
    if (op == 2 && (x.kind == XXBYTE_PYTHON_OBJECT_BYTES || x.kind == XXBYTE_PYTHON_OBJECT_STR)
        && z.kind == x.kind && y.kind == XXBYTE_PYTHON_OBJECT_INT
        && y.int64_value > 0 && y.int64_value <= 20 && x.count && x.count <= 20
        && z.count == x.count * (uint64_t)y.int64_value && z.count <= 20) {
        const uint8_t *base, *target;
        if (xxbyte_python_string_bytes(s->file, a, 0, x.count, &base) != XXBYTE_STATUS_OK
            || xxbyte_python_string_bytes(s->file, result, 0, z.count, &target) != XXBYTE_STATUS_OK) return false;
        for (size_t i = 0; i < z.count; i++) if (target[i] != base[i % x.count]) return false;
        return true;
    }
    if (!p27_fold_integer(&x) || !p27_fold_integer(&y)) return false;
    if (op == 3) return p27_fold_shift(s, result, &z, &x, &y);
    if (!p27_fold_integer(&z)) return false;
    int64_t left = x.int64_value, right = y.int64_value, answer;
    switch (op) {
    case 0:
        if ((right > 0 && left > INT64_MAX - right) || (right < 0 && left < INT64_MIN - right)) return false;
        answer = left + right; break;
    case 1:
        if ((right < 0 && left > INT64_MAX + right) || (right > 0 && left < INT64_MIN + right)) return false;
        answer = left - right; break;
    case 2: if (!p27_fold_multiply(left, right, &answer)) return false; break;
    case 4: if (left < 0 || right < 0) return false; answer = left | right; break;
    case 5: if (left < 0 || right < 0) return false; answer = left & right; break;
    case 6: if (left < 0 || right < 0) return false; answer = left ^ right; break;
    case 7:
        if (left < 0 || right < 0 || right > 63) return false;
        answer = 1;
        for (int64_t i = 0; i < right; i++) if (!p27_fold_multiply(answer, left, &answer)) return false;
        break;
    default: return false;
    }
    bool is_long = x.kind == XXBYTE_PYTHON_OBJECT_LONG || y.kind == XXBYTE_PYTHON_OBJECT_LONG
        || answer < INT32_MIN || answer > INT32_MAX;
    return z.kind == (is_long ? XXBYTE_PYTHON_OBJECT_LONG : XXBYTE_PYTHON_OBJECT_INT) && z.int64_value == answer;
}
static size_t p27_fold_first(const p27_value *v)
{
    if (!(v->flags & N_FOLD_SOURCE)) return v->code;
    size_t left = p27_fold_first(v->a), right = p27_fold_first(v->b);
    return left < right ? left : right;
}
static bool p27_fold_expand(p27_source *s, p27_code *c, p27_value *v, const uint8_t *raw,
                            uint32_t first_missing, uint32_t fold_begin, unsigned depth, size_t *budget)
{
    static const char *const operators[] = { "+", "-", "*", "<<", "|", "&", "^", "**", "/" };
    xxbyte_python_object_desc target;
    if (xxbyte_python_object_info(s->file, v->object, &target) != XXBYTE_STATUS_OK
        || (target.kind != XXBYTE_PYTHON_OBJECT_INT && target.kind != XXBYTE_PYTHON_OBJECT_LONG
            && target.kind != XXBYTE_PYTHON_OBJECT_FLOAT && target.kind != XXBYTE_PYTHON_OBJECT_FLOAT_TEXT
            && target.kind != XXBYTE_PYTHON_OBJECT_COMPLEX && target.kind != XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT
            && !((target.kind == XXBYTE_PYTHON_OBJECT_BYTES || target.kind == XXBYTE_PYTHON_OBJECT_STR) && target.count <= 20))) return false;
    if ((fold_begin && v->code < fold_begin) || depth >= 8 || v->code <= first_missing || v->code > 256 || c->unoptimized) return false;
    for (unsigned mode = 0; mode < 2; mode++)
    for (unsigned pass = 0; pass < 3; pass++)
    for (uint32_t a = 0; a < v->code; a++) for (uint32_t b = 0; b < v->code; b++) {
        if (!s->work || !*budget) return false;
        --s->work; --*budget;
        bool fresh_left = !raw[a] && a >= first_missing;
        bool fresh_right = !raw[b] && b >= first_missing;
        unsigned priority = fresh_left && fresh_right ? 0u : fresh_left ? 1u : 2u;
        if (priority != pass) continue;
        /* At least one operand must explain a currently missing pool slot.
         * Already referenced operands are still permitted on the other side. */
        if ((raw[a] || a < first_missing) && (raw[b] || b < first_missing)) continue;
        /* Prefer the shallow spelling whose operands are the source literals
         * themselves; only recurse when other missing intermediate slots
         * require nested folds. */
        bool complete = true;
        for (uint32_t k = first_missing; k < v->code; k++)
            if (!raw[k] && k != a && k != b) { complete = false; break; }
        if (complete != (mode == 0)) continue;
        for (unsigned op = 0; op < sizeof(operators) / sizeof(*operators); op++) {
            if (!s->work || !*budget) return false;
            --*budget;
            if (!p27_fold_match(s, c, v->object, member(s, c, F(CONSTS), a), member(s, c, F(CONSTS), b), op)) continue;
            p27_value *left = value(s, V_CONST), *right = value(s, V_CONST);
            if (!left || !right) return false;
            left->object = member(s, c, F(CONSTS), a); left->code = a;
            right->object = member(s, c, F(CONSTS), b); right->code = b;
            if (!complete && !raw[a]) (void)p27_fold_expand(s, c, left, raw, first_missing, fold_begin, depth + 1, budget);
            if (!complete && !raw[b]) (void)p27_fold_expand(s, c, right, raw, first_missing, fold_begin, depth + 1, budget);
            if (!raw[a] && !raw[b] && p27_fold_first(left) > p27_fold_first(right)) continue;
            v->flags |= N_FOLD_SOURCE; v->a = left; v->b = right; v->text = operators[op];
            return true;
        }
    }
    return false;
}
static uint32_t p27_fold_begin(const p27_value *v)
{
    if (!(v->flags & N_FOLD_SOURCE)) return UINT32_MAX;
    uint32_t a = p27_fold_begin(v->a), b = p27_fold_begin(v->b);
    uint32_t at = (uint32_t)v->code;
    return a < at && a < b ? a : b < at ? b : at;
}
static bool p27_fold_mark(p27_source *s, const p27_value *v, uint8_t *known)
{
    if (!s->work) return false;
    --s->work; known[v->code] = 1;
    return !(v->flags & N_FOLD_SOURCE) || (p27_fold_mark(s, v->a, known) && p27_fold_mark(s, v->b, known));
}
static void p27_leftover_folds(p27_source *s, p27_code *c, const uint8_t *raw)
{
    uint32_t count = c->view.metadata.const_count;
    if (c->unoptimized || count > 256 || c->count > s->work) return;
    uint8_t *known = xdc_arena_alloc(&s->arena, (size_t)count + 1);
    if (!known) return;
    memcpy(known, raw, count);
    for (uint32_t i = 0; i < count; i++) {
        if (known[i]) continue;
        xxbyte_python_object object = member(s, c, F(CONSTS), i); xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) { known[i] = 1; continue; }
        for (p27_value *v = c->literals; v && !known[i]; v = v->literal_next) {
            if (!s->work) return;
            if (!(v->flags & N_DIRECT) || (v->flags & N_BASES)) known[i] = contains_constant(s, v->object, object, 0);
        }
    }
    bool missing_any = false;
    for (uint32_t i = 0; i < count; i++) missing_any |= !known[i];
    if (!missing_any) return;
    if (c->count > s->work) return;
    p27_value **loads = xdc_arena_alloc(&s->arena, (c->count + 1) * sizeof(*loads));
    if (!loads) return;
    memset(loads, 0, (c->count + 1) * sizeof(*loads)); s->work -= c->count;
    for (p27_value *v = c->literals; v; v = v->literal_next) loads[v->extra] = v;
    size_t budget = 65536; uint32_t fold_begin = 0;
    for (size_t at = 0; at < c->count; at++) {
        p27_value *v = loads[at];
        if (!v) continue;
        if (v->flags & N_DIRECT) continue;
        /* The optimizer appends equal scalar results separately. Recreate
         * each occurrence with fresh expression identities; source literals
         * themselves still deduplicate through ordered_constant. */
        for (size_t prior = 0; prior < at; prior++) {
            if (!s->work) return;
            --s->work;
            p27_value *p = loads[prior];
            if (!p || !(p->flags & N_FOLD_SOURCE) || p->code >= v->code
                || (p->a->flags & N_FOLD_SOURCE) || (p->b->flags & N_FOLD_SOURCE)
                || !equal_constant(s, p->object, v->object, 0)) continue;
            p27_value *left = value(s, V_CONST), *right = value(s, V_CONST);
            if (!left || !right) return;
            left->object = p->a->object; left->code = p->a->code;
            right->object = p->b->object; right->code = p->b->code;
            v->flags |= N_FOLD_SOURCE; v->a = left; v->b = right; v->text = p->text;
            break;
        }
        if (v->flags & N_FOLD_SOURCE) continue;
        uint32_t missing = 0;
        while (missing < count && known[missing]) ++missing;
        if (missing == count) continue;
        if (v->code <= missing) continue;
        size_t uses = 0;
        for (size_t pc = 0; pc < c->count; pc++) {
            if (!s->work) return;
            --s->work;
            if (c->ops[pc].id == OP(LOAD_CONST) && c->ops[pc].operands[0].extra == v->code) ++uses;
        }
        /* None already loaded before this expression must already have its
         * pool slot when the peephole pass reaches the expression. Compiler
         * syntax None operands are allocated before that pass as well. A
         * nested inverse below that slot would append an intermediate fold
         * before an already allocated constant, changing every later index. */
        uint32_t minimum = fold_begin;
        for (p27_value *p = c->literals; p; p = p->literal_next) {
            if (!s->work) return;
            --s->work;
            if ((p->extra < at || (p->flags & N_IGNORE)) && none(s, p) && p->code >= minimum)
                minimum = (uint32_t)p->code + 1;
        }
        if (uses == 1 && p27_fold_expand(s, c, v, known, missing, minimum, 0, &budget)) {
            if (!p27_fold_mark(s, v, known)) return;
            uint32_t first = p27_fold_begin(v);
            if (!fold_begin || first < fold_begin) fold_begin = first;
        }
    }
}
static bool p27_fold_contains(p27_source *s, const p27_value *v, xxbyte_python_object object, unsigned depth)
{
    if (!v || depth > 8 || !s->work) return false;
    --s->work;
    return equal_constant(s, v->object, object, 0) || ((v->flags & N_FOLD_SOURCE)
        && (p27_fold_contains(s, v->a, object, depth + 1) || p27_fold_contains(s, v->b, object, depth + 1)));
}
static size_t p27_fold_depth(p27_source *s, const p27_value *v)
{
    if (!(v->flags & N_FOLD_SOURCE)) return constant_depth(s, v->object, 0);
    size_t left = p27_fold_depth(s, v->a), right = p27_fold_depth(s, v->b);
    return left == SIZE_MAX || right == SIZE_MAX ? SIZE_MAX : left > right + 1 ? left : right + 1;
}
static uint64_t p27_fold_bytes(p27_source *s, const p27_value *v)
{
    if (!(v->flags & N_FOLD_SOURCE)) return constant_bytes(s, v->object, 0);
    uint64_t left = p27_fold_bytes(s, v->a), right = p27_fold_bytes(s, v->b);
    return left == UINT64_MAX || right == UINT64_MAX ? UINT64_MAX : left + right + 1;
}
static bool p27_fold_order(p27_source *s, p27_code *c, p27_value *v, uint8_t *seen, unsigned phase)
{
    if (!(v->flags & N_FOLD_SOURCE)) return ordered_constant(s, c, v->object, seen,
        (v->flags & N_DIRECT) && !(v->flags & N_BASES), phase, 0);
    if (!p27_fold_order(s, c, v->a, seen, phase) || !p27_fold_order(s, c, v->b, seen, phase)) return false;
    if (!phase) return true;
    if (seen[v->code]) return false;
    for (uint32_t i = 0; i < v->code; i++) {
        xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (!seen[i] && (xxbyte_python_object_info(s->file, member(s, c, F(CONSTS), i), &d) != XXBYTE_STATUS_OK
            || d.kind != XXBYTE_PYTHON_OBJECT_NONE)) return false;
    }
    seen[v->code] = 1; return true;
}
static bool p27_fold_emitted(p27_source *s, p27_code *c)
{
    /* A compiler token can share the literal representation but not the
     * expression spelling: keyword names, class names and import levels
     * are emitted by syntax-specific paths. Inversion is admissible only
     * when expression() actually printed the recovered tree this epoch.
     * Run this on every structured body, including every child and retry. */
    for (p27_value *v = c->literals; v; v = v->literal_next) {
        if (!s->print_work) return false;
        --s->print_work;
        if ((v->flags & N_FOLD_SOURCE) && ((v->flags & N_FOLD_SYNTAX) || v->used != s->epoch)) {
            reason(s, (size_t)(c - s->codes), v->extra,
                "2.7 scalar fold cannot be emitted faithfully at its compiler-syntax use");
            return false;
        }
    }
    return true;
}
