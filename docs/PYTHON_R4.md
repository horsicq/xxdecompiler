# R4: negative coverage of K53 recovery proofs

`tests/python/test_r4.py` mutates compiler-produced K53 inputs and compares every
structured object with the unchanged strict comparator. It covers operands,
jump targets and polarities, raw return opcodes, local-load checks, constants
and names, flags, stack metadata, line tables, exception coverage and child
identity. The same shapes are compiled in children, detached functions, open
spans, protected suites and value-probe contexts. Inputs and outputs are never
executed. Input validation refusals receive no structured-source credit.

The audit guards facts that the original admission paths did not prove:

* A last decision operand spelled with `not` must not contain an explicit
  `UNARY_NOT` that compilation of the resulting decision would remove.
  The original input check also covers retries that choose another reducer.
* A copied expression-statement tail in 3.12/3.13 must retain `RETURN_CONST`.
  Matching raw `LOAD_CONST None; RETURN_VALUE` tails have another compiler
  history, even though normalization gives them the same canonical operations.
  The terminal-comparison proof also refuses a raw constant return in its true suite.
* A generated constant-history conditional must not depend on an unused scalar
  at the end of `co_consts` on 3.10/3.11: compilation trims that unused suffix.
  An earlier unused entry with a later retained entry remains admitted. The
  model includes implicit None tests and the reserved function docstring slot.
* On 3.12/3.13, the original control-flow graph must justify whether a fast-local
  load has an unbound check. The bounded binding analysis includes normal and
  exceptional paths and handles stores, deletes, checked loads and comprehension
  restores. Slots below 64 use graph-wide binding information; higher slots
  follow the compilers' conservative analysis within each block, including
  parameters. Cell objects used to create closures keep their separate protocol
  proof. Private views inherit the original decision.
* A 3.13 comparison consumed by a pop decision needs the compiler's Boolean
  flag. Pattern-length comparisons introduced by `GET_LEN` use the other
  spelling; the pattern proof still validates their operands and layout.
* A named handler's exceptional cleanup must retain outer unwind coverage of
  its initial None load, even though ordinary recovery stops at `POP_EXCEPT`
  and does not visit that cleanup through a normal edge.

`src/xxdecompiler_python_r4.c` contains the shared checks. The local analysis
uses 64-local slices, one bounded block worklist, an arena allocation and the
unit work budget. It runs on original code objects before recovery, so a private
view that removes exception entries cannot make an earlier refusal disappear.
The other K53 guards stay next to their admission points in `k53.c`.
Validated block-entry stack depths are retained from typed flow to distinguish
a pending call prefix from a statement suite. Typed flow also marks stores
that restore a possibly-unbound comprehension save; they do not prove a binding.

The test runner accepts `--driver` or `--console`. `--comparator-cli` exercises
the comparator's unchanged `--unit-report` parser in the matching interpreter.
`--observe` is for capturing pre-fix evidence only; registered CTest runs always
fail on an unverified structured object. Every run writes per-case results and
an interpreter-fingerprinted `summary.json`.
