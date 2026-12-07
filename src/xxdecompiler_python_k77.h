/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K77_H
#define XDC_PYTHON_K77_H
#include "xxdecompiler_python_source.h"
/* K77: CPython 3.6/3.7 branch and loop regions that contain or lie inside
 * complete try/except, with and try/finally statements.
 *
 * True when operations [first, end] form a block-balanced region: every
 * try/except statement and every proven shared cleanup statement of the code
 * object is either completely inside (first, end], or has none of its
 * boundaries in [first, end] (the region lies in one of its suites or outside
 * it), and no jump from outside enters (first, end]. Such a region has one
 * run-time block stack at `first` and at `end`, so a threading proof that
 * only relates the jump at `first` to the unconditional jump at `end` does
 * not depend on the blocks in between. */
bool py_k77_balanced(py_source *, const py_code *, uint32_t first, uint32_t end);
/* A plain test jump at `pc` that names the header of its for/while loop was
 * threaded there through the loop's latch: the `if` it opens ends at the
 * latch. Returns the latch, or PY_NO_INDEX. Protected 3.6/3.7 code only. */
uint32_t py_k77_threaded_target(py_source *, const py_code *, const struct py_loop *, uint32_t pc, uint32_t end);
/* Suspension (yield, yield from, await) below a with or try/finally statement.
 * The 3.6-3.8 compilers emit YIELD_VALUE/YIELD_FROM as ordinary stack
 * instructions: no block, marker or table entry depends on the suspension,
 * so the shared-cleanup plan applies to generator code unchanged.
 * py_k77_suspended_plan: the plan may consider this generator code object
 * (it holds at least one YIELD_VALUE or YIELD_FROM instruction).
 * py_k77_suspension: the recovered generator owns at least one proven shared
 * cleanup statement and every exception entry was claimed by a statement. */
bool py_k77_suspended_plan(const py_code *);
bool py_k77_suspension(py_source *, const py_code *);
/* The `if` opened at `first` joins at the unconditional jump `join`, and
 * every path of its balanced body (normal paths and the handlers of the
 * statements inside) ends in return/raise/re-raise or continues where that
 * jump finally leads. The peephole pass threaded the body's own exits past
 * `join`, so `join` does not postdominate the test in the normal graph. */
bool py_k77_threaded_join(py_source *, const py_code *, uint32_t first, uint32_t join);
/* A 3.6/3.7 `for` loop whose normal body paths all leave (return, raise,
 * break): the only routes back to FOR_ITER, if any, run through the handlers
 * of try statements inside the body, and the latch in front of the loop's
 * POP_BLOCK is inaccessible. The normal-flow loop forest cannot see such a
 * loop. py_k77_for: `header` is such a FOR_ITER (it exits to the POP_BLOCK
 * behind an unconditional JUMP_ABSOLUTE to itself, every try statement that
 * starts in the body ends in the body, and nothing outside jumps into the
 * body). py_k77_for_member: operation `pc` lies in a handler of a try
 * statement of that loop body, or is the loop's own latch. */
bool py_k77_for(py_source *, const py_code *, uint32_t header);
bool py_k77_for_member(py_source *, const py_code *, uint32_t header, uint32_t pc);
/* The jump at `tail` ends a handler suite and names the target of the
 * unconditional JUMP_ABSOLUTE at `join`, the end of its try statement: the
 * peephole pass threaded the handler's normal exit through that jump. A
 * source `continue` in a handler is CONTINUE_LOOP on 3.6/3.7, never this. */
bool py_k77_same_exit(const py_code *, uint32_t tail, uint32_t join);
/* Constant-test loops (`while True:`) in protected 3.6/3.7 code. The loop
 * block of the SETUP_LOOP at `setup` ends at the POP_BLOCK in front of its
 * target; static counting of SETUP_LOOP/POP_BLOCK pairs is wrong once other
 * blocks close inside the body. py_k77_infinite_scope: the code object may
 * use the constant-loop recovery. py_k77_loop_pop: that POP_BLOCK when it is
 * inaccessible (it follows the unconditional latch and no jump names it: a
 * tested loop leaves through its POP_BLOCK), or PY_NO_INDEX. */
bool py_k77_infinite_scope(const py_code *);
uint32_t py_k77_loop_pop(py_source *, const py_code *, uint32_t setup, uint32_t end);
/* try/except statements inside a 3.6/3.7 finally suite. A suite the plan
 * admits holds no RETURN_VALUE, so every SETUP_EXCEPT inside it keeps exactly
 * one END_FINALLY (the end of its handler dispatch; the peephole pass deletes
 * that instruction only behind a return). Called for each operation of the
 * suite with the count of open dispatches: returns true when the operation
 * is such a SETUP_EXCEPT or the END_FINALLY that closes one, and updates the
 * count. The suite's own END_FINALLY is the first one met with a zero count. */
bool py_k77_suite_try(const py_code *, uint32_t pc, unsigned *open);
/* 3.6: every UNARY_NOT instruction must be owned by a `not` expression of
 * the recovered statement tree. The 3.6 whole-test proof finds the surviving
 * instruction of a `not` by that ownership; when a suite was recovered more
 * than once the instruction can keep the identity of a discarded expression,
 * and a value-level `not` (the last operand of `a and not b`) would be
 * printed as the jump-level test of a nested `if`. False refuses the code
 * object (reason set). */
bool py_k77_not_owned(py_source *, const py_code *);
/* The jump at `tail` ends a handler suite and still names `join`, the end of
 * its try statement, although `join` holds an unconditional JUMP_ABSOLUTE
 * to an earlier instruction. The peephole pass rewrites that exit to the
 * absolute address whenever the address fits the operand bytes the exit
 * has. True when the pass ran (no 255 byte in the line table), the address
 * fits, and the exit is still the unthreaded spelling. */
bool py_k77_unthreaded_exit(py_source *, const py_code *, uint32_t tail, uint32_t join);
/* 3.6-3.9: the compiler numbers cell variables and free variables in sorted
 * name order (`dictbytype` sorts the symbol names). A code object whose
 * co_cellvars or co_freevars is not strictly ascending was not emitted by
 * it, and the recovered source would compile to the sorted tables. R6 has
 * the same rule for detached comprehension children; K57 has it for the
 * children of opaque parents. False refuses the code object (reason set). */
bool py_k77_cell_order(py_source *, const py_code *);
#endif
