# Compile-only exception composition fixtures

All sources in `src` are original MIT experiments. Never execute or import them.
`test_compose.py` compiles them in the matching isolated CPython interpreter,
decompiles the resulting data and checks the output with the strict unit-report
comparator. `expected/py310` through `expected/py313` contain presentation
snapshots; they are not the equivalence oracle.

The gate covers module/function branches, elif chains ending in raise, try else,
imports and deletion, for/while break and continue, branches and loops in handlers,
nested tries, cleanup joins, protected loop-latch coverage and constant provenance.
Explicit boundary cases retain named fallbacks with strict partial verification.
Malformed protocol changes and a tiny work budget must be refused.

The campaign's K2 checkpoint records exact per-release coverage and remaining
limits. Existing main fixtures and their compiled inputs are separate.
