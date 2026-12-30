/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_tables.h"
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_k84.h" /* K84 */
#include "xxdecompiler_python_k91.h"
#include "xxdecompiler_python_k86.h" /* K86 */
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_legacy_proof.h"
#include <stdlib.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

typedef struct pool_entry { xxbyte_python_object object; uint32_t slot; } pool_entry;
struct py_pool_index { pool_entry *entries; xxbyte_python_object_kind *kinds; uint32_t count; };
static bool tick(py_source *s) { if (!s->work) return false; --s->work; return true; }
static int entry_compare(const void *a, const void *b)
{
    const pool_entry *x = (const pool_entry *)a, *y = (const pool_entry *)b;
    if (x->object != y->object) return x->object < y->object ? -1 : 1;
    return x->slot < y->slot ? -1 : x->slot > y->slot;
}
static bool prepare(py_source *s, py_code *c)
{
    if (c->pool_index) return true;
    uint32_t n = c->view.metadata.const_count;
    if (n > PY_MAX_OPS) return false;
    struct py_pool_index *p = (struct py_pool_index *)xdc_arena_alloc(&s->arena, sizeof(*p));
    if (!p) return false;
    p->entries = (pool_entry *)xdc_arena_alloc(&s->arena, (n ? n : 1) * sizeof(*p->entries));
    p->kinds = (xxbyte_python_object_kind *)xdc_arena_alloc(&s->arena, (n ? n : 1) * sizeof(*p->kinds));
    p->count = n;
    if (!p->entries || !p->kinds) return false;
    for (uint32_t i = 0; i < n; i++)
    {
        xxbyte_python_object_desc d;
        if (!tick(s) || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &p->entries[i].object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, p->entries[i].object, &d) != XXBYTE_STATUS_OK) return false;
        p->entries[i].slot = i;
        p->kinds[i] = d.kind;
    }
    /* Charge a comparison-sort upper bound, independent of the C runtime. */
    size_t levels = 0;
    for (uint32_t i = n; i; i >>= 1) ++levels;
    if (n && levels > s->work / n) return false;
    s->work -= (size_t)n * levels;
    qsort(p->entries, n, sizeof(*p->entries), entry_compare);
    c->pool_index = p;
    return true;
}
static int lower_bound(py_source *s, const struct py_pool_index *p, xxbyte_python_object object, uint32_t *position)
{
    uint32_t lo = 0, hi = p->count;
    while (lo < hi)
    {
        if (!tick(s)) return -1;
        uint32_t mid = lo + (hi - lo) / 2;
        if (p->entries[mid].object < object) lo = mid + 1; else hi = mid;
    }
    *position = lo;
    return lo < p->count && p->entries[lo].object == object;
}
int py_shape_constant_slot(py_source *s, py_code *c, xxbyte_python_object object, uint32_t *slot)
{
    uint32_t at;
    if (!prepare(s, c)) return -1;
    int found = lower_bound(s, c->pool_index, object, &at);
    if (found > 0) *slot = c->pool_index->entries[at].slot;
    return found;
}
static bool mark(py_source *s, py_code *c, xxbyte_python_object object, uint8_t *seen, unsigned depth)
{
    xxbyte_python_object_desc d;
    uint32_t at;
    if (depth > 64 || !tick(s) || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || lower_bound(s, c->pool_index, object, &at) < 0) return false;
    while (at < c->pool_index->count && c->pool_index->entries[at].object == object)
    {
        if (!tick(s)) return false;
        seen[c->pool_index->entries[at++].slot] = 1;
    }
    if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET)
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK || !mark(s, c, child, seen, depth + 1)) return false;
        }
    return true;
}

