# Python 2.7 remainder: K49

The release-local adapter now reconstructs nested unpack targets, attribute and
subscript targets, captured-cell and chained assignments, empty list targets, and
the two- and three-value rotation forms of parallel assignment. Target address
expressions run through the existing expression walker. Pending leaves carry
identities and can only be consumed by their matching store or nested unpack.
A jump into the interior, a statement or control boundary inside the target,
an invalid stack peak, or an unfinished target refuses the whole code body.

Private function and class headers use the lexical code name only after proving
its exact relationship to the parent binding under the nearest class mangling
context. Explicit mangled references remain valid identifiers. Mangled names whose
combined spelling would exceed 255 bytes retain a fallback.

A popping condition threaded through a continue arm can recover its short-circuit
operand when the remaining conditional, continue target and compiler exit jump
are exact. The existing logical peephole replay checks the reconstructed jumps.
Other branch and jump histories retain their existing fallbacks.

All original input, damaged-code and whole-code admission stays before recovery.
Constant allocation, name/local order, single evaluation, block stack, stack depth,
source layout and publication checks remain mandatory. No public API changes.

Target stacks are capped by the admitted stack size and 65,535 leaves, nesting by
64 levels, and every new input scan consumes the existing work budget. Target
expressions containing path-dependent control flow and nested protected aliases
still need additional proofs. Rotated assignments wider than three values and
ambiguous constant-fold histories remain closed.

`tests/python/test_py27_remainder.py` checks original compiler controls and raw
bytecode mutations through the unchanged strict comparator CLI with
`--unit-report`. `tests/python/k49` contains seven MIT fixture groups, matching
compile-only pycs and independent native presentation snapshots. Inputs and
outputs are never executed. See the K49 report and evidence for exact counts.

Straight-line manager suites have an independent compiler stack replay.
It validates every setup, None sentinel, block pop and cleanup owner, reserves
four compiler slots at SETUP_WITH, and retains the historical cleanup residual.
Folded literals keep their pre-peephole peaks at the resulting depth. Declared
stack size must equal the replayed maximum. New complex targets across nonlinear
manager layouts retain a named fallback until that history is proved.
