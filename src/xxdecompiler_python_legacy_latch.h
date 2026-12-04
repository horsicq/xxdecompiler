/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_LATCH_H
#define XDC_PYTHON_LEGACY_LATCH_H
#include "xxdecompiler_python_compose.h"
/* Threaded loop-tail tests of CPython 3.6-3.9 (K40).
 *
 * An `if` that is the last statement of a loop body jumps, when its test
 * fails, to the loop latch. The peephole pass threads that edge to the
 * latch's own target, so the test jumps backward to the loop header:
 *
 *     for x in xs:            FOR_ITER
 *         if t(x):            POP_JUMP_IF_FALSE  -> FOR_ITER
 *             use(x)          ...
 *                             JUMP_ABSOLUTE      -> FOR_ITER   (latch)
 *
 * py_legacy_latch_target returns the latch index for such a conditional
 * jump at pc, PY_NO_INDEX otherwise. The redirection is exact: the latch is
 * verified to be an unconditional jump to the same header with no other
 * effect, it lies after the test inside the current recovery range, and the
 * typed dataflow has already proven equal stack depths on both edges. A body
 * recovered that way ends at the latch, which is where the code generator
 * placed the false edge before threading. Protected code, generators and
 * comprehension scopes keep their own established proofs. */
uint32_t py_legacy_latch_target(const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end);
/* The same threading through the forward jump that ends an if body which has
 * an else suite: the last test of that body jumps, when it fails, straight to
 * the jump's target behind the else suite. The recovery range of such a body
 * ends at that jump, so a test whose target lies beyond the range and equals
 * the target of the unconditional jump at `end` really ends at `end`.
 * Returns `end`, or PY_NO_INDEX. */
uint32_t py_legacy_join_target(const py_code *c, uint32_t pc, uint32_t end);
/* Join proof for a body recovered up to such a jump: every path from the test
 * at `first` stays inside [first, join], returns or raises, or continues at
 * the jump `join` or at that jump's own target. */
bool py_legacy_threaded_join(py_source *s, const py_code *c, uint32_t first, uint32_t join);
/* An if body inside a loop that ends with a jump to the loop header is either
 * `...; continue` or the body of an if/else at the loop tail whose forward
 * jump was threaded. Both spell the same instructions unless a test inside
 * the body was threaded as well: one hop takes it to the latch, while a real
 * `continue` would have taken it to the header. Such a test proves the else
 * suite [target, latch). `tail` is the jump that ends the body. */
bool py_legacy_else_latch(const py_code *c, const struct py_loop *loop, uint32_t body, uint32_t tail, uint32_t target, uint32_t end);
/* A plain 3.6-3.9 body where `if test: pass` (a false-jump to the very next
 * instruction) may be recovered as that statement. */
bool py_legacy_empty_if(const py_code *c);
/* Appends "if test: <kind>" to c, where kind is a statement without operands
 * (PS_PASS, PS_CONTINUE). False at an allocation limit. Works for every
 * release: the range recovery builds its guard statements here so that its
 * own recursive frame holds no extra code-sized local. */
bool py_legacy_guard_statement(py_source *s, py_code *c, py_expr *test, py_stmt_kind kind);
/* Either of the two, the loop latch first. */
uint32_t py_legacy_threaded_target(const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end);
#endif
