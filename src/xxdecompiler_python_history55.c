/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_history55.h"
#include "xxdecompiler_python_history62.h"
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_legacy_history.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

static bool literal_history_note(py_norm *n)
{
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    if (!facts) return false;
    facts->extended = facts->history55_lines = true;
    return true;
}

bool py_history55_prefix(const xxbyte_python_code_view *v, const py_norm *n, const py_cfg *g,
    uint32_t pc, const py_value *values, size_t count, uint64_t *work)
{
    if (v->mode < PY(6) || v->mode > PY(7) || pc >= n->count || !count || count > PY_MAX_STACK
        || !(n->ops[pc].flags & PY_LEGACY_LOOP)
        || (n->ops[pc].raw.id != OP(SETUP_LOOP) && n->ops[pc].raw.id != OP(POP_BLOCK))) return false;
    for (size_t i = 0; i < count;)
    {
        if (++*work > UINT64_C(8388608)) return false;
        uint32_t origin = values[i].effect;
        if (origin >= pc || origin >= n->count) return false;
        if (values[i].type == PY_ITERATOR && n->ops[origin].id == OP(GET_ITER)) { ++i; continue; }
        if (values[i].type == PY_WITH_EXIT && n->ops[origin].raw.id == OP(SETUP_WITH)
            && n->ops[origin].id == OP(SETUP_WITH) && n->ops[origin].target > pc) { ++i; continue; }
        if (count - i < 3 || values[i].type != PY_EXCEPTION_SAVED
            || values[i + 1].type != PY_EXCEPTION_SAVED || values[i + 2].type != PY_EXCEPTION_SAVED
            || values[i + 1].effect != origin || values[i + 2].effect != origin
            || values[i].identity == values[i + 1].identity || values[i].identity == values[i + 2].identity
            || values[i + 1].identity == values[i + 2].identity) return false;
        bool owned = false;
        for (size_t e = 0; e < g->exception_count; ++e)
        {
            if (++*work > UINT64_C(8388608)) return false;
            const py_exception *x = g->exceptions + e;
            if (x->first <= origin && origin < x->end && x->target < pc && x->target < n->count
                && x->depth == i && x->handler_items == 6 && !x->lasti
                && (n->ops[x->target].raw.id == OP(DUP_TOP) || n->ops[x->target].raw.id == OP(POP_TOP))) owned = true;
        }
        if (!owned) return false;
        i += 3;
    }
    return true;
}

static bool tuple_items(py_source *s, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 32 || !s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE)
    {
        if (d.count > 256) return false;
        for (uint32_t i = 0; i < d.count; ++i)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK
                || !tuple_items(s, child, depth + 1)) return false;
        }
        return true;
    }
    switch (d.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG: case XXBYTE_PYTHON_OBJECT_FLOAT:
    case XXBYTE_PYTHON_OBJECT_COMPLEX: case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS: return true;
    default: return false;
    }
}

/* Tuple folding preserves object sharing as well as values. The strict
 * value comparator alone cannot prove that two marshal references will have
 * the same identity after literal construction. Keep the new literal paths
 * within a bounded, canonical compiler graph. */
