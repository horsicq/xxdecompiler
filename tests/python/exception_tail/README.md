# Exception and cleanup tail fixtures

These are original MIT sources. The gate compiles them and emitted source under the same CPython release, then uses the unchanged strict unit comparator. It never executes a fixture or decompiled output.

The sources cover disjoint cleanup intervals, bare handlers in natural loops, uncovered NOP prologues, cloned unprotected return expressions, and branching finally suites with a pending return value. Negative cases retain cleanup and distinct-continuation boundaries. Cases beyond the implemented proof remain named fallbacks in the snapshots.

`test_exception_tail.py` is the project snapshot writer. Run it with `--driver`, `--work`, and `--update-snapshots` under each configured interpreter to regenerate this directory's snapshots. `--explore` records compile-only results without changing expectations.

Pending-return cleanup recovery accepts bounded forward conditional graphs only after the normal and exceptional effect copies match. Nested exception dispatch, cleanup overrides, loops and unproved shared state are not admitted by this proof.

Existing composition fixtures retain the original refusals for looping protected suites and nested or looping handler continuations whose execution count is not proved by equal terminal expressions alone.

Bare-handler loop recovery is limited to optimized function scopes with proven for headers and no nested handler dispatch. Module/class loops and while-prologue scheduling retain fallbacks.

Legacy protected-tail factoring currently admits one conditional, and handler-tail factoring admits one effectful copy. Nested terminal alternatives stay closed until their handler/body joins are proved.
