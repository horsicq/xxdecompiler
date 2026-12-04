# K43 Python 2.7 source spelling fixtures

Original MIT sources. These fixtures are data and are never executed.
`make_py27_fixtures.py --root <this directory>` creates deterministic pycs.
Its `--console`, `--work` and `--update-snapshots` options regenerate the new
snapshots; `--check` verifies them using the unchanged strict comparator.

The separate `test_py27_leftovers.py` gate covers hand-mutated bytecode.
