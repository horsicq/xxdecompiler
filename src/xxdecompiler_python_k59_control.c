/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_proof.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
#define K59_TESTS 64u
static bool back(const py_op *p, uint32_t target)
{
    return p->id == OP(JUMP_BACKWARD) && p->raw.id == OP(JUMP_BACKWARD)
        && p->flags == PY_JUMP && p->target == target;
}
static bool test(const py_code *c, uint32_t at, bool truth)
{
    const py_op *p = c->norm.ops + at;
    if (!at || !py_proof_test(c, at) || p->id != (truth ? OP(POP_JUMP_IF_TRUE) : OP(POP_JUMP_IF_FALSE))
        || p->raw.id != p->id || p->flags != (PY_JUMP | PY_COND | PY_POP)) return false;
    const py_op *q = p - 1;
    /* A chain compares retained operands. Boolean conversion is part of
     * the 3.13 COMPARE_OP operand, not inferred from its consumer. */
    return q->id == OP(COMPARE_OP) && q->raw.id == OP(COMPARE_OP) && q->arg < 6
        && q->flags == (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) ? PY_BOOL : 0);
}
/* This extension does not rely on the unchecked local-load spellings found
 * by R4. Accept only parameters or monotonic bindings with a dominating
 * STORE_FAST. Slots 64 and above use conservative per-block compiler
 * tracking, including parameters, and are outside this proof. Checked,
 * deleted and closure-object fast slots also decline. */
