# Regions around complete protected statements and suspension below shared cleanups (K77), CPython 3.6 to 3.8

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

Source: `src/xxdecompiler_python_k77.c` with one-line hooks in the range recovery, the try recovery, the
shared-cleanup plan, the constant-loop recovery, the legacy protocol guard and the 3.6 `not` proof. Tests:
`tests/python/test_k77.py`, fixtures `tests/python/k77`. No public interface, raw output, comparator or baseline
changes. K74's unwind replay, K66's block-stack admission, R6's checks and the shared admission
(`py_damaged_code`, `py_proof_code`, `py_input_proof`) see every code object as before; K77 adds no path around
them.

## What the compilers emit

These facts were read from the output of the installed 3.6.8, 3.7.9 and 3.8.20 compilers for small sources
(compile only) and from the peephole pass description in `PYTHON_LEGACY_PROVENANCE_K63.md`.

- `yield`, `yield from` and `await` are `YIELD_VALUE` / `GET_YIELD_FROM_ITER` or `GET_AWAITABLE`, `LOAD_CONST None`,
  `YIELD_FROM`. Inside a `with` body, a `try/finally` body or a `finally` suite the 3.6-3.8 compilers emit exactly
  the same instructions as outside: no block, marker, table entry or stack slot depends on the suspension.
- The peephole pass retargets a `POP_JUMP_IF_FALSE` / `POP_JUMP_IF_TRUE` whose target is an unconditional jump to
  that jump's own target (one step, when the address fits the width of the instruction; a backward target always
  fits). The test of an `if` that ends a loop body therefore names the loop header, not the latch.
  `if not t: continue` is a different instruction sequence (a test over an explicit `JUMP_ABSOLUTE`).
- The same pass retargets the `JUMP_FORWARD` that ends a `try` body or a handler. When the statement behind the
  `try` statement is the latch, both exits become `JUMP_ABSOLUTE header`. A source `continue` inside a `try` body
  or a handler is `CONTINUE_LOOP` on 3.6/3.7, never `JUMP_ABSOLUTE`.
- The pass is skipped for a code object whose line table holds an address step of 255.
- `FOR_ITER` is emitted for `for` loops (and comprehensions) only. Its operand is the loop's `POP_BLOCK`, and
  the latch `JUMP_ABSOLUTE header` is emitted in front of that `POP_BLOCK` whether or not the body can reach it.
- A constant-test loop (`while True:`, `while 1:`) is `SETUP_LOOP`, body, `JUMP_ABSOLUTE first-body-instruction`,
  `POP_BLOCK`. Nothing jumps to that `POP_BLOCK`; a tested loop leaves through its `POP_BLOCK`.
- A `finally` suite ends with `END_FINALLY`. A `try/except` statement keeps exactly one `END_FINALLY`, the end of
  its handler dispatch, unless the last handler is bare and ends in `RETURN_VALUE` (the pass then removes the
  rest of the block).
- 3.6 evaluates an operand `not x` of `and`/`or` as a value (`UNARY_NOT` survives); only a whole test `not x`
  becomes the inverted jump.

## The proofs

1. **Balanced region** (`py_k77_balanced`). Operations `[first, end]` are balanced when every recovered
   `try/except` statement and every proven shared cleanup statement (`with`, `try/finally`, bound-handler
   cleanup) has either all of its boundaries inside `(first, end]` or none of them in `[first, end]`, and no
   instruction outside names a target inside `(first, end]`. K44's `py_legacy_protected_uniform` allowed no
   block instruction at all in such a region and no `EXTENDED_ARG`; a balanced region may hold complete
   statements and may lie inside one suite of a statement.
2. **Test threaded to the loop header** (`py_k77_threaded_target`). A plain test (`POP_JUMP_IF_FALSE` /
   `POP_JUMP_IF_TRUE`, raw and normalized the same) that names the header of its `for`/`while` loop opens an `if`
   that ends at the loop latch, when the latch is a raw `JUMP_ABSOLUTE header` inside the current range and
   `[test, latch]` is balanced.
3. **Threaded join** (`py_k77_threaded_join`). The `if` of rule 2 does not reach its join in the normal graph,
   because the exits of the statements in its body were threaded past the latch too. The join is accepted when
   the test carries exactly the final target of the jump at the join (a test that still names the join is the
   spelling the pass would have rewritten and is refused), the region is balanced, and a walk over the normal
   blocks of the body and over the handler dispatch of every `try` statement inside ends every path in
   `RETURN_VALUE`, `RAISE_VARARGS`, the re-raising `END_FINALLY`, the join, or the final target.
4. **Handler exit threaded through the statement end** (`py_k77_same_exit`). The jump that ends a handler suite
   is the handler's normal exit when it is a raw `JUMP_ABSOLUTE` naming the same backward target as the raw
   `JUMP_ABSOLUTE` at the end of its `try` statement. Without this rule the recovery printed `continue`, which
   K74's ownership proof then refused. The opposite spelling is refused (`py_k77_unthreaded_exit`): a handler
   exit that still names the end of its `try` statement, where an unconditional `JUMP_ABSOLUTE` to an earlier
   instruction stands, is rewritten by the pass whenever the absolute address fits the operand bytes of the exit
   (a `JUMP_FORWARD` with a one-byte operand in front of a header at offset 256 or more stays as it is; the sweep
   has such functions). The refusal applies only when the address fits and the pass ran (no 255 byte in the line
   table). K66's and K74's witness rules accept that spelling because
   other jumps to the same header exist; the block-edit sweep of the new fixtures found it.
   Known over-refusal: the rule is exact only when the jump at the statement end was emitted as
   `JUMP_ABSOLUTE header` (the loop latch or a `continue`). When that instruction was a `JUMP_FORWARD` to a later
   jump at pass time (the end of an `if` arm in front of the latch), the handler exit would have been rewritten
   to that later address, which may not fit, and the exit legitimately keeps naming the statement end
   (`shutil._rmtree_safe_fd` on 3.6/3.7: one object per release gets this reason instead of its older fallback
   reason; no verified object is affected). The exact test is "no unconditional jump to the same header behind
   the statement end lies at an address that exceeds the exit's operand bytes"; it is not implemented.
