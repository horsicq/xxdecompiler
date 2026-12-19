/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_py27_print.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_damaged.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* A release-local straight-line adapter. Branches and block-stack protocols
 * remain explicit fallbacks. Values have identity; DUP is never textual copy.
 * No source text is evaluated, and publication happens only after printing. */
#define OP(n) XXBYTE_PYTHON_ID_##n
#define F(n) XXBYTE_PYTHON_CODE_##n
#define P27_MAX 262144u
#define N_OPTIONAL 1u
#define N_IGNORE 2u
#define N_TOKEN 4u
#define N_DIRECT 8u
#define N_FOLD_SOURCE 32u /* proven scalar peephole expression */
#define N_FOLD_SYNTAX 64u /* a literal-only or compiler-token source use */
#define N_BASES 16u /* class bases: BUILD_TUPLE folded by the peephole pass */
enum p27_kind { V_CONST, V_NAME, V_ATTR, V_SUB, V_SLICE, V_UNARY, V_BINARY,
    V_COMPARE, V_CALL, V_TUPLE, V_LIST, V_SET, V_DICT, V_FN, V_IMPORT,
    V_FROM, V_CLASS, V_LOCALS, S_EXPR, S_STORE, S_DELETE, S_RETURN,
    S_RAISE, S_PRINT, S_EXEC, S_FROM };
typedef struct p27_value p27_value;
typedef struct p27_link { p27_value *value; struct p27_link *next; } p27_link;
struct p27_value {
    unsigned kind, flags, used;
    const char *text;
    xxbyte_python_object object;
    size_t code, count, extra, start, depth;
    p27_value *a, *b, *c, *next, *allocated, *literal_next;
    p27_link *items, *last;
};
typedef struct p27_code {
    xxbyte_python_code_view view;
    xxbyte_instruction *ops;
    uint32_t *offsets;
    uint64_t *shift; /* pre-peephole bytes added before each instruction */
    size_t count, parent;
    p27_value *first, *last, *return_value, *literals;
    unsigned state, published;
    bool class_body, unoptimized, pad, want_pad, layout_conflict, compact;
    struct p27_flow *flow; p27_value *flat; /* phase 3: xxdecompiler_python_py27_flow.inc */
    struct p27_defs *defs; /* phase 5: release-local scopes and definitions */
    struct p27_assignment *assignment; /* bounded pending target identities */
    unsigned manager_shape; /* arena-backed 2.7 compiler-history classification */
    unsigned comp_kind; /* 1: genexpr, 2: setcomp, 3: dictcomp */
} p27_code;
typedef struct p27_source {
    const xxbyte_python_file *file;
    const void *context;
    xxdecompiler_unit_result *result;
    xdc_arena arena;
    p27_code *codes;
    p27_value *values;
    size_t count, work, print_work, current;
    const xxdecompiler_unit_options *options;
    unsigned epoch;
    const xdc_writer *line_writer;
    size_t line_pos, line_total;
    bool sensitive, compact;
    struct p27_layout62 *layout62;
} p27_source;

#include "xxdecompiler_python_py27_history55.inc"

static bool wr(xdc_writer *w, const char *text) { return xdc_writer_write(w, text); }
static void disassemble(p27_source *s, xdc_writer *w, const xxbyte_python_code_view *view)
{
    /* Comments remain ASCII even for arbitrary Python 2 byte strings. */
    for (uint32_t offset = 0; offset < view->metadata.code_size;) {
        xxbyte_instruction ins; char formatted[512], line[560];
        if (!s->print_work) { w->text.status = XXDECOMPILER_LIMIT_REACHED; return; }
        --s->print_work;
        if (xxbyte_decode(XXBYTE_FAMILY_PYTHON, view->mode, view->code + offset, view->metadata.code_size - offset, offset, &ins) != XXBYTE_STATUS_OK || !ins.size) return;
        xxbyte_format_ex(&ins, 0, NULL, NULL, formatted, sizeof(formatted));
        snprintf(line, sizeof(line), "%06u  %s", offset, formatted);
        xdc_writer_comment(w, line); offset += ins.size;
    }
}
static p27_value *value(p27_source *s, unsigned kind)
{
    if (!s->work) return NULL;
    --s->work;
    p27_value *v = (p27_value *)xdc_arena_alloc(&s->arena, sizeof(*v));
    if (v) {
        memset(v, 0, sizeof(*v)); v->kind = kind;
        v->allocated = s->values; s->values = v;
    }
    return v;
}
static bool append(p27_source *s, p27_value *v, p27_value *item)
{
    if (!v || !item || !s->work || v->count >= P27_MAX) return false;
    --s->work;
    p27_link *link = (p27_link *)xdc_arena_alloc(&s->arena, sizeof(*link));
    if (!link) return false;
    link->value = item; link->next = NULL;
    if (v->last) v->last->next = link; else v->items = link;
    v->last = link; ++v->count; return true;
}
static bool statement(p27_code *c, p27_value *v)
{
    if (!v) return false;
    if (c->last) c->last->next = v; else c->first = v;
    c->last = v; return true;
}
/* One 2.7 identifier rule: the printer's. */
static bool identifier(const char *text, uint32_t flags) { return py27_identifier(text, flags); }
static const char *text(p27_source *s, xxbyte_python_object object)
{
    xxbyte_python_object_desc d; const uint8_t *bytes;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_BYTES && d.kind != XXBYTE_PYTHON_OBJECT_STR) || d.count > 1048576u
        || xxbyte_python_string_bytes(s->file, object, 0, d.count, &bytes) != XXBYTE_STATUS_OK || memchr(bytes, 0, d.count)) return NULL;
    char *result = (char *)xdc_arena_alloc(&s->arena, (size_t)d.count + 1);
    if (result) { memcpy(result, bytes, d.count); result[d.count] = 0; }
    return result;
}
static bool dotted(p27_source *s, const char *spelling, uint32_t flags)
{
    if (!spelling) return false;
    if (!*spelling) return true; /* relative from-import */
    for (const char *p = spelling; *p;) {
        size_t length = strcspn(p, ".");
        char *part = (char *)xdc_arena_alloc(&s->arena, length + 1);
        if (!part) return false;
        memcpy(part, p, length); part[length] = 0;
        if (!identifier(part, flags)) return false;
        p += length;
        if (*p) { ++p; if (!*p) return false; }
    }
    return true;
}
static xxbyte_python_object member(p27_source *s, const p27_code *c, xxbyte_python_code_field field, uint32_t index)
{
    xxbyte_python_object object = 0;
    (void)xxbyte_python_object_child(s->file, c->view.members[field], index, &object);
    return object;
}
static p27_value *name(p27_source *s, p27_code *c, xxbyte_python_code_field field, uint32_t index)
{
    const char *spelling = text(s, member(s, c, field, index));
    if (!identifier(spelling, c->view.metadata.flags)) return NULL;
    p27_value *v = value(s, V_NAME); if (v) v->text = spelling; return v;
}
static bool none(p27_source *s, p27_value *v)
{
    xxbyte_python_object_desc d;
    return v && v->kind == V_CONST && xxbyte_python_object_info(s->file, v->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static p27_value *p27_leftover_load(p27_source *, p27_code *, uint32_t, uint32_t);
static bool p27_leftover_unoptimized_pool(p27_source *, p27_code *);
static bool p27_fold_contains(p27_source *, const p27_value *, xxbyte_python_object, unsigned);
static bool p27_fold_order(p27_source *, p27_code *, p27_value *, uint8_t *, unsigned);
static bool equal_constant(p27_source *s, xxbyte_python_object a, xxbyte_python_object b, unsigned depth)
{
    xxbyte_python_object_desc x, y;
    if (!s->work || depth > 64) return false;
    --s->work;
    if (a == b) return true;
    if (xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK || x.kind != y.kind) return false;
    switch (x.kind) {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS: return true;
    case XXBYTE_PYTHON_OBJECT_INT: return x.int64_value == y.int64_value;
    case XXBYTE_PYTHON_OBJECT_LONG:
        if ((x.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && (y.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)) return x.int64_value == y.int64_value;
        if (x.count != y.count || x.count > s->work) return false;
        s->work -= x.count;
        for (size_t i = 0; i < x.count; i += 128) {
            uint16_t left[128], right[128]; size_t count = x.count - i, total; int nx, ny;
            if (count > 128) count = 128;
            if (xxbyte_python_long_digits(s->file, a, i, left, count, &total, &nx) != XXBYTE_STATUS_OK
                || xxbyte_python_long_digits(s->file, b, i, right, count, &total, &ny) != XXBYTE_STATUS_OK
                || nx != ny || memcmp(left, right, count * sizeof(*left))) return false;
        }
        return true;
    case XXBYTE_PYTHON_OBJECT_FLOAT: case XXBYTE_PYTHON_OBJECT_FLOAT_TEXT: return x.real_bits == y.real_bits;
    case XXBYTE_PYTHON_OBJECT_COMPLEX: case XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT: return x.real_bits == y.real_bits && x.imag_bits == y.imag_bits;
    case XXBYTE_PYTHON_OBJECT_BYTES: case XXBYTE_PYTHON_OBJECT_STR: {
        const uint8_t *left, *right;
        if (x.count != y.count || x.count > s->work) return false;
        s->work -= x.count;
        return xxbyte_python_string_bytes(s->file, a, 0, x.count, &left) == XXBYTE_STATUS_OK
            && xxbyte_python_string_bytes(s->file, b, 0, y.count, &right) == XXBYTE_STATUS_OK && (!x.count || !memcmp(left, right, x.count));
    }
    case XXBYTE_PYTHON_OBJECT_TUPLE:
        if (x.count != y.count) return false;
        for (uint32_t i = 0; i < x.count; i++) {
            xxbyte_python_object left, right;
            if (xxbyte_python_object_child(s->file, a, i, &left) != XXBYTE_STATUS_OK
                || xxbyte_python_object_child(s->file, b, i, &right) != XXBYTE_STATUS_OK || !equal_constant(s, left, right, depth + 1)) return false;
        }
        return true;
    default: return false;
    }
}
static bool contains_constant(p27_source *s, xxbyte_python_object root, xxbyte_python_object wanted, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (equal_constant(s, root, wanted, depth)) return true;
    if (xxbyte_python_object_info(s->file, root, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return false;
    for (uint32_t i = 0; i < d.count; i++) {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, root, i, &child) != XXBYTE_STATUS_OK) return false;
        if (contains_constant(s, child, wanted, depth + 1)) return true;
    }
    return false;
}
/* Python 2's peephole optimizer replaces loads of the reserved None name
 * with LOAD_CONST, retaining co_names. Omitted slice bounds, exec namespaces
 * and implicit returns instead introduce a constant without that name. */
static bool pool_history(p27_source *s, p27_code *c, size_t index, const uint8_t *constants)
{
    size_t names = c->view.metadata.name_count, count = c->view.metadata.const_count;
    size_t ghost = SIZE_MAX, nil = SIZE_MAX, low = 0, high = c->count + 1, expected = 0;
    size_t const_low = 0, const_high = c->count + 1, first_tuple = SIZE_MAX;
    xxbyte_python_object nil_object = 0;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, names + 1);
    if (!seen) return false;
    memset(seen, 0, names + 1);
    for (uint32_t i = 0; i < names; i++) {
        xxbyte_python_object_desc d; const uint8_t *bytes;
        if (!s->work) return false;
        --s->work;
        xxbyte_python_object o = member(s, c, F(NAMES), i);
        if (xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK) return false;
        if (d.count == 4 && xxbyte_python_string_bytes(s->file, o, 0, 4, &bytes) == XXBYTE_STATUS_OK && !memcmp(bytes, "None", 4)) {
            if (ghost != SIZE_MAX) return false;
            ghost = i;
        }
    }
    for (size_t pc = 0; pc < c->count; pc++) {
        const xxbyte_instruction *op = c->ops + pc;
        if (!op->operand_count || op->operands[0].type != XXBYTE_OPERAND_INDEX || op->operands[0].kind != XXBYTE_INDEX_NAME) continue;
        size_t slot = (size_t)op->operands[0].value;
        if (seen[slot]) continue;
        if (!c->unoptimized && expected == ghost && slot != ghost) ++expected;
        if (slot != expected || (slot == ghost && !c->unoptimized)) return false;
        seen[slot] = 1; ++expected;
        if (slot < ghost) low = pc + 1;
        if (slot > ghost && high == c->count + 1) high = pc;
    }
    if (!c->unoptimized && expected == ghost) ++expected;
    if (expected != names) return false;
    for (uint32_t i = 0; i < count; i++) {
        xxbyte_python_object o = member(s, c, F(CONSTS), i); xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) {
            if (nil != SIZE_MAX) return false;
            nil = i; nil_object = o;
        }
    }
    /* Constants folded into a literal tuple remain in the original pool. A
     * literal tuple recreates them; arbitrary unused constants do not. */
    for (uint32_t i = 0; i < count; i++) {
        xxbyte_python_object o = member(s, c, F(CONSTS), i); xxbyte_python_object_desc d;
        size_t at = SIZE_MAX; bool represented = constants[i] != 0;
        if (xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK) return false;
        for (p27_value *v = c->literals; v; v = v->literal_next) {
            xxbyte_python_object_desc root;
            if (!s->work) return false;
            --s->work;
            if (xxbyte_python_object_info(s->file, v->object, &root) != XXBYTE_STATUS_OK) return false;
            bool tuple = root.kind == XXBYTE_PYTHON_OBJECT_TUPLE && (!(v->flags & N_DIRECT) || (v->flags & N_BASES));
            bool contained = tuple && contains_constant(s, v->object, o, 0);
            bool folded = (v->flags & N_FOLD_SOURCE) && p27_fold_contains(s, v, o, 0);
            if (folded) represented = true;
            if (contained) represented = true;
            if ((d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && contained) || ((v->flags & N_FOLD_SOURCE) && v->code == i)) {
                if (i < first_tuple) first_tuple = i;
            } else if (v->code == i || contained || folded) {
                if (v->extra < at) at = v->extra;
            }
        }
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE && !c->class_body) represented = true;
        if (!represented) return false;
        if (i == nil || at == SIZE_MAX || (index && !c->class_body && !c->comp_kind && i == 0)) continue;
        if (i < nil && at + 1 > const_low) const_low = at + 1;
        if (i > nil && at < const_high) const_high = at;
    }
    if (c->unoptimized) return p27_leftover_unoptimized_pool(s, c);
    if (nil == SIZE_MAX) return ghost == SIZE_MAX;
    bool cached = index && !c->class_body && !c->comp_kind && nil == 0;
    bool late = first_tuple < nil;
    p27_value *choices[32]; size_t choices_count = 0;
    for (p27_value *v = c->literals; v; v = v->literal_next) {
        if (!none(s, v) || !(v->flags & N_OPTIONAL)) continue;
        if ((!cached && v->extra < const_low) || late) v->flags |= N_TOKEN;
        if (v->extra >= low && v->extra < high && choices_count < 32) choices[choices_count++] = v;
    }
    for (size_t attempt = 0; attempt <= choices_count; attempt++) {
        p27_value *choice = attempt ? choices[attempt - 1] : NULL;
        size_t first_word = SIZE_MAX, first_const = cached ? 0 : SIZE_MAX;
        for (p27_value *v = c->literals; v; v = v->literal_next) {
            if (!s->work) return false;
            --s->work;
            bool is_nil = none(s, v), has_nil = is_nil || contains_constant(s, v->object, nil_object, 0);
            if (!has_nil) continue;
            bool word = !(v->flags & N_IGNORE) && (!(v->flags & N_OPTIONAL) || (v->flags & N_TOKEN) || v == choice);
            if (word && v->extra < first_word) first_word = v->extra;
            if (is_nil && !word && v->extra < first_const) first_const = v->extra;
        }
        if (ghost == SIZE_MAX ? first_word != SIZE_MAX : first_word < low || first_word >= high) continue;
        if (!cached && (late ? first_const != SIZE_MAX
            : first_const != SIZE_MAX ? first_const < const_low || first_const >= const_high : const_high != c->count + 1)) continue;
        if (choice) choice->flags |= N_TOKEN;
        return true;
    }
    return false;
}
/* Phase 3 hooks (branches, loops, comprehensions), defined in
 * xxdecompiler_python_py27_flow.inc, included at the end of this file. */
