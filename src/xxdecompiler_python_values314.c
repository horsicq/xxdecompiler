/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Retained-value Boolean chains in 3.14. A short-circuit failure enters
 * the shared POP_TOP before the last operand; the opposite last test keeps
 * its operand and skips that discard. No instruction view is rewritten. */
#include "xxdecompiler_python_values314.h"
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define TERMS 32u

bool py314_value_input(py_source *s, py_code *c)
{
    if (!c->release314 || !py314_unprotected_input(s, c) || c->class_body || c->type_scope || c->type_class
        || !(c->view.metadata.flags & 1u) || c->view.metadata.free_count || c->view.metadata.cell_count
        || c->parent >= s->count) return false;
    /* Retain the original flag, checked-read, inline-child and closure
     * constraints. R5 checks inline callee spelling again at publication. */
    uint32_t expected = 3u | (c->view.metadata.flags & (4u | 8u | 0x1fe0000u));
    size_t parent = c->parent;
    if (s->codes[parent].class_body) expected |= 0x8000000u;
    for (unsigned depth = 0; parent < s->count; depth++)
    {
        if (depth == 64 || !s->work) return false;
        --s->work;
        const py_code *p = s->codes + parent;
        if (p->type_scope || p->type_class) return false;
        if (p->view.metadata.flags & 1u) expected |= 16u;
        parent = p->parent;
    }
    xxbyte_python_object first;
    xxbyte_python_object_desc d;
    if (!c->view.metadata.const_count
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &first) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, first, &d) != XXBYTE_STATUS_OK) return false;
    /* 3.14 omits the old implicit None slot. A live slot zero may have
     * any representable type; only CO_HAS_DOCSTRING reserves it as text. */
    if (c->view.metadata.flags & 0x4000000u)
    {
        if (d.kind != XXBYTE_PYTHON_OBJECT_STR) return false;
        expected |= 0x4000000u;
    }
    if (c->view.metadata.flags != expected) return false;
    /* A removed creation instruction must not lend this proof an unused
     * child/helper constant with a different publication contract. */
    if (c->view.metadata.const_count > 32768) return false;
    for (uint32_t j = 0; j < c->view.metadata.const_count; j++)
    {
        xxbyte_python_object object;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
            || d.kind == XXBYTE_PYTHON_OBJECT_CODE) return false;
    }
    for (size_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if (p->id == OP(LOAD_FAST_CHECK) || p->id == OP(MAKE_FUNCTION)
            || p->id == OP(SET_FUNCTION_ATTRIBUTE)) return false;
        if (p->id == OP(TO_BOOL) && (p->raw.id != OP(TO_BOOL) || p->raw_arg)) return false;
    }
    return true;
}
bool py314_inverted_test(py_source *s, py_code *c, uint32_t pc, const py_expr *value)
{
    if (!pc || pc >= c->norm.count || !value || value->kind != PE_COMPARE || !value->text
        || c->norm.ops[pc].id != OP(POP_JUMP_IF_TRUE)) return false;
    const py_op *p = c->norm.ops + pc - 1;
    if (p->arg > 1 || p->raw_arg != p->arg || p->raw.id != p->id) return false;
    const char *text = p->id == OP(IS_OP) ? (p->arg ? "is not" : "is")
        : p->id == OP(CONTAINS_OP) ? (p->arg ? "not in" : "in") : NULL;
    return text && !strcmp(text, value->text) && py314_value_input(s, c);
}
bool py314_value_preflight(py_source *s, py_code *c, uint32_t pc)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->exception_count || c->view.exception_table_size
        || c->norm.generator || c->view.metadata.cell_count || c->view.metadata.free_count
        || pc >= c->norm.count || c->norm.count > 4096) return true;
    const py_op *ops = c->norm.ops;
    uint32_t target = ops[pc].target;
    if (target <= pc + 1 || target >= c->norm.count || ops[target - 1].id != OP(RAISE_VARARGS)
        || ops[target - 1].arg != 1) return true;
    uint64_t bound = (uint64_t)c->view.metadata.argcount + c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4u) != 0) + ((c->view.metadata.flags & 8u) != 0);
    for (uint32_t j = target; j < c->norm.count && j - target < 16; j++)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[j].flags & (PY_JUMP | PY_STOP)) break;
        if (ops[j].id != OP(LOAD_FAST_CHECK) || ops[j].arg >= bound || ops[j].arg >= 64) continue;
        bool unchanged = true;
        for (uint32_t k = 0; k < j; k++)
        {
            if (!s->work) return false;
            --s->work;
            if (ops[k].arg == ops[j].arg && (ops[k].id == OP(STORE_FAST)
                || ops[k].id == OP(DELETE_FAST) || ops[k].id == OP(LOAD_FAST_AND_CLEAR))) unchanged = false;
        }
        if (unchanged)
        {
            if (!py_input_proof(s, c)) return false;
            py_reason(c->result, ops + j, "3.14 copied raise value has a checked read of an unchanged bound parameter");
            return false;
        }
    }
    return true;
}
static bool copy_test(const py_code *c, uint32_t pc)
{
    if (pc < 2 || pc + 1 >= c->norm.count) return false;
    const py_op *p = c->norm.ops + pc;
    return (p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE))
        && p->raw.id == p->id && p[-2].id == OP(COPY) && p[-2].raw.id == OP(COPY)
        && p[-2].arg == 1 && p[-2].raw_arg == 1
        && p[-1].id == OP(TO_BOOL) && p[-1].raw.id == OP(TO_BOOL) && !p[-1].raw_arg
        && p[1].id == OP(POP_TOP) && p[1].raw.id == OP(POP_TOP) && !p[1].raw_arg;
}
static py_expr *boolean(py_source *s, py_expr *a, py_expr *b, bool conjunction)
{
    py_expr *e = py_new_expr(s, PE_BOOL);
    if (e) { e->a = a; e->b = b; e->text = conjunction ? "and" : "or"; e->first_op = a->first_op; }
    return e;
}
typedef struct value_row
{
    uint32_t first, test, yes, no;
    py_expr *value;
} value_row;
static bool operand(const py_op *p)
{
    if (p->flags & (PY_JUMP | PY_STOP | PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR)) return false;
    switch (p->id)
    {
    case OP(LOAD_CONST): case OP(LOAD_SMALL_INT): case OP(LOAD_FAST): case OP(LOAD_GLOBAL):
    case OP(LOAD_NAME): case OP(LOAD_ATTR): case OP(PUSH_NULL): case OP(CALL): case OP(CALL_KW):
    case OP(BINARY_OP): case OP(BINARY_SUBSCR): case OP(BINARY_SLICE): case OP(BUILD_SLICE):
    case OP(UNARY_NOT): case OP(UNARY_NEGATIVE): case OP(UNARY_POSITIVE): case OP(UNARY_INVERT):
    case OP(COMPARE_OP): case OP(IS_OP): case OP(CONTAINS_OP):
    case OP(BUILD_TUPLE): case OP(BUILD_LIST): case OP(BUILD_SET): case OP(BUILD_MAP):
    case OP(BUILD_CONST_KEY_MAP): case OP(FORMAT_SIMPLE): case OP(FORMAT_WITH_SPEC):
    case OP(BUILD_STRING): case OP(CONVERT_VALUE):
        return true;
    default: return false;
    }
}
int py314_mixed_value(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || depth >= 56 || *top < 2
        || pc >= end || end > c->norm.count || !copy_test(c, pc)
        || stack[*top - 1] != stack[*top - 2]) return 0;
    const py_op *ops = c->norm.ops;
    uint32_t join = ops[pc].target, count = 1, start = pc + 2;
    if (join <= start || join > end || !py314_value_input(s, c)) return 0;
    value_row rows[TERMS + 1], reduced[TERMS + 1];
    rows[0] = (value_row){pc - 2, pc, 0, 0, stack[*top - 1]};
    for (uint32_t j = start; j < join; j++)
    {
        if (!s->work) return -1;
        --s->work;
        const py_op *p = ops + j;
        if (operand(p)) continue;
        /* COPY/TO_BOOL/test/discard is one indivisible retained-value row. */
        if (count == TERMS || j <= start || j + 3 >= end || !copy_test(c, j + 2)
            || ops[j + 2].target <= j + 3 || ops[j + 2].target > end) return 0;
        rows[count++] = (value_row){start, j + 2, 0, 0, NULL};
        if (ops[j + 2].target > join) join = ops[j + 2].target;
        j += 3; start = j + 1;
    }
    if (count < 2 || start >= join) return 0;
    rows[count] = (value_row){start, PY_NO_INDEX, join, join, NULL};
    bool mixed = false;
    for (uint32_t k = 0; k < count; k++)
    {
        uint32_t target = ops[rows[k].test].target;
        if (target != join)
        {
            mixed = true;
            if (target >= join || ops[target].id != OP(POP_TOP)
                || ops[target].raw.id != OP(POP_TOP) || ops[target].raw_arg) return 0;
            bool found = false;
            for (uint32_t j = k + 1; j <= count; j++) if (rows[j].first == target + 1) found = true;
            if (!found) return 0;
            ++target;
        }
        bool truth = ops[rows[k].test].id == OP(POP_JUMP_IF_TRUE);
        rows[k].yes = truth ? target : rows[k + 1].first;
        rows[k].no = truth ? rows[k + 1].first : target;
    }
    if (!mixed) return 0; /* Preserve established simple-chain recovery. */
    /* Only the matched tests enter the shared discard and kept-value join.
     * No outside branch may resume inside a term, copy or last operand. */
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return -1;
        --s->work;
        if (!(ops[j].flags & PY_JUMP) || ops[j].target < pc - 2 || ops[j].target >= join) continue;
        bool known = false;
        for (uint32_t k = 0; k < count; k++) if (rows[k].test == j) known = true;
        if (!known) return 0;
    }
    size_t base = *top - 2;
    py_expr **values = py_items(s, PY_MAX_STACK);
    if (!values) return -1;
    for (uint32_t k = 1; k <= count; k++)
    {
        py_code *part = py_part_code(s, c);
        size_t used = base;
        if (!part) return -1;
        memcpy(values, stack, base * sizeof(*values));
        uint32_t first = rows[k].first;
        uint32_t last = k < count ? rows[k].test - 2 : join;
        if (!py_recover_range(s, part, index, first, last, values, &used, loop, depth + 1)
            || part->first || used != base + 1) return -1;
        for (size_t j = 0; j < base; j++) if (values[j] != stack[j]) return -1;
        rows[k].value = values[base];
    }
    memcpy(reduced, rows, (count + 1) * sizeof(*rows));
    uint32_t remaining = count + 1;
    while (remaining > 1)
    {
        bool progress = false;
        for (uint32_t k = remaining - 1; k; k--)
        {
            if (!s->work) return -1;
            --s->work;
            value_row *a = reduced + k - 1, *b = reduced + k;
            unsigned incoming = 0;
            for (uint32_t j = 0; j < remaining; j++)
                incoming += (reduced[j].yes == b->first) + (reduced[j].no == b->first);
            if (incoming != 1) continue;
            bool conjunction = a->yes == b->first && a->no == b->no;
            if (!conjunction && !(a->no == b->first && a->yes == b->yes)) continue;
            a->value = boolean(s, a->value, b->value, conjunction);
            if (!a->value) return -1;
            a->yes = b->yes; a->no = b->no;
            memmove(b, b + 1, (remaining - k - 1) * sizeof(*b));
            --remaining; progress = true; break;
        }
        if (!progress) return -1;
    }
    if (reduced[0].yes != join || reduced[0].no != join) return -1;
    py_expr *left = reduced[0].value;
    for (uint32_t k = 0; k < count; k++)
    {
        uint32_t t = rows[k].test;
        c->owners[t - 2] = c->owners[t - 1] = c->owners[t] = c->owners[t + 1] = left->identity;
    }
    stack[base] = left; *top = base + 1; *after = join;
    return 1;
}
