/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K87_H
#define XDC_PYTHON_K87_H
#include "xxdecompiler_python_source.h"
/* K87: a 3.6-3.9 Boolean decision (the test operands from `first` up to the
 * suite entry `end`) in a code object with exception-protected regions. The
 * legacy compiler spells the decision exactly as in unprotected code when
 * every instruction of the span has the same protecting block (or none):
 * no block setup or close (SETUP_*, POP_BLOCK, POP_EXCEPT, END_FINALLY,
 * BEGIN_FINALLY, CALL_FINALLY, POP_FINALLY, WITH_CLEANUP_*), no handler
 * machinery or hidden cleanup instruction, no exception-match comparison
 * (COMPARE_OP 10 and above, JUMP_IF_NOT_EXC_MATCH), no
 * BUILD_TUPLE_UNPACK_WITH_CALL, and no handler that starts inside the span.
 * The Boolean reducer (branches.c) then proves the decision graph itself.
 * Charges `s->work`; false on any other shape. */
bool py_k87_legacy_decision(py_source *s, const py_code *c, uint32_t first, uint32_t end);
/* K87: py_k84_jump_not for a 3.7-3.9 decision whose span
 * py_k87_legacy_decision proved in protected code: the jump compiler spells
 * `not x` by inverting the jump of x (not for an identity, membership or
 * rich comparison of operator 6 and above, nor a `not not x`, which folds).
 * `leaf` false (an inner Boolean node) is always invertible. */
bool py_k87_jump_not(const py_code *c, uint32_t test, bool leaf, bool invert_none);
/* K87: py_compose_join for 3.6-3.8 code that also follows the exception
 * edge of every try/except block setup (3.6/3.7 SETUP_EXCEPT, 3.8
 * SETUP_FINALLY into a DUP_TOP or POP_TOP dispatch). The legacy compiler
 * ends a try statement with its dispatch END_FINALLY, and the arm's exit jump
 * that follows is emitted even when the body and every handler leave by
 * return or raise: such an arm reaches its join only through the dispatch.
 * Every visited instruction lies in [first, end); every path reaches `join`
 * or ends in RETURN_VALUE / RAISE_VARARGS; `join` must be reached. */
bool py_k87_protected_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join);
/* K87: py_legacy_join_target for 3.6-3.8 spans that
 * hold whole try statements. The peephole pass threads an inner test that
 * names the enclosing arm's exit jump through that jump. The test at `pc`
 * names exactly the target of the plain jump at `end`, which lies behind
 * `end`; every exception entry meeting the span covers it whole or lies
 * inside it with its handler. Returns `end` or PY_NO_INDEX. */
uint32_t py_k87_threaded_target(py_source *s, const py_code *c, uint32_t pc, uint32_t end);
/* K87 (3.6-3.8): every try statement with an else suite inside the finally
 * statement's try suite has a try suite, handlers and an else suite that all
 * reach their end, so both exit jumps are present and place the else suite. */
bool py_k87_finally_else(py_source *s, const py_code *c, const py_stmt *first);
/* K87 (3.6-3.8): the bare handler range [first, end) lies inside the finally
 * suite of every legacy cleanup region it meets in a way py_k69_overlap does
 * not accept; no edge of it leaves that suite and it does not return.
 * 3.9: the range meets no cleanup region (the 3.10-3.13 overlap test). */
bool py_k87_finally_handler(py_source *s, const py_code *c, uint32_t first, uint32_t end);
/* K87 (3.6-3.8): keep the source owners of [first, end) before the cleanup
 * planner claims the recovered finally suite; py_k87_owner returns the owner
 * of an instruction, the kept one when the planner erased it. */
void py_k87_keep_owners(py_source *s, py_code *c, uint32_t first, uint32_t end);
uint32_t py_k87_owner(const py_code *c, uint32_t pc);
/* K87 (3.9/3.10): a with suite returns the constant loaded at `finish` behind
 * the exit call, and suppression resumes at `tail`, which only the
 * suppression epilogue enters. */
