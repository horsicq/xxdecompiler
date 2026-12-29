/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Module annotation markers and the deferred dictionary are one protocol.
 * Nothing is removed until the complete pair passes shared input admission. */
#include "xxdecompiler_python_module314.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_history.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define MAX_ENTRIES 256u

typedef struct module_entry
{
    uint32_t marker;
    const char *name;
    py_expr *value;
} module_entry;
struct py314_module_annotations
{
    size_t child, count;
    uint32_t prologue, end, constant_slot, none_slot;
    module_entry *entries;
};
static bool refuse(py_code *c, const char *why)
{
    py_reason(c->result, NULL, why);
    return false;
}
static bool text_is(py_source *s, xxbyte_python_object object, const char *text)
{
    const char *v = py_text(s, object, false);
    return v && !strcmp(v, text);
}
static bool name_is(py_source *s, const py_code *c, uint32_t slot, const char *text)
{
    xxbyte_python_object object;
    return slot < c->view.metadata.name_count
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], slot, &object) == XXBYTE_STATUS_OK
        && text_is(s, object, text);
}
static bool get_const(py_source *s, const py_code *c, uint32_t slot, xxbyte_python_object *object)
{
    return slot < c->view.metadata.const_count
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, object) == XXBYTE_STATUS_OK;
}
static bool scalar(py_source *s, const py_code *c, uint32_t slot, xxbyte_python_object_kind kind, int64_t value)
{
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    return get_const(s, c, slot, &o) && xxbyte_python_object_info(s->file, o, &d) == XXBYTE_STATUS_OK
        && d.kind == kind && (kind == XXBYTE_PYTHON_OBJECT_NONE || ((d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value == value));
}
/* No branch or exception edge may enter an erased sequence's interior.
 * Marker starts can be control-flow joins; all operations then remain at the
 * enclosing suite's stack base, as checked by the recovery hook below. */
static bool indivisible(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    for (size_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        if ((c->norm.ops[i].flags & PY_JUMP) && c->norm.ops[i].target > first && c->norm.ops[i].target < end) return false;
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if ((e->first > first && e->first < end) || (e->end > first && e->end < end)
            || (e->target > first && e->target < end)) return false;
    }
    for (uint32_t i = first; i < end; i++)
    {
        const py_op *p = c->norm.ops + i;
        if (p->flags & (PY_JUMP | PY_COND | PY_RELEASE_SPLIT | PY_GEN_SKIP | PY_LEGACY_DEAD)) return false;
        if (i + 1 < end && p->offset + p->raw.size != c->norm.ops[i + 1].offset) return false;
    }
    return true;
}
static bool value_op(const py_op *p)
{
    if (p->flags & (PY_JUMP | PY_COND | PY_INPLACE | PY_RELEASE_SPLIT | PY_METHOD)) return false;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(LOAD_GLOBAL): case OP(LOAD_ATTR):
    case OP(BINARY_SUBSCR): case OP(BINARY_OP): case OP(BUILD_TUPLE): case OP(BUILD_LIST):
    case OP(PUSH_NULL): case OP(CALL): case OP(CALL_KW):
        return true;
    default: return false;
    }
}
/* Guard, conditional entry, expression and store are checked separately so
 * a malformed guard cannot be hidden by expression recovery. */
