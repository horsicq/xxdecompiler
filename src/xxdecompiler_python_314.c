/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_signature314.h"
#include "xxdecompiler_python_review314.h"
#include "xxdecompiler_python_k98.h" /* K98 */
#include "xxdecompiler_python_fold314.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

static bool name_is(py_source *s, xxbyte_python_object object, const char *name)
{
    const char *text = py_text(s, object, false);
    return text && !strcmp(text, name);
}

/* A compiler parameter scope can pass the class namespace to a generic
 * method's annotation function. Ordinary function scopes cannot. */
bool py314_class_namespace(py_source *s, const py_code *c, uint32_t slot)
{
    for (unsigned depth = 0; depth < 64; depth++)
    {
        if (!s->work || !c->locals || !c->kinds || slot >= c->view.metadata.fast_count
            || !(c->kinds[slot] & 128u) || !name_is(s, c->locals[slot], "__classdict__")
            || c->parent >= s->count) return false;
        --s->work;
        c = s->codes + c->parent;
        if (c->class_body) return c->class_dict_slot != 0;
        if (!c->type_scope && !c->type_class) return false;
        if (!c->locals || !c->kinds) return false;
        for (slot = 0; slot < c->view.metadata.fast_count; slot++)
        {
            if (!s->work) return false;
            --s->work;
            if ((c->kinds[slot] & 128u) && name_is(s, c->locals[slot], "__classdict__")) break;
        }
    }
    return false;
}

/* The 3.14 row shares canonical operations with 3.13. Borrowing is a
 * reference-lifetime fact; the raw instruction remains available to flow. */
int py314_map(const xxbyte_python_code_view *v, py_op *p, xxdecompiler_unit_code_result *r)
{
    if (v->mode != PY(14)) return 0;
    switch (p->id)
    {
    case OP(LOAD_FAST_BORROW): p->id = OP(LOAD_FAST); return 1;
    case OP(LOAD_FAST_BORROW_LOAD_FAST_BORROW):
    case OP(LOAD_FAST_LOAD_FAST):
    case OP(STORE_FAST_LOAD_FAST):
    case OP(STORE_FAST_STORE_FAST):
        p->id = p->raw.id == OP(STORE_FAST_LOAD_FAST) || p->raw.id == OP(STORE_FAST_STORE_FAST)
            ? OP(STORE_FAST) : OP(LOAD_FAST);
        p->arg = p->raw_arg >> 4;
        p->flags |= PY_RELEASE_SPLIT;
        return 1;
    case OP(LOAD_SMALL_INT):
        if (p->raw_arg > 255) { py_reason(r, p, "3.14 small integer outside compiler range"); return -1; }
        return 1;
    case OP(NOT_TAKEN): case OP(BUILD_TEMPLATE): case OP(BUILD_INTERPOLATION): return 1;
    case OP(BINARY_OP):
        if (p->raw_arg == 26) p->id = OP(BINARY_SUBSCR);
        return 1;
    case OP(POP_ITER): p->id = OP(POP_TOP); return 1;
    case OP(LOAD_COMMON_CONSTANT):
        if (!p->raw_arg) { p->id = OP(LOAD_ASSERTION_ERROR); return 1; }
        if (p->raw_arg >= 1 && p->raw_arg <= 4) return 1; /* 2-4: py314_fast_paths proves the protocol */
        py_reason(r, p, "3.14 common constant requires a proven compiler protocol"); return -1;
    case OP(LOAD_SPECIAL): return 1; /* py314_fold_with accepts only the with acquisition */
    default: return 0;
    }
}

/* PEP 695 method scopes capture the compiler-generated class dictionary
 * cell even when their annotations only use the method's own parameters. */
