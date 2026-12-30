/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_syntax.h"
#include "xxdecompiler_python_py27_print.h"
#include "xxdecompiler_python_binding.h"
#include "xxdecompiler_python_creation.h"
#include "xxdecompiler_python_legacy_creation.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_binding_provenance.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xxdecompiler_python_signature314.h"
/* Detached definitions. When an enclosing body falls back, a child code
 * object that is structured on its own is still printed as source at its
 * place in the fallback output. Only facts the child code object owns are
 * printed: its real name, its parameter layout and its recovered body. What
 * only the parent's bytecode knows - defaults, annotations, decorators and
 * class bases/keywords - is marked unknown, never invented. A detached child
 * is printed only when its closure interface is reproduced by the enclosing
 * fallback. Raw parent captures can also prove cells for labelled dead
 * bindings; their values stay unknown. Otherwise the child stays opaque.
 * Verification is strict and independent (see compare_code.py). */
static bool wr(xdc_writer *w, const char *text)
{
    return xdc_writer_write(w, text);
}
typedef struct detached_handle
{
    xxbyte_python_object object;
    uint32_t index;
} detached_handle;
static int detached_handle_cmp(const void *a, const void *b)
{
    xxbyte_python_object x = ((const detached_handle *)a)->object, y = ((const detached_handle *)b)->object;
    return x < y ? -1 : x > y ? 1 : 0;
}
size_t py_child_index(py_source *s, xxbyte_python_object object)
{
    if (s->object_index)
    {
        detached_handle key = {object, 0};
        size_t steps = 1;
        for (size_t n = s->count; n > 1; n >>= 1) ++steps;
        if (s->work < steps) { s->work = 0; return SIZE_MAX; }
        s->work -= steps;
        detached_handle *found = (detached_handle *)bsearch(&key, s->object_index, s->count, sizeof(key), detached_handle_cmp);
        return found ? found->index : SIZE_MAX;
    }
    for (size_t i = 0; i < s->count && s->work; ++i)
    {
        --s->work;
        if (s->codes[i].view.object == object) return i;
    }
    return SIZE_MAX;
}
/* Recover the code-object tree from the marshal constants, independent of how
 * far body recovery progressed. A code object is a child of the code object
 * whose co_consts holds it. A shared code constant is ambiguous and fails
 * closed, leaving the tree partial rather than inventing a parent. */
