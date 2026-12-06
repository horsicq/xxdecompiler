/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K74_H
#define XDC_PYTHON_K74_H
#include "xxdecompiler_python_source.h"
/* K74: CPython 3.6/3.7 pending-exit simulator. BREAK_LOOP and CONTINUE_LOOP
 * unwind the runtime block stack down to their SETUP_LOOP block. The
 * normalizer records the original lexical loop of every exit, the block
 * solver replays the unwind on the original block stack and records every
 * crossed block, and the final proof compares that record with the frame
 * blocks the compiler keeps for the recovered statement. */
#define PY_K74_CHAIN 8u
/* Normalizer: lexical loop facts of the original instructions. `scope` and
 * `pop` are indexed by normalized operation and stay owned by the arena. */
bool py_k74_note(py_norm *, xdc_arena *, const uint32_t *scope, const uint32_t *pop, bool used);
/* A protected setup whose body ends in RETURN_VALUE directly before its
 * handler, reached at operation `pc` with the setup still open. */
bool py_k74_unpopped(const py_norm *, uint32_t setup, uint32_t pc);
/* The compiler's continue target of a loop block: the FOR_ITER that exits
 * to the loop's POP_BLOCK, or the first instruction behind SETUP_LOOP. */
bool py_k74_continue(const py_norm *, const uint32_t *scope, const uint32_t *pop, uint32_t loop, uint32_t pc, size_t *work);
/* Solver: 1 for a normalized CONTINUE_LOOP, 2 for the first half of a
 * normalized BREAK_LOOP pair, 3 for its second half, 0 otherwise. */
unsigned py_k74_exit(const py_norm *, uint32_t pc);
/* SETUP_LOOP operation of an exit, PY_NO_INDEX when unknown. */
uint32_t py_k74_loop(const py_norm *, uint32_t pc);
/* One crossed runtime block, innermost first. `setup` is the SETUP_*
 * operation, `handler` its saved-exception state, `level` the block level
 * and `depth` the value depth before this block is unwound. */
bool py_k74_begin(const py_norm *, uint32_t pc);
bool py_k74_cross(const py_norm *, uint32_t pc, uint32_t setup, bool handler, uint32_t level, int64_t depth);
/* The value depth left by the unwind against the depth at SETUP_LOOP. */
bool py_k74_arrive(const py_norm *, uint32_t pc, int64_t loop_depth, int64_t depth);
/* Values the replayed unwind of this operation removes below its own effect. */
uint32_t py_k74_drop(const py_norm *, uint32_t pc);
/* Final proof: every recorded unwind is owned by a break/continue statement
 * whose enclosing source suites are exactly the crossed blocks, and every
 * other continue statement is an ordinary jump with no suite between it
 * and its loop. */
bool py_k74_statements(py_source *, const py_code *);
/* 3.6/3.7 protected code: no jump targets an unconditional jump whose final
 * address fits the jump's width (the peephole pass threads those). */
bool py_k74_threaded(py_source *, const py_code *);
/* True when the normalizer recorded at least one loop exit. */
bool py_k74_recorded(const py_norm *);
/* True when an exit or block close of this code has no older proof. */
bool py_k74_used(const py_norm *);
#endif
