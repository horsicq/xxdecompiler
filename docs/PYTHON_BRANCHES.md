# Bounded plain branch and loop recovery

The private `xxdecompiler_python_branches.c` hooks add four normal-flow proofs.
They do not change public API, raw output, exception or cleanup recovery.

* A contiguous, single-entry decision graph with two exits is reduced by
  matching adjacent tests with a shared successor. Each operand is recovered
  once. Reduction creates only `and`/`or` trees and exact None predicates;
  identity and membership operands are never inverted to force a match.
* Forward branch joins may have return/raise alternatives. A bounded walk
  accepts only the requested join or those genuine terminals. Backedges still
  need a loop contract.
* An infinite-loop truth edge can skip a linear return, raise or proven break
  arm. Its exit must remain inside the enclosing recovery bound. A nested loop
  exit that skips an enclosing alternative is deliberately refused.
* A final for-body test can reach the loop header directly, or through the
  compiler's modern false latch. The body and both latch edges belong to one
  positive source if. Before 3.12 a separate false latch retains its explicit
  continue spelling.

A compound negative continue guard with a shared modern false latch retains
one negated Boolean test and an explicit continue. A post-latch NOP after a
for/else suite that continues the outer infinite loop has no proven outer
break marker yet, so that entire code object is refused with a specific reason.

Decision reduction is capped at 64 atomic tests, 127 expression nodes and the
existing arena, work, recovery and printer limits. CFG walks use the existing
512-block cap. Only pure expression instruction ranges enter the reduction;
third exits, side entries and exception-protected compositions are refused.
Already supported nested-if spellings are retained. The final accounting pass
still requires every reachable instruction to have an owner or machinery claim.

New refusals identify forward joins, backward conditional edges, loop latches,
value merges or unresolved jump destinations. Matching-compiler bytecode
comparison remains the verification authority. Chained comparison conditions,
general Boolean while tests and additional cleanup/generator compositions are
outside this extension unless existing recovery already proves them.
