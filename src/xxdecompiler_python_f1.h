/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_F1_H
#define XDC_PYTHON_F1_H
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_compose.h"
/* F1: a loop's backward latch that another jump enters (see docs/PYTHON_F1.md).
 *
 * The CPython 3.10-3.14 compilers retarget a jump whose destination is an
 * unconditional jump (jump threading) when both carry the same line, and from
 * 3.12 also when the destination carries no line. The backward jump a `for`
 * statement emits after its body carries no line. A jump that still aims at
 * that latch therefore proves that the latch has a line of its own: the
 * source ends the loop body with an explicit `continue` (or a statement that
 * lends its line to the latch). Without that statement in the printed source
 * the compiler threads the entering jump straight to the loop header.
 *
 * py_f1_entered_latch: 1 when the unconditional backward jump `pc` (the
 * line-less latch of a for loop, or of a 3.14 top-tested while loop; the
 * caller knows the loop form) is entered by such a jump, 0 when it is not,
 * -1 on the work limit.
 *   3.12-3.14: any plain conditional or unconditional jump (never FOR_ITER,
 *     SEND or a block setup).
 *   3.10/3.11: an unconditional jump that carries no line: not a break and
 *     not the normal exit of a with statement (both carry a line, like every
 *     conditional jump there, and are never threaded to a line-less latch,
 *     so they prove nothing). The exits of try bodies, handlers, finally
 *     copies, if arms and match cases carry none.
 * `c` is the loop body recovered so far (its statements own the jumps).
 * 3.12-3.14: when the latch is entered but shares the line of the instruction
 * that falls into it, it has no line of its own and the input is not compiler
 * output: 2 (the caller prints no continue and py_f1_review refuses).
 * Other releases: 0. */
int py_f1_entered_latch(py_source *s, const py_code *c, uint32_t pc);
/* py_f1_while_continue: the 3.14 while statement `loop` (one top test, a
 * line-less JUMP_BACKWARD latch like a for loop) was recovered with the suite
 * `body` and the implicit latch `latch`. When the latch is entered
 * (py_f1_entered_latch) the suite gets a trailing `continue` that owns the
 * latch. Returns 1 when added, 0 when not, -1 on a work or node limit. */
int py_f1_while_continue(py_source *s, py_code *c, py_code *body, py_stmt *loop, uint32_t latch);
/* py_f1_later_line: 1 when instruction `pc` starts a source line after the
 * line of every instruction of [begin, pc) (a statement of its own that
 * follows them), 0 when not or when the line table is unavailable, -1 on a
 * work or node limit. */
int py_f1_later_line(py_source *s, const py_code *c, uint32_t begin, uint32_t pc);
/* py_f1_later_body_line: py_f1_later_line for a try/finally body whose range
 * holds finally copies (a return or break of the body): lines at or after the
 * line of instruction `suite` (the first instruction of the handler's finally
 * copy) are not body lines and are skipped; `pc` must start a line before it. */
int py_f1_later_body_line(py_source *s, const py_code *c, uint32_t begin, uint32_t pc, uint32_t suite);
/* py_f1_same_line: 1 when instruction `pc` has a line and it is the line of
 * instruction `other`, 0 when not or when the line table is unavailable, -1
 * on a work or node limit. */
int py_f1_same_line(py_source *s, const py_code *c, uint32_t pc, uint32_t other);
/* py_f1_finally_pass: 3.10 only. The POP_BLOCK that ends the protected body
 * [begin, body_end) of a try/finally is the target of a jump of
 * the body and starts a line after every line of the body: the body ends with
 * a statement without code (`pass`) that joins the arms. Without it the
 * compiler gives the jumping arm a finally copy of its own. Returns 1 when
 * proven, 0 when not, 2 when a conditional jump enters the join, the whole body has no line and the
 * finally copy behind it runs straight into a return (the caller refuses: a
 * trailing pass cannot be told, and without one the compiler copies that exit
 * for every entry), -1 on a work or node limit.
 * `suite` is the first instruction of the handler's finally copy (or
 * PY_NO_INDEX); lines from its line on are finally copies, not body lines. */
int py_f1_finally_pass(py_source *s, const py_code *c, uint32_t begin, uint32_t body_end, uint32_t suite);
/* py_f1_review: after recovery, every unconditional backward jump to the
 * header of a printed for statement (or of a 3.14 top-tested while statement)
 * that is entered in the sense of py_f1_entered_latch must be owned by a
 * printed `continue` or by the `pass` marker of a joined if/else (both give
 * the jump its own line). Otherwise the code object is refused with
 * "entered loop latch has a line of its own but no printed continue"; an
 * entered latch without a line of its own is refused with "entered loop latch
 * has no line of its own (the compiler threads such a jump to the loop
 * header)".
 * Comprehension bodies are not judged (their latch carries a line). */
bool py_f1_review(py_source *s, py_code *c);
#endif
