/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* The annotator and the function it annotates are siblings in their parent's
 * constant table. Opaque parents must retain their exact child ordinals too:
 * print a proven pair together at the annotator's position, then skip the
 * already printed function. Only the annotation attachment is known; defaults,
 * decorators and the execution of the opaque parent remain unknown. */
#include "xxdecompiler_python_signature314.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_static_attributes.h"
#include <string.h>
#include <stdio.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define MODE314 XXBYTE_PYTHON_MODE(3, 14)
#define SCOPE_CAP 32768u

typedef struct flag_save { py_expr *expr; uint32_t flags; } flag_save;
typedef struct signature_probe
{
    py_code code;
    xxdecompiler_unit_code_result result;
    flag_save *flags;
    py_expr **seen;
    size_t count, cap, hash_cap, statements;
} signature_probe;

static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool save_expr(py_source *s, signature_probe *p, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || !tick(s)) return false;
    size_t slot = ((uintptr_t)e >> 4) & (p->hash_cap - 1);
    while (p->seen[slot] && p->seen[slot] != e)
    {
        if (!tick(s)) return false;
        slot = (slot + 1) & (p->hash_cap - 1);
    }
    if (p->seen[slot] == e) return true;
    if (p->count == p->cap) return false;
    p->seen[slot] = e;
    p->flags[p->count++] = (flag_save){e, e->flags};
    if (!save_expr(s, p, e->a, depth + 1) || !save_expr(s, p, e->b, depth + 1)
        || !save_expr(s, p, e->c, depth + 1) || !save_expr(s, p, e->type_params, depth + 1)
        || !save_expr(s, p, e->deferred_annotations, depth + 1)) return false;
    for (size_t j = 0; j < e->count && e->items; j++)
        if (!save_expr(s, p, e->items[j], depth + 1)) return false;
    for (py_comp_clause *q = e->clauses; q; q = q->next)
        if (!tick(s) || !save_expr(s, p, q->target, depth + 1) || !save_expr(s, p, q->value, depth + 1)) return false;
    return true;
}
static bool save_suite(py_source *s, signature_probe *p, py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (++p->statements > 8192 || !tick(s) || !save_expr(s, p, st->a, depth + 1)
            || !save_expr(s, p, st->b, depth + 1) || !save_expr(s, p, st->c, depth + 1)
            || !save_suite(s, p, st->body, depth + 1) || !save_suite(s, p, st->orelse, depth + 1)
            || !save_suite(s, p, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!tick(s) || !save_expr(s, p, h->type, depth + 1) || !save_expr(s, p, h->name, depth + 1)
                || !save_suite(s, p, h->body, depth + 1)) return false;
    }
    return true;
}
static signature_probe *save_body(py_source *s, py_code *c)
{
    signature_probe *p = (signature_probe *)xdc_arena_alloc(&s->arena, sizeof(*p));
    if (!p) return NULL;
    memset(p, 0, sizeof(*p));
    p->code = *c;
    p->result = *c->result;
    p->cap = c->norm.count > 4080 ? 8192 : c->norm.count * 2 + 32;
    p->hash_cap = 1;
    while (p->hash_cap < p->cap * 2) p->hash_cap *= 2;
    p->flags = (flag_save *)xdc_arena_alloc(&s->arena, p->cap * sizeof(*p->flags));
    p->seen = (py_expr **)xdc_arena_alloc(&s->arena, p->hash_cap * sizeof(*p->seen));
    if (!p->flags || !p->seen) return NULL;
    memset(p->seen, 0, p->hash_cap * sizeof(*p->seen));
    return save_suite(s, p, c->first, 0) && save_expr(s, p, c->return_value, 0)
        && save_expr(s, p, c->gen_clauses, 0) && save_expr(s, p, c->gen_value, 0) ? p : NULL;
}
static void restore_body(py_code *c, signature_probe *p)
{
    if (!p) return;
    for (size_t j = 0; j < p->count; j++) p->flags[j].expr->flags = p->flags[j].flags;
    *c = p->code;
    *c->result = p->result;
}
static const char *local(py_source *s, const py_code *c, uint32_t slot)
{
    return c->locals && slot < c->view.metadata.fast_count ? py_text(s, c->locals[slot], false) : NULL;
}
static bool constant(py_source *s, const py_code *c, uint32_t slot, xxbyte_python_object *out)
{
    return slot < c->view.metadata.const_count
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, out) == XXBYTE_STATUS_OK;
}
bool py314_annotation_input(py_source *s, py_code *ann)
{
    if (ann->view.mode != MODE314 || ann->exception_count || ann->view.exception_table_size
        || ann->norm.count > SCOPE_CAP || ann->view.metadata.argcount != 1 || ann->view.metadata.posonlyargcount != 1
        || ann->view.metadata.kwonlyargcount || ann->view.metadata.local_count != 1 || ann->view.metadata.cell_count
        || ann->view.metadata.free_count > 64 || ann->view.metadata.fast_count != 1 + ann->view.metadata.free_count
        || !ann->kinds || ann->kinds[0] != 0x22 || !local(s, ann, 0) || strcmp(local(s, ann, 0), "format")
        || !py_input_proof(s, ann)) return false;
    for (uint32_t j = 1; j < ann->view.metadata.fast_count; j++) if (ann->kinds[j] != 128) return false;
    uint32_t pc = 0;
    const py_op *ops = ann->norm.ops;
    if (ann->view.metadata.free_count)
    {
        if (!ann->norm.count || ops[pc].id != OP(COPY_FREE_VARS) || ops[pc].arg != ann->view.metadata.free_count) return false;
        ++pc;
    }
    if (pc >= ann->norm.count || ops[pc].id != OP(RESUME) || ops[pc].arg) return false;
    ++pc;
    if (ann->norm.count - pc < 7) return false;
    for (uint32_t j = pc + 6; j < ann->norm.count; j++)
    {
        if (!tick(s) || !py314_test_input(ann, j)) return false;
    }
    const py_op *g = ops + pc;
    return g[0].id == OP(LOAD_FAST) && g[0].raw.id == OP(LOAD_FAST_BORROW) && !g[0].arg
        && g[1].id == OP(LOAD_SMALL_INT) && g[1].raw_arg == 2
        && g[2].id == OP(COMPARE_OP) && g[2].raw_arg == 132
        && g[3].id == OP(POP_JUMP_IF_FALSE) && g[3].target == pc + 6
        && g[4].offset == g[3].offset + g[3].raw.size + 2
        && g[4].id == OP(LOAD_COMMON_CONSTANT) && g[4].raw_arg == 1
        && g[5].id == OP(RAISE_VARARGS) && g[5].arg == 1;
}
/* The closure is a tuple of the parent's actual cells, in the child's exact
 * free-variable order. This never infers a runtime value for those cells. */