5. **Handler-only `for` loop** (`py_k77_for`, `py_k77_for_member`). A `FOR_ITER` that is not a natural-loop
   header is accepted when it exits to a raw `POP_BLOCK` behind a raw `JUMP_ABSOLUTE` to itself, every `try`
   statement that starts in the body ends in the body, and no instruction outside names a target inside. Handler
   instructions and the latch count as loop members. This is the 3.6/3.7 counterpart of
   `PYTHON_PROTECTED_LOOPS.md` (3.11-3.13).
6. **Protected constant-test loop** (`py_k77_infinite_scope`, `py_k77_loop_pop`). K40's
   `py_legacy_infinite_loop` now runs for protected 3.6/3.7 code, in front of the try dispatch so that the loop
   owns the statements behind its `SETUP_LOOP`. The loop block ends at the `POP_BLOCK` in front of the
   `SETUP_LOOP` target (counting `SETUP_LOOP`/`POP_BLOCK` pairs is wrong once other blocks close in the body);
   the latch in front of it must be a raw `JUMP_ABSOLUTE` to the first body instruction, and no jump or setup may
   name the `POP_BLOCK`. K40's rule that every unconditional edge out of the body is a `BREAK_LOOP` to the exit is
   unchanged. The unprotected suite-placement proof is not requested for protected code: K63's provenance proof
   owns inaccessible instructions there.
7. **Line table.** Rules 2 to 4 rest on the peephole pass. They mark the code object for the existing line
   proof (`py_legacy_test_lines_mark`), which refuses a recovered body whose printed lines would add an address
   step of 255 (found by the sweep: `curses/has_key.pyc`, a module with one very long literal line).
8. **Suspension below a shared cleanup** (`py_k77_suspended_plan`, `py_k77_suspension`). The shared-cleanup plan
   of 3.6-3.8 no longer refuses generator, coroutine and asynchronous-generator code objects that hold a
   `YIELD_VALUE` or `YIELD_FROM` instruction. Generator expressions and flagged bodies that never suspend stay
   refused (K69 requires the coroutine flag edited onto a plain function with a shared cleanup to be refused; an
   `async def` that never awaits is the same bytecode). The legacy protocol guard admits a suspending code object with exception entries
   when it owns at least one proven shared cleanup statement and every exception entry was claimed by a recovered
   statement. Suspending code with `try/except` only keeps its refusal.
9. **`try/except` inside a `finally` suite** (`py_k77_suite_try`, 3.6/3.7). The plan's scan for the suite's
   `END_FINALLY` counts the `SETUP_EXCEPT` instructions it passes and skips one `END_FINALLY` for each. The scan
   still refuses `RETURN_VALUE` in the suite, so each of those statements keeps its dispatch end.
10. **3.6 `UNARY_NOT` ownership** (`py_k77_not_owned`). In protected 3.6 code every `UNARY_NOT` instruction
    must be owned by a `not` expression of the final statement tree. A suite that was recovered more than once
    (a `finally` suite) can leave the instruction with the identity of a discarded expression; the whole-test
    proof then did not find it and printed `if a: if not b:` for `if a and not b:`. This closes a mismatch that
    the base tree accepted (`try/finally` whose `finally` suite holds another `try/finally` with such a test).

11. **Cell and free variable order** (`py_k77_cell_order`, 3.6-3.9). The compiler numbers cell variables and
    free variables in sorted name order. A code object whose `co_cellvars` or `co_freevars` is not strictly
    ascending is refused. The base tree accepted such an edit for every recovered parent (plain function,
    plain `try/finally`, plain generator: `co_cellvars differs`); only K57's proof for the children of opaque
    parents and R6's proof for detached comprehensions had the rule. Admitting suspending parents moved K57's
    `capture-interface-order` case from the opaque path into that hole.

## Bounds

16,384 operations per region or loop, 256 statements per code object, 256 `UNARY_NOT` instructions, 16 open
dispatches in a `finally` suite, the block queue of the shared graph (512 blocks); every scan spends the unit
work budget. No field was added to `py_code`, `py_norm` or `py_source`. `recover_range` gained no local that
changes its frame (measured, see the K77 report).

## Not covered

- An `if` with a `try` statement in its arm in front of an `else` (`fileinput.fileno`), branches inside a `try`
  body that leave the loop (`if ...: ... else: break`), and joins behind `try/except/else`: the region reason
  remains.
- A constant-test or handler-only loop whose latch is inaccessible behind a terminal last statement: the
  loop is recovered, K63's provenance proof then has no owner for the latch.
- Handler exits threaded over an `else` suite (`legacy protected continue needs source-suite placement ...`).
- Suspending code with `try/except` only, and 3.9.
- 3.8 `CALL_FINALLY` / `POP_FINALLY` selectors (the shared-cleanup reason on 3.8).
