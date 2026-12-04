# Exception groups

The SOURCE backend recognizes a bounded CPython 3.11-3.13 `except*` protocol.
The runtime library does not start Python. Tests compile independent sources
and compare reconstructed modules with the matching installed interpreter.
There is no public API change.

`xxdecompiler_python_star.c` checks the saved exception, original group,
collection list, subgroup match, unmatched subgroup, normal and exceptional
alias deletion, collected handler exceptions, group preparation, restored
exception state and final reraise. CPython 3.11 uses `PREP_RERAISE_STAR`;
3.12 and 3.13 use `CALL_INTRINSIC_2 1`. The 3.13 collector paths have their own
checked layout. Ordinary exception matching cannot consume these instructions.

Each protected interval must have the exact target, depth and lasti flag.
Every accepted table entry and machinery instruction is claimed. A collector
without a raising suite is admitted as unreachable machinery only if the
complete group recognizer subsequently proves it. A successful handler does
not bypass later subgroup matching. Raised handler exceptions remain collected
until group preparation. Handler types and source bodies use the existing
expression, scope and statement recovery.

The verified subset includes multiple ordered handlers, tuple and computed
types, aliases, empty suites, reraising, raised causes, else suites, returns
from the protected body, module bindings, closures, branches and handler loops.
Match statements compose on the tested 3.11/3.12 layouts. A tested 3.11
generator composition verifies. Unsupported compositions retain an explicit
fallback: protected loop prefixes, nested ordinary/group try layouts, the
tested 3.12/3.13 generator continuation copies and 3.13 match layouts with
cloned collector cleanup. Finally and with integration belongs to P8/J6b.

The recognizer admits a zero-depth protected prefix and at most 64 handlers.
Existing 4096-entry, 512-block, 4096-stack-slot, arena, recursion, work and
output limits still apply. Inconsistent collection, alias deletion, intrinsic,
reraise or table shapes refuse the body. These are feature-subset guarantees;
they do not imply complete exception-group coverage for every compiler shape.

`tests/python/test_star.py` is a compile-only gate on each installed release
from 3.11. It checks independent snapshots, strict recursive verification,
unsupported compositions, eight malformed machinery/table mutations per
release, the handler cap and the instruction budget. Mutated code is passed
only to native tools and is never loaded or executed by an interpreter.
