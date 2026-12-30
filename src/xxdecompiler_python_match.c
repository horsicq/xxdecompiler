/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define MATCH_LIMIT 256u
enum { MP_ANY, MP_LITERAL, MP_SEQUENCE, MP_MAPPING, MP_CLASS, MP_OR, MP_BIND };
enum { MV_PATTERN, MV_EXPR, MV_TEST, MV_LENGTH, MV_VALUES, MV_REST, MV_DICT, MV_SUFFIX };
enum { MP_HAS_SUFFIX = 32u };
typedef struct match_value { unsigned kind; py_expr *e; } match_value;
typedef struct match_failure
{
    uint32_t pc;
    size_t count;
    match_value *stack;
} match_failure;
typedef struct match_vm
{
    py_source *s;
    py_code *c;
    match_value stack[MATCH_LIMIT];
    size_t count;
    match_failure failures[MATCH_LIMIT];
    size_t failure_count;
    py_expr *pattern;
    uint32_t pc, end, or_join, body_limit;
} match_vm;
static py_expr *pattern(py_source *s)
{
    return py_new_expr(s, PE_PATTERN);
}
static bool push(match_vm *v, unsigned kind, py_expr *e)
{
    if (!e || v->count == MATCH_LIMIT) return false;
    v->stack[v->count++] = (match_value){kind, e};
    return true;
}
static bool failure(match_vm *v, uint32_t pc)
{
    if (v->failure_count == MATCH_LIMIT || pc > v->end || pc <= v->pc || (pc == v->end && v->count)) return false;
    match_failure *f = v->failures + v->failure_count++;
    f->pc = pc;
    f->count = v->count;
    f->stack = (match_value *)xdc_arena_alloc(&v->s->arena, (v->count ? v->count : 1) * sizeof(*f->stack));
    if (!f->stack) return false;
    memcpy(f->stack, v->stack, v->count * sizeof(*f->stack));
    return true;
}
static bool literal_int(py_source *s, py_expr *e, int64_t *out)
{
    xxbyte_python_object_desc d;
    if (e && e->kind == PE_SMALL_INT)
    {
        *out = (int64_t)e->arg;
        return true;
    }
    if (!e || e->kind != PE_CONST || xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK
        || !(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || d.kind == XXBYTE_PYTHON_OBJECT_TRUE
        || d.kind == XXBYTE_PYTHON_OBJECT_FALSE) return false;
    *out = d.int64_value;
    return true;
}
static bool children(match_vm *v, py_expr *p, size_t count)
{
    if (count > MATCH_LIMIT) return false;
    if (p->items) return p->count == count;
    p->items = py_items(v->s, count);
    if (!p->items) return false;
    p->count = count;
    for (size_t i = 0; i < count; i++) if (!(p->items[i] = pattern(v->s))) return false;
    return true;
}
/* For [a, *_, b] CPython skips unpacking. It subscripts a copy of the
 * sequence at a fixed prefix index or len(sequence) - distance. Ignored
 * ordinary wildcards leave gaps in the increasing sequence of indexes. */
static bool sequence_index(match_vm *v, py_expr *owner, int64_t *slot, bool suffix)
{
    if (owner->arg != MP_SEQUENCE || !(owner->flags & 1) || owner->code >= MATCH_LIMIT
        || *slot < 0 || (uint64_t)*slot > owner->code) return false;
    if (!owner->items)
    {
        if (!children(v, owner, owner->code + 1)) return false;
        owner->items[owner->code]->flags |= 2;
        owner->effect = 0;
    }
    else if (!owner->type_params) return false;
    if (suffix)
    {
        if (!*slot) return false;
        *slot = (int64_t)owner->count - *slot;
        if (!(owner->flags & MP_HAS_SUFFIX))
        {
            if ((size_t)*slot <= owner->effect) return false;
            owner->items[owner->code]->flags &= ~2u;
            owner->items[*slot - 1]->flags |= 2;
            owner->flags |= MP_HAS_SUFFIX;
        }
    }
    else if ((owner->flags & MP_HAS_SUFFIX) || (size_t)*slot >= owner->code) return false;
    if ((size_t)*slot < owner->effect) return false;
    owner->effect = (uint32_t)*slot + 1;
    return true;
}
static py_expr *key_at(py_source *s, py_expr *keys, size_t i)
{
    if (!keys) return NULL;
    if (keys->kind == PE_TUPLE) return i < keys->count ? keys->items[i] : NULL;
    xxbyte_python_object o;
    return keys->kind == PE_CONST && i <= UINT32_MAX
        && xxbyte_python_object_child(s->file, keys->object, (uint32_t)i, &o) == XXBYTE_STATUS_OK ? py_constant(s, o) : NULL;
}
static bool numeric_key(const xxbyte_python_object_desc *d, double *real, double *imag)
{
    *imag = 0;
    if (d->kind == XXBYTE_PYTHON_OBJECT_TRUE || d->kind == XXBYTE_PYTHON_OBJECT_FALSE)
        *real = d->kind == XXBYTE_PYTHON_OBJECT_TRUE;
    else if (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) *real = (double)d->int64_value;
    else if (d->flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) *real = d->real, *imag = d->imag;
    else return false;
    return true;
}
static bool distinct_keys(py_source *s, py_expr *keys, size_t count, bool keywords)
{
    for (size_t i = 0; i < count; i++)
    {
        py_expr *a = key_at(s, keys, i);
        if (!a) return false;
        if (a->kind != PE_CONST) { if (keywords || a->kind != PE_ATTR) return false; else continue; }
        xxbyte_python_object_desc ad;
        if (xxbyte_python_object_info(s->file, a->object, &ad) != XXBYTE_STATUS_OK) return false;
        if (keywords && !py_text(s, a->object, true)) return false;
        for (size_t j = 0; j < i; j++)
        {
            if (!s->work) return false;
            --s->work;
            py_expr *b = key_at(s, keys, j);
            xxbyte_python_object_desc bd;
            if (!b) return false;
            if (b->kind != PE_CONST) continue;
            if (a->object == b->object || xxbyte_python_object_info(s->file, b->object, &bd) != XXBYTE_STATUS_OK) return false;
            if (ad.kind == bd.kind && (ad.kind == XXBYTE_PYTHON_OBJECT_STR || ad.kind == XXBYTE_PYTHON_OBJECT_BYTES) && ad.count == bd.count)
            {
                const uint8_t *ab, *bb;
                if (ad.count > s->work) return false;
                s->work -= ad.count;
                if (xxbyte_python_string_bytes(s->file, a->object, 0, ad.count, &ab) != XXBYTE_STATUS_OK
                    || xxbyte_python_string_bytes(s->file, b->object, 0, bd.count, &bb) != XXBYTE_STATUS_OK || !memcmp(ab, bb, ad.count)) return false;
            }
            double ar, ai, br, bi;
            bool an = numeric_key(&ad, &ar, &ai), bn = numeric_key(&bd, &br, &bi);
            if (an && bn && ar == br && ai == bi) return false;
            if ((ad.kind == XXBYTE_PYTHON_OBJECT_LONG && !an && bn) || (bd.kind == XXBYTE_PYTHON_OBJECT_LONG && !bn && an)) return false;
            if (ad.kind == XXBYTE_PYTHON_OBJECT_LONG && bd.kind == XXBYTE_PYTHON_OBJECT_LONG && (!an || !bn)) return false;
            if (ad.kind == XXBYTE_PYTHON_OBJECT_NONE && bd.kind == XXBYTE_PYTHON_OBJECT_NONE) return false;
        }
    }
    return true;
}
static bool capture(py_expr *p, py_expr *name, unsigned depth)
{
    if (!p || !name || depth > 64 || !strcmp(name->text, "_")) return false;
    if (p->arg == MP_BIND)
    {
        for (size_t i = 0; i < p->count; i++) if (!capture(p->items[i], name, depth + 1)) return false;
        return true;
    }
    if (p->c) return false;
    p->c = name;
    return true;
}
/* A failed pattern may only discard its temporary slots and retain the
 * original subject. A forward jump is allowed for an or-alternative exit. */
static bool cleanup(match_vm *v, match_failure *f)
{
    size_t steps = 0;
    while (f->pc < v->end)
    {
        const py_op *p = v->c->norm.ops + f->pc;
        if (++steps > MATCH_LIMIT || !v->s->work) return false;
        --v->s->work;
        if (p->id == OP(POP_TOP))
        {
            if (v->or_join != PY_NO_INDEX && f->pc > v->or_join && f->pc < v->body_limit) v->body_limit = f->pc;
            if (!f->count) return false;
            --f->count;
        }
        else if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->target > f->pc)
        {
            v->c->owners[f->pc] = PY_NO_INDEX;
            f->pc = p->target;
            continue;
        }
        else break;
        v->c->owners[f->pc++] = PY_NO_INDEX;
    }
    return true;
}
static bool simple(const match_vm *v)
{
    return !v->count || (v->count == 1 && v->stack[0].kind == MV_PATTERN && v->stack[0].e == v->pattern);
}
static py_expr *load(match_vm *v, const py_op *p)
{
    if (p->id == OP(LOAD_SMALL_INT))
    {
        py_expr *e = py_new_expr(v->s, PE_SMALL_INT);
        if (e) e->arg = p->raw_arg;
        return e;
    }
    if (p->id == OP(LOAD_CONST))
    {
        xxbyte_python_object o;
        return xxbyte_python_object_child(v->s->file, v->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &o) == XXBYTE_STATUS_OK
            ? py_constant(v->s, o) : NULL;
    }
    return py_name(v->s, v->c, p->id == OP(LOAD_NAME) || p->id == OP(LOAD_GLOBAL)
        ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, p->arg);
}
/* Interpret only the pattern protocol. Arbitrary Python expressions and all
 * case suites are recovered by the ordinary expression/region machinery. */
