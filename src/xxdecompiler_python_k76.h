/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K76_H
#define XXDECOMPILER_PYTHON_K76_H
#include "xxdecompiler_python_source.h"
struct py_try_region;

/* K76: handler blocks follow source emission order (3.11-3.14).
 *
 * The compilers emit the blocks of "try: B except: H else: E" in the order
 * B, E, handler dispatch, H, and the statements after the try last. Blocks
 * reached only through the exception table (handler dispatch blocks and the
 * cleanup block of an inlined comprehension) keep that relative order in the
 * final layout. An else suite and a continuation after the try compile to
 * the same ordinary instructions and to the same exception-table rows when
 * every handler leaves the frame, so the table proof cannot tell them apart.
 * They differ in where the blocks owned by that suite sit relative to the
 * try's own dispatch block: before it for an else suite, after it for a
 * continuation.
 *
 * The proof walks the recovered tree in emission order and requires the
 * recorded dispatch block of every plain try statement and the cleanup block
 * of every recorded inlined comprehension to lie at strictly increasing
 * instruction positions. Finally, with-cleanup, except* and match subtrees
 * have other emission rules: their own blocks are not ordered here, and a
 * finally or except* subtree is skipped entirely. A violation is a refusal
 * with a reason; nothing is rewritten. */
bool py_k76_block_order(py_source *s, py_code *c);

/* K76: a try-end line marker is not a source pass (3.11-3.14).
 *
 * The compilers turn the POP_BLOCK that ends a protected suite into a NOP
 * and keep that NOP when the suite ends at a block boundary (a loop end or a
 * branch join) and the next instruction is on another line. The marker
 * carries a line of the protected suite. A source "pass" that is the first
 * statement of the else suite, or the statement after the try, is written
 * after the handlers and therefore carries a line greater than every line
 * of the protected suite. Spelling the marker as "pass" compiles to one NOP
 * more than the input has, with an identical exception table.
 *
 * For every recovered plain try statement whose else suite starts with a
 * pass, or which is directly followed by a pass, every NOP owned by that
 * pass and placed before the dispatch block needs a known line greater than
 * every known line of the instructions it is written behind: the protected
 * range and the handler blocks, and for a pass behind the whole statement
 * also the ordinary instructions between the protected range and the NOP.
 * Otherwise the body is refused with a reason. Code without a readable line
 * table is refused in that situation. A NOP behind inline handlers (3.11) is
 * the join of the statement and is not judged here.
 *
 * 3.12 only: a try statement with an else suite that ends with a loop and
 * is followed by another statement keeps its end marker; without one the
 * recovered boundary is refused. */
bool py_k76_pass_markers(py_source *s, py_code *c);

/* K76: an infinite loop is left forward (3.10-3.14).
 *
 * The exit of "while True:" is the target of the unconditional jumps that
 * leave its range. A source break jumps forward, behind the loop. The only
 * backward exit the compilers emit comes from a loop that itself lies in an
 * out-of-line handler block and returns to the ordinary code in front of
 * that block, or from a loop whose exit is threaded to the header of the
 * enclosing loop being recovered (the caller tests that case). Any other jump from the loop to an instruction in
 * front of its header is not a break: accepting it
 * spelled "break" (or a latch) for a jump that re-enters earlier statements.
 * Returns false for such a target. Releases before 3.10 are not judged. */
bool py_k76_loop_exit(py_source *s, const py_code *c, uint32_t header, uint32_t target);

/* K76: the exit of an infinite loop found by recover_range (3.10-3.14).
 * exit == region_end means the loop has no exit jump. Otherwise:
 * - an exit behind the range being recovered must be the exit of the
 *   enclosing loop; a break lands on the statement behind its loop, and
 *   only threading into an enclosing loop exit moves it further;
 * - no handler of a try inside the loop may leave to region_end: that
 *   instruction lies behind the latch, so it is reached only by leaving the
 *   loop, and it would be read as the handler falling through. */
bool py_k76_forever_exit(py_source *s, const py_code *c, uint32_t body_first, uint32_t region_end, uint32_t end,
    uint32_t exit, uint32_t outer_exit);
#endif
