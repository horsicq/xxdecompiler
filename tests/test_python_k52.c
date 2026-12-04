/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k52.h"
#include "xxdecompiler_python_cleanup.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "check %u failed at %d: %s\n", checks, __LINE__, #x); return 1; } } while (0)
#define COUNT 28u
static py_op ops[COUNT];
static py_exception entries[8];
static uint8_t skip[COUNT];
static xxdecompiler_unit_code_result result;
static py_source s;
static py_code c;
static py_try_region region;
static exception_handler handler;
static struct py_cleanup_region cleanup;
static void op(uint32_t at, uint32_t id, uint32_t flags, uint32_t target, uint32_t arg)
{
    memset(ops + at, 0, sizeof(ops[at]));
    ops[at].id = id; ops[at].flags = flags; ops[at].arg = arg;
    ops[at].target = flags & (PY_JUMP | PY_SETUP) ? target : PY_NO_INDEX;
    ops[at].restore_target = PY_NO_INDEX;
}
static void reset(uint32_t count, uint32_t mode)
{
    memset(&s, 0, sizeof(s)); memset(&c, 0, sizeof(c)); memset(&result, 0, sizeof(result));
    memset(skip, 0, sizeof(skip)); memset(entries, 0, sizeof(entries));
    memset(&region, 0, sizeof(region)); memset(&handler, 0, sizeof(handler)); memset(&cleanup, 0, sizeof(cleanup));
    for (uint32_t i = 0; i < COUNT; i++) op(i, OP(NOP), 0, 0, 0);
    s.work = 1000000;
    c.view.mode = mode;
    c.norm.ops = ops; c.norm.count = count;
    c.exceptions = entries; c.exc_skip = skip; c.result = &result;
}
/* try: `if a: b; return K` / marker / continuation; out-of-line handler.
 *  0 NOP                     try marker
 *  1 LOAD_FAST               protected suite [1, 5)
 *  2 POP_JUMP_IF_FALSE 7
 *  3 LOAD_FAST
 *  4 POP_TOP
 *  5 LOAD_CONST              the arm's constant return: not protected
 *  6 RETURN_VALUE
 *  7 NOP                     suite-end marker, target of the test
 *  8 LOAD_FAST               continuation, joined by the handler
 *  9 RETURN_VALUE
 * 10 PUSH_EXC_INFO           dispatch
 * 11 POP_TOP
 * 12 POP_EXCEPT
 * 13 JUMP_BACKWARD 8
 * 14 COPY 3
 * 15 POP_EXCEPT
 * 16 RERAISE 1 */
static void build_try(uint32_t mode)
{
    reset(17, mode);
    op(1, OP(LOAD_FAST), 0, 0, 0);
    op(2, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 7, 0);
    op(3, OP(LOAD_FAST), 0, 0, 0);
    op(4, OP(POP_TOP), 0, 0, 0);
    op(5, OP(LOAD_CONST), 0, 0, 1);
    op(6, OP(RETURN_VALUE), PY_STOP, 0, 0);
    op(8, OP(LOAD_FAST), 0, 0, 0);
    op(9, OP(RETURN_VALUE), PY_STOP, 0, 0);
    op(10, OP(PUSH_EXC_INFO), 0, 0, 0);
    op(11, OP(POP_TOP), 0, 0, 0);
    op(12, OP(POP_EXCEPT), 0, 0, 0);
    op(13, OP(JUMP_BACKWARD), PY_JUMP, 8, 0);
    op(14, OP(COPY), 0, 0, 3);
    op(15, OP(POP_EXCEPT), 0, 0, 0);
    op(16, OP(RERAISE), PY_STOP, 0, 1);
    entries[0] = (py_exception){1, 5, 10, 0, 0, 1};
    entries[1] = (py_exception){10, 12, 14, 1, 1, 1};
    c.exception_count = 2;
    handler.first = 11; handler.end = 14;
    region.first = 1; region.protected_end = 5; region.dispatch = 10; region.cleanup = 14; region.after = 17;
    region.handlers = &handler;
}
static uint32_t tail(uint32_t normal_end, uint32_t *marker)
{
    return py_k52_try_tail(&s, &c, &region, 5, normal_end, marker);
}
/* with: a try ends the suite; its handler is out of line.
 *  0 BEFORE_WITH
 *  1 POP_TOP                 with entry {1, 2}
 *  2 NOP
 *  3 LOAD_FAST               try suite [3, 5)
 *  4 POP_TOP
 *  5..9 LOAD_CONST x3, CALL, POP_TOP     normal exit call
 * 10 LOAD_CONST; 11 RETURN_VALUE
 * 12 PUSH_EXC_INFO           try dispatch
 * 13 POP_TOP
 * 14 POP_EXCEPT
 * 15 JUMP_BACKWARD 5
 * 16 COPY 3; 17 POP_EXCEPT; 18 RERAISE 1  try unwind
 * 19 PUSH_EXC_INFO           manager handler
 * 20 WITH_EXCEPT_START; 21 POP_JUMP_IF_TRUE 23; 22 RERAISE 2
 * 23 POP_TOP                 suppression epilogue (shortened)
 * 24 LOAD_FAST               resumed statement
 * 25 RETURN_VALUE */