#define HISTORY55_NODES 4096u
typedef struct literal_graph55
{
    py_source *s;
    const py_code *c;
    xxbyte_python_object *seen;
    size_t count;
    uint32_t slot;
} literal_graph55;
static bool identity_cached55(py_source *s, xxbyte_python_object object, const xxbyte_python_object_desc *d)
{
    if (d->kind == XXBYTE_PYTHON_OBJECT_NONE || d->kind == XXBYTE_PYTHON_OBJECT_TRUE
        || d->kind == XXBYTE_PYTHON_OBJECT_FALSE || d->kind == XXBYTE_PYTHON_OBJECT_ELLIPSIS) return true;
    if (d->kind == XXBYTE_PYTHON_OBJECT_INT && d->int64_value >= -5 && d->int64_value <= 256) return true;
    if (d->kind == XXBYTE_PYTHON_OBJECT_BYTES && d->count <= 1) return true;
    if (d->kind != XXBYTE_PYTHON_OBJECT_STR) return false;
    if (d->count <= 1) return true;
    if (d->count > s->work) return false;
    s->work -= d->count;
    const uint8_t *bytes;
    if (xxbyte_python_string_bytes(s->file, object, 0, d->count, &bytes) != XXBYTE_STATUS_OK) return false;
    /* PyCode_New interns identifier-like ASCII string constants recursively. */
    for (uint32_t i = 0; i < d->count; ++i)
        if (!((bytes[i] >= 'a' && bytes[i] <= 'z') || (bytes[i] >= 'A' && bytes[i] <= 'Z')
            || (bytes[i] >= '0' && bytes[i] <= '9') || bytes[i] == '_')) return false;
    return true;
}
static bool graph_scalar55(const xxbyte_python_object_desc *d)
{
    switch (d->kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG: case XXBYTE_PYTHON_OBJECT_FLOAT:
    case XXBYTE_PYTHON_OBJECT_COMPLEX: case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS: return true;
    default: return false;
    }
}
static bool graph_item55(literal_graph55 *g, xxbyte_python_object object, unsigned depth)
{
    py_source *s = g->s;
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    --s->work;
    bool container = d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET;
    if (container && !d.count) return d.kind == XXBYTE_PYTHON_OBJECT_TUPLE;
    if (!container && !graph_scalar55(&d)) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_STR && (d.flags & XXBYTE_PYTHON_OBJECT_INTERNED)
        && !identity_cached55(s, object, &d)) return false;
    if (container || (g->c->view.mode == PY(7) && !identity_cached55(s, object, &d)))
    {
        if (g->count == HISTORY55_NODES) return false;
        for (size_t i = 0; i < g->count; ++i)
        {
            if (!s->work) return false;
            --s->work;
            if (object == g->seen[i]) return false;
        }
        g->seen[g->count++] = object;
    }
    if (container)
    {
        if (d.count > 256 || (depth && d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET)) return false;
        for (uint32_t i = 0; i < d.count; ++i)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK
                || !graph_item55(g, child, depth + 1)) return false;
        }
        return true;
    }
    if (d.kind == XXBYTE_PYTHON_OBJECT_LONG && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
        && d.int64_value >= INT32_MIN && d.int64_value <= INT32_MAX) return false;
    if (g->c->view.mode == PY(7)) return true;
    /* Before bytecode folding every scalar came from an earlier pool slot.
     * Only language/runtime singletons may use a different encoded node. */
    bool cached = identity_cached55(s, object, &d);
    for (uint32_t i = 0; i < g->slot; ++i)
    {
        if (!s->work) return false;
        --s->work;
        xxbyte_python_object prior;
        if (xxbyte_python_object_child(s->file, g->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &prior) != XXBYTE_STATUS_OK) return false;
        if (prior == object || (cached && py_legacy_constant_match(s, object, prior))) return true;
    }
    return false;
}
static bool protocol_tuple55(const py_norm *n, size_t pc)
{
    return pc + 1 < n->count && (n->ops[pc + 1].raw.id == OP(CALL_FUNCTION_KW)
        || n->ops[pc + 1].raw.id == OP(BUILD_CONST_KEY_MAP) || n->ops[pc + 1].raw.id == OP(IMPORT_NAME));
}
static bool prior_expression(py_source *, const py_code *, size_t *);
static bool function_tuple55(py_source *s, const py_code *c, size_t pc)
{
    if (c->view.mode != PY(7)) return false;
    for (size_t call = pc + 3; call < c->norm.count; ++call)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *op = c->norm.ops + call;
        if (op->raw.id != OP(MAKE_FUNCTION) || !op->raw_arg || op->raw_arg > 15u
            || c->norm.ops[call - 1].raw.id != OP(LOAD_CONST) || c->norm.ops[call - 2].raw.id != OP(LOAD_CONST)) continue;
        size_t at = call - 2;
        for (unsigned flag = 8; flag; flag >>= 1)
            if (op->raw_arg & flag)
            {
                size_t end = at;
                if (!prior_expression(s, c, &at)) break;
                if (at == pc && end == pc + 1) return true;
            }
    }
    return false;
}
typedef struct literal_view55
{
    const py_op *ops;
    size_t count;
    xxbyte_python_object constants;
    uint32_t mode;
} literal_view55;
static bool literal_refs55(py_source *s, py_code *c)
{
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(&c->norm);
    uint32_t constants = c->view.metadata.const_count;
    if (!facts || !constants || constants > 4096) return false;
    const literal_view55 *prior_view = facts->history55_refs;
    if (prior_view && prior_view->ops == c->norm.ops && prior_view->count == c->norm.count
        && prior_view->constants == c->view.members[XXBYTE_PYTHON_CODE_CONSTS] && prior_view->mode == c->view.mode) return true;
    xxbyte_python_object *top = xdc_arena_alloc(&s->arena, constants * sizeof(*top));
    uint8_t *roots = xdc_arena_alloc(&s->arena, constants);
    xxbyte_python_object *seen = xdc_arena_alloc(&s->arena, HISTORY55_NODES * sizeof(*seen));
    if (!top || !roots || !seen) return false;
    memset(top, 0, constants * sizeof(*top)); memset(roots, 0, constants);
    literal_graph55 g = {s, c, seen, 0, 0};
    for (uint32_t i = 0; i < constants; ++i)
    {
        xxbyte_python_object object; xxbyte_python_object_desc d;
        if (!s->work) goto identity;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto identity;
        if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !d.count) continue;
        for (uint32_t j = 0; j < i; ++j)
        {
            if (!s->work) goto identity;
            --s->work;
            if (top[j] == object) goto identity;
        }
        top[i] = object;
    }
    for (size_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *op = c->norm.ops + pc;
        xxbyte_python_object object; xxbyte_python_object_desc d;
        if (!s->work) goto identity;
        --s->work;
        if (op->raw.id != OP(LOAD_CONST) || protocol_tuple55(&c->norm, pc)) continue;
        if (op->raw_arg >= constants || xxbyte_python_object_child(s->file,
                c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->raw_arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto identity;
        if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && !(c->view.mode == PY(7) && d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET)) continue;
        if (function_tuple55(s, c, pc)) continue;
        if (roots[op->raw_arg]) { if (c->view.mode == PY(7)) continue; goto identity; }
        roots[op->raw_arg] = 1; g.slot = op->raw_arg;
        if (!graph_item55(&g, object, 0)) goto identity;
    }
    if (c->view.mode == PY(7))
        for (uint32_t i = 0; i < constants; ++i)
        {
            xxbyte_python_object object; xxbyte_python_object_desc d;
            if (!s->work) goto identity;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto identity;
            if (d.kind == XXBYTE_PYTHON_OBJECT_CODE || d.kind == XXBYTE_PYTHON_OBJECT_TUPLE
                || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || identity_cached55(s, object, &d)) continue;
            for (size_t j = 0; j < g.count; ++j)
            {
                if (!s->work) goto identity;
                --s->work;
                if (object == g.seen[j]) goto identity;
            }
        }
    literal_view55 *view = xdc_arena_alloc(&s->arena, sizeof(*view));
    if (!view) return false;
    view->ops = c->norm.ops; view->count = c->norm.count;
    view->constants = c->view.members[XXBYTE_PYTHON_CODE_CONSTS]; view->mode = c->view.mode;
    facts->history55_refs = view;
    return true;
identity:
    py_reason(c->result, NULL, "legacy literal reference identity is not a bounded canonical compiler graph");
    return false;
}

