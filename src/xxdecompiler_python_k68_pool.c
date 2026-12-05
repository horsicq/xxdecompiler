/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k68.h"
#include "xxdecompiler_python_allocation.h"
#include <string.h>
#define POOL_CAP 256u
struct py_k68_pool
{
    py_source *s;
    py_code *c;
    uint32_t count, early_count, late_count;
    uint8_t early[POOL_CAP], late[POOL_CAP];
    uint32_t early_order[POOL_CAP], late_order[POOL_CAP];
};
static bool tick(py_k68_pool *p)
{
    if (!p->s->work) return false;
    --p->s->work;
    return true;
}
bool py_k68_pool_record(py_k68_pool *p, uint32_t slot, bool late)
{
    if (!p) return true;
    if (slot >= p->count || !tick(p)) return false;
    uint8_t *seen = late ? p->late : p->early;
    uint32_t *order = late ? p->late_order : p->early_order;
    uint32_t *count = late ? &p->late_count : &p->early_count;
    if (!seen[slot])
    {
        if (*count == p->count) return false;
        seen[slot] = 1; order[(*count)++] = slot;
    }
    return true;
}
bool py_k68_pool_begin(py_source *s, py_code *c, const uint8_t *reserved, py_k68_pool **out)
{
    *out = NULL;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !c->release314) return true;
    if (!c->late_constants) return c->release314->folded == NULL;
    bool active = c->release314->folded != NULL;
    /* All three scalar-recipe producers cap their tables at 256. Larger
     * intrinsic-only tables need no scalar-history ledger or rescan. */
    if (c->view.metadata.const_count > POOL_CAP) return !active;
    for (uint32_t j = 0; j < c->view.metadata.const_count && !active; ++j)
    {
        if (!s->work) return false;
        --s->work;
        active = c->late_constants[j] == 2 || c->late_constants[j] == 3;
    }
    if (!active) return true;
    if (c->class_body || (c->norm.generator && !c->genexpr)
        || (c->view.metadata.flags & (0x80u | 0x200u)) || !py_allocation_constants(s, c)) return false;
    py_k68_pool *p = xdc_arena_alloc(&s->arena, sizeof(*p));
    if (!p) return false;
    memset(p, 0, sizeof(*p)); p->s = s; p->c = c; p->count = c->view.metadata.const_count;
    for (uint32_t j = 0; j < p->count; ++j)
        if (reserved[j] && !py_k68_pool_record(p, j, false)) return false;
    *out = p;
    return true;
}
static uint32_t exponent(py_k68_pool *p, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(p->s->file, object, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_INT && d.kind != XXBYTE_PYTHON_OBJECT_LONG)) return UINT32_MAX;
    if (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
    {
        if (d.int64_value <= 0) return UINT32_MAX;
        uint64_t n = (uint64_t)d.int64_value;
        if (n & (n - 1)) return UINT32_MAX;
        uint32_t bit = 0;
        while (n > 1) { n >>= 1; ++bit; }
        return bit;
    }
    uint16_t digits[9]; size_t count = 0; int negative = 0;
    if (xxbyte_python_long_digits(p->s->file, object, 0, digits, 9, &count, &negative) != XXBYTE_STATUS_OK
        || negative || !count || count > 9) return UINT32_MAX;
    uint32_t bit = UINT32_MAX;
    for (size_t j = 0; j < count; ++j)
    {
        uint32_t n = digits[j], shift = 0;
        if (!n) continue;
        if ((n & (n - 1)) || bit != UINT32_MAX) return UINT32_MAX;
        while (n > 1) { n >>= 1; ++shift; }
        bit = (uint32_t)j * 15u + shift;
    }
    return bit < 128 ? bit : UINT32_MAX;
}
static bool number(py_k68_pool *p, const py_expr *e, uint32_t *n)
{
    if (!e) return false;
    if (e->kind == PE_SMALL_INT) { *n = e->arg; return true; }
    xxbyte_python_object_desc d;
    if (e->kind != PE_CONST || xxbyte_python_object_info(p->s->file, e->object, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_INT && d.kind != XXBYTE_PYTHON_OBJECT_LONG)
        || !(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) || d.int64_value < 0 || d.int64_value > UINT32_MAX) return false;
    *n = (uint32_t)d.int64_value;
    return true;
}
bool py_k68_pool_wrapped(py_k68_pool *p, const py_expr *e)
{
    if (!p) return true;
    /* A power-minus-one recipe first folds the power. Its retained cache
     * key may also be used by another source expression. Capture that key
     * before the final subtraction result, without signed overflow. */
    const py_expr *v = e->a;
    uint32_t one, two, n;
    if (!v || v->kind != PE_BINARY || v->arg != 10 || !number(p, v->b, &one) || one != 1
        || !v->a || v->a->kind != PE_BINARY || v->a->arg != 8
        || !number(p, v->a->a, &two) || two != 2 || !number(p, v->a->b, &n) || n >= 128) return true;
    for (uint32_t j = 0; j < p->count; ++j)
    {
        xxbyte_python_object object;
        if (!tick(p) || xxbyte_python_object_child(p->s->file, p->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &object) != XXBYTE_STATUS_OK) return false;
        if (exponent(p, object) == n && !py_k68_pool_record(p, j, true)) return false;
    }
    return true;
}
static bool mismatch(py_k68_pool *p, uint32_t expected, uint32_t actual)
{
    p->c->table_failure = 1; p->c->table_expected = expected; p->c->table_actual = actual;
    return false;
}
bool py_k68_pool_finish(py_k68_pool *p)
{
    if (!p) return true;
    /* The compiler's falloff supplies None after the source suite. A key
     * already generated by a return, manager or tuple member is reused. */
    for (uint32_t j = 0; j < p->count; ++j)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!tick(p) || xxbyte_python_object_child(p->s->file, p->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(p->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE && !py_k68_pool_record(p, j, false)) return false;
    }
    uint32_t next = 0;
    for (uint32_t j = 0; j < p->early_count; ++j)
    {
        if (!tick(p)) return false;
        if (p->early_order[j] != next) return mismatch(p, next, p->early_order[j]);
        ++next;
    }
    for (uint32_t j = 0; j < p->late_count; ++j)
    {
        if (!tick(p)) return false;
        uint32_t slot = p->late_order[j];
        if (p->early[slot]) continue;
        if (slot != next) return mismatch(p, next, slot);
        ++next;
    }
    return next == p->count || mismatch(p, next, p->count);
}