typedef struct p27_flow_io { p27_value **stack; size_t *top, *pc, *begin; bool *terminal; p27_value **printing, **chained; uint8_t *locals, *constants; size_t *deepest; } p27_flow_io;
typedef struct p27_flow_print { p27_value *node[64], *resume[64]; unsigned phase[64]; size_t depth; bool elif; } p27_flow_print;
static int p27_flow_step(p27_source *, size_t, p27_flow_io);
static bool p27_flow_statement_base(const p27_code *, const p27_value *, size_t);
static bool p27_flow_assertion_load(const p27_code *, size_t);
static bool p27_flow_finish(p27_source *, size_t);
static void p27_flow_counts(const p27_code *, uint64_t *);
static bool p27_flow_expression(p27_source *, xdc_writer *, p27_value *, unsigned);
static bool p27_flow_statement(p27_source *, xdc_writer *, size_t, p27_value **, p27_flow_print *);
static bool p27_flow_leave(p27_source *, xdc_writer *, p27_value **, p27_flow_print *);
static bool same_target(p27_value *, p27_value *);
static bool p27_defs_prepare(p27_source *, size_t);
static bool p27_defs_finish(p27_source *, size_t);
static int p27_defs_step(p27_source *, size_t, p27_flow_io, uint8_t *, size_t *);
static bool p27_defs_closure(p27_source *, size_t, size_t, p27_value *, bool, size_t);
static bool p27_defs_expression(p27_source *, xdc_writer *, p27_value *, unsigned);
static bool p27_defs_parameters(p27_source *, xdc_writer *, size_t, p27_value *, unsigned);
static int p27_defs_decorators(p27_source *, xdc_writer *, p27_value **, unsigned);
static void p27_defs_shifts(p27_code *);
static bool p27_defs_named(p27_source *, const p27_value *);
static bool p27_defs_headers(p27_source *);
static bool p27_defs_invalidate(p27_source *);
static bool p27_defs_history(p27_source *, size_t);
static size_t p27_defs_comp_bias(const p27_value *);
static int p27_defs_comp_flow(p27_source *, size_t, p27_flow_io);
static int p27_defs_comp_call(p27_source *, xdc_writer *, p27_value *, unsigned);
static int p27_defs_comp_step(p27_source *, size_t, p27_flow_io);
static bool p27_assign_guard(p27_source *, size_t, p27_flow_io);
static bool p27_assign_unpack(p27_source *, size_t, p27_flow_io, uint32_t);
static bool p27_assign_store(p27_source *, size_t, p27_flow_io, p27_value *, p27_value *);
static int p27_assign_rotate(p27_source *, size_t, p27_flow_io);
static bool p27_definition_spelling(p27_source *, size_t, const char *, const char *);
static unsigned p27_manager_shape(p27_source *, size_t);
static bool p27_manager_stack(p27_source *, size_t, size_t *);
static bool stack_history(p27_code *c)
{
    uint64_t raw[9] = {0}, source[9] = {0};
    for (size_t i = 0; i < c->count; i++) {
        uint32_t id = c->ops[i].id;
        if (id == OP(DUP_TOP)) ++raw[0];
        else if (id == OP(DUP_TOPX)) ++raw[c->ops[i].operands[0].extra];
        else if (id == OP(ROT_TWO)) ++raw[6];
        else if (id == OP(ROT_THREE)) ++raw[7];
        else if (id == OP(ROT_FOUR)) ++raw[8];
    }
    for (p27_value *st = c->flat ? c->flat : c->first; st; st = c->flat ? st->literal_next : st->next) {
        if (st->kind == S_PRINT && st->a) source[0] += st->count, source[6] += st->count;
        if (st->kind == S_EXEC && st->b == st->c) ++source[0];
        if (st->kind != S_STORE) continue;
        if (st->flags & 0x10000u) { ++source[6]; if (st->extra == 3) ++source[7]; }
        if (st->items && st->count) source[0] += st->count - 1;
        if (!st->b || st->b->kind != V_BINARY || !st->b->flags) continue;
        if (!same_target(st->a, st->b->a)) return false;
        if (st->a->kind == V_ATTR) ++source[0], ++source[6];
        else if (st->a->kind == V_SUB) {
            p27_value *key = st->a->b;
            unsigned bounds = key->kind == V_SLICE && !key->flags ? !!key->a + !!key->b : 1;
            ++source[bounds ? bounds + 1 : 0]; ++source[6 + bounds];
        } else if (st->a->kind != V_NAME) return false;
    }
    p27_flow_counts(c, source);
    return !memcmp(raw, source, sizeof(raw));
}
static p27_value *pair(p27_source *s, unsigned kind, p27_value *a, p27_value *b)
{
    p27_value *v = value(s, kind); if (v) { v->a = a; v->b = b; } return v;
}
static bool same_target(p27_value *a, p27_value *b)
{
    if (!a || !b || a->kind != b->kind) return false;
    if (a == b) return true;
    if (a->kind == V_NAME) return !strcmp(a->text, b->text);
    if (a->kind == V_ATTR) return a->a == b->a && !strcmp(a->text, b->text);
    if (a->kind == V_SUB) {
        if (a->a != b->a) return false;
        if (a->b == b->b) return true;
        return a->b && b->b && a->b->kind == V_SLICE && b->b->kind == V_SLICE
            && a->b->a == b->b->a && a->b->b == b->b->b && a->b->c == b->b->c && a->b->flags == b->b->flags;
    }
    return false;
}
static void reason(p27_source *s, size_t index, size_t pc, const char *why)
{
    xxdecompiler_unit_code_result *r = s->result->code_objects + index;
    if (r->reason[0]) return;
    snprintf(r->reason, sizeof(r->reason), "%s", why);
    if (pc < s->codes[index].count) {
        const xxbyte_instruction *op = s->codes[index].ops + pc;
        r->offset = (uint32_t)op->address;
        snprintf(r->opcode, sizeof(r->opcode), "%s", op->mnemonic);
    }
}
static bool mangled(const char *n)
{
    size_t length = n ? strlen(n) : 0;
    return length > 2 && n[0] == '_' && n[1] == '_'
        && !(n[length - 2] == '_' && n[length - 1] == '_');
}
static bool parameter_spelling(p27_source *s, size_t index, const char *name)
{
    if (!mangled(name)) return true;
    for (unsigned depth = 0; index < s->count && depth < 65; depth++) {
        if (!s->print_work) return false;
        --s->print_work;
        if (s->codes[index].class_body) {
            const char *n = text(s, s->codes[index].view.members[F(NAME)]);
            return n && !n[strspn(n, "_")];
        }
        index = s->codes[index].parent;
    }
    return true;
}
static bool binding_proof(p27_source *s, size_t index)
{
    p27_code *c = s->codes + index;
    bool private_context = false;
    size_t at = index;
    for (unsigned depth = 0; at < s->count && depth < 65; depth++) {
        if (!s->work) return false;
        --s->work;
        if (s->codes[at].class_body) {
            const char *n = text(s, s->codes[at].view.members[F(NAME)]);
            if (!n) return false;
            private_context = n[strspn(n, "_")] != 0;
            break;
        }
        at = s->codes[at].parent;
    }
    for (uint32_t slot = 0; slot < c->view.metadata.name_count; slot++) {
        const char *n = text(s, member(s, c, F(NAMES), slot));
        bool by_name = false, global = false;
        if (!n || (private_context && mangled(n))) goto mangle;
        for (size_t pc = 0; pc < c->count; pc++) {
            if (!s->work) return false;
            --s->work;
            const xxbyte_instruction *op = c->ops + pc;
            if (!op->operand_count || op->operands[0].extra != slot) continue;
            by_name |= op->id == OP(LOAD_NAME) || op->id == OP(STORE_NAME) || op->id == OP(DELETE_NAME);
            global |= (op->id == OP(LOAD_GLOBAL)
                && (strcmp(n, "AssertionError") || !p27_flow_assertion_load(c, pc)))
                || op->id == OP(STORE_GLOBAL) || op->id == OP(DELETE_GLOBAL);
        }
        if (by_name && global) goto scope;
        if (global && index && !c->class_body) {
            for (uint32_t j = 0; j < c->view.metadata.local_count; j++) {
                if (!s->work) return false;
                --s->work;
                const char *local = text(s, member(s, c, F(VARNAMES), j));
                if (!local || !strcmp(n, local)) goto scope;
            }
        }
    }
    if (private_context)
        for (uint32_t slot = 0; slot < c->view.metadata.local_count; slot++) {
            if (!s->work) return false;
            --s->work;
            if (mangled(text(s, member(s, c, F(VARNAMES), slot)))) goto mangle;
        }
    return true;
scope:
    reason(s, index, 0, "2.7 name/global/fast access kinds conflict in the printed symbol table"); return false;
mangle:
    reason(s, index, 0, "2.7 private identifier would change under the active class mangling context"); return false;
}
/* Preserve the source allocator's first-use order as well as the peephole
 * append order. None placement is proved separately by pool_history. */