bool py_k87_with_constant_resume(py_source *s, const py_code *c, uint32_t first, uint32_t handler, uint32_t finish, uint32_t tail);
/* K87 (3.10): a with suite that ends in a raise has no normal cleanup copy;
 * every edge of [body_first, handler) stays inside it and suppression resumes
 * at `tail`, which only the epilogue enters. */
bool py_k87_with_terminal(py_source *s, const py_code *c, uint32_t first, uint32_t body_first, uint32_t handler, uint32_t tail);
/* K87 (3.6-3.10): the block setup at `pc` inside the protected suite
 * [first, end) runs under the outer handler that protects the instruction in
 * front of it, and its own handler lies inside the suite. */
bool py_k87_setup_in_suite(py_source *s, const py_code *c, uint32_t pc, uint32_t first, uint32_t end);
/* K87 (3.11/3.12): a try statement with a bare handler inside while loops
 * only; its suite falls through to the instruction behind its protected
 * range, which lies inside those loops. Returns that join or PY_NO_INDEX. */
struct py_try_region;
uint32_t py_k87_bare_while_join(py_source *s, const py_code *c, const struct py_try_region *r);
/* K87 (3.10-3.12): the final module `return None` at `pc` is reached by at
 * least two edges; only a source statement keeps it shared: `pass`. */
bool py_k87_root_shared_exit(py_source *s, const py_code *c, uint32_t pc);
/* K87 (3.11/3.12): the unprotected gap [control, normal_end) behind a try
 * suite in a for loop is a break reached by a conditional of the suite,
 * followed only by latches to the loop header. */
struct py_loop;
bool py_k87_break_gap(py_source *s, const py_code *c, const struct py_try_region *r, const struct py_loop *loop,
    uint32_t control, uint32_t normal_end);
/* K87 (3.11/3.12): the if statement at `first` in a for loop joins at the
 * plain latch `join`; its other arm is a break; every other edge stays in
 * [first, end) and moves forward. */
bool py_k87_break_arm_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const struct py_loop *loop);
/* K87 dead source (3.6-3.8): in the unreachable block [first, end) the
 * instructions from the first line marker on are source; returns that
 * position, or `end` when there is none or the rest is not plain code. */
uint32_t py_k87_dead_split(py_source *s, py_code *c, uint32_t first, uint32_t end);
void py_k87_dead_source_note(py_source *s, py_code *c, uint32_t first, uint32_t end);
bool py_k87_dead_source(const py_code *c, uint32_t pc);
/* Every dead source instruction is owned by a recovered statement. */
bool py_k87_dead_source_owned(const py_code *c);
/* K87 (3.6-3.8): py_k75_for_latch for a body with exception-protected code:
 * the inaccessible JUMP_ABSOLUTE in front of the exit is the only edge back
 * to the FOR_ITER, and every exception entry starting in the body has its
 * handler there. */
bool py_k87_for_latch(py_source *s, const py_code *c, uint32_t header);
/* K87 (3.6/3.7): the SETUP_EXCEPT/SETUP_FINALLY at `at` has no POP_BLOCK (its
 * suite always leaves) and its handler starts before `normal`. */
bool py_k87_closed_setup(py_source *s, const py_code *c, uint32_t at, uint32_t normal);
/* K87 (3.6/3.7): the end of a bare handler that returns behind a try suite
 * that always leaves, inside a for loop with an inaccessible latch
 * (py_k87_for_latch): that latch; otherwise `end`. */
uint32_t py_k87_handler_return_end(py_source *s, const py_code *c, const struct py_try_region *r, uint32_t first, uint32_t end);
/* K87 (3.6/3.7): py_k78_return_latch for the bound above. */
bool py_k87_return_latch(py_source *s, const py_code *c, uint32_t pc);
/* K87 (3.10): py_k66_with_return_marker without a reason: false when that
 * proof would refuse the constant return behind the with statement. */
bool py_k87_with_marker_ok(py_source *s, const py_code *c, uint32_t first, uint32_t finish);
#endif
