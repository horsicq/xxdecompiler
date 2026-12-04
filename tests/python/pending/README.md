# Pending cleanup exits

All sources here are original MIT compile-only probes. Never import or execute
them or their generated output. `test_pending.py` compiles inputs under the
matching isolated interpreter; compiled files stay in the test work directory.
Expected files are presentation snapshots, not the equivalence oracle.

Positive clusters include conditional value returns, nested and multiple
managers with saved returns, context managers in loops, awaited finally suites,
constant pending returns, terminal raises, and ordinary branches after cleanup.

Explicit boundary cases are branching finally, a None-return branch, a nested
handler continuation, three acquired managers, an implicit protected branch
return, and a while-loop continuation. The loop-break continuation additionally
retains a refusal on 3.11. Mixed sync/async headers retain exact marker refusals
where their distinct acquisition protocols cannot share one header. The test
asserts each release's outcomes separately.

A protected context branch with an enclosing handler remains a refusal. Its
cloned terminal returns can require an else header to retain exception coverage.

The new fixture tree is independent of the existing fixture manifest. No
existing fixture source, compiled input or presentation snapshot is replaced.
