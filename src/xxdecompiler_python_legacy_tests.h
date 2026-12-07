/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_LEGACY_TESTS_H
#define XXDECOMPILER_PYTHON_LEGACY_TESTS_H
#include "xxdecompiler_python_source.h"
/* Lift an admitted legacy comparison test, including its middle-value
 * cleanup, without changing the instructions or bypassing input proofs. */
int py_legacy_chain_test(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_expr **, uint32_t *, uint32_t *, py_loop *, unsigned);
/* Lift a conjunction at an old top-tested loop header. */
int py_legacy_while_test(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, uint32_t *, uint32_t *, py_loop *, unsigned);
/* Legacy releases with the same forward pop-test/value-arm protocol. */
bool py_legacy_value_tests(const py_code *);
/* A legacy test leaf must survive the compiler's constant/context folding. */
bool py_legacy_test_operand(py_source *, const py_code *, const py_expr *);
/* A compiler constant cannot be recovered as a loaded identifier. */
bool py_legacy_test_names(py_source *, const py_code *);
/* A legacy formal parameter cannot bind the compiler's __debug__ constant. */
bool py_legacy_test_parameters(py_source *, const py_code *, size_t *, size_t);
/* Compiler latch after a tail while whose false exit was threaded through
 * the enclosing latch. Returns the dead boundary, or PY_NO_INDEX. */
uint32_t py_legacy_while_latch(py_source *, const py_code *, const py_stmt *);
/* Require a post-recovery physical-line proof for the peephole-dependent
 * legacy tests. The marker is private to the first normalized instruction. */
void py_legacy_test_lines_mark(const py_code *);
/* Same marker during legacy normalization, before a py_code view exists. */
void py_legacy_test_lines_norm(const py_norm *);
bool py_legacy_test_lines_used(const py_code *);
void py_legacy_test_lines_restore(const py_code *, bool);
#endif
