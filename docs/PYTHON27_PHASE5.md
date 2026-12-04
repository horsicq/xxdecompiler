# Python 2.7 functions, classes and suspension

The release-local adapter adds phase-5 recovery in
`src/xxdecompiler_python_py27_defs.inc`, `src/xxdecompiler_python_py27_comp.inc`
and `src/xxdecompiler_python_py27_history.inc`.
They are compiled through `xxdecompiler_python_py27_source.c`. There is no public
API or ABI change. The raw backend and other releases keep their dispatch paths.

The existing damaged-input and whole-code admission runs for every code object
before any recovery. Additional compiler-header checks cover lexical nesting,
NOFREE, class and function flags. An impossible header refuses the unit, since
even an opaque child interface cannot recreate it faithfully.

## Definitions and scopes

MAKE_FUNCTION consumes its raw positional default count. MAKE_CLOSURE additionally
requires the exact consecutive LOAD_CLOSURE sequence, BUILD_TUPLE, immediate code
constant and child free-variable order. Cell bindings and surviving captures must
both exist. Dereference loads retain their lexical name; a STORE_DEREF to a free
variable is refused because Python 2 has no nonlocal assignment syntax. Unused
free-variable slots are refused. Qualified exec can coexist with closures even
though it clears CO_OPTIMIZED. Exec/import-star scope flags and the None operands'
source-token provenance distinguish this from forbidden unqualified closure exec.
Decorator values retain the ordinary expression printer's single-use identity checks.
Conflicting
fast, name and global access kinds, duplicate or unordered closure names, and
unproven tuple-parameter locals remain refusals.

Tuple parameters require their ordered `.N` LOAD_FAST and recursive UNPACK_SEQUENCE
prologue, with unique parameter leaves and no incoming edge. Captured tuple leaves
retain the compiler's fast-local metadata as well as their cell binding. This is
different from an ordinary non-argument cell, which has no fast-local slot.

The class path retains the complete `__module__ = __name__` prologue and
LOAD_LOCALS/RETURN_VALUE exit proof, matching class/code name and base tuple.
Classes can close over an enclosing function. Decorators are recovered only as
one-positional-argument applications around a matching named definition or class;
their source expressions must fit Python 2's dotted-name or dotted-call grammar.

Lambdas print recovered return expressions, including a return-only conditional
tree. Distinct anonymous code objects print on distinct lines. Python 2's code
constant comparison uses line metadata, so putting equal lambda bodies on one
line can merge constant slots. Repeated creation from the same code object is
conservatively refused, for named definitions and classes as well as lambdas.
A bounded per-parent table counts physical code-constant loads once.
Skipped peephole history and implicit None returns without a matching None name
allocation are also conservative lambda refusals.

## Suspension and comprehensions

Ordinary generator functions require a matching generator flag and YIELD_VALUE.
A suspension replaces the yielded stack value with the sent value, retaining its
identity through subsequent stores or POP_TOP. A generator return must consume
None and prints as bare return. Bare yield and yield None retain the existing
constant/name pool history checks. No yield-from protocol is introduced.

Genexpr, setcomp and dictcomp children require one `.0` positional iterator,
the exact allocation/entry/append/back-jump/epilogue protocol, and the caller's
GET_ITER followed by CALL_FUNCTION 1. Their filters, targets, nested iterators and
jump threading use the phase-3 proof. A genexpr has zero collection slots below
its iterator stack; the bias belongs to the owning comprehension node, so nested
inline list comprehensions keep their own bias. Dict results preserve value-before-
key evaluation. No input instruction or code metadata is rewritten for recovery.

## Publication, layout and permutations

A failed closure child withdraws its parent's capture proof. An opaque parent
withdraws a free-variable child's publication proof. These are monotone refusals.
Because opaque disassembly changes line counts, body/layout checks repeat until
the refusals stabilize, with a 65-pass cap and the existing print/work budgets.
This avoids both detached wrong-source credit and loss of otherwise verified
siblings through a stale ancestor layout proof.

Two- and three-item tuple assignments require an exact ROT_TWO or
ROT_THREE/ROT_TWO sequence and immediate plain stores at a statement boundary.
RHS evaluation order and LHS binding order are distinct tuple nodes. The proof
accounts for the removed BUILD_TUPLE/UNPACK_SEQUENCE bytes and the original
pre-peephole stack depth. Constant-only and unoptimized permutations are refused.

Newly enabled forms also require distinct compiler name tables and the exact
first-use allocation order of fast locals after the parameter prefix. Captured
tuple-parameter leaves participate in this order. A constructed all-constant
tuple or constant unary/binary operator without a proven folding history is
refused. These conservative checks avoid accepting hand-built bytecode whose
printed expression would fold differently or allocate different local slots.

## Verification and remaining boundaries

`tests/python/test_py27_defs.py` compiles original MIT fixtures, invokes the native
driver and uses the unchanged strict comparator. Hand-built counterexamples cover
closure order/origin/flags, invalid free stores, missing suspension, generator
returns, tuple prologues, swaps, decorators and comprehension entry/append/calls.
`make_py27_fixtures.py --root tests/python/py27defs` produces their deterministic
pycs, manifest and native snapshots. Sources and outputs are never executed.

Protected exception/with protocols remain the phase-4 lane's work. Unproven
branching expressions, private-name mangling contexts, repeated anonymous creation
lines, unusual scope histories and resource limits keep named fallbacks. Connecting
the phase-4 frame/boundary hooks after integration must preserve phase-5 cell stores,
yield values, capture invalidation, and the shared input admission.
