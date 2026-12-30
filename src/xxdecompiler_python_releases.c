/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_comp65.h"
#include "xxdecompiler_python_legacy_proof.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

bool py_release_pair(const py_op *p)
{
    return p->raw.id == OP(LOAD_FAST_BORROW_LOAD_FAST_BORROW) || p->raw.id == OP(LOAD_FAST_LOAD_FAST)
        || p->raw.id == OP(STORE_FAST_LOAD_FAST) || p->raw.id == OP(STORE_FAST_STORE_FAST);
}

int py_release_map(const xxbyte_python_code_view *v, py_op *p, xxdecompiler_unit_code_result *r)
{
    if (v->mode == PY(14)) return py314_map(v, p, r);
    if (v->mode < PY(0) || v->mode > PY(9)) return 0;
    if (v->mode < PY(6))
    {
        if (p->id == OP(MAKE_CLOSURE)) { p->id = OP(MAKE_FUNCTION); return 1; }
        if (p->id == OP(STORE_MAP)) return 1;
        if (p->id == OP(BUILD_MAP) && v->mode < PY(5)) { p->arg = 0; return 1; }
        if (p->id == OP(CALL_FUNCTION_KW) || p->id == OP(CALL_FUNCTION_VAR) || p->id == OP(CALL_FUNCTION_VAR_KW)
            || p->id == OP(SETUP_EXCEPT) || p->id == OP(SETUP_ASYNC_WITH))
        {
            py_reason(r, p, "pre-wordcode stack protocol is outside the supported subset");
            return -1;
        }
    }
    switch (p->id)
    {
#define BIN(n, a) case OP(BINARY_##n): p->id = OP(BINARY_OP); p->arg = a; return 1; \
    case OP(INPLACE_##n): p->id = OP(BINARY_OP); p->arg = a; p->flags |= PY_INPLACE; return 1
        BIN(ADD, 0); BIN(AND, 1); BIN(FLOOR_DIVIDE, 2); BIN(LSHIFT, 3); BIN(MATRIX_MULTIPLY, 4);
        BIN(MULTIPLY, 5); BIN(MODULO, 6); BIN(OR, 7); BIN(POWER, 8); BIN(RSHIFT, 9);
        BIN(SUBTRACT, 10); BIN(TRUE_DIVIDE, 11); BIN(XOR, 12);
#undef BIN
    case OP(COMPARE_OP):
        if (p->arg == 6 || p->arg == 7) { p->id = OP(CONTAINS_OP); p->arg -= 6; }
        else if (p->arg == 8 || p->arg == 9) { p->id = OP(IS_OP); p->arg -= 8; }
        else if (v->mode <= PY(8) && p->arg == 10) return 1;
        else if (p->arg > 5) { py_reason(r, p, "legacy exception comparison requires handler recovery"); return -1; }
        return 1;
    case OP(CALL_FUNCTION):
    case OP(CALL_FUNCTION_KW):
    case OP(CALL_METHOD): p->id = OP(CALL); return 1;
    case OP(LOAD_METHOD): p->id = OP(LOAD_ATTR); p->flags |= PY_METHOD; return 1;
    case OP(JUMP_ABSOLUTE): p->id = OP(JUMP_FORWARD); return 1;
    case OP(JUMP_IF_FALSE_OR_POP):
    case OP(JUMP_IF_TRUE_OR_POP): return 1;
    case OP(DUP_TOP): p->id = OP(COPY); p->arg = 1; return 1;
    case OP(DUP_TOP_TWO):
    case OP(ROT_TWO):
    case OP(ROT_THREE):
    case OP(ROT_FOUR):
    case OP(UNARY_POSITIVE):
    case OP(BUILD_LIST_UNPACK):
    case OP(BUILD_TUPLE_UNPACK):
    case OP(BUILD_SET_UNPACK):
    case OP(BUILD_MAP_UNPACK):
    case OP(BUILD_MAP_UNPACK_WITH_CALL):
    case OP(BUILD_TUPLE_UNPACK_WITH_CALL): return 1;
    case OP(SETUP_LOOP):
    case OP(BREAK_LOOP):
    case OP(CONTINUE_LOOP):
        return 1;
    case OP(POP_BLOCK):
        return 1;
    case OP(SETUP_FINALLY):
        if (v->mode >= PY(6)) return 1;
        py_reason(r, p, "legacy exception block stack requires P6/P8 handler and pending-exit recovery"); return -1;
    case OP(JUMP_IF_NOT_EXC_MATCH):
    case OP(RERAISE):
        if (v->mode == PY(9)) return 1;
        py_reason(r, p, "legacy exception block stack requires P6/P8 handler and pending-exit recovery"); return -1;
    case OP(END_FINALLY):
        /* Only the exceptional six-slot path is admitted by the block-stack
         * analysis. Normal/pending-exit finally protocols remain refused. */
        if (v->mode <= PY(8)) { p->id = OP(RERAISE); p->arg = 0; return 1; }
        py_reason(r, p, "legacy exception block stack requires P6/P8 handler and pending-exit recovery"); return -1;
    case OP(SETUP_EXCEPT): p->id = OP(SETUP_FINALLY); return 1;
    case OP(IMPORT_STAR):
    case OP(LIST_TO_TUPLE): return 1;
    case OP(LOAD_CLASSDEREF): p->id = OP(LOAD_DEREF); return 1;
    case OP(STORE_ANNOTATION): return 1;
    case OP(BEGIN_FINALLY):
    case OP(CALL_FINALLY):
    case OP(POP_FINALLY):
        if (v->mode == PY(8)) return 1;
        py_reason(r, p, "legacy exception block stack requires P6/P8 handler and pending-exit recovery"); return -1;
    case OP(SETUP_WITH):
        if (v->mode >= PY(6) && v->mode <= PY(9)) return 1;
        py_reason(r, p, "legacy with cleanup requires P8 suppression/exit recovery"); return -1;
    case OP(SETUP_ASYNC_WITH): return 1; /* K70: complete cleanup proof before graph construction. */
    case OP(WITH_CLEANUP_START):
    case OP(WITH_CLEANUP_FINISH):
        if (v->mode <= PY(8)) return 1;
        py_reason(r, p, "legacy with cleanup requires P8 suppression/exit recovery"); return -1;
    case OP(YIELD_FROM):
        return 1; /* Claimed only by the suspension protocol, before dataflow. */
    default: return 0;
    }
}

/* Before 3.10 the annotation payload is a dictionary, not the later flat
 * tuple. Every key must be representable by the function signature, in source
 * evaluation order; otherwise printing would silently drop or reorder effects. */
bool py_release_annotations(py_source *s, py_expr *fn)
{
    py_code *child = s->codes + fn->code;
    py_expr *dict = fn->c, *tuple;
    size_t args = (size_t)child->view.metadata.argcount, kw = (size_t)child->view.metadata.kwonlyargcount;
    bool var = (child->view.metadata.flags & 4) != 0, vkw = (child->view.metadata.flags & 8) != 0;
    size_t parameters = args + kw + var + vkw, previous = 0;
    size_t posonly = child->view.metadata.posonlyargcount > 0 ? (size_t)child->view.metadata.posonlyargcount : 0;
    const char **names;
    if (!(child->view.metadata.flags & 1) || !dict || dict->kind != PE_DICT || !dict->count || dict->count % 2
        || dict->count / 2 > parameters + 1 || parameters > 65535 || posonly > args) return false;
    const char *code_name = py_text(s, child->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!code_name || !strcmp(code_name, "<lambda>")) return false;
    names = (const char **)xdc_arena_alloc(&s->arena, (parameters ? parameters : 1) * sizeof(*names));
    if (!names) return false;
    for (size_t j = 0; j < parameters; ++j)
    {
        xxbyte_python_object name;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, child->view.members[child->view.mode >= PY(11) ? XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES : XXBYTE_PYTHON_CODE_VARNAMES], (uint32_t)j, &name) != XXBYTE_STATUS_OK
            || !(names[j] = py_text(s, name, true))) return false;
    }
    for (size_t i = 0; i < dict->count; i += 2)
    {
        py_expr *key = dict->items[i];
        const char *text = key && key->kind == PE_CONST ? py_text(s, key->object, false) : NULL;
        size_t order = SIZE_MAX;
        if (!text) return false;
        if (!strcmp(text, "return")) order = parameters;
        else for (size_t j = 0; j < parameters; ++j)
        {
            if (!s->work) return false;
            --s->work;
            if (!strcmp(text, names[j]))
            {
                if (order != SIZE_MAX) return false;
                /* 3.8+ evaluate ordinary positional annotations before positional-only ones. */
                order = j < args ? (j >= posonly ? j - posonly : args - posonly + j)
                    : j < args + kw ? j + var : var && j == args + kw ? args : parameters - 1;
            }
        }
        if (order == SIZE_MAX || (i && order <= previous)) return false;
        previous = order;
    }
    tuple = py_new_expr(s, PE_TUPLE);
    if (!tuple) return false;
    tuple->items = dict->items;
    tuple->count = dict->count;
    fn->c = tuple;
    return true;
}

