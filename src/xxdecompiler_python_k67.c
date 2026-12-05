/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k67.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_protected_flow.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_k42.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

bool py_k67_while_candidate(const py_code *c)
{
    return c && c->exceptions && c->norm.ops && c->norm.count
        && c->exception_count && c->exception_count <= 1024 && !c->norm.generator
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13)
        && c->norm.count <= 32768 && c->block_count && c->block_count <= XDC_GRAPH_MAX_BLOCKS
        && c->block_at && c->block_first && c->dominators && c->loops;
}
static const py_exception *transfer(const py_code *c, uint32_t pc)
{
    for (size_t i = 0; i < c->exception_count; ++i)
        if (c->exceptions[i].first <= pc && pc < c->exceptions[i].end) return c->exceptions + i;
    return NULL;
}
static bool protected_copy(py_source *s, const py_code *c, uint32_t first, uint32_t end,
    const py_exception *expected)
{
    for (uint32_t j = first; j < end; ++j)
    {
        const py_op *p = c->norm.ops + j;
        const py_exception *entry = NULL;
        if (p->flags & (PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP) || (c->exc_skip && c->exc_skip[j])
            || p->id == OP(POP_BLOCK) || p->id == OP(POP_EXCEPT) || p->id == OP(PUSH_EXC_INFO)) return false;
        for (size_t i = 0; i < c->exception_count; ++i)
        {
            if (!s->work) return false;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (e->target >= first && e->target < end) return false;
            if (e->first <= j && j < e->end)
            {
                if (entry) return false;
                entry = e;
            }
        }
        if (!entry && expected)
        {
            /* Only the shared release-specific non-raising gap proof may
             * bridge a fragmented table, never an uncovered evaluation. */
            if (!py_protected_flow_internal(s, c, expected, j)) return false;
        }
        else if ((entry == NULL) != (expected == NULL) || (entry
                && (entry->target != expected->target || entry->depth != expected->depth
                    || entry->lasti != expected->lasti || entry->handler_items != expected->handler_items))) return false;
    }
    return true;
}
bool py_k67_while_protection(py_source *s, py_code *c, uint32_t first,
    uint32_t body, uint32_t tail, uint32_t latch)
{
    if (!s || !py_k67_while_candidate(c) || first >= body || body > tail || tail > latch
        || latch >= c->norm.count || !py_input_proof(s, c)) return false;
    if (s->work < 2 * c->exception_count) return false;
    s->work -= 2 * c->exception_count;
    const py_exception *a = transfer(c, first), *b = transfer(c, tail);
    if ((a == NULL) != (b == NULL) || (a && (a->target != b->target || a->depth != b->depth
            || a->lasti != b->lasti || a->handler_items != b->handler_items))) return false;
    if (!protected_copy(s, c, first, body, a) || !protected_copy(s, c, tail, latch + 1, b)) return false;
    /* A source break can make the compiler copy a short frame-leaving
     * continuation into a handler. The cloned-condition proof supplies no
     * provenance for such an unthreaded exit. Keep it outside this path. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        /* Cold handlers can follow the entire ordinary loop physically.
         * Their jump to this loop's false exit needs the same copy proof. */
        if ((j < body || j >= tail) && p->target != latch + 1) continue;
        if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP || p->target <= latch
            || p->target >= c->norm.count) continue;
        for (uint32_t at = p->target; at < c->norm.count && at - p->target < 16; ++at)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *q = c->norm.ops + at;
            if (q->flags & PY_JUMP) break;
            if (q->id == OP(RETURN_VALUE) || q->id == OP(RAISE_VARARGS) || q->id == OP(RERAISE))
            {
                py_reason(c->result, p, "protected while exit has no terminal-copy provenance");
                return false;
            }
            if (q->flags & (PY_STOP | PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP)) break;
        }
    }
    /* A last `not identity/member` would be folded into another comparison
     * opcode by the source optimizer. Keep that history outside this proof. */
    for (uint32_t j = first; j < body; ++j)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if ((p->flags & PY_COND) && !py_proof_test(c, j)) return false;
        if (j + 1 == body && p->id == OP(POP_JUMP_IF_TRUE) && j
            && (p[-1].id == OP(IS_OP) || p[-1].id == OP(CONTAINS_OP))) return false;
    }
    return true;
}

