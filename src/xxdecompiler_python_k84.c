/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k84.h"
#include "xxdecompiler_python_fold36.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}

/* 3.6-3.9 never copy a statement exit into a later arm (no exit-block
 * duplication; the peephole pass only turns an unconditional jump to a
 * RETURN_VALUE into that RETURN_VALUE). A conditional value that follows a
 * terminal if arm therefore shares nothing with it unless an earlier or
 * later jump enters the value graph or its join. Refuse every such entry. */
bool py_k84_value_entry(py_source *s, const py_code *c, uint32_t first, uint32_t pc, uint32_t join)
{
    if (!s || !c || !legacy(c) || c->exception_count || c->cleanups
        || first > pc || pc >= join || join >= c->norm.count) return false;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if ((p->flags & PY_JUMP) && (j < first || j >= join) && p->target > first && p->target <= join) return false;
    }
    return true;
}

static bool negated_test(const py_expr *e)
{
    return e && e->kind == PE_UNARY && e->text && !strcmp(e->text, "not ") && e->a && e->a->kind == PE_COMPARE
        && e->a->text && (!strcmp(e->a->text, "is") || !strcmp(e->a->text, "is not")
            || !strcmp(e->a->text, "in") || !strcmp(e->a->text, "not in"));
}
typedef int (*k84_test)(py_source *, const py_code *, const py_expr *, uint64_t key);
/* 1 = a negated identity/membership comparison is printed, 0 = none, -1 = limit. */
/* The not owns a real UNARY_NOT instruction of this code object (a jump-level
 * not of a decision or filter is printed differently and owns none). */
static int real_not(py_source *s, const py_code *c, const py_expr *e)
{
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return -1;
        --s->work;
        if (c->norm.ops[pc].id == OP(UNARY_NOT) && c->owners && c->owners[pc] == e->identity) return 1;
    }
    return 0;
}
/* K84 round 2: 3.6 folds COMPARE_OP is/in + UNARY_NOT into the inverted
 * comparison and 3.7-3.9's AST optimizer rewrites not (a is b) / not (a in b)
 * to it, so an and/or operand printed as such a not never reproduces its raw
 * comparison, with or without a UNARY_NOT (a jump-sense not of a raw `is`
 * test inside `if x is y or z` was printed this way). */
static int negation_test(py_source *s, const py_code *c, const py_expr *e, uint64_t key)
{
    (void)key;
    if (e && e->kind == PE_BOOL && (negated_test(e->a) || negated_test(e->b))) return 1;
    return negated_test(e) ? real_not(s, c, e) : 0;
}
static bool plain_bool(const py_expr *e)
{
    return e && e->kind == PE_BOOL && !(e->flags & 16) && e->text;
}
static int negation(py_source *s, const py_code *c, const py_expr *e, unsigned depth, k84_test test, uint64_t key)
{
    if (!e) return 0;
    if (depth > 64 || !s->work) return -1;
    --s->work;
    {
        int hit = test(s, c, e, key);
        if (hit) return hit;
    }
    const py_expr *parts[5] = {e->a, e->b, e->c, e->type_params, e->deferred_annotations};
    for (size_t i = 0; i < 5; ++i)
    {
        int found = negation(s, c, parts[i], depth + 1, test, key);
        if (found) return found;
    }
    for (size_t i = 0; i < e->count; ++i)
    {
        if (!e->items || !s->work) return -1;
        --s->work; /* I14: every item is charged, a NULL one too */
        /* K84 round 2: a comparison chain prints only its first left operand
         * (each later left operand is the previous right one, printed once). */
        const py_expr *item = e->items[i];
        int found = 0;
        if (e->kind == PE_COMPARE_CHAIN && i && item)
        {
            if (depth > 63 || !s->work) return -1;
            --s->work;
            found = test(s, c, item, key);
            if (!found) found = negation(s, c, item->b, depth + 2, test, key);
        }
        else found = negation(s, c, item, depth + 1, test, key);
        if (found) return found;
    }
    for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
    {
        if (!s->work) return -1;
        --s->work; /* I14 */
        int found = negation(s, c, cl->target, depth + 1, test, key);
        if (!found) found = negation(s, c, cl->value, depth + 1, test, key);
        if (found) return found;
    }
    return 0;
}
static int negation_suite(py_source *s, const py_code *c, const py_stmt *st, unsigned depth, k84_test test, uint64_t key)
{
    if (depth > 64) return -1;
    for (; st; st = st->next)
    {
        if (!s->work) return -1;
        --s->work;
        int found = negation(s, c, st->a, 0, test, key);
        if (!found) found = negation(s, c, st->b, 0, test, key);
        if (!found) found = negation(s, c, st->c, 0, test, key);
        if (!found) found = negation_suite(s, c, st->body, depth + 1, test, key);
        if (!found) found = negation_suite(s, c, st->orelse, depth + 1, test, key);
        if (!found) found = negation_suite(s, c, st->finalbody, depth + 1, test, key);
        for (const py_handler *h = st->handlers; !found && h; h = h->next)
        {
            if (!s->work) return -1;
            --s->work; /* I14 */
            found = negation(s, c, h->type, 0, test, key);
            if (!found) found = negation(s, c, h->name, 0, test, key);
            if (!found) found = negation_suite(s, c, h->body, depth + 1, test, key);
        }
        if (found) return found;
    }
    return 0;
}
/* 3.6 peephole threading cannot widen an instruction (3.7 compiles nested
 * jump-context tests to direct jumps; no 3.7 difference was found). A flat chain
 * "a and b and c" jumps from every operand to the chain end. A nested
 * "(a and b) and c" first jumps from a to the jump after b and is threaded to
 * the chain end only when that new operand fits: when the jump after b lies
 * below offset 256 and the chain end above it, the nested spelling keeps the
 * unthreaded jump and compiles to other code than the flat one (and either
 * may be the original). Refuse a printed nested left operand there. The
 * offsets after the pass are at most those before it, so this is conservative. */
