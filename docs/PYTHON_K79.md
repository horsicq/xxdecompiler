# Python 3.11-3.13: try/except inside for and while loops (K79)

K79 adds five admissions for loops that contain a protected statement, one
refusal inside an existing loop proof and a final layout proof that every code
object recovered through a K79 admission must pass. The implementation is
`src/xxdecompiler_python_k79.c`; the hooks in existing files are one line each
and are listed at the end. No public API, console option, raw output,
comparator or `py_code` field changed; `py_source` has one new pointer
(`k79_marks`, arena-owned).

Everything here was measured first: the standard-library census, the refusal
sites and the reduced reproducers are in `private_docs/evidence/python/K79`.

## How these compilers lay out a try inside a loop

    loop:
        A
        try: B
        except X: H
        else: E
        C

1. The protected suite B is covered by exception-table entries up to its last
   instruction that can raise. A `return <value>` in B computes the value
   inside the entry; the instructions that leave (the `SWAP 2`, `POP_TOP` that
   drop a `for` iterator, the `RETURN_VALUE`, the `POP_TOP` and jump of a
   `break`) are behind the entry, because the compiler ends the protected
   block first.
2. 3.12 and 3.13 move the handler block behind the ordinary code of the frame
   (3.11 keeps it inline behind E). A handler leaves its block with one jump:
   to C when it falls through, to the loop header for `continue`, or with the
   inlined copy of a short frame exit. 3.13 spells the fall-through jump
   `JUMP_BACKWARD_NO_INTERRUPT` and a source `continue` `JUMP_BACKWARD`.
3. A jump without a line (the jump over the handlers, a handler's
   fall-through jump, a `for` latch) is threaded through any jump it targets.
   When the try is the last statement of the loop body, the jump over the
   handlers becomes a jump to the loop header and the loop's own latch
   disappears; handler exits are threaded to the header as well and never
   target that jump.
4. An unconditional jump to a frame exit of at most four instructions is
   replaced by a copy of the exit (3.10, 3.12, 3.13). A source `break` in
   front of `return x` is therefore the copy, not a jump.
5. A line-less `return None` that several conditional edges reach is cloned
   once per edge (3.12, 3.13): each copy has exactly one predecessor.
6. 3.12 and 3.13 remove unused constants: every constant slot behind the
   first is the operand of an instruction.
7. 3.13 keeps the jump over the handlers as a marker NOP when the else suite
   ends with an `if` whose body leaves (the join is reached by the false edge
   alone and carries another line than the code behind it).

## Admissions

Each admission marks the code object. All existing proofs still run on the
result (input admission, table order, K61 exception-table projection, K76
block order and markers, K66/R6), then `py_k79_final`.

