# Python control flow and exception composition

The source backend composes ordinary branches and loops with validated exception
regions on CPython 3.10-3.13. This includes module bodies, function bodies, typed
handlers, try else suites, nested tries and existing cleanup protocols.

A handler's physical location does not define the end of its source try. Modern
compilers can place handlers after the ordinary continuation. The composer uses
validated restoration edges to find that continuation, and keeps protected body,
else and handler bounds separate. An inner handler extends its parent only when
an exception entry proves coverage of its unwind epilogue.

Trailing handler and cleanup islands are contracted when locating branch exits.
A bounded normal-graph traversal checks a proposed join while allowing return and
raise paths to terminate. It does not grant coverage to the handlers: their full
protocols and instruction claims remain independently required. A jump beyond a
fragment must match the enclosing region's recorded exit.

Legacy SETUP_FINALLY recovery retains validated block-state boundaries on early
break and continue paths. Existing nested protocols retain their own bounds.
Explicit normal-path continues remain inside their try body. A compiler latch is
kept separate from an explicit continue. For a final positive if inside a for
loop, exception-table coverage distinguishes it from an inverted continue guard,
even when their normal instructions are identical.

Folded display members, import fromlists and keyword-default key tuples retain
their compiler-owned constant provenance. They do not prematurely consume later
scalar constant slots during the source-order proof. Printing of existing
expression and statement shapes is unchanged.

The new implementation uses the existing instruction/work, graph, arena and
64-level recursion limits. There is no public API or runtime interpreter
dependency. Runtime output is labelled structured, never verified. Verification
is compile-only with the matching interpreter and the unchanged strict
`compare_code.py --unit-report` rules.

`tests/python/test_compose.py` checks original MIT inputs, per-release snapshots,
malformed restoration/branch/table/setup refusals and a work-budget refusal.
Unproven nested handler continuations, some protected loop exits, implicit None
terminal histories and nested else markers remain named per-body fallbacks.
The tests explicitly distinguish these boundary cases from required complete
fixtures. Python 3.6-3.9 and 3.14 are not checked by this gate.