static bool conditional(const py_op *p)
{
    return p->raw.id == OP(POP_JUMP_IF_FALSE) || p->raw.id == OP(POP_JUMP_IF_TRUE)
        || p->raw.id == OP(JUMP_IF_FALSE_OR_POP) || p->raw.id == OP(JUMP_IF_TRUE_OR_POP);
}
static uint64_t final_target(const py_code *c, const py_op *p)
{
    if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) return UINT64_MAX;
    uint64_t to = p->raw.operands[0].value;
    if (to >= c->view.metadata.code_size || (to & 1u) || c->norm.offsets[to / 2] >= c->norm.count) return UINT64_MAX;
    const py_op *q = c->norm.ops + c->norm.offsets[to / 2];
    /* Unthreaded in front of a conditional jump: that jump decides. */
    if (conditional(q) && q->raw.operand_count && q->raw.operands[0].type == XXBYTE_OPERAND_BRANCH
        && (uint64_t)q->raw.operands[0].value > to) return (uint64_t)q->raw.operands[0].value > 0xffu ? (uint64_t)q->raw.operands[0].value : to;
    return to;
}
/* 3.7-3.9 compile a jump-context Boolean straight to its final targets (no
 * threading); in value context the keep-or-pop jumps are threaded as in 3.6.
 * A value-context split is a keep-or-pop jump or was threaded behind one. */
static bool value_split(const py_code *c, const py_op *p)
{
    if (p->raw.id == OP(JUMP_IF_FALSE_OR_POP) || p->raw.id == OP(JUMP_IF_TRUE_OR_POP)) return true;
    if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) return false;
    uint64_t to = p->raw.operands[0].value;
    if (to >= c->view.metadata.code_size || (to & 1u)) return false;
    uint32_t at = c->norm.offsets[to / 2];
    if (!at || at >= c->norm.count) return false;
    uint32_t id = c->norm.ops[at - 1].raw.id;
    return id == OP(JUMP_IF_FALSE_OR_POP) || id == OP(JUMP_IF_TRUE_OR_POP);
}
static int nested_hazard(py_source *s, const py_code *c, const py_expr *e, uint64_t key)
{
    (void)key;
    if (!plain_bool(e) || !plain_bool(e->a) || strcmp(e->a->text, e->text)) return 0;
    if (!e->b || !e->b->first_op || (size_t)e->b->first_op > c->norm.count || e->a->first_op >= e->b->first_op) return 1;
    const py_op *split = c->norm.ops + e->b->first_op - 1;
    if (!conditional(split)) return 1;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 6) && !value_split(c, split)) return 0;
    uint64_t end = final_target(c, split);
    if (end <= 0xffu) return 0;
    /* The nested spelling keeps the jumps inside its left operand narrow:
     * each EXTENDED_ARG of them moves the split jump two bytes down. */
    uint64_t at = split->offset, shrink = 0;
    for (uint32_t j = e->a->first_op; j < e->b->first_op - 1 && j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (conditional(c->norm.ops + j) && c->norm.ops[j].raw_arg > 0xffu) shrink += 2;
    }
    return at <= 0xffu + 2u + shrink;
}
static int widened_nesting(py_source *s, const py_code *c)
{
    if (c->view.metadata.code_size <= 0x100u) return 0; /* legacy(c): 3.6-3.9 (K84 round 2: 3.7-3.9 value context) */
    int found = negation_suite(s, c, c->first, 0, nested_hazard, 0);
    if (!found) found = negation(s, c, c->return_value, 0, nested_hazard, 0);
    return found;
}
/* 3.6 compiles a jump-context test by value and then the jump; its peephole
 * pass turns UNARY_NOT + POP_JUMP_IF_FALSE into POP_JUMP_IF_TRUE (only that
 * pair: `assert not x` keeps UNARY_NOT + POP_JUMP_IF_TRUE). A UNARY_NOT left
 * in front of POP_JUMP_IF_FALSE is therefore the left
 * operand of an and/or whose keep-or-pop jump was threaded later in the same
 * pass. A printed `not` owning such an instruction must be a direct operand
 * of a Boolean operation; as a whole test it compiles to the folded jump. */
