# Compiler history proofs added by K62

These are private, bounded additions to the 2.7 adapter and the 3.6 literal
history. Public interfaces, raw output, the comparator and shared input
admission are unchanged. Input, child and private-view admission still precede
recovery. No instruction is changed to obtain admission.

## Python 2.7 container layout

`xxdecompiler_python_py27_layout62.inc` extends the existing source-line proof.
A multiline original container can keep peephole optimization enabled even
when a single-line presentation would produce a 255-byte line-table span and
disable it. The existing compact-layout retry can now place a newline before
a container item with an exact original `LOAD_CONST` origin. Dictionary items
use the value's origin, following the 2.7 value-before-key evaluation order.

The marker checks opcode, instruction width, operand and original pool handle.
Its byte position uses the existing unfolded-byte map, including literal
folds. Markers must be monotone; all remaining spans, line deltas and total
unfolded code size retain their independent bounds. Unsupported expressions
receive no invented marker and can still fail the original line proof. This
path only runs on a compact retry of an optimized input. Nested bodies have
separate arena-backed line records. Printing and scanning charge their budgets.

## Python 2.7 handler joins at loop tails

`xxdecompiler_python_py27_joins62.inc` identifies the logical destination of
a handler exit that was threaded through its enclosing loop latch. It requires
an exact absolute input jump, an exact matching latch, the nearest live loop
frame, matching header and body limit, and the next clause/END_FINALLY boundary.
A user-written continue inside a handler cannot supply this boundary.

Only the compiler prediction changes. The source walker must recover the else
suite and the unchanged complete peephole replay must reproduce every original
jump spelling and target. Original stack, block, pool and scope proofs remain.

## Python 2.7 finite real folds

`xxdecompiler_python_py27_real62.inc` adds finite double addition, subtraction,
multiplication and future division to the existing bounded fold inversion.
Each result must match the stored IEEE bits. Integer-to-double conversions are
restricted to exact values, bools are excluded, zero divisors and nonfinite
results refuse, and division requires the actual future-division context.
Classic BINARY_DIVIDE is not folded by the 2.7 compiler, even for float operands.

The existing ordered source/append pool proof, unique load rules, nested search
limits, pre-fold stack maximum, compiler-syntax-use check and source-line proof
remain mandatory. Unary histories such as a removed negative-zero operation,
inexact large integers and unsupported nested folds remain conservative.

## Python 3.6 membership-set folds

`xxdecompiler_python_history62.c` proves nonempty membership frozensets with at
most 64 members, 255 pool slots and 4096 normalized operations. Supported scalar
members have direct literal spelling: nonnegative marshal integers, bools,
None and strings/bytes. Non-singleton members must retain their original earlier
pool handles. Each result slot has one original load, and folded container
results must follow distinct peephole append order.

The original raw LOAD_CONST and adjacent COMPARE_OP 6/7 must agree with their
normalized spelling and operands. Foreign entries into the comparison,
generator views and erased cleanup views refuse. Forward absolute jumps cannot
borrow this admission while R1's shared review fixes await integration.

The erased scalar peak feeds the existing typed flow and a complete 3.6 compiler
stack replay. The existing whole-body line admission includes the erased set
construction bytes. The printer and scope walk visit members in original pool
order; appended set slots join the existing trailing-container reservation.
Unsupported old literal paths retain their existing handling. Arena caches are
keyed by operation vector, operation count, constant pool and literal handle;
a private view cannot borrow another vector's order proof.

## Validation

`test_k62_history.py` and `test_k62_frozen.py` compile original controls and
hand-built one-fact counterexamples, then use the unchanged unit-report strict
comparator on every structured object. They do not execute fixtures or outputs.
New fixtures live in `tests/python/k62_py27` and `tests/python/k62_history`.
The K62 report records complete coverage, refusal counts, gates and limitations.
