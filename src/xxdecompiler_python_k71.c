/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k71.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_protected_loops.h"
#define OP(n) XXBYTE_PYTHON_ID_##n

bool py_k71_input_op(py_code *c, uint32_t pc)
{
    if (!c || pc >= c->norm.count) return false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return true;
    const py_op *p = c->norm.ops + pc;
    if (p->raw_arg && (p->raw.id == OP(POP_EXCEPT) || p->raw.id == OP(POP_TOP) || p->raw.id == OP(RETURN_VALUE)))
    {
        py_reason(c->result, p, "statement cleanup has a nonzero compiler-unused operand");
        return false;
    }
    return true;
}

static bool terminal_span(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    if (first >= end || end > c->norm.count || end - first > 512) return false;
    for (uint32_t pc = first; pc < end; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        if (p->flags & (PY_JUMP | PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP)
            || (c->exc_skip && c->exc_skip[pc]) || p->cleanup_gap || p->cleanup_copy_gap || p->gen_gap)
            return false;
        if (pc + 1 == end)
        {
            if (p->id != OP(RETURN_VALUE) || !(p->flags & PY_STOP)
                || !((p->raw.id == OP(RETURN_VALUE) && !p->raw_arg && !p->arg)
                    || (p->raw.id == OP(RETURN_CONST) && p->raw_arg == p->arg))) return false;
        }
        else if ((p->flags & PY_STOP) || p->id == OP(NOP) || p->id == OP(POP_EXCEPT)
            || p->id == OP(PUSH_EXC_INFO) || p->id == OP(POP_BLOCK) || p->id == OP(SWAP)
            || p->id == OP(COPY) || p->id == OP(FOR_ITER) || p->id == OP(YIELD_VALUE)
            || p->id == OP(END_FOR)) return false;
    }
    return true;
}

bool py_k71_for_return(py_source *s, py_code *c, const py_loop *loop, uint32_t pc, uint32_t end)
{
    if (!s || !c || !loop || loop->form != 1 || loop->parent || c->expression_base != 1
        || !(c->view.metadata.flags & 1u) || c->class_body || c->type_scope || c->type_class
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !c->exception_count || c->exception_count > 1024 || c->norm.count > 32768
        || !c->tries || c->norm.generator || c->cleanups || c->stars || !c->input_depths
        || pc >= end || end > c->norm.count || end - pc < 3 || pc + 3 > loop->normal_exit
        || !loop->header || loop->header >= pc || !c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS
        || !c->loops || !c->dominators
        || !c->block_at || !c->block_first) return false;
    const py_op *ops = c->norm.ops, *p = ops + pc;
    if (p[0].id != OP(SWAP) || p[0].arg != 2 || p[0].raw.id != OP(SWAP) || p[0].raw_arg != 2 || p[0].flags
        || p[1].id != OP(POP_TOP) || p[1].raw.id != OP(POP_TOP) || p[1].raw_arg || p[1].arg || p[1].flags
        || p[2].id != OP(RETURN_VALUE) || p[2].raw.id != OP(RETURN_VALUE) || p[2].raw_arg || p[2].arg
        || p[2].flags != PY_STOP || ops[loop->header].id != OP(FOR_ITER)
        || ops[loop->header].raw.id != OP(FOR_ITER) || ops[loop->header - 1].id != OP(GET_ITER)
        || ops[loop->header - 1].raw.id != OP(GET_ITER) || ops[loop->header - 1].raw_arg
        || (!c->loops[(size_t)c->block_at[loop->header] * c->block_count + c->block_at[loop->header]]
            && !py_protected_loop_for(s, c, loop->header))
        || !c->dominators[(size_t)c->block_at[pc] * c->block_count + c->block_at[loop->header]]
        || !py_input_proof(s, c)) return false;
    bool prepared = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->first > loop->header && r->protected_end <= pc && r->depth == 1 && r->handlers)
            prepared = true;
    }
    if (!prepared) return false;
    /* The original typed CFG has one iterator and one value, then SWAP 2,
     * POP_TOP leaves precisely that value. No saved exception state is live. */
    int64_t depth = c->input_depths[c->block_at[pc]];
    for (uint32_t at = c->block_first[c->block_at[pc]]; at < pc; ++at)
    {
        if (!s->work || depth < 0 || pc - at > 512) return false;
        --s->work;
        const py_op *op = ops + at;
        xxbyte_python_stack_info effect;
        if (op->flags & PY_RELEASE_SPLIT)
        {
            if (op->id == OP(LOAD_FAST)) ++depth;
            else if (op->id == OP(STORE_FAST) && depth) --depth;
            else return false;
        }
        else if (xxbyte_python_stack_effect(c->view.mode, &op->raw, 0, &effect) == XXBYTE_STATUS_OK
            && (uint64_t)depth >= effect.minimum_depth) depth += effect.net;
        else return false;
    }
    if (depth != 2) return false;
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if ((e->first < pc + 3 && e->end > pc) || (e->target >= pc && e->target < pc + 3)) return false;
    }
    for (uint32_t at = 0; at < c->norm.count; ++at)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[at].raw.id == OP(POP_EXCEPT) && ops[at].raw_arg) return false;
        if ((ops[at].flags & (PY_JUMP | PY_SETUP)) && ops[at].target >= pc && ops[at].target < pc + 3)
            return false;
        if (at >= loop->header && at < loop->normal_exit && ops[at].target == loop->header
            && ops[at].raw.id == OP(JUMP_BACKWARD_NO_INTERRUPT)) return false;
        /* A false edge to the shared latch needs the source marker below.
         * Other latch-oriented decisions have no provenance in this proof. */
        if (at > loop->header && at < pc && (ops[at].flags & PY_POP) && ops[at].target == loop->latch
            && (ops[at].id != OP(POP_JUMP_IF_FALSE) || pc + 3 != loop->latch)) return false;
    }
    return true;
}

