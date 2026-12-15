/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* CPython 3.14 class-level deferred annotations (PEP 649/749).
 *
 * A class body with unconditional annotations ends with
 *
 *     LOAD_FAST __classdict__; BUILD_TUPLE 1; LOAD_CONST <__annotate__>;
 *     MAKE_FUNCTION; SET_FUNCTION_ATTRIBUTE 8; STORE_NAME __annotate_func__
 *
 * and the annotated statements themselves leave no class-body code ("x: T"
 * emits nothing, "x: T = v" is "x = v"). The __annotate__ code object is
 *
 *     format guard; BUILD_MAP 0; { value; COPY 2; LOAD_CONST 'name'; STORE_SUBSCR }*; RETURN_VALUE
 *
 * with names looked up through the class dictionary cell. Recovery proves
 * the whole protocol: the creation site, the closure provenance (the class
 * body's own __classdict__ cell, the code's only free variable), the guard
 * including its branch marker, every value range (no local, store, jump,
 * definition or global lookup; the private format argument is never read),
 * the first-use order of the code's constants and names, and then prints
 * annotation statements in dictionary order into the class body. Anything
 * else (conditional annotations, other free variables, folded constants)
 * keeps the class a fallback. */
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
#define MAX_ANNOTATIONS 4096u

static bool text_is(py_source *s, xxbyte_python_object object, const char *text)
{
    const char *value = py_text(s, object, false);
    return value && !strcmp(value, text);
}
static bool local_is(py_source *s, const py_code *c, uint32_t slot, const char *text)
{
    return slot < c->view.metadata.fast_count && text_is(s, c->locals[slot], text);
}
static bool name_at(py_source *s, const py_code *c, uint32_t index, const char *text)
{
    xxbyte_python_object name;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], index, &name) == XXBYTE_STATUS_OK
        && text_is(s, name, text);
}
static bool fail(py_code *c, const char *why)
{
    py_reason(c->result, NULL, why);
    return false;
}
static bool identifier(const char *t)
{
    static const char *const keywords[] = {"False", "None", "True", "and", "as", "assert", "async", "await", "break",
        "class", "continue", "def", "del", "elif", "else", "except", "finally", "for", "from", "global", "if", "import",
        "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield"};
    if (!t || !*t || !strcmp(t, "__debug__") || (*t >= '0' && *t <= '9')) return false;
    for (const char *p = t; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_')) return false;
    for (size_t i = 0; i < sizeof(keywords) / sizeof(*keywords); i++)
        if (!strcmp(t, keywords[i])) return false;
    return true;
}

/* Operations a recovered annotation value may contain. */
static bool value_op(py_source *s, const py_code *ann, const py_op *ops, uint32_t i, uint32_t end)
{
    const py_op *p = ops + i;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(BINARY_SUBSCR): case OP(BINARY_OP): case OP(BUILD_TUPLE):
    case OP(BUILD_LIST): case OP(PUSH_NULL): case OP(CALL): case OP(CALL_KW):
        return !(p->flags & (PY_JUMP | PY_COND | PY_INPLACE | PY_RELEASE_SPLIT));
    case OP(LOAD_ATTR):
        return !(p->flags & PY_METHOD);
    case OP(LOAD_DEREF):
        return i + 1 < end && (ops[i + 1].id == OP(LOAD_FROM_DICT_OR_GLOBALS) || ops[i + 1].id == OP(LOAD_FROM_DICT_OR_DEREF))
            && local_is(s, ann, p->arg, "__classdict__");
    case OP(LOAD_FROM_DICT_OR_GLOBALS):
        /* These names fold to a constant or require a compiler cell. A
         * dictionary/global lookup cannot regenerate their source spelling. */
        return i && ops[i - 1].id == OP(LOAD_DEREF) && local_is(s, ann, ops[i - 1].arg, "__classdict__")
            && !name_at(s, ann, p->arg, "__debug__")
            && !name_at(s, ann, p->arg, "__class__") && !name_at(s, ann, p->arg, "__classdict__")
            && !name_at(s, ann, p->arg, "super");
    case OP(LOAD_FROM_DICT_OR_DEREF):
        /* Generic class type parameters are free variables captured from the
         * generic-parameters scope; the lookup first checks the class dict. */
        return i && ops[i - 1].id == OP(LOAD_DEREF) && local_is(s, ann, ops[i - 1].arg, "__classdict__")
            && p->arg < ann->view.metadata.fast_count && ann->kinds && (ann->kinds[p->arg] & 128u)
            && !local_is(s, ann, p->arg, "format") && !local_is(s, ann, p->arg, "__classdict__");
    default:
        return false;
    }
}

