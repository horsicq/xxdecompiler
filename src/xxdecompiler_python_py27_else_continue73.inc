/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A conditional can be threaded through the surviving continue in its else
 * arm. Recover only a straight then suite, leaving full peephole replay and
 * the ordinary stack, pool and line proofs to validate the proposed source. */
static size_t p27_else_continue_label(p27_source *s, p27_code *c, size_t pc,
                                      size_t target, size_t top, size_t limit)
{
    struct p27_flow *f = c->flow;
    p27_frame *loop = NULL;
    if (c->unoptimized || top != flow_base(f) || flow_test_in_expression(f)) return SIZE_MAX;
    for (size_t i = f->depth; i-- > 0;) {
        p27_frame *fr = f->frames + i;
        if (fr->kind == FK_LOOP && fr->phase == PH_BODY) { loop = fr; break; }
        if (fr->kind != FK_IF || fr->ifexp) return SIZE_MAX;
    }
    if (!loop || target != loop->top_pc || p27_exc_pending(f, loop)
        || limit > c->count || limit <= pc + 3) return SIZE_MAX;
    /* Empty then suite and `else: continue`: the loop back jump is shared by
     * the branch exit and its dead else continue after peephole threading. */
    if (c->ops[pc].id == OP(POP_JUMP_IF_FALSE) && pc + 2 < limit
        && c->ops[pc + 1].id == OP(JUMP_ABSOLUTE) && flow_target(c, pc + 1) == target
        && c->ops[pc + 2].id == OP(JUMP_ABSOLUTE) && flow_target(c, pc + 2) == target)
        return pc + 2;
    size_t exit = SIZE_MAX;
    for (size_t q = pc + 1; q + 2 < limit; q++) {
        if (!s->work) return SIZE_MAX;
        --s->work;
        if (c->ops[q].id == OP(JUMP_FORWARD) && flow_target(c, q) == q + 2
            && c->ops[q + 1].id == OP(JUMP_ABSOLUTE) && flow_target(c, q + 1) == target) {
            exit = q; break;
        }
        if (flow_control(c->ops[q].id) || c->ops[q].id == OP(RETURN_VALUE)
            || c->ops[q].id == OP(RAISE_VARARGS)) return SIZE_MAX;
    }
    if (exit == SIZE_MAX || c->count > s->work) return SIZE_MAX;
    s->work -= c->count;
    /* No original edge may enter the then suite or its dead continue. */
    for (size_t i = 0; i < c->count; i++) {
        uint32_t id = c->ops[i].id;
        if (flow_cond_id(id) || flow_uncond(id) || id == OP(FOR_ITER) || id == OP(SETUP_LOOP)
            || id == OP(SETUP_EXCEPT) || id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH)
            || id == OP(CONTINUE_LOOP)) {
            size_t t = flow_target(c, i);
            if (t > pc && t <= exit + 1) return SIZE_MAX;
        }
    }
    return exit + 1;
}
