/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_history55.h"
#include "xxdecompiler_python_legacy_provenance.h"
#include "xxdecompiler_python_k77.h"
#include "xxdecompiler_python_k83.h"
#include "xxdecompiler_python_k93.h" /* K93 */
#include "xxdecompiler_python_k70.h"
#include "xxdecompiler_python_k84.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

/* Before LOAD_ASSERTION_ERROR, the compiler used LOAD_GLOBAL even in a
 * module assertion. In functions the same bytecode can spell an explicit
 * conditional raise. Prefer assert for this exact compiler protocol. */
bool py_legacy_assert_prepare(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 8)) return true;
    if (!c->view.metadata.name_count) return true;
    if (c->norm.count == SIZE_MAX) return false;
    uint8_t *incoming = (uint8_t *)xdc_arena_alloc(&s->arena, c->norm.count + 1);
    if (!incoming) return false;
    memset(incoming, 0, c->norm.count + 1);
    for (size_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + i;
        if ((p->flags & PY_JUMP) && p->target <= c->norm.count && incoming[p->target] < 2) ++incoming[p->target];
    }
    for (size_t i = 0; i + 2 < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        py_op *branch = c->norm.ops + i, *load = branch + 1;
        if (branch->id != OP(POP_JUMP_IF_TRUE) || branch->target <= i + 2 || branch->target > c->norm.count
            || load->id != OP(LOAD_GLOBAL)) continue;
        /* Shared condition exits need the ordinary Boolean region recovery
         * first. The statement pass then lifts its conditional raise. */
        if (incoming[i + 1] || incoming[branch->target] > 1) continue;
        py_op *raise = c->norm.ops + branch->target - 1;
        if (raise->id != OP(RAISE_VARARGS) || raise->arg != 1) continue;
        /* An assertion has no variadic/keyword constructor call. Its optional
         * message is one ordinary positional argument, even when that message
         * itself contains an expanded call. */
        if (raise != load + 1 && ((raise - 1)->raw.id != OP(CALL_FUNCTION) || (raise - 1)->raw_arg != 1)) continue;
        xxbyte_python_object object;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], load->arg, &object) != XXBYTE_STATUS_OK)
            return false;
        const char *name = py_text(s, object, false);
        if (!name || strcmp(name, "AssertionError")) continue;
        bool linear = true;
        for (size_t j = i + 2; j + 1 < branch->target; j++)
        {
            if (!s->work) return false;
            --s->work;
            if (c->norm.ops[j].flags & (PY_JUMP | PY_STOP)) { linear = false; break; }
        }
        if (linear && !py_legacy_explicit_raise(s, c, load)) load->id = OP(LOAD_ASSERTION_ERROR);
    }
    return true;
}

bool py_legacy_comp_input(py_source *s, const py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)
        || c->view.metadata.argcount != 1 || c->view.metadata.posonlyargcount || c->view.metadata.kwonlyargcount
        || (c->view.metadata.flags & 12u) || !c->view.metadata.fast_count) return false;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    const char *input = py_text(s, c->locals[0], false);
    return py_comprehension_name(name) && input && !strcmp(input, ".0");
}

static bool legacy_tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
/* A direct conditional backedge has no source continue instruction. Printing
 * it as an explicit continue adds a jump on these compilers. Only fold the
 * synthetic, unowned continue; a real owned continue keeps its source form. */
static bool legacy_filters(py_source *s, py_code *c, py_stmt *first, bool loop, unsigned depth)
{
    if (depth > 64) return false;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!legacy_tick(s)) return false;
        if (loop && st->kind == PS_IF && !st->orelse && st->body
            && st->body->kind == PS_CONTINUE && !st->body->next)
        {
            bool direct = false, owned = false;
            for (size_t i = 0; i < c->norm.count; i++)
            {
                if (!legacy_tick(s)) return false;
                const py_op *p = c->norm.ops + i;
                owned |= c->owners[i] == st->body->identity;
                direct |= c->owners[i] == st->identity && (p->flags & PY_COND) && p->target <= i;
            }
            if (direct && !owned)
            {
                if (!st->next)
                {
                    py_reason(c->result, NULL, "legacy suspension has a terminal conditional latch without a source proof");
                    return false;
                }
                py_expr *test = st->a;
                if (test && test->kind == PE_UNARY && test->text && !strcmp(test->text, "not ")) test = test->a;
                else
                {
                    py_expr *inverse = py_new_expr(s, PE_UNARY);
                    if (!inverse) return false;
                    inverse->text = "not ";
                    inverse->a = test;
                    test = inverse;
                }
                st->a = test;
                st->body = st->next;
                st->next = NULL;
            }
        }
        if (!legacy_filters(s, c, st->body, loop || st->kind == PS_FOR || st->kind == PS_WHILE, depth + 1)
            || !legacy_filters(s, c, st->orelse, loop, depth + 1)) return false;
    }
    return true;
}

