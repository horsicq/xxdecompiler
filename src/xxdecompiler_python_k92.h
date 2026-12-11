/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K92_H
#define XDC_PYTHON_K92_H
#include "xxdecompiler_python_source.h"
/* K92: the 3.9 named-handler binding cleanup. For `except E as name:` the
 * 3.9 compiler emits, after the match test JUMP_IF_NOT_EXC_MATCH, the header
 * POP_TOP, STORE name, POP_TOP and a SETUP_FINALLY whose target is the
 * exceptional restore LOAD_CONST None, STORE name, DELETE name, RERAISE.
 * 3.9's RERAISE has no operand (3.10 spells the same restore RERAISE 1), so
 * the restore has the spelling of a `finally` suite. True only for a 3.9
 * SETUP_FINALLY at `setup` whose target is `dispatch` with exactly this
 * header in front of it (same store opcode and slot in the header and the
 * restore, matching delete opcode, a None constant, raw RERAISE). The
 * handler parser (exc.c) still proves the normal restore copy and claims
 * the entry; this only keeps the finally planner from claiming it. */
bool py_k92_binding_entry(py_source *s, const py_code *c, uint32_t setup, uint32_t dispatch);
/* K92: the restore's terminal re-raise accepted by the 3.9 binding (raw
 * RERAISE without operand, 3.9 only). */
bool py_k92_binding_reraise(const py_code *c, uint32_t pc);
/* K92: `restore` is a 3.9 binding restore (None, STORE, DELETE, RERAISE)
 * directly followed by the try statement's final no-match RERAISE: the
 * named handler is the last one and nothing follows its suite. The 3.10
 * equivalent of an unnamed handler whose suite ends at that RERAISE. */
bool py_k92_restore_last(py_source *s, const py_code *c, uint32_t restore);
/* K92: 3.8 `return` inside `with` blocks. compiler_unwind_fblock spells
 * the exit of every enclosing `with` in front of the return as one unit
 * POP_BLOCK, [ROT_TWO when the return value is computed first],
 * BEGIN_FINALLY, WITH_CLEANUP_START, WITH_CLEANUP_FINISH, POP_FINALLY 0.
 * A chain of such units is admitted only when it is followed by
 * RETURN_VALUE (every unit with ROT_TWO) or by LOAD_CONST, RETURN_VALUE (no
 * unit with ROT_TWO), and the blocks enclosing its first instruction (the
 * SETUP_FINALLY/SETUP_WITH/SETUP_ASYNC_WITH whose range [setup, target)
 * contains it) are exactly as many SETUP_WITH blocks as the chain has
 * units (no try, finally or async with between them). Admitted
 * instructions get a cleanup role (zero typed stack effect; the raw block
 * effect of POP_BLOCK stays); their source is the 3.7 shape: the return
 * with the exit slots below its value. Charges `s->work`; false only on an
 * allocation or work limit. */
bool py_k92_with_unwind(py_source *s, py_code *c);
/* K92: RETURN_VALUE at `pc` ends an admitted chain; `units` receives the
 * number of with exits it unwinds. */
bool py_k92_with_return(const py_norm *n, uint32_t pc, size_t *units);
/* K92: the typed-flow return check of py_legacy_cleanup_return for 3.8:
 * every value below the return value is a with exit (in increasing creation
 * order) of a with region containing `pc`, and the chain in front of `pc`
 * unwinds exactly that many withs. */
bool py_k92_cleanup_return(const py_norm *n, uint32_t pc, const py_value *values, size_t count);
/* K92: claims the admitted chain instructions for the statement builder. */
void py_k92_unwind_prepare(py_code *c);
/* K92: 3.9 try/except whose body exit and every handler exit were threaded
 * by the peephole pass through a following unconditional jump (an if arm's
 * exit, for example): the body's exit is JUMP_ABSOLUTE to that jump's
 * target, the handlers' exits likewise, and the label the compiler named is
 * the dead JUMP_FORWARD behind the try statement's final RERAISE. The 3.9
 * counterpart of K69/K81 (3.6-3.8, END_FINALLY): the cleanup in front of
 * the label is the raw no-match RERAISE; every handler is typed and ends in
 * POP_EXCEPT [None, STORE, DELETE for `as name`], JUMP_ABSOLUTE to the same
 * target; no jump from outside enters [dispatch, label] and none inside
 * names the label. Marks the label PY_LEGACY_DEAD and returns its index
 * (`r->after`), else PY_NO_INDEX. */
struct py_try_region;
uint32_t py_k92_label(py_source *s, py_code *c, const struct py_try_region *r, uint32_t normal_end);
/* K92: a handler exit `target` equals the label py_k92_label proved. */
bool py_k92_same_label(const py_code *c, uint32_t target, uint32_t label);
/* K92: the 3.10 block-stack finally graph (cleanup_graph.c: a finally suite
 * with branches, copied for the normal and the exceptional path) also
 * describes 3.9: both compilers spell try/finally as SETUP_FINALLY, body,
 * POP_BLOCK, normal copy, jump, exceptional copy, RERAISE 0. True on 3.9. */
