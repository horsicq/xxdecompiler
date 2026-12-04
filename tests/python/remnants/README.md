# Compiler-history and exit-provenance regressions

All sources in `src` are original MIT fixtures. `test_remnants.py` compiles them
as data, invokes the native source driver, and checks every code object with the
unchanged strict unit comparator. It never imports or executes an input or its
decompiled output.

The 14 modules cover handler continue/break/return, nested restoration, terminal
try/else, a managed lookup with sequential handlers, bare terminal branches,
generator and cleanup latches, mixed short-circuit predicates, folded literal
slots, raising from None, terminal constant-pool history, and sibling exception
table ordering. All 33 objects must verify on each installed CPython 3.10-3.13.

`expected/py310` through `expected/py313` contain new source snapshots and exact
outcome lists. Existing campaign snapshots and baselines remain unchanged.
CTest names are `xxdecompiler_python_remnants_310` through `_313`. Invoke the
matching interpreter with `-I -B`, passing `--driver` and a writable `--work`.
`--update-snapshots` updates only this new fixture family.

The gate also checks a tiny work budget, missing exception restoration, omitted
cleanup ownership, and a source mutation rejected by strict comparison. A
context manager whose suppression path needs `LOAD_FAST_CHECK` while its normal
path uses `LOAD_FAST` still needs a separate local-initialization proof; the
managed lookup fixture initializes its result slots before acquisition.