static bool legacy_guard(py_source *s, py_code *c, bool detached)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)) return true;
    bool enabled = c->norm.generator;
    unsigned generators = 0;
    /* A module/class assertion previously had no faithful LOAD_GLOBAL spelling
     * in the generic conditional-raise path. Do not expose another unproven
     * release protocol when recovering that enclosing body. */
    if (!(c->view.metadata.flags & 1u))
        for (size_t i = 0; i < c->norm.count; i++)
        {
            if (!legacy_tick(s)) goto limit;
            if (c->norm.ops[i].id == OP(LOAD_ASSERTION_ERROR) && c->norm.ops[i].raw.id == OP(LOAD_GLOBAL))
            { enabled = true; break; }
        }
    for (size_t i = c->detached_first; i < s->count; i = s->codes[i].detached_next)
    {
        if (!legacy_tick(s)) goto limit;
        const py_code *child = s->codes + i;
        if (child->genexpr && child->creation_count)
        {
            enabled = true;
            if ((++generators > 1 || child->creation_count > 1) && !py_history55_genlines(s, c))
            {
                py_reason(c->result, NULL, "legacy sibling generator expressions require compiler line-identity preservation");
                return false;
            }
        }
    }
    if (detached && c->parent < s->count)
    {
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        for (size_t i = s->codes[c->parent].detached_first; name && i < s->count; i = s->codes[i].detached_next)
        {
            if (!legacy_tick(s)) goto limit;
            const py_code *other = s->codes + i;
            const char *other_name = py_text(s, other->view.members[XXBYTE_PYTHON_CODE_NAME], false);
            if (other->view.object != c->view.object && other_name && !strcmp(name, other_name)) { enabled = true; break; }
        }
    }
    if (!enabled) return true;
    if (c->norm.generator && c->exception_count && !py_k70_async_only(s, c)
        && !py_k77_suspension(s, c) /* K77 */
        && !py_k83_suspension_except(s, c) /* K83 */
        && !py_k93_suspension_except(s, c)) /* K93 */
    {
        py_reason(c->result, NULL, "legacy suspension across an exception-protected region lacks a resume/exit proof");
        return false;
    }
    /* Expanded-call packs, MAP_ADD order and release-safe assignment chains
     * are owned by the release adapters (legacy_proof, syntax); they apply
     * to every recovered scope, including the ones enabled here. */
    return true;
limit:
    py_reason(c->result, NULL, "legacy suspension source proof exceeds its work/depth limit");
    return false;
}
bool py_legacy_finish(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9)) return true;
    if (!py_k70_lines(s, c)) return false;
    if (!py_k77_cell_order(s, c)) return false; /* K77 */
    if (!py_legacy_assert_finish(s, c) || !py_legacy_proof_not(s, c) || !py_legacy_proof_lines(s, c)) return false;
    if (!py_legacy_provenance_finish(s, c)) return false; /* K63 */
    if (!py_legacy_handler_statements(s, c)) return false;
    if (!py_k84_finish(s, c)) return false; /* K84 */
    if (c->norm.generator && !c->genexpr && !c->exception_count && !legacy_filters(s, c, c->first, false, 0))
    {
        py_reason(c->result, NULL, "legacy suspension filter recovery exceeds its source proof");
        return false;
    }
    return legacy_guard(s, c, false);
}
bool py_legacy_detached_safe(py_source *s, py_code *c)
{
    return legacy_guard(s, c, true);
}