bool py_detached_parents(py_source *s)
{
    detached_handle *map;
    bool ok = true;
    if (!s->count || s->count > UINT32_MAX)
        return false;
    map = (detached_handle *)xdc_arena_alloc(&s->arena, s->count * sizeof(*map));
    if (!map)
        return false;
    for (size_t i = 0; i < s->count; i++)
    {
        map[i].object = s->codes[i].view.object;
        map[i].index = (uint32_t)i;
    }
    qsort(map, s->count, sizeof(*map), detached_handle_cmp);
    s->object_index = map;
    for (size_t i = 0; i < s->count && ok; i++)
    {
        py_code *c = s->codes + i;
        for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
        {
            xxbyte_python_object child;
            detached_handle key, *found;
            if (!s->work)
                return false;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &child) != XXBYTE_STATUS_OK)
                return false;
            if (!child)
                continue;
            key.object = child;
            key.index = 0;
            found = (detached_handle *)bsearch(&key, map, s->count, sizeof(*map), detached_handle_cmp);
            if (!found)
                continue;
            if (found->index == i) return false;
            if (s->codes[found->index].parent != SIZE_MAX && s->codes[found->index].parent != i)
            {
                ok = false;
                break;
            }
            s->codes[found->index].parent = i;
        }
    }
    if (!ok) return false;
    for (size_t i = 0; i < s->count; i++)
    {
        size_t at = i;
        unsigned depth = 0;
        s->codes[i].detached_first = s->codes[i].detached_next = SIZE_MAX;
        while (at < s->count)
        {
            if (!s->work || depth++ > 64) return false;
            --s->work;
            at = s->codes[at].parent;
            if (at == i) return false;
        }
    }
    for (size_t i = s->count; i > 0; i--)
    {
        py_code *child = s->codes + i - 1;
        if (child->parent < s->count)
        {
            child->detached_next = s->codes[child->parent].detached_first;
            s->codes[child->parent].detached_first = i - 1;
        }
    }
    return ok;
}
static bool detached_class_body(const py_code *c)
{
    /* Class bodies never carry CO_OPTIMIZED; functions, lambdas and
     * comprehensions always do. The module is excluded by the caller. */
    return !(c->view.metadata.flags & 1u);
}
static bool detached_lexical_scope(py_source *s, py_code *c)
{
    if (c->view.metadata.flags & 1u)
    {
        bool nested = false;
        size_t at = c->parent;
        for (unsigned depth = 0; at < s->count && depth < 65; depth++)
        {
            if (!s->print_work) return false;
            --s->print_work;
            nested |= (s->codes[at].view.metadata.flags & 1u) != 0;
            at = s->codes[at].parent;
        }
        if (nested != ((c->view.metadata.flags & 0x10u) != 0))
        {
            py_reason(c->result, NULL, "detached nested flag requires an implicit or omitted lexical scope");
            return false;
        }
    }
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || !c->qualname || c->parent >= s->count) return true;
    py_code *parent = s->codes + c->parent;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    const char *prefix = c->parent == s->root ? "" : parent->qualname;
    const char *separator = c->parent == s->root ? "" : (parent->view.metadata.flags & 1u) ? ".<locals>." : ".";
    if (!prefix || !name) return false;
    size_t a = strlen(prefix), b = strlen(separator);
    if (strlen(c->qualname) != a + b + strlen(name) || strncmp(c->qualname, prefix, a)
        || strncmp(c->qualname + a, separator, b) || strcmp(c->qualname + a + b, name))
    {
        py_reason(c->result, NULL, "detached qualified name requires a declaration in the opaque parent");
        return false;
    }
    return true;
}
static const char *detached_name(py_source *s, py_code *c)
{
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name || !strcmp(name, "<module>") || (!py_identifier(name) && strcmp(name, "<lambda>")))
        return NULL;
    return name;
}
static bool free_variable(const py_code *c, uint32_t slot)
{
    return c->kinds && slot < c->view.metadata.fast_count && (c->kinds[slot] & 128u) != 0;
}
/* Inherited free variables survive through the parent's dead loads. A raw
 * parent cell capture can instead use a labelled dead binding, or a method
 * can regenerate the class's implicit __class__ cell. Unproved names are
 * refused rather than silently becoming globals. */
static bool detached_closure_ok(py_source *s, const py_code *child, const py_code *parent)
{
    if (!py_legacy_creation_closure(s, child, parent)) return false;
    for (uint32_t i = 0; i < child->view.metadata.fast_count; i++)
    {
        const char *name;
        bool found = false;
        if (!free_variable(child, i))
            continue;
        if (!s->work)
            return false;
        --s->work;
        name = py_text(s, child->locals[i], false);
        if (!name)
            return false;
        for (uint32_t j = 0; j < parent->view.metadata.fast_count; j++)
        {
            const char *other;
            if (!free_variable(parent, j) && !py_creation_cell(s, parent, j))
                continue;
            other = py_text(s, parent->locals[j], false);
            if (other && !strcmp(other, name))
            {
                found = true;
                break;
            }
        }
        if (!found)
            return false;
    }
    return true;
}
/* A type alias / type parameter annotation scope is bytecode-identical to an
 * ordinary function, so it cannot be told apart from the child alone. It is
 * created in the parent through a PEP 695 type intrinsic (CALL_INTRINSIC_1
 * 7..11) rather than a plain store, which the parent's normalized operations
 * still record even when its body never recovers. Such a scope is not a real
 * definition and is never detached. */