| Function | Releases | What it admits | What it checks |
|---|---|---|---|
| `py_k79_none_origin` | 3.12, 3.13 | `while x is [not] None:` whose body contains protected code: the test keeps its operand origin so the rotated-loop proof (`py_loop_history`) can compare the cloned latch test. K42 did this for unprotected code only. | The test at `pc` is the entry test of a rotated loop: the instructions from the operand origin to the test are repeated (opcode, operand, flags, raw opcode and raw operand) in front of the same raw None test, which is directly followed by the raw interruptible `JUMP_BACKWARD` to `pc + 1`. Any other None test is not touched. |
| `py_k79_forever_try` | 3.12, 3.13 | A try in `while True:` whose handler block starts exactly at the loop's exclusive end (no exit code between the latch and the handlers), with handlers that leave the frame or `continue`. The statements between the protected range and the latch stay behind the try. `protected_loops.c` admitted this only for straight-line statements and returning handlers. | Raw interruptible latch to the loop header (or the NOP behind it) directly in front of `PUSH_EXC_INFO`; the try has the stack floor of the loop body; every handler ends with `RETURN_VALUE`/`RAISE_VARARGS` or is closed by exactly one raw `JUMP_BACKWARD` to the loop header behind its single `POP_EXCEPT`; no other jump leaves the handler block and none enters it. |
| `py_k79_for_break` | 3.12, 3.13 | In the terminal-`for` proof (`py_protected_loop_for`: the only back edges come from handlers) a normal path may leave through `break`. | Raw `POP_TOP` directly followed by a raw `JUMP_FORWARD` to an instruction behind `END_FOR` (and its `POP_TOP` on 3.13); nothing jumps to the jump itself; no exception entry that starts inside the loop covers the pop or the jump. The code object is marked by `py_protected_loop_for` (through `py_k79_admit`) only when the whole terminal proof succeeds. |
| `py_k79_try_return` | 3.12, 3.13 | The protected suite of a try in a `for` body ends with `return <value>`: the suite is extended over the unprotected `SWAP 2`, `POP_TOP`, `RETURN_VALUE`. `protected_loops.c` did this for a terminal `for` only. | K71's iterator-return proof (`py_k71_for_return`: one iterator, raw spelling and operands, stack depth two, no entry or jump into the triple); an entry of this try (depth one, no lasti) ends exactly at the triple; when a jump follows the triple, it is the statement's line-less exit jump: no unconditional jump of the code object targets it and nothing in the handler block does (fact 3; round 2 widened this from the handler block to every unconditional jump). |
| `py_k79_else_latch` | 3.11 | `try/except/else` as the last statement of a `for`/`while` body with inline handlers: the instruction in front of the dispatch block is the threaded latch and the else suite lies between the protected range and that latch. The existing bounds knew the shape only without an else suite. | Raw interruptible `JUMP_BACKWARD` to the loop header directly in front of `PUSH_EXC_INFO`; the handler block ends the loop body; the try has the stack floor of the loop body; no entry of the try reaches into the else suite, no handler entry targets it, nothing outside the statement jumps into it, and no unconditional jump targets the latch (it is the statement's line-less exit jump: an arm-end or handler-exit jump is threaded through it; conditional jumps carry a line and may target it). |

## Refusal in an existing proof

`py_k79_cloned_exits` (3.12, 3.13, called by `py_loop_history` for every
rotated loop with cloned `return None` exits, marked or not): every copy in
the run behind the latch has exactly one incoming jump, that jump is
conditional and it is a test of this loop (entry test or latch test); nothing targets the `RETURN_VALUE` half of a copy; no exception
entry covers or targets the run (fact 5). Before K79 an edited handler jump
to such a copy was printed as `break` (the I11b base accepts that edit on
`while x:` loops; it is refused now).

## Final layout proof of marked code objects (`py_k79_final`)

Runs behind K76's marker proof. Unmarked code objects are not judged, so no
object the base verifies can be lost to these rules.

- **Decision shapes** (round 2; replaces the earlier limit of 20 conditional
  jumps): the reducers of if/elif/else statements and boolean chains do not
  prove the jump routing of every form they print in code that owns
  exception entries. An input in which one conditional jump was retargeted
  is printed as one of the forms below although the printed source compiles
  to other jumps (measured with the probe grammars of `work/K79/r2`, 900
  functions with every single-fact edit on 3.11-3.13; the base accepts the
  same edits in the functions it recovers itself). A marked code object
  whose tree contains one of them is refused:
  - an `if` whose body ends with an `if` or `assert` while the outer or that
    inner statement has an else/elif arm (`if a: (if b: X else: Y)`,
    `if a: (if b: X) else: Y`, `if a: (S; if b: X) elif c: Y`): the edits
    change how the inner false edge is routed around the outer arm end;
  - `not` over a single `in` / `not in` comparison, or over an `is` / `is not`
    comparison with another right operand than `None`: the compiler folds
    the negation into the comparison, so no compiler output prints that way
    (no verified statement test of the 3.11-3.13 library does; the `None`
    tests have their own jump opcodes and are printed as `not x is None`);
  - 3.11: a boolean value (not a statement test and not the test of a
    conditional expression) whose first operand is a chain of the same
    operator (`(a or b) or c`): 3.11 threads the inner
    jump, so the compiler output is the flat chain.
  The rule costs one library function that the limit kept
  (`inspect.BoundArguments.kwargs`, 3.11) and keeps the two that the limit
  gave up refused (`inspect._signature_from_callable`,
  `argparse.HelpFormatter._format_actions_usage`). It is a refusal of the
  measured shapes, not a proof of the reducers: see the report, round 2.
- **Inline try statements** (3.11): no jump from outside a try statement
  targets its interior (else suite, exit jump, handlers); 3.11 keeps the
  statement in one piece and enters it at its first instruction.
- **Jump to the next instruction**: an unconditional jump never targets the
  instruction behind it (none in the 3.11-3.13 library, `scan_next.py`).
- **Uninterruptible backward jumps** (3.13; per jump since round 3): the
  shared input proof accepts `JUMP_BACKWARD_NO_INTERRUPT` anywhere in a 3.13
  code object that owns exception entries, and the reducers print a handler
  exit the same way for both spellings. The compiler emits the
  uninterruptible spelling exactly for the exit of an exception handler or
  of a `with` cleanup that falls through (a jump behind `POP_EXCEPT`,
  possibly behind the pops of the `with` cleanup or the unbinding of the
  handler name); a source `continue`, also at the end of a handler, and
  every loop latch, also of a loop inside a handler, is `JUMP_BACKWARD`. In
  a marked code object an uninterruptible backward jump must be such an
  exit that the tree does not spell `continue`, and an interruptible jump at
  such an exit must be a printed `continue` or latch (edge annotation).
  Code objects with `with`/`finally` regions are judged like all others.
- **Short frame exits** (3.12, 3.13; widened in round 2): beyond break
  edges, no unconditional forward jump of ordinary code (the end of an if
  arm, the jump over an else arm) targets a short frame exit; the compiler
  copies the exit into the jump. Jumps inside handler blocks and the exits of `with`
  cleanups (a jump behind `POP_EXCEPT`) are exempt (the line-less exit of an
  out-of-line handler legitimately targets a short exit), as is generator
  plumbing. Since round 3 a code object with cleanup regions is no longer
  exempt as a whole.
  The reason text is the one of the break rule.
- **For latch** (3.12): a conditional jump never targets the line-less latch
  of a `for` statement; the compiler threads it to the header as an inverted
  test with its own backward jump. A latch that ends a protected suite (an
  exception entry ends at it, or it follows a frame exit) is not judged: the
  block end in front of it stops the threading, and the last `if` of a try
  body in a loop legitimately targets it. Loops of inlined comprehensions
  are not statement loops and are not judged.
- **NOP lines**: a NOP directly followed by an instruction of its own line is
  refused. The compiler keeps a NOP only as the carrier of a line that no
  neighbour has (no such pair in the 3.11-3.13 library, `scan_nop.py`); the
  pair is what a respelled 3.13 jump padded to its old size looks like.
- **Break is not a jump to a short exit** (fact 4): an unconditional jump
  that the tree spells `break` must not target a run of at most four
  instructions (no jump, setup, NOP or loop header in it) that ends with
  `RETURN_VALUE` or `RAISE_VARARGS`.
- **Constants** (3.12, 3.13, fact 6): every constant slot behind the first is
  the operand of a `LOAD_CONST`/`RETURN_CONST`/`KW_NAMES`. The pool proofs
  count a constant as used when a loaded tuple contains it; an edited operand
  could leave a slot unreferenced and the source compiled to a shorter table.
- **Else marker** (3.13, fact 7): a recovered try whose else suite ends with
  an `if` without else whose body leaves is refused: the compiler's marker
  would have been read as a trailing `pass` of that suite. Since round 3 the
  last link of an elif chain without a final else is judged the same way. K76 judged this
  only when every handler leaves and a statement follows.
- **No inferred dead local**: a local that no instruction stores is normally
  declared from a dead block, which recovery infers from the single NOP of
  the code object. In a marked code object that NOP can be the marker of the
  admitted try statement, so a marked object with such a local is refused
  (found by R4's operand mutants: a retargeted `STORE_FAST` in a 3.11
  try/except/else left its value without a store).
- **Jump threading** (3.11-3.13, fact 3): an unconditional jump that targets
  an unconditional jump with another final target is refused when the second
  jump carries no line of its own (no line in the table, or the line of the
  instruction it follows in its block); on 3.11 only when the first jump is
  line-less as well (3.11 threads only jumps with equal lines). Such a pair
  is what an edited arm-end or handler-exit jump looks like after it was
  retargeted onto a `for` latch or onto the exit jump of a try statement;
  the source compiles to the threaded form. The line table is read only when
  such a pair exists (at most 1,048,576 positions, charged).
- **Inline handlers** (3.11): no jump of a handler targets the protected or
  else suite of its own try statement. 3.11 keeps handlers inline behind the
  else suite, so a handler leaves forward, to an enclosing loop header in
  front of the try, or out of the frame; a jump back into the statement was
  read as the handler falling into a continuation.
- **Comparison flags** (3.13): operand bit 16 of `COMPARE_OP` (boolean
  conversion folded into the comparison) is set exactly when the next
  instruction is `POP_JUMP_IF_TRUE`, `POP_JUMP_IF_FALSE` or `UNARY_NOT`
  (standard library: 7,804 comparisons with the bit, all in front of one of
  these; 778 without, none in front of one).
- **Conditional jump to a `for` header** (3.11): 3.11 threads a conditional
  jump through a jump only when both carry the same line, so a conditional
  jump reaches a `FOR_ITER` backward only through a `continue` on the line
  of its test. When the next jump to that header behind the conditional has
  no line or another line, the untaken branch joins at that jump and the
  conditional must target it; a conditional that targets the header instead
  is refused. (3.12 and 3.13 have no backward conditional jumps.)

## What the edit sweeps decided

Every rule above except the admission conditions themselves was added because
a single-fact edit of a newly recovered function was accepted with a strict
mismatch (`work/K79` cycles a1-a15 and round 2 b1-b4, see the report). A 3.10 form of the
terminal-`for` proof was built and removed again: it recovered authored
examples but no standard-library object (the 3.10 iterator-drop return in a
protected suite is a separate missing proof). Two candidate admissions
were restricted by the strict comparator on genuine compiler output: the
`break` and return-suffix admissions give other instructions on 3.11 (inline
handlers keep the latch) and are 3.12/3.13 only.

## Bounds

All scans charge the shared 8,388,608-unit work budget per instruction or
entry; the tree walk is depth-limited to 64. `py_k79_none_origin` runs its
scan only for a raw None test with a known operand origin in a code object
that owns exception entries. No field was added to `py_code`, no local to
`recover_range` (frame unchanged), and the marks are one byte per code object
in the arena.

## Tests

Existing gates that changed with the gains: K53's 3.11 refusal of
`copy_attributes` became a recovered fixture (new snapshot), the 3.11
`open_spans` snapshot `clause_ends.py` and K76's 3.12/3.13 snapshots
(`handler_layout`, `hole_closure`, `refused_layout`) were regenerated with
their own tests (only fallback bodies became source or advanced to K76's
marker refusal), and the `bindings` snapshot `protected.py` is redirected
through new hash-checked `table_history/compat-py31x-k79.json` files.

`tests/python/k79.cmake` registers `test_k79.py` for 3.10-3.13. It checks the
fixtures `k79/fixtures/*.py` against per-release snapshots with the unchanged
comparator, the named recoveries, the hand-built one-fact refusals, and every
single-fact edit of every fixture function (`k79/edits79.py`: K76's edits
plus the spelling of every backward jump and the low operand bits of
LOAD_GLOBAL, LOAD_ATTR, LOAD_SUPER_ATTR and COMPARE_OP, with batches split
while a copy reports the work limit; on 3.10 also `k66/blockedit.py`): an edited copy is refused or compares equal, except the
pinned edits that the I11b base accepts as well.

## Hooks in existing files

| File | Edit |
|---|---|
| `xxdecompiler_python_source.h` | `py_source`: `uint8_t *k79_marks` |
| `xxdecompiler_python_regions.c` | include; `py_recover`: `py_k79_begin` behind `c->state = 1`, `py_k79_final` behind `py_k76_pass_markers`; `recover_range`: `|| py_k79_none_origin(...)` at the None-test origin |
| `xxdecompiler_python_loop_history.c` | include; `py_loop_history`: `py_k79_cloned_exits` behind the exit-run test |
| `xxdecompiler_python_compose.c` | include; `py_compose_try_bounds`: `|| py_k79_forever_try(...)` |
| `xxdecompiler_python_protected_loops.c` | include; `py_protected_loop_for`: `py_k79_for_break` in the DAG walk and at the inline-island test, one local flag and `py_k79_admit` at the final return |
| `xxdecompiler_python_exc.c` | include; `py_exception_region`: `|| py_k79_try_return(...)` at the return-suffix test, one `else if (py_k79_else_latch(...))` branch in front of the inline normal-exit branch |
| `CMakeLists.txt`, `tests/python/CMakeLists.txt` | register `k79.c/.h`, include `k79.cmake` |
