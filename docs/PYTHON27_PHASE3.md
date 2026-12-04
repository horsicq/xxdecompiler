# CPython 2.7 control flow (phase 3)

Phase 3 adds branches, short-circuit values and tests, chained comparisons,
conditional expressions, `assert`, `while`/`for` loops with `break`,
`continue` and `else`, and the inline 2.7 list comprehension to the
release-local 2.7 adapter (`src/xxdecompiler_python_py27_source.c`). The code
is in `src/xxdecompiler_python_py27_flow.inc`, included at the end of the
adapter; the adapter calls it through six hooks.

Exceptions and `with` (phase 4) and closures, generators, generator
expression calls, lambdas, decorators and tuple parameters (phase 5) remain
named fallbacks.

## Method

The straight-line walker still reads every instruction once, in order. Before
each instruction `p27_flow_step` runs:

1. it closes every construct whose boundary is this instruction;
2. it keeps the statement start right (expression frames keep the start of
   their statement; inside a `for` body the iterator stays below every
   statement, so "empty stack" means "one value per enclosing for body");
3. it consumes control instructions (`POP_JUMP_IF_*`, `JUMP_IF_*_OR_POP`,
   `JUMP_FORWARD`, `JUMP_ABSOLUTE`, `SETUP_LOOP`, `GET_ITER`, `FOR_ITER`,
   `POP_BLOCK`, `BREAK_LOOP`, `LIST_APPEND`) and opens, advances or closes a
   frame on a stack of at most 64 frames.

Every frame knows the limit of the region it lives in. A jump target that is
forward and inside the region is taken literally; any other target was
threaded by the peephole pass through the jump that ends the region, so the
label is the region limit.

## The proof

A decoded construct is a guess about what the compiler emitted before the
peephole pass. For every jump the decoder records that "logical" jump:

* test jumps are `POP_JUMP_IF_FALSE` to the else label (`assert` uses
  `POP_JUMP_IF_TRUE`); a test jump that jumps on true stands for `not x`
  with a `UNARY_NOT` the peephole pass removed;
* an operand of `and`/`or` whose jump became a `POP_JUMP_IF_*` (same sense:
  it took the form of the jump it pointed at; opposite sense: it skips that
  jump) is a `JUMP_IF_*_OR_POP` to that jump;
* exit jumps are `JUMP_FORWARD` to the end label, back jumps `JUMP_ABSOLUTE`
  to the loop top; exit and back jumps that followed `RETURN_VALUE` were
  removed and are re-inserted.

`p27_flow_finish` then replays the jump rules of CPython 2.7.18
`PyCode_Optimize` over the logical stream (UNARY_NOT + POP_JUMP_IF_FALSE,
conditional jump to conditional jump, jump to unconditional jump, jump to
RETURN_VALUE, the two dead-code rules after RETURN_VALUE, with basic blocks
taken from the logical targets) and requires the exact original stream:
every instruction, every jump opcode and every target. Code whose peephole
pass was skipped (255 byte in the line table, more than 32,700 bytes) must
equal the logical stream itself. Anything else is the fallback
`2.7 control flow: jump threading proof failed`.

A removed jump is the label of the jumps inside its statement's body (which
would have kept it alive, so such a guess fails) and never of its own
statement's jumps. Dead code that survives after `RETURN_VALUE` without being
the target of a recovered jump proves a removed jump to it: the rest of the
region is then the else body.

Printed control flow is always peephole sensitive: the body must reproduce
the original's peephole state through its line table (phase 1/2 rule).

## Refusals (all named, all tested)

* statements inside a pending expression (a `return` reached by a jump that
  was threaded to `RETURN_VALUE` inside `x or (a if c else b)`);
* `EXTENDED_ARG` (CPython skips the whole peephole pass);
* `LOAD_CONST` directly before a test jump (the pass removes true constants);
* `if a or b: pass` (the operand jump is threaded through the empty body);
* generator expression calls (`GET_ITER` without `FOR_ITER`);
* `while 1:` with an `else` body; nesting deeper than 64 frames.

## Tests

`tests/python/test_py27_flow.py` (CTest `xxdecompiler_python_py27_flow`, needs
`XXDECOMPILER_PYTHON27` and `XXDECOMPILER_PYTHON27_HARNESS`): 25 sources that
must round-trip under the strict 2.7 comparator, and 17 hand-edited code
objects (wrong jump kind, wrong target, wrong block-stack opcode, wrong
`LIST_APPEND` depth, an unfolded `UNARY_NOT`) that must stay fallbacks.
Sources are compiled and compared, never executed.