static bool detached_type_construct(py_source *s, size_t index)
{
    py_code *c = s->codes + index;
    py_code *parent;
    if (c->type_scope || c->type_class)
        return true;
    if (c->parent >= s->count)
        return false;
    parent = s->codes + c->parent;
    for (size_t i = 0; i < parent->norm.count; i++)
    {
        const py_op *op = parent->norm.ops + i;
        xxbyte_python_object constant;
        if (op->id != XXBYTE_PYTHON_ID_LOAD_CONST)
            continue;
        if (xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &constant) != XXBYTE_STATUS_OK)
            continue;
        if (constant != c->view.object)
            continue;
        for (size_t j = i + 1; j < parent->norm.count; j++)
        {
            const py_op *next = parent->norm.ops + j;
            if (next->id == XXBYTE_PYTHON_ID_CALL_INTRINSIC_1 && next->raw_arg >= 7 && next->raw_arg <= 11)
                return true;
            if (next->id == XXBYTE_PYTHON_ID_STORE_NAME || next->id == XXBYTE_PYTHON_ID_STORE_FAST
                || next->id == XXBYTE_PYTHON_ID_STORE_GLOBAL || next->id == XXBYTE_PYTHON_ID_STORE_DEREF)
                break;
        }
    }
    return false;
}
/* A plain (non-method) attribute load feeding a call is how a release
 * compiles a call through a module global bound by "import x as y". Detached
 * from that binding the same source recompiles to the method form and cannot
 * be verified. */
bool py_detached_context(py_source *s, py_code *c)
{
    if (!py_legacy_creation_context(s, c)) return false;
    if (!py_legacy_detached_safe(s, c)) return false;
    if (!detached_lexical_scope(s, c)) return false;
    for (uint32_t slot = 0; slot < c->view.metadata.fast_count; slot++)
        if (c->kinds && (c->kinds[slot] & 64u))
        {
            bool captured = false;
            for (size_t i = 0; i < c->norm.count; i++)
            {
                if (!s->print_work) return false;
                --s->print_work;
                const py_op *p = c->norm.ops + i;
                captured |= p->arg == slot && (p->id == XXBYTE_PYTHON_ID_LOAD_CLOSURE
                    || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && p->id == XXBYTE_PYTHON_ID_LOAD_FAST));
            }
            /* A class cell is regenerated by a real method's __class__ use.
             * Other cells with no surviving capture need erased source facts. */
            if (!captured && !detached_class_body(c))
            {
                py_reason(c->result, NULL, "detached cell variable requires an erased nested definition");
                return false;
            }
        }
    if (detached_class_body(c) && c->annotations)
    {
        bool emitted = false;
        for (py_stmt *st = c->first; st; st = st->next)
        {
            if (!s->print_work) return false;
            --s->print_work;
            emitted |= st->kind == PS_ANNOTATE;
        }
        if (!emitted)
        {
            py_reason(c->result, NULL, "detached class annotation setup has no recovered annotation statement");
            return false;
        }
    }
    if (!py_detached_history(s, c))
    {
        py_reason(c->result, NULL, "detached protected body has unproven compiler exit/marker history");
        return false;
    }
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *p = c->norm.ops + i;
        if (!s->print_work) return false;
        --s->print_work;
        if (p->id == XXBYTE_PYTHON_ID_BUILD_TUPLE && p->arg && p->arg <= i)
        {
            bool constants = true;
            for (size_t j = i - p->arg; j < i; j++)
            {
                if (!s->print_work) return false;
                --s->print_work;
                constants &= c->norm.ops[j].id == XXBYTE_PYTHON_ID_LOAD_CONST;
            }
            if (constants)
            {
                py_reason(c->result, p, "detached constant tuple has an unproven unfurled compiler history");
                return false;
            }
        }
        if ((p->flags & PY_COND) && i + 1 < c->norm.count && p->target < c->norm.count)
        {
            const py_op *a = c->norm.ops + i + 1, *b = c->norm.ops + p->target;
            if ((a->flags & PY_JUMP) && !(a->flags & PY_COND) && (b->flags & PY_JUMP) && !(b->flags & PY_COND)
                && a->target == b->target && a->target < i)
            {
                py_reason(c->result, p, "detached conditional has indistinguishable backward exit histories");
                return false;
            }
        }
    }
    return py_binding_context(s, c);
}
static bool detached_unique(py_source *s, size_t index)
{
    py_code *c = s->codes + index;
    /* Legacy children are emitted in code-object order. Equal names do not
     * make their ordered, independently verified bodies interchangeable. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)) return true;
    size_t parent = c->parent;
    const char *name = detached_name(s, c);
    /* Anonymous expressions are emitted in the original direct-child order.
     * Their ordinal, rather than a binding name, identifies each body. */
    if (name && !strcmp(name, "<lambda>") && parent == s->root) return true;
    for (size_t i = 0; i < s->count; i++)
    {
        if (!s->print_work) return false;
        --s->print_work;
        if (i != index && s->codes[i].parent == parent)
        {
            const char *other = py_text(s, s->codes[i].view.members[XXBYTE_PYTHON_CODE_NAME], false);
            if (other && name && !strcmp(other, name))
            {
                if (py_creation_siblings(s, index)) return true;
                py_reason(c->result, NULL, "detached sibling names are ambiguous without creation sites");
                return false;
            }
        }
    }
    return true;
}
bool py_detached_printable(py_source *s, size_t index)
{
    py_code *c = s->codes + index;
    size_t parent = c->parent;
    if (index == s->root || c->state != 2 || c->result->outcome == XXDECOMPILER_CODE_FAILED
        || !detached_name(s, c) || parent >= s->count || !detached_unique(s, index))
        return false;
    if (!detached_closure_ok(s, c, s->codes + parent))
        return false;
    if (detached_type_construct(s, index) || !py_detached_context(s, c))
        return false;
    return true;
}
/* A code object printed on its own (console --decompile #N) has no enclosing
 * scope at all, so it may not reference any free variable. */
