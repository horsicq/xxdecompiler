/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Recover a popping test threaded through the continue arm of an OR/AND
 * condition. The logical stream still goes through the common peephole
 * replay; this search neither rewrites nor removes an input instruction. */
static int p27_continue_operand(p27_source *s, size_t index, p27_flow_io io, p27_value *v,
                                size_t start, size_t target, bool pop, bool sense)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow;
    size_t pc = *io.pc, top = *io.top, base = flow_base(f), limit = flow_limit(f, c, f->depth);
    if (!pop || c->unoptimized || target > pc || top != base || flow_test_in_expression(f)) return 0;
    p27_frame *loop = flow_loop(f, base, top);
    if (!loop || loop->phase != PH_BODY || target != loop->top_pc || p27_exc_pending(f, loop)
        || limit <= pc + 3 || limit >= c->count || *io.chained) return 0;
    /* Only take the old no-exit refusal. Existing recovered branch layouts
     * retain their dispatch and their verified histories. */
    if (flow_uncond(c->ops[limit - 1].id) || c->ops[limit - 1].id == OP(RETURN_VALUE)) return 0;
    for (size_t q = pc + 1; q + 3 <= limit; q++) {
        if (!s->work) { reason(s, index, pc, "2.7 control flow: continue operand work limit"); return -1; }
        --s->work;
        uint32_t id = c->ops[q].id;
        if ((id != OP(POP_JUMP_IF_FALSE) && id != OP(POP_JUMP_IF_TRUE)) || flow_sense(id) == sense
            || flow_target(c, q) != q + 3 || c->ops[q + 1].id != OP(JUMP_ABSOLUTE)
            || flow_target(c, q + 1) != target || c->ops[q + 2].id != OP(JUMP_FORWARD)
            || flow_target(c, q + 2) != q + 3) continue;
        p27_frame *fr = flow_push(f, FK_TERM);
        if (!fr) { reason(s, index, pc, "2.7 control flow: continue operand nesting limit"); return -1; }
        fr->sense = sense; fr->target = q + 1; fr->cond = v; fr->depth = top; fr->start = start;
        fr->jpc = pc; fr->saved_last = c->last;
        f->lop[pc] = sense ? OP(JUMP_IF_TRUE_OR_POP) : OP(JUMP_IF_FALSE_OR_POP);
        f->ltgt[pc] = (uint32_t)q;
        return 1;
    }
    return 0;
}