static bool ordered_constant(p27_source *s, p27_code *c, xxbyte_python_object object,
                            uint8_t *seen, bool direct, unsigned phase, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (!s->work || depth > 64) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) return true;
    bool tuple = d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && !direct;
    if (tuple) for (uint32_t i = 0; i < d.count; i++) {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK
            || !ordered_constant(s, c, child, seen, false, phase, depth + 1)) return false;
    }
    if (phase != (unsigned)tuple) return true;
    uint32_t slot = c->view.metadata.const_count;
    for (uint32_t i = 0; i < c->view.metadata.const_count; i++) {
        if (!s->work) return false;
        --s->work;
        /* 2.7's peephole pass appends every folded display separately,
         * including equal empty class-base tuples. It does not deduplicate
         * those generated slots like the source constant allocator does. */
        if (tuple && seen[i]) continue;
        if (equal_constant(s, object, member(s, c, F(CONSTS), i), 0)) { slot = i; break; }
    }
    if (slot == c->view.metadata.const_count) {
        reason(s, (size_t)(c - s->codes), 0, "2.7 printed constant has no source-allocation pool slot"); return false;
    }
    if (seen[slot]) return true;
    for (uint32_t i = 0; i < slot; i++) {
        xxbyte_python_object_desc prior;
        if (!s->work) return false;
        --s->work;
        if (!seen[i] && (xxbyte_python_object_info(s->file, member(s, c, F(CONSTS), i), &prior) != XXBYTE_STATUS_OK
            || prior.kind != XXBYTE_PYTHON_OBJECT_NONE)) {
            char why[160];
            snprintf(why, sizeof(why), "2.7 constant allocation order needs slot %u before slot %u", i, slot);
            reason(s, (size_t)(c - s->codes), 0, why); return false;
        }
    }
    seen[slot] = 1;
    return true;
}
static bool ordered_pool(p27_source *s, p27_code *c, size_t index)
{
    uint8_t *seen = xdc_arena_alloc(&s->arena, (size_t)c->view.metadata.const_count + 1);
    p27_value **loads = xdc_arena_alloc(&s->arena, (c->count + 1) * sizeof(*loads));
    if (!seen || !loads) return false;
    memset(seen, 0, (size_t)c->view.metadata.const_count + 1);
    memset(loads, 0, (c->count + 1) * sizeof(*loads));
    if (index && !c->class_body && !c->comp_kind && c->view.metadata.const_count) seen[0] = 1;
    for (p27_value *v = c->literals; v; v = v->literal_next) {
        if (!s->work || v->extra >= c->count) return false;
        --s->work; loads[v->extra] = v;
    }
    for (unsigned phase = 0; phase < 2; phase++)
        for (size_t pc = 0; pc < c->count; pc++) {
            if (!s->work) return false;
            --s->work;
            p27_value *v = loads[pc];
            if (v && !p27_fold_order(s, c, v, seen, phase)) return false;
        }
    for (uint32_t i = 0; i < c->view.metadata.const_count; i++) {
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, member(s, c, F(CONSTS), i), &d) != XXBYTE_STATUS_OK
            || (!seen[i] && d.kind != XXBYTE_PYTHON_OBJECT_NONE)) return false;
    }
    return true;
}
static bool future_proof(p27_source *s, p27_code *c, size_t index)
{
    uint32_t flags = 0;
    bool leading = true;
    static const struct { const char *name; uint32_t flag; } features[] = {
        {"division",0x2000u}, {"absolute_import",0x4000u}, {"with_statement",0x8000u},
        {"print_function",0x10000u}, {"unicode_literals",0x20000u}, {"nested_scopes",0}, {"generators",0}
    };
    for (p27_value *st = c->first; st; st = st->next) {
        if (!s->work) return false;
        --s->work;
        bool future = st->kind == S_FROM && st->a && !st->a->code && !strcmp(st->a->text,"__future__");
        if (!future) {
            if (!(st == c->first && st->kind == S_STORE && st->a && st->a->kind == V_NAME && !strcmp(st->a->text,"__doc__"))) leading = false;
            continue;
        }
        if (index || !leading || (st->a->flags & 2)) goto invalid;
        for (p27_link *p = st->a->items; p; p = p->next) {
            bool found = false;
            for (size_t i = 0; i < sizeof(features)/sizeof(*features); i++)
                if (!strcmp(p->value->text,features[i].name)) flags |= features[i].flag, found = true;
            if (!found || !(p = p->next)) goto invalid;
        }
    }
    if (index || flags == (c->view.metadata.flags & 0x3e000u)) return true;
invalid:
    reason(s, index, 0, "2.7 future flags/imports lack a matching leading compilation context"); return false;
}
/* Byte offsets, including odd addresses, map to instruction indexes. Prefix
 * interiors remain invalid. Arguments come from the decoder's unshifted extra. */
static bool normalize(p27_source *s, size_t index)
{
    p27_code *c = s->codes + index; size_t size = c->view.metadata.code_size;
    if (size > P27_MAX || size + 1 > s->work) { reason(s, index, 0, "2.7 normalizer instruction/work limit"); return false; }
    s->work -= size + 1;
    c->ops = (xxbyte_instruction *)xdc_arena_alloc(&s->arena, (size + 1) * sizeof(*c->ops));
    c->offsets = (uint32_t *)xdc_arena_alloc(&s->arena, (size + 1) * sizeof(*c->offsets));
    if (!c->ops || !c->offsets) return false;
    for (size_t i = 0; i <= size; i++) c->offsets[i] = UINT32_MAX;
    for (uint32_t offset = 0; offset < size;) {
        xxbyte_instruction *op = c->ops + c->count;
        if (xxbyte_decode(XXBYTE_FAMILY_PYTHON, c->view.mode, c->view.code + offset, size - offset, offset, op) != XXBYTE_STATUS_OK
            || !op->size || op->size > size - offset) return false;
        c->offsets[offset] = (uint32_t)c->count++; offset += op->size;
    }
    c->offsets[size] = (uint32_t)c->count;
    /* CPython 2.7's peephole pass is skipped when co_lnotab holds a 255
     * byte or the unoptimized code exceeds 32700 bytes. Optimization never
     * grows code, so the final size decides the second case exactly. */
    c->unoptimized = size > 32700u || (c->view.line_table && c->view.line_table_size
        && memchr(c->view.line_table, 255, c->view.line_table_size));
    return true;
}

/* Pre-peephole stack depth of a constant as the literal printer spells it:
 * tuples are displays, a complex with a real part is an addition. */
static size_t constant_depth(p27_source *s, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d; size_t best = 1;
    if (depth > 64 || !s->work) return SIZE_MAX;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return SIZE_MAX;
    if (d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT) return d.real != 0 ? 2 : 1;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return 1;
    for (uint32_t i = 0; i < d.count; i++) {
        xxbyte_python_object child; size_t need;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK) return SIZE_MAX;
        need = constant_depth(s, child, depth + 1);
        if (need == SIZE_MAX || need > SIZE_MAX - i) return SIZE_MAX;
        if (i + need > best) best = i + need;
    }
    return best;
}
/* Pre-peephole bytes of a printed constant: a tuple display is its items
 * plus BUILD_TUPLE, a complex with a real part is LOAD, LOAD, BINARY_ADD. */
static uint64_t constant_bytes(p27_source *s, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d; uint64_t total = 3;
    if (depth > 64 || !s->work) return UINT64_MAX;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return UINT64_MAX;
    if (d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT) return d.real != 0 ? 7 : 3;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return 3;
    for (uint32_t i = 0; i < d.count; i++) {
        xxbyte_python_object child; uint64_t size;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK) return UINT64_MAX;
        size = constant_bytes(s, child, depth + 1);
        if (size == UINT64_MAX || total > UINT64_MAX / 2 - size) return UINT64_MAX;
        total += size;
    }
    return total;
}
#include "xxdecompiler_python_py27_folds.inc"

static bool recover(p27_source *s, size_t index, unsigned depth)
{
    p27_code *c = s->codes + index;
    if (c->state) return c->state == 2;
    c->state = 1;
    if (depth > 64) { reason(s, index, 0, "2.7 definition nesting limit"); return false; }
    if (!c->ops) return false;
    if (!p27_defs_prepare(s, index)) return false;
    if (!binding_proof(s, index)) return false;
    if (c->view.metadata.const_count > 65535u) {
        reason(s, index, 0, "2.7 EXTENDED_ARG literal allocation/layout history is not proven"); return false;
    }
    if (index && ((c->view.metadata.flags ^ s->codes[0].view.metadata.flags) & 0x3e000u)) {
        reason(s, index, 0, "2.7 child future flags differ from the emitted module context"); return false;
    }
    if ((!index || c->class_body) && c->view.metadata.local_count) {
        reason(s, index, 0, "2.7 module/class fast-local layout is not source representable"); return false;
    }
    if (index && !c->class_body && !(c->view.metadata.flags & 2u)) {
        reason(s, index, 0, "2.7 function lacks NEWLOCALS compiler scope"); return false;
    }
    if (c->view.metadata.stacksize > 65535) return false;
    size_t capacity = c->view.metadata.stacksize ? (size_t)c->view.metadata.stacksize : 1, top = 0, pc = 0;
    p27_value **stack = (p27_value **)xdc_arena_alloc(&s->arena, capacity * sizeof(*stack));
    uint8_t *locals = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)c->view.metadata.local_count + 1);
    uint8_t *constants = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)c->view.metadata.const_count + 1);
    if (!stack || !locals || !constants) return false;
    memset(locals, 0, (size_t)c->view.metadata.local_count + 1);
    memset(constants, 0, (size_t)c->view.metadata.const_count + 1);
    if (index && !c->class_body && !c->comp_kind && (c->view.metadata.flags & 3u)) constants[0] = 1;
    size_t parameters = (size_t)c->view.metadata.argcount + !!(c->view.metadata.flags & 4u) + !!(c->view.metadata.flags & 8u);
    for (size_t i = 0; i < parameters; i++) locals[i] = 1;
    p27_value *printing = NULL, *chained = NULL;
    bool terminal = false;
    /* begin is the first instruction after the last empty-stack point:
     * the line-table entry of the next printed statement. */
    size_t begin = 0, deepest = 0;
