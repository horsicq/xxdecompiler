# K86: line-table, constant and exception-table edits end verified or refused

K86 closes F1's inherited accepted mismatches in the line-table (`line`,
`line_only`, `nolines`), constant (`const`) and exception-table (`exc_end`,
`exc_point`) classes: 230 single edits of F1's fixtures that the driver
printed as source which compiled to different code. Every one now ends
verified or refused. The code lives in `src/xxdecompiler_python_k86.c`
(documented in `src/xxdecompiler_python_k86.h`) and is reached through short
hooks. `tests/python/test_k86.py` (`xxdecompiler_python_k86_<release>`,
3.10-3.14) keeps the fixtures (`tests/python/k86/sources`), their one-fact
edits and one row per new refusal reason and release;
`tests/python/test_k86_legacy.py` (`xxdecompiler_python_k86_legacy_<release>`,
3.6-3.9) keeps one-fact rows for the 3.6-3.9 rules (K66's generator).

The comparison does not read line tables, so a line-table edit can only be
judged by structure: when the edited table hides the line that told a
statement, the structure must tell it, or the printed code differs by a NOP.

## Clusters and rules

| Cluster | Releases (rows) | Rule | Result |
| --- | --- | --- | --- |
| C1 try/finally body that ends at a join (POP_BLOCK) | 3.10 (2), 3.11-3.13 (49 each), 3.14 (44) | `py_k86_marker_pass`, `py_k86_finally_join310` | 193 verified |
| C2 line marker before a finally copy given the try's own handler | 3.11 (4), 3.12 (7), 3.13 (7) | `py_k86_unwind_marker` | 18 refused |
| C3 retained scalar bridge inside a match pattern | 3.10 (4), 3.11 (2) | scopes hook | 6 refused |
| C4 literal return inside a for loop | 3.10 (4), 3.11 (3) | table_proof hook, `py_k86_cloned_exit` | 7 refused |
| C5 3.11 literal return copied behind a finally copy | 3.11 (3) | `py_k86_copy_return` | 3 refused |
| C6 3.14 small int through LOAD_CONST | 3.14 (1) | `py_k86_input_op` | 1 refused |
| C7 3.14 NOT_TAKEN given an inlined comprehension handler | 3.14 (2) | `py_k86_not_taken` | 2 refused |

### C1: the structure tells the marker (3.11-3.14)

The compiler turns the POP_BLOCK that closes a try/finally body into a NOP
and keeps it only when it has a line that differs from its neighbour's.
A NOP whose block has two or more entries (jumps plus the fall-through), or a
single fall-through entry behind a simple statement, therefore had a line of
its own: the source ends the body with `pass` (or `continue`). Printing it
reproduces the code. A single jump entry gives the same code with or without
the `pass`; a compound last statement with one fall-through entry differs by
release and is left to the line table. Probed on 3.11-3.14 with the
compilers (`work/K86/probe/needpass.py`).

3.10 (`py_k86_finally_join310`): a line-less join that runs into a return is
copied once per entry; two or more unconditional entries sharing one join
behind which the code returns prove the join had a line, so the body ends
with `pass`. Only judged when the body carries no line at all (with lines,
F1's rules read them) and no entry is conditional.

### C2: the marker before a finally copy (3.11-3.13)

The NOP in front of a finally copy (the normal exit, a return, break or
continue) is the finally's POP_BLOCK, and the compiler gives a POP_BLOCK the
handler of the enclosing block, never the try's own. A table that protects
it with the finally's dispatch is not compiler output, except when the body
holds an inner try statement: that try's own POP_BLOCK is the surviving
marker and the finally's handler protects it legitimately (seen in
`smtplib.SMTP.__exit__` and `asyncio.tasks`; refused by the first version of
the rule and found by the per-object audit).

### C3, C4: retained scalar constants (3.10, 3.11)

The bridge `X if seed else seed` that spells a retained scalar constant has
no spelling inside a match pattern (the printed module did not compile). A
literal return inside a for loop is `POP_TOP; LOAD_CONST; RETURN_VALUE`, any
other expression `...; ROT_TWO/SWAP; POP_TOP; RETURN_VALUE`, so a bridged
literal return inside a for loop changes the code. 3.11 copies only the
line-less implicit `return None` as a loop exit behind a `break`; a cloned
exit that returns another constant is a literal return in the body.

### C5: 3.11 copies only the implicit return None

3.11 keeps the jump to a return behind a try statement; only the implicit,
line-less `return None` is copied behind the normal finally copy.

### C6, C7: 3.14 input facts

3.14 loads every int in [0, 256) with LOAD_SMALL_INT (0 LOAD_CONST of such an
int in the 3.14 standard library). A NOT_TAKEN marker behind a branch that has
no handler gets no handler or the handler of an enclosing try (a
PUSH_EXC_INFO target, only in finally copies in the 3.14 standard library);
any other handler is not compiler output.

## Beyond F1's fixtures: W13's old seeds (C8-C16)

K86's share of W13's old-seed list (`jobs/W13/old_seed_rows.json`, key
`other`: every `const` and exception-table row, 734 single edits all accepted
with a mismatch by F1, the 703 rows beyond F1's fixtures among them) now ends
519 refused and 215 accepted. Of these, 72 are recorded with a compiler fact
that bytecode does not decide; 143 have no fact yet (two 3.6 rows,
`review.folded_string` and `folded_statements.discard_none`, reopened when C13
was limited to 3.7-3.9) (per row and cluster:
`private_docs/evidence/python/K86/clusters_beyond.json`). Every rule below was
probed on the release's standard library (`work/K86/probe/*.py`) before it
became a refusal.

| Rule | Releases | Fact | Code |
|---|---|---|---|
| C8 unused element slots | 3.6-3.14 | a slot only an element of a loaded container names: 3.7-3.11 leave it before a folded container that is loaded by one plain instruction (3.6-3.9: a peephole fold is never shared); 3.12-3.14 keep none but slot 0 (the first constant a code object adds takes it even as the first element of a tuple folded later: `def f(a=1)`, 3.14 `a in ('a', 'b')`; found by the library fixtures and the upstream corpus gate, `work/K86/probe/slot0.py`), 3.14 also small ints; 3.6 judges strings only (unary/binary folds leave operands) | `py_k86_pool_elements` |
| C9 3.11 else zone | 3.11 | body, else suite, handlers: no jump from outside the try enters the else zone (0 of 3,336 try statements) | `py_k86_else_zone` |
| C10 3.11 entered latch | 3.11 | a for latch with its own line, entered by a conditional jump and by fall-through, is `continue` | `py_k86_latch311` |
| C11 entry RESUME | 3.11-3.14 | no entry protects the first RESUME, except the 3.12+ generator/coroutine body entry (depth 0, lasti) | `py_k86_entry_resume` |
| C12 short exit copies | 3.10, 3.12 | a jump to a run of at most four instructions that returns a value other than None is copied into the jump | `py_k86_exit_copy310` |
| C13 true constant test | 3.7-3.9 | the peephole pass deletes LOAD_CONST <true>; POP_JUMP_IF_FALSE in one basic block (lnotab without 255, code <= 32,700 bytes); 3.6 keeps the test of a constant the same pass folded, so it is left out | `py_k86_exit_copy310` |
| C14 3.6 negative numbers | 3.6 | a negative number is a fold given a fresh slot per use (0 of 1,298 shared) | `py_k86_exit_copy310` |
| C15 3.6 keyword-name tuples | 3.6 | keyword names, map keys and a fromlist are added at their load: no unused True/False slot below them | `py_k86_exit_copy310` |
| C16 3.7-3.9 shared tuple slots | 3.7-3.9 | a plain tuple load whose slot another load names is in first-use order (0 of 559) | `py_k86_ordered_tuple` (pool hook) |

`py_k86_pool_elements` and `py_k86_exit_copy310` take their arrays from a
scratch arena freed on return, and the pool check charges the work budget only
for its nested owner search: a wide module (r8 `width_history` `plain_45` on
3.14) sits so close to the 8,388,608-unit budget that a linear per-instruction
charge in every code object made its printer give up (found by the final full
sweep).

Recorded, not refusable from bytecode: 3.14 NOT_TAKEN handlers (51 rows; the
compiler gives a lone NOT_TAKEN a depth-0 finally handler in
`ModuleFinder.load_package` and leaves 1,180 NOT_TAKENs unprotected behind
protected jumps); protected loop latches on 3.12/3.13 (5; 119/109 protected
backward jumps with unprotected targets); a constant first used behind a
keyword-names tuple on 3.14 (5; that order is not strict from 3.12); 3.6
fold-history spellings that raise co_stacksize (11).

## Refusal reasons

- `line marker before a finally copy is protected by the try it leaves`
- `3.11 copies only the implicit return None behind a finally copy`
- `3.11 clones only the implicit return None as a loop exit`
- `retained scalar constant has no spelling inside a match pattern`
- `retained scalar spelling would move a literal return across protection` (existing reason, now also for a for loop)
- `3.14 loads a small int with LOAD_SMALL_INT, never LOAD_CONST`
- `3.14 NOT_TAKEN marker of an unprotected branch has a handler that is not a try's`
- `3.11 places a try's else suite before its handlers; no jump from outside the try enters it`
- `exception table protects the function's entry RESUME`
- `3.12+ removes unused constants: a slot only a loaded container's element names is not compiler output`
- `only call keyword names, map keys or an import list name a constant no instruction loads`
- `a folded container's element constant precedes the container in the pool`
- `3.10/3.12 copy a short return block into every jump to it`
- `3.7-3.9 delete a true constant's POP_JUMP_IF_FALSE test`
- `3.6 folds a negative number into a fresh constant slot per use`
- `3.6 adds a keyword-name, key or fromlist tuple after every constant used before it`
- `constant first-use order retains optimizer history` (existing reason, now also for a shared tuple slot on 3.7-3.9)
