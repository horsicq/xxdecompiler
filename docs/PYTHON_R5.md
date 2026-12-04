# K54 negative-proof review

R5 adds refusal checks without changing the public API, raw output, comparator,
snapshots or corpus baselines. The permanent compile-only gates are
`xxdecompiler_python_r5_proofs` and `xxdecompiler_python_r5_contexts`.

`xxdecompiler_python_review314.c` checks the original inputs at the shared
damaged-input admission, before detached recovery, open spans or private views
can credit a body. A function with free variables must receive closure
attribute 8 immediately after `MAKE_FUNCTION`. Checked reads of parameters below
slot 64 that are never cleared are refused. For ordinary code without nullable comprehension
restores, a bounded normal-edge binding fixed point also refuses checked reads
of definitely bound local slots below 64. Stores and successful checked reads
establish binding; deletion clears it; incoming edges intersect it. Above slot
63, a separate check rejects redundant checked reads after a binding in the
same block. Late duplicated joins that retain such a check are conservative
fallbacks. A checked high-slot parameter at entry remains supported. Protected
flow and saved locals keep their existing models.

The unit interface pass checks compiler flag bits, lexical `CO_NESTED` on named
scopes, and `CO_METHOD` against the original class creation site. Inlined
comprehensions can retain an implicit child's nested flag after its lexical
scope disappears, so this new nested check does not infer a flag for implicit
scopes. Generic parameter functions contribute nesting even though qualified
names omit them. Class lambdas and generator expressions carry `CO_METHOD`;
generic parameter scopes, type-alias helpers and compiler annotation helpers do not. Incompatible
flags refuse all unit claims because an opaque definition cannot reproduce
their interface.

Future annotation recovery now requires every constant after the proved format
constant to be referenced. A class annotation helper can be credited only after
its original whole-code graph and stack analysis succeeded. These checks cover
the previously accepted unused-string and inflated-stack counterexamples.

Inline lambdas now run binding admission before publication. A folded plain
attribute call that needs a detached anchor cannot be credited as an ordinary
method call. Verified detached lambdas keep their anchor spelling. A real import
in the printed module, including a protected import, is preserved only when its
original symbol and validated import statement both match the receiver. This
keeps the existing `rlcompleter.py` lambda verified. Ordinary implicit scopes
also receive the nested-flag check; inlined-comprehension histories remain with
their existing proofs.

Every refusal names the original shape. New loops and allocations use the
existing work budget and arena. Binding analysis is capped at 32,768 operations
and the existing graph block cap. The future annotation constant map is capped
at 32,768 entries. There are no new `py_code` fields or `recover_range` locals.

The test matrices compile and mutate MIT fixtures and their own contextual
sources. They retain the 3.14 locals-plus argument bits and marshal reference
identity. The contextual mutations use the project's marshal walker to replace
only one member, preserving other references to a shared empty table. Inputs,
generated output and stdlib data are never executed or imported. Every accepted
structured claim must pass the unchanged strict comparator with a unit report.

The lane report `reports/R5.md` contains the complete proof inventory, commands,
case ledgers, coverage audit and shared edit list.