static int step(match_vm *v)
{
    const py_op *p = v->c->norm.ops + v->pc;
    size_t n = v->count;
    match_value a = {0}, b = {0};
    py_expr *e = NULL;
    if (!v->s->work) return -1;
    --v->s->work;
    switch (p->id)
    {
    case OP(COPY):
        if (!p->arg || p->arg > n || !push(v, v->stack[n - p->arg].kind, v->stack[n - p->arg].e)) return -1;
        break;
    case OP(SWAP):
        if (!p->arg || p->arg > n) return -1;
        a = v->stack[n - 1]; v->stack[n - 1] = v->stack[n - p->arg]; v->stack[n - p->arg] = a;
        break;
    case OP(ROT_THREE): case OP(ROT_FOUR): case OP(ROT_N):
    {
        size_t width = p->id == OP(ROT_THREE) ? 3 : p->id == OP(ROT_FOUR) ? 4 : p->arg;
        if (width < 2 || width > n) return -1;
        a = v->stack[n - 1];
        memmove(v->stack + n - width + 1, v->stack + n - width, (width - 1) * sizeof(a));
        v->stack[n - width] = a;
        break;
    }
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(LOAD_NAME): case OP(LOAD_GLOBAL): case OP(LOAD_FAST): case OP(LOAD_DEREF):
        if (simple(v) && (v->pattern->arg != MP_ANY || v->pattern->c)
            && !(v->pattern->arg == MP_MAPPING && !v->pattern->b)) return 0;
        if ((p->flags & PY_NULL) || !push(v, MV_EXPR, load(v, p))) return -1;
        break;
    case OP(LOAD_ATTR):
        if (!n || v->stack[n - 1].kind != MV_EXPR || (p->flags & PY_METHOD)) return -1;
        a = v->stack[n - 1];
        b.e = py_name(v->s, v->c, XXBYTE_PYTHON_CODE_NAMES, p->arg);
        e = py_new_expr(v->s, PE_ATTR);
        if (!e || !b.e) return -1;
        e->a = a.e; e->text = b.e->text;
        v->stack[n - 1].e = e;
        break;
    case OP(MATCH_SEQUENCE): case OP(MATCH_MAPPING):
        if (!n || v->stack[n - 1].kind != MV_PATTERN || v->stack[n - 1].e->arg != MP_ANY) return -1;
        e = v->stack[n - 1].e;
        e->arg = p->id == OP(MATCH_SEQUENCE) ? MP_SEQUENCE : MP_MAPPING;
        if (e->arg == MP_MAPPING) e->effect = 0;
        if (!push(v, MV_TEST, e)) return -1;
        break;
    case OP(GET_LEN):
        if (!n || v->stack[n - 1].kind != MV_PATTERN || (v->stack[n - 1].e->arg != MP_SEQUENCE
                && v->stack[n - 1].e->arg != MP_MAPPING) || !push(v, MV_LENGTH, v->stack[n - 1].e)) return -1;
        break;
    case OP(COMPARE_OP): case OP(IS_OP):
        if (n < 2 || v->stack[n - 1].kind != MV_EXPR) return -1;
        b = v->stack[--v->count]; a = v->stack[--v->count];
        if (a.kind == MV_LENGTH)
        {
            int64_t length;
            if (p->id != OP(COMPARE_OP) || (p->arg != 2 && p->arg != 5) || !literal_int(v->s, b.e, &length)
                || length < 0 || length > MATCH_LIMIT || (p->flags & PY_BOOL)) return -1;
            e = a.e;
            e->object = b.e->object;
            if (b.e->kind == PE_SMALL_INT) e->table_literal = b.e;
            e->flags |= p->arg == 5 ? 1u : 0;
            e->code = (size_t)length;
        }
        else
        {
            if (a.kind != MV_PATTERN || a.e->arg != MP_ANY || p->arg != (p->id == OP(IS_OP) ? 0u : 2u)) return -1;
            if (b.e->kind == PE_SMALL_INT)
            {
                if (p->id != OP(COMPARE_OP)) return -1;
            }
            else if (b.e->kind == PE_CONST)
            {
                xxbyte_python_object_desc d;
                if (xxbyte_python_object_info(v->s->file, b.e->object, &d) != XXBYTE_STATUS_OK) return -1;
                bool singleton = d.kind == XXBYTE_PYTHON_OBJECT_NONE || d.kind == XXBYTE_PYTHON_OBJECT_TRUE || d.kind == XXBYTE_PYTHON_OBJECT_FALSE;
                if (singleton != (p->id == OP(IS_OP))) return -1;
                if (!singleton && d.kind != XXBYTE_PYTHON_OBJECT_INT && d.kind != XXBYTE_PYTHON_OBJECT_LONG
                    && d.kind != XXBYTE_PYTHON_OBJECT_FLOAT && d.kind != XXBYTE_PYTHON_OBJECT_COMPLEX
                    && d.kind != XXBYTE_PYTHON_OBJECT_STR && d.kind != XXBYTE_PYTHON_OBJECT_BYTES) return -1;
            }
            else if (b.e->kind != PE_ATTR || p->id != OP(COMPARE_OP)) return -1;
            if (v->c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && p->id == OP(COMPARE_OP) && !(p->flags & PY_BOOL)) return -1;
            e = a.e;
            e->arg = MP_LITERAL;
            e->a = b.e;
        }
        if (!push(v, MV_TEST, e)) return -1;
        break;
    case OP(POP_JUMP_IF_FALSE):
        if (!n || v->stack[n - 1].kind != MV_TEST) return -1;
        --v->count;
        if (!failure(v, p->target)) return -1;
        break;
    case OP(POP_JUMP_IF_NOT_NONE):
        if (!n || v->stack[n - 1].kind != MV_PATTERN || v->stack[n - 1].e->arg != MP_ANY) return -1;
        e = v->stack[--v->count].e;
        e->arg = MP_LITERAL;
        /* None is the function's slot zero, but not necessarily a module's. */
        for (uint32_t i = 0; i < v->c->view.metadata.const_count; i++)
        {
            xxbyte_python_object o; xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(v->s->file, v->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &o) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(v->s->file, o, &d) != XXBYTE_STATUS_OK) return -1;
            if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) { e->a = py_constant(v->s, o); break; }
        }
        if (!e->a)
        {
            /* 3.14 can test the singleton without retaining a None constant. */
            e->a = py_new_expr(v->s, PE_NAME);
            if (!e->a) return -1;
            e->a->text = "None";
            e->a->flags = 1;
        }
        if (!failure(v, p->target)) return -1;
        break;
    case OP(POP_JUMP_IF_NONE):
        if (!n || v->stack[n - 1].kind != MV_VALUES) return -1;
        --v->count;
        if (!failure(v, p->target)) return -1;
        break;
    case OP(MATCH_KEYS):
    {
        if (n < 2 || v->stack[n - 2].kind != MV_PATTERN || v->stack[n - 2].e->arg != MP_MAPPING
            || v->stack[n - 1].kind != MV_EXPR) return -1;
        xxbyte_python_object_desc d;
        e = v->stack[n - 2].e;
        py_expr *keys = v->stack[n - 1].e;
        size_t count;
        if (keys->kind == PE_TUPLE) count = keys->count;
        else if (keys->kind == PE_CONST && xxbyte_python_object_info(v->s->file, keys->object, &d) == XXBYTE_STATUS_OK
            && d.kind == XXBYTE_PYTHON_OBJECT_TUPLE) count = d.count;
        else return -1;
        if (count != e->code || !children(v, e, count) || !distinct_keys(v->s, keys, count, false)) return -1;
        e->b = v->stack[n - 1].e;
        if (!push(v, MV_VALUES, e)) return -1;
        if (v->c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && !push(v, MV_TEST, e)) return -1;
        break;
    }
    case OP(MATCH_CLASS):
    {
        if (n < 3 || v->stack[n - 3].kind != MV_PATTERN || v->stack[n - 2].kind != MV_EXPR
            || v->stack[n - 1].kind != MV_EXPR || v->stack[n - 1].e->kind != PE_CONST) return -1;
        xxbyte_python_object_desc d;
        b = v->stack[--v->count]; a = v->stack[--v->count]; e = v->stack[--v->count].e;
        if (e->arg != MP_ANY || xxbyte_python_object_info(v->s->file, b.e->object, &d) != XXBYTE_STATUS_OK
            || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count > MATCH_LIMIT || p->arg > MATCH_LIMIT - d.count
            || !children(v, e, p->arg + d.count) || !distinct_keys(v->s, b.e, d.count, true)) return -1;
        e->arg = MP_CLASS; e->a = a.e; e->b = b.e; e->code = p->arg;
        if (!push(v, MV_VALUES, e)) return -1;
        if (v->c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && !push(v, MV_TEST, e)) return -1;
        break;
    }
    case OP(UNPACK_SEQUENCE): case OP(UNPACK_EX):
    {
        if (!n) return -1;
        a = v->stack[--v->count];
        if (a.kind == MV_EXPR && (a.e->kind == PE_CONST || a.e->kind == PE_TUPLE))
        {
            xxbyte_python_object_desc d;
            size_t count;
            if (a.e->kind == PE_TUPLE) count = a.e->count;
            else if (xxbyte_python_object_info(v->s->file, a.e->object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_TUPLE) count = d.count;
            else return -1;
            if (p->id != OP(UNPACK_SEQUENCE) || count != p->arg || count > MATCH_LIMIT) return -1;
            for (size_t i = count; i > 0; i--)
            {
                if (!push(v, MV_EXPR, key_at(v->s, a.e, i - 1))) return -1;
            }
            break;
        }
        if (a.kind != MV_PATTERN && a.kind != MV_VALUES) return -1;
        e = a.e;
        size_t count = p->id == OP(UNPACK_EX) ? (p->arg & 255) + (p->arg >> 8) + 1 : p->arg;
        if (e->arg == MP_SEQUENCE)
        {
            if (p->id == OP(UNPACK_EX) && !e->object && !e->table_literal && count == 1) e->flags |= 1;
            if ((p->id == OP(UNPACK_EX) ? count - 1 : count) != e->code
                || ((e->flags & 1) != 0) != (p->id == OP(UNPACK_EX))) return -1;
            if (!children(v, e, count)) return -1;
            if (p->id == OP(UNPACK_EX)) e->items[p->arg & 255]->flags |= 2;
        }
        else if (p->id != OP(UNPACK_SEQUENCE) || e->count != count) return -1;
        for (size_t i = count; i > 0; i--) if (!push(v, MV_PATTERN, e->items[i - 1])) return -1;
        break;
    }
    case OP(BINARY_OP):
        if (p->arg != 10 || (p->flags & PY_INPLACE) || n < 3 || v->stack[n - 1].kind != MV_EXPR
            || v->stack[n - 2].kind != MV_LENGTH || v->stack[n - 3].kind != MV_PATTERN
            || v->stack[n - 2].e != v->stack[n - 3].e || v->pc + 1 >= v->end
            || v->c->norm.ops[v->pc + 1].id != OP(BINARY_SUBSCR)) return -1;
        v->stack[n - 2] = (match_value){MV_SUFFIX, v->stack[n - 1].e};
        --v->count;
        break;
    case OP(BINARY_SUBSCR):
    {
        int64_t slot;
        if (n < 2 || !literal_int(v->s, v->stack[n - 1].e, &slot)) return -1;
        py_expr *owner = v->stack[n - 2].e;
        bool suffix = v->stack[n - 1].kind == MV_SUFFIX;
        if (!suffix && v->stack[n - 1].kind != MV_EXPR) return -1;
        if (v->stack[n - 2].kind == MV_PATTERN)
        {
            if (n < 3 || v->stack[n - 3].kind != MV_PATTERN || v->stack[n - 3].e != owner
                || !sequence_index(v, owner, &slot, suffix)) return -1;
        }
        else if (v->stack[n - 2].kind != MV_VALUES || suffix || slot < 0 || (size_t)slot >= owner->count) return -1;
        if (!owner->type_params)
        {
            owner->type_params = py_new_expr(v->s, PE_TUPLE);
            if (!owner->type_params || !(owner->type_params->items = py_items(v->s, owner->count))) return -1;
            owner->type_params->count = owner->count;
            memset(owner->type_params->items, 0, owner->count * sizeof(py_expr *));
        }
        owner->type_params->items[slot] = v->stack[n - 1].e;
        --v->count;
        v->stack[v->count - 1] = (match_value){MV_PATTERN, v->stack[n - 2].e->items[slot]};
        break;
    }
    case OP(BUILD_MAP):
        if (p->arg || !push(v, MV_DICT, v->pattern)) return -1;
        break;
    case OP(BUILD_TUPLE):
        if (p->arg > n || p->arg > MATCH_LIMIT) return -1;
        e = py_new_expr(v->s, PE_TUPLE);
        if (!e || !(e->items = py_items(v->s, p->arg))) return -1;
        e->count = p->arg;
        for (size_t i = 0; i < p->arg; i++)
        {
            a = v->stack[n - p->arg + i];
            if (a.kind != MV_EXPR) return -1;
            e->items[i] = a.e;
        }
        v->count -= p->arg;
        if (!push(v, MV_EXPR, e)) return -1;
        break;
    case OP(DICT_UPDATE):
        if (!n || p->arg >= n || v->stack[n - 1 - p->arg].kind != MV_DICT
            || v->stack[n - 1].kind != MV_PATTERN || v->stack[n - 1].e->arg != MP_MAPPING) return -1;
        e = v->stack[n - 1].e;
        v->stack[n - 1 - p->arg] = (match_value){MV_REST, e}; --v->count;
        break;
    case OP(DELETE_SUBSCR):
        if (n < 2 || v->stack[n - 2].kind != MV_REST || v->stack[n - 1].kind != MV_EXPR) return -1;
        e = v->stack[n - 2].e;
        if (e->effect >= e->count) return -1;
        py_expr *key = key_at(v->s, e->b, e->effect++), *actual = v->stack[n - 1].e;
        if (!key || (key != actual && (key->kind != PE_CONST || actual->kind != PE_CONST || key->object != actual->object))) return -1;
        v->count -= 2;
        break;
    case OP(COPY_DICT_WITHOUT_KEYS):
        if (n < 2 || v->stack[n - 2].kind != MV_PATTERN || v->stack[n - 2].e->arg != MP_MAPPING
            || v->stack[n - 1].kind != MV_EXPR) return -1;
        e = v->stack[n - 2].e; e->effect = (uint32_t)e->count;
        v->stack[n - 1] = (match_value){MV_REST, e};
        break;
    case OP(STORE_FAST): case OP(STORE_DEREF): case OP(STORE_NAME): case OP(STORE_GLOBAL):
        if (!n || (v->stack[n - 1].kind != MV_PATTERN && v->stack[n - 1].kind != MV_REST)) return 0;
        a = v->stack[--v->count];
        e = py_name(v->s, v->c, p->id == OP(STORE_NAME) || p->id == OP(STORE_GLOBAL)
            ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, p->arg);
        if (!e) return -1;
        if (a.kind == MV_REST)
        {
            if (a.e->text || a.e->effect != a.e->count || !strcmp(e->text, "_")) return -1;
            a.e->text = e->text;
            /* The rest capture participates in the source's symbol order. */
            a.e->a = e;
        }
        else if (!capture(a.e, e, 0)) return -1;
        break;
    case OP(POP_TOP):
        if (!n) return 0;
        a = v->stack[n - 1];
        if (a.kind == MV_PATTERN && a.e->arg == MP_SEQUENCE && !a.e->items)
        {
            if (!a.e->object && !a.e->table_literal) a.e->flags |= 1;
            size_t count = a.e->code + ((a.e->flags & 1) ? 1 : 0);
            if (!children(v, a.e, count)) return -1;
            if (a.e->flags & 1) a.e->items[0]->flags |= 2;
        }
        --v->count;
        break;
    default: return 0;
    }
    v->c->owners[v->pc++] = v->c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && v->pattern ? v->pattern->identity : PY_NO_INDEX;
    return 1;
}
static bool none_tail(py_source *s, const py_code *c, uint32_t pc, uint32_t end);
/* An OR inside an unpacked sequence has its own failure chain. Keep
 * the enclosing length/type failures separate. The first COPY retains
 * the element for "as", each subsequent COPY tests one literal. */
