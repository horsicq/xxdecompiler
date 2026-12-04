# Plain branch and loop proofs

The private `xxdecompiler_python_plain.c` extension covers unprotected CPython
3.10 through 3.13 normal flow. It does not claim exceptional or generator
protocol instructions. Public interfaces and the raw backend are unchanged.

- A two-arm conditional value can have a compiler-duplicated call or operator
  followed by return. Both operand arms must preserve every existing stack
  identity and produce exactly one value. The identical tail contains no name,
  constant or local loads or stores. Side entries are refused. Recovering the
  tail once retains the original arm order and evaluation order.
- A positive comparison chain can discard its retained middle operand on a
  separate false edge. Each comparison must consume the exact prior middle
  identity. The cleanup edge must reach the final false continuation, directly
  or through an identical terminal copy. The true suite and continuation stay
  separate. This proof accepts only acyclic true suites; loop/continue suites
  need their own latch-spelling provenance. Cloned None falloff is accepted
  only at the whole function's end. The chain is limited to 64 comparisons.
- Compound while conditions must have a proven natural-loop body entry and
  a complete matching cloned condition. Each cloned operand operation is
  identical; internal edges, true/false polarity and compiler backedge stubs
  must match. A separate NULL call marker belongs to the condition entry.
  External entries into either decision region are refused. Only original
  condition entries can be source continues. Reduction preserves shared
  decision entries and accepts only a series/parallel Boolean expression.
  Limits are 64 tests and 512 normalized condition instructions, in addition
  to the existing arena, graph, recursion, output and work limits.
- A terminal positive for guard may skip a single implicit latch before a
  return or raise suite. The original comparison spelling is preserved,
  including identity and membership. The latch requires the enclosing for
  header as its exact destination.
- A conditional value following a statement exit needs a fresh entry proof:
  no earlier jump may enter the interior of its operand region, and its join
  must be an immediate return. Stores before a later return retain line-based
  tail-copy history and remain refused. Existing
  protected cleanup checks continue to apply separately.

If the established decision proof declines, an additional scanner stops at a
taken successor before interpreting its nested statement as another Boolean
operand. Existing successful proofs retain priority. All recovered
output is checked with the unchanged strict matching-interpreter comparator
and explicit native unit outcomes. Unsupported shapes remain named fallbacks.

The compile-only gate is `tests/python/test_plain.py`. Its fixture sources and
snapshots are new files under `tests/python/plain`. It also checks larger
decision graphs, bounds, malformed targets and a small work budget. Neither
fixture sources nor emitted source is executed or imported.
