# K48: unprotected 3.10-3.13 code, round 2

Private recovery proofs added by job K48 for CPython 3.10-3.13 code objects without
exception-table entries (protected code is K47's area). Every rule either states a
bytecode fact that it checks completely or is an exact source equivalence (both spellings
execute the same statements in the same order); anything else keeps its named fallback.
Structured output is still checked only by the unchanged strict comparator in the gates.

| Rule | Files | Releases | Shape |
|---|---|---|---|
| Table-order retry: tail factoring | `xxdecompiler_python_k48.c` (`py_k48_value_spelling`, hook in `py_history_order`) | 3.10-3.13 | `if C: X; T` + `Y; T` (T copied by the compiler) becomes `if C: X else: Y` + `T`; also `Y` empty, a rest that ends the frame (`if C: X; T` + `raise ...`) and a suite whose continuation is `T`. |
| Table-order retry: value spelling | same | 3.10-3.13 | Right after a factoring: `if C: t = A else: t = B` + `T` becomes `t = A if C else B` + `T` (identical simple targets). |
| Negated first conjunct | `py_k48_negated_and` (hook in `recover_range`) | 3.10-3.13 | `if not a and b:` starts with a true-jump to the shared false target. |
| Negated reducer operands | `branches.c` `condition()` (`k48_negations`), `plain.c` `py_plain_while` (`py_k48_negatable_value`) | 3.10-3.13 | `not a or b or c`, `(not a) and b` in statement decisions and rotated while tests. |
| Assertion chains | `py_k48_assert_chain` (hook before the single-test assertion) | 3.10-3.13 | `assert a and b[, msg]`, `assert a is not b or c`. |
| Value and/or chain | `py_k48_value_chain` | 3.10, 3.11 | `a and b and ... and z or d` threaded to one join (JUMP_IF_TRUE_OR_POP / JUMP_IF_FALSE_OR_POP keeps the last term). |
| Chain stubs | `plain.c` `py_plain_chain` | 3.10-3.13 / 3.10, 3.11 | Copied cleanup suffix ending in `raise`; inside a loop a cleanup stub that copies the loop latch. |
| Copied value tails | `plain.c` `continuation_op` | 3.10-3.13 | `return (a, b, x if c else y)`: `BUILD_TUPLE/LIST/SET/STRING`, `FORMAT_*` in the copied suffix. |
| Generator filters | `branches.c` `py_branches_loop_if`, `gen.c` | 3.10-3.13 | Compound genexpr filters use the loop-body decision proof; a negated `is`/`in` clause from IS_OP/CONTAINS_OP is refused (a None test from a None jump keeps its jump). |
| Future annotations | `py_k48_annotation_text` (`defs.c`, `print.c`) | all | Annotation text printed verbatim only when it is one canonical unparsed expression of a small grammar. |
| Threaded arms | `py_k48_yes_arm` (call site of `py_k42_yes_arm`) | 3.10-3.13 (seen on 3.12) | A nested test threaded past its arm's own end jump to the if/else join; recovered on a private graph view with the jump pointed back at the arm-end jump. |
| Alternative join | `py_k48_alternative_join` (in `py_k42_threaded_join`) | 3.10-3.13 | The alternative of a threaded join ends in a frame exit but its own forward jumps reach the join. |
| Infinite-loop nested guard | `py_k48_terminal_arm` (in `py_branches_loop_guard`) | 3.10-3.13 | `while True:` nested arm `if not x: return/raise`. |
| Rotated-loop entry copies | `py_k48_rotated_entry` (in `py_clone_exits`) | 3.10, 3.11 | K42's implicit-copy redirection skips entry tests of a rotated while loop (I4 -> I5 regression). |

## Copied-tail size (fail-closed details)

CPython 3.10-3.13 copy a jumped-to exit block only when it has at most four instructions
(`MAX_COPY_SIZE`). A factored or value-spelled tail must therefore measure at most four
instructions. The measure is the span from the first to the last instruction owned by the
tail's statements and expressions (helper instructions inside count; a second copy that
shares identities makes the span too long, never too short); a RETURN_CONST normalized as
two instructions counts once and a 3.13 instruction with a NULL push counts twice. For
redirected 3.10/3.11 copies the last copy may be measured as one contiguous run only when
the statement in front of the tail closes it and the run holds every tail statement. A lone
`return None` tail (implicit exit copies follow line-dependent rules, see K42) is factored
only into a value spelling. All rewrites are logged and undone unless `py_scope_order`
accepts the rewritten tree.

## Future-annotation text

`from __future__ import annotations` stores annotation source text. It is printed verbatim
only when it matches: `expr := term (" | " term)*`, `term := atom ("." NAME | "[" list "]")*`,
`atom := NAME | None | True | False | "..." | ["-"] DIGITS | 'text' | "[" [list] "]"`,
`list := expr (", " expr)*` (identifiers only, no other keywords, printable ASCII strings
without quotes or backslashes, at most 1024 bytes, 32 levels). Anything else (an injected
`)` and newline, `lambda`, `a.None`, calls, non-canonical spacing) keeps the fallback.

## Integration notes

- Shared edits are small hooks; see the K48 report for the list.
- K47 (protected code) can lift the `exception_count == 0` gates of these rules once its
  own proofs hold.
- Tests: `tests/python/test_k48.py` (fixtures in `tests/python/k48/src`, snapshots in
  `tests/python/k48/expected/py310..py313`), registered as `xxdecompiler_python_k48_<tag>`.
