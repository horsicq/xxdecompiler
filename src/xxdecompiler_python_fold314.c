/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A retained, otherwise unused slot zero can be a folded operator's first
 * operand. Reconstruct only bounded arithmetic whose value is
 * proved exactly. Table traversal still proves its source allocation site. */
#include "xxdecompiler_python_fold314.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_releases.h"
#include <string.h>
#include <math.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
struct py314_fold_plan
{
    uint32_t pc, slot, seed, operand, kind;
    xxbyte_python_object first, result;
    bool small, numeric;
    uint32_t small_value;
};
static bool positive(py_source *s, xxbyte_python_object o, uint64_t *value)
{
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_INT && d.kind != XXBYTE_PYTHON_OBJECT_LONG)
        || !(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || d.int64_value <= 0) return false;
    *value = (uint64_t)d.int64_value;
    return true;
}
static uint32_t power(uint64_t value)
{
    if (!value || (value & (value - 1))) return UINT32_MAX;
    uint32_t n = 0;
    while (value > 1) value >>= 1, ++n;
    return n;
}
static uint32_t long_power(py_source *s, xxbyte_python_object object)
{
    uint16_t digits[9]; size_t count = 0; int negative = 0;
    if (xxbyte_python_long_digits(s->file, object, 0, digits, 9, &count, &negative) != XXBYTE_STATUS_OK
        || negative || !count || count > 9) return UINT32_MAX;
    uint32_t bit = UINT32_MAX;
    for (size_t i = 0; i < count; i++)
    {
        if (!digits[i]) continue;
        uint32_t n = power(digits[i]);
        if (n == UINT32_MAX || bit != UINT32_MAX) return UINT32_MAX;
        bit = (uint32_t)i * 15u + n;
    }
    /* Stay below CPython's 128-bit folded-integer limit. */
    return bit < 128 ? bit : UINT32_MAX;
}
/* 3.14 retains a module's first literal even when it folds a negation
 * or a complex sum. Preserve the seed type and compare the sign bit of
 * zero explicitly. Only accept the first load, with a matching late result. */
