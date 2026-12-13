/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_control.h"
#include "xxdecompiler_python_k99.h" /* K99 */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_tests.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define CONTROL_CAP 64u

bool py_legacy_control_ready(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
        && !c->exception_count && !c->norm.generator;
}
static bool raw_jump(const py_op *p, uint32_t pc)
{
    return (p->raw.id == OP(JUMP_FORWARD) && p->target > pc)
        || (p->raw.id == OP(JUMP_ABSOLUTE) && p->target <= pc);
}
static bool raw_compare(const py_code *c, const py_op *p)
{
    if (p->raw.id == OP(COMPARE_OP)) return p->raw_arg <= (c->view.mode == XXBYTE_PYTHON_MODE(3, 9) ? 5u : 9u);
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 9) && p->raw_arg <= 1u
        && (p->raw.id == OP(IS_OP) || p->raw.id == OP(CONTAINS_OP));
}
/* The old conditional-expression compiler retains false literal tests, while
 * true literal tests are removed. Statement-test folding is different. */
static bool false_constant(py_source *s, const py_code *c, const py_expr *e)
{
    xxbyte_python_object_desc d;
    if (!s->work || !e || e->kind != PE_CONST) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return false;
    switch (d.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_FALSE:
        return true;
    case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG:
        return (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && !d.int64_value;
    case XXBYTE_PYTHON_OBJECT_FLOAT: case XXBYTE_PYTHON_OBJECT_FLOAT_TEXT:
        return (d.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && d.real == 0.0
            && (c->view.mode != XXBYTE_PYTHON_MODE(3, 6) || !(d.real_bits >> 63));
    case XXBYTE_PYTHON_OBJECT_BYTES: case XXBYTE_PYTHON_OBJECT_STR:
        return !d.count;
    case XXBYTE_PYTHON_OBJECT_TUPLE:
        return c->view.mode >= XXBYTE_PYTHON_MODE(3, 7) && !d.count;
    default:
        return false;
    }
}
/* Prove inequality, never infer it from an unsupported constant kind or a
 * resource limit. Code constants are deliberately unknown here: ignoring
 * their source lines can make otherwise distinct children merge. */
static bool different_value(py_source *s, xxbyte_python_object a, xxbyte_python_object b, unsigned depth)
{
    xxbyte_python_object_desc x, y;
    if (a == b || depth >= 32 || !s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK) return false;
    bool xi = x.kind == XXBYTE_PYTHON_OBJECT_INT || x.kind == XXBYTE_PYTHON_OBJECT_LONG;
    bool yi = y.kind == XXBYTE_PYTHON_OBJECT_INT || y.kind == XXBYTE_PYTHON_OBJECT_LONG;
    bool xf = x.kind == XXBYTE_PYTHON_OBJECT_FLOAT || x.kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT;
    bool yf = y.kind == XXBYTE_PYTHON_OBJECT_FLOAT || y.kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT;
    bool xc = x.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || x.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT;
    bool yc = y.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || y.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT;
    if (xi || yi) return xi != yi || ((x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && x.int64_value != y.int64_value);
    if (xf || yf) return xf != yf || ((x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && x.real_bits != y.real_bits);
    if (xc || yc) return xc != yc || ((x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT)
        && (x.real_bits != y.real_bits || x.imag_bits != y.imag_bits));
    if (x.kind != y.kind) return true;
    switch (x.kind)
    {
    case XXBYTE_PYTHON_OBJECT_STR:
    {
        if (x.count > 4096 || y.count > 4096) return false;
        const char *p = py_text(s, a, false), *q = py_text(s, b, false);
        return p && q && strcmp(p, q) != 0;
    }
    case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        const uint8_t *p, *q;
        if (x.count != y.count) return true;
        if (!x.count || x.count > 4096) return false;
        return xxbyte_python_string_bytes(s->file, a, 0, x.count, &p) == XXBYTE_STATUS_OK
            && xxbyte_python_string_bytes(s->file, b, 0, y.count, &q) == XXBYTE_STATUS_OK && memcmp(p, q, x.count) != 0;
    }
    case XXBYTE_PYTHON_OBJECT_TUPLE:
        if (x.count != y.count) return true;
        if (x.count > 128) return false;
        for (uint32_t i = 0; i < x.count; ++i)
        {
            xxbyte_python_object p, q;
            if (!s->work) return false;
            --s->work;
            if (xxbyte_python_object_child(s->file, a, i, &p) != XXBYTE_STATUS_OK
                || xxbyte_python_object_child(s->file, b, i, &q) != XXBYTE_STATUS_OK) return false;
            if (different_value(s, p, q, depth + 1)) return true;
        }
        return false;
    case XXBYTE_PYTHON_OBJECT_FROZENSET:
        return false; /* Order and repeated marshal entries need a set proof. */
    default:
        return false;
    }
}
static bool different_code(py_source *s, const py_code *a, const py_code *b)
{
    if (!a->norm.ops || !b->norm.ops || !a->norm.count || !b->norm.count) return false;
    if (a->view.metadata.argcount != b->view.metadata.argcount
        || a->view.metadata.posonlyargcount != b->view.metadata.posonlyargcount
        || a->view.metadata.kwonlyargcount != b->view.metadata.kwonlyargcount || a->norm.count != b->norm.count) return true;
    for (size_t i = 0; i < a->norm.count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *x = a->norm.ops + i, *y = b->norm.ops + i;
        if (x->id != y->id) return true;
        if (x->flags & PY_JUMP) { if (x->target != y->target) return true; }
        else if (x->arg != y->arg) return true;
    }
    const unsigned fields[] = {XXBYTE_PYTHON_CODE_CONSTS, XXBYTE_PYTHON_CODE_NAMES, XXBYTE_PYTHON_CODE_VARNAMES,
        XXBYTE_PYTHON_CODE_CELLVARS, XXBYTE_PYTHON_CODE_FREEVARS};
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i)
        if (different_value(s, a->view.members[fields[i]], b->view.members[fields[i]], 0)) return true;
    return false;
}
static bool lambda_siblings(py_source *s, const py_code *c)
{
    size_t available = s->work, cap = available < 65536u ? available : 65536u, count = 0;
    bool ok = true;
    s->work = cap;
    const py_code *parent = s->codes + c->parent;
    for (size_t at = parent->detached_first; at < s->count; at = s->codes[at].detached_next)
    {
        if (!s->work || ++count > s->count) { ok = false; break; }
        --s->work;
        const py_code *other = s->codes + at;
        if (other->view.object == c->view.object) continue;
        const char *name = py_text(s, other->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!name) { ok = false; break; }
        if (strcmp(name, "<lambda>")) continue;
        if (!different_code(s, c, other)) { ok = false; break; }
    }
    bool limited = !s->work || s->arena.status != XXDECOMPILER_OK;
    s->work = available - (cap - s->work);
    if (!ok || limited) py_reason(c->result, NULL, limited ? "legacy conditional lambda sibling identity proof work/allocation limit"
        : "legacy conditional lambda siblings require a separate source-line identity proof");
    return ok && !limited;
}
bool py_legacy_control_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool reached = false, cycle = false;
    if (!py_legacy_control_ready(c) || first >= end || end > c->norm.count || join >= c->norm.count
        || !c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS || !c->block_at || !c->block_first
        || !c->dominators || !c->loops) return false;
    queue[tail++] = c->block_at[first];
    seen[queue[0]] = 1;
    while (head < tail)
    {
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!s->work || !next || next > end) return false;
        --s->work;
        /* Every internal block belongs to this branch entry. Natural loops
         * alone do not rule out a forward entry from outside the suite. */
        if (!c->dominators[(size_t)block * c->block_count + c->block_at[first]]) return false;
        const py_op *p = c->norm.ops + next - 1;
        if (p->flags & PY_STOP)
        {
            if (p->id != OP(RETURN_VALUE) && p->id != OP(RAISE_VARARGS)) return false;
            continue;
        }
        uint32_t edges[2] = {next, PY_NO_INDEX};
        if (p->flags & PY_JUMP)
        {
            if (!(p->flags & PY_COND) && !raw_jump(p, next - 1)
                && p->raw.id != OP(BREAK_LOOP)) return false;
            edges[0] = p->target;
            if (p->flags & PY_COND) edges[1] = next;
        }
        for (unsigned i = 0; i < 2; ++i)
        {
            uint32_t to = edges[i];
            if (to == PY_NO_INDEX) continue;
            if (to == join) { reached = true; continue; }
            if (to < first || to >= end) return false;
            uint32_t dest = c->block_at[to];
            if (to < next)
            {
                if (!c->dominators[(size_t)block * c->block_count + dest]
                    || !c->loops[(size_t)dest * c->block_count + block]) return false;
                cycle = true;
            }
            if (!seen[dest])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[dest] = 1; queue[tail++] = dest;
            }
        }
    }
    if (!reached || !cycle) return false;
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    return true;
}
int py_legacy_control_tail(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    const py_op *ops = c->norm.ops;
    if (!py_legacy_control_ready(c) || loop || depth >= CONTROL_CAP || *top != 1 || c->first
        || c->expression_base || c->class_body || !(c->view.metadata.flags & 1u) || c->parent >= s->count
        || pc >= end || end != c->norm.count
        || (ops[pc].raw.id != OP(POP_JUMP_IF_FALSE) && ops[pc].raw.id != OP(POP_JUMP_IF_TRUE))) return 0;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name || strcmp(name, "<lambda>")) return 0;
    uint32_t target = ops[pc].target;
    if (target <= pc + 2 || target + 1 >= end || ops[target - 1].raw.id != OP(RETURN_VALUE)
        || ops[end - 1].raw.id != OP(RETURN_VALUE)) return 0;
    if (!py_legacy_test_operand(s, c, stack[0])
        && !(ops[pc].raw.id == OP(POP_JUMP_IF_FALSE) && false_constant(s, c, stack[0])))
    {
        py_reason(c->result, ops + pc, "legacy conditional lambda test has no constant/context folding proof");
        return -1;
    }
    /* A lambda prints on one physical line. A 255-byte address delta would
     * disable the old peephole pass that copied the terminal return. */
    if (ops[end - 1].offset < ops[0].offset || ops[end - 1].offset - ops[0].offset >= 253u)
    {
        py_reason(c->result, ops + pc, "legacy conditional lambda exceeds its one-line bytecode proof");
        return -1;
    }
    /* No hidden return, alternate entry or expression-level control transfer.
     * Nested decisions need a separate value-region contract. */
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (j != pc && (ops[j].flags & (PY_JUMP | PY_SETUP | PY_GEN_SKIP | PY_LEGACY_DEAD))) return 0;
        if (j != target - 1 && j != end - 1 && (ops[j].flags & PY_STOP)) return 0;
    }
    if (!lambda_siblings(s, c)) return -1;
    py_expr *test = stack[0];
    if (ops[pc].raw.id == OP(POP_JUMP_IF_TRUE))
    {
        if (test->kind == PE_COMPARE && test->text && (!strcmp(test->text, "is") || !strcmp(test->text, "is not")
            || !strcmp(test->text, "in") || !strcmp(test->text, "not in")))
        {
            py_reason(c->result, ops + pc, "legacy conditional lambda inverted identity/membership test has no opcode spelling");
            return -1;
        }
        py_expr *negated = py_new_expr(s, PE_UNARY);
        if (!negated) return -1;
        negated->a = test; negated->text = "not "; negated->first_op = test->first_op;
        test = negated;
    }
    py_expr **values = py_items(s, PY_MAX_STACK), *arms[2];
    if (!values) return -1;
    for (unsigned k = 0; k < 2; ++k)
    {
        py_code part = *c;
        part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
        size_t vt = 0;
        if (!py_recover_range(s, &part, index, k ? target : pc + 1, k ? end - 1 : target - 1,
                values, &vt, NULL, depth + 1) || part.first || vt != 1) return -1;
        arms[k] = values[0];
    }
    py_expr *value = py_new_expr(s, PE_CONDITIONAL);
    if (!value) return -1;
    value->a = test; value->b = arms[0]; value->c = arms[1]; value->first_op = test->first_op;
    c->owners[pc] = c->owners[target - 1] = c->owners[end - 1] = value->identity;
    c->seen_return = true; c->return_value = value;
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    *top = 0; *after = end;
    return 1;
}
int py_legacy_control_chain(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_expr **value, uint32_t *body, uint32_t *target, py_loop *loop, unsigned depth)
{
    const py_op *ops = c->norm.ops;
    if (!py_legacy_control_ready(c) || c->view.mode == XXBYTE_PYTHON_MODE(3, 6) || depth >= CONTROL_CAP
        || *top != 1 || pc < 3 || pc >= end || end > c->norm.count || ops[pc].raw.id != OP(POP_JUMP_IF_FALSE)
        || !*value || (*value)->kind != PE_COMPARE || stack[0] != (*value)->b
        || (*value)->first_op == PY_NO_INDEX || !raw_compare(c, ops + pc - 1)
        || ops[pc - 2].raw.id != OP(ROT_THREE) || ops[pc - 3].raw.id != OP(DUP_TOP)) return 0;
    uint32_t cleanup = ops[pc].target, first = (*value)->first_op;
    if (first > pc || cleanup <= pc + 2 || cleanup + 1 >= end || ops[cleanup].raw.id != OP(POP_TOP)) return 0;
    uint32_t tests[CONTROL_CAP], starts[CONTROL_CAP], at = pc + 1, final = PY_NO_INDEX;
    unsigned count = 0;
    while (at < cleanup && count < CONTROL_CAP - 1)
    {
        uint32_t next = at;
        while (next < cleanup && !(ops[next].flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP)))
        {
            if (!s->work) return -1;
            --s->work; ++next;
        }
        if (next == cleanup || next == at || !raw_compare(c, ops + next - 1)) return 0;
        starts[count] = at; tests[count++] = next;
        if (ops[next].raw.id == OP(POP_JUMP_IF_TRUE)) { final = next; break; }
        if (ops[next].raw.id != OP(POP_JUMP_IF_FALSE) || ops[next].target != cleanup || next < 3
            || ops[next - 2].raw.id != OP(ROT_THREE) || ops[next - 3].raw.id != OP(DUP_TOP)) return 0;
        at = next + 1;
    }
    if (final == PY_NO_INDEX || final + 2 != cleanup || ((ops[final + 1].raw.id != OP(JUMP_FORWARD)
        || ops[final + 1].target != cleanup + 1) && !py_k99_chain_skip(c, final + 1, cleanup + 1))) return 0; /* K99 */
    if (loop && ops[final].target == loop->latch && loop->latch < c->norm.count
        && ops[loop->latch].raw.id == OP(JUMP_ABSOLUTE) && ops[loop->latch].target == loop->header)
    {
        py_reason(c->result, ops + final, "legacy chain edge retains an unthreaded loop latch");
        return -1;
    }
    /* A terminal negated chain in a for suite can thread its successful
     * comparison directly to FOR_ITER. The owned latch still ends the body. */
    bool latch_join = loop && loop->form == 1 && loop->header < pc && ops[loop->header].raw.id == OP(FOR_ITER)
        && ops[final].target == loop->header && loop->latch == end - 1
        && end <= c->norm.count && ops[end - 1].raw.id == OP(JUMP_ABSOLUTE) && ops[end - 1].target == loop->header;
    bool threaded = !latch_join && py_k99_chain_thread(s, c, ops[final].target, end) != PY_NO_INDEX; /* K99 */
    if (!latch_join && !threaded && (ops[final].target <= cleanup + 1 || ops[final].target > end)) return 0;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & (PY_JUMP | PY_SETUP)) || ops[j].target <= first || ops[j].target > cleanup) continue;
        bool known = j == pc && ops[j].target == cleanup;
        for (unsigned k = 0; k + 1 < count; ++k) known |= j == tests[k] && ops[j].target == cleanup;
        if (!known) return 0;
    }
    py_expr *chain = py_new_expr(s, PE_COMPARE_CHAIN), *negated = py_new_expr(s, PE_UNARY);
    py_expr **values = py_items(s, PY_MAX_STACK);
    if (!chain || !negated || !values || !(chain->items = py_items(s, count + 1))) return -1;
    chain->items[chain->count++] = *value; chain->first_op = first;
    values[0] = stack[0]; size_t vt = 1;
    for (unsigned k = 0; k < count; ++k)
    {
        py_code part = *c;
        part.first = part.last = NULL; part.seen_return = false; part.return_value = NULL;
        py_expr *middle = values[0];
        if (!py_recover_range(s, &part, index, starts[k], tests[k], values, &vt, loop, depth + 1)
            || part.first || !vt || values[vt - 1]->kind != PE_COMPARE || values[vt - 1]->a != middle) return -1;
        py_expr *comparison = values[--vt];
        chain->items[chain->count++] = comparison;
        if (k + 1 == count) { if (vt) return -1; }
        else if (vt != 1 || values[0] != comparison->b) return -1;
    }
    negated->a = chain; negated->text = "not "; negated->first_op = first;
    for (unsigned k = 0; k < count; ++k) c->owners[tests[k]] = negated->identity;
    c->owners[final + 1] = c->owners[cleanup] = negated->identity;
    c->norm.ops[0].flags |= PY_LEGACY_RECOVERED;
    py_legacy_test_lines_mark(c);
    *top = 0; *value = negated; *body = cleanup + 1; *target = latch_join ? end - 1 : threaded ? end : ops[final].target; /* K99 */
    return 1;
}
