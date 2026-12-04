# K50 protected fixtures

Original MIT compiler probes for Python 3.6-3.9. Sources and matching native
snapshots are separate. Run `test_k50_protected.py` with the matching interpreter,
a source driver and a writable work directory. `--update-snapshots` writes the
new K50 presentations only after strict comparison succeeds.

The eight fixtures cover bare and mixed clause returns, out-of-line else suites,
a branch inside a bare handler, and the terminal typed-handler if/else whose
dead normal epilogue requires retaining its source suite. Literal returns cover restoration before constant loading.
