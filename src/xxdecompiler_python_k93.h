/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K93_H
#define XDC_PYTHON_K93_H
#include "xxdecompiler_python_source.h"
struct py_loop;
/* K93: py_legacy_latch_target (K40) for loop bodies over protected code,
 * 3.6-3.9. A plain test (POP_JUMP_IF_FALSE/TRUE, not respelled) at `pc` of a
 * for/while body names the loop header; the body's latch L (`JUMP_ABSOLUTE
 * header`, plain, at loop->latch, behind `pc` and at most `end`) closes the
 * body. The peephole pass threaded the test's jump to the end of the body
 * (the latch) one hop further, to the header: the jump to L and the jump to
 * the header are one continuation. K40 accepts this only when every exception
 * entry covers the whole range [pc, L] uniformly; K93 accepts it when the
 * exception entries covering `pc`, L and the header name the same handlers
 * (one block stack; an inaccessible L is not compared: it never runs),
 * no hidden generator machinery in [pc, L] (a yield expression is an
 * ordinary instruction), 3.6/3.7 two-byte spellings; also in generator
 * functions (not generator expressions); no test of the code object still
 * names a plain unconditional jump (the pass threads every such test).
 * Returns loop->latch, or
 * PY_NO_INDEX. Charges `s->work`. */
uint32_t py_k93_latch_target(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end);
/* K93: the if statement whose test at `test` py_k93_latch_target threaded
 * to the latch `join` (the arm starts at `body`, the range ends at `end`)
 * joins at the latch when K89's loop join holds for the arm: every path from
 * `body` reaches the latch, a jump back to the header (a continue, also from
 * a handler), a return/raise, or a handler dispatch re-raise; try/except
 * setups are followed on both edges; any other block setup, backward or
 * outside edge refuses. Charges `s->work`. */
bool py_k93_latch_join(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t test, uint32_t body,
    uint32_t end, uint32_t join);
/* K93: py_legacy_infinite_loop (K40, `while True:` of 3.8/3.9) in a code
 * object with exception entries: the scope (3.8/3.9, exception entries, no
 * generator expression) and the body proof: every exception entry meeting
 * [header, latch] covers it or lies inside it with its handler (K87's
 * balance; a yield expression is an ordinary instruction), so the loop and
 * its latch have one block stack and every handler of the body is a
 * statement of the body; no jump from outside a handler of the body
 * enters it (only the unwinder does); no test of the code object still names a plain
 * unconditional jump (the peephole pass threads every such test). Charges
 * `s->work`. */
bool py_k93_infinite_scope(const py_code *c);
/* Inside an enclosing loop `outer` the inner loop's exit (latch + 1) lies in
 * front of the enclosing exit: 3.8/3.9 always emit the enclosing body's latch
 * (or the statements that follow) behind the inner loop. */
bool py_k93_infinite_body(py_source *s, const py_code *c, const struct py_loop *outer, uint32_t header, uint32_t latch);
/* K93: in such a code object the instruction at `pc` is an inaccessible
 * latch of the loop at `header`: a plain JUMP_ABSOLUTE to the header behind a
 * return/raise/re-raise or an unconditional jump that no jump, setup or
 * exception entry names (3.9 keeps it behind the RERAISE of a handler
 * dispatch when every path of the body continues or leaves). */
bool py_k93_dead_latch(py_source *s, const py_code *c, uint32_t header, uint32_t pc);
/* K93: py_legacy_protected_loop_tail for generator functions (3.6-3.9),
 * where the legacy dead-code pass does not mark the latch: a try/except that
 * ends a for/while body (its normal exit `JUMP_ABSOLUTE header` in front of
 * the dispatch) is followed by the loop latch L (`JUMP_ABSOLUTE header`)
 * directly behind the dispatch re-raise (3.6-3.8 END_FINALLY, 3.9 RERAISE)
 * of this region, nothing names L (inaccessible) and the FOR_ITER of a for
 * loop exits at L + 1.
 * The normal exit is
 * then the implicit end of the loop body, not a source `continue`. */
bool py_k93_loop_tail(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t dispatch, uint32_t after);
/* K93: py_k83_suspension_except for 3.9. A recovered 3.9 generator,
 * coroutine or asynchronous generator whose only protected regions are
 * try/except statements (SETUP_FINALLY into an exception match, DUP_TOP, or
 * the pops of a bare handler, POP_TOP; no finally suite, whose handler
 * starts with neither, and no with/async with block) spells yield, yield from
 * and await as plain stack instructions, exactly as in an ordinary function,
 * and no cleanup protocol runs on a suspension path. */
bool py_k93_suspension_except(py_source *s, const py_code *c);
/* K93: no POP_JUMP_IF_FALSE/TRUE of the code object names a plain
 * JUMP_FORWARD/JUMP_ABSOLUTE: the 3.6-3.9 peephole pass retargets every such
 * test to the jump's target (unless the line table stops the pass, which only
 * costs a recovery). Gates the K93 routes and K78's protected loop on 3.9.
 * Charges `s->work`. */
bool py_k93_threaded_tests(py_source *s, const py_code *c);
#endif