static bool positive_test(const py_code *c, uint32_t pc)
{
    const py_op *p = c->norm.ops + pc;
    uint32_t raw = c->view.mode == XXBYTE_PYTHON_MODE(3, 11)
        ? OP(POP_JUMP_FORWARD_IF_TRUE) : OP(POP_JUMP_IF_TRUE);
    return p->id == OP(POP_JUMP_IF_TRUE) && p->raw.id == raw
        && p->flags == (PY_JUMP | PY_POP | PY_COND) && py_proof_test(c, pc);
}
bool py_k67_pair(const py_code *c, uint32_t pc, const py_expr *value)
{
    return py_k67_while_candidate(c) && pc < c->norm.count && value
        && value->first_op < pc && value->kind != PE_CONST
        && !(value->kind == PE_NAME && (value->flags & 1u)) && positive_test(c, pc);
}
bool py_k67_decision(py_source *s, py_code *c, uint32_t first, uint32_t end)
{
    if (!s || !py_k67_while_candidate(c) || first >= end || end > c->norm.count || end - first > 512
        || !py_input_proof(s, c) || s->work < c->exception_count) return false;
    s->work -= c->exception_count;
    return protected_copy(s, c, first, end, transfer(c, first));
}
bool py_k67_forward_join(py_source *s, py_code *c, uint32_t first, uint32_t end, uint32_t join)
{
    if (!s || !py_k67_while_candidate(c) || first >= join || join >= end || end > c->norm.count
        || !(c->norm.ops[first].flags & PY_COND) || !py_input_proof(s, c)) return false;
    const py_op *ops = c->norm.ops;
    /* No outside ordinary edge can lend the conditional an interior entry.
     * The forward join itself may be shared by surrounding source suites. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return false;
        --s->work;
        if ((j < first || j >= join) && (ops[j].flags & PY_JUMP) && !(ops[j].flags & PY_SETUP)
            && ops[j].target > first && ops[j].target < join) return false;
    }
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 1;
    queue[0] = c->block_at[first]; seen[queue[0]] = 1;
    bool reached = false;
    while (head < tail)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!next || next > c->norm.count) return false;
        if (c->block_first[block] <= join && join < next) { reached = true; continue; }
        const py_op *p = ops + next - 1;
        if (p->flags & PY_STOP) return false;
        uint32_t successors[2] = {next, PY_NO_INDEX};
        if ((p->flags & PY_JUMP) && !(p->flags & PY_SETUP))
        {
            if (p->id == OP(JUMP_BACKWARD_NO_INTERRUPT)) return false;
            successors[0] = p->target;
            if (p->flags & PY_COND) successors[1] = next;
        }
        for (unsigned i = 0; i < 2; ++i)
        {
            uint32_t target = successors[i];
            if (target == PY_NO_INDEX) continue;
            if (target == join) { reached = true; continue; }
            if (target < next || target < first || target >= join) return false;
            uint32_t destination = c->block_at[target];
            if (!seen[destination])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[destination] = 1; queue[tail++] = destination;
            }
        }
    }
    return reached;
}
static bool operand(const py_op *p)
{
    if (p->flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_EXPR | PY_GEN_SKIP)) return false;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK): case OP(LOAD_DEREF):
    case OP(LOAD_GLOBAL): case OP(LOAD_NAME): case OP(LOAD_ATTR): case OP(LOAD_METHOD):
    case OP(PUSH_NULL): case OP(PRECALL): case OP(CALL): case OP(CALL_KW):
    case OP(CALL_FUNCTION): case OP(CALL_METHOD): case OP(CALL_FUNCTION_KW): case OP(KW_NAMES):
    case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(TO_BOOL): case OP(COMPARE_OP):
    case OP(IS_OP): case OP(CONTAINS_OP): case OP(UNARY_NEGATIVE): case OP(UNARY_POSITIVE):
    case OP(UNARY_INVERT): case OP(BUILD_TUPLE):
        return true;
    default: return false;
    }
}
/* 3.14 comparisons carry a boolean-conversion bit before pop decisions that
 * no 3.14 admission checks on this path; a set bit would be silently
 * respelled. Releases 3.10-3.13 are covered by the R4 decision proof. */
int py_k67_terminal_or(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr *value, py_loop *loop, unsigned depth)
{
    enum { CAP = 64 };
    if (!s || !c || !loop || loop->form != 1 || depth >= 64 || !pc || pc >= end || end - pc <= 3
        || end > c->norm.count || c->exception_count || c->norm.generator
        || (c->view.metadata.flags & 3u) != 3u || c->class_body || c->type_scope || c->type_class
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || index >= s->count || !value || value->kind != PE_COMPARE || !value->text
        || value->first_op >= pc || !positive_test(c, pc)) return 0;
    const py_op *ops = c->norm.ops, *producer = ops + pc - 1;
    const char *text = producer->id == OP(IS_OP) ? (producer->arg ? "is not" : "is")
        : producer->id == OP(CONTAINS_OP) ? (producer->arg ? "not in" : "in") : NULL;
    if (!text || strcmp(text, value->text) || producer->arg > 1 || producer->raw.id != producer->id
        || producer->raw_arg != producer->arg) return 0;
    uint32_t body = ops[pc].target;
    uint32_t backward = c->view.mode == XXBYTE_PYTHON_MODE(3, 10) ? OP(JUMP_ABSOLUTE) : OP(JUMP_BACKWARD);
    if (body <= pc + 3 || body >= end || loop->latch + 1 != end || loop->header >= pc
        || ops[body - 1].id != backward
        || ops[body - 1].raw.id != ops[body - 1].id || ops[body - 1].flags != PY_JUMP
        || ops[body - 1].target != loop->header) return 0;
    uint32_t starts[CAP], tests[CAP];
    unsigned count = 1;
    starts[0] = value->first_op; tests[0] = pc;
    uint32_t at = pc + 1;
    while (at < body - 1 && count < CAP)
    {
        uint32_t test = at;
        while (test < body - 1 && operand(ops + test))
        {
            if (!s->work) return -1;
            --s->work; ++test;
        }
        if (test == at || test >= body - 1 || !positive_test(c, test) || ops[test].target != body) return 0;
        starts[count] = at; tests[count++] = test; at = test + 1;
    }
    if (count < 2 || at != body - 1 || !py_input_proof(s, c)) return 0;
    /* No branch may enter an operand, the false latch or the true suite
     * except the tested disjunction's own edges. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP) || ops[j].target <= pc || ops[j].target >= end) continue;
        bool known = j >= body && j < end;
        for (unsigned k = 0; k < count; ++k) known |= j == tests[k] && ops[j].target == body;
        if (!known) return 0;
    }
    int terminal = py_k42_terminal_suite(s, c, body, end, loop);
    if (terminal <= 0) return terminal;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    py_code *part = py_part_code(s, c);
    if (!stack || !part) return -1;
    for (unsigned k = 1; k < count; ++k)
    {
        size_t top = 0;
        if (!py_recover_range(s, part, index, starts[k], tests[k], stack, &top, loop, depth + 1)
            || part->first || top != 1) return -1;
        py_expr *combined = py_new_expr(s, PE_BOOL);
        if (!combined) return -1;
        combined->a = value; combined->b = stack[0]; combined->text = "or";
        combined->first_op = value->first_op; value = combined;
    }
    size_t top = 0;
    if (!py_recover_range(s, part, index, body, end, stack, &top, loop, depth + 1)
        || top || !part->first) return -1;
    py_stmt *st = py_add_stmt(s, c, PS_IF, value, NULL);
    if (!st) return -1;
    st->body = part->first;
    for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = st->identity;
    c->owners[body - 1] = st->identity;
    c->edges[body - 1] = (py_edge_annotation){PY_EDGE_LATCH, loop->header, st->identity};
    return 1;
}

/* ---- terminal handlers of a function-tail try (3.10-3.13) ----
 * A try that ends the function body can spell its unprotected continuation
 * as an else suite with falling handlers, or after the try with handlers that
 * return. Both reach one implicit "return None" exit, which CPython clones
 * into each handler, so the instructions agree; the name and constant tables
 * do not, because the else suite is compiled before the handlers. When the
 * recovered else spelling fails the table-order proof, try the return
 * spelling, then the same with the continuation's final explicit
 * "return None" dropped (it is the cloned implicit exit), then the else
 * spelling with only that drop. The first spelling that passes the complete
 * table-order proof is kept; every later proof still runs on it. */
static bool k67_plain_last(const py_stmt *st)
{
    return st->kind == PS_EXPR || st->kind == PS_ASSIGN || st->kind == PS_DELETE
        || st->kind == PS_IMPORT || st->kind == PS_ASSERT;
}
bool py_k67_handler_returns(py_source *s, py_code *c)
{
    enum { HANDLERS = 64 };
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !(c->view.metadata.flags & 1u) || c->class_body || c == s->codes + s->root || c->genexpr
        || c->type_scope || c->type_class || c->result->reason[0] || !s->work
        || s->arena.status != XXDECOMPILER_OK || !c->first) return false;
    size_t available = s->work, cap = available / 4 < 262144u ? available / 4 : 262144u;
    if (!cap) return false;
    s->work = cap;
    bool ok = false;
    py_stmt *tr = c->first, *slots[HANDLERS], *lasts[HANDLERS];
    py_handler *falling[HANDLERS];
    unsigned count = 0, handlers = 0;
    xxbyte_python_object none = 0;
    unsigned nones = 0;
    while (tr->next && s->work) { --s->work; tr = tr->next; }
    if (tr->next || tr->kind != PS_TRY || (tr->flags & 2) || !tr->orelse || tr->finalbody || !tr->handlers)
        goto done;
    /* Exactly one None constant: the recovered return names that slot. */
    for (uint32_t i = 0; i < c->view.metadata.const_count; ++i)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) goto done;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto done;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) { none = object; ++nones; }
    }
    if (nones != 1) goto done;
    for (py_handler *h = tr->handlers; h; h = h->next)
    {
        if (++handlers > HANDLERS) goto done;
        py_stmt *last = h->body;
        while (last && last->next)
        {
            if (!s->work) goto done;
            --s->work;
            last = last->next;
        }
        if (last && (last->kind == PS_RETURN || last->kind == PS_RAISE)) continue;
        /* A compound or pass ending has no single fall-through spelling. */
        if (last && (!k67_plain_last(last) && !(last->kind == PS_PASS && last == h->body))) goto done;
        falling[count] = h;
        lasts[count] = last;
        slots[count] = (py_stmt *)xdc_arena_alloc(&s->arena, sizeof(py_stmt));
        py_expr *value = py_constant(s, none);
        if (!slots[count] || !value) goto done;
        memset(slots[count], 0, sizeof(py_stmt));
        slots[count]->kind = PS_RETURN;
        slots[count]->a = value;
        slots[count]->identity = ++s->next_value;
        ++count;
    }
    /* An explicit final None return of the continuation is the cloned
     * implicit exit; the table proof decides whether the source spelled it. */
    py_stmt *rest = tr->orelse, *tail_prev = NULL, *tail = rest;
    while (tail->next)
    {
        if (!s->work) goto done;
        --s->work;
        tail_prev = tail;
        tail = tail->next;
    }
    xxbyte_python_object_desc td;
    bool strip = tail->kind == PS_RETURN && tail->a && tail->a->kind == PE_CONST && tail->a->object == none
        && xxbyte_python_object_info(s->file, tail->a->object, &td) == XXBYTE_STATUS_OK
        && td.kind == XXBYTE_PYTHON_OBJECT_NONE;
    xxdecompiler_unit_code_result saved = *c->result;
    for (unsigned variant = 0; variant < 3 && !ok; ++variant)
    {
        bool move = variant < 2, cut = variant > 0;
        if ((move && !count) || (cut && (!strip || (!move && !tail_prev)))) continue;
        if (!s->work || c->result->reason[0] || s->arena.status != XXDECOMPILER_OK) break;
        if (move)
            for (unsigned i = 0; i < count; ++i)
            {
                if (lasts[i] && lasts[i]->kind != PS_PASS) lasts[i]->next = slots[i];
                else falling[i]->body = slots[i];
            }
        py_stmt *suite = cut && !tail_prev ? NULL : rest;
        if (cut && tail_prev) tail_prev->next = NULL;
        if (move) { tr->orelse = NULL; tr->next = suite; }
        else tr->orelse = suite;
        ok = py_scope_order(s, c) && !c->result->reason[0];
        if (ok) break;
        *c->result = saved;
        tr->next = NULL;
        tr->orelse = rest;
        if (cut && tail_prev) tail_prev->next = tail;
        if (move)
            for (unsigned i = count; i; --i)
            {
                if (lasts[i - 1] && lasts[i - 1]->kind != PS_PASS) lasts[i - 1]->next = NULL;
                else falling[i - 1]->body = lasts[i - 1];
            }
    }
done:
    s->work = available - (cap - s->work);
    return ok;
}
