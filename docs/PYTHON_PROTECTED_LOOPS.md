# Protected terminal loops, CPython 3.11 to 3.13

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

A normal-flow loop forest cannot see a cycle whose only backedge is reached through an exception handler. `xxdecompiler_python_protected_loops.c` admits a bounded terminal `for` suite after the existing damaged-input, whole-code, stack and handler proofs. Every normal path must terminate in return or raise; restored handlers must each have one interruptible backedge to that exact `FOR_ITER`. Nested loops, generators, asynchronous protocols, cleanup regions and exception groups stay with their existing recovery paths.

Python 3.11 puts the handler island before the iterator exhaustion target. An inline island is excluded from the normal DAG only after proving the preceding stop and the absence of normal jumps into the island. Python 3.12 and 3.13 can put it after that target. The DAG is capped at 2,048 operations; scans and allocations use the existing work and arena budgets.

A protected pending return can leave the iterator underneath its value. The exact `SWAP 2; POP_TOP; RETURN_VALUE` suffix is recovered only with one iterator base, no parent loop, a depth-one non-lasti protected boundary, no exceptional coverage or entry over the suffix, and no normal jump into it. The original handler proofs retain restoration, matching, return-value provenance and exception-state ownership. The suffix stays inside the source try suite instead of becoming an else suite.

A separate proof permits the normal unprotected suffix of an infinite loop when an out-of-line handler begins exactly at the loop's exclusive end. The established loop latch must be interruptible and target its exact header or adjacent source marker. Every handler must terminate. No instruction in the suffix can be protected or have an exceptional entry, branch, stop, setup or suspension marker. Recovery leaves that suffix after the try inside the loop.

These are private hooks. There is no public API or ABI change. Python 3.10 retains its previous protected-loop behavior; Python 2.7, 3.6 to 3.9 and 3.14 cannot enter these proofs. This extension does not relax finally-copy, context-manager suppression or pending break/continue proofs.

`tests/python/test_protected_loops.py` compiles the two original source modules at optimization levels 0, 1 and 2, compares every structured object with the unchanged matching-interpreter oracle, and checks new snapshots only. Hand mutations cover uninterruptible handler/normal backedges, wrong iterator swaps, changed table depth/lasti and a protected normal suffix. `tests/test_python_protected_loops.c` checks release, shape, state, boundary and work refusals directly. No fixture, generated source or corpus input is executed.

Regenerate only this family's new snapshots with the matching interpreter:

```text
python -I -B tests/python/test_protected_loops.py --driver <source-driver> --work <scratch> --update-snapshots
```

K41's measurements and per-object preservation evidence are under `qt5/private_docs/evidence/python/K41/`; its full report is `reports/K41.md`.
