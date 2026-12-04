# Legacy suspension and opaque child positions

CPython 3.6 to 3.9 starts generators, coroutines and async generators directly
in the body. Protocol recovery does not require the 3.10 `GEN_START` or the
3.11 `RETURN_GENERATOR` prologue for those releases. Delegation requires the
exact iterator/awaitable, None sentinel and `YIELD_FROM` sequence. Unclaimed
suspension, unsupported legacy handlers and cleanup protocols remain fallbacks.

Before 3.9, the compiler's assertion arm loads `AssertionError` with
`LOAD_GLOBAL`. An exact conditional assertion arm prints `assert`, including
inside functions where an explicit conditional raise has identical bytecode
at optimization level zero. This spelling is a deliberate ambiguity policy;
the bytecode cannot prove the original spelling or its behavior under a
different optimization setting.

In opaque 3.6 to 3.9 scopes, repeated named siblings retain code-object order.
An unprintable child reserves one code-child ordinal using an explicitly marked
syntactic placeholder. A placeholder receives no structured credit. Detached
bodies receive no credit for defaults, annotations, decorators, bases or other
creation-site facts owned by the opaque parent. The independent compile-only
oracle checks both lexical names and positions.

Comprehension argument `.0` is admitted only in a recognized comprehension
scope with the compiler's one-argument layout. It does not become an ordinary
Python parameter name, and recovering an expression still requires its owning
creation site and the complete comprehension protocol.
