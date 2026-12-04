# Original structured-corpus shape regressions

These MIT sources were written for compiler experiments. They contain no copied
upstream sources or expected output. `test_corpus_shapes.py` compiles them with
each configured interpreter and compares emitted code with the unchanged strict
oracle. Nothing from a fixture or generated output is executed.

`chained_unpack.py` covers name-first, unpack-first, nested, starred, repeated
unpack and effectful attribute targets. All share one right-hand-side identity;
the assignment chain must print its value once. A generated 1025-target case
checks the existing unpack bound, and an independent-value expression checks
that distinct evaluations stay distinct.

`protected_latch.py` retains an explicit fallback on 3.12/3.13 for a conditional
loop edge crossing a protected suite without an exit proof. Its original
compiler experiment exposed an incorrect transformation to an early continue.
It is a conservative boundary for later exception/loop composition work.
