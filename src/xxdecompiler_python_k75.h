/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K75_H
#define XDC_PYTHON_K75_H
#include "xxdecompiler_python_releases.h"
/* K75: inaccessible loop latches of CPython 3.6-3.9.
 *
 * When the last statement of a loop body is terminal (break, return, raise
 * or a jump), the compiler still emits the latch, a plain jump back to the
 * loop header, and nothing reaches it. Without a live back edge the graph
 * has no loop at that header, so the dead-block pass cannot take the latch
 * as loop provenance.
 *
 * py_k75_dead_latch accepts the unreachable single-instruction block `latch`
 * (a backward JUMP_ABSOLUTE, no exception table) when the instruction before
 * it is terminal (BREAK_LOOP, RETURN_VALUE, RAISE_VARARGS or a plain jump)
 * and one of these holds:
 *  - the target is a reachable FOR_ITER (not async) whose exit is the
 *    instruction right after the latch (3.6-3.9 for loop);
 *  - 3.6/3.7: the instruction after the latch is the inaccessible POP_BLOCK
 *    named by py_legacy_infinite_anchor (SETUP_LOOP directly before the
 *    latch target, targeting the instruction after the POP_BLOCK);
 *  - 3.8/3.9, which keep no loop block: the target is a reachable block
 *    start (the constant-test loop header).
 * Everything else keeps the refusal. The loop itself is recovered by the
 * existing loop recoveries and checked by the strict comparison like any
 * other recovered body. */
bool py_k75_dead_latch(py_source *s, const py_code *c, const py_cfg *g, uint32_t latch);
/* 3.8/3.9: true when an inaccessible latch accepted above (PY_LEGACY_DEAD,
 * a JUMP_ABSOLUTE) in (pc, end) returns to pc. Such a header has no live back
 * edge, so py_legacy_infinite_loop asks this instead of the loop matrix; its
 * own shape checks (no conditional exit, breaks only to the exit) still
 * apply. */
bool py_k75_dead_header(py_source *s, const py_code *c, uint32_t pc, uint32_t end);
/* 3.6-3.9: true when the FOR_ITER at header (not async, no exception table)
 * has an accepted inaccessible latch: the instruction just before its exit
 * is a PY_LEGACY_DEAD JUMP_ABSOLUTE back to header. The for-loop recovery
 * uses it in place of natural-loop membership; the body is still recovered
 * and dominance-checked as usual, and that latch is the implicit loop end. */
bool py_k75_for_latch(py_source *s, const py_code *c, uint32_t header);
/* 3.6/3.7: true when the instruction at first is a SETUP_LOOP admitted by
 * py_legacy_loops (PY_LEGACY_LOOP). That block is the loop provenance of a
 * leading loop whose graph has no live back edge (inaccessible latch, or a
 * body that always leaves). */
bool py_k75_leading_loop(py_source *s, const py_code *c, uint32_t first);
/* 3.6/3.7 loop blocks whose latch the peephole pass deleted. After a final
 * return the latch and POP_BLOCK of the body's basic block are removed, so a
 * loop block can end at its SETUP_LOOP target without POP_BLOCK.
 * py_k75_latchless_close is true when `at` is the target of the SETUP_LOOP at
 * `setup` and the instruction before it is RETURN_VALUE (the only
 * instruction after which the pass deletes the rest of the basic block). py_k75_terminal_loop admits a for block with no back edge at
 * all (the body always leaves it): its FOR_ITER exits to the POP_BLOCK at
 * `close`, and only the for statement consumes FOR_ITER and recreates the
 * block. A while block without any back edge keeps the refusal. */
bool py_k75_latchless_close(const py_norm *n, uint32_t setup, uint32_t at);
bool py_k75_terminal_loop(const py_norm *n, uint32_t setup, uint32_t close);
/* 3.6-3.9 `while not test:`: the single header test of an older-compiler
 * while loop is a POP_JUMP_IF_TRUE to the exit. The loop proof is the one
 * for `while test:`; only the printed predicate is negated (through
 * py_branch_condition). Identity and membership comparisons, whose negation
 * the peephole pass folds into the operator, are excluded. */
bool py_k75_negated_header(const py_code *c, const py_op *p, const py_expr *a);
/* 3.6/3.7 tested while loop whose body ends with return: the
 * peephole pass deleted the latch, so the instruction before the exit is
 * that terminal statement, not a jump to the header. True when the test at
 * `test` (header test starting at `header`) leaves to the loop's POP_BLOCK
 * at `exit`, the admitted SETUP_LOOP before `header` targets exit + 1, and
 * the instruction before `exit` is RETURN_VALUE (after a raise the latch
 * survives). The body
 * then covers [test + 1, exit) and has no implicit latch. */
bool py_k75_latchless_while(const py_code *c, uint32_t header, uint32_t test, uint32_t exit);
/* 3.9 assert whose passing jump the peephole pass threaded through the
 * inaccessible jump that follows its raise (a loop latch, or the jump over
 * an else suite): true when the instruction after `raise` is a plain
 * JUMP_ABSOLUTE/JUMP_FORWARD marked PY_LEGACY_DEAD whose target is the
 * assertion's own target, or the target of the later JUMP_ABSOLUTE that the
 * assertion's own target is (the inaccessible jump was threaded through it,
 * the passing jump was not). Placement and the line-table proof own that
 * jump; no later plain jump may return to the same destination (the
 * assertion must aim at the last latch or its own join). A jump that starts a
 * source line is a statement of its own and is refused here. */
bool py_k75_threaded_assert(py_source *s, const py_code *c, uint32_t raise, uint32_t target);
/* 3.6-3.9: *marked is set when a line-table entry starts a line at
 * instruction pc (a compiler epilogue never starts one). False on a work
 * limit or a malformed table; callers then refuse. */
bool py_k75_line_marked(py_source *s, const py_code *c, uint32_t pc, bool *marked);
#endif
