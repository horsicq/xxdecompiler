# K85: jumps aimed at a loop header or a loop latch

K85 closes most of the one-fact jump edits that F1 still accepted with a
mismatch (F1's inherited list, rows `["jump", from, to]`: 143 rows on 3.6-3.14).
In every such row the decompiler recovered a statement tree whose recompiled
code differs from the input only in where one jump goes. K85 does not change
the recovery. It adds a review after F1's (`py_k85_review` in
`src/xxdecompiler_python_k85.c`, called from the review chain in
`src/xxdecompiler_python_regions.c`) that refuses a code object when a jump
goes where the CPython compiler never puts it. `tests/python/test_k85.py`
(`xxdecompiler_python_k85_<release>`, 3.6-3.14) keeps the fixtures, the
one-fact refusals of the inherited rows and the jump/sense edits of the
fixtures.

## Compiler facts and rules

Every rule states one fact of the compiler. If the input breaks it, no source
compiles to the input, so the input is refused (fallback) with the rule's
reason. Each rule was checked against the stdlib of its releases (compile
only) and the ten-release measurement, and loses no verified object or
complete module (reports/K85.md).

| Rule | Releases | Compiler fact | Reason (short) |
|---|---|---|---|
| D | 3.6-3.9 | The peephole pass threads a jump through an unconditional jump. K74 accepts a jump that still aims at such a jump only when another jump to the same final target is a witness. A printed `continue` is no witness: its jump never aimed at the threaded one. | legacy jump ... witnessed only by a printed continue |
| Y | 3.10-3.14 | An unconditional jump to the next instruction is removed. | unconditional jump to the next instruction |
| X | 3.10-3.14 | A forward jump never skips one backward jump to reach an equal backward jump right behind it. The first one would be its threaded target. Not judged for a handler's exit jump, or when the skipped jump ends an else arm (`else: continue` / `continue`): there the jump aims at the statement after the try or the inner if. | forward jump skips one backward jump ... |
| A | 3.10, 3.11 | Outside comprehension and generator-expression bodies, a conditional jump never aims at a `for` header (`FOR_ITER`, or the async-for entry). The latch it would be threaded through carries no line at threading time. | conditional jump aims at a for loop header |
| W | 3.10, 3.11 | A `while` loop with a test repeats the test at its end. Only `continue` jumps back to the entry test. | backward jump to a while statement's entry test without a printed continue |
| B | 3.10, 3.11 | Every unconditional backward jump aims at a loop header, never at another jump. | backward jump aims at another jump |
| J | 3.10, 3.11 | The normal exit and a handler exit of a try statement both aim at the statement after it, not through different jumps to the same place. Not judged when one exit aims at a printed `continue`/`break`/`pass` (a real statement after the try that the other exit's own `continue` skips), and line-marker NOPs are not passed when following the jumps (a loop header's marker and the try's marker are different statements). | two exits of one try statement ... |
| G | 3.11-3.14 | The NOP that starts a finally statement's normal copy (POP_BLOCK) has no line. It keeps one only from its single entry. If its line comes from elsewhere, it is the marker of a missing `pass`. | a finally statement's entry marker carries a line its jumps do not give it |
| F | 3.11, 3.12 | When exactly one jump from the protected body enters the normal finally copy, that copy starts with a NOP carrying the jump's line. A jump from outside the try (the copy is then ordinary code after a body that always raises, e.g. `Future.__get_result`) proves nothing. | the only jump into a finally statement's normal copy leaves no line marker |
| C, E | 3.10, 3.11 | The normal exit of a `with` statement jumps to where its cleanup handler falls through. With a printed trailing `continue`, it goes to the loop header. | with statement's normal exit skips ...; with body ends in a printed continue ... |

Rules that read lines (G, F) only use the line table through F1's
`py_f1_same_line`. A table without lines proves nothing, so the rule does not
apply.

## Refuted rules (not kept)

- "A printed `continue` starts a line of its own", and its variant "a for latch
  with a line of its own needs a printed `continue`/`pass`". Both refuse real
  compiler output: `loop_match.dispatch_open`, and `keep_both`, `defer_each`,
  `inner_while` and `lookup_each` of `k85/sources/loop_jumps.py`. The strict
  comparator does not read line tables, so a latch's line is not a structural
  fact.
- Rule A without the comprehension exception lost 78 (3.10) and 74 (3.11)
  verified objects: in a comprehension, the filter and the latch share a line,
  and the compiler aims the filter at `FOR_ITER`.
- Rule T (3.12+: a jump to a line-less threaded exit jump): the compiler leaves
  such jumps in place (`pdb.Pdb.do_list`, `ftplib.FTP.ntransfercmd`). Removed.
- Rule M (an `if` arm's exit jump with a line nothing entering it gives) and
  rule R on 3.10-3.12 (a jump to a bare `return None` block carrying another
  entering jump's line). Both compare the line of two distant instructions,
  which the strict comparator does not compare: the full-fixture sweep `fs-kS`
  lost 54 (M) and 8 (R) verified edits, for example a printed `elif ...: break`
  (M) or a printed `return None` (R) reproduces the edited code exactly.
  Narrowing M (only exits aiming at another jump, not after a printed
  `pass`/`continue`) still lost 13 edits. Both withdrawn 2026-12-09; their 11
  inherited rows are open again.
- Rules X and J as first written refused real compiler output in the sweep
  (`try_else_only`, `except_continue`, `forever_handler_for`,
  `if_nested_else`, `try_in_else_after`, `label_loop.f`), 71 edits; narrowed
  as in the table.
- Rule J on 3.12+, rule F on 3.13+ (a `break` into the normal finally copy,
  `asyncio.BaseEventLoop.run_forever`) and rule F without the protected-body
  condition lost verified objects in the stdlib.

## Open rows

18 of the 143 inherited rows are still accepted with a mismatch (2026-12-09, driver kT):

- 3.9 `try_in_finally_body` `[19, 27]`: needs an exact model of where a try body ends.
- 3.11 `control_no_continue` `[8, 16]` and `[8, 22]`, `match_plain` `[17, 3]`: told only by
  a line (left to K86, which owns line edits).
- 3.12 `with_mid` `[37, 3]`: the 3.12 with-handler exit does thread to a line-less latch
  (24 stdlib handlers); told only by the line model (K86).
- 3.12 and 3.13 `nested_while`: the input equals compiler output of a source the printer
  prints with the inverted test sense (printer fix not done).
- Reopened by the withdrawal of R 3.10-3.12: 3.11 `while_and_c` `[13, 16]`,
  `while_try_n` `[17, 26]`, 3.12 `while_and_c` `[12, 14]`.
- Reopened by the withdrawal of M: 3.11 `try_in_if_else` and `try_then_more` `[26, 33]`;
  3.12 `if_else_first_c` `[14, 20]`, `with_mid` `[20, 26]`, `mid_continue` `[14, 20]`,
  `try_in_if_else` and `try_then_more` `[13, 19]`, `two_continues` `[14, 22]`. The same
  edits on 3.11 (`if_else_first_c`, `mid_continue`) verify with a printed `pass`: the
  printer, not a refusal, is the fix.

## Open edits of the K85 fixtures

`test_k85.py` runs K76's (3.10-3.14) or K66's (3.6-3.9) jump and sense edits
over `k85/sources`. The edits still accepted with a mismatch are listed in
`OPEN_EDITS` with their releases:

- Repeats of the open inherited shapes: `drain` = `while_try_n`, `try_quiet` =
  `control_no_continue`, `dispatch` = `match_plain`, `with_branch` =
  `with_mid`, `inner_while` = `nested_while`, `drain_else [14, 21]` =
  `while_else_c`.
- New: a case arm's exit that leaves past the statement after its `match`
  (`dispatch_skip`, `dispatch_guard`; 3.10-3.13). The exit jump has no owner in
  the recovered tree, so a statement-sibling rule cannot see it.
- New: `guarded_nested` (3.12, 3.13): the first test of a nested `if` in a
  try/finally retargeted to the body (the exception table differs).
- New: `drain_else [1, 14]` (3.8, 3.9, K66 generator).
- 3.13 `guarded [4, 8]` of the K85 fixtures: the `two_jumps` shape (rule F stops at 3.12).
- Reopened with M/R: `drain_skip`, `try_skip`, `try_skip_else` (3.11, 3.12), `keep_nested`,
  `keep_two_continues`, `with_branch [20, 26]` (3.12).

## Later rules (2026-12-09)

- R (3.13/3.14): an unconditional jump to a bare `return None` block. 3.13/3.14 copy every small
  exit block into the jump (0 survivors in the stdlib). The 3.10-3.12 form was withdrawn (see
  Refuted rules).
- F extended to 3.13+ for conditional entries only (a lone `break` into the normal copy gets no
  marker there).
- M withdrawn (see Refuted rules).
- I (3.10+): a jump from inside an `if` body to the first instruction of its else part (lost
  objects on 3.6-3.9).
- N (3.12+): a jump other than FOR_ITER aims at END_FOR.
- T removed (refused real compiler output).
