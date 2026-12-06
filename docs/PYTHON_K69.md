# Legacy protected suite ownership, Python 3.6-3.8 (K69)

The private adapter is `src/xxdecompiler_python_k69.c`. It recovers source
boundaries from the original cleanup plans, handler restore origins and retained
compiler labels. It does not change instructions, raw origins, the shared input
admission, K63 provenance, K66 admission, or the strict comparator.

## Compiler evidence

`private_docs/evidence/python/K69/compiler-model-py3x.json` records 910 original
compile-only experiments per release. Each combines two suite owners and a plain
statement, return, raise, break or continue. Owners cover the protected body and
handler/else/finally suite separately, bound and bare handlers, with, for and
while. Python 3.6 and 3.7 reject 24 continues in finally suites; 3.8 compiles them.
Every accepted experiment records all raw opcodes, operands, branch destinations,
line starts and compiler stacksize. No experiment or recovered program is run.

The recovered subset uses these compiler facts:

* A setup's protected body has no pending exit yet. Pending return, exception,
  break and continue state belongs to the delayed cleanup suite. A handler range
  can be disjoint from a cleanup, wholly in its protected body, or contain the
  entire nested cleanup protocol. A range crossing a delayed suite boundary
  remains a fallback. The existing cleanup planner proves the protocol first.
* A bound handler closes its own name cleanup before the next clause header.
  That header can be a typed header, as well as the final unmatched reraiser.
  In 3.6, normal `POP_EXCEPT` precedes the shared name cleanup; in 3.7 and 3.8 it
  follows it. The latter uses `BEGIN_FINALLY`, while 3.6/3.7 load `None`.
  Both name copies, the delete, setup, normal block pop and exact restore origin
  must agree. No foreign edge may enter the contracted protocol.
* Suite exits target source labels before peephole optimization. A normal try
  exit and each handler exit can become absolute jumps past the source arm's
  retained, unreachable forward jump. Recovery uses that original label only
  when the raw exits, restores, targets and retained epilogue all agree. A
  relative exit that fits the absolute operand width is refused: the compiler
  would have threaded it. K63 separately proves the retained label against the
  final statement tree, including its source owner and line history.
* A bare clause ends after its own dead unmatched `END_FINALLY`, identified by
  its preceding `POP_EXCEPT` with the exact dispatch origin. The nested clause
  cannot enter or pass that reraiser. For the admitted for-loop continuation,
  both restored and normal exits target the same actual `FOR_ITER` header and
  the retained latch. A dead reraiser has no live restore tag; its immediately
  preceding restore supplies the proof. Removing the artificial terminal
  continue preserves the compiler's ordinary loop-tail epilogue.
* An out-of-line else with a bound clause requires every nonterminal clause to
  skip it using one common raw forward continuation, exact restore/name-cleanup
  ownership, no foreign entry, contained exception coverage, and no unproved
  forward absolute arm joins.

The same interval ownership is used when deciding whether nested restores
belong to an outer handler. A retained dead unmatched reraiser is excluded when
recognizing a direct handler continuation, before suffix factoring. These are
source-boundary facts; they do not grant permission to discard effectful code.
That last bookkeeping correction also applies to Python 3.9 and has a separate
3.9 control and mutation bank.

## Publication of independently admitted children

More recovered bodies can encounter an existing opaque-closure refusal only
when they are printed. Preparing implicit children earlier as if that parent
were printable can lose independently verified generator bodies. The adapter
applies the unchanged closure guard before implicit-child preparation, only for
a recovered protected closure below a known opaque parent. If the guard
refuses, the structured parent body is discarded and marked print-declined.
Its original instructions, analysis, damaged/proof refusal flags and creation
facts remain. No body is promoted or recovered through a private view. The
existing creation-site proof rechecks both original parent and child before
printing an explicit unknown iterable inside the opaque wrapper. Capturing
protected bodies remain uncredited, exactly as the original guard requires.

Original probes cover two different same-named generator children under both
an opaque function and an opaque module, a structured capturing parent which
must keep its complete recovery, and a missing closure attribute which must
withhold the children. The preserved children are matched by original constant
positions, never only by their shared name.

## Bounds and admission

Scans charge the existing 8,388,608-unit work budget. There are at most 64 cleanup
protocols and 63 admitted clauses. Indexes are checked against the normalized
instruction count before access. No field was added to `py_code` or `py_source`,
and `recover_range` is unchanged. The adapter creates no alternate code view,
retry, permission cache or instruction rewrite. Every recovered code object
still passes damaged-code and shared proof admission and final K66 checks.

## Deliberate limits

This is a compositional boundary model for existing recovered protocols. It is
not a complete compiler or pending-exit simulator. Runtime `BREAK_LOOP` and
`CONTINUE_LOOP` unwinds through protected blocks, suspending shared cleanup,
3.8 `CALL_FINALLY`/`POP_FINALLY` selectors, arbitrary finally-suite overrides,
while-loop bare continuations, and wider threaded joins remain explicit
fallbacks. A matching raw block stack alone does not establish a faithful
source spelling. The unchanged strict comparator decides all coverage credit.

## Tests

`test_k69.py` compiles eleven original MIT fixtures under the matching releases,
checks new snapshots and the comparator's `--unit-report --json` interface,
then edits one opcode, operand, jump kind/target, stacksize, flag or unused
constant at a time. Critical erasures, match operands, metadata changes and
relative substitutions of threaded absolute exits must refuse. Other edits
may remain structured only if every structured claim verifies exactly.
The 3.8 enclosing-finally control retains its later pool-order fallback.
An async-flag edit of the closure-only outer body is independently proved equal
to the matching compiler's `async def` output and is a positive metadata
control. It is not treated as an invalid flag edit.
The complete K66 edit sweep and existing R1-R5/K61 gates remain independent.
