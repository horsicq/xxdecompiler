/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K66_H
#define XDC_PYTHON_K66_H
#include "xxdecompiler_python_compose.h"
/* K66: original-input admission of block-stack protected code (3.6-3.10).
 * Called from py_recover as the final admission of a structured code object
 * (beside K61's table proof), so the established named guards decide first.
 * It reads only the raw input instructions (raw opcodes, raw jump operands
 * and the normalizer's offset map), never a transformed view.
 *
 * Static block-stack walk (3.9 and 3.10; 3.8 and 3.6/3.7 for code without
 * finally/with blocks, whose bodies the compiler shares between states):
 * every reachable instruction has one value depth and one block stack;
 * SETUP_* pushes a block at the current level and starts its handler with
 * an exception-handler block and six values above that level; POP_BLOCK,
 * POP_EXCEPT, END_ASYNC_FOR and a dispatch END_FINALLY close the block kind
 * they belong to at the compiler's exact value level (3.8+: one saved
 * return value above it, behind ROT_FOUR for POP_EXCEPT; never a constant,
 * never discarded or jumped with); a 3.8+ return leaves no block open.
 *
 * 3.6-3.9 jump threading: the peephole pass retargets every jump to an
 * unconditional jump, so a reachable forward JUMP_ABSOLUTE to an
 * unconditional jump needs a threading witness; no jump enters the exit
 * jump behind POP_BLOCK/POP_EXCEPT; 3.8/3.9: an unthreaded forward
 * JUMP_ABSOLUTE behind an unwind is a break and keeps the compiler's dead
 * suite exit behind it.
 *
 * 3.10 protected exits:
 *  - JUMP_ABSOLUTE is never forward (forward jumps are JUMP_FORWARD);
 *  - a jump that enters the unconditional exit jump of a try body
 *    (POP_BLOCK; JUMP) or of a handler (POP_EXCEPT; JUMP): the compiler
 *    emits both in one basic block, so no label can precede the jump;
 *  - a protected exit jump (behind POP_BLOCK, POP_EXCEPT or a named
 *    handler's cleanup) to a block of at most four instructions that returns:
 *    the compiler copies such small exits into the jumping block;
 *  - a protected exit jump to a context-manager normal exit that ends the
 *    code and has another predecessor: the exit's POP_BLOCK has no line
 *    number, so the compiler gives every predecessor its own copy.
 * Work is charged to s->work. Returns false with a reason on refusal. */
bool py_k66_input(py_source *, const py_code *);
/* K66: a 3.10 context-manager normal-exit copy [first, finish) followed by a
 * returned constant other than None is a source return statement; the
 * compiler keeps that statement's line marker NOP in front of the exit
 * unless the statement falls out of an inner unwind into the exit.
 * Returns false (with a reason) when the marker is missing. */
bool py_k66_with_return_marker(py_source *, const py_code *, uint32_t first, uint32_t finish);
#endif
