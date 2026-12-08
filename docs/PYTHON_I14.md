# I14: integration of K81, K83, K82 and K84 (wave 12) onto I13

The orchestrator stacked four lanes onto I13 (= live) in the order K81, K83,
K82, K84. Each lane was built on I12 + H12, so none of them saw I13's R9 and
K79 changes. This file records:

- what the merge decided at each conflict block;
- what it decided where the lanes meet without a marker;
- the three decisions the job asked for.

Measured results are in `reports/I14.md`.

## Conflict blocks

The originals with markers are kept in `work/I14/orig/conflict/`. The
resolution record is `work/I14/resolve14.md`.

| File | Block | Decision |
|---|---|---|
| `CMakeLists.txt` | nested blocks: K81, K83, K82 and K84 sources vs I13's K79 sources | pure union: k79, k83, k82, k84 (k81 was outside the block) |
| `tests/python/CMakeLists.txt` | `k82.cmake` and `k84.cmake` in the legacy loop; `k79`+`k81`; `r9_harness`, `r9`, `i13` vs `k83` | pure union: every include kept, live first |
| `src/xxdecompiler_python_regions.c`, includes | I13 (k79) vs K81, K83, K84 headers | all |
| `src/xxdecompiler_python_exc.c`, includes | `k79.h` vs `k82.h` | both |
| `src/xxdecompiler_python_exc.c`, legacy raw jump effect | R9 replaced a bare `return false` with the reason "legacy raw jump stack effect unavailable"; K83 put its 3.6/3.7 async-for step (the step leaves through its cleanup without the iterator: net -1) in front of the same call | one dispatch: K83's async-for branch first, then the stack-effect call with R9's reason |
| `src/xxdecompiler_python_legacy_blocks.c` (CRLF) | protected loop `else` refusal: K83 added `!py_k83_protected_else(...)` and K82 added `!py_k82_threaded_end(...)` to the same condition | both admissions kept in one condition (K78, then K83, then K82); each lane's helper holds its own checks |

## Without a marker

- **Region-table readers (safety item).** The four lanes add one direct
  reader of `block_at`, `block_first`, `loops`, `dominators`,
  `postdominators` or `input_depths` on `py_code`: `py_k82_break_join`
  (`k82.c`, lines 59-61). It has its own NULL guard and runs inside
  `py_recover`, behind `py_r9_graph`, which refuses a code object without
  its tables or with an irreducible graph. `k83.c` line 270 reads
  `g->block_at` of a local `py_cfg` that it builds itself, not the region
  tables. Every K81, K83 and K84 hook runs inside `py_recover` behind
  `py_r9_graph`, or in `source.c` behind the graph builder.
- **R9's refusals on the lanes' routes.** `py_r9_tree` still runs last in
  `py_recover` for every object, whichever lane admitted it. R9's
  full-fixture sweeps were rerun on the final driver; see the report.
- **K84 vs K83 (async `None` slot).** The first merged build lost 18 K83
  objects (3.6: 5, 3.7: 13), all of them async:
  - the comprehension: "constant first-use order retains optimizer history";
  - the parent: "stack/creation-site shape".

  K83 recovers the 3.6/3.7 async-for step (`GET_ANEXT`) and the 3.6 awaited
  `GET_AITER`. K84's `py_k84_suspension_none` marks the compiler's hidden
  `LOAD_CONST None` of a suspension as a first use of `None` only behind
  `GET_AWAITABLE`/`GET_YIELD_FROM_ITER`. I14 extends that mark to K83's two
  steps. The `None` is the same compiler `LOAD_CONST None` in front of
  `YIELD_FROM`. This also closes K84's open item "the `await` suspension
  None of `GET_ANEXT` (async for) is not marked".
