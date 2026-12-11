# K93: real compiled 3.6-3.9 loops over try/except (unverified objects)

All new code is in `src/xxdecompiler_python_k93.c` / `.h`; existing files only call it through one-line hooks
marked `/* K93 */`. Every proof below is a spelling of the real CPython 3.6-3.9 compiler and peephole pass and is
checked against source compiled by the matching interpreter (`tests/python/test_k93.py`, fixtures
`tests/python/k93/sources`). Cluster tables: `private_docs/evidence/python/K93/clusters.md`.

## Proofs

1. **Tail test threaded to the loop header** (`py_k93_latch_target`, `py_k93_latch_join`; hooks in
   `regions.c`). An `if` at the end of a for/while body jumps, when false, to the body's latch `JUMP_ABSOLUTE header`;
   the peephole pass threads that jump one hop further, to the header. K40 accepted the threaded target only when
   every exception entry covered the whole range uniformly, so a loop body with a try/except in front of the tail test
   fell back. K93 accepts it on 3.6-3.9 when the exception entries covering the test, the latch and the header name
   the same handlers (one block stack). A latch that never runs (behind a break, return or 3.9 `RERAISE`, or marked
   `PY_LEGACY_DEAD`) is not compared, since no exception entry covers it. The arm of the `if` must then reach the latch.
   It may also continue to the header, break to the loop exit, return, raise or re-raise. The arm may open only
   try/except setups (both edges followed). A with or try/finally block in the arm, `CONTINUE_LOOP`, `BREAK_LOOP` or
   `SETUP_LOOP` refuses.
2. **3.8/3.9 infinite loops over protected code** (`py_k93_infinite_scope`, `py_k93_infinite_body`,
   `py_k93_dead_latch`; hooks in `legacy_while.c`). K40's `while True:` recovery is open to code objects with exception
   entries when K87's balance holds on `[header, latch]`: every entry meeting the range covers it or lies inside it with
   its handler. The latch may be inaccessible, e.g. a 3.9 `JUMP_ABSOLUTE header` kept behind the final `RERAISE` of a
   handler dispatch when every path of the body continues or leaves.
3. **K78 protected loops on 3.9** (`k78.c`: `legacy_loop`, handler tails). K78's try-header and protected-loop proofs
   covered 3.6-3.8. The 3.9 spelling is the same apart from `RERAISE` for `END_FINALLY`, so K78's handler-tail walk
   accepts both.
4. **Generator loop tails** (`py_k93_loop_tail`; hooks in `exc.c`, `legacy_protected.c`). The 3.6-3.8 dead-code pass
   that marks the inaccessible latch behind a dispatch re-raise does not run on generator functions. A try/except that
   ends a for/while body of a generator was printed with an explicit `continue`. The bytecode is the same, but the line
   table differs, and I16 accepted this mismatch on 3.8 (fixture `generator_loops.m6`/`m7`). K93 proves the latch
   inaccessible in the generator itself: nothing names it, it follows the dispatch re-raise of this region, and the
   region's normal exit is `JUMP_ABSOLUTE header`. The normal exit is then the implicit end of the body.
5. **3.9 generators with try/except only** (`py_k93_suspension_except`; hook in `legacy_protocols.c`). This is K83's
   3.8 proof for 3.9. A generator whose only protected regions are try/except statements (`SETUP_FINALLY` into
   `DUP_TOP` or a bare handler's `POP_TOP`; no finally, with or async with block) spells yield as in an ordinary
   function, and no cleanup protocol runs on a suspension path.

6. **Facts found by the K66 edit generator** (jump retargets of existing fixtures that the first K93 build
   accepted with a mismatch). (a) Inside an enclosing loop, an infinite loop never ends at the enclosing exit: 3.8/3.9
   always emit the enclosing body's latch behind it (`py_k93_infinite_body`, `outer`). (b) No `POP_JUMP_IF_FALSE/TRUE` of
   the code object may still name a plain `JUMP_FORWARD`/`JUMP_ABSOLUTE`, because the peephole pass retargets every such
   test (`py_k93_threaded_tests`). Otherwise a nested `if` without `else` is printed where the bytecode needs the
   unthreaded jump. This fact gates every K93 route and K78's protected loop on 3.9 (`k78.c`).
   (c) Only the unwinder enters a handler of a K93 infinite loop body: a handler spans from its target to the first
   target, behind it, of a jump in front of it (the try body's exits), and no jump from outside it lands inside
   (`handlers_closed`). (d) The `FOR_ITER` of a for loop whose generator loop tail K93 proves exits directly behind
   the latch (`py_k93_loop_tail`). Facts (c) and (d) were found by the K66 sweep of the K93 fixtures themselves.

## Refusals (one fact differs; `test_k93.py` REFUSE)

- `threaded_latch.tail_with`, `tail_finally_arm` (3.8/3.9): the tail arm opens a with block or a try/finally
  instead of plain statements.
- `infinite_loops.drain_finally` (3.8/3.9): a try/finally instead of try/except in a `while True:` body.
  `infinite_loops.q0` (3.9): a with block, whose suppression exit is threaded to the header.
- `generator_loops.gen_finally`, `gen_with`, `keys` (3.9): a generator that suspends inside a loop that also holds
  a finally suite or a with block.