bool py_release_scope(py_source *s, py_code *c)
{
    if (c->view.mode <= PY(7) && c->exception_count && !py_legacy_handler_literals(s, c)) return false;
    uint32_t parameters = (uint32_t)c->view.metadata.argcount + (uint32_t)c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4) != 0) + ((c->view.metadata.flags & 8) != 0);
    for (uint32_t slot = parameters; slot < c->view.metadata.local_count; ++slot)
    {
        bool bound = false;
        for (size_t i = 0; i < c->norm.count; ++i)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *p = c->norm.ops + i;
            if (p->arg == slot && (p->id == OP(STORE_FAST) || p->id == OP(DELETE_FAST))) bound = true;
        }
        if (!bound)
        {
            py_reason(c->result, NULL, "metadata-only local requires dead-scope recovery");
            return false;
        }
    }
    return true;
}

bool py_release_qualname(py_source *s, py_code *c, py_expr **stack, size_t *top, xxbyte_python_object *payload)
{
    if (*top < 2 || stack[*top - 1]->kind != PE_CONST || stack[*top - 2]->kind != PE_CONST) return false;
    const char *qual = py_text(s, stack[*top - 1]->object, false);
    size_t index = py_child_index(s, stack[*top - 2]->object);
    if (index == SIZE_MAX || !qual) return false;
    py_code *child = s->codes + index;
    const char *name = py_text(s, child->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name) return false;
    if (!(child->view.metadata.flags & 1) && !strcmp(qual, name))
    {
        const char *full = py_legacy_site_qualname(s, child);
        bool builder = false;
        for (size_t i = 0; i + 2 < *top; i++) builder |= stack[i]->kind == PE_BUILD_CLASS;
        if (!builder || !full) return false;
        qual = full;
    }
    if (c->view.object == s->codes[s->root].view.object)
    {
        if (strcmp(qual, name)) return false;
    }
    else
    {
        const char *parent = c->legacy_qualname ? c->legacy_qualname : py_legacy_site_qualname(s, c);
        const char *sep = py_legacy_comp65_separator(s, c);
        size_t n = parent ? strlen(parent) : 0, m = strlen(sep);
        if (!parent || strlen(qual) != n + m + strlen(name) || strncmp(qual, parent, n)
            || strncmp(qual + n, sep, m) || strcmp(qual + n + m, name)) return false;
    }
    child->legacy_qualname = qual;
    child->qualname = qual;
    *payload = stack[*top - 1]->object;
    --*top;
    return true;
}

