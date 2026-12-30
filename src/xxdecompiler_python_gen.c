/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_history55.h"
#include "xxdecompiler_python_static_attributes.h"
#include "xxdecompiler_python_gen_tail.h"
#include "xxdecompiler_python_precedence.h"
#include "xxdecompiler_python_syntax.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_k83.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

/* Protocol recognition is deliberately separate from the release normalizer.
 * Raw instructions and offsets survive every claim. General exception regions
 * are not removed here. A private graph view omits only proven protocol entries. */
static bool read_varint(const uint8_t *bytes, size_t size, size_t *at, uint32_t *value)
{
    uint32_t x = 0;
    unsigned steps = 0;
    uint8_t b;
    do
    {
        if (*at >= size || ++steps > 6 || x > (UINT32_MAX >> 6)) return false;
        b = bytes[(*at)++];
        x = (x << 6) | (b & 63);
    } while (b & 64);
    *value = x;
    return true;
}
static bool none_at(py_source *s, py_code *c, const py_op *p)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return p->id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool back(const py_op *p)
{
    return p->id == OP(JUMP_BACKWARD) || p->id == OP(JUMP_BACKWARD_NO_INTERRUPT) || p->id == OP(JUMP_ABSOLUTE);
}
static void machinery(py_op *p)
{
    p->id = OP(NOP);
    p->flags = PY_GEN_SKIP;
}
static bool match_length_test(py_source *s, py_code *c, size_t branch)
{
    if (branch < 3) return false;
    const py_op *ops = c->norm.ops, *compare = ops + branch - 1;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    /* GET_LEN produces a built-in integer. Its comparison with an integer
     * literal is Boolean even without 3.13's explicit conversion bit. The
     * match recognizer still proves the surrounding pattern and cleanup. */
    if (compare->id != OP(COMPARE_OP) || (compare->arg != 2 && compare->arg != 5)
        || ops[branch - 3].id != OP(GET_LEN)) return false;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && ops[branch - 2].id == OP(LOAD_SMALL_INT))
        return ops[branch - 2].raw_arg <= 255;
    return ops[branch - 2].id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS],
            ops[branch - 2].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK
        && (d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
        && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value >= 0;
}
bool py_gen_prepare(py_source *s, py_code *c, xxbyte_python_code_view *graph_view)
{
    py_norm *n = &c->norm;
    py_op *ops = n->ops;
    uint32_t mode = c->view.mode, flags = c->view.metadata.flags & (0x20u | 0x80u | 0x200u);
    size_t first = 0, resume, wrapper = n->count, at = 0;
    uint8_t *coverage, *hidden, *table;
    size_t table_size = 0;
    uint32_t *cleanup, *async_end, *async_depth;
    bool yielded = false;
    const py_op *refusal = NULL;
    c->gen_dead_at = PY_NO_INDEX;
    *graph_view = c->view;
    if (!py_legacy_assert_prepare(s, c)) goto limit;
    if (!flags) return true;
    if ((flags != 0x20u && flags != 0x80u && flags != 0x200u) || (c->view.metadata.flags & 0x100u)) goto invalid;
    n->generator = true;
    c->suspension_level = 1;
    {
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        c->genexpr = name && !strcmp(name, "<genexpr>");
        if (c->genexpr && ((flags != 0x20u && flags != 0x200u) || c->view.metadata.argcount != 1 || c->view.metadata.posonlyargcount || c->view.metadata.kwonlyargcount
                || (c->view.metadata.flags & 12u))) goto invalid;
    }
    coverage = (uint8_t *)xdc_arena_alloc(&s->arena, n->count);
    hidden = (uint8_t *)xdc_arena_alloc(&s->arena, n->count);
    cleanup = (uint32_t *)xdc_arena_alloc(&s->arena, n->count * sizeof(*cleanup));
    async_end = (uint32_t *)xdc_arena_alloc(&s->arena, n->count * sizeof(*async_end));
    async_depth = (uint32_t *)xdc_arena_alloc(&s->arena, n->count * sizeof(*async_depth));
    table = (uint8_t *)xdc_arena_alloc(&s->arena, c->view.exception_table_size ? c->view.exception_table_size : 1);
    if (!coverage || !hidden || !cleanup || !async_end || !async_depth || !table) goto limit;
    memset(coverage, 0, n->count);
    memset(hidden, 0, n->count);
    for (size_t i = 0; i < n->count; i++) cleanup[i] = async_end[i] = PY_NO_INDEX;
    while (first < n->count && (ops[first].id == OP(COPY_FREE_VARS) || ops[first].id == OP(MAKE_CELL))) ++first;
    if (mode >= XXBYTE_PYTHON_MODE(3, 6) && mode <= XXBYTE_PYTHON_MODE(3, 9))
    {
        /* Suspension starts in the body; GEN_START was added in 3.10. */
        resume = first;
    }
    else if (mode == XXBYTE_PYTHON_MODE(3, 10))
    {
        if (first >= n->count || ops[first].id != OP(GEN_START)
            || ops[first].arg != (flags == 0x80u ? 1u : flags == 0x200u ? 2u : 0u)) goto invalid;
        hidden[first++] = 1;
        resume = first;
    }
    else
    {
        if (first + 2 >= n->count || ops[first].id != OP(RETURN_GENERATOR) || ops[first + 1].id != OP(POP_TOP)
            || ops[first + 2].id != OP(RESUME) || ops[first + 2].arg) goto invalid;
        hidden[first] = hidden[first + 1] = 1;
        resume = first + 2;
    }
    if (mode >= XXBYTE_PYTHON_MODE(3, 12) && mode <= XXBYTE_PYTHON_MODE(3, 13)
        && flags == 0x20u && c->view.exception_table_size == 0)
    {
        const char *code_name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (code_name && !strcmp(code_name, "<lambda>") && n->count == resume + 5
            && ops[resume].id == OP(RESUME) && ops[resume].arg == 0
            && ops[resume + 1].id == OP(LOAD_CONST) && ops[resume + 2].id == OP(YIELD_VALUE)
            && ops[resume + 3].id == OP(RESUME) && ops[resume + 3].arg == 1
            && ops[resume + 4].id == OP(RETURN_VALUE))
        {
            /* An expression-body generator lambda returns the yield value and
             * has no cleanup wrapper or exception table. */
            c->suspension_level = 0;
            hidden[resume + 3] = 1;
            ops[resume + 2].flags |= PY_GEN_EXPR;
            for (size_t i = 0; i < n->count; ++i)
                if (hidden[i]) machinery(ops + i);
            graph_view->exception_table = table;
            graph_view->exception_table_size = 0;
            return true;
        }
    }
    if (mode >= XXBYTE_PYTHON_MODE(3, 12))
    {
        if (n->count < 2 || ops[n->count - 2].id != OP(CALL_INTRINSIC_1) || ops[n->count - 2].arg != 3
            || ops[n->count - 1].id != OP(RERAISE) || ops[n->count - 1].arg != 1) goto invalid;
        wrapper = n->count - 2;
        hidden[wrapper] = hidden[wrapper + 1] = 1;
    }
    /* Read the unchanged ordered table and classify exactly two handler kinds. */
    while (at < c->view.exception_table_size)
    {
        uint32_t begin, length, target, dl;
        size_t entry = at;
        if (!s->work) goto limit;
        --s->work;
        if (!read_varint(c->view.exception_table, c->view.exception_table_size, &at, &begin)
            || !read_varint(c->view.exception_table, c->view.exception_table_size, &at, &length)
            || !read_varint(c->view.exception_table, c->view.exception_table_size, &at, &target)
            || !read_varint(c->view.exception_table, c->view.exception_table_size, &at, &dl)
            || !length || begin >= n->units || length >= n->units - begin || target >= n->units - 1
            || n->offsets[begin] == PY_NO_INDEX || n->offsets[begin + length] == PY_NO_INDEX
            || n->offsets[target] == PY_NO_INDEX) goto invalid;
        uint32_t b = n->offsets[begin], e = n->offsets[begin + length], t = n->offsets[target];
        if (mode >= XXBYTE_PYTHON_MODE(3, 12) && t == wrapper && dl == 1 && b >= resume && e <= wrapper)
        {
            for (uint32_t i = b; i < e; i++)
            {
                if (!s->work) goto limit;
                --s->work;
                if (coverage[i]) goto invalid;
                coverage[i] = 1;
            }
        }
        else if (mode >= XXBYTE_PYTHON_MODE(3, 12) && e == b + 1 && ops[b].id == OP(YIELD_VALUE)
            && t + 1 < wrapper && ops[t].id == OP(CLEANUP_THROW)
            && (back(ops + t + 1) || ops[t + 1].id == OP(END_SEND)) && !(dl & 1)
            && dl >= 4 && cleanup[b] == PY_NO_INDEX)
        {
            cleanup[b] = t;
            ops[b].gen_depth = dl >> 1;
            if (hidden[t] || hidden[t + 1]) goto invalid;
            hidden[t] = 1;
            if (back(ops + t + 1)) hidden[t + 1] = 1;
        }
        else
        {
            /* Keep general entries byte-for-byte and in order for the one
             * exceptional graph and J5's exact handler/restore claims. Only
             * proven suspension entries above belong to this recognizer. */
            if (t >= wrapper || ops[t].id == OP(CLEANUP_THROW)) goto invalid;
            bool async_cleanup = ops[t].id == OP(END_ASYNC_FOR) && !(dl & 1) && dl >= 2;
            if (!async_cleanup)
            {
                memcpy(table + table_size, c->view.exception_table + entry, at - entry);
                table_size += at - entry;
            }
            for (uint32_t i = b; i < e; i++)
            {
                if (!s->work) goto limit;
                --s->work;
                if (coverage[i]) goto invalid;
                coverage[i] = 2;
                if (async_cleanup) async_end[i] = t, async_depth[i] = dl >> 1;
            }
        }
    }
    for (size_t i = resume; i < wrapper; i++)
    {
        py_op *p = ops + i;
        refusal = p;
        if (!s->work) goto limit;
        --s->work;
        if (p->id == OP(GET_AITER) && py_k83_aiter_await(s, c, (uint32_t)i)) { hidden[i + 1] = hidden[i + 2] = 1; i += 2; continue; } /* K83 */
        if (p->id != OP(GET_YIELD_FROM_ITER) && p->id != OP(GET_AWAITABLE) && p->id != OP(GET_ANEXT)) continue;
        bool anext = p->id == OP(GET_ANEXT), await = p->id == OP(GET_AWAITABLE) || anext;
        if ((await && (flags == 0x20u || (!anext && p->arg > 2))) || (!await && flags != 0x20u)
            || i + 2 >= wrapper || !none_at(s, c, ops + i + 1)) goto invalid;
        size_t end;
        if (mode <= XXBYTE_PYTHON_MODE(3, 10))
        {
            if (ops[i + 2].id != OP(YIELD_FROM)) goto invalid;
            end = i + 2;
        }
        else
        {
            if (i + 5 >= wrapper || ops[i + 2].id != OP(SEND)
                || ops[i + 3].id != OP(YIELD_VALUE) || ops[i + 4].id != OP(RESUME)
                || ops[i + 4].arg != (await ? 3u : 2u) || !back(ops + i + 5) || ops[i + 5].target != i + 2) goto invalid;
            end = i + 5;
            if (mode >= XXBYTE_PYTHON_MODE(3, 12))
            {
                uint32_t h = cleanup[i + 3];
                size_t finish = i + 6;
                if (finish < wrapper && ops[finish].id == OP(CLEANUP_THROW))
                {
                    if (h != finish) goto invalid;
                    ++finish;
                }
                else if (h == PY_NO_INDEX || !back(ops + h + 1) || ops[h + 1].target != finish) goto invalid;
                if (finish >= wrapper || ops[finish].id != OP(END_SEND) || ops[i + 2].target != finish
                    || (mode >= XXBYTE_PYTHON_MODE(3, 13) ? ops[i + 3].arg != 1
                        : ops[i + 3].arg < 2 || ops[i + 3].arg > 64)) goto invalid;
                p->gen_depth = ops[i + 3].gen_depth;
                end = finish;
            }
            else if (ops[i + 2].target != i + 6) goto invalid;
        }
        p->flags |= PY_GEN_EXPR;
        /* 3.14 traces the successful async-iteration edge after END_SEND.
         * Await and yield-from have the same suspension tail without this
         * marker. The normalizer admits the location; this complete protocol
         * proof decides whether the compiler will recreate the marker. */
        if (mode == XXBYTE_PYTHON_MODE(3, 14))
        {
            size_t marker = (size_t)ops[end].offset + ops[end].raw.size;
            bool traced = marker < c->view.metadata.code_size
                && !strcmp(xxbyte_python_opname(mode, c->view.code[marker]), "NOT_TAKEN");
            bool inlined_async_comp = false;
            if (!traced && anext)
            {
                if (c->genexpr) inlined_async_comp = true;
                else
                {
                    /* PEP 709 inlines an async comprehension into its async
                     * function. Its header saves loop variables with
                     * LOAD_FAST_AND_CLEAR between GET_AITER and GET_ANEXT and
                     * omits the statement-loop NOT_TAKEN marker. */
                    for (size_t j = i, steps = 0; j && steps < 256; steps++)
                    {
                        if (!s->work) goto limit;
                        --s->work;
                        const py_op *q = ops + --j;
                        if (q->flags & (PY_JUMP | PY_STOP | PY_SETUP)) break;
                        if (q->id != OP(GET_AITER)) continue;
                        for (size_t k = j + 1; k < i; k++)
                            if (ops[k].id == OP(LOAD_FAST_AND_CLEAR)) inlined_async_comp = true;
                        break;
                    }
                }
            }
            if (traced != anext && !inlined_async_comp)
            {
                py_reason(c->result, ops + end, "3.14 suspension NOT_TAKEN lacks matching async-iteration provenance");
                return false;
            }
        }
        if (anext)
        {
            uint32_t finish = async_end[i];
            bool legacy_async = false; /* K83 */
            if (mode >= XXBYTE_PYTHON_MODE(3, 8) && mode <= XXBYTE_PYTHON_MODE(3, 10))
            {
                if (!i || ops[i - 1].id != OP(SETUP_FINALLY) || end + 1 >= wrapper || ops[end + 1].id != OP(POP_BLOCK)) goto invalid;
                finish = ops[i - 1].target;
                hidden[i - 1] = hidden[end + 1] = 1;
                for (size_t j = end + 2; j < finish; j++)
                    if ((ops[j].flags & PY_JUMP) && ops[j].target == i - 1) ops[j].target = (uint32_t)i;
            }
            else if (mode <= XXBYTE_PYTHON_MODE(3, 7)) /* K83: legacy async-for protocol */
            {
                if (!py_k83_legacy_anext(s, c, (uint32_t)i, (uint32_t)wrapper, hidden, &finish) || finish >= wrapper) goto invalid;
                legacy_async = true;
            }
            if (!legacy_async && (finish == PY_NO_INDEX || finish <= end || ops[finish].id != OP(END_ASYNC_FOR))) goto invalid;
            if (mode >= XXBYTE_PYTHON_MODE(3, 11))
                for (size_t j = i; j <= end; j++)
                    if (ops[j].raw.id != OP(YIELD_VALUE) && (async_end[j] != finish || async_depth[j] != async_depth[i])) goto invalid;
            p->id = OP(FOR_ITER);
            if (mode >= XXBYTE_PYTHON_MODE(3, 11)) p->arg = async_depth[i];
            p->target = finish;
            p->flags |= PY_ASYNC_FOR | PY_JUMP | PY_COND;
            if (!legacy_async) hidden[finish] = 1;
        }
        for (size_t j = i + 1; j <= end; j++) hidden[j] = 1;
        yielded |= !await;
        i = end;
    }
    for (size_t i = resume; i < wrapper; i++)
    {
        py_op *p = ops + i;
        refusal = p;
        if (hidden[i]) continue;
        if (p->id == OP(YIELD_VALUE))
        {
            if (flags == 0x80u) goto invalid;
            if (mode >= XXBYTE_PYTHON_MODE(3, 11))
            {
                if (i + 1 >= wrapper || ops[i + 1].id != OP(RESUME)
                    || ops[i + 1].arg != (mode >= XXBYTE_PYTHON_MODE(3, 13) && coverage[i] != 2 ? 5u : 1u)
                    || (mode == XXBYTE_PYTHON_MODE(3, 12) && (!p->arg || p->arg > 64))
                    || (mode >= XXBYTE_PYTHON_MODE(3, 13) && p->arg)) goto invalid;
                hidden[i + 1] = 1;
            }
            if (flags == 0x200u && mode >= XXBYTE_PYTHON_MODE(3, 11))
            {
                if (!i || (mode == XXBYTE_PYTHON_MODE(3, 11) ? ops[i - 1].id != OP(ASYNC_GEN_WRAP)
                        : ops[i - 1].id != OP(CALL_INTRINSIC_1) || ops[i - 1].arg != 4)) goto invalid;
                hidden[i - 1] = 1;
            }
            p->flags |= PY_GEN_EXPR;
            yielded = true;
        }
    }
    /* Every removed instruction must be inaccessible as an ordinary entry.
     * SEND's internal edges are the only allowed entries into its machinery. */
    for (size_t i = 0; i < n->count; i++)
    {
        refusal = ops + i;
        if (!s->work) goto limit;
        --s->work;
        if (async_end[i] != PY_NO_INDEX && !hidden[i] && !(ops[i].flags & PY_ASYNC_FOR)) goto invalid;
        if ((ops[i].flags & PY_JUMP) && !(ops[i].flags & PY_ASYNC_FOR) && !hidden[i] && hidden[ops[i].target]) goto invalid;
        if (ops[i].id == OP(RESUME) && i != resume && !hidden[i]) goto invalid;
        if (!c->genexpr && mode >= XXBYTE_PYTHON_MODE(3, 12) && !hidden[i] && !coverage[i] && back(ops + i)
            && !(ops[ops[i].target].flags & PY_ASYNC_FOR))
        {
            /* Keep this provenance until source regions decide whether the
             * edge is an implicit latch or an explicit source continue. */
            ops[i].gen_gap = true;
        }
        if (c->genexpr && mode >= XXBYTE_PYTHON_MODE(3, 12) && (ops[i].flags & PY_POP)
            && ops[i].target > i && back(ops + ops[i].target)
            && !py_gen_filter_lines(s, c, (uint32_t)i))
        {
            py_reason(c->result, ops + i, "generator filter shares a line-dependent loop latch");
            return false;
        }
        if (mode >= XXBYTE_PYTHON_MODE(3, 13) && (ops[i].id == OP(POP_JUMP_IF_TRUE) || ops[i].id == OP(POP_JUMP_IF_FALSE))
            && (!i || (ops[i - 1].id != OP(TO_BOOL) && ops[i - 1].id != OP(UNARY_NOT)
                && ops[i - 1].id != OP(IS_OP) && ops[i - 1].id != OP(CONTAINS_OP) && ops[i - 1].id != OP(CHECK_EXC_MATCH)
                && ops[i - 1].id != OP(MATCH_SEQUENCE) && ops[i - 1].id != OP(MATCH_MAPPING)
                && !(ops[i - 1].id == OP(COMPARE_OP) && (ops[i - 1].flags & PY_BOOL))
                && !match_length_test(s, c, i)))) goto invalid;
        if (mode >= XXBYTE_PYTHON_MODE(3, 12) && i >= resume && i < wrapper
            && !coverage[i] && cleanup[i] == PY_NO_INDEX && !back(ops + i)
            && ops[i].id != OP(JUMP_FORWARD) && !(table_size && ops[i].id == OP(NOP))
            && !(mode >= XXBYTE_PYTHON_MODE(3, 13) && (ops[i].flags & PY_POP))) goto invalid;
        if (hidden[i]) machinery(ops + i);
    }
    if (!yielded && flags != 0x80u)
    {
        /* A single surviving dead-block marker determines placement. More
         * complicated optimizer history remains a named fallback. */
        for (uint32_t i = (uint32_t)resume; i < wrapper; i++)
            if (ops[i].id == OP(NOP) && !(ops[i].flags & PY_GEN_SKIP))
            {
                if (c->gen_dead_at != PY_NO_INDEX) goto invalid;
                c->gen_dead_at = i;
            }
        if (c->gen_dead_at == PY_NO_INDEX)
        {
            /* The compiler can omit the final dead block entirely. */
            size_t body = resume;
            if (mode >= XXBYTE_PYTHON_MODE(3, 11)) ++body;
            if (body + 2 != wrapper || !none_at(s, c, ops + body) || ops[body + 1].id != OP(RETURN_VALUE)) goto invalid;
            c->gen_dead_at = (uint32_t)body;
            c->gen_dead_final = true;
        }
        if (mode < XXBYTE_PYTHON_MODE(3, 12) && !c->gen_dead_final)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 1, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_FALSE) goto invalid;
            c->gen_dead_constant = object;
        }
    }
    graph_view->exception_table = table;
    graph_view->exception_table_size = table_size;
    return true;
