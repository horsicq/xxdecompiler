# Python 2.7 scalar history and source spelling

The release-local adapter retains the shared damaged-input and whole-code
admission. K43 adds two private include files; it changes no public API.

`xxdecompiler_python_py27_leftovers.inc` admits reserved `None` name loads
only when their access kind matches the compiler scope and the original
peephole pass was skipped. The normal pool proof checks their first use.
The body printer must reproduce the skipped pass through its line table.
Explicit constant `None` operands without compiler provenance stay refused.

`xxdecompiler_python_py27_folds.inc` reconstructs scalar expressions from
unused typed pool operands. Its domain is checked signed integer arithmetic,
positive shifts, nonnegative bit operations and powers, short string repeats,
and finite real plus/minus pure imaginary constants. Windows Python 2.7's
32-bit `int` and arbitrary `long` remain distinct. Long shift results are
compared digit by digit; complex results are compared by both IEEE bit fields.

Every leaf must reproduce the original source allocator order. Every folded
result must occupy its exact appended pool slot, including equal results at
distinct instructions. Intermediate folds precede their parent result. The
existing stacksize, stack identity, jump replay and peephole layout proofs
still apply. Expression nodes have separate print identities at repeated sites.
Every reconstructed carrier must also pass the body's current emission epoch:
compiler tokens such as keyword names, class names and import levels cannot
borrow an expression spelling that their syntax-specific printer never emits.
Literal-only docstring contexts also prohibit inverse expressions. These
syntax uses remain forbidden even if a carrier has another expression use.
Import levels must be `int` tokens, and class names must be byte strings,
including under `unicode_literals`. Numerically or textually equal tokens of
another type cannot be recreated by those compiler syntax forms.

The finite search is greedy and may decline a representable object. Caps are
256 pool slots, eight fold levels, 65,536 arithmetic candidates per code body,
1,024 shift bits and 20 output bytes for string repeats. Arena, instruction,
output and print budgets remain active. Floating arithmetic beyond complex
literal construction, arbitrary large integer arithmetic, and arithmetic
inside a folded tuple remain unsupported. A failed reconstruction stays a
fallback; no diagnostic or proof state is cleared to publish it.

`tests/python/test_py27_leftovers.py` compiles original controls and mutates
bytecode without executing it. `tests/python/k43` contains separate original
sources, deterministic pycs and snapshots generated with the existing project
fixture tool. Comparator code and shared baselines are unchanged.