static void build_with(uint32_t mode)
{
    reset(26, mode);
    op(0, OP(BEFORE_WITH), 0, 0, 0);
    op(1, OP(POP_TOP), 0, 0, 0);
    op(3, OP(LOAD_FAST), 0, 0, 0);
    op(4, OP(POP_TOP), 0, 0, 0);
    for (uint32_t i = 5; i < 8; i++) op(i, OP(LOAD_CONST), 0, 0, 0);
    op(8, OP(CALL), 0, 0, 2);
    op(9, OP(POP_TOP), 0, 0, 0);
    op(10, OP(LOAD_CONST), 0, 0, 0);
    op(11, OP(RETURN_VALUE), PY_STOP, 0, 0);
    op(12, OP(PUSH_EXC_INFO), 0, 0, 0);
    op(13, OP(POP_TOP), 0, 0, 0);
    op(14, OP(POP_EXCEPT), 0, 0, 0);
    op(15, OP(JUMP_BACKWARD), PY_JUMP, 5, 0);
    op(16, OP(COPY), 0, 0, 3);
    op(17, OP(POP_EXCEPT), 0, 0, 0);
    op(18, OP(RERAISE), PY_STOP, 0, 1);
    op(19, OP(PUSH_EXC_INFO), 0, 0, 0);
    op(20, OP(WITH_EXCEPT_START), 0, 0, 0);
    op(21, OP(POP_JUMP_IF_TRUE), PY_JUMP | PY_COND | PY_POP, 23, 0);
    op(22, OP(RERAISE), PY_STOP, 0, 2);
    op(23, OP(POP_TOP), 0, 0, 0);
    op(24, OP(LOAD_FAST), 0, 0, 0);
    op(25, OP(RETURN_VALUE), PY_STOP, 0, 0);
    entries[0] = (py_exception){1, 2, 19, 1, 1, 1};
    entries[1] = (py_exception){3, 5, 12, 1, 0, 1};
    entries[2] = (py_exception){12, 14, 16, 2, 1, 1};
    entries[3] = (py_exception){14, 19, 19, 1, 1, 1};
    c.exception_count = 4;
}
static uint32_t nested(uint32_t *dispatch)
{
    size_t cursor = 0;
    *dispatch = PY_NO_INDEX;
    return py_k52_with_nested_exit(&s, &c, 1, 19, 1, &cursor, dispatch);
}
/* finally around `if a: try: b except: pass` and `d`.
 *  0 NOP
 *  1 LOAD_FAST               finally entry {1, 3}
 *  2 POP_JUMP_IF_FALSE 6
 *  3 NOP                     nested try marker
 *  4 LOAD_FAST               nested try suite [4, 6)
 *  5 POP_TOP
 *  6 LOAD_FAST               `d`: finally entry {6, 8}
 *  7 POP_TOP
 *  8 LOAD_FAST; 9 POP_TOP    normal cleanup copy
 * 10 LOAD_CONST; 11 RETURN_VALUE
 * 12 PUSH_EXC_INFO           nested dispatch
 * 13 POP_TOP
 * 14 POP_EXCEPT              finally entry {14, 16}
 * 15 JUMP_BACKWARD 6
 * 16 COPY 3; 17 POP_EXCEPT; 18 RERAISE 1   nested unwind: finally entry {16, 19}
 * 19 PUSH_EXC_INFO           finally dispatch
 * 20 LOAD_FAST; 21 POP_TOP; 22 RERAISE 0
 * 23 COPY 3; 24 POP_EXCEPT; 25 RERAISE 1 */
