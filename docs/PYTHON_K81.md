# Terminal bound handlers, threaded try exits and try/except/else labels (K81), CPython 3.6 to 3.8

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

Source: `src/xxdecompiler_python_k81.c` with one-line hooks in the try recovery (`xxdecompiler_python_exc.c`) and
the range recovery (`xxdecompiler_python_regions.c`). Tests: `tests/python/test_k81.py`, fixtures
`tests/python/k81`. No public interface, raw output, comparator or baseline changes. K66's block-stack admission,
K74's unwind replay, R6's checks and the shared admission (`py_damaged_code`, `py_proof_code`, `py_input_proof`)
see every code object as before; K81 adds no path around them. K81 extends K69 (bound handlers, source labels,
else suites) and K77 (handler-only `for` loops); it repeats none of their proofs.

## What the compilers emit

Read from the output of the installed 3.6.8, 3.7.9 and 3.8.20 compilers for small sources (compile only).

- `except E as name: suite` is `POP_TOP`, `STORE name`, `POP_TOP`, `SETUP_FINALLY cleanup`, the suite, then
  on 3.6 `POP_BLOCK`, `POP_EXCEPT`, `LOAD_CONST None`, `cleanup: LOAD_CONST None`, `STORE name`, `DELETE name`,
  `END_FINALLY`, `JUMP_FORWARD end`; on 3.7 `POP_BLOCK`, `LOAD_CONST None`, `cleanup:` the same three
  instructions, `END_FINALLY`, `POP_EXCEPT`, `JUMP_FORWARD end`.
- The peephole pass deletes unreachable instructions only behind `RETURN_VALUE`. A suite that ends in `return`
  therefore loses `POP_BLOCK`, `POP_EXCEPT` and `LOAD_CONST None` in front of the cleanup; a suite that ends in
  `raise` keeps them. Everything behind `END_FINALLY` stays in both cases: the exit jump of such a handler (and
  the 3.7 `POP_EXCEPT` in front of it) is in the code although no path reaches it.
- The exit `JUMP_FORWARD` of a try body or handler whose target is an unconditional jump becomes `JUMP_ABSOLUTE`
  to that jump's target (one step, only when the wider address fits the instruction). The jump that was the
  target stays where it was: behind the handlers' `END_FINALLY`, or behind an else suite.
- For `if t: try ... except ...  else: other`, the jump over the else arm follows the try statement. Body and
  handler exits are threaded through it and it stays behind the last handler as a jump no path reaches. When
  the `if` statement ends a loop body the jump over the else arm was itself threaded to the loop header before:
  it is a backward `JUMP_ABSOLUTE`, while body and handler exits still name the latch (a later
  `JUMP_ABSOLUTE` to the same header).
- In `try/except/else` the body exit is `JUMP_FORWARD else` and every completing handler leaves by
  `JUMP_FORWARD end`, where `end` follows the else suite.

## Proofs

`py_k81_binding` (3.6/3.7): the name cleanup of a bound handler whose suite never completes. Checked: the cleanup
plan's region for this `SETUP_FINALLY` (binding, not a `with`, the release's unwind slots), the three cleanup
instructions with the handler's name in both stores, both `None` constants, the `END_FINALLY` operand, the exact
dead prefix of the release (none behind a return; `POP_BLOCK`, `POP_EXCEPT`, `LOAD_CONST None` behind a raise on
3.6; `POP_BLOCK`, `LOAD_CONST None` and the `POP_EXCEPT` behind `END_FINALLY` on 3.7), a plain exit jump, no edge
from outside into the handler, and a replay of the suite: every path ends in `RETURN_VALUE`, `RAISE_VARARGS` or a
re-raising `END_FINALLY`, stays inside, uses no `BREAK_LOOP` / `CONTINUE_LOOP`, and never closes a block it did
not open (block depth is replayed per path and must agree at every merge).

`py_k81_exit` (3.6/3.7): facts of every try statement that K66 cannot see because the code is unreachable or
because it checks reachable jumps only against a later jump with the same target. It returns the refusal
reason or nothing; it admits nothing.

