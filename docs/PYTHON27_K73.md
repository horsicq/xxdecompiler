# Python 2.7 threaded else-continue history

For a statement-level conditional in the current loop, the 2.7 peephole pass
can redirect the test to the loop header through the continue in its else arm.
The original forward exit and the unreachable absolute continue remain. The
K73 recognizer admits only a straight then suite, an immediate forward exit
over the absolute continue to the next instruction, and the same loop-header
target on the conditional and continue. Foreign control-flow edges into the
suite, exit or continue refuse. Protected frames, expression contexts,
unoptimized input and unowned loop exits do not enter this recovery.

The original input still passes shared admission and existing stack, scope,
constant, line and full peephole replay checks. Scans are charged to the
existing work budget. Unrecognized or more complex histories still fall back.
`tests/python/test_k73_continue.py` checks compiler controls and individual
mutations. `tests/python/k73_py27` holds the independent compile-only fixture
and native presentation snapshot.
