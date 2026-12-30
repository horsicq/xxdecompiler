/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_review314.h"
#include "xxdecompiler_python_binding.h"
#include "xxdecompiler_python_binding_provenance.h"
#include "xxdecompiler_python_damaged.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define MODE314 XXBYTE_PYTHON_MODE(3, 14)

static bool tick(py_source *s, py_code *c)
{
    if (s->work) { --s->work; return true; }
    py_reason(c->result, NULL, "3.14 original-input review work limit");
    return false;
}
static bool fail(py_code *c, const py_op *p, const char *why)
{
    py_reason(c->result, p, why);
    return false;
}
static bool binding_edge(py_code *c, uint32_t target, uint64_t value,
    uint64_t *incoming, uint8_t *reached, uint8_t *pending)
{
    if (target >= c->norm.count) return false;
    uint32_t block = c->block_at[target];
    if (block >= c->block_count) return false;
    uint64_t next = reached[block] ? incoming[block] & value : value;
    if (!reached[block] || next != incoming[block]) pending[block] = 1;
    incoming[block] = next;
    reached[block] = 1;
    return true;
}
/* Definite binding on normal edges, using the compiler's compact local mask.
 * Nullable comprehension restores and protected flow retain their own models.
 * The fixed point only removes bits once a block has been reached. */