int py_classdict_expr(py_source *s, py_code *c, const py_op *p, py_expr **stack, size_t *top)
{
    if (!c->class_body || c->view.mode < PY(12) || c->view.mode > PY(14)) return 0;
    size_t pc = (size_t)(p - c->norm.ops);
    py_expr *e;
    if (p->id == OP(LOAD_LOCALS) && pc + 1 < c->norm.count)
    {
        const py_op *next = c->norm.ops + pc + 1;
        if (next->id != OP(STORE_DEREF) || next->arg >= c->view.metadata.fast_count || c->class_dict_slot
            || !(c->kinds[next->arg] & 64) || !name_is(s, c->locals[next->arg], "__classdict__")
            || !(e = py_new_expr(s, PE_CLASSDICT)) || *top >= PY_MAX_STACK) return -1;
        c->class_dict_slot = next->arg + 1;
        stack[(*top)++] = e;
        return 1;
    }
    if (p->id == OP(STORE_DEREF) && p->arg + 1 == c->class_dict_slot)
    {
        if (!*top || stack[*top - 1]->kind != PE_CLASSDICT) return -1;
        --*top;
        return 1;
    }
    if (p->id == OP(STORE_NAME) && c->class_dict_slot && *top
        && stack[*top - 1]->kind == PE_CLOSURE && !strcmp(stack[*top - 1]->text, "__classdict__"))
    {
        xxbyte_python_object name;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], p->arg, &name) != XXBYTE_STATUS_OK
            || !name_is(s, name, "__classdictcell__")) return -1;
        --*top;
        return 1;
    }
    return 0;
}

int py314_expr(py_source *s, py_code *c, const py_op *p, py_expr **stack, size_t *top)
{
    py_expr *e;
    if (c->view.mode != PY(14)) return 0;
    size_t pc = (size_t)(p - c->norm.ops);
    if (p->id == OP(PUSH_NULL) && pc + 1 < c->norm.count && c->norm.ops[pc + 1].id == OP(CALL_FUNCTION_EX))
    {
        if (*top >= PY_MAX_STACK || !(e = py_new_expr(s, PE_NULL))) return -1;
        stack[(*top)++] = e;
        return 1;
    }
    int cell = py_classdict_expr(s, c, p, stack, top);
    if (cell) return cell;
    if (p->id == OP(LOAD_DEREF) && p->arg < c->view.metadata.fast_count && pc + 1 < c->norm.count
        && (c->norm.ops[pc + 1].id == OP(LOAD_FROM_DICT_OR_GLOBALS) || c->norm.ops[pc + 1].id == OP(LOAD_FROM_DICT_OR_DEREF))
        && name_is(s, c->locals[p->arg], "__classdict__"))
    {
        /* A same-named ordinary closure cell is not a class namespace. */
        if (!name_is(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], "__annotate__")
            || !py314_class_namespace(s, c, p->arg))
        {
            py_reason(c->result, p, "3.14 dictionary lookup lacks an annotation-owned class namespace");
            return -1;
        }
        if (*top >= PY_MAX_STACK || !(e = py_new_expr(s, PE_CLASSDICT))) return -1;
        stack[(*top)++] = e;
        return 1;
    }
    if ((p->id == OP(LOAD_FROM_DICT_OR_GLOBALS) || p->id == OP(LOAD_FROM_DICT_OR_DEREF))
        && *top && stack[*top - 1]->kind == PE_CLASSDICT)
    {
        e = py_name(s, c, p->id == OP(LOAD_FROM_DICT_OR_GLOBALS) ? XXBYTE_PYTHON_CODE_NAMES
            : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, p->arg);
        if (!e) return -1;
        stack[*top - 1] = e;
        return 1;
    }
    if (p->id == OP(LOAD_SMALL_INT))
    {
        if (*top >= PY_MAX_STACK) return -1;
        e = py314_fold_small(s, c, (uint32_t)pc, p->raw_arg);
        if (!e && c->result->reason[0]) return -1;
        if (!e && !(e = py_new_expr(s, PE_SMALL_INT))) return -1;
        if (e->kind == PE_SMALL_INT) e->arg = p->raw_arg;
        stack[(*top)++] = e;
        return 1;
    }
    if (p->id == OP(BUILD_INTERPOLATION))
    {
        size_t spec = p->raw_arg & 1u;
        if (p->raw_arg > 15 || !(p->raw_arg & 2u) || *top < 2 + spec || stack[*top - 1 - spec]->kind != PE_CONST
            || !(e = py_new_expr(s, PE_INTERPOLATION))) return -1;
        e->arg = p->raw_arg;
        if (spec) e->c = stack[--*top];
        e->b = stack[--*top];
        e->a = stack[--*top];
        e->code = (size_t)(c - s->codes);
        stack[(*top)++] = e;
        return 1;
    }
    if (p->id == OP(BUILD_TEMPLATE))
    {
        if (*top < 2 || stack[*top - 2]->kind != PE_CONST || !(e = py_new_expr(s, PE_TEMPLATE))) return -1;
        e->b = stack[--*top];
        e->a = stack[--*top];
        e->code = (size_t)(c - s->codes);
        stack[(*top)++] = e;
        return 1;
    }
    return 0;
}