- **K84 pins vs R9.** In `test_k84`, the edit `host-exit-kind` (the
  function's `RETURN_VALUE` replaced by `POP_TOP`) is refused on every
  release before and after the merge. Without R9, K84 pinned the reason of
  `legacy_comp65.c` ("legacy constant expression statement has no compiler
  statement spelling"). With R9 present, R9's earlier check refuses the
  same object first ("discarded constant load has no expression-statement
  spelling"). The status is unchanged and only the pinned reason differs.
  The snapshot `k84/expected/py3X/cases.json` was regenerated with the
  test's own `--update-snapshots`. Only this case's reason changed (checked
  by diff).
- **K81/K83 reason pins vs decision 1.** The class-4 rule refuses earlier in
  the block-stack replay, so a few pinned refusals now carry its reason
  ("POP_EXCEPT does not restore an exact legacy handler state") instead of
  "legacy block stack or value depth differs at join":
  - `k81/expected/py36` and `py37` `reasons.json`: 2 lines each;
  - `k83/expected/py36` and `py37` `reasons.json`: 9 cases each.

  Every status stays refused. The files were regenerated with the tests' own
  `--update-snapshots` (`work/I14/regen.sh`, backups in `work/I14/orig/snap`)
  and checked by diff: only these reason strings changed.
- **Test pins of K81.** `test_k81.PINNED` skipped the 3.7 `else_loop` edit
  `041-target+1`, which I12 accepted with a mismatch (K81 defect class 6).
  Class 6 is now refused (decision 1), so the pin is removed and the edit runs
  again as a single-fact edit.

## Decision 1: K81's four open I12 defect classes

K81's numbering: 3 = `RAISE_VARARGS`/`RETURN_VALUE` swap and its mirror;
4 = `POP_TOP`/`POP_EXCEPT` swap; 5 = 3.6 operand constant; 6 = 3.7
`SETUP_LOOP` operand.

| Class | Decision | Rule | Proof that it costs no correct object |
|---|---|---|---|
| 3: the last `RETURN_VALUE` replaced by `RAISE_VARARGS 1` in a function with a try statement or a generator | **closed** | `py_review_legacy_input` (`review_legacy.c`) checks the terminal raise before it exempts exception regions and generators: "legacy terminal raise lacks the compiler's implicit None epilogue" | 3.6-3.9 always end a code object with `RETURN_VALUE`. The implicit `LOAD_CONST None; RETURN_VALUE` is appended when the last block has no return, and the peephole pass removes only code behind a return. Compile-only scan of the stdlib (`work/I14/d1/lastop_scan.py`): 0 of 15,731 / 15,672 / 19,498 / 19,924 code objects (3.6 / 3.7 / 3.8 / 3.9) end in `RAISE_VARARGS`. Stdlib cost: 0 objects |
| 3 mirror: the `POP_TOP` of the last expression statement replaced by `RETURN_VALUE`, with the dead `None` trailer left in place | **open** | none | The recovered tree prints the code after the try as an `else` suite that returns. The recompiled handler exit then targets the trailer instead of the else start. Real 3.6 code has the same tail (`RETURN_VALUE; LOAD_CONST None; RETURN_VALUE`, nothing targeting the trailer) whenever the last statement is compound with returning arms. A bytecode-level rule cannot tell the two apart without the compiler's block boundaries. A handler-exit-to-else-start refusal was tried in all three else routes of `py_exception_region` and did not fire, because this else is not built there. It was removed. 5 rows remain in the R6 bank over K81's fixtures (3.6) |
| 4: `POP_TOP`/`POP_EXCEPT` exchanged at the end of an unbound handler behind a bound one | **closed** | the block-stack replay (`py_legacy_exceptions`, `exc.c`) requires an exact depth at `POP_EXCEPT` on 3.6/3.7: the saved-exception triple and nothing above it. Reason: "POP_EXCEPT does not restore an exact legacy handler state" | The 3.6/3.7 compiler pops every handler-suite value before `POP_EXCEPT` (statement results are popped by their own `POP_TOP`; handler-entry `POP_TOP`s precede the suite). Stdlib cost: 0 objects |
| 5: a call's constant operand replaced by another constant in a 3.6 function with a try statement (the printer invents a folded expression, and the recompiled `co_stacksize` is larger) | **closed where the literal-aware replay models the code** | `source.c`, behind `py_dataflow`: a code object with exception regions, a 3.6 fold history (`py_fold36_active`) and code that `py_legacy_literal_handler_modelled` covers (3.6, literal peaks, at most 120 instructions, no `EXTENDED_ARG`, no `SETUP_LOOP`, no backward jump) must pass `py_legacy_literal_handler_stacksize`. Reason: "3.6 fold history in protected code has no literal-aware stack proof" | Inside its model the literal-aware replay is exact for the compiler's stack depth, including the folded expression's peaks. A first, unconditional version refused K81's `wide_exit` fixture (217 instructions, outside the model) and lost 315 K66 rows and 630 R6 rows. The final rule leaves code outside the model to the earlier proofs. Stdlib cost: 0 objects |
| 6: the `SETUP_LOOP` operand of a loop in a try's else suite moved behind the else suite (3.7, recovered by I12's own else proofs) | **closed** | `py_exception_region` (`exc.c`), after a legacy else join is chosen, refuses when a `SETUP_LOOP` inside the else suite targets beyond the join (3.6-3.8). Reason: "legacy else-suite loop ends behind the suite". This is the check K81's `py_k81_else` already makes on its own route, now made on every else route | A loop statement inside a suite ends inside the suite: the compiler emits the loop's end label before the next statement of the enclosing suite. Stdlib cost: 0 objects |

## Decision 2: the 3.8/3.9 relative break

- **Proof.** Compile-only `dis` on 3.8.20 and 3.9.25:
  - the K82 fixtures `break_join.scan` and `empty_arm.drain`;
  - the `test_release_integration` loops `while-break-continue-else` and
    `for-break-else`.

  Files: `work/I14/d2/dis_fixtures.py`, `wbce.py`, `fbe.py`, output
  `dis38_39.txt`.
- **Spellings found.** Every `break` is spelled `JUMP_ABSOLUTE` to the loop
  exit. A `for` break is spelled `POP_TOP; JUMP_ABSOLUTE`. 3.8/3.9 compile
  `break` (after the unwind of its frame blocks) as an absolute jump. The
  3.8/3.9 peephole pass retargets jumps and turns `JUMP_FORWARD` into
  `JUMP_ABSOLUTE` when it threads one, but it never turns an absolute jump
  into a relative one.
- **Rule.** `py_recover` (`regions.c`, the JUMP case for a jump to the
  current loop's exit) now refuses on 3.8/3.9 a jump to the loop exit that
  is not `JUMP_ABSOLUTE`. Reason: "3.8/3.9 break is not spelled
  JUMP_ABSOLUTE".
- **Rows closed.** This closes `break_join.scan` jump 17->42 and
  `empty_arm.drain` jump 8->30, the same rows in R6's K66 replays, and the
  K76 list.
- **Pin.** In `test_release_integration`, `while-break-continue-else` and
  `for-break-else` now use the compiler's spelling and must stay complete.
  The synthetic relative spellings are new required refusals on 3.8/3.9:
  - `while-relative-break`;
  - `for-relative-break`.
- **Stdlib cost:** 0 objects (see the report).

## Decision 3: K82/K84 round-2 open items

- **K84 item 8.** `if not (None or b)` stays refused on 3.7-3.9:
  - the AST optimizer folds the constant operand;
  - the base output was wrong;
  - no spelling of the source reproduces the bytecode faithfully.

  Kept as K84 left it.
- **The `async for` None slot.** Closed: see "K84 vs K83" above.
- **K84 review notes Q4.**
  - **Work accounting in helpers.** The `negation` item loop now charges
    every item, including a NULL one. Each comprehension clause is charged,
    and each clause and handler in `negation_suite`. The outer scan of
    `forward_absolute` charges each instruction, with the reason "legacy jump
    spelling proof work limit". `py_k84_suspension_none` checks
    `op < c->norm.ops` before the pointer subtraction.
  - **Value-chain return overwriting an earlier reason.** In `regions.c`, the
    second `py_k84_value_chain` call returning -1 now goes to `resource`
    when the work budget is exhausted, which keeps the work-limit reason, and
    to `control` otherwise. Before, it always went to `control`.
  - The work budget itself is unchanged.

## Rows the R9 full-fixture sweeps found new against I13

The first full-fixture comparison (`work/I14/fs-m3-cmp.out`) listed 10 new
accepted mismatches and 4 lost verified rows on I13's seeds. Each was
rerun alone (`work/I14/recheck14.py`) with every I14 phase, I13's final
driver and each lane's final driver.

- **`shapes/src/loop_joins.py` `callback` jump 9->11/13 (3.7/3.8/3.9).** K84's
  driver accepts it too. The edit leaves a `LOAD_ATTR; CALL_FUNCTION 1` call
  of an attribute; the printer spells `obj.attr(x)`, which 3.7-3.9 compile
  as `LOAD_METHOD; CALL_METHOD`. Rule (`py_release_call`, `releases.c`):
  on 3.7-3.9, `CALL_FUNCTION` whose callee is an attribute created by
  `LOAD_ATTR` is refused ("3.7-3.9 positional attribute call is not spelled
  LOAD_METHOD/CALL_METHOD"), except for a decorator: a single argument that
  is a new class or a new function other than a lambda. Compiler fact: with
  positional arguments only, 3.7-3.9 `compiler_call` spells every attribute
  callee with `LOAD_METHOD`; `LOAD_ATTR` + `CALL_FUNCTION 1` remains only
  for decorator application.
- **`k79/edits79.py` `main` const 217->40 and 271->40 (3.6).** K84's driver
  accepts it too. The edit points the keyword-names tuple of a
  `CALL_FUNCTION_KW` at the slot of a folded value tuple `('none',)` that
  another load uses as a list item. 3.6 loads a non-empty tuple constant only
  as keyword names, an import fromlist or `BUILD_CONST_KEY_MAP` keys; a tuple
  display is a peephole fold, appended once per load and never shared.
  Rule (`py_shape_pool`, `pool_index.c`): on 3.6 a tuple loaded as a value
  must be the only load of its slot ("3.6 folded tuple value shares its
  constant slot with another load").
- **`legacy_cleanup_k39/compat/py36|py37/protected_suspension.py` `protected`
  (K66 on 3.9, 4 "lost" rows).** Not a loss: K83 regenerated this expected
  output. I13's copy holds a fallback body (`if False: yield None`, 2 edits),
  K83's the recovered try statement (64 edits). Run alone on the I14 seed,
  every driver, I13's included, refuses the 3.9 compile of it.
- **The same seeds, K76 on 3.14, `exc_point` 14 -> (56, 0, 1).** I13's driver
  gives the same mismatch on K83's new seed. This is an older 3.14 defect
  that the new seed exposes, not a merge effect. The edit gives the
  `NOT_TAKEN` behind a conditional branch a handler of its own: the
  generator's outer handler, while the branch and the next instruction share
  the except handler. Normalization aliases `NOT_TAKEN` to the next
  instruction, so the one-marker entry vanished from the graph. The
  recompiled table gives the marker its neighbours' handler.

  The compile-only scan of the 3.14 stdlib (`work/I14/dbg/nt314.py`,
  `ntshow.py`) shows four placements of a marker's handler:
  - no handler, between two instructions of one handler;
  - its successor's handler, after a branch with none;
  - in a `finally` copy after `return` (`modulefinder`
    `ModuleFinder.load_package`, offset 406), the enclosing try's handler
    while both neighbours have none;
  - otherwise, its branch's handler.

  Two broader rules were tried and removed:
  - refusing any table boundary at a marker cost 303 stdlib objects (6
    modules);
  - requiring the branch's handler cost 2 objects (`load_package`,
    `traceback` `StackSummary._should_show_carets`).

  The kept rule (`py_exception_entries`, `cfg.c`) judges only the
  neighbourhood the scan pins down: when the branch and the instruction after
  the marker share one handler, the marker has that handler or none. Reason:
  "3.14 NOT_TAKEN marker has a handler its branch and successor do not
  share". Other neighbourhoods are left unjudged.

Stdlib cost of the three kept rules: 0 objects on every release (see
`reports/I14.md`).
