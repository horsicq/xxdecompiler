# K92: real compiled 3.8/3.9 bytecode (unverified objects)

All new code is in `src/xxdecompiler_python_k92.c` / `.h`; existing files only call it through one-line hooks
marked `/* K92 */`. Every proof below is a spelling of the real CPython 3.8/3.9 compiler
(`compiler_unwind_fblock`, `compiler_try_except`, the 3.9 peephole pass) and is checked against source compiled by the
matching interpreter (`tests/python/test_k92.py`, fixtures `tests/python/k92/sources`).

## 3.9

1. **Named-handler binding restore** (`py_k92_binding_entry`, `py_k92_binding_reraise`). `except E as name:` compiles
   to `JUMP_IF_NOT_EXC_MATCH`, `POP_TOP`, `STORE name`, `POP_TOP`, `SETUP_FINALLY restore` and the restore
   `LOAD_CONST None`, `STORE name`, `DELETE name`, `RERAISE`. 3.9's `RERAISE` has no operand (3.10: `RERAISE 1`), so
   the finally planner took the restore for a `finally` suite and every named handler fell back. The planner now
   leaves exactly this entry to the handler parser, which accepts the 3.9 re-raise in place of `RERAISE 1`.
2. **Threaded else latch** (`py_k92_restore_last`). A named last handler whose suite ends at its restore, followed by
   the final no-match `RERAISE`, keeps the K63/K77 refusal "threaded else exit without explicit continue cleanup"
   (a try/except/else in a loop is not a `continue`).
3. **Threaded try exits** (`py_k92_label`, `py_k92_same_label`). The 3.9 counterpart of K69/K81: the body exit and every
   typed handler exit are `JUMP_ABSOLUTE` to the target of the dead `JUMP_FORWARD` behind the final `RERAISE`
   (threaded through an `if` arm exit). The label is proved dead (no jump from outside enters `[dispatch, label]`, none
   inside names it) and marked `PY_LEGACY_DEAD`.
4. **Finally graphs** (`py_k92_graph39`, `py_k92_threaded_exit`). The 3.10 block-stack finally graph
   (`cleanup_graph.c`) also describes 3.9 (same spelling). On 3.9 a branch of the normal copy that names the copy's
   closing jump is threaded to that jump's target; the walk pairs the exceptional copy's `RERAISE` with that
   continuation, and the closing jump itself must still reach it.
5. **Protected arm join** (K87 `py_k87_protected_join`, 3.9 enabled). The compiler's view of the no-match `RERAISE`
   falls through to the arm exit jump it always emits (as END_FINALLY on 3.6-3.8).
6. **Refusals**: a finally region whose normal copy ends in `LOAD_CONST None, RETURN_VALUE` (no jump) is an explicit
   `return None` of the protected body (`py_k92_none_tail`; it was printed as the implicit function end, a pre-existing
   mismatch); a printed source line of 255 or more code bytes in 3.8/3.9 code whose conditional jumps were threaded
   backwards (`py_k92_threaded_backward`, in `py_legacy_proof_lines`): the 255 line-table byte disables the peephole
   pass, so the threading would not be reproduced.
   Function bodies only (CO_NEWLOCALS): module and class code cannot spell a return. Further 3.9 refusals added after
   the edit banks over the K92 fixtures: a named-handler binding block whose `POP_BLOCK` is not followed by the handler
   exit (`[ROT_FOUR,] POP_EXCEPT`, `py_k92_binding_close`); a jump or setup into the normal unbinding copy after
   `POP_EXCEPT` (`py_k92_unbind_entered`); a loop back edge to a `FOR_ITER` from behind its exit
   (`py_k92_loop_exits`). The compiler never emits any of these.

## 3.8

1. **Return inside with blocks** (`py_k92_with_unwind`, `chain`, `py_k92_with_return`, `py_k92_cleanup_return`). The
   chain of with exits (`POP_BLOCK, [ROT_TWO], BEGIN_FINALLY, WITH_CLEANUP_START, WITH_CLEANUP_FINISH, POP_FINALLY 0`)
   and for-iterator pops (`[ROT_TWO,] POP_TOP`) in front of `RETURN_VALUE` / `LOAD_CONST, RETURN_VALUE` gets a cleanup
   role (zero typed effect, hidden from the statement builder); the enclosing blocks must be exactly the chain's
   withs, nothing may jump into the chain, and at the return the typed stack below the value must be exactly the
   chain's with exits / iterators in order. The source is the 3.7 shape (the return inside the with).
2. **Return inside `except E as name:`** (`handler_chain`, `py_k92_handler_call`, `py_k92_call_return`,
   `py_k92_k66_saved`). `[ROT_FOUR], POP_BLOCK, POP_EXCEPT, CALL_FINALLY restore` + return: the `CALL_FINALLY` becomes
   an edgeless hidden call; the binding's own `POP_BLOCK` raises nothing (no exception edge); the handler parser claims
   the chain without taking it for the handler's exit; the K66 block-stack proof admits exactly this raw spelling of a
   value kept across the binding's `POP_BLOCK` and the handler's `POP_EXCEPT`.
3. **Return inside try/finally** (`finally_chain`, `py_k92_finally_return`). `POP_BLOCK, CALL_FINALLY finally` + return,
   when the try's `SETUP_FINALLY` is the only enclosing block and its handler is a finally suite.

Near misses (a chain that also leaves a loop, a with, an outer try or a handler; try/except/else latches; finally
suites that return or loop) stay refused and are pinned in `test_k92.py`.
