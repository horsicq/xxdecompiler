/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Python 2.7 phase 3: branches, short-circuits, loops and inline list
 * comprehensions. Included at the end of xxdecompiler_python_py27_source.c.
 *
 * The straight-line walker calls p27_flow_step before every instruction.
 * Control instructions open and close frames on a small stack; every frame
 * records the jump the compiler emitted before the peephole pass (the
 * "logical" jump). p27_flow_finish then replays CPython 2.7's peephole jump
 * rules over the logical stream and requires the exact original stream:
 * every jump opcode and every target. A guess that does not reproduce the
 * original is a named fallback, never source. */
enum { V_BOOL = 100, V_IFEXP, V_CHAIN, V_LISTCOMP, V_ITEM, V_GEN, V_CMPOP,
    S_IF, S_WHILE, S_FOR, S_ASSERT, S_BREAK, S_CONTINUE, S_RETURNX };
enum { S_TRY27 = 200, S_HANDLER27, S_FINALLY27, S_WITH27 };
enum { FK_IF = 1, FK_LOOP, FK_BOOL, FK_TERM, FK_CHAIN, FK_COMP, FK_ASSERT, FK_EXCEPT27, FK_FINALLY27, FK_WITH27 };
enum { PH_TRY27 = 10, PH_MATCH27, PH_HANDLER27, PH_ELSE27, PH_FINAL27 };
enum { PH_THEN, PH_ELSE, PH_EXPR_ELSE, PH_HEAD, PH_BODY, PH_LOOPELSE };
#define FLOW_NONE UINT32_MAX
#define FLOW_MAX_FRAMES 64u
#define FLOW_MERGE_TAG (SIZE_MAX - 1)
typedef struct p27_frame {
    unsigned kind, phase;
    bool sense, ifexp, real_exit, has_test, is_for, w1_ok;
    size_t jpc, target, label, exit, end, limit, outer, depth, start, top_pc, gens, return_target;
    p27_value *cond, *then_value, *body, *iter, *item, *node, *saved_first, *saved_last;
} p27_frame;
struct p27_flow {
    p27_frame frames[FLOW_MAX_FRAMES];
    size_t depth, dup, rot2, rot3, managers;
    uint32_t *lop, *ltgt, *ins_op, *ins_tgt, *ins_owner, *mprev;
    uint8_t *ins_not, *implicit;
    bool used;
};
#include "xxdecompiler_python_py27_suite55.inc"

typedef struct p27_item { uint32_t op, tgt, orig, addr, from, arg; uint8_t size, nop, target, self; } p27_item;

static int p27_continue_operand(p27_source *, size_t, p27_flow_io, p27_value *, size_t, size_t, bool, bool);
static bool p27_exc_locals(p27_source *, p27_code *, size_t);
static int p27_exc_step(p27_source *, size_t, p27_flow_io);
static int p27_exc_boundary(p27_source *, size_t, p27_flow_io);
static bool p27_exc_flatten(p27_source *, p27_value *, p27_value ***, unsigned);
static bool p27_exc_statement(p27_source *, xdc_writer *, p27_value **, p27_flow_print *);
static int p27_exc_leave(p27_source *, xdc_writer *, p27_value **, p27_flow_print *);
static bool p27_exc_pending(const struct p27_flow *, const p27_frame *);

static bool flow_uncond(uint32_t id) { return id == OP(JUMP_FORWARD) || id == OP(JUMP_ABSOLUTE); }
static bool flow_cond_id(uint32_t id)
{
    return id == OP(POP_JUMP_IF_FALSE) || id == OP(POP_JUMP_IF_TRUE) || id == OP(JUMP_IF_FALSE_OR_POP) || id == OP(JUMP_IF_TRUE_OR_POP);
}
static bool flow_sense(uint32_t id) { return id == OP(POP_JUMP_IF_TRUE) || id == OP(JUMP_IF_TRUE_OR_POP); }
static bool flow_control(uint32_t id)
{
    return flow_cond_id(id) || flow_uncond(id) || id == OP(SETUP_LOOP) || id == OP(GET_ITER) || id == OP(FOR_ITER)
        || id == OP(POP_BLOCK) || id == OP(BREAK_LOOP) || id == OP(LIST_APPEND)
        || id == OP(SETUP_EXCEPT) || id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH)
        || id == OP(CONTINUE_LOOP) || id == OP(END_FINALLY) || id == OP(WITH_CLEANUP);
}
/* Instruction index of a jump's target, or SIZE_MAX. */
static size_t flow_target(const p27_code *c, size_t pc)
{
    const xxbyte_instruction *op = c->ops + pc;
    if (!op->operand_count || op->operands[0].type != XXBYTE_OPERAND_BRANCH) return SIZE_MAX;
    uint64_t address = (uint64_t)op->operands[0].value;
    if (address > c->view.metadata.code_size || c->offsets[address] == UINT32_MAX) return SIZE_MAX;
    return c->offsets[address];
}
static bool p27_flow_assertion_load(const p27_code *c, size_t pc)
{
    if (!pc || c->ops[pc].id != OP(LOAD_GLOBAL) || c->ops[pc - 1].id != OP(POP_JUMP_IF_TRUE)) return false;
    size_t end = flow_target(c, pc - 1);
    if (end <= pc || end > c->count || c->ops[end - 1].id != OP(RAISE_VARARGS)
        || !c->ops[end - 1].operand_count || c->ops[end - 1].operands[0].extra < 1
        || c->ops[end - 1].operands[0].extra > 2) return false;
    /* The complete assert frame is checked before this load can disappear. */
    return true;
}
static p27_frame *flow_top(struct p27_flow *f) { return f->depth ? f->frames + f->depth - 1 : NULL; }
static p27_frame *flow_push(struct p27_flow *f, unsigned kind)
{
    if (f->depth >= FLOW_MAX_FRAMES) return NULL;
    p27_frame *fr = f->frames + f->depth++;
    memset(fr, 0, sizeof(*fr)); fr->kind = kind; fr->limit = SIZE_MAX; fr->jpc = SIZE_MAX;
    return fr;
}
/* Statement-level stack depth: one iterator per enclosing for body. */
static size_t flow_base(const struct p27_flow *f)
{
    size_t base = 0;
    for (size_t i = 0; i < f->depth; i++) if (f->frames[i].kind == FK_LOOP && f->frames[i].is_for && f->frames[i].phase == PH_BODY) ++base;
    for (size_t i = 0; i < f->depth; i++) {
        const p27_frame *fr = f->frames + i;
        if (fr->kind == FK_WITH27) base += 4;
        else if (fr->kind == FK_FINALLY27 && fr->phase == PH_FINAL27) base += 3;
        else if (fr->kind == FK_EXCEPT27 && fr->phase == PH_MATCH27) base += 3;
    }
    return base;
}
/* Statements cannot start while an expression is still being built. */
static bool flow_in_expression(const struct p27_flow *f)
{
    if (!f->depth) return false;
    const p27_frame *fr = f->frames + f->depth - 1;
    return fr->kind == FK_BOOL || fr->kind == FK_TERM || fr->kind == FK_CHAIN || fr->kind == FK_COMP || (fr->kind == FK_IF && fr->ifexp);
}
static bool p27_flow_statement_base(const p27_code *c, const p27_value *st, size_t top)
{
    const struct p27_flow *f = c->flow;
    if (!f) return top == 0;
    if (!flow_in_expression(f) && top == flow_base(f)) return true;
    if (!f->depth) return false;
    const p27_frame *fr = f->frames + f->depth - 1;
    /* A leaking comprehension binding is temporarily represented by one
     * store; the next flow step consumes it into the exact generator target. */
    return fr->kind == FK_COMP && fr->item && st->kind == S_STORE
        && st->b == fr->item && !st->items && !st->count
        && top == fr->depth + p27_defs_comp_bias(fr->node) + fr->gens;
}
/* The same for a test jump: pending short-circuit skips belong to the test
 * that is being built, so only the frame below them decides. */
static bool flow_test_in_expression(const struct p27_flow *f)
{
    size_t i = f->depth;
    while (i && f->frames[i - 1].kind == FK_TERM) --i;
    if (!i) return false;
    const p27_frame *fr = f->frames + i - 1;
    return fr->kind == FK_BOOL || fr->kind == FK_CHAIN || fr->kind == FK_COMP || (fr->kind == FK_IF && fr->ifexp);
}
/* Position where the region enclosing frames[below] must end. */
static size_t flow_limit(const struct p27_flow *f, const p27_code *c, size_t below)
{
    for (size_t i = below; i-- > 0;) if (f->frames[i].limit != SIZE_MAX) return f->frames[i].limit;
    return c->count;
}
/* A forward target inside the region is direct; any other target was
 * threaded through the jump that ends the region. */
