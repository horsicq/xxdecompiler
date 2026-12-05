# K67 modern control-flow proofs

K67 keeps the original admitted instruction view. The complete input checks,
source allocation checks and K61 exception-table projection remain mandatory.
No external compiler participates in library admission.

The existing cloned while-decision matcher may recover a synchronous protected
code object on 3.10 through 3.13 when both complete decision copies have the same
exception transfer. A table fragment may bridge only the existing release-specific
non-raising gap proof. Exceptional entries into either copy, protocol operations,
a different target, depth, lasti bit or handler stack floor decline. The matcher
still compares every operand, raw spelling, branch destination and clone entry.
Ordinary and cold-handler jumps to a short frame-leaving loop continuation
require separate copy provenance and decline here.

A protected Boolean decision may use the existing bounded reducer for a two-term
positive entry or a negated ordinary operand. Identity, membership and None tests
keep their opcode spelling instead of being complemented. Every operand retains
one entry and the decision has two concrete exits. A new forward-join helper
accepts only acyclic ordinary paths that all reach that join. It infers neither
terminal returns nor loop exits. Recovered protected statements and handlers
retain their own protocol proofs and the final table projection.

A terminal for-suite can spell a positive identity or membership disjunction
without complementing its first comparison. At most 64 contiguous true tests
share one body entry; the false edge is an exact interruptible loop latch.
No outside jump enters an operand, latch or true suite. The established terminal
suite proof and recursive stack recovery still apply. This path is restricted
to unprotected ordinary optimized function bodies on 3.10 through 3.13. It is
not used for 3.14: there the comparison boolean-conversion bit before a pop
decision is not checked by any admission on this path, and a hand-set bit was
silently respelled (the `or-comparison-flag` witness now refuses).

## Function-tail try: returning handlers (table order)

A try that is the last statement of a function body can spell its unprotected
continuation as an `else:` suite whose handlers fall through, or after the try
with handlers that `return`. CPython 3.10-3.13 clones the implicit
`return None` exit into every handler, so the instructions agree; the name and
constant tables differ because an else suite is compiled before the handlers.
When the recovered else spelling fails the table-order proof,
`py_k67_handler_returns` (hooked into `py_history_order` after K53) tries, in
order: returning handlers with the continuation moved after the try; the same
with the continuation's final explicit `return None` dropped; and the else
spelling with only that drop. A spelling is kept only when the complete
`py_scope_order` proof accepts it; all later proofs (exit history, table
finish, clone spelling and K61's exception-table tree proof) still run on the
chosen tree, and the strict comparator checks the output.

Selection requires an optimized non-class, non-module function, a try without
finally or `except*` that ends the body, handlers that end in return/raise or
in a plain statement (or are a lone `pass`), and exactly one None constant.
The work is charged to the shared budget (at most a quarter of it, capped at
262,144 units), like K53.

Selection precedes full scans. All scans charge the existing 8,388,608-unit work
budget; graphs retain their 512-block bound. Protected selection caps the input
at 32,768 instructions and 1,024 entries; a reduced decision has at most 512
instructions. No field was added to py_code and no code-sized local was added to
recover_range. The public API, raw backend and strict comparator are unchanged.

`tests/python/test_k67.py` compiles original MIT fixtures, nested controls and
optimization levels 0, 1 and 2, then checks every structured object with the
unchanged strict oracle. New snapshots live under `tests/python/k67/expected`.
Hand-built mutations exercise admission metadata, opcode operands, raw jump
kinds, cloned values, checked loads, Boolean flags and exception entries. Inputs
and emitted source are never executed.
