# R8 review refusals

R8 is a review lane: it adds refusals only and recovers nothing new. Every
check lives in `src/xxdecompiler_python_r8.c` (documented in
`src/xxdecompiler_python_r8.h`) and is reached through one-line hooks. Each
closes inputs that were accepted with source that does not recompile to the
input (an "accepted mismatch"); `tests/python/test_r8.py`
(`xxdecompiler_python_r8_<release>`) keeps them as required refusals with
strictly verified controls.

| Check | Releases | Fact | Closes |
|---|---|---|---|
| `py_r8_late_witness` (hook in K74's `widths`) | 3.6-3.9 | The peephole pass moves a jump one step per forward pass. A witness that names the final address and lies behind the jump's target would need a loop header that jumps backward elsewhere; conditional jumps, JUMP_FORWARD and setups are emitted forward only, so a witness in front of the target must lie behind the jump. | I11 `checked_tail` (one edit per release), a `continue` printed for an unthreaded `elif` jump (width probe) |
| `py_r8_width_history` (hook in `py_k74_threaded`) | 3.7-3.9 | The assembler chooses EXTENDED_ARG prefixes before the pass deletes the dead `else` jump behind a return. The least layout with dead jumps only where the recovered tree has `else:` behind a body that cannot fall through must reproduce every jump width and every one-step threading; when it does not, but dead jumps behind every return that ends an if body would, the width was decided by an `else` the tree dropped. 3.6 is not judged (other deletions the tree does not show; every model tried cost verified objects). | `else` behind `return` in front of a loop near the 256-byte boundary (`r8/sources/width_history.py`) |
| `py_r8_tree_review` (hook after the K76 tree proofs) | 3.11-3.14 | No exception-table entry covers its own target. 3.11 (no cold-block move): a handler never jumps back into its try's protected or else suite. | K76 pinned 3.11 `pages_else` 46->27/46->32; I11b 3.11 `for_handler_if` 27->12 |
| `py_r8_forever_header` (hook in `recover_range`, infinite loop) | 3.14 | The latch of `while True:` names its line-marker NOP (3.10-3.13 send it behind the marker); continue jumps are not judged. | K76 pinned 3.14 `loop_after_try`, `loop_in_handler`, `nested_forever` (two), `scan`, `poll` |

K76's tree walk (`k76_expr`, `k76_suite`) now also walks type parameters,
deferred annotations, and the suites of `try/finally` and `except*`
statements (their own blocks stay unordered; the copied finally suite is
not walked).

Open (see the R8 report): K76 pinned 3.14 `loop_in_handler` exc_end 2 +1 (a NOT_TAKEN rule cost verified objects), width history on 3.6 (`plain_45`), constant-slot edits of folded displays (`legacy_history` `wide_folded_table`, about 2,600 rows on 3.8-3.11: closing them by dropping the member exemption cost about 900 verified objects per release on 3.7/3.8), the 3.10-3.14 handler-tail and loop-test retargets
of the I11b review fixture other than `for_handler_if` on 3.11, and the
accepted mismatches the full fixture sweeps found on unedited compiler output
and edits outside the curated banks.