int py_k71_for_marker(py_source *s, py_code *c, const py_loop *loop,
    uint32_t pc, uint32_t join, const py_code *yes)
{
    if (!s || !c || !c->norm.ops || c->norm.generator || c->cleanups || c->stars || c->expression_base != 1
        || !c->exception_count || c->exception_count > 1024 || c->norm.count > 32768
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !loop || loop->form != 1 || loop->parent || join != loop->latch || !yes || !yes->seen_return
        || loop->latch < 3 || loop->latch + 1 >= c->norm.count || pc >= loop->latch - 3
        || c->norm.ops[pc].id != OP(POP_JUMP_IF_FALSE) || c->norm.ops[pc].target != loop->latch
        || c->norm.ops[loop->latch].id != OP(JUMP_BACKWARD)
        || c->norm.ops[loop->latch].raw.id != OP(JUMP_BACKWARD)
        || c->norm.ops[loop->latch].target != loop->header) return 0;
    bool prepared = false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (r->first > loop->header && r->protected_end <= loop->latch - 3 && r->depth == 1 && r->handlers)
            prepared = true;
    }
    if (!prepared) return 0;
    return py_proof_test(c, pc) && py_k71_for_return(s, c, loop, loop->latch - 3, loop->latch) ? 1 : -1;
}

bool py_k71_separate_tail(py_source *s, py_code *c, const py_try_region *r,
    const exception_handler *h, uint32_t normal_first, uint32_t normal_end)
{
    if (!s || !c || !r || !h || c->view.mode < XXBYTE_PYTHON_MODE(3, 11)
        || !(c->view.metadata.flags & 1u) || c->class_body || c->genexpr || c->type_scope || c->type_class
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 14) || c->norm.generator
        || c->cleanups || c->stars || c->expression_base || r->depth || h->name
        || h->pop == PY_NO_INDEX || h->pop == PY_NO_INDEX - 1 || h->pop >= c->norm.count
        || h->tail != h->pop + 1 || h->first > h->pop || h->tail >= h->end
        || h->end > r->cleanup || normal_first < r->first || normal_end != r->dispatch
        || normal_end > h->first || c->exception_count > 1024 || c->norm.count > 32768)
        return false;
    const py_op *restore = c->norm.ops + h->pop;
    if (restore->id != OP(POP_EXCEPT) || restore->raw.id != OP(POP_EXCEPT)
        || restore->arg || restore->raw_arg || restore->flags || !c->exc_skip[h->pop]
        || !py_k71_terminal_normal(s, c, normal_first, normal_end)
        || !terminal_span(s, c, h->tail, h->end) || !py_input_proof(s, c)) return false;
    /* No protected operation or alternate entry may be transferred between
     * these spans. They are entered only by their distinct fallthrough edges. */
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if ((e->first < normal_end && e->end > normal_first)
            || (e->first < h->end && e->end > h->tail)
            || (e->target >= normal_first && e->target < normal_end)
            || (e->target >= h->tail && e->target < h->end)) return false;
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        if ((p->flags & (PY_JUMP | PY_SETUP))
            && (((pc < normal_first || pc >= normal_end) && p->target >= normal_first && p->target < normal_end)
                || (p->target >= h->tail && p->target < h->end))) return false;
    }
    return true;
}
