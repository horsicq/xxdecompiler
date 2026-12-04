/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_precedence.h"
#include <math.h>
#include <string.h>
unsigned py_expr_precedence(const py_source *s, const py_expr *e)
{
    /* BINARY_OP order, shared by all normalized releases. Associativity is
     * applied by the printer at each operand, never by reassociating trees. */
    static const unsigned binary[] = { PP_ADD, PP_AND_BITS, PP_MULTIPLY, PP_SHIFT,
        PP_MULTIPLY, PP_MULTIPLY, PP_MULTIPLY, PP_OR_BITS, PP_POWER, PP_SHIFT,
        PP_ADD, PP_MULTIPLY, PP_XOR };
    for (unsigned depth = 0; e && e->kind == PE_UNPACK; depth++)
    {
        if (depth >= 100) return PP_YIELD;
        e = e->a;
    }
    if (!e) return PP_YIELD;
    switch (e->kind)
    {
    case PE_YIELD: case PE_YIELD_FROM: return PP_YIELD;
    case PE_WALRUS: return PP_WALRUS;
    case PE_FUNCTION: return PP_LAMBDA;
    case PE_CONDITIONAL: return PP_CONDITIONAL;
    case PE_BOOL:
        return e->flags & 16 ? PP_COMPARE : e->text && !strcmp(e->text, "and") ? PP_AND : PP_OR;
    case PE_COMPARE: case PE_COMPARE_CHAIN: return PP_COMPARE;
    case PE_UNARY: return e->text && !strncmp(e->text, "not", 3) ? PP_NOT : PP_UNARY;
    case PE_BINARY: return e->arg < sizeof(binary) / sizeof(*binary) ? binary[e->arg] : PP_YIELD;
    case PE_AWAIT: return PP_AWAIT;
    case PE_ATTR: case PE_SUB: case PE_CALL: return PP_PRIMARY;
    case PE_CONST:
    {
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return PP_YIELD;
        if ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value < 0) return PP_UNARY;
        if ((d.kind == XXBYTE_PYTHON_OBJECT_FLOAT || d.kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT)
            && signbit(d.real)) return PP_UNARY;
        if (d.kind == XXBYTE_PYTHON_OBJECT_LONG && !(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64))
        {
            size_t count = 0;
            int negative = 0;
            if (xxbyte_python_long_digits(s->file, e->object, 0, NULL, 0, &count, &negative) != XXBYTE_STATUS_OK)
                return PP_YIELD;
            if (negative) return PP_UNARY;
        }
        return PP_ATOM;
    }
    default: return PP_ATOM;
    }
}