static bool closure(py_source *s, const py_code *parent, const py_code *child, uint32_t first, uint32_t end)
{
    uint32_t count = child->view.metadata.free_count;
    if (!count) return first == end;
    if (count > 64 || end < first || end - first != count + 1 || !parent->kinds || !child->kinds) return false;
    const py_op *ops = parent->norm.ops;
    if (ops[end - 1].id != OP(BUILD_TUPLE) || ops[end - 1].arg != count) return false;
    uint32_t item = first;
    for (uint32_t slot = 0; slot < child->view.metadata.fast_count; slot++)
    {
        if (!tick(s)) return false;
        if (!(child->kinds[slot] & 128u)) continue;
        if (item >= end - 1) return false;
        const py_op *p = ops + item++;
        const char *a = local(s, parent, p->arg), *b = local(s, child, slot);
        if (p->id != OP(LOAD_FAST) || p->raw.id != OP(LOAD_FAST_BORROW) || p->arg >= parent->view.metadata.fast_count
            || !(parent->kinds[p->arg] & (64u | 128u)) || !a || !b || strcmp(a, b)) return false;
    }
    return item == end - 1;
}
static bool stored_name(py_source *s, const py_code *parent, const py_op *p, const char *name)
{
    xxbyte_python_object object;
    const char *text;
    if (p->id == OP(STORE_FAST) || p->id == OP(STORE_DEREF)) text = local(s, parent, p->arg);
    else if (p->id == OP(STORE_NAME) || p->id == OP(STORE_GLOBAL))
    {
        if (xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_NAMES], p->arg, &object) != XXBYTE_STATUS_OK)
            return false;
        text = py_text(s, object, false);
    }
    else return false;
    return text && !strcmp(text, name);
}
static py_expr *signature(py_source *s, size_t index, size_t *target, signature_probe **probe, unsigned depth)
{
    py_code *ann = s->codes + index;
    if (!ann->release314 || ann->parent >= s->count || ann->detached_first < s->count || !py314_annotation_input(s, ann)) return NULL;
    py_code *parent = s->codes + ann->parent;
    if (parent->norm.count > SCOPE_CAP || !py_input_proof(s, parent)) return NULL;
    unsigned siblings = 0;
    for (size_t j = parent->detached_first; j < s->count; j = s->codes[j].detached_next)
    {
        if (!tick(s) || ++siblings > 4096 || s->codes[j].result->outcome == XXDECOMPILER_CODE_FAILED) return NULL;
    }
    const py_op *ops = parent->norm.ops;
    uint32_t site = PY_NO_INDEX;
    for (uint32_t j = 0; j < parent->norm.count; j++)
    {
        xxbyte_python_object object;
        if (!tick(s)) return NULL;
        if (ops[j].id != OP(LOAD_CONST)) continue;
        if (!constant(s, parent, ops[j].arg, &object)) return NULL;
        if (object != ann->view.object) continue;
        if (site != PY_NO_INDEX) return NULL;
        site = j;
    }
    if (site == PY_NO_INDEX || parent->norm.count - site < 5 || ops[site + 1].id != OP(MAKE_FUNCTION)
        || ops[site + 1].arg) return NULL;
    uint32_t at = site + 2, count = ann->view.metadata.free_count;
    if (count)
    {
        if (site < count + 1 || !closure(s, parent, ann, site - count - 1, site)
            || ops[at].id != OP(SET_FUNCTION_ATTRIBUTE) || ops[at].arg != 8) return NULL;
        ++at;
    }
    uint32_t prefix = at;
    while (at < parent->norm.count && ops[at].id == OP(LOAD_FAST))
    {
        if (!tick(s) || at - prefix == 64) return NULL;
        ++at;
    }
    if (at != prefix)
    {
        if (at >= parent->norm.count || ops[at].id != OP(BUILD_TUPLE)) return NULL;
        ++at;
    }
    if (parent->norm.count - at < 4 || ops[at].id != OP(LOAD_CONST) || ops[at + 1].id != OP(MAKE_FUNCTION)
        || ops[at + 1].arg) return NULL;
    xxbyte_python_object object;
    if (!constant(s, parent, ops[at].arg, &object)) return NULL;
    size_t fn_index = ann->detached_next;
    if (fn_index >= s->count || s->codes[fn_index].parent != ann->parent || s->codes[fn_index].view.object != object
        || !(s->codes[fn_index].view.metadata.flags & 1u) || !s->codes[fn_index].release314
        || !py_input_proof(s, s->codes + fn_index) || !closure(s, parent, s->codes + fn_index, prefix, at)) return NULL;
    uint32_t fn_site = at;
    at += 2;
    if (s->codes[fn_index].view.metadata.free_count)
    {
        if (at >= parent->norm.count || ops[at].id != OP(SET_FUNCTION_ATTRIBUTE) || ops[at].arg != 8) return NULL;
        ++at;
    }
    if (at >= parent->norm.count || ops[at].id != OP(SET_FUNCTION_ATTRIBUTE) || ops[at].arg != 16) return NULL;
    ++at;
    uint32_t attributes = 0;
    while (at < parent->norm.count && ops[at].id == OP(SET_FUNCTION_ATTRIBUTE))
    {
        uint32_t bit = ops[at++].arg;
        if (!tick(s) || (bit != 1 && bit != 2) || (attributes & bit)) return NULL;
        attributes |= bit;
    }
    const char *name = py_text(s, s->codes[fn_index].view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (at >= parent->norm.count || !name || !py_identifier(name) || !strcmp(name, "__debug__")
        || !strcmp(name, "__annotate__") || !stored_name(s, parent, ops + at, name)) return NULL;
    /* A second reference, an interior edge or exception boundary could create
     * the pair with a different stack/attribute relationship. Refuse it. */
    uint32_t first = count ? site - count - 1 : site;
    for (uint32_t j = 0; j < parent->norm.count; j++)
    {
        if (!tick(s)) return NULL;
        const py_op *p = ops + j;
        if ((p->flags & PY_JUMP) && p->target > first && p->target <= at) return NULL;
        if (p->id == OP(LOAD_CONST) && j != fn_site)
        {
            if (!constant(s, parent, p->arg, &object)) return NULL;
            if (object == s->codes[fn_index].view.object) return NULL;
        }
        if (j >= first && j <= at && (p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_STOP | PY_RELEASE_SPLIT))) return NULL;
    }
    for (size_t j = 0; j < parent->exception_count; j++)
    {
        const py_exception *e = parent->exceptions + j;
        if ((e->first > first && e->first <= at) || (e->end > first && e->end <= at)
            || (e->target > first && e->target <= at)) return NULL;
    }
    py_expr *fn = py_new_expr(s, PE_FUNCTION), *value = py_new_expr(s, PE_FUNCTION);
    if (!fn || !value) return NULL;
    fn->code = fn_index;
    value->code = index;
    *target = fn_index;
    *probe = save_body(s, s->codes + fn_index);
    if (!*probe || !py_detached_printable(s, fn_index) || !py314_annotations(s, fn, value, depth + 1)) return NULL;
    return fn;
}
int py314_detached_signature(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    if (index >= s->count || depth > 60 || s->codes[index].view.mode != MODE314) return 0;
    py_code *ann = s->codes + index;
    if (!ann->release314) return 0;
    size_t linked = ann->release314->detached_signature_annotation;
    if (linked && linked <= s->count && s->codes[linked - 1].published == 2 && ann->detached && ann->published) return 1;
    const char *name = py_text(s, ann->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name || strcmp(name, "__annotate__")) return 0;
    size_t target = SIZE_MAX;
    signature_probe *probe = NULL;
    py_code *saved = (py_code *)xdc_arena_alloc(&s->arena, sizeof(*saved));
    if (!saved) return 0;
    *saved = *ann;
    bool was_signature = ann->release314->function_signature;
    py_expr *fn = signature(s, index, &target, &probe, depth);
    if (!fn || target >= s->count)
    {
        if (target < s->count) restore_body(s->codes + target, probe);
        *ann = *saved;
        ann->release314->function_signature = was_signature;
        return 0;
    }
    py_code *body = s->codes + target;
    name = py_text(s, body->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    size_t checkpoint = s->print_used;
    if (!xdc_writer_comment(w, "detached annotation signature recovered; defaults and decorators unknown"))
    {
        restore_body(body, probe);
        *ann = *saved;
        ann->release314->function_signature = was_signature;
        return -1;
    }
    py_static_checkpoint attributes;
    bool ok = py_static_begin(s, body, &attributes);
    if (ok)
    {
        ++s->detached_depth;
        ok = py_print_def(s, w, name, fn, depth + 1);
        --s->detached_depth;
        ok = py_static_end(s, body, &attributes, ok && body->published == 2);
    }
    if (!ok)
    {
        py_print_abort(s, target, checkpoint);
        restore_body(body, probe);
        *ann = *saved;
        ann->release314->function_signature = was_signature;
        return -1;
    }
    body->detached = 1;
    ann->published = 2;
    ann->detached = 1;
    ann->release314->detached_signature_function = target + 1;
    body->release314->detached_signature_annotation = index + 1;
    return 1;
}
bool py314_annotation_published(const py_source *s, const py_code *ann)
{
    if (ann->view.mode != MODE314 || ann->state != 2 || !ann->annotation_owner || ann->annotation_owner > s->count) return false;
    const py_code *owner = s->codes + ann->annotation_owner - 1;
    if (owner->published == 2 && owner->class_body && owner->class_annotate == (size_t)(ann - s->codes) + 1) return true;
    return ann->published == 2 && ann->release314 && owner->release314 && owner->published == 2 && owner->detached
        && ann->release314->detached_signature_function == ann->annotation_owner
        && owner->release314->detached_signature_annotation == (size_t)(ann - s->codes) + 1;
}
py_expr *py314_future_annotation(const py_source *s, py_expr *value)
{
    if (!value || value->kind != PE_ANNOTATION || value->code >= s->count) return value;
    const py_code *ann = s->codes + value->code;
    if (ann->view.mode != MODE314 || ann->state != 2 || !ann->release314 || !ann->release314->function_signature
        || !ann->annotation_owner || ann->annotation_owner > s->count || !(ann->view.metadata.flags & 0x1000000u)) return value;
    return value->a;
}
