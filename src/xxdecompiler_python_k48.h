/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K48_H
#define XDC_PYTHON_K48_H
#include "xxdecompiler_python_source.h"
/* K48: unprotected CPython 3.10-3.13 code, round 2. Private interfaces; see
 * docs/PYTHON_K48.md. */

/* Table-order retry with the conditional-value spelling.
 *
 * CPython copies a small exit block (a store followed by a return, or a
 * return alone) into each arm that jumps to it. Recovery then sees
 *     if C: X; T          (T: copied terminal tail)
 *     Y; T
 * and the source may have been "if C: X else: Y" followed by T, or
 * "target = A if C else B" followed by T. Both rewrites below are exact
 * source equivalences (every path executes the same statements in the same
 * order), so they never change meaning; they only change the traversal order
 * that the name/constant table-order proof checks:
 *   - tail factoring: the identical terminal suffix T (ending in return or
 *     raise) of an if body and of the rest of its suite (or of its else
 *     suite) moves behind the if;
 *   - value spelling: "if C: t = A else: t = B" with structurally identical
 *     simple targets becomes "t = A if C else B" (the value is evaluated
 *     before the target in both spellings).
 * Called after the established spelling failed the table-order proof.
 * Applies all rewrites, runs py_scope_order again and keeps them only when
 * that proof now holds; otherwise every change is undone. Only CPython
 * 3.10-3.13 code objects without exception-table entries are considered.
 * Returns true when the rewritten tree passes the table-order proof. */
bool py_k48_value_spelling(py_source *, py_code *);

/* Statement test "if not a and b ...:". CPython compiles the negated first
 * term as a true-jump to the same false target as the following terms, so
 * the conjunction starts with POP_JUMP_IF_TRUE. When the next test of the
 * same expression run leaves to that target too, the first term becomes
 * "not a" and py_tail_condition lifts the remaining terms (it already
 * negates later true-jumps). Identity/membership true-jumps keep their own
 * proof (their negation is spelled with another opcode). Only unprotected
 * CPython 3.10-3.13 code objects. Returns 1 with *value, *body and *target
 * updated when at least one more term was lifted, 0 when not applicable (no
 * change), -1 on a proof or work failure. */
int py_k48_negated_and(py_source *, py_code *, size_t index, uint32_t pc, uint32_t *body, uint32_t *target,
    uint32_t end, py_expr **value, py_loop *, unsigned depth);

/* A "from __future__ import annotations" annotation is stored as the text the
 * compiler's unparser produced. Printing it verbatim is faithful only when
 * the text is one expression in that canonical spelling; a crafted string
 * could otherwise inject source. Accepts a conservative subset:
 *   expr := term (" | " term)* ; term := atom ("." NAME | "[" list "]")*
 *   atom := NAME | None | True | False | "..." | ["-"] DIGITS | 'text' | "[" [list] "]"
 *   list := expr (", " expr)*
 * (names are identifiers, not keywords; string literals hold printable ASCII
 * without quotes or backslashes; at most 1024 bytes and 32 nesting levels). */
bool py_k48_annotation_text(const char *text);

/* If arm whose own end is an unconditional jump to the if/else join J
 * (branch_join): CPython threads a nested jump to that arm-end jump straight
 * to J. Every forward jump inside [body, target - 1) that targets J is
 * pointed back at the arm-end jump while the arm is recovered (jumping to a
 * jump to J is jumping to J), then restored. Otherwise this is
 * py_k42_yes_arm. Only unprotected CPython 3.10-3.13 code objects. */
bool py_k48_yes_arm(py_source *, py_code *yes, size_t index, uint32_t pc, uint32_t body, uint32_t target,
    uint32_t yes_end, uint32_t end, bool eligible, bool branch_join, py_expr **stack, size_t *top, py_loop *,
    unsigned depth, uint32_t *join);

/* py_k42_threaded_join: the alternative [first, join) of an if/else whose
 * last instruction is a frame exit (return/raise) still ends at `join` when
 * at least one of its own forward jumps targets `join` and none of them
 * leaves past it or goes backward (a nested test threaded to the join). */
bool py_k48_alternative_join(py_source *, const py_code *, uint32_t first, uint32_t join);

/* "assert a and b", "assert a or not b", ...: a decision of two or more
 * tests whose failure exit is the LOAD_ASSERTION_ERROR at the test's
 * target and whose success exit is the target of the last test (the
 * instruction before LOAD_ASSERTION_ERROR). The tests reduce to and/or with
 * negated operands as in the statement decision reducer (never a negated
 * identity/membership/None leaf). Called at the first test with its value on
 * the stack. Returns last + 1 (the index of the last test plus one) with
 * *test the assertion condition and *success its success target, 0 when not
 * applicable (no change), -1 on a proof or work failure. Only unprotected
 * CPython 3.10-3.13 code objects. */
int py_k48_assert_chain(py_source *, py_code *, size_t index, uint32_t pc, uint32_t end, py_expr *value,
    py_loop *, unsigned depth, py_expr **test, uint32_t *success);

/* py_branches_loop_guard: inside a nested arm of a CPython 3.10-3.13
 * infinite loop, a true-jump over a straight suite ending in return or raise
 * (the instruction before `target`, with target <= end) is "if not test:
 * suite"; the fallthrough edge is the suite, the taken edge skips it. */
bool py_k48_terminal_arm(const py_code *, uint32_t target, uint32_t end);

/* CPython 3.10/3.11 value "a and b and ... and z or d" (or the dual
 * "a or ... or z and d"): every leading term pops with a false-jump (true-jump)
 * to the start T of d, the last term z is kept by JUMP_IF_TRUE_OR_POP
 * (JUMP_IF_FALSE_OR_POP) at T - 1 to the join K. A true-jump among the
 * and-terms cannot come from source (a value-context `not` is UNARY_NOT).
 * At the first test with its value `value` on top of `stack`/`top`: returns
 * K with *result the combined expression (the caller pushes it after popping
 * nothing more), 0 when not applicable, -1 on a proof or work failure. Only
 * unprotected code objects. */
int py_k48_value_chain(py_source *, py_code *, size_t index, uint32_t pc, uint32_t end, py_expr *value,
    py_expr **stack, size_t top, py_loop *, unsigned depth, py_expr **result);

/* A recovered decision operand may be spelled "not value": false for an
 * identity/membership comparison (including None tests), whose negation the
 * AST optimizer turns into another opcode. */
bool py_k48_negatable_value(const py_expr *);

/* py_clone_exits: true when the conditional jump at j (exit copy `copy`)
 * belongs to the entry test run of a rotated while loop: a backward
 * conditional jump b with j < L = target(b) <= b < copy, where every
 * instruction strictly between j and L is an expression or a conditional
 * jump (no store, pop, frame exit or unconditional jump). */
bool py_k48_rotated_entry(py_source *, const py_norm *, uint32_t j, uint32_t copy);
#endif
