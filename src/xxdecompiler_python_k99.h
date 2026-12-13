/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K99_H
#define XDC_PYTHON_K99_H
#include "xxdecompiler_python_source.h"
/* K99: py_values_tail (the copied terminal value tail: a Boolean or
 * conditional value whose join jump the peephole optimizer replaced by a
 * copy of the RETURN_VALUE it named) for 3.6-3.9 code objects without
 * exception entries that are not generators. */
bool py_k99_values_supported(const py_code *c);
/* K99: the 3.6-3.9 chained-comparison stack spellings inside such a value
 * graph: DUP_TOP ROT_THREE before a COMPARE_OP, and the ROT_TWO POP_TOP
 * cleanup a JUMP_IF_FALSE_OR_POP of the chain names. The value recovery of
 * the contracted graph states them; this only lets the walk step over them.
 * Instruction pc lies below end. */
bool py_k99_values_chain(const py_code *c, uint32_t pc, uint32_t end);
/* K99: py_k48_negated_and (`if not a and b:` whose first term jumps on the
 * true value to the else suite) for 3.7-3.9 code objects without exception
 * entries: pc is a raw POP_JUMP_IF_TRUE. */
bool py_k99_negated_and(const py_code *c, uint32_t pc);
/* K99: the term ending at test is a 3.6-3.9 identity or membership
 * comparison (raw COMPARE_OP 6..9), whose negation the compiler folds into
 * the complementary operator. */
bool py_k99_identity(const py_code *c, uint32_t test);
/* K99: a 3.6-3.9 chained-comparison test (py_legacy_chain_test,
 * py_legacy_control_chain) at the end of an enclosing arm, whose false
 * (positive chain) or true (negated chain) exit names `exit` > end because
 * the peephole pass threaded the jump through the arm's own exit jump: the
 * instruction at `end` is a plain forward JUMP_FORWARD/JUMP_ABSOLUTE that
 * names exactly `exit`. Returns end (the effective target), PY_NO_INDEX
 * otherwise. Code objects with exception entries are left alone. */
uint32_t py_k99_chain_thread(py_source *s, const py_code *c, uint32_t exit, uint32_t end);
/* K99: the cleanup jump behind the POP_TOP of such a threaded positive chain
 * (pc): a forward JUMP_ABSOLUTE that names the same threaded exit as the
 * arm's exit jump at `end` (py_k99_chain_thread). */
bool py_k99_chain_cleanup(py_source *s, const py_code *c, uint32_t pc, uint32_t end);
/* K99: the jump `skip` behind the last test of a 3.7-3.9 negated chain
 * (py_legacy_control_chain) normally names the instruction after the
 * cleanup POP_TOP (`next`); when that instruction is itself a plain jump the
 * peephole pass threads `skip` to the same target. True when both are plain
 * unconditional jumps that name the same instruction. */
bool py_k99_chain_skip(const py_code *c, uint32_t skip, uint32_t next);
/* 3.6-3.9 peephole threads a JUMP_IF_*_OR_POP that lands on a conditional
 * jump (same sense: to its target; other sense: past it), so real code never
 * keeps one. True when op `j` is such an unthreaded jump (refuse the value tail). */
bool py_k99_unthreaded(const py_code *c, uint32_t j);
/* 3.6-3.9 only (true elsewhere): a cheap necessary condition of the value-tail walk, charged one unit per
 * instruction before its VALUE_CAP charge: two terminal leaves are reached with no backward or outside jump. */
bool py_k99_values_prescan(py_source *s, const py_code *c, uint32_t pc, uint32_t end);
/* 3.7-3.9 only (true from 3.10): the negated and-test admitted by py_k99_negated_and has a body; its last
 * test does not jump to the very next instruction (an empty body stays with the nested-if proofs). */
bool py_k99_negated_body(const py_code *c, uint32_t target);
#endif
