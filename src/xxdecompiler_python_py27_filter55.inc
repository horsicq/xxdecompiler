/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Reconstruct one compound list-comprehension filter whose first operand
 * retains a raw not. A separate `if not value` would fold that not into its
 * popping jump. A value-preserving and edge threaded through the second
 * filter's popping jump retains it. No input instruction is changed. */
static int p27_history55_comp(p27_source *s, size_t index, p27_value *gen, p27_value *right, size_t pc, size_t target)
{
    p27_code *c = s->codes + index;
    struct p27_flow *f = c->flow;
    size_t prior = gen->code;
    if (c->unoptimized || !gen->last || !prior || prior >= pc || prior >= c->count
        || c->ops[prior - 1].id != OP(UNARY_NOT) || c->ops[prior].id != OP(POP_JUMP_IF_FALSE)
        || c->ops[pc].id != OP(POP_JUMP_IF_FALSE) || flow_target(c, prior) != target
        || gen->last->value->kind != V_UNARY || !gen->last->value->text
        || strcmp(gen->last->value->text, "not ")) return 0;
    for (size_t j = 0; j < c->count; ++j)
    {
        if (!s->work) goto refuse;
        --s->work;
        const xxbyte_instruction *op = c->ops + j;
        bool edge = op->operand_count && op->operands[0].type == XXBYTE_OPERAND_BRANCH;
        if (j > prior && j < pc && (edge || op->id == OP(RETURN_VALUE) || op->id == OP(RAISE_VARARGS))) goto refuse;
        if (edge)
        {
            size_t to = flow_target(c, j);
            if (to > prior && to <= pc && (j < prior || j > pc)) goto refuse;
        }
    }
    p27_value *both = flow_bool(s, false, gen->last->value, right, FLOW_MERGE_TAG);
    if (!both) goto refuse;
    gen->last->value = both;
    f->lop[prior] = OP(JUMP_IF_FALSE_OR_POP); f->ltgt[prior] = (uint32_t)pc; f->ins_not[prior] = 0;
    f->lop[pc] = OP(POP_JUMP_IF_FALSE); f->mprev[pc] = f->mprev[prior]; gen->code = pc;
    return 1;
refuse:
    reason(s, index, pc, "2.7 comprehension not/and filter has an unproven entry or stack history");
    return -1;
}