static size_t flow_label(size_t target, size_t limit, size_t pc) { return target > pc && target <= limit ? target : limit; }
static void flow_swap(p27_code *c, p27_frame *fr) { fr->saved_first = c->first; fr->saved_last = c->last; c->first = c->last = NULL; }
static void flow_restore(p27_code *c, const p27_frame *fr) { c->first = fr->saved_first; c->last = fr->saved_last; }
static p27_value *flow_list(p27_source *s, p27_code *c)
{
    p27_value *head = value(s, V_ITEM);
    if (!head) return NULL;
    head->next = c->first; c->first = c->last = NULL;
    for (p27_value *st = head->next; st; st = st->next) if (st->kind == S_RETURN) st->kind = S_RETURNX;
    return head;
}
static p27_value *flow_bool(p27_source *s, bool or_op, p27_value *left, p27_value *right, size_t tag)
{
    unsigned op = or_op ? 2u : 1u;
    if (!left || !right) return NULL;
    if (right->kind == V_BOOL && right->flags == op && right->extra == tag && tag != FLOW_MERGE_TAG) {
        p27_link *link = (p27_link *)xdc_arena_alloc(&s->arena, sizeof(*link));
        if (!link || !s->work || right->count >= P27_MAX) return NULL;
        --s->work; link->value = left; link->next = right->items; right->items = link; ++right->count;
        return right;
    }
    if (left->kind == V_BOOL && left->flags == op && left->extra == tag && tag == FLOW_MERGE_TAG) return append(s, left, right) ? left : NULL;
    p27_value *v = value(s, V_BOOL);
    if (!v || !append(s, v, left) || !append(s, v, right)) return NULL;
    v->flags = op; v->extra = tag; return v;
}
static p27_value *flow_not(p27_source *s, p27_value *v)
{
    p27_value *n = pair(s, V_UNARY, v, NULL);
    if (n) n->text = "not ";
    return n;
}
static bool flow_add(p27_code *c, p27_value *node, size_t start)
{
    if (!node) return false;
    node->start = start; node->next = NULL;
    return statement(c, node);
}
static bool flow_close_if(p27_source *s, p27_code *c, struct p27_flow *f, p27_value *body, p27_value *orelse)
{
    p27_frame *fr = flow_top(f);
    p27_value *node = pair(s, S_IF, fr->sense ? flow_not(s, fr->cond) : fr->cond, body);
    if (!node || !node->a || !body) return false;
    node->c = orelse;
    flow_restore(c, fr); --f->depth;
    return flow_add(c, node, fr->start);
}
/* The body of a loop ended at p. For test and for loops p is the anchor
 * (POP_BLOCK), consumed here; `while 1` has no anchor and closes at end.
 * Returns 1 when the anchor was consumed, 0 when the loop closed, -1. */
static int flow_loop_tail(p27_source *s, p27_code *c, struct p27_flow *f, p27_flow_io io, size_t p)
{
    p27_frame *fr = flow_top(f);
    p27_value *body = flow_list(s, c);
    if (!body) return -1;
    if (fr->is_for) {
        p27_value *st = body->next;
        if (!st || st->kind != S_STORE || st->b != fr->item || st->items || st->count || !st->a) return -1;
        fr->then_value = st->a; body->next = st->next;
        if (*io.top != fr->depth + 1 || io.stack[*io.top - 1] != fr->iter) return -1;
        --*io.top;
    } else if (*io.top != fr->depth) return -1;
    fr->body = body;
    int anchor = 0;
    if (fr->w1_ok && p == fr->label && p < c->count) {
        if (c->ops[p].id == OP(POP_BLOCK)) anchor = 1;
        else if (c->view.mode == XXBYTE_PYTHON_MODE(2, 7) && p == fr->end && p + 1 < c->count
            && flow_uncond(c->ops[p].id) && flow_target(c, p) == flow_target(c, fr->start)) anchor = 2;
    }
    if (!anchor) return -1;
    fr->phase = PH_LOOPELSE; fr->limit = fr->end; *io.terminal = false; *io.printing = NULL;
    (void)f;
    return anchor;
}
/* The body ends at the back jump in front of the anchor; a back jump that
 * followed a return was removed by the peephole pass. */