static int bool_operand(py_source *s, const py_code *c, const py_expr *e, uint64_t key)
{
    (void)s; (void)c;
    return plain_bool(e) && ((e->a && e->a->identity == key) || (e->b && e->b->identity == key));
}
/* Every printed part: statements, return value and a generator expression's clauses and value. */
static int printed(py_source *s, const py_code *c, k84_test test, uint64_t key)
{
    int found = negation_suite(s, c, c->first, 0, test, key);
    if (!found) found = negation_suite(s, c, c->parallel_assignment, 0, test, key);
    if (!found) found = negation(s, c, c->return_value, 0, test, key);
    if (!found) found = negation(s, c, c->gen_clauses, 0, test, key);
    if (!found) found = negation(s, c, c->gen_value, 0, test, key);
    return found;
}
/* K84 round 2: 3.7-3.9 compile a jump-context not by inverting the jump
 * (compiler_jump_if), so a UNARY_NOT in front of either POP_JUMP_IF_* is
 * likewise the left operand of a value-context and/or whose keep-or-pop jump
 * was threaded (`not not a` was printed for an added UNARY_NOT). */
/* Each printed node once: a function's return value and a generator
 * expression's clauses and value are also inside its statements (a pending
 * parallel assignment is a recovery state, not printed). */
static int printed_once(py_source *s, const py_code *c, k84_test test, uint64_t key)
{
    if (!c->first) return printed(s, c, test, key);
    return negation_suite(s, c, c->first, 0, test, key);
}
static int jump_not(py_source *s, const py_code *c)
{
    if (!c->owners) return 0;
    bool modern = c->view.mode != XXBYTE_PYTHON_MODE(3, 6);
    for (uint32_t pc = 0; pc + 1 < c->norm.count; ++pc)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = c->norm.ops + pc, *q = p + 1;
        if (p->raw.id != OP(UNARY_NOT) || (q->raw.id != OP(POP_JUMP_IF_FALSE) && (!modern || q->raw.id != OP(POP_JUMP_IF_TRUE))))
            continue;
        uint64_t key = c->owners[pc];
        if (key == PY_NO_INDEX) return 1;
        int found = printed(s, c, bool_operand, key);
        if (found <= 0) return found < 0 ? -1 : 1;
    }
    return 0;
}
/* 3.7-3.9 fold `not <constant>` in the AST optimizer: a printed one never
 * reproduces its operand (as a whole if test the test disappears). */
static int folded_not(py_source *s, const py_code *c, const py_expr *e, uint64_t key)
{
    (void)s; (void)c; (void)key;
    return e->kind == PE_UNARY && e->text && !strcmp(e->text, "not ") && e->a && e->a->kind == PE_CONST;
}
/* 3.7-3.9 compile an empty tuple display to LOAD_CONST (): BUILD_TUPLE 0 is
 * only the implicit positional pack of f(**mapping) (flags 4 hide it). A
 * LOAD_METHOD value is consumed by its CALL_METHOD as the callee; any other
 * printed use (an attribute of it, an operand) compiles to LOAD_ATTR. Either
 * value printed twice (a DUP_TOP copy) compiles to a second instruction.
 * The walker key carries a pointer to the use counts. */
