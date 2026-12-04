/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* CPython 2.7 block-stack protocols. Included by py27_flow.inc. The common
 * admission checks, operand validation, pool history, exact stack-size check
 * and peephole replay remain mandatory. No 3.x recovery enters this file. */
#define EXC27_FAIL(why) do { reason(s, index, pc, "2.7 protected: " why); return -1; } while (0)
#include "xxdecompiler_python_py27_joins62.inc"
static bool exc27_setup(uint32_t id)
{
    return id == OP(SETUP_EXCEPT) || id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH);
}
static bool exc27_peak(const p27_code *c, p27_flow_io io, size_t depth)
{
    if (depth > (size_t)c->view.metadata.stacksize) return false;
    if (depth > *io.deepest) *io.deepest = depth;
    return true;
}
/* Parse a binding, without admitting arbitrary stores of the protocol state.
 * Nested targets, attributes and subscripts require their own evaluation proof. */
static p27_value *exc27_binding(p27_source *s, p27_code *c, p27_flow_io io, size_t *at, size_t base)
{
    size_t pc = *at;
    if (pc >= c->count || !s->work) return NULL;
    --s->work;
    const xxbyte_instruction *op = c->ops + pc;
    if (op->id == OP(UNPACK_SEQUENCE)) {
        size_t n = (size_t)op->operands[0].extra;
        if (!n || n > 64 || n > c->count - pc - 1 || !exc27_peak(c, io, base + n)) return NULL;
        p27_value *v = value(s, V_TUPLE);
        if (!v) return NULL;
        ++*at;
        for (size_t i = 0; i < n; i++) {
            if (*at >= c->count || c->ops[*at].id == OP(UNPACK_SEQUENCE)) return NULL;
            if (!append(s, v, exc27_binding(s, c, io, at, base))) return NULL;
        }
        return v;
    }
    if (op->id != OP(STORE_FAST) && op->id != OP(STORE_NAME) && op->id != OP(STORE_GLOBAL)) return NULL;
    if (op->id == OP(STORE_NAME) && c != s->codes && !c->class_body) return NULL;
    uint32_t slot = (uint32_t)op->operands[0].extra;
    p27_value *v = name(s, c, op->id == OP(STORE_FAST) ? F(VARNAMES) : F(NAMES), slot);
    if (!v) return NULL;
    if (op->id == OP(STORE_FAST)) io.locals[slot] = 1;
    ++*at; return v;
}
static bool exc27_none(p27_source *s, p27_code *c, p27_flow_io io, size_t pc, size_t base)
{
    if (pc >= c->count || c->ops[pc].id != OP(LOAD_CONST)) return false;
    uint32_t slot = (uint32_t)c->ops[pc].operands[0].extra;
    p27_value *v = value(s, V_CONST);
    if (!v) return false;
    v->object = member(s, c, F(CONSTS), slot);
    if (!none(s, v)) return false;
    v->extra = pc; v->code = slot; v->depth = base; v->flags = N_IGNORE;
    v->literal_next = c->literals; c->literals = v; io.constants[slot] = 1;
    return exc27_peak(c, io, base + 1);
}
static bool p27_exc_pending(const struct p27_flow *f, const p27_frame *loop)
{
    for (size_t i = (size_t)(loop - f->frames) + 1; i < f->depth; i++) {
        const p27_frame *fr = f->frames + i;
        if (fr->kind == FK_WITH27 || fr->kind == FK_FINALLY27
            || (fr->kind == FK_EXCEPT27 && fr->phase == PH_TRY27)) return true;
    }
    return false;
}
/* A lexical SETUP_* owns one END_FINALLY. Loops have their own POP_BLOCK,
 * and do not participate in this pairing. The work bound covers this scan. */
