# Python exception regions and comprehensions

The SOURCE backend recovers bounded synchronous try/except regions and list,
set and dictionary comprehensions on CPython 3.10 through 3.13. Verification
uses the matching compiler and the independent recursive comparator. Recovery
does not invoke Python at runtime. The public unit API and RAW backend are
unchanged.

## Exception dataflow

`py_cfg.exceptions` is an ordered transfer list separate from normal edges.
Every entry retains its protected instruction interval, handler target, unwind
depth, lasti flag and handler item count. Modern handlers receive one exception
and optionally lasti. Legacy handlers receive six values, including the saved
exception triple. The 3.10 analysis propagates persistent protected/handler
block stacks through normal branches, SETUP_FINALLY, POP_BLOCK and POP_EXCEPT.
Inconsistent block stacks and invalid restoration are refused.

The typed flow pass preserves handler state through PUSH_EXC_INFO, exception
matching and stack permutations. Value phis retain their protocol type.
Ordinary object and iterator values can merge, while NULL and exception state
cannot merge into ordinary values. Handler-root graph analysis supplies local
dominator and loop facts without adding handler transfers to normal edges.

`xxdecompiler_python_exc.c` owns the source protocol. Typed, tuple and bare
handlers retain their order. Binding and deletion of an exception alias are
removed only when the normal and exceptional cleanup copies match the binding.
Unprotected continuations are factored only after checking their instruction
sequences and stack boundaries. Some cloned effectful continuations and legacy
bare-handler loop boundaries remain named fallbacks. Arbitrary finally copies
are not treated as except handlers.

## Comprehensions

`xxdecompiler_python_comp.c` recovers clauses and their expressions in evaluation
order. CPython 3.10/3.11 child code is attached to its actual MAKE_FUNCTION and
implicit iterator call. CPython 3.12/3.13 inline regions retain the pending outer
expression stack, saved locals and their exact reverse restoration order. The
exception depth includes that outer prefix. Nested comprehension restoration
handlers have independent claims. Unexplained protected entries or unclaimed
instructions refuse the body.

The expression printer emits the comprehension at its original creation site.
There are no synthetic temporary functions or duplicated iterator evaluations.
Class cell and super attribute plumbing use the established definition path;
legacy nested class qualnames are checked against the enclosing scope.
Straight class bodies can contain inline comprehensions. Their constant-order
proof retains the generated qualname, first-line and static-attribute constants,
and checks the hidden `.0` local and saved targets. General class-body branches,
loops and try regions still require a separate scope-order proof.

## Limits and later protocols

Existing arena, instruction, expression, stack, graph and print budgets remain
in force. Exception source recovery caps entries at 4096, handler graph roots
at 64 and graph work at 64 Mi steps. Definition and region recursion is limited
to 64. An unmatched entry, unsupported exit, unknown compiler history or budget
exhaustion is a refusal, not a structured success.

Finally and with need P8 pending-exit and suppression recovery in this lane.
The integrated P9 dispatcher handles its supported generator and suspension
shapes before the remaining preflight refusals. The separate
[exception-group recognizer](PYTHON_EXCEPTION_GROUPS.md) checks supported
3.11-3.13 `except*` machinery. All dispatchers retain exact instruction and
`py_code.exception_claimed` accounting; generic transfers and handler states
are shared. Pending cleanup and unsupported compositions remain fallbacks.

Complex optimizer histories, some boolean/conditional comprehension shapes,
general class-body control flow and some multiple-exit continuations remain conservative
fallbacks. No interpreter verification is claimed for 3.6-3.9 or 3.14.