static bool flow_loop_limit(const p27_code *c, p27_frame *fr)
{
    size_t anchor = fr->label;
    fr->w1_ok = true;
    if (c->ops[anchor - 1].id == OP(JUMP_ABSOLUTE) && flow_target(c, anchor - 1) == fr->top_pc) { fr->limit = anchor - 1; fr->real_exit = true; }
    else if (c->ops[anchor - 1].id == OP(RETURN_VALUE)) { fr->limit = anchor; fr->real_exit = false; }
    else fr->w1_ok = false;
    return fr->w1_ok;
}
static bool flow_close_loop(p27_source *s, p27_code *c, struct p27_flow *f)
{
    p27_frame *fr = flow_top(f);
    p27_value *orelse = flow_list(s, c), *node;
    if (!orelse) return false;
    if (!orelse->next) orelse = NULL;
    if (fr->is_for) {
        node = pair(s, S_FOR, fr->then_value, fr->body);
        if (!node || !append(s, node, fr->iter)) return false;
    } else node = pair(s, S_WHILE, !fr->has_test ? NULL : fr->sense ? flow_not(s, fr->cond) : fr->cond, fr->body);
    if (!node || (fr->has_test && !node->a)) return false;
    node->c = orelse;
    flow_restore(c, fr); --f->depth;
    return flow_add(c, node, fr->start);
}
static bool flow_close_assert(p27_source *s, p27_code *c, struct p27_flow *f)
{
    p27_frame *fr = flow_top(f);
    p27_value *st = c->first, *who, *message = NULL;
    if (!st || st->next || st->kind != S_RAISE || st->count != 1) return false;
    who = st->items->value;
    if (who->kind == V_CALL) {
        if (who->count != 1 || who->flags != 1 || who->b || who->c) return false;
        message = who->items->value; who = who->a;
    }
    if (who->kind != V_NAME || strcmp(who->text, "AssertionError") || c->ops[fr->jpc + 1].id != OP(LOAD_GLOBAL)) return false;
    const char *loaded = text(s, member(s, c, F(NAMES), (uint32_t)c->ops[fr->jpc + 1].operands[0].extra));
    if (!loaded || strcmp(loaded, "AssertionError")) return false;
    p27_value *node = pair(s, S_ASSERT, fr->cond, message);
    if (!node) return false;
    f->implicit[fr->jpc + 1] = 1;
    flow_restore(c, fr); --f->depth;
    return flow_add(c, node, fr->start);
}
#define FLOW_FAIL(why) do { reason(s, index, pc, "2.7 control flow: " why); return -1; } while (0)
/* Close every frame whose boundary is the instruction about to run. */
static int flow_boundaries(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow; size_t pc = *io.pc;
    for (;;) {
        p27_frame *fr = flow_top(f);
        if (!fr) return 0;
        if (fr->kind == FK_EXCEPT27 || fr->kind == FK_FINALLY27 || fr->kind == FK_WITH27) {
            int handled = p27_exc_boundary(s, index, io);
            if (handled == 2) continue;
            return handled;
        }
        if (!s->work) FLOW_FAIL("work limit");
        --s->work;
        if (fr->kind == FK_BOOL) {
            if (fr->label < pc) FLOW_FAIL("short-circuit value does not end at its label");
            if (fr->label > pc) return 0;
            if (*io.top != fr->depth + 1 || c->last != fr->saved_last) FLOW_FAIL("short-circuit value has no single result");
            p27_value *v = flow_bool(s, fr->sense, fr->cond, io.stack[*io.top - 1], pc);
            if (!v) FLOW_FAIL("resource limit");
            io.stack[*io.top - 1] = v; f->ltgt[fr->jpc] = (uint32_t)pc; *io.begin = fr->start; --f->depth;
        } else if (fr->kind == FK_TERM) {
            if (fr->target <= pc) FLOW_FAIL("short-circuit skip was not joined");
            return 0;
        } else if (fr->kind == FK_IF && fr->phase == PH_THEN) {
            if (fr->exit < pc) FLOW_FAIL("branch body passes its exit");
            if (fr->real_exit || fr->exit > pc) return 0;
            if (fr->ifexp || *io.top != fr->depth || fr->depth != flow_base(f) || !pc || c->ops[pc - 1].id != OP(RETURN_VALUE))
                FLOW_FAIL("branch without exit jump does not end in return");
            if (f->ins_op[pc]) FLOW_FAIL("two removed jumps at one position");
            /* The removed jump leaves one trace: its target stays a block
             * start, so dead code there (the region's own exit jump or the
             * implicit return) survives a preceding RETURN_VALUE. Then the
             * rest of the region is this statement's else body. */
            size_t q = fr->outer == c->count ? c->count - 2 : fr->outer;
            bool kept = q > pc && q < c->count && q + 1 < c->count && c->ops[q - 1].id == OP(RETURN_VALUE)
                && (flow_uncond(c->ops[q].id) || (c->ops[q].id == OP(LOAD_CONST) && q + 2 == c->count && c->ops[q + 1].id == OP(RETURN_VALUE)));
            /* ... unless a recovered jump already makes it a block start. */
            if (kept && pc > s->work) FLOW_FAIL("work limit");
            if (kept) s->work -= pc;
            for (size_t j = 0; kept && j < pc; j++) if (f->lop[j] && f->ltgt[j] == q) kept = false;
            f->ins_owner[pc] = (uint32_t)fr->jpc;
            f->ins_op[pc] = OP(JUMP_FORWARD); f->ins_tgt[pc] = (uint32_t)(kept ? q : pc);
            *io.terminal = false; *io.printing = NULL;
            if (kept) {
                fr->body = flow_list(s, c); fr->phase = PH_ELSE; fr->end = fr->limit = q;
                if (!fr->body) FLOW_FAIL("resource limit");
                return 0;
            }
            if (!flow_close_if(s, c, f, flow_list(s, c), NULL)) FLOW_FAIL("resource limit");
        } else if (fr->kind == FK_IF && fr->phase == PH_ELSE) {
            if (fr->end < pc) FLOW_FAIL("else body passes its end");
            if (fr->end > pc) return 0;
            if (*io.top != fr->depth) FLOW_FAIL("else body leaves a value");
            if (!flow_close_if(s, c, f, fr->body, flow_list(s, c))) FLOW_FAIL("resource limit");
            *io.terminal = false; *io.printing = NULL;
        } else if (fr->kind == FK_IF) {
            if (fr->end < pc) FLOW_FAIL("conditional expression passes its end");
            if (fr->end > pc) return 0;
            if (*io.top != fr->depth + 1 || c->last != fr->saved_last) FLOW_FAIL("conditional expression has no single result");
            p27_value *v = pair(s, V_IFEXP, fr->sense ? flow_not(s, fr->cond) : fr->cond, fr->then_value);
            if (!v || !v->a) FLOW_FAIL("resource limit");
            v->c = io.stack[*io.top - 1]; io.stack[*io.top - 1] = v; *io.begin = fr->start; --f->depth;
        } else if (fr->kind == FK_LOOP && fr->phase != PH_LOOPELSE) {
            if (fr->limit < pc) FLOW_FAIL("loop body passes its back jump");
            if (fr->real_exit || fr->limit > pc) return 0;
            if (!pc || c->ops[pc - 1].id != OP(RETURN_VALUE)) FLOW_FAIL("loop without back jump does not end in return");
            if (f->ins_op[pc]) FLOW_FAIL("two removed jumps at one position");
            f->ins_op[pc] = OP(JUMP_ABSOLUTE); f->ins_tgt[pc] = (uint32_t)fr->top_pc;
            f->ins_owner[pc] = (uint32_t)(fr->is_for ? fr->top_pc : fr->has_test ? fr->jpc : fr->start);
            int tail = flow_loop_tail(s, c, f, io, pc);
            if (tail < 0) FLOW_FAIL("loop exit is not the compiler's");
            if (tail) return 1;
        } else if (fr->kind == FK_LOOP) {
            if (fr->end < pc) FLOW_FAIL("loop else passes its end");
            if (fr->end > pc) return 0;
            if (*io.top != fr->depth || !flow_close_loop(s, c, f)) FLOW_FAIL("loop end is not the compiler's");
            *io.terminal = false; *io.printing = NULL;
        } else if (fr->kind == FK_ASSERT) {
            if (fr->label < pc) FLOW_FAIL("assert passes its end");
            if (fr->label > pc) return 0;
            if (*io.top != fr->depth || !flow_close_assert(s, c, f)) FLOW_FAIL("assert body is not the compiler's");
            *io.terminal = false; *io.printing = NULL;
        } else return 0;
    }
}
static bool flow_mergeable(const p27_code *c, const p27_frame *fr, bool pop, bool sense, size_t target, size_t top)
{
    if (fr->sense != sense || fr->target != target || fr->depth != top) return false;
    if (!pop) return fr->kind == FK_BOOL;
    if (c->first) return false;
    return (fr->kind == FK_IF && fr->phase == PH_THEN) || fr->kind == FK_ASSERT
        || (fr->kind == FK_LOOP && fr->phase == PH_BODY && fr->has_test);
}
/* An `if` nested as the only statement of another `if` has its own exit
 * jump (or a return) directly before the outer exit jump. */
static bool flow_nested(const p27_code *c, const p27_frame *fr, size_t pc)
{
    if (fr->kind != FK_IF || !fr->real_exit || fr->exit < pc + 2) return false;
    size_t exit_target = flow_target(c, fr->exit);
    if (exit_target == SIZE_MAX) return false;
    size_t end = flow_label(exit_target, fr->outer, fr->exit);
    uint32_t id = c->ops[fr->exit - 1].id;
    /* With an else body the inner test would be threaded to the end, not
     * to the else label both tests share here. */
    if (end != fr->label) return false;
    if (flow_uncond(id) ? flow_target(c, fr->exit - 1) != end : id != OP(RETURN_VALUE)) return false;
    /* A later test threaded through the outer exit jump ends a statement of
     * the outer body itself: the jump or return belongs to that statement. */
    for (size_t q = pc + 1; q + 1 < fr->exit; q++)
        if ((c->ops[q].id == OP(POP_JUMP_IF_FALSE) || c->ops[q].id == OP(POP_JUMP_IF_TRUE)) && flow_target(c, q) == end) return false;
    return true;
}
static void flow_retarget(struct p27_flow *f, const p27_frame *fr, bool sense, size_t pc)
{
    for (uint32_t q = (uint32_t)fr->jpc; q != FLOW_NONE; q = f->mprev[q]) {
        f->lop[q] = sense ? OP(JUMP_IF_TRUE_OR_POP) : OP(JUMP_IF_FALSE_OR_POP); f->ltgt[q] = (uint32_t)pc; f->ins_not[q] = 0;
    }
}
#include "xxdecompiler_python_py27_filter55.inc"
#include "xxdecompiler_python_py27_else_continue73.inc"