typedef struct k84_uses
{
    uint64_t identity;
    bool tuple;
    uint32_t approved, total;
} k84_uses;
static int count_uses(py_source *s, const py_code *c, const py_expr *e, uint64_t key)
{
    k84_uses *u = (k84_uses *)(uintptr_t)key;
    (void)s; (void)c;
    if (e->identity == u->identity) ++u->total;
    if (e->kind != PE_CALL) return 0;
    if (u->tuple ? (e->flags & 4) && e->count && e->items && e->items[0] && e->items[0]->kind == PE_STAR && e->items[0]->a
            && e->items[0]->a->identity == u->identity
        : e->a && e->a->identity == u->identity) ++u->approved;
    return 0;
}
static int yield_expr(py_source *s, const py_code *c, const py_expr *e, uint64_t key)
{
    (void)s; (void)c; (void)key;
    return e->kind == PE_YIELD;
}
static int value_spellings(py_source *s, py_code *c)
{
    int found = c->view.mode < XXBYTE_PYTHON_MODE(3, 7) ? 0 : printed(s, c, folded_not, 0);
    if (found)
    {
        py_reason(c->result, NULL, found < 0 ? "legacy value spelling proof work/depth limit"
            : "3.7-3.9 AST optimizer folds a printed not of a constant");
        return found < 0 ? -1 : 1;
    }
    /* 3.8+ reject a yield expression inside a generator expression's printed
     * element or clauses (SyntaxError); its own yield is not printed. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 8) && py_k84_comprehension(s, c) && c->gen_value
        && ((found = negation(s, c, c->gen_value, 0, yield_expr, 0)) != 0 || (found = negation(s, c, c->gen_clauses, 0, yield_expr, 0)) != 0))
    {
        py_reason(c->result, NULL, found < 0 ? "legacy value spelling proof work/depth limit"
            : "3.8/3.9 comprehension cannot print a yield expression (SyntaxError)");
        return found < 0 ? -1 : 1;
    }
    if (!c->owners) return 0;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) { py_reason(c->result, NULL, "legacy value spelling proof work/depth limit"); return -1; }
        --s->work;
        const py_op *p = c->norm.ops + pc;
        bool tuple = p->raw.id == OP(BUILD_TUPLE) && !p->raw_arg, method = p->raw.id == OP(LOAD_METHOD);
        if ((!tuple && !method) || c->owners[pc] == PY_NO_INDEX) continue;
        k84_uses uses = { c->owners[pc], tuple, 0, 0 };
        found = printed_once(s, c, count_uses, (uint64_t)(uintptr_t)&uses);
        if (found < 0) { py_reason(c->result, p, "legacy value spelling proof work/depth limit"); return -1; }
        if (uses.total > 1)
        {
            py_reason(c->result, p, "legacy BUILD_TUPLE 0/LOAD_METHOD value is printed twice (DUP_TOP copy)");
            return 1;
        }
        if (uses.total > uses.approved && (method || c->view.mode >= XXBYTE_PYTHON_MODE(3, 7)))
        {
            py_reason(c->result, p, tuple ? "3.7-3.9 printed empty tuple compiles to a constant, not BUILD_TUPLE 0"
                : "legacy LOAD_METHOD value is printed other than as its method call's callee");
            return 1;
        }
    }
    return 0;
}
static uint32_t jump_index(const py_code *c, const py_op *p)
{
    if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) return PY_NO_INDEX;
    uint64_t offset = p->raw.operands[0].value;
    if (offset >= c->view.metadata.code_size || (offset & 1)) return PY_NO_INDEX;
    return c->norm.offsets[offset / 2];
}
static bool unconditional_jump(const py_op *p)
{
    return p->raw.id == OP(JUMP_FORWARD) || p->raw.id == OP(JUMP_ABSOLUTE);
}
/* 3.8/3.9 spell a forward jump JUMP_FORWARD, except a break (a forward
 * JUMP_ABSOLUTE out of a loop: the loop's backward jump lies between it and
 * its target) and a jump the peephole pass threaded through a later
 * unconditional jump (respelled JUMP_ABSOLUTE). That pass also turns an
 * unconditional jump to a RETURN_VALUE into the RETURN_VALUE, so a jump
 * reaching a return was threaded through a jump that became a return
 * (3.8 and 3.9). 3.9 also spells a with statement's normal exit
 * JUMP_ABSOLUTE behind its exit call). 3.6/3.7 forward JUMP_ABSOLUTE: K66 legacy_jumps. */
static int forward_absolute(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 8) && c->view.mode != XXBYTE_PYTHON_MODE(3, 9)) return 0;
    const py_op *ops = c->norm.ops;
    uint32_t count = (uint32_t)c->norm.count;
    for (uint32_t pc = 0; pc < count; ++pc)
    {
        if (!s->work) { py_reason(c->result, NULL, "legacy jump spelling proof work limit"); return -1; }
        --s->work; /* I14: the outer scan is charged too */
        if (ops[pc].raw.id != OP(JUMP_ABSOLUTE)) continue;
        uint32_t target = jump_index(c, ops + pc);
        if (target == PY_NO_INDEX || target <= pc || target >= count || unconditional_jump(ops + target)) continue;
        bool returns = ops[target].raw.id == OP(RETURN_VALUE), ok = false;
        /* 3.9 also spells the normal exit of a with statement JUMP_ABSOLUTE:
         * behind the exit call's POP_TOP (CALL_FUNCTION 3, or its awaited
         * YIELD_FROM in an async with). */
        if (!returns && c->view.mode == XXBYTE_PYTHON_MODE(3, 9) && pc >= 2 && ops[pc - 1].raw.id == OP(POP_TOP)
            && ((ops[pc - 2].raw.id == OP(CALL_FUNCTION) && ops[pc - 2].raw_arg == 3) || ops[pc - 2].raw.id == OP(YIELD_FROM)))
            continue;
        for (uint32_t j = pc + 1; j < count && !ok; ++j)
        {
            if (!s->work) { py_reason(c->result, NULL, "legacy jump spelling proof work limit"); return -1; }
            --s->work;
            if (unconditional_jump(ops + j) && jump_index(c, ops + j) == target) ok = true;
            else if (returns) ok = j < target && ops[j].raw.id == OP(RETURN_VALUE); /* K84 round 2: between */
            else if (j < target && ops[j].raw.id == OP(JUMP_ABSOLUTE)) ok = jump_index(c, ops + j) <= pc;
        }
        if (!ok)
        {
            py_reason(c->result, ops + pc, returns ? "legacy unconditional jump to a return was not threaded; the peephole pass copies the return"
                : "3.8/3.9 forward JUMP_ABSOLUTE is neither a break, a with exit nor a threaded jump");
            return 1;
        }
    }
    return 0;
}
bool py_k84_finish(py_source *s, py_code *c)
{
    if (!s || !c || !legacy(c)) return true;
    int spelled = forward_absolute(s, c);
    if (!spelled) spelled = value_spellings(s, c);
    if (spelled) return false;
    int folded = jump_not(s, c);
    if (folded)
    {
        py_reason(c->result, NULL, folded < 0 ? "legacy Boolean spelling proof work/depth limit"
            : "legacy UNARY_NOT before a conditional jump is not a proven Boolean operand");
        return false;
    }
    int nested = widened_nesting(s, c);
    if (nested)
    {
        py_reason(c->result, NULL, nested < 0 ? "legacy Boolean spelling proof work/depth limit"
            : "legacy widened Boolean jump chain has no proven flat or nested spelling");
        return false;
    }
    /* A comprehension prints its clauses and value, not its loop statements
     * (whose filter test is the inverted loop-back jump). */
    int found = c->genexpr && c->gen_value ? negation(s, c, c->gen_clauses, 0, negation_test, 0)
        : negation_suite(s, c, c->first, 0, negation_test, 0);
    if (!found) found = negation(s, c, c->genexpr && c->gen_value ? c->gen_value : c->return_value, 0, negation_test, 0);
    if (!found) return true;
    py_reason(c->result, NULL, found < 0 ? "legacy comparison negation proof work/depth limit"
        : "legacy negated identity/membership comparison would change the raw comparison operand");
    return false;
}

