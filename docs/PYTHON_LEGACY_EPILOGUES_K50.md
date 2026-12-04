# Python 3.6-3.9 protected epilogue ownership (K50)

The private `xxdecompiler_python_legacy_epilogues.c` adapter extends the existing
exception-block solver. It does not change public APIs or rewrite instructions.
The original damaged-code and whole-code admission remain mandatory for every
recovery path.

The adapter proves three compiler protocols:

* A final unbound bare clause makes its unmatched reraiser inaccessible. A
  release-local header walk follows only exception-match false edges, and the
  preceding exit must restore the exact dispatched saved-handler state. Foreign
  incoming edges prevent ownership. An exact final `LOAD_CONST None; RETURN_VALUE`
  may then be owned as the implicit compiler exit.
* A normal try exit can jump to an out-of-line else suite while every handler
  jumps over it to one common continuation. The proof checks restored state,
  jump kinds, all incoming/outgoing edges and protected coverage of that interval.
  The already owned dead reraiser is excluded when locating the bare suite exit.
* A typed handler whose final source statement is a terminal if/else can leave an
  inaccessible normal `POP_EXCEPT; JUMP_FORWARD` epilogue. Before 3.8 a return must
  carry the original saved-handler provenance. In 3.8/3.9 the exact preceding
  `ROT_FOUR; POP_EXCEPT; RETURN_VALUE` carries that provenance. A literal return
  instead uses `POP_EXCEPT; LOAD_CONST; RETURN_VALUE`. The normal try
  exit, next-header edge and absence of foreign entries must agree. The recovered
  tree retains a terminal if/else, because flattening its else would change the
  compiler's dead epilogue. The false edge must belong to that if and enter the
  actual following statement or its value expression.

Every loop/search spends the unit work budget. Header walks and expression
ownership walks are capped at 64 levels. No field or local `py_code` is added to
the recursive range-recovery frame.

The compile-only `test_k50_protected.py` gate uses original MIT fixtures and
hand-built mutations of headers, restores, dead epilogues, jump targets/kinds,
return permutations, implicit values and stack sizes. It recompiles source using
the matching interpreter and the unchanged strict comparator. Specimens and
outputs are never executed or imported.

The adapter deliberately refuses bound-handler cleanup, general pending
finally/with exits, protected break/continue and arbitrary dead user code when
those require additional proofs. Other releases pass through unchanged.