static bool dictionary(py_source *s, py_code *owner, size_t index, struct py314_module_annotations *m, unsigned depth)
{
    py_code *ann = s->codes + index;
    const py_op *ops = ann->norm.ops;
    if (!py_input_proof(s, ann)) return refuse(owner, "3.14 module annotation input proof refused recovery");
    if (ann->view.mode != XXBYTE_PYTHON_MODE(3, 14) || ann->result->reason[0] || ann->exception_count
        || !text_is(s, ann->view.members[XXBYTE_PYTHON_CODE_NAME], "__annotate__")
        || !text_is(s, ann->view.members[XXBYTE_PYTHON_CODE_QUALNAME], "__annotate__")
        || ann->view.metadata.flags != 3 || ann->view.metadata.argcount != 1 || ann->view.metadata.posonlyargcount != 1
        || ann->view.metadata.kwonlyargcount || ann->view.metadata.fast_count != 1 || ann->view.metadata.free_count
        || ann->view.metadata.cell_count || ann->kinds[0] != 0x22 || !text_is(s, ann->locals[0], "format")
        || ann->norm.count < 17 || ops[0].id != OP(RESUME) || ops[0].arg)
        return refuse(owner, "3.14 module __annotate__ signature is not proven");
    const py_op *g = ops + 1;
    if (g[0].id != OP(LOAD_FAST) || g[0].raw.id != OP(LOAD_FAST_BORROW) || g[0].arg
        || g[1].id != OP(LOAD_SMALL_INT) || g[1].arg != 2
        || g[2].id != OP(COMPARE_OP) || g[2].raw_arg != 132
        || g[3].id != OP(POP_JUMP_IF_FALSE) || g[3].target != 7
        || g[4].id != OP(LOAD_COMMON_CONSTANT) || g[4].arg != 1
        || g[5].id != OP(RAISE_VARARGS) || g[5].arg != 1
        || g[4].offset != g[3].offset + g[3].raw.size + 2
        || g[6].id != OP(BUILD_MAP) || g[6].arg
        || !scalar(s, ann, 0, XXBYTE_PYTHON_OBJECT_INT, 2))
        return refuse(owner, "3.14 module __annotate__ format guard is not proven");
    if (ops[ann->norm.count - 1].id != OP(RETURN_VALUE))
        return refuse(owner, "3.14 module __annotate__ dictionary return is not proven");
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)ann->view.metadata.const_count + ann->view.metadata.name_count + 1);
    if (!seen) return false;
    memset(seen, 0, (size_t)ann->view.metadata.const_count + ann->view.metadata.name_count + 1);
    seen[0] = 1;
    uint8_t *names = seen + ann->view.metadata.const_count;
    uint32_t next_const = 1, next_name = 0;
    py_code body = *ann;
    xxdecompiler_unit_code_result diagnostic = {0};
    body.result = &diagnostic;
    body.first = body.last = NULL;
    body.return_value = NULL;
    body.seen_return = false;
    body.owners = (uint32_t *)xdc_arena_alloc(&s->arena, ann->norm.count * sizeof(uint32_t));
    body.edges = (py_edge_annotation *)xdc_arena_alloc(&s->arena, ann->norm.count * sizeof(py_edge_annotation));
    py_expr **stack = py_items(s, PY_MAX_STACK);
    if (!body.owners || !body.edges || !stack) return false;
    memset(body.owners, 0, ann->norm.count * sizeof(uint32_t));
    memset(body.edges, 0, ann->norm.count * sizeof(py_edge_annotation));
    uint32_t pc = 8, last = (uint32_t)ann->norm.count - 1;
    while (pc < last)
    {
        if (m->count == MAX_ENTRIES || last - pc < 8) return refuse(owner, "3.14 module annotation entry limit or short entry");
        const py_op *p = ops + pc;
        if (p[0].id != OP(LOAD_SMALL_INT) || p[0].arg != m->count
            || p[1].id != OP(LOAD_GLOBAL) || p[1].flags & PY_NULL || !name_is(s, ann, p[1].arg, "__conditional_annotations__")
            || p[2].id != OP(CONTAINS_OP) || p[2].arg
            || p[3].id != OP(POP_JUMP_IF_FALSE) || p[3].target <= pc + 7 || p[3].target > last
            || p[4].offset != p[3].offset + p[3].raw.size + 2)
            return refuse(owner, "3.14 module annotation membership guard is not proven");
        uint32_t end = p[3].target, store = end - 3;
        if (ops[store].id != OP(COPY) || ops[store].arg != 2 || ops[store + 1].id != OP(LOAD_CONST)
            || ops[store + 2].id != OP(STORE_SUBSCR)) return refuse(owner, "3.14 module annotation dictionary store is not proven");
        xxbyte_python_object key;
        xxbyte_python_object_desc kd;
        if (!get_const(s, ann, ops[store + 1].arg, &key)
            || xxbyte_python_object_info(s->file, key, &kd) != XXBYTE_STATUS_OK || kd.kind != XXBYTE_PYTHON_OBJECT_STR)
            return refuse(owner, "3.14 module annotation key is not a string");
        const char *text = py_text(s, key, false);
        if (!text || !py_identifier(text) || !strcmp(text, "__debug__"))
            return refuse(owner, "3.14 module annotation key is not an assignable identifier");
        for (uint32_t i = pc + 4; i < store; i++)
            if (!value_op(ops + i) || (ops[i].id == OP(LOAD_GLOBAL)
                && (name_is(s, ann, ops[i].arg, "__conditional_annotations__") || name_is(s, ann, ops[i].arg, "__debug__"))))
                return refuse(owner, "3.14 module annotation expression operation is not proven");
        size_t top = 0;
        body.first = body.last = NULL;
        if (!py_recover_range(s, &body, index, pc + 4, store, stack, &top, NULL, depth + 1) || top != 1 || body.first)
            return refuse(owner, "3.14 module annotation expression recovery is not proven");
        for (uint32_t i = pc + 4; i < store; i++)
            if (!body.owners[i]) return refuse(owner, "3.14 module annotation expression has unclaimed operations");
        py_expr *wrap = py_new_expr(s, PE_ANNOTATION);
        if (!wrap) return false;
        wrap->a = stack[0]; wrap->code = index; wrap->arg = (uint32_t)m->count;
        m->entries[m->count++] = (module_entry){PY_NO_INDEX, text, wrap};
        pc = end;
    }
    /* No unrecognised branch is allowed, and all table entries regenerate in
     * exact first-use order. The guard owns the retained constant 2. */
    for (uint32_t i = 8; i < ann->norm.count; i++)
    {
        const py_op *p = ops + i;
        if (!s->work) return false;
        --s->work;
        if (p->id == OP(LOAD_CONST))
        {
            if (p->arg >= ann->view.metadata.const_count) return false;
            if (!seen[p->arg])
            {
                if (p->arg != next_const++) return refuse(owner, "3.14 module annotation constant order is not proven");
                seen[p->arg] = 1;
            }
        }
        else if (p->id == OP(LOAD_GLOBAL) || p->id == OP(LOAD_ATTR))
        {
            if (p->arg >= ann->view.metadata.name_count) return false;
            if (!names[p->arg])
            {
                if (p->arg != next_name++) return refuse(owner, "3.14 module annotation name order is not proven");
                names[p->arg] = 1;
            }
        }
    }
    if (!m->count || pc != last || next_const != ann->view.metadata.const_count || next_name != ann->view.metadata.name_count)
        return refuse(owner, "3.14 module annotation dictionary or table coverage is not proven");
    ann->owners = body.owners; ann->edges = body.edges;
    return true;
}

