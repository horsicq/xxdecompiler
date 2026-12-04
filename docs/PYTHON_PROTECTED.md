# Protected control-flow recovery

K16 extends the existing private exception and cleanup contracts. Public API,
raw output and the strict compile-only comparator are unchanged.

* A CPython 3.10 handler island can precede a success-only `else` suite. The
  normal edge enters that suite, and every nonterminal restored handler must
  bypass it to one common enclosing continuation. Terminal handlers retain
  their own exits. The existing handler cleanup validation remains mandatory.
* A branching finally graph can end at a common ordinary continuation instead
  of an implicit None return. Every exceptional-copy operation must match a
  normal-copy operation, including operands, flags, branch polarity and effect
  order. All normal cleanup instructions must be accounted for. The following
  statement remains outside the finally suite. Legacy jumps over the handler
  island retain their separate machinery claim.
* This additional single-exit graph proof refuses earlier normal exits,
  unprotected effects between protected-body fragments, and suspension state.
  Class suites also retain their established publication and private-name
  context proofs. A refusal leaves the established pending-exit templates available; it does
  not invalidate a previously proven cleanup protocol.
* In 3.12 and 3.13 a conditional and backward jump inside a manager can lie in
  a one- or two-instruction exception-table gap. Matching surrounding entries,
  manager target and stack depth, together with a proven natural for loop,
  carry this candidate to region recovery. Publication still requires implicit
  latch ownership. A source continue cannot silently receive that ownership.

The existing graph cap of 4,096 cleanup operations, 512 CFG blocks, recursion
limits, arena limits and shared work budget remain active. New scans consume
that budget and stop on exhaustion. No function or module names select a proof.

The supported slice is deliberately bounded. Distinct or copied terminal
continuations, early pending return/break/continue copies, nested handler
restoration and suspended cleanup need their own proofs. Existing proofs for
those protocols remain in use. In particular CPython 3.12 may duplicate the
statement following a finally into two normal exits, while 3.13 shares it.
Only the common-continuation slice is added here.

`tests/python/test_protected.py` compiles the original MIT sources in
`protected/src` with each installed interpreter and compares every structured
object. It never imports or executes specimens or emitted programs. The new
snapshots are presentation checks, with explicit partial outcomes for the
remaining boundaries. `protected/compat.json` selects additive replacements
for existing presentation tests only after checking both old and new hashes.
The paired proofs are retained under `private_docs/evidence/python/K16`.
