/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_protected_loops.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "check %u failed at %d: %s\n", checks, __LINE__, #x); return 1; } } while (0)
int main(void)
{
    unsigned checks = 0;
    py_source s = {0};
    py_code c = {0};
    py_op ops[24] = {0};
    py_exception entry = {4, 6, 12, 1, 0, 1};
    py_try_region r = {0};
    exception_handler h = {0};
    py_loop loop = {1, 11, 11, 8, PY_NO_INDEX, PY_NO_INDEX, 1, 1, NULL};
    s.work = 1000000;
    xdc_arena_init(&s.arena, 1024u * 1024u);
    c.view.mode = XXBYTE_PYTHON_MODE(3, 12); c.norm.ops = ops; c.norm.count = 24;
    c.exceptions = &entry; c.exception_count = 1; c.tries = &r;
    c.expression_base = 1;
    r.first = 4; r.protected_end = 6; r.dispatch = 12; r.after = 21; r.depth = 1; r.handlers = &h;
    h.first = 16; h.pop = 16; h.tail = 17; h.end = 18;
    ops[1].id = OP(FOR_ITER); ops[1].target = 9;
    ops[2].id = OP(STORE_FAST); ops[3].id = OP(NOP); ops[4].id = OP(LOAD_FAST); ops[5].id = OP(CALL);
    ops[6].id = OP(SWAP); ops[6].arg = 2; ops[7].id = OP(POP_TOP);
    ops[8].id = OP(RETURN_VALUE); ops[8].flags = PY_STOP;
    ops[17].id = OP(JUMP_BACKWARD); ops[17].flags = PY_JUMP; ops[17].target = 1;
    CHECK(py_protected_loop_for(&s, &c, 1));
    CHECK(py_protected_loop_return(&s, &c, &loop, 6, 9));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 10); CHECK(!py_protected_loop_for(&s, &c, 1));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 14); CHECK(!py_protected_loop_for(&s, &c, 1));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 11); CHECK(py_protected_loop_for(&s, &c, 1));
    c.norm.generator = true; CHECK(!py_protected_loop_for(&s, &c, 1)); c.norm.generator = false;
    h.pop = 17; CHECK(!py_protected_loop_for(&s, &c, 1)); h.pop = 16;
    r.depth = 0; CHECK(!py_protected_loop_for(&s, &c, 1)); r.depth = 1;
    ops[17].id = OP(JUMP_BACKWARD_NO_INTERRUPT); CHECK(!py_protected_loop_for(&s, &c, 1)); ops[17].id = OP(JUMP_BACKWARD);
    ops[17].target = 2; CHECK(!py_protected_loop_for(&s, &c, 1)); ops[17].target = 1;
    ops[5].id = OP(JUMP_FORWARD); ops[5].flags = PY_JUMP; ops[5].target = 23;
    CHECK(!py_protected_loop_for(&s, &c, 1)); ops[5].id = OP(CALL); ops[5].flags = 0;
    ops[6].arg = 3; CHECK(!py_protected_loop_return(&s, &c, &loop, 6, 9)); ops[6].arg = 2;
    entry.depth = 0; CHECK(!py_protected_loop_return(&s, &c, &loop, 6, 9)); entry.depth = 1;
    entry.lasti = 1; CHECK(!py_protected_loop_return(&s, &c, &loop, 6, 9)); entry.lasti = 0;
    entry.end = 7; CHECK(!py_protected_loop_return(&s, &c, &loop, 6, 9)); entry.end = 6;
    c.expression_base = 2; CHECK(!py_protected_loop_return(&s, &c, &loop, 6, 9)); c.expression_base = 1;
    loop.parent = &loop; CHECK(!py_protected_loop_return(&s, &c, &loop, 6, 9)); loop.parent = NULL;
    r.active = true; CHECK(py_protected_loop_handler(&s, &c, &loop, 17));
    r.active = false; CHECK(!py_protected_loop_handler(&s, &c, &loop, 17));
    CHECK(!py_protected_loop_return(&s, &c, &loop, 6, 8));
    s.work = 0; CHECK(!py_protected_loop_for(&s, &c, 1)); s.work = 1000000;
    memset(ops, 0, sizeof(ops));
    c.expression_base = 0; r.first = 3; r.protected_end = 5; r.dispatch = 9; r.depth = 0;
    h.first = 14; h.end = 17; h.effectful_tail = false;
    ops[16].id = OP(RETURN_VALUE); ops[16].flags = PY_STOP;
    ops[1].id = ops[2].id = OP(NOP);
    ops[5].id = OP(LOAD_FAST); ops[6].id = OP(CALL); ops[7].id = OP(POP_TOP);
    ops[8].id = OP(JUMP_BACKWARD); ops[8].flags = PY_JUMP; ops[8].target = 2;
    entry = (py_exception){3, 5, 9, 0, 0, 1};
    loop.form = 3; loop.latch = 8;
    CHECK(py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9));
    ops[8].id = OP(JUMP_BACKWARD_NO_INTERRUPT); CHECK(!py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9)); ops[8].id = OP(JUMP_BACKWARD);
    entry.end = 6; CHECK(!py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9)); entry.end = 5;
    entry.target = 6; CHECK(!py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9)); entry.target = 9;
    ops[6].flags = PY_JUMP; CHECK(!py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9)); ops[6].flags = 0;
    ops[16].id = OP(NOP); CHECK(!py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9)); ops[16].id = OP(RETURN_VALUE);
    r.depth = 1; CHECK(!py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9)); r.depth = 0;
    h.effectful_tail = true; CHECK(!py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9)); h.effectful_tail = false;
    s.work = 0; CHECK(!py_protected_loop_continuation(&s, &c, &r, &loop, 5, 9));
    printf("protected loop checks: %u\n", checks);
    return 0;
}