/* The 3.6 bytecode optimizer appends one new constant slot per tuple
 * fold; it does not deduplicate equal results or reuse an earlier folded
 * slot at another load site. Compiler-created protocol tuples are excluded
 * by the peak preparation before this proof. */
static bool unique_tuple_load(py_source *s, const py_code *c, uint32_t pc)
{
    const py_op *root = c->norm.ops + pc;
    for (size_t i = 0; i < c->norm.count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *op = c->norm.ops + i;
        if (op->offset != root->offset && op->raw.id == OP(LOAD_CONST) && op->raw_arg == root->raw_arg) return false;
    }
    return true;
}
bool py_history55_slots(py_source *s, py_code *c, const uint32_t *peaks)
{
    uint8_t seen[256] = {0};
    for (size_t i = 0; i < c->norm.count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *op = c->norm.ops + i;
        if (op->raw.id != OP(LOAD_CONST)) continue;
        if (op->raw_arg >= sizeof(seen)
            || ((seen[op->raw_arg] & 1u) && ((seen[op->raw_arg] & 2u) || peaks[i] > 1)))
        {
            py_reason(c->result, op, "3.6 repeated folded tuple load has no distinct compiler constant slot");
            return false;
        }
        seen[op->raw_arg] |= (uint8_t)(1u | (peaks[i] > 1 ? 2u : 0u));
    }
    return literal_refs55(s, c);
}

