/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_binding.h"
/* Detached recovery uses the same validated exception protocols as ordinary
 * bodies. Recheck that every table interval and instruction has a claim in
 * this child's own recovery. Parent recovery is neither read nor credited. */
bool py_detached_history(py_source *s, py_code *c)
{
    if (!c->exception_count) return true;
    if (c->state != 2 || !c->exception_claimed || !c->owners) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->print_work) return false;
        --s->print_work;
        if (!c->exception_claimed[i])
        {
            py_reason(c->result, NULL, "detached protected interval has no child-owned protocol claim");
            return false;
        }
    }
    for (size_t i = 0; i < c->norm.count; i++)
    {
        if (!s->print_work) return false;
        --s->print_work;
        if (!c->owners[i])
        {
            py_reason(c->result, c->norm.ops + i, "detached protected instruction has no child-owned source claim");
            return false;
        }
        const py_op *op = c->norm.ops + i;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && (op->flags & PY_JUMP) && op->target < i
            && op->target + 1 < c->norm.count && c->norm.ops[op->target].id == XXBYTE_PYTHON_ID_NOP
            && c->norm.ops[op->target + 1].id == XXBYTE_PYTHON_ID_SETUP_FINALLY)
        {
            py_reason(c->result, op, "detached protected backedge targets an unproven leading loop marker");
            return false;
        }
    }
    return true;
}
