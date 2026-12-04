# Plain branch and loop fixtures

Original MIT sources are compiled as data by each configured CPython 3.10-3.13
interpreter. Neither inputs nor emitted outputs are executed or imported.
`test_branches.py` calls the unchanged strict comparator with `--unit-report`
and checks the four sets of presentation snapshots. Only this new fixture tree
is written by its explicit `--update-snapshots` option.

The positive cases cover Boolean chains, mixed conditions, None/identity/member
tests, calls with effects, forward joins containing terminal alternatives,
infinite-loop guards and final for-body tests. Named negative cases preserve
nested loop exits that cross an enclosing branch bound and, on 3.11, a
conditional value following an unfactored statement exit. Work, jump-target
and 32/63/64/65-test boundaries are compile-only gates too.
The for/else outer-break marker remains a named refusal. Compound continue
guards are additionally verified on 3.12/3.13; the authored 3.10/3.11 case
retains its explicit fallback. Generated loop properties check conjunction,
disjunction and the supported compound guards.
