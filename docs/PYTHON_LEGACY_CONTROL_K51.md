# Unprotected legacy control flow, K51

The private helpers in `xxdecompiler_python_legacy_control.c` accept CPython 3.6
through 3.9 bodies without exception entries or suspension state. They run only
after the original damaged-input and whole-code admission. They never transform,
hide or retarget input instructions. Part recovery retains the original admitted
code view. The public API, raw output and strict comparator are unchanged.

## Branch joins containing natural loops

The existing join and source-history alternatives run first. If none proves the
join, a bounded traversal permits internal backedges only when their destination
is a natural-loop header that dominates the source block. The branch entry must
dominate every internal block, excluding alternate forward entries into a suite.
Every other reachable
edge stays in the admitted range, reaches the one join, returns or raises. A plain
jump must have the compiler's raw forward-relative or backward-absolute spelling;
legacy break instructions retain the original block-stack proof. No instruction
is claimed by this graph proof. The usual range recovery and instruction ownership
checks still own all suites. Protected code and irreducible cycles are refused.

## Negated comparison chains

On 3.7 through 3.9, a negated jump-context chain preserves each middle value with
`DUP_TOP; ROT_THREE`, uses false edges to one `POP_TOP`, and ends with a true edge
to the continuation. A raw `JUMP_FORWARD` connects the final failed comparison to
the failure suite immediately after the cleanup. The proof checks each comparison,
cleanup edge, stub destination, incoming edge and recovered stack identity before
claiming any machinery. Each operand is recovered once. The result is one negated
chain predicate for ordinary branch recovery.

3.7 and 3.8 comparisons use `COMPARE_OP` operands 0 through 9. On 3.9 numeric
comparisons use 0 through 5, while identity and membership use `IS_OP` and
`CONTAINS_OP` with flags 0 or 1. Exception-match comparisons are excluded. The
3.6 value-context chain protocol remains with its existing proofs.

## Conditional lambdas

A lambda child with the ordinary optimized function namespace can have two
terminal expression arms after the legacy optimizer replaces a jump to the final
return with a return. Each arm must be straight, leave exactly one value and
contain no statements. The only control edge is the original popping conditional.
No alternate entry, setup, suspension or dead instruction is admitted. The two
arms become one conditional return value, without adding a statement to the
lambda body. Source table order and the enclosing creation site remain checked.

True literal or value-context tests, in-place test operators, inverted identity or
membership tests, and bodies above 254 raw code bytes retain named refusals. The
one-line cap is conservative. General nested value regions are not part of this
proof.

Unlike statement tests, false literal tests survive in old conditional
expressions. None, False, integer or floating zero, empty strings/bytes and the
post-3.6 empty constant tuple are admitted only with a false-popping jump. True
constants and other folded displays remain excluded. Compile-only probes under
each matching interpreter establish this release distinction.

Potentially identical sibling lambdas retain a named refusal. Printing two
otherwise identical bodies on one source line can merge their constant slots,
although their original source lines kept them distinct. The bounded sibling
check ignores input line identity, compares canonical instructions and argument
layouts, and requires a proven difference in their constant/name/local/closure
tables. Unknown nested-code or set equality remains conservative. This guard
applies only to this new conditional-lambda proof. Generator-expression line
planning remains with its existing owner.

## Bounds and verification

Graph traversal uses the existing 512-block cap and visited bitmap. Chains have
at most 64 comparisons and use the bounded arena, stack and work contracts. All
recursive operand recovery retains the 64-level bound. The legacy physical-line
proof remains mandatory for newly recovered peephole histories. No `py_code`
field or recursive range-local code view was added.

`test_k51_legacy.py` compiles original MIT fixtures and output, without executing
either. It checks strict equality and new snapshots, then mutates cleanup and
stub targets, raw jump kinds, middle-value permutations, identity flags, stack
peaks, test contexts and loop backedges. The lambda byte limit has an exact
boundary positive and a refusal immediately above it. Broader corpus credits
come only from the unchanged per-object comparator and preservation audits.
