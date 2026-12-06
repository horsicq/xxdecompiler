# CPython 3.6 to 3.9: compiler history outside protected code

K55 extends the stack, tuple, filter and sibling-line proofs in [compiler history](PYTHON_HISTORY_K55.md).
K62 adds [2.7 container layout, handler joins, real folds and 3.6 membership-set histories](PYTHON_HISTORY_K62.md).
K73 adds [2.7 threaded else-continue history](PYTHON27_K73.md).
K63 adds [one provenance proof for the unreachable epilogues of 3.6-3.9](PYTHON_LEGACY_PROVENANCE_K63.md).
K69 adds [protected suite and retained-label ownership for 3.6-3.8](PYTHON_K69.md). K74 adds [the 3.6/3.7 loop-exit unwind replay](PYTHON_K74.md). I11 adds [the threading, constant and placement facts found when integrating K74 and K75](PYTHON_I11.md).

K45 extends this work with [jump-context comparison chains, compound loop tests and forward conditional values](PYTHON_LEGACY_TESTS_K45.md).

K51 adds [cyclic branch joins, negated chains and conditional lambdas](PYTHON_LEGACY_CONTROL_K51.md).

This note describes the recovery proofs added by job K40 for CPython 3.6, 3.7, 3.8 and 3.9. The control-flow
proofs apply to code objects that have no exception, `with` or `finally` block; the 3.6 constant-folding history
and the default-tuple stack peak apply to every code object. They complement the legacy history of
`xxdecompiler_python_legacy_history.c`. Nothing here changes the public API, the raw output or the releases
from 3.10 on. The strict comparator (`tests/python/compare_code.py --unit-report`) remains the only source of
verification credit.

All proofs are private, bounded by the unit work budget and fail closed: when a shape is not exactly the one
described, the code object keeps a named fallback.

## What the old compilers leave behind

The 3.6 to 3.9 code generator emits code in source order and then runs a peephole pass over the whole code
object. Three of its effects decide the shapes below.

1. **Deletion after `RETURN_VALUE`.** Instructions that follow a return in the same basic block are deleted,
   where a block starts at every jump target of the *unoptimized* code. Unreachable instructions after `raise`,
   `break` or `continue`, and unreachable instructions that were once a jump target, survive.
2. **Jump threading, one hop per jump.** A jump whose target is an unconditional jump is retargeted to that
   jump's target. Jumps are visited in address order, so a chain is shortened by one hop only.
3. **Constant folding (3.6 only for scalars).** 3.6 folds `-1`, `24 * 3600` or `(-1, 2)` after code
   generation. Every result, intermediate ones included and without sharing, is appended to `co_consts`; the
   operands stay in the table. `co_stacksize` was measured before folding. 3.7 to 3.9 fold in the AST and keep
   the peephole pass only for the tuple of positional default values of a `def`.

The pass is skipped for a code object whose line table holds a byte 255 (a line that spans 255 or more code
bytes). A recovered statement is printed on one line, so a statement of that size keeps a named fallback
whenever the recovery depends on the pass having run.

## Source-suite placement of inaccessible jumps

File `xxdecompiler_python_legacy_placement.c`, entry `py_legacy_placement`.

The code generator ends an `if` body that has an `else` with a forward jump, a loop body with its latch and a
function body with an implicit `return None`. By effect 1 that instruction

- is absent after a suite whose last statement is a plain `return`;
- survives, unreachable, after a suite that ends with `raise`, `break` or `continue`, or with a compound
  statement that cannot fall through (an `if`/`else` whose arms both leave, a constant-test loop without
  `break`).

`py_legacy_dead_blocks` marks such instructions `PY_LEGACY_DEAD` only when the control-flow graph proves them
unreachable. With more than one test in the code object the earlier lanes refused the body (`legacy multi-test
dead edge / implicit exit requires a source-suite placement proof`). The placement pass now walks the recovered
statement tree and compares the prediction with the marked instructions:

- A plain final `return` that is followed by a surviving instruction proves that the return belongs to the
  `else` suite of a preceding `if` that cannot fall through. The tail of the suite is moved into that `else`.
  This never changes the meaning. Among several candidates the nearest one whose own body boundary agrees with
  the code is taken (a body ending in `raise` must be followed by its surviving jump, a body ending in `return`
  must not).
- A body that ends in `continue` without a second jump behind it is the threaded `else` jump itself; the
  `continue` is dropped only at the tail of its loop body, where both mean the same.
- A suite that ends with `raise`, `break`, `continue` or a terminal compound statement must be followed by its
  surviving instruction.
- Every marked jump and the marked implicit exit must be owned by exactly one suite boundary.

Anything else keeps the placement fallback. The single-test path of the earlier lanes is unchanged.

## 3.6 scalar constant-folding history

File `xxdecompiler_python_fold36.c`, entry `py_fold36_prepare`.

By effect 3 a loaded folded constant is the last slot of a contiguous group of appended results, and the groups
follow each other in load order. The pass finds the first appended slot and rebuilds, for every load of an
appended constant, an expression over the earlier (source) constants whose results are exactly that group.

- Only exactly defined operations are replayed: 64-bit integer `+ - * // % ** << >> & | ^`, unary `- ~ +` with
  overflow refusal, true division of integers below 2**53, IEEE double `+ - * /`, `str`/`bytes` concatenation
  and repetition, and tuple displays. Every replayed value is compared with the stored slot by kind and bits,
  so a rebuilt expression always evaluates to the constant it replaces. `True` and `False` are not numbers for
  the replay.