/* Slice constants have no standalone literal. Only subscription context
 * supplies the syntax that compiles back to a slice constant in 3.14. */
static int py314_slice_object(py_source *s, xdc_writer *w, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return -1;
    if (d.kind != XXBYTE_PYTHON_OBJECT_SLICE) return 0;
    if (d.count != 3) return -1;
    for (uint32_t i = 0; i < 3; ++i)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, child, &d) != XXBYTE_STATUS_OK) return -1;
        if (i && (i == 1 || d.kind != XXBYTE_PYTHON_OBJECT_NONE) && !xdc_writer_write(w, ":")) return -1;
        if (d.kind != XXBYTE_PYTHON_OBJECT_NONE && !py_print_literal(s, w, child, depth + 1)) return -1;
    }
    return 1;
}
int py314_slice(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (!e || e->kind != PE_CONST || xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return 0;
    if (s->codes[s->current_code].view.mode != PY(14) || depth > 64) return 0;
    if (d.kind == XXBYTE_PYTHON_OBJECT_SLICE) return py314_slice_object(s, w, e->object, depth);
    if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE)
    {
        /* Only a tuple containing a slice needs subscript syntax. Keep
         * ordinary tuples on the existing literal path. */
        uint32_t count = d.count;
        bool has_slice = false;
        for (uint32_t i = 0; i < count; ++i)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(s->file, e->object, i, &child) != XXBYTE_STATUS_OK) return -1;
            if (xxbyte_python_object_info(s->file, child, &d) != XXBYTE_STATUS_OK) return -1;
            if (d.kind == XXBYTE_PYTHON_OBJECT_SLICE)
            {
                has_slice = true;
                break;
            }
        }
        if (!has_slice) return 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(s->file, e->object, i, &child) != XXBYTE_STATUS_OK) return -1;
            if (i && !xdc_writer_write(w, ", ")) return -1;
            int slice = py314_slice_object(s, w, child, depth + 1);
            if (slice < 0 || (!slice && !py_print_literal(s, w, child, depth + 1))) return -1;
        }
        if (count == 1 && !xdc_writer_write(w, ",")) return -1;
        return 1;
    }
    return 0;
}

/* PEP 649/749: the format guard is compiler machinery, not user source.
 * Recover only a fully proven annotation dictionary, then let the compiler
 * recreate the guard, constant slots and annotation function at its real site. */
/* 3.14 wraps type-alias, type-parameter bound, constraint and default
 * annotation scopes in the same format-guarded helper as deferred
 * annotations, with the private argument spelled ".format". Recover only the
 * returned expression and validate its tables and borrowed loads. */
