# K56 protected exit fixtures

These original MIT sources cover terminal try-else returns, dead for latches after a break outside exception suites, and dead if-else joins after a raise. The checked-in `expected/py36` through `expected/py39` files are native-driver presentations. Each must compile and compare strictly with its matching source code object.

Run the registered `xxdecompiler_python_k56_protected_36` through `_39` CTest gates. To generate only this family's snapshots, run its matching interpreter with:

```text
python -I -B tests/python/test_k56_protected.py --driver <source API driver> --work <scratch directory> --update-snapshots
```

The runner compiles sources, mutates code objects as data, and recompiles recovered source. It never executes a fixture or output. One-fact edits preserve all other code-object metadata, including line tables. Successful controls also run the separate `compare_code.py --unit-report --json` CLI.

| Source basename | Proof exercised |
|---|---|
| `terminal_else` | Literal handler return and value-returning else |
| `terminal_else_bool` | Boolean return expression in the else |
| `terminal_else_multi` | Multiple typed clauses and the value-return restore permutation |
| `terminal_else_argument` | Conditional call argument and its exact arm-exit jump kind |
| `loop_break` | Iterator discard, break, and dead latch |
| `loop_break_call` | Effectful break condition |
| `loop_break_argument` | Conditional value inside a loop's protected body |
| `protected_raise_else` | Dead raise-arm join inside the protected body |
| `handler_raise_else` | Dead raise-arm join in a saved-handler context |
| `outside_raise_else` | An ordinary raise-arm join in a code object that also owns protected code |
| `handler_raise_both` | A dead arm join and the following dead normal handler restore |
| `cell_spelling` | Captured parameter with overlapping fast and cell slot indices |

Generated controls test 63 and 64 typed headers and a raise suite exceeding 4,096 operations. The 64-header and oversized-suite controls intentionally remain named fallbacks. An eight-operation budget must fail with the existing resource-limit status. Snapshot updates never excuse a comparator mismatch or a rejected structured object.

The four gates cover 102, 102, 105 and 105 cases respectively. Together they check 48 new snapshots, 52 successful compiler controls (including the header boundary), 350 one-fact refusals, eight compiler boundary refusals and four resource refusals. Namespace-load spelling, the optimized flag, and cell load/store aliases are included for the relevant fixtures. All 52 successful controls also pass the comparator CLI.