#define NEED(n) do { if ((size_t)(n) > top) goto invalid; } while (0)
#define PUSH(v) do { p27_value *p27_push = (v); if (!p27_push || top >= (size_t)c->view.metadata.stacksize) goto invalid; stack[top++] = p27_push; } while (0)
#define POP() stack[--top]
#define ADD(v) do { p27_value *p27_statement = (v); if (!p27_statement) goto invalid; \
    if (top && !p27_flow_statement_base(c, p27_statement, top) \
        && !(p27_statement->kind == S_PRINT && stack[top - 1] == p27_statement->a \
            && p27_flow_statement_base(c, p27_statement, top - 1))) { \
        reason(s, index, pc, "2.7 statement crosses an unrelated pending expression"); return false; } \
    if (printing != p27_statement) { printing = NULL; } \
    if (!statement(c, p27_statement)) { goto invalid; } p27_statement->start = begin; } while (0)
    for (; pc < c->count; pc++) {
        const xxbyte_instruction *op = c->ops + pc;
        s->current = index;
        uint32_t id = op->id, arg = op->operand_count ? (uint32_t)op->operands[0].extra : 0;
        p27_value *a = NULL, *b = NULL, *v = NULL, *st = NULL;
        if (!s->work) goto invalid;
        --s->work;
        if (top > deepest) deepest = top;
        if (!top && !chained) begin = pc;
        p27_flow_io io = { stack, &top, &pc, &begin, &terminal, &printing, &chained, locals, constants, &deepest };
        if (!p27_assign_guard(s, index, io)) return false;
        {
            int flow = p27_flow_step(s, index, io);
            if (flow < 0) return false;
            if (flow > 0) continue;
        }
        if (terminal && p27_history55_raise(c, pc, top, printing, chained)) terminal = false;
        if (terminal) {
            /* CPython 2.7 can retain its implicit epilogue after RAISE. */
            if (id == OP(LOAD_CONST) && pc + 1 == c->count - 1 && c->ops[pc + 1].id == OP(RETURN_VALUE)) {
                v = value(s, V_CONST); if (!v) goto invalid; v->object = member(s, c, F(CONSTS), arg);
                v->extra = pc; v->code = arg; v->flags = N_IGNORE;
                v->literal_next = c->literals; c->literals = v;
                if (none(s, v)) { constants[arg] = 1; ++pc; continue; }
            }
            /* CPython 2.7 emits unreachable statements after return/raise
             * in the same suite; source still spells them in order. */
            terminal = false;
        }
        if (id == OP(LOAD_CONST)) {
            v = value(s, V_CONST); if (!v) goto invalid; v->object = member(s, c, F(CONSTS), arg);
            v->extra = pc; v->code = arg; v->depth = top; v->literal_next = c->literals; c->literals = v;
            constants[arg] = 1; PUSH(v);
        } else if (id == OP(LOAD_NAME) || id == OP(LOAD_GLOBAL) || id == OP(LOAD_FAST)) {
            if (index && !c->class_body && id == OP(LOAD_NAME) && (c->view.metadata.flags & 1u)) goto unsupported;
            v = name(s, c, id == OP(LOAD_FAST) ? F(VARNAMES) : F(NAMES), arg);
            if (!v) v = p27_leftover_load(s, c, id, arg);
            PUSH(v);
            if (index && !c->class_body && id == OP(LOAD_GLOBAL)) {
                for (uint32_t slot = 0; slot < c->view.metadata.local_count; slot++) {
                    if (!s->work) { goto invalid; } --s->work;
                    const char *local = text(s, member(s, c, F(VARNAMES), slot));
                    if (!local || !strcmp(local, v->text)) goto unsupported;
                }
            }
        } else if (id == OP(LOAD_LOCALS)) { PUSH(value(s, V_LOCALS));
        } else if (id == OP(LOAD_ATTR)) {
            NEED(1); a = POP();
            if (a->kind == V_IMPORT) {
                const char *part = text(s, member(s, c, F(NAMES), arg));
                const char *rest = a->text + a->extra;
                if (*rest != '.' || !part) goto invalid;
                ++rest; size_t length = strcspn(rest, ".");
                if (strlen(part) != length || strncmp(part, rest, length)) goto invalid;
                a->extra += length + 1; a->flags |= 4; PUSH(a);
            }
            else { v = pair(s, V_ATTR, a, NULL); if (!v) goto invalid;
                v->text = text(s, member(s, c, F(NAMES), arg));
                if (!identifier(v->text, c->view.metadata.flags)) goto invalid;
                PUSH(v); }
        } else if (id == OP(DUP_TOP) || id == OP(DUP_TOPX)) {
            size_t width = id == OP(DUP_TOP) ? 1 : arg;
            NEED(width); if (!width || width > 5 || width > capacity - top) goto invalid;
            memcpy(stack + top, stack + top - width, width * sizeof(*stack)); top += width;
        } else if (id == OP(ROT_TWO) || id == OP(ROT_THREE) || id == OP(ROT_FOUR)) {
            size_t width = id == OP(ROT_TWO) ? 2 : id == OP(ROT_THREE) ? 3 : 4;
            NEED(width); a = stack[top - 1];
            memmove(stack + top - width + 1, stack + top - width, (width - 1) * sizeof(*stack)); stack[top - width] = a;
        } else if (id == OP(UNARY_POSITIVE) || id == OP(UNARY_NEGATIVE) || id == OP(UNARY_NOT)
            || id == OP(UNARY_INVERT) || id == OP(UNARY_CONVERT)) {
            NEED(1); v = pair(s, V_UNARY, POP(), NULL); if (!v) goto invalid;
            v->text = id == OP(UNARY_POSITIVE) ? "+" : id == OP(UNARY_NEGATIVE) ? "-" : id == OP(UNARY_NOT) ? "not "
                : id == OP(UNARY_INVERT) ? "~" : "`"; PUSH(v);
        } else {
            const char *binary = NULL; bool inplace = false;
#define BIN(n, spelling) if (id == OP(BINARY_##n) || id == OP(INPLACE_##n)) { binary = spelling; inplace = id == OP(INPLACE_##n); }
            BIN(ADD, "+") BIN(SUBTRACT, "-") BIN(MULTIPLY, "*") BIN(DIVIDE, "/") BIN(TRUE_DIVIDE, "/")
            BIN(FLOOR_DIVIDE, "//") BIN(MODULO, "%") BIN(POWER, "**") BIN(LSHIFT, "<<") BIN(RSHIFT, ">>")
            BIN(AND, "&") BIN(OR, "|") BIN(XOR, "^")
#undef BIN
            if (binary || id == OP(COMPARE_OP)) {
                static const char *const cmp[] = { "<", "<=", "==", "!=", ">", ">=", "in", "not in", "is", "is not" };
                NEED(2); b = POP(); a = POP(); v = pair(s, binary ? V_BINARY : V_COMPARE, a, b); if (!v) goto invalid;
                if (!binary && arg >= sizeof(cmp) / sizeof(*cmp)) goto unsupported;
                if ((id == OP(BINARY_DIVIDE) || id == OP(INPLACE_DIVIDE)) && (c->view.metadata.flags & 0x2000u)) goto unsupported;
                if ((id == OP(BINARY_TRUE_DIVIDE) || id == OP(INPLACE_TRUE_DIVIDE)) && !(c->view.metadata.flags & 0x2000u)) goto unsupported;
                v->text = binary ? binary : cmp[arg]; v->flags = inplace; PUSH(v);
            } else if (id == OP(BINARY_SUBSCR)) {
                NEED(2); b = POP(); a = POP(); PUSH(pair(s, V_SUB, a, b));
            } else if (id == OP(BUILD_SLICE)) {
                NEED(arg); if (arg != 2 && arg != 3) goto invalid;
                v = value(s, V_SLICE); if (!v) goto invalid;
                if (arg == 3) v->c = POP();
                v->b = POP(); v->a = POP(); v->flags = arg;
                if (none(s, v->a)) v->a->flags |= N_OPTIONAL;
                if (none(s, v->b)) v->b->flags |= N_OPTIONAL;
                if (none(s, v->c)) v->c->flags |= N_OPTIONAL;
                PUSH(v);
            } else if ((id >= OP(SLICE_0) && id <= OP(SLICE_3))
                || (id >= OP(STORE_SLICE_0) && id <= OP(STORE_SLICE_3))
                || (id >= OP(DELETE_SLICE_0) && id <= OP(DELETE_SLICE_3))) {
                unsigned which = id >= OP(DELETE_SLICE_0) && id <= OP(DELETE_SLICE_3) ? 2
                    : id >= OP(STORE_SLICE_0) && id <= OP(STORE_SLICE_3) ? 1 : 0;
                unsigned bounds = id - (which == 2 ? OP(DELETE_SLICE_0) : which == 1 ? OP(STORE_SLICE_0) : OP(SLICE_0));
                NEED(1u + !!(bounds & 1u) + !!(bounds & 2u) + (which == 1));
                v = value(s, V_SLICE); if (!v) goto invalid;
                if (bounds & 2) v->b = POP();
                if (bounds & 1) v->a = POP();
                a = POP();
                a = pair(s, V_SUB, a, v); if (!a) goto invalid;
                if (!which) PUSH(a);
                else if (which == 1) { b = POP(); if (!p27_assign_store(s, index, io, a, b)) return false; }
                else { st = pair(s, S_DELETE, a, NULL); ADD(st); }
            } else if (id == OP(BUILD_TUPLE) || id == OP(BUILD_LIST) || id == OP(BUILD_SET)) {
                NEED(arg); v = value(s, id == OP(BUILD_TUPLE) ? V_TUPLE : id == OP(BUILD_LIST) ? V_LIST : V_SET);
                if (v) v->start = pc;
                for (size_t i = top - arg; i < top; i++) if (!append(s, v, stack[i])) goto invalid;
                top -= arg; PUSH(v);
            } else if (id == OP(UNPACK_SEQUENCE)) {
                if (!p27_assign_unpack(s, index, io, arg)) return false;
            } else if (id == OP(BUILD_MAP)) {
                v = value(s, V_DICT); if (!v) goto invalid; v->extra = arg; PUSH(v);
            } else if (id == OP(STORE_MAP)) {
                NEED(3); a = POP(); b = POP(); v = stack[top - 1];
                if (v->kind != V_DICT || !append(s, v, a) || !append(s, v, b)) goto invalid;
            } else if (id == OP(CALL_FUNCTION) || id == OP(CALL_FUNCTION_VAR) || id == OP(CALL_FUNCTION_KW) || id == OP(CALL_FUNCTION_VAR_KW)) {
                size_t positional = arg & 255u, keywords = (arg >> 8) & 255u;
                bool star = id == OP(CALL_FUNCTION_VAR) || id == OP(CALL_FUNCTION_VAR_KW);
                bool dstar = id == OP(CALL_FUNCTION_KW) || id == OP(CALL_FUNCTION_VAR_KW);
                size_t n = positional + 2 * keywords + star + dstar;
                if (arg > 65535) goto invalid;
                NEED(n + 1);
                v = value(s, V_CALL); if (!v) goto invalid;
                if (dstar) v->c = POP();
                if (star) v->b = POP();
                for (size_t i = top - positional - 2 * keywords; i < top; i++) if (!append(s, v, stack[i])) goto invalid;
                top -= positional + 2 * keywords; v->a = POP(); v->flags = (unsigned)positional;
                /* The class dictionary function is consumed by BUILD_CLASS. */
                PUSH(v);
            } else if (id == OP(MAKE_FUNCTION) || id == OP(MAKE_CLOSURE)) {
                NEED((size_t)arg + 1 + (id == OP(MAKE_CLOSURE))); a = POP();
                if (a->kind != V_CONST) goto invalid;
                size_t child = SIZE_MAX;
                for (size_t i = 0; i < s->count; i++) { if (!s->work) goto invalid; --s->work;
                    if (s->codes[i].view.object == a->object) { child = i; break; } }
                if (child == SIZE_MAX || s->codes[child].parent != index) goto invalid;
                p27_value *closure = id == OP(MAKE_CLOSURE) ? POP() : NULL;
                if (!p27_defs_closure(s, index, child, closure, id == OP(MAKE_CLOSURE), pc)) return false;
                if ((s->codes[child].view.metadata.flags ^ c->view.metadata.flags) & 0x3e000u) {
                    reason(s, index, pc, "2.7 child future flags cannot be recreated at this definition site"); return false;
                }
                v = value(s, V_FN); if (!v) goto invalid; v->code = child;
                for (size_t i = top - arg; i < top; i++) if (!append(s, v, stack[i])) goto invalid;
                top -= arg; (void)recover(s, child, depth + 1);
                if (s->codes[child].view.metadata.free_count && s->codes[child].state != 2) {
                    reason(s, index, pc, "2.7 closure child has no printable capture proof"); return false;
                }
                PUSH(v);
            } else if (id == OP(BUILD_CLASS)) {
                NEED(3); p27_value *dict = POP(); b = POP(); a = POP();
                if (dict->kind != V_CALL || dict->count || dict->b || dict->c || dict->a->kind != V_FN || dict->a->count
                    || a->kind != V_CONST) goto unsupported;
                v = pair(s, V_CLASS, a, b); if (!v) goto invalid; v->code = dict->a->code;
                p27_code *child = s->codes + v->code;
                xxbyte_python_object_desc class_token;
                if (xxbyte_python_object_info(s->file, a->object, &class_token) != XXBYTE_STATUS_OK
                    || class_token.kind != XXBYTE_PYTHON_OBJECT_BYTES) {
                    reason(s, index, pc, "2.7 class name is not a compiler byte-string token"); return false;
                }
                const char *class_name = text(s, a->object), *code_name = text(s, child->view.members[F(NAME)]);
                if (!child->class_body || !class_name || !code_name || strcmp(class_name, code_name)) {
                    reason(s, index, pc, "2.7 class creation lacks a matching name/prologue proof"); return false;
                }
                if (b->kind == V_CONST) b->flags |= N_DIRECT | N_BASES;
                s->codes[v->code].class_body = true; PUSH(v);
            } else if (id == OP(STORE_NAME) || id == OP(STORE_GLOBAL) || id == OP(STORE_FAST)
                || id == OP(STORE_ATTR) || id == OP(STORE_SUBSCR)) {
                if (index && !c->class_body && id == OP(STORE_NAME)) goto unsupported;
                if (id == OP(STORE_ATTR)) { NEED(2); a = POP(); b = POP(); v = pair(s, V_ATTR, a, NULL); if (!v) goto invalid;
                    v->text = text(s, member(s, c, F(NAMES), arg)); if (!identifier(v->text, c->view.metadata.flags)) goto invalid; }
                else if (id == OP(STORE_SUBSCR)) { NEED(3); p27_value *key = POP(); a = POP(); b = POP(); v = pair(s, V_SUB, a, key); }
                else { NEED(1); b = POP(); v = name(s, c, id == OP(STORE_FAST) ? F(VARNAMES) : F(NAMES), arg);
                    if (id == OP(STORE_FAST)) locals[arg] = 1; }
                if (!v) goto invalid;
                if (b->kind == V_FROM) {
                    if (v->kind != V_NAME) { reason(s, index, pc, "2.7 import alias target is not a name binding"); return false; }
                    if (!append(s, b->a, b) || !append(s, b->a, v)) goto invalid;
                } else {
                    if (!p27_assign_store(s, index, io, v, b)) return false;
                }
            } else if (id == OP(DELETE_NAME) || id == OP(DELETE_GLOBAL) || id == OP(DELETE_FAST)
                || id == OP(DELETE_ATTR) || id == OP(DELETE_SUBSCR)) {
                if (index && !c->class_body && id == OP(DELETE_NAME)) goto unsupported;
                if (id == OP(DELETE_ATTR)) { NEED(1); v = pair(s, V_ATTR, POP(), NULL); if (!v) goto invalid;
                    v->text = text(s, member(s, c, F(NAMES), arg)); if (!identifier(v->text, c->view.metadata.flags)) goto invalid; }
                else if (id == OP(DELETE_SUBSCR)) { NEED(2); b = POP(); a = POP(); v = pair(s, V_SUB, a, b); }
                else { v = name(s, c, id == OP(DELETE_FAST) ? F(VARNAMES) : F(NAMES), arg); if (id == OP(DELETE_FAST)) locals[arg] = 1; }
                ADD(pair(s, S_DELETE, v, NULL));
            } else if (id == OP(IMPORT_NAME)) {
                NEED(2); b = POP(); a = POP(); xxbyte_python_object_desc level;
                if (a->kind != V_CONST || xxbyte_python_object_info(s->file, a->object, &level) != XXBYTE_STATUS_OK) goto invalid;
                if (level.kind != XXBYTE_PYTHON_OBJECT_INT) {
                    reason(s, index, pc, "2.7 import level is not a compiler int token"); return false;
                }
                if (!(level.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || level.int64_value < -1 || level.int64_value > 255) goto invalid;
                v = value(s, V_IMPORT); if (!v) goto invalid;
                v->text = text(s, member(s, c, F(NAMES), arg)); if (!dotted(s, v->text, c->view.metadata.flags)) goto invalid;
                if (level.int64_value <= 0 && level.int64_value != ((c->view.metadata.flags & 0x4000u) ? 0 : -1)) {
                    reason(s, index, pc, "2.7 import level differs from the future-import source context"); return false;
                }
                /* Validate every dotted component before printing source. */
                for (const char *p = v->text; *p; p++) if (!( (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')
                    || (*p >= '0' && *p <= '9') || *p == '_' || *p == '.')) goto invalid;
                v->a = b; v->code = level.int64_value > 0 ? (size_t)level.int64_value : 0;
                a->flags |= N_DIRECT; /* import levels are compiler syntax, not expressions */
                b->flags |= N_DIRECT;
                if (none(s, b)) b->flags |= N_IGNORE;
                v->extra = strcspn(v->text, "."); PUSH(v);
            } else if (id == OP(IMPORT_FROM)) {
                NEED(1); if (stack[top - 1]->kind != V_IMPORT) goto invalid;
                v = pair(s, V_FROM, stack[top - 1], NULL); if (!v) goto invalid;
                v->text = text(s, member(s, c, F(NAMES), arg)); if (!identifier(v->text, c->view.metadata.flags)) goto invalid; PUSH(v);
            } else if (id == OP(IMPORT_STAR)) {
                NEED(1); a = POP(); if (a->kind != V_IMPORT) goto invalid; a->flags |= 2; ADD(pair(s, S_FROM, a, NULL));
            } else if (id == OP(PRINT_ITEM) || id == OP(PRINT_ITEM_TO) || id == OP(PRINT_NEWLINE) || id == OP(PRINT_NEWLINE_TO)) {
                if (c->view.metadata.flags & 0x10000u) goto unsupported;
                bool to = id == OP(PRINT_ITEM_TO) || id == OP(PRINT_NEWLINE_TO);
                bool newline = id == OP(PRINT_NEWLINE) || id == OP(PRINT_NEWLINE_TO);
                NEED((size_t)to + !newline); if (to) a = POP(); if (!newline) b = POP();
                p27_value print_check = {0}; print_check.kind = S_PRINT;
                size_t pending = top - (to && top && stack[top - 1] == a ? 1u : 0u);
                if (!p27_flow_statement_base(c, &print_check, pending)) {
                    reason(s, index, pc, "2.7 print crosses an unrelated pending expression"); return false;
                }
                if (printing && printing->a != a) printing = NULL;
                if (!printing) { printing = pair(s, S_PRINT, a, NULL); ADD(printing); }
                if (b && !append(s, printing, b)) goto invalid;
                if (newline) { printing->flags = 1; printing = NULL; }
            } else if (id == OP(EXEC_STMT)) {
                NEED(3); p27_value *l = POP(); b = POP(); a = POP(); st = pair(s, S_EXEC, a, b); if (!st) goto invalid;
                if (b == l && none(s, b)) b->flags |= N_OPTIONAL;
                st->c = l; ADD(st); printing = NULL;
            } else if (id == OP(RAISE_VARARGS)) {
                NEED(arg); if (arg > 3) goto invalid; st = value(s, S_RAISE);
                for (size_t i = top - arg; i < top; i++) if (!append(s, st, stack[i])) goto invalid;
                top -= arg; ADD(st); terminal = true;
            } else if (id == OP(POP_TOP)) {
                NEED(1); a = POP();
                if (a->kind == V_IMPORT && a->count) ADD(pair(s, S_FROM, a, NULL));
                else if (printing && printing->a == a) printing = NULL;
                else { ADD(pair(s, S_EXPR, a, NULL)); printing = NULL; }
            } else if (id == OP(RETURN_VALUE)) {
                NEED(1); a = POP(); c->return_value = a;
                if (none(s, a)) a->flags |= index && !c->class_body ? N_OPTIONAL : N_IGNORE;
                ADD(pair(s, S_RETURN, a, NULL)); terminal = true;
            } else if (id == OP(NOP)) {
                /* 2.7 line/debug NOPs have no source-visible effect. */
            } else { unsupported: reason(s, index, pc, "2.7 opcode/control-flow protocol requires later phases"); return false; }
        }
    }
    if (top || chained || c->assignment || !terminal) goto invalid;
    p27_leftover_folds(s, c, constants);
    /* co_stacksize is computed before the peephole pass. A folded constant
     * expression (for example 1.0/3.0 inside a tuple) needs more depth than
     * its printed constant; such histories are refused, never guessed. */
    for (p27_value *v = c->literals; v; v = v->literal_next) {
        size_t need = (v->flags & (N_DIRECT | N_IGNORE)) ? 1 : p27_fold_depth(s, v);
        if (need == SIZE_MAX) goto invalid;
        if (v->depth + need > deepest) deepest = v->depth + need;
    }
    /* The 255-byte line-table test runs before the peephole pass, on the
     * unfolded displays the printer emits. */
    c->shift = (uint64_t *)xdc_arena_alloc(&s->arena, (c->count + 1) * sizeof(*c->shift));
    if (!c->shift) goto invalid;
    memset(c->shift, 0, (c->count + 1) * sizeof(*c->shift));
    for (p27_value *v = c->literals; v; v = v->literal_next) {
        uint64_t bytes = (v->flags & (N_DIRECT | N_IGNORE)) ? 3 : p27_fold_bytes(s, v);
        if (bytes == UINT64_MAX || v->extra >= c->count) goto invalid;
        c->shift[v->extra + 1] += bytes - 3;
    }
    if (!p27_flow_finish(s, index)) return false;
    p27_defs_shifts(c);
    for (size_t i = 0; i < c->count; i++) {
        if (c->shift[i + 1] > UINT64_MAX / 4 - c->shift[i]) goto invalid;
        c->shift[i + 1] += c->shift[i];
    }
    if (!p27_manager_stack(s, index, &deepest)) return false;
    if (deepest != (size_t)c->view.metadata.stacksize) {
        reason(s, index, 0, "2.7 stack depth history differs from printable source (folded expression)"); return false;
    }
    for (size_t i = 0; i < (size_t)c->view.metadata.local_count; i++) if (!locals[i]) {
        reason(s, index, pc, "2.7 local table contains an unrecovered binding"); return false;
    }
    if (!stack_history(c)) { reason(s, index, 0, "2.7 stack permutation needs an assignment/protocol proof"); return false; }
    if (!pool_history(s, c, index, constants)) { reason(s, index, 0, "2.7 constant/name pool history is not faithfully representable"); return false; }
    if (!ordered_pool(s, c, index)) { reason(s, index, 0, "2.7 constant allocation/deduplication order is not proven"); return false; }
    if (!future_proof(s, c, index)) return false;
    if (!p27_defs_finish(s, index)) return false;
    if (index && !c->class_body && !(c->view.metadata.flags & 1u)) {
        bool unoptimized = false;
        for (size_t i = 0; i < c->count; i++) if (c->ops[i].id == OP(IMPORT_STAR) || c->ops[i].id == OP(EXEC_STMT)) unoptimized = true;
        if (!unoptimized) { reason(s, index, 0, "2.7 unoptimized function needs exec/import-star scope provenance"); return false; }
    }
    c->state = 2; return true;
invalid:
    reason(s, index, pc, "2.7 stack/identity/operand or resource proof failed"); return false;
#undef NEED
#undef PUSH
#undef POP
#undef ADD
}

/* Printed forms that CPython 2.7's peephole pass rewrites: None names, tuple
 * displays of constants, complex additions and constant unary/binary
 * operations. A body that prints one must reproduce the original's peephole
 * state through its line table. */
static void peephole_literal(p27_source *s, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind == XXBYTE_PYTHON_OBJECT_NONE
        || d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || ((d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT) && d.real != 0))
        s->sensitive = true;
}
static bool constant_items(const p27_value *v)
{
    for (const p27_link *p = v->items; p; p = p->next) if (p->value->kind != V_CONST) return false;
    return true;
}
/* The shared printer and the 2.7 printing entry points work on a py_source.
 * This view lends them the adapter's file, arena, budget and current code. */
