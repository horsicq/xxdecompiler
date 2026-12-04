# I7r review integration

I7r composes the R1 through R5 refusal proofs with I7's integrated recovery.
It adds no public API, recovery syntax or release admission.

- R1 checks the original `JUMP_FORWARD` spelling at protected legacy
  conditional-arm exits and normal try exits. I7's K50 and K52 exception
  dispatch remains combined.
- R2 contributes compile-only metadata, operand, edge, child and context
  tests. Both supplied R2 runners are registered for CPython 3.6 through 3.9.
  The previously unregistered runner exposed additional nesting-flag,
  negative-zero, raise-epilogue and loop-jump counterexamples. An isolated
  original-input adapter refuses those histories. The legacy chain helper
  also recognizes the compiler's terminal for-suite chain joining its owned
  latch. A direct jump to that latch remains a distinct refusal.
- R3 checks protected-tail marker ownership and incoming-jump counts,
  manager return markers and cold resume blocks, and nested handler unwind
  ancestry. Its original K52 unit counterexample now requires refusal.
- R4 retains original block-entry stack depths and nullable comprehension
  restores. Its original-code checks establish local-load spelling,
  comparison conversion flags, cleanup coverage and copied-tail provenance
  before private recovery views. Scalar-history completion checks the
  retained suffix of the constant table.
- R5 checks original 3.14 class-helper graph success, closure attribute 8,
  future-helper constant references, compiler flag interfaces, checked local
  reads and inline-lambda publication. Existing generic, annotation and
  detached-import proofs retain their own responsibilities.

The new graph facts are private arena-backed state. They add no automatic
storage to `recover_range`. Original instructions, shared input admission,
transaction rollback, work limits, the strict comparator and coverage
baselines remain required.

Verification uses matching compilers only. Inputs and generated output are
never executed or imported as programs. Registered R1 through R5 tests check
every structured claim. The integration audit additionally checks each
demonstrated review mismatch for a refusal and compares every I7 verified
object and complete module by input identity. See `reports/I7r.md` in the
integration lane for measured counts, exact commands and limitations.

Unsupported lexical flags can make even an opaque source wrapper's metadata
unrepresentable. The supplemental R2 runner follows R5's flag-test contract:
an explicit refusal of every object, with zero structured or failed objects,
is a refusal rather than a structured comparison. Output must still compile,
every fallback must have a reason, and the comparator must credit no object.
Its complete compiler controls and all structured equality checks stay required.