bool py314_module_prepare(py_source *s, py_code *c, size_t index, unsigned depth)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || index != s->root || c->release314->module_annotations) return true;
    const py_op *ops = c->norm.ops;
    if (!c->norm.count || ops[0].id != OP(MAKE_CELL) || !c->view.metadata.fast_count
        || !text_is(s, c->locals[0], "__conditional_annotations__")) return true;
    if (!text_is(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], "<module>")
        || !text_is(s, c->view.members[XXBYTE_PYTHON_CODE_QUALNAME], "<module>")
        || c->view.metadata.fast_count != 1 || c->view.metadata.cell_count != 1 || c->view.metadata.local_count
        || c->view.metadata.free_count || (c->view.metadata.flags & ~UINT32_C(0x1000000)) || ops[0].arg || c->kinds[0] != 64
        || c->norm.count < 9 || ops[1].id != OP(RESUME) || ops[1].arg
        || ops[0].offset || ops[1].offset != 2 || ops[2].offset != 4)
        return refuse(c, "3.14 module annotation cell prologue is not proven");
    uint32_t first = 2;
    const py_op *p = ops + first;
    /* Future annotations still allocate the hidden set, but the normal
     * SETUP_ANNOTATIONS and subscription stores replace the deferred child. */
    bool future = py_future_annotations(c);
    if (future)
    {
        if (p[0].id != OP(BUILD_SET) || p[0].arg || p[1].id != OP(STORE_NAME)
            || !name_is(s, c, p[1].arg, "__conditional_annotations__") || p[2].id != OP(SETUP_ANNOTATIONS)
            || !indivisible(s, c, first, first + 3)) return refuse(c, "3.14 future annotation setup is not proven");
    }
    else if (c->norm.count - first < 6 || p[0].id != OP(LOAD_CONST) || p[1].id != OP(MAKE_FUNCTION) || p[1].arg
        || p[2].id != OP(STORE_NAME) || !name_is(s, c, p[2].arg, "__annotate__")
        || p[3].id != OP(BUILD_SET) || p[3].arg || p[4].id != OP(STORE_NAME)
        || !name_is(s, c, p[4].arg, "__conditional_annotations__")
        || !indivisible(s, c, first, first + 5)) return refuse(c, "3.14 module annotation creation prologue is not proven");
    uint32_t setup_end = first + (future ? 3 : 5);
    for (size_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[i].flags & PY_JUMP) && ops[i].target < setup_end)
            return refuse(c, "3.14 module annotation prologue has another control-flow entry");
    }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->exceptions[i].first < setup_end || c->exceptions[i].target < setup_end)
            return refuse(c, "3.14 module annotation prologue is exception-protected");
    }
    struct py314_module_annotations *m = (struct py314_module_annotations *)xdc_arena_alloc(&s->arena, sizeof(*m));
    if (!m) return false;
    memset(m, 0, sizeof(*m));
    if (future)
    {
        m->child = SIZE_MAX;
        m->prologue = first;
        m->end = first + 2;
        c->release314->module_annotations = m;
        return true;
    }
    m->entries = (module_entry *)xdc_arena_alloc(&s->arena, MAX_ENTRIES * sizeof(module_entry));
    m->child = SIZE_MAX; m->prologue = first; m->end = first + 5; m->constant_slot = p[0].arg;
    if (!m->entries) return false;
    xxbyte_python_object object;
    if (!get_const(s, c, p[0].arg, &object)) return false;
    for (size_t i = 0; i < s->count; i++)
    {
        if (!s->work) return false;
        --s->work;
        if (s->codes[i].view.object == object)
        {
            if (m->child != SIZE_MAX) return refuse(c, "3.14 module annotation child is ambiguous");
            m->child = i;
        }
    }
    if (m->child == SIZE_MAX || s->codes[m->child].parent != index || !dictionary(s, c, m->child, m, depth)) return false;
    /* The deferred function is generated after the body. None can already
     * have a body allocation site; folded containers are appended later by
     * the optimizer. The scope traversal proves all of those sites. */
    if (c->view.metadata.const_count < 2 || ops[c->norm.count - 2].id != OP(LOAD_CONST)
        || !scalar(s, c, ops[c->norm.count - 2].arg, XXBYTE_PYTHON_OBJECT_NONE, 0)
        || ops[c->norm.count - 1].id != OP(RETURN_VALUE)) return refuse(c, "3.14 module annotation epilogue is not proven");
    m->none_slot = ops[c->norm.count - 2].arg;
    if (m->none_slot > m->constant_slot && m->none_slot != m->constant_slot + 1)
        return refuse(c, "3.14 module annotation implicit None allocation is not proven");
    for (uint32_t slot = m->constant_slot + 1; slot < c->view.metadata.const_count; slot++)
    {
        xxbyte_python_object value; xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (slot == m->none_slot) continue;
        if (!get_const(s, c, slot, &value) || xxbyte_python_object_info(s->file, value, &d) != XXBYTE_STATUS_OK
            || (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET))
            return refuse(c, "3.14 module annotation trailing constant is not a folded container");
    }
    size_t found = 0;
    for (uint32_t i = first + 5; i < c->norm.count; i++)
    {
        const py_op *q = ops + i;
        if (!s->work) return false;
        --s->work;
        if (q->id == OP(LOAD_NAME) && name_is(s, c, q->arg, "__conditional_annotations__"))
        {
            if (c->norm.count - i < 4 || q[1].id != OP(LOAD_SMALL_INT) || q[1].arg != found || found >= m->count
                || q[2].id != OP(SET_ADD) || q[2].arg != 1 || q[3].id != OP(POP_TOP)
                || !indivisible(s, c, i, i + 4)) return refuse(c, "3.14 module annotation set marker is not proven");
            m->entries[found++].marker = i;
            i += 3;
            continue;
        }
        if ((q->id == OP(LOAD_NAME) || q->id == OP(STORE_NAME) || q->id == OP(DELETE_NAME)
                || q->id == OP(LOAD_GLOBAL) || q->id == OP(STORE_GLOBAL) || q->id == OP(DELETE_GLOBAL))
            && (name_is(s, c, q->arg, "__conditional_annotations__") || name_is(s, c, q->arg, "__annotate__")))
            return refuse(c, "3.14 module annotation hidden name has another use");
        if (q->id == OP(MAKE_CELL) || q->id == OP(LOAD_DEREF) || q->id == OP(STORE_DEREF)
            || (q->id == OP(LOAD_CONST) && q->arg == m->constant_slot)) return refuse(c, "3.14 module annotation cell or child has another use");
    }
    if (found != m->count) return refuse(c, "3.14 module annotation marker coverage is not proven");
    c->release314->module_annotations = m;
    py_code *ann = s->codes + m->child;
    ann->first = ann->last = NULL; ann->state = 2; ann->annotation_owner = index + 1;
    return true;
}