#define K84_CHAIN_CAP 64u
static py_expr *bool_node(py_source *s, py_expr *a, py_expr *b, const char *text)
{
    py_expr *e = py_new_expr(s, PE_BOOL);
    if (e) { e->a = a; e->b = b; e->text = text; e->first_op = a->first_op; }
    return e;
}
/* One pure value of [first, end): no statement, exactly one value pushed on a
 * copy of the caller's stack prefix. */
static py_expr *segment_value(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_expr *const *stack, size_t top, py_loop *loop, unsigned depth)
{
    py_code *part = py_part_code(s, c);
    py_expr **scratch = py_items(s, PY_MAX_STACK);
    size_t right = top;
    if (!part || !scratch || top >= PY_MAX_STACK) return NULL;
    if (top) memcpy(scratch, stack, top * sizeof(*scratch));
    if (!py_recover_range(s, part, index, first, end, scratch, &right, loop, depth + 1)
        || part->first || right != top + 1) return NULL;
    for (size_t i = 0; i < top; ++i)
        if (scratch[i] != stack[i]) return NULL;
    return scratch[top];
}
/* K84 round 2: the peephole pass threads a keep-or-pop jump that reaches a
 * conditional jump (same sense: to its target; other sense: behind it) when
 * the new offset fits the jump's prefixes. Such an unthreaded jump is not
 * compiler output. */
