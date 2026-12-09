/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_r8.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_fold36.h"
#include <string.h>

#define OP(n) XXBYTE_PYTHON_ID_##n

bool py_r8_late_witness(const py_code *c, uint32_t jump, uint32_t target, uint32_t witness, uint64_t final)
{
    const py_norm *n = &c->norm;
    if (jump >= n->count || target >= n->count || witness >= n->count) return false;
    const py_op *p = n->ops + jump;
    uint64_t at = n->ops[target].offset, from = n->ops[witness].offset;
    if (from < at)
    {
        /* p -> q -> t: q was p's first target. The compilers emit
         * conditional jumps, JUMP_FORWARD and setups forward only. */
        return p->raw.id == OP(JUMP_ABSOLUTE) || p->raw.id == OP(CONTINUE_LOOP) || from > p->offset;
    }
    /* q behind t. p -> t -> q (t's first target was q, p not moved to q
     * for its width) is not admitted: the recovered suites read t as a
     * statement of its own (a continue), which lets the compiler move p.
     * p -> q -> t with a backward q makes t a loop header, which may only
     * leave forward. */
    return final > at;
}

static bool r8_encoded_relative(uint32_t id)
{
    return id == OP(JUMP_FORWARD) || id == OP(FOR_ITER) || id == OP(SETUP_LOOP) || id == OP(SETUP_EXCEPT)
        || id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH) || id == OP(SETUP_ASYNC_WITH) || id == OP(CALL_FINALLY);
}
static uint32_t r8_width(uint64_t value)
{
    return value > UINT64_C(0xffffff) ? 8u : value > UINT64_C(0xffff) ? 6u : value > UINT64_C(0xff) ? 4u : 2u;
}
static bool r8_unconditional(const py_op *p)
{
    return (p->raw.id == OP(JUMP_FORWARD) || p->raw.id == OP(JUMP_ABSOLUTE)) && p->raw.operand_count
        && p->raw.operands[0].type == XXBYTE_OPERAND_BRANCH;
}
static bool r8_work(py_source *s, const py_code *c)
{
    if (s->work)
    {
        --s->work;
        return true;
    }
    py_reason(c->result, NULL, "legacy jump width history work limit");
    return false;
}
/* Mark the RETURN_VALUE that ends the body of every recovered if statement
 * with an else suite: recompiling it emits a dead jump over the else there,
 * which the peephole pass deletes. 0 done, -1 work/depth limit, -2 a body
 * whose return instruction is not located (nothing is judged then). */
static int r8_printed_else(py_source *s, const py_code *c, const py_stmt *st, unsigned depth, uint8_t *mark)
{
    if (depth > 64) return -1;
    for (; st; st = st->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (st->kind == PS_IF && st->orelse && st->body)
        {
            /* The dead jump follows the body's last instruction when the
             * body cannot fall through: a return, or an if/else whose else
             * suite (laid out last) ends that way. */
            const py_stmt *last = st->body;
            for (unsigned hops = 0;; ++hops)
            {
                if (!s->work || hops > 64) return -1;
                --s->work;
                while (last->next)
                {
                    if (!s->work) return -1; /* I12: the statement scan spends the work budget */
                    --s->work;
                    last = last->next;
                }
                if (last->kind != PS_IF || !last->orelse) break;
                last = last->orelse;
            }
            if (last->kind == PS_RETURN)
            {
                if (!last->a || last->a->first_op >= c->norm.count) return -2;
                uint32_t at = last->a->first_op;
                while (at < c->norm.count && c->norm.ops[at].raw.id != OP(RETURN_VALUE))
                {
                    if (!s->work) return -1;
                    --s->work;
                    ++at;
                }
                if (at >= c->norm.count) return -2;
                mark[at] = 1;
            }
            else if (last->kind != PS_IF && last->kind != PS_EXPR && last->kind != PS_ASSIGN && last->kind != PS_PASS
                && last->kind != PS_RAISE && last->kind != PS_DELETE)
                return -2; /* a compound or leaving statement ends the body: not modelled */
        }
        int r = r8_printed_else(s, c, st->body, depth + 1, mark);
        if (!r) r = r8_printed_else(s, c, st->orelse, depth + 1, mark);
        if (!r) r = r8_printed_else(s, c, st->finalbody, depth + 1, mark);
        for (const py_handler *h = st->handlers; !r && h; h = h->next) r = r8_printed_else(s, c, h->body, depth + 1, mark);
        if (r) return r;
    }
    return 0;
}
/* Least layout the assembler reaches for the first targets, with dead[i]
 * extra bytes behind instruction i: jump sizes only grow, by at most three
 * steps each. Returns 1 when it gives every jump its input width and lets
 * every moved jump reach its final value, 0 when not, -1 on the work limit
 * (reason set). */