int py314_type_scope_expression(py_source *s, py_code *c, size_t index, unsigned depth)
{
    if (c->view.mode != PY(14) || c->class_body || c->exception_count || c->view.exception_table_size
        || !c->locals || !c->kinds || !c->view.metadata.fast_count) return 0;
    const char *local0 = py_text(s, c->locals[0], false);
    if (!local0 || strcmp(local0, ".format")) return 0;
    if (c->view.metadata.fast_count != 1 + c->view.metadata.free_count || c->norm.count > 32768) return 0;
    if (c->view.metadata.argcount != 1 || c->view.metadata.posonlyargcount != 1
        || c->view.metadata.kwonlyargcount || c->view.metadata.local_count != 1
        || c->view.metadata.cell_count || c->view.metadata.free_count > 64
        || c->kinds[0] != 0x22)
    {
        py_reason(c->result, NULL, "3.14 type annotation scope signature is not proven");
        return -1;
    }
    for (uint32_t j = 1; j < c->view.metadata.fast_count; j++)
        if (c->kinds[j] != 128)
        {
            py_reason(c->result, NULL, "3.14 type annotation scope free variables are not proven");
            return -1;
        }
    if ((c->view.metadata.flags & 3u) != 3u
        || (c->view.metadata.flags & ~(3u | 0x10u | 0x1fe0000u)))
    {
        py_reason(c->result, NULL, "3.14 type annotation helper flags are not proven");
        return -1;
    }
    xxbyte_python_object zero;
    xxbyte_python_object_desc zd;
    if (!c->view.metadata.const_count
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &zero) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, zero, &zd) != XXBYTE_STATUS_OK
        || (zd.kind != XXBYTE_PYTHON_OBJECT_INT && zd.kind != XXBYTE_PYTHON_OBJECT_LONG)
        || !(zd.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || zd.int64_value != 2)
    {
        py_reason(c->result, NULL, "3.14 type annotation guard constant is not proven");
        return -1;
    }
    if (!py_input_proof(s, c)) return -1;
    const py_op *ops = c->norm.ops;
    uint32_t pc = 0;
    if (c->view.metadata.free_count)
    {
        if (!c->norm.count || ops[0].id != OP(COPY_FREE_VARS) || ops[0].arg != c->view.metadata.free_count)
        {
            py_reason(c->result, NULL, "3.14 type annotation scope prologue is not proven");
            return -1;
        }
        ++pc;
    }
    if (pc >= c->norm.count || ops[pc].id != OP(RESUME) || ops[pc].arg)
    {
        py_reason(c->result, NULL, "3.14 type annotation scope prologue is not proven");
        return -1;
    }
    ++pc;
    if (c->norm.count - pc < 7)
    {
        py_reason(c->result, NULL, "3.14 type annotation scope body is too short");
        return -1;
    }
    const py_op *g = ops + pc;
    if (g[0].id != OP(LOAD_FAST) || g[0].arg || g[1].id != OP(LOAD_SMALL_INT) || g[1].raw_arg != 2
        || g[2].id != OP(COMPARE_OP) || g[2].raw_arg != 132 || g[3].id != OP(POP_JUMP_IF_FALSE)
        || g[3].target != pc + 6 || g[4].offset != g[3].offset + g[3].raw.size + 2
        || g[4].id != OP(LOAD_COMMON_CONSTANT) || g[4].raw_arg != 1
        || g[5].id != OP(RAISE_VARARGS) || g[5].arg != 1)
    {
        py_reason(c->result, NULL, "3.14 type annotation format guard is not proven");
        return -1;
    }
    for (uint32_t j = pc + 6; j < (uint32_t)c->norm.count; j++)
    {
        if (!s->work)
        {
            py_reason(c->result, NULL, "source node/allocation/work limit");
            return -1;
        }
        --s->work;
        const py_op *p = ops + j;
        if (p->id == OP(LOAD_FAST) || p->id == OP(LOAD_FAST_CHECK)
            || p->id == OP(STORE_FAST) || p->id == OP(DELETE_FAST) || p->id == OP(LOAD_FAST_AND_CLEAR)
            || (p->id == OP(LOAD_DEREF) && !p->arg)
            || (j + 1 < c->norm.count && (p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP))))
        {
            py_reason(c->result, p, "3.14 type annotation expression uses unmodelled locals or control flow");
            return -1;
        }
    }
    py_code body = *c;
    xxdecompiler_unit_code_result diagnostic = {0};
    body.result = &diagnostic;
    body.first = body.last = NULL;
    body.return_value = NULL;
    body.seen_return = false;
    body.state = 1;
    body.owners = (uint32_t *)xdc_arena_alloc(&s->arena, body.norm.count * sizeof(uint32_t));
    body.edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, body.norm.count * sizeof(py_edge_annotation));
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!body.owners || !body.edges || !stack) { py_reason(c->result, NULL, "source node/allocation/work limit"); return -1; }
    memset(body.owners, 0, body.norm.count * sizeof(uint32_t));
    memset(body.edges, 0, body.norm.count * sizeof(py_edge_annotation));
    for (uint32_t i = 0; i < pc + 6; i++) body.owners[i] = PY_NO_INDEX;
    if (!py_recover_range(s, &body, index, pc + 6, (uint32_t)body.norm.count, stack, &top, NULL, depth + 1)
        || top || !body.seen_return || !body.return_value || !body.first || body.first != body.last
        || body.first->kind != PS_RETURN || body.first->next || body.first->a != body.return_value)
    {
        py_reason(c->result, NULL, "3.14 type annotation expression is not recoverable");
        return -1;
    }
    for (uint32_t i = pc + 6; i < (uint32_t)body.norm.count; i++)
        if (!body.owners[i])
        {
            py_reason(c->result, NULL, "3.14 type annotation expression has unclaimed operations");
            return -1;
        }
    body.annotation_owner = c->parent < s->count ? c->parent + 1 : index + 1;
    if (!py_scope_order(s, &body))
    {
        py_reason(c->result, NULL, "3.14 type annotation scope table order is not proven");
        return -1;
    }
    if (!py314_borrow_check(s, &body, false))
    {
        py_reason(c->result, NULL, "3.14 type annotation scope borrow flags are not proven");
        return -1;
    }
    c->owners = body.owners;
    c->edges = body.edges;
    c->first = body.first;
    c->last = body.last;
    c->return_value = body.return_value;
    c->seen_return = true;
    c->annotation_owner = body.annotation_owner;
    c->state = 2;
    if (c->release314) c->release314->function_signature = true;
    return 1;
}
bool py314_annotations(py_source *s, py_expr *fn, py_expr *value, unsigned depth)
{
    if (!fn || !value || value->kind != PE_FUNCTION || fn->kind != PE_FUNCTION || fn->c
        || value->code >= s->count || fn->code >= s->count || depth > 64) return false;
    py_code *ann = s->codes + value->code;
    if (!py314_annotation_input(s, ann) || !py314_review_annotation_constants(s, ann)) return false;
    const char *name = py_text(s, ann->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (ann->view.mode != PY(14) || !name || strcmp(name, "__annotate__") || ann->exception_count
        || ann->view.metadata.argcount != 1 || ann->view.metadata.kwonlyargcount
        || ann->view.metadata.flags & (4u | 8u | 32u | 128u | 512u)
        || !ann->block_at || !ann->norm.count) return false;
    /* This is a compiler helper in exactly the target function's lexical
     * context. It has no docstring, method, generator or NOFREE flag. */
    uint32_t expected_flags = 3u | (s->codes[fn->code].view.metadata.flags & 0x10u)
        | (s->codes[s->root].view.metadata.flags & 0x1fe0000u);
    if (ann->view.metadata.flags != expected_flags
        || ann->parent != s->codes[fn->code].parent
        || !ann->kinds || !ann->view.metadata.fast_count || (ann->kinds[0] & 64u))
    {
        s->annotation_protocol_invalid = true;
        py_reason(s->codes[s->root].result, NULL, "3.14 annotation helper interface cannot be recreated at the emitted creation site");
        return false;
    }
    xxbyte_python_object guard_constant;
    xxbyte_python_object_desc guard_value;
    if ((ann->view.metadata.flags & 3u) != 3u || !ann->locals || !name_is(s, ann->locals[0], "format")
        || xxbyte_python_object_child(s->file, ann->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &guard_constant) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, guard_constant, &guard_value) != XXBYTE_STATUS_OK
        || guard_value.kind != XXBYTE_PYTHON_OBJECT_INT || guard_value.int64_value != 2) return false;
    size_t start = 0;
    while (start < ann->norm.count && (ann->norm.ops[start].id == OP(RESUME)
        || ann->norm.ops[start].id == OP(COPY_FREE_VARS))) ++start;
    if (ann->norm.count - start < 7) return false;
    const py_op *g = ann->norm.ops + start;
    if (g[0].id != OP(LOAD_FAST) || g[0].arg || g[1].id != OP(LOAD_SMALL_INT) || g[1].arg != 2
        || g[2].id != OP(COMPARE_OP) || g[2].raw_arg != 132 || g[3].id != OP(POP_JUMP_IF_FALSE)
        || g[3].target != start + 6 || g[4].id != OP(LOAD_COMMON_CONSTANT) || g[4].arg != 1
        || g[5].id != OP(RAISE_VARARGS) || g[5].arg != 1) return false;
    /* The private format parameter has no spelling in annotation expressions.
     * The compiler creates no other fast locals for this protocol. */
    if (ann->view.metadata.local_count != 1) return false;
    for (size_t i = start + 6; i < ann->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *op = ann->norm.ops + i;
        if (op->id == OP(LOAD_FAST) || op->id == OP(LOAD_FAST_CHECK)
            || op->id == OP(STORE_FAST) || op->id == OP(DELETE_FAST))
        {
            py_reason(ann->result, op, "3.14 annotation expression uses its private format local");
            return false;
        }
    }
    py_code body = *ann;
    body.annotation_owner = fn->code + 1;
    xxdecompiler_unit_code_result diagnostic = {0};
    body.result = &diagnostic;
    body.first = body.last = NULL;
    body.return_value = NULL;
    body.seen_return = false;
    body.owners = (uint32_t *)xdc_arena_alloc(&s->arena, body.norm.count * sizeof(uint32_t));
    body.edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, body.norm.count * sizeof(py_edge_annotation));
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!body.owners || !body.edges || !stack) return false;
    memset(body.owners, 0, body.norm.count * sizeof(uint32_t));
    memset(body.edges, 0, body.norm.count * sizeof(py_edge_annotation));
    for (size_t i = 0; i < start + 6; ++i) body.owners[i] = PY_NO_INDEX;
    if (!py_recover_range(s, &body, value->code, (uint32_t)start + 6, (uint32_t)body.norm.count,
            stack, &top, NULL, depth + 1) || top || !body.first || body.first->next
        || body.first->kind != PS_RETURN || !body.first->a || body.first->a->kind != PE_DICT) return false;
    for (size_t i = start + 6; i < body.norm.count; ++i) if (!body.owners[i]) return false;
    if (!py_scope_order(s, &body))
    {
        ann->result->reason[0] = 0;
        py_reason(ann->result, NULL, "3.14 annotation scope table order is not proven");
        return false;
    }
    if (!py314_borrow_check(s, &body, false))
    {
        ann->result->reason[0] = 0;
        py_reason(ann->result, NULL, "3.14 annotation borrow flags are not proven");
        return false;
    }
    for (size_t i = 1; i < body.first->a->count; i += 2)
    {
        py_expr *annotation = py_new_expr(s, PE_ANNOTATION);
        if (!annotation) return false;
        annotation->a = body.first->a->items[i];
        annotation->code = value->code;
        body.first->a->items[i] = annotation;
    }
    fn->c = body.first->a;
    fn->deferred_annotations = value;
    if (!py_release_annotations(s, fn)) { fn->c = NULL; fn->deferred_annotations = NULL; return false; }
    ann->owners = body.owners;
    ann->edges = body.edges;
    ann->first = body.first;
    ann->last = body.last;
    ann->state = 2;
    ann->annotation_owner = fn->code + 1;
    if (ann->release314) ann->release314->function_signature = true;
    return true;
}