static bool numeric_fold(py_source *s, py_code *c, xxbyte_python_object first)
{
    if (c != s->codes + s->root) return true;
    xxbyte_python_object_desc seed;
    if (xxbyte_python_object_info(s->file, first, &seed) != XXBYTE_STATUS_OK) return false;
    bool real = seed.kind == XXBYTE_PYTHON_OBJECT_FLOAT && isfinite(seed.real) && !signbit(seed.real);
    bool integer = (seed.kind == XXBYTE_PYTHON_OBJECT_INT || seed.kind == XXBYTE_PYTHON_OBJECT_LONG)
        && (seed.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && seed.int64_value > 0 && seed.int64_value <= UINT32_MAX;
    if (!real && !integer) return true;
    for (uint32_t i = 0; i < c->norm.count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *op = c->norm.ops + i;
        if (op->id == OP(RESUME) || op->id == OP(NOP)) continue;
        if (op->id != OP(LOAD_CONST) || !op->arg || (op->flags & (PY_GEN_SKIP | PY_RELEASE_SPLIT))) return true;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        bool negated = real && d.kind == XXBYTE_PYTHON_OBJECT_FLOAT && (d.real_bits ^ seed.real_bits) == (UINT64_C(1) << 63);
        bool sum = d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX && d.real > 0 && isfinite(d.imag) && d.imag != 0
            && d.real == (integer ? (double)seed.int64_value : seed.real);
        if (!negated && !sum) return true;
        struct py314_fold_plan *plan = (struct py314_fold_plan *)xdc_arena_alloc(&s->arena, sizeof(*plan));
        if (!plan || !py314_late_constant(s, c, op->arg)) return false;
        memset(plan, 0, sizeof(*plan));
        plan->pc = i;
        plan->slot = op->arg;
        plan->first = first;
        plan->result = object;
        plan->numeric = true;
        c->release314->folded = plan;
        return true;
    }
    return true;
}
bool py314_fold_prepare(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->class_body || c->exception_count || c->norm.generator
        || c->release314->folded || !c->view.metadata.const_count || c->view.metadata.const_count > 256
        || c->norm.count > 16384 || (c->view.metadata.flags & 0x4000000u)) return true;
    xxbyte_python_object first;
    uint64_t seed;
    if (!py_input_proof(s, c)) return false;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &first) != XXBYTE_STATUS_OK) return false;
    if (!numeric_fold(s, c, first)) return false;
    if (c->release314->folded || !positive(s, first, &seed) || seed > UINT32_MAX) return true;
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + i;
        if ((p->id == OP(LOAD_CONST) && !p->arg) || (p->id == OP(LOAD_SMALL_INT) && p->arg == seed)) return true;
    }
    for (uint32_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + i;
        if (p->id == OP(LOAD_SMALL_INT) && !(p->flags & (PY_GEN_SKIP | PY_RELEASE_SPLIT))
            && c->view.metadata.const_count == 1 && p->raw_arg == p->arg
            && p->arg > seed && p->arg <= 255 && p->arg - seed <= 255)
        {
            /* A folded small integer keeps its first operand in slot zero
             * and the folded result as LOAD_SMALL_INT. Addition reconstructs
             * the same generated constants and instruction. */
            struct py314_fold_plan *plan = (struct py314_fold_plan *)xdc_arena_alloc(&s->arena, sizeof(*plan));
            if (!plan) return false;
            memset(plan, 0, sizeof(*plan));
            plan->pc = i; plan->seed = (uint32_t)seed; plan->operand = p->arg - (uint32_t)seed;
            plan->kind = 0; plan->first = first; plan->small = true; plan->small_value = p->arg;
            c->release314->folded = plan;
            if (!c->late_constants)
            {
                c->late_constants = (uint8_t *)xdc_arena_alloc(&s->arena, c->view.metadata.const_count);
                if (!c->late_constants) return false;
                memset(c->late_constants, 0, c->view.metadata.const_count);
            }
            return true;
        }
        if (p->id != OP(LOAD_CONST) || p->flags & (PY_GEN_SKIP | PY_RELEASE_SPLIT)) continue;
        xxbyte_python_object object; uint64_t value = 0;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK) return false;
        uint32_t operand = 0, kind = 0;
        if (positive(s, object, &value))
        {
            if (seed > 1 && value > seed && value % seed == 0 && value / seed <= UINT32_MAX)
                operand = (uint32_t)(value / seed), kind = 5; /* multiplication */
            else if (seed == 1 && power(value) != UINT32_MAX && power(value))
                operand = power(value), kind = 3; /* left shift */
            else if (seed == 2 && value > 2 && power(value + 1) != UINT32_MAX)
                operand = power(value + 1), kind = 8; /* power, minus one */
        }
        else if (seed == 1)
        {
            uint32_t n = long_power(s, object);
            if (n != UINT32_MAX && n) operand = n, kind = 3;
        }
        if (!kind) continue;
        struct py314_fold_plan *plan = (struct py314_fold_plan *)xdc_arena_alloc(&s->arena, sizeof(*plan));
        if (!plan) return false;
        *plan = (struct py314_fold_plan){i, p->arg, (uint32_t)seed, operand, kind, first, object};
        c->release314->folded = plan;
        if (!c->late_constants)
        {
            c->late_constants = (uint8_t *)xdc_arena_alloc(&s->arena, c->view.metadata.const_count);
            if (!c->late_constants) return false;
            memset(c->late_constants, 0, c->view.metadata.const_count);
        }
        c->late_constants[p->arg] = 1;
        break;
    }
    return true;
}
static py_expr *integer(py_source *s, py_code *c, uint32_t value)
{
    for (uint32_t i = 0; i < c->view.metadata.const_count; i++)
    {
        xxbyte_python_object object; uint64_t n;
        if (!s->work) return NULL;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK) return NULL;
        if (positive(s, object, &n) && n == value) return py_constant(s, object);
    }
    py_expr *e = py_new_expr(s, PE_SMALL_INT);
    if (e) e->arg = value;
    return e;
}
static py_expr *binary(py_source *s, uint32_t op, py_expr *a, py_expr *b)
{
    py_expr *e = py_new_expr(s, PE_BINARY);
    if (!e || !a || !b) return NULL;
    e->arg = op; e->a = a; e->b = b;
    return e;
}
py_expr *py314_fold_load(py_source *s, py_code *c, uint32_t pc, xxbyte_python_object object)
{
    const struct py314_fold_plan *p = c->release314 ? c->release314->folded : NULL;
    if (!p || pc != p->pc) return py_constant(s, object);
    if (p->result != object) return NULL;
    py_expr *a = py_constant(s, p->first);
    py_expr *value = p->numeric ? a : binary(s, p->kind, a, integer(s, c, p->operand));
    if (p->kind == 8) value = binary(s, 10, value, integer(s, c, 1));
    py_expr *wrap = py_new_expr(s, PE_FOLDED314);
    if (!wrap || !value) return NULL;
    wrap->a = value; wrap->object = object;
    return wrap;
}
py_expr *py314_fold_small(py_source *s, py_code *c, uint32_t pc, uint32_t value)
{
    const struct py314_fold_plan *p = c->release314 ? c->release314->folded : NULL;
    if (!p || !p->small || pc != p->pc || value != p->small_value) return NULL;
    py_expr *a = py_constant(s, p->first), *b = integer(s, c, p->operand);
    return binary(s, p->kind, a, b);
}
bool py314_module_terminal_pair(py_source *s, const py_code *c, uint32_t first, uint32_t second, uint32_t end)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c != s->codes + s->root || first >= second
        || second >= end || end > c->norm.count) return false;
    const py_op *a = c->norm.ops + first, *b = c->norm.ops + second;
    uint32_t target = b->target;
    if (a->id != OP(POP_JUMP_IF_FALSE) || b->id != OP(POP_JUMP_IF_FALSE) || a->target != target
        || target <= second + 2 || target >= end || !py_proof_test(c, first) || !py_proof_test(c, second)
        || c->norm.ops[target - 1].id != OP(RETURN_VALUE) || c->norm.ops[target - 2].id != OP(LOAD_CONST)) return false;
    xxbyte_python_object object; xxbyte_python_object_desc d;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[target - 2].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
