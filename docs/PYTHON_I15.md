# I15: integration of K87, K86 and K85 (wave 13) onto live (I14 + F1)

The orchestrator stacked three lanes onto live in the order K87, K86, K85. All three were built on the same
base (live = I14 + F1). This file records what the merge decided at each conflict, where the lanes meet without
a marker, and the three decisions the job asked for. Measured results are in `reports/I15.md`.

## Conflict blocks

| File | Block | Decision |
|---|---|---|
| `CMakeLists.txt` | nested: `k87.c/.h` (live after K87) vs `k86.c/.h` vs `k85.c/.h` + `k85_succ.c` | pure union in stacking order: k87, k86, k85 |
| `src/xxdecompiler_python_regions.c` (LF), includes | `k86.h` vs `k85.h` | both |
| `tests/python/CMakeLists.txt` | `k86.cmake` vs `k85.cmake` | both, after `f1.cmake` (`k87.cmake` was outside the block) |
| `src/xxdecompiler_python_cleanup.c` (CRLF) | whole file: K87's lane copy had converted the file to LF, so every line differed from K86's CRLF copy | three-way merge with line endings normalized: K86's file plus K87's hunks (`patch` of the base->K87 diff), written back with the base's CRLF. The hunks do not overlap: K87 edits `with_region` (`k87_terminal`, constant resume), the `legacy_else` proof, the empty-final-suite merge (F14) and `py_k87_keep_owners`; K86 adds `py_k86_unwind_marker`, `py_k86_copy_return`, `py_k86_marker_pass`, `py_k86_finally_join310`. Both includes kept (k87 then k86). |

No other file had a marker; every other shared file merged cleanly and keeps the base's line endings
(checked against `bases/I15`: 0 mismatches).

## Where the lanes meet without a marker

- **K86 C2 vs K85's fixture (fixed).** `py_k86_unwind_marker` (C2: "line marker before a finally copy is protected
  by the try it leaves") refused K85's unedited fixture `k85/sources/loop_jumps.py guarded_nested` on 3.12/3.13
  (compiler output, so a wrong refusal; K86 never saw that fixture). There the protected NOP in front of the
  normal finally copy is a source `pass` closing an if arm, and a jump enters the copy itself (the outer if's
  false exit). The normal exit's POP_BLOCK has no line; entered by a jump it starts a block of its own, is
  dropped, and the `pass` NOP keeps its protection. Without such a jump POP_BLOCK takes the NOP's line and the
  NOP is unprotected (`f1/fused_marker.two_jumps_pass`, `pending/finally_protected_loop.consume`). C2 now skips a
  marker only when its copy is followed by `return None` and a jump enters the copy's first instruction.
  Attempts that failed and were dropped: "skip a marker a jump enters" (K86 `markers.settle` edits became
  accepted mismatches), "skip the EXIT_NORMAL copy" (the planner also classifies `settle`'s last `return 2` copy
  as normal), and "skip every copy followed by `return None`" (the first final sweep found 3 edits K86 refuses
  accepted: `two_jumps_pass` exc_point on 3.12/3.13 and `consume` exc_end on 3.12). With the final rule test_f1's
  pins equal K86's; test_k86's pins keep every status and differ from K86's only in reasons of `guarded_quit`
  edits (still refused by other facts); K85's two open `guarded_nested` edits on 3.12/3.13 are now refused.
- **K87 recoveries vs K85 pins.** K87's routes now verify K85's 3.6-3.8 fixture `loop_jumps.nested_report`
  (try/except/else inside try/finally, `py_k87_finally_else`) and 3 more `drain_else` edits per release; no
  edit of any K85 fixture became an accepted mismatch. Pins regenerated with `--update-snapshots`.
- **K86 facts first.** K86's table/line facts run before K85's review, so on 3.10/3.11 several K85 edits are
  refused with a K86 reason instead (statuses identical; 3.11 `try_quiet` and `dispatch` lose 3 accepted
  mismatches: they are now refused or verified). The only 3.11 rule-B target (k76-311 `with_only_continue
  ["jump", 27, 15]`) is refused by K86's C9 ("3.11 places a try's else suite before its handlers"): its pin in
  `k85/targets.json` names C9, and test_k85 requires the B reason on 3.10 only.