static int flow_conditional(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow; size_t pc = *io.pc;
    uint32_t id = c->ops[pc].id;
    bool pop = id == OP(POP_JUMP_IF_FALSE) || id == OP(POP_JUMP_IF_TRUE), sense = flow_sense(id);
    size_t target = flow_target(c, pc), start = *io.begin, base = flow_base(f);
    if (target == SIZE_MAX || target >= c->count || !*io.top || *io.terminal) FLOW_FAIL("conditional jump operand or stack");
    bool level = false; /* set after the joins: a statement may start here */
    p27_value *v = io.stack[--*io.top];
    size_t top = *io.top;
    /* Join the short-circuit operands whose jumps were threaded here. */
    for (;;) {
        p27_frame *fr = flow_top(f);
        if (!fr) break;
        if (fr->kind == FK_TERM && fr->target == pc + 1) {
            if (fr->sense == sense || fr->depth != top || c->last != fr->saved_last) FLOW_FAIL("short-circuit skip has the sense of its join");
            v = flow_bool(s, fr->sense, fr->cond, v, pc); start = fr->start; --f->depth;
            if (!v) FLOW_FAIL("resource limit");
            continue;
        }
        if (flow_mergeable(c, fr, pop, sense, target, top)) {
            size_t i = f->depth - 1; bool term = false;
            while (i-- > 0) {
                const p27_frame *below = f->frames + i;
                if (below->kind == FK_TERM) { term = below->target == pc + 1; break; }
                if (!flow_mergeable(c, below, pop, sense, target, top)) break;
            }
            if (!term) break;
            if (fr->kind == FK_LOOP) FLOW_FAIL("loop test cannot be a threaded operand");
            if (fr->kind != FK_BOOL && sense != (fr->kind == FK_ASSERT)) FLOW_FAIL("negated test cannot be a threaded operand");
            v = flow_bool(s, sense, fr->cond, v, pc); start = fr->start;
            if (!v) FLOW_FAIL("resource limit");
            flow_retarget(f, fr, sense, pc);
            if (fr->kind != FK_BOOL) flow_restore(c, fr);
            --f->depth;
            continue;
        }
        break;
    }
    f->mprev[pc] = FLOW_NONE;
    int continued = p27_continue_operand(s, index, io, v, start, target, pop, sense);
    if (continued) return continued;
    if (pop && target > pc + 1 && flow_cond_id(c->ops[target - 1].id) && flow_sense(c->ops[target - 1].id) != sense) {
        p27_frame *fr = flow_push(f, FK_TERM);
        if (!fr) FLOW_FAIL("nesting limit");
        fr->sense = sense; fr->target = target; fr->cond = v; fr->depth = top; fr->start = start; fr->jpc = pc; fr->saved_last = c->last;
        f->lop[pc] = sense ? OP(JUMP_IF_TRUE_OR_POP) : OP(JUMP_IF_FALSE_OR_POP); f->ltgt[pc] = (uint32_t)(target - 1);
        return 1;
    }
    if (!pop) {
        if (target <= pc) FLOW_FAIL("backward short-circuit jump");
        if (!sense && v->kind == V_COMPARE && top && io.stack[top - 1] == v->b && target + 1 < c->count
            && c->ops[target].id == OP(ROT_TWO) && c->ops[target + 1].id == OP(POP_TOP)) {
            p27_frame *fr = flow_top(f); p27_value *operator = value(s, V_CMPOP);
            if (!operator) FLOW_FAIL("resource limit");
            operator->text = v->text;
            if (fr && fr->kind == FK_CHAIN && fr->target == target && fr->depth == top && fr->then_value == v->a) {
                if (!append(s, fr->node, operator) || !append(s, fr->node, v->b)) FLOW_FAIL("resource limit");
            } else {
                fr = flow_push(f, FK_CHAIN);
                if (!fr) FLOW_FAIL("nesting limit");
                fr->target = target; fr->depth = top; fr->start = start; fr->node = value(s, V_CHAIN); fr->saved_last = c->last;
                if (!fr->node || !append(s, fr->node, v->a) || !append(s, fr->node, operator) || !append(s, fr->node, v->b)) FLOW_FAIL("resource limit");
            }
            fr->then_value = v->b; fr->jpc = pc; ++f->dup; ++f->rot3;
            f->lop[pc] = id; f->ltgt[pc] = (uint32_t)target;
            return 1;
        }
        p27_frame *fr = flow_push(f, FK_BOOL);
        if (!fr) FLOW_FAIL("nesting limit");
        fr->sense = sense; fr->cond = v; fr->target = target; fr->depth = top; fr->start = start; fr->jpc = pc; fr->saved_last = c->last;
        fr->label = flow_label(target, flow_limit(f, c, f->depth - 1), pc); fr->limit = fr->label;
        if (fr->label <= pc || fr->label >= c->count) FLOW_FAIL("short-circuit label");
        f->lop[pc] = id; f->ltgt[pc] = (uint32_t)fr->label;
        return 1;
    }
    p27_frame *fr = flow_top(f);
    level = top == base && !flow_test_in_expression(f);
    bool merge = fr && flow_mergeable(c, fr, true, sense, target, top);
    if (merge && fr->kind == FK_IF && !fr->ifexp) {
        /* flow_nested scans the branch body. */
        if (fr->exit < pc || fr->exit - pc > s->work) FLOW_FAIL("work limit");
        s->work -= fr->exit - pc;
        merge = !flow_nested(c, fr, pc);
    }
    if (merge) {
        /* a and b / a or b whose first jump took the test jump's form. */
        if (sense != (fr->kind == FK_ASSERT)) FLOW_FAIL("negated test cannot be a threaded operand");
        uint32_t final_target = f->ltgt[fr->jpc];
        fr->cond = flow_bool(s, sense, fr->cond, v, FLOW_MERGE_TAG);
        if (!fr->cond) FLOW_FAIL("resource limit");
        flow_retarget(f, fr, sense, pc);
        f->mprev[pc] = (uint32_t)fr->jpc; fr->jpc = pc;
        f->lop[pc] = id; f->ltgt[pc] = final_target;
        return 1;
    }
    /* A comprehension condition jumps to its generator's FOR_ITER, or
     * without the peephole pass to that generator's back jump. */
    if (fr && fr->kind == FK_COMP && !fr->item && fr->gens && top == fr->depth + p27_defs_comp_bias(fr->node) + fr->gens
        && (target == fr->node->last->value->extra || (target > pc && c->ops[target].id == OP(JUMP_ABSOLUTE)
            && flow_target(c, target) == fr->node->last->value->extra))) {
        p27_value *gen = fr->node->last->value;
        if (sense) { v = flow_not(s, v); f->ins_not[pc] = 1; }
        int history = p27_history55_comp(s, index, gen, v, pc, target);
        if (history < 0) return -1;
        if (history > 0) return 1;
        if (!v || !append(s, gen, v)) FLOW_FAIL("resource limit");
        f->lop[pc] = OP(POP_JUMP_IF_FALSE); f->mprev[pc] = (uint32_t)gen->code; gen->code = pc;
        return 1;
    }
    if (fr && fr->kind == FK_LOOP && fr->phase == PH_HEAD && top == fr->depth && !c->first && target == fr->label) {
        if (!fr->w1_ok) FLOW_FAIL("while test has no back jump");
        fr->cond = v; fr->has_test = true; fr->sense = sense; fr->jpc = pc; fr->target = target; fr->phase = PH_BODY;
        f->lop[pc] = OP(POP_JUMP_IF_FALSE); f->ltgt[pc] = (uint32_t)target; f->ins_not[pc] = sense;
        return 1;
    }
    size_t limit = flow_limit(f, c, f->depth), label = level ? flow_label(target, limit, pc) : target;
    if (level && target <= pc) {
        size_t continued_label = p27_else_continue_label(s, c, pc, target, top, limit);
        if (continued_label != SIZE_MAX) label = continued_label;
    }
    if (label <= pc + 1 || label > limit || label >= c->count) FLOW_FAIL("branch label is outside its region");
    if (level && sense && c->ops[label - 1].id == OP(RAISE_VARARGS) && c->ops[label - 1].operands[0].extra == 1) {
        /* An `if` that raises keeps its exit jump; assert has none. */
        fr = flow_push(f, FK_ASSERT);
        if (!fr) FLOW_FAIL("nesting limit");
        fr->sense = true; fr->cond = v; fr->jpc = pc; fr->target = target; fr->label = fr->limit = label; fr->depth = top; fr->start = start;
        flow_swap(c, fr); *io.printing = NULL;
        f->lop[pc] = id; f->ltgt[pc] = (uint32_t)label;
        return 1;
    }
    fr = flow_push(f, FK_IF);
    if (!fr) FLOW_FAIL("nesting limit");
    fr->phase = PH_THEN; fr->sense = sense; fr->cond = v; fr->jpc = pc; fr->target = target; fr->label = label; fr->depth = top;
    fr->start = start; fr->outer = limit; fr->ifexp = !level;
    if (flow_uncond(c->ops[label - 1].id)) { fr->real_exit = true; fr->exit = label - 1; }
    else if (c->ops[label - 1].id == OP(RETURN_VALUE) && level) fr->exit = label;
    else if (c->ops[label - 1].id == OP(RETURN_VALUE) && !level && limit > label
        && limit < c->count && c->ops[limit].id == OP(RETURN_VALUE)
        && f->depth >= 2 && f->frames[f->depth - 2].kind == FK_BOOL) {
        /* Tail return inside a boolean short-circuit: the true arm ends in
         * RETURN_VALUE after the peephole transformed a jump to the shared
         * return into its own return. */
        fr->real_exit = true; fr->exit = label - 1; fr->return_target = limit;
    }
    else { --f->depth; FLOW_FAIL("branch body has no exit jump"); }
    fr->limit = fr->exit;
    flow_swap(c, fr); *io.printing = NULL;
    f->lop[pc] = OP(POP_JUMP_IF_FALSE); f->ltgt[pc] = (uint32_t)label; f->ins_not[pc] = sense;
    return 1;
}
static int flow_chain_close(p27_source *s, size_t index, p27_flow_io io, size_t resume)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow; size_t pc = *io.pc;
    p27_frame *fr = flow_top(f);
    if (!*io.top || *io.top != fr->depth || c->last != fr->saved_last) FLOW_FAIL("comparison chain stack");
    p27_value *v = io.stack[*io.top - 1], *operator = value(s, V_CMPOP);
    if (!operator || v->kind != V_COMPARE || v->a != fr->then_value || pc + 1 != fr->target || resume != pc + 3) FLOW_FAIL("comparison chain end");
    operator->text = v->text;
    if (!append(s, fr->node, operator) || !append(s, fr->node, v->b)) FLOW_FAIL("resource limit");
    io.stack[*io.top - 1] = fr->node; ++f->rot2;
    f->lop[pc] = OP(JUMP_FORWARD); f->ltgt[pc] = (uint32_t)resume;
    *io.begin = fr->start; --f->depth; *io.pc = pc + 2;
    return 1;
}
static p27_frame *flow_loop(struct p27_flow *f, size_t base, size_t top)
{
    if (top != base) return NULL;
    for (size_t i = f->depth; i-- > 0;) {
        p27_frame *fr = f->frames + i;
        if (fr->kind == FK_LOOP && fr->phase != PH_LOOPELSE) return fr;
        if (fr->kind == FK_LOOP) continue;
        if (fr->kind == FK_EXCEPT27 || fr->kind == FK_FINALLY27 || fr->kind == FK_WITH27) continue;
        if (fr->kind != FK_IF || fr->ifexp) return NULL;
    }
    return NULL;
}
static int flow_jump(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow; size_t pc = *io.pc;
    uint32_t id = c->ops[pc].id; size_t target = flow_target(c, pc), top = *io.top, base = flow_base(f);
    p27_frame *fr = flow_top(f);
    if (fr && fr->kind == FK_IF && fr->phase == PH_THEN && fr->real_exit && fr->exit == pc
        && id == OP(RETURN_VALUE) && fr->return_target) target = fr->return_target;
    if (target == SIZE_MAX || target >= c->count) FLOW_FAIL("jump operand");
    /* CPython 2.7 removes a true constant test before a conditional expression
     * (`value if 1 else other`): the surviving unconditional forward jump
     * into POP_TOP has one dead-arm instruction to evaluate for its spelling. */
    if (!fr && id == OP(JUMP_FORWARD) && target == pc + 2 && target < c->count
        && c->ops[target].id == OP(POP_TOP) && top == base + 1 && !*io.chained) {
        uint32_t slot = UINT32_MAX;
        for (uint32_t i = 0; i < c->view.metadata.const_count; i++) {
            xxbyte_python_object object; xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[F(CONSTS)], i, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) FLOW_FAIL("constant pool operand");
            if ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
                && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value == 1) { slot = i; break; }
        }
        if (slot != UINT32_MAX) {
            p27_value *cond = value(s, V_CONST);
            p27_frame *nf = flow_push(f, FK_IF);
            if (!cond || !nf) FLOW_FAIL("resource limit");
            cond->object = member(s, c, F(CONSTS), slot);
            cond->code = slot; cond->extra = pc >= 2 ? pc - 2 : 0; cond->depth = base;
            cond->literal_next = c->literals; c->literals = cond;
            io.constants[slot] = 1;
            nf->phase = PH_EXPR_ELSE; nf->ifexp = true; nf->sense = false;
            nf->cond = cond; nf->then_value = io.stack[--*io.top]; nf->depth = *io.top;
            nf->start = *io.begin; nf->end = nf->limit = (uint32_t)target; nf->outer = flow_limit(f, c, f->depth - 1);
            nf->jpc = pc; nf->saved_first = c->first; nf->saved_last = c->last;
            c->last = nf->saved_last;
            f->lop[pc] = OP(JUMP_FORWARD); f->ltgt[pc] = (uint32_t)target;
            *io.begin = nf->start;
            return 1;
        }
    }
    if (fr && fr->kind == FK_CHAIN) return flow_chain_close(s, index, io, pc + 3);
    if (fr && fr->kind == FK_IF && fr->phase == PH_THEN && fr->real_exit && fr->exit == pc) {
        f->lop[pc] = OP(JUMP_FORWARD);
        if (top == fr->depth + 1 && !c->first) {
            fr->then_value = io.stack[--*io.top]; fr->ifexp = true; fr->phase = PH_EXPR_ELSE;
            fr->end = flow_label(target, flow_limit(f, c, f->depth - 1), pc); fr->limit = fr->end;
            if (fr->end <= pc + 1 || fr->end >= c->count) FLOW_FAIL("conditional expression end");
            f->ltgt[pc] = (uint32_t)fr->end; flow_restore(c, fr); *io.begin = fr->start; fr->saved_last = c->last;
            return 1;
        }
        if (top != fr->depth || fr->ifexp || top != base) FLOW_FAIL("branch exit stack");
        fr->end = flow_label(target, fr->outer, pc); f->ltgt[pc] = (uint32_t)fr->end;
        fr->body = flow_list(s, c);
        if (!fr->body) FLOW_FAIL("resource limit");
        *io.terminal = false; *io.printing = NULL;
        if (fr->end == pc + 1) { if (!flow_close_if(s, c, f, fr->body, NULL)) FLOW_FAIL("resource limit"); }
        else { fr->phase = PH_ELSE; fr->limit = fr->end; }
        return 1;
    }
    if (fr && fr->kind == FK_LOOP && fr->phase != PH_LOOPELSE && fr->real_exit && fr->limit == pc) {
        if (id != OP(JUMP_ABSOLUTE) || target != fr->top_pc) FLOW_FAIL("loop back jump");
        f->lop[pc] = id; f->ltgt[pc] = (uint32_t)target;
        int tail = flow_loop_tail(s, c, f, io, pc + 1);
        if (tail < 0) FLOW_FAIL("loop exit is not the compiler's");
        if (tail == 1) *io.pc = pc + 1;
        return 1;
    }
    p27_frame *loop = flow_loop(f, base, top);
    if (id == OP(JUMP_ABSOLUTE) && loop && !p27_exc_pending(f, loop) && target == loop->top_pc && !*io.terminal && !*io.chained) {
        p27_value *node = value(s, S_CONTINUE);
        if (!flow_add(c, node, pc)) FLOW_FAIL("resource limit");
        f->lop[pc] = id; f->ltgt[pc] = (uint32_t)target; *io.terminal = true; *io.printing = NULL;
        return 1;
    }
    FLOW_FAIL("jump is not a recognised exit, back jump or continue");
}
static int flow_iter(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow; size_t pc = *io.pc, top = *io.top;
    p27_frame *fr = flow_top(f);
    if (pc + 1 < c->count && c->ops[pc + 1].id != OP(FOR_ITER)) FLOW_FAIL("generator expression call requires later phases");
    if (!top || pc + 1 >= c->count || top >= (size_t)c->view.metadata.stacksize) FLOW_FAIL("iterator protocol");
    size_t anchor = flow_target(c, pc + 1);
    p27_value *item = value(s, V_ITEM);
    if (anchor == SIZE_MAX || anchor >= c->count || anchor <= pc + 2 || !item) FLOW_FAIL("iterator exit");
    f->lop[pc + 1] = OP(FOR_ITER); f->ltgt[pc + 1] = (uint32_t)anchor;
    if (fr && fr->kind == FK_LOOP && fr->phase == PH_HEAD && top == fr->depth + 1 && !c->first) {
        if (anchor != fr->label) FLOW_FAIL("for loop anchor");
        fr->is_for = true; fr->iter = io.stack[top - 1]; fr->top_pc = pc + 1; fr->item = item; fr->phase = PH_BODY;
        if (!flow_loop_limit(c, fr)) FLOW_FAIL("for loop has no back jump");
    } else {
        if (!(fr && fr->kind == FK_COMP && !fr->item && top == fr->depth + p27_defs_comp_bias(fr->node) + fr->gens + 1)) {
            if (top < 2 || io.stack[top - 2]->kind != V_LIST || io.stack[top - 2]->count) FLOW_FAIL("iteration outside a loop or list comprehension");
            fr = flow_push(f, FK_COMP);
            if (!fr) FLOW_FAIL("nesting limit");
            fr->depth = top - 2; fr->start = *io.begin; fr->node = value(s, V_LISTCOMP);
            if (!fr->node) FLOW_FAIL("resource limit");
            flow_swap(c, fr);
        }
        p27_value *gen = pair(s, V_GEN, NULL, io.stack[top - 1]);
        if (!gen || !append(s, fr->node, gen)) FLOW_FAIL("resource limit");
        gen->extra = pc + 1; gen->code = FLOW_NONE; fr->item = item;
        if (++fr->gens > FLOW_MAX_FRAMES) FLOW_FAIL("nesting limit");
    }
    io.stack[(*io.top)++] = item; *io.pc = pc + 1;
    return 1;
}
static int flow_append(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow; size_t pc = *io.pc, top = *io.top;
    p27_frame *fr = flow_top(f);
    uint32_t arg = (uint32_t)c->ops[pc].operands[0].extra;
    if (!fr || fr->kind != FK_COMP || fr->item || c->first || arg != fr->gens + 1 || top != fr->depth + fr->gens + 2
        || pc + fr->gens >= c->count) FLOW_FAIL("LIST_APPEND outside its comprehension");
    fr->node->a = io.stack[top - 1];
    size_t g = fr->gens, q = pc;
    for (p27_link *p = fr->node->items; p; p = p->next) if (io.stack[fr->depth + 1 + (fr->gens - g--)] != p->value->b) FLOW_FAIL("comprehension iterator stack");
    /* Back jumps run from the innermost generator outwards. */
    for (g = fr->gens; g-- > 0;) {
        p27_link *p = fr->node->items;
        for (size_t i = 0; i < g; i++) p = p->next;
        p27_value *gen = p->value; ++q;
        if (c->ops[q].id != OP(JUMP_ABSOLUTE) || flow_target(c, q) != gen->extra) FLOW_FAIL("comprehension back jump");
        f->lop[q] = OP(JUMP_ABSOLUTE); f->ltgt[q] = (uint32_t)gen->extra;
        f->ltgt[gen->extra] = (uint32_t)(q + 1);
        for (uint32_t j = (uint32_t)gen->code; j != FLOW_NONE; j = f->mprev[j]) f->ltgt[j] = (uint32_t)q;
        if (!gen->a) FLOW_FAIL("comprehension target");
    }
    if (q + 1 >= c->count) FLOW_FAIL("comprehension end");
    *io.top = fr->depth + 1; io.stack[fr->depth] = fr->node;
    flow_restore(c, fr); *io.begin = fr->start; --f->depth; *io.pc = q;
    return 1;
}
/* Called before every instruction. 0: the straight-line walker handles it;
 * 1: consumed here (*io.pc is the last consumed instruction); -1: refused. */