bool py_history55_tuple(py_source *s, py_code *c, uint32_t pc, xxbyte_python_object object)
{
    xxbyte_python_object original;
    xxbyte_python_object_desc d;
    py_norm *n = &c->norm;
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || pc >= n->count || n->count > 4096
        || py_legacy_cleanup_erased(n) || n->ops[pc].raw.id != OP(LOAD_CONST)
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], n->ops[pc].arg, &original) != XXBYTE_STATUS_OK
        || original != object || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !tuple_items(s, object, 0)) return false;
    if (c->view.mode == PY(6))
    {
        if (!n->legacy_literal_peaks || !n->legacy_literal_peaks[pc] || !unique_tuple_load(s, c, pc)) return false;
        /* The shared replay is bounded independently and charges its actual
         * walk here as well, so retries cannot evade the unit budget. */
        if (!s->work) return false;
        xdc_arena scratch;
        xdc_arena_init(&scratch, 16u * 1024u * 1024u);
        py_norm replay = *n;
        replay.legacy_handler_literal_replay = true;
        bool ok = py_history55_stacksize(&c->view, &replay, &scratch, &s->work);
        xdc_arena_free(&scratch);
        if (!ok) return false;
    }
    return literal_refs55(s, c) && literal_history_note(n);
}

bool py_history55_literal_lines(const py_code *c)
{
    const py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(&c->norm);
    if (c->view.mode >= PY(6) && c->view.mode <= PY(7) && facts && facts->history55_lines) return true;
    if (c->view.mode != PY(6) || !c->norm.legacy_literal_peaks) return false;
    for (size_t pc = 0; pc < c->norm.count; ++pc)
        if (c->norm.legacy_literal_peaks[pc] > 1) return true;
    return false;
}
static uint32_t tuple_width(py_source *s, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 32 || !s->work) return 4096;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return 4096;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return 1;
    if (d.count > 256) return 4096;
    uint32_t width = 1;
    for (uint32_t i = 0; i < d.count; ++i)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK) return 4096;
        uint32_t nested = tuple_width(s, child, depth + 1);
        if (nested >= 4096 - width) return 4096;
        width += nested;
    }
    return width;
}
uint32_t py_history55_extra(py_source *s, const py_code *c, uint32_t pc)
{
    uint32_t scalar = py_fold36_extra(s, c, pc);
    uint32_t frozen = py_history62_frozen_extra(s, c, pc);
    if (frozen > scalar) scalar = frozen;
    const py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(&c->norm);
    if (pc < c->norm.count && facts && facts->history55_defaults && facts->history55_defaults[pc])
    {
        /* Each 3.7+ AST-folded default emits one compiler LOAD_CONST.
         * Include the maximum EXTENDED_ARG width, plus BUILD_TUPLE, before
         * the bytecode peephole contracts the defaults to one load. This is
         * deliberately an upper bound: a long header stays a refusal. */
        uint32_t hidden = c->norm.legacy_literal_peaks[pc] * 8u + 8u;
        return hidden > scalar ? hidden : scalar;
    }
    if (c->view.mode != PY(6) || pc >= c->norm.count || c->norm.ops[pc].raw.id != OP(LOAD_CONST)
        || !c->norm.legacy_literal_peaks || c->norm.legacy_literal_peaks[pc] <= 1) return scalar;
    if (pc + 1 < c->norm.count && (c->norm.ops[pc + 1].raw.id == OP(CALL_FUNCTION_KW)
            || c->norm.ops[pc + 1].raw.id == OP(BUILD_CONST_KEY_MAP) || c->norm.ops[pc + 1].raw.id == OP(IMPORT_NAME))) return scalar;
    xxbyte_python_object object;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) != XXBYTE_STATUS_OK) return 8192;
    uint32_t extra = (tuple_width(s, object, 0) - 1u) * 2u;
    return extra > scalar ? extra : scalar;
}