bool py314_except_type(py_source *s, xdc_writer *w, py_expr *e, bool binding, unsigned depth)
{
    if (s->current_code >= s->count || s->codes[s->current_code].view.mode != PY(14) || binding || e->kind != PE_TUPLE || e->count < 2)
        return py_print_expr(s, w, e, depth);
    if (depth > 64 || e->count > PY_MAX_STACK) return false;
    for (size_t i = 0; i < e->count; ++i)
        if ((i && !xdc_writer_write(w, ", ")) || !py_print_expr(s, w, e->items[i], depth + 1)) return false;
    return true;
}

uint32_t py314_small_index(py_source *s, py_code *c, uint32_t value)
{
    if (value > 255) return UINT32_MAX;
    if (!c->small_constants)
    {
        c->small_constants = (uint32_t *)xdc_arena_alloc(&s->arena, 256 * sizeof(uint32_t));
        if (!c->small_constants) { py_reason(c->result, NULL, "3.14 small constant allocation limit"); return UINT32_MAX; }
        memset(c->small_constants, 0, 256 * sizeof(uint32_t));
        for (uint32_t i = 0; i < c->view.metadata.const_count; ++i)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!s->work) { py_reason(c->result, NULL, "3.14 small constant work limit"); return UINT32_MAX; }
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return UINT32_MAX;
            if ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
                && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value >= 0 && d.int64_value <= 255)
                c->small_constants[d.int64_value] = i + 1;
        }
    }
    return c->small_constants[value] ? c->small_constants[value] - 1 : UINT32_MAX;
}

