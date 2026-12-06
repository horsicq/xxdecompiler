# Loop exits through protected blocks: the unwind replay (K74), CPython 3.6 and 3.7

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

Source: `src/xxdecompiler_python_k74.c` with hooks in the loop normalizer, the block-state solver, the typed
flow, the shared-cleanup plan and K66's block-stack walk. Tests: `tests/python/test_k74.py`, fixtures
`tests/python/k74`. No public interface, raw output, comparator or baseline changes.

## What the 3.6/3.7 compilers emit

The compiler keeps a stack of frame blocks while it emits a body. The interpreter keeps a block stack at run time.

| Compiler frame block | Run-time block at a statement inside it |
|---|---|
| `LOOP` (body of `for`/`while`) | `SETUP_LOOP` block |
| `EXCEPT` (body of `try/except`) | `SETUP_EXCEPT` block |
| `FINALLY_TRY` (body of an `except` clause) | except-handler block of that `SETUP_EXCEPT` |
| `FINALLY_TRY` (clause with `as name`) | additionally the `SETUP_FINALLY` name cleanup |
| `FINALLY_TRY` (body of `try/finally`) | `SETUP_FINALLY` block |
| `FINALLY_TRY` (body of `with`) | `SETUP_WITH` / `SETUP_ASYNC_WITH` block |
| `FINALLY_END` (the `finally` suite) | none on normal entry, an except-handler block on exceptional entry |

- `break` is always `BREAK_LOOP`.
- `continue` is `JUMP_ABSOLUTE header` when the innermost frame block is the loop, `CONTINUE_LOOP header` when
  any other block lies between; it is a syntax error below a `finally` suite. `header` is the `FOR_ITER` of a
  `for` loop and the first instruction behind `SETUP_LOOP` of a `while` loop.
- Neither statement emits `POP_BLOCK`, `POP_EXCEPT` or a cleanup call. The interpreter pops every block above
  the loop block: an except-handler block down to its saved exception triple, which it restores; a
  `SETUP_EXCEPT` block to its level; a `SETUP_FINALLY`/`SETUP_WITH` block to its level, then it runs the
  finally suite or the manager exit with the pending exit and resumes the unwind at `END_FINALLY`.
  `BREAK_LOOP` finally pops the loop block to its level (this discards a `for` iterator) and continues at
  the `SETUP_LOOP` target.
- The peephole pass deletes everything behind a `RETURN_VALUE` up to the next label. A protected body that
  ends in `return` therefore has no `POP_BLOCK` (and no `JUMP_FORWARD` or `LOAD_CONST None`) in front of its
  handler.
- The 3.7 stack-depth pass gives the `SETUP_LOOP` target the depth at `SETUP_LOOP` and ends the path at
  `BREAK_LOOP` and `CONTINUE_LOOP` without an edge.

These facts were read from the output of the installed 3.6.8 and 3.7.9 compilers for small sources
(`private_docs/evidence/python/K74`, compile only).

## The proof

1. **Original instructions, lexical facts** (`py_legacy_protected_loops`). The static pairing of setups and
   `POP_BLOCK`s closes a protected setup at its handler when the instruction before the handler is
   `RETURN_VALUE` (`py_k74_unpopped`). A `CONTINUE_LOOP` must name the continue target of its innermost
   lexical loop in its minimal operand width, and that target must not be an unconditional jump, which the
   peephole pass would have threaded (`py_k74_continue`). The loop scope of every exit is recorded in the
   arena-owned legacy facts (`py_k74_note`). The normalized view of `CONTINUE_LOOP` is one jump to the header
   that keeps its raw instruction; `BREAK_LOOP` keeps its existing two-part view.
