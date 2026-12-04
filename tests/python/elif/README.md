# Elif and creation-site fixtures

Original MIT sources, compiled only by the matching CPython 3.10 through 3.13
interpreter in `test_elif_selection.py`. They are never imported or executed.
Expected files are generated with that test's `--update-snapshots` option.

`module`, `function_class`, `loops`, `protected` and `match_cases` cover suite
contexts. The inherited scope checker still refuses class statement regions;
the native printer unit test supplies an already-recovered class tree directly.
`comments` keeps fallback comments within the inner if body, while
`comments_owned` retains an else suite containing both a fallback definition
and a following if. `selection`, `selection_repeated`, `selection_bindings`
and `detached` cover real versus unknown creation facts, decorators,
annotations, bases, closures, class/private scope, compiler binding context,
lambdas, implicit generator iterator parameters and opaque ancestors.
