# Match statements and PEP 695 scopes

The structured backend implements bounded CPython 3.10-3.13 match protocols in
`xxdecompiler_python_match.c`. Literal, capture, wildcard, dotted value, sequence,
star capture, mapping, mapping rest, positional/keyword class, or and as patterns
use explicit pattern nodes. Case guards use ordinary expression recovery.
Conjunction guards preserve short circuit evaluation. Each failure path must
discard its own temporaries and retain the same subject for the next case.
The subject expression is printed once. Or alternatives merge corresponding
captures; 3.12 terminal suite copies merge only with identical instructions and
capture names. Compiler tracing NOPs and implicit return copies remain accounted.

The pattern VM has limits of 256 stack slots, failures, alternatives, cases and
children, a protocol depth of 48, and a print depth of 64. Its work and allocation
use the module budgets. Unknown operations, mismatched lengths, failure cleanup,
capture identities or guards produce a diagnostic fallback for the body.

`xxdecompiler_python_types.c` models 3.12 and 3.13 PEP 695 annotation scopes.
It emits type aliases, generic functions and generic classes, including bounds,
constraint tuples, type variable tuples and parameter specifications. Alias and
bound code objects remain lazy expression scopes. Generic wrappers, closure
names, reserved compiler bindings, type parameter tuples, class namespace loads,
generic bases and type intrinsics are checked before their machinery is removed.
The printer publishes the original annotation-scope children with their actual
parents; they do not become detached definitions. Defaults and decorators retain
their enclosing evaluation sites. The public C API and raw backend are unchanged.

Type parameter lists are limited to 256 distinct valid names. Type parameter
defaults introduced in 3.13 remain an explicit fallback. More complex guard graphs,
optimized wildcard-star extraction and unrecognised nested or protocols may also
fall back. Supported protected suites and generators now use the same region
recovery as match and generic definitions. The merged compile-only gate verifies
these combinations on 3.10-3.13 (generic definitions on 3.12-3.13). Unproven
cloned continuations and general cleanup remain explicit fallbacks. The generic class
namespace implementation currently covers the checked type parameter prologue
and `LOAD_FROM_DICT_OR_DEREF` shapes. Other annotation namespace protocols remain
conservative fallbacks.

The compile-only gate `test_match_types.py` compiles the independent inputs in
`tests/python/protocols/src`, invokes the C driver, recompiles the output with the
same release and compares every code object with the strict existing comparator.
Snapshots are separate under `protocols/expected/py310` through `py313`.
Malformed shapes and explicit work/pattern limits must refuse structured output.
No fixture or generated source is executed or imported. This tested feature slice
is not the M6 release support statement; exception groups and remaining release
work belong to J7b.