static int r8_layout(py_source *s, const py_code *c, const uint32_t *first, uint32_t *size, uint32_t *at, const uint32_t *dead)
{
    const py_norm *n = &c->norm;
    for (uint32_t i = 0; i < n->count; ++i)
        size[i] = first[i] == PY_NO_INDEX ? n->ops[i].raw.size : 2u;
    for (uint32_t round = 0;; ++round)
    {
        uint32_t offset = 0;
        for (uint32_t i = 0; i < n->count; ++i)
        {
            at[i] = offset;
            offset += size[i] + dead[i];
        }
        bool grew = false;
        for (uint32_t i = 0; i < n->count; ++i)
        {
            const py_op *p = n->ops + i;
            if (!r8_work(s, c)) return -1;
            if (first[i] == PY_NO_INDEX) continue;
            uint64_t value = at[first[i]];
            if (r8_encoded_relative(p->raw.id))
            {
                uint64_t next = (uint64_t)at[i] + size[i];
                value = value >= next ? value - next : 0;
            }
            uint32_t want = r8_width(value);
            if (want > size[i])
            {
                size[i] = want;
                grew = true;
            }
        }
        if (!grew) break;
        if (round > 3u * (uint32_t)n->count + 4u) return 1;
    }
    for (uint32_t i = 0; i < n->count; ++i)
    {
        const py_op *p = n->ops + i;
        if (first[i] == PY_NO_INDEX) continue;
        if (size[i] != p->raw.size) return 0;
        uint32_t named = n->offsets[(uint64_t)p->raw.operands[0].value / 2];
        if (named != first[i] && !r8_encoded_relative(p->raw.id) && r8_width(at[named]) > size[i]) return 0;
    }
    return 1;
}
/* F1 finish, 3.6 only: the peephole pass of 3.6 also deletes the UNARY_NOT
 * of a negated jump test (UNARY_NOT; POP_JUMP_IF_FALSE becomes
 * POP_JUMP_IF_TRUE), bytes the recovered tree does not show; recompiling the
 * printed `not` test deletes them again. A POP_JUMP_IF_TRUE that is not such
 * a test is the compiler's own: an assert test (it jumps over the raise of
 * AssertionError; `if not x: raise AssertionError` compiles alike and is
 * printed as the assert) or a converted JUMP_IF_TRUE_OR_POP of an `or` (it lands
 * behind another conditional jump). Two dead bytes are modelled in front of
 * every other one. Code with constant folds (a 3.6 folding history or a
 * loaded tuple constant) is not modelled and not judged. 1 modelled, 0 not
 * modelled, -1 work limit (reason set). */
