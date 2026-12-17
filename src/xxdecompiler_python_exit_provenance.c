/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_exception_tail.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
uint32_t py_legacy_handler_bound(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    uint32_t loop_end = py_tail_legacy_handler_bound(s, c, r, first, end);
    if (loop_end < end) return loop_end;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || py_tail_cleanup_overlap(s, c, first, end)) return end;
    if (first < end && (c->norm.ops[first].flags & PY_STOP)
        && (c->norm.ops[first].id == OP(RAISE_VARARGS) || c->norm.ops[first].id == OP(RERAISE)
            || c->norm.ops[first].id == OP(RETURN_VALUE))) return first + 1;
    for (uint32_t pc = first; pc + 2 < end; pc++)
    {
        if (!s->work) return end;
        --s->work;
        if (c->norm.ops[pc].id != OP(POP_EXCEPT) || c->norm.ops[pc].restore_target != r->dispatch) continue;
        uint32_t bound = PY_NO_INDEX;
        if (c->norm.ops[pc + 1].id == OP(LOAD_CONST) && c->norm.ops[pc + 2].id == OP(RETURN_VALUE))
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc + 1].arg, &object) == XXBYTE_STATUS_OK
                && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE)
                bound = pc + 3;
        }
        else if (pc + 3 < end && c->norm.ops[pc + 1].id == OP(POP_TOP)
            && c->norm.ops[pc + 2].id == OP(LOAD_CONST) && c->norm.ops[pc + 3].id == OP(RETURN_VALUE))
        {
            uint32_t next = pc + 4;
            for (uint32_t j = 0; j < r->first && j < c->norm.count; j++)
                if (c->norm.ops[j].id == OP(FOR_ITER) && c->norm.ops[j].raw.id == OP(FOR_ITER)
                    && c->norm.ops[j].target == next) bound = next;
        }
        if (bound == PY_NO_INDEX) continue;
        bool closed = true;
        for (uint32_t j = first; j < bound; j++)
        {
            if (!s->work) return end;
            --s->work;
            if ((c->norm.ops[j].flags & PY_JUMP) && c->norm.ops[j].target >= bound) closed = false;
        }
        if (closed) return bound;
    }
    return end;
}
bool py_exception_literal_tail(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->cleanups || !r->handlers || !r->handlers->bare || r->handlers->following || first >= end) return false;
    bool entered = false;
    for (uint32_t j = r->first; j < first; j++)
    {
        if (!s->work) return false;
        --s->work;
        if ((c->norm.ops[j].flags & PY_JUMP) && c->norm.ops[j].target >= first && c->norm.ops[j].target < end) entered = true;
    }
    if (!entered) return false;
    for (uint32_t j = first; j < end; j++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->exc_skip[j]) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (j + 1 >= end || c->norm.ops[j].id != OP(LOAD_CONST) || c->norm.ops[j + 1].id != OP(RETURN_VALUE)
            || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[j].arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
        ++j;
    }
    return true;
}
bool py_handler_line_gaps(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) return true;
    for (size_t i = 1; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *a = c->exceptions + i - 1, *b = c->exceptions + i;
        if (a->target != b->target || a->depth != b->depth || a->lasti != b->lasti || !b->first) continue;
        bool gap = a->end + 1 == b->first;
        if (a->end + 2 == b->first && (c->norm.ops[a->end].flags & PY_POP)
            && c->norm.ops[a->end].target == b->first) gap = true;
        py_op *op = c->norm.ops + b->first - 1;
        if (gap && (op->flags & (PY_JUMP | PY_COND)) == PY_JUMP && op->target < a->end) op->cleanup_gap = true;
    }
    return true;
}
bool py_handler_nested_restore(py_source *s, const py_code *c, const py_try_region *r, uint32_t pc)
{
    if (py_tail_cleanup_overlap(s, c, pc, pc + 1)) return false;
    if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10))
        return c->norm.ops[pc].restore_target != PY_NO_INDEX && c->norm.ops[pc].restore_target != r->dispatch;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (!e->lasti || e->depth <= r->depth + 1) continue;
        /* A nested handler's normal restore is just after its protected
         * suite. The exceptional restore belongs to its exact COPY-3 island.
         * Neither restores the enclosing handler's exception state. */
        if (pc == e->end || (e->target + 2 < c->norm.count && pc == e->target + 1
                && c->norm.ops[e->target].id == OP(COPY) && c->norm.ops[e->target].arg == 3
                && c->norm.ops[e->target + 2].id == OP(RERAISE))) return true;
    }
    return false;
}
