# Protected suites, round 3 (K52): CPython 3.10 to 3.14

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

From 3.11 the compiler describes protection with an exception table, and it ends a table entry in front of every
instruction of a suite that cannot raise. The suite's last source statement therefore often leaves the protected range
although it is still part of the `try`, `with` or `finally` suite. `xxdecompiler_python_k52.c` holds five proofs for
those layouts. Each is a predicate over the normalized instructions and the decoded table; the callers in
`xxdecompiler_python_exc.c` and `xxdecompiler_python_cleanup.c` keep every check they had. Nothing is transformed before admission: the shared damaged-input, whole-code and test admission
(`py_damaged_code`, `py_proof_code`, `py_proof_test`, `py_input_proof`) runs unchanged in front of all of them.

## 1. Exit plumbing behind a try suite (`py_k52_try_tail`, 3.11 to 3.14)

```python
try:
    if editor.before(index, 'mark'):
        editor.bell()
        return
except LookupError:
    pass
editor.insert(index, text)
```

The table entry of this try ends in front of the arm's `return`; the failed test jumps behind the protected range, on
3.11 to 3.14 to a line marker (`NOP`) in front of the continuation, or straight to the continuation or to a copy of
the implicit `return None`. The region recovery used to refuse the test (`control-flow region over exception-protected
(try/except) code is not recovered`).

The proof returns the logical end of the try suite. It holds when

- a jump of the suite enters `(protected_end, normal_end]`;
- every instruction of `[protected_end, reach)` is a constant return pair, a lone `RETURN_VALUE` (its value was
  computed inside the protected range), a `NOP` or an unconditional backward jump into the suite (the latch of a loop
  that ends the suite). None is claimed machinery, a setup, suspension plumbing or a marked cleanup or generator gap;
- nothing outside the suite jumps into the run and no handler target lies in it;
- every table entry that touches the run also covers the first instruction of the suite and belongs to another handler
  (an enclosing protection). An entry of the try's own handler, or of any handler that starts inside the try, refuses.

Those instructions cannot raise. Stating them inside the try suite does not change which handler sees which exception.

Five rules were found with the strict comparator and the existing fixtures and are part of the proof:

- A jump to the end of the normal range itself is the join the established recovery already places, together with
  the marker in front of it (`try: if a: x() else: y()` on 3.13). The proof acts there only when the run holds an exit
  that recovery does not place: an arm's constant return, or a loop latch.
- A loop latch is accepted only directly in front of the join that out-of-line handlers share. In front of a terminal
  continuation the established loop-exit provenance keeps the suite (`compose/src/try_while.py`).

- A marker `NOP` at the reached target is the compiler's suite end. It is claimed and the suite ends behind it; the
  code behind it is the `else` suite or the continuation, exactly as before.
- Without a marker a reached constant return is a statement of the suite (`if a: return 5` / `return 7` inside the
  try). Only a final `return None` in front of the handler dispatch stays outside: when no handler continues behind the
  try, it is the implicit exit the suite shares with its handlers, and both spellings compile to the same instructions.
- A marker followed by an explicit `return None` at the end of the normal range is refused: the exception recovery
  drops a final `return None` as the implicit exit, and without that statement the compiler emits no marker
  (`pydoc._getargspec` of 3.13 mismatched in a development sweep).

An arm that falls off the try suite prints an explicit `return None` in these functions. That spelling compiles to
the same instructions as the original; presentation is not part of the proof.

## 2. A try that ends a with suite (`py_k52_with_nested_exit`, `py_k52_with_final_exit`, 3.11 to 3.14)

```python
with stream:
    try:
        stream.write(text)
    except OSError:
        pass
```

3.12 and later place the handlers of the try behind the manager's normal exit call. The try suite is covered by its
own entry, so no entry of the manager ends in front of the exit call and `with_region` found no normal cleanup copy
(`context manager acquisition, suppression or cleanup copies are not proven`: 41 objects on 3.12, 42 on 3.13 in I6).

`py_k52_with_nested_exit` enumerates the ends of try entries directly inside the manager whose handler unwinds,
through its own `COPY 3; POP_EXCEPT; RERAISE 1` epilogue, into the manager's handler at the manager's depth, and whose
protected range ends there (no later piece of the same try: the handler island of an inner manager or a suspension
island behind the exit call leaves the try recovery with a continuation it cannot place; `json.tool.main` and
`asyncio.unix_events._make_subprocess_transport` mismatched without this rule). The caller still matches the exact
exit call with the established `py_cleanup_with_copy`. `py_k52_with_final_exit` lets that call be the suite's normal
completion although exit calls of pending returns in the out-of-line handlers follow it physically: no entry of the
manager covers an instruction between the call and the try's handler dispatch.

## 3. A with suite that always returns a value (`py_k52_with_return_resume`, 3.10 to 3.14)

```python
with quiet(OSError):
    return root.stat().modified
cache.clear()
```