static int p27_flow_step(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; size_t pc = *io.pc;
    uint32_t id = c->ops[pc].id;
    if (!c->flow) {
        size_t n = c->count + 1;
        if (!flow_control(id)) return p27_defs_step(s, index, io, io.locals, io.deepest);
        if (n > s->work / 8) FLOW_FAIL("work limit");
        s->work -= n;
        struct p27_flow *f = (struct p27_flow *)xdc_arena_alloc(&s->arena, sizeof(*f));
        if (!f) FLOW_FAIL("resource limit");
        memset(f, 0, sizeof(*f));
        f->lop = (uint32_t *)xdc_arena_alloc(&s->arena, n * sizeof(uint32_t)); f->ltgt = (uint32_t *)xdc_arena_alloc(&s->arena, n * sizeof(uint32_t));
        f->ins_op = (uint32_t *)xdc_arena_alloc(&s->arena, n * sizeof(uint32_t)); f->ins_tgt = (uint32_t *)xdc_arena_alloc(&s->arena, n * sizeof(uint32_t));
        f->mprev = (uint32_t *)xdc_arena_alloc(&s->arena, n * sizeof(uint32_t));
        f->ins_owner = (uint32_t *)xdc_arena_alloc(&s->arena, n * sizeof(uint32_t));
        f->ins_not = (uint8_t *)xdc_arena_alloc(&s->arena, n); f->implicit = (uint8_t *)xdc_arena_alloc(&s->arena, n);
        if (!f->lop || !f->ltgt || !f->ins_op || !f->ins_tgt || !f->ins_owner || !f->mprev || !f->ins_not || !f->implicit) FLOW_FAIL("resource limit");
        memset(f->lop, 0, n * sizeof(uint32_t)); memset(f->ins_op, 0, n * sizeof(uint32_t)); memset(f->ins_not, 0, n); memset(f->implicit, 0, n);
        for (size_t i = 0; i < n; i++) f->ltgt[i] = f->ins_tgt[i] = f->mprev[i] = FLOW_NONE;
        for (size_t i = 0; i < c->count; i++) if (c->ops[i].size > 3) FLOW_FAIL("EXTENDED_ARG disables the peephole pass");
        c->flow = f; f->used = true;
    }
    struct p27_flow *f = c->flow;
    p27_frame *fr = flow_top(f);
    if (fr && fr->kind == FK_COMP && fr->item && c->first) {
        p27_value *st = c->first, *gen = fr->node->last->value;
        if (st->next || st->kind != S_STORE || st->b != fr->item || st->items || st->count || !st->a || *io.top != fr->depth + p27_defs_comp_bias(fr->node) + fr->gens)
            FLOW_FAIL("comprehension target is not a plain store");
        gen->a = st->a; c->first = c->last = NULL; fr->item = NULL;
    }
    int boundary = flow_boundaries(s, index, io);
    if (boundary) return boundary;
    int scoped = p27_defs_comp_flow(s, index, io);
    if (scoped) return scoped;
    int definitions = p27_defs_step(s, index, io, io.locals, io.deepest);
    if (definitions) return definitions;
    /* Statement starts: expression frames keep the start of their statement;
     * inside for bodies the iterators stay below every statement. */
    bool expression_frame = false;
    for (size_t i = 0; i < f->depth && !expression_frame; i++) {
        fr = f->frames + i;
        if (fr->kind == FK_BOOL || fr->kind == FK_TERM || fr->kind == FK_CHAIN || fr->kind == FK_COMP || (fr->kind == FK_IF && fr->phase == PH_EXPR_ELSE)) {
            *io.begin = fr->start; expression_frame = true;
        }
    }
    if (!expression_frame && *io.top == flow_base(f) && !*io.chained) *io.begin = pc;
    fr = flow_top(f);
    if (id == OP(RETURN_VALUE) && fr && fr->kind == FK_CHAIN && pc + 3 < c->count && c->ops[pc + 3].id == OP(RETURN_VALUE))
        return flow_chain_close(s, index, io, pc + 3);
    int protected_step = p27_exc_step(s, index, io);
    if (protected_step) return protected_step;
    if (id == OP(RETURN_VALUE) && fr && fr->kind == FK_IF && fr->phase == PH_THEN
        && fr->real_exit && fr->exit == pc && fr->return_target)
        return flow_jump(s, index, io);
    if (!flow_control(id)) return 0;
    if (*io.chained) FLOW_FAIL("control flow inside a chained assignment");
    if (fr && fr->kind == FK_COMP && fr->item) FLOW_FAIL("comprehension target is not a plain store");
    if (flow_cond_id(id)) return flow_conditional(s, index, io);
    if (flow_uncond(id)) return flow_jump(s, index, io);
    if (id == OP(GET_ITER)) return flow_iter(s, index, io);
    if (id == OP(LIST_APPEND)) return flow_append(s, index, io);
    if (id == OP(SETUP_LOOP)) {
        size_t target = flow_target(c, pc), base = flow_base(f), limit = flow_limit(f, c, f->depth);
        if (target == SIZE_MAX || *io.top != base || *io.terminal || flow_in_expression(f)) FLOW_FAIL("loop setup operand or stack");
        size_t end = flow_label(target, limit, pc);
        if (end <= pc + 1 || end >= c->count) FLOW_FAIL("loop end label");
        fr = flow_push(f, FK_LOOP);
        if (!fr) FLOW_FAIL("nesting limit");
        fr->phase = PH_HEAD; fr->start = pc; fr->top_pc = pc + 1; fr->end = end; fr->outer = limit; fr->depth = base; fr->limit = end;
        /* The anchor is the loop's own POP_BLOCK, also for `while 1`. */
        size_t nested = 0, anchor = pc + 1; bool shared_exit = false;
        if (end - pc > s->work) { --f->depth; FLOW_FAIL("work limit"); }
        s->work -= end - pc;
        for (; anchor < end; anchor++) {
            uint32_t block = c->ops[anchor].id;
            if (block == OP(SETUP_LOOP) || block == OP(SETUP_EXCEPT) || block == OP(SETUP_FINALLY) || block == OP(SETUP_WITH)) ++nested;
            else if (c->ops[anchor].id == OP(POP_BLOCK) && !nested--) break;
        }
        /* 2.7.5 omitted POP_BLOCK in an empty `while 1` body: the back jump
         * reaches the enclosing branch's exit jump, shared with loop end. */
        if (anchor >= end && !nested && c->view.mode == XXBYTE_PYTHON_MODE(2, 7)
            && end == pc + 2 && c->ops[pc + 1].id == OP(JUMP_ABSOLUTE)
            && flow_target(c, pc + 1) == pc + 1 && flow_uncond(c->ops[end].id)
            && flow_target(c, end) == flow_target(c, pc)) { anchor = end; shared_exit = true; }
        if ((!shared_exit && anchor >= end) || anchor < pc + 2) { --f->depth; FLOW_FAIL("loop has no anchor"); }
        fr->label = anchor;
        if (!flow_loop_limit(c, fr)) fr->limit = anchor;
        flow_swap(c, fr); *io.printing = NULL;
        f->lop[pc] = id; f->ltgt[pc] = (uint32_t)end;
        return 1;
    }
    if (id == OP(BREAK_LOOP)) {
        if (!flow_loop(f, flow_base(f), *io.top) || *io.terminal) FLOW_FAIL("break outside a loop body");
        if (!flow_add(c, value(s, S_BREAK), pc)) FLOW_FAIL("resource limit");
        *io.terminal = true; *io.printing = NULL;
        return 1;
    }
    if (id == OP(POP_BLOCK)) {
        if (!fr || fr->kind != FK_LOOP || fr->phase != PH_LOOPELSE || fr->label != pc) FLOW_FAIL("POP_BLOCK is not a loop anchor");
        return 1;
    }
    FLOW_FAIL("opcode outside its protocol");
}
static bool flow_flatten(p27_source *s, p27_value *st, p27_value ***tail, unsigned depth)
{
    for (; st; st = st->next) {
        if (depth > FLOW_MAX_FRAMES || !s->work) return false;
        --s->work;
        **tail = st; *tail = &st->literal_next; st->literal_next = NULL;
        if (st->kind == S_TRY27 || st->kind == S_FINALLY27 || st->kind == S_WITH27) {
            if (!p27_exc_flatten(s, st, tail, depth + 1)) return false;
        } else if (st->kind == S_IF || st->kind == S_WHILE || st->kind == S_FOR) {
            if (!flow_flatten(s, st->b->next, tail, depth + 1) || (st->c && !flow_flatten(s, st->c->next, tail, depth + 1))) return false;
        }
    }
    return true;
}
/* CPython 2.7.18 PyCode_Optimize, jump rules only, over the logical stream.
 * Blocks come from the logical targets, as markblocks() sees them. */
