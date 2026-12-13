/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K101_H
#define XXDECOMPILER_PYTHON_K101_H
#include "xxdecompiler_python_source.h"
/* K101: CPython 3.14 unverified objects of real compiled code. All hooks
 * return at once on every other release. */

/* K101: 3.14 compiles a negated identity/membership test in a jump context
 * ("if not (a in b):") as the plain test followed by POP_JUMP_IF_TRUE; it no
 * longer folds it into the opposite operator as 3.13 does. True on 3.14 when
 * the operation before the POP_JUMP_IF_TRUE at pc is an unrewritten IS_OP or
 * CONTAINS_OP (argument 0 or 1) whose spelling equals value's operator, so
 * the branch prints as "not (value)" with the same meaning. */
bool py_k101_inverted_test(py_source *, py_code *, uint32_t pc, const py_expr *value);
/* K101: a 3.14 top-tested while whose last body statement is "if C: S"
 * where S leaves the loop (ends in return/raise, or falls into the loop exit
 * as a break). The compiler inverts that final decision: the test jumps over
 * the interruptible backedge to S, which it places after the backedge and
 * before the loop exit:
 *     first: <test>; POP_JUMP_IF_FALSE exit
 *            <body>; <C>; POP_JUMP_IF_TRUE s   (or _NONE / _NOT_NONE)
 *            JUMP_BACKWARD first               (the latch)
 *     s:     <S>                               (no jump; ends in a frame exit or falls into exit)
 *     exit:
 * Only the final test enters S; nothing else enters the body or S; the body
 * jumps past the exit only to one common break continuation; C is a single
 * proven Boolean producer. Returns 1 with *after set, 0 when the shape does
 * not apply (nothing changed), -1 on a failed recovery (caller falls back). */
int py_k101_tail_while(py_source *, py_code *, size_t index, uint32_t pc, uint32_t end,
    py_expr *test, py_loop *parent, unsigned depth, uint32_t *after);
/* K101: "not value" (a negated condition whose test exits on true), or NULL
 * on allocation failure. */
py_expr *py_k101_not(py_source *, py_expr *value);
/* K101: CPython 3.14 replaces the first of two consecutive STORE_FAST of
 * the same local by POP_TOP (dead store elimination), so the unpack target
 * list "a, _, _ = v" compiles to "UNPACK_SEQUENCE 3; STORE_FAST a; POP_TOP;
 * STORE_FAST _". True on 3.14 when the raw POP_TOP at pc pops an unassigned
 * unpack target, it starts or continues a run of such raw POP_TOPs that ends
 * in a STORE_FAST (plain or the first half of a superinstruction) which
 * stores the next unassigned unpack target; the popped target then becomes
 * that same local (no statement or stack change otherwise). */
bool py_k101_dead_store(py_source *, py_code *, uint32_t pc, py_expr **stack, size_t top);
/* K101: "return value" from an unprotected for loop (SWAP 2; POP_TOP;
 * RETURN_VALUE pops the iterator under the value) in a 3.14 code object that
 * has exception entries elsewhere. True when the loop is the innermost one,
 * the three raw operations are exactly that sequence, no exception entry
 * covers any operation of the loop (header through its normal exit) and no
 * handler or jump target lies in the sequence: the unprotected rule applies
 * unchanged. */
bool py_k101_for_return(py_source *, const py_code *, const struct py_loop *, uint32_t pc, uint32_t end);
#endif
