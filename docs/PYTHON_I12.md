# I12: wave 11 (R8, K78, K77, K80) on top of I11b

I12 integrates four lanes that were all built on I11b:

- R8 (refusals only, 3.6-3.14; `PYTHON_R8.md`),
- K78 (3.6-3.8 protected loops, bare handlers, cleanup allocation; `PYTHON_K78.md`),
- K77 (3.6/3.7 try/except regions and the legacy shared cleanup entry,
  3.8 suspension; `PYTHON_K77.md`),
- K80 (3.10-3.14 protected code without loops; `PYTHON_K80.md`).

K79 is not part of I12.

The orchestrator stacked the lanes in this order (three-way merge, I11b as
base). Every file that only one lane changed equals that lane's version.
Four files were changed by more than one lane; every hunk of every lane is
present in the result once (`work/I12/hunks.py`), and the line counts add up
(no hunk was duplicated).

## Conflicts and what the merge decided

| File | Conflict | Decision |
|---|---|---|
| `CMakeLists.txt` | R8 and K77 registered their file pair on the same line behind K74; K78 and K80 added theirs behind K76 | all four registered (R8, K77; K78, K80) |
| `tests/python/CMakeLists.txt` | R8 and K77 both included their cmake file behind `i11b.cmake` | both included (R8, then K77); K78's include sits in the legacy interpreter block, K80's at the end, both unchanged |
| `src/xxdecompiler_python_regions.c`, includes | R8 and K77 headers on the same line | both |
| `src/xxdecompiler_python_regions.c`, `recover_range`, threaded test target | K77 (`py_k77_threaded_target`, 3.6/3.7 protected code) and K80 (`py_k80_crossed_exit`, 3.11 try/except code) both fill `threaded` behind K40's `py_legacy_threaded_target` | both, K77 first; the two proofs are release-disjoint (K77 returns at once outside 3.6/3.7, K80 outside 3.10/3.11), so the order decides nothing |

## Semantic overlap: protected constant loops on 3.6/3.7 (no conflict marker)

K77 and K78 both recover a protected `while 1:` / `while True:` on 3.6/3.7,
by different routes:

- K77: in `recover_range`, a `SETUP_LOOP` in protected 3.6/3.7 code goes
  first to K40's `py_legacy_infinite_loop` (scope `py_k77_infinite_scope`,
  POP_BLOCK from `py_k77_loop_pop`: the latch is the `JUMP_ABSOLUTE` in front
  of the inaccessible loop `POP_BLOCK`, and nothing jumps to that `POP_BLOCK`).
  This block runs before the K47 open-span dispatch.
- K78: `py_k78_protected_loop`, a constant loop whose first statement is a
  try, dispatched where the try regions are recovered. It checks the
  normalizer's loop flags on `SETUP_LOOP`/`POP_BLOCK`, the try region at the
  header, the raw pops of every exception-match and handler header
  (`raw_headers`), the break spelling, gives the try setup to the try node
  (K63 starts the loop header label there, and the name/constant traversal
  order follows), and marks the shared physical-line proof.

As merged, K77's block came first and took K78's loops too, without K78's
header ownership: 14 objects K78 verifies on 3.6 and 15 on 3.7 were refused
(13/14 "unreachable compiler block requires scope/exit provenance", 1 "source
traversal would change name/local/constant table order", e.g.
`multiprocessing/managers.py` `accepter`, `_sitebuiltins.py` `__call__`).

Decision (one dispatch per construct, every check of both):

1. K77's block calls K78's route first. A constant loop whose first statement
   is a try is K78's (`py_k78_protected_loop`); K78's call site in the try
   dispatch stays for 3.8 and for code K77's block does not see.
2. K78's route also requires K77's fact for the same construct: the
   inaccessible loop `POP_BLOCK` is the one `py_k77_loop_pop` finds (nothing
   jumps to it).
3. Every other protected constant loop goes to K77's route, which now also
   runs K78's raw facts (`py_k78_loop_facts`: raw handler header pops inside
   the loop, physical-line proof mark). Reason when the header fact fails:
   "legacy protected constant loop handler header lacks its raw compiler pops".

## Review items handled here

- R8: `r8_printed_else` debits the work budget in its statement-list scan.
- R8: K76's block-order walk now also walks handler type headers of
  finally/`except*`/unrecorded try statements and the finally suite itself
  (own cursor: the suite is emitted more than once, so its blocks are ordered
  among themselves only).
- K80: `test_k80r2.py` requires exactly one judged copy per required refusal
  (it skipped empty results); `PYTHON_K80.md` no longer claims a 3.10 path
  for `py_k80_crossed_exit` (unreachable: `terminal_tail` needs 3.11).
- K77: K57/K65 opaque-parent coverage restored with new fixtures whose
  parents stay fallbacks (`k57/opaque_pending/`, `k65/opaque_pending/`, the
  finally suite changes the pending exit); both tests now assert that every
  opaque-parent case keeps its parent a fallback, and gained an
  `--update-snapshots` option that writes their fixture snapshots.

Measurements, gates and the items left open are in `reports/I12.md`.