bool py_detached_alone(py_source *s, size_t index)
{
    py_code *c = s->codes + index;
    if (index == s->root || c->state != 2 || c->result->outcome == XXDECOMPILER_CODE_FAILED)
        return false;
    if (!detached_name(s, c))
        return false;
    /* 3.10's MAKE_FUNCTION qualified string belongs to the creation site;
     * the child code object does not serialize co_qualname. Standalone
     * methods can retain their already-mangled names without that parent.
     * Nested functions and closures still require their lexical context. */
    if ((c->view.metadata.flags & 0x10u) || (c->view.mode != XXBYTE_PYTHON_MODE(3, 10)
            && c->qualname && strcmp(c->qualname, detached_name(s, c))))
    {
        py_reason(c->result, NULL, "standalone definition requires its original qualified lexical scope");
        return false;
    }
    for (uint32_t i = 0; i < c->view.metadata.fast_count; i++)
        if (free_variable(c, i))
            return false;
    if (detached_type_construct(s, index) || !py_detached_context(s, c))
        return false;
    return true;
}
/* Parameter layout from the code object alone: real local names, positional
 * only and keyword only markers, *args and **kwargs. Defaults and annotations
 * live in the parent creation site and are not printed. */
static bool detached_params(py_source *s, xdc_writer *w, py_code *c)
{
    const xxbyte_python_code_object *m = &c->view.metadata;
    size_t args = (size_t)m->argcount, kw = (size_t)m->kwonlyargcount;
    size_t total = args + kw + ((m->flags & 4u) ? 1u : 0u) + ((m->flags & 8u) ? 1u : 0u);
    bool comma = false;
    if (!py_syntax_parameters(s, c) || total > c->view.metadata.fast_count)
        return false;
    for (size_t i = 0; i < total; i++)
    {
        size_t slot = i;
        const char *prefix = "";
        py_expr *name;
        if (i == args && (m->flags & 4u))
        {
            slot = args + kw;
            prefix = "*";
        }
        else if (i >= args)
        {
            slot = i - ((m->flags & 4u) ? 1u : 0u);
            if (slot >= args + kw)
            {
                slot = args + kw + ((m->flags & 4u) ? 1u : 0u);
                prefix = "**";
            }
        }
        if (i == args && kw && !(m->flags & 4u))
        {
            if ((comma && !wr(w, ", ")) || !wr(w, "*"))
                return false;
            comma = true;
        }
        name = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, (uint32_t)slot);
        /* Generator inputs are iterator expressions, not parameter names.
         * Their .0 slot has no standalone signature spelling. */
        if (!name || name->kind != PE_NAME || !name->text
            || (comma && !wr(w, ", ")) || !wr(w, prefix) || !wr(w, name->text))
            return false;
        comma = true;
        if (i + 1 == (size_t)m->posonlyargcount && !wr(w, ", /"))
            return false;
    }
    return true;
}
static void detached_rollback(py_source *s, xdc_writer *w, size_t index, size_t size, unsigned indent, bool start, size_t checkpoint)
{
    w->text.size = size;
    if (w->text.data) w->text.data[size] = 0;
    w->indent = indent;
    w->start = start;
    /* The parent pass validates a tree with depth <= 64. Visit only this
     * subtree, so failed signatures cannot cause a full-unit scan per child. */
    py_print_abort(s, index, checkpoint);
}
static bool detached_definition(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    py_code *c = s->codes + index;
    const char *name = detached_name(s, c);
    bool ok;
    if (!name || depth > 64)
        return false;
    if (!xdc_writer_comment(w, "detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown"))
        return false;
    if (!strcmp(name, "<lambda>"))
    {
        if (!c->return_value || c->first || !wr(w, "(lambda ") || !detached_params(s, w, c) || !wr(w, ": "))
            return false;
        size_t previous = s->current_code;
        s->current_code = index;
        ++s->detached_depth;
        ok = py_print_expr(s, w, c->return_value, depth + 1);
        --s->detached_depth;
        s->current_code = previous;
        if (!ok || !wr(w, ")\n")) return false;
        c->published = 2;
        c->detached = 1;
        return true;
    }
    if (detached_class_body(c))
    {
        if (!wr(w, "class ") || !wr(w, name) || !wr(w, ":\n"))
            return false;
    }
    else if (!wr(w, (c->view.metadata.flags & (0x80u | 0x200u)) ? "async def " : "def ") || !wr(w, name) || !wr(w, "(")
        || !detached_params(s, w, c) || !wr(w, "):\n"))
        return false;
    if (!xdc_writer_indent(w, 1))
        return false;
    ++s->detached_depth;
    ok = py_print_body(s, w, index, depth + 1);
    if (!ok && !c->result->reason[0]) py_reason(c->result, NULL, "source constant/expression/signature is not faithfully representable"); /* K98: lets py_creation_declined prepare its children */
    --s->detached_depth;
    if (!xdc_writer_indent(w, -1))
        return false;
    if (ok && w->text.status == XXDECOMPILER_OK)
    {
        c->detached = 1;
        return true;
    }
    return false;
}
bool py_print_detached(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    size_t size = w->text.size;
    unsigned indent = w->indent;
    bool start = w->start;
    size_t checkpoint = s->print_used;
    if (detached_definition(s, w, index, depth)) return true;
    detached_rollback(s, w, index, size, indent, start, checkpoint);
    return false;
}
/* Preserve an opaque intermediate scope too. Its named children can then be
 * recovered in their real class/function context even if several enclosing
 * bodies fail. The wrapper and every creation-site fact remain uncredited. */
