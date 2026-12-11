# K94: 3.14 loops around try suites, borrowed loads after try suites, generator expression lines

K94 works on 3.14 objects of real compiled files that stayed fallbacks. All new code is in
`src/xxdecompiler_python_k94.c` / `.h` and is 3.14 only (`k94_release`); earlier releases are unchanged. Every change
either admits a region whose shape an existing proof already checks, or corrects a fact of the 3.14 borrow model. The
strict comparator (`tests/python/compare_code.py`) still decides every accepted object.

## Loops around exception-protected suites

3.14 compiles `while test:` top-tested; `py314_plain_while` refused it whenever the code had an exception table.
`py_k94_loop_tries` admits the loop when every exception entry that intersects the loop lies inside its body at the
loop's stack depth (or is the handler cleanup of a try region of the body), no entry outside the loop targets it, every
try region that overlaps the loop starts and is protected inside the body, and the code is not a generator.
`py_k94_loop_entry` accepts a jump into the loop body only from an out-of-line handler island of a body try region,
and only to that try's join (the end of its protected suite, before the latch).

The admission also refuses what the recovered source cannot reproduce (found by the full-fixture sweep's K76 edits):
- an unconditional jump out of the loop to a small exit block (3.14 copies such blocks into the jump);
- a NOT_TAKEN whose raw protection differs from its branch's or from the next operation's (the normalized ranges
  alias NOT_TAKEN to the next operation, so either spelling would be printed alike);
- a conditional branch aimed at an unconditional jump (the compiler threads it).

`py_k94_loop_exit_ranges` (every 3.14 borrow check) refuses code whose raw exception range covers a loop's END_FOR but
not its POP_ITER, or the reverse: the compiler emits both in one block.
It also refuses a None test (`POP_JUMP_IF_NONE`/`POP_JUMP_IF_NOT_NONE`) protected by a try body entry (no lasti)
whose NOT_TAKEN lies outside that entry: 3.14.5 keeps them together for None tests (no counterexample in the 3.14
stdlib), while after `TO_BOOL` both spellings occur, so those branches are not checked.

Extending the K72 protected-loop proofs (`modern()`) to 3.14 was tried and removed: it printed a wrong `for ... else`
for `k71/src/handler_latch.py first_success`.

## Borrow model after try suites (`borrow314.c` hooks)

- `py_k94_no_fallthrough`: the cut for a try statement's hidden end label applies to the fallthrough out of its
  suite. When the suite's last own instruction before the cut is a return/raise (only compiler loop exits such as
  `END_FOR`/`POP_ITER` lie between) and no jump of the suite enters behind it, there is no fallthrough: no cut.
- `py_k94_machinery`: an instruction whose node the printed expression absorbs (a `CONVERT_VALUE` held by its format,
  a call's keyword-name tuple, a slice's implicit `None` bound, a `for` statement's `GET_ITER`) has no line group.
  Between instructions of one line group it belongs to that statement, so the walk that places the cut continues
  past it instead of cutting inside the expression. NOPs, jumps, stops and setups never qualify.
- `py_k94_fusion`: in the line groups of statements where that walk used an absorbed instruction, the number of
  fused `LOAD_FAST`/`LOAD_FAST` and `STORE_FAST`/`LOAD_FAST` pairs must equal the modelled layout's (a different
  count moves every later offset, the exception table included). A mismatch is one deviation, so the existing line
  plans run or the object is refused.
- `py_k94_store_lines`: a third line plan. The restore of an inlined comprehension whose value stays on the stack
  (`POP_ITER; SWAP 2; STORE_FAST`) followed by an unfused local read (both operands below 16) proves a line break;
  the read is printed on its own line (`layout_break`).
- `py_k94_super_owners` (`regions.c` hook): the hidden `LOAD_DEREF __class__` and self load of a zero-argument
  `super()` are owned by the call, so the borrow model groups them with its statement.

## Generator expression filter lines

`py_k94_gen_lines`: a 3.14 generator expression with one loop and one filter whose loop-target store and first filter
read are unfused (operands below 16) has its filter on another line. It sets `gen_filter_lines` (each clause printed on
its own line) before the single-line borrow model runs; `py_k94_gen_groups` gives the target store its own group.

## Fixtures and near misses

`tests/python/test_k94.py` / `k94.cmake`, sources `tests/python/k94/*.py`, snapshots `k94/expected/py310..py314`.
On 3.14 the VERIFY functions must verify and three near misses (one fact differs) stay refused: `gen_poll` (a generator
version of `poll`), `spawn_lines` (`spawn` with its call split over two lines), `two_filters` (`present` with a
second filter).