static int r8_peephole36(py_source *s, const py_code *c, const uint32_t *first, uint32_t *dead)
{
    const py_norm *n = &c->norm;
    if (py_fold36_active(s, c)) return 0;
    for (uint32_t i = 0; i < n->count; ++i)
    {
        const py_op *p = n->ops + i;
        if (!r8_work(s, c)) return -1;
        if (p->raw.id == OP(LOAD_CONST))
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return 0;
            if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET) return 0;
            continue;
        }
        if (p->raw.id != OP(POP_JUMP_IF_TRUE) || !i || first[i] == PY_NO_INDEX) continue;
        uint32_t x = first[i];
        if (x <= i + 1)
        {
            dead[i - 1] += 2u; /* a backward filter test of a loop or comprehension */
            continue;
        }
        if ((n->ops[x - 1].flags & PY_COND) || n->ops[x - 1].raw.id == OP(POP_JUMP_IF_FALSE) || n->ops[x - 1].raw.id == OP(POP_JUMP_IF_TRUE))
            continue; /* or */
        if (n->ops[x - 1].raw.id == OP(RAISE_VARARGS) && n->ops[i + 1].raw.id == OP(LOAD_GLOBAL))
        {
            xxbyte_python_object name;
            const char *text = xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], n->ops[i + 1].arg, &name)
                == XXBYTE_STATUS_OK ? py_text(s, name, false) : NULL;
            if (!text) return 0;
            if (!strcmp(text, "AssertionError")) continue; /* assert */
        }
        dead[i - 1] += 2u;
    }
    return 1;
}
bool py_r8_width_history(py_source *s, const py_code *c)
{
    const py_norm *n = &c->norm;
    /* 3.6: its pass also deletes bytes the recovered tree does not show
     * (negated jump tests, folds). R8 left 3.6 unjudged; F1 finish judges it
     * with the negated tests modelled and folded code left unjudged
     * (r8_peephole36). */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9) || !n->count) return true;
    /* A return inside a protected suite or handler also has a dead cleanup
     * behind it that the pass deletes; such code is not judged. */
    if (c->exception_count || n->count > UINT32_MAX / 4u) return true;
    uint32_t *size = (uint32_t *)xdc_arena_alloc(&s->arena, (size_t)n->count * sizeof(uint32_t) * 3u);
    if (!size)
    {
        py_reason(c->result, NULL, "legacy jump width history cannot allocate its layout");
        return false;
    }
    uint32_t *at = size + n->count, *first = at + n->count;
    /* Read the layout: every instruction in order, every jump naming the
     * start of an instruction; anything else is left to the other proofs. */
    uint64_t total = 0;
    bool prefixed = false;
    for (uint32_t i = 0; i < n->count; ++i)
    {
        const py_op *p = n->ops + i;
        if (!r8_work(s, c)) return false;
        if (p->offset != total || !p->raw.size || (p->raw.size & 1u)) return true;
        total += p->raw.size;
        size[i] = p->raw.size;
        first[i] = PY_NO_INDEX;
        if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) continue;
        uint64_t target = (uint64_t)p->raw.operands[0].value;
        if (target >= c->view.metadata.code_size || (target & 1u) || n->offsets[target / 2] == PY_NO_INDEX) return true;
        first[i] = n->offsets[target / 2];
        prefixed |= p->raw.size > 2;
        size[i] = 2;
    }
    if (!prefixed) return true;
    /* A jump that names an unconditional jump x was moved there from its
     * first target when another unconditional jump q in front of x names x
     * or x's final address (K74's witness, R8's order rule). */
    for (uint32_t i = 0; i < n->count; ++i)
    {
        const py_op *p = n->ops + i;
        if (first[i] == PY_NO_INDEX || p->raw.id == OP(FOR_ITER)) continue;
        uint32_t x = first[i];
        const py_op *t = n->ops + x;
        if (x == i || !r8_unconditional(t)) continue;
        uint64_t named = (uint64_t)p->raw.operands[0].value, final = (uint64_t)t->raw.operands[0].value;
        bool forward = p->raw.id != OP(JUMP_ABSOLUTE) && p->raw.id != OP(CONTINUE_LOOP);
        for (uint32_t j = 0; j < n->count; ++j)
        {
            const py_op *q = n->ops + j;
            if (!r8_work(s, c)) return false;
            if (j == i || j == x || !r8_unconditional(q) || q->offset >= t->offset || (forward && q->offset <= p->offset)) continue;
            uint64_t v = (uint64_t)q->raw.operands[0].value;
            if (v == named || v == final)
            {
                first[i] = j;
                break;
            }
        }
    }
    /* Explained by deleted `else` jumps: the layout with a two-byte dead
     * jump behind every return that ends an if body (the instruction behind
     * it is the if's jump target) reproduces the input, the layout without
     * them does not. Other deleted bytes (folded constants, rewritten
     * negations) are reproduced by recompiled source and are not judged. */
    uint32_t *dead = (uint32_t *)xdc_arena_alloc(&s->arena, ((size_t)n->count + 1) * sizeof(uint32_t));
    uint8_t *candidate = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)n->count + 1);
    if (!dead || !candidate)
    {
        py_reason(c->result, NULL, "legacy jump width history cannot allocate its layout");
        return false;
    }
    memset(candidate, 0, (size_t)n->count + 1);
    for (uint32_t i = 0; i < n->count; ++i) dead[i] = 0;
    bool candidates = false;
    for (uint32_t i = 0; i < n->count; ++i)
    {
        const py_op *p = n->ops + i;
        if (!r8_work(s, c)) return false;
        if (first[i] == PY_NO_INDEX || (!(p->flags & PY_COND) && p->raw.id != OP(POP_JUMP_IF_FALSE) && p->raw.id != OP(POP_JUMP_IF_TRUE))) continue;
        uint32_t x = first[i];
        if (x > i + 1 && x < n->count && n->ops[x - 1].raw.id == OP(RETURN_VALUE))
        {
            candidate[x - 1] = 1;
            candidates = true;
        }
    }
    if (!candidates) return true;
    /* The recompiled layout: dead jumps only where the recovered tree has an
     * else behind a returning if body. */
    uint8_t *printed = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)n->count + 1);
    if (!printed)
    {
        py_reason(c->result, NULL, "legacy jump width history cannot allocate its layout");
        return false;
    }
    memset(printed, 0, (size_t)n->count + 1);
    int found = r8_printed_else(s, c, c->first, 0, printed);
    if (found == -1)
    {
        py_reason(c->result, NULL, "legacy jump width history work limit");
        return false;
    }
    if (found == -2) return true;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6))
    {
        int modelled = r8_peephole36(s, c, first, dead);
        if (modelled < 0) return false;
        if (!modelled) return true;
    }
    for (uint32_t i = 0; i < n->count; ++i) dead[i] += printed[i] ? 2u : 0u;
    int recompiled = r8_layout(s, c, first, size, at, dead);
    if (recompiled != 0) return recompiled > 0;
    /* Refused only when an else jump behind every such return explains the
     * input and the recovered tree does not have them all. */
    for (uint32_t i = 0; i < n->count; ++i) dead[i] += candidate[i] && !printed[i] ? 2u : 0u;
    int deleted = r8_layout(s, c, first, size, at, dead);
    if (deleted < 0) return false;
    if (!deleted) return true;
    py_reason(c->result, NULL, "legacy jump width was chosen for an else jump the peephole pass deleted behind a return");
    return false;
}