bool py_release_call(py_source *s, py_code *c, const py_op *p, py_expr **stack, size_t *top, py_expr **kw)
{
    if (p->raw.id == OP(CALL_FUNCTION_KW) || p->raw.id == OP(CALL_KW))
    {
        if (!*top || *kw || stack[*top - 1]->kind != PE_CONST) return false;
        *kw = stack[--*top];
    }
    size_t argc = p->id == OP(CALL_FUNCTION_EX) ? 1 + (p->raw_arg & 1) : p->arg;
    /* I14: 3.7-3.9 compile a call of an attribute with positional arguments
     * only to LOAD_METHOD/CALL_METHOD; LOAD_ATTR/CALL_FUNCTION calls a callee
     * that is not an attribute, so it never prints as one (a value graph that
     * joins an attribute into a later CALL_FUNCTION would print x.y()).
     * A decorator applies its attribute with CALL_FUNCTION 1 to the new
     * function (not a lambda) or class, as the CALL case recovers it. */
    if (c->view.mode >= PY(7) && c->view.mode <= PY(9) && p->raw.id == OP(CALL_FUNCTION) && *top > argc)
    {
        const py_expr *callee = stack[*top - argc - 1], *only = argc == 1 ? stack[*top - 1] : NULL;
        const char *name = only && only->kind == PE_FUNCTION
            ? py_text(s, s->codes[only->code].view.members[XXBYTE_PYTHON_CODE_NAME], false) : NULL;
        bool decorator = only && (only->kind == PE_CLASS || (name && strcmp(name, "<lambda>")));
        if (!decorator && callee && callee->kind == PE_ATTR && callee->creation_op < c->norm.count
            && c->norm.ops[callee->creation_op].raw.id == OP(LOAD_ATTR))
        {
            py_reason(c->result, p, "3.7-3.9 positional attribute call is not spelled LOAD_METHOD/CALL_METHOD");
            return false;
        }
    }
    if (c->view.mode < PY(10) && p->id == OP(CALL_FUNCTION_EX) && *top >= argc)
    {
        py_expr *positional = stack[*top - argc];
        xxbyte_python_object_desc d;
        if (positional->kind == PE_CONST
            && xxbyte_python_object_info(s->file, positional->object, &d) == XXBYTE_STATUS_OK
            && d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && d.count)
        {
            py_expr *tuple = py_legacy_proof_tuple(s, c, positional, p);
            if (!tuple)
            {
                py_reason(c->result, p, "legacy folded positional tuple has unproven constant slots");
                return false;
            }
            /* EX 0 needs its sole star to survive source printing. */
            if (tuple->kind == PE_TUPLE && (p->raw_arg & 1)) tuple->flags |= 2;
            stack[*top - argc] = tuple;
        }
    }
    if (c->view.mode < PY(11) && p->id == OP(CALL_FUNCTION_EX) && (p->raw_arg & 1) && *top)
    {
        py_expr *dict = stack[*top - 1];
        if (dict->kind == PE_DICT && !(dict->flags & 1))
            for (size_t i = 0; i < dict->count; i += 2)
                if (!dict->items[i])
                { py_reason(c->result, p, "ordinary mapping unpack cannot become duplicate-checking call keywords"); return false; }
    }
    if (c->view.mode < PY(11) && p->raw.id != OP(CALL_METHOD))
    {
        if (*top < argc + 1 || *top >= PY_MAX_STACK) return false;
        size_t at = *top - argc - 1;
        py_expr *null = py_new_expr(s, PE_NULL);
        if (!null) return false;
        memmove(stack + at + 1, stack + at, (*top - at) * sizeof(*stack));
        stack[at] = null;
        ++*top;
    }
    if (c->view.mode == PY(14))
    {
        if (*top < argc + 2) return false;
        size_t at = *top - argc - 2;
        py_expr *callable = stack[at];
        stack[at] = stack[at + 1];
        stack[at + 1] = callable;
    }
    return true;
}

