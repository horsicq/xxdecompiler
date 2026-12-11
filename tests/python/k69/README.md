# K69 protected source boundaries

Eleven original MIT sources cover bound clauses in loops and with an out-of-line
else, a bare clause containing a with, a disjoint with, an enclosing finally,
a bare for-loop tail, and a try whose exits thread through an enclosing arm.

The additional publication probes preserve two different generator children
under opaque function/module ancestors and retain a structured capturing parent.
Since K89 recovers the statement behind `raise` on 3.6-3.8, `opaque_children` and
`opaque_module` are complete controls there; `opaque_continue` (I16, a dead
statement behind `continue`) keeps the opaque parent on 3.6-3.8, so the
publication of protected children under a fallback parent is still checked.

`test_k69.py` compiles these sources, compares every structured claim with the
matching compiler and checks the thirty-three new snapshots under `expected`.
Python 3.8's enclosing-finally case retains a pool-order fallback and is a
negative boundary control. Nothing in this directory is imported or executed.

The mutation bank changes one opcode, operand, jump spelling, jump target,
stacksize, flag or constant-table fact. Critical erasures, match operands,
metadata edits and relative substitutions of threaded exits must refuse.
All other accepted mutations must verify strictly. An eight-unit work budget
must return the existing resource-limit diagnostic without source or a report.
The 3.9 gate covers the shared suffix correction. A coroutine-flag mutation
with no block machinery is also checked against an independently compiled
`async def` source and must recover completely.

The full independent K66 block edit sweep remains mandatory. The implementation
contract and the deliberately unsupported pending states are in
`docs/PYTHON_K69.md`.