static int sequence_alternatives(match_vm *v)
{
    const py_op *ops = v->c->norm.ops;
    size_t n = v->count;
    if (v->pattern->arg != MP_SEQUENCE || !n || v->stack[n - 1].kind != MV_PATTERN
        || v->stack[n - 1].e->arg != MP_ANY || v->end - v->pc < 6
        || ops[v->pc].id != OP(COPY) || ops[v->pc].arg != 1
        || ops[v->pc + 1].id != OP(COPY) || ops[v->pc + 5].id != OP(JUMP_FORWARD)) return 0;
    py_expr *child = v->stack[n - 1].e, *items[MATCH_LIMIT];
    size_t count = 0;
    uint32_t join = ops[v->pc + 5].target;
    if (join >= v->end || ops[join].id != OP(POP_TOP) || step(v) != 1) return -1;
    while (v->pc < join && ops[v->pc].id == OP(COPY))
    {
        const py_op *op = ops + v->pc;
        if (count == MATCH_LIMIT || join - v->pc < 5 || op->arg != 1
            || (op[1].id != OP(LOAD_CONST) && op[1].id != OP(LOAD_SMALL_INT))
            || (op[2].id != OP(COMPARE_OP) && op[2].id != OP(IS_OP))
            || op[3].id != OP(POP_JUMP_IF_FALSE) || op[3].target != v->pc + 5
            || op[4].id != OP(JUMP_FORWARD) || op[4].target != join) return -1;
        if (step(v) != 1 || !(items[count] = pattern(v->s))) return -1;
        v->stack[v->count - 1].e = items[count++];
        if (step(v) != 1 || step(v) != 1 || step(v) != 1) return -1;
        v->c->owners[v->pc++] = PY_NO_INDEX;
        /* Only the last failure exits the pattern. Earlier failures
         * continue at the next literal with the same retained subject. */
        if (v->pc < join && ops[v->pc].id == OP(COPY)) --v->failure_count;
    }
    if (count < 2 || join - v->pc != 2 || ops[v->pc].id != OP(POP_TOP)
        || ops[v->pc + 1].id != OP(JUMP_FORWARD) || ops[v->pc + 1].target <= join
        || !(child->items = py_items(v->s, count))) return -1;
    child->arg = MP_OR;
    child->count = count;
    memcpy(child->items, items, count * sizeof(*items));
    v->pc = join;
    return step(v);
}
static bool parse_pattern(match_vm *v, uint32_t *next, size_t *remaining)
{
    py_expr *alternatives[MATCH_LIMIT];
    match_value successes[MATCH_LIMIT];
    size_t alternative_count = 0, success_count = 0;
    uint32_t join = PY_NO_INDEX;
    while (v->pc < v->end)
    {
        const py_op *p = v->c->norm.ops + v->pc;
        if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->target > v->pc && v->failure_count)
        {
            if (join != PY_NO_INDEX && p->target != join) return false;
            join = p->target;
            v->or_join = join;
            if (alternative_count == MATCH_LIMIT) return false;
            alternatives[alternative_count++] = v->pattern;
            if (alternative_count == 1)
            {
                success_count = v->count;
                memcpy(successes, v->stack, success_count * sizeof(*successes));
            }
            else
            {
                if (success_count != v->count) return false;
                for (size_t i = 0; i < success_count; i++)
                {
                    if (successes[i].kind != v->stack[i].kind) return false;
                    if (successes[i].e == alternatives[0] && v->stack[i].e == v->pattern) continue;
                    if (successes[i].kind != MV_PATTERN) return false;
                    py_expr *bind = successes[i].e;
                    if (bind->arg != MP_BIND)
                    {
                        bind = pattern(v->s);
                        if (!bind || !(bind->items = py_items(v->s, MATCH_LIMIT))) return false;
                        bind->arg = MP_BIND;
                        bind->items[bind->count++] = successes[i].e;
                        successes[i].e = bind;
                    }
                    if (bind->count >= MATCH_LIMIT) return false;
                    bind->items[bind->count++] = v->stack[i].e;
                }
            }
            v->c->owners[v->pc] = PY_NO_INDEX;
            uint32_t destination = PY_NO_INDEX;
            match_failure state = {0};
            for (size_t i = 0; i < v->failure_count; i++)
            {
                match_failure f = v->failures[i];
                if (!cleanup(v, &f) || (destination != PY_NO_INDEX && destination != f.pc)) return false;
                destination = f.pc;
                state = f;
            }
            v->failure_count = 0;
            if (destination < join && v->c->norm.ops[destination].id == OP(COPY))
            {
                py_expr *old = v->pattern;
                v->pattern = pattern(v->s);
                if (!v->pattern) return false;
                v->count = state.count;
                memcpy(v->stack, state.stack, state.count * sizeof(*v->stack));
                for (size_t i = 0; i < v->count; i++) if (v->stack[i].e == old) v->stack[i].e = v->pattern;
                v->pc = destination;
                continue;
            }
            if (destination == join) return false;
            v->count = state.count;
            memcpy(v->stack, state.stack, state.count * sizeof(*v->stack));
            if (!failure(v, destination)) return false;
            /* Restore the successful path and merge corresponding captures. */
            v->failures[0].count = state.count;
            memcpy(v->failures[0].stack, state.stack, state.count * sizeof(*state.stack));
            py_expr *or_pattern = pattern(v->s);
            if (!or_pattern || !(or_pattern->items = py_items(v->s, alternative_count))) return false;
            or_pattern->arg = MP_OR; or_pattern->count = alternative_count;
            memcpy(or_pattern->items, alternatives, alternative_count * sizeof(*alternatives));
            for (size_t i = 0; i < v->failures[0].count; i++)
                if (v->failures[0].stack[i].e == v->pattern) v->failures[0].stack[i].e = or_pattern;
            v->count = success_count;
            memcpy(v->stack, successes, success_count * sizeof(*successes));
            for (size_t i = 0; i < success_count; i++) if (v->stack[i].e == alternatives[0]) v->stack[i].e = or_pattern;
            v->pattern = or_pattern;
            v->pc = join;
            join = PY_NO_INDEX;
            alternative_count = success_count = 0;
            continue;
        }
        int status = sequence_alternatives(v);
        if (!status) status = step(v);
        if (status < 0)
        {
            py_reason(v->c->result, v->c->norm.ops + v->pc, "match pattern stack operation is not modelled faithfully");
            return false;
        }
        if (!status) break;
        if (!v->count) break;
    }
    if (alternative_count)
    {
        py_reason(v->c->result, v->c->norm.ops + v->pc, "irrefutable final or-alternative has no proven pattern merge");
        return false;
    }
    if (!simple(v) || (!v->pattern->c && v->pattern->arg == MP_ANY && v->count))
    {
        py_reason(v->c->result, v->c->norm.ops + v->pc, "match pattern leaves unconsumed pattern values");
        return false;
    }
    *next = PY_NO_INDEX;
    *remaining = 0;
    for (size_t i = 0; i < v->failure_count; i++)
    {
        match_failure f = v->failures[i];
        if (!cleanup(v, &f) || f.count > 2)
        {
            py_reason(v->c->result, v->c->norm.ops + v->failures[i].pc, "match failure cleanup does not preserve the same subject");
            return false;
        }
        bool same_subject = true;
        for (size_t k = 0; k < f.count; k++)
            same_subject &= f.stack[k].kind == MV_PATTERN && f.stack[k].e == v->pattern;
        bool duplicate_subject = f.count == 2 && f.pc < v->end && v->c->norm.ops[f.pc].id == OP(COPY)
            && v->c->norm.ops[f.pc].arg == 1;
        if (*next != PY_NO_INDEX && (*next != f.pc || *remaining != f.count))
        {
            bool same_none = f.count == 0 && *remaining == 0 && none_tail(v->s, v->c, *next, v->end)
                && none_tail(v->s, v->c, f.pc, v->end);
            if (!same_none)
            {
                py_reason(v->c->result, v->c->norm.ops + v->failures[i].pc, "match failure cleanup does not preserve the same subject");
                return false;
            }
            if (f.pc < *next) *next = f.pc;
            else v->c->owners[f.pc] = v->c->owners[f.pc + 1] = PY_NO_INDEX;
        }
        if (!same_subject || (f.count == 2 && !duplicate_subject))
        {
            py_reason(v->c->result, v->c->norm.ops + v->failures[i].pc, "match failure cleanup does not preserve the same subject");
            return false;
        }
        if (*next == PY_NO_INDEX || f.pc < *next) *next = f.pc;
        *remaining = f.count;
    }
    return true;
}
static void part(py_code *to, const py_code *from)
{
    *to = *from;
    to->first = to->last = NULL;
    to->seen_return = false;
    to->return_value = NULL;
}
static bool same_suite(py_source *s, const py_code *c, py_expr *a, py_expr *b)
{
    uint32_t size = a->creation_op - a->first_op;
    if (b->creation_op - b->first_op != size) return false;
    for (uint32_t i = 0; i < size; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *x = c->norm.ops + a->first_op + i, *y = c->norm.ops + b->first_op + i;
        if (x->id != y->id || x->arg != y->arg || x->flags != y->flags || (x->flags & PY_JUMP)) return false;
    }
    return true;
}
static bool captures(py_expr *p, const char **names, size_t *count, unsigned depth)
{
    if (depth > 64 || !p || p->kind != PE_PATTERN) return false;
    if (p->c)
    {
        if (*count == MATCH_LIMIT) return false;
        names[(*count)++] = p->c->text;
    }
    if (p->arg == MP_MAPPING && p->text)
    {
        if (*count == MATCH_LIMIT) return false;
        names[(*count)++] = p->text;
    }
    if (p->arg == MP_OR) return p->count && captures(p->items[0], names, count, depth + 1);
    for (size_t i = 0; i < p->count; i++) if (!captures(p->items[i], names, count, depth + 1)) return false;
    return true;
}
static bool capture_shape(py_source *s, py_expr *p, unsigned depth)
{
    const char *names[MATCH_LIMIT], *other[MATCH_LIMIT];
    size_t count = 0;
    if (!s->work || depth > 64 || !captures(p, names, &count, 0)) return false;
    --s->work;
    for (size_t i = 0; i < count; i++)
        for (size_t j = 0; j < i; j++)
        {
            if (!s->work) return false;
            --s->work;
            if (!strcmp(names[i], names[j])) return false;
        }
    if (p->arg == MP_OR)
    {
        count = 0;
        if (!p->count || !captures(p->items[0], names, &count, 0)) return false;
        for (size_t i = 1; i < p->count; i++)
        {
            size_t n = 0;
            if (!captures(p->items[i], other, &n, 0) || n != count) return false;
            for (size_t j = 0; j < n; j++)
            {
                bool found = false;
                for (size_t k = 0; k < count; k++)
                {
                    if (!s->work) return false;
                    --s->work;
                    found |= !strcmp(names[k], other[j]);
                }
                if (!found) return false;
            }
        }
    }
    for (size_t i = 0; i < p->count; i++) if (!capture_shape(s, p->items[i], depth + 1)) return false;
    return true;
}
/* 3.12 can clone a terminal or-pattern suite into each alternative. Keep
 * the copied subject and merge only exact, jump-free suites with equal binds. */