int py_release_expr(py_source *s, py_code *c, const py_op *p, py_expr **stack, size_t *top)
{
    py_expr *e;
    if (c->class_body && p->raw.id == OP(LOAD_DEREF))
    {
        py_reason(c->result, p, "direct class cell read lacks namespace-aware source lookup provenance");
        return -1;
    }
    if (p->raw.id == OP(LOAD_CLASSDEREF) && !c->class_body)
    {
        py_reason(c->result, p, "legacy class dereference requires class-namespace provenance");
        return -1;
    }
    if (c->view.mode == PY(14)) return py314_expr(s, c, p, stack, top);
    if (p->id == OP(NOT_TAKEN)) return 1;
    if (p->id == OP(BUILD_INTERPOLATION))
    {
        if (p->raw_arg)
        {
            py_reason(c->result, p, "3.14 interpolation conversion/format spec is not recovered");
            return -1;
        }
        if (*top < 2 || stack[*top - 1]->kind != PE_CONST) return -1;
        e = py_new_expr(s, PE_INTERPOLATION);
        if (!e) return -1;
        e->b = stack[--*top];
        e->a = stack[--*top];
        e->code = (size_t)(c - s->codes);
        stack[(*top)++] = e;
        return 1;
    }
    if (p->id == OP(BUILD_TEMPLATE))
    {
        if (*top < 2 || stack[*top - 2]->kind != PE_CONST) return -1;
        e = py_new_expr(s, PE_TEMPLATE);
        if (!e) return -1;
        e->b = stack[--*top];
        e->a = stack[--*top];
        e->code = (size_t)(c - s->codes);
        stack[(*top)++] = e;
        return 1;
    }
    if (p->id == OP(LOAD_SMALL_INT))
    {
        if (*top >= PY_MAX_STACK) return -1;
        e = py_new_expr(s, PE_SMALL_INT);
        if (!e) return -1;
        e->arg = p->raw_arg;
        stack[(*top)++] = e;
        return 1;
    }
    if (p->id == OP(SET_FUNCTION_ATTRIBUTE))
    {
        if (*top < 2) return -1;
        py_expr *fn = stack[*top - 1], *value = stack[*top - 2];
        if (fn->kind != PE_FUNCTION) return -1;
        py_expr **slot = p->arg == 1 ? &fn->a : p->arg == 2 ? &fn->b : p->arg == 4 ? &fn->c : NULL;
        if (!slot || *slot) return -1;
        *slot = value;
        --*top;
        stack[*top - 1] = fn;
        return 1;
    }
    if (p->id == OP(UNARY_POSITIVE))
    {
        if (!*top || !(e = py_new_expr(s, PE_UNARY))) return -1;
        e->a = stack[*top - 1]; e->text = "+"; stack[*top - 1] = e;
        return 1;
    }
    if (p->id == OP(DUP_TOP_TWO))
    {
        if (*top < 2 || *top > PY_MAX_STACK - 2) return -1;
        stack[*top] = stack[*top - 2]; stack[*top + 1] = stack[*top - 1]; *top += 2;
        return 1;
    }
    if (p->id == OP(ROT_TWO) || p->id == OP(ROT_THREE) || p->id == OP(ROT_FOUR))
    {
        size_t n = p->id == OP(ROT_TWO) ? 2 : p->id == OP(ROT_THREE) ? 3 : 4;
        if (*top < n) return -1;
        if (py_legacy_comp65_rotation(s, c, p, stack, *top) < 0) return -1;
        e = stack[*top - 1];
        memmove(stack + *top - n + 1, stack + *top - n, (n - 1) * sizeof(*stack));
        stack[*top - n] = e;
        return 1;
    }
    bool dict = p->id == OP(BUILD_MAP_UNPACK) || p->id == OP(BUILD_MAP_UNPACK_WITH_CALL);
    bool unpack = dict || p->id == OP(BUILD_LIST_UNPACK) || p->id == OP(BUILD_TUPLE_UNPACK)
        || p->id == OP(BUILD_TUPLE_UNPACK_WITH_CALL) || p->id == OP(BUILD_SET_UNPACK);
    if (!unpack) return 0;
    size_t count = p->arg;
    if (count > *top) return -1;
    e = py_new_expr(s, dict ? PE_DICT : p->id == OP(BUILD_LIST_UNPACK) ? PE_LIST
        : p->id == OP(BUILD_SET_UNPACK) ? PE_SET : PE_TUPLE);
    if (!e || count > PY_MAX_STACK / 2 || !(e->items = py_items(s, PY_MAX_STACK))) return -1;
    e->count = count * (dict ? 2u : 1u);
    /* Keep call unpacking at the argument list. A nested tuple display would
     * recompile as BUILD_TUPLE_UNPACK and lose call-specific checking. */
    if (p->id == OP(BUILD_TUPLE_UNPACK_WITH_CALL))
    {
        if (count < 2)
        {
            py_reason(c->result, p, "legacy call tuple unpack requires multiple iterable chunks");
            return -1;
        }
        e->flags |= 2;
        e->arg = OP(BUILD_TUPLE_UNPACK_WITH_CALL);
    }
    size_t written = 0;
    for (size_t i = 0; i < count; ++i)
    {
        py_expr *item = stack[*top - count + i];
        xxbyte_python_object_desc d;
        if (!dict && c->view.mode < PY(9) && item->kind == PE_CONST
            && xxbyte_python_object_info(s->file, item->object, &d) == XXBYTE_STATUS_OK
            && d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && d.count
            && !(c->view.mode == PY(6) && i > 0))
        {
            py_expr *tuple = p->id == OP(BUILD_SET_UNPACK) ? NULL : py_legacy_proof_tuple(s, c, item, NULL);
            if (!tuple)
            {
                py_reason(c->result, p, "legacy folded unpack tuple has unproven constant slots");
                return -1;
            }
            if (tuple->kind == PE_TUPLE)
            {
                if (tuple->count > PY_MAX_STACK - written) return -1;
                for (size_t j = 0; j < tuple->count; ++j) e->items[written++] = tuple->items[j];
                continue;
            }
        }
        if (dict) { e->items[i * 2] = NULL; e->items[i * 2 + 1] = item; }
        else
        {
            py_expr *star = py_new_expr(s, PE_STAR);
            if (!star) return -1;
            if (written == PY_MAX_STACK) return -1;
            star->a = item; e->items[written++] = star;
        }
    }
    if (!dict) e->count = written;
    if (p->id == OP(BUILD_MAP_UNPACK_WITH_CALL))
    {
        size_t pc = (size_t)(p - c->norm.ops);
        if (pc + 1 >= c->norm.count || c->norm.ops[pc + 1].id != OP(CALL_FUNCTION_EX)
            || !(c->norm.ops[pc + 1].raw_arg & 1)) return -1;
        e->flags |= 1;
    }
    *top -= count;
    if (*top >= PY_MAX_STACK) return -1;
    stack[(*top)++] = e;
    (void)c;
    return 1;
}