static int p27_constant_truth(p27_source *s, const p27_code *c, uint32_t slot)
{
    xxbyte_python_object object; xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[F(CONSTS)], slot, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return -1;
    if (d.kind == XXBYTE_PYTHON_OBJECT_NONE || d.kind == XXBYTE_PYTHON_OBJECT_FALSE) return 0;
    if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE) return 1;
    if ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG) && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64))
        return d.int64_value != 0;
    return -1;
}
static bool flow_peephole(p27_item *it, size_t n, uint32_t codelen, p27_source *s, const p27_code *c)
{
    for (size_t i = 0; i < n; i++) if (it[i].tgt != FLOW_NONE) { if (it[i].tgt >= n) return false; it[it[i].tgt].target = 1; }
    for (size_t i = 0; i < n; i++) {
        unsigned guard = 0;
    again:
        if (it[i].nop || ++guard > 64) continue;
        uint32_t op = it[i].op, tgt = it[i].tgt;
        if (op == OP(COMPARE_OP) && it[i].arg >= 6 && it[i].arg <= 9 && i + 1 < n
            && it[i + 1].op == OP(UNARY_NOT) && !it[i + 1].target)
        {
            it[i].arg ^= 1;
            it[i + 1].nop = 1;
            continue;
        }
        if (op == OP(UNARY_NOT)) {
            if (i + 1 >= n || it[i + 1].op != OP(POP_JUMP_IF_FALSE) || it[i + 1].target) continue;
            it[i].op = OP(POP_JUMP_IF_TRUE); it[i].tgt = it[i + 1].tgt; it[i].orig = it[i + 1].orig;
            it[i + 1].nop = 1; it[i + 1].orig = FLOW_NONE; it[i + 1].tgt = FLOW_NONE;
            goto again;
        }
        if (op == OP(LOAD_CONST)) {
            /* LOAD_CONST true; POP_JUMP_IF_FALSE is removed: not modelled.
             * A false constant is retained by CPython's peephole pass. */
            if (i + 1 < n && it[i + 1].op == OP(POP_JUMP_IF_FALSE) && !it[i + 1].target
                && p27_constant_truth(s, c, it[i].arg) != 0) return false;
            continue;
        }
        if (op == OP(RETURN_VALUE)) {
            if ((uint64_t)it[i].addr + 4 >= codelen) continue;
            size_t k = i + 1; bool block = true;
            while (k < n && it[k].addr < it[i].addr + 4) { if (it[k].target) block = false; ++k; }
            if (k < n && it[k].addr == it[i].addr + 4 && it[k].op == OP(RETURN_VALUE) && !it[k].nop && block && !it[k].target) {
                for (size_t j = i + 1; j <= k; j++) it[j].nop = 1;
            } else if (flow_uncond(it[i + 1].op) && !it[i + 1].nop && !it[i + 1].target) it[i + 1].nop = 1;
            continue;
        }
        if (op == OP(JUMP_IF_FALSE_OR_POP) || op == OP(JUMP_IF_TRUE_OR_POP)) {
            if (tgt == FLOW_NONE) return false;
            uint32_t j = it[tgt].nop ? 0 : it[tgt].op;
            if (flow_cond_id(j)) {
                if (flow_sense(j) == flow_sense(op)) { it[i].op = j; it[i].tgt = it[tgt].tgt; }
                else {
                    if (tgt + 1 >= n) return false;
                    it[i].op = flow_sense(op) ? OP(POP_JUMP_IF_TRUE) : OP(POP_JUMP_IF_FALSE); it[i].tgt = tgt + 1;
                }
                goto again;
            }
        } else if (op != OP(POP_JUMP_IF_FALSE) && op != OP(POP_JUMP_IF_TRUE) && op != OP(FOR_ITER) && !flow_uncond(op) && op != OP(SETUP_LOOP)
            && op != OP(SETUP_EXCEPT) && op != OP(SETUP_FINALLY) && op != OP(SETUP_WITH) && op != OP(CONTINUE_LOOP)) continue;
        if (tgt == FLOW_NONE) return false;
        if (it[tgt].nop) continue;
        if (flow_uncond(op) && it[tgt].op == OP(RETURN_VALUE)) { it[i].op = OP(RETURN_VALUE); it[i].tgt = FLOW_NONE; continue; }
        if (!flow_uncond(it[tgt].op)) continue;
        uint32_t next = it[tgt].tgt;
        if (next == FLOW_NONE) return false;
        if (op == OP(JUMP_FORWARD)) op = OP(JUMP_ABSOLUTE);
        if ((op == OP(FOR_ITER) || op == OP(SETUP_LOOP) || op == OP(SETUP_EXCEPT) || op == OP(SETUP_FINALLY) || op == OP(SETUP_WITH)) && next <= i) continue;
        it[i].op = op; it[i].tgt = next;
    }
    return true;
}
/* Proof of the jump structure, pre-peephole byte shifts for the line table
 * model, and the flat statement list for the stack-permutation check. */
