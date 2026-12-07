# Legacy protected loop boundaries and cleanup allocation

K78 extends existing CPython 3.6-3.8 proofs. It does not replace the input
admission, exception graph, K63 provenance, K66 raw block replay, K74 runtime
unwind replay or R6 source checks. Public interfaces and raw output are unchanged.

## Checked compiler shapes

`xxdecompiler_python_k78.c` supplies the following private hooks.

- A constant loop whose first statement is a try is recovered before that try.
  On 3.6/3.7 the original SETUP_LOOP, its normalized loop POP_BLOCK and the
  immediately preceding JUMP_ABSOLUTE identify the exact interval. The target
  is the first operation after the setup. On 3.8 a natural header at a
  SETUP_FINALLY and its last returning latch supply the interval. Leaving
  ordinary jumps must be the release's break spelling and name the same exit.
  The source node owns the try setup, so K63's header starts at the setup,
  rather than at its first protected expression.
- The normal exit of a try at that constant header may return to the setup.
  Its POP_BLOCK, absolute jump spelling, target and dispatch adjacency are
  checked. This is the equality case of the existing threaded-loop exit.
- Bare handlers may use a proven restored while tail or a K74-recorded legacy
  loop unwind. Normal and handler exits have identical raw jump kind and
  destination. Their POP_EXCEPT and retained unmatched END_FINALLY determine
  the boundary. Protected acquisitions and foreign body exits are refused.
  On 3.8 the POP_EXCEPT must have an independently established restore origin.
- On 3.6/3.7 a returning bare handler in a for loop may end directly in front
  of the compiler latch. RETURN_VALUE must restore that exact handler. The
  FOR_ITER exhaustion, dead latch and original loop POP_BLOCK must agree.
  K63 skips only the deleted handler epilogue at this proven boundary and
  consumes the retained latch as the enclosing loop's epilogue. The normal
  try exit is implicit, not a source continue below the protected suite.
- A protected 3.6/3.7 for-else may retain distinct exhaustion and source-suite
  ends. The normalizer checks their original SETUP_LOOP/POP_BLOCK pair, one
  FOR_ITER and its latch, and an else interval of at most 64 operations.
  The else interval contains no setup or jump and no intermediate terminal.
  Every exception-match header retains its original three raw pops, including
  the optional binding store. A normalized iterator pop cannot substitute
  for one of those raw pops. The recovered pair still passes K66.
- On 3.8 an implicit restored handler tail at the constant-loop header is
  removed from the source tree only when its single POP_EXCEPT and owned
  JUMP_ABSOLUTE prove that tail. An explicit continue has its own exit and
  retains additional compiler cleanup. Its source statement is preserved.

## Allocation order

The 3.6/3.7 compiler allocates the None of a shared finally or with entry
after visiting the protected body and before visiting the shared final suite.
Named-handler cleanup allocates None on 3.6-3.8. `scopes.c` now visits those
generated constants at the corresponding source traversal positions. This
uses the existing exact slot-order traversal; it does not excuse a constant
or change the comparator. The established traversal runs first without the new
generated-None visits; the new visits are a bounded alternative. 3.8's existing
final-suite-first traversal remains.

Every new loop admission requires the shared physical-line proof. The
normalizer marks a protected for-else after replacing SETUP_LOOP's flags,
so that replacement cannot erase the marker. Newly allocated cleanup None
also marks the proof, which runs again after the successful table alternative.
Generated 120/128/140/200-argument calls test the address-delta boundary with
constant loops, tested loops, shared cleanup and legacy protected for-else.

A module or class cannot have a source return in its finally suite. On
3.6/3.7 its cleanup therefore requires the original END_FINALLY boundary;
the implicit module return cannot stand in for a deleted boundary.

## Additional raw facts

The wider edit bank exposed facts that block coverage alone cannot check:

- a tested legacy while cannot have a literal LOAD_CONST followed directly
  by its popping test branch;
- a for ending in an unmatched END_FINALLY still needs the compiler latch
  before FOR_ITER's exhaustion label;
- a protected 3.8 break uses JUMP_ABSOLUTE, including a forward destination.

The last two are checked after the shared K66/R6 admission. The checks do
not skip or weaken an existing proof. The two 3.8 missing-latch/jump-spelling
witnesses were also accepted by I11b; K78 closes them rather than pinning them.

## Bounds and coverage

All instruction indexes are bounded by the validated normalized input. Scans
spend the same whole-input work budget. Existing instruction, arena, statement,
stack and nesting limits still apply. The adapter adds no field to `py_code`
and no `py_code` local to `recover_range`. Its recursive frame remains
0x2C58 bytes, below 0x2F38.

`test_k78.py` compiles original MIT fixtures, checks strict equality and
separate new snapshots, and requires one-fact refusals. K66, R6 and the K76
fact generator were also run over the new fixtures. The legacy K76 adapter
uses K76's unchanged fact list and K66's writer for old instruction units and
code-object layouts. The module allocation fixtures additionally use R6's
whole-module mode, which includes K66's unchanged mutation generator. Thus
module seeds skipped by K66's function extractor still get its edits.
No specimen or recovered source is executed or imported.

## Remaining boundaries

Actual unreachable source after raise/continue or an infinite loop requires
dead-statement recovery, including scope and constant allocation. The K63
epilogue vocabulary cannot admit it. Old async-for needs a complete acquisition,
StopAsyncIteration and suspension recognizer tied to K66. While-else, complex
protected else suites, nested or bound handler unwinds, terminal 3.8 bare
handlers and source histories outside the checks above retain fallbacks.

After merging K77, retain these raw header, latch and allocation facts when
connecting its new region/cleanup layouts. Re-run the per-object ledgers and
edit banks. K78 does not replace K77's general try/except region recovery or
shared pending-cleanup model.
