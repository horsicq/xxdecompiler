# Protected handler spans and terminal else suites (K58)

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

`xxdecompiler_python_k58.c` extends protected recovery without changing a public
interface or rewriting an original instruction before admission.

Handler spans reuse the existing open-span transaction, ordinary region proofs,
exception ownership, component dominators and rollback. Each admitted handler
has a separate ordinary-edge reachability component. Cross-component edges mark
entries, protocol instructions stop a span, and a span inside a handler requires
an active owner, its own lasti unwind protection and the original stack floor.
Python 3.10 uses its validated block stack and saved exception triple instead.
Named 3.10 handlers retain their existing recovery. Generators and coroutines
remain excluded. The component cap is 253 handler roots; existing open-span
instruction, work, recursion, child and allocation caps remain in force.

The new path withholds checked local reads, explicit negations consumed by a
decision, comparison producers without the required Boolean flag, wrong raw
jump kinds and jumps into restoration or another join. These cases stay with
ordinary recovery. Bodies containing function creation or attribute attachment
also retain their established path until the separate signature review is merged.
Original-input checks also refuse the observed malformed
handler joins, own-unwind coverage of restoration, checked parameters without
clearing, and inconsistent function/nested/future flags. The flag check is cached on
`py_source`, including the creation-tree ancestors. Inlined comprehensions retain
the compiler's implicit lambda/generator scope. Unknown flag bits and disagreement
with the unit's future flags are refused. No field is added to `py_code`.
The runtime-only iterable-coroutine flag is also refused at this admission.

A non-final arm ending in a protected statement and an implicit None return can
hide a terminal source `else`. The proof checks a function body, exclusive and
uncovered return entry, the exact raw return pair and constant identity, and no
preceding marker. It removes that implicit exit and puts the already recovered
remaining statements in the else arm. The moved suite receives the original
return-tail checks recursively. A bounded scan withholds a moved suffix that
still contains None-return copies in an ordinary conditional tail. An explicit return spelling is insufficient on
3.11, where it changes NOP placement. Generators and ambiguous markers keep
their refusal. A manager body containing a return also keeps its refusal until
the R3 exit-marker proof is integrated. This terminal proof also withholds table
entries covering constant returns, restoration or their own unwind sequence.
It does not change the shared coverage rule reserved for K61. Python 3.14 has no
RETURN_CONST and does not enter this rule.

Equal normal and suppressed context-manager constant returns must have equal
raw return spelling. A raw LOAD_CONST/RETURN_VALUE pair cannot stand in for one
RETURN_CONST copy. The original effect, protocol and pending-exit checks remain
authoritative for every other property.

`tests/python/test_k58.py` compiles original fixtures at optimization levels
0, 1 and 2, compares every structured claim with the unchanged comparator and
checks new snapshots and one-fact refusals. The direct C test exercises bounds,
ownership, release differences, raw facts and work exhaustion. Neither inputs
nor outputs are executed or imported.

```text
python -I -B tests/python/test_k58.py --driver <source-driver> --work <scratch> --update-snapshots
```

Remaining coverage and the exact per-release measurements are recorded in
`reports/K58.md` and `private_docs/evidence/python/K58/`.