The normal path returns the saved value behind the exit call; only the suppression epilogue reaches the statement
behind the `with`. The established rule accepted that statement only when it was the implicit `return None`. Any
statement is now accepted when nothing of the manager's own suite jumps to it, it is no handler target and no claimed
machinery. A forward jump of the epilogue over the unwind island is followed to that statement.

## 4. Finally suites around nested tries (`py_k52_finally_resume` and one hook, 3.11 to 3.14)

```python
try:
    if stream:
        try:
            worker.run(stream)
        except KeyError:
            worker.recover()
    worker.finish()
finally:
    stream.close()
```

An entry of the finally ends where the nested try's own entry takes over, and another one ends with the jump by which
the nested handler returns into the still protected suite. Neither is an exit of the suite, so no cleanup copy follows
them and `finally_region` refused (`finally copy effects, execution count or pending exit are not proven`).
`py_k52_finally_resume` proves both cases: the nested try unwinds into this finally
(`py_cleanup_nested_protection`), or the jump target is covered by an entry of this finally at its depth. It is asked
only after the established copy match has failed at that entry, so every layout that had a copy keeps it (a loop latch
in front of a real exit copy must not be mistaken for a return into the suite: nine verified objects of 3.11 were lost
in a development sweep before this order).

When every handler of the nested try leaves the suite (`except K: ...; raise` with `finally`), the table has no entry
of the finally in front of the normal cleanup copy at all. The copy then follows the nested try's protected range; it
is matched with the established `py_cleanup_match_suite` and accepted only as a normal completion (not in front of a
`RETURN_VALUE` or a jump). This hook is offered on 3.11 to 3.13 only: on 3.14 the statements behind such a try were
dropped in a development sweep (`zipimport._get_decompress_func` mismatched), and that release keeps its refusal.

## Not covered

3.12 alone keeps a line marker behind a branching arm of the normal copy of `finally: if f: f.close()` when a statement
follows the try; the exceptional copy has none, so the effect-graph match of `xxdecompiler_python_cleanup_graph.c`
refuses the pair (`finally/with cleanup requires P8 pending-exit recovery`). Skipping an unclaimed `NOP` of the normal
copy in front of the instruction paired with a terminal re-raise recovers the shape and verified in development, but
six existing 3.12 test families use exactly this function as their unrecoverable control; the rule is left out so
that their pins and snapshots stay as they are. A marker in front of an explicit final `return None` behind a try
(section 1) and a manager whose last statement is a try around another manager (section 2) are named fallbacks too.

## Bounds

All proofs spend the shared work budget per visited instruction and entry, allocate nothing and recurse nowhere. The
tail run is limited to 4,096 instructions and the nested-exit walk to 4,096 table entries. `py_code` has no new field
and `recover_range` no new local.

## Tests

`tests/test_python_k52.c` builds normalized code and tables by hand and checks every precondition of the five
predicates directly. `tests/python/test_k52.py` compiles the original modules in `tests/python/k52/src` at
optimization levels 0, 1 and 2 with the matching interpreter, checks every structured object with the unchanged strict
comparator, pins the structured functions per release, pins the named refusals and compares the snapshots in
`k52/expected/py310..py313`. Hand mutations (the handler exit enters the run behind the protected range, the try entry
ends in front of an effect, a foreign entry covers the run, the finally or the manager no longer covers the nested
unwind epilogue, the nested handler skips a protected statement, the nested try ends early) must leave the mutated function a fallback. Nothing is executed.

```text
python -I -B tests/python/test_k52.py --driver <source-driver> --work <scratch> --update-snapshots
```

There is no public API or ABI change. Measurements are under `qt5/private_docs/evidence/python/K52/`; the report is
`reports/K52.md`.

## R3 review: extra preconditions

R3 edited real compiled code objects in one fact each and found accepted mismatches. The proofs now also check:

- `py_k52_try_tail`: the compiler keeps the try suite's end (its POP_BLOCK) as a marker NOP only when exactly one
  edge enters it. A marker reached by two or more jumps, a direct join (no marker) reached by fewer than two jumps,
  and a non-marker target behind the run that is entered by one jump, lies outside every piece of the try and has no
  marker inside the run (3.11 keeps an exit jump instead, which is accepted) are refused. A direct join on a NOP is
  refused (the handlers and the suite would share the marker).
- `py_k52_with_resume_jump` (new, 3.12 and later): the statement behind the unwind island that the suppression
  epilogue jumps to is a cold block; no other jump may enter the epilogue jump or any instruction behind its target.
- `with_region` (nested exit walk): an exit call followed by a returned constant other than None needs the line
  marker of that return in front of the call.
- `bodies_covered` (`xxdecompiler_python_proof.c`, 3.11 and later): an instruction inside a try body that unwinds to
  another handler must belong to a nested statement whose handler unwinds (through its own entries) into the body's
  handler; a hole that unwinds to an enclosing handler is refused.

`tests/python/test_r3.py` (registered by `tests/python/r3.cmake`) keeps every case: the mutated function must be a
named fallback or verify strictly, and the unmutated controls stay structured.