static bool locals(py_source *s, const py_code *c)
{
    uint32_t parameters = c->view.metadata.argcount + c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4u) ? 1u : 0u) + ((c->view.metadata.flags & 8u) ? 1u : 0u);
    if (parameters > c->view.metadata.fast_count) return false;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if (p->id == OP(DELETE_FAST) || p->id == OP(LOAD_FAST_CHECK) || p->id == OP(LOAD_FAST_AND_CLEAR)) return false;
        if (p->id != OP(LOAD_FAST)) continue;
        if (p->arg >= 64u || p->arg >= c->view.metadata.fast_count || (c->kinds[p->arg] & (64u | 128u))) return false;
        if (p->raw.id != OP(LOAD_FAST) && p->raw.id != OP(LOAD_FAST_LOAD_FAST)
            && p->raw.id != OP(STORE_FAST_LOAD_FAST)
            && !(c->view.mode == XXBYTE_PYTHON_MODE(3, 14)
                && (p->raw.id == OP(LOAD_FAST_BORROW) || p->raw.id == OP(LOAD_FAST_BORROW_LOAD_FAST_BORROW)))) return false;
        if (p->arg < parameters) continue;
        bool bound = false;
        for (uint32_t k = 0; k < c->norm.count && !bound; ++k)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *q = c->norm.ops + k;
            if (q->id == OP(STORE_FAST) && q->arg == p->arg && k < j
                && c->dominators[(size_t)c->block_at[j] * c->block_count + c->block_at[k]]) bound = true;
        }
        if (!bound) return false;
    }
    return true;
}
int py_k59_loop_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    if (!s || !c || !loop || loop->form != 1 || depth >= 64 || *top != 2 || !stack[1]
        || stack[1]->kind != PE_COMPARE || stack[0] != stack[1]->b || pc >= end || end > c->norm.count
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || c->exception_count || c->view.exception_table_size || c->cleanups || c->norm.generator
        || (c->view.metadata.flags & 3u) != 3u || !c->dominators || !c->block_at
        || index >= s->count || c->norm.ops != s->codes[index].norm.ops
        || c->norm.count != s->codes[index].norm.count || !test(c, pc, false)) return 0;
    const py_op *ops = c->norm.ops;
    uint32_t cleanup = ops[pc].target;
    if (cleanup <= pc + 5 || cleanup + 2 > end || ops[cleanup].id != OP(POP_TOP)
        || ops[cleanup].raw.id != OP(POP_TOP) || ops[cleanup].raw_arg || ops[cleanup].flags
        || !back(ops + cleanup + 1, loop->header) || !py_input_proof(s, c) || !locals(s, c)) return 0;
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), **values = py_items(s, PY_MAX_STACK);
    uint32_t tests[K59_TESTS], final = PY_NO_INDEX, at = pc + 1;
    unsigned count = 0;
    if (!chain || !values || !(chain->items = py_items(s, K59_TESTS))) return -1;
    chain->items[chain->count++] = stack[1]; chain->first_op = stack[1]->first_op;
    values[0] = stack[0];
    size_t vt = 1;
    while (at < cleanup && chain->count < K59_TESTS)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next >= cleanup) return 0;
        py_expr *middle = values[0];
        py_code *term = py_part_code(s, c);
        if (!term) return -1;
        if (!py_recover_range(s, term, index, at, next, values, &vt, loop, depth + 1)
            || term->first || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return 0;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        tests[count++] = next;
        if (!vt)
        {
            if (!test(c, next, true)) return 0;
            final = next; break;
        }
        if (vt != 1 || values[0] != comparison->b || !test(c, next, false) || ops[next].target != cleanup) return 0;
        at = next + 1;
    }
    /* A terminal true suite between the tests' false latch and the cleanup
     * (3.12/3.13 `if a == d[i] != 2: return 5` inside a for loop):
     *   final POP_JUMP_IF_TRUE -> true_start
     *   final+1 JUMP_BACKWARD header   (false latch)
     *   true_start [NOP] POP_TOP; RETURN ...
     *   cleanup POP_TOP; JUMP_BACKWARD header */
    if (final != PY_NO_INDEX && cleanup + 2 == end && ops[cleanup].id == OP(POP_TOP)
        && back(ops + cleanup + 1, loop->header) && back(ops + final + 1, loop->header)
        && ops[final].id == OP(POP_JUMP_IF_TRUE) && ops[final].target > final + 1
        && ops[final].target < cleanup)
    {
        uint32_t true_start = ops[final].target, suite = true_start;
        if (suite < cleanup && ops[suite].id == OP(NOP)) ++suite;
        if (suite >= cleanup || ops[suite].id != OP(POP_TOP) || suite + 1 >= cleanup) return 0;
        ++suite;
        for (uint32_t j = 0; j < c->norm.count; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            const py_op *p = ops + j;
            if (!(p->flags & PY_JUMP) || p->id == OP(FOR_ITER)) continue;
            bool inside = j >= pc && j < cleanup + 2;
            bool known = j == pc || j == final || j == final + 1 || j == cleanup + 1;
            for (unsigned k = 0; k < count; ++k) known |= j == tests[k];
            if (inside && !known) return 0;
            if (p->target >= pc && p->target < cleanup + 2)
            {
                bool allowed = false;
                if (j == pc || (j != final && (j < final || j > final))) allowed = p->target == cleanup;
                if (j == final) allowed = p->target == true_start;
                if (j == final + 1 || j == cleanup + 1) allowed = p->target == loop->header;
                if (!allowed) return 0;
            }
        }
        for (uint32_t j = suite; j < cleanup; ++j)
            if (ops[j].flags & (PY_JUMP | PY_SETUP)) return 0;
        py_code *inner = py_part_code(s, c);
        if (!inner) return -1;
        py_expr **values = py_items(s, PY_MAX_STACK);
        size_t vt = 0;
        if (!values || !py_recover_range(s, inner, index, suite, cleanup, values, &vt, loop, depth + 1)
            || vt || !inner->first) return -1;
        py_stmt *st = py_add_stmt(s, c, PS_IF, chain, NULL);
        if (!st) return -1;
        st->body = inner->first;
        c->owners[pc] = c->owners[cleanup] = c->owners[final + 1] = c->owners[cleanup + 1] = st->identity;
        for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = st->identity;
        for (uint32_t j = true_start; j < suite; ++j) c->owners[j] = st->identity;
        c->edges[final + 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
        c->edges[cleanup + 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
        *top = 0;
        *after = end;
        return 1;
    }
    if (final == PY_NO_INDEX || final + 3 != cleanup || ops[final].target != final + 2
        || !back(ops + final + 1, loop->header) || ops[final + 2].id != OP(JUMP_FORWARD)
        || ops[final + 2].raw.id != OP(JUMP_FORWARD) || ops[final + 2].flags != PY_JUMP
        || ops[final + 2].target != cleanup + 2) return 0;
    uint32_t body = cleanup + 2, finish = end;
    bool latch = back(ops + end - 1, loop->header);
    if (latch) --finish;
    else if (ops[end - 1].id != OP(RETURN_VALUE) && ops[end - 1].id != OP(RAISE_VARARGS)) return 0;
    if (body >= finish) return 0;
    /* No outside instruction may enter a chain operand, the three edge
     * stubs, the cleanup pop or the recovered true suite. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        uint32_t t = ops[j].target;
        bool known = j == pc;
        for (unsigned k = 0; k < count; ++k) known |= j == tests[k];
        if (t > pc && t < body && !(known && t == cleanup) && !(j == final && t == final + 2)) return 0;
        if (t >= body && t < end && !(j >= body && j < end) && !(j == final + 2 && t == body)) return 0;
        if (j >= body && j < finish && (t <= j || t < body || t >= end)) return 0;
    }
    py_code *inner = py_part_code(s, c);
    if (!inner) return -1;
    vt = 0;
    if (!py_recover_range(s, inner, index, body, finish, values, &vt, loop, depth + 1) || vt || !inner->first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, chain, NULL);
    if (!st) return -1;
    st->body = inner->first;
    c->owners[pc] = c->owners[cleanup] = c->owners[final + 1] = c->owners[final + 2] = c->owners[cleanup + 1] = st->identity;
    for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = st->identity;
    c->edges[final + 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    c->edges[cleanup + 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    if (latch)
    {
        c->owners[end - 1] = st->identity;
        c->edges[end - 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    }
    *top = 0; *after = end;
    return 1;
}
