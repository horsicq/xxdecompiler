/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_syntax.h"
#include "xxdecompiler_python_proof.h"

bool py_syntax_require(py_source *s, uint32_t minimum, const char *reason)
{
    if (s->current_code >= s->count) return false;
    py_code *c = s->codes + s->current_code;
    if (c->view.mode >= minimum) return true;
    if (c->result) py_reason(c->result, NULL, reason);
    return false;
}
bool py_syntax_expression(py_source *s, const py_expr *e)
{
    switch (e->kind)
    {
    case PE_WALRUS:
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 8), "release syntax: assignment expression requires Python 3.8");
    case PE_FORMAT: case PE_STRING:
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 6), "release syntax: f-string requires Python 3.6");
    case PE_TEMPLATE:
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 14), "release syntax: template string requires Python 3.14");
    case PE_AWAIT:
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 5), "release syntax: await requires Python 3.5");
    case PE_STAR: case PE_DSTAR:
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 5), "release syntax: generalized unpacking requires Python 3.5");
    case PE_TUPLE:
        if ((e->flags & 2) && s->codes[s->current_code].view.mode < XXBYTE_PYTHON_MODE(3, 9))
        {
            if (s->codes[s->current_code].result) py_reason(s->codes[s->current_code].result, NULL,
                "legacy call-only tuple merge escaped its call");
            return false;
        }
        return true;
    case PE_DICT:
        for (size_t i = 0; i < e->count; i += 2)
        {
            if (!s->print_work) return false;
            --s->print_work;
            if (!e->items[i]) return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 5),
                "release syntax: dictionary unpacking requires Python 3.5");
        }
        return true;
    case PE_TYPE_ALIAS: case PE_GENERIC_BASE: case PE_TYPE_PARAM:
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 12), "release syntax: PEP 695 requires Python 3.12");
    default: return true;
    }
}
bool py_syntax_statement(py_source *s, const py_stmt *st)
{
    if ((st->kind == PS_FOR || st->kind == PS_WITH) && (st->flags & 1))
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 5), "release syntax: async statement requires Python 3.5");
    if (st->kind == PS_MATCH)
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 10), "release syntax: match requires Python 3.10");
    if (st->kind == PS_TRY && (st->flags & 2))
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 11), "release syntax: except* requires Python 3.11");
    if (st->kind == PS_TYPE_ALIAS)
        return py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 12), "release syntax: type statement requires Python 3.12");
    return true;
}
bool py_syntax_parameters(py_source *s, const py_code *c)
{
    if (c->view.metadata.posonlyargcount && c->view.mode < XXBYTE_PYTHON_MODE(3, 8))
    {
        if (c->result) py_reason(c->result, NULL, "release syntax: positional-only parameters require Python 3.8");
        return false;
    }
    if (!py_proof_parameters(s, c, &s->print_work))
    {
        if (c->result) py_reason(c->result, NULL, "parameter names repeat or are unreadable; the signature has no source spelling");
        return false;
    }
    return true;
}
static bool dotted(const py_expr *e, unsigned depth)
{
    if (!e || depth > 64) return false;
    return e->kind == PE_NAME || (e->kind == PE_ATTR && dotted(e->a, depth + 1));
}
bool py_syntax_decorator(py_source *s, const py_expr *e)
{
    if (s->codes[s->current_code].view.mode >= XXBYTE_PYTHON_MODE(3, 9)
        || dotted(e, 0) || (e && e->kind == PE_CALL && dotted(e->a, 0))) return true;
    if (s->codes[s->current_code].result)
        py_reason(s->codes[s->current_code].result, NULL, "release syntax: arbitrary decorator expression requires Python 3.9");
    return false;
}
bool py_syntax_async_comprehension(py_source *s, size_t enclosing)
{
    if (!py_syntax_require(s, XXBYTE_PYTHON_MODE(3, 6), "release syntax: async comprehension requires Python 3.6")) return false;
    if (s->codes[s->current_code].view.mode >= XXBYTE_PYTHON_MODE(3, 7)
        || (enclosing < s->count && (s->codes[enclosing].view.metadata.flags & (0x80u | 0x200u)))) return true;
    if (s->codes[s->current_code].result)
        py_reason(s->codes[s->current_code].result, NULL, "release syntax: async comprehension outside async def requires Python 3.7");
    return false;
}
/* Recovery records a name store that leaves its value on the stack as a
 * walrus. When that value is finally assigned, the same DUP/COPY protocol
 * is a chain. Print inner stores first, then the statement targets, then
 * the value exactly once. No target expression is moved across the value
 * evaluation or across another target. The original tree stays intact for
 * scope and accounting proofs. */
