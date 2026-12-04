# Additional compiler shapes

J7b extends existing source recovery using independent CPython compiler probes.
`xxdecompiler_python_tail.c` contains the expression helpers; shared pipeline
files contain small dispatch and scope-order hooks. The comparator is unchanged.

- Consecutive conditions with one false continuation become a conjunction.
  The mixed shape `(a and b) or c` retains both short-circuit paths. Each lifted
  path is a single-entry expression region, dominated by the initial test;
  stores, hidden statements and additional branches are not folded. Tests
  include effectful calls and a statement between tests. A nested while keeps
  its own reevaluated test and loop entry even when it shares the if's exit.
- A conditional value can follow a recovered if when every branch of that
  preceding statement falls through. Returns, raises, loops, cleanup regions
  and other unproven exits retain the earlier refusal.
- A single for iterator can be discarded below a pending return value by the
  proven SWAP/POP_TOP exit stub. The surrounding loop, dominance, stack base
  and raw dataflow must agree. Nested loop prefixes and exception cleanup are
  outside this extension.
- On 3.12/3.13, two constant branches with ordinary RETURN_VALUE instructions
  can retain a compiler-duplicated conditional-expression return. The recognizer
  checks both return origins and the exact final range; arbitrary constant
  RETURN_VALUE instructions remain refused.
- The scope-order check defers a folded default-argument tuple's pool slot
  while visiting its source elements before the child code constant. This
  preserves the compiler's late tuple allocation across later definitions.
  Module branches whose implicit returns bypass another terminal suite retain
  that suite as an else.
- A module's terminal iterator discard followed by return None represents a
  break to the implicit module exit. The bypassed normal-exit suite remains a
  for else. This is checked separately from an explicit function return and
  requires one iterator prefix with no exceptional cleanup.

All helpers use existing allocation, recursion and work limits. Boolean term
lifting is capped at 64 terms per step. Normal instruction accounting and
name/local/constant checks still apply. `tests/python/test_tail.py` verifies
independent fixtures and snapshots on 3.10-3.13 and retains a named 3.11
conditional-after-return refusal. Corpus shares and remaining boundaries are
published in [python.md](python.md); these additions do not complete every
optimizer history or general control-flow shape.
