/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K89_H
#define XDC_PYTHON_K89_H
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_legacy_cleanup.h"
struct py_cleanup_region;
/* K89: py_k77_suite_try for 3.8. A try/except statement inside a final
 * suite opens with SETUP_FINALLY whose target is the handler dispatch
 * (DUP_TOP of a typed handler, POP_TOP of a bare one) and closes with the
 * END_FINALLY that ends its handlers. `open` counts the nesting (at most 16). */
bool py_k89_suite_try(const py_code *c, uint32_t pc, unsigned *open);
/* K89: the 3.8 `async for` setup: SETUP_FINALLY at `pc` whose target is the
 * loop's END_ASYNC_FOR, hidden by the generator protocol (gen.c), whose next
 * instruction GET_ANEXT is the proved async FOR_ITER to the same exit, and the
 * instruction in front of END_ASYNC_FOR is the loop latch (JUMP_ABSOLUTE to the
 * setup, which gen.c moved to GET_ANEXT). It opens no
 * try/finally; the asynchronous loop protocol (gen.c, K83) owns it. */
bool py_k89_async_for(const py_code *c, uint32_t pc);
/* K89: the 3.8/3.9 async for whose GET_ANEXT (the proved async FOR_ITER) is
 * at `get` keeps its latch, JUMP_ABSOLUTE to the loop header, directly in
 * front of its END_ASYNC_FOR. Used by py_k89_async_for and by the stack
 * peak of the END_ASYNC_FOR handler (flow.c). */
bool py_k89_async_latch(const py_norm *n, uint32_t get);
/* K89: 3.8 pending-exit protocol. `POP_BLOCK; CALL_FINALLY h` is the 3.8
 * spelling of a statement that leaves a try/finally body: the block is
 * popped, the final suite at h runs as a subroutine and control resumes
 * behind the call. True when `pc` is such a call (the shape only; the cleanup
 * planner's jump check may not count its edge into the final suite). */
bool py_k89_call_shape(const py_code *c, uint32_t pc);
/* K89: a 3.8 try body whose last statement is `return`: the body ends with
 * `POP_BLOCK; CALL_FINALLY h; RETURN_VALUE` directly in front of the final
 * suite at h (the compiler emits no normal `POP_BLOCK; BEGIN_FINALLY`). */
bool py_k89_terminal_body(const py_code *c, uint32_t h);
/* K89: after every shared cleanup region is planned, prove each 3.8
 * CALL_FINALLY: it follows the POP_BLOCK of a planned try/finally region r
 * whose final suite it calls (target == r->dispatch), it lies in r's body,
 * every other block opened in r's body is closed before it (inner try/finally
 * and with regions end before it, inner try/except handlers end before it, no
 * open for loop), no jump enters the call or its continuation, and the
 * continuation is RETURN_VALUE (the statement `return value`, whose value was
 * computed before the POP_BLOCK). A proved call becomes a hidden instruction
 * without its subroutine edge; any other CALL_FINALLY stays refused by the
 * planner's role check. Charges `s->work`; false only at the work limit. */
bool py_k89_calls(py_source *s, py_code *c, py_legacy_cleanup_facts *facts, uint8_t hidden);
/* K89: py_legacy_cleanup_prepare for a 3.8 try/finally region: each proved
 * call of its final suite is a cleanup copy (POP_BLOCK, CALL_FINALLY) with
 * the pending exit `return`, exactly as the 3.9 compiler's inline copy of the
 * suite in front of the RETURN_VALUE. False on allocation or work limit. */
bool py_k89_copies(py_source *s, py_code *c, const py_legacy_cleanup *p, struct py_cleanup_region *r);
struct py_loop;
/* K89: py_legacy_else_latch for an unconditional one-hop jump. In a 3.6-3.9
 * for/while body `if t: X else: Y` ends X with the arm exit to the join, the
 * loop latch L (`JUMP_ABSOLUTE header`); the peephole pass threads that exit
 * (at `tail`, tail + 1 == target) to the header. A jump inside X that named
 * X's end was threaded one hop earlier, to L. Such an unconditional jump
 * (JUMP_FORWARD or JUMP_ABSOLUTE) or plain test (POP_JUMP_IF_FALSE/TRUE, as
 * K40 accepts in unprotected bodies) to L in [body, tail) proves the else suite
 * exactly as K40's conditional one does: with `X; continue` and Y as the
 * continuation every jump to X's end lands on the continue jump and is
 * threaded to the header, never to L. Every exception entry meeting
 * [body, L] covers it or lies inside it with its handler (K87's balance);
 * 3.6/3.7 keep two-byte spellings. Charges `s->work`. */
bool py_k89_else_latch(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t body, uint32_t tail,
    uint32_t target, uint32_t end);
/* K89: inside the first arm of such an if/else (the range ends at `end`, the
 * arm's threaded exit `JUMP_ABSOLUTE header`), the unconditional jump at
 * `tail` to the latch L behind `end` is that arm's own join: the end of the
 * enclosing arm, reached one hop early. */
bool py_k89_latch_join(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t tail, uint32_t end);
/* K89: py_shape_loop_join for a 3.6-3.9 loop body with try/except
 * (regions.c calls it only where py_k89_else_latch proved the else suite)
 * statements. The if/else at `first` joins at the loop latch `join`: every
 * path in [first, end) reaches the latch, a jump to the header (a threaded
 * exit of an arm or a try statement inside it), a return/raise, or the
 * re-raise of a handler dispatch (END_FINALLY). A try/except setup
 * (3.6/3.7 SETUP_EXCEPT, 3.8 SETUP_FINALLY into its dispatch) continues on
 * both edges; any other block setup, any backward or outside edge, refuses.
 * Charges `s->work`. */
bool py_k89_loop_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const struct py_loop *loop);
/* K89: K87's dead source (3.6-3.8) behind a raise. `pc` starts a
 * line of the unreachable run that py_k87_dead_split proved to be source
 * (its line marker, no setup/generator machinery, no unthreaded test in the
 * object) directly behind RAISE_VARARGS (the peephole pass removes the
 * statements behind a RETURN_VALUE up to the next block start), and no statement
 * owns it yet: recovery continues there as in reachable code, so the dead
 * statements are printed behind the terminal one in the same suite (the
 * 3.6-3.8 compilers keep them). */
bool py_k89_dead_resume(const py_code *c, uint32_t pc);
/* K89: py_legacy_threaded_target for protected loop bodies. A plain test
 * (POP_JUMP_IF_FALSE/TRUE) at `pc` inside the first arm of such an if/else
 * (the range ends at `end`, the arm's threaded exit `JUMP_ABSOLUTE header`)
 * that names the latch L behind `end` was threaded one hop: it names the end
 * of the range. Returns `end`, or PY_NO_INDEX. Same balance as above. */
uint32_t py_k89_threaded_latch(py_source *s, const py_code *c, const struct py_loop *loop, uint32_t pc, uint32_t end);
#endif