- **K87 + K85 review.** K85's review runs after F1's review on every structured object, so every object K87
  newly admits is reviewed by K85's rules; the per-object audit against K87's ledger and the full-fixture sweep
  check that no K87 gain is lost and no K85 refusal target is admitted.
- **One dispatch.** No construct is hooked twice: K87 adds recovery routes (branches, regions, cleanup,
  provenance), K86 adds refusals in cfg/cleanup/pool_index/proof/scopes/table_proof/regions, K85 one review call
  in regions.c. Each helper keeps its own checks.

## Decision 1: K85's 5 budget-lost 3.14 sweep edits

The work budget stays 8,388,608. Measured on the exact sweep batch (`work/I15/fin/mkbatch.py`, the 150-function
3.14 batch of `r8/sources/width_history.py plain_45`, `work/I15/fin/budget2.py` bisecting the driver's budget
argument): F1, K86 and K87 need 8,385,649 units (2,959 to spare); K85 and the first merged build needed 8,409,148
(20,540 over). K85's review was made cheaper without changing any judgement:

- successor check (`k85_succ.c`): the else-arm entries of all if statements are found in one pass and every
  jump is compared with them in a second (before: two full instruction scans per arm, each charged per
  instruction). Work is charged per arm and per jump that reaches an entry; the plain comparisons are bounded by
  `norm.count * K85_ARMS`. The statement walk that collects the arms is not charged (each statement was charged
  when it was built); the 3.12+ small-return-block scan charges only its nested rescan;
- review (`k85.c`): the two linear jump scans are not charged; every statement search and rescan inside them is
  (the same split K86 made for its pool check).

The batch now needs 8,386,565 units (2,043 to spare), and the full 3.14 width_history sweep verifies all five
edits (`plain_45` `["const", 129, 0/2/3/4]`, `["sense", 122]`; `work/I15/fs-wh3`). The reordered successor loop
reports the same objects (a refusal may name a different jump of the same if statement when several match).

## Decision 2: the line-only rows K85 left to K86

Run alone on the merged driver (`work/I15/openrows.py`, test_k85's generator):

| Row | K85 | I15 |
|---|---|---|
| 3.11 `control_no_continue ["jump", 8, 16]` | accepted mismatch | refused (K86 C9) |
| 3.11 `control_no_continue ["jump", 8, 22]` | accepted mismatch | refused (K86 C9) |
| 3.11 `match_plain ["jump", 17, 3]` | accepted mismatch | verified |
| 3.12 `with_mid ["jump", 37, 3]` | accepted mismatch | still accepted (open) |

The three closed rows are pinned in `k85/targets.json` and removed from test_k85's `OPEN`.

## Decision 3: accepted-mismatch totals of the full-fixture sweep

Final sweep `work/I15/fs-final2` (all seeds, `--workers 5`), counted on F1's seeds (`work/I15/fsclass.py`,
`fscmpk85.py`):

| Class (edit kind) | F1 | K86 | K87 (3.6-3.12 jobs) | I15 |
|---|---|---|---|---|
| jump | 1,168 | 1,116 | 955 | 681 |
| const | 537 | 120 | 381 | 112 |
| exc_end | 82 | 53 | 36 | 53 |
| exc_point | 121 | 39 | 8 | 39 |
| exc_start | 28 | 0 | 14 | 0 |
| exc_del | 3 | 3 | 0 | 3 |
| line / line_only / nolines | 86 / 62 / 45 | 0 / 0 / 0 | 44 / 32 / 24 | 0 / 0 / 0 |
| sense / swap | 26 / 13 | 26 / 13 | 23 / 13 | 26 / 13 |
| total | 2,171 | 1,370 | 1,530 | 927 |

K85 (per job only; its sweep folders were not kept): 1,736 in total. On every job I15 is below K85, and the rows
I15 accepts are a subset of each of F1's, K86's and K87's rows on the seeds both swept: 0 new against F1, against K86
and against K87 (K87's lower exc_end/exc_point/sense counts come from its jobs not including 3.13/3.14; on its jobs
I15 adds nothing). New seeds (not in F1's sweep): 31 accepted (K87's, K85's and K86's new fixtures). 0 crash,
seed, harness or timeout rows, 0 unedited mismatches, 0 lost verified edits.
