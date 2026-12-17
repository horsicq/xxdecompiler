/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K42_H
#define XDC_PYTHON_K42_H
#include "xxdecompiler_python_source.h"
/* K42: unprotected CPython 3.10-3.13 branch skeletons, terminal copies and
 * stack shapes. Private interfaces; see docs/PYTHON_K42.md. */

/* CPython 3.10/3.11 copy a small terminal exit block (for example the
 * implicit `return None`) once per predecessor. A conditional jump nested in
 * the arm of an enclosing test can then target a later copy than the arm's
 * own exit. When both copies are byte-identical, jump-free, end the frame and
 * are entered only by jumps, redirecting the nested jump to the enclosing
 * arm's copy changes no execution. The redirected graph must pass the graph
 * and stack-depth dataflow proofs again; otherwise every change is undone.
 * Fully orphaned copies are marked dead machinery and the code object is
 * recorded in s->k42_clones (see py_clone_map).
 * Returns false only on a work limit (the original view is then restored). */
bool py_clone_exits(py_source *, py_code *, const xxbyte_python_code_view *);
/* After recovery: a code object with redirected copies must print its
 * implicit returns (the copies exist only for an implicit exit). */
bool py_clone_spelling(py_source *, py_code *);
/* The implicit-copy bitmap of a code object with redirected copies (matched by
 * its shared normalized ops, so part views resolve too), or NULL. */
const uint8_t *py_clone_map(const py_source *, const py_code *);
/* Printer: false when `st` is a `return None` of a code object with
 * redirected copies whose RETURN_VALUE is not an implicit exit copy (it
 * carries its own source line), so it must stay explicit. True otherwise. */
bool py_clone_implicit_return(py_source *, const py_code *, const py_stmt *);

/* A positive for-body suite [first, end) that is the last statement of the
 * loop body and never falls through to `end`: every path ends in a frame
 * exit, leaves forward past `end` (break / inlined exit copy) or returns to
 * the loop header (continue). Internal cycles need a natural header that
 * dominates their backedge. Returns 1 when proven, 0 otherwise, -1 on a
 * work limit. */
int py_k42_terminal_suite(py_source *, const py_code *, uint32_t first, uint32_t end, const py_loop *);

/* CPython 3.12 threads the false edge of the last nested test of an if arm
 * directly to the enclosing if/else join and drops the arm's own jump. For a
 * statement-level arm [body, target) whose last op ends the frame, every
 * escaping edge of the arm must be a conditional pop-jump to one join J with
 * target < J <= end, the alternative [target, J) must fall into J, and no
 * outside edge may enter (pc, J). Returns J (and the escaping jumps) or
 * PY_NO_INDEX. The arm is then recovered with those jumps aimed at its own
 * end, which in source falls off the arm to the same join. */
uint32_t py_k42_threaded_join(py_source *, const py_code *, uint32_t pc, uint32_t body, uint32_t target,
    uint32_t end, uint32_t *jumps, unsigned *count, unsigned cap);
void py_k42_retarget(py_code *, const uint32_t *jumps, unsigned count, uint32_t target, bool restore);
/* Recover the if arm [body, yes_end) into `yes` (a part view sharing the code
 * object's ops, owners and edges); when `eligible`, first apply the threaded
 * join above (updating *join) and aim the escaping jumps at the arm end for
 * the duration of the arm's recovery only. Kept out of recover_range to keep
 * its recursive frame small. */
bool py_k42_yes_arm(py_source *, py_code *yes, size_t index, uint32_t pc, uint32_t body, uint32_t target,
    uint32_t yes_end, uint32_t end, bool eligible, py_expr **stack, size_t *top, py_loop *, unsigned depth, uint32_t *join);

/* A value return inside nested for loops (no protected code): one
 * `SWAP 2; POP_TOP` pair per enclosing iterator, then RETURN_VALUE. The pair
 * count must equal the iterators of the loop chain and the stack base.
 * Returns the pair count or 0. */
unsigned py_k42_return_pops(const py_code *, uint32_t pc, uint32_t end, const py_loop *);
/* recover_range hook: the return value's iterator pops at pc dominated by the
 * innermost loop header; claims the 2 * expression_base pop ops as machinery. */
bool py_k42_return_claim(py_code *, uint32_t pc, uint32_t end, const py_loop *);

/* 3.10-3.13 peephole folding appends flat scalar tuple constants to the
 * constant pool as a contiguous suffix in code order. Returns the first slot
 * of that suffix, the constant count when there is none, or -1 on a work
 * limit. */
int py_k42_late_tuple_start(py_source *, const py_code *);

/* Table order: item `index` of call `e` is the empty positional tuple of a
 * keyword-only expanded call (3.10-3.13). The compiler folds BUILD_TUPLE 0
 * into the trailing folded-tuple suffix, so the slot is claimed in suffix
 * order without a source position. Returns 1 when handled, 0 otherwise. */
int py_k42_late_empty_tuple(py_source *, const py_code *, const py_expr *e, size_t index,
    uint8_t *constants, const uint8_t *late_tuples, uint32_t *late_next);

/* A None test keeps its operand's first op, so the rotated-while proof can
 * compare the entry test with its cloned latch: 3.11 (K33) and unprotected
 * 3.12/3.13 code (K42). */
bool py_k42_none_origin(const py_code *);

/* `if not a < b < c: suite` and `assert a < b < c[, message]`: every early
 * chain test jumps to one POP_TOP cleanup, the final test jumps on true to the
 * continuation. The failing suite is either one copy after a stub jump, or a
 * small terminal suite copied to both failure edges (byte-identical, jump
 * free). No other edge may enter the region; operands are recovered like
 * py_plain_chain. Returns 1 when recovered, 0 when not this shape, -1 when
 * the shape matched but recovery failed. */
int py_k42_negated_chain(py_source *, py_code *, size_t, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *, unsigned, uint32_t *after);
/* recover_range hook: py_plain_chain, then py_k42_negated_chain (one call keeps
 * the recursive frame unchanged). */
int py_k42_chain(py_source *, py_code *, size_t, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *, unsigned, uint32_t *after);

/* `if a or (b < c < d): body` where the chained comparison follows an initial
 * truth test and its false cleanup either jumps to, or copies, the terminal
 * continuation. Returns 1 when recovered, 0 when not this shape, -1 on a work
 * limit. */
int py_k42_or_chain_if(py_source *, py_code *, size_t, uint32_t pc, uint32_t end, py_expr *value,
    py_loop *, unsigned, uint32_t *after);

#endif
