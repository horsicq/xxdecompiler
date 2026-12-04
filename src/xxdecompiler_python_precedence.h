/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_PRECEDENCE_H
#define XDC_PYTHON_PRECEDENCE_H
#include "xxdecompiler_python_source.h"
/* Increasing Python grammar binding strength. Yield and named expressions
 * stay enclosed even in the least restrictive expression context. */
enum py_precedence
{
    PP_YIELD, PP_WALRUS, PP_LAMBDA, PP_CONDITIONAL, PP_OR, PP_AND,
    PP_NOT, PP_COMPARE, PP_OR_BITS, PP_XOR, PP_AND_BITS, PP_SHIFT,
    PP_ADD, PP_MULTIPLY, PP_UNARY, PP_POWER, PP_AWAIT, PP_PRIMARY, PP_ATOM
};
unsigned py_expr_precedence(const py_source *, const py_expr *);
bool py_print_operand(py_source *, xdc_writer *, py_expr *, unsigned, unsigned);
bool py_print_none_return(py_source *, const py_stmt *);
bool py_print_implicit_returns(py_source *, const py_code *);
#endif