/* Template interpolation.expression is observable at runtime. Emit a spelling
 * only when it agrees exactly with the independently recovered value expression.
 * Conversions and format specifications remain explicit refusals. */
static bool template_literal(py_source *s, xdc_writer *w, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    xdc_writer literal;
    bool ok;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_STR)
        return false;
    xdc_writer_init(&literal, w->text.limit);
    /* Reuse the literal representability/Unicode escaping contract. Only the
     * surrounding quotes are omitted; template braces are escaped once more. */
    ok = py_print_literal(s, &literal, object, depth + 1) && literal.text.size >= 2
        && literal.text.data[0] == '\'' && literal.text.data[literal.text.size - 1] == '\'';
    for (size_t i = 1; ok && i + 1 < literal.text.size; ++i)
    {
        unsigned char c = (unsigned char)literal.text.data[i];
        char out[3] = { (char)c, 0, 0 };
        if (!s->print_work || c >= 128) { ok = false; break; }
        --s->print_work;
        if (c == '{' || c == '}') out[1] = (char)c;
        ok = xdc_writer_write(w, out);
    }
    xdc_writer_free(&literal);
    return ok;
}
bool py_release_print_template(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    xxbyte_python_object_desc strings, empty;
    if (s->codes[e->code].view.mode != PY(14)) return false;
    size_t count = e->b->kind == PE_TUPLE ? e->b->count : 0;
    if (depth > 64 || count > PY_MAX_STACK || (e->b->kind != PE_TUPLE
        && (e->b->kind != PE_CONST || xxbyte_python_object_info(s->file, e->b->object, &empty) != XXBYTE_STATUS_OK
            || empty.kind != XXBYTE_PYTHON_OBJECT_TUPLE || empty.count))
        || xxbyte_python_object_info(s->file, e->a->object, &strings) != XXBYTE_STATUS_OK
        || strings.kind != XXBYTE_PYTHON_OBJECT_TUPLE || strings.count != count + 1)
        goto refused;
    if (!xdc_writer_write(w, "t'''")) goto refused;
    for (size_t i = 0; i <= count; ++i)
    {
        xxbyte_python_object part;
        const char *text;
        if (xxbyte_python_object_child(s->file, e->a->object, (uint32_t)i, &part) != XXBYTE_STATUS_OK
            || !template_literal(s, w, part, depth + 1)) goto refused;
        if (i < count)
        {
            py_expr *interpolation = e->b->items[i];
            xdc_writer expression;
            bool ok;
            if (!interpolation || interpolation->kind != PE_INTERPOLATION || !interpolation->b
                || !(text = py_text(s, interpolation->b->object, false))) goto refused;
            xdc_writer_init(&expression, w->text.limit);
            ok = py_print_expr(s, &expression, interpolation->a, depth + 1) && expression.text.data;
            const char *spelling = text;
            size_t length = strlen(text), wrappers = 0;
            while (ok && (length != expression.text.size || strncmp(spelling, expression.text.data, length)))
            {
                if (wrappers++ == 64 || length < 2 || spelling[0] != '(' || spelling[length - 1] != ')')
                { ok = false; break; }
                ++spelling;
                length -= 2;
            }
            ok = ok && xdc_writer_write(w, "{") && xdc_writer_write(w, text);
            uint32_t conversion = interpolation->arg >> 2;
            if (ok && conversion) ok = xdc_writer_write(w, conversion == 1 ? "!s" : conversion == 2 ? "!r" : "!a");
            if (ok && interpolation->c)
            {
                ok = xdc_writer_write(w, ":");
                if (interpolation->c->kind == PE_CONST)
                    ok = ok && template_literal(s, w, interpolation->c->object, depth + 1);
                else
                {
                    xdc_writer spec;
                    xdc_writer_init(&spec, w->text.limit);
                    ok = ok && py_print_expr(s, &spec, interpolation->c, depth + 1) && spec.text.size >= 3
                        && spec.text.data[0] == 'f' && spec.text.data[1] == '\'' && spec.text.data[spec.text.size - 1] == '\'';
                    size_t begin = 2, finish = spec.text.size - 1;
                    if (ok && spec.text.size >= 7 && spec.text.data[2] == '\'' && spec.text.data[3] == '\''
                        && spec.text.data[finish - 1] == '\'' && spec.text.data[finish - 2] == '\'')
                        begin = 4, finish -= 2;
                    for (size_t j = begin; ok && j < finish; ++j)
                    {
                        char ch[2] = {spec.text.data[j], 0};
                        if (!s->print_work) { ok = false; break; }
                        --s->print_work;
                        ok = xdc_writer_write(w, ch);
                    }
                    xdc_writer_free(&spec);
                }
            }
            ok = ok && xdc_writer_write(w, "}");
            xdc_writer_free(&expression);
            if (!ok) goto refused;
        }
    }
    return xdc_writer_write(w, "'''");
refused:
    py_reason(s->codes[e->code].result, NULL, "3.14 template constants/interpolation spelling or print limit is not representable");
    return false;
}
