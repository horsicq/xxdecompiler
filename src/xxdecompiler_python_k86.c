/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k86.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_f1.h"
#include "xxdecompiler_python_k84.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

/* A statement whose code never ends at a compiler label: its last
 * instruction and the next statement's first share a basic block. */
static bool k86_simple(const py_stmt *st)
{
    if (!st) return false;
    switch (st->kind)
    {
    case PS_EXPR:
    case PS_ASSIGN:
    case PS_DELETE:
    case PS_IMPORT:
    case PS_ANNOTATE:
    case PS_DEF:
    case PS_TYPE_ALIAS:
        return true;
    default:
        return false;
    }
}
int py_k86_marker_pass(py_source *s, const py_code *c, uint32_t begin, uint32_t pc, const py_stmt *last)
{
    if (!s || !c || c->view.mode < PY(11) || c->view.mode > PY(14) || pc <= begin || pc >= c->norm.count) return 0;
    const py_op *ops = c->norm.ops;
    if (ops[pc].id != OP(NOP) || (ops[pc].flags & PY_GEN_SKIP)) return 0;
    const py_op *before = ops + pc - 1;
    bool fall = !(before->flags & PY_STOP) && (before->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP;
    uint32_t entries = fall ? 1u : 0u;
    for (uint32_t j = 0; j < c->norm.count && entries < 2; ++j)
    {
        const py_op *q = ops + j;
        /* The scan is bounded by the op count; jumps pay the work. */
        if ((q->flags & (PY_JUMP | PY_SETUP)) != PY_JUMP || j == pc) continue;
        if (!s->work) return -1;
        --s->work;
        if (q->target == pc) ++entries;
    }
    if (entries >= 2) return 1;
    return entries == 1 && fall && k86_simple(last) ? 1 : 0;
}
/* I15: the finally copy ending at `end` is followed by `return None`
 * (normalized LOAD_CONST None; RETURN_VALUE). */
static int k86_none_return(py_source *s, const py_code *c, uint32_t end)
{
    if (end == 0 || end + 1 >= c->norm.count) return 0;
    const py_op *ops = c->norm.ops;
    if (ops[end].id != OP(LOAD_CONST) || ops[end + 1].id != OP(RETURN_VALUE)) return 0;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[end].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return 0;
    return d.kind == XXBYTE_PYTHON_OBJECT_NONE ? 1 : 0;
}
bool py_k86_unwind_marker(py_source *s, py_code *c, const struct py_cleanup_region *r)
{
    if (!s || !c || !r || r->with || c->view.mode < PY(11) || c->view.mode > PY(14)) return true;
    const py_op *ops = c->norm.ops;
    /* An inner try statement (a handler of its own inside the region) ends
     * with its own POP_BLOCK, which the finally's handler protects; that
     * NOP survives as the marker. Only a body without one is judged. */
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        if (!s->work) goto limit;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->target != r->dispatch && !e->lasti && e->first >= r->body_first && e->first < r->dispatch) return true;
    }
    for (const cleanup_copy *m = r->copies; m; m = m->next)
    {
        if (!s->work) goto limit;
        --s->work;
        if (m->pending == EXIT_EXCEPTION || !m->first || m->first - 1 < r->body_first || m->first > c->norm.count) continue;
        /* The copy starts at the marker, or right behind it when the
         * table's range was not ended in front of it. */
        uint32_t marker = m->first < c->norm.count && ops[m->first].id == OP(NOP) ? m->first : m->first - 1;
        if (ops[marker].id != OP(NOP) || (ops[marker].flags & PY_GEN_SKIP)) continue;
        /* I15: the normal exit's POP_BLOCK has no line. When a jump enters the
         * copy itself, that POP_BLOCK starts a block of its own, is dropped,
         * and the body's last statement NOP in front of it (`pass` closing an
         * if arm, K85 loop_jumps.guarded_nested on 3.12/3.13) stays protected.
         * Without such a jump the POP_BLOCK takes the NOP's line and the NOP
         * is unprotected (f1 fused_marker.two_jumps_pass, pending
         * finally_protected_loop.consume), so C2 still judges it. */
        if (marker < m->first && k86_none_return(s, c, m->end))
        {
            bool entered = false;
            for (uint32_t j = 0; j < c->norm.count && !entered; ++j)
            {
                if ((ops[j].flags & (PY_JUMP | PY_SETUP)) != PY_JUMP) continue;
                if (!s->work) goto limit;
                --s->work;
                entered = ops[j].target == m->first;
            }
            if (entered) continue;
        }
        for (size_t i = 0; i < c->exception_count; ++i)
        {
            if (!s->work) goto limit;
            --s->work;
            const py_exception *e = c->exceptions + i;
            if (e->target != r->dispatch || e->lasti || marker < e->first || marker >= e->end) continue;
            py_reason(c->result, ops + marker, "line marker before a finally copy is protected by the try it leaves");
            return false;
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
bool py_k86_copy_return(py_source *s, py_code *c, const struct py_cleanup_region *r)
{
    if (!s || !c || !r || r->with || r->return_constant || r->exception_only || c->view.mode != PY(11)) return true;
    uint32_t pc = r->normal_tail;
    if (pc == 0 || pc + 1 >= c->norm.count || pc > r->dispatch) return true;
    const py_op *ops = c->norm.ops;
    if (ops[pc].id != OP(LOAD_CONST) || ops[pc + 1].id != OP(RETURN_VALUE)) return true;
    const py_op *before = ops + pc - 1;
    if ((before->flags & PY_STOP) || (before->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP) return true;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[pc].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) return true;
    for (const cleanup_copy *m = r->copies; m; m = m->next)
        if (m->pending == EXIT_NORMAL && m->end <= pc && m->first
            && ops[m->first - 1].id == OP(POP_EXCEPT)) return true;
    for (const py_try_region *tr = c->tries; tr; tr = tr->next)
        for (const exception_handler *h = tr->handlers; h; h = h->following)
            if (h->first <= pc && pc + 1 < h->end && ops[pc + 1].id == OP(RETURN_VALUE)) return true;
    py_reason(c->result, ops + pc, "3.11 copies only the implicit return None behind a finally copy");
    return false;
}
bool py_k86_input_op(py_source *s, const py_code *c, uint32_t pc)
{
    if (!s || !c || pc >= c->norm.count || c->view.mode != PY(14)) return true;
    const py_op *p = c->norm.ops + pc;
    if (p->id != OP(LOAD_CONST) || p->arg >= c->view.metadata.const_count) return true;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return true; /* the readers judge it */
    if ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG) && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
        && d.int64_value >= 0 && d.int64_value < 256)
    {
        py_reason(c->result, p, "3.14 loads a small int with LOAD_SMALL_INT, never LOAD_CONST");
        return false;
    }
    return true;
}
static bool k86_varint(const uint8_t *bytes, size_t size, size_t *at, uint32_t *value)
{
    uint32_t x = 0;
    unsigned steps = 0;
    uint8_t b;
    do
    {
        if (*at >= size || ++steps > 6 || x > (UINT32_MAX >> 6)) return false;
        b = bytes[(*at)++];
        x = (x << 6) | (b & 63);
    } while (b & 64);
    *value = x;
    return true;
}
/* The raw handler target (code unit) that covers `unit`: 1 found, 0 none, -1 malformed. */
static int k86_handler(const xxbyte_python_code_view *v, uint32_t unit, uint32_t *target)
{
    size_t at = 0;
    while (at < v->exception_table_size)
    {
        uint32_t start, length, t, d;
        if (!k86_varint(v->exception_table, v->exception_table_size, &at, &start)
            || !k86_varint(v->exception_table, v->exception_table_size, &at, &length)
            || !k86_varint(v->exception_table, v->exception_table_size, &at, &t)
            || !k86_varint(v->exception_table, v->exception_table_size, &at, &d)) return -1;
        if (unit >= start && unit - start < length) { *target = t; return 1; }
    }
    return 0;
}
bool py_k86_not_taken(const xxbyte_python_code_view *v, const py_norm *n, xxdecompiler_unit_code_result *r)
{
    if (!v || !n || v->mode != PY(14) || !v->exception_table_size) return true;
    size_t units = n->units;
    /* Bounded: one table walk per NOT_TAKEN, both bounded by the input sizes the readers admitted. */
    for (uint32_t unit = 1; unit + 1 < units && unit < n->units; unit++)
    {
        uint32_t t = 0, bt = 0;
        if (strcmp(xxbyte_python_opname(v->mode, v->code[unit * 2u]), "NOT_TAKEN") || n->offsets[unit] == PY_NO_INDEX
            || !n->offsets[unit] || n->offsets[unit] >= n->count) continue;
        int own = k86_handler(v, unit, &t);
        if (own <= 0) continue;
        uint32_t branch = (uint32_t)(n->ops[n->offsets[unit] - 1].offset / 2u);
        int before = k86_handler(v, branch, &bt);
        if (before < 0) return false;
        if (before) continue;
        if (t < units && !strcmp(xxbyte_python_opname(v->mode, v->code[t * 2u]), "PUSH_EXC_INFO")) continue;
        py_reason(r, NULL, "3.14 NOT_TAKEN marker of an unprotected branch has a handler that is not a try's");
        return false;
    }
    return true;
}
bool py_k86_cloned_exit(py_source *s, py_code *c, uint32_t pc, uint32_t finish)
{
    if (!s || !c || c->view.mode != PY(11)) return true;
    const py_op *ops = c->norm.ops;
    if (finish == pc + 2 && finish < c->norm.count && ops[pc + 1].id == OP(LOAD_CONST) && ops[finish].id == OP(RETURN_VALUE))
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[pc + 1].arg, &object) == XXBYTE_STATUS_OK
            && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE) return true;
    }
    py_reason(c->result, pc + 1 < c->norm.count ? ops + pc + 1 : NULL, "3.11 clones only the implicit return None as a loop exit");
    return false;
}
int py_k86_finally_join310(py_source *s, const py_code *c, uint32_t begin, uint32_t body_end)
{
    if (!s || !c || c->view.mode != PY(10) || body_end >= c->norm.count || body_end <= begin + 1) return 0;
    const py_op *ops = c->norm.ops;
    uint32_t block = ops[body_end].id == OP(POP_BLOCK) ? body_end : ops[body_end - 1].id == OP(POP_BLOCK) ? body_end - 1 : 0;
    if (!block || block <= begin) return 0;
    uint32_t entries = 0;
    for (uint32_t j = 0; j < c->norm.count; ++j)
    {
        const py_op *q = ops + j;
        if ((q->flags & (PY_JUMP | PY_SETUP)) != PY_JUMP || q->target != block) continue;
        if (!s->work) return -1;
        --s->work;
        if (q->flags & PY_COND) return 0; /* F1's py_f1_finally_pass judges conditional joins */
        ++entries;
    }
    if (!(ops[block - 1].flags & PY_STOP) && (ops[block - 1].flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP) ++entries;
    if (entries < 2) return 0;
    /* Only a table without any line of the body: with lines, F1's rules read them. */
    for (uint32_t j = begin; j <= block; ++j)
    {
        int lined = py_f1_same_line(s, c, j, j);
        if (lined) return lined < 0 ? -1 : 0;
    }
    /* The join runs into a return: without a line of its own the compiler
     * copies it for every entry, so a single shared join had a line. */
    for (uint32_t q = block + 1; q < c->norm.count; ++q)
    {
        if (!s->work) return -1;
        --s->work;
        if (ops[q].flags & (PY_JUMP | PY_SETUP)) return 0;
        if (ops[q].flags & PY_STOP) return ops[q].id == OP(RETURN_VALUE) ? 1 : 0;
    }
    return 0;
}
/* Walk the elements of a loaded container; owner[slot] keeps the highest
 * container slot (plus one) whose elements name the same object as `slot`. */
static bool k86_elements(py_source *s, py_code *c, xxbyte_python_object object, uint32_t container, uint32_t *owner, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET) return true;
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object child;
        uint32_t slot = 0;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK) return false;
        int found = py_shape_constant_slot(s, c, child, &slot);
        if (found < 0) return false;
        if (found && slot < c->view.metadata.const_count && owner[slot] < container + 1) owner[slot] = container + 1;
        if (!k86_elements(s, c, child, container, owner, depth + 1)) return false;
    }
    return true;
}
static bool k86_pool_elements(py_source *s, py_code *c, xdc_arena *a)
{
    if (!s || !c || c->view.mode < PY(6) || c->view.mode > PY(14)) return true;
    uint32_t n = c->view.metadata.const_count;
    if (!n) return true;
    uint8_t *direct = (uint8_t *)xdc_arena_alloc(a, n), *plain = (uint8_t *)xdc_arena_alloc(a, n);
    uint32_t *owner = (uint32_t *)xdc_arena_alloc(a, (size_t)n * sizeof(uint32_t));
    uint32_t *powner = (uint32_t *)xdc_arena_alloc(a, (size_t)n * sizeof(uint32_t));
    if (!direct || !plain || !owner || !powner) goto limit;
    memset(direct, 0, n);
    memset(plain, 0, n);
    memset(owner, 0, (size_t)n * sizeof(uint32_t));
    memset(powner, 0, (size_t)n * sizeof(uint32_t));
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        /* One linear pass, not charged: a module at the edge of the work
         * budget must not tip over on it (width_history plain_45, 3.14). */
        const py_op *op = c->norm.ops + pc;
        if ((op->id == OP(LOAD_CONST) || op->id == OP(KW_NAMES)) && op->arg < n && direct[op->arg] < 2) ++direct[op->arg];
        /* Call keyword names, constant-key-map keys and an import's fromlist
         * are added whole by code generation: no element slots precede them. */
        if (op->id == OP(LOAD_CONST) && op->arg < n
            && !(pc + 1 < c->norm.count && (op[1].raw.id == OP(CALL_FUNCTION_KW) || op[1].raw.id == OP(BUILD_CONST_KEY_MAP)
                || op[1].raw.id == OP(IMPORT_NAME)))) plain[op->arg] = 1;
        if ((op->flags & PY_GEN_SKIP) && op->raw.id == OP(LOAD_CONST) && op->raw_arg < n) { if (!direct[op->raw_arg]) direct[op->raw_arg] = 1; }
        if ((op->flags & PY314_FAST_PATH) && op->raw.id == OP(LOAD_CONST) && op->arg < n) { if (!direct[op->arg]) direct[op->arg] = 1; }
    }
    if (c->view.mode < PY(12))
        for (uint32_t slot = 0; slot < n; slot++)
        {
            xxbyte_python_object object;
            if (!direct[slot]) continue;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                || !k86_elements(s, c, object, slot, owner, 0)) goto limit;
            /* 3.7-3.9: the AST optimizer folds every constant tuple display
             * whole; only a tuple the compiler builds itself (defaults, a
             * starred display's constant run) reaches the peephole fold,
             * which appends one new slot per fold without sharing it. So an
             * element-leaving tuple slot is loaded by exactly one instruction. */
            if (!plain[slot] || (c->view.mode <= PY(9) && direct[slot] != 1)) continue;
            if (!k86_elements(s, c, object, slot, powner, 0)) goto limit;
        }
    else
        /* 3.12+: marshal may write a shared constant as a copy, so compare by
         * value, and only for the slots no instruction loads (compiler output
         * has none but slot zero and 3.14's small ints: the first constant a
         * code object adds takes slot zero even when it is the first element
         * of a tuple folded later, e.g. a default `def f(a=1)` on 3.12-3.14,
         * `a in ('a', 'b')` on 3.14; work/K86/probe/slot0.py). */
        for (uint32_t slot = 0; slot < n; slot++)
        {
            xxbyte_python_object wanted;
            xxbyte_python_object_desc wd;
            if (direct[slot] || !slot) continue;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &wanted) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, wanted, &wd) != XXBYTE_STATUS_OK) goto limit;
            /* Skip the slots judged harmless below before the costly search:
             * a wide module has hundreds of small-int slots on 3.14. */
            if (wd.kind == XXBYTE_PYTHON_OBJECT_NONE || (c->view.mode == PY(14)
                    && (wd.kind == XXBYTE_PYTHON_OBJECT_INT || wd.kind == XXBYTE_PYTHON_OBJECT_LONG))) continue;
            for (uint32_t box = 0; box < n && !owner[slot]; box++)
            {
                xxbyte_python_object object;
                xxbyte_python_object_desc d;
                if (!s->work) goto limit;
                --s->work;
                if (!direct[box] || box == slot) continue;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], box, &object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto limit;
                if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET) continue;
                for (uint32_t i = 0; i < d.count && !owner[slot]; i++)
                {
                    xxbyte_python_object child;
                    if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK) goto limit;
                    if (py314_contains_value(s, child, wanted, 1)) owner[slot] = box + 1;
                }
                if (!s->work) goto limit;
            }
        }
    for (uint32_t slot = 0; slot < n; slot++)
    {
        if (direct[slot] || !owner[slot]) continue;
        {
            /* None is tested without a load (POP_JUMP_IF_NONE and friends). */
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto limit;
            if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) continue;
            /* 3.6 folds unary and binary operations in the peephole pass,
             * which leaves operand slots behind: judge only strings outside
             * the docstring slot, and only for an owner. */
            if (c->view.mode == PY(6))
            {
                if (!slot || (d.kind != XXBYTE_PYTHON_OBJECT_STR && d.kind != XXBYTE_PYTHON_OBJECT_BYTES) || powner[slot]) continue;
                py_reason(c->result, NULL, "only call keyword names, map keys or an import list name a constant no instruction loads");
                return false;
            }
        }
        if (c->view.mode == PY(14))
        {
            /* LOAD_SMALL_INT can name an int slot. */
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto limit;
            if (d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG) continue;
        }
        if (c->view.mode >= PY(12) && slot)
        {
            py_reason(c->result, NULL, "3.12+ removes unused constants: a slot only a loaded container's element names is not compiler output");
            return false;
        }
        if (!powner[slot])
        {
            py_reason(c->result, NULL, "only call keyword names, map keys or an import list name a constant no instruction loads");
            return false;
        }
        if (powner[slot] - 1 < slot)
        {
            py_reason(c->result, NULL, "a folded container's element constant precedes the container in the pool");
            return false;
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
/* Scratch memory is released on return: the source arena only grows,
 * and this check runs for every attempt on a code object. */
bool py_k86_pool_elements(py_source *s, py_code *c)
{
    xdc_arena scratch;
    xdc_arena_init(&scratch, 64u * 1024u * 1024u);
    bool ok = k86_pool_elements(s, c, &scratch);
    xdc_arena_free(&scratch);
    return ok;
}
bool py_k86_else_zone(const xxbyte_python_code_view *v, const py_norm *n, const py_exception *entries, size_t count,
    xxdecompiler_unit_code_result *r)
{
    if (!v || !n || v->mode != PY(11) || !count) return true;
    for (size_t h = 0; h < count; h++)
    {
        uint32_t handler = entries[h].target, first = UINT32_MAX, end = 0;
        bool seen = false;
        if (handler >= n->count || n->ops[handler].id != OP(PUSH_EXC_INFO)) continue;
        for (size_t k = 0; k < count; k++)
        {
            if (entries[k].target != handler) continue;
            if (k < h) { seen = true; break; } /* judged with its first entry */
            if (entries[k].first < first) first = entries[k].first;
            if (entries[k].end > end) end = entries[k].end;
        }
        if (seen || first == UINT32_MAX || end >= handler) continue;
        for (uint32_t pc = 0; pc < n->count; pc++)
        {
            const py_op *p = n->ops + pc;
            if (!(p->flags & PY_JUMP) || p->target < end || p->target >= handler || (pc >= first && pc < handler)) continue;
            py_reason(r, p, "3.11 places a try's else suite before its handlers; no jump from outside the try enters it");
            return false;
        }
    }
    return true;
}
int py_k86_latch311(py_source *s, const py_code *c, uint32_t pc)
{
    if (!s || !c || c->view.mode != PY(11) || !pc || pc >= c->norm.count || c->genexpr) return 0;
    const py_op *before = c->norm.ops + pc - 1;
    if ((before->flags & PY_STOP) || (before->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP) return 0;
    bool conditional = false;
    for (uint32_t j = 0; j < c->norm.count && !conditional; ++j)
    {
        const py_op *p = c->norm.ops + j;
        if (!(p->flags & PY_COND) || !(p->flags & PY_JUMP) || p->target != pc) continue;
        if (!s->work) return -1;
        --s->work;
        conditional = true;
    }
    if (!conditional || py_k84_comprehension(s, c)) return 0;
    int lined = py_f1_same_line(s, c, pc, pc);
    if (lined <= 0) return lined;
    int same = py_f1_same_line(s, c, pc, pc - 1);
    if (same < 0) return -1;
    return same ? 0 : 1;
}
bool py_k86_entry_resume(const xxbyte_python_code_view *v, xxdecompiler_unit_code_result *r)
{
    if (!v || v->mode < PY(11) || v->mode > PY(14) || !v->exception_table_size) return true;
    uint32_t units = (uint32_t)(v->metadata.code_size / 2u), resume = UINT32_MAX;
    /* The prologue (COPY_FREE_VARS, MAKE_CELL, RETURN_GENERATOR, POP_TOP) is
     * short; the first RESUME ends it. */
    for (uint32_t unit = 0; unit < units && unit < 64; unit++)
        if (!strcmp(xxbyte_python_opname(v->mode, v->code[unit * 2u]), "RESUME")) { resume = unit; break; }
    if (resume == UINT32_MAX) return true;
    size_t at = 0;
    while (at < v->exception_table_size)
    {
        uint32_t start, length, target, dl;
        if (!k86_varint(v->exception_table, v->exception_table_size, &at, &start)
            || !k86_varint(v->exception_table, v->exception_table_size, &at, &length)
            || !k86_varint(v->exception_table, v->exception_table_size, &at, &target)
            || !k86_varint(v->exception_table, v->exception_table_size, &at, &dl)) return true; /* judged by the reader */
        /* 3.12+ wraps a generator/coroutine body, RESUME included, in one
         * depth-0 lasti entry (the StopIteration conversion handler). */
        if (start <= resume && v->mode >= PY(12) && (v->metadata.flags & 0x2A0u) && dl == 1u) continue;
        if (start <= resume)
        {
            py_reason(r, NULL, "exception table protects the function's entry RESUME");
            return false;
        }
    }
    return true;
}
static int k86_truth(py_source *s, const py_code *c, uint32_t slot)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (slot >= c->view.metadata.const_count
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return -1;
    switch (d.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_FALSE: return 0;
    case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_ELLIPSIS: case XXBYTE_PYTHON_OBJECT_CODE: return 1;
    case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG:
        if (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) return d.int64_value != 0;
        return d.kind == XXBYTE_PYTHON_OBJECT_LONG && d.count ? 1 : -1;
    case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES: case XXBYTE_PYTHON_OBJECT_TUPLE:
    case XXBYTE_PYTHON_OBJECT_FROZENSET: return d.count != 0;
    default: return -1;
    }
}
static bool k86_simple_lnotab(const py_code *c)
{
    if (c->view.metadata.code_size > 32700u) return false;
    for (size_t i = 0; i < c->view.line_table_size; i++)
        if (c->view.line_table[i] == 255) return false;
    return true;
}
static bool k86_bools(py_source *s, xxbyte_python_object object, uint8_t *found, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 16 || !s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE) *found |= 1;
    if (d.kind == XXBYTE_PYTHON_OBJECT_FALSE) *found |= 2;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET) return true;
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK || !k86_bools(s, child, found, depth + 1)) return false;
    }
    return true;
}
static bool k86_exit_copy310(py_source *s, py_code *c, xdc_arena *a)
{
    if (!s || !c || !c->norm.count || c->view.mode < PY(6) || c->view.mode > PY(12) || c->view.mode == PY(11)) return true;
    const py_norm *n = &c->norm;
    uint8_t *target = (uint8_t *)xdc_arena_alloc(a, n->count + 1);
    if (!target || n->count > s->work) goto limit;
    s->work -= n->count;
    memset(target, 0, n->count + 1);
    for (uint32_t pc = 0; pc < n->count; pc++)
        if ((n->ops[pc].flags & (PY_JUMP | PY_SETUP)) && n->ops[pc].target <= n->count) target[n->ops[pc].target] = 1;
    if (c->view.mode == PY(6))
    {
        /* 3.6 has no AST folding: a negative number is a peephole fold of
         * a unary minus, appended as a fresh slot per fold and never shared
         * (0 of 1298 such slots in the 3.6 standard library are loaded
         * twice, work/K86/probe/p36.py). */
        uint32_t slots = c->view.metadata.const_count;
        uint8_t *loads = (uint8_t *)xdc_arena_alloc(a, (size_t)slots + 1);
        if (!loads) goto limit;
        memset(loads, 0, (size_t)slots + 1);
        for (uint32_t pc = 0; pc < n->count; pc++)
        {
            if (n->ops[pc].raw.id != OP(LOAD_CONST) || n->ops[pc].arg >= slots) continue;
            if (!s->work) goto limit;
            --s->work;
            if (!loads[n->ops[pc].arg]) { loads[n->ops[pc].arg] = 1; continue; }
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], n->ops[pc].arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto limit;
            bool negative = ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
                    && ((d.flags & XXBYTE_PYTHON_OBJECT_NEGATIVE) || ((d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value < 0)))
                || (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT && (d.real_bits >> 63));
            if (negative)
            {
                py_reason(c->result, n->ops + pc, "3.6 folds a negative number into a fresh constant slot per use");
                return false;
            }
        }
    }
    if (c->view.mode == PY(6))
    {
        /* 3.6 adds call keyword names, constant map keys and an import's
         * fromlist at their load, after every constant used before; a bool
         * is never a folded operand, so no bool slot below such a tuple is
         * still unused when it is loaded (0 bool exceptions among 3847 such
         * loads in the 3.6 standard library, work/K86/probe/p36.py). */
        uint32_t slots = c->view.metadata.const_count;
        uint8_t *kind = (uint8_t *)xdc_arena_alloc(a, (size_t)slots + 1), seen = 0;
        if (!kind) goto limit;
        for (uint32_t slot = 0; slot < slots; slot++)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!s->work) goto limit;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto limit;
            kind[slot] = d.kind == XXBYTE_PYTHON_OBJECT_TRUE ? 1 : d.kind == XXBYTE_PYTHON_OBJECT_FALSE ? 2
                : d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET ? 4 : 0;
        }
        for (uint32_t pc = 0; pc < n->count; pc++)
        {
            const py_op *p = n->ops + pc;
            if (p->raw.id != OP(LOAD_CONST) || p->arg >= slots) continue;
            if (kind[p->arg] == 4 && pc + 1 < n->count && (p[1].raw.id == OP(CALL_FUNCTION_KW)
                    || p[1].raw.id == OP(BUILD_CONST_KEY_MAP) || p[1].raw.id == OP(IMPORT_NAME)))
                for (uint32_t slot = 0; slot < p->arg; slot++)
                {
                    if (!s->work) goto limit;
                    --s->work;
                    if ((kind[slot] & 3) && !(seen & kind[slot]))
                    {
                        py_reason(c->result, p, "3.6 adds a keyword-name, key or fromlist tuple after every constant used before it");
                        return false;
                    }
                }
            if (kind[p->arg] & 3) seen |= kind[p->arg];
            else if (kind[p->arg] == 4)
            {
                xxbyte_python_object object;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
                    || !k86_bools(s, object, &seen, 0)) goto limit;
            }
        }
    }
    if (c->view.mode >= PY(7) && c->view.mode <= PY(9) && k86_simple_lnotab(c))
        for (uint32_t pc = 0; pc + 1 < n->count; pc++)
        {
            /* The 3.7-3.9 peephole pass deletes LOAD_CONST <true>;
             * POP_JUMP_IF_FALSE inside one basic block ("while 1"). 3.6 keeps
             * the test of a constant the same pass folded (-1, 2 - 1, (1, 2):
             * tests/python/k82/sources/folded_tests.py), which bytecode cannot
             * tell from a literal, so 3.6 is left out. */
            if (n->ops[pc].raw.id != OP(LOAD_CONST) || n->ops[pc + 1].raw.id != OP(POP_JUMP_IF_FALSE) || target[pc + 1]) continue;
            if (!s->work) goto limit;
            --s->work;
            if (k86_truth(s, c, n->ops[pc].arg) == 1)
            {
                py_reason(c->result, n->ops + pc, "3.7-3.9 delete a true constant's POP_JUMP_IF_FALSE test");
                return false;
            }
        }
    if (c->view.mode < PY(10)) return true;
    /* 3.12 splits RETURN_CONST into two operations: five of them are at
     * most four instructions. */
    bool modern = c->view.mode >= PY(12);
    for (uint32_t pc = 0; pc < n->count; pc++)
    {
        const py_op *p = n->ops + pc;
        if ((p->flags & (PY_JUMP | PY_COND | PY_SETUP)) != PY_JUMP
            || (p->raw.id != OP(JUMP_FORWARD) && p->raw.id != (uint32_t)(modern ? OP(JUMP_BACKWARD) : OP(JUMP_ABSOLUTE)))) continue;
        uint32_t at = p->target, end = UINT32_MAX;
        for (uint32_t j = at; j < n->count && j < at + (modern ? 5u : 4u); j++)
        {
            const py_op *q = n->ops + j;
            if (!s->work) goto limit;
            --s->work;
            if ((j > at && target[j]) || (q->flags & (PY_JUMP | PY_SETUP))) break;
            if (q->id == OP(RETURN_VALUE)) { end = j; break; }
            if (q->flags & PY_STOP) break;
        }
        if (end == UINT32_MAX || (modern && n->ops[end].raw.id != OP(RETURN_CONST))) continue;
        /* The implicit return None stays shared in a few layouts (5 jumps in
         * the 3.10 standard library); only a run returning another value is
         * judged. */
        if (end > at && n->ops[end - 1].id == OP(LOAD_CONST))
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], n->ops[end - 1].arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) goto limit;
            if (d.kind == XXBYTE_PYTHON_OBJECT_NONE) continue;
        }
        py_reason(c->result, p, "3.10/3.12 copy a short return block into every jump to it");
        return false;
    }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