static bool p27_flow_finish(p27_source *s, size_t index)
{
    p27_code *c = s->codes + index; struct p27_flow *f = c->flow; size_t pc = 0;
    if (!f) return true;
    if (!p27_exc_locals(s, c, index)) return false;
    if (f->depth) { reason(s, index, 0, "2.7 control flow: construct is not closed"); return false; }
    size_t n = 0, capacity = 3 * c->count + 3;
    if (capacity > s->work) { reason(s, index, 0, "2.7 control flow: work limit"); return false; }
    s->work -= capacity;
    p27_item *it = (p27_item *)xdc_arena_alloc(&s->arena, capacity * sizeof(*it));
    uint32_t *at = (uint32_t *)xdc_arena_alloc(&s->arena, (c->count + 1) * sizeof(*at));
    uint32_t *before = (uint32_t *)xdc_arena_alloc(&s->arena, (c->count + 1) * sizeof(*before));
    if (!it || !at || !before) return false;
    memset(it, 0, capacity * sizeof(*it));
    uint32_t address = 0;
    for (pc = 0; pc < c->count; pc++) {
        uint32_t id = c->ops[pc].id;
        bool control = f->lop[pc] || flow_cond_id(id) || flow_uncond(id) || id == OP(SETUP_LOOP) || id == OP(FOR_ITER)
            || id == OP(SETUP_EXCEPT) || id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH) || id == OP(CONTINUE_LOOP);
        if (control && !f->lop[pc]) { reason(s, index, pc, "2.7 control flow: jump has no recovered owner"); return false; }
        before[pc] = (uint32_t)n;
        if (f->ins_op[pc]) {
            it[n].op = f->ins_op[pc]; it[n].tgt = f->ins_tgt[pc]; it[n].orig = FLOW_NONE; it[n].size = 3; it[n].addr = address; address += 3;
            it[n].from = (uint32_t)pc; it[n].self = it[n].tgt == pc; ++n;
            c->shift[pc] += 3;
        }
        at[pc] = (uint32_t)n;
        if (f->ins_not[pc]) {
            it[n].op = OP(UNARY_NOT); it[n].tgt = FLOW_NONE; it[n].orig = FLOW_NONE; it[n].size = 1; it[n].addr = address; address += 1; ++n;
            c->shift[pc] += 1;
        }
        it[n].op = control ? f->lop[pc] : id; it[n].tgt = control ? f->ltgt[pc] : FLOW_NONE; it[n].orig = (uint32_t)pc; it[n].from = (uint32_t)pc;
        it[n].arg = c->ops[pc].operand_count ? (uint32_t)c->ops[pc].operands[0].extra : 0;
        it[n].size = (uint8_t)c->ops[pc].size; it[n].addr = address; address += c->ops[pc].size;
        if (control && it[n].tgt == FLOW_NONE) { reason(s, index, pc, "2.7 control flow: jump has no recovered target"); return false; }
        ++n;
    }
    at[c->count] = before[c->count] = (uint32_t)n;
    /* Logical targets are instruction indexes. A removed UNARY_NOT in front
     * of its test jump is the label. A removed exit or back jump is the
     * label of everything inside its statement's body (which then keeps it
     * alive, so the proof fails), not of the statement's own jumps. */
    for (size_t i = 0; i < n; i++) if (it[i].tgt != FLOW_NONE) {
        uint32_t p = it[i].tgt;
        if (p >= c->count) return false;
        it[i].tgt = f->ins_op[p] && !it[i].self && it[i].from > f->ins_owner[p] && it[i].from <= p ? before[p] : at[p];
    }
    if (c->unoptimized) {
        for (size_t i = 0; i < n; i++) if (it[i].orig == FLOW_NONE) { reason(s, index, 0, "2.7 control flow: unoptimized code cannot lack jumps"); return false; }
    } else if (!flow_peephole(it, n, address, s, c)) { reason(s, index, 0, "2.7 control flow: peephole history is not modelled"); return false; }
    pc = 0;
    for (size_t i = 0; i < n; i++) {
        if (it[i].nop) continue;
        if (pc >= c->count || it[i].orig != pc || it[i].op != c->ops[pc].id) goto differ;
        if (it[i].op == OP(COMPARE_OP) && it[i].arg != c->ops[pc].operands[0].extra) goto differ;
        if (it[i].tgt != FLOW_NONE) {
            size_t k = it[i].tgt;
            while (k < n && it[k].nop) ++k;
            if (k >= n || it[k].orig == FLOW_NONE || it[k].orig != flow_target(c, pc)) goto differ;
        }
        ++pc;
    }
    if (pc != c->count) goto differ;
    p27_value **tail = &c->flat;
    c->flat = NULL;
    if (!flow_flatten(s, c->first, &tail, 0)) return false;
    /* An assert loads AssertionError as a global without a declaration. */
    if (!index || c->class_body) for (pc = 0; pc < c->count; pc++) if (f->implicit[pc]) c->ops[pc].id = OP(LOAD_NAME);
    return true;