static bool cloned_alternatives(py_source *s, py_code *c, py_stmt *match)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) && c->view.mode != XXBYTE_PYTHON_MODE(3, 12)) return true;
    for (size_t pass = 0; pass < MATCH_LIMIT; pass++)
    {
        bool changed = false;
        for (py_stmt *a = match->body; a && a->next; a = a->next)
        {
            py_stmt *b = a->next;
            /* A standalone final capture consumes the subject directly. In
             * 3.12 a cloned OR capture still copies it before the store. */
            bool final_capture = c->view.mode == XXBYTE_PYTHON_MODE(3, 12) && !b->next && b->a->c;
            if (a->b || b->b || !(a->a->flags & 8) || !(b->a->flags & 8)
                || (a->a->flags & 4) || (b->a->flags & 4) || a->a->arg == MP_ANY
                || (b->a->arg == MP_ANY && !final_capture)
                || !same_suite(s, c, a->a, b->a)) continue;
            const char *an[MATCH_LIMIT], *bn[MATCH_LIMIT]; size_t ac = 0, bc = 0;
            if (!captures(a->a, an, &ac, 0) || !captures(b->a, bn, &bc, 0) || ac != bc) continue;
            bool equal = true;
            for (size_t i = 0; i < ac; i++) equal &= !strcmp(an[i], bn[i]);
            if (!equal) continue;
            if (a->a->arg == MP_OR && (a->a->flags & 24) == 24 && a->a->count < MATCH_LIMIT)
            {
                /* Flatten a previously cloned OR: ((1 | 2) | 3) changes stacksize. */
                py_expr **items = py_items(s, a->a->count + 1);
                if (!items) return false;
                memcpy(items, a->a->items, a->a->count * sizeof(*items));
                items[a->a->count] = b->a;
                a->a->items = items;
                a->a->count++;
                a->next = b->next;
            }
            else
            {
                py_expr *p = pattern(s);
                if (!p || !(p->items = py_items(s, 2))) return false;
                p->arg = MP_OR; p->count = 2; p->items[0] = a->a; p->items[1] = b->a;
                p->flags = 8 | 16; p->first_op = a->a->first_op; p->creation_op = a->a->creation_op;
                a->a = p; a->next = b->next;
            }
            changed = true;
        }
        if (!changed) return true;
    }
    return false;
}
static bool candidate(const py_code *c, uint32_t pc, uint32_t end)
{
    if (pc >= end) return false;
    uint32_t id = c->norm.ops[pc].id;
    if (id == OP(MATCH_SEQUENCE) || id == OP(MATCH_MAPPING)) return true;
    if (id != OP(COPY) && id != OP(LOAD_GLOBAL) && id != OP(LOAD_NAME) && id != OP(LOAD_FAST)
        && id != OP(LOAD_FAST_CHECK) && id != OP(LOAD_DEREF)) return false;
    if (id == OP(COPY) && pc + 1 < end
        && (c->norm.ops[pc + 1].id == OP(STORE_FAST) || c->norm.ops[pc + 1].id == OP(STORE_DEREF)
            || c->norm.ops[pc + 1].id == OP(STORE_NAME) || c->norm.ops[pc + 1].id == OP(STORE_GLOBAL)))
    {
        /* COPY + capture store + guard expression (case capture if ...):
         * the success edge discards the retained subject with POP_TOP. */
        for (uint32_t i = pc + 2; i < end && i - pc < 24; ++i)
        {
            uint32_t j = c->norm.ops[i].id;
            if (j == OP(POP_JUMP_IF_FALSE) || j == OP(POP_JUMP_IF_TRUE) || j == OP(POP_JUMP_IF_NONE) || j == OP(POP_JUMP_IF_NOT_NONE))
                return i + 1 < end && c->norm.ops[i + 1].id == OP(POP_TOP);
            if (c->norm.ops[i].flags & (PY_JUMP | PY_STOP)) return false;
        }
        return false;
    }
    if (id == OP(COPY) && c->norm.ops[pc].arg != 1) return false;
    size_t values = 0;
    for (uint32_t i = pc; i < end && i - pc < 16; i++)
    {
        const py_op *p = c->norm.ops + i;
        id = p->id;
        if (id == OP(MATCH_SEQUENCE) || id == OP(MATCH_MAPPING)) return !values;
        if (id == OP(MATCH_CLASS)) return values == 2;
        if (c->norm.ops[pc].id == OP(COPY) && ((values == 1 && (id == OP(COMPARE_OP) || id == OP(IS_OP)))
                || (!values && id == OP(POP_JUMP_IF_NOT_NONE)))) return true;
        if (id == OP(COPY))
        {
            if (values || p->arg != 1) return false;
        }
        else if (id == OP(LOAD_ATTR))
        {
            if (!values || (p->flags & PY_METHOD)) return false;
        }
        else if (id == OP(LOAD_CONST) || id == OP(LOAD_SMALL_INT) || id == OP(LOAD_GLOBAL) || id == OP(LOAD_NAME) || id == OP(LOAD_FAST)
            || id == OP(LOAD_FAST_CHECK) || id == OP(LOAD_DEREF))
        {
            if ((p->flags & PY_NULL) || ++values > 2) return false;
        }
        else return false;
    }
    return false;
}
/* A 3.14 capture store fused with the first body load is one source line:
 * the case suite must print inline so recompilation keeps the superinstruction. */
