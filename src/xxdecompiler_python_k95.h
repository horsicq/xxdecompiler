/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K95_H
#define XXDECOMPILER_PYTHON_K95_H
#include "xxdecompiler_python_source.h"
/* K95: the last table-order retry of a 3.10-3.13 function body after
 * py_history_order refused it: the cloned exit spellings of K91 (if/else
 * instead of two returns) where an exit layout proof shows that the compiler
 * of the release generates the same instructions for both spellings.
 * True when the proof and py_scope_order accept one; the tree is then
 * respelled. On false the tree and the result are unchanged. Charges the
 * shared work budget per visited statement, jump and candidate exit. */
bool py_k95_order(py_source *, py_code *);
/* K95: py_plain_chain may print the final "return None" after a chained
 * comparison test as the implicit fall-off only when the true suite ends
 * with its own exit (3.10, 3.12, 3.13: the compiler copies the implicit
 * return into the suite; an explicit return after the if is shared by the
 * suite's fall-through and the false edge). 3.11 keeps its proven rule. */
bool py_k95_chain_falloff(const py_code *, uint32_t failure);
/* K95: print_tidy.c may spell the terminal "return None" of a 3.10-3.13
 * body as the implicit fall-off also when an "if" of the body tests a
 * chained comparison, or the body has an assert statement. The explicit
 * spelling of a fall-off is wrong there: an explicit "return None" has a
 * line of its own, so the compiler shares it instead of copying it (3.12:
 * "if a < b < c: f()" gets a jump over the chain cleanup), and the None it
 * loads is allocated before later constants. The chain recoveries consume
 * only a copied fall-off as the implicit return (py_k95_chain_falloff). */
bool py_k95_chain_implicit(const py_code *);
/* K95: true when the last table-order retry proved that every
 * "LOAD_CONST None; RETURN_VALUE" of this 3.10/3.11 code object is an
 * implicit exit copy (no explicit "return None" in the source), so nested
 * terminal returns may print as the implicit fall-off. */
bool py_k95_copies(const py_source *, const py_code *);
/* K95: a chained comparison that is the last operand of a value "and"/"or"
 * (or of any range that ends at the chain's cleanup): the compiler replaced
 * the jump from the chain's success path to the join by a copy of the
 * join's exit block (at most four instructions ending in RETURN_VALUE), and
 * the range [.., end) ends at the cleanup "SWAP 2; POP_TOP" right before
 * that block. True when [suffix, target) repeats the block at end exactly:
 * the chain is then the range's value and the block is recovered once, at
 * the join. */
bool py_k95_chain_stub(py_source *, const py_code *, uint32_t suffix, uint32_t target, uint32_t end);
/* K95: the false edge of a chained-comparison "if" that is the last statement
 * of an enclosing suite (nested if, last operand of an "and" test) leaves to
 * the enclosing suite's end: py_plain_chain may take failure == end on
 * 3.10-3.13. The copy of the continuation after the cleanup is still
 * compared instruction by instruction with the block at the failure. */
bool py_k95_chain_end(const py_code *, uint32_t failure, uint32_t end);
#endif
