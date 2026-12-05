/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_PROVENANCE_H
#define XDC_PYTHON_LEGACY_PROVENANCE_H
#include "xxdecompiler_python_source.h"
/* Provenance model of the instructions the 3.6-3.9 compilers leave behind a
 * statement that cannot fall through (K63).
 *
 * The code generator of these releases emits every suite in source order and
 * closes it with the epilogue of the construct that owns it, whether or not
 * the suite can reach its end:
 *
 *   if body with an else suite     JUMP_FORWARD end
 *   loop body                      JUMP_ABSOLUTE header (+ POP_BLOCK, 3.6/3.7)
 *   try body                       POP_BLOCK, JUMP_FORWARD else
 *   handler body                   POP_EXCEPT, JUMP_FORWARD end (bound name:
 *                                  the release's cleanup protocol)
 *   last handler                   END_FINALLY (3.6-3.8) or RERAISE (3.9)
 *   with body, try body of finally POP_BLOCK and the release's normal entry
 *   code object                    LOAD_CONST None, RETURN_VALUE
 *
 * The peephole pass then removes what follows a RETURN_VALUE up to the next
 * jump target of the unoptimized code and threads a jump whose target is an
 * unconditional jump (a forward jump becomes JUMP_ABSOLUTE). Nothing else
 * touches these instructions, so an unreachable instruction is exactly one
 * of these epilogue items, at exactly the suite end the source gives it.
 *
 * py_legacy_provenance_dead runs on the original graph. It admits an
 * unreachable block as a candidate only when every instruction in it belongs
 * to the epilogue vocabulary, and records the candidates.
 *
 * py_legacy_provenance_finish runs on the recovered statement tree. For every
 * unreachable run it finds the statement that precedes it, walks outward
 * through the enclosing suites and compares the instructions with the
 * epilogues above: opcode, operand, jump spelling, jump target and the
 * absence of a line marker. Jump targets are the positions the same walk
 * computes for the label. A candidate that is not predicted, a predicted
 * instruction that is missing, or a candidate claimed twice keeps the
 * fallback. Placements that the instructions alone decide are repaired: an
 * inaccessible jump, handler exit or compiler exit that proves an else suite
 * of an if or try statement moves the following statements into that suite
 * (the same instructions, no change of meaning because the body or the
 * handlers in front of it cannot fall through). The instructions the older
 * epilogue proofs marked are proven the same way, except in a code object
 * that the K40 suite-placement proof owns.
 *
 * Both return false with a reason; the work is charged to the source budget. */
bool py_legacy_provenance_dead(py_source *, py_code *, const py_cfg *);
bool py_legacy_provenance_finish(py_source *, py_code *);
/* True when [first, end) holds a candidate of py_legacy_provenance_dead: an
 * unreachable epilogue that py_legacy_provenance_finish will have to place.
 * A recovery step may leave the decision between an explicit statement and a
 * threaded suite exit to that proof; the caller keeps the cost bounded. */
bool py_legacy_provenance_within(const py_code *, uint32_t first, uint32_t end);
#endif
