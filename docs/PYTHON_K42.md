# K42: unprotected 3.10-3.13 branch skeletons, copies and stack shapes

Private recovery proofs added by job K42 for CPython 3.10-3.13 code objects without
exception-table entries (protected code is K41's area). Every proof states a bytecode
fact, checks every operand, jump kind and stack effect it relies on, and declines with
the existing named fallback otherwise. Structured output is still checked only by the
unchanged strict comparator in the gates; nothing here weakens a guard.

| Proof | Files | Releases | Shape |
|---|---|---|---|
| Implicit exit copies | `xxdecompiler_python_clones.c` | 3.10, 3.11 | `if a and b:` / nested ifs / a `for` at a function end. The compiler copies the implicit `return None` once per predecessor, so a nested test jumps to a later copy than the arm's own exit. |
| Implicit-return spelling | `py_clone_spelling`, `py_clone_implicit_return` | 3.10, 3.11 | A code object with redirected copies must print every implicit copy as a dropped terminal return; an explicit `return None` (own source line) stays explicit. Otherwise the object falls back. |
| Positive suite ending in break | `py_k42_terminal_suite` (from `py_skeleton_positive`), `py_plain_for_guard` | 3.12, 3.13 | `for ...: if x is/in y: ...; break` as the last statement of the body. |
| Threaded last nested test | `py_k42_threaded_join`, `py_k42_retarget` | 3.10-3.13 (seen on 3.12) | The false edge of the last nested test of an if arm goes straight to the if/else join. |
| Nested-loop return | `py_k42_return_pops` | 3.10-3.13 | `return value` inside k nested `for` loops: k `SWAP 2; POP_TOP` pairs. |
| Rotated None loop | `py_k42_none_origin` | 3.12, 3.13 | `while x is (not) None:` whose test is cloned into the latch. |
| Late empty tuple | `py_k42_late_empty_tuple` | 3.10-3.13 | `f(**kw)`: the empty positional tuple is folded after code generation and is the last pool slot. |
| Negated / asserted chain | `py_k42_negated_chain` | 3.10-3.13 | `if not a < b < c: suite`, `assert a < b < c[, msg]`. |
| Compound rotated while | `py_plain_while` (local edit) | 3.10-3.13 | `while a and not b:`: a final conjunct that leaves on true is `not b`. |
| Raise tail | `py_values_tail` (local edit) | 3.10-3.13 | `raise E(x if c else y)`: the terminal `CALL; RAISE_VARARGS 1` suffix copied to both arms. |

## Implicit exit copies (fail-closed details)

`py_clone_exits` runs after normalization and before the graph is built. A copy is
`LOAD_CONST None; RETURN_VALUE` that is not fallen into, whose two ops carry one source
line, equal to the line of every edge into it (an explicit `return None` statement has its
own line). A conditional jump or `FOR_ITER` exit to such a copy is redirected to an
identical, consecutive earlier copy only when an earlier test of the same code object
targets that earlier copy and the jump lies inside that test's arm. The redirected norm
is graph-built and stack-dataflow-checked again (reducible, no unreachable block except
the orphaned copies, equal stack depth at every join); on any failure every target and
flag is restored. Copies left without an entry are marked dead machinery (the
`PY_LEGACY_DEAD` bit, otherwise unused on 3.10-3.13). Redirection never changes
execution: both copies are byte-identical frame exits entered with the same stack.

## Integration notes

- Shared edits are small hooks; see the K42 report for the list.
- K41 (protected code) can lift the `exception_count == 0` gates once its own proofs
  hold for these shapes; the clones pass refuses any code object with an exception
  table or `SETUP_*` op.
- Tests: `tests/python/test_k42.py` (fixtures in `tests/python/k42/src`, snapshots in
  `tests/python/k42/expected/py310..py313`), registered as `xxdecompiler_python_k42_<tag>`.