/* Scratch memory is released on return: the source arena only grows,
 * and this check runs for every attempt on a code object. */
bool py_k86_exit_copy310(py_source *s, py_code *c)
{
    xdc_arena scratch;
    xdc_arena_init(&scratch, 64u * 1024u * 1024u);
    bool ok = k86_exit_copy310(s, c, &scratch);
    xdc_arena_free(&scratch);
    return ok;
}
int py_k86_ordered_tuple(py_source *s, const py_code *c, uint32_t pc)
{
    if (!s || !c || pc >= c->norm.count || c->view.mode < PY(7) || c->view.mode > PY(9)) return 0;
    const py_op *op = c->norm.ops + pc;
    if (op->id != OP(LOAD_CONST)) return 0;
    if (pc + 1 < c->norm.count && (op[1].raw.id == OP(CALL_FUNCTION_KW) || op[1].raw.id == OP(BUILD_CONST_KEY_MAP)
            || op[1].raw.id == OP(IMPORT_NAME))) return 0;
    unsigned loads = 0;
    for (uint32_t at = 0; at < c->norm.count && loads < 2; at++)
    {
        if (!s->work) return -1;
        --s->work;
        if (c->norm.ops[at].id == OP(LOAD_CONST) && c->norm.ops[at].arg == op->arg) ++loads;
    }
    return loads > 1;
}