static bool detached_scope(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    py_code *c = s->codes + index;
    const char *name = detached_name(s, c);
    if (!name && c->creation_expression && c->parent < s->count
        && detached_closure_ok(s, c, s->codes + c->parent))
        return py_creation_implicit(s, w, index, depth);
    if (depth > 64 || !name || c->parent >= s->count || c->result->outcome == XXDECOMPILER_CODE_FAILED
        || detached_type_construct(s, index) || !detached_unique(s, index) || !detached_lexical_scope(s, c))
        return false;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !strcmp(name, "__annotate__")
        && !py314_position_name_safe(s, c, name)) return false;
    if (py_detached_printable(s, index) && py_print_detached(s, w, index, depth))
        return true;
    if (!strcmp(name, "<lambda>"))
    {
        if (!detached_closure_ok(s, c, s->codes + c->parent)
            || !xdc_writer_comment(w, "FALLBACK detached lambda; creation facts unknown")
            || !wr(w, "(lambda ") || !detached_params(s, w, c) || !wr(w, ": ")) return false;
        c->detached = 1;
        ++s->detached_depth;
        bool printed = py_print_fallback(s, w, index, true);
        --s->detached_depth;
        return printed && wr(w, ")\n");
    }
    /* A missing local cell binding cannot safely be replaced by a global.
     * Keep this scope and its descendants as annotated data in that case. */
    if (!detached_closure_ok(s, c, s->codes + c->parent))
    {
        py_reason(c->result, NULL, "detached closure requires a binding in the opaque parent");
        return false;
    }
    if (!xdc_writer_comment(w, "FALLBACK detached definition; defaults, annotations, decorators and bases unknown"))
        return false;
    if (detached_class_body(c))
    {
        if (!wr(w, "class ") || !wr(w, name) || !wr(w, ":\n")) return false;
    }
    else if (!wr(w, (c->view.metadata.flags & (0x80u | 0x200u)) ? "async def " : "def ") || !wr(w, name)
        || !wr(w, "(") || !detached_params(s, w, c) || !wr(w, "):\n")) return false;
    if (!xdc_writer_indent(w, 1)) return false;
    ++s->detached_depth;
    bool ok = py_print_fallback(s, w, index, false);
    --s->detached_depth;
    if (!xdc_writer_indent(w, -1)) return false;
    if (ok) c->detached = 1;
    return ok;
}
bool py_print_detached_scope(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    size_t size = w->text.size;
    unsigned indent = w->indent;
    bool start = w->start;
    size_t checkpoint = s->print_used;
    int signature = py314_detached_signature(s, w, index, depth);
    if (signature > 0 || (!signature && detached_scope(s, w, index, depth))) return true;
    detached_rollback(s, w, index, size, indent, start, checkpoint);
    if (w->text.status != XXDECOMPILER_OK) return false;
    /* One placeholder owner per release family: 3.6-3.9 children keep their
     * code-object ordinal (legacy positions), later releases their sibling identity. */
    if (s->codes[index].view.mode >= XXBYTE_PYTHON_MODE(3, 6) && s->codes[index].view.mode <= XXBYTE_PYTHON_MODE(3, 9))
        return py_legacy_detached_placeholder(s, w, index);
    if (py_creation_opaque_implicit(s, w, index)) return true;
    if (s->codes[index].view.mode != XXBYTE_PYTHON_MODE(3, 14)) return false;
    if (py314_opaque_position(s, w, index)) return true;
    detached_rollback(s, w, index, size, indent, start, checkpoint);
    return false;
}
/* Direct children of a body, in code-object order. */
static bool detached_child_of(const py_source *s, size_t index, size_t parent)
{
    return index != parent && s->codes[index].parent == parent;
}
/* Marked fallback for one code object printed on its own (console
 * --decompile #N). The signature uses the code object's own names; the body is
 * the annotated disassembly. Never presented as recovered source. */