invalid:
    py_reason(c->result, refusal, "generator suspension/exception protocol shape is not proven");
    return false;
limit:
    py_reason(c->result, NULL, "generator protocol work/allocation limit");
    return false;
}

bool py_gen_unreachable(const py_norm *n, uint32_t first, uint32_t end)
{
    for (uint32_t i = first; i < end; i++) if (!(n->ops[i].flags & PY_GEN_SKIP)) return false;
    return true;
}

static bool is_none(py_source *s, py_expr *e)
{
    xxbyte_python_object_desc d;
    return e && e->kind == PE_CONST && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
bool py_genexpr_recover(py_source *s, py_code *c)
{
    py_stmt *st = c->first;
    py_expr **tail = &c->gen_clauses;
    unsigned clauses = 0;
    if (!st || st->kind != PS_FOR || !st->b || st->b->kind != PE_GEN_INPUT
        || !st->next || st->next->kind != PS_RETURN || st->next->next || !is_none(s, st->next->a)) return false;
    while (st && ++clauses <= 64)
    {
        py_expr *clause;
        if (st->kind == PS_FOR)
        {
            if (st->orelse || (st != c->first && st->next)) return false;
            clause = py_new_expr(s, PE_GEN_FOR);
            if (!clause) return false;
            clause->a = st->a;
            clause->b = st->b;
            clause->flags = st->flags & 3;
            *tail = clause;
            tail = &clause->c;
            st = st->body;
        }
        else if (st->kind == PS_IF)
        {
            if (st->orelse || !st->body) return false;
            clause = py_new_expr(s, PE_GEN_IF);
            if (!clause) return false;
            clause->a = st->a;
            if (st->body->kind == PS_CONTINUE && !st->body->next)
            {
                /* K48: "not (a is b)" is compiled as "a is not b" (another
                 * opcode); an IS_OP/CONTAINS_OP test has no negated clause.
                 * A None test recovered from a None jump keeps its jump. */
                if (st->a->kind == PE_COMPARE && st->a->text && (!strcmp(st->a->text, "is") || !strcmp(st->a->text, "is not")
                        || !strcmp(st->a->text, "in") || !strcmp(st->a->text, "not in"))
                    && !(st->a->b && st->a->b->kind == PE_NAME && st->a->b->flags == 1 && st->a->b->text
                        && !strcmp(st->a->b->text, "None"))) return false;
                py_expr *condition = py_new_expr(s, PE_UNARY);
                if (!condition) return false;
                condition->text = "not ";
                condition->a = st->a;
                clause->a = st->a->kind == PE_UNARY && !strcmp(st->a->text, "not ") ? st->a->a : condition;
                st = st->next;
            }
            else if (st->next && c->view.mode >= XXBYTE_PYTHON_MODE(3, 7)
                && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13))
            {
                /* A filter condition reached through a chain of nested
                 * branches that continue skips the yielded value when every
                 * condition holds: "if A: if B: continue; yield" is the
                 * filter "not (A and B)". In 3.7+ the compiler jumps a
                 * negated Boolean directly, preserving the source layout. */
                py_stmt *inner = st->body;
                py_expr *combined = st->a;
                unsigned depth = 0;
                while (inner && inner->kind == PS_IF && !inner->orelse && !inner->next
                    && inner->a && inner->body && ++depth < 64)
                {
                    if (!s->work) return false;
                    --s->work;
                    py_expr *pair = py_new_expr(s, PE_BOOL);
                    if (!pair) return false;
                    pair->a = combined;
                    pair->b = inner->a;
                    pair->text = "and";
                    pair->first_op = combined->first_op;
                    combined = pair;
                    inner = inner->body;
                }
                if (!depth || !inner || inner->kind != PS_CONTINUE || inner->next) return false;
                py_expr *condition = py_new_expr(s, PE_UNARY);
                if (!condition) return false;
                condition->text = "not ";
                condition->a = combined;
                clause->a = condition;
                st = st->next;
            }
            else
            {
                if (st->next) return false;
                st = st->body;
            }
            *tail = clause;
            tail = &clause->c;
        }
        else if (st->kind == PS_EXPR && !st->next && st->a && st->a->kind == PE_YIELD)
        {
            c->gen_value = st->a->a;
            return c->gen_value != NULL && py_history55_filters(s, c);
        }
        else return false;
    }
    return false;
}
typedef struct gen_copy
{
    const py_expr *original;
    py_expr *copy;
    struct gen_copy *next;
} gen_copy;
static py_expr *clone_expr(py_source *s, const py_expr *e, unsigned depth, gen_copy **map)
{
    if (!e) return NULL;
    if (depth > 64) return NULL;
    for (gen_copy *entry = *map; entry; entry = entry->next)
    {
        if (!s->work) return NULL;
        --s->work;
        if (entry->original == e) return entry->copy;
    }
    py_expr *copy = py_new_expr(s, e->kind);
    gen_copy *entry = (gen_copy *)xdc_arena_alloc(&s->arena, sizeof(*entry));
    if (!copy || !entry) return NULL;
    entry->original = e;
    entry->copy = copy;
    entry->next = *map;
    *map = entry;
    uint32_t identity = copy->identity;
    *copy = *e;
    copy->identity = copy->effect = identity;
    if (e->a && !(copy->a = clone_expr(s, e->a, depth + 1, map))) return NULL;
    if (e->b && !(copy->b = clone_expr(s, e->b, depth + 1, map))) return NULL;
    if (e->c && !(copy->c = clone_expr(s, e->c, depth + 1, map))) return NULL;
    if (e->count)
    {
        copy->items = py_items(s, e->count);
        if (!copy->items) return NULL;
        for (size_t i = 0; i < e->count; i++)
            if (!(copy->items[i] = clone_expr(s, e->items[i], depth + 1, map))) return NULL;
    }
    copy->clauses = NULL;
    py_comp_clause **tail = &copy->clauses;
    for (py_comp_clause *clause = e->clauses; clause; clause = clause->next)
    {
        if (!s->work) return NULL;
        --s->work;
        py_comp_clause *item = (py_comp_clause *)xdc_arena_alloc(&s->arena, sizeof(*item));
        if (!item) return NULL;
        *item = *clause;
        item->next = NULL;
        if (clause->target && !(item->target = clone_expr(s, clause->target, depth + 1, map))) return NULL;
        if (clause->value && !(item->value = clone_expr(s, clause->value, depth + 1, map))) return NULL;
        *tail = item;
        tail = &item->next;
    }
    return copy;
}
py_expr *py_gen_call(py_source *s, const py_code *parent, py_expr *call)
{
    py_expr *fn = call->a;
    py_code *c = s->codes + fn->code;
    const char *qualname = c->qualname;
    if (!qualname) return NULL;
    size_t qual_length = strlen(qualname);
    if (qual_length > s->work) return NULL;
    s->work -= qual_length;
    if (parent == s->codes + s->root || parent->norm.ops == s->codes[s->root].norm.ops) /* K84: range copies share ops */
    {
        if (strcmp(qualname, "<genexpr>")) return NULL;
    }
    else
    {
        const char *prefix = parent->qualname;
        const char *name = py_text(s, parent->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        const char *suffix = parent->class_body || parent->genexpr || py_comprehension_name(name)
            ? ".<genexpr>" : ".<locals>.<genexpr>";
        if (!prefix) return NULL;
        size_t length = strlen(prefix), rest = strlen(suffix);
        if (length > s->work) return NULL;
        s->work -= length;
        if (length > SIZE_MAX - rest || qual_length != length + rest || strncmp(qualname, prefix, length)
            || strcmp(qualname + length, suffix)) return NULL;
    }
    if (call->count != 1 || call->object || call->items[0]->kind != PE_ITERATOR
        || fn->a || fn->b || fn->c || fn->count || c->state != 2 || !c->gen_value) return NULL;
    py_expr *e = py_new_expr(s, PE_GENEXPR);
    gen_copy *map = NULL;
    if (!e) return NULL;
    e->a = fn;
    e->b = call->items[0]->a;
    e->code = fn->code;
    e->first_op = fn->first_op < call->items[0]->first_op ? fn->first_op : call->items[0]->first_op;
    /* A compiler can intern identical genexpr code at separate creation sites.
     * Each source occurrence gets its own expression identities, while the
     * original code object's instruction claims remain shared and immutable. */
    e->c = clone_expr(s, c->gen_value, 0, &map);
    e->items = py_items(s, 1);
    e->count = 1;
    if (!e->c || !e->items || !(e->items[0] = clone_expr(s, c->gen_clauses, 0, &map))) return NULL;
    return e;
}
bool py_gen_print(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    if (e->kind != PE_GENEXPR)
    {
        const char *prefix = e->kind == PE_YIELD ? "(yield" : e->kind == PE_YIELD_FROM ? "(yield from" : "(await";
        return xdc_writer_write(w, prefix) && (!e->a || (xdc_writer_write(w, " ") && py_print_expr(s, w, e->a, depth + 1)))
            && xdc_writer_write(w, ")");
    }
    py_code *c = s->codes + e->code;
    size_t parent = s->current_code;
    bool ok = c->state == 2 && c->gen_clauses && c->gen_value && py_proof_implicit_globals(s, e->code);
    s->current_code = e->code;
    int line_break = py_history55_genbreak(s, parent);
    ok = ok && line_break >= 0 && xdc_writer_write(w, "(")
        && (!line_break || xdc_writer_write(w, "\n"))
        && py_print_expr(s, w, e->c, depth + 1);
    bool outer = true;
    for (py_expr *clause = e->items[0]; ok && clause; clause = clause->c)
    {
        if (!s->print_work) { ok = false; break; }
        --s->print_work;
        if (clause->kind == PE_GEN_FOR)
        {
            ok = (!(clause->flags & 1) || py_syntax_async_comprehension(s, parent))
                && ((!(clause->flags & 2) && !c->gen_filter_lines) || xdc_writer_write(w, "\n"))
                && xdc_writer_write(w, clause->flags & 1 ? " async for " : " for ") && py_static_target(s, clause->a, 0)
                && py_print_expr(s, w, clause->a, depth + 1) && xdc_writer_write(w, " in ");
            if (outer) s->current_code = parent;
            ok = ok && py_print_operand(s, w, outer ? e->b : clause->b, depth + 1, PP_OR);
            s->current_code = e->code;
            outer = false;
        }
        else if (clause->kind == PE_GEN_IF)
            ok = (!c->gen_filter_lines || xdc_writer_write(w, "\n"))
                && xdc_writer_write(w, " if ") && py_print_operand(s, w, clause->a, depth + 1, PP_OR);
        else ok = false;
    }
    s->current_code = parent;
    if (ok && xdc_writer_write(w, ")"))
    {
        c->published = 2;
        return true;
    }
    return false;
}
