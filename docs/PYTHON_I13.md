# I13: integration of R9 and K79 (round 3) onto I12

The orchestrator stacked R9 (safety lane built on I12, no conflict) and K79
(3.10-3.13 try/except inside loops, built on I11b, three rounds) onto I12.
This file records what the merge decided at each conflict and at each place
where the two lanes meet without a conflict marker.

## Conflict blocks

All five files had one block each (two in `regions.c`); every block was a pure
union and keeps both sides (`work/I13/resolve.py`, live first, then lane).

| File | Block | Decision |
|---|---|---|
| `CMakeLists.txt` | K78/K80 sources vs K79 sources | all three registered |
| `tests/python/CMakeLists.txt` | R8/K77 includes vs `k79.cmake` | all three included (R9's `r9_harness.cmake`, `r9.cmake` were outside the block; I13 adds `i13.cmake` behind them) |
| `src/xxdecompiler_python_compose.c` | `k80.h` vs `k79.h` include | both |
| `src/xxdecompiler_python_exc.c` | `k80.h` vs `k79.h` include | both |
| `src/xxdecompiler_python_regions.c`, includes | R8/R9/K77 vs K79 headers | all |
| `src/xxdecompiler_python_regions.c`, `py_recover` final checks | `py_r8_tree_review` vs `py_k79_final` (both behind `py_k76_pass_markers`) | both, R8 first then K79; both are refusals of the finished tree, so every object passes both whichever runs first; the order only chooses which reason a doubly refused object prints |

## Without a marker

- `tail.c`: H12's early return (no region tables: do not fold) stays; K79's
  two round-2 guards below it (`!c->block_at || !c->loops || !c->dominators`,
  "K79 round 2") were unreachable and are removed, as the task said.
- Region-table readers (safety item 1): K79 adds no direct reader of
  `block_at`, `block_first`, `loops`, `dominators`, `postdominators` or
  `input_depths` (`k79.c` has none). Its hooks (`py_k79_begin`,
  `py_k79_none_origin` in `recover_range`, `py_k79_cloned_exits` in
  `py_loop_history`, `py_k79_forever_try` in `py_compose_try_bounds`,
  `py_k79_for_break`/`py_k79_admit` in `py_protected_loop_for`,
  `py_k79_try_return`/`py_k79_else_latch` in `py_exception_region`,
  `py_k79_final`) all run inside `py_recover` after `py_r9_graph`, which
  refuses a code object without its tables; `py_k79_begin` sits behind
  `py_r9_graph` and `py_legacy_proof_prepare`. Private views (`values.c`,
  `k48.c`) refuse irreducible graphs (R9). I13 adds `input_depths` to
  `py_r9_graph` (allocated together with the others in `source.c`).
- K80 and K79 both admit 3.11-3.13 loop shapes. In `py_exception_region`,
  K79's return-suffix (`py_k79_try_return`, protected_end += 3) runs before
  K80's `py_k80_return_end`; K79's else-latch branch is an `else if` in front
  of the inline normal-exit branch and behind K78's header branch. The routes
  are disjoint by construct; every check of both lanes runs on every object
  either admits (`py_k79_final` judges every K79-marked object; K80's checks
  are inside its own helpers and in the shared proofs). Measured result: see
  `reports/I13.md`.
- K79 else latch (3.11), found by R9's full-fixture sweep on the merged
  build: `k66/src/blocks.py` `while_try` with K76 edit `jump 17 -> 1` (the
  else suite of a try at the end of a rotated `while` body jumps back to the
  entry test) was accepted with wrong source by the merged build and by K79's
  own final driver; I12 and R9 refuse it. A 3.11 `while` body always ends at
  the copied bottom test, so `py_k79_else_latch` now admits only a `for` loop
  or a loop whose recovered latch is that very jump. Zero objects; required
  test in `test_i13_review.py`.
- R9's refusals run on K79's routes: `py_r9_tree` runs last in `py_recover`
  for every object, K79-marked or not; R9's sweeps were rerun on the final
  driver.

## Review items of R9 (Copilot review, handled here)

| Item | Decision |
|---|---|
| `py_r9_graph` without `input_depths` | added |
| discarded string load (`constant_statement` exempted every string) | the exemption is now `py_r9_retained_string`: 3.6-3.11 only, a `LOAD_CONST`/`POP_TOP` string statement, and the printer spells exactly those as a placeholder-free f-string anywhere in a body (3.6-3.11 keep that load; a plain string would be dropped or become a docstring). 3.12+ drop every string statement, including f-strings, so a retained string load there is refused |
| `call_pool` skipped on any `MAKE_FUNCTION` | skipped only when a function carries defaults, keyword defaults or annotations (`MAKE_FUNCTION` flags 1/2/4 up to 3.12, `SET_FUNCTION_ATTRIBUTE` 1/2/4 on 3.13) |
| `own_line_latches` global count | each latch is judged by its owner: a printed `continue` owning the jump satisfies it; the loop statement owning it, or a `for` header whose loop body prints no `continue` of its own (inner loop bodies excluded), refuses; any other owner falls back to the global count |
| wide flat call refusal not tied to its region | no unedited stdlib object is refused by it (3.8/3.9); not narrowed |
| work debits | first scan of `key_pool`, skipped arguments of `call_pool`, handler lists of `continues`, non-pending blocks of `local_loads`, and the position-table decoding are charged |
| harness | `sweep_batches.run_isolated` keeps each row's copy index through splitting; `k76/edits.py`, `k66/blockedit.py` and `k79/edits79.py` record `edit` (index into the function's edit list); parent-only credit is counted as `verified_parent`; `test_k68.preserved_payload` asserts the qualified name and first line at every walk position |
