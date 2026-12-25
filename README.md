# xxdecompiler

A C11 library and `xxdecompile` CLI for converting supported bytecode to source
and native instructions to pseudo-C. It produces functions and methods
without executing the input.

CPython 3.14 recovery includes module deferred-annotation markers, retained
integer-fold operands, folded display member order, local-read line boundaries,
and distinct context-manager loop latches with an implicit edge or an explicit
`continue`. A single top-tested manager loop retains its condition entry.
These paths use the shared damaged-input and whole-code admission proofs.
Conditional class annotations and more complex layouts remain explicit fallbacks.

Build with CMake 3.20 or later. See the [public API](include/xxdecompiler/),
or run `xxdecompile --families`. Mode-based two-stage decompilation is provided
by `xxdecompiler_decompile_to_il` and `xxdecompiler_il_to_source`.
License: [MIT](LICENSE).

Python module units add copied memory input, versioned SOURCE/RAW/DIS results,
CPython 3.10-3.13 structured source, bounded exception and comprehension
recovery, explicit fallback modules and per-code-object outcomes.
The legacy method API remains compatible.
`xxdecompiler_decompile_python_code` selects one Python code object as source
or a marked fallback. Detached children can retain structured bodies inside an
opaque parent, with unknown creation-site facts stated in comments.

Python container and presentation APIs are declared in
[`xxdecompiler_python.h`](include/xxdecompiler/xxdecompiler_python.h).
They add copied bare marshal input, archive members as module units,
versioned literal/line presentation and bounded directory inventory.
The additional 3.6-3.9 and 3.14 adapters have explicit protocol boundaries and
a **not checked** verification status.

CPython 2.7 recovery covers:

- straight-line source, branches, short-circuits, loops and inline list comprehensions;
- exception, finally and manager protocols;
- functions, classes, closures, tuple parameters, generators and scoped comprehensions.

Unsupported bodies remain explicit fallbacks.

CPython 3.6 to 3.9 recovery covers compiler history outside protected code
(inaccessible jumps, 3.6 scalar constant folding, threaded tests, constant-test loops).

CPython 3.10-3.13 recovery covers:

- implicit exit copies, chain/while/raise-tail shapes and nested-loop returns;
- copied-tail table-order retries, negated decision operands, assertion chains, future-annotation text and loop/arm proofs;
- compound-while joins, loop-exit conditional values, negated last decision terms, terminal chained comparisons, copied expression tails and the 3.10-3.14 with/handler/try-else table-order models;
- protected-suite exits behind the exception-table range, with suites ending in a try or always returning, and finally suites around nested tries.

CPython 3.14 recovery adds proven ordinary top-tested loops and detached
compiler binding contexts, with uncredited placeholders that preserve
code-child positions in opaque scopes. It also covers annotation signatures,
ordinary decision and loop proofs, borrowed-load line plans and detached call
contexts.