/* A printed literal that the 3.14 flow-graph optimizer folds is appended after
 * the code generator's constants: constant tuples and sets, negated numbers
 * and complex sums. Positive literals are allocated in source order; a late
 * positive number came from operator history and is never accepted here. */
static bool negative(py_source *s, xxbyte_python_object object, const xxbyte_python_object_desc *d)
{
    (void)s;
    (void)object;
    if (d->kind == XXBYTE_PYTHON_OBJECT_FLOAT) return (d->real_bits >> 63) != 0 && d->real == d->real;
    if (d->kind != XXBYTE_PYTHON_OBJECT_INT && d->kind != XXBYTE_PYTHON_OBJECT_LONG) return false;
    if (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) return d->int64_value < 0;
    return (d->flags & XXBYTE_PYTHON_OBJECT_NEGATIVE) != 0;
}

bool py314_late_constant(py_source *s, py_code *c, uint32_t slot)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (slot >= c->view.metadata.const_count
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET && d.kind != XXBYTE_PYTHON_OBJECT_COMPLEX
        && !negative(s, object, &d)) return false;
    if (!c->late_constants)
    {
        c->late_constants = (uint8_t *)xdc_arena_alloc(&s->arena, c->view.metadata.const_count);
        if (!c->late_constants) return false;
        memset(c->late_constants, 0, c->view.metadata.const_count);
    }
    c->late_constants[slot] = 1;
    return true;
}