static size_t exc27_end(p27_source *s, const p27_code *c, size_t target, size_t limit)
{
    size_t nested = 0;
    for (size_t q = target; q < limit; q++) {
        if (!s->work) return SIZE_MAX;
        --s->work;
        if (exc27_setup(c->ops[q].id)) ++nested;
        else if (c->ops[q].id == OP(END_FINALLY)) {
            if (!nested) return q;
            --nested;
        }
    }
    return SIZE_MAX;
}
static bool exc27_close(p27_source *s, p27_code *c, struct p27_flow *f, p27_flow_io io)
{
    p27_frame *fr = flow_top(f);
    p27_value *tail = flow_list(s, c), *node = fr->node;
    if (!tail || !node || *io.top != fr->depth) return false;
    if (fr->kind == FK_EXCEPT27 || fr->kind == FK_FINALLY27) node->c = fr->kind == FK_FINALLY27 || tail->next ? tail : NULL;
    flow_restore(c, fr); --f->depth;
    *io.terminal = false; *io.printing = NULL;
    return flow_add(c, node, fr->start);
}
static int exc27_handler(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow;
    p27_frame *fr = flow_top(f); size_t pc = *io.pc;
    if (*io.top != fr->depth || c->first || fr->gens >= 64) EXC27_FAIL("handler entry stack or count");
    ++fr->gens; *io.terminal = false; *io.printing = NULL;
    fr->item = pair(s, S_HANDLER27, NULL, NULL);
    if (fr->item) fr->item->extra = pc;
    if (!fr->item || !exc27_peak(c, io, fr->depth + 3)) EXC27_FAIL("handler allocation or stack depth");
    if (c->ops[pc].id == OP(POP_TOP)) {
        if (pc + 2 >= fr->end || c->ops[pc + 1].id != OP(POP_TOP) || c->ops[pc + 2].id != OP(POP_TOP))
            EXC27_FAIL("bare handler must discard exactly three exception values");
        fr->phase = PH_HANDLER27; fr->label = fr->end;
        fr->real_exit = flow_uncond(c->ops[fr->label - 1].id);
        fr->exit = fr->limit = fr->real_exit ? fr->label - 1 : fr->label;
        *io.pc = pc + 2; return 1;
    }
    if (c->ops[pc].id != OP(DUP_TOP) || !exc27_peak(c, io, fr->depth + 4)) EXC27_FAIL("typed handler must duplicate the exception type");
    p27_value *marker = value(s, V_ITEM);
    if (!marker) EXC27_FAIL("handler state allocation");
    for (size_t i = 0; i < 4; i++) io.stack[(*io.top)++] = marker;
    fr->cond = marker; fr->phase = PH_MATCH27; fr->limit = fr->end;
    ++f->dup;
    return 1;
}
static int p27_exc_boundary(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow;
    p27_frame *fr = flow_top(f); size_t pc = *io.pc;
    if (!s->work) EXC27_FAIL("work limit");
    --s->work;
    if (fr->phase == PH_TRY27) {
        if (pc < fr->label) return 0;
        if (pc != fr->label || *io.top != flow_base(f) || c->ops[pc].id != OP(POP_BLOCK)) EXC27_FAIL("protected body does not end at its POP_BLOCK");
        fr->body = flow_list(s, c);
        if (!fr->body) EXC27_FAIL("body allocation");
        fr->node->b = fr->body;
        *io.terminal = false; *io.printing = NULL;
        if (fr->kind == FK_EXCEPT27) {
            if (!flow_uncond(c->ops[pc + 1].id)) EXC27_FAIL("normal exception exit is not a jump");
            f->lop[pc + 1] = OP(JUMP_FORWARD); f->ltgt[pc + 1] = (uint32_t)(fr->end + 1);
            fr->phase = PH_MATCH27; fr->limit = fr->end;
            *io.pc = pc + 1; return 1;
        }
        if (!exc27_none(s, c, io, pc + 1, *io.top)) EXC27_FAIL("normal cleanup exit must load literal None");
        if (fr->kind == FK_FINALLY27) {
            if (!exc27_peak(c, io, fr->depth + 3)) EXC27_FAIL("finally stack depth");
            p27_value *marker = value(s, V_ITEM);
            if (!marker) EXC27_FAIL("finally state allocation");
            for (size_t i = 0; i < 3; i++) io.stack[(*io.top)++] = marker;
        }
        fr->phase = PH_FINAL27; fr->limit = fr->end;
        *io.pc = pc + 1; return 1;
    }
    if (fr->kind == FK_EXCEPT27 && fr->phase == PH_HANDLER27) {
        if (pc < fr->exit) return 0;
        if (pc != fr->exit || *io.top != fr->depth) EXC27_FAIL("handler exit stack or boundary");
        fr->item->b = flow_list(s, c);
        if (!fr->item->b || !append(s, fr->node, fr->item)) EXC27_FAIL("handler allocation");
        if (fr->real_exit) {
            f->lop[pc] = OP(JUMP_FORWARD); f->ltgt[pc] = (uint32_t)fr->outer;
            *io.pc = pc; fr->phase = PH_MATCH27; fr->limit = fr->end;
            *io.terminal = false; return 1;
        }
        if (!pc || c->ops[pc - 1].id != OP(RETURN_VALUE) || f->ins_op[pc]) EXC27_FAIL("missing handler exit is not a removed return jump");
        f->ins_op[pc] = OP(JUMP_FORWARD); f->ins_tgt[pc] = (uint32_t)fr->outer; f->ins_owner[pc] = (uint32_t)fr->item->extra;
        fr->phase = PH_MATCH27; fr->limit = fr->end; *io.terminal = false;
    }
    if (fr->kind == FK_EXCEPT27 && fr->phase == PH_MATCH27 && pc == fr->label && pc != fr->end && !c->first && *io.top == fr->depth)
        return exc27_handler(s, index, io);
    if (fr->kind == FK_EXCEPT27 && fr->phase == PH_MATCH27 && pc == fr->target && !fr->gens)
        return exc27_handler(s, index, io);
    if (fr->kind == FK_EXCEPT27 && fr->phase == PH_MATCH27 && pc == fr->end) {
        if (c->first || *io.top != fr->depth || !fr->gens) EXC27_FAIL("unmatched exception cleanup state");
        p27_history55_else(s, c, f, fr);
        fr->phase = PH_ELSE27; fr->limit = fr->outer; *io.terminal = false;
        return 1;
    }
    if (fr->kind == FK_EXCEPT27 && fr->phase == PH_ELSE27) {
        if (pc < fr->outer) return 0;
        if (pc != fr->outer || !exc27_close(s, c, f, io)) EXC27_FAIL("try else join stack or boundary");
        return 2;
    }
    if (fr->phase == PH_FINAL27 && pc >= fr->end) {
        if (pc != fr->end || c->ops[pc].id != OP(END_FINALLY)) EXC27_FAIL("cleanup end boundary");
        size_t reserve = fr->kind == FK_WITH27 ? 4 : 3;
        if (*io.top != fr->depth + reserve) EXC27_FAIL("cleanup leaves an unrelated pending value");
        bool terminal = *io.terminal;
        *io.top = fr->depth;
        if (!exc27_close(s, c, f, io)) EXC27_FAIL("cleanup allocation");
        if (pc + 1 == c->count) *io.terminal = terminal;
        return 1;
    }
    return 0;
}
static int p27_exc_step(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow;
    p27_frame *fr = flow_top(f); size_t pc = *io.pc;
    uint32_t id = c->ops[pc].id;
    if (exc27_setup(id)) {
        size_t base = flow_base(f), target = flow_target(c, pc), limit = flow_limit(f, c, f->depth);
        bool with = id == OP(SETUP_WITH);
        if (*io.terminal || *io.chained || flow_in_expression(f) || *io.top != base + (size_t)with
            || target == SIZE_MAX || target < pc + 3 || target >= limit) EXC27_FAIL("setup target, stack or region");
        size_t end = exc27_end(s, c, target, limit);
        if (end == SIZE_MAX || target < 2 || c->ops[target - 2].id != OP(POP_BLOCK)) EXC27_FAIL("setup lacks its complete lexical cleanup");
        if (with && (c->ops[target].id != OP(WITH_CLEANUP) || end != target + 1)) EXC27_FAIL("with cleanup must be WITH_CLEANUP END_FINALLY");
        size_t outer = end + 1;
        if (id == OP(SETUP_EXCEPT)) {
            if (!flow_uncond(c->ops[target - 1].id)) EXC27_FAIL("try body normal exit opcode");
            /* Retained handler exits identify the end of else. Descendant
             * regions and branch exits are excluded by lexical nesting. */
            size_t nested = 0;
            for (size_t q = target; q < end; q++) {
                if (!s->work) EXC27_FAIL("handler scan work limit");
                --s->work;
                if (exc27_setup(c->ops[q].id)) ++nested;
                else if (c->ops[q].id == OP(END_FINALLY) && nested) --nested;
                if (!nested && flow_uncond(c->ops[q].id)) {
                    size_t t = flow_target(c, q);
                    t = p27_history62_handler_join(s, c, f, end, limit, q, t);
                    if (t > end) {
                        t = flow_label(t, limit, q);
                        if (outer != end + 1 && outer != t) EXC27_FAIL("handler exits disagree on the else join");
                        outer = t;
                    }
                }
            }
            if (outer < end + 1 || outer > limit || outer >= c->count) EXC27_FAIL("try else join outside region");
        }
        p27_value *manager = with ? io.stack[--*io.top] : NULL;
        fr = flow_push(f, with ? FK_WITH27 : id == OP(SETUP_EXCEPT) ? FK_EXCEPT27 : FK_FINALLY27);
        if (!fr) EXC27_FAIL("protected nesting limit");
        fr->phase = PH_TRY27; fr->start = *io.begin; fr->jpc = pc; fr->target = target;
        fr->label = target - 2; fr->end = end; fr->outer = outer; fr->depth = base; fr->limit = target - 2;
        fr->node = pair(s, with ? S_WITH27 : id == OP(SETUP_EXCEPT) ? S_TRY27 : S_FINALLY27, manager, NULL);
        if (!fr->node) EXC27_FAIL("protected node allocation");
        flow_swap(c, fr); *io.printing = NULL;
        f->lop[pc] = id; f->ltgt[pc] = (uint32_t)target;
        if (with) {
            ++f->managers;
            size_t at = pc + 1;
            if (at >= fr->label) EXC27_FAIL("with entry binding boundary");
            if (c->ops[at].id == OP(POP_TOP)) ++at;
            else if (!(fr->node->c = exc27_binding(s, c, io, &at, base + 4))) EXC27_FAIL("with binding evaluation is not proven");
            if (at > fr->label || !exc27_peak(c, io, base + 5)) EXC27_FAIL("with entry stack depth");
            p27_value *marker = value(s, V_ITEM);
            if (!marker) EXC27_FAIL("with state allocation");
            for (size_t i = 0; i < 4; i++) io.stack[(*io.top)++] = marker;
            *io.pc = at - 1;
        }
        return 1;
    }
    if (fr && fr->kind == FK_EXCEPT27 && fr->phase == PH_MATCH27 && id == OP(COMPARE_OP)) {
        if (c->ops[pc].operands[0].extra != 10 || *io.top != fr->depth + 5 || pc + 4 >= fr->end
            || io.stack[fr->depth + 3] != fr->cond || c->first) EXC27_FAIL("exception match operands or pending effects");
        if (c->ops[pc + 1].id != OP(POP_JUMP_IF_FALSE) || c->ops[pc + 2].id != OP(POP_TOP)) EXC27_FAIL("exception match jump kind or type discard");
        size_t next = flow_target(c, pc + 1), at = pc + 3;
        if (next <= pc + 4 || next > fr->end || (c->ops[next].id != OP(DUP_TOP) && c->ops[next].id != OP(POP_TOP) && c->ops[next].id != OP(END_FINALLY))) EXC27_FAIL("exception mismatch target is not the next handler");
        fr->item->a = io.stack[*io.top - 1]; fr->item->extra = pc + 1;
        if (c->ops[at].id == OP(POP_TOP)) ++at;
        else if (!(fr->item->c = exc27_binding(s, c, io, &at, fr->depth + 1))) EXC27_FAIL("exception alias binding is not proven");
        if (at >= next || c->ops[at].id != OP(POP_TOP)) EXC27_FAIL("exception traceback discard");
        f->lop[pc + 1] = OP(POP_JUMP_IF_FALSE); f->ltgt[pc + 1] = (uint32_t)next;
        fr->phase = PH_HANDLER27; fr->label = next;
        fr->real_exit = flow_uncond(c->ops[next - 1].id);
        fr->exit = fr->limit = fr->real_exit ? next - 1 : next;
        *io.top = fr->depth; *io.pc = at; *io.terminal = false;
        return 1;
    }
    if (fr && fr->kind == FK_WITH27 && fr->phase == PH_FINAL27 && pc == fr->target && id == OP(WITH_CLEANUP)) {
        if (*io.top != fr->depth + 4 || c->first) EXC27_FAIL("with cleanup state");
        return 1;
    }
    if (id == OP(CONTINUE_LOOP)) {
        p27_frame *loop = flow_loop(f, flow_base(f), *io.top);
        if (!loop || !p27_exc_pending(f, loop) || flow_target(c, pc) != loop->top_pc || *io.terminal || *io.chained) EXC27_FAIL("CONTINUE_LOOP has no matching protected loop exit");
        for (size_t i = (size_t)(loop - f->frames) + 1; i < f->depth; i++)
            if (f->frames[i].kind == FK_FINALLY27 && f->frames[i].phase == PH_FINAL27) EXC27_FAIL("continue in finally is not Python 2.7 syntax");
        if (!flow_add(c, value(s, S_CONTINUE), pc)) EXC27_FAIL("continue allocation");
        f->lop[pc] = id; f->ltgt[pc] = (uint32_t)loop->top_pc;
        *io.terminal = true; *io.printing = NULL; return 1;
    }
    return 0;
}
static bool p27_exc_flatten(p27_source *s, p27_value *v, p27_value ***tail, unsigned depth)
{
    if (!v->b || !flow_flatten(s, v->b->next, tail, depth)) return false;
    for (p27_link *p = v->items; p; p = p->next)
        if (!p->value->b || !flow_flatten(s, p->value->b->next, tail, depth)) return false;
    return v->kind == S_WITH27 || !v->c || flow_flatten(s, v->c->next, tail, depth);
}
static bool p27_exc_statement(p27_source *s, xdc_writer *w, p27_value **st, p27_flow_print *fp)
{
    p27_value *v = *st;
    if (v->kind == S_TRY27 || v->kind == S_FINALLY27) return wr(w, "try") && flow_enter(w, st, fp, v->b);
    if (v->kind != S_WITH27 || !wr(w, "with ") || !expression(s, w, v->a, 0)) return false;
    if (v->c && (!wr(w, " as ") || !expression(s, w, v->c, 0))) return false;
    return flow_enter(w, st, fp, v->b);
}
/* Called after the common printer removed the body's indentation. */
static int p27_exc_leave(p27_source *s, xdc_writer *w, p27_value **st, p27_flow_print *fp)
{
    p27_value *v = fp->node[fp->depth - 1], *head = NULL;
    unsigned phase = fp->phase[fp->depth - 1];
    if (v->kind != S_TRY27 && v->kind != S_FINALLY27 && v->kind != S_WITH27) return 0;
    if (v->kind == S_TRY27 && phase < v->count) {
        p27_link *p = v->items;
        for (unsigned i = 0; i < phase; i++) p = p->next;
        p27_value *h = p->value;
        if (!wr(w, "except")) return -1;
        if (h->a && (!wr(w, " ") || !expression(s, w, h->a, 0))) return -1;
        if (h->c && (!wr(w, ", ") || !expression(s, w, h->c, 0))) return -1;
        if (!wr(w, ":\n")) return -1;
        head = h->b;
    } else if (v->kind != S_WITH27 && v->c && phase == (v->kind == S_TRY27 ? v->count : 0)) {
        if (!wr(w, v->kind == S_FINALLY27 ? "finally:\n" : "else:\n")) return -1;
        head = v->c;
    }
    if (head) {
        if (!xdc_writer_indent(w, 1) || (!head->next && !wr(w, "pass\n"))) return -1;
        ++fp->phase[fp->depth - 1]; *st = head; return 1;
    }
    --fp->depth; *st = fp->resume[fp->depth]; return 1;
}
#undef EXC27_FAIL