int py314_module_step(py_source *s, py_code *c, uint32_t *pc, uint32_t end, size_t top)
{
    struct py314_module_annotations *m = c->release314 ? c->release314->module_annotations : NULL;
    if (!m) return 0;
    uint32_t first = *pc;
    if (first == m->prologue)
    {
        if (top || m->end > end) return -1;
        for (uint32_t i = first; i < m->end; i++) c->owners[i] = PY_NO_INDEX;
        *pc = m->end - 1;
        return 1;
    }
    for (size_t k = 0; k < m->count; k++)
    {
        if (!s->work) return -1;
        --s->work;
        if (first != m->entries[k].marker) continue;
        if (top || end - first < 4) return -1;
        module_entry *e = m->entries + k;
        py_expr *target = py_new_expr(s, PE_NAME);
        if (!target) return -1;
        target->text = e->name;
        /* Preserve the source position of the marker, including a bare
         * annotation after an assignment of the same name. */
        if (!py_add_stmt(s, c, PS_ANNOTATE, target, e->value)) return -1;
        for (uint32_t i = first; i < first + 4; i++) c->owners[i] = PY_NO_INDEX;
        *pc = first + 3;
        return 1;
    }
    return 0;
}
bool py314_module_tables(const py_code *c, uint32_t *child, uint32_t *none)
{
    if (!c->release314 || !c->release314->module_annotations || c->release314->module_annotations->child == SIZE_MAX) return false;
    *child = c->release314->module_annotations->constant_slot;
    *none = c->release314->module_annotations->none_slot;
    return true;
}