differ:
    reason(s, index, pc < c->count ? pc : 0, "2.7 control flow: jump threading proof failed");
    return false;
}
static void p27_flow_counts(const p27_code *c, uint64_t *source)
{
    if (!c->flow) return;
    source[0] += c->flow->dup; source[6] += c->flow->rot2; source[7] += c->flow->rot3;
}
static bool p27_flow_expression(p27_source *s, xdc_writer *w, p27_value *v, unsigned depth)
{
    s->sensitive = true;
    switch (v->kind) {
    case V_BOOL:
        if (!wr(w, "(")) return false;
        for (p27_link *p = v->items; p; p = p->next)
            if ((p != v->items && !wr(w, v->flags == 2 ? " or " : " and ")) || !expression(s, w, p->value, depth + 1)) return false;
        return v->count >= 2 && wr(w, ")");
    case V_IFEXP:
        return wr(w, "(") && expression(s, w, v->b, depth + 1) && wr(w, " if ") && expression(s, w, v->a, depth + 1)
            && wr(w, " else ") && expression(s, w, v->c, depth + 1) && wr(w, ")");
    case V_CHAIN:
        if (v->count < 5 || !(v->count & 1u) || !wr(w, "(")) return false;
        for (p27_link *p = v->items; p; p = p->next) {
            if (p->value->kind == V_CMPOP) { if (!wr(w, " ") || !wr(w, p->value->text) || !wr(w, " ")) return false; }
            else if (!expression(s, w, p->value, depth + 1)) return false;
        }
        return wr(w, ")");
    case V_LISTCOMP:
        if (!v->count || !wr(w, "[") || !expression(s, w, v->a, depth + 1)) return false;
        for (p27_link *p = v->items; p; p = p->next) {
            p27_value *gen = p->value;
            if (!wr(w, " for ") || !expression(s, w, gen->a, depth + 1) || !wr(w, " in ") || !expression(s, w, gen->b, depth + 1)) return false;
            for (p27_link *q = gen->items; q; q = q->next) if (!wr(w, " if ") || !expression(s, w, q->value, depth + 1)) return false;
        }
        return wr(w, "]");
    default: return false;
    }
}
static bool flow_enter(xdc_writer *w, p27_value **st, p27_flow_print *fp, p27_value *head)
{
    if (fp->depth >= sizeof(fp->node) / sizeof(*fp->node) || !head || !wr(w, ":\n") || !xdc_writer_indent(w, 1)) return false;
    if (!head->next && !wr(w, "pass\n")) return false;
    /* An elif replaces its parent: it ends where the parent ends. */
    if (fp->elif && fp->depth) { --fp->depth; fp->elif = false; }
    else fp->resume[fp->depth] = *st;
    fp->node[fp->depth] = *st; fp->phase[fp->depth++] = 0; *st = head;
    return true;
}
/* Prints a phase 3 statement. Compound statements push themselves and
 * redirect the caller's cursor to the head of their body. */
static bool p27_flow_statement(p27_source *s, xdc_writer *w, size_t index, p27_value **st, p27_flow_print *fp)
{
    p27_value *v = *st;
    s->sensitive = true;
    switch (v->kind) {
    case S_BREAK: return wr(w, "break\n");
    case S_CONTINUE: return wr(w, "continue\n");
    case S_RETURNX:
        if (!index || s->codes[index].class_body) return false;
        if (none(s, v->a) && !(v->a->flags & N_TOKEN)) return wr(w, "return\n");
        return wr(w, "return ") && expression(s, w, v->a, 0) && wr(w, "\n");
    case S_ASSERT:
        if (!wr(w, "assert ") || !expression(s, w, v->a, 0)) return false;
        if (v->b && (!wr(w, ", ") || !expression(s, w, v->b, 0))) return false;
        return wr(w, "\n");
    case S_IF: return wr(w, fp->elif ? "elif " : "if ") && expression(s, w, v->a, 0) && flow_enter(w, st, fp, v->b);
    case S_WHILE:
        if (!wr(w, "while ") || !(v->a ? expression(s, w, v->a, 0) : wr(w, "1"))) return false;
        return flow_enter(w, st, fp, v->b);
    case S_FOR:
        return v->count == 1 && wr(w, "for ") && expression(s, w, v->a, 0) && wr(w, " in ") && expression(s, w, v->items->value, 0)
            && flow_enter(w, st, fp, v->b);
    default: return p27_exc_statement(s, w, st, fp);
    }
}
/* End of a nested statement list: continue with `else` or after the node. */
static bool p27_flow_leave(p27_source *s, xdc_writer *w, p27_value **st, p27_flow_print *fp)
{
    if (!fp->depth) return false;
    p27_value *node = fp->node[fp->depth - 1];
    if (!xdc_writer_indent(w, -1)) { fp->depth = 0; return false; }
    int protected_leave = p27_exc_leave(s, w, st, fp);
    if (protected_leave) return protected_leave > 0;
    if (!fp->phase[fp->depth - 1] && node->c) {
        fp->phase[fp->depth - 1] = 1;
        if (node->kind == S_IF && node->c->next && !node->c->next->next && node->c->next->kind == S_IF) { fp->elif = true; *st = node->c; return true; }
        if (!wr(w, "else:\n") || !xdc_writer_indent(w, 1) || (!node->c->next && !wr(w, "pass\n"))) { fp->depth = 0; return false; }
        *st = node->c;
        return true;
    }
    --fp->depth; *st = fp->resume[fp->depth];
    return true;
}
#undef FLOW_FAIL

#include "xxdecompiler_python_py27_exc.inc"
#include "xxdecompiler_python_py27_continue.inc"
