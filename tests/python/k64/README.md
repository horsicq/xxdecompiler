# K64 protected legacy fixtures

The original MIT sources cover a branching typed-handler else, multiple typed
clauses, a nested try in else, and a terminal handler beside a continuing
handler. Sources and recovered snapshots are compile-only data.

Run the matching CPython 3.6-3.9 interpreter with `-I -B`:

```text
test_k64_protected.py --driver <source-driver> --work <output-directory>
```

Add `--update-snapshots` to regenerate only this family's snapshots. The runner
requires complete strict verification before writing a control's snapshot.
All mutation outputs must contain a named fallback for `f` and no mismatched
structured objects. See `docs/PYTHON_K64.md` for the protocol contract.
