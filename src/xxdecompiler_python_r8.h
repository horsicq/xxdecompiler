/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_R8_H
#define XXDECOMPILER_PYTHON_R8_H
#include "xxdecompiler_python_source.h"

/* R8: review refusals. Every function here only refuses; none recovers.
 *
 * py_r8_late_witness (3.6-3.9): K74's threading witness. A jump p names an
 * unconditional jump t although t's final address fits p's width. The
 * 3.6-3.9 peephole pass is one forward pass that moves a jump at most one
 * step, to the current target of the unconditional jump it names, and only
 * when that value fits the jump's width. K74 accepts another unconditional
 * jump q as the witness when q names t or t's final address. This function
 * judges a q that names the final address (`final`):
 * - q in front of t: p's first target was q, and q's first target was t.
 *   Conditional jumps, JUMP_FORWARD and setups are emitted forward only, so
 *   q must lie behind p for them.
 * - q behind t: p's first target was t and q was t's first target (p kept
 *   on t by its width), or q's first target was t through a backward jump.
 *   The first story is not admitted: recovered suites read t as a statement
 *   of its own (a continue), and the recompiled p moves (R8 width probe).
 *   In the second, t is a loop header; a loop header that is an
 *   unconditional jump names itself or leaves the loop forward, so `final`
 *   must lie behind t (I11 `checked_tail`).
 * `jump`, `target` and `witness` are instruction indices of c->norm.
 * Returns true when q is a witness. */
bool py_r8_late_witness(const py_code *c, uint32_t jump, uint32_t target, uint32_t witness, uint64_t final);

/* py_r8_width_history (3.7-3.9): the assembler chooses EXTENDED_ARG
 * prefixes for the layout in front of the peephole pass, which then moves
 * jumps one step only within the chosen widths and deletes the dead jump
 * over an `else` behind a return without shrinking any prefix. The least
 * layout for the jumps' first targets (K74's witness tells a moved jump's
 * first target), with dead jumps only where the recovered tree has `else:`
 * behind a body that cannot fall through, must give every jump its input
 * width and let every moved jump reach its value. When it does not, but dead
 * jumps behind every return that ends an if body would, the width was
 * decided by an `else` the tree dropped: refused with a reason (R8 width
 * probe, `r8/sources/width_history.py`). A tree whose returning bodies are
 * not located, or that ends a body in a construct not modelled, is not
 * judged, nor is code with exception blocks (a return there also leaves a
 * dead cleanup the pass deletes). 3.6 is not judged: its pass also deletes
 * bytes the tree does not show, and every model tried cost strictly
 * verified objects. */
bool py_r8_width_history(py_source *s, const py_code *c);

/* py_r8_tree_review (3.11-3.14), after the K76 tree proofs:
 * - no exception-table entry covers its own target: the compilers never
 *   protect a handler's entry instruction by that handler;
 * - 3.11 only: 3.11 lays out a plain try statement as
 * protected suite, else suite, handler blocks, then the code behind the
 * statement; it does not move handler blocks to the end of the code (3.12
 * and later do). A jump inside a handler block therefore never lands
 * between the protected suite's first instruction and the dispatch block:
 * that span holds the protected and else suites, which a handler leaves
 * only towards the statement behind the try (forward) or to an enclosing
 * loop header (at or in front of the try). Spelling such a jump as a
 * handler falling through puts the continuation behind the handlers when
 * recompiled (K76 pinned `pages_else`). Refuses with a reason. */
bool py_r8_tree_review(py_source *s, py_code *c);

/* py_r8_forever_header (3.14): an infinite loop recovered from a NOP at
 * `marker` (the `while True:` line marker) with its body from body_first.
 * 3.14 sends the latch of such a loop to the line marker; 3.10-3.13 send
 * it behind the marker (checked by compiling nested `while True:` loops on
 * every release). A 3.14 latch naming body_first is not one the recovered
 * loop recompiles to (K76 pinned `loop_after_try`, `loop_in_handler`,
 * `nested_forever`, `scan`, `poll`). Continue jumps are not judged: edits
 * that send one behind the marker verify in the full fixture sweep.
 * Refuses with a reason. */
bool py_r8_forever_header(py_source *s, const py_code *c, uint32_t marker, uint32_t body_first, uint32_t latch);
#endif