bool py_print_code_fallback(py_source *s, xdc_writer *w, size_t index)
{
    py_code *c = s->codes + index;
    const char *name = detached_name(s, c);
    char placeholder[32];
    size_t size = w->text.size;
    unsigned indent = w->indent;
    bool start = w->start;
    bool header;
    if (!xdc_writer_comment(w, "FALLBACK code object; body is not recovered source; creation site unknown"))
        return false;
    if (!name || !py_identifier(name))
    {
        snprintf(placeholder, sizeof(placeholder), "_code_%zu", index);
        name = placeholder;
    }
    if (detached_class_body(c))
        header = wr(w, "class ") && wr(w, name) && wr(w, ":\n");
    else
        header = wr(w, (c->view.metadata.flags & (0x80u | 0x200u)) ? "async def " : "def ") && wr(w, name) && wr(w, "(")
            && detached_params(s, w, c) && wr(w, "):\n");
    if (!header)
    {
        w->text.size = size;
        if (w->text.data)
            w->text.data[size] = 0;
        w->indent = indent;
        w->start = start;
        w->text.status = XXDECOMPILER_OK;
        if (!xdc_writer_comment(w, "FALLBACK code object; signature is not faithfully representable") || !wr(w, "...\n"))
            return false;
    }
    else if (!xdc_writer_indent(w, 1))
        return false;
    if (!xdc_writer_comment(w, c->result->reason[0] ? c->result->reason : "body is not recovered source") || !wr(w, "...\n"))
        return false;
    py_disassemble_source(w, s->file, &c->view, &s->print_work);
    if (header && !xdc_writer_indent(w, -1))
        return false;
    return w->text.status == XXDECOMPILER_OK;
}
/* Reproduce the module future flags so the opaque module keeps its compiler
 * flags. Only flags an installed release can set through a future import are
 * reproduced; an unknown future flag refuses the detached module. */