/* CPython allocates non-parameter fast slots at their first emitted use.
 * These protocols do not delete any such use. Retain the table order rather
 * than silently changing a hand-built alias or body binding on recompilation. */
static bool p27_exc_locals(p27_source *s, p27_code *c, size_t index)
{
    bool protected_code = false;
    for (size_t pc = 0; pc < c->count; pc++) {
        if (!s->work) return false;
        --s->work;
        if (exc27_setup(c->ops[pc].id)) protected_code = true;
    }
    if (!protected_code || !index || c->class_body) return true;
    size_t n = c->view.metadata.local_count;
    size_t next = (size_t)c->view.metadata.argcount + !!(c->view.metadata.flags & 4u) + !!(c->view.metadata.flags & 8u);
    uint8_t *seen = xdc_arena_alloc(&s->arena, n + 1);
    if (!seen || next > n) return false;
    memset(seen, 0, n + 1); memset(seen, 1, next);
    for (size_t pc = 0; pc < c->count; pc++) {
        if (!s->work) return false;
        --s->work;
        const xxbyte_instruction *op = c->ops + pc;
        if (op->id != OP(LOAD_FAST) && op->id != OP(STORE_FAST) && op->id != OP(DELETE_FAST)) continue;
        size_t slot = (size_t)op->operands[0].extra;
        if (slot >= n) return false;
        if (seen[slot]) continue;
        if (slot != next) { reason(s, index, pc, "2.7 protected: fast-local first-use order is not the compiler's"); return false; }
        seen[slot] = 1; ++next;
    }
    return next == n;
}