static bool unthreaded(const py_code *c, const py_op *p)
{
    if (p->raw.id != OP(JUMP_IF_FALSE_OR_POP) && p->raw.id != OP(JUMP_IF_TRUE_OR_POP)) return false;
    if (p->target >= c->norm.count || !conditional(c->norm.ops + p->target)) return false;
    const py_op *q = c->norm.ops + p->target;
    bool same = (p->raw.id == OP(JUMP_IF_TRUE_OR_POP)) == (q->raw.id == OP(JUMP_IF_TRUE_OR_POP) || q->raw.id == OP(POP_JUMP_IF_TRUE));
    uint32_t to = same ? q->target : p->target + 1;
    if (to >= c->norm.count) return false;
    return c->norm.ops[to].offset <= 0xffu || p->raw_arg > 0xffu;
}
int py_k84_value_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end, py_expr *first,
    py_expr *const *stack, size_t top, py_loop *loop, unsigned depth, py_expr **out)
{
    const py_op *ops = c->norm.ops;
    uint32_t splits[K84_CHAIN_CAP], count = 0;
    if (!legacy(c) || depth >= 56 || !first || pc >= end || end > c->norm.count || top >= PY_MAX_STACK) return 0;
    const py_op *p = ops + pc;
    bool and_chain = p->id == OP(POP_JUMP_IF_FALSE), or_chain = p->id == OP(POP_JUMP_IF_TRUE);
    if ((!and_chain && !or_chain) || p->raw.id != p->id) return 0;
    uint32_t target = p->target;
    if (target <= pc + 1 || target >= end) return 0;
    const py_op *keep = ops + target - 1;
    if (keep->id != (uint32_t)(and_chain ? OP(JUMP_IF_TRUE_OR_POP) : OP(JUMP_IF_FALSE_OR_POP)) || keep->raw.id != keep->id
        || keep->target <= target || keep->target > end) return 0;
    uint32_t join = keep->target;
    /* The left operands pop into the alternative through the same test. */
    for (uint32_t j = pc + 1; j + 1 < target; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *q = ops + j;
        if (!(q->flags & PY_JUMP)) continue;
        if (q->target != target) continue;
        if (q->id != p->id || q->raw.id != q->id || count == K84_CHAIN_CAP) return 0;
        splits[count++] = j;
    }
    if (!count) return 0;
    /* Every other edge stays inside its own operand: [start, split] or
     * [last start, keep]. Nothing outside the chain enters it, except at
     * the alternative (target) and the join. */
    uint32_t start = pc + 1;
    for (uint32_t i = 0; i <= count; ++i)
    {
        uint32_t stop = i < count ? splits[i] : target - 1;
        for (uint32_t j = start; j < stop; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            if ((ops[j].flags & PY_JUMP) && (ops[j].target <= j || ops[j].target > stop)) return 0;
            if ((ops[j].flags & PY_JUMP) && ops[j].target == stop && unthreaded(c, ops + j)) return 0;
        }
        start = stop + 1;
    }
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP) || (j >= pc && j < join)) continue;
        if (ops[j].target > pc && ops[j].target < join) return 0;
        if (j < pc && ops[j].target == pc && unthreaded(c, ops + j)) return 0;
    }
    py_expr *chain = first;
    start = pc + 1;
    for (uint32_t i = 0; i <= count; ++i)
    {
        uint32_t stop = i < count ? splits[i] : target - 1;
        py_expr *v = segment_value(s, c, index, start, stop, stack, top, loop, depth);
        if (!v) return -1;
        chain = bool_node(s, chain, v, and_chain ? "and" : "or");
        if (!chain) return -1;
        start = stop + 1;
    }
    py_expr *alternative = segment_value(s, c, index, target, join, stack, top, loop, depth);
    if (!alternative) return -1;
    py_expr *e = bool_node(s, chain, alternative, and_chain ? "or" : "and");
    if (!e) return -1;
    for (uint32_t i = 0; i < count; ++i) c->owners[splits[i]] = e->identity;
    c->owners[target - 1] = e->identity;
    *out = e;
    return (int)join;
}