/* First-use order of the annotation code's tables equals the order in which
 * the printed annotations regenerate them: slot 0 is the guard's retained 2. */
static bool tables(py_source *s, py_code *ann, uint32_t first)
{
    xxbyte_python_object zero;
    xxbyte_python_object_desc d;
    uint32_t next_const = 1, next_name = 0;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)ann->view.metadata.const_count + ann->view.metadata.name_count + 1);
    if (!seen || !ann->view.metadata.const_count
        || xxbyte_python_object_child(s->file, ann->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &zero) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, zero, &d) != XXBYTE_STATUS_OK || (d.kind != XXBYTE_PYTHON_OBJECT_INT && d.kind != XXBYTE_PYTHON_OBJECT_LONG)
        || !(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || d.int64_value != 2) return false;
    memset(seen, 0, (size_t)ann->view.metadata.const_count + ann->view.metadata.name_count + 1);
    uint8_t *names = seen + ann->view.metadata.const_count;
    for (uint32_t i = first; i < ann->norm.count; i++)
    {
        const py_op *p = ann->norm.ops + i;
        if (!s->work) return false;
        --s->work;
        if (p->id == OP(LOAD_CONST))
        {
            if (p->arg >= ann->view.metadata.const_count || !p->arg) return false;
            if (!seen[p->arg])
            {
                if (p->arg != next_const) return false;
                seen[p->arg] = 1;
                ++next_const;
            }
        }
        else if (p->id == OP(LOAD_FROM_DICT_OR_GLOBALS) || p->id == OP(LOAD_ATTR))
        {
            if (p->arg >= ann->view.metadata.name_count) return false;
            if (!names[p->arg])
            {
                if (p->arg != next_name) return false;
                names[p->arg] = 1;
                ++next_name;
            }
        }
    }
    return next_const == ann->view.metadata.const_count && next_name == ann->view.metadata.name_count;
}

typedef struct annotation { const char *name; py_expr *value; } annotation;