static bool inline_capture_boundary(const py_code *c, uint32_t pc)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->norm.ops || !pc || pc >= c->norm.count) return false;
    const py_op *a = c->norm.ops + pc - 1, *b = a + 1;
    return a->offset == b->offset && a->raw.id == OP(STORE_FAST_LOAD_FAST) && b->raw.id == OP(STORE_FAST_LOAD_FAST)
        && a->id == OP(STORE_FAST) && b->id == OP(LOAD_FAST);
}
static bool none_tail(py_source *s, const py_code *c, uint32_t pc, uint32_t end)
{
    if (pc >= end || end - pc < 2 || c->norm.ops[pc].id != OP(LOAD_CONST) || c->norm.ops[pc + 1].id != OP(RETURN_VALUE)) return false;
    xxbyte_python_object value;
    xxbyte_python_object_desc d;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &value) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, value, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
int py_match_recover(py_source *s, py_code *c, size_t index, uint32_t *pc, uint32_t end,
    py_expr **stack, size_t *top, void *loop, unsigned depth)
{

    if (*top != 1 || !candidate(c, *pc, end)) return 0;
    uint32_t refusal = *pc;
    if (depth > 48) goto refuse;
    py_expr *subject = stack[0];
    py_stmt *match = py_add_stmt(s, c, PS_MATCH, subject, NULL), *last = NULL;
    uint32_t at = *pc, finish = end, success = PY_NO_INDEX;
    uint32_t default_end = PY_NO_INDEX;
    size_t remaining = 1;
    bool all_terminal = true;
    if (!match) goto refuse;
    for (size_t cases = 0; cases < MATCH_LIMIT && at < finish; cases++)
    {
        match_vm *v = (match_vm *)xdc_arena_alloc(&s->arena, sizeof(*v));
        py_code body;
        uint32_t next = PY_NO_INDEX;
        size_t after = 0;
        if (!v) goto refuse;
        memset(v, 0, sizeof(*v));
        v->or_join = v->body_limit = PY_NO_INDEX;
        v->s = s; v->c = c; v->pc = at; v->end = finish;
        v->pattern = pattern(s);
        if (!v->pattern) goto refuse;
        if (!remaining)
        {
            if (c->norm.ops[at].id == OP(NOP)) c->owners[v->pc++] = PY_NO_INDEX;
            else v->pattern->flags |= 4;
        }
        if (remaining)
        {
            for (size_t copy = 0; copy < remaining; copy++)
                if (!push(v, MV_PATTERN, v->pattern)) goto refuse;
            bool parsed = parse_pattern(v, &next, &after);
            refusal = v->pc < end ? v->pc : *pc;
            if (!parsed) goto refuse;
        }
        if (!capture_shape(s, v->pattern, 0))
        {
            py_reason(c->result, c->norm.ops + at, "match capture names repeat or or-alternatives bind different names");
            goto refuse;
        }
        /* A guard is an ordinary value-producing region with a failure edge
         * to the next case. The retained subject is never evaluated again. */
        py_expr *guard = NULL;
        bool implicit_guard_tail = false;
        if (v->count || (v->pattern->arg == MP_ANY && v->pattern->c && v->pc < finish) || (next != PY_NO_INDEX && v->pc < next))
        {
            uint32_t jump = v->pc;
            while (jump < finish && jump - v->pc < MATCH_LIMIT)
            {
                const py_op *p = c->norm.ops + jump;
                if (p->flags & (PY_JUMP | PY_STOP)) break;
                if (p->id == OP(STORE_FAST) || p->id == OP(STORE_NAME) || p->id == OP(STORE_GLOBAL)
                    || p->id == OP(STORE_DEREF) || p->id == OP(POP_TOP)) break;
                ++jump;
            }
            bool cloned_none = jump < finish && next != PY_NO_INDEX && !after && index != s->root && !c->class_body
                && c->norm.ops[jump].target == next + 2 && c->norm.ops[jump].target + 2 == finish
                && none_tail(s, c, next, finish) && none_tail(s, c, next + 2, finish);
            if (jump < finish && c->norm.ops[jump].id == OP(POP_JUMP_IF_FALSE)
                && (next == PY_NO_INDEX || c->norm.ops[jump].target == next || cloned_none))
            {
                py_expr **values = py_items(s, PY_MAX_STACK);
                size_t count = 0;
                py_code expression;
                part(&expression, c);
                if (!values || !py_recover_fragment(s, &expression, index, v->pc, jump, values, &count, loop, depth + 1)
                    || count != 1 || expression.first || expression.seen_return) goto refuse;
                guard = values[0];
                if (cloned_none) implicit_guard_tail = true;
                else next = c->norm.ops[jump].target;
                after = v->count;
                c->owners[jump] = guard->identity;
                v->pc = jump + 1;
                /* Conjunction guards share one failure continuation. Each
                 * component is evaluated once, in source order. */
                while (v->pc < finish && c->norm.ops[v->pc].id != OP(POP_TOP))
                {
                    uint32_t more = v->pc;
                    while (more < finish && more - v->pc < MATCH_LIMIT && !(c->norm.ops[more].flags & (PY_JUMP | PY_STOP))
                        && c->norm.ops[more].id != OP(STORE_FAST) && c->norm.ops[more].id != OP(STORE_NAME)
                        && c->norm.ops[more].id != OP(POP_TOP)) ++more;
                    if (more >= finish || c->norm.ops[more].id != OP(POP_JUMP_IF_FALSE) || c->norm.ops[more].target != next) break;
                    count = 0;
                    part(&expression, c);
                    if (!py_recover_fragment(s, &expression, index, v->pc, more, values, &count, loop, depth + 1)
                        || count != 1 || expression.first || expression.seen_return) goto refuse;
                    py_expr *both = py_new_expr(s, PE_BOOL);
                    if (!both) goto refuse;
                    both->a = guard; both->b = values[0]; both->text = "and";
                    guard = both;
                    c->owners[more] = guard->identity;
                    v->pc = more + 1;
                }
                if (v->count)
                {
                    if (v->pc >= finish || c->norm.ops[v->pc].id != OP(POP_TOP)) goto refuse;
                    c->owners[v->pc++] = PY_NO_INDEX;
                    v->count = 0;
                }
            }
        }
        if (v->count) goto refuse;
        if (inline_capture_boundary(c, v->pc)) v->pattern->flags |= 4;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && guard && v->pattern->arg == MP_OR && v->pattern->c)
        {
            py_reason(c->result, c->norm.ops + at, "guarded or-pattern alias retains unproven capture scheduling");
            goto refuse;
        }
        /* A failed final alternative can jump straight to the continuation
         * shared with successful cases. It is outside the match suite. */
        if (!after && next != PY_NO_INDEX && v->pc < next && next < finish && c->postdominators
            && c->postdominators[(size_t)c->block_at[v->pc] * c->block_count + c->block_at[next]])
            finish = next;
        bool unmatched_none = !after && next != PY_NO_INDEX && v->or_join != PY_NO_INDEX
            && next + 2 == v->or_join && none_tail(s, c, next, finish);
        uint32_t body_end = next == PY_NO_INDEX || next < v->pc ? finish : next;
        if (next < v->pc) default_end = v->or_join != PY_NO_INDEX ? v->or_join : v->pc;
        if (!remaining && default_end < body_end) body_end = default_end;
        if (v->body_limit < body_end) body_end = v->body_limit;
        /* Failure cleanup lives after the success suite, outside its region. */
        for (size_t i = 0; i < v->failure_count; i++)
            if (v->failures[i].pc >= v->pc && v->failures[i].pc < body_end) body_end = v->failures[i].pc;
        if (body_end <= v->pc) goto refuse;
        /* A case success cannot skip the continue reached by the
         * final failed pattern. The implicit continuation after the
         * match is common to both paths. */
        if (loop && !after && success == end && next == finish && next + 1 == end && end < c->norm.count
            && c->norm.ops[next].raw.id == OP(JUMP_BACKWARD) && !(c->norm.ops[end].flags & PY_JUMP)) goto refuse;
        uint32_t body_join = PY_NO_INDEX;
        if ((c->norm.ops[body_end - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP
            && c->norm.ops[body_end - 1].target >= body_end)
        {
            body_join = c->norm.ops[body_end - 1].target;
            if (loop && body_join == end && end < c->norm.count && c->norm.ops[end].raw.id == OP(JUMP_FORWARD))
            {
                /* A jump over the enclosing else to a loop latch is
                 * threaded into the case exit by the compiler. */
                uint32_t dest = c->norm.ops[end].target;
                if (dest < c->norm.count && c->norm.ops[dest].raw.id == OP(JUMP_BACKWARD)) goto refuse;
            }
            success = body_join;
            c->owners[--body_end] = PY_NO_INDEX;
            if (body_join < finish) finish = body_join;
        }
        py_expr **values = py_items(s, PY_MAX_STACK);
        size_t count = 0;
        part(&body, c);
        if (!values || !py_recover_fragment(s, &body, index, v->pc, body_end, values, &count, loop, depth + 1) || count) goto refuse;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && !guard && v->pattern->arg == MP_ANY && v->pattern->c
            && body.first && !body.first->next && body.first->kind == PS_IF && !body.first->orelse)
        {
            py_reason(c->result, c->norm.ops + at, "capture guard and body branch boundary is not proven");
            goto refuse;
        }
        /* The compiler's unmatched match falloff can be a bare return-None
         * copy with no source line. Do not turn that machinery into a
         * wildcard case: the last explicit case plus normal falloff emits the
         * same copies. */
        if (!remaining && !guard && v->pattern->arg == MP_ANY && !v->pattern->c
            && at < c->norm.count && c->norm.ops[at].id != OP(NOP)
            && body.first && body.first == body.last && body.first->kind == PS_RETURN
            && (!body.first->a || (body.first->a->kind == PE_CONST && body.first->a->object)))
        {
            bool none_return = !body.first->a;
            if (!none_return)
            {
                xxbyte_python_object_desc d;
                none_return = xxbyte_python_object_info(s->file, body.first->a->object, &d) == XXBYTE_STATUS_OK
                    && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
            }
            if (none_return)
            {
                for (uint32_t q = at; q < body_end; q++) c->owners[q] = PY_NO_INDEX;
                if (!cloned_alternatives(s, c, match)) goto refuse;
                c->seen_return = all_terminal;
                *top = 0;
                *pc = finish - 1;
                return 1;
            }
        }
        bool terminal = body.seen_return || (body.last && (body.last->kind == PS_BREAK || body.last->kind == PS_CONTINUE));
        py_stmt *case_node = py_add_stmt(s, &body, PS_CASE, v->pattern, guard);
        if (!case_node) goto refuse;
        if (body.first != case_node)
        {
            py_stmt *before = body.first;
            while (before->next != case_node) before = before->next;
            before->next = NULL;
            case_node->body = body.first;
        }
        case_node->next = NULL;
        v->pattern->first_op = v->pc;
        v->pattern->creation_op = body_end;
        if (c->norm.ops[at].id == OP(COPY)) v->pattern->flags |= 8;
        if (!after) v->pattern->flags |= 16;
        if (last) last->next = case_node; else match->body = case_node;
        last = case_node;
        all_terminal &= terminal;
        if (unmatched_none)
        {
            c->owners[next] = c->owners[next + 1] = PY_NO_INDEX;
            c->seen_return = all_terminal;
            *top = 0;
            *pc = finish - 1;
            return 1;
        }
        if (implicit_guard_tail)
        {
            for (uint32_t i = next; i < finish; i++) c->owners[i] = PY_NO_INDEX;
            c->seen_return = true;
            *top = 0;
            *pc = finish - 1;
            return 1;
        }
        if (next == PY_NO_INDEX || next >= finish)
        {
            if (!cloned_alternatives(s, c, match)) goto refuse;
            c->seen_return = all_terminal;
            *top = 0;
            *pc = finish - 1;
            return 1;
        }
        at = next;
        remaining = after;
    }
refuse:
    py_reason(c->result, c->norm.ops + refusal, "match subject/capture/guard protocol does not match a bounded compiler shape");
    return -1;
}
static bool symbol(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    if (!e || depth > 64) return false;
    if (e->kind == PE_NAME) return xdc_writer_write(w, e->text);
    return e->kind == PE_ATTR && symbol(s, w, e->a, depth + 1)
        && xdc_writer_write(w, ".") && xdc_writer_write(w, e->text);
}
bool py_pattern_print(py_source *s, xdc_writer *w, py_expr *p, unsigned depth)
{
    if (!p || p->kind != PE_PATTERN || depth > 64 || !s->print_work) return false;
    --s->print_work;
    bool as = p->c && p->arg != MP_ANY;
    if ((p->flags & 2) && !xdc_writer_write(w, "*")) return false;
    if (as && !xdc_writer_write(w, "(")) return false;
    switch (p->arg)
    {
    case MP_ANY:
        if (!xdc_writer_write(w, p->c ? p->c->text : "_")) return false;
        break;
    case MP_LITERAL:
        if (p->a && p->a->kind == PE_ATTR)
        {
            if (!symbol(s, w, p->a, depth + 1)) return false;
        }
        else if (!py_print_expr(s, w, p->a, depth + 1)) return false;
        break;
    case MP_SEQUENCE:
        if (!xdc_writer_write(w, "[")) return false;
        for (size_t i = 0; i < p->count; i++)
            if ((i && !xdc_writer_write(w, ", ")) || !py_pattern_print(s, w, p->items[i], depth + 1)) return false;
        if (!xdc_writer_write(w, "]")) return false;
        break;
    case MP_MAPPING:
        if (!xdc_writer_write(w, "{")) return false;
        for (size_t i = 0; i < p->count; i++)
        {
            py_expr *key = key_at(s, p->b, i);
            if (!key || (i && !xdc_writer_write(w, ", "))
                || !(key->kind == PE_ATTR ? symbol(s, w, key, depth + 1) : py_print_expr(s, w, key, depth + 1))
                || !xdc_writer_write(w, ": ") || !py_pattern_print(s, w, p->items[i], depth + 1)) return false;
        }
        if (p->text && ((p->count && !xdc_writer_write(w, ", ")) || !xdc_writer_write(w, "**") || !xdc_writer_write(w, p->text))) return false;
        if (!xdc_writer_write(w, "}")) return false;
        break;
    case MP_CLASS:
        if (!symbol(s, w, p->a, depth + 1) || !xdc_writer_write(w, "(")) return false;
        for (size_t i = 0; i < p->count; i++)
        {
            if (i && !xdc_writer_write(w, ", ")) return false;
            if (i >= p->code)
            {
                xxbyte_python_object key;
                const char *name;
                if (!p->b || xxbyte_python_object_child(s->file, p->b->object, (uint32_t)(i - p->code), &key) != XXBYTE_STATUS_OK
                    || !(name = py_text(s, key, true)) || !xdc_writer_write(w, name) || !xdc_writer_write(w, "=")) return false;
            }
            if (!py_pattern_print(s, w, p->items[i], depth + 1)) return false;
        }
        if (!xdc_writer_write(w, ")")) return false;
        break;
    case MP_OR:
        if (!xdc_writer_write(w, "(")) return false;
        for (size_t i = 0; i < p->count; i++)
            if ((i && !xdc_writer_write(w, " | ")) || !py_pattern_print(s, w, p->items[i], depth + 1)) return false;
        if (!xdc_writer_write(w, ")")) return false;
        break;
    default: return false;
    }
    return !as || (xdc_writer_write(w, " as ") && py_print_expr(s, w, p->c, depth + 1) && xdc_writer_write(w, ")"));
}
static bool match_local_tail(const py_stmt *match, uint32_t *local)
{
    if (!match->body) return false;
    const py_stmt *last_case = match->body;
    while (last_case->next) last_case = last_case->next;
    if (!last_case->a || last_case->a->arg != MP_ANY || last_case->a->c || last_case->b) return false;
    bool seen = false;
    uint32_t slot = 0;
    for (const py_stmt *cs = match->body; cs; cs = cs->next)
    {
        const py_stmt *prev = NULL, *ret = cs->body;
        while (ret && ret->next) prev = ret, ret = ret->next;
        if (!prev || !ret || ret->kind != PS_RETURN || !ret->a || ret->a->kind != PE_NAME
            || !(ret->a->flags & 0x200) || !ret->a->text) return false;
        if (seen && slot != ret->a->arg) return false;
        slot = ret->a->arg;
        seen = true;
    }
    if (local) *local = slot;
    return seen;
}
static void match_hoist_suite(py_source *s, py_code *c, py_stmt *st, unsigned depth)
{
    (void)s;
    if (!st || depth > 64) return;
    for (py_stmt *cur = st; cur; cur = cur->next)
    {
        if (cur->kind == PS_MATCH && !cur->next && match_local_tail(cur, NULL))
        {
            py_stmt *hoisted = NULL;
            py_expr *value = NULL;
            for (py_stmt *cs = cur->body; cs; cs = cs->next)
            {
                py_stmt *prev = NULL, *ret = cs->body;
                while (ret && ret->next) prev = ret, ret = ret->next;
                if (!hoisted)
                {
                    hoisted = ret; value = ret->a;
                    prev->next = NULL;
                    continue;
                }
                prev->next = NULL;
                for (size_t i = 0; i < c->norm.count; i++)
                {
                    if (c->owners[i] == ret->identity) c->owners[i] = hoisted->identity;
                    if (c->owners[i] == ret->a->identity) c->owners[i] = value->identity;
                }
            }
            if (hoisted)
            {
                cur->next = hoisted;
                hoisted->next = NULL;
                if (c->last == cur) c->last = hoisted;
            }
        }
        match_hoist_suite(s, c, cur->body, depth + 1);
        match_hoist_suite(s, c, cur->orelse, depth + 1);
        match_hoist_suite(s, c, cur->finalbody, depth + 1);
        for (py_handler *h = cur->handlers; h; h = h->next) match_hoist_suite(s, c, h->body, depth + 1);
    }
}
void py314_match_shared_return(py_source *s, py_code *c)
{
    if (c && s && c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !c->class_body) match_hoist_suite(s, c, c->first, 0);
}