static bool r8_table_self(py_source *s, py_code *c)
{
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (!s->work)
        {
            py_reason(c->result, NULL, "exception table review work limit");
            return false;
        }
        --s->work;
        if (e->target >= e->first && e->target < e->end)
        {
            py_reason(c->result, e->target < c->norm.count ? c->norm.ops + e->target : NULL,
                "exception table entry covers its own handler entry");
            return false;
        }
    }
    return true;
}
bool py_r8_tree_review(py_source *s, py_code *c)
{
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || !c->exception_count || !c->first) return true;
    if (!r8_table_self(s, c)) return false;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 11)) return true;
    for (const struct py_try_region *r = c->tries; r; r = r->next)
    {
        if (r->first >= r->dispatch || r->dispatch >= r->after || r->after > c->norm.count) continue;
        for (uint32_t pc = r->dispatch; pc < r->after; pc++)
        {
            const py_op *p = c->norm.ops + pc;
            if (!s->work)
            {
                py_reason(c->result, NULL, "handler exit order proof work limit");
                return false;
            }
            --s->work;
            if (!(p->flags & PY_JUMP) || (p->flags & (PY_SETUP | PY_COND))) continue;
            if (p->target > r->first && p->target < r->dispatch)
            {
                py_reason(c->result, p, "3.11 handler leaves backward into code laid out in front of its dispatch block");
                return false;
            }
        }
    }
    return true;
}

bool py_r8_forever_header(py_source *s, const py_code *c, uint32_t marker, uint32_t body_first, uint32_t latch)
{
    if (!s || !c || c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || marker >= c->norm.count || body_first >= c->norm.count
        || latch >= c->norm.count || c->norm.ops[marker].id != OP(NOP))
        return true;
    /* The latch is the loop's last back edge; a continue may name the
     * instruction behind the marker in compiler output (edit sweeps verify
     * such retargets), the latch does not. */
    const py_op *p = c->norm.ops + latch;
    if ((p->flags & PY_JUMP) && !(p->flags & (PY_SETUP | PY_COND)) && p->target == body_first)
    {
        py_reason(c->result, p, "3.14 loop latch skips the loop's line marker");
        return false;
    }
    return true;
}
