# Open spans in protected code, CPython 3.10 to 3.13

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

A code object that owns an exception table used to lose every region proof written for unprotected code (the K42 family in `values.c`, `plain.c`, `skeleton.c`, `k42_shapes.c`, `branches.c` and `shapes.c`): those proofs refuse the whole code object when it has one entry. Most of the statements of such an object are nevertheless ordinary: they stand in front of, between or behind the protected statements, or they form the body of one protected suite. On 3.12 and 3.13 an inlined comprehension alone gives a function an exception table. `xxdecompiler_python_open_spans.c` offers exactly those statement runs to the unprotected proofs.

## The proof

An open span is a run of instructions in which no exceptional transfer can tell one instruction from another:

- every instruction is reachable through ordinary edges from the entry (handlers are entered only through the table);
- every instruction has the same innermost protected suite. The extent of a suite is the hull of all table entries that share one handler, so a line-dependent table gap stays inside its suite. The innermost suite may be "none";
- inside a suite an instruction is covered by that suite's own entry, or it is one of the release's non-raising compiler edges in a table gap: `NOP` from 3.11, an unconditional jump from 3.12, a popping test on 3.13. An uncovered effect inside a suite ends the run;
- entries never overlap and all entries of one suite agree on depth, lasti and handler layout. Otherwise the whole code object is not offered;
- no instruction is a handler target, exception/cleanup machinery (`PUSH_EXC_INFO`, `POP_EXCEPT`, `RERAISE`, `CHECK_EXC_MATCH`, `WITH_EXCEPT_START`, `BEFORE_WITH`, `POP_BLOCK`, setup instructions), a suspension, a marked generator/cleanup gap or a restored handler edge;
- nothing that only a handler reaches jumps into the run behind its first instruction (a handler may join at a statement boundary, never inside a statement);
- a `LOAD_CONST` of a code object belongs to a run only when the module's code objects are proven to be stored in creation-tree preorder, so that the child and all its descendants can be restored after a declined probe.

Such a run means exactly what it means in a code object without an exception table, at its position. Generators, coroutines, generator expressions and releases other than 3.10 to 3.13 are never offered. Tables with more than 1,024 entries, runs longer than 65,536 instructions, more than 4,096 view recoveries per code object, more than 256 created code objects per run and frames deeper than 48 keep the ordinary path.

## Recovery

`recover_range` calls `py_open_span` at a statement boundary (empty expression stack, no pending keyword, assertion or parallel-assignment state). The frame gains no local: the recursive frame stays at 12,088 bytes.

1. A run inside a suite is considered only while that suite's own try/with region is being recovered (`active`). At the first instruction of a statement that is not entered yet, the same instructions are the protected statement itself and stay with its region proof.
2. The established recovery keeps priority. The run is probed with the ordinary code view, with this module silent. Every statement that probe proves is marked and left to the ordinary path, also in nested frames. Already recovered code is not respelled.
3. Only a refused statement run is recovered through a private copy of the code without exception entries, try, star and cleanup regions. The copy is adopted for the whole run, or the run is replayed up to the last statement boundary the copy reached; the refused statement then continues on the ordinary path.
4. Every declined probe restores all instruction claims, edge annotations, definition-layout marks, exception claims, the diagnostic, and every code object (with its descendants) that the probe may have created.

A trailing `NOP` is the marker of the next protected statement and never part of a run. A run without any jump is straight-line code and is not probed.

## Release rules found with the strict comparator

- 3.13 ends a try/with clause with an uninterruptible jump, which blocks the threading of a test onto a loop backedge. A forward test whose target is a `JUMP_BACKWARD` therefore marks a clause end; it is never part of a run. `py_open_span_guards` also refuses a recovered body in which a forward test skips an explicit `continue` and lands on the adjacent implicit latch: the flattened loop tail compiles to an inverted test (reason `protected loop tail keeps an unproven clause-end latch`).
- 3.12: two unconditional jumps share a straight effectful tail in front of two adjacent `return None` copies and more code follows. The explicit-return spelling makes the compiler clone the tail per arm. The detached path refused that history already; a module body recovered through open spans publishes such a function at its creation site, so `py_open_span_site` refuses the same history where a body is published at its creation site (same diagnostic as the detached refusal: `detached imported call has a shared effectful tail before adjacent implicit returns`). The detached path itself is unchanged.

Three defects of the protected recovery itself surfaced on small sources and are fixed in `xxdecompiler_python_exc.c`:

- a final `return None` entered by two ordinary edges (a test and a fall-through) is a shared source statement, not an implicit exit copy (`implicit_none`);
- 3.11 copies only the line-less implicit `return None` into a handler; any other suffix shared by the normal path and a handler is an explicit handler return and is no longer factored out of the try;
- 3.13 keeps a line marker in front of a continuation that a test enters behind a terminal arm; without that marker the shared suffix is the last statement of the suite.

One cleanup rule is widened in `xxdecompiler_python_pending.c`: 3.12 and 3.13 spell one source load of a local as `LOAD_FAST` where the compiler proved it bound and as `LOAD_FAST_CHECK` where it did not, and 3.13 fuses adjacent plain loads into one instruction. The normal and the exceptional copy of a finally suite that reads a local bound inside its try suite therefore differ in exactly that spelling. `py_cleanup_effect_equal` treats the two spellings of the same local as one effect; a different local, a different operand or any other instruction difference still refuses the copy.

## Tests

`tests/test_python_open_spans.c` builds normalized code by hand and checks the run proof directly: suite hulls, table gaps, handler entries, overlapping or inconsistent entries, machinery, unreachable instructions, release limits, the 3.13 clause-end test, the latch guard and exhausted work. `tests/python/test_open_spans.py` compiles the five original modules in `tests/python/open_spans/src` at optimization levels 0, 1 and 2, checks every structured object with the unchanged strict comparator, pins the structured functions per release and compares new snapshots in `open_spans/expected/py310..py313`. Hand mutations (an entry reaching into an unprotected statement, an uncovered effect inside a suite, one suite with two depths, a handler exit entering a statement or a suite, an exceptional finally copy that loads another local) must leave the mutated function a fallback. No fixture, generated source or corpus input is executed.

Regenerate only this family's snapshots with the matching interpreter:

```text
python -I -B tests/python/test_open_spans.py --driver <source-driver> --work <scratch> --update-snapshots
```

There is no public API or ABI change. Python 2.7, 3.6 to 3.9 and 3.14 cannot enter this module. The unprotected proofs themselves are unchanged: every later improvement of them applies to open spans without further work. K47's measurements are under `qt5/private_docs/evidence/python/K47/`; the full report is `reports/K47.md`.