static bool checked_bindings(py_source *s, py_code *c, size_t params, bool saved_locals)
{
    if (saved_locals || c->exception_count || c->view.exception_table_size || !c->block_at || !c->block_first) return true;
    bool needed = false;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + j;
        if (p->flags & PY_SETUP) return true;
        /* Above the compact mask, a late duplicated join can retain a check
         * after a store. Recovery has no proof for that spelling yet. */
        if (p->id == OP(LOAD_FAST_CHECK) && p->arg >= 64)
            for (uint32_t k = j; k && c->block_at[k - 1] == c->block_at[j];)
            {
                if (!tick(s, c)) return false;
                const py_op *prior = c->norm.ops + --k;
                if (prior->arg != p->arg) continue;
                if (prior->id == OP(DELETE_FAST)) break;
                if (prior->id == OP(STORE_FAST) || prior->id == OP(LOAD_FAST_CHECK))
                    return fail(c, p, "3.14 LOAD_FAST_CHECK follows a binding in the same original block");
            }
        needed |= p->id == OP(LOAD_FAST_CHECK) && p->arg < 64;
    }
    if (!needed) return true;
    size_t count = c->block_count;
    if (!count || count > XDC_GRAPH_MAX_BLOCKS || c->norm.count > 32768)
        return fail(c, NULL, "3.14 checked-local binding graph limit");
    uint64_t *incoming = (uint64_t *)xdc_arena_alloc(&s->arena, count * sizeof(*incoming));
    uint8_t *reached = (uint8_t *)xdc_arena_alloc(&s->arena, count), *pending = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    if (!incoming || !reached || !pending) return fail(c, NULL, "3.14 checked-local binding allocation limit");
    memset(incoming, 0, count * sizeof(*incoming));
    memset(reached, 0, count); memset(pending, 0, count);
    incoming[0] = params >= 64 ? UINT64_MAX : (UINT64_C(1) << params) - 1;
    reached[0] = pending[0] = 1;
    for (;;)
    {
        size_t block = 0;
        while (block < count && !pending[block]) { if (!tick(s, c)) return false; ++block; }
        if (block == count) break;
        pending[block] = 0;
        uint32_t first = c->block_first[block], end = block + 1 < count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (first >= end || end > c->norm.count) return fail(c, NULL, "3.14 checked-local block boundary is not proven");
        uint64_t bound = incoming[block];
        for (uint32_t j = first; j < end; j++)
        {
            if (!tick(s, c)) return false;
            const py_op *p = c->norm.ops + j;
            if (p->arg >= 64) continue;
            uint64_t bit = UINT64_C(1) << p->arg;
            if (p->id == OP(STORE_FAST) || p->id == OP(LOAD_FAST_CHECK)) bound |= bit;
            else if (p->id == OP(DELETE_FAST)) bound &= ~bit;
        }
        const py_op *last = c->norm.ops + end - 1;
        if ((last->flags & PY_JUMP) && !binding_edge(c, last->target, bound, incoming, reached, pending))
            return fail(c, last, "3.14 checked-local jump boundary is not proven");
        if (!(last->flags & PY_STOP) && (last->flags & (PY_JUMP | PY_COND)) != PY_JUMP && end < c->norm.count
            && !binding_edge(c, end, bound, incoming, reached, pending)) return false;
    }
    for (size_t block = 0; block < count; block++)
    {
        if (!reached[block]) continue;
        uint64_t bound = incoming[block];
        uint32_t end = block + 1 < count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        for (uint32_t j = c->block_first[block]; j < end; j++)
        {
            if (!tick(s, c)) return false;
            const py_op *p = c->norm.ops + j;
            if (p->arg >= 64) continue;
            uint64_t bit = UINT64_C(1) << p->arg;
            if (p->id == OP(LOAD_FAST_CHECK) && (bound & bit))
                return fail(c, p, "3.14 LOAD_FAST_CHECK reads a definitely-bound local across original control-flow edges");
            if (p->id == OP(STORE_FAST) || p->id == OP(LOAD_FAST_CHECK)) bound |= bit;
            else if (p->id == OP(DELETE_FAST)) bound &= ~bit;
        }
    }
    return true;
}
static const char *header_reason(py_source *s, py_code *c)
{
    if (c->view.mode != MODE314) return NULL;
    uint32_t flags = c->view.metadata.flags;
    /* NOFREE is obsolete; NO_MONITORING_EVENTS is set by runtime tools, not
     * by compile(). Keep the two new compiler bits for docstrings/methods. */
    if (flags & ~(0x2bfu | 0x1fe0000u | 0xc000000u))
        return "3.14 code flags include a non-compiler bit (NOFREE or NO_MONITORING_EVENTS)";
    bool nested = false;
    size_t ancestor = c->parent;
    for (unsigned depth = 0; ancestor < s->count; depth++)
    {
        if (depth == 64 || !tick(s, c)) return "3.14 lexical flag proof depth/work limit";
        const py_code *up = s->codes + ancestor;
        /* Generic parameter scopes are functions too: they are transparent
         * to co_qualname, but still contribute CO_NESTED. */
        nested |= (up->view.metadata.flags & 1u) != 0;
        ancestor = up->parent;
    }
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    /* Inlined comprehensions can leave an implicit child's nested flag even
     * when its direct marshal parent is the module. Keep that history with
     * its own proof, while checking ordinary implicit creation contexts. */
    bool implicit = name && name[0] == '<' && strcmp(name, "<module>");
    bool inline_parent = false;
    if (implicit && c->parent < s->count)
    {
        const py_code *up = s->codes + c->parent;
        for (uint32_t j = 0; j < up->norm.count; j++)
        {
            if (!tick(s, c)) return "3.14 implicit nesting proof work limit";
            if (up->norm.ops[j].raw.id == OP(LOAD_FAST_AND_CLEAR)) { inline_parent = true; break; }
        }
    }
    if (name && (name[0] != '<' || (implicit && !inline_parent))
        && ((flags & 0x10u) != 0) != ((flags & 1u) && nested))
        return "3.14 CO_NESTED flag disagrees with the original lexical parents";
    bool helper = name && !strcmp(name, "__annotate__") && c->view.metadata.argcount == 1
        && c->view.metadata.posonlyargcount == 1 && c->kinds && c->kinds[0] == 0x22;
    bool method = false;
    if ((flags & 1u) && !helper && !c->type_scope && name
        && c->parent < s->count && c->parent != s->root)
    {
        const py_code *up = s->codes + c->parent;
        if (!(up->view.metadata.flags & 1u))
            for (uint32_t j = 0; j + 1 < up->norm.count; j++)
            {
                if (!tick(s, c)) return "3.14 method flag proof work limit";
                xxbyte_python_object object;
                if (up->norm.ops[j].id == OP(LOAD_CONST) && up->norm.ops[j + 1].id == OP(MAKE_FUNCTION)
                    && xxbyte_python_object_child(s->file, up->view.members[XXBYTE_PYTHON_CODE_CONSTS], up->norm.ops[j].arg,
                        &object) == XXBYTE_STATUS_OK && object == c->view.object)
                {
                    uint32_t at = j + 2;
                    while (at < up->norm.count && up->norm.ops[at].id == OP(SET_FUNCTION_ATTRIBUTE))
                    {
                        if (!tick(s, c)) return "3.14 method flag proof work limit";
                        ++at;
                    }
                    bool alias = at + 1 < up->norm.count && up->norm.ops[at].id == OP(BUILD_TUPLE)
                        && up->norm.ops[at].arg == 3 && up->norm.ops[at + 1].id == OP(CALL_INTRINSIC_1)
                        && up->norm.ops[at + 1].raw_arg == 11;
                    method |= !alias;
                }
            }
    }
    if (((flags & 0x8000000u) != 0) != method)
        return "3.14 CO_METHOD flag disagrees with the original class creation site";
    return NULL;
}
bool py314_review_interfaces(py_source *s)
{
    if (s->root >= s->count || s->codes[s->root].view.mode != MODE314) return true;
    for (size_t i = 0; i < s->count; i++)
    {
        if (!tick(s, s->codes + i)) return false;
        const char *why = header_reason(s, s->codes + i);
        if (!why) continue;
        for (size_t j = 0; j < s->count; j++)
        {
            if (!tick(s, s->codes + j)) return false;
            s->codes[j].damaged_refused = true;
            py_reason(s->codes[j].result, NULL, why);
        }
        return true;
    }
    return true;
}
bool py314_review_input(py_source *s, py_code *c)
{
    if (c->view.mode != MODE314) return true;
    uint32_t flags = c->view.metadata.flags;

    /* A parameter never cleared anywhere in the original code is bound at
     * every reachable read. LOAD_FAST_CHECK cannot be regenerated for it.
     * Do not infer this across DELETE_FAST or comprehension save/restore. */
    size_t params = (size_t)c->view.metadata.argcount + c->view.metadata.kwonlyargcount
        + ((flags & 4u) != 0) + ((flags & 8u) != 0);
    if (params > c->view.metadata.fast_count) return false;
    uint8_t *cleared = (uint8_t *)xdc_arena_alloc(&s->arena, params ? params : 1);
    if (!cleared) return fail(c, NULL, "3.14 original-input review allocation limit");
    memset(cleared, 0, params ? params : 1);
    bool saved_locals = false, checks_local = false, creates_function = false;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + j;
        /* Check the original marker before loop recovery can absorb it. */
        if (p->raw.id == OP(NOP) && p->raw_arg)
            return fail(c, p, "3.14 NOP has a nonzero operand");
        checks_local |= p->id == OP(LOAD_FAST_CHECK);
        creates_function |= p->id == OP(MAKE_FUNCTION);
        saved_locals |= p->id == OP(LOAD_FAST_AND_CLEAR);
        if ((p->id == OP(DELETE_FAST) || p->id == OP(LOAD_FAST_AND_CLEAR)) && p->arg < params) cleared[p->arg] = 1;
    }
    /* Input proof is repeated for each candidate region. Neither the
     * second pass nor the binding graph can add a check without these
     * instructions. Keep the work bound proportional to the actual proof. */
    if (!checks_local && !creates_function) return true;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + j;
        if (p->id == OP(LOAD_FAST_CHECK) && p->arg < params && p->arg < 64 && !cleared[p->arg])
            return fail(c, p, "3.14 LOAD_FAST_CHECK reads an always-bound parameter");
        if (p->id != OP(MAKE_FUNCTION) || !j || c->norm.ops[j - 1].id != OP(LOAD_CONST)) continue;
        xxbyte_python_object object;
        xxbyte_python_code_view child;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[j - 1].arg,
                &object) != XXBYTE_STATUS_OK || xxbyte_python_object_code_view(s->file, object, &child) != XXBYTE_STATUS_OK)
            continue; /* Existing typed creation checks reject non-code values. */
        bool attached = j + 1 < c->norm.count && c->norm.ops[j + 1].id == OP(SET_FUNCTION_ATTRIBUTE)
            && c->norm.ops[j + 1].arg == 8;
        if (attached != (child.metadata.free_count != 0))
            return fail(c, p, "3.14 MAKE_FUNCTION closure attribute 8 does not match the child free variables");
    }
    return !checks_local || checked_bindings(s, c, params, saved_locals);
}
bool py314_review_annotation_constants(py_source *s, py_code *c)
{
    if (c->view.mode != MODE314 || !(c->view.metadata.flags & 0x1000000u)) return true;
    size_t count = c->view.metadata.const_count;
    if (!count || count > 32768)
        return fail(c, NULL, "3.14 future annotation constant table limit");
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    if (!seen) return fail(c, NULL, "3.14 future annotation constant allocation limit");
    memset(seen, 0, count);
    seen[0] = 1; /* The exact format guard owns integer 2. */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!tick(s, c)) return false;
        const py_op *p = c->norm.ops + j;
        if (p->id == OP(LOAD_CONST) && p->arg < count) seen[p->arg] = 1;
    }
    for (size_t j = 0; j < count; j++)
        if (!tick(s, c) || !seen[j])
            return fail(c, NULL, "3.14 future annotation helper has an unused constant slot");
    return true;
}
static bool printed_import(py_source *s, py_code *c, const py_stmt *st, const char *name, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!tick(s, c)) return false;
        if (st->kind == PS_IMPORT && st->a && st->b && py_damaged_import(s, st))
        {
            if (st->a->kind == PE_NAME && st->a->text && !strcmp(st->a->text, name)) return true;
            if (st->a->kind == PE_TUPLE && st->a->items)
                for (size_t j = 0; j < st->a->count; j++)
                {
                    if (!tick(s, c)) return false;
                    const py_expr *a = st->a->items[j];
                    if (a && a->kind == PE_NAME && a->text && !strcmp(a->text, name)) return true;
                }
        }
        if (st->kind == PS_DEF) continue; /* A nested scope's import is not a module symbol. */
        if (printed_import(s, c, st->body, name, depth + 1) || printed_import(s, c, st->orelse, name, depth + 1)
            || printed_import(s, c, st->finalbody, name, depth + 1)) return true;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!tick(s, c)) return false;
            else if (printed_import(s, c, h->body, name, depth + 1)) return true;
    }
    return false;
}
static bool lambda_import(py_source *s, py_code *c, py_expr *call)
{
    if (s->root >= s->count || !call->a || call->a->kind != PE_ATTR || !call->a->a) return false;
    const py_expr *receiver = call->a->a;
    if (receiver->kind != PE_NAME || !receiver->text || receiver->first_op >= c->norm.count
        || c->norm.ops[receiver->first_op].id != OP(LOAD_GLOBAL)
        || (c->norm.ops[receiver->first_op].flags & PY_NULL)) return false;
    py_code *module = s->codes + s->root;
    /* A real import in the printed module retains the compiler symbol even
     * inside try/else. This is a source fact, not a runtime value or binding
     * identity. Never borrow it from an opaque parent or a synthetic prelude. */
    return module->state == 2 && !(module->view.metadata.flags & 1u) && (s->root_printing || module->published == 2)
        && py_input_proof(s, module) && py_binding_import_symbol(s, receiver->text)
        && printed_import(s, c, module->first, receiver->text, 0);
}
static bool lambda_binding(py_source *s, py_code *c, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || !tick(s, c)) return false;
    if (e->kind == PE_CALL && (e->flags & PY_BIND_PLAIN_CALL) && !(e->flags & PY_BIND_SOURCE_CALL))
    {
        if (!lambda_import(s, c, e)) return fail(c, NULL, "3.14 inline lambda callee requires a detached anchor spelling");
        e->flags &= ~PY_BIND_PLAIN_CALL;
    }
    if (e->kind == PE_ATTR && (e->flags & PY_BIND_SUPER_BASE))
        return fail(c, NULL, "3.14 inline lambda callee requires a detached anchor spelling");
    if (!lambda_binding(s, c, e->a, depth + 1) || !lambda_binding(s, c, e->b, depth + 1)
        || !lambda_binding(s, c, e->c, depth + 1)) return false;
    for (size_t j = 0; j < e->count && e->items; j++)
        if (!lambda_binding(s, c, e->items[j], depth + 1)) return false;
    for (const py_comp_clause *q = e->clauses; q; q = q->next)
        if (!tick(s, c) || !lambda_binding(s, c, q->target, depth + 1)
            || !lambda_binding(s, c, q->value, depth + 1)) return false;
    return true;
}
bool py314_review_lambda(py_source *s, py_code *c)
{
    if (c->view.mode != MODE314) return true;
    return py_input_proof(s, c) && py_binding_context(s, c)
        && (s->detached_depth || lambda_binding(s, c, c->return_value, 0));
}
