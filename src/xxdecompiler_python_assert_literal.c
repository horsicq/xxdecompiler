/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_assert_literal.h"
#include "xxdecompiler_python_allocation.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
int py_assert_literal(py_source *s, py_code *c, const py_op *op, py_expr *value, py_expr *cause,
    py_expr **test, py_expr **message)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || op->raw.id != OP(RAISE_VARARGS) || op->raw_arg != 1 || cause || !value) return 0;
    py_expr *error = value;
    *message = NULL;
    if (value->kind == PE_CALL)
    {
        if (value->flags != (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) ? 0u : 8u) || value->count != 1 || value->object || value->b || value->c
            || !value->a || value->a->kind != PE_ASSERT_ERROR || !value->items || !value->items[0]) return 0;
        error = value->a;
        *message = value->items[0];
    }
    if (error->kind != PE_ASSERT_ERROR || error->first_op >= c->norm.count
        || c->norm.ops[error->first_op].raw.id != OP(LOAD_ASSERTION_ERROR)) return 0;
    if (!py_allocation_constants(s, c))
    {
        py_reason(c->result, op, "assertion constant allocation is not proven");
        return -1;
    }
    /* Before 3.12 a false assertion in a nonterminal arm can retain its
     * condition literal. Reuse an existing None slot, so this spelling never
     * introduces False into the pool. Retained scalar history is still
     * discharged by the ordinary table/seed proof. */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12))
    {
        /* In class and module scopes a folded false assertion still owns its
         * source False constant before the message. Use that slot directly
         * instead of the function-scope None spelling. */
        if (c->class_body || !(c->view.metadata.flags & 1u))
            for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
            {
                xxbyte_python_object object;
                xxbyte_python_object_desc d;
                if (!s->work) return -1;
                --s->work;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return 0;
                if (d.kind == XXBYTE_PYTHON_OBJECT_FALSE)
                {
                    *test = py_constant(s, object);
                    return *test ? 1 : -1;
                }
            }
        for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!s->work) return -1;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return 0;
            if (d.kind == XXBYTE_PYTHON_OBJECT_NONE)
            {
                *test = py_constant(s, object);
                return *test ? 1 : -1;
            }
        }
        if (op != c->norm.ops + c->norm.count - 1) return 0;
    }
    /* On 3.12+ the compiler omits the false condition before allocating
     * constants. Message effects and the release's call layout stay intact.
     * A non-class scope (module or type scope) retains a literal False in the
     * constant pool: reference an existing slot and let table order decide;
     * introducing one would shift the original allocation order. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && !(c->view.metadata.flags & 1u) && !c->class_body)
    {
        for (uint32_t slot = 0; slot < c->view.metadata.const_count; slot++)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!s->work) return -1;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return 0;
            if (d.kind == XXBYTE_PYTHON_OBJECT_FALSE)
            {
                *test = py_constant(s, object);
                return *test ? 1 : -1;
            }
        }
        /* Without a False slot the non-optimized scope compiler elides the
         * literal condition constant, so the named spelling is safe. */
    }
    *test = py_new_expr(s, PE_NAME);
    if (!*test) return -1;
    (*test)->text = "False"; (*test)->flags = 1;
    return 1;
}
