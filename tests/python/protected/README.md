# Protected control-flow fixtures

These original MIT sources are compiler inputs, never programs to execute.
`test_protected.py` compiles them with CPython 3.10-3.13, invokes the library
source driver, and runs the unchanged strict unit comparator. Run the matching
interpreter with `-I -B`, `--driver` and a lane-local `--work` directory.

The 15 sources cover legacy handler/else joins, single-arm and nested branching
finally cleanup followed by code, cleanup within loops, early pending exits,
two-arm cleanup, guarded manager-loop latches, and protected class scope. Expected outcomes are explicit
per release. A fallback receives no body-equivalence credit.

`expected/py310` through `expected/py313` contain separate presentation snapshots
and object outcome lists. `--update-snapshots` regenerates only this new family.
`compat` contains additive, hash-checked presentation changes for older fixtures;
the original snapshots remain intact. Evidence includes paired old/new unit
comparisons and checks that every earlier structured object remains verified.

Additional checks mutate an exceptional cleanup effect, remove a re-raise,
truncate a modern exception table, exhaust the work budget, compare optimization
levels 1 and 2, and detect an altered emitted effect through the comparator.
