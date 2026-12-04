/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k58.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr, "check %u line %d: %s\n", checks, __LINE__, #x); return 1; } } while (0)
static py_source s;
static py_code c;
static py_op ops[16];
static py_exception entry;
static py_try_region region;
static exception_handler handler;
static uint8_t reach[16];
static uint32_t queue[16];
static void build(void)
{
    memset(&s, 0, sizeof(s)); memset(&c, 0, sizeof(c)); memset(ops, 0, sizeof(ops));
    memset(&region, 0, sizeof(region)); memset(&handler, 0, sizeof(handler)); memset(reach, 0, sizeof(reach));
    s.work = 100000;
    c.norm.ops = ops; c.norm.count = 16; c.tries = &region; c.exceptions = &entry; c.exception_count = 1;
    c.view.mode = XXBYTE_PYTHON_MODE(3, 13); c.expression_base = 1;
    region.active = true; region.cleanup = 13; region.handlers = &handler;
    handler.first = 5; handler.end = 11;
    entry = (py_exception){5, 11, 13, 1, 1, 1};
    for (unsigned i = 0; i < 16; i++) { ops[i].id = ops[i].raw.id = OP(NOP); ops[i].target = PY_NO_INDEX; }
    ops[6].id = OP(POP_JUMP_IF_FALSE); ops[6].flags = PY_JUMP | PY_COND | PY_POP; ops[6].target = 9;
    ops[10].id = OP(RETURN_VALUE); ops[10].flags = PY_STOP;
    ops[13].id = ops[13].raw.id = OP(COPY); ops[13].arg = ops[13].raw_arg = 3;
    ops[14].id = ops[14].raw.id = OP(POP_EXCEPT);
    ops[15].id = ops[15].raw.id = OP(RERAISE); ops[15].arg = ops[15].raw_arg = 1;
    reach[0] = reach[1] = reach[2] = 1;
}
int main(void)
{
    unsigned checks = 0;
    build(); CHECK(py_k58_handler_components(&s, &c, reach, queue));
    CHECK(reach[5] == 2 && reach[6] == 2 && reach[9] == 2 && reach[10] == 2 && !reach[11]);
    CHECK(py_k58_handler_active(&s, &c, 14, 5));
    build(); region.active = false; CHECK(!py_k58_handler_active(&s, &c, 14, 5));
    build(); c.expression_base = 0; CHECK(!py_k58_handler_active(&s, &c, 14, 5));
    build(); entry.depth = 2; CHECK(!py_k58_handler_active(&s, &c, 14, 5));
    build(); entry.lasti = false; CHECK(!py_k58_handler_active(&s, &c, 14, 5));
    build(); entry.handler_items = 6; CHECK(!py_k58_handler_active(&s, &c, 14, 5));
    build(); entry.target = 12; CHECK(!py_k58_handler_active(&s, &c, 13, 5));
    build(); entry.first = 6; CHECK(!py_k58_handler_active(&s, &c, 14, 5));
    build(); handler.end = 5; CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); handler.end = 17; CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[13].raw_arg = 2; CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[15].raw_arg = 0; CHECK(!py_k58_handler_active(&s, &c, 14, 5));
    build(); reach[5] = 1; CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[6]);
    build(); ops[6].target = 14; CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[14]);
    build(); s.work = 0; CHECK(!py_k58_handler_components(&s, &c, reach, queue));
    build(); s.work = 0; CHECK(!py_k58_handler_active(&s, &c, 14, 5));
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 10); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 14); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[5].id = OP(LOAD_FAST_CHECK); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[2].id = OP(LOAD_FAST_CHECK); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[2].raw.id = OP(MAKE_FUNCTION); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[2].raw.id = OP(SET_FUNCTION_ATTRIBUTE); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[5].id = OP(UNARY_NOT); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[8].id = OP(JUMP_FORWARD); ops[8].raw.id = OP(JUMP_ABSOLUTE); ops[8].flags = PY_JUMP; ops[8].target = 10;
    CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[8].id = OP(JUMP_BACKWARD); ops[8].raw.id = OP(JUMP_FORWARD); ops[8].flags = PY_JUMP; ops[8].target = 7;
    CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[5].id = OP(COMPARE_OP); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); ops[5].id = OP(COMPARE_OP); ops[5].flags = PY_BOOL;
    CHECK(py_k58_handler_components(&s, &c, reach, queue) && reach[5] == 2);
    build(); ops[9].id = OP(POP_EXCEPT); CHECK(py_k58_handler_components(&s, &c, reach, queue) && !reach[5]);
    build(); CHECK(!py_k58_handler_active(&s, &c, 0, 5)); CHECK(!py_k58_handler_active(&s, &c, 14, 16));
    build(); ops[5].id = ops[8].id = OP(LOAD_CONST); ops[6].id = ops[9].id = OP(RETURN_VALUE);
    ops[5].raw.id = ops[6].raw.id = ops[8].raw.id = ops[9].raw.id = OP(RETURN_CONST);
    CHECK(py_k58_return_copy(&c, 5, 8));
    ops[5].raw.id = OP(LOAD_CONST); CHECK(!py_k58_return_copy(&c, 5, 8));
    ops[6].raw.id = OP(RETURN_VALUE); CHECK(!py_k58_return_copy(&c, 5, 8));
    ops[8].raw.id = OP(LOAD_CONST); ops[9].raw.id = OP(RETURN_VALUE); CHECK(py_k58_return_copy(&c, 5, 8));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 11); ops[8].raw.id = OP(RETURN_CONST); CHECK(py_k58_return_copy(&c, 5, 8));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 13); CHECK(py_k58_return_copy(&c, 15, 8));
    CHECK(py_k58_return_copy(&c, 16, 8)); CHECK(py_k58_return_copy(&c, 5, 16));
    printf("%u checks\n", checks);
    return 0;
}