/* Recover the dictionary of one class __annotate__ code object. */
static bool annotate_code(py_source *s, py_code *c, size_t index, annotation **out, size_t *count, unsigned depth)
{
    py_code *ann = s->codes + index;
    const char *name = py_text(s, ann->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    const py_op *ops = ann->norm.ops;
    if (!py_input_proof(s, ann)) return fail(c, "3.14 class annotation input proof refused recovery");
    if (!ann->block_at || !ann->block_count)
        return fail(c, "3.14 class __annotate__ original stack/graph proof refused recovery");
    const char *qualified = py_text(s, ann->view.members[XXBYTE_PYTHON_CODE_QUALNAME], false);
    size_t owner_length = c->qualname ? strlen(c->qualname) : 0;
    if (!qualified || !owner_length || owner_length > 1048576u
        || strlen(qualified) != owner_length + sizeof(".__annotate__") - 1
        || strncmp(qualified, c->qualname, owner_length) || strcmp(qualified + owner_length, ".__annotate__"))
        return fail(c, "3.14 class __annotate__ qualified name does not match its owner");
    if (ann->view.mode != PY(14) || !name || strcmp(name, "__annotate__") || ann->exception_count || ann->state == 2
        || ann->view.metadata.argcount != 1 || ann->view.metadata.posonlyargcount != 1 || ann->view.metadata.kwonlyargcount
        || (ann->view.metadata.flags != 3u && ann->view.metadata.flags != 0x13u) || !ann->norm.count)
        return fail(c, "3.14 class __annotate__ signature is not the compiler protocol");
    uint32_t fast_count = ann->view.metadata.fast_count, free_count = ann->view.metadata.free_count;
    if (fast_count != 1 + free_count || free_count < 1 || free_count > 64
        || ann->view.metadata.local_count != 1 || ann->view.metadata.cell_count
        || !ann->kinds || !ann->locals || ann->kinds[0] != 0x22
        || !local_is(s, ann, 0, "format") || !local_is(s, ann, fast_count - 1, "__classdict__"))
        return fail(c, "3.14 class __annotate__ closure is not the class dictionary cell");
    for (uint32_t slot = 1; slot < fast_count; slot++)
        if (ann->kinds[slot] != 0x80) return fail(c, "3.14 class __annotate__ closure is not the class dictionary cell");
    for (uint32_t slot = 1; slot + 1 < fast_count; slot++)
    {
        const char *free_name = py_text(s, ann->locals[slot], false);
        bool found = false;
        if (!free_name || !strcmp(free_name, "__classdict__")) return fail(c, "3.14 class __annotate__ closure is not the class dictionary cell");
        for (uint32_t parent = 0; parent < c->view.metadata.fast_count && c->locals && c->kinds; parent++)
            if ((c->kinds[parent] & 128u) && text_is(s, c->locals[parent], free_name)) found = true;
        if (!found) return fail(c, "3.14 class __annotate__ type-parameter closure is not proven");
    }
    if (ops[0].id != OP(COPY_FREE_VARS) || ops[0].arg != free_count)
        return fail(c, "3.14 class __annotate__ prologue is not proven");
    uint32_t start = 1;
    if (start >= ann->norm.count || ops[start].id != OP(RESUME) || ops[start].arg) return fail(c, "3.14 class __annotate__ prologue is not proven");
    ++start;
    if (ann->norm.count - start < 9) return fail(c, "3.14 class __annotate__ body is too short");
    const py_op *g = ops + start;
    /* The guard: format > VALUE_WITH_FAKE_GLOBALS raises NotImplementedError.
     * Exactly one two-byte NOT_TAKEN sits between the branch and the raise. */
    if (g[0].id != OP(LOAD_FAST) || g[0].raw.id != OP(LOAD_FAST_BORROW) || g[0].arg || g[1].id != OP(LOAD_SMALL_INT) || g[1].raw_arg != 2
        || g[2].id != OP(COMPARE_OP) || g[2].raw_arg != 132 || g[3].id != OP(POP_JUMP_IF_FALSE) || g[3].target != start + 6
        || g[4].id != OP(LOAD_COMMON_CONSTANT) || g[4].raw_arg != 1 || g[5].id != OP(RAISE_VARARGS) || g[5].arg != 1
        || g[4].offset != g[3].offset + g[3].raw.size + 2 || g[6].id != OP(BUILD_MAP) || g[6].arg != 0)
        return fail(c, "3.14 class __annotate__ format guard is not proven");
    for (uint32_t i = start + 4; i < ann->norm.count; i++)
        if (ops[i].flags & (PY_JUMP | PY_COND)) return fail(c, "3.14 class __annotate__ has control flow");
    if (ops[ann->norm.count - 1].id != OP(RETURN_VALUE)) return fail(c, "3.14 class __annotate__ does not return its dictionary");
    py_code body = *ann;
    xxdecompiler_unit_code_result diagnostic = {0};
    body.result = &diagnostic;
    body.first = body.last = NULL;
    body.return_value = NULL;
    body.seen_return = false;
    body.owners = (uint32_t *)xdc_arena_alloc(&s->arena, body.norm.count * sizeof(uint32_t));
    body.edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, body.norm.count * sizeof(py_edge_annotation));
    annotation *list = (annotation *)xdc_arena_alloc(&s->arena, MAX_ANNOTATIONS * sizeof(annotation));
    py_expr **stack = py_items(s, PY_MAX_STACK);
    if (!body.owners || !body.edges || !list || !stack) return fail(c, "3.14 class __annotate__ allocation limit");
    memset(body.owners, 0, body.norm.count * sizeof(uint32_t));
    memset(body.edges, 0, body.norm.count * sizeof(py_edge_annotation));
    for (uint32_t i = 0; i <= start + 6; ++i) body.owners[i] = PY_NO_INDEX;
    body.owners[ann->norm.count - 1] = PY_NO_INDEX;
    size_t n = 0;
    uint32_t pc = start + 7, last = (uint32_t)ann->norm.count - 1;
    while (pc < last)
    {
        uint32_t j = pc;
        while (j + 2 < last && !(ops[j].id == OP(COPY) && ops[j].arg == 2 && ops[j + 1].id == OP(LOAD_CONST)
            && ops[j + 2].id == OP(STORE_SUBSCR))) ++j;
        if (j + 2 >= last || j == pc || n == MAX_ANNOTATIONS) return fail(c, "3.14 class __annotate__ entry is not proven");
        for (uint32_t i = pc; i < j; i++)
            if (!value_op(s, ann, ops, i, j)) return fail(c, "3.14 class annotation value uses an unproven operation");
        xxbyte_python_object key;
        if (xxbyte_python_object_child(s->file, ann->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[j + 1].arg, &key) != XXBYTE_STATUS_OK)
            return fail(c, "3.14 class annotation key is malformed");
        const char *text = py_text(s, key, false);
        xxbyte_python_object_desc kd;
        if (xxbyte_python_object_info(s->file, key, &kd) != XXBYTE_STATUS_OK || kd.kind != XXBYTE_PYTHON_OBJECT_STR || !identifier(text))
            return fail(c, "3.14 class annotation key is not an identifier");
        size_t top = 0;
        body.first = body.last = NULL;
        if (!py_recover_range(s, &body, index, pc, j, stack, &top, NULL, depth + 1) || top != 1 || body.first)
            return fail(c, "3.14 class annotation value is not a recovered expression");
        for (uint32_t i = pc; i < j; i++) if (!body.owners[i]) return fail(c, "3.14 class annotation value has unclaimed operations");
        py_expr *wrap = py_new_expr(s, PE_ANNOTATION);
        if (!wrap) return fail(c, "3.14 class __annotate__ allocation limit");
        wrap->a = stack[0];
        wrap->code = index;
        list[n].name = text;
        list[n++].value = wrap;
        for (uint32_t i = j; i < j + 3; i++) body.owners[i] = PY_NO_INDEX;
        pc = j + 3;
    }
    if (pc != last || !n) return fail(c, "3.14 class __annotate__ entries are not proven");
    if (!tables(s, ann, start)) return fail(c, "3.14 class __annotate__ constant or name order is not the printed order");
    ann->owners = body.owners;
    ann->edges = body.edges;
    ann->first = ann->last = NULL;
    *out = list;
    *count = n;
    return true;
}

