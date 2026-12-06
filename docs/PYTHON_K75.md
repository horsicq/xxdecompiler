# Python 3.6 repeated peephole histories

When two equal scalar-result and tuple-result pairs end the constant pool,
the 3.6 fold preflight can explain the last pair while mistakenly treating
the first as source allocations. K75 tries the earlier boundary for this
specific shape. The existing bounded simulator must explain every load and
operand; its reconstructed expressions and peak stack facts still pass the
ordinary admission, source-order, line-layout and block-stack proofs. If the
earlier simulation fails, the original boundary is re-simulated and retained
only if it remains provable within the same work budget.

The original compile-only fixture, snapshot and refusal tests are in
`tests/python/k75` and `tests/python/test_k75.py`. Other fold histories,
including longer repeated suffixes and nested tuples, remain conservative.

## Loop exits of 3.6-3.9 (K75 round 2)

When the last statement of a loop body leaves the loop, the code generator
still emits the latch (a jump back to the header) and, in 3.6/3.7, the
POP_BLOCK, but nothing reaches them. After a final `return` the peephole
pass deletes them instead. `src/xxdecompiler_python_k75.c` accepts these
shapes only through the existing recovery paths:

| Shape | Releases | Accepted fact | Recovery |
|---|---|---|---|
| `while True:` body ending in break/return/raise | 3.6-3.9 | single-instruction unreachable backward JUMP_ABSOLUTE after a terminal instruction; 3.6/3.7: followed by the constant-loop POP_BLOCK anchor; 3.8/3.9: target is a reachable block start | `py_legacy_infinite_loop` |
| `for` body ending in break/return/raise | 3.6-3.9 | that latch is the instruction just before the FOR_ITER exit and returns to FOR_ITER | ordinary for-loop recovery, latch is the implicit loop end |
| `for` body ending in return, latch deleted | 3.6/3.7 | loop block closes at its POP_BLOCK with no back edge, FOR_ITER exits to that POP_BLOCK, a RETURN_VALUE precedes it; a block without POP_BLOCK closes only after RETURN_VALUE | `py_legacy_loops` admits it; only PS_FOR consumes FOR_ITER |
| tested `while` whose body ends in return | 3.6/3.7 | header test exits to the POP_BLOCK the SETUP_LOOP before the header targets, a RETURN_VALUE precedes it (after a raise the latch survives) | older-compiler while recovery with body `[test + 1, exit)` |
| `while not test:` | 3.6-3.9 | one header test that is POP_JUMP_IF_TRUE (not an is/in comparison) | older-compiler while recovery, predicate negated |
| `while True: pass` | 3.6-3.9 | latch returns to itself | `py_legacy_infinite_loop` with an empty body |
| loop body ending in `assert` | 3.6-3.9 | the inaccessible jump after the assertion's raise is explained by the source-suite placement proof; 3.9: the passing jump was threaded through it, the jump starts no line and no later jump returns to the same place | placement marks the line-table proof, so a recovered line layout that would switch the peephole pass off is refused |

A tested `while` with no back edge at all (`while x: return y`) still falls
back: nothing would own its SETUP_LOOP. Every accepted object passes the
shared admission and the strict comparison. Fixture
`tests/python/k75/sources/loop_exits.py` with snapshots per release, and
`tests/python/test_k75_loops.py` (one-fact refusals: latch, SETUP_LOOP,
FOR_ITER, test and POP_BLOCK targets or opcodes) run under each installed
3.6-3.9 interpreter.
