/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K52_H
#define XDC_PYTHON_K52_H
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_compose.h"
/* K52: exit plumbing behind a protected suite, CPython 3.11 to 3.14.
 *
 * From 3.11 the exception table ends a try suite in front of the suite's own
 * non-raising exits: the constant return of a terminal arm, the latch of a
 * loop that ends the suite and the line marker (NOP) that a test at the end
 * of the suite jumps to. A test inside the suite therefore leaves the
 * protected range although its source statement is still the last statement
 * of the try suite.
 *
 * py_k52_try_tail proves that run and returns the first instruction behind
 * it (the logical end of the try suite), or `protected_end` unchanged:
 *  - a jump of the suite enters (protected_end, normal_end];
 *  - every instruction of [protected_end, reach) is a constant return pair,
 *    a lone RETURN_VALUE (its value was computed inside the protected
 *    range), a NOP or an unconditional backward jump into the suite; none of
 *    them is claimed machinery, a suspension, a setup or a handler target;
 *  - nothing outside the suite jumps into the run;
 *  - every table entry that touches the run also covers the first
 *    instruction of the suite and belongs to another handler (an enclosing
 *    protection); the suite's own entries end in front of the run.
 * Such instructions cannot raise, so stating them inside the try suite does
 * not change which handler sees which exception. A marker NOP at the reached
 * target is the compiler's suite end: it is reported in *marker for the
 * caller to claim, and the suite ends behind it. Without a marker a reached
 * constant return is a statement of the suite, except the final
 * `return None` that the suite shares with handlers that all end in an
 * exit. A marker in front of an explicit final `return None` is refused
 * (the exception recovery would drop that statement). */
uint32_t py_k52_try_tail(py_source *, const py_code *, const py_try_region *, uint32_t protected_end,
    uint32_t normal_end, uint32_t *marker);
/* K52: 3.12 and later end no context-manager table entry in front of the
 * normal exit call when the last statement of the with suite is a try: the
 * try suite is covered by its own entry and the with entry resumes behind
 * the handlers. py_k52_with_nested_exit enumerates (through *cursor, start
 * at 0) the ends of try entries directly inside the manager at `depth`
 * whose handler unwinds, through its own `COPY 3; POP_EXCEPT; RERAISE 1`
 * epilogue, into the manager's handler. The caller still has to match the
 * exact exit call at the returned instruction. PY_NO_INDEX ends the walk. */
uint32_t py_k52_with_nested_exit(py_source *, const py_code *, uint32_t body_first, uint32_t handler, uint32_t depth,
    size_t *cursor, uint32_t *dispatch);
/* The exit call found at `begin` behind such a try is the normal completion
 * of the with suite, also when exit calls of pending returns in the try's
 * out-of-line handlers follow it physically: no entry of the manager covers
 * an instruction between `begin` and the try's handler dispatch, so no
 * statement of the with suite follows the try. */
bool py_k52_with_final_exit(py_source *, const py_code *, uint32_t begin, uint32_t dispatch, uint32_t handler, uint32_t depth);
/* K52: a with suite that always returns a value has no normal completion.
 * Its suppression epilogue then resumes at the statement behind the with,
 * which need not be the implicit `return None` (3.10 to 3.14). */
bool py_k52_with_return_resume(py_source *, const py_code *, uint32_t first, uint32_t handler, uint32_t tail);
/* R3: from 3.12 the statements behind such a with are cold blocks: the
 * epilogue jump at `tail` passes the unwind island to `target`, which only
 * that jump enters. A jump of other code into `tail` or into the cold run
 * (any instruction at or behind `target`) means the compiler would have
 * placed the run inline, so the jump cannot be claimed. */
bool py_k52_with_resume_jump(py_source *, const py_code *, uint32_t tail, uint32_t target);
/* K52: an entry of a finally suite that ends where a nested try takes over
 * (the nested handler unwinds into this finally, proven by
 * py_cleanup_nested_protection), or with the jump by which such a handler
 * returns into the still protected suite, is not an exit of the suite: no
 * cleanup copy follows it (3.11 to 3.14). */
struct py_cleanup_region;
bool py_k52_finally_resume(py_source *, const py_code *, const struct py_cleanup_region *, uint32_t end);
#endif
