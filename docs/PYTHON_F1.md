# F1: an entered loop latch is a printed `continue`

F1 closes an accepted mismatch on unedited compiler output: on 3.12, 3.13 and
3.14 the function `settle` of `tests/python/k82/sources/threaded_try.py` was
printed without the `continue` that ends its loop body. The code lives in
`src/xxdecompiler_python_f1.c` (documented in `src/xxdecompiler_python_f1.h`)
and is reached through short hooks. `tests/python/test_f1.py`
(`xxdecompiler_python_f1_<release>`, 3.10-3.14) keeps the fixtures, the
required facts and the one-fact edits.

## The compiler fact

The CPython compilers retarget a jump whose destination is an unconditional
jump (jump threading). 3.10 and 3.11 do it when both jumps carry the same
line; 3.12 and later also when the destination carries no line. The backward
jump a `for` statement emits after its body (the latch) carries no line, and
from 3.14 the latch of a top-tested `while` statement is the same kind of
jump. A jump that still aims at such a latch therefore proves that the latch
has a line of its own: the source ends the loop body with an explicit
`continue`. Printed without it, the compiler threads the entering jump
straight to the loop header and the code differs.

`py_f1_entered_latch` states this proof. Jumps that prove nothing are left
out. On 3.12-3.14 an entered latch that shares the line of the instruction
falling into it has no line of its own (the compiler's line-less latch takes
that line); such input is not compiler output and is refused ("entered loop
latch has no line of its own (the compiler threads such a jump to the loop
header)"). A table without lines is judged by the jumps alone.

| Release | Not a proof | Why |
|---|---|---|
| 3.12-3.14 | a conditional jump over exactly one backward jump to the same header | the assembler's reversal of a backward conditional jump |
| 3.12-3.14 | a jump from another exception-table range (a try body exit) unless, on 3.13+, something also falls into the latch | the exit crosses the block end marker and is never threaded; 3.13+ gives every such entry its own copy of a line-less latch, so a shared latch has a line |
| 3.13, 3.14 | a conditional jump behind the protected range of a try (its else suite) or in a finally copy, when nothing falls into the latch | these suites end in a jump the compiler does not thread through |
| 3.10, 3.11 | every conditional jump, `break`, and the normal exit of a with statement | they carry a line and are never threaded to a line-less latch |
| all | comprehension bodies | their latch carries the element line |

## Hooks

| Hook | Where | Effect |
|---|---|---|
| `py_f1_entered_latch` | `recover_range`, the unconditional jump case of a `for` body | an implicit latch that is entered becomes a `continue` statement (unless the joined if/else `pass` marker already owns it) |
| `py_f1_while_continue` | the three 3.14 top-tested `while` builders (`loops314`, `decision314`, `while_or314`) | the suite gets a trailing `continue` that owns the latch |
| `py_f1_review` | after the R9 tree review | every entered latch of a printed `for` (3.14: also `while`) must be owned by a printed `continue` or by the if/else `pass` marker; otherwise the object is refused with "entered loop latch has a line of its own but no printed continue" |
| `py_f1_later_line`, `py_f1_same_line` | `py_cleanup_region` (try/finally, 3.11-3.14) | see "Line markers before a finally copy" |
| `py_f1_finally_pass` | `py_cleanup_region` (try/finally, 3.10) | see below |

Two small fixes outside the new file:

- `xxdecompiler_python_cleanup.c`, 3.10: a `continue` that ends a with body
  after other statements leaves its line marker in front of the normal exit,
  and that exit jumps back to the loop header itself. The marker was printed
  as `pass`; it is now the `continue`.
- `xxdecompiler_python_regions.c`, 3.10: a call whose only argument is a
  lambda was taken for a decorator application and printed as the lambda
  alone (`run(lambda: job)` became `lambda : job`). The existing lambda
  exclusion of 3.6-3.9 now covers 3.10 (found while probing; accepted with a
  `co_stacksize` mismatch before).

## Line markers before a finally copy

Found by the class search. A statement without code that ends a try/finally
body (`pass`, or a `continue` whose unwinding is the finally copy that
follows) leaves a line marker between the protected range and the normal
finally copy. It was dropped and the printed source compiled without it.

- 3.11-3.14: a NOP directly behind the protected range that starts a line
  after every line of the body is printed as `pass` (a `continue` there
  compiles to the same code). A `pass` that starts the finally suite also
  starts the handler copy and is left to the existing rules. A NOP there
  without a later line is left as before (the join of an `if` whose arm ends
  in `raise`, the exit of a nested loop or protected statement). A refusal
  of every other line was tried and removed: the comparison does not read
  line tables, and the rule cost verified line edits of older fixtures.
- 3.11-3.14: the same marker inside the protected range is refused ("try/finally
  body ends in a protected line marker the compiler leaves unprotected").
- 3.10: the POP_BLOCK that ends the body is a jump target and starts a later
  line: the body ends with `pass` (without it the compiler gives the jumping
  arm its own finally copy). When a conditional jump enters that join, the
  whole body has no line and the finally copy behind it runs straight into a
  return, the object is refused ("try/finally body has no line to tell a
  trailing pass at its join").

## Finish: the R9 full-fixture sweep

The R9 sweep of every fixture with one-fact edits found 28 rows that I14
verified and F1 refused, and three new-seed rows F1 accepted with a
mismatch where I14 refused. All are settled:

- 3.11-3.13, a try/except fused with its finally (`try: ... except: ...
  finally:` as one statement): a marker on a later line before the finally
  copy is the exit of the inner try (its line edited, or a one-line `try:`
  followed by `pass`, which compiles to the same code). It is no longer
  printed as `pass`; the pass split the statement and was refused by the
  exception-table proof (`cleanup.c`; `fused_marker.py`).
- 3.10, `py_f1_finally_pass`: a join that only one jump or fall-through
  enters compiles alike with and without the trailing `pass`; the refusal
  now needs two entries. For a join with two entries, a line of the body
  that a return left before reaching the join (lines from the finally's first
  line on are the finally copy's, not the body's) also tells the pass.
- 3.14, module work: the F1 review and the latch proofs charged work for
  every instruction of every loop. They now charge only for jumps, and the
  per-latch proof runs only for latches a jump aims at. Batches of 150 edited
  copies that I14 finished within the module work budget finish again.
- 3.11-3.14 with statements: a jump of a with body that skips an unprotected
  marker ending the body (nothing enters it) and goes straight to the with
  exit is not compiler output; the compiler aims such a jump at the marker.
  The object is refused ("with body ends in an unprotected line marker that
  no jump enters"). Lines cannot tell this: `with a as obj.value: pass` and
  the exit marker of a loop that ends the body are unprotected and entered by
  nothing in compiler output.
- All releases, `break`: a jump to a loop exit that is itself an
  unconditional jump to a jump back to the same loop's header (its latch or
  a `continue`) is no break ("break target jumps
  back into its own loop").
- 3.6, `r8/sources/width_history.py` `plain_45` (unedited, inherited from
  I14): the 3.6 peephole pass deletes the dead `else` jump behind a return
  after choosing the jump widths. R8's width check now runs on 3.6 too, with
  the deleted jumps modelled for the plain `if`/`return` form; tuple or
  frozenset constants, an `or` and an `assert` are left unjudged
  (`r8.c`, `r8_peephole36`). 3.7-3.9 already refused it.

`test_f1.py` pins these edits (REQUIRED_EDITS) and the fixture
`f1/sources/fused_marker.py`.

## Open

- 3.10/3.11 hand edits that I14 also accepts with a mismatch, left as they
  are: `latch_try.py` `nested_inner` and `with_plain` (one jump edit each: a
  conditional or with-exit jump retargeted to the loop header), 3.11
  `finally_marker.py` `try_in_finally_body` and `nested_pass_after` (two jump
  edits each: the exit of the nested try retargeted past the marker). The
  test leaves these functions out of the edit lists of those releases.
- The marker before a finally copy is told from a structural NOP by its line
  alone. Input whose line table was edited (K76 `nolines`, `line`,
  `line_only` edits of `finally_marker.py`) can still be printed without the
  `pass`; I14 accepts the same rows. 3.10: a line-less copy of
  `try_in_finally_body` and `nested_pass_after` (unconditional join) likewise.
- `while` loops with a trailing `continue` are refused on most releases by
  older rules ("backward jump/continue target"); F1 recovers the 3.14
  top-tested form only.