typedef struct p27_bridge { py_source source; py_code code; } p27_bridge;
static void bridge_open(p27_source *s, p27_bridge *b)
{
    memset(b, 0, sizeof(*b));
    b->source.file = s->file; b->source.arena = s->arena; b->source.print_work = s->print_work;
    b->source.codes = &b->code; b->source.count = 1; b->source.options = s->options;
    b->code.view = s->codes[s->current].view;
}
static bool bridge_close(p27_source *s, p27_bridge *b, bool ok)
{
    s->arena = b->source.arena; s->print_work = b->source.print_work;
    return ok;
}
static bool literal(p27_source *s, xdc_writer *w, xxbyte_python_object object, unsigned depth)
{
    peephole_literal(s, object);
    /* Tuples, floats, complex and None use the shared literal dispatcher; it
     * hands str, unicode, int and long to py27_print_literal. */
    p27_bridge bridge;
    bridge_open(s, &bridge);
    return bridge_close(s, &bridge, py_print_literal(&bridge.source, w, object, depth));
}
static bool expression(p27_source *, xdc_writer *, p27_value *, unsigned);
static bool p27_layout62_item(p27_source *, xdc_writer *, const p27_value *);
static bool p27_ellipsis_tuple(p27_source *s, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_ELLIPSIS) return true;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return false;
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK) return false;
        if (p27_ellipsis_tuple(s, child, depth + 1)) return true;
    }
    return false;
}
static bool p27_ellipsis_literal(p27_source *s, xdc_writer *w, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_ELLIPSIS) return wr(w, "...");
    if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE)
    {
        if (!wr(w, "(")) return false;
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK) return false;
            if ((i && !wr(w, ", ")) || !p27_ellipsis_literal(s, w, child, depth + 1)) return false;
        }
        return (d.count != 1 || wr(w, ",")) && wr(w, ")");
    }
    return literal(s, w, object, depth + 1);
}
/* Render one operand with this adapter (value identity, peephole
 * sensitivity) and hand it to a 2.7 statement emitter as verbatim text. */
