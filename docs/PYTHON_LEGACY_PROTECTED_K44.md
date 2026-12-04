# Legacy protected suite proofs (K44)

The private `xxdecompiler_python_legacy_protected.c` adapter extends Python
3.6 through 3.9 recovery. It consumes validated original operations, the legacy
block-state and typed-stack solvers, and the complete shared-cleanup planner.
It never changes an opcode or removes an instruction before shared admission.
Children, detached definitions, retries and probes retain the damaged-input
and whole-code proofs.

## Accepted shapes

- Multiple plain or popping back edges of a 3.6/3.7 protected loop must have
  one identical header. Value-keeping tests and distinct headers refuse. The
  runtime block-state solver must still validate every edge and unwind.
- Threaded tests may use the existing legacy branch helpers inside a uniform
  protected suite. No exception boundary, setup, block pop, handler restore,
  finally selector or suspension marker may lie inside the interval. Each
  local probe is bounded to 4,096 operations and 64 exception entries.
  Pre-3.8 extended operations require a separate line-layout proof and refuse.
- An inaccessible unbound typed-handler POP_EXCEPT/jump is owned only by an
  exact clause header, its next-header edge, a live raise with saved-handler
  provenance and the same normal continuation as the try. Every incoming
  jump/setup is checked. A protected raise can own an exact POP_BLOCK/jump to
  its dispatch. Neither proof discards user payload.
- A shared finally/with/binding normal marker after a raise is owned only by
  the complete planner's exact body end, dispatch, marker roles and exceptional
  coverage. Python 3.6 binding cleanup restores its saved triple before the
  None marker. Python 3.8 uses BEGIN_FINALLY. Other pending selectors refuse.
- A dead latch after a live unmatched reraiser has to share the normal try
  exit's proven loop header. Only an exact terminal source position permits
  trimming threaded continues. A handler that skips the normal suffix to that
  same header can prove a try-else suite at the tail of a for loop. Foreign
  entries and effectful exception-name cleanup are excluded.
- A 3.8/3.9 handler return may discard one iterator only after an exact
  ROT_FOUR/POP_EXCEPT restore followed by ROT_TWO/POP_TOP/RETURN_VALUE. The
  ordinary flow has already proved all slot types and depths. The tail has no
  foreign entry or exception coverage, and the matching handler is unbound.
- Flat scalar tuples of at most 64 items on 3.7 need no erased compiler peak:
  AST folding precedes stack sizing. Pool order, representability and the
  original stack-size proof still apply. Nested containers refuse this proof.

The shared admission and strict comparator are unchanged. Public API, ABI,
console options, raw output and other bytecode families are unchanged.

## Verification

`tests/python/test_k44_protected.py` compiles original MIT specimens, decompiles
them and recompiles the output with the matching interpreter. It checks every
structured claim with `compare_code.py`. Its hand-built streams change cleanup
operations, marker operands, entry edges, jump kinds, header destinations,
return permutations, stack sizes and extended prefixes. Nothing from a
specimen or emitted source is executed or imported.

`tests/test_python_legacy_protected.c` checks local interval boundaries,
release guards, common headers, jump kinds, exhausted work and terminal-latch
ownership. Assertions remain enabled in release builds. The library registers
four matching-interpreter gates and one native gate through `k44.cmake`.

This adapter adds no field to `py_code` or `py_norm`, and no local code view to
the recursive range recovery. Job measurements and per-object preservation
ledgers are retained under `private_docs/evidence/python/K44` and `work/K44`.
