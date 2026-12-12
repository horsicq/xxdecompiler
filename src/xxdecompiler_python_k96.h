/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K96_H
#define XDC_PYTHON_K96_H
#include "xxdecompiler_python_source.h"
/* K96: py_legacy_placement for a module or class body (3.6-3.9) whose last
 * top-level statement is a constant-test loop that never completes
 * (py_legacy_infinite_end: no else, no break). The compiler appends the
 * implicit exit `LOAD_CONST None; RETURN_VALUE` to every module and class
 * body that does not end in a return; behind such a loop nothing reaches it,
 * exactly as behind the same loop at the end of a function, so the function
 * slot (SLOT_EXIT) explains it. Charges `s->work`. */
bool py_k96_body_exit(py_source *s, const py_code *c);
/* K96: the latch of a constant-test loop `while 1: pass` (3.6-3.9) whose
 * body has no instruction: the single plain JUMP_ABSOLUTE that the loop
 * statement `loop` owns names itself (the body is empty, the header is the
 * latch). PY_NO_INDEX otherwise. K63's provenance climb positions the empty
 * body (`pass`) and the loop header there. Charges `s->work`. */
uint32_t py_k96_empty_latch(py_source *s, const py_code *c, const py_stmt *loop);
struct py_loop;
/* K96: py_legacy_empty_arm57 (K57, an empty first suite `if t: pass` with an
 * else: the test POP_JUMP_IF_FALSE names the else, the suite is the single
 * relative JUMP_FORWARD over it) for 3.6-3.9 code objects with exception
 * entries (not generators), which K57 leaves alone. The same spelling facts
 * (raw operands, no jump names the JUMP_FORWARD, K82's loop rule, a proven
 * test operand), and the test, the jump and the else start lie under the same
 * handler multiset: the jump does not leave a protected block. The join was
 * already proven by the caller's join chain. Adds the `pass` statement to
 * `yes` and marks the line proof (the `pass` line is the jump's line). */
bool py_k96_empty_arm(py_source *s, py_code *c, py_code *yes, py_expr *test, uint32_t pc, uint32_t body, uint32_t target,
    uint32_t yes_end, uint32_t join, const struct py_loop *loop);
/* K96: the join of an if statement without an else (its test at `pc` names
 * `join`, the end of the arm) in 3.6-3.9 protected code that the normal
 * flow graph does not order (a finally or handler suite entered only by the
 * unwinder has no postdominator facts): [pc, join) is straight forward code,
 * every jump in it stays in (its pc, join], no setup, return, raise or
 * generator machinery, one handler multiset over [pc, join], and nothing
 * outside [pc, join) enters (pc, join) by a jump, setup or exception entry.
 * Every path from the test then reaches `join`. Charges `s->work`. */
bool py_k96_local_join(py_source *s, const py_code *c, uint32_t pc, uint32_t end, uint32_t join);
/* K96: the FOR_ITER gate (natural loop member) for a 3.6-3.9 for loop over
 * protected code whose normal body never reaches a latch: the body
 * (header, end) is a forward graph that ends in return/raise on every path
 * (like py_shape_for_terminal), the handler blocks of the try statements
 * of the body are islands whose only backward jumps are continues to the
 * header, every try statement that starts in the body ends in it, its
 * exception entries unwind inside the body, and nothing outside enters the
 * body except through the header. Not for generators, with/finally
 * cleanups or except*. Charges `s->work`. */
bool py_k96_for_terminal(py_source *s, const py_code *c, uint32_t header);
/* K96: a jump to the header of such a for loop (py_k96_for_terminal) from a
 * handler block of a try statement of its body is a source `continue`. */
bool py_k96_handler_continue(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc);
/* K96: `return value` inside a for loop of a 3.8/3.9 code object with
 * exception entries (K42's SWAP 2 / POP_TOP / RETURN_VALUE pops the iterator;
 * raw ROT_TWO, POP_TOP, RETURN_VALUE): only the iterator is below the value
 * (expression_base 1), the instruction in front is no block exit or
 * rotation of an unwinding protocol, no exception entry covers the three
 * instructions or the one in front, none starts in them, no jump enters
 * them, and the loop header is a normal-flow loop or py_k96_for_terminal.
 * Charges `s->work`. */
bool py_k96_for_return(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end);
/* K96: the plain-graph join proofs (py_branches_join, py_shape_loop_join,
 * py_k82_break_join) for an if statement of a 3.6-3.9 code object that has
 * exception entries elsewhere: no exception entry covers or enters the
 * branch range [first, max(end, join + 1)) (widened to the enclosing loop's
 * header and latch), and no setup, handler or cleanup instruction lies in
 * it, so the normal flow graph describes every path. Not for generators,
 * with/finally cleanups or except*. Charges `s->work`. */
bool py_k96_plain_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const struct py_loop *loop);
/* K96: the first arm [body, target) of a 3.6-3.9 if/else may not end in the
 * re-raise of a handler dispatch (END_FINALLY, 3.9 RERAISE): the compiler
 * always emits the arm's jump over the else suite behind it (the peephole
 * pass keeps it). True when that jump is missing: the branch is no if/else
 * statement (K66 jump edits of a try exit). */
bool py_k96_open_arm(const py_code *c, uint32_t body, uint32_t target, bool orelse);
#endif
