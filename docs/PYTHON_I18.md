# I18: integration of K96, K97 and K98 (wave 16, real compiler bytecode) onto live (I17)

The orchestrator stacked three lanes onto live in the order K96, K97, K98. All three were built on the same base
(live = I17). This file records what the merge decided at each conflict and where the lanes meet without a marker.
Measured results are in `reports/I18.md`.

## Conflict blocks

| File | Block | Decision |
|---|---|---|
| `CMakeLists.txt` | nested two-level block after `k94.c/.h`: `k96.c/.h` vs `k97.c/.h` vs `k98.c/.h` | union in stacking order: k96, k97, k98 |
| `src/xxdecompiler_python_regions.c`, includes | nested two-level block after `k94.h`: `k96.h` vs `k97.h` vs `k98.h` | union: k96, k97, k98 |
| `src/xxdecompiler_python_regions.c`, if-join validator chain (after `py_k93_latch_join`) | K96: `py_k96_local_join` (only without a branch join) and `py_k96_plain_join`; K97: `py_k97_latch_join` | all three, K96 first, K97 after them, before `py_legacy_control_join`; one chain (one dispatch), no check dropped |
| `tests/python/CMakeLists.txt`, release-independent includes | `k97.cmake` vs `k98.cmake`, after `k94.cmake` | both (`k96.cmake` is included inside the legacy loop after `k93.cmake`, outside the block) |

The base files are LF; the merged files keep LF. Resolver: `work/I18/resolve18.py` (exact-text replacement).

The join chain is a conjunction of "not proved by validator X" terms: a join is refused (`goto control`) only when no
validator proves it. Each validator only admits; none refuses. The order of the terms therefore does not change the
result, and keeping all three keeps every route of both lanes.

## Files more than one lane changed

Only the three conflict files above (`work/touched.py`, `work/I18/touched.json`). Every other lane edit is in a file
that one lane alone changed.

## Where the lanes could meet: release gating

No construct is admitted by two lanes on the same release:

- K96 (`k96.c`, `legacy()` = 3.6-3.9): `py_k96_local_join`, `py_k96_plain_join`, `py_k96_for_terminal`,
  `py_k96_handler_continue`, `py_k96_empty_arm`, `py_k96_open_arm` (refusal), `py_k96_body_exit`,
  `py_k96_empty_latch`; `py_k96_for_return` is 3.8-3.9.
- K97 (`k97.c`): `py_k97_latch_join`, `py_k97_for_return` (3.10-3.13); `py_k97_clone_revalidate` (3.10-3.11, and
  `py_clone_exits` itself returns at once outside 3.10/3.11); `py_k97_forever_marker`, `py_k97_covered_exit`
  (3.11-3.13); `py_k97_marked_return`, `py_k97_tail_limit`, `py_k97_stub_entry` (3.12-3.13). The `print_tidy.c`
  `PS_TRY` case needs `py_clone_map`, which only protected 3.10/3.11 code has.
- K98 (`k98.c`, borrow/314 hooks): 3.14 only. Its `k53.c` and `plain.c` edits narrow the `RETURN_CONST` refusals to
  3.12-3.13, i.e. they change 3.14 only; its `source.h` field is in `py314_state` (no `py_code` field).

In `regions.c` the SWAP/return-in-for case holds `py_k96_for_return` (3.8-3.9) and `py_k97_for_return` (3.10-3.13) on
different lines and releases. K97's and K98's exit/clone work (both "modern") is split 3.10-3.13 vs 3.14.

## Other merge edits

- `src/xxdecompiler_python_k98.c` (new file of K98, CRLF): one comment line (303) ended in LF in the lane; the merge
  gave it CRLF like the rest of the file (no code change).
