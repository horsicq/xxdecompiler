/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K81_H
#define XDC_PYTHON_K81_H
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_compose.h"
/* K81: CPython 3.6/3.7 exception-protected regions (see docs/PYTHON_K81.md).
 *
 * py_k81_binding: a bound handler (`except E as name:`) whose suite cannot
 * complete normally. The compiler still emits the name cleanup and the
 * handler's exit jump behind the suite:
 *   3.6, suite ends in RAISE_VARARGS:  POP_BLOCK, POP_EXCEPT, LOAD_CONST None,
 *        [cleanup:] LOAD_CONST None, STORE name, DELETE name, END_FINALLY, jump
 *   3.6, suite ends in RETURN_VALUE:   the peephole pass removed the three
 *        unreachable instructions in front of the cleanup label
 *   3.7, suite ends in RETURN_VALUE or RAISE_VARARGS: [POP_BLOCK, LOAD_CONST
 *        None,] cleanup, END_FINALLY, POP_EXCEPT, jump (the bracketed pair is
 *        removed behind a return)
 * `setup` is the SETUP_FINALLY of the binding, `bound` the first operation
 * behind the handler (the next handler header or the END_FINALLY that ends
 * the dispatch). True when the handler is exactly one of these spellings,
 * its last operation is the plain exit jump (left to the try recovery, which
 * relates it to the statement's join), every path of the suite ends in a
 * return or raise, and nothing outside the handler enters it. `*pop` is the
 * dead POP_EXCEPT, or PY_NO_INDEX when the pass removed it. */
bool py_k81_binding(py_source *, const py_code *, uint32_t setup, uint32_t bound, const py_expr *name, uint32_t *pop);
/* The exit jump of a handler admitted by py_k81_binding inside the body of
 * the `for` loop at `header`. The normal graph does not reach it (the name
 * cleanup in front of it is entered by the unwinder only), so the loop's
 * dominance scan cannot see it as a member; the try recovery owns it. */
bool py_k81_handler_exit(py_source *, const py_code *, uint32_t header, uint32_t pc);
/* K69's pre-peephole label (py_k69_label) for more handler spellings. The
 * try body leaves through a raw JUMP_ABSOLUTE that names the target of the
 * dead JUMP_FORWARD at the statement end: the pass threaded the body exit
 * through that jump, which is the end of an enclosing `if` arm. K69 admits
 * the statement when every handler is unbound and ends in POP_EXCEPT and the
 * same absolute jump. Here a handler may also be bound (K69's completing
 * spelling or py_k81_binding, exit jump equal to the body's), end in a
 * return without any restored exit, or end in a raise in front of the dead
 * POP_EXCEPT and the same absolute jump. Returns the label (the statement
 * end) or PY_NO_INDEX. */
uint32_t py_k81_label(py_source *, const py_code *, const py_try_region *, uint32_t normal_end);
/* The second label spelling of py_k81_label: the statement end `join` is a
 * raw JUMP_ABSOLUTE to an earlier instruction (it was threaded through the
 * loop latch after the exits in front of it), and the handler exit names
 * `target`, a later raw JUMP_ABSOLUTE to the same instruction. */
bool py_k81_same_label(const py_code *, const py_try_region *, uint32_t target, uint32_t join);
/* try/except/else on 3.6-3.8: the try body leaves through a raw JUMP_FORWARD
 * to the instruction behind the dispatch (`first`), and every handler that
 * completes leaves through its own raw JUMP_FORWARD to one later label. The
 * operations in between are the else suite. Handlers may be unbound, bound
 * (K69's or py_k81_binding's spelling), bare (last), or end in a return or
 * raise; at least one of them has to reach the label. Exception entries and
 * shared cleanup statements lie wholly inside the suite or outside it, the
 * body exit is the only edge into it and no edge leaves it except to the
 * label. Returns the label (the end of the else suite) or 0. */
uint32_t py_k81_else(py_source *, const py_code *, const py_try_region *, uint32_t first, uint32_t end);
/* Facts of a 3.6/3.7 try statement that the block-stack proof of reachable
 * code does not see. Returns the refusal reason, or NULL; admits nothing.
 * Body exit: a JUMP_FORWARD to the instruction behind the handlers is not
 * left when that is an unconditional jump whose target address fits, and no
 * else suite starts with a forward unconditional jump.
 * Typed handler without a name: the suite closes no block it did not open
 * and its POP_EXCEPT is not followed by RETURN_VALUE.
 * Bound handler (`except E as name`), every spelling: no POP_BLOCK or
 * POP_EXCEPT inside the suite closes a block the suite did not open. The
 * exit jump behind the name cleanup is the compiler's spelling: not a
 * JUMP_FORWARD to an unconditional jump whose target address fits; a forward
 * JUMP_ABSOLUTE has the unconditional jump it was threaded through at the
 * statement end; for a handler py_k81_binding admits, whose exit is
 * unreachable, a JUMP_FORWARD names an instruction behind the statement that
 * is not RETURN_VALUE, and a backward JUMP_ABSOLUTE has the same witness.
 * `join` is the continuation the try recovery computed; the threading
 * witness is the unconditional jump at the statement end (`r->after` or
 * `join`), searched inside the innermost block only when neither is a jump. */
const char *py_k81_exit(py_source *, const py_code *, const py_try_region *, const exception_handler *, uint32_t join);
#endif
