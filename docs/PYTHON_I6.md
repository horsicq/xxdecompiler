# I6 integration contracts

K44 through K49 are integrated on I5. Their release and admission guards remain
separate: protected legacy recovery, ordinary legacy tests, 3.14 loop and
publication proofs, modern open spans, modern ordinary recovery, and 2.7 target
and compiler history. Every construct has one dispatcher.

## Class static attributes

For CPython 3.13 and 3.14, a structured class must regenerate its exact
`__static_attributes__` tuple. The printer checks the sorted, unique tuple
against the attribute targets its printed methods actually produce. It records
ordinary assignments, unpacked and chained targets, loop and manager targets,
initialized annotations, and comprehension targets. Augmented assignments,
deletions, annotation-only targets and class-suite assignments do not contribute.
Nested functions share their enclosing class's set. Nested classes own separate
sets, including when their methods are printed inside a fallback class.

The check uses the same private-name spelling as the expression printer. Lambda
body attempts have their own transaction before an expression fallback. Opaque
direct methods contribute only the dead stores their existing fallback stubs
actually print. Each body print is a transaction: a declined print discards its
contributions before emitting a fallback. A mismatching class becomes a named
fallback with `class __static_attributes__ tuple does not match printed method
stores`. The tuple is capped at 4,096 attributes, target depth at 64, and work and
allocations use the existing bounded print work and arena. No field was added to
`py_code`.

## Open spans and compiler exit copies

K47 proves the admitted interval before removing its exception facts in a private
view. K48's ordinary helpers see that view with `exception_count == 0`; their
range, incoming-edge, test-operand and release guards remain active. The original
input still passes damaged-input and whole-code admission. Declined probes
restore ownership, edges, exception claims, children and diagnostics.

On 3.12 an unconditional arm join and a conditional elif exit can share an
effectful tail before adjacent implicit returns. Printing that tail with an
explicit return can make the compiler copy its stores. The existing publication
guard now recognizes both kinds of incoming edge and retains a named fallback
until a faithful local implicit-return spelling is proved.

## Validation

`test_i6_static_attributes.py` contains compiler controls, tuple mutations and
the hand-built K48 `sa2` counterexample. `test_i6_open_spans.py` combines ordinary
rules with protected statements and tests malformed stack and exception
ownership. Both use the unchanged strict comparator and never execute input or
output. Configure the matching interpreters to register the six compile-only
CTest gates. Full commands, counts, preservation audits and recursive-frame
measurements are in the lane's `reports/I6.md` and `work/I6` evidence.
