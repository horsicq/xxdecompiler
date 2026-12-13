/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K100_H
#define XXDECOMPILER_PYTHON_K100_H
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_compose.h"
/* K100 (3.12/3.13): py_skeleton_positive for code objects that own
 * exception entries. In a for-loop body, `if a is/in b: S` with S the rest
 * of the body is laid out as IS_OP/CONTAINS_OP, POP_JUMP_IF_TRUE over a
 * single JUMP_BACKWARD to the loop header, then S. The negated spelling
 * `if not a is b: continue` folds to `a is not b` and cannot be printed.
 * The same shape facts as the unprotected rule hold (raw test, a single
 * backward jump to the enclosing for header, S ends at the loop latch or
 * never falls through, nothing outside jumps into the range), and in
 * addition the test, the jump, the loop header and the latch are covered by
 * the same handler (or none): the if statement is a statement of the loop
 * body itself, not of a try body or handler nested in it. Every exception
 * entry that meets S either lies inside S or has that same handler, and no
 * handler starts at the test or the jump. Returns 1 when the if statement
 * was added, 0 when the shape does not apply, -1 on failure. Charges the
 * shared work budget per visited instruction or block. */
int py_k100_positive(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end, py_expr *test, py_loop *loop,
    unsigned depth);
#endif
