/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_PROOF_H
#define XDC_PYTHON_LEGACY_PROOF_H
#include "xxdecompiler_python_source.h"
bool py_legacy_proof_prepare(py_source *s, py_code *c);
bool py_legacy_proof_finish(py_source *s, py_code *c);
/* 3.6 only: a not inside and/or must be a real UNARY_NOT; splits a plain
 * "if a and not b:" into nested ifs, refuses every other jump-level not. */
bool py_legacy_proof_not(py_source *s, py_code *c);
/* R6: the same check for the element and filters of a 3.6 comprehension child. */
bool py_legacy_proof_comp_not(py_source *s, py_code *c, const py_expr *e);
/* 3.6-3.9: refuses a body whose single-line statements would switch the
 * compiler's peephole pass off while it holds peephole-folded defaults. */
bool py_legacy_proof_lines(py_source *s, py_code *c);
int py_legacy_proof_collection(py_source *s, xdc_writer *w, py_expr *e, unsigned depth);
bool py_legacy_proof_keyword_literal(const py_source *s, const py_expr *dict);
bool py_legacy_proof_handler_return(const py_code *c, uint32_t first, uint32_t end);
int py_legacy_proof_loop(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_loop *outer, unsigned depth, uint32_t *after);
py_expr *py_legacy_proof_tuple(py_source *s, py_code *c, py_expr *e, const py_op *call);
/* 3.6-3.9: the compiler leaves the selected constant return of a truthy
 * constant conditional followed by its dead constant else return, while the
 * condition constant keeps the earlier pool slot. */
bool py_legacy_folded_true_return(py_source *s, const py_code *c, uint32_t pc);
/* A truthy constant conditional statement keeps its true arm, a jump over
 * the dead else arm and its final POP_TOP after the peephole pass deletes
 * the constant test. */
bool py_legacy_folded_true_stmt(py_source *s, const py_code *c, uint32_t pc, uint32_t *condition_slot);
#endif
