# K74 loop exits through protected blocks (CPython 3.6 and 3.7)

Fourteen original MIT sources (eleven in the first version, three added after review). Each defines one function `f` with a `for` or
`while` loop whose `break`, `continue` or `return` leaves a `try` body, an
`except` handler, a `with` body or the body of a `try/finally`:

| Source | Exit | Blocks the interpreter unwinds |
|---|---|---|
| `continue_body.py`, `break_body.py` | `CONTINUE_LOOP`, `BREAK_LOOP` | `SETUP_EXCEPT` block |
| `continue_handler.py`, `break_handler.py` | same | except-handler block (saved exception) |
| `while_exits.py` | both, and a `return` that ends the body | `SETUP_EXCEPT` block; the body's `POP_BLOCK` is deleted |
| `nested_blocks.py` | both | two `SETUP_EXCEPT` blocks; a handler block inside a `SETUP_EXCEPT` block |
| `break_with.py`, `continue_with.py` | both | `SETUP_WITH` block (pending exit runs the manager exit) |
| `continue_finally.py`, `break_finally.py` | both | `SETUP_FINALLY` block (pending exit runs the finally suite) |
| `return_body.py` | `continue`, `return`, `break` in a handler | `SETUP_EXCEPT` body without `POP_BLOCK` |

`test_k74.py` compiles the sources with the matching interpreter, requires a
complete recovery that the unchanged strict comparator verifies, and checks the
twenty-eight snapshots under `expected/py36` and `expected/py37`. Nothing in this
directory is imported or executed.

The mutation bank changes one fact of `f` at a time: a block instruction is
erased, a setup kind is changed, a jump target moves by one instruction, an
exit loses its unwind (`CONTINUE_LOOP` as `JUMP_ABSOLUTE`, `BREAK_LOOP` as a
jump to the loop exit or to the loop's `POP_BLOCK`), a `CONTINUE_LOOP` names
`SETUP_LOOP` or another loop, the plain latch becomes `CONTINUE_LOOP`, one
`POP_BLOCK` or `POP_EXCEPT` is inserted in front of an exit, the return in
front of a handler becomes another instruction, one saved-exception `POP_TOP`
is erased, the match operand, `co_stacksize`, a code flag or the constant
table changes. Edits marked as required must be refused. Every other edit is
either refused or must verify strictly: exchanging `BREAK_LOOP` and
`CONTINUE_LOOP` is such an edit, because the result is the compiler's output
for the other statement. An eight-unit work budget must end in the existing
resource-limit diagnostic.

Added after the review of the first version:

- `shared_handlers.py`, `shared_return.py` (a `with` next to the loop, so K66 walks handlers locally) and
  `threaded_arms.py` (nested `if/else` whose arm exit the peephole pass threads) are three more controls.
- Required refusals: `POP_BLOCK` inserted in front of the `return` that ends a protected body, `POP_EXCEPT`
  moved in front of the statement's `POP_TOP`, a threaded arm exit put back on the unconditional jump it was
  threaded through.
- `refused/bound_handler.py` and `refused/break_in_finally.py` are shapes the replay does not cover; `f` must
  stay a fallback.
- Width history: the test generates sources in which padding moves a try exit across the one-byte address
  boundary while an `else` behind a `return` exists; every such case must be refused or verify, and at least
  one must hit the width-history refusal.

Regenerate only this family's snapshots with the matching interpreter:

```text
python -I -B tests/python/test_k74.py --driver <source-driver> --work <scratch> --update-snapshots
```

The contract is in `docs/PYTHON_K74.md`. K66's block-stack edit sweep and R6's
edit bank remain mandatory after any change to this proof.
