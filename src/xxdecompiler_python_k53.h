/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K53_H
#define XDC_PYTHON_K53_H
#include "xxdecompiler_python_source.h"
/* K53: unprotected CPython 3.10-3.13 code, round 3, and table order on
 * 3.10-3.14. Private interfaces; see docs/PYTHON_K53.md. */

/* Rotated compound while loop ("while a and b:") whose body ends in a
 * statement that joins at the end of the body: an if/else arm or a false
 * test of the last if jumps forward to the first instruction of the cloned
 * condition run (the latch test). That instruction is the body's own end,
 * and CPython never targets it with a continue (a continue jumps back to the
 * loop header). True only for a forward jump at j with body <= j < tail whose
 * target is exactly tail. */
bool py_k53_body_join(const py_code *, uint32_t j, uint32_t body, uint32_t tail);

/* Conditional value after an earlier if statement of the same suite whose
 * body leaves through continue or break on every path. The value is single
 * entry: no jump from outside [first, join) reaches (first, join]. CPython
 * 3.10-3.13 code objects without exception-table entries, cleanups or
 * generator machinery only. */
bool py_k53_loop_exit_entry(py_source *, const py_code *, const py_stmt *prior,
    uint32_t first, uint32_t pc, uint32_t join);

/* Table order: a with statement's normal exit calls __exit__ with None
 * arguments, and an async with awaits __aenter__ with a None send value.
 * CPython 3.10-3.14 allocate that None where the code generator emits the
 * exit: after the body. On 3.14 the traversal also models the exits that a
 * return/break/continue unwinds; on 3.10-3.13 those statements keep the
 * established traversal (no None claim), so a with whose body unwinds before
 * its end still fails the proof there. True for every CPython 3.14 code
 * object (the established model) and for 3.10-3.13 function bodies; module
 * and class bodies of 3.10-3.13 keep the established traversal. */
bool py_k53_with_none_mode(const py_code *);

/* Table-order retry with the try/except/else spelling (CPython 3.11-3.14).
 * From 3.11 on, CPython emits a try statement's else suite before its
 * handlers, so "try: B / except E: H / else: X" allocates X's names and
 * constants before H's, while "try: B / except E: H" followed by X allocates
 * them after. When every handler body leaves on every path (return, raise,
 * continue or break), both spellings are the same program. For each such try
 * (no else, no finally, not except*), a prefix of the following statements
 * becomes its else suite, longest first. Only statements that produce no
 * exception-table entries of their own move (no try/with/finally/match,
 * async for, await, yield or comprehension), and never a "return None"
 * (line-dependent implicit exit copies), because those would be laid out
 * among the handlers differently in the two spellings. The first arrangement that passes py_scope_order is kept;
 * otherwise every change is undone. Function bodies only. Bounded by a quarter of the remaining
 * work (at most 262,144 units), 32 try statements and 64 attempts. */
bool py_k53_try_else(py_source *, py_code *);

/* Table order: a named except handler ("except E as name") ends with
 * "name = None; del name"; CPython 3.10-3.14 allocate that None after the
 * handler body, or earlier where a return, break or continue inside the
 * body unwinds the handler (a literal return value loads after the
 * cleanup, any other value before it). True for CPython 3.10-3.14 function
 * bodies (CO_OPTIMIZED, not a class body). */
bool py_k53_handler_none_mode(const py_code *);

/* Table order: CPython 3.10-3.13 fold constant expressions in the AST, so
 * "return <constant>" (or a bare return) is a literal return that loads its
 * value after the unwound cleanups. True only on 3.10-3.13. */
bool py_k53_folded_return(const py_code *, const py_stmt *);

/* Statement decision of three or more tests whose last test leaves the
 * suite on true ("if a or not b or not c:", "if a and b and not c:"). The
 * compiler emits "not c" in a jump context as c with its exits swapped; the
 * reducer then spells the last operand "not c". Only a forward
 * POP_JUMP_IF_TRUE in an unprotected CPython 3.10-3.13 code object; the
 * caller also excludes identity/membership/None leaves (their negation is
 * another opcode). */
bool py_k53_last_not(const py_code *, uint32_t test, uint32_t target, uint32_t end);

/* "if a <= b < c: S" followed by a continuation T, where S ends in a frame
 * exit (return/raise) and so has no join jump. Layout: the comparison tests
 * (each but the last jumps to the cleanup POP_TOP of the duplicated middle
 * operand), S right after the last test, the cleanup pop, then T. The last
 * test leaves to T itself or to an identical copy (at most 8 instructions,
 * ending in a frame exit) of T's small start that the compiler placed after
 * another frame exit. Single entry is proven for the tests, the cleanup, S
 * and the copy; S is acyclic and its edges stay inside it. S must not end
 * with the same two instructions as any frame exit of the continuation: then
 * S may end in the compiler's copy of a shared exit, which is the if/else
 * layout with a join, a different spelling. A module or class
 * body is accepted only when S ends in raise. On 3.13 the decision's line
 * marker NOP must precede S (it is claimed); without it S shares the
 * decision's line, which the printer cannot spell. Unprotected CPython
 * 3.10-3.13 only. Returns 1 with *after = the cleanup + 1 (T is recovered by the
 * caller; the copy is claimed), 0 when the shape does not apply, -1 on an
 * allocation/work failure. */
int py_k53_chain_terminal(py_source *, py_code *, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, size_t *top, py_loop *loop, unsigned depth, uint32_t *after);

/* Table order: true when the statement unwinds an open named handler (a
 * return inside one, or a break/continue inside one that is inside the
 * innermost loop) and its cleanup None is modelled there. A return of None is
 * excluded: CPython copies the implicit None exit per predecessor, so such a
 * return may be a copy, not a source statement. */
bool py_k53_handler_unwinds(py_source *, const py_code *, const py_stmt *, unsigned depth, unsigned loop);

/* Whether the traversal models named-handler cleanup None for this code
 * object: CPython 3.10-3.14, except when a try else suite or a handler body
 * ends in "return None". CPython copies the implicit None exit per
 * predecessor, so such a suite can be a spelling of a copied exit; the
 * established traversal (which does not model the handler None) stays. */
bool py_k53_handler_model(py_source *, const py_code *);

/* Copied value tail of an expression statement at the end of a scope:
 * "f(a, x if c else y)" followed by the implicit return. CPython 3.10-3.13
 * copy the small exit "CALL; POP_TOP; return None" into both arms. Besides
 * the call/operator continuation instructions, the tail may end in POP_TOP,
 * LOAD_CONST None, RETURN_VALUE (length counts the instructions already
 * matched from the end: 1 for the None load, 2 for the pop). The caller
 * still requires identical instructions in both copies. */
bool py_k53_tail_op(py_source *, const py_code *, const py_op *, uint32_t length);

#endif
