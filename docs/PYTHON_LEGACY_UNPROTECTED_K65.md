# K65: 3.6-3.9 unprotected recovery, round 5

All new logic lives in `src/xxdecompiler_python_legacy_comp65.c` (header
`xxdecompiler_python_legacy_comp65.h`). Shared files only receive one-line
hooks. Every rule is limited to CPython 3.6-3.9 code objects (`legacy()`);
other releases, the raw output and the public API are unchanged.

## Opaque-parent comprehensions

The independent pass recovers every code object as an ordinary function first.
A list, set or dict comprehension body is no function body, so that attempt
ends with a region reason (`for-body latch/exit`). When the comprehension's
parent stays opaque, `py_legacy_comp65_prepare` (called at the end of K57's
`py_legacy_creation_prepare`) discards that failed attempt and runs the
ordinary comprehension proof (`py_comprehension_child`, which performs shared
admission through `py_input_proof`) with an explicit `()` opaque iterable,
exactly like the existing 3.10/3.11 path. It requires:

- a 3.6-3.9 `<listcomp>`/`<setcomp>`/`<dictcomp>` with one `.0` argument, no
  exception regions, no damaged/proof refusal, and no generator, coroutine,
  varargs or varkeywords flag;
- a previous reason that is empty or a region reason (`control-flow region is
  not a recovered branch/loop shape: ...` or `stack/creation-site shape ...`);
  admission, interface and history refusals are never replaced;
- K57's raw creation-site proof (one physical code load, adjacent qualified
  name, `MAKE_FUNCTION`, closure tuple in compiler order, no alternate entry)
  and qualified-name proofs for the child and its parent;
- a `MAKE_FUNCTION` payload of the closure bit only, set exactly when the
  child has free variables (an implicit scope has no defaults, keyword
  defaults or annotations).

Nested comprehensions are recovered inline by their enclosing comprehension, as
under a structured parent: the failed function attempts of the nested chain
(comprehension scopes only, at most 64) are set aside, their discarded
creation count is cleared, and every one is restored if the outer proof
declines or a nested scope is not claimed.

## Shared fixes found on the way

- Qualified names: CPython adds `.<locals>` only below a function or lambda,
  not below a comprehension or generator-expression scope.
  `py_legacy_comp65_separator` is used by `py_release_qualname` and the legacy
  site qualname. Before, every nested comprehension in 3.6-3.9 was refused.
- Detached attribute calls: a 3.6 attribute call (no `LOAD_METHOD` exists)
  and a 3.7-3.9 keyword or expanded attribute call spell `LOAD_ATTR`
  independently of enclosing import facts (`py_legacy_comp65_attribute_call`,
  hook in `call_context`).
- Comprehension constant pools: every constant slot of a 3.6-3.9 comprehension
  child must be loaded by its recovered body (`py_legacy_comp65_pool`, hook at
  the end of `py_comprehension_child`). I8 accepted a hand-built unused slot
  under a structured parent and produced a mismatch (3.6-3.10).
- Constant expression statements: 3.6-3.9 drop them during code generation.
  The printer now refuses a constant `PS_EXPR` other than a proven
  module/class docstring (`py_legacy_comp65_expression`). I8 printed a
  hand-built `LOAD_CONST; POP_TOP` plainly and produced a mismatch.

## Three-value rotation

3.6-3.9 rewrite `BUILD_TUPLE 3; UNPACK_SEQUENCE 3` (3.6 also `BUILD_LIST`)
into `ROT_THREE; ROT_TWO`. `py_legacy_comp65_rotation` (hook in
`py_release_expr`) starts the existing parallel-assignment snapshot
(`py_shape_parallel_start`) when the stack holds exactly the three values, the
next operation is a raw `ROT_TWO` (normalized `SWAP 2`) with no incoming jump,
and stores follow. It refuses:

- three constants (the display folds into one constant before the rewrite);
- stores whose first-use `co_names`/`co_varnames` slots are not newer than
  every slot used before (`slot_order`); the same check and the constant rule
  now also guard the existing two-value `ROT_TWO` path (hook in the `SWAP`
  case of `recover_range`), where I8 accepted a swapped store order;
- on 3.6/3.7 only, bodies with a conditional jump whose target needs a wider
  `EXTENDED_ARG` than its own offset: the peephole pass cannot widen a
  retargeted boolean-operator jump there, and the shared nested `and`/`or`
  condition spelling is unproven for such layouts (found on
  `difflib.SequenceMatcher.find_longest_match`).

## Protected docstrings

`py_legacy_handler_statements` refused every constant expression statement of
an extended protected body, including the module or class docstring. The
docstring is exempt when it is the first statement, a string constant, and
the code's first raw `LOAD_CONST; STORE_NAME __doc__` pair stores exactly that
constant (`py_legacy_comp65_docstring`).

## Bounds

Scans are charged to `s->work`; table scans are capped at 4,096 slots,
nested chains at 64 scopes and ancestry at 64. No field was added to
`py_code`, and `recover_range` received only a call (no new local).

## Tests

`tests/python/test_k65_legacy.py` (registered by `k65.cmake` for each legacy
compiler) compiles four original fixtures (`k65/sources`) with snapshots per
release and 26 hand-built controls and one-fact refusals: wrong or
`.<locals>` qualified names, defaults flag, short closure tuple and alternate
entry at the creation site; extra stack, unused constant, renamed `.0` and
generator flag on the child; a `.<locals>` nested comprehension qualname;
`ROT_TWO` replaced by `NOP` or `ROT_THREE`, swapped stores (three and two
values), constants-only rotations, the 3.6/3.7 widening layout; a protected
constant statement, a non-string `__doc__` store and a plain constant
statement. Each emitted structured object is checked by the unchanged strict
comparator.