static bool detached_future(xdc_writer *w, const py_code *root)
{
    if (root->view.mode == XXBYTE_PYTHON_MODE(2, 7))
        return py27_print_future(w, root->view.metadata.flags);
    static const struct
    {
        uint32_t flag;
        const char *name;
    } table[] = {
        { 0x1000000u, "annotations" }, { 0x400000u, "barry_as_FLUFL" }, { 0x800000u, "generator_stop" },
        { 0x40000u, "absolute_import" }, { 0x20000u, "division" }, { 0x100000u, "print_function" },
        { 0x200000u, "unicode_literals" }, { 0x80000u, "with_statement" },
    };
    uint32_t flags = root->view.metadata.flags, known = 0x10u; /* nested_scopes: not importable on 3.x */
    /* Before 3.8, the future-flag range is four bits lower. */
    if (root->view.mode <= XXBYTE_PYTHON_MODE(3, 7))
        flags = ((flags & 0x1fe000u) << 4) | (flags & 0x3ffu);
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++)
    {
        known |= table[i].flag;
        if (flags & table[i].flag)
            if (!wr(w, "from __future__ import ") || !wr(w, table[i].name) || !wr(w, "\n"))
                return false;
    }
    /* Any other future bit cannot be reproduced faithfully. */
    if (flags & 0x10u)
        return false;
    (void)known;
    return true;
}
bool py_detached_prelude(py_source *s, xdc_writer *w, size_t index)
{
    return detached_future(w, s->codes + index) && py_binding_import_prelude(s, w);
}
bool py_print_detached_module(py_source *s, xdc_writer *w)
{
    py_code *root = s->codes + s->root;
    bool any = false;
    /* Only produce a detached module when at least one child is printable;
     * otherwise the caller keeps the flat fallback. */
    for (size_t i = 0; i < s->count; i++)
        if (detached_child_of(s, i, s->root) && (detached_name(s, s->codes + i) || s->codes[i].creation_expression))
        {
            any = true;
            break;
        }
    if (!any)
        return false;
    if (!detached_future(w, root) || !py_binding_import_prelude(s, w))
        return false;
    if (!xdc_writer_comment(w, root->result->reason[0] ? root->result->reason : "module body is not recovered source")
        || !wr(w, "...\n"))
        return false;
    py_disassemble_source(w, s->file, &root->view, &s->print_work);
    if (w->text.status != XXDECOMPILER_OK)
        return false;
    root->published = 1;
    for (size_t i = 0; i < s->count; i++)
        if (detached_child_of(s, i, s->root))
            (void)py_print_detached_scope(s, w, i, 0);
    for (size_t i = 0; i < s->count; i++)
        if (s->codes[i].published == 2)
            return w->text.status == XXDECOMPILER_OK;
    return false;
}