/* The code generator adds the operand of a folded negation in source order.
 * Returns its pool slot, or UINT32_MAX when the pool does not retain it. */
uint32_t py314_negation_operand(py_source *s, py_code *c, xxbyte_python_object object)
{
    xxbyte_python_object_desc d, x;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || !negative(s, object, &d)) return UINT32_MAX;
    if (d.kind == XXBYTE_PYTHON_OBJECT_LONG && !(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)) return UINT32_MAX - 1;
    if (d.kind != XXBYTE_PYTHON_OBJECT_FLOAT && d.int64_value == INT64_MIN) return UINT32_MAX - 1;
    for (uint32_t i = 0; i < c->view.metadata.const_count; ++i)
    {
        xxbyte_python_object candidate;
        if (!s->work) return UINT32_MAX - 1;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &candidate) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, candidate, &x) != XXBYTE_STATUS_OK) return UINT32_MAX - 1;
        if (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT ? x.kind == XXBYTE_PYTHON_OBJECT_FLOAT && x.real_bits == (d.real_bits ^ (1ull << 63))
            : (x.kind == XXBYTE_PYTHON_OBJECT_INT || x.kind == XXBYTE_PYTHON_OBJECT_LONG)
                && (x.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && x.int64_value == -d.int64_value) return i;
    }
    return UINT32_MAX;
}

/* A leading negative set member can leave its positive operand at
 * slot zero. Scope order still has to generate that operand first. */
bool py314_set_negation_zero(py_source *s, py_code *c, size_t i, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    if (i + 1 >= c->norm.count || (c->norm.ops[i + 1].id != OP(SET_UPDATE)
        && c->norm.ops[i + 1].id != OP(CONTAINS_OP) && c->norm.ops[i + 1].id != OP(GET_ITER))
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET) return false;
    for (uint32_t j = 0; j < d.count; ++j)
    {
        xxbyte_python_object child;
        if (!s->work || xxbyte_python_object_child(s->file, object, j, &child) != XXBYTE_STATUS_OK) return false;
        --s->work;
        /* A tuple member starts with the operand of its first leaf. */
        for (unsigned depth = 0; ; ++depth)
        {
            xxbyte_python_object_desc item;
            if (depth > 64 || !s->work || xxbyte_python_object_info(s->file, child, &item) != XXBYTE_STATUS_OK) return false;
            --s->work;
            if (item.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !item.count) break;
            if (xxbyte_python_object_child(s->file, child, 0, &child) != XXBYTE_STATUS_OK) return false;
        }
        if (py314_negation_operand(s, c, child) == 0) return true;
    }
    return false;
}

bool py314_negative(py_source *s, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    return xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && negative(s, object, &d);
}

/* Value identity of a pool constant: equal type and value, as the
 * compiler's constant cache merges them. Containers compare elementwise. */