bool py_k84_jump_not(const py_code *c, uint32_t test, bool leaf, bool invert_none)
{
    if (!c || c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 7) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9))
        return false;
    if (!leaf) return true;
    if (test >= c->norm.count || !test || invert_none) return false;
    const py_op *p = c->norm.ops + test, *value = p - 1;
    if (p->id != OP(POP_JUMP_IF_FALSE) && p->id != OP(POP_JUMP_IF_TRUE)) return false;
    if (value->id == OP(IS_OP) || value->id == OP(CONTAINS_OP)) return false;
    if (value->id == OP(UNARY_NOT)) return false; /* K84 round 2: `not not x` folds */
    if (value->id == OP(COMPARE_OP) && value->raw.id == OP(COMPARE_OP) && value->raw_arg >= 6) return false;
    return true;
}

bool py_k84_last_not(const py_code *c, uint32_t test, uint32_t target, uint32_t end)
{
    if (!c || !test || test >= c->norm.count || end > c->norm.count || c->norm.ops[test].id != OP(POP_JUMP_IF_TRUE)
        || c->norm.ops[test].raw.id != OP(POP_JUMP_IF_TRUE) || target <= test + 1 || target > end) return false;
    if (!py_k84_jump_not(c, test, true, false)) return false;
    /* An assert body (3.9 LOAD_ASSERTION_ERROR) has no if/raise spelling. */
    if (test + 1 < c->norm.count && c->norm.ops[test + 1].id == OP(LOAD_ASSERTION_ERROR)) return false;
    return c->norm.ops[test - 1].id != OP(UNARY_NOT);
}

/* Comprehension code objects reserve no docstring/None slot in any release:
 * their constant table is in plain first-use order, None included. */
bool py_k84_comprehension(py_source *s, const py_code *c)
{
    static const char *const names[] = {"<genexpr>", "<listcomp>", "<setcomp>", "<dictcomp>"};
    if (c == s->codes + s->root || c->class_body || !(c->view.metadata.flags & 1u)) return false;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name) return false;
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (!strcmp(name, names[i])) return true;
    return false;
}
bool py_k84_comprehension_scope(py_source *s, const py_code *c)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && py_k84_comprehension(s, c);
}

bool py_k84_suspension_none(const py_code *c, const py_op *op)
{
    if (!legacy(c) || op->id != OP(NOP) || op->flags != PY_GEN_SKIP || op->raw.id != OP(LOAD_CONST)) return false;
    if (op < c->norm.ops) return false; /* I14: checked before the subtraction */
    size_t pc = (size_t)(op - c->norm.ops);
    if (pc == 0 || pc + 1 >= c->norm.count) return false;
    const py_op *get = op - 1, *yield = op + 1;
    if (yield->raw.id != OP(YIELD_FROM) || yield->flags != PY_GEN_SKIP) return false;
    /* I14: K83's 3.6/3.7 async-for step (GET_ANEXT recovered as an async
     * FOR_ITER) and 3.6 awaited GET_AITER hide the same compiler LOAD_CONST
     * None, a first use of None (comprehensions keep None in first-use order). */
    if (get->raw.id == OP(GET_ANEXT) && (get->flags & PY_ASYNC_FOR) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 10)) return true;
    if (get->raw.id == OP(GET_AITER) && c->view.mode == XXBYTE_PYTHON_MODE(3, 6)) return true;
    return (get->raw.id == OP(GET_AWAITABLE) || get->raw.id == OP(GET_YIELD_FROM_ITER)) && (get->flags & PY_GEN_EXPR);
}

/* 3.6/3.7 compiler stack depth (compile.c stackdepth): every jump edge is
 * walked, the SETUP_LOOP exit edge included, so code that only the loop exit
 * reaches (after "while True:" without break) still counts. 3.6 also walks
 * past RETURN_VALUE/RAISE_VARARGS/BREAK_LOOP into the next instruction; 3.7
 * stops there. This replays that walk over the final instructions. It is only
 * exact when the peephole pass left every depth unchanged, so any constant
 * folding history (tuple/frozenset constants, 3.6 fold histories or literal
 * peaks), any exception or with block and any generator is refused. */