2. **Run-time replay** (`legacy_unwind` in the block-state solver). At each exit the solver walks its own
   block stack from the current block to the block state at the exit's `SETUP_LOOP`. The loop state must be
   an ancestor. Every crossed block is passed to `py_k74_cross`, innermost first: a `SETUP_EXCEPT` block or
   its handler state, or the protected body of a proven shared cleanup protocol (`with`, `try/finally`).
   A bound-name cleanup, a handler state of a finally block, a terminal cleanup, more than eight blocks, a
   block outside the loop, a value depth below the block level (below the saved triple for a handler) are
   refused. `py_k74_arrive` requires at least one crossed block for `CONTINUE_LOOP` and, for `BREAK_LOOP`,
   exactly the iterator of a `for` loop (nothing for a `while` loop) above the depth at `SETUP_LOOP`. The
   solver's join rule then compares the resulting block and depth with every other entry of the target.
   The typed flow removes exactly the values the replay removed.
3. **Source ownership** (`py_k74_statements`, called where the older rule refused every `continue` in a
   protected suite). One walk of the recovered tree keeps the frame blocks between a statement and its loop.
   The instruction a `break`/`continue` statement owns must be the recorded exit of that kind, replayed
   completely, with the same number and kinds of crossed blocks and the same loop nesting. A `continue`
   that owns a plain `JUMP_ABSOLUTE` must have no block between it and its loop. A statement below a
   `finally` suite never matches. A replayed exit with crossed blocks that no statement owns is refused.
4. **Width history.** When a code object needs this proof, a jump that stayed unthreaded only because the
   final address does not fit its width, with that address within `4 * returns + 4` bytes of the width
   boundary, is refused: the deleted epilogue of an `else` behind a `return` could have decided the width.
   Independently of the replay, in every 3.6/3.7 protected code object a jump to an unconditional jump whose
   final address fits the jump's width must have a threading witness: another unconditional jump that names
   the same target or the same final address (the pass threads one step, so a jump still names a jump only
   when its first target was itself threaded through it). `FOR_ITER` is never threaded and a relative setup
   only forward, by distance (`py_k74_threaded`).
5. **K66.** The raw block-stack walk no longer ends a path at `BREAK_LOOP`/`CONTINUE_LOOP`. It unwinds to the
   innermost `SETUP_LOOP` block with the same rules and enters the loop exit or the header, so the usual
   one-stack-per-instruction rule covers the code behind an exit. Loop blocks have their own kind.
   A local walk (code with `with`/`try/finally`) that reaches an exit leaving its root handler ends that path
   only; every queued path is still walked. Two loop blocks are equal only when they come from the same
   `SETUP_LOOP`.
6. **Try/except body level.** The block-state solver refuses a 3.6/3.7 `POP_BLOCK` that closes a `SETUP_EXCEPT`
   block with a value above the block level (for example in front of `RETURN_VALUE`): those compilers never
   keep a pending value across `POP_BLOCK`. K66 has the same rule but does not walk try bodies of code with
   `with`/`try/finally`.
6a. **Compiler stack size (3.7).** The raw compiler-graph model follows the 3.7 pass for code that uses the
   replay. 3.6 keeps its existing handler model.
7. **Name order.** On 3.6/3.7 a `return`, `break` or `continue` below `try/finally` runs the one finally
   suite as a pending exit; the table-order walk no longer visits a copy of the suite at the statement.

K63's provenance model, K66, R6, the shared admission and the strict comparator are unchanged in what they
accept from other code.

## Bounds

Eight crossed blocks per exit, 64 nested source suites, 64 nested loops in the scope chain; every scan spends
the unit work budget. No field was added to `py_code` or `py_norm`; `py_legacy_cleanup_facts` has one new
pointer. `recover_range` is unchanged.

## Not covered

- Exits out of a bound handler (`except E as name:`): the name cleanup is a second pending finally.
- `break` inside a `finally` suite, and any exit whose finally suite changes the pending exit.
- 3.8 `CALL_FINALLY`/`POP_FINALLY` selectors (the 3.8 compiler emits the unwind explicitly; nothing is replayed).
- Loops that the region recovery does not recover in protected code (constant-test `while` loops, loops whose
  only back edge comes from a handler, tests threaded to a loop header): these now fail later, with the
  region reason, instead of in the normalizer.