bool py314_same_value(py_source *s, xxbyte_python_object a, xxbyte_python_object b, unsigned depth)
{
    xxbyte_python_object_desc x, y;
    if (a == b) return true;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK)
        return false;
    bool xi = x.kind == XXBYTE_PYTHON_OBJECT_INT || x.kind == XXBYTE_PYTHON_OBJECT_LONG;
    bool yi = y.kind == XXBYTE_PYTHON_OBJECT_INT || y.kind == XXBYTE_PYTHON_OBJECT_LONG;
    if (xi || yi)
    {
        if (!xi || !yi) return false;
        if ((x.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && (y.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)) return x.int64_value == y.int64_value;
        if ((x.flags ^ y.flags) & (XXBYTE_PYTHON_OBJECT_HAS_INT64 | XXBYTE_PYTHON_OBJECT_NEGATIVE)) return false;
        uint16_t dx[64], dy[64];
        size_t nx = 0, ny = 0;
        int sx = 0, sy = 0;
        if (xxbyte_python_long_digits(s->file, a, 0, dx, 64, &nx, &sx) != XXBYTE_STATUS_OK
            || xxbyte_python_long_digits(s->file, b, 0, dy, 64, &ny, &sy) != XXBYTE_STATUS_OK || nx > 64 || nx != ny || sx != sy) return false;
        return !memcmp(dx, dy, nx * sizeof(uint16_t));
    }
    if (x.kind != y.kind) return false;
    switch (x.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS: return true;
    case XXBYTE_PYTHON_OBJECT_FLOAT: return (x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && x.real_bits == y.real_bits;
    case XXBYTE_PYTHON_OBJECT_COMPLEX:
        return (x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && x.real_bits == y.real_bits && x.imag_bits == y.imag_bits;
    case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        const uint8_t *p, *q;
        if (x.count != y.count) return false;
        if (!x.count) return true;
        return xxbyte_python_string_bytes(s->file, a, 0, x.count, &p) == XXBYTE_STATUS_OK
            && xxbyte_python_string_bytes(s->file, b, 0, y.count, &q) == XXBYTE_STATUS_OK && !memcmp(p, q, x.count);
    }
    case XXBYTE_PYTHON_OBJECT_TUPLE: case XXBYTE_PYTHON_OBJECT_FROZENSET:
        if (x.count != y.count) return false;
        for (uint32_t i = 0; i < x.count; i++)
        {
            xxbyte_python_object p, q;
            if (xxbyte_python_object_child(s->file, a, i, &p) != XXBYTE_STATUS_OK || xxbyte_python_object_child(s->file, b, i, &q) != XXBYTE_STATUS_OK
                || !py314_same_value(s, p, q, depth + 1)) return false;
        }
        return true;
    default: return false;
    }
}

/* Pool slot holding this value; UINT32_MAX when absent, UINT32_MAX - 1 on a
 * malformed pool or exhausted work. */
uint32_t py314_pool_find(py_source *s, py_code *c, xxbyte_python_object object)
{
    uint32_t k98 = py_k98_pool_find(s, c, object); /* K98: indexed lookup, same first slot */
    if (k98 != UINT32_MAX - 2) return k98;
    for (uint32_t i = 0; i < c->view.metadata.const_count; ++i)
    {
        xxbyte_python_object candidate;
        if (!s->work) return UINT32_MAX - 1;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &candidate) != XXBYTE_STATUS_OK)
            return UINT32_MAX - 1;
        if (py314_same_value(s, candidate, object, 0)) return i;
    }
    return UINT32_MAX;
}

bool py314_none_slot(py_source *s, py_code *c, uint32_t slot)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return slot < c->view.metadata.const_count
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}

/* Marshal writes a shared constant either as a reference or as a copy; a
 * folded container covers its parts by value. */
bool py314_contains_value(py_source *s, xxbyte_python_object root, xxbyte_python_object wanted, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (py314_same_value(s, root, wanted, 0)) return true;
    if (xxbyte_python_object_info(s->file, root, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET && d.kind != XXBYTE_PYTHON_OBJECT_SLICE))
        return false;
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, root, i, &child) == XXBYTE_STATUS_OK && py314_contains_value(s, child, wanted, depth + 1))
            return true;
    }
    return false;
}
