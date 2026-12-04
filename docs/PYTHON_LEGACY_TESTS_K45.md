# Legacy unprotected tests, K45

These proofs apply only to CPython 3.6 through 3.9 bodies without exception regions or generator protocols.
They preserve the original instructions and run after shared damaged-input and source admission. All operand
recovery uses the ordinary bounded stack interpreter. Counts, scans and recursion use the existing work and
arena limits. There is no public API change.

`xxdecompiler_python_legacy_tests.c` lifts the jump-context comparison chain emitted by 3.7 through 3.9.
Each intermediate comparison must leave exactly its right operand below its result. Each intermediate false edge must
reach the same `POP_TOP`; the final comparison leaves no saved operand. The final test, true jump, cleanup
and cleanup jump must describe exactly two continuations. No other edge may enter the operand or cleanup
instructions. A threaded loop-tail exit is redirected only through the existing equal-latch proof. The
recovered comparison chain evaluates each middle operand once and feeds the existing branch/loop recovery.
The older 3.6 value-preserving chain protocol keeps its established recovery.

Conjunctive top-tested loops require the same false continuation for each test and a latch to the first
operand of the entire test. Alternate entries into operands are refused. The loop body starts after all
tests. A nested while header is kept out of the outer for-loop filter reducer. When its false edges bypass
an unreachable outer latch, the placement pass accepts that boundary only at the enclosing suite's tail,
after the inner while's owned latch, with the same continuation. A changed dead-latch destination refuses.

Plain cleanup/latch jumps must have both the canonical and raw `JUMP_FORWARD` or `JUMP_ABSOLUTE` kind.
An absolute jump must go backward or to itself; a forward absolute alias lacks compiler provenance.
`CONTINUE_LOOP` cannot stand in for one: it has a block-unwind protocol, and the 3.6/3.7 compiler only emits
it for protected transfers. Every unprotected occurrence is refused, including one at the end of the code.

On 3.6 and 3.7, a single `SETUP_LOOP` before the first operand also constrains placement: a latch that skips
that operand cannot be spelled by moving it outside a nested while. That hand-built stream is refused.

The existing forward conditional-value decision reducer now also admits these releases. It retains
shared pop-test admission, two forward exits, no outside operand entry, expression-only arms with
a forward join, a reducible Boolean decision and exactly one value per operand. Terminal-copy contraction
and the modern release-specific value protocols keep their existing release guards.

New compound and value tests also require operand context provenance. Literal and fully folded tests,
`__debug__`, conditional expressions and in-place operations are refused. On 3.7 and later, a value-context
Boolean, comparison chain or unary `not` cannot replace the compiler's jump-context protocol. These checks
are bounded and recursive for folded expressions; unsupported contexts retain a named fallback.
The final unprotected-code proof also scans actual variable accesses and refuses `__debug__`, which CPython
compiles as a constant even inside calls or comparisons. The shared parameter proof checks legacy formal
parameters too, including fallback definitions. Attribute names are not affected by this rule.

Every new test/latch history marks the first normalized instruction with private bit `0x100000`.
The post-recovery physical-line proof checks statement boundaries even when the input line table was forged.
A printed statement that would introduce an address delta 255 and change the scope's peephole history keeps
a named fallback. A marker set by an unsuccessful value probe is restored. Latch placement can introduce
the marker after the ordinary line proof, so that path validates the final statement tree before publication.
This changes no `py_code` field or recursive frame. Splitting such expressions over physical source lines
remains future work.

`tests/python/test_k45_legacy.py` compiles original sources, requires complete strict comparison, checks new
snapshots, and tests hand-built cleanup, destination, permutation, stack-size, block-placement and value-entry
counterexamples. Legal no-op test and post-3.7 nested-loop variants must verify if recovered. Nothing in this
gate executes specimen or recovered code.