static py_expr *rendered(p27_source *s, xdc_writer *w, p27_value *v, unsigned depth)
{
    xdc_writer scratch;
    py_expr *e = NULL;
    if (!v) return NULL;
    xdc_writer_init(&scratch, w->text.limit);
    if (expression(s, &scratch, v, depth + 1) && scratch.text.status == XXDECOMPILER_OK && scratch.text.size) {
        char *copy = (char *)xdc_arena_alloc(&s->arena, scratch.text.size + 1);
        e = (py_expr *)xdc_arena_alloc(&s->arena, sizeof(*e));
        if (copy && e) {
            memcpy(copy, scratch.text.data, scratch.text.size); copy[scratch.text.size] = 0;
            memset(e, 0, sizeof(*e)); e->kind = PE_RENDERED; e->text = copy;
            e->first_op = PY_NO_INDEX; e->creation_op = PY_NO_INDEX;
        } else e = NULL;
    }
    xdc_writer_free(&scratch);
    return e;
}
static bool body(p27_source *, xdc_writer *, size_t, unsigned);
static bool signature(p27_source *s, xdc_writer *w, size_t index, p27_value *fn, const char *spelling, unsigned depth)
{
    p27_code *c = s->codes + index; const xxbyte_python_code_object *m = &c->view.metadata;
    if (depth > 64 || !identifier(spelling, m->flags) || !wr(w, "def ") || !wr(w, spelling) || !wr(w, "(")
        || !p27_defs_parameters(s, w, index, fn, depth + 1)) return false;
    if (!wr(w, "):\n") || !xdc_writer_indent(w, 1) || !body(s, w, index, depth + 1) || !xdc_writer_indent(w, -1)) return false;
    return true;
}
static bool expression(p27_source *s, xdc_writer *w, p27_value *v, unsigned depth)
{
    if (!v || depth > 64 || !s->print_work || v->used == s->epoch) return false;
    v->used = s->epoch;
    --s->print_work;
    switch (v->kind) {
    case V_CONST:
        if (v->flags & N_FOLD_SOURCE) {
            s->sensitive = true;
            return wr(w, "((") && expression(s, w, v->a, depth + 1) && wr(w, ") ")
                && wr(w, v->text) && wr(w, " (") && expression(s, w, v->b, depth + 1) && wr(w, "))");
        }
        return !(none(s, v) && (v->flags & N_IGNORE)) && literal(s, w, v->object, depth + 1);
    case V_NAME:
        if (!strcmp(v->text, "None")) s->sensitive = true;
        return wr(w, v->text);
    case V_ATTR: return wr(w, "(") && expression(s, w, v->a, depth + 1) && wr(w, ").") && wr(w, v->text);
    case V_SUB:
        /* BUILD_SLICE 2 is compiler-generated inside a multi-index slice,
         * where the comma keeps the extended subscription protocol. Alone,
         * these bounds would select SLICE_0..3 instead. */
        if (v->b->kind == V_SLICE && v->b->flags == 2) {
            reason(s, s->current, 0, "2.7 standalone BUILD_SLICE 2 would select the legacy slice protocol"); return false;
        }
        if (!wr(w, "(") || !expression(s, w, v->a, depth + 1) || !wr(w, ")[")) return false;
        if (v->b->kind == V_CONST && v->b->used != s->epoch)
        {
            xxbyte_python_object_desc key;
            if (xxbyte_python_object_info(s->file, v->b->object, &key) == XXBYTE_STATUS_OK
                && key.kind == XXBYTE_PYTHON_OBJECT_TUPLE && key.count && p27_ellipsis_tuple(s, v->b->object, 0))
            {
                v->b->used = s->epoch;
                for (uint32_t i = 0; i < key.count; i++)
                {
                    xxbyte_python_object child;
                    if (xxbyte_python_object_child(s->file, v->b->object, i, &child) != XXBYTE_STATUS_OK) return false;
                    if ((i && !wr(w, ", ")) || !p27_ellipsis_literal(s, w, child, depth + 1)) return false;
                }
                if (key.count == 1 && !wr(w, ",")) return false;
                return wr(w, "]");
            }
        }
        if (v->b->kind == V_TUPLE && v->b->count) {
            if (v->b->used == s->epoch) return false;
            if (constant_items(v->b)) s->sensitive = true;
            v->b->used = s->epoch;
            for (p27_link *p = v->b->items; p; p = p->next)
                if ((p != v->b->items && !wr(w, ", ")) || !expression(s, w, p->value, depth + 1)) return false;
            if (v->b->count == 1 && !wr(w, ",")) return false;
        } else if (!expression(s, w, v->b, depth + 1)) return false;
        return wr(w, "]");
    case V_SLICE:
        if (v->a && (!(v->a->flags & N_OPTIONAL) || !none(s, v->a) || (v->a->flags & N_TOKEN)) && !expression(s, w, v->a, depth + 1)) return false;
        if (!wr(w, ":")) return false;
        if (v->b && (!(v->b->flags & N_OPTIONAL) || !none(s, v->b) || (v->b->flags & N_TOKEN)) && !expression(s, w, v->b, depth + 1)) return false;
        if (v->c) {
            if (!wr(w, ":")) return false;
            if ((!(v->c->flags & N_OPTIONAL) || !none(s, v->c) || (v->c->flags & N_TOKEN)) && !expression(s, w, v->c, depth + 1)) return false;
        }
        return true;
    case V_UNARY:
        if (v->a && v->a->kind == V_CONST) s->sensitive = true;
        if (!strcmp(v->text, "`")) {
            py_expr *operand = rendered(s, w, v->a, depth);
            p27_bridge bridge;
            if (!operand) return false;
            bridge_open(s, &bridge);
            py_expr unary;
            memset(&unary, 0, sizeof(unary));
            unary.kind = PE_UNARY;
            unary.text = "`";
            unary.a = operand;
            /* Use the shared expression dispatch for UNARY_CONVERT too. */
            return bridge_close(s, &bridge, py_print_expr(&bridge.source, w, &unary, depth + 1));
        }
        /* The 2.7 parser folds a minus applied directly to a number token;
         * a parenthesized operand keeps the UNARY_NEGATIVE instruction. */
        if (v->a && v->a->kind == V_CONST && !strcmp(v->text, "-"))
            return wr(w, "(-(") && expression(s, w, v->a, depth + 1) && wr(w, "))");
        return wr(w, "(") && wr(w, v->text) && expression(s, w, v->a, depth + 1) && wr(w, ")");
    case V_BINARY: case V_COMPARE:
        if (v->a && v->b && v->a->kind == V_CONST && v->b->kind == V_CONST) s->sensitive = true;
        /* Folded negative literals bind below power; other operands already
         * carry their expression grouping. Doubling every group can exhaust
         * the old compiler's parser stack on otherwise valid expressions. */
        if (v->kind == V_BINARY && v->a && v->a->kind == V_CONST && !strcmp(v->text, "**"))
            return !v->flags && wr(w, "((") && expression(s, w, v->a, depth + 1) && wr(w, ") ** ")
                && expression(s, w, v->b, depth + 1) && wr(w, ")");
        return !v->flags && wr(w, "(") && expression(s, w, v->a, depth + 1) && wr(w, " ") && wr(w, v->text)
            && wr(w, " ") && expression(s, w, v->b, depth + 1) && wr(w, ")");
    case V_TUPLE: case V_LIST: case V_SET: case V_DICT: {
        const char *left = v->kind == V_TUPLE ? "(" : v->kind == V_LIST ? "[" : "{";
        const char *right = v->kind == V_TUPLE ? ")" : v->kind == V_LIST ? "]" : "}";
        if ((v->kind == V_SET && !v->count) || (v->kind == V_DICT && v->count / 2 != v->extra) || !wr(w, left)) return false;
        if (v->kind != V_DICT && constant_items(v)) s->sensitive = true;
        for (p27_link *p = v->items; p; p = p->next) {
            if (p != v->items && !wr(w, ", ")) return false;
            if (!p27_layout62_item(s, w, v->kind == V_DICT && p->next ? p->next->value : p->value)) return false;
            if (!expression(s, w, p->value, depth + 1)) return false;
            if (v->kind == V_DICT) { p = p->next; if (!p || !wr(w, ": ") || !expression(s, w, p->value, depth + 1)) return false; }
        }
        return (v->kind != V_TUPLE || v->count != 1 || wr(w, ",")) && wr(w, right);
    }
    case V_CALL: {
        int scoped = p27_defs_comp_call(s, w, v, depth);
        if (scoped) return scoped > 0;
        if (!expression(s, w, v->a, depth + 1) || !wr(w, "(")) return false;
        bool comma = false; size_t i = 0;
        for (p27_link *p = v->items; p; p = p->next, i++) {
            if (comma && !wr(w, ", ")) return false;
            comma = true;
            if (i >= v->flags) {
                p->value->flags |= N_FOLD_SYNTAX;
                const char *key = p->value->kind == V_CONST ? text(s, p->value->object) : NULL;
                xxbyte_python_object_desc key_desc;
                if (!key || xxbyte_python_object_info(s->file, p->value->object, &key_desc) != XXBYTE_STATUS_OK
                    || key_desc.kind != XXBYTE_PYTHON_OBJECT_BYTES
                    || !identifier(key, s->codes[s->current].view.metadata.flags) || !wr(w, key) || !wr(w, "=")) return false;
                p = p->next; if (!p) return false;
            }
            if (!expression(s, w, p->value, depth + 1)) return false;
        }
        if (v->b && ((comma && !wr(w, ", ")) || !wr(w, "*") || !expression(s, w, v->b, depth + 1))) return false;
        if (v->c && (((comma || v->b) && !wr(w, ", ")) || !wr(w, "**") || !expression(s, w, v->c, depth + 1))) return false;
        return wr(w, ")");
    }
    default: return p27_defs_expression(s, w, v, depth);
    }
}
static bool import_from(p27_source *s, xdc_writer *w, p27_value *v)
{
    xxbyte_python_object_desc d;
    if (!v->a || v->a->kind != V_CONST || xxbyte_python_object_info(s->file, v->a->object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count != ((v->flags & 2) ? 1 : v->count / 2)) return false;
    uint32_t slot = 0;
    for (p27_link *p = v->items; p; p = p->next, slot++) {
        xxbyte_python_object o; xxbyte_python_object_desc item;
        if (xxbyte_python_object_child(s->file, v->a->object, slot, &o) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, o, &item) != XXBYTE_STATUS_OK || item.kind != XXBYTE_PYTHON_OBJECT_BYTES) return false;
        const char *n = text(s, o);
        if (!n || strcmp(n, p->value->text)) return false;
        p = p->next; if (!p) return false;
    }
    if (!wr(w, "from ")) return false;
    for (size_t i = 0; i < v->code; i++) if (!wr(w, ".")) return false;
    if (!wr(w, v->text) || !wr(w, " import ")) return false;
    if (v->flags & 2) {
        xxbyte_python_object star;
        xxbyte_python_object_desc kind;
        const char *spelling;
        return xxbyte_python_object_child(s->file, v->a->object, 0, &star) == XXBYTE_STATUS_OK
            && xxbyte_python_object_info(s->file, star, &kind) == XXBYTE_STATUS_OK && kind.kind == XXBYTE_PYTHON_OBJECT_BYTES
            && (spelling = text(s, star)) && !strcmp(spelling, "*") && wr(w, "*\n");
    }
    for (p27_link *p = v->items; p; p = p->next) {
        if (p != v->items && !wr(w, ", ")) return false;
        const char *original = p->value->text;
        p = p->next; if (!p || !wr(w, original)) return false;
        if (strcmp(original, p->value->text) && (!wr(w, " as ") || !wr(w, p->value->text))) return false;
    }
    (void)s; return wr(w, "\n");
}
static size_t line_count(p27_source *s, const xdc_writer *w)
{
    if (s->line_writer != w || s->line_pos > w->text.size) { s->line_writer = w; s->line_pos = 0; s->line_total = 0; }
    for (; s->line_pos < w->text.size; s->line_pos++) if (w->text.data[s->line_pos] == '\n') ++s->line_total;
    return s->line_total;
}
static void line_reset(p27_source *s) { s->line_writer = NULL; s->line_pos = s->line_total = 0; s->sensitive = s->compact = false; s->layout62 = NULL; }
#include "xxdecompiler_python_py27_layout62.inc"
static bool docstring(p27_source *s, const p27_code *c, size_t index, const p27_value *st)
{
    xxbyte_python_object_desc d;
    return st->kind == S_STORE && st->a && st->a->kind == V_NAME && !strcmp(st->a->text, "__doc__") && st->b && st->b->kind == V_CONST
        && ((!index && st == c->first) || (c->class_body && c->first && st == c->first->next))
        && xxbyte_python_object_info(s->file, st->b->object, &d) == XXBYTE_STATUS_OK
        && (d.kind == XXBYTE_PYTHON_OBJECT_BYTES || d.kind == XXBYTE_PYTHON_OBJECT_STR);
}
/* Statements without source text or line-table entry. */
static bool silent(p27_source *s, const p27_code *c, const p27_value *st)
{
    if (st->kind == S_RETURN) return c->class_body || (none(s, st->a) && !st->next && !(st->a->flags & N_TOKEN));
    return st->kind == S_STORE && c->class_body && st == c->first && st->a && st->a->kind == V_NAME && !strcmp(st->a->text, "__module__")
        && st->b && st->b->kind == V_NAME && !strcmp(st->b->text, "__name__");
}
static bool declarations(p27_source *s, xdc_writer *w, const p27_code *c, size_t index)
{
    for (size_t i = 0; i < c->count; i++) {
        const xxbyte_instruction *op = c->ops + i;
        if (op->id != OP(STORE_GLOBAL) && op->id != OP(DELETE_GLOBAL)
            && !((!index || c->class_body || (!(c->view.metadata.flags & 1u) && !p27_flow_assertion_load(c, i))) && op->id == OP(LOAD_GLOBAL))) continue;
        bool seen = false;
        for (size_t j = 0; j < i; j++) { if (!s->print_work) return false; --s->print_work;
            if ((c->ops[j].id == OP(STORE_GLOBAL) || c->ops[j].id == OP(DELETE_GLOBAL)
                    || ((!index || c->class_body || (!(c->view.metadata.flags & 1u) && !p27_flow_assertion_load(c, j))) && c->ops[j].id == OP(LOAD_GLOBAL)))
                && c->ops[j].operands[0].extra == op->operands[0].extra) seen = true; }
        if (!seen) {
            const char *n = text(s, member(s, c, F(NAMES), (uint32_t)op->operands[0].extra));
            if (!identifier(n, c->view.metadata.flags) || !wr(w, "global ") || !wr(w, n) || !wr(w, "\n")) return false;
        }
    }
    return true;
}
static bool body(p27_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    p27_code *c = s->codes + index;
    s->current = index;
    s->current = index;
    if (depth > 64 || !s->print_work) return false;
    --s->print_work;
    if (c->state != 2) {
        if (index && !c->class_body && (c->view.metadata.flags & 0x20u)) {
            if (!wr(w, "if False:\n") || !xdc_writer_indent(w, 1) || !wr(w, "yield None\n") || !xdc_writer_indent(w, -1)) return false;
        }
        if (index && !c->class_body && !(c->view.metadata.flags & 1u) && !wr(w, "exec b''\n")) return false;
        if (!xdc_writer_comment(w, "INCOMPLETE 2.7 body; creation site retained when known")
            || !xdc_writer_comment(w, s->result->code_objects[index].reason) || !wr(w, "pass\n")) return false;
        /* Inside a compact parent, annotated disassembly would change the
         * parent's line table and with it the peephole history. */
        if (s->compact) { if (!xdc_writer_comment(w, "disassembly omitted to keep the enclosing line table")) return false; }
        else disassemble(s, w, &c->view);
        for (size_t i = 0; i < s->count; i++) {
            if (!s->print_work) return false;
            --s->print_work;
            if (s->codes[i].parent != index) continue;
            p27_code *child = s->codes + i;
            const char *n = text(s, child->view.members[F(NAME)]);
            bool valid = identifier(n, child->view.metadata.flags) && child->view.metadata.argcount <= 255;
            size_t args = (size_t)child->view.metadata.argcount + !!(child->view.metadata.flags & 4u) + !!(child->view.metadata.flags & 8u);
            for (size_t j = 0; j < args && valid; j++)
                valid = identifier(text(s, member(s, child, F(VARNAMES), (uint32_t)j)), child->view.metadata.flags)
                    && parameter_spelling(s, i, text(s, member(s, child, F(VARNAMES), (uint32_t)j)));
            if (!xdc_writer_comment(w, "detached child: defaults/decorators/creation site unknown")) return false;
            if (valid && child->class_body) {
                if (!wr(w, "class ") || !wr(w, n) || !wr(w, ":\n") || !xdc_writer_indent(w, 1)
                    || !body(s, w, i, depth + 1) || !xdc_writer_indent(w, -1)) return false;
            } else if (valid) {
                if (!signature(s, w, i, NULL, n, depth + 1)) return false;
            } else {
                char label[80]; snprintf(label, sizeof(label), "def _code_%zu(*args, **kwargs):\n", i);
                if (!wr(w, label) || !xdc_writer_indent(w, 1) || !wr(w, "pass\n") || !xdc_writer_indent(w, -1)) return false;
            }
        }
        return w->text.status == XXDECOMPILER_OK;
    }
    c->published = s->epoch;
    bool emitted = false;
    p27_flow_print flow_print; flow_print.depth = 0; flow_print.elif = false;
    size_t header = line_count(s, w);
    if (index && !c->class_body) {
        xxbyte_python_object object = member(s, c, F(CONSTS), 0); xxbyte_python_object_desc doc;
        if (xxbyte_python_object_info(s->file, object, &doc) != XXBYTE_STATUS_OK) return false;
        if (doc.kind == XXBYTE_PYTHON_OBJECT_BYTES || doc.kind == XXBYTE_PYTHON_OBJECT_STR) {
            if (!literal(s, w, object, 0) || !wr(w, "\n")) return false;
            emitted = true;
        } else if (doc.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
    }
    /* Module and class docstrings precede global declarations; a declaration
     * first would turn the docstring into an expression statement. */
    bool declared = false, padded = false, saved = s->sensitive, saved_compact = s->compact;
    if (c->compact) s->compact = true;
    p27_layout62 *layout = p27_layout62_open(s, w, c, header);
    if (!layout) return false;
    s->sensitive = false;
    for (p27_value *st = c->first; ; st = st->next) {
        s->current = index;
        if (!s->print_work) return false;
        --s->print_work;
        bool future = st && st->kind == S_FROM && st->a && !st->a->code && !strcmp(st->a->text, "__future__");
        if (!declared && (!st || (!docstring(s, c, index, st) && !silent(s, c, st) && !future))) {
            if (!declarations(s, w, c, index)) return false;
            declared = true;
        }
        if (!st) { if (!p27_flow_leave(s, w, &st, &flow_print)) break; continue; }
        p27_value *a = st->a, *b = st->b;
        bool prints = !silent(s, c, st);
        /* Padding creates the line delta of an original 255-byte lnotab. */
        if (prints && c->pad && !padded && (index || layout->entries)) {
            if (!xdc_writer_comment(w, "line spacing reproduces the 2.7 line table (peephole history)")) return false;
            for (unsigned i = 0; i < 255; i++) if (!wr(w, "\n")) return false;
            padded = true;
        }
        if (prints) {
            if (!p27_layout62_line(s, w, st->start)) return false;
        }
        switch (st->kind) {
        case S_RETURN:
            if (c->class_body) { if (!a || a->kind != V_LOCALS) return false; break; }
            if (none(s, a) && !(a->flags & N_TOKEN)) {
                if (!st->next) break;
                /* A dead statement after `return` keeps the explicit return. */
                if (!index || !wr(w, "return\n")) return false;
                emitted = true; break;
            }
            if (c->view.metadata.flags & 0x20u) {
                if (!none(s, a) || !wr(w, "return\n")) return false;
                emitted = true; break;
            }
            if (!index || !wr(w, "return ") || !expression(s, w, a, 0) || !wr(w, "\n")) return false;
            emitted = true; break;
        case S_STORE:
            if (st->flags & 0x10000u) s->sensitive = true;
            if (a && a->kind == V_NAME && !strcmp(a->text, "__doc__") && b && b->kind == V_CONST
                && ((!index && st == c->first) || (c->class_body && c->first && st == c->first->next))) {
                xxbyte_python_object_desc d;
                if (xxbyte_python_object_info(s->file, b->object, &d) != XXBYTE_STATUS_OK) return false;
                if (d.kind == XXBYTE_PYTHON_OBJECT_BYTES || d.kind == XXBYTE_PYTHON_OBJECT_STR) {
                    b->flags |= N_FOLD_SYNTAX;
                    if (!expression(s, w, b, 0) || !wr(w, "\n")) return false;
                    emitted = true; break;
                }
            }
            if (c->class_body && st == c->first && a && a->kind == V_NAME && !strcmp(a->text, "__module__") && b->kind == V_NAME && !strcmp(b->text, "__name__")) break;
            if (b && a && a->kind == V_NAME && p27_defs_decorators(s, w, &b, depth + 1) < 0) return false;
            if (b && b->kind == V_FN && a && a->kind == V_NAME
                && p27_defs_named(s, b)) {
                if (s->codes[b->code].class_body) return false;
                const char *n = text(s, s->codes[b->code].view.members[F(NAME)]);
                if (!p27_definition_spelling(s, index, n, a->text) || !signature(s, w, b->code, b, n, depth + 1)) return false;
            } else if (b && b->kind == V_CLASS && a && a->kind == V_NAME) {
                b->a->flags |= N_FOLD_SYNTAX;
                if (s->codes[b->code].view.metadata.argcount || s->codes[b->code].view.metadata.local_count) return false;
                const char *n = text(s, b->a->object);
                if (!p27_definition_spelling(s, index, n, a->text) || !wr(w, "class ") || !wr(w, n)) return false;
                /* Bases compile to BUILD_TUPLE, folded when every base is constant. */
                if (b->b->kind == V_CONST || (b->b->kind == V_TUPLE && constant_items(b->b))) s->sensitive = true;
                if (b->b->kind == V_TUPLE) {
                    if (!wr(w, "(")) return false;
                    for (p27_link *p = b->b->items; p; p = p->next)
                        if ((p != b->b->items && !wr(w, ", ")) || !expression(s, w, p->value, 0)) return false;
                    if (!wr(w, ")")) return false;
                } else { xxbyte_python_object_desc d;
                    if (b->b->kind != V_CONST || xxbyte_python_object_info(s->file, b->b->object, &d) != XXBYTE_STATUS_OK
                        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count) return false; }
                if (!wr(w, ":\n") || !xdc_writer_indent(w, 1) || !body(s, w, b->code, depth + 1) || !xdc_writer_indent(w, -1)) return false;
            } else if (b && b->kind == V_IMPORT && a && a->kind == V_NAME) {
                if (!b->text[0] || b->code || !none(s, b->a) || ((b->flags & 4) && b->text[b->extra]) || !wr(w, "import ") || !wr(w, b->text)) return false;
                size_t n = strcspn(b->text, ".");
                /* Without the LOAD_ATTR chain IMPORT_NAME 'a.b' binds a. */
                if (b->text[n] && !(b->flags & 4) && (strlen(a->text) != n || strncmp(a->text, b->text, n))) return false;
                if ((b->flags & 4) || strlen(a->text) != n || strncmp(a->text, b->text, n))
                    if (!wr(w, " as ") || !wr(w, a->text)) return false;
                if (!wr(w, "\n")) return false;
            } else if (b && b->kind == V_BINARY && b->flags) {
                if (st->items || !same_target(a, b->a) || !expression(s, w, a, 0) || !wr(w, " ") || !wr(w, b->text)
                    || !wr(w, "= ") || !expression(s, w, b->b, 0) || !wr(w, "\n")) return false;
            } else {
                if (st->items) {
                    for (p27_link *p = st->items; p; p = p->next) if (!expression(s, w, p->value, 0) || !wr(w, " = ")) return false;
                } else if (!expression(s, w, a, 0) || !wr(w, " = ")) return false;
                if (!expression(s, w, b, 0) || !wr(w, "\n")) return false;
            }
            emitted = true; break;
        case S_DELETE:
            if (!wr(w, "del ") || !expression(s, w, a, 0) || !wr(w, "\n")) return false;
            emitted = true; break;
        case S_EXPR:
            if (!expression(s, w, a, 0) || !wr(w, "\n")) return false;
            emitted = true; break;
        case S_RAISE: {
            /* raise [type[, value[, traceback]]]: syntax owned by py27_print_raise. */
            py_expr *part[3] = { NULL, NULL, NULL };
            size_t n = 0;
            for (p27_link *p = st->items; p; p = p->next) {
                if (n >= 3 || !(part[n++] = rendered(s, w, p->value, 0))) return false;
            }
            p27_bridge bridge;
            bridge_open(s, &bridge);
            if (!bridge_close(s, &bridge, py27_print_raise(&bridge.source, w, part[0], part[1], part[2], 0))) return false;
            emitted = true; break;
        }
        case S_EXEC: {
            /* exec body [in globals[, locals]]: syntax owned by py27_print_exec.
             * The compiler's duplicated None operand means "no in clause". */
            py_expr *code_text = rendered(s, w, a, 0), *globals = NULL, *locals = NULL;
            if (!code_text || !b || !st->c) return false;
            if (!(none(s, b) && b == st->c) || (b->flags & N_TOKEN)) {
                if (!(globals = rendered(s, w, b, 0))) return false;
                if (st->c != b && !(locals = rendered(s, w, st->c, 0))) return false;
            }
            p27_bridge bridge;
            bridge_open(s, &bridge);
            if (!bridge_close(s, &bridge, py27_print_exec(&bridge.source, w, code_text, globals, locals, 0))) return false;
            emitted = true; break;
        }
        case S_PRINT: {
            /* print [>>file,] items[,]: syntax owned by py27_print_print. */
            py_expr *destination = NULL, **items;
            size_t n = 0;
            if (st->count > P27_MAX) return false;
            items = (py_expr **)xdc_arena_alloc(&s->arena, (st->count ? st->count : 1) * sizeof(*items));
            if (!items || (a && !(destination = rendered(s, w, a, 0)))) return false;
            for (p27_link *p = st->items; p; p = p->next) {
                if (n >= st->count || !(items[n++] = rendered(s, w, p->value, 0))) return false;
            }
            p27_bridge bridge;
            bridge_open(s, &bridge);
            if (!bridge_close(s, &bridge, py27_print_print(&bridge.source, w, destination, items, n, st->flags != 0, 0))) return false;
            emitted = true; break;
        }
        case S_FROM:
            if (!import_from(s, w, a)) return false;
            emitted = true; break;
        default:
            if (!p27_flow_statement(s, w, index, &st, &flow_print)) return false;
            emitted = true; break;
        }
    }
    /* Both histories agree when nothing printed is peephole-sensitive, or
     * when the emitted line table reproduces the original's peephole state. */
    bool skipped = layout->has255 || (uint64_t)c->view.metadata.code_size + c->shift[c->count] > 32700u;
    if (s->sensitive && skipped != c->unoptimized) {
        if (c->unoptimized && !c->pad && layout->entries > (index ? 0u : 1u)) c->want_pad = true;
        else c->layout_conflict = true;
        return false;
    }
    s->sensitive = saved; s->compact = saved_compact;
    s->layout62 = layout->parent;
    if (!p27_fold_emitted(s, c)) return false;
    return emitted || wr(w, "pass\n");
}

bool py27_source_module(const void *context, const xxdecompiler_unit_options *options, xxdecompiler_unit_result *result, xdc_writer *output)
{
    p27_source s = {0}; bool ok = false;
    s.context = context; s.file = xdc_python_reader(context); s.result = result; s.count = result->code_object_count; s.options = options;
    s.work = options && options->max_instructions ? options->max_instructions : 8u * 1024u * 1024u; s.print_work = s.work; s.epoch = 1;
    xdc_arena_init(&s.arena, 128u * 1024u * 1024u);
    s.codes = (p27_code *)xdc_arena_alloc(&s.arena, s.count * sizeof(*s.codes));
    if (!s.codes || !s.count || s.count > 65536) goto done;
    memset(s.codes, 0, s.count * sizeof(*s.codes));
    for (size_t i = 0; i < s.count; i++) {
        p27_code *c = s.codes + i; c->parent = SIZE_MAX;
        if (xxbyte_python_object_code_view(s.file, xdc_python_method_object(context, i), &c->view) != XXBYTE_STATUS_OK
            || xdc_python_validate(s.file, c->view.object, result->code_objects + i) != XXDECOMPILER_OK) goto done;
        /* Shared admission remains on the release-local path; the modern
         * guards dispatch pre-wordcode facts to this adapter's own proofs. */
        py_source guard = {0}; py_code guarded = {0};
        guard.file = s.file; guard.work = s.work; guarded.view = c->view;
        guarded.result = result->code_objects + i;
        if (!py_damaged_code(&guard, &guarded) || !py_proof_code(&guard, &guarded)) goto done;
        s.work = guard.work;
        (void)normalize(&s, i);
    }
    /* Marshal spans give lexical containment without assuming selector names
     * are unique. They never supply defaults or decorators. */
    size_t parents[65], ends[65], level = 0;
    for (size_t i = 0; i < s.count; i++) {
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s.file, s.codes[i].view.object, &d) != XXBYTE_STATUS_OK) goto done;
        while (level && d.span.offset >= ends[level - 1]) --level;
        if (level) s.codes[i].parent = parents[level - 1];
        if (level == 65) goto done;
        parents[level] = i; ends[level++] = (size_t)d.span.offset + d.span.size;
    }
    /* A class code object is distinguished by its complete compiler prologue
     * and LOAD_LOCALS return, including when its parent is opaque. */
    for (size_t i = 1; i < s.count; i++) {
        p27_code *c = s.codes + i;
        if (c->count >= 4 && c->ops[0].id == OP(LOAD_NAME) && c->ops[1].id == OP(STORE_NAME)
            && c->ops[c->count - 2].id == OP(LOAD_LOCALS) && c->ops[c->count - 1].id == OP(RETURN_VALUE)) {
            const char *a = text(&s, member(&s, c, F(NAMES), (uint32_t)c->ops[0].operands[0].extra));
            const char *b = text(&s, member(&s, c, F(NAMES), (uint32_t)c->ops[1].operands[0].extra));
            if (a && b && !strcmp(a, "__name__") && !strcmp(b, "__module__")) c->class_body = true;
        }
    }
    if (!p27_defs_headers(&s)) goto done;
    bool future_context = true;
    for (size_t i = 0; i < s.count; i++)
        if ((s.codes[i].view.metadata.flags ^ s.codes[0].view.metadata.flags) & 0x3e000u) future_context = false;
    for (size_t i = 0; i < s.count; i++) {
        if (future_context) (void)recover(&s, i, 0);
        else {
            s.codes[i].state = 1;
            reason(&s, i, 0, "2.7 unit contains child future flags incompatible with one emitted compilation context");
        }
    }
    bool stable = false;
    for (unsigned scope_pass = 0; scope_pass < 65; scope_pass++) {
    bool changed = p27_defs_invalidate(&s);
    for (size_t i = s.count; i-- > 0;) {
        if (s.codes[i].state != 2 || s.codes[i].comp_kind) continue;
        bool proven = false;
        /* A second attempt pads the body when only the original's 255-byte
         * line-table history (peephole skipped) is missing. */
        for (unsigned attempt = 0; attempt < 3 && !proven; attempt++) {
            ++s.epoch; line_reset(&s); s.codes[i].want_pad = s.codes[i].layout_conflict = false;
            xdc_writer proof; xdc_writer_init(&proof, output->text.limit);
            proven = body(&s, &proof, i, 0) && proof.text.status == XXDECOMPILER_OK;
            xdc_writer_free(&proof);
            if (proven) break;
            if (s.codes[i].want_pad && !s.codes[i].pad) s.codes[i].pad = true;
            else if (s.codes[i].layout_conflict && !s.codes[i].compact) s.codes[i].compact = true;
            else break;
        }
        if (!proven) {
            changed = true;
            s.codes[i].state = 1; s.codes[i].pad = s.codes[i].compact = false;
            reason(&s, i, 0, s.codes[i].layout_conflict || s.codes[i].want_pad
                ? "2.7 peephole history (line table/code size) is not reproducible by source layout"
                : "2.7 expression/literal/signature is not faithfully representable");
        }
    }
    if (!changed) { stable = true; break; }
    }
    if (!stable) for (size_t i = 0; i < s.count; i++) {
        s.codes[i].state = 1; reason(&s, i, 0, "2.7 scope/publication stabilization limit");
    }
    xdc_writer candidate; xdc_writer_init(&candidate, output->text.limit);
    ++s.epoch; line_reset(&s);
    if (s.codes[0].state != 2) {
        if (!py27_print_future(&candidate, s.codes[0].view.metadata.flags)) goto candidate_done;
    }
    bool printed = body(&s, &candidate, 0, 0);
    if (!printed || candidate.text.status != XXDECOMPILER_OK) {
        /* Print refusal is per code, never partially published source. */
        for (size_t i = 0; i < s.count; i++) { s.codes[i].published = 0; s.codes[i].state = 1;
            reason(&s, i, 0, "2.7 expression/literal/signature is not faithfully representable"); }
        xdc_writer_free(&candidate); xdc_writer_init(&candidate, output->text.limit); line_reset(&s);
        printed = body(&s, &candidate, 0, 0);
    }
    if (printed && candidate.text.status == XXDECOMPILER_OK) {
        for (size_t i = 0; i < s.count; i++) {
            xxdecompiler_unit_code_result *r = result->code_objects + i;
            if (s.codes[i].published == s.epoch) { r->outcome = XXDECOMPILER_CODE_STRUCTURED; r->reason[0] = r->opcode[0] = 0; r->offset = 0; ++result->structured_count; }
            else { r->outcome = XXDECOMPILER_CODE_FALLBACK; reason(&s, i, 0, "2.7 enclosing body fallback; creation site unknown"); ++result->fallback_count; }
        }
        result->complete = result->structured_count == s.count;
        if (!result->complete) xdc_writer_comment(output, "INCOMPLETE Python 2.7 module; fallback bodies are not recovered source");
        ok = wr(output, candidate.text.data ? candidate.text.data : "pass\n");
    }