static void build_finally(uint32_t mode)
{
    reset(26, mode);
    op(1, OP(LOAD_FAST), 0, 0, 0);
    op(2, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 6, 0);
    op(4, OP(LOAD_FAST), 0, 0, 0);
    op(5, OP(POP_TOP), 0, 0, 0);
    op(6, OP(LOAD_FAST), 0, 0, 0);
    op(7, OP(POP_TOP), 0, 0, 0);
    op(8, OP(LOAD_FAST), 0, 0, 0);
    op(9, OP(POP_TOP), 0, 0, 0);
    op(10, OP(LOAD_CONST), 0, 0, 0);
    op(11, OP(RETURN_VALUE), PY_STOP, 0, 0);
    op(12, OP(PUSH_EXC_INFO), 0, 0, 0);
    op(13, OP(POP_TOP), 0, 0, 0);
    op(14, OP(POP_EXCEPT), 0, 0, 0);
    op(15, OP(JUMP_BACKWARD), PY_JUMP, 6, 0);
    op(16, OP(COPY), 0, 0, 3);
    op(17, OP(POP_EXCEPT), 0, 0, 0);
    op(18, OP(RERAISE), PY_STOP, 0, 1);
    op(19, OP(PUSH_EXC_INFO), 0, 0, 0);
    op(20, OP(LOAD_FAST), 0, 0, 0);
    op(21, OP(POP_TOP), 0, 0, 0);
    op(22, OP(RERAISE), PY_STOP, 0, 0);
    op(23, OP(COPY), 0, 0, 3);
    op(24, OP(POP_EXCEPT), 0, 0, 0);
    op(25, OP(RERAISE), PY_STOP, 0, 1);
    entries[0] = (py_exception){1, 3, 19, 0, 0, 1};
    entries[1] = (py_exception){4, 6, 12, 0, 0, 1};
    entries[2] = (py_exception){6, 8, 19, 0, 0, 1};
    entries[3] = (py_exception){12, 14, 16, 1, 1, 1};
    entries[4] = (py_exception){14, 16, 19, 0, 0, 1};
    entries[5] = (py_exception){16, 19, 19, 0, 0, 1};
    entries[6] = (py_exception){19, 23, 23, 1, 1, 1};
    c.exception_count = 7;
    cleanup.dispatch = 19; cleanup.depth = 0; cleanup.body_first = 1; cleanup.first = 0;
}
int main(void)
{
    unsigned checks = 0;
    uint32_t marker, dispatch;
    const uint32_t M311 = XXBYTE_PYTHON_MODE(3, 11), M312 = XXBYTE_PYTHON_MODE(3, 12), M313 = XXBYTE_PYTHON_MODE(3, 13);

    /* --- py_k52_try_tail --- */
    build_try(M312); CHECK(tail(8, &marker) == 8 && marker == 7);
    build_try(M311); CHECK(tail(8, &marker) == 8 && marker == 7);
    build_try(M313); CHECK(tail(8, &marker) == 8 && marker == 7);
    /* 3.11 to 3.14 only. */
    build_try(XXBYTE_PYTHON_MODE(3, 10)); CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(XXBYTE_PYTHON_MODE(3, 14)); CHECK(tail(8, &marker) == 8 && marker == 7);
    build_try(XXBYTE_PYTHON_MODE(3, 15)); CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(XXBYTE_PYTHON_MODE(3, 9)); CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    /* No jump of the suite leaves the protected range: nothing to prove. */
    build_try(M312); ops[2].target = 5; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); ops[2].target = 4; CHECK(tail(8, &marker) == 5);
    /* A jump beyond the normal range is not an exit of this suite. */
    build_try(M312); ops[2].target = 9; CHECK(tail(8, &marker) == 5);
    /* An effect in the run: a load that is not a returned constant, a store, a call. */
    build_try(M312); ops[5].id = OP(LOAD_FAST); CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); ops[5].id = OP(STORE_FAST); CHECK(tail(8, &marker) == 5);
    build_try(M312); op(6, OP(POP_TOP), 0, 0, 0); CHECK(tail(8, &marker) == 5);
    build_try(M312); op(5, OP(CALL), 0, 0, 0); CHECK(tail(8, &marker) == 5);
    /* A small-integer return is a constant return on 3.14 only. */
    build_try(XXBYTE_PYTHON_MODE(3, 14)); ops[5].id = OP(LOAD_SMALL_INT); CHECK(tail(8, &marker) == 8 && marker == 7);
    build_try(M313); ops[5].id = OP(LOAD_SMALL_INT); CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    /* A returning arm whose value was computed inside the protected range. */
    build_try(M312); op(5, OP(RETURN_VALUE), PY_STOP, 0, 0); op(6, OP(NOP), 0, 0, 0); CHECK(tail(8, &marker) == 8 && marker == 7);
    /* A jump to the join alone, across the marker, is left to the established recovery. */
    build_try(M312); ops[2].target = 8; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); ops[2].target = 8; op(5, OP(NOP), 0, 0, 0); op(6, OP(NOP), 0, 0, 0); CHECK(tail(8, &marker) == 5);
    /* R3: the arm's constant return directly in front of a join on the
     * marker NOP that one edge enters: the handlers would share the marker
     * (no source spells it; mutant try_handler_joins_marker in test_r3.py). */
    build_try(M312); CHECK(tail(7, &marker) == 5 && marker == PY_NO_INDEX);
    /* A loop that ends the suite: its latch stands in front of the join the handler shares. */
    build_try(M312); ops[2].target = 8;
    for (uint32_t i = 5; i < 8; i++) op(i, OP(JUMP_BACKWARD), PY_JUMP, 1, 0);
    CHECK(tail(8, &marker) == 8 && marker == PY_NO_INDEX);
    /* The latch leaves the suite, the run is entered behind the latch, or the continuation is terminal. */
    build_try(M312); ops[2].target = 8;
    for (uint32_t i = 5; i < 8; i++) op(i, OP(JUMP_BACKWARD), PY_JUMP, i == 6 ? 0u : 1u, 0);
    CHECK(tail(8, &marker) == 5);
    build_try(M312); op(5, OP(JUMP_BACKWARD), PY_JUMP, 1, 0); op(6, OP(NOP), 0, 0, 0); CHECK(tail(8, &marker) == 5);
    build_try(M312); ops[2].target = 10;
    for (uint32_t i = 5; i < 10; i++) op(i, OP(JUMP_BACKWARD), PY_JUMP, 1, 0);
    ops[13].target = 10; CHECK(tail(10, &marker) == 5);
    build_try(M312); ops[2].target = 8;
    for (uint32_t i = 5; i < 8; i++) op(i, OP(JUMP_FORWARD), PY_JUMP, 8, 0);
    CHECK(tail(8, &marker) == 5);
    build_try(M312); ops[2].target = 8;
    for (uint32_t i = 5; i < 8; i++) op(i, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 1, 0);
    CHECK(tail(8, &marker) == 5);
    /* Claimed machinery, suspension plumbing and cleanup gaps close the run. */
    build_try(M312); skip[5] = 1; CHECK(tail(8, &marker) == 5);
    build_try(M312); skip[6] = 1; CHECK(tail(8, &marker) == 5);
    build_try(M312); ops[6].flags |= PY_GEN_SKIP; CHECK(tail(8, &marker) == 5);
    build_try(M312); ops[5].cleanup_gap = true; CHECK(tail(8, &marker) == 5);
    build_try(M312); ops[5].gen_gap = true; CHECK(tail(8, &marker) == 5);
    /* A claimed or flagged marker is not this suite's end marker. */
    build_try(M312); skip[7] = 1; CHECK(tail(8, &marker) == 7 && marker == PY_NO_INDEX);
    /* The handler (or any code outside the suite) enters the run. */
    build_try(M312); ops[13].target = 7; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); ops[13].target = 5; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); ops[13].target = 6; CHECK(tail(8, &marker) == 5);
    build_try(M312); op(0, OP(JUMP_FORWARD), PY_JUMP, 7, 0); CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); op(0, OP(SETUP_FINALLY), PY_SETUP, 5, 0); CHECK(tail(8, &marker) == 5);
    /* The handler may join at the continuation behind the run. */
    build_try(M312); ops[13].target = 8; CHECK(tail(8, &marker) == 8 && marker == 7);
    /* Table entries: the suite's own handler, a foreign handler, a handler
     * target inside the run are refused; an enclosing protection is not. */
    build_try(M312); entries[2] = (py_exception){5, 7, 10, 0, 0, 1}; c.exception_count = 3; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); entries[2] = (py_exception){5, 7, 14, 0, 0, 1}; c.exception_count = 3; CHECK(tail(8, &marker) == 5);
    build_try(M312); entries[2] = (py_exception){7, 8, 14, 0, 0, 1}; c.exception_count = 3; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); entries[2] = (py_exception){3, 7, 14, 0, 0, 1}; c.exception_count = 3; CHECK(tail(8, &marker) == 5);
    build_try(M312); entries[2] = (py_exception){1, 6, 14, 0, 0, 1}; c.exception_count = 3; CHECK(tail(8, &marker) == 5);
    build_try(M312); entries[1].target = 6; CHECK(tail(8, &marker) == 5);
    build_try(M312); entries[1].target = 7; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); entries[2] = (py_exception){1, 9, 14, 0, 0, 1}; c.exception_count = 3; CHECK(tail(8, &marker) == 8 && marker == 7);
    build_try(M312); entries[2] = (py_exception){0, 8, 14, 0, 0, 1}; c.exception_count = 3; CHECK(tail(8, &marker) == 8 && marker == 7);
    /* Without a marker the reached constant return is a statement of the suite. */
    build_try(M312); op(7, OP(LOAD_CONST), 0, 0, 2); op(8, OP(RETURN_VALUE), PY_STOP, 0, 0); op(9, OP(NOP), 0, 0, 0);
    ops[13].target = 9; CHECK(tail(10, &marker) == 9 && marker == PY_NO_INDEX);
    /* A normal range that reaches behind the dispatch, an empty one, exhausted work. */
    build_try(M312); CHECK(tail(11, &marker) == 5);
    build_try(M312); CHECK(tail(5, &marker) == 5);
    build_try(M312); region.first = 5; CHECK(tail(8, &marker) == 5);
    build_try(M312); s.work = 0; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); s.work = 6; CHECK(tail(8, &marker) == 5 && marker == PY_NO_INDEX);
    build_try(M312); c.exc_skip = NULL; CHECK(tail(8, &marker) == 5);

    /* --- py_k52_with_nested_exit / py_k52_with_final_exit --- */
    build_with(M312); CHECK(nested(&dispatch) == 5 && dispatch == 12);
    build_with(M313); CHECK(nested(&dispatch) == 5 && dispatch == 12);
    {
        size_t cursor = 0;
        build_with(M312);
        CHECK(py_k52_with_nested_exit(&s, &c, 1, 19, 1, &cursor, &dispatch) == 5);
        CHECK(py_k52_with_nested_exit(&s, &c, 1, 19, 1, &cursor, &dispatch) == PY_NO_INDEX);
    }
    build_with(XXBYTE_PYTHON_MODE(3, 10)); CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(XXBYTE_PYTHON_MODE(3, 14)); CHECK(nested(&dispatch) == 5 && dispatch == 12);
    build_with(XXBYTE_PYTHON_MODE(3, 15)); CHECK(nested(&dispatch) == PY_NO_INDEX);
    /* The try is at another depth, is a lasti entry or has no handler block. */
    build_with(M312); entries[1].depth = 2; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[1].depth = 0; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[1].lasti = 1; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); ops[12].id = OP(NOP); CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[1].first = 0; CHECK(nested(&dispatch) == PY_NO_INDEX);
    /* Its handler does not unwind through the exact epilogue. */
    build_with(M312); entries[2].target = 13; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); ops[16].arg = 2; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); ops[18].arg = 0; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[2].lasti = 0; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[2].depth = 1; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[2].first = 13; CHECK(nested(&dispatch) == PY_NO_INDEX);
    /* The epilogue does not unwind into this manager at its depth. */
    build_with(M312); entries[3].end = 18; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[3].first = 17; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[3].depth = 2; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[3].lasti = 0; CHECK(nested(&dispatch) == PY_NO_INDEX);
    build_with(M312); entries[3].target = 23; CHECK(nested(&dispatch) == PY_NO_INDEX);
    /* A later piece of the same try: its protected range does not end here. */
    build_with(M312); entries[4] = (py_exception){9, 10, 12, 1, 0, 1}; c.exception_count = 5; CHECK(nested(&dispatch) == 10);
    build_with(M312); entries[4] = (py_exception){9, 10, 12, 1, 0, 1}; c.exception_count = 5; entries[1].first = 0;
    CHECK(nested(&dispatch) == 10 && dispatch == 12);
    build_with(M312); s.work = 0; CHECK(nested(&dispatch) == PY_NO_INDEX);
    /* The exit call is the suite's normal completion unless the manager still covers code behind it. */
    build_with(M312); CHECK(py_k52_with_final_exit(&s, &c, 5, 12, 19, 1));
    build_with(M312); entries[4] = (py_exception){10, 12, 19, 1, 1, 1}; c.exception_count = 5; CHECK(!py_k52_with_final_exit(&s, &c, 5, 12, 19, 1));
    build_with(M312); entries[4] = (py_exception){4, 6, 19, 1, 1, 1}; c.exception_count = 5; CHECK(!py_k52_with_final_exit(&s, &c, 5, 12, 19, 1));
    build_with(M312); CHECK(!py_k52_with_final_exit(&s, &c, 12, 12, 19, 1));
    build_with(M312); CHECK(!py_k52_with_final_exit(&s, &c, 5, 19, 19, 1));
    build_with(M312); s.work = 0; CHECK(!py_k52_with_final_exit(&s, &c, 5, 12, 19, 1));

    /* --- py_k52_with_return_resume --- */
    build_with(M312); CHECK(py_k52_with_return_resume(&s, &c, 0, 19, 24));
    build_with(XXBYTE_PYTHON_MODE(3, 10)); CHECK(py_k52_with_return_resume(&s, &c, 0, 19, 24));
    build_with(XXBYTE_PYTHON_MODE(3, 9)); CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 24));
    build_with(XXBYTE_PYTHON_MODE(3, 14)); CHECK(py_k52_with_return_resume(&s, &c, 0, 19, 24));
    build_with(XXBYTE_PYTHON_MODE(3, 15)); CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 24));
    /* The suite itself reaches the statement: it is not entered by the epilogue alone. */
    build_with(M312); op(4, OP(JUMP_FORWARD), PY_JUMP, 24, 0); CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 24));
    build_with(M312); op(2, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 24, 0); CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 24));
    /* A handler target, claimed machinery, plumbing or a position in front of the handler. */
    build_with(M312); entries[4] = (py_exception){3, 4, 24, 1, 0, 1}; c.exception_count = 5; CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 24));
    build_with(M312); skip[24] = 1; CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 24));
    build_with(M312); ops[24].flags |= PY_GEN_SKIP; CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 24));
    build_with(M312); CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 19));
    build_with(M312); CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 10));
    build_with(M312); CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 26));
    build_with(M312); s.work = 3; CHECK(!py_k52_with_return_resume(&s, &c, 0, 19, 24));

    /* --- py_k52_finally_resume --- */
    build_finally(M312); CHECK(py_k52_finally_resume(&s, &c, &cleanup, 3));   /* the nested try takes over */
    build_finally(M312); CHECK(py_k52_finally_resume(&s, &c, &cleanup, 16));  /* its handler returns into the suite */
    build_finally(M311); CHECK(py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M313); CHECK(py_k52_finally_resume(&s, &c, &cleanup, 16));
    build_finally(M312); CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 8));  /* a real exit: the cleanup copy follows */
    build_finally(XXBYTE_PYTHON_MODE(3, 10)); CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(XXBYTE_PYTHON_MODE(3, 14)); CHECK(py_k52_finally_resume(&s, &c, &cleanup, 16));
    build_finally(XXBYTE_PYTHON_MODE(3, 14)); CHECK(py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(XXBYTE_PYTHON_MODE(3, 15)); CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 16));
    build_finally(XXBYTE_PYTHON_MODE(3, 15)); CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); cleanup.with = true; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    /* The handler jumps to code this finally does not protect, or out of the suite. */
    build_finally(M312); ops[15].target = 8; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 16));
    build_finally(M312); ops[15].target = 4; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 16));
    build_finally(M312); ops[15].target = 0; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 16));
    build_finally(M312); entries[2].depth = 1; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 16));
    build_finally(M312); entries[2].lasti = 1; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 16));
    build_finally(M312); ops[15].flags |= PY_COND; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 16));
    /* The nested try does not unwind into this finally. */
    build_finally(M312); entries[5].end = 18; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); entries[5].depth = 1; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); entries[5].target = 23; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); entries[3].target = 13; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); ops[16].arg = 1; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); entries[1].depth = 1; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); entries[1].first = 5; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); entries[1].lasti = 1; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); ops[12].id = OP(NOP); CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    /* Bounds and exhausted work. */
    build_finally(M312); CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 0));
    build_finally(M312); CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 19));
    build_finally(M312); s.work = 0; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 3));
    build_finally(M312); s.work = 0; CHECK(!py_k52_finally_resume(&s, &c, &cleanup, 16));
    printf("k52 proof checks: %u\n", checks);
    return 0;
}
