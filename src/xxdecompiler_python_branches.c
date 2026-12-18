/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_branches.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_protected_flow.h"
#include "xxdecompiler_python_legacy_latch.h"
#include "xxdecompiler_python_fold314.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_k53.h"
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_k67.h"
#include "xxdecompiler_python_k84.h"
#include "xxdecompiler_python_k87.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define MAX_TESTS 64
const char *py_branches_reason(const py_code *c, const py_op *p, const py_loop *loop, size_t top)
{
#define REASON(text) "control-flow region is not a recovered branch/loop shape: " text
    if (p->id == OP(FOR_ITER)) return REASON("for-body latch/exit");
    if (p->flags & PY_COND)
    {
        if (p->target <= (uint32_t)(p - c->norm.ops)) return REASON("backward conditional edge");
        if (top) return REASON("conditional value/stack merge");
        if (loop) return REASON("loop-body condition/latch");
        return REASON("forward arm join/terminal");
    }
    if (p->flags & PY_JUMP)
        return p->target <= (uint32_t)(p - c->norm.ops)
            ? REASON("backward jump/continue target") : REASON("forward jump/join/exit");
    return REASON("terminal/stack layout");
#undef REASON
}
typedef struct branch_test
{
    uint32_t first, test, yes, no;
    unsigned tree;
    bool invert_none;
} branch_test;
typedef struct branch_tree
{
    unsigned left, right;
    const char *text;
    bool negate; /* K48: the left operand is spelled "not left". */
} branch_tree;
bool py_branches_loop_tail(py_source *s, const py_code *c, const py_code *body, uint32_t after, uint32_t end)
{
    if (c->exception_count || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    if (after >= end || c->norm.ops[after].id != OP(NOP) || !body->last
        || body->last->kind != PS_FOR || !body->last->orelse) return true;
    const py_stmt *tail = body->last->orelse;
    while (tail->next)
    {
        if (!s->work) return false;
        --s->work; tail = tail->next;
    }
    if (tail->kind != PS_CONTINUE) return true;
    py_reason(c->result, c->norm.ops + after, "infinite-loop for/else tail lacks a proven outer break marker");
    return false;
}
bool py_branches_loop_guard(py_source *s, const py_code *c, uint32_t pc,
    uint32_t target, uint32_t end, const py_loop *loop)
{
    /* K48: a nested arm (end before the loop exit) is admitted when its
     * fallthrough suite ends the frame. */
    if (!loop || loop->form != 3 || c->exception_count || pc + 1 >= target || target > end
        || end > c->norm.count || loop->header >= c->norm.count
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || c->norm.ops[loop->header].id != OP(NOP)) return false;
    const py_op *tail = c->norm.ops + target - 1;
    bool terminal = tail->id == OP(RETURN_VALUE) || tail->id == OP(RAISE_VARARGS);
    bool exit = (tail->flags & (PY_JUMP | PY_COND)) == PY_JUMP && tail->target == loop->exit;
    if ((!terminal && !exit)
        || (loop->exit > end && !exit && !py_k48_terminal_arm(c, target, end))) return false;
    for (uint32_t j = pc + 1; j < target; ++j)
    {
        if (!s->work) return false;
        --s->work;
        if (j + 1 < target && c->norm.ops[j].flags & (PY_JUMP | PY_STOP)) return false;
        if (!c->dominators[(size_t)c->block_at[j] * c->block_count + c->block_at[pc]]) return false;
    }
    return true;
}
bool py_branches_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool reached = false;
    if (c->exception_count || first >= end || end > c->norm.count || join >= c->norm.count
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS) return false;
    queue[tail++] = c->block_at[first];
    seen[queue[0]] = 1;
    while (head < tail)
    {
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!s->work || !next) return false;
        --s->work;
        const py_op *op = c->norm.ops + next - 1;
        if (op->flags & PY_STOP)
        {
            if (op->id != OP(RETURN_VALUE) && op->id != OP(RAISE_VARARGS)) return false;
            continue;
        }
        uint32_t successors[2] = {next, PY_NO_INDEX};
        if (op->flags & PY_JUMP)
        {
            successors[0] = op->target;
            if (op->flags & PY_COND) successors[1] = next;
        }
        for (unsigned i = 0; i < 2; ++i)
        {
            uint32_t pc = successors[i];
            if (pc == PY_NO_INDEX) continue;
            if (pc == join) { reached = true; continue; }
            /* A loop needs its own exit contract. This proof accepts only
             * forward alternatives and genuine return/raise terminals. */
            if (pc < first || pc >= end || pc < next) return false;
            uint32_t target = c->block_at[pc];
            if (!seen[target])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[target] = 1; queue[tail++] = target;
            }
        }
    }
    if (reached && c->view.mode < XXBYTE_PYTHON_MODE(3, 10)) c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    return reached;
}
static bool expression_op(uint32_t id)
{
    switch (id)
    {
#define M(n) case OP(n):
    M(LOAD_CONST) M(LOAD_SMALL_INT) M(LOAD_FAST) M(LOAD_FAST_CHECK) M(LOAD_DEREF) M(LOAD_GLOBAL) M(LOAD_NAME)
    M(LOAD_ATTR) M(PUSH_NULL) M(CALL) M(CALL_KW) M(CALL_FUNCTION_EX) M(PRECALL) M(KW_NAMES)
    M(LOAD_METHOD) M(CALL_FUNCTION) M(CALL_FUNCTION_KW) M(CALL_METHOD)
    M(BINARY_OP) M(BINARY_SUBSCR) M(BINARY_SLICE) M(BUILD_SLICE) M(UNARY_NEGATIVE) M(UNARY_NOT)
    M(UNARY_POSITIVE) M(UNARY_INVERT) M(COMPARE_OP) M(IS_OP) M(CONTAINS_OP) M(TO_BOOL)
    M(BUILD_TUPLE) M(BUILD_LIST) M(BUILD_SET) M(BUILD_MAP) M(BUILD_CONST_KEY_MAP)
    M(FORMAT_VALUE) M(FORMAT_SIMPLE) M(FORMAT_WITH_SPEC) M(BUILD_STRING) M(CONVERT_VALUE)
        return true;
#undef M
    default: return false;
    }
}
static bool pop_test(const py_op *p)
{
    return p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)
        || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE);
}
static bool loop_header(const py_code *c, uint32_t pc)
{
    return pc < c->norm.count && c->loops
        && c->loops[(size_t)c->block_at[pc] * c->block_count + c->block_at[pc]];
}
static py_expr *predicate(py_source *s, const py_op *p, py_expr *value, bool invert)
{
    if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
    {
        py_expr *none = py_new_expr(s, PE_NAME), *e = py_new_expr(s, PE_COMPARE);
        if (!none || !e) return NULL;
        none->text = "None"; none->flags = 1;
        e->a = value; e->b = none; e->first_op = value->first_op;
        e->text = (p->id == OP(POP_JUMP_IF_NONE)) != invert ? "is not" : "is";
        return e;
    }
    return value;
}
/* K48: an operand of an unprotected 3.10-3.13 decision may be spelled with a
 * leading not. The compiler emits "not E" in a jump context as E with its two
 * exits swapped. A leaf identity/membership or None test is excluded: the AST
 * optimizer rewrites "not (a is b)" to "a is not b", another opcode. */