- Body exit: a `JUMP_FORWARD` in front of the handlers that names the instruction behind them is refused when
  that instruction is an unconditional jump whose target address fits the exit (the pass would have threaded
  it), and a `JUMP_FORWARD` that names a later instruction is refused when the instruction behind the handlers
  is a forward unconditional jump (no else suite starts with one).
- Typed handler without a name: the suite in front of the handler's `POP_EXCEPT` (the whole suite when a
  return removed it) closes no block it did not open, and the `POP_EXCEPT` is not followed by `RETURN_VALUE`.
- Bound handler, for all three spellings (the I12 cleanup binding, K69, K81): no `POP_BLOCK` / `POP_EXCEPT` in
  the suite closes the name cleanup's block or the handler block. The exit jump behind the cleanup is not a
  `JUMP_FORWARD` to an unconditional jump whose target address fits it (instruction size with `EXTENDED_ARG`
  prefixes: 0xff, 0xffff, 0xffffff). A forward `JUMP_ABSOLUTE` exit needs its witness: the unconditional jump
  at the statement end (the instruction behind the handlers, or the continuation the try recovery computed
  behind an else suite) names the same target, or was threaded once more and the exit's target is an
  unconditional jump to the instruction the witness names now. Only when neither position holds a jump is the
  witness searched, inside the innermost block that holds the statement and never in an enclosing loop.
- For a handler `py_k81_binding` admits (the release's layout and a suite of which no path completes; a K69
  handler that ends in `if t: raise` has the same layout but completes and is not one), a `JUMP_FORWARD` exit
  names an instruction behind the statement that is not `RETURN_VALUE`.

The 3.8 `CALL_FINALLY` is replayed as a call: the finally suite is entered at the same depth and control
continues behind the instruction.

`py_k81_handler_exit` (3.6/3.7): the unreachable exit jump of such a handler inside a `for` loop does not make
the loop's `FOR_ITER` an unrecovered region target (the K77 rule for handler-only loops, for this exit). The handler
is one `py_k81_binding` admits, the loop owns a `SETUP_LOOP` block whose target follows the `POP_BLOCK` that
`FOR_ITER` names, and the dead exit names the loop header or an instruction of the same loop body behind it.

`py_k81_label`, `py_k81_same_label` (3.6/3.7): the K69 source label for a try statement at the end of an if arm,
extended to named handlers (K69 or K81 binding), handlers that end in `return` (no exit at all), handlers whose
`POP_EXCEPT; JUMP_ABSOLUTE` is dead behind a raise, and to the backward label form of a loop body. For the shared label the body exit
in front of the handlers is itself a raw `JUMP_ABSOLUTE` to the same target. Bare handlers
and any edge from outside into the handlers stay refused.

`py_k81_else` (3.6-3.8): the else suite of a try statement whose handlers do not all end by the same visible
route. The body exit is a raw `JUMP_FORWARD` to the first instruction behind the handlers; every completing
handler exits by a raw `JUMP_FORWARD` to one label behind it; exception-table/block entries and cleanup regions
that start in the suite end in it; no edge enters the suite from outside and none leaves it except to the label.

## Not recovered

- 3.8 `return`, `break` and `continue` through `finally`, `with` and bound handlers (`POP_BLOCK`, `CALL_FINALLY`,
  `POP_FINALLY`, `ROT_TWO` protocol): the cleanup plan has no model of the inline unwind; all 3.8 objects of
  the "legacy shared cleanup" class need it.
- A try statement with a bare handler in a `finally` suite, in a loop, or around a `with`: the dead
  `END_FINALLY` of the bare handler has no proven owner there.
- Tests (`and` / `or`, chained comparisons) whose target leaves a protected range, and if-joins that mix
  protected and unprotected arms.
- A `JUMP_FORWARD` exit that names an unconditional jump although the final address fits: refused. The pass
  decides on addresses before it removes NOPs, so a compiler output whose final address fits only after that
  removal is refused as well.
- Code the pass never saw (a line table entry of 255) keeps unthreaded exits and is refused by the same rule.