static py_stmt *annotate_stmt(py_source *s, const char *name, py_expr *value)
{
    py_stmt *st = (py_stmt *)xdc_arena_alloc(&s->arena, sizeof(*st));
    py_expr *target = py_new_expr(s, PE_NAME);
    if (!st || !target) return NULL;
    memset(st, 0, sizeof(*st));
    target->text = name;
    st->kind = PS_ANNOTATE;
    st->identity = ++s->next_value;
    st->a = target;
    st->b = value;
    return st;
}

bool py314_class_annotations(py_source *s, py_code *c, size_t class_index, unsigned depth)
{
    if (c->view.mode != PY(14) || !c->class_body) return true;
    py_stmt **link = &c->first, **found = NULL;
    for (py_stmt *st = c->first; st; st = st->next)
    {
        if ((st->kind == PS_ASSIGN || st->kind == PS_DEF) && st->a && st->a->kind == PE_NAME && st->a->text
            && !strcmp(st->a->text, "__annotate_func__"))
        {
            if (found || st->next) return fail(c, "3.14 class __annotate_func__ store is not the final class statement");
            found = link;
        }
        link = &st->next;
    }
    if (!found) return true;
    py_stmt *store = *found;
    py_expr *fn = store->b;
    if (!c->class_dict_slot || !fn || fn->kind != PE_FUNCTION || fn->a || fn->b || fn->c || fn->deferred_annotations || fn->count
        || fn->type_params || fn->type_scope || fn->code >= s->count)
        return fail(c, "3.14 class __annotate__ creation is not the compiler protocol");
    /* The exact creation site: the class's own dictionary cell and any type
     * parameter cells, in the annotation function's free-variable order. */
    const py_code *ann_code = s->codes + fn->code;
    uint32_t free_count = ann_code->view.metadata.free_count;
    uint32_t site = PY_NO_INDEX;
    if (!ann_code->locals || !free_count || free_count > 64)
        return fail(c, "3.14 class __annotate__ closure is not the class dictionary cell");
    for (uint32_t i = 0; i + free_count + 4 < c->norm.count; i++)
    {
        const py_op *p = c->norm.ops + i;
        xxbyte_python_object code;
        if (!s->work) return fail(c, "3.14 class __annotate__ work limit");
        --s->work;
        bool closure = true;
        for (uint32_t slot = 0; slot < free_count && closure; slot++)
        {
            const char *want = py_text(s, ann_code->locals[slot + 1], false);
            const char *got = p[slot].arg < c->view.metadata.fast_count && c->locals ? py_text(s, c->locals[p[slot].arg], false) : NULL;
            closure = p[slot].id == OP(LOAD_FAST) && p[slot].arg < c->view.metadata.fast_count
                && c->kinds && (c->kinds[p[slot].arg] & (64u | 128u)) && want && got && !strcmp(want, got);
        }
        if (!closure) continue;
        const py_op *q = p + free_count;
        if (q[0].id != OP(BUILD_TUPLE) || q[0].arg != free_count
            || q[1].id != OP(LOAD_CONST) || q[2].id != OP(MAKE_FUNCTION)
            || q[3].id != OP(SET_FUNCTION_ATTRIBUTE) || q[3].arg != 8
            || q[4].id != OP(STORE_NAME) || !name_at(s, c, q[4].arg, "__annotate_func__")) continue;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], q[1].arg, &code) != XXBYTE_STATUS_OK
            || code != ann_code->view.object || site != PY_NO_INDEX)
            return fail(c, "3.14 class __annotate__ creation site is ambiguous");
        site = i;
    }
    if (site == PY_NO_INDEX) return fail(c, "3.14 class __annotate__ creation site is not proven");
    annotation *list = NULL;
    size_t count = 0;
    if (!annotate_code(s, c, fn->code, &list, &count, depth)) return false;
    /* Drop the machinery store, then place the annotations in order: an
     * annotated assignment where a later top-level "name = value" exists,
     * else a bare annotation before the next statement. */
    *found = NULL;
    link = &c->first;
    if (*link && (*link)->kind == PS_EXPR && (*link)->a && (*link)->a->kind == PE_CONST)
    {
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, (*link)->a->object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_STR)
            link = &(*link)->next;
    }
    else if (*link && (*link)->kind == PS_ASSIGN && (*link)->a && (*link)->a->kind == PE_NAME && (*link)->a->text
        && !strcmp((*link)->a->text, "__doc__"))
        link = &(*link)->next; /* the class docstring stays first */
    for (size_t k = 0; k < count; k++)
    {
        py_stmt **at = link;
        for (; *at; at = &(*at)->next)
        {
            py_stmt *st = *at;
            if (!s->work) return fail(c, "3.14 class __annotate__ work limit");
            --s->work;
            if (st->kind == PS_ASSIGN && st->a && st->a->kind == PE_NAME && st->a->text && !strcmp(st->a->text, list[k].name)
                && st->b && st->b->kind != PE_WALRUS && st->b->kind != PE_YIELD && st->b->kind != PE_YIELD_FROM
                && !(st->b->kind == PE_BINARY && (st->b->flags & PY_INPLACE))) break;
        }
        if (*at)
        {
            py_stmt *st = *at;
            st->kind = PS_ANNOTATE;
            st->c = st->b;
            st->b = list[k].value;
            link = &st->next;
            continue;
        }
        py_stmt *st = annotate_stmt(s, list[k].name, list[k].value);
        if (!st) return fail(c, "3.14 class __annotate__ allocation limit");
        st->next = *link;
        *link = st;
        link = &st->next;
    }
    c->last = NULL;
    for (py_stmt *st = c->first; st; st = st->next) c->last = st;
    for (uint32_t i = site; i < site + free_count + 5; i++) c->owners[i] = PY_NO_INDEX;
    py_code *ann = s->codes + fn->code;
    ann->state = 2;
    ann->annotation_owner = class_index + 1;
    c->class_annotate = fn->code + 1;
    return true;
}
