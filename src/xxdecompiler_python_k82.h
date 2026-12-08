/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K82_H
#define XDC_PYTHON_K82_H
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_compose.h"
/* K82: CPython 3.6-3.9 loop shapes (see docs/PYTHON_K82.md).
 *
 * py_k82_empty_arm_loop: the empty first suite of an if/else (`if t: pass
 * else: ...`) keeps a relative JUMP_FORWARD to the join on 3.6-3.9 (the
 * statement `pass` has no opcode). Inside a loop that jump is the same
 * compiler output as outside one when the join is a later instruction of the
 * same loop body: a break is BREAK_LOOP (3.6/3.7) or JUMP_ABSOLUTE (3.8/3.9)
 * and a continue is JUMP_ABSOLUTE or CONTINUE_LOOP, never a forward relative
 * jump, and a jump to the loop latch would have been threaded by the
 * peephole pass. True when `loop` is NULL and no expression value is below
 * the statement (the original check), or when the join lies strictly between
 * the jump and the loop's plain backward latch, the loop header precedes the
 * test, and the only values below the statement are the iterators of the
 * enclosing for loops (form 1). The caller keeps every other check of the
 * empty-suite proof (raw operands, nobody else jumps to the jump, plain
 * scope, test spelling). */
bool py_k82_empty_arm_loop(const py_code *c, const py_loop *loop, uint32_t pc, uint32_t jump, uint32_t join);
/* py_k82_break_join: join proof for an if/else inside a 3.6-3.9 loop whose
 * other arm ends with a break (no exception table). The
 * branch region [first, end) is walked like py_shape_loop_join (every path
 * reaches `join`, returns, raises or continues through the loop's own
 * header/latch); in addition an unconditional jump to the loop exit spelled
 * as that release's break (BREAK_LOOP before 3.8, a plain JUMP_ABSOLUTE from
 * 3.8) ends its path. The exit must lie after the join; at least one break
 * and one path to the join are required; a generator body (which
 * py_shape_loop_join does not take) has the same plain graph and needs no
 * break. Otherwise the existing proofs decide. */
bool py_k82_break_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const py_loop *loop);
/* py_k82_threaded_end: 3.6/3.7 `while 1:` (or `while True:`) whose
 * statement is the last of an if suite (or another suite that ends with a
 * forward jump). The loop's own end label is the instruction after its
 * inaccessible POP_BLOCK, which is the suite's end jump; the peephole pass
 * then retargets SETUP_LOOP to that jump's destination. True when the op at
 * `setup` is SETUP_LOOP, `pop` is POP_BLOCK, the op at pop + 1 is a plain
 * forward JUMP_FORWARD/JUMP_ABSOLUTE, and both targets are equal. The loop
 * then ends at pop + 1 as if it were not threaded; a break of that loop
 * (normalized to the SETUP_LOOP target) is not that exit and keeps every
 * refusal. Releases are restricted by the callers (3.6/3.7 normalization). */
bool py_k82_threaded_end(const py_norm *n, uint32_t setup, uint32_t pop);
/* py_k82_threaded_pop: the inaccessible POP_BLOCK of such a threaded
 * protected `while 1:` (K77's py_k77_loop_pop asks first, for the
 * non-threaded spelling). Exactly one POP_BLOCK in (setup, end) follows the
 * loop's own latch (a plain JUMP_ABSOLUTE to setup + 1) and satisfies
 * py_k82_threaded_end; no jump or setup aims at it or at the threaded jump;
 * the jump is at or before `end`. Returns PY_NO_INDEX otherwise (also on a
 * work limit). 3.6/3.7 only. */
uint32_t py_k82_threaded_pop(py_source *s, const py_code *c, uint32_t setup, uint32_t end);
/* py_k82_infinite_arm: the suite `arm` ends with a recovered 3.6-3.9
 * constant-test loop that never completes (py_legacy_infinite_end: no else,
 * no break). Such an arm is terminal for the if/else join proof like a
 * return; the code at the join is reached only by the other edge. A
 * threaded suite end jump (an else follows) is matched by the arm's own
 * proofs, not by this one. */
bool py_k82_infinite_arm(py_source *s, const py_code *c, const py_code *arm);
/* py_k82_threaded_try: 3.6/3.7 try/except that ends a loop body. CPython
 * 3.6/3.7 spells a continue inside a try body or an except clause as
 * CONTINUE_LOOP, so a plain JUMP_ABSOLUTE to the loop header right after
 * POP_BLOCK (normal exit) or POP_EXCEPT (handler exit) is the clause's
 * forward end jump threaded through the following jump to the header. True
 * (and the caller trims such a trailing recovered continue to a fall-off) when
 * the instruction after the statement (or the loop latch, when the region
 * reaches it) is a plain JUMP_ABSOLUTE to the header; without an else suite
 * the normal exit is that threaded jump, with one it is a JUMP_FORWARD to the
 * else suite, which reaches the same continuation by threaded jumps only;
 * every unnamed handler ends with POP_EXCEPT plus the threaded jump; no
 * CONTINUE_LOOP lies in the statement; and nothing else enters the else
 * suite. A named handler ends with POP_EXCEPT, its name cleanup (END_FINALLY)
 * and the threaded jump; a handler without POP_EXCEPT never completes; a
 * POP_EXCEPT plus jump behind a raise/return is the dead epilogue.
 * A jump that still names the continuation's jump refuses, unless it is
 * inaccessible (the peephole pass threads a dead suite end one step only).
 * Generators and 3.8+ are refused. */
bool py_k82_threaded_try(py_source *s, const py_code *c, const py_try_region *r, const py_loop *loop, uint32_t end);
/* py_k82_protected_else: the else-suite case of py_k82_threaded_try. Returns
 * the continuation (the else suite is [r->after, result)), or 0. The normal
 * exit is a JUMP_FORWARD to r->after, the else suite reaches the
 * continuation by threaded jumps only (py_legacy_threaded_join), and no
 * other jump enters it. A handler exit threaded to the loop header then is
 * the end of the whole try statement, not a continue. */
uint32_t py_k82_protected_else(py_source *s, const py_code *c, const py_try_region *r, const py_loop *loop, uint32_t end);
/* py_k82_constant_whiles: a recovered while statement whose test has an
 * expression origin in the bytecode (first_op set) is refused when the
 * compiler would not spell that test as code: on 3.6 a literal it drops
 * itself (number, string, bytes, None/True/False, Ellipsis; not a peephole
 * result such as -1 or a tuple) or a compound of literals the peephole pass
 * folds (unless a 255 line-table byte shows the pass was skipped); on
 * 3.7-3.9 any expression the AST optimizer folds into a constant. Folding
 * that raises or exceeds the pass's limits (1/0, -'a', 'a'*5000, string
 * formatting on 3.7-3.9) keeps code and passes; what the model cannot
 * prove kept counts as folded. Synthetic constant loops (no expression
 * origin) are proved by their raw loop shape. The same pass refuses a tuple
 * display whose items are literals loaded one LOAD_CONST each right before
 * a raw BUILD_TUPLE (a folded constant the recovery expands, e.g.
 * `f(1, **kw)`, is kept; EXTENDED_ARG spellings are not judged): the
 * peephole pass folds it, so this rule is skipped where the pass was
 * skipped. Work/depth exhaustion refuses with its own reason. Found by
 * K66's edit generator over the K82 fixtures; both holes predate K82
 * (plain functions show them on the base driver). */
bool py_k82_constant_whiles(py_source *s, py_code *c);
#endif