/* Distinct compiler line identities keep otherwise identical genexpr code
 * constants separate. Repeated creation of one child requires a common-line
 * layout and remains refused. Only newly admitted multiple-child parents
 * receive the expression-internal line break in the printer. */
bool py_history55_genlines(py_source *s, const py_code *c)
{
    int32_t lines[64];
    size_t count = 0, visited = 0;
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return false;
    for (size_t i = c->detached_first; i < s->count; i = s->codes[i].detached_next)
    {
        if (!s->work || ++visited > s->count) return false;
        --s->work;
        const py_code *child = s->codes + i;
        if (!child->genexpr || !child->creation_count) continue;
        if (child->creation_count != 1 || count == 64 || child->view.metadata.first_line < 0) return false;
        for (size_t j = 0; j < count; ++j)
        {
            if (!s->work) return false;
            --s->work;
            if (lines[j] == child->view.metadata.first_line) return false;
        }
        lines[count++] = child->view.metadata.first_line;
    }
    return count > 1;
}
int py_history55_genbreak(py_source *s, size_t parent)
{
    if (parent >= s->count) return -1;
    const py_code *c = s->codes + parent;
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return 0;
    size_t count = 0, visited = 0;
    for (size_t i = c->detached_first; i < s->count; i = s->codes[i].detached_next)
    {
        if (!s->print_work || ++visited > s->count) return -1;
        --s->print_work;
        if (s->codes[i].genexpr && s->codes[i].creation_count && ++count > 1) return 1;
    }
    return 0;
}

/* Skip one compiler expression backwards without crossing a block boundary
 * or splitting a multi-result stack operation. This only locates a default
 * tuple: the ordinary definition protocol still proves its binding. */
static bool prior_expression(py_source *s, const py_code *c, size_t *at)
{
    size_t need = 1;
    while (need)
    {
        if (!*at || !s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + --*at;
        xxbyte_python_stack_info effect;
        if ((p->flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR))
            || p->raw.id == OP(POP_BLOCK) || p->raw.id == OP(POP_EXCEPT)
            || p->raw.id == OP(END_FINALLY) || p->raw.id == OP(SETUP_LOOP)
            || xxbyte_python_stack_effect(c->view.mode, &p->raw, 0, &effect) != XXBYTE_STATUS_OK) return false;
        int64_t produced = (int64_t)effect.minimum_depth + effect.net;
        int64_t before = (int64_t)need - effect.net;
        if (produced < 0 || (uint64_t)produced > need || before < 0 || before >= PY_MAX_STACK) return false;
        need = (size_t)before;
    }
    return true;
}
static bool default_refs55(py_source *s, const py_code *c, uint32_t pc, xxbyte_python_object object, uint32_t count, bool *alias, bool *missing)
{
    *alias = *missing = false;
    if (!unique_tuple_load(s, c, pc)) { *alias = s->work != 0; return false; }
    for (uint32_t i = 0; i < c->view.metadata.const_count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        xxbyte_python_object prior;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &prior) != XXBYTE_STATUS_OK) return false;
        if (i != c->norm.ops[pc].raw_arg && prior == object) { *alias = true; return false; }
    }
    for (uint32_t i = 0; i < count; ++i)
    {
        xxbyte_python_object child; xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, child, &d) != XXBYTE_STATUS_OK) return false;
        if ((d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && d.count) || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET
            || d.kind == XXBYTE_PYTHON_OBJECT_CODE
            || (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && !graph_scalar55(&d))) return false;
        bool found = false, cached = identity_cached55(s, child, &d);
        if ((d.kind == XXBYTE_PYTHON_OBJECT_STR && (d.flags & XXBYTE_PYTHON_OBJECT_INTERNED) && !cached)
            || (d.kind == XXBYTE_PYTHON_OBJECT_LONG && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
                && d.int64_value >= INT32_MIN && d.int64_value <= INT32_MAX)) return false;
        for (uint32_t j = 0; j < c->norm.ops[pc].raw_arg; ++j)
        {
            if (!s->work) return false;
            --s->work;
            xxbyte_python_object prior;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &prior) != XXBYTE_STATUS_OK) return false;
            if (prior == child || (cached && py_legacy_constant_match(s, child, prior))) { found = true; break; }
        }
        if (!found) { *missing = s->work != 0; return false; }
    }
    return true;
}

