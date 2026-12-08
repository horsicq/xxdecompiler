# K84 compile-only fixtures

These are original MIT sources. They are compiled and compared, never executed.

- `value_chains.py`: 3.6-3.9 `a and b ... or c` value chains whose left operands
  pop into the alternative, nested Boolean operands and negated leaves.
- `histories.py`: 3.6/3.7 compiler stack size after `while True:` (the exit edge
  of SETUP_LOOP), 3.6 comprehension constant tables with folded `-1`, and the
  suspension None slot of `await` after a docstring.
- `exits.py`: conditional values after an unfactored `return` statement exit.

`test_k84.py` checks complete strict recovery and byte-identical snapshots on
3.6-3.8, then about 100 hand-built one-fact edits per release (jump target,
jump sense, keep-or-pop spelling, stack size, unused constant, constant order,
None slot, comparison + UNARY_NOT) that must be refused or, where the edit is
itself a compiler output, proven exactly. It also sweeps the 3.6 widened jump
boundary of nested `(a and b) and c` chains: every object is refused or
verified, never accepted with another spelling.