bool py_syntax_assignment(py_source *s, xdc_writer *w, py_expr *target, py_expr *value)
{
    py_expr *names[64];
    size_t count = 0;
    while (value && value->kind == PE_WALRUS)
    {
        if (count == 64 || !s->print_work || !value->a || value->a->kind != PE_NAME) return false;
        --s->print_work;
        names[count++] = value->a;
        value = value->b;
    }
    while (count)
        if (!py_print_expr(s, w, names[--count], 0) || !xdc_writer_write(w, " = ")) return false;
    /* Keep tuple targets/values parenthesized here. This is equivalent for
     * ordinary tuples and required for starred tuple values before 3.8. */
    return py_print_expr(s, w, target, 0) && xdc_writer_write(w, " = ") && py_print_expr(s, w, value, 0);
}
bool py_syntax_starred_tuple(const py_source *s, const py_expr *e)
{
    if (!e || e->kind != PE_TUPLE || s->codes[s->current_code].view.mode >= XXBYTE_PYTHON_MODE(3, 8)) return false;
    for (size_t i = 0; i < e->count; i++)
        if (e->items[i] && e->items[i]->kind == PE_STAR) return true;
    return false;
}


/* A pre-3.9 BUILD_TUPLE_UNPACK operand can be a tuple folded by the
 * peephole optimizer from an unstarred literal run. Unlike an explicit
 * *(literal_tuple), that spelling retains scalar co_consts slots. Recreate
 * only a proven suffix of those slots, in exact first-use order. This is a
 * local legacy spelling proof, not a relaxation of constant comparison. */