bool py_history55_defaults(py_source *s, py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return true;
    const py_op *ops = c->norm.ops;
    for (size_t pc = 2; pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[pc].raw.id != OP(MAKE_FUNCTION) || !(ops[pc].raw_arg & 1u)
            || ops[pc].raw_arg > 15u
            || ops[pc - 1].raw.id != OP(LOAD_CONST) || ops[pc - 2].raw.id != OP(LOAD_CONST)) continue;
        size_t at = pc - 2;
        bool located = true;
        for (unsigned flag = 8; flag >= 2; flag >>= 1)
            if ((ops[pc].raw_arg & flag) && !prior_expression(s, c, &at)) { located = false; break; }
        if (!located || !at || ops[at - 1].raw.id != OP(LOAD_CONST)) continue;
        /* Rendering callable attribute factories on one definition line can
         * merge otherwise distinct child code constants. Do not let a larger
         * folded-default peak mask that independent source-layout ambiguity. */
        if (ops[pc].raw_arg & 6u)
            for (size_t j = at; j < pc - 2; ++j)
            {
                if (!s->work) return false;
                --s->work;
                if (ops[j].raw.id == OP(MAKE_FUNCTION))
                {
                    py_reason(c->result, ops + j, "legacy default attribute factory requires compiler line-identity preservation");
                    return false;
                }
            }
        /* An incoming branch would make this lexical producer path-dependent. */
        bool incoming = false;
        for (size_t j = 0; j < c->norm.count; ++j)
        {
            if (!s->work) return false;
            --s->work;
            if ((ops[j].flags & PY_JUMP) && ops[j].target >= at - 1 && ops[j].target <= pc) incoming = true;
        }
        if (incoming) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[at - 1].arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count >= PY_MAX_STACK) continue;
        if (!d.count)
        {
            py_reason(c->result, ops + at - 1, "legacy MAKE_FUNCTION has an empty positional-default tuple");
            return false;
        }
        bool alias, missing;
        if (!default_refs55(s, c, (uint32_t)(at - 1), object, d.count, &alias, &missing))
        {
            if (!alias && !missing) continue;
            py_reason(c->result, ops + at - 1, missing
                ? "legacy folded defaults lack an earlier canonical scalar pool entry"
                : "legacy folded defaults share a compiler tuple slot or object across creation sites");
            return false;
        }
        if (c->view.mode == PY(6) || !(ops[pc].raw_arg & 6u) || d.count < 2) continue;
        if (!c->norm.legacy_literal_peaks)
        {
            c->norm.legacy_literal_peaks = xdc_arena_alloc(&s->arena, c->norm.count * sizeof(uint32_t));
            if (!c->norm.legacy_literal_peaks) return false;
            memset(c->norm.legacy_literal_peaks, 0, c->norm.count * sizeof(uint32_t));
        }
        py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(&c->norm);
        if (!facts) return false;
        if (!facts->history55_defaults)
        {
            facts->history55_defaults = xdc_arena_alloc(&s->arena, c->norm.count);
            if (!facts->history55_defaults) return false;
            memset(facts->history55_defaults, 0, c->norm.count);
        }
        facts->history55_defaults[at - 1] = 1;
        c->norm.legacy_literal_peaks[at - 1] = d.count;
    }
    return true;
}

/* A surviving value-level not in a 3.6 filter belongs to an and-test.
 * Splitting it into two `if` clauses enables UNARY_NOT/jump folding and
 * changes the instruction stream. Rejoin only adjacent filters with the
 * exact same rejection edge and one owned raw not before the first jump. */
