# Block-stack admission (K66): CPython 3.6 to 3.10

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

Up to 3.10 the compiler describes protection with a frame-block stack (`SETUP_*`, `POP_BLOCK`, `POP_EXCEPT`,
`END_FINALLY`, `END_ASYNC_FOR`), not with an exception table, so K61's table proof (`py_table_proof`, 3.11+) has
nothing to compare. K66 adds the block-stack equivalent as original-input admission in
`src/xxdecompiler_python_k66.c`, called from `py_recover` as the final admission of a structured code object (beside
K61's table proof, after the established named guards such as R1's jump-kind witnesses have decided), and one 3.10
context-manager check inside `with_region`. The admission reads only raw input facts: raw opcodes, raw jump operands
mapped through the normalizer's offset table, never a protocol view's targets. It refuses input that no compiler of that release emits for any
recovered structure; it adds no recovery.

The rules were derived from single-fact edits of real compiled functions (I8's R3 stress cases and K66's block-stack
edit generator `tests/python/k66/blockedit.py`) and checked against every compiled input of the per-object sweeps:
no rule may refuse an object that I8 verified.

## 1. Static block-stack walk (`blocks39`)

Applies to 3.9 and 3.10, to 3.8 code without `BEGIN_FINALLY`/`CALL_FINALLY`/`POP_FINALLY`/`WITH_CLEANUP_*`, and to
3.6/3.7 code without `SETUP_FINALLY`/`SETUP_WITH`/`SETUP_ASYNC_WITH`. Those finally and with bodies are shared by a
normal entry and an exceptional entry with different stacks, so for such code only local walks run: one per except
handler (`SETUP_EXCEPT` on 3.6/3.7, `SETUP_FINALLY` on 3.8), from the handler's entry state relative to its own level,
ending without a verdict where the frame around the handler would matter.

The compiler's frame-block stack is static. The walk follows normal edges and every `SETUP_*` handler edge with the
value depth from `xxbyte_python_stack_effect` and an explicit block stack, and refuses when

| Fact | Refusal reason |
|---|---|
| an instruction is reached with two block stacks or depths | instruction is reached with two different block stacks or value depths |
| `POP_BLOCK` does not close a setup block | POP_BLOCK does not close a setup block |
| `POP_BLOCK` depth is not the block level (3.8+: or level + 1 for a saved return value) | POP_BLOCK closes a block at a value depth the compiler never leaves |
| a constant loaded directly before `POP_BLOCK` is kept across it (3.8+ load returned constants after unwinding) | constant is kept across POP_BLOCK ... |
| the kept value is discarded, popped by `POP_EXCEPT` or carried along a jump | POP_BLOCK keeps a value above its level that is not a saved return value |
| `POP_EXCEPT`/`END_ASYNC_FOR` does not close an exception-handler block | handler exit does not close an exception-handler block |
| `POP_EXCEPT` does not find exactly the saved exception above the level (3.8+: one more only behind `ROT_FOUR`); `END_ASYNC_FOR` not at the handler entry depth | handler exit does not find the saved exception directly above its level |
| `END_FINALLY` (except dispatch end) not at the handler entry state | END_FINALLY does not end an except dispatch at its handler state |
| 3.8+: a return with a block still open | return leaves a frame block open ... |
| more than 20 nested blocks, a depth outside `co_stacksize` | static nesting limit / value depth outside the stack size |

`SETUP_FINALLY`/`SETUP_EXCEPT` push a block at the current depth; `SETUP_WITH` at the depth after the manager was
replaced by `__exit__`; `SETUP_ASYNC_WITH` one below. The handler starts with an exception-handler block at that level
and six values above it. `SETUP_LOOP` (3.6/3.7) pushes a block whose exit (the `break` target) restores the level;
`BREAK_LOOP`/`CONTINUE_LOOP` unwind dynamically and end their path. 3.10 generator code starts at depth one
(`GEN_START`). An opcode without an exact stack effect leaves admission unchanged.

## 2. 3.6-3.9 peephole jump threading (`legacy_jumps`)

The peephole pass removes every `NOP` and retargets every jump to an unconditional jump at its final target when the
new absolute offset fits the instruction's existing `EXTENDED_ARG` prefixes. Reachable instructions only.

- Any `NOP`: *3.6-3.9 code keeps a NOP; the peephole pass removes every NOP*.
- A forward `JUMP_ABSOLUTE` to an unconditional jump, threadable, and no later unconditional jump targets the same
  instruction or its final target: *forward jump to an unconditional jump is neither a break nor a threaded jump*.
- A threadable jump into the unconditional exit jump behind `POP_EXCEPT` or behind a `POP_BLOCK` (3.6/3.7: a
  `POP_BLOCK` that is not itself a loop-exit label): *jump enters the exit jump of a protected block; the peephole pass
  threads it*.
- 3.6/3.7 (`break` is `BREAK_LOOP`): a forward `JUMP_ABSOLUTE` needs a later unconditional jump to the same target
  (*3.6/3.7 forward JUMP_ABSOLUTE has no threaded jump to the same target*).
- 3.8/3.9: an unthreaded forward `JUMP_ABSOLUTE` behind an unwind is a `break`; the compiler keeps the dead suite exit
  behind it, so it cannot be followed by the dispatch's `RERAISE`/`END_FINALLY` or a handler entry (*protected exit jump
  spelled as a break lacks the compiler's dead suite exit*).

## 3. 3.10 protected exits (`exits310`, `py_k66_with_return_marker`)

- `JUMP_ABSOLUTE` is never forward on 3.10.
- No jump enters the exit jump behind `POP_BLOCK` or `POP_EXCEPT`: the compiler emits both in one basic block.
- A protected exit jump (behind `POP_BLOCK`, `POP_EXCEPT` or a named handler's cleanup) never targets a block of at
  most four instructions ending in `RETURN_VALUE`: `extend_block` copies it into the jumping block. Raising blocks are
  not included (`assert False` behind a try keeps its jump, seen in the upstream `04_grammar` inputs).
- A protected exit jump never targets a context-manager normal exit that ends the code and has another predecessor:
  the exit's `POP_BLOCK` has no line number, so every predecessor gets its own copy.
- `with_region`: a constant other than `None` returned behind an earlier normal-exit copy, or behind the final copy
  printed as a return inside the suite, is a source `return` statement, whose line-marker `NOP` precedes the exit
  unless the statement falls out of an inner unwind into it.

## Tests

`tests/python/test_k66.py` (`xxdecompiler_python_k66_36` .. `_310`) replays every case of `tests/python/k66/cases.json`:
all 183 single-fact edits for which the I8 driver printed mismatching structured source (3.6: 14, 3.7: 14, 3.8: 31,
3.9: 34, 3.10: 90, including the ten R3 stress cases of I8), and the 237 unedited control functions that verify. Every
edit must now be refused (or verify strictly); every control must keep its strict verification.
