# Expression and creation shapes

These are original MIT fixtures. `test_shapes.py` compiles them and recompiles
the generated source with each configured matching CPython 3.10-3.13 interpreter.
It uses the unchanged strict unit comparator. No subject or output is executed.

The 17 sources cover negative/None assertions; lexical class prologues and
branches; parallel assignments and effect order; multi-target comprehension
restoration; dictionary key-tuple allocation; slice arity; legacy f-string
quotes; terminal for bodies; branch/continue joins; empty-continue polarity;
conditional expressions after raises; and canonical bare-handler returns.
Large folded and dynamic displays contain 6,000 items each; the map has 2,200
pairs. These cross the previous local allocation/work thresholds.

The 3.10 bare-handler case and the callback in `loop_joins.py` on 3.11-3.13
remain partial. The loop function must verify everywhere. `rollback_class.py`
requires a recoverable nested class to survive a later unprintable parent
expression; its parent remains opaque. `loop_empty_tail.py` must verify on
every release and retain the original branch polarity.

Mutations compile only original probes: a tiny work budget, an invalid class
prologue and an opaque root with two anonymous siblings. The first unprintable
lambda keeps its ordinal so the second lambda and following class still verify.
No external corpus source was adapted into these probes. All 72 snapshots
are generated only by `--update-snapshots`.