bool py_history55_filters(py_source *s, py_code *c)
{
    if (c->view.mode != PY(6)) return true;
    for (py_expr *cl = c->gen_clauses; cl; cl = cl->c)
    {
        if (!s->work) return false;
        --s->work;
        py_expr *e = cl->a;
        if (cl->kind != PE_GEN_IF || !e || e->kind != PE_UNARY || !e->text || strcmp(e->text, "not ")) continue;
        py_expr *next = cl->c;
        if (!next || next->kind != PE_GEN_IF || !next->a || e->first_op >= next->a->first_op
            || next->a->first_op >= c->norm.count) continue;
        uint32_t first = PY_NO_INDEX, second = PY_NO_INDEX;
        for (uint32_t pc = e->first_op; pc < c->norm.count; ++pc)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *op = c->norm.ops + pc;
            if (pc >= next->a->first_op && (op->flags & (PY_JUMP | PY_STOP))) { second = pc; break; }
            if (op->flags & (PY_JUMP | PY_STOP))
            {
                if (first != PY_NO_INDEX) { first = PY_NO_INDEX; break; }
                first = pc;
            }
        }
        if (first == PY_NO_INDEX || second == PY_NO_INDEX || !first
            || c->norm.ops[first - 1].raw.id != OP(UNARY_NOT)) continue;
        const py_op *a = c->norm.ops + first, *b = c->norm.ops + second;
        if (a->raw.id != OP(POP_JUMP_IF_FALSE) || b->raw.id != OP(POP_JUMP_IF_FALSE)
            || a->target != b->target || a->target >= e->first_op || a->id != a->raw.id || b->id != b->raw.id
            || (a->flags & (PY_JUMP | PY_COND | PY_POP | PY_SETUP)) != (PY_JUMP | PY_COND | PY_POP)
            || (b->flags & (PY_JUMP | PY_COND | PY_POP | PY_SETUP)) != (PY_JUMP | PY_COND | PY_POP))
        {
            py_reason(c->result, a, "3.6 generator value-level not has no exact adjacent and-filter proof");
            return false;
        }
        py_expr *both = py_new_expr(s, PE_BOOL);
        if (!both) return false;
        both->a = e; both->b = next->a; both->text = "and"; both->first_op = e->first_op;
        cl->a = both; cl->c = next->c;
    }
    return true;
}

/* Since 3.7, a set display in membership context is folded in the AST.
 * It introduces exactly one bytecode load and no erased compiler-stack
 * peak. Empty sets have no literal spelling. Other uses cannot borrow this
 * context-specific spelling. Shared pool and literal proofs still apply. */
bool py_history55_frozen(py_source *s, py_code *c, uint32_t pc, xxbyte_python_object object)
{
    xxbyte_python_object original;
    xxbyte_python_object_desc d;
    const py_norm *n = &c->norm;
    if (c->view.mode != PY(7) || pc >= n->count || n->count - pc <= 1u || n->count > 4096 || py_legacy_cleanup_erased(n)
        || n->ops[pc].raw.id != OP(LOAD_CONST)
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], n->ops[pc].arg, &original) != XXBYTE_STATUS_OK
        || original != object || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET || !d.count || d.count > 256) return false;
    const py_op *test = n->ops + pc + 1;
    if (test->raw.id != OP(COMPARE_OP) || (test->raw_arg != 6u && test->raw_arg != 7u)
        || test->id != OP(CONTAINS_OP) || test->arg != test->raw_arg - 6u
        || (test->flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR))) return false;
    for (uint32_t i = 0; i < d.count; ++i)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK
            || !tuple_items(s, child, 0)) return false;
    }
    return literal_refs55(s, c) && literal_history_note(&c->norm);
}

/* A retained disabled-optimizer layout cannot borrow the normal literal
 * proof. The final statement walk separately bounds every printed line. */
bool py_history55_line_admission(py_source *s, py_code *c)
{
    const py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(&c->norm);
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !facts || (!facts->history55_lines && !facts->history55_defaults)) return true;
    if (c->view.metadata.code_size > 32700u || c->view.line_table_size % 2
        || (c->view.line_table_size && !c->view.line_table)) goto layout;
    for (size_t i = 0; i < c->view.line_table_size; i += 2)
    {
        if (!s->work)
        {
            py_reason(c->result, NULL, "legacy protected literal line-history work limit");
            return false;
        }
        --s->work;
        if (c->view.line_table[i] == 255) goto layout;
    }
    return true;
layout:
    py_reason(c->result, NULL, "legacy protected literal has an unproven disabled-optimizer source layout");
    return false;
}