static bool leading_true_if_shape(py_source *s, const py_code *c)
{
    uint32_t first = 0;
    while (first < c->norm.count && ((c->norm.ops[first].flags & PY_GEN_SKIP)
        || c->norm.ops[first].id == OP(RESUME) || c->norm.ops[first].id == OP(MAKE_CELL)
        || c->norm.ops[first].id == OP(COPY_FREE_VARS))) ++first;
    return py_leading_true_if(s, c, first);
}
static bool constant_bool_fold_shape(py_source *s, const py_code *c)
{
    if (!s || !c || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || c->exception_count || c->norm.generator || c->class_body || c->view.metadata.name_count) return false;
    size_t pc = 0;
    while (pc < c->norm.count && (c->norm.ops[pc].id == OP(RESUME) || (c->norm.ops[pc].flags & PY_GEN_SKIP))) ++pc;
    if (pc + 4 >= c->norm.count || c->norm.ops[pc].id != OP(LOAD_CONST) || c->norm.ops[pc + 1].id != OP(POP_TOP)
        || c->norm.ops[pc + 2].id != OP(LOAD_CONST) || c->norm.ops[pc + 3].id != OP(POP_TOP)) return false;
    uint32_t false_slot = c->norm.ops[pc].arg, true_slot = c->norm.ops[pc + 2].arg;
    if (false_slot >= c->view.metadata.const_count || true_slot >= c->view.metadata.const_count || true_slot >= false_slot) return false;
    for (size_t j = pc + 4; j < c->norm.count; ++j)
    {
        const py_op *op = c->norm.ops + j;
        if (op->id == OP(NOP) || op->id == OP(RETURN_VALUE) || op->raw.id == OP(RETURN_CONST)) continue;
        if (op->id == OP(LOAD_CONST)) 
        {
            xxbyte_python_object value; xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &value) == XXBYTE_STATUS_OK
                && xxbyte_python_object_info(s->file, value, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE) continue;
        }
        return false;
    }
    xxbyte_python_object true_obj, false_obj;
    xxbyte_python_object_desc td, fd;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], true_slot, &true_obj) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, true_obj, &td) != XXBYTE_STATUS_OK
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], false_slot, &false_obj) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, false_obj, &fd) != XXBYTE_STATUS_OK) return false;
    bool truthy = td.kind == XXBYTE_PYTHON_OBJECT_TRUE
        || ((td.kind == XXBYTE_PYTHON_OBJECT_INT || td.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (td.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && td.int64_value);
    bool falsey = fd.kind == XXBYTE_PYTHON_OBJECT_FALSE
        || ((fd.kind == XXBYTE_PYTHON_OBJECT_INT || fd.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (fd.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && !fd.int64_value);
    return truthy && falsey;
}
/* A 3.7 try/finally whose finally suite returns a constant discards the
 * statements behind it, but the line table keeps their source line and the
 * pool keeps the constants of a trailing `return <constant>` (the peephole
 * pass removes its instructions). The cleanup facts prove one terminal
 * finally return; the trailing line entry proves source follows it. */
static bool dead_constant_proof(py_source *s, py_code *c, uint32_t slot)
{
    const py_norm *n = &c->norm;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 7) || !c->cleanups || c->cleanups->next || c->cleanups->with
        || c->cleanups->cleanup_return == PY_NO_INDEX || c->cleanups->cleanup_return >= n->count
        || n->ops[c->cleanups->cleanup_return].id != OP(RETURN_VALUE)
        || c->cleanups->cleanup_return != c->cleanups->cleanup_end
        || c->cleanups->dispatch + 1 != c->cleanups->cleanup_end) return false;
    if (slot >= c->view.metadata.const_count) return false;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || (d.kind != XXBYTE_PYTHON_OBJECT_INT && d.kind != XXBYTE_PYTHON_OBJECT_LONG)
        || !(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)) return false;
    if (!c->view.line_table || (c->view.line_table_size & 1) || c->view.line_table_size < 2) return false;
    uint32_t address = 0;
    int last = 0;
    for (size_t i = 0; i + 1 < c->view.line_table_size; i += 2)
    {
        if (!tick(s)) return false;
        address += c->view.line_table[i];
        last = c->view.line_table[i + 1];
        if (last > 127) last -= 256;
    }
    if (address != c->view.metadata.code_size || last <= 0) return false;
    c->dead_constant = object;
    return true;
}
/* Indexed first-use, unused-slot and unused-name policies. History admissions
 * retain the independent final source-allocation proof. */