- Source literals are never negative: a negative operand is itself a fold result.
- The operands, left to right, must satisfy the same first-use order as ordinary loads, no value may be stored
  twice below the first appended slot, and every source constant must have a use.
- The highest boundary that explains the table is taken, and for each group the shallowest expression; a unary
  plus is the last resort. The stack peak of the rebuilt expression is added to the typed dataflow, and
  `co_stacksize` must equal the result.
- The 255-byte line rule of `py_legacy_proof_lines` is applied to every body with a rebuilt history, counting
  the instructions that folding removed.

The pool preflight (`py_shape_pool`), the scope-order proof and the duplicate-slot admission of
`py_input_proof` treat the appended slots as owned by their group. Without such a history, or when the table
does not parse, the fallback `constant first-use order retains optimizer history` is kept.

A related 3.6 rule lives in `py_legacy_proof_not`: a whole test `not x` never keeps `UNARY_NOT` (the pass folds
it into the jump). A surviving instruction proves that the `not` is the last operand of the enclosing `and`
test, so `if a: if not b:` becomes `if a and not b:`. A whole-test `not` that cannot be merged that way has no
3.6 spelling and is refused.

`xxdecompiler_python_legacy_defaults.c` adds the 3.7 to 3.9 counterpart for stack sizes: a constant tuple in the
defaults position of `MAKE_FUNCTION` was built with one load per element before the pass folded it.

## Threaded tests

File `xxdecompiler_python_legacy_latch.c`.

By effect 2 a test that is the last statement of a suite does not jump to the end of the suite when the end is
an unconditional jump:

- at the tail of a loop body the false edge goes to the loop header (`py_legacy_latch_target`);
- at the tail of an `if` body that has an `else` it goes behind the `else` suite (`py_legacy_join_target`);
  chains of unconditional jumps are followed to their final target because threading is one hop per jump.

Both helpers verify that the instruction at the end of the range is a plain unconditional jump with the same
final target, and redirect the test to that instruction. This is exact: the two edges are one continuation.
`py_legacy_threaded_join` then proves that every path from the test stays inside the region, returns, raises or
reaches that continuation. The Boolean decision reducer of `xxdecompiler_python_branches.c` uses the same
destinations, and is no longer limited to the first statement of a loop-free body.

`py_legacy_else_latch`: an `if` body inside a loop that ends with a jump to the header is either `...; continue`
or the body of an `if`/`else` at the loop tail. Both spell the same instructions unless a test inside the body
was threaded too: one hop takes it to the latch, while a real `continue` would have taken it to the header.
Such a test proves the `else` suite.

`if test: pass` (a false-jump to the next instruction) is recovered as that statement.

## Constant-test loops

File `xxdecompiler_python_legacy_while.c`, entry `py_legacy_infinite_loop`.

`while 1:` and `while True:` have no test. 3.6 and 3.7 keep `SETUP_LOOP` and an unreachable `POP_BLOCK`
(`while True:` additionally leaves `True` in `co_consts`); 3.8 and 3.9 emit only the body and the latch. The
loop is left by `break`, `return` or `raise`; a conditional edge out of the body is a tested loop and is not
this shape. The body is recovered through the shared range recovery with an ordinary loop frame. In 3.6 and
3.7 a test at the loop header that returns to the header is a statement of the loop, not a nested `while`,
because a nested loop would own a second `SETUP_LOOP`.

In 3.8 and 3.9 a `return value` inside a `for` loop discards the iterator with `ROT_TWO; POP_TOP`. That is now
accepted when the enclosing loops are `while` loops, which keep nothing on the value stack.

## Dependency gates that were removed

`xxdecompiler_python_legacy_history.c` withheld every recovered history while other lanes delivered pre-3.8
assignment spelling, the assertion owner and detached definitions. Those are integrated, and the measurements
of K40 show no rejected object without the gates. Removed: the `DUP_TOP` early return of
`py_legacy_dead_blocks`, the reasons `legacy compiler history crosses a release-incompatible assignment
spelling`, `... awaits the unit's release-compatible assignment spelling`, `... crosses an unresolved
assert/explicit-raise spelling` and `legacy compiler history in a detached body requires proven enclosing
creation sites`. The refusals for unpack-with-call, empty positional tuples and 3.6 tables beyond 255 slots
remain.

## Tests

`tests/python/test_k40_legacy.py` (CTest `xxdecompiler_python_k40_legacy_36` to `_39`) compiles the original
fixtures under `tests/python/k40/sources`, requires complete strict verification and compares the presentation
snapshots under `tests/python/k40/expected`. It then builds mutated code objects that CPython cannot emit and
requires that each new proof refuses them, or that the printed source verifies strictly. Nothing is executed.

## Implementation constraint: the frame of the range recovery

`recover_range` in `xxdecompiler_python_regions.c` is recursive and keeps about 15 KB of locals, most of them
copies of `py_code`. With 64 nested conditional expressions (the documented leaf limit, test
`xxdecompiler_python_values_*`, case `leaf-boundary-64`) the integrated tree uses almost the whole 1 MB default
stack. Three rules follow, and K40 obeys them:

- `py_code` gets no new field. The fold histories live in `py_source.fold36`, one pointer per code object, and are
  addressed by code index.
- `recover_range` gets no new `py_code` local. Guard statements (`if test: pass`, `if test: continue`) are built
  by `py_legacy_guard_statement`.
- New recovery logic lives in helper functions of its own files; the hooks in `recover_range` are calls.

The frame of `recover_range` is 15,144 bytes after K40 (15,160 before), measured with `dumpbin -disasm` on the
MSVC x64 Release object.