bool py_match_print(py_source *s, xdc_writer *w, py_code *c, py_stmt *st, unsigned depth)
{
    if (!xdc_writer_write(w, "match ") || !py_print_expr(s, w, st->a, depth + 1)
        || !xdc_writer_write(w, ":\n") || !xdc_writer_indent(w, 1)) return false;
    for (py_stmt *cs = st->body; cs; cs = cs->next)
    {
        if (!xdc_writer_write(w, "case ") || !py_pattern_print(s, w, cs->a, depth + 1)
            || (cs->b && (!xdc_writer_write(w, " if ") || !py_print_expr(s, w, cs->b, depth + 1)))
            || !xdc_writer_write(w, (cs->a->flags & 4) ? ": " : ":\n")) return false;
        if (cs->a->flags & 4)
        {
            xdc_writer inline_suite;
            xdc_writer_init(&inline_suite, w->text.limit);
            bool ok = py_print_suite(s, &inline_suite, c, cs->body, depth + 1);
            for (size_t i = 0; ok && i < inline_suite.text.size; i++)
            {
                char ch = inline_suite.text.data[i];
                if (ch == '\n' && i + 1 < inline_suite.text.size)
                {
                    if (inline_suite.text.data[i + 1] == ' ') ok = false;
                    else ok = xdc_writer_write(w, "; ");
                }
                else
                {
                    char text[2] = {ch, 0};
                    ok = xdc_writer_write(w, text);
                }
            }
            xdc_writer_free(&inline_suite);
            if (!ok) return false;
        }
        else if (!xdc_writer_indent(w, 1) || !py_print_suite(s, w, c, cs->body, depth + 1) || !xdc_writer_indent(w, -1)) return false;
    }
    return xdc_writer_indent(w, -1);
}
