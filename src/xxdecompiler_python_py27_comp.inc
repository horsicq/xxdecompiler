/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Scoped 2.7 comprehensions reuse phase 3's target, filter, expression and
 * peephole proofs. A genexpr has no collection under its iterator stack.
 * The explicit bias belongs to the owning node, including nested inline
 * list comprehensions. Input instructions and metadata are never rewritten. */
enum { V_SCOPEDCOMP27 = 310, V_ITERARG27, V_ITER27 };
static size_t p27_defs_comp_bias(const p27_value *node)
{
    return node && node->kind == V_SCOPEDCOMP27 && node->flags == 1 ? 0 : 1;
}
static int p27_defs_comp_step(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; size_t pc = *io.pc, top = *io.top;
    const xxbyte_instruction *op = c->ops + pc;
    if (c->comp_kind && op->id == OP(LOAD_FAST) && !op->operands[0].extra) {
        size_t first = c->comp_kind == 1 ? 0 : 1;
        if (pc != first || top != first || top >= (size_t)c->view.metadata.stacksize)
            return defs_fail(s, index, pc, "comprehension iterator parameter used outside entry") ? 1 : -1;
        p27_value *v = value(s, V_ITERARG27); if (!v) return -1;
        io.stack[(*io.top)++] = v; return 1;
    }
    if (op->id == OP(GET_ITER) && pc + 1 < c->count && c->ops[pc + 1].id != OP(FOR_ITER)) {
        if (top < 2 || io.stack[top - 2]->kind != V_FN || !s->codes[io.stack[top - 2]->code].comp_kind
            || c->ops[pc + 1].id != OP(CALL_FUNCTION) || c->ops[pc + 1].operands[0].extra != 1) return 0;
        p27_value *v = pair(s, V_ITER27, io.stack[top - 1], NULL); if (!v) return -1;
        io.stack[top - 1] = v; return 1;
    }
    return 0;
}
static int p27_defs_comp_flow(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow;
    size_t pc = *io.pc, top = *io.top;
    if (!c->comp_kind) return 0;
    const xxbyte_instruction *op = c->ops + pc;
    size_t bias = c->comp_kind == 1 ? 0 : 1;
    if (op->id == OP(FOR_ITER) && pc == (c->comp_kind == 1 ? 1u : 2u)) {
        if (f->depth || c->first || top != bias + 1 || io.stack[top - 1]->kind != V_ITERARG27
            || (bias && io.stack[0]->kind != (unsigned)(c->comp_kind == 2 ? V_SET : V_DICT)))
            return defs_fail(s, index, pc, "scoped FOR_ITER entry stack") ? 1 : -1;
        size_t exit = flow_target(c, pc);
        if (exit <= pc + 1 || exit >= c->count || top >= (size_t)c->view.metadata.stacksize) return -1;
        p27_frame *fr = flow_push(f, FK_COMP);
        p27_value *node = value(s, V_SCOPEDCOMP27), *item = value(s, V_ITEM);
        p27_value *gen = pair(s, V_GEN, NULL, io.stack[top - 1]);
        if (!fr || !node || !item || !gen || !append(s, node, gen)) return -1;
        node->flags = c->comp_kind; gen->extra = pc; gen->code = FLOW_NONE;
        fr->node = node; fr->gens = 1; fr->depth = 0; fr->start = *io.begin; fr->item = item;
        f->lop[pc] = OP(FOR_ITER); f->ltgt[pc] = (uint32_t)exit;
        flow_swap(c, fr); io.stack[(*io.top)++] = item; return 1;
    }
    p27_frame *fr = flow_top(f);
    if (!fr || fr->kind != FK_COMP || fr->node->kind != V_SCOPEDCOMP27) return 0;
    uint32_t append_id = c->comp_kind == 1 ? OP(YIELD_VALUE) : c->comp_kind == 2 ? OP(SET_ADD) : OP(MAP_ADD);
    if (op->id != append_id) return 0;
    size_t results = c->comp_kind == 3 ? 2 : 1;
    if (fr->item || c->first || top != bias + fr->gens + results || *io.chained
        || (bias && op->operands[0].extra != fr->gens + 1))
        return defs_fail(s, index, pc, "comprehension result depth/append operand") ? 1 : -1;
    p27_value *node = fr->node;
    node->a = io.stack[top - 1];
    if (results == 2) node->b = io.stack[top - 2]; /* value was evaluated before key */
    size_t q = pc;
    if (!bias) {
        if (q + 1 >= c->count || c->ops[q + 1].id != OP(POP_TOP)) return -1;
        ++q;
    }
    if (fr->gens >= c->count - q) return -1;
    size_t k = 0;
    for (p27_link *p = node->items; p; p = p->next, k++)
        if (io.stack[bias + k] != p->value->b || !p->value->a) return -1;
    if (k != fr->gens) return -1;
    for (size_t g = fr->gens; g-- > 0;) {
        p27_link *p = node->items;
        for (size_t i = 0; i < g; i++) p = p->next;
        p27_value *gen = p->value; ++q;
        if (c->ops[q].id != OP(JUMP_ABSOLUTE) || flow_target(c, q) != gen->extra)
            return defs_fail(s, index, q, "scoped comprehension back jump") ? 1 : -1;
        f->lop[q] = OP(JUMP_ABSOLUTE); f->ltgt[q] = (uint32_t)gen->extra;
        f->ltgt[gen->extra] = (uint32_t)(q + 1);
        for (uint32_t j = (uint32_t)gen->code; j != FLOW_NONE; j = f->mprev[j]) f->ltgt[j] = (uint32_t)q;
    }
    if (q + 1 >= c->count || (bias ? q + 2 != c->count || c->ops[q + 1].id != OP(RETURN_VALUE)
        : q + 3 != c->count || c->ops[q + 1].id != OP(LOAD_CONST) || c->ops[q + 2].id != OP(RETURN_VALUE)))
        return defs_fail(s, index, q, "scoped comprehension epilogue") ? 1 : -1;
    /* The ordinary return path also verifies the genexpr's None operand. */
    *io.top = bias;
    if (bias) io.stack[0] = node;
    c->defs->comprehension = node;
    flow_restore(c, fr); *io.begin = fr->start; --f->depth; *io.pc = q; return 1;
}
static int p27_defs_comp_call(p27_source *s, xdc_writer *w, p27_value *call, unsigned depth)
{
    if (!call->a || call->a->kind != V_FN || !s->codes[call->a->code].comp_kind) return 0;
    p27_code *c = s->codes + call->a->code;
    p27_value *node = c->defs ? c->defs->comprehension : NULL;
    if (depth > 64 || c->state != 2 || !node || call->count != 1 || call->flags != 1 || call->b || call->c
        || call->a->count || call->items->value->kind != V_ITER27 || !node->count) return -1;
    size_t saved = s->current;
    s->current = call->a->code;
    bool ok = wr(w, "(\n") && wr(w, c->comp_kind == 1 ? "(" : "{") && expression(s, w, node->a, depth + 1);
    if (ok && c->comp_kind == 3) ok = wr(w, ": ") && expression(s, w, node->b, depth + 1);
    for (p27_link *p = node->items; p && ok; p = p->next) {
        p27_value *gen = p->value;
        ok = wr(w, " for ") && expression(s, w, gen->a, depth + 1) && wr(w, " in ");
        if (p == node->items) {
            if (gen->b->kind != V_ITERARG27) { ok = false; break; }
            s->current = saved;
            if (ok) ok = expression(s, w, call->items->value->a, depth + 1);
            s->current = call->a->code;
        } else if (ok) ok = expression(s, w, gen->b, depth + 1);
        for (p27_link *filter = gen->items; filter && ok; filter = filter->next)
            ok = wr(w, " if ") && expression(s, w, filter->value, depth + 1);
    }
    s->current = saved;
    if (ok) ok = wr(w, c->comp_kind == 1 ? "))" : "})");
    if (ok) c->published = s->epoch;
    return ok ? 1 : -1;
}
