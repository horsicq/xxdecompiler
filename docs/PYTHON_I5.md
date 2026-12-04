# I5 integration and CR7 admission

The Python 2.7 adapter shares one instruction dispatcher for protected suites,
definitions and comprehensions. Protected boundary handling precedes definition
steps. Release-local constant-history includes remain independent of the flow
and definition node kinds.

Legacy 3.6-3.9 cleanup planning and 3.6 folding/default-stack history run before
graph analysis. Protected cleanup proofs and the ordinary suite-placement proofs
retain their own admission conditions. Modern protected-loop and ordinary exit-copy
proofs use their existing release and exception-count gates. Python 3.14 retains its
separate fold and annotation state. Temporary conditional code views live in the
arena to preserve the recursive stack bound.

Before erasing a Python 3.14 all/any/tuple fast path, recovery decodes the original
ordered exception table with the same decoder used by graph construction. Every
effectful fast-path instruction keeps the slow call's target, depth and lasti.
Copied exit suffixes keep their corresponding join instruction's owner. Only the
compiler's conditional markers and loop transfer can explain an internal coverage
hole. Outside jumps, internal handler targets and unexplained table boundaries
prevent erasure and retain the named common-constant protocol refusal.

The 2.7 logical flow stream carries comparison operands. Peephole replay folds
COMPARE_OP 6 through 9 followed by a non-target UNARY_NOT by inverting the operand
and removing the not, then checks the operand against the input. This refuses
invented source negations that cannot regenerate the original comparison.

A fold inversion also respects an already encountered None pool slot. Its
intermediate results cannot be appended below that slot. This keeps retained
source operands as leaves when a protected return has already loaded None,
and prevents nested inversions from changing constant indexes. Original
implicit and explicit return controls cover this integration interaction.

Class annotation insertion skips in-place binary assignments when searching for
a value assignment. An annotation followed by x += value stays two statements.

`tests/python/test_i5_review.py` is a compile-only regression suite registered for
the configured 2.7 and 3.14 interpreters. It includes all four comparison operands,
all three fast-path builtins, missing/split/changed exception owners, outside entry,
ordinary compiler controls and augmented annotation recovery. Specimen code and
generated source are never executed.
