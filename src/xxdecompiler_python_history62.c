/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_history62.h"
#include "xxdecompiler_python_history55.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY36 XXBYTE_PYTHON_MODE(3, 6)
#define FROZEN62_MAX 64u
struct py_frozen62 {
    struct py_frozen62 *next;
    const py_op *ops;
    xxbyte_python_object constants, object;
    size_t operations;
    uint32_t count, slots[FROZEN62_MAX];
    bool prepared;
    xxbyte_python_object items[FROZEN62_MAX];
};

static bool tick62(py_source *s) { if (!s->work) return false; --s->work; return true; }
static bool scalar62(const xxbyte_python_object_desc *d)
{
    /* No scalar operator, nested fold or alternate token spelling. */
    return (d->kind == XXBYTE_PYTHON_OBJECT_INT && (d->flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d->int64_value >= 0)
        || d->kind == XXBYTE_PYTHON_OBJECT_TRUE || d->kind == XXBYTE_PYTHON_OBJECT_FALSE
        || d->kind == XXBYTE_PYTHON_OBJECT_NONE || d->kind == XXBYTE_PYTHON_OBJECT_STR || d->kind == XXBYTE_PYTHON_OBJECT_BYTES;
}
/* Find each member's unique original source slot. The pool-order printer and
 * scope walk use this same order. Only singleton integer objects may differ
 * from their original pool handle. No equal-but-distinct string is admitted. */
static bool order62(py_source *s, const py_code *c, xxbyte_python_object object,
    xxbyte_python_object *items, uint32_t *slots, uint32_t *count)
{
    xxbyte_python_object_desc d;
    if (c->view.mode != PY36 || c->view.metadata.const_count > 255 || !tick62(s)
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET || !d.count || d.count > FROZEN62_MAX) return false;
    for (struct py_frozen62 *p = s->frozen62; p; p = p->next) {
        if (!tick62(s)) return false;
        if (p->ops == c->norm.ops && p->operations == c->norm.count && p->object == object
            && p->constants == c->view.members[XXBYTE_PYTHON_CODE_CONSTS]) {
            memcpy(items, p->items, p->count * sizeof(*items));
            memcpy(slots, p->slots, p->count * sizeof(*slots)); *count = p->count; return true;
        }
    }
    uint32_t root = UINT32_MAX;
    for (uint32_t i = 0; i < c->view.metadata.const_count; ++i) {
        xxbyte_python_object prior;
        if (!tick62(s) || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &prior) != XXBYTE_STATUS_OK) return false;
        if (prior == object) { if (root != UINT32_MAX) return false; root = i; }
    }
    if (root == UINT32_MAX) return false;
    for (uint32_t i = 0; i < d.count; ++i) {
        xxbyte_python_object_desc child;
        if (!tick62(s) || xxbyte_python_object_child(s->file, object, i, items + i) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, items[i], &child) != XXBYTE_STATUS_OK || !scalar62(&child)) return false;
        slots[i] = UINT32_MAX;
        bool cached = child.kind == XXBYTE_PYTHON_OBJECT_TRUE || child.kind == XXBYTE_PYTHON_OBJECT_FALSE
            || child.kind == XXBYTE_PYTHON_OBJECT_NONE
            || (child.kind == XXBYTE_PYTHON_OBJECT_INT && child.int64_value <= 256);
        for (uint32_t j = 0; j < root; ++j) {
            xxbyte_python_object prior;
            if (!tick62(s) || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &prior) != XXBYTE_STATUS_OK) return false;
            if (prior == items[i] || (cached && py_legacy_constant_match(s, prior, items[i]))) {
                if (slots[i] != UINT32_MAX) return false;
                slots[i] = j;
            }
        }
        if (slots[i] == UINT32_MAX) return false;
        for (uint32_t j = 0; j < i; ++j) if (slots[j] == slots[i]) return false;
    }
    for (uint32_t i = 1; i < d.count; ++i) {
        uint32_t slot = slots[i], j = i; xxbyte_python_object item = items[i];
        while (j && slots[j - 1] > slot) { if (!tick62(s)) return false; slots[j] = slots[j - 1]; items[j] = items[j - 1]; --j; }
        slots[j] = slot; items[j] = item;
    }
    *count = (uint32_t)d.count;
    struct py_frozen62 *cached = xdc_arena_alloc(&s->arena, sizeof(*cached));
    if (!cached) return false;
    cached->prepared = false; cached->next = s->frozen62; cached->ops = c->norm.ops; cached->operations = c->norm.count;
    cached->constants = c->view.members[XXBYTE_PYTHON_CODE_CONSTS]; cached->object = object; cached->count = *count;
    memcpy(cached->items, items, *count * sizeof(*items)); memcpy(cached->slots, slots, *count * sizeof(*slots));
    s->frozen62 = cached;
    return true;
}
static bool site62(py_source *s, const py_code *c, uint32_t pc, xxbyte_python_object object, uint32_t *count)
{
    const py_norm *n = &c->norm;
    xxbyte_python_object original, items[FROZEN62_MAX]; uint32_t slots[FROZEN62_MAX];
    if (c->view.mode != PY36 || n->generator || n->count > 4096 || pc >= n->count || n->count - pc < 2 || py_legacy_cleanup_erased(n)
        || n->ops[pc].raw.id != OP(LOAD_CONST) || n->ops[pc].id != OP(LOAD_CONST)
        || n->ops[pc].raw.operand_count != 1 || n->ops[pc].raw.size != 2 || n->ops[pc].raw_arg != n->ops[pc].arg
        || n->ops[pc + 1].raw.id != OP(COMPARE_OP) || n->ops[pc + 1].raw.operand_count != 1
        || n->ops[pc + 1].raw.size != 2
        || (n->ops[pc + 1].raw_arg != 6 && n->ops[pc + 1].raw_arg != 7)
        || n->ops[pc + 1].id != OP(CONTAINS_OP) || n->ops[pc + 1].arg != n->ops[pc + 1].raw_arg - 6
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], n->ops[pc].arg, &original) != XXBYTE_STATUS_OK
        || original != object || !order62(s, c, object, items, slots, count)) return false;
    for (uint32_t i = 0; i < n->count; ++i) {
        if (!tick62(s)) return false;
        const py_op *p = n->ops + i;
        /* R1's protected forward-absolute witnesses cannot borrow this new
         * literal admission while the shared review fixes await integration. */
        if (p->raw.id == OP(JUMP_ABSOLUTE) && p->target > i) return false;
        if (i != pc && p->raw.id == OP(LOAD_CONST) && p->raw_arg == n->ops[pc].raw_arg) return false;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target == pc + 1) return false;
    }
    return true;
}
bool py_history62_frozen_prepare(py_source *s, py_code *c, uint32_t *peaks)
{
    if (c->view.mode != PY36) return true;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc) {
        if (!tick62(s)) return false;
        if (c->norm.ops[pc].raw.id != OP(LOAD_CONST)) continue;
        xxbyte_python_object object; uint32_t count;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) != XXBYTE_STATUS_OK) return false;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET || !site62(s, c, pc, object, &count)) continue;
        py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(&c->norm);
        if (!facts) return false;
        peaks[pc] = count;
        facts->extended = facts->history55_lines = true;
        for (struct py_frozen62 *p = s->frozen62; p; p = p->next) {
            if (!tick62(s)) return false;
            if (p->ops == c->norm.ops && p->operations == c->norm.count && p->object == object
                && p->constants == c->view.members[XXBYTE_PYTHON_CODE_CONSTS]) p->prepared = true;
        }
    }
    /* A bytecode fold appends its result at the point it is visited. A new
     * set may not borrow an AST-style, reordered or reused result slot. */
    bool added = false; uint32_t previous = 0;
    for (struct py_frozen62 *p = s->frozen62; p; p = p->next) {
        if (!tick62(s)) return false;
        if (p->prepared && p->ops == c->norm.ops && p->operations == c->norm.count) added = true;
    }
    for (uint32_t pc = 0; added && pc < c->norm.count; ++pc) {
        if (!tick62(s)) return false;
        const py_op *op = c->norm.ops + pc;
        if (op->raw.id != OP(LOAD_CONST)) continue;
        if (pc + 1 < c->norm.count && (c->norm.ops[pc + 1].raw.id == OP(CALL_FUNCTION_KW)
            || c->norm.ops[pc + 1].raw.id == OP(BUILD_CONST_KEY_MAP) || c->norm.ops[pc + 1].raw.id == OP(IMPORT_NAME))) continue;
        xxbyte_python_object object; xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET) continue;
        if (op->arg <= previous) {
            py_reason(c->result, op, "3.6 folded set/container results are not in distinct peephole append order");
            return false;
        }
        previous = op->arg;
    }
    return s->work != 0;
}
bool py_history62_frozen_active(py_source *s, const py_code *c, xxbyte_python_object object)
{
    if (c->view.mode != PY36) return false;
    for (struct py_frozen62 *p = s->frozen62; p; p = p->next) {
        if (!tick62(s)) return false;
        if (p->prepared && p->ops == c->norm.ops && p->operations == c->norm.count && p->object == object
            && p->constants == c->view.members[XXBYTE_PYTHON_CODE_CONSTS]) return true;
    }
    return false;
}
bool py_history62_frozen(py_source *s, py_code *c, uint32_t pc, xxbyte_python_object object)
{
    uint32_t count;
    if (!site62(s, c, pc, object, &count) || !c->norm.legacy_literal_peaks || c->norm.legacy_literal_peaks[pc] != count) return false;
    xdc_arena scratch; xdc_arena_init(&scratch, 16u * 1024u * 1024u);
    py_norm replay = c->norm; replay.legacy_handler_literal_replay = true;
    bool ok = py_history55_stacksize(&c->view, &replay, &scratch, &s->work);
    xdc_arena_free(&scratch);
    return ok;
}
xxbyte_python_object py_history62_frozen_item(py_source *s, const py_code *c, xxbyte_python_object object, uint32_t index)
{
    xxbyte_python_object items[FROZEN62_MAX]; uint32_t slots[FROZEN62_MAX], count;
    if (!order62(s, c, object, items, slots, &count) || index >= count) return 0;
    return items[index];
}
uint32_t py_history62_frozen_extra(py_source *s, const py_code *c, uint32_t pc)
{
    if (c->view.mode != PY36 || pc >= c->norm.count || c->norm.ops[pc].raw.id != OP(LOAD_CONST)
        || !c->norm.legacy_literal_peaks || !c->norm.legacy_literal_peaks[pc]) return 0;
    xxbyte_python_object object; xxbyte_python_object_desc d;
    if (!tick62(s) || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET) return 0;
    return py_history62_frozen_active(s, c, object) ? (uint32_t)d.count * 2u : 0;
}
