# Comprehension and generator tail recovery

K21 extends the installed CPython 3.10 to 3.13 rows. It changes no public API.

Comprehension scanning recognizes closed forward value joins before asking the
ordinary expression reducer to prove the value, stack identities and effects.
OR filters require forward success edges to one body entry and a rejection edge
to the current loop header. The helper charges its scans to the existing work
budget. Arbitrary jumps and mixed filter exits remain refusals.

Child comprehension recovery works on a private copy of the code recovery state.
The copy is committed only after the complete protocol succeeds. A failed attempt
cannot leave the child marked as recursively recovering.

Ordinary class closure reads support LOAD_CLASSDEREF and the adjacent LOAD_LOCALS,
LOAD_FROM_DICT_OR_DEREF pair. The namespace marker is distinct from a source
value, and the closure slot must be a validated free variable. PEP 695 class
machinery retains its existing handler. Generic methods in ordinary classes need
additional class-dictionary protocol recovery.

For one synchronous generator-expression loop with one filter, a shared rejection
latch has an unambiguous multiline spelling. The printer retains that spelling.
Nested loops and multiple filters with shared latches retain a named refusal;
they require independent line provenance for each clause.

The constant-usage proof produced during first-use ordering is also the proof
that the constant pool contains no unused slots. Reusing it avoids a second
instruction-by-constant scan. The module-wide work cap and caller-supplied limits
remain hard caps. Recovery never replenishes an exhausted explicit budget.

Pending-expression NOPs, dead metadata and ambiguous cleanup exits are not
silently removed. Compile-only fixtures and matching-interpreter strict comparisons
remain the correctness gate. Fixture and emitted code are never executed.
