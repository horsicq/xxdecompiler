/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_PY27_PRINT_H
#define XDC_PYTHON_PY27_PRINT_H
#include "xxdecompiler_python_source.h"

/* Private release printer contract for K25 and later recovery stages. These
 * routines require current_code to name a 2.7 code view, use the existing
 * arena/writer/work budgets, and return false for unrepresentable input.
 * A false result can leave partial text: discard the enclosing writer/attempt.
 * They print syntax only. Callers must prove bytecode ownership, evaluation
 * order, signatures and compiler protocols before publishing structured code. */
/* True when the code being printed is a 2.7 view. Safe for printer unit
 * tests that render a detached py_source without a code table. */
static inline bool py27_source_active(const py_source *s)
{
    return s && s->codes && s->current_code < s->count
        && s->codes[s->current_code].view.mode == XXBYTE_PYTHON_MODE(2, 7);
}
bool py27_identifier(const char *, uint32_t flags);
const char *py27_text(py_source *, xxbyte_python_object, bool identifier);
/* str/bytes, unicode, int and long only; recursive containers use the normal
 * py_print_literal dispatcher. LONG always retains its L suffix. */
bool py27_print_literal(py_source *, xdc_writer *, xxbyte_python_object, unsigned depth);
/* Statement emitters include their final newline. NULL denotes an absent
 * operand, never the Python None constant. Items are emitted in source order. */
bool py27_print_print(py_source *, xdc_writer *, py_expr *destination,
    py_expr *const *items, size_t count, bool newline, unsigned depth);
bool py27_print_exec(py_source *, xdc_writer *, py_expr *body,
    py_expr *globals, py_expr *locals, unsigned depth);
bool py27_print_raise(py_source *, xdc_writer *, py_expr *type,
    py_expr *value, py_expr *traceback, unsigned depth);
/* Expression and header fragments; except includes colon, no newline. */
bool py27_print_backquote(py_source *, xdc_writer *, py_expr *, unsigned depth);
bool py27_print_except(py_source *, xdc_writer *, py_expr *type, py_expr *name, unsigned depth);
/* One proven positional parameter tree: PE_NAME leaves, PE_TUPLE branches.
 * Caller checks uniqueness across the whole signature, defaults and varargs. */
bool py27_print_parameter(py_source *, xdc_writer *, py_expr *, unsigned depth);
/* Reproduce 2.7 future flags for detached/opaque modules. Recovered modules
 * retain their proven import instructions and do not synthesize this prelude. */
bool py27_print_future(xdc_writer *, uint32_t flags);
#endif
