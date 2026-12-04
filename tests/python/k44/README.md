# K44 protected legacy fixtures

Original MIT sources live in `sources/`. Matching Python 3.6, 3.7, 3.8 and 3.9
interpreters compile them as data. `test_k44_protected.py` owns their new
snapshots under `expected/py36` through `expected/py39` and verifies every
structured object with the unchanged strict comparator.

The fixtures cover multiple raising clauses, a branch before a handler raise,
terminal protected/shared raises, exception-name cleanup, handler returns in a
for loop, try-else placement, terminal conditionals, protected test threading,
finally/with tests, flat tuples and an unchanged return control. The cloned
3.9 finally/binding raise epilogues remain explicit refusal controls.

The test's `--update-snapshots` option writes these new presentations only.
The project regeneration tool owns any intended gains in older fixture
families. Snapshots are presentation checks; matching compiler comparison is
the verification oracle. Specimens and output are never executed or imported.
