# K81 fixtures: terminal bound handlers, try statements at an if-arm end, try/except/else labels

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

Original MIT sources. Each defines one function `f`. Nothing in this directory is imported or executed:
`test_k81.py` compiles the sources with the matching interpreter, requires a complete recovery that the unchanged
strict comparator verifies, compares the snapshots under `expected/py36`, `expected/py37` and `expected/py38`, and
then changes one fact of the compiled function at a time (the K77 edit set plus the K81 edits). Every edit must be
refused or verify strictly; the edits marked required in the test must be refused.

## `sources/` (CPython 3.6, 3.7)

| Source | Shape |
|---|---|
| `bound_return.py`, `bound_mixed.py` | `except E as name` suites that end in `return` or `raise` (the name cleanup is reached only by an exception) |
| `bound_join.py`, `bound_three.py` | a terminal bound handler next to handlers that complete |
| `bound_loop_raise.py`, `bound_loop_return.py`, `bound_loop_two.py`, `bound_while.py` | the same handlers in a loop: their unreachable exit jump is the only other route to the loop header |
| `bound_if_raise.py` | the statement at the end of an if arm that has an else arm |
| `label_bound.py`, `label_return.py`, `label_raise.py`, `label_three.py`, `label_two_raise.py` | try statement at the end of an if arm: body and handler exits threaded to the target of the jump over the else arm |
| `label_loop.py` | the same if statement as the last statement of a loop body (the label is a backward jump) |
| `else_return.py`, `else_loop.py` | try/except/else with a returning or raising handler; the completing handlers jump over the else suite |
| `else_bound_return.py` | try/except/else with a returning bound handler next to a completing one |
| `with_if_raise.py`, `with_raise.py`, `finally_return.py` | bound handler suites with a `with` or `try/finally` statement inside; the first completes on one path (control for the replay: it must not be taken for a terminal suite) |
| `loop_if_raise.py`, `loop_if_raise_more.py` | completing bound handlers that end in `if t: raise` as the last or an inner statement of a loop body |
| `nested_loops.py` | a terminal bound handler in the inner of two loops: its dead exit names the inner loop only |
| `bound_global.py`, `bound_closure.py`, `bound_class.py` | the bound name stored by `STORE_GLOBAL`, `STORE_DEREF` and `STORE_NAME` (`bound_class.py` defines a class `f`) |
| `plain_return_loop.py` | a completing bound handler and a returning plain handler in a loop (an inserted `POP_EXCEPT` in front of the return is refused) |
| `wide_exit.py` | a try statement at the end of an if arm whose else arm is so long that the threaded address does not fit: the exits keep `JUMP_FORWARD` to the wide jump |

## `orelse/` (CPython 3.6, 3.7, 3.8)

| Source | Shape |
|---|---|
| `else_bare.py` | try/except/else with a bare handler whose else suite is another try statement |
| `else_with.py` | try/except/else whose else suite is a `with` statement |
| `else_returning.py` | try/except/else with a returning plain handler next to a completing one |

## Edits and pinned refusals

`test_k81.py` runs the K77 edit set and the K81 edits (labels `k81-...`): exit jump kind, exit target moved to
every other label and to instructions that are no label (next to the old target, at and behind every other plain
jump, behind every `END_FINALLY`), erased exits, return/raise exchanged, cleanup names, store/delete kinds
(`FAST`, `NAME`, `GLOBAL`, `DEREF`), the `None` constants, block closes exchanged or inserted, the dead exit
removed, and three line-table edits. For every edit marked required the refusal reason, the outcome of the
module object and the comparison status are pinned in `expected/py3N/reasons.json`; a changed or missing pin
fails the test. `--update-snapshots` rewrites sources and pins, `--explore` reports instead of failing.
