/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A surviving implicit exit after a terminal normal continuation proves the
 * source's try/else join. All handlers must terminate, so moving that normal
 * continuation into else preserves execution on every path. The exact
 * logical peephole replay still decides whether this placement is admitted. */
static void p27_history55_else(p27_source *s, p27_code *c, struct p27_flow *f, p27_frame *fr)
{
    if (f->depth != 1 || fr->kind != FK_EXCEPT27 || fr->outer != fr->end + 1
        || !(c->view.metadata.flags & 1u) || (c->view.metadata.flags & 0x20u)
        || c->count > 4096 || c->count < 4 || fr->end + 1 >= c->count - 2
        || c->ops[c->count - 3].id != OP(RETURN_VALUE)
        || c->ops[c->count - 2].id != OP(LOAD_CONST) || c->ops[c->count - 1].id != OP(RETURN_VALUE)) return;
    xxbyte_python_object_desc d;
    uint32_t slot = (uint32_t)c->ops[c->count - 2].operands[0].extra;
    if (xxbyte_python_object_info(s->file, member(s, c, F(CONSTS), slot), &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_NONE || !fr->node->items) return;
    for (p27_link *p = fr->node->items; p; p = p->next)
    {
        p27_value *tail = p->value->b;
        if (!tail || !tail->next) return;
        while (tail->next) { if (!s->work) return; --s->work; tail = tail->next; }
        if (tail->kind != S_RETURN && tail->kind != S_RETURNX) return;
    }
    for (size_t pc = fr->end + 1; pc + 3 < c->count; ++pc)
    {
        if (!s->work) return;
        --s->work;
        const xxbyte_instruction *op = c->ops + pc;
        if (op->id == OP(RETURN_VALUE) || op->id == OP(RAISE_VARARGS) || op->id == OP(POP_BLOCK)
            || (op->operand_count && op->operands[0].type == XXBYTE_OPERAND_BRANCH)) return;
    }
    size_t join = c->count - 2;
    /* The only moved edges are the synthetic compiler exits of the exact
     * handlers above; no input edge is redirected or erased. */
    for (p27_link *p = fr->node->items; p; p = p->next)
        for (size_t pc = fr->target; pc <= fr->end; ++pc)
        {
            if (!s->work) return;
            --s->work;
            if (f->ins_op[pc] == OP(JUMP_FORWARD) && f->ins_owner[pc] == p->value->extra
                && f->ins_tgt[pc] == fr->outer) f->ins_tgt[pc] = (uint32_t)join;
        }
    fr->outer = join;
}
