# Python 3.14 ordinary values and decisions, round six

These proofs apply only to ordinary CPython 3.14 functions with the original
input admitted by `py_input_proof`, including `py_damaged_code` and
`py_proof_code`. They do not broaden protected recovery or table ordering.
No public API or `py_code` field changes.

## Retained Boolean values

`py314_mixed_value` reads the original `COPY 1`, `TO_BOOL`, conditional jump
and `POP_TOP` rows. It checks every copy, conversion, discard and jump
spelling, the raw operands, tracing-marker admission, forward targets and
outside entries. The last operand joins with the original live prefix.
Adjacent rows reduce only with one incoming edge and the exact `and` or `or`
exit relation. Each operand is recovered once, with the same prefix identities
and no statements. Nested mixed chains use the same reduction.

There are at most 32 tested operands and one final operand. Instructions are
capped at 32,768 by ordinary admission; tree depth is below 56 and all loops
charge the existing work budget. There are no synthetic instruction views.

## Explicit inverted comparisons

In 3.14, `not (a is b)` in a jump context retains `IS_OP 0` and uses a true
jump. Earlier compilers complement the comparison operand. The new statement
path checks the raw identity or membership producer, operand polarity and
true jump before retaining that explicit negation. It requires an empty live
prefix. Other releases and value-producing inverted tests keep their existing
proofs. All four identity/member polarities have original fixtures.

## Conditional raises

The existing exact copied-terminal proof can also join two `RAISE_VARARGS 1`
tails on 3.14. Both suffixes must have identical raw operations, operands and
flags, no incoming interior edge, unchanged prefix identities and at most four
operations. The existing conditional join record preserves the compiler's
hidden borrow boundary in the copied tail. The final borrow model still checks
every raw load flag.

Before older tail probes, a narrow input check refuses a checked read of a
compact parameter in the second raise arm when the parameter has never been
stored, deleted or cleared. It covers the owned copied-raise family while R5's
general checked-read review is pending. The scan is capped at 4,096 operations
and 16 operations in the second arm. It never credits a new recovery itself.

## Mixed top-tested loops

`py314_decision_while` first proves the original interruptible backward jump,
exact condition entry, natural-loop membership, dominance, outside entries
and common break continuation. It then invokes the existing two-exit decision
reducer with a temporary flag in `py314_state`. That flag is restored before
body recovery and on a declined reduction. The relaxed first false exit is
available only within this admitted 3.14 loop context. Declines restore owners,
edge annotations and diagnostics. Private bodies are arena-owned.

The loop proof caps the initial decision at 32 tests and uses the existing
bounded reducer, work budget and recursion limit. It does not add a local
`py_code` to recursive `recover_range`.

## Review boundaries and tests

The new paths conservatively exclude cells, free variables, checked local
reads, child/helper code constants, inline function creation, folded plain attribute calls in lambda bodies,
and generic scopes. The compiler's reserved `<lambda>` code kind identifies
that inline protocol; user function names do not select a recovery. Ordinary
function definitions retain their existing binding checks. The new paths check compiler flags
against lexical function/class ancestry, parameter flags and docstring shape.
The shared original-input admission checks unit-wide future compilation flags;
a separate future-bit counterexample confirms that it refuses all unit claims.
This avoids borrowing the assumptions rejected by R5 before its separate
shared fixes are integrated. Position tables do not justify these recoveries;
the unchanged line and borrow proofs still decide printed layout.

`test_k60.py` compiles original MIT fixtures and mutated marshal data only.
It checks all structured claims with the unchanged strict comparator. Its
`--baseline` mode records original outcomes, including known mismatches, and
is not a passing correctness gate. Normal CTest mode requires zero mismatches,
zero output compilation failures and explicit refusals for its counterexamples.
New snapshots live only under `k60/expected`.

After merging R5, K58, K59 and K61, retain these gates and re-audit all releases.
The local conservative review exclusions may be replaced by shared reviewed
admission only with new controls and preservation evidence.
