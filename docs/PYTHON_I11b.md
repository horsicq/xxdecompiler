# I11b: K76 on top of I11, and the review of K76's refusals

I11b integrates K76 (3.10-3.14 refusals in protected code, `PYTHON_K76.md`)
into I11. The merge had no conflicts: K76's hooks in `regions.c` are for
3.10 and later, I11's are for 3.6-3.9, and the two meet at one dispatch per
construct. Measured as merged, every release equals I11 exactly.

A review of K76's final code named two possible losses and four possible
holes. Each was rebuilt as an original example
(`tests/python/i11b/sources/review.py`) and checked with the installed
compilers (compile only). Three were real and are closed here; the others
were not reproducible as stated. Nothing below changes a verified object of
the standard library or of the upstream corpora on any release.

## Narrowed refusals (K76 refused output that compares equal)

| Rule | Release | What K76 assumed | Fact | Change |
|---|---|---|---|---|
| else suite ending with a loop needs the try-end marker | 3.12 | a statement behind such a try always keeps the marker | CPython copies a short exit block (a few instructions ending with a return, for example `return 9` or `x = 1` plus the implicit return) into every predecessor, the handler included; the marker goes with the jump it would precede | `k76_copied_continuation`: no refusal when a handler leaves `POP_EXCEPT` into a jump-free sequence ending with a return that equals the instructions directly in front of the dispatch block |
| exit of an infinite loop behind the recovered range (`py_k76_forever_exit`) | 3.12, 3.13 | such an exit is the enclosing loop's exit or the region exit | a `case` body that ends with `while True:` leaves through its `break` to the join behind the `match`; the case recovery does not pass that join down | allowed when the loop ends the range and another jump between the range end and the exit names the same exit |

## Tightened refusals (accepted with a mismatch before I11b; I11 too)

| Rule | Release | Hole | Change |
|---|---|---|---|
| outer-header exemption in `recover_range` (K76) | 3.10, 3.11 | an inner `while True:` ending a `for` body with its `continue` retargeted to the `FOR_ITER`: the edited jump was taken as the outer latch, so `region_end > loop->latch` held and the output printed `break` | on 3.10/3.11 the outer latch must lie in front of the inner loop's header (those releases keep the for latch behind a `break`; 3.12 and later drop it, so there the threaded `break` of `p5/while_true_nested` is the only jump to the header and stays accepted) |
| handler exit kind (K76, 3.13/3.14) | 3.13 | a handler ending with an `if` that only falls through, inside a `while` loop, whose `JUMP_BACKWARD_NO_INTERRUPT` exit was widened to `JUMP_BACKWARD` | an `if` as the handler's last statement keeps the exemption only when it holds a leaving statement (continue, break, return, raise) or another compound statement (`k76_if_leaves`) |

## Claims that did not reproduce

- A late line on a try-end marker that is not behind `END_FOR` (`try: if flag:
  ...; return 1` followed by a statement): every line-table edit of the
  example (late, first, none, only-this, only-NOPs, no table) is refused or
  compares equal on 3.12-3.14 (`test_i11b.py` keeps the sweep).
- Block order skipped inside `except*` and `try/finally`: the examples are
  fallbacks for other reasons on every release (`except*` protocol, finally
  copies), so no output is produced. The proof still skips those subtrees;
  if a later lane recovers such shapes, the order proof must walk them.
- The handler exit-kind example given (a `for` loop): CPython 3.13/3.14
  already emit the interruptible `JUMP_BACKWARD` there (the exit is threaded
  through the interruptible latch), so the stated edit is the identity. The
  `while` loop form was real (above).

## Still open (inherited from I10, accepted by I11 as well)

The edit sweep of the new fixture finds jump retargets that every driver
since I10 accepts with a mismatch: 3.10/3.11 `case_forever` (one edit each,
the unedited function is a fallback), 3.11-3.14 handler-tail and loop-test
retargets in `while_handler_if`, `for_handler_if`,
`while_handler_if_continue`, and one 3.14 `else_loop_call` jump. I11b accepts
a subset of what I11 accepts and nothing more; see `reports/I11b.md`.

## Tests

`tests/python/i11b.cmake` registers `test_i11b.py` for 3.10-3.14: controls
that must compare equal (including the two restored K76 losses), the
compiler-made `arm_forever` that I11 accepted with a mismatch (3.12-3.14,
must be refused), the two edits above, and the line-table sweep.
