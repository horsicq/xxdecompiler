/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_WHILE_H
#define XDC_PYTHON_LEGACY_WHILE_H
#include "xxdecompiler_python_compose.h"
/* Constant-test loops of CPython 3.6-3.9 (K40): "while 1:" and "while True:".
 *
 * 3.6 and 3.7 keep the loop block: SETUP_LOOP, the body, the latch and a
 * POP_BLOCK that no edge reaches (the test that would have jumped to it is
 * not emitted, or LOAD_CONST True with its POP_JUMP_IF_FALSE is deleted by
 * the peephole pass and leaves True in co_consts). 3.8 and 3.9 emit only the
 * body and the latch. In both forms the loop is left by break, return or
 * raise only; a conditional edge out of the body is a tested loop and is not
 * this shape.
 *
 * py_legacy_infinite_anchor names the POP_BLOCK of such a 3.6/3.7 loop so the
 * dead-block pass can account for it: the block is that single instruction,
 * the latch before it returns to the instruction after SETUP_LOOP and
 * SETUP_LOOP targets the instruction after it (no else suite).
 *
 * py_legacy_infinite_loop recovers the statement at pc when the region is
 * exactly that shape: 1 recovered (*after is the first instruction behind
 * the loop), 0 not this shape, -1 refused with a reason. The body is
 * recovered through the shared range recovery with an ordinary loop frame,
 * so break, continue and threaded tail tests keep their established proofs.
 * The test is printed as the True constant when the table holds one (3.6 and
 * 3.7 leave it there), as 1 otherwise before 3.8 and as True from 3.8 on,
 * where neither spelling leaves a trace; the table-order proof and the strict
 * comparator decide. Protected code and generator-expression scopes keep
 * their own proofs. */
bool py_legacy_infinite_anchor(const py_code *c, uint32_t pop);
int py_legacy_infinite_loop(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    struct py_loop *outer, unsigned depth, uint32_t *after);
/* True when every loop from `loop` outward is a 3.8/3.9 while loop: those
 * keep nothing on the value stack, so a for loop inside them still owns the
 * only iterator and its `return value` discards exactly that one. */
bool py_legacy_test_parents(const py_code *c, const struct py_loop *loop);
/* The last instruction of a recovered constant-test loop statement that no
 * break leaves, or PY_NO_INDEX: such a statement cannot fall through. */
uint32_t py_legacy_infinite_end(py_source *s, const py_code *c, const py_stmt *st);
#endif