static int tuple_chunk(py_source *s, const py_expr *display, const py_expr *part,
    xxbyte_python_object_desc *tuple)
{
    py_code *c = s->codes + s->current_code;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 7) || c->view.mode >= XXBYTE_PYTHON_MODE(3, 9)
        || part->kind != PE_STAR || !part->a || part->a->kind != PE_CONST
        || !display->items || display->items[0] != part) return 0;
    if (xxbyte_python_object_info(s->file, part->a->object, tuple) != XXBYTE_STATUS_OK) return -1;
    if (tuple->kind != XXBYTE_PYTHON_OBJECT_TUPLE || !tuple->count) return 0;
    uint32_t slot = c->view.metadata.const_count;
    for (uint32_t i = 0; i < c->view.metadata.const_count; i++)
    {
        xxbyte_python_object object;
        if (!s->print_work) return -1;
        --s->print_work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK) return -1;
        if (object == part->a->object) { slot = i; break; }
    }
    if (slot == c->view.metadata.const_count) return -1;
    uint32_t suffix = c->view.metadata.const_count;
    while (suffix)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc trailing;
        if (!s->print_work) return -1;
        --s->print_work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], suffix - 1, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &trailing) != XXBYTE_STATUS_OK
            || trailing.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !trailing.count || trailing.count > 64) break;
        --suffix;
    }
    if (slot < suffix) return 0;
    size_t pc = 0;
    while (pc < c->norm.count)
    {
        if (!s->print_work) return -1;
        --s->print_work;
        if (c->norm.ops[pc].id == XXBYTE_PYTHON_ID_LOAD_CONST && c->norm.ops[pc].arg == slot) break;
        ++pc;
    }
    if (pc == c->norm.count) return -1;
    uint32_t begin = slot;
    bool history = false;
    for (uint32_t i = (c->view.metadata.flags & 1u) ? 1u : 0u; i < slot; i++)
    {
        bool used = false;
        for (size_t j = 0; j < pc; j++)
        {
            if (!s->print_work) return -1;
            --s->print_work;
            if (c->norm.ops[j].id == XXBYTE_PYTHON_ID_LOAD_CONST && c->norm.ops[j].arg == i) { used = true; break; }
        }
        if (used) { if (history) return -1; }
        else { if (!history) begin = i; history = true; }
    }
    if (!history) return 0;
    if (tuple->count > 64 || display->count < 2) return -1;
    bool dynamic = false;
    for (size_t i = 0; i < display->count; i++)
    {
        if (!s->print_work) return -1;
        --s->print_work;
        if (!display->items[i] || display->items[i]->kind != PE_STAR || !display->items[i]->a) return -1;
        if (display->items[i]->a->kind != PE_CONST) dynamic = true;
    }
    if (!dynamic) return -1;
    uint32_t next = begin;
    for (uint32_t i = 0; i < tuple->count; i++)
    {
        xxbyte_python_object child;
        xxbyte_python_object_desc value;
        if (xxbyte_python_object_child(s->file, part->a->object, i, &child) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, child, &value) != XXBYTE_STATUS_OK) return -1;
        if (value.kind == XXBYTE_PYTHON_OBJECT_TUPLE || value.kind == XXBYTE_PYTHON_OBJECT_FROZENSET
            || value.kind == XXBYTE_PYTHON_OBJECT_CODE || value.kind == XXBYTE_PYTHON_OBJECT_COMPLEX
            || value.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT) return -1;
        uint32_t found = slot;
        for (uint32_t j = 0; j < slot; j++)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc old;
            if (!s->print_work) return -1;
            --s->print_work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &old) != XXBYTE_STATUS_OK) return -1;
            bool singleton = value.kind == XXBYTE_PYTHON_OBJECT_NONE || value.kind == XXBYTE_PYTHON_OBJECT_TRUE
                || value.kind == XXBYTE_PYTHON_OBJECT_FALSE || value.kind == XXBYTE_PYTHON_OBJECT_ELLIPSIS;
            if (child == object || (singleton && old.kind == value.kind)) { found = j; break; }
        }
        if (found == slot || found > next) return -1;
        if (found == next) ++next;
    }
    return next == slot ? 1 : -1;
}
bool py_syntax_tuple_items(py_source *s, xdc_writer *w, const py_expr *e, unsigned depth)
{
    bool comma = false;
    for (size_t i = 0; i < e->count; i++)
    {
        xxbyte_python_object_desc tuple;
        int chunk = tuple_chunk(s, e, e->items[i], &tuple);
        if (chunk < 0)
        {
            if (s->codes[s->current_code].result) py_reason(s->codes[s->current_code].result, NULL,
                "legacy starred tuple has unproven folded constant slots");
            return false;
        }
        if (chunk)
        {
            for (uint32_t j = 0; j < tuple.count; j++)
            {
                xxbyte_python_object child;
                if ((comma && !xdc_writer_write(w, ", "))
                    || xxbyte_python_object_child(s->file, e->items[i]->a->object, j, &child) != XXBYTE_STATUS_OK
                    || !py_print_literal(s, w, child, depth + 1)) return false;
                comma = true;
            }
        }
        else
        {
            if ((comma && !xdc_writer_write(w, ", ")) || !py_print_expr(s, w, e->items[i], depth + 1)) return false;
            comma = true;
        }
    }
    return true;
}

/* From 3.7 through 3.9, implicit f(**kw) uses BUILD_TUPLE 0 while
 * explicit f(*(), **kw) loads a constant tuple. Omitting the latter would
 * change both the opcode and co_consts. Other release adapters already
 * carry their empty-argument spelling in the call flag. */
bool py_syntax_empty_arguments(const py_source *s, const py_expr *call)
{
    uint32_t mode = s->codes[s->current_code].view.mode;
    if (mode < XXBYTE_PYTHON_MODE(3, 7) || mode >= XXBYTE_PYTHON_MODE(3, 10)) return (call->flags & 4) != 0;
    return call->count == 2 && call->items[0]->kind == PE_STAR && call->items[0]->a
        && call->items[0]->a->kind == PE_TUPLE && !call->items[0]->a->count && call->items[1]->kind == PE_DSTAR;
}
