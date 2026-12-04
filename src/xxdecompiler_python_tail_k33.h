/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_TAIL_K33_H
#define XXDECOMPILER_PYTHON_TAIL_K33_H
#include "xxdecompiler_python_source.h"
/* True when the instruction leaves an exact bool that a following 3.13
 * POP_JUMP_IF_TRUE/FALSE consumes without a truth test: the compiler keeps
 * that branch outside the comprehension's restore entry. */
bool py_comp_bool_producer(const py_code *, uint32_t);
/* 3.10/3.11: the filter's rejection edge targets the comprehension's final
 * backward jump instead of the loop header (the compiler did not thread it
 * because the two instructions are on different source lines). */
bool py_comp_latch_edge(const py_code *, uint32_t branch, uint32_t header, uint32_t stop);
/* A 3.11 comprehension filter that rejects with a None test jumping to the
 * loop header or to the final backward jump. Returns the accepted
 * (fallthrough) predicate or NULL. */
py_expr *py_comp_none_filter(py_source *, const py_code *, uint32_t branch, uint32_t header, uint32_t stop,
    py_expr *value, bool *latch);
/* Decide the one line layout that reproduces the recorded latch edges, or
 * refuse. Returns true unchanged when no filter has a latch edge. */
bool py_comp_latch_layout(py_source *, const py_code *, py_expr *comprehension);
/* Terms of an OR filter: a truth test, and the term's source spelling for
 * an edge that accepts (or, when accept_edge is false, rejects) when taken. */
bool py_comp_truth_test(const py_op *);
py_expr *py_comp_or_term(py_source *, const py_op *, py_expr *value, bool accept_edge);
/* 3.10/3.11 `while True:` whose literal left no pool slot: the compiler
 * trims trailing unused constants, so the literal was the last constant it
 * allocated. True when every constant referenced at or after the loop marker
 * is also referenced before it. A function body allocates slot zero (docstring
 * or None) before any statement; the caller says so with reserved_zero. */
bool py_loop_literal_trimmed(py_source *, const py_code *, uint32_t loop_pc, bool reserved_zero);
/* Releases whose rotated `while not test:` loops are recovered through the
 * cloned-exit loop proof (3.10 and 3.11 leave a backward conditional latch). */
bool py_loop_negated_entry(const py_code *);
/* The latch of a rotated while loop is the complement of its entry test. */
bool py_loop_latch_complement(const py_op *entry, const py_op *latch);
#endif
