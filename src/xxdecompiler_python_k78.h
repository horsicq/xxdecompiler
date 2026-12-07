/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K78_H
#define XDC_PYTHON_K78_H
#include "xxdecompiler_python_compose.h"
/* A legacy try starting at the loop header has its normal exit threaded
 * directly back to that same setup. Raw block replay remains mandatory. */
bool py_k78_try_header(const py_code *, const py_try_region *, const py_loop *, uint32_t, uint32_t);
/* An unbound handler's restored tail names the exact enclosing while header. */
bool py_k78_bare_loop(py_source *, const py_code *, const py_try_region *, const exception_handler *);
uint32_t py_k78_handler_bound(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
/* A bare return deletes its own cleanup but leaves the for latch emitted at
 * the try's normal-path label. The latch is consumed by the enclosing loop. */
bool py_k78_return_latch(py_source *, const py_code *, uint32_t);
bool py_k78_return_loop_tail(py_source *, const py_code *, const py_try_region *, const py_loop *);
bool py_k78_handler_tails(py_source *, py_code *, py_stmt *, const py_try_region *, const py_loop *);
/* Recover the loop around a legacy try at its constant-test header. */
int py_k78_protected_loop(py_source *, py_code *, size_t, uint32_t, uint32_t, py_loop *, unsigned, uint32_t *);
/* I12: K78's raw handler-header facts and line-proof mark for a protected
 * 3.6/3.7 constant loop admitted by K77's route (SETUP_LOOP at setup, loop
 * exit at exit). True when not applicable. */
bool py_k78_loop_facts(py_source *, py_code *, uint32_t, uint32_t);
/* The old shared-cleanup compiler allocates its normal-entry None before
 * the final suite. 3.8 uses BEGIN_FINALLY instead. */
bool py_k78_cleanup_none(const py_code *);
bool py_k78_handler_none(const py_code *);
bool py_k78_cleanup_constants(py_source *, const py_code *);
/* Final raw spelling facts of legacy protected loops, after shared admission. */
bool py_k78_input(py_source *, const py_code *);
/* A protected legacy for-else retains both its exhaustion POP_BLOCK and
 * SETUP_LOOP's boundary after the else suite. K66 checks the recovered pair. */
bool py_k78_protected_else(const py_norm *, const uint32_t *, const uint32_t *, uint32_t, size_t *);
#endif
