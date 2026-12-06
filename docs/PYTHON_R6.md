# R6: facts the wave-8 Python 3.6-3.9 proofs relied on

Sources: `src/xxdecompiler_python_r6.c/.h` and small hooks. Tests: `tests/python/test_r6_wave8.py`,
`tests/python/r6/edits.py` (one-fact edit generator, extends `k66/blockedit.py`), cases in
`tests/python/r6/cases.json`, seeds in `tests/python/r6/src` plus the K63, K64 and K65 fixtures.

Every check reads original input facts, refuses a structured claim with a named reason and adds no
recovery. All are limited to CPython 3.6-3.9 code objects.

| Check | Where | Fact |
|---|---|---|
| `py_r6_multi_dead_jumps` | after the K40 suite-placement proof (`py_legacy_terminal_history`) | An inaccessible forward `JUMP_FORWARD` is not one the peephole pass would have threaded; an inaccessible forward `JUMP_ABSOLUTE` has a threading witness (a later unconditional jump to the same target). K40 checked only that the boundary jump survives. |
| `py_r6_bare_reraiser` | legacy try-region parse (`prepare_legacy`) | 3.8/3.9: a bare last handler that ends at the label the normal try exit names is closed by `END_FINALLY` (3.8) or `RERAISE` (3.9) in front of that label, kept by the peephole pass even behind a return. |
| `py_r6_comp_tables` | `py_comprehension_child`, beside K65's pool proof | Comprehension child: `co_varnames` (after `.0`) and `co_names` slots are allocated at first use, in bytecode order, all used; 3.7-3.9 constants follow first use too; every free variable is used; cell and free names are sorted. |
| `py_legacy_comp65_fold_operand` | K65's pool proof | 3.6 tolerates an unloaded constant slot only as the operand of a fold: of a rebuilt fold36 history, or of a later negation, inversion or tuple holding it. |
| `py_legacy_proof_comp_not` | `py_comprehension_child` | 3.6: the element and filters of a comprehension child get the jump-level `not` check that `py_legacy_finish` applies to other bodies. |
| `py_r6_name_spelling` | `py_recover`, last admission | Function bodies never use `*_NAME`. Module/class bodies: a name declared global by a global store/delete is never spelled `*_NAME`; an undeclared global read is only the `AssertionError` of `assert`. |
| `py_r6_constant_test` | `py_recover` | `if <constant>:` compiles without a test; such a recovered statement is refused. |
| `py_r6_scope_facts` | `py_recover` | `CO_NESTED` matches the enclosing scopes; a parameter kept in a cell is never accessed through its fast slot; a `*_GLOBAL` access never names a local, cell or free variable of a function. |
| two-value store | `recover_range`, store case | 3.6-3.9 always rotate a two-value assignment with `ROT_TWO`. |

Bounds: tables above 4,096 entries are refused, nesting 64, every scan charged to `s->work`.
`py_code` and `recover_range` locals are unchanged.
