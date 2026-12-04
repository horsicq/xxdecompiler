# Detached binding fixtures

Original MIT compile-only data. Neither these sources nor generated output may
be executed or imported. `test_bindings.py` compiles with the matching installed
CPython, invokes the native driver and uses the unchanged strict comparator.
Only independently verified children earn credit; every module in this fixture
set deliberately retains an opaque parent.

`legacy_reads` separates attribute arguments, keyword calls, expanded calls and
unrelated reads from actual enclosing binding requirements. `import_name` and
`import_from` exercise single unconditional imports without emitting them.
`import_docstring` reuses a leading docstring constant as a folded call anchor.
`super_binding` retains a class cell and an ordinary module binding.
`protected` exercises child-owned exception histories. Additional generated
negative probes cover conditional bindings, writes, deletion, star imports,
protected imports, docstring anchors, globals and nonlocals. Child mutations
must revoke verification; added opaque parent facts must earn no parent credit.

`compiled/{py310,py311,py312,py313}` and matching `expected` folders contain only
these new fixtures. Regenerate with the matching interpreter and
`test_bindings.py --driver <native source driver> --work <scratch>
--update-snapshots`. The normal gate never regenerates files.
