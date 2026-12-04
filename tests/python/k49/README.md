# K49 Python 2.7 fixtures

These original MIT sources are compile-only controls for nested assignment
targets, closure cells, parallel assignments, private definition names and
continue operand threading. Never execute the sources, pycs or decompiled output.

Regenerate with the installed CPython 2.7 interpreter and the project tool:

```text
python -E -s -B tests/python/make_py27_fixtures.py --root tests/python/k49 --console <console> --work <lane-local-work> --update-snapshots
```

The same command with `--check` instead of `--update-snapshots` verifies the
manifest, deterministic pycs, strict code equality and presentation snapshots.
The registered remainder test separately checks hand-built bytecode refusals.
