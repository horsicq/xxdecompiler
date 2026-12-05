# K63 unreachable-epilogue fixtures

These original MIT sources end a suite with a statement that cannot fall through (`raise`, `return`,
or an `if/else` of them) inside each enclosing construct the provenance model covers. The 3.6-3.9
compilers leave the suite epilogue behind such a statement as inaccessible instructions. Every
fixture defines one function `f`; the checked-in `expected/py36` through `expected/py39` files are
the native-driver presentations and each must compile and compare strictly with its source.

Run the registered `xxdecompiler_python_k63_provenance_36` through `_39` CTest gates. To write only
this family's snapshots, run the matching interpreter with:

```text
python -I -B tests/python/test_k63_provenance.py --driver <source API driver> --work <scratch directory> --update-snapshots
```

The runner compiles sources, edits code objects as data and recompiles recovered source. It never
executes a fixture or an output. For every inaccessible instruction of `f` it builds one code object
per checked fact:

| Edit | Fact |
|---|---|
| `opcode` | another opcode of the epilogue vocabulary, or the other unconditional jump spelling |
| `nop` | the instruction replaced by `NOP` |
| `target-next`, `target-previous` | a jump target moved by one instruction |
| `operand` | another constant, local or call arity |
| `line` | a line-table marker on the instruction |
| `repeated` | one more copy of the instruction |
| `missing` | the instruction left out |
| `prefix-not-minimal` | an `EXTENDED_ARG 0` prefix in front of the first inaccessible instruction |
| `stack-high`, `unused-constant` | code-object facts older checks own |

Every edit must leave `f` a named fallback, and no structured object of the unit may compare as a
mismatch. Three edits may instead keep a structured `f` when it compares exactly: `missing` can
describe a different valid program, and the comparator does not read line tables or jump prefixes.
An eight-operation budget must fail with the existing resource-limit status.

`releases.json` lists the releases a fixture is a control for when that is not all four; an empty
list keeps the source as documentation of a shape another proof still refuses.

| Source basename | Construct and terminal |
|---|---|
| `handler_raise` | `raise` ends an unbound handler |
| `handler_bound_raise` | `raise` ends a handler with `as name` (3.6-3.8) |
| `handler_branch_raise` | `if/else` of two raises ends a handler |
| `terminal_chain` | two handlers that leave; the first with a statement in front |
| `terminal_exit` | every path leaves: the compiler exit behind the handler chain |
| `bare_reraise` | bare `raise` ends a bare handler |
| `body_raise` | `raise` ends the `try` body |
| `body_branch_raise` | `raise` ends an `if` body that has an `else`, inside a `try` body |
| `with_raise`, `with_bound_raise` | `raise` ends a `with` body |
| `loop_handler_raise` | a raising handler inside a `for` body |
| `branch_join` | unprotected `if` body ends with `raise`, `else` follows |
| `branch_returns` | `if/else` of two returns behind a protected statement |
| `loop_branch_raise` | `raise` ends an `if` body at the tail of a `for` body: the threaded jump |
| `bare_tail`, `handler_chain_raise` | documentation only (see `releases.json`) |