static int64_t edge_effect(uint32_t id, bool taken, bool *ok)
{
    *ok = true;
    if (id == OP(FOR_ITER)) return taken ? -1 : 1;
    if (id == OP(JUMP_IF_TRUE_OR_POP) || id == OP(JUMP_IF_FALSE_OR_POP)) return taken ? 0 : -1;
    if (id == OP(POP_JUMP_IF_TRUE) || id == OP(POP_JUMP_IF_FALSE)) return -1;
    if (id == OP(JUMP_ABSOLUTE) || id == OP(JUMP_FORWARD) || id == OP(SETUP_LOOP) || id == OP(CONTINUE_LOOP)) return 0;
    *ok = false;
    return 0;
}
static bool flow_in(int32_t *in, uint32_t *queue, uint8_t *queued, size_t *count, uint32_t at, int64_t depth, uint32_t limit)
{
    if (depth < 0 || depth > (int64_t)limit) return false;
    if (in[at] >= depth) return true;
    in[at] = (int32_t)depth;
    if (!queued[at]) queued[at] = 1, queue[(*count)++] = at;
    return true;
}
bool py_k84_compiler_stacksize(py_source *s, py_code *c, const py_cfg *g)
{
    static const char why[] = "stacksize retains optimizer history; source shape is ambiguous";
    const py_norm *n = &c->norm;
    uint32_t mode = c->view.mode, limit = c->view.metadata.stacksize, best = 0;
    xxbyte_python_object consts = c->view.members[XXBYTE_PYTHON_CODE_CONSTS];
    bool v37 = mode == XXBYTE_PYTHON_MODE(3, 7);
    if ((mode != XXBYTE_PYTHON_MODE(3, 6) && !v37) || strcmp(c->result->reason, why) || !g || g->exception_count
        || n->generator || (c->view.metadata.flags & (0x20u | 0x80u | 0x200u)) || !n->count || limit > PY_MAX_STACK
        || py_fold36_active(s, c)) return false;
    size_t count = n->count, pending = 0;
    int32_t *in = (int32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*in));
    uint32_t *queue = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*queue));
    uint8_t *queued = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    if (!in || !queue || !queued) return false;
    memset(queued, 0, count);
    for (size_t i = 0; i < count; i++)
    {
        const py_op *p = n->ops + i;
        in[i] = -1;
        if (!s->work) return false;
        --s->work;
        if (n->legacy_literal_peaks && n->legacy_literal_peaks[i] > 1) return false; /* 1: a plain load */
        if (p->raw.id == OP(LOAD_CONST))
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, consts, p->raw_arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
                || d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET) return false;
        }
        if (p->raw.operand_count && p->raw.operands[0].type == XXBYTE_OPERAND_BRANCH)
        {
            bool known;
            (void)edge_effect(p->raw.id, true, &known);
            uint64_t to = p->raw.operands[0].value;
            if (!known || to >= c->view.metadata.code_size || (to & 1u) || n->offsets[to / 2] == PY_NO_INDEX
                || n->offsets[to / 2] >= count) return false;
        }
    }
    in[0] = 0;
    queue[pending++] = 0;
    queued[0] = 1;
    while (pending)
    {
        uint32_t i = queue[--pending];
        queued[i] = 0;
        int64_t depth = in[i];
        for (;; ++i)
        {
            const py_op *p = n->ops + i;
            uint32_t id = p->raw.id;
            if (!s->work) return false;
            --s->work;
            if (in[i] < depth) in[i] = (int32_t)depth;
            int64_t next;
            if (p->raw.operand_count && p->raw.operands[0].type == XXBYTE_OPERAND_BRANCH)
            {
                bool known;
                int64_t taken = depth + edge_effect(id, true, &known);
                next = depth + edge_effect(id, false, &known);
                if (taken > (int64_t)best) best = (uint32_t)taken;
                if (!flow_in(in, queue, queued, &pending, n->offsets[p->raw.operands[0].value / 2], taken, limit)) return false;
            }
            else
            {
                xxbyte_python_stack_info e;
                if (id == OP(SETUP_EXCEPT) || id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH) || id == OP(SETUP_ASYNC_WITH)
                    || xxbyte_python_stack_effect(mode, &p->raw, 0, &e) != XXBYTE_STATUS_OK
                    || (int64_t)e.minimum_depth > depth) return false;
                next = depth + e.net;
            }
            if (next < 0 || next > (int64_t)limit) return false;
            if (next > (int64_t)best) best = (uint32_t)next;
            if (id == OP(JUMP_ABSOLUTE) || id == OP(JUMP_FORWARD)
                || (v37 && (id == OP(RETURN_VALUE) || id == OP(RAISE_VARARGS) || id == OP(BREAK_LOOP)))) break;
            if (i + 1 >= count) break;
            depth = next;
            if (in[i + 1] >= depth) break;
        }
    }
    if (best != limit) return false;
    c->result->reason[0] = 0;
    return true;
}
