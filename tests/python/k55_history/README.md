# K55 compiler-history fixtures

Original MIT sources. Compile and compare only; never execute inputs or outputs.

The `src` inputs cover owned loop prefixes, protected tuples, larger compiler graphs, distinct sibling generator lines, retained-not filters, folded defaults behind optional MAKE_FUNCTION payloads, and 3.7 membership frozensets. The two wide-line specimens intentionally preserve named refusals.

The new versioned presentations live in `expected/py36` through `py39`. Regenerate with the matching interpreter and the project `regenerate_snapshots.py --update-snapshots` tool. The compile-only `test_k55_history.py` gate uses `compare_code.py --unit-report`, checks every structured object, and also supplies stack, operand, identity, line-table and ownership counterexamples. Python 2.7 fixtures have their own root, `k55_py27`.
