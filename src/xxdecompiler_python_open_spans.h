/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_OPEN_SPANS_H
#define XDC_PYTHON_OPEN_SPANS_H
#include "xxdecompiler_python_source.h"
/* K47: open spans of 3.10-3.13 code objects that own exception entries.
 *
 * An open span is a run of whole source statements in which no exceptional
 * transfer can tell one instruction from another:
 *  - every instruction is reachable through ordinary edges from the entry;
 *  - every instruction has the same innermost protected suite, where the
 *    extent of a suite is the hull of all table entries that share one
 *    handler (so a line-dependent table gap stays inside its suite) and the
 *    innermost suite may be "none";
 *  - inside a suite an instruction is covered by that suite's own entry, or
 *    it is one of the release's non-raising compiler edges in a table gap
 *    (NOP from 3.11, unconditional jump from 3.12, popping test on 3.13);
 *    all entries of a suite agree on depth and lasti and entries never
 *    overlap, otherwise the whole code object is not offered;
 *  - no instruction is a handler target or exception, cleanup or suspension
 *    machinery, and nothing that only a handler reaches jumps into the run
 *    behind its first instruction.
 * Such a run means exactly what it means in a code object without an
 * exception table (inside a suite: at that position of the suite), so it may
 * be offered to the unprotected region proofs (K42 and later) through a
 * private code view without exception entries. Generators, coroutines and
 * other releases are never offered.
 *
 * py_open_span is called by recover_range at a statement boundary (empty
 * expression stack, no pending protocol state). A run inside a suite is
 * offered only while that suite's own try/with region is being recovered;
 * at the first instruction of a statement that is not entered yet the same
 * instructions are the protected statement itself. The established
 * recovery keeps priority: the span is first probed with the ordinary code
 * view and left alone when that proves statements. Only a refused statement
 * run is recovered through the exception-free view, and only up to the last
 * statement boundary that view reached. Every declined probe restores all
 * instruction claims, edge annotations, exception claims, diagnostics and
 * every code object (with its descendants) the probe may have created.
 *
 * Returns the end of the instructions whose statements were appended to the
 * code (always behind pc), 0 when the ordinary recovery continues unchanged
 * at pc, and PY_NO_INDEX on a work/allocation limit. */
uint32_t py_open_span(py_source *, py_code *, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, py_loop *loop, unsigned depth);
/* Proof only: the end of the run starting at pc inside [pc, end), or pc when
 * no instruction may be offered. *ok is false after a work/allocation limit.
 * The entered-suite rule belongs to py_open_span. Exposed for the direct C
 * tests. */
uint32_t py_open_span_end(py_source *, const py_code *, size_t index, uint32_t pc, uint32_t end, bool *ok);
/* Guard of a recovered body. It refuses with a named reason and returns
 * false; it holds for every code object, with or without spans.
 *
 * 3.13 clause-end latch: CPython 3.13 turns `if test: suite` at the end of a
 * loop body into an inverted test with one backedge, also when the suite
 * ends in `continue`. A forward test that skips an explicit `continue` and
 * lands on the adjacent implicit latch is the end of an enclosed clause (for
 * example the `else` of a try statement). The flattened spelling compiles to
 * different code. */
bool py_open_span_guards(py_source *, const py_code *);
/* Guard of a body that is published at its creation site (not detached).
 *
 * 3.12 shared tail: an unconditional jump and another ordinary jump share one straight effectful
 * tail in front of two adjacent `return None` copies and more code follows.
 * The explicit-return spelling makes the compiler clone the tail per arm.
 * The detached path already refuses this history; a module body recovered
 * through open spans publishes such a function at its creation site. The
 * diagnostic keeps the wording of that refusal. Returns false after setting
 * the reason; the printer then keeps the body a marked fallback. */
bool py_open_span_site(py_source *, const py_code *);
#endif
