# K100: positive suites at the end of a protected for-loop body (3.12/3.13)

Code: `src/xxdecompiler_python_k100.c/.h`, one hook in `src/xxdecompiler_python_regions.c` (after
`py_k67_terminal_or` in the test-jump case). Tests: `tests/python/test_k100.py` (`k100.cmake`, fixtures `k100/*.py`).

## Layout

In a for-loop body, `if t: S` where S is the rest of the body (it ends at the loop latch or never falls through)
compiles on 3.12/3.13 as

    <t>; POP_JUMP_IF_TRUE +1; JUMP_BACKWARD header; S

The JUMP_BACKWARD is the false path's copy of the body's implicit latch. Two spellings were refused before:

- `t` is an identity/membership test (`is`, `is not`, `in`, `not in`). The negated spelling `if not t: continue`
  folds to the opposite operator, so only the positive spelling exists. `py_skeleton_positive` prints it, but only
  in code without exception entries.
- Any other test under an exception handler. The `if not t: continue` spelling prints a continue statement, and the
  compiler covers that jump with the handler's entry. Under a handler the latch copy is left outside the table
  (checked with the installed 3.12/3.13 compilers: the same function with an explicit `continue` has a different
  exception table). The line-dependent loop-jump check refused the continue spelling.

## Rule (`py_k100_positive`)

3.12/3.13, code objects with exception entries, not generator expressions. All of:

- raw POP_JUMP_IF_TRUE to pc + 2, raw JUMP_BACKWARD at pc + 1 to the header of the enclosing for loop (FOR_ITER),
  the jump inside that loop; the instruction before the test jump is not a jump, stop or setup;
- an identity/membership test must be spelled by its operator (raw opcode and argument); for any other test the
  layout must be the protected one below; a `not` test is never taken;
- S ends at the loop latch (`end - 1` or `end` is the jump back to the header) or never falls through (every normal
  path ends in return/raise/reraise, a continue or a jump past the body);
- one exception context: the loop header, the test operand and the latch are covered by the same handler (or none);
  under a handler the latch copy at pc + 1 is uncovered, and the test jump is covered on 3.12 and uncovered on 3.13
  (the compilers' layouts); nothing else is accepted;
- every entry that meets S lies inside S or has that same handler; no handler starts at the test or the jump; no
  jump or setup outside the range targets inside it.

The jump at pc + 1 is annotated as a latch edge (no continue statement is printed). S is recovered by
`py_recover_range` like any loop body; the strict comparator decides in the tests and gates.

## Near misses (refused)

`k100/near_misses.py`: a while loop, an `async for` loop, and a membership test whose suite breaks out of an inner
loop (`nested_break`).
