/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K79_H
#define XXDECOMPILER_PYTHON_K79_H
#include "xxdecompiler_python_source.h"
struct py_try_region;
struct py_loop;

/* K79: loops that contain protected code, CPython 3.10-3.13.
 *
 * Every K79 admission marks its code object. A marked code object must pass
 * py_k79_final after all other proofs: its layout rules hold for every
 * loop exit and handler exit of the recovered tree, not only for the shape
 * that was admitted, and the tree may not contain the decision shapes whose
 * jump routing the reducers do not prove in protected code (nested
 * conditionals with an else arm, negated membership tests, 3.11 left-nested
 * boolean values). Unmarked code objects are not judged by py_k79_final. */

/* 3.12/3.13: a `while x is [not] None:` test in code that owns exception
 * entries may carry its operand origin, so the rotated-loop proofs can
 * compare the cloned latch test (K42 allows this for unprotected code).
 * Only for the entry test at pc of a rotated loop: the instructions from
 * origin to pc are repeated in front of the same raw test, which is followed
 * by the raw interruptible latch to pc + 1 (opcode, operand, flags, raw
 * opcode and raw operand of every repeated instruction). Marks the code
 * object. */
bool py_k79_none_origin(py_source *s, const py_code *c, uint32_t pc, uint32_t origin);

/* Rotated while loop whose condition edges each own a compiler-cloned
 * implicit `return None` (py_loop_history). The copies lie in
 * [normal, finish). The compilers give every predecessor of such a line-less
 * exit its own copy, so each copy has exactly one incoming edge: an entry test
 * in [first, body) or a latch test in [tail, latch]. Any other jump or
 * exception target inside the copies is not compiler output. Judged on
 * 3.12/3.13 (3.10/3.11 share such exits between edges); false refuses. */
bool py_k79_cloned_exits(py_source *s, const py_code *c, uint32_t first, uint32_t body, uint32_t tail,
    uint32_t latch, uint32_t normal, uint32_t finish);

/* 3.12/3.13: a try in `while True:` whose out-of-line handler block starts
 * exactly at the loop's exclusive end (the loop ends the ordinary code of
 * the frame, so no exit code separates the latch from the handlers). The
 * existing bounds accept handlers behind the loop range only. Requires: the
 * raw interruptible latch in front of PUSH_EXC_INFO, the try directly in the
 * loop (same stack floor), every handler either ending with a frame exit or
 * being closed by one interruptible jump to the loop header, no other edge
 * leaving the handler block and none entering it. The statements between
 * the protected range and the latch stay behind the try in the loop.
 * Marks the code object. */
bool py_k79_forever_try(py_source *s, const py_code *c, const struct py_try_region *r, const struct py_loop *loop,
    uint32_t bound, uint32_t end);

/* 3.12/3.13: in the terminal `for` proof of protected_loops.c a normal path
 * may also leave through `break`: the raw POP_TOP of the iterator followed
 * by a raw JUMP_FORWARD behind the loop. Does not mark: py_protected_loop_for
 * marks through py_k79_admit when the whole terminal proof succeeds. */
bool py_k79_for_break(py_source *s, const py_code *c, uint32_t header, uint32_t pc);

/* 3.12/3.13: the protected suite of a try directly in a `for` body ends
 * with `return <value>`: the value is computed inside the protected range
 * and the unprotected SWAP 2, POP_TOP, RETURN_VALUE behind it drops the
 * iterator. protected_loops.c extends the suite over that triple for a
 * terminal `for` only; this is the same extension for a `for` that K71's
 * iterator-return proof accepts (py_k71_for_return: one iterator, raw
 * spelling, stack depth two, no entry or jump into the triple). An entry of
 * this try must end exactly at pc. Marks the code object. */
bool py_k79_try_return(py_source *s, py_code *c, const struct py_try_region *r, const struct py_loop *loop,
    uint32_t pc, uint32_t end);

/* 3.11: `try: B except ...: H else: E` as the last statement of a loop body
 * with inline handlers. The normal exit of the statement (the jump over the
 * handlers) is threaded into the loop latch: the instruction in front of
 * the dispatch block is the raw interruptible jump to the loop header and
 * the handler block ends the loop body. The existing bounds know this only
 * without an else suite. True when [protected_end, normal_end - 1) is the
 * else suite and normal_end - 1 the latch. Marks the code object. */
bool py_k79_else_latch(py_source *s, const py_code *c, const struct py_try_region *r, const struct py_loop *loop,
    uint32_t protected_end, uint32_t normal_end, uint32_t end);

/* Marks the code object for a caller whose own proof used a K79 admission
 * that does not mark by itself (py_k79_for_break). False on allocation failure. */
bool py_k79_admit(py_source *s, const py_code *c);

/* Clears the mark when a recovery attempt of the code object starts. */
void py_k79_begin(py_source *s, const py_code *c);

/* Final layout proof of a marked code object; true for unmarked ones. */
bool py_k79_final(py_source *s, py_code *c);
#endif
