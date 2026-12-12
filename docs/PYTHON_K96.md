# K96: competitor-only objects and loops over protected code on 3.6-3.9

All new code is in `src/xxdecompiler_python_k96.c` / `.h`. Existing files call it only through one-line hooks marked
`/* K96 */`. Every proof below is a spelling of the real CPython 3.6-3.9 compiler and peephole pass. Each is checked
against source compiled by the matching interpreter: `tests/python/test_k96.py`, with fixtures in
`tests/python/k96/sources`. Cluster tables are in `private_docs/evidence/python/K96/clusters.md`.

## Proofs

1. **Module and class bodies that end in an infinite loop** (`py_k96_body_exit`; hook in `legacy_placement.c`).
   - A module or class body still gets the compiler's implicit `LOAD_CONST None; RETURN_VALUE` behind a
     `while 1:` that never ends. Those two instructions are dead.
   - The placement proof used the exit slot only for functions. K96 also uses it for a body when all of these hold:
     - the body has no exception entries;
     - its last top-level statement is an infinite `while` (`py_legacy_infinite_end`);
     - the two dead instructions are exactly the last two of the code object.
2. **`while 1: pass`** (`py_k96_empty_latch`; hooks in `legacy_provenance.c`).
   - An empty loop body has no instruction of its own. Its only instruction is the self-jump `JUMP_ABSOLUTE`.
   - The K63 provenance climb now takes that owned self-jump as the position of the `pass`, both as the loop header
     and as the body's place.
3. **Empty `if` arms in code with exception entries** (`py_k96_empty_arm`; hook in `regions.c` after K57).
   - This is K57's `pass` arm, for handlers, with suites and finally suites.
   - The raw jump operands must match.
   - The test, the arm and the jump target must lie under the same exception protection.
   - No jump may name the arm's `JUMP_FORWARD`, and no exception entry may start at the arm or at its target.
   - K82's loop rule applies inside loops.
   - Generators are refused.
4. **One-armed `if` in a finally suite or other protected code** (`py_k96_local_join`; join chain in `regions.c`).
   - The test jumps forward to its own join, and every jump inside `[test, join)` stays forward and inside the range.
   - No setup, stop or generator instruction lies in the range.
   - One protection covers the whole range.
   - Nothing outside enters it: no jump, setup or exception target.
5. **For loops over try/except whose normal path returns** (`py_k96_for_terminal`, `py_k96_handler_continue`; hooks
   in the FOR_ITER gate and the jump-to-header case of `recover_range`). Example: `for x in xs: try: v = f(x)
   except E: continue; return v`. The handler's `continue` (3.6/3.7 `CONTINUE_LOOP`, 3.8/3.9 `POP_EXCEPT; JUMP_ABSOLUTE
   header`) is reached only by the unwinder, so the normal flow graph has no natural loop. K96 proves all of these:
   - Every try statement that starts in the body ends in it.
   - No exception entry of the body unwinds outside the body.
   - Nothing outside the body jumps into it.
   - A backward walk shows that every normal path of the body ends in return or raise, through forward jumps and the
     body's own try setups.
   - Handler blocks only continue, jump forward inside the statement, re-raise, return or raise.
   - A jump to the header from such a handler block is then a source `continue`.
6. **`return` inside a for loop of 3.8/3.9 code with exception entries** (`py_k96_for_return`; hook in the
   `SWAP 2; POP_TOP; RETURN_VALUE` case of `recover_range`).
   - The value lies on the iterator only (expression base 1).
   - The instruction in front is no block exit and no rotation of an unwinding protocol. This excludes returns out of
     a try body, a handler, a with block or a finally suite, which keep their refusal.
   - No exception entry covers, or starts in, the four instructions, and no jump enters the three.
   - The header is a normal-flow loop or a loop proved by item 5.
7. **Plain if statements in functions that also hold a try/except** (`py_k96_plain_join`; join chain).
   - The plain-graph join proofs (`py_branches_join`, `py_shape_loop_join`, `py_k82_break_join`) refused any code
     object with exception entries.
   - K96 runs them on a view without exception entries when all of these hold:
     - no exception entry covers or enters the branch range, widened to the enclosing loop's header and latch;
     - no setup, handler or cleanup instruction lies in the range.
   - The normal flow graph then describes every path through the range.
   - Generators, with/finally cleanups and except* are refused.

## Refusals kept (one fact differs; `test_k96.py` REFUSE)

- **3.6/3.7:**
  - a for loop over try/except/else (`with_else`), and over try/except/finally (`with_finally`): exception-protected
    region;
  - a handler that breaks (`break_handler`): interleaving proof;
  - a named handler that continues (`named_handler`): its `CONTINUE_LOOP` unwinds the name cleanup.
- **3.8/3.9:**
  - `with_else` and `break_handler`;
  - a return behind a with block in a for loop (`with_block`): stack/creation-site shape.

## Fact found by the K66 edit generator

The first final chain found 2 new accepted mismatches in the full-fixture sweep (`open_spans/src/shared_returns.py`
`scan_lines`, `["jump", 10, 55]` on 3.8 and `["jump", 10, 54]` on 3.9). The edit moves the normal exit of a
try/except in the first arm of an `if` past the following `if`. The edited code then had no jump between the
handler's `END_FINALLY` and the next statement, and was printed as `if/elif`.

I17 accepted the same mismatch on a seed without the for-loop return (`py_k96_for_return` only removed the refusal
that hid it). The fix is `py_k96_open_arm` (hook in `regions.c` before an `if` statement with an else suite is
built). On 3.6-3.9, the first arm of an if/else never ends in the re-raise of a handler dispatch, because the
compiler always emits the arm's jump over the else suite behind it.