bool py_k92_graph39(const py_code *c);
/* K92: in that 3.9 graph walk, the exceptional copy's terminal RERAISE `a`
 * paired with the normal copy's continuation itself (`b` == `unwind`, the
 * target of the jump in front of the dispatch): the 3.9 peephole pass
 * threads a branch of the normal copy that names the copy's closing jump to
 * that jump's target. The common continuation must still be reached by the
 * closing jump itself (checked by the caller). */
bool py_k92_threaded_exit(const py_code *c, uint32_t a, uint32_t b, uint32_t clean, uint32_t dispatch, uint32_t unwind);
/* K92: 3.8 `return` inside `except E as name:`. compiler_unwind_fblock
 * (HANDLER_CLEANUP with a binding) spells [ROT_FOUR when the value is
 * computed first], POP_BLOCK, POP_EXCEPT, CALL_FINALLY restore, then
 * RETURN_VALUE (with ROT_FOUR) or LOAD_CONST, RETURN_VALUE (without).
 * Admitted only when the innermost and only block enclosing the chain is the
 * binding's SETUP_FINALLY, whose header (POP_TOP, STORE name, POP_TOP) and
 * restore (LOAD_CONST None, STORE name, DELETE name, END_FINALLY) match and
 * the CALL_FINALLY names that restore; nothing jumps into the chain. The
 * CALL_FINALLY becomes an edgeless hidden instruction (the restore runs and
 * returns to the return, as the 3.7 runtime unwind does); ROT_FOUR,
 * POP_BLOCK and POP_EXCEPT keep their ordinary handler-exit meaning.
 * Called from py_k92_with_unwind. */
bool py_k92_handler_call(const py_norm *n, uint32_t pc);
/* K92: RETURN_VALUE at `pc` follows an admitted handler-return chain. */
bool py_k92_call_return(const py_norm *n, uint32_t pc);
/* K92: 3.8/3.9 code whose jumps show the peephole pass ran: a conditional
 * jump that names an earlier instruction (or itself). Those compilers emit
 * conditional jumps forward only; a backward one is a branch threaded to a
 * loop header through the latch. A printed source line of 255 or more code
 * bytes adds a 255 byte to the line table, which makes the pass skip the
 * whole unit, so py_legacy_proof_lines measures the printed lines. */
bool py_k92_threaded_backward(const py_code *c);
/* K92: for the K66 block-stack proof, the raw 3.8 spelling of a computed
 * `return` inside `except E as name:` at POP_BLOCK `pc`: ROT_FOUR, POP_BLOCK,
 * POP_EXCEPT, CALL_FINALLY, RETURN_VALUE. The value rotated below the saved
 * exception stays above the binding block's level across its POP_BLOCK and
 * the handler's POP_EXCEPT (compiler_unwind_fblock, HANDLER_CLEANUP with a
 * preserved value). */
bool py_k92_k66_saved(const py_code *c, uint32_t pc);
/* K92: 3.8 `return` inside `try: ... finally:`. compiler_unwind_fblock
 * (FINALLY_TRY) spells POP_BLOCK, CALL_FINALLY finally, then RETURN_VALUE
 * (computed value) or LOAD_CONST, RETURN_VALUE. Admitted (by
 * py_k92_with_unwind) only when the try's SETUP_FINALLY is the only block
 * enclosing the chain, its handler is the CALL_FINALLY target and is not an
 * except dispatch, and nothing jumps into the chain. The CALL_FINALLY
 * becomes an edgeless hidden call and the POP_BLOCK a hidden block close
 * (the 3.7 shape: the return inside the protected body). True when
 * RETURN_VALUE at `pc` ends such a chain. */
bool py_k92_finally_return(const py_norm *n, uint32_t pc);
/* K92: on 3.9 a finally copy that ends in LOAD_CONST None, RETURN_VALUE
 * (no jump) is the unwind of an explicit `return None` of the protected
 * body: the implicit function end lies behind the exceptional copy and is
 * reached by a jump. The planner reads such a tail as the code after the
 * try statement, so it refuses it. */
bool py_k92_none_tail(py_source *s, const py_code *c, uint32_t tail);
/* K92: the 3.9 block replay pops the binding block of `except E as name:`
 * (SETUP_FINALLY at `setup`, header and restore as py_k92_binding_entry)
 * at POP_BLOCK `pc`. The compiler closes that block only directly in front
 * of the handler exit: POP_BLOCK, [ROT_FOUR,] POP_EXCEPT (normal exit,
 * return, break, continue). False for any other spelling; true when `setup`
 * is not such a binding or the release is not 3.9. */
bool py_k92_binding_close(const py_norm *n, uint32_t mode, uint32_t setup, uint32_t pc);
/* 3.9: true when a jump or handler setup targets the normal unbinding copy
 * `tail` .. `tail` + 2 (LOAD_CONST None, STORE, DELETE after POP_EXCEPT).
 * The compiler never labels that copy (compiler_try_except emits it in the
 * handler exit block); an entrance would unbind a name the source never
 * bound on that path. False on other releases. */
bool py_k92_unbind_entered(py_source *s, const py_code *c, uint32_t tail);
/* K92: on 3.9 the exit of a FOR_ITER lies behind every jump back to its
 * header (the body, the continues and the latch precede the exit; the else
 * suite and the code after the loop follow it). An exit inside the loop's
 * own code is not compiler output. Charges `s->work`; sets the reason. */
bool py_k92_loop_exits(py_source *s, py_code *c);
#endif
