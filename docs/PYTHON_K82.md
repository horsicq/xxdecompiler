# Legacy loop shapes (K82)

K82 extends existing CPython 3.6-3.9 loop proofs. It does not replace input
admission, the exception graph, K63 provenance, K66 raw block replay, K74
runtime unwind replay or R6 source checks. Public interfaces and raw output
are unchanged. All code is in `src/xxdecompiler_python_k82.c`; shared files
only call it (each call is marked `/* K82 */`).

## Checked compiler shapes

- **Empty first suite inside a loop** (`py_k82_empty_arm_loop`). `if t: pass`
  followed by `else`/`elif` keeps a relative JUMP_FORWARD to the join on
  3.6-3.9. Inside a loop that jump is the same compiler output as outside one
  when the join lies strictly between the jump and the loop's plain backward
  latch and the loop header precedes the test: a break is BREAK_LOOP (3.6/3.7)
  or JUMP_ABSOLUTE (3.8/3.9), a continue is JUMP_ABSOLUTE/CONTINUE_LOOP, and a
  jump to the latch would have been threaded. The only values below the
  statement must be the iterators of the enclosing for loops. Every other check
  of the existing empty-suite proof is kept.
- **if/else with a break arm** (`py_k82_break_join`). Inside a 3.6-3.9 loop
  without an exception table the branch region is walked like
  `py_shape_loop_join`; in addition an unconditional jump to the loop exit
  spelled as that release's break (BREAK_LOOP normalized to the loop exit,
  or behind the normalized loop POP_BLOCK on 3.6/3.7; a plain JUMP_ABSOLUTE
  on 3.8/3.9) ends a path. The exit must lie after the join. At least one break
  and one path to the join are needed; a 3.6-3.9 generator body has the same
  plain graph and is accepted without a break.
- **Threaded `while 1:` at a suite end** (`py_k82_threaded_end`,
  `py_k82_threaded_pop`). On 3.6/3.7 a constant loop that ends an if suite has
  its SETUP_LOOP target retargeted by the peephole pass to the destination of
  the suite's end jump, which directly follows the loop's inaccessible
  POP_BLOCK. The loop is accepted when the op after the POP_BLOCK is a plain
  forward JUMP_FORWARD/JUMP_ABSOLUTE whose target equals the SETUP_LOOP
  target. For a protected loop (K77/K78 hooks) exactly one such POP_BLOCK must
  follow the loop's own latch, and no jump or setup may name it or the
  threaded jump.
- **Never-completing arm** (`py_k82_infinite_arm`). An arm that ends with a
  recovered constant loop without else or break (`py_legacy_infinite_end`) is
  terminal for the if/else join proof.
- **Try statement that ends a loop body** (`py_k82_threaded_try`,
  `py_k82_protected_else`). CPython 3.6/3.7 spell a continue in a try body or
  an except clause as CONTINUE_LOOP, so a plain JUMP_ABSOLUTE to the loop
  header right after POP_BLOCK (normal exit) or POP_EXCEPT (handler exit) is
  the clause's end jump threaded through the following jump to the header.
  The statement after the try (or the loop latch) must be that header jump;
  without an else suite the normal exit is the threaded jump, with one it is a
  JUMP_FORWARD to the else suite, which reaches the continuation by threaded
  jumps only and is entered by nothing else. Unnamed handlers end with
  POP_EXCEPT plus the jump; named handlers with their name cleanup
  (END_FINALLY) and POP_EXCEPT in the release's order; handlers without
  POP_EXCEPT never complete; a POP_EXCEPT plus jump behind raise/return is the
  dead epilogue. Any CONTINUE_LOOP in the statement keeps the old refusal.
  The recovered trailing `continue` of such a clause is removed (an exit by
  fall-off), and the else suite is recovered as the try's else.

- **Extra raw facts found by the edit generators.** The break-join walk
  also requires every other unconditional jump to keep the compiler's
  spelling (an absolute backward continue, a relative forward suite end; a
  break of a nested loop is BREAK_LOOP or an absolute jump behind that loop's
  latch) and the loop's own plain backward latch behind the statement. The
  try proof refuses when any jump still names the continuation's jump (the
  peephole pass threads such jumps), unless that jump is inaccessible (behind
  a return, raise or unconditional jump and named by nothing): the pass threads
  a dead `if` suite end only one step, so it can keep the outer suite end's
  target (bdb.effective on 3.6/3.7).
- **Folded literals** (`py_k82_constant_whiles`, run for every 3.6-3.9 code
  object after the protected-statement checks). A recovered while test with
  an expression origin is refused when the compiler would not spell it as
  code:
  - 3.6: a literal the compiler drops itself (`expr_constant`: a number,
    string, bytes, None/True/False or Ellipsis literal). A constant the
    peephole pass produced keeps its LOAD_CONST test (`-1`, `(1, 2)`, the
    `1` of `2 - 1`) and passes, and so does `()` (BUILD_TUPLE 0). A compound
    of literals spelled as code (not one LOAD_CONST before the jump) is
    refused when the peephole pass would have folded it, unless the line
    table holds a 255 byte (the pass did not run).
  - 3.7-3.9: any expression the AST optimizer folds into a constant
    (literals, `-`/`+`/`~`/`not` of one, binary operations and tuples of
    them).
  - Folding that raises or exceeds a limit leaves code on every release and
    passes: `1 / 0`, `-'a'`, `'a' * 5000`, string formatting (3.7-3.9), a
    sized result over 20 items (3.6), 4096 characters / 256 items / 128-bit
    integers (3.7-3.9). What the model cannot prove kept counts as folded.
  A tuple display spelled as one LOAD_CONST per item directly followed by
  BUILD_TUPLE of that count is refused too: the peephole pass folds it, so
  such bytecode is not its output. A tuple the recovery expands from a
  folded constant (the positional tuple of `f(1, **kw)`, `((1, 2), x)`) is
  the compiler's own folding and stays accepted (fixtures `pack`, `nest`).
  EXTENDED_ARG spellings (constant index or count above 255) are not judged.
  For a code object whose line table holds a 255 byte the pass is skipped,
  so the tuple rule is not applied (compiler-built tuples such as defaults or
  call arguments keep BUILD_TUPLE: fixture `unoptimized`, private fixture
  `legacy_strict/long_display_singleline`). Work/depth exhaustion refuses
  with its own reason. These holes predate K82 (plain functions show them on
  the base driver); K82's fixtures exposed them to the K66/R6 edit
  generators. Round 2 (Gemini review) replaced the first, literal-or-compound
  rule, which refused real output such as `while 1 / 0:` (fixture
  `folded_tests`).

## Refusals

`tests/python/test_k82.py` compiles the fixtures in `tests/python/k82/sources`
with the running interpreter (3.6-3.9), compares them with the snapshots in
`k82/expected/<release>` and changes one fact per case (jump target, setup
target, opcode spelling, POP_BLOCK/POP_EXCEPT presence, stack size, constant
values, line table). Each edit must refuse the edited object (with the K82
reason where a K82 rule decides) and leave `<module>` structured and every
other object as the fixture had it; none may be accepted with a mismatch.
