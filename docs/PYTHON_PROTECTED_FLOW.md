# Protected decisions and internal cleanup edges

The Python source backend can use the existing bounded Boolean decision reducer inside code that has exception regions. Its private admission proof is in `src/xxdecompiler_python_protected_flow.c`.

For an ordinary decision, every operand and test must have the same exception target, unwind depth, `lasti` flag and handler-state size, or every instruction must be unprotected. Handler restoration, suspension machinery, cleanup copies and exceptional entries into the predicate are excluded. The existing reducer still proves the normal decision graph, alternate entries, operand recovery and value stack.

A final decision in a protected `for` body can have an uncovered false latch on 3.12 and 3.13. Its proof checks the concrete interruptible backward jumps, the `FOR_ITER` header, the final test and both latch edges. A missing conditional entry is allowed only on 3.13 in that final-test position. Nested bodies retain the enclosing latch while they recover their own decisions. Each such edge must be accounted as an implicit latch; the I2fix coverage and edge guards remain active.

An exception-table fragment ending at a non-raising internal edge is not a pending exit. The internal-gap proof excludes generator and coroutine code. It follows only NOPs, interruptible unconditional jumps from 3.12, and popping conditional jumps from 3.13 with exact raw stack effects. Every route must re-enter the identical protected transfer. An effect, handler restoration, different target/depth/`lasti`, cycle, dispatch boundary, uninterruptible jump, 32-instruction path limit, 64-visit limit or exhausted shared work budget declines the proof. Existing copy, acquisition and suppression proofs still establish the cleanup protocol.

This does not merge new finally effect graphs or factor handler return tails. K20 owns those shapes. Exceptional copy coverage remains checked by `python_proof.c`, and unrelated pending exits and ambiguous line-dependent shapes remain explicit fallbacks.

`tests/python/test_protected_flow.py` compiles original MIT fixtures under each of 3.10 to 3.13 at optimization levels 0, 1 and 2, checks every structured object with the unchanged strict comparator, and checks new snapshots. Hand-built exception-table gaps, changed restoration flags, redirected handlers and uninterruptible cleanup/loop edges must refuse. The C unit test independently probes transfer fields, alternate entries, cycles, release limits, excluded machinery and exhausted work. Inputs and outputs are never executed.
