/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_branches57.h"
#include "xxdecompiler_python_legacy_control.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_k82.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
/* Original ownership, not a protection-cleared private view. A newly recovered
 * parent must not expose structured protected descendants before R1 is merged. */
static bool plain_scope(py_source *s, const py_code *c)
{
    size_t owner = s->count;
    for (size_t i = 0; i < s->count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        if (s->codes[i].view.object == c->view.object) { owner = i; break; }
    }
    if (owner == s->count || s->codes[owner].exception_count || s->codes[owner].norm.generator
        || s->codes[owner].norm.ops != c->norm.ops) return false;
    for (size_t i = 0; i < s->count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        bool related = i == owner;
        size_t at = s->codes[i].parent;
        for (unsigned depth = 0; at < s->count; ++depth)
        {
            if (depth == 64 || !s->work) return false;
            --s->work;
            if (at == owner) { related = true; break; }
            at = s->codes[at].parent;
        }
        if (!related) continue;
        const py_code *scope = s->codes + i;
        if (scope->exception_count || !scope->norm.count || !scope->norm.ops) return false;
        for (size_t pc = 0; pc < scope->norm.count; ++pc)
        {
            if (!s->work) return false;
            --s->work;
            uint32_t id = scope->norm.ops[pc].raw.id;
            if (id == OP(SETUP_EXCEPT) || id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH)
                || id == OP(SETUP_ASYNC_WITH)) return false;
        }
    }
    return true;
}
/* The old compilers leave a relative forward jump for an empty first suite
 * with an else. The source `pass` contributes no opcode in that suite. */
bool py_legacy_empty_arm57(py_source *s, py_code *c, py_code *yes, py_expr *test,
    uint32_t pc, uint32_t body, uint32_t target, uint32_t yes_end, uint32_t join, const py_loop *loop)
{
    if (!py_legacy_control_ready(c) || !py_k82_empty_arm_loop(c, loop, pc, body, join) /* K82 */ || yes->first
        || pc >= c->norm.count || body != pc + 1 || target != body + 1 || yes_end != body
        || join <= target || join >= c->norm.count || c->norm.ops[pc].raw.id != OP(POP_JUMP_IF_FALSE)
        || c->norm.ops[pc].id != OP(POP_JUMP_IF_FALSE) || c->norm.ops[pc].target != target
        || c->norm.ops[body].raw.id != OP(JUMP_FORWARD) || c->norm.ops[body].id != OP(JUMP_FORWARD)
        || c->norm.ops[body].target != join || !py_proof_test(c, pc)
        || !py_legacy_test_operand(s, c, test)) return false;
    const py_op *condition = c->norm.ops + pc, *jump = c->norm.ops + body;
    if (condition->raw.operand_count != 1 || condition->raw.operands[0].type != XXBYTE_OPERAND_BRANCH
        || condition->raw.operands[0].value != c->norm.ops[target].offset
        || jump->raw.operand_count != 1 || jump->raw.operands[0].type != XXBYTE_OPERAND_BRANCH
        || jump->raw.operands[0].value != c->norm.ops[join].offset) return false;
    for (uint32_t i = 0; i < c->norm.count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + i;
        if (p->raw.operand_count && p->raw.operands[0].type == XXBYTE_OPERAND_BRANCH
            && p->raw.operands[0].value == jump->offset) return false;
    }
    size_t available = s->work, cap = available / 8;
    if (cap > 65536u) cap = 65536u;
    if (!cap) return false;
    s->work = cap;
    bool plain = plain_scope(s, c), limited = !s->work;
    s->work = available - (cap - s->work);
    if (!plain || limited)
    {
        py_reason(c->result, c->norm.ops + pc, "legacy empty first suite has an unproven original scope or protected child");
        return false;
    }
    if (!py_add_stmt(s, yes, PS_PASS, NULL, NULL)) return false;
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    return true;
}
