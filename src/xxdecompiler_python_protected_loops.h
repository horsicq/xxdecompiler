/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_PROTECTED_LOOPS_H
#define XDC_PYTHON_PROTECTED_LOOPS_H
#include "xxdecompiler_python_compose.h"
/* A terminal normal for suite can cycle only through validated handlers. */
bool py_protected_loop_for(py_source *, const py_code *, uint32_t);
/* Recognize the iterator discard below a pending protected return value. */
bool py_protected_loop_return(py_source *, const py_code *, const py_loop *, uint32_t, uint32_t);
/* Handler membership for a terminal normal for suite, absent from its normal loop forest. */
bool py_protected_loop_handler(py_source *, const py_code *, const py_loop *, uint32_t);
/* Keep the unprotected normal suffix in an enclosing proven infinite loop. */
bool py_protected_loop_continuation(py_source *, const py_code *, const py_try_region *, const py_loop *, uint32_t, uint32_t);
/* Membership of a validated inline handler island in a terminal for suite. */
bool py_protected_loop_island(py_source *, const py_code *, uint32_t, uint32_t);
/* A bare handler evaluates a return value before POP_EXCEPT and ends with
 * SWAP 2; POP_TOP; RETURN_VALUE at the handler boundary. */
bool py_bare_handler_return_tail(py_source *, const py_code *, const py_try_region *, const exception_handler *);
#endif