candidate_done:
    xdc_writer_free(&candidate);
done:
    xdc_arena_free(&s.arena); return ok;
}

bool py27_source_selection(const void *context, const xxdecompiler_unit_options *options, size_t index,
                          xxdecompiler_unit_result *result, xdc_writer *output)
{
    p27_source s = {0}; xxbyte_python_code_view view;
    if (!index) return py27_source_module(context, options, result, output);
    s.file = xdc_python_reader(context);
    s.print_work = options && options->max_instructions ? options->max_instructions : 8u * 1024u * 1024u;
    if (index >= result->code_object_count || xxbyte_python_object_code_view(s.file, xdc_python_method_object(context, index), &view) != XXBYTE_STATUS_OK) return false;
    for (size_t i = 0; i < result->code_object_count; i++) {
        result->code_objects[i].outcome = XXDECOMPILER_CODE_FALLBACK;
        snprintf(result->code_objects[i].reason, sizeof(result->code_objects[i].reason), "%s",
            i == index ? "2.7 detached selection has no recovered creation site; use module output" : "code object not selected");
        ++result->fallback_count;
    }
    result->complete = false;
    if (xdc_python_validate(s.file, view.object, result->code_objects + index) != XXDECOMPILER_OK) {
        result->code_objects[index].outcome = XXDECOMPILER_CODE_FAILED; --result->fallback_count; ++result->failed_count;
        return xdc_writer_comment(output, result->code_objects[index].reason) && wr(output, "pass\n");
    }
    if (!xdc_writer_comment(output, "INCOMPLETE Python 2.7 selection; disassembly is not recovered source") || !wr(output, "pass\n")) return false;
    disassemble(&s, output, &view);
    return output->text.status == XXDECOMPILER_OK;
}

#include "xxdecompiler_python_py27_flow.inc"
#include "xxdecompiler_python_py27_defs.inc"
#include "xxdecompiler_python_py27_comp.inc"
#include "xxdecompiler_python_py27_history.inc"
#include "xxdecompiler_python_py27_leftovers.inc"
#include "xxdecompiler_python_py27_assignment.inc"
#include "xxdecompiler_python_py27_spelling.inc"
#include "xxdecompiler_python_py27_stack.inc"