bool py_shape_pool(py_source *s, py_code *c, size_t index, bool class_body, bool expanded)
{
    if (!prepare(s, c)) goto resource;
    uint32_t n = c->view.metadata.const_count, prefix = 0;
    bool leading_true = leading_true_if_shape(s, c);
    bool legacy_true = py_legacy_folded_true_return(s, c, 1);
    bool bool_fold = constant_bool_fold_shape(s, c);
    int late_tuple = py_k42_late_tuple_start(s, c);
    if (late_tuple < 0) goto resource;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)n + 1);
    uint8_t *names = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)c->view.metadata.name_count + 1);
    if (!seen || !names) goto resource;
    memset(seen, 0, (size_t)n + 1);
    memset(names, 0, (size_t)c->view.metadata.name_count + 1);
    bool comprehension = py_k84_comprehension(s, c); /* K84: no reserved slot; None in first-use order */
    if (index != s->root && !class_body && n && !comprehension) seen[0] = 1;
    if (leading_true && n) seen[0] = 1;
    if (legacy_true) seen[1] = 1;
    if (c->gen_dead_constant && n > 1) seen[1] = 1;
    py_fold36_seed(s, c, seen);
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *op = c->norm.ops + pc;
        if (!tick(s)) goto resource;
        if (op->raw.operand_count && op->raw.operands[0].type == XXBYTE_OPERAND_INDEX
            && op->raw.operands[0].kind == XXBYTE_INDEX_NAME && op->arg < c->view.metadata.name_count) names[op->arg] = 1;
        /* K84: the suspension's skipped LOAD_CONST None is a first use too. */
        bool suspension = (py_k84_suspension_none(c, op) || py_k91_suspension_none(c, op)) && op->arg < n; /* K91: 3.14 SEND */
        if (op->id != OP(LOAD_CONST) && op->id != OP(KW_NAMES) && !suspension) continue;
        if (!suspension)
        {
            int history = py_fold36_pool(s, c, pc, seen);
            if (history < 0) return false;
            if (history) continue;
        }
        xxbyte_python_object loaded;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &loaded) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, loaded, &d) != XXBYTE_STATUS_OK || !mark(s, c, loaded, seen, 0)) goto resource;
        /* I14: the 3.6 compiler loads a non-empty tuple constant only as a call's keyword names, an import
         * fromlist or constant map keys. A tuple display is a peephole fold, appended once per load and never
         * shared, so a value tuple whose slot another load also names cannot be recreated by any source. */
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && op->id == OP(LOAD_CONST) && d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && d.count
            && !(pc + 1 < c->norm.count && (op[1].raw.id == OP(CALL_FUNCTION_KW) || op[1].raw.id == OP(IMPORT_NAME)
                || op[1].raw.id == OP(BUILD_CONST_KEY_MAP))))
            for (uint32_t other = 0; other < c->norm.count; other++)
            {
                if (!tick(s)) goto resource;
                if (other != pc && c->norm.ops[other].id == OP(LOAD_CONST) && c->norm.ops[other].arg == op->arg)
                { py_reason(c->result, op, "3.6 folded tuple value shares its constant slot with another load"); return false; }
            }
        while (prefix < n && (seen[prefix] || c->pool_index->kinds[prefix] == XXBYTE_PYTHON_OBJECT_CODE
                || (c->pool_index->kinds[prefix] == XXBYTE_PYTHON_OBJECT_NONE && !comprehension))) ++prefix;
        int ordered = d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && d.count ? py_k86_ordered_tuple(s, c, pc) : 0; /* K86 */
        if (ordered < 0) goto resource;
        if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && d.count && expanded && (int)op->arg >= late_tuple) continue;
        if ((d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && !(expanded && d.count) && !ordered)
            || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || d.kind == XXBYTE_PYTHON_OBJECT_CODE) continue;
        for (uint32_t slot = prefix; slot < op->arg; slot++)
        {
            if (!tick(s)) goto resource;
            xxbyte_python_object_kind kind = c->pool_index->kinds[slot];
            if (seen[slot] || kind == XXBYTE_PYTHON_OBJECT_CODE || (kind == XXBYTE_PYTHON_OBJECT_NONE && !comprehension)) continue;
            uint32_t folded_condition = UINT32_MAX;
            if (py_legacy_folded_true_stmt(s, c, (uint32_t)pc, &folded_condition) && slot == folded_condition)
            { seen[slot] = 1; continue; }
            if (py_tables_constant_loop_literal(s, c, slot))
            { seen[slot] = 1; continue; }
            if (py_tables_constant(s, c, pc, slot)) continue;
            if (leading_true)
            {
                /* A folded leading `if True` dead else can precede later first
                 * uses; the source recovery adds those constant references there. */
                seen[slot] = 1;
                continue;
            }
            if (bool_fold) continue;
            py_reason(c->result, op, "constant first-use order retains optimizer history");
            return false;
        }
    }
    for (uint32_t slot = 0; slot < n; slot++)
    {
        if (!tick(s)) goto resource;
        if (!seen[slot] && !py_tables_unused(s, c, slot) && !py_tables_constant_loop_literal(s, c, slot))
        {
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 8) && c->pool_index->kinds[slot] == XXBYTE_PYTHON_OBJECT_NONE
                && !c->dead_none_guard && slot + 1 == n)
            {
                c->dead_none_guard = true;
                continue;
            }
            if (!c->dead_constant_guard && slot + 1 == n && dead_constant_proof(s, c, slot))
            {
                c->dead_constant_guard = true;
                continue;
            }
            py_reason(c->result, NULL, "unused constant slot requires optimizer-history recovery");
            return false;
        }
    }
    uint32_t suffix = c->view.metadata.name_count;
    while (suffix && !names[suffix - 1]) --suffix;
    bool holes = false;
    for (uint32_t slot = 0; slot < suffix; slot++)
    {
        if (!tick(s)) goto resource;
        if (!names[slot]) holes = true;
    }
    if (holes || suffix < c->view.metadata.name_count)
    {
        /* A later used slot anchors a gap in co_names. A trailing name
         * has no such witness. Do not invent expressions after a return
         * (or an unreachable suite) to justify arbitrary metadata. */
        if (suffix < c->view.metadata.name_count
            || ((c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
                || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) && c->view.mode != XXBYTE_PYTHON_MODE(3, 8)))
        {
            py_reason(c->result, NULL, "unused name slot requires optimizer-history recovery");
            return false;
        }
        py_expr *dead = py_new_expr(s, PE_TUPLE);
        if (!dead) goto resource;
        for (uint32_t slot = 0; slot < c->view.metadata.name_count; slot++)
        {
            if (!tick(s)) goto resource;
            if (names[slot]) continue;
            py_expr *name = py_name(s, c, XXBYTE_PYTHON_CODE_NAMES, slot);
            if (!name || !py_shape_extend(s, dead, &name, 1)) goto resource;
        }
        c->dead_names = dead;
        c->dead_name_holes = holes;
    }
    return py_k86_pool_elements(s, c); /* K86 */
resource:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
