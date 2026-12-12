# K97: real compiled 3.10-3.13 bytecode (protected loops, terminal tries, loop returns, coroutine stubs)

K97 works on objects of real compiled 3.10-3.13 files that stayed fallbacks in I17, mostly in the largest cluster
"control-flow region over exception-protected (try/except) code is not recovered". It adds no new admission of a
statement shape: every rule lets an existing recovery accept one more exact bytecode layout of a shape it already
recovers elsewhere, and the existing proofs (table proof, dataflow, K42 `py_clone_spelling`, `py_scope_order`, the
F1/K85 reviews) and the strict comparator decide. New code: `src/xxdecompiler_python_k97.c`,
`src/xxdecompiler_python_k97.h`. Fixtures: `tests/python/k97/` (`test_k97.py`, `k97.cmake`).

## If/else join at a protected loop latch (`py_k97_latch_join`)

A conditional try (or any if/else) at the end of a loop body in code with exception entries joins at an unconditional
jump back to the loop header. The if-join validator chain in `regions.c` refused that join because the jump is the
loop latch, not a forward join. The rule accepts the join only when the join instruction is an unconditional jump to
`loop->header` (header before the join) and a block walk from the if test reaches nothing outside `[first, end)` except
the join, a jump to the header, a return or a raise. The compiler threads an unconditional jump that reaches an
unconditional jump, so a latch copy is entered only by fallthrough or conditional jumps: a join that an unconditional
jump targets is refused (a K79 edit bank case, `check_classes` jump 37 -> 42 on 3.11, was accepted as a mismatch
before this check). Fixture: `k97/loop_joins.py`.

## A try whose suite is `while True:` (`py_k97_forever_marker`, 3.11-3.13)

`try: while True: ...` compiles to two NOPs (the try marker and the loop's line marker) followed by the loop body,
with the exception entry starting at the second NOP. The table proof refused "exception table covers the setup marker
of a recovered try" and the try lookup in `py_exception_region` did not find the region one instruction late. Both
accept the layout only when the two NOPs are present, the try region starts at the second one, and a `JUMP_BACKWARD`
inside the protected range returns to the instruction after it. Fixture: `k97/forever_try.py`.

## K42 exit-copy redirects in protected 3.10/3.11 code (`py_k97_clone_revalidate`)

K42 (`py_clone_exits`) redirects conditional jumps to cloned implicit `return None` copies but was disabled for code
with exception entries or `SETUP_*`. It now runs there too, with its own revalidation instead of K42's:

- graphs and dataflow (exception edges included) accept the edited instructions, every block is reachable;
- no redirected jump, original copy or chosen copy lies inside an exception entry (3.11 table, 3.10 block stack);
- every redirected test precedes all protected code (a test after a try shares its exit copies with the try's own
  fall-off exits, which the printer keeps inside the try);
- no implicit copy after a handler's `POP_EXCEPT` lies inside a loop (there it is a `break` whose loop exit was the
  function end, not a dropped exit).

The printer side: `terminal_tree` (print_tidy.c) accepts a try statement when a K42 clone map exists, `dropped()`
(clones.c) checks handler suites too, and `implicit_none` (exc.c) treats a K42-proven copy as implicit. The unchanged
`py_clone_spelling` proof must still accept. Fixtures: `k97/protected_exits.py`; near misses `k97/near_misses.py`
`break_in_handler` (verified through the old path), `tests_after_try` and `try_finally_after_tests` (refused).

## Return from a for loop inside a try (`py_k97_for_return`)

`return value` inside a for loop inside a try or finally pops the iterator (`SWAP 2` / 3.10 `ROT_TWO`, `POP_TOP`) and
then runs the protected return sequence (`POP_BLOCK`, finally copies) up to `RETURN_VALUE`. The existing claims cover
the unprotected form (K42) and the loop-encloses-try forms (`py_protected_loop_return`, K71). The new claim requires
the innermost loop (no parent), the loop header and the pop covered by exception entries with the same handler (3.12+
split entries around unprotected jumps), no jump or handler into the pop, and a straight-line sequence to the
`RETURN_VALUE`; the protected-return recovery then claims or refuses the rest. On 3.12/3.13 the loop's false-edge jump
is left outside the exception table and the existing line-dependent coverage check still refuses
(`k97/loop_returns.py` `first_match`). Near misses: `return_in_with` (a with statement, not a try) and
`return_from_inner_loop` (two iterators). Fixture: `k97/loop_returns.py`.

## Await-throw stubs after a coroutine's try (`py_k97_tail_limit`, `py_k97_stub_entry`, 3.12/3.13)

When a try suite awaits, the compiler places the await's throw stub (`CLEANUP_THROW` and its jump back, proven
machinery `PY_GEN_SKIP` of the generator recognizer) between the after-try continuation and the handlers, covered by an
exception entry of the try. Two places treated the stub as source:

- `py_exception_region` compared the continuation `[protected_end, dispatch)` with the handler's inlined copy (3.12)
  from `dispatch` backwards: the comparison now ends before trailing stub machinery (`py_k97_tail_limit`, also in
  `py_tail_handler_copies`);
- `protected_bound` (compose.c) extended the protected range to the stub's entry, so the handler's jump back to the
  continuation (3.13) was outside `[bound, dispatch)`: entries covering only stub machinery are skipped
  (`py_k97_stub_entry`).

Fixture: `k97/await_tails.py`.

## A try entry that covers the jump leaving its body (`py_k97_covered_exit`, 3.11-3.13)

The compiler ends a try's protection (`POP_BLOCK`) before the jump that leaves the try body, so the last instruction a
try's own entry covers is never an unconditional jump out of `[first, protected_end)`. The K76 edit generator over
`k97/forever_try.py` found single-fact edits (the first entry of `poll` deleted) where the handler's entry then covered
the loop's jump back to the header; the base driver printed a try around the last statement and the recompiled table
ended one instruction earlier (an accepted mismatch on 3.11-3.13, also accepted by I17). `py_exception_region` now
refuses such a region ("try entry covers the jump that leaves its protected body"). Witness: `test_k97.py`
`EDIT_REFUSED`.

## An explicit `return None` after a try (`py_k97_marked_return`, 3.12/3.13)

3.12 keeps a NOP line marker before a statement that follows a try (the marker carries the line of the try's last
body line) and the statement's own instruction starts a new line; the implicit function exit has no marker and keeps
its predecessor's line. The protected-return tidy (`implicit_none` in exc.c) dropped a final `return None` / `return`
after such a try as implicit, and the recompiled function lost the NOP: an accepted mismatch of the I17 base on real
3.12 code (a loop inside the try, the handler returning), reached by one more function once K97 recovered returns from
for loops (full-fixture sweep: `k76` `return_in_protected_loop` with `return 9` edited to `return None`). The return
is kept as source when it follows an uncovered NOP and starts its own line. When the NOP is covered by an exception
entry, the line table is missing, or the return shares the NOP's line, nothing proves either spelling and the object is
refused ("return after a line-marker NOP has no line proof"); without this, K76 line-table and `exc_end` edits of the
fixture were accepted mismatches (the second final chain found 15 on 3.12). Fixture: `k97/explicit_returns.py`;
witnesses `test_k97.py` `EDIT_REFUSED`.
Only a real NOP counts: the generator pass turns `END_ASYNC_FOR` into a NOP, and the implicit return after an
`async for` must stay implicit (`f1` `latch_shapes.async_try`).
