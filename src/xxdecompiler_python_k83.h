/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K83_H
#define XDC_PYTHON_K83_H
#include "xxdecompiler_python_source.h"
/* K83: the complete 3.6/3.7 async-for protocol around the GET_ANEXT at `anext`
 * (SETUP_EXCEPT head, await triple, target, POP_BLOCK and jump to the body,
 * StopAsyncIteration handler, latch, five-instruction cleanup). On success
 * the protocol instructions are marked in `hidden`, every body jump to the
 * head is retargeted to `anext`, and `*finish` is the instruction behind the
 * cleanup (the loop exit), below `limit`. Every fact is checked before the
 * first change: on any other shape it fails without changes. Called once per
 * GET_ANEXT (the step is a FOR_ITER afterwards). */
bool py_k83_legacy_anext(py_source *s, py_code *c, uint32_t anext, uint32_t limit, uint8_t *hidden, uint32_t *finish);
/* K83: 3.6 computes co_stacksize with its own path effects (a SETUP_EXCEPT
 * adds six slots on both edges); a code object with a recognized legacy
 * async-for or awaited asynchronous iterator proves its stacksize by the
 * exact 3.6 raw replay. 3.6 only; the scan charges the dataflow `work`. */
bool py_k83_async_stacksize(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *a, uint64_t *work);
/* K83: the compiler latch of a recognized 3.6/3.7 async for: the plain
 * JUMP_ABSOLUTE back to the iteration step right before the five hidden
 * cleanup instructions that end at the loop exit. With `latch` ==
 * PY_NO_INDEX the latch is located and must already be marked inaccessible
 * (PY_LEGACY_DEAD). */
bool py_k83_async_latch(py_source *s, const py_code *c, uint32_t header, uint32_t latch);
/* K83: marks PY_LEGACY_DEAD every unreachable block that is the latch of a
 * recognized 3.6/3.7 async for whose body ends with a terminal statement
 * (break, return, raise or a jump), followed only by the hidden cleanup up
 * to the loop exit. Behind a return the latch must have been a block start
 * (named by a jump to the step or an inner SETUP_LOOP): the 3.6/3.7 pass
 * removes it otherwise. The loop recovery owns that latch (py_k75_for_latch). */
void py_k83_dead_async_latches(py_source *s, py_code *c, const py_cfg *g);
/* K83: a recovered 3.6-3.8 generator, coroutine or asynchronous generator
 * whose only protected regions are try/except statements (3.6/3.7
 * SETUP_EXCEPT, 3.8 SETUP_FINALLY into an exception match or bare handler;
 * no finally, with or async with block): the compiler spells yield, yield
 * from and await there as plain stack instructions, exactly as in an
 * ordinary function, and no cleanup protocol runs on a suspension path. */
bool py_k83_suspension_except(py_source *s, const py_code *c);
/* K83: 3.6 awaits the asynchronous iterator: GET_AITER is followed by
 * LOAD_CONST None; YIELD_FROM in a coroutine or asynchronous generator (3.7
 * dropped the await). The pair belongs to the GET_AITER. */
bool py_k83_aiter_await(py_source *s, const py_code *c, uint32_t aiter);
/* K83: a 3.6 GET_AITER without its hidden await (py_k83_aiter_await did not
 * prove it): 3.6 never emits one. */
bool py_k83_aiter_unawaited(const py_code *c, uint32_t pc);
/* K83: the else suite of a 3.6/3.7 async for statement (legacy block
 * adapter): the loop's POP_BLOCK follows the StopAsyncIteration cleanup and
 * the latch, and the suite up to the SETUP_LOOP target is straight-line code
 * of the enclosing scope, as py_k78_protected_else requires of a for loop. */
bool py_k83_protected_else(const py_norm *n, const uint32_t *scope, const uint32_t *pop, uint32_t setup, size_t *work);
#endif
