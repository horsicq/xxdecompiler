# Python 3.14 protected top-tested loops

K72 composes the existing 3.14 natural-loop reducers with a bounded proof of
the original exception transfer. It does not change older releases or the
public API. `xxdecompiler_python_k72.c` contains the added proof and the
try-end marker accounting; the existing conjunction and disjunction reducers
retain ownership of their condition graph, alternate entries, dominance,
interruptible latch, body, break destination and else continuation.

## Original-input contract

Admission still runs through `py_damaged_code`, `py_proof_code` and
`py_input_proof`. No private instruction view or rewritten opcode is used.
Only CPython 3.14, non-generator code with complete bounded graph facts is
eligible. Every operation from the first condition through the latch must
have the same exception target, depth, lasti bit and handler stack shape.
The shared uniform-transfer proof refuses exceptional entries into the loop,
uncovered effects, nested handler protocols and mixed protection.

Admission also checks predicates throughout the code object, including earlier
statements and cold handlers. Each comparison must have the exact 3.14
operator mask (2, 10, 8, 7, 4, 12) and a Boolean flag exactly when its next
operation is an ordinary pop decision. Value comparisons retain the flag's
absence. Redundant truth conversions, direct constant tests and explicit
conditional negation are refused. The zero-operand typed-handler match is
admitted only through its exact false pop decision; existing handler proofs
still own that protocol. Checked local loads anywhere in this code object
require a separate protected binding proof and remain refused on this path.

The latch must be the original interruptible `JUMP_BACKWARD` to the first
condition operation. Conditional jump kinds and normalized flags must match
their originals. Every ordinary test must have the release's Boolean producer
or an unconverted None test. Raw `TO_BOOL` operands must be zero. Checked local
loads and uninterruptible backedges stay outside this path. Existing input,
binding, borrow, constant/name/local order and publication checks still run.
K61 must prove the final recovered source's complete exception table.

## End markers

The optimizer can retain one NOP from the end of a try whose last statement
is a top-tested while. Treating that NOP as an explicit `pass` adds another
NOP on recompilation. After region recovery, the marker proof requires a
try with handlers and no finally, a final while without an else, the original
interruptible latch owned by that while, the exact recorded protected end,
one unprotected raw zero-operand NOP owned by the candidate pass, and exactly
one normal conditional edge into it from within the loop. No exception entry
may cover or target it. The pass is removed from the recovered else or
continuation list and its original instruction is attributed to the try.
A separate source pass remains in the list. The borrow and table proofs run
after this operation. Unsupported provenance retains a fallback.

## Bounds

There are at most 32,768 operations, 1,024 exception entries and the existing
bounded graph size. A uniform-transfer candidate's whole-code and loop/table
scans cost at most 262,144 visits and at most one quarter of the remaining
whole-input work budget.
Cheap latch, size and shape rejection precedes admission/table rescans.
Tree traversal has depth below 64 and charges every visit and scan against
the unchanged 8,388,608-unit budget. No field or local is added to `py_code`;
no local is added to `recover_range`.

## Compile-only tests and merge notes

`tests/python/k72.cmake` registers `test_k72.py`. Its 38 cases include 33
one-fact refusals and two unsupported compiler boundaries. New original MIT fixtures
cover protected single, conjunctive, disjunctive and negative conditions,
None/comparison tests, continue, and retention of an explicit source pass.
Previously recovered identity/membership decisions are preservation controls.
Protected break/else and manager boundaries remain explicit refusals.
Predicates before and after the loop and all six value comparisons are also
compiler controls. One-fact changes cover raw truth conversion, markers, borrow/check kinds,
latch target/kind with relocated caches/tables, stack size, unused constants,
exception endpoints/depth/lasti, comparison masks/flags both within and outside
the loop, constant predicates, explicit negation and additional marker entries.
Every structured sibling is checked with the unchanged comparator CLI.
Fixture sources and generated output are compiled and compared, never run.

Keep the small hooks in `loops314.c`, `while_or314.c`, and `py_recover` when
merging. Preserve the final K61 admission, all R1-R5 refusals, shared budgets,
and the recursive frame cap. Broader protected exits, mixed decisions,
manager gaps, cleanup copies and borrowed-load histories need separate proofs.