static bool k48_negations(py_source *s, const py_code *c, const branch_test *tests, unsigned count, unsigned tree)
{
    if ((c->exception_count && !py_k67_while_candidate(c)) || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || (c->view.mode > XXBYTE_PYTHON_MODE(3, 13) && !py314_unprotected_input(s, (py_code *)c))) return false;
    if (tree >= count) return true;
    const py_op *p = c->norm.ops + tests[tree].test;
    if (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE) || tests[tree].invert_none) return false;
    return !(tests[tree].test && (p[-1].id == OP(IS_OP) || p[-1].id == OP(CONTAINS_OP)));
}
static int condition(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    uint32_t *body, uint32_t *target, py_expr **value, py_loop *loop, unsigned depth,
    bool latch, uint32_t *false_latch, bool boundary)
{
    branch_test tests[MAX_TESTS], reduced[MAX_TESTS];
    branch_tree trees[2 * MAX_TESTS - 1];
    py_expr *values[2 * MAX_TESTS - 1];
    const py_op *ops = c->norm.ops;
    unsigned count = 1, nodes, remaining;
    uint32_t at, outside = PY_NO_INDEX;
    if (depth >= 64 || pc >= end || end > c->norm.count
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !pop_test(ops + pc) || !*value || (*value)->first_op == PY_NO_INDEX || (*value)->first_op > pc) return 0;
    /* K40: the legacy reducer is no longer limited to the first statement of
     * a loop-free body without stack duplication. The region proof below
     * (forward edges only, one outside exit, no alternate entry) is local. */
    bool k87_guard = false; /* K87: exception match elsewhere; the decision span must prove itself */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10))
        for (size_t j = 0; j < c->norm.count; j++)
        {
            if (!s->work) return -1;
            --s->work;
            if (ops[j].raw.id == OP(BUILD_TUPLE_UNPACK_WITH_CALL)) return 0;
            if (ops[j].raw.id == OP(COMPARE_OP) && ops[j].raw_arg >= 10) k87_guard = true;
        }
    if (k87_guard && (latch || !c->exception_count)) return 0;
    bool k87_span = false;
    /* Retain the established nested-if spelling of already recovered two-term
     * groups. The larger decision reducer is needed only past that contract. */
    bool positive_pair314 = !latch && py314_positive_pair(s, c, pc, *value);
    positive_pair314 |= !latch && py_k67_pair(c, pc, *value);
    if (!latch && ops[pc].id == OP(POP_JUMP_IF_TRUE) && ops[pc].target > pc + 1 && ops[pc].target < end
        && ops[ops[pc].target - 1].id == OP(POP_JUMP_IF_FALSE)
        && ops[ops[pc].target - 1].target > ops[pc].target)
    {
        bool simple = true;
        for (uint32_t j = pc + 1; j + 1 < ops[pc].target; ++j)
        {
            if (!s->work) return -1;
            --s->work;
            if (ops[j].flags & (PY_JUMP | PY_STOP)) simple = false;
        }
        /* A target test that exits beyond the preceding false jump is the
         * next term of one larger decision, not the first body statement. */
        uint32_t probe = ops[pc].target;
        while (probe < end && expression_op(ops[probe].id) && !(ops[probe].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work;
            ++probe;
        }
        bool target_extends = probe < end && pop_test(ops + probe)
            && ops[probe].target > ops[ops[pc].target - 1].target;
        bool identity_test = pc > 0 && (ops[pc - 1].id == OP(IS_OP) || ops[pc - 1].id == OP(CONTAINS_OP));
        if (simple && !target_extends && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && !positive_pair314
            && !identity_test) return 0;
    }
    tests[0] = (branch_test){(*value)->first_op, pc, 0, 0, 0, false};
    at = pc + 1;
    while (count < MAX_TESTS && at < end)
    {
        /* A taken edge to the next expression is a candidate suite entry.
         * Do not absorb that suite's first nested if into this decision. */
        bool entry = false;
        for (unsigned i = 0; i < count; ++i)
            if (ops[tests[i].test].target == at) entry = true;
        if (boundary && entry) break;
        uint32_t test = at;
        while (test < end && expression_op(ops[test].id) && !(ops[test].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return -1;
            --s->work; ++test;
        }
        if (test == end || test == at || !pop_test(ops + test)
            || (ops[test].target <= test && !(latch && ops[test].target == loop->header)
                && py_legacy_latch_target(c, loop, test, end) == PY_NO_INDEX)) break;
        if (loop_header(c, at) || loop_header(c, test + 1)) return 0;
        tests[count] = (branch_test){at, test, 0, 0, count, false};
        ++count; at = test + 1;
    }
    uint32_t stub = PY_NO_INDEX;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) && count >= 3)
    {
        /* Existing tail recovery already proves (a and ... and b) or c,
         * and the established two-term OR followed by conjunctions. Keep
         * those paths so detached bodies retain their earlier proof. */
        bool left_and = ops[tests[count - 2].test].id == OP(POP_JUMP_IF_TRUE)
            && ops[tests[count - 2].test].target == at && ops[tests[count - 1].test].id == OP(POP_JUMP_IF_FALSE);
        for (unsigned j = 0; j + 2 < count; j++)
            left_and &= ops[tests[j].test].id == OP(POP_JUMP_IF_FALSE)
                && ops[tests[j].test].target == tests[count - 1].first;
        bool left_or = ops[pc].id == OP(POP_JUMP_IF_TRUE) && ops[pc].target == tests[2].first;
        for (unsigned j = 1; j < count; j++)
            left_or &= ops[tests[j].test].id == OP(POP_JUMP_IF_FALSE)
                && ops[tests[j].test].target == ops[tests[count - 1].test].target;
        /* K40: those paths do not follow a false edge threaded to a loop header. */
        if ((left_and || left_or) && py_legacy_threaded_target(c, loop, tests[count - 1].test, end) == PY_NO_INDEX) return 0;
    }
    if (latch && at + 1 < end && (ops[at].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && ops[at].target == loop->header && ops[tests[count - 1].test].target == at + 1)
    {
        stub = at++; outside = loop->header;
    }
    /* Earlier compilers can branch backward conditionally. Their separate
     * false latch records an explicit continue and must retain that spelling. */
    if (stub != PY_NO_INDEX && c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) return 0;
    if (stub != PY_NO_INDEX && count == 1)
    {
        /* Ordinary forward guards already retain the source continue. Only
         * an identity/member test needs a positive spelling to preserve the
         * original comparison opcode instead of complementing it. */
        py_expr *e = *value;
        if (ops[pc].id != OP(POP_JUMP_IF_TRUE) || e->kind != PE_COMPARE || !e->text
            || (strcmp(e->text, "is") && strcmp(e->text, "is not")
                && strcmp(e->text, "in") && strcmp(e->text, "not in"))) return 0;
    }
    bool terminal_pair314 = c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !latch && count == 2
        && py314_module_terminal_pair(s, c, tests[0].test, tests[1].test, end);
    /* K53: a final term that leaves on true is spelled "not value". */
    bool last_not = !latch && count >= 3 && stub == PY_NO_INDEX && ops[tests[count - 1].test].id == OP(POP_JUMP_IF_TRUE)
        && py_k53_last_not(c, tests[count - 1].test, ops[tests[count - 1].test].target, end)
        && k48_negations(s, c, tests, count, count - 1);
    /* K84: the same last term on 3.7-3.9 (pairs included: "not a and not b"). */
    bool k84_last = !latch && !boundary && !last_not && count >= 2 && stub == PY_NO_INDEX
        && py_k84_last_not(c, tests[count - 1].test, ops[tests[count - 1].test].target, end);
    last_not |= k84_last;
    /* 3.7-3.9 loop-tail `if not (a and b): body`: every test fixes the
     * negated condition, so the final true test is threaded to the loop
     * latch while false falls through to the suite after all tests. */
    bool inverted_tail = !latch && !boundary && !last_not && count >= 2 && stub == PY_NO_INDEX
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 7) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && !c->exception_count && !c->norm.generator && loop
        && ops[tests[count - 1].test].id == OP(POP_JUMP_IF_TRUE)
        && py_legacy_latch_target(c, loop, tests[count - 1].test, end) != PY_NO_INDEX;
    if ((!latch && count < 3 && !terminal_pair314 && !(positive_pair314 && count == 2) && !k84_last && !inverted_tail)
        || (ops[tests[count - 1].test].id == OP(POP_JUMP_IF_TRUE) && stub == PY_NO_INDEX && !last_not && !inverted_tail)) return 0;
    if (c->exception_count && !(latch
            ? py_protected_flow_loop(s, c, tests[0].first, end, tests[count - 1].test, stub, loop->header)
            : (py_protected_flow_uniform(s, c, tests[0].first, at)
                || py_k67_decision(s, c, tests[0].first, at)
                || (k87_span = py_k87_legacy_decision(s, c, tests[0].first, at))))) return 0; /* K87 */
    if (k87_guard && !k87_span) return 0; /* K87 */
    /* A third exit or an alternate entry cannot be expressed as this Boolean
     * tree. Prove the complete graph before recovering or claiming operands. */
    for (unsigned i = 0; i < count; ++i)
    {
        const py_op *p = ops + tests[i].test;
        bool internal = false;
        uint32_t destination = p->target == stub ? loop->header : p->target;
        /* K40: a legacy loop-tail test threaded to the header ends at the latch. */
        uint32_t threaded = latch ? PY_NO_INDEX : py_legacy_threaded_target(c, loop, tests[i].test, end);
        if (!s->work) return -1;
        --s->work;
        if (threaded != PY_NO_INDEX) destination = threaded;
        else if ((p->target <= tests[i].test && !(latch && p->target == loop->header)) || p->target > end) return 0;
        for (unsigned j = i + 1; j < count; ++j)
            if (destination == tests[j].first) internal = true;
        if (!internal && destination != at)
        {
            if (outside != PY_NO_INDEX && outside != destination) return 0;
            outside = destination;
        }
        tests[i].invert_none = (p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
            && p->target == at;
        bool taken_true = p->id == OP(POP_JUMP_IF_TRUE) || tests[i].invert_none;
        uint32_t next = tests[i].test + 1;
        if (next == stub) next = loop->header;
        tests[i].yes = taken_true ? destination : next;
        tests[i].no = taken_true ? next : destination;
        if (last_not && i == count - 1) tests[i].yes = next, tests[i].no = destination; /* K53 */
        reduced[i] = tests[i];
    }
    if (outside == PY_NO_INDEX || (outside <= at && !(latch && outside == loop->header))) return 0;
    if (!latch && tests[0].no == outside && !terminal_pair314
        && !(c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && c->release314 && c->release314->decision_loop)) return 0;
    if (latch && outside != loop->header) return 0;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP)) continue;
        if (stub != PY_NO_INDEX && ops[j].target == stub)
        {
            bool known = false;
            for (unsigned i = 0; i < count; ++i) if (j == tests[i].test) known = true;
            if (!known) return 0;
        }
        for (unsigned i = 1; i < count; ++i)
            if (ops[j].target >= tests[i].first && ops[j].target <= tests[i].test)
            {
                bool known = false;
                for (unsigned k = 0; k < i; ++k)
                    if (j == tests[k].test && ops[j].target == tests[i].first) known = true;
                if (!known) return 0;
            }
    }
    nodes = remaining = count;
    while (remaining > 1)
    {
        bool progress = false;
        for (unsigned i = remaining - 1; i > 0; --i)
        {
            branch_test *a = reduced + i - 1, *b = reduced + i;
            const char *text = NULL;
            unsigned incoming = 0;
            if (!s->work) return -1;
            --s->work;
            for (unsigned j = 0; j < remaining; ++j)
                incoming += (reduced[j].yes == b->first) + (reduced[j].no == b->first);
            if (incoming != 1) continue;
            bool negate = false;
            if (a->yes == b->first && a->no == b->no) text = "and";
            else if (a->no == b->first && a->yes == b->yes) text = "or";
            /* K48: a negated left operand swaps its exits. */
            /* K84: and the 3.7-3.9 jump compiler. */
            else if ((k48_negations(s, c, tests, count, a->tree) || py_k84_jump_not(c, a->tree < count ? tests[a->tree].test : 0,
                         a->tree < count, a->tree < count && tests[a->tree].invert_none)
                    || (k87_span && py_k87_jump_not(c, a->tree < count ? tests[a->tree].test : 0, /* K87 */
                         a->tree < count, a->tree < count && tests[a->tree].invert_none))) && a->no == b->first && a->yes == b->no) text = "and", negate = true;
            else if ((k48_negations(s, c, tests, count, a->tree) || py_k84_jump_not(c, a->tree < count ? tests[a->tree].test : 0,
                         a->tree < count, a->tree < count && tests[a->tree].invert_none)
                    || (k87_span && py_k87_jump_not(c, a->tree < count ? tests[a->tree].test : 0, /* K87 */
                         a->tree < count, a->tree < count && tests[a->tree].invert_none))) && a->yes == b->first && a->no == b->yes) text = "or", negate = true;
            if (!text) continue;
            trees[nodes] = (branch_tree){a->tree, b->tree, text, negate};
            a->tree = nodes++;
            a->yes = b->yes; a->no = b->no;
            for (unsigned j = i; j + 1 < remaining; ++j) reduced[j] = reduced[j + 1];
            --remaining; progress = true; break;
        }
        if (!progress) return 0;
    }
    if (inverted_tail)
    {
        if (reduced[0].yes != outside || reduced[0].no != at) return 0;
    }
    else if (reduced[0].yes != at || reduced[0].no != outside) return 0;
    values[0] = predicate(s, ops + pc, *value, tests[0].invert_none);
    if (!values[0]) return -1;
    for (unsigned i = 1; i < count; ++i)
    {
        py_code part = *c;
        py_expr **stack = py_items(s, PY_MAX_STACK);
        size_t top = 0;
        part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
        if (!stack || !py_recover_range(s, &part, index, tests[i].first, tests[i].test,
                stack, &top, loop, depth + 1) || part.first || top != 1) return -1;
        values[i] = predicate(s, ops + tests[i].test, stack[0], tests[i].invert_none);
        if (!values[i]) return -1;
        if (last_not && i == count - 1) /* K53 */
        {
            py_expr *negated = py_new_expr(s, PE_UNARY);
            if (!negated) return -1;
            negated->a = values[i]; negated->text = "not "; negated->first_op = values[i]->first_op;
            values[i] = negated;
        }
    }
    for (unsigned i = count; i < nodes; ++i)
    {
        py_expr *e = py_new_expr(s, PE_BOOL);
        if (!e) return -1;
        e->a = values[trees[i].left]; e->b = values[trees[i].right]; e->text = trees[i].text;
        if (trees[i].negate)
        {
            py_expr *negated = py_new_expr(s, PE_UNARY);
            if (!negated) return -1;
            negated->a = e->a; negated->text = "not "; negated->first_op = e->a->first_op;
            e->a = negated;
        }
        e->first_op = e->a->first_op; values[i] = e;
    }
    *value = values[reduced[0].tree];
    if (inverted_tail)
    {
        py_expr *negated = py_new_expr(s, PE_UNARY);
        if (!negated) return -1;
        negated->a = *value; negated->text = "not "; negated->first_op = (*value)->first_op;
        *value = negated;
    }
    for (unsigned i = 1; i < count; ++i) c->owners[tests[i].test] = (*value)->identity;
    *body = at; *target = outside;
    if (false_latch) *false_latch = stub;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10)) c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    return 1;
}
int py_branches_condition(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    uint32_t *body, uint32_t *target, py_expr **value, py_loop *loop, unsigned depth)
{
    int result = condition(s, c, index, pc, end, body, target, value, loop, depth, false, NULL, false);
    if (!result) result = condition(s, c, index, pc, end, body, target, value, loop, depth, false, NULL, true);
    return result;
}
int py_branches_loop_if(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *value, py_loop *loop, unsigned depth)
{
    /* K48: a 3.10-3.13 generator-expression filter is the same loop-body if. */
    if (!loop || loop->form != 1 || (c->genexpr && (c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
            || c->view.mode > XXBYTE_PYTHON_MODE(3, 13))) || end > c->norm.count
        || loop->latch + 1 != end || pc + 1 >= loop->latch || c->norm.ops[end - 1].target != loop->header
        || (c->norm.ops[end - 1].flags & (PY_JUMP | PY_COND)) != PY_JUMP) return 0;
    /* A legacy nested while can thread its false exit through the outer
     * for latch. Its own backedge requires a while, not a trailing filter. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && !c->exception_count && value && value->first_op < c->norm.count && loop_header(c, value->first_op))
    {
        if (c->norm.ops[pc].target == loop->header) py_legacy_test_lines_mark(c);
        return 0;
    }
    uint32_t body = pc + 1, target = 0, stub = PY_NO_INDEX;
    int reduced = condition(s, c, index, pc, end, &body, &target, &value, loop, depth, true, &stub, false);
    if (!reduced) reduced = condition(s, c, index, pc, end, &body, &target, &value, loop, depth, true, &stub, true);
    if (reduced <= 0) return reduced;
    if (target != loop->header || body >= end - 1) return -1;
    py_code part = *c;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
    uint32_t body_end = c->exception_count ? end : end - 1;
    if (!stack || !py_recover_range(s, &part, index, body, body_end, stack, &top, loop, depth + 1)
        || top || !part.first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, value, NULL);
    if (!st) return -1;
    st->body = part.first;
    bool guard = stub != PY_NO_INDEX && c->norm.ops[pc].id == OP(POP_JUMP_IF_FALSE)
        && c->norm.ops[pc].target == stub && value->kind == PE_BOOL;
    if (guard)
    {
        /* A shared false latch after a compound negative continue guard is
         * threaded differently from a positive final if by modern compilers.
         * Keep one negated Boolean test and the explicit continue. */
        py_expr *negative = py_new_expr(s, PE_UNARY);
        py_code skip = *c;
        skip.first = skip.last = NULL;
        if (!negative || !py_add_stmt(s, &skip, PS_CONTINUE, NULL, NULL)) return -1;
        negative->a = value; negative->text = "not "; negative->first_op = value->first_op;
        st->a = negative; st->body = skip.first; st->next = part.first; c->last = part.last;
    }
    if (stub != PY_NO_INDEX)
    {
        c->owners[stub] = st->identity;
        c->edges[stub] = (py_edge_annotation){guard ? PY_EDGE_CONTINUE : PY_EDGE_LATCH, loop->header, st->identity};
    }
    c->owners[end - 1] = st->identity;
    c->edges[end - 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    return 1;
}
