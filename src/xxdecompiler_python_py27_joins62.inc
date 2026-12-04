/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A handler at the tail of a loop skips the try's else suite by jumping
 * to the loop latch. Peephole threading turns that forward jump into an
 * absolute jump to the header. Recover the logical latch, never the input
 * target. The unchanged whole-stream peephole replay must reproduce both
 * jump kinds and destinations before any source can be published. */
static size_t p27_history62_handler_join(p27_source *s, const p27_code *c,
    const struct p27_flow *f, size_t end, size_t limit, size_t pc, size_t target)
{
    if (c->unoptimized || pc >= end || end >= limit || limit >= c->count || pc + 1 >= c->count
        || target > end || target >= pc || c->ops[pc].id != OP(JUMP_ABSOLUTE)
        || c->ops[pc].size != 3 || c->ops[pc].operand_count != 1
        || c->ops[limit].id != OP(JUMP_ABSOLUTE) || c->ops[limit].size != 3
        || c->ops[limit].operand_count != 1 || flow_target(c, limit) != target) return target;
    uint32_t next = c->ops[pc + 1].id;
    if (next != OP(END_FINALLY) && next != OP(DUP_TOP)
        && !(next == OP(POP_TOP) && pc + 3 < end
            && c->ops[pc + 2].id == OP(POP_TOP) && c->ops[pc + 3].id == OP(POP_TOP))) return target;
    for (size_t i = f->depth; i-- > 0;) {
        if (!s->work) return target;
        --s->work;
        const p27_frame *loop = f->frames + i;
        if (loop->kind != FK_LOOP) continue;
        if (loop->phase == PH_BODY && loop->real_exit && loop->limit == limit
            && loop->top_pc == target) return limit;
        return target;
    }
    return target;
}
