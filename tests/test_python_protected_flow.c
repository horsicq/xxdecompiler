/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_protected_flow.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "check %u failed at %d: %s\n", checks, __LINE__, #x); return 1; } } while (0)

int main(void)
{
    unsigned checks = 0;
    py_source s;
    py_code c;
    py_op ops[6];
    py_exception entries[2] = {{0, 2, 5, 0, 0, 1}, {2, 3, 5, 0, 0, 1}};
    uint8_t skip[6] = {0};
    memset(&s, 0, sizeof(s));
    memset(&c, 0, sizeof(c));
    memset(ops, 0, sizeof(ops));
    s.work = 100000;
    c.view.mode = XXBYTE_PYTHON_MODE(3, 12);
    c.norm.ops = ops;
    c.norm.count = 6;
    c.exceptions = entries;
    c.exception_count = 2;
    c.exc_skip = skip;
    ops[0].id = ops[1].id = ops[2].id = OP(LOAD_FAST);
    CHECK(py_protected_flow_uniform(&s, &c, 0, 3));
    entries[1].depth = 1;
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 3));
    entries[1].depth = 0;
    entries[1].lasti = 1;
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 3));
    entries[1].lasti = 0;
    entries[1].handler_items = 2;
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 3));
    entries[1].handler_items = 1;
    entries[1].target = 4;
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 3));
    entries[1].target = 5;
    entries[1].first = 3;
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 3));
    entries[1].first = 2;
    skip[1] = 1;
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 3));
    skip[1] = 0;
    entries[1].target = 1;
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 3));
    entries[1].target = 5;
    CHECK(!py_protected_flow_uniform(&s, &c, 3, 3));
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 7));
    s.work = 0;
    CHECK(!py_protected_flow_uniform(&s, &c, 0, 3));
    s.work = 100000;
    entries[0].end = 1;
    c.exception_count = 1;
    ops[1].id = OP(JUMP_BACKWARD); ops[1].flags = PY_JUMP; ops[1].target = 0;
    CHECK(py_protected_flow_internal(&s, &c, entries, 1));
    c.norm.generator = true;
    CHECK(!py_protected_flow_internal(&s, &c, entries, 1));
    c.norm.generator = false;
    ops[1].target = 2;
    CHECK(!py_protected_flow_internal(&s, &c, entries, 1));
    ops[1].id = OP(JUMP_BACKWARD_NO_INTERRUPT); ops[1].target = 0;
    CHECK(!py_protected_flow_internal(&s, &c, entries, 1));
    ops[1].id = OP(JUMP_FORWARD); ops[1].target = 2;
    ops[2].id = OP(JUMP_BACKWARD); ops[2].flags = PY_JUMP; ops[2].target = 0;
    CHECK(py_protected_flow_internal(&s, &c, entries, 1));
    ops[2].target = 1;
    CHECK(!py_protected_flow_internal(&s, &c, entries, 1));
    ops[2].target = 0;
    ops[1].id = OP(NOP); ops[1].flags = 0;
    CHECK(py_protected_flow_internal(&s, &c, entries, 1));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 11);
    CHECK(!py_protected_flow_internal(&s, &c, entries, 1));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 12);
    skip[2] = 1;
    CHECK(!py_protected_flow_internal(&s, &c, entries, 1));
    skip[2] = 0;
    s.work = 0;
    CHECK(!py_protected_flow_internal(&s, &c, entries, 1));
    s.work = 100000;
    entries[0] = (py_exception){0, 3, 5, 0, 0, 1};
    ops[0].id = OP(FOR_ITER);
    ops[1].id = OP(LOAD_FAST); ops[1].flags = 0;
    ops[2].id = OP(POP_JUMP_IF_TRUE); ops[2].flags = PY_JUMP | PY_COND | PY_POP; ops[2].target = 4;
    ops[3].id = OP(JUMP_BACKWARD); ops[3].flags = PY_JUMP; ops[3].target = 0;
    ops[4].id = OP(JUMP_BACKWARD); ops[4].flags = PY_JUMP; ops[4].target = 0;
    CHECK(py_protected_flow_loop(&s, &c, 1, 5, 2, 3, 0));
    ops[3].id = OP(JUMP_BACKWARD_NO_INTERRUPT);
    CHECK(!py_protected_flow_loop(&s, &c, 1, 5, 2, 3, 0));
    ops[3].id = OP(JUMP_BACKWARD);
    ops[2].target = 3;
    CHECK(!py_protected_flow_loop(&s, &c, 1, 5, 2, 3, 0));
    ops[2].target = 4;
    entries[0].end = 2;
    entries[1] = (py_exception){2, 3, 5, 1, 0, 1}; c.exception_count = 2;
    CHECK(!py_protected_flow_loop(&s, &c, 1, 5, 2, 3, 0));
    entries[1].depth = 0; entries[1].lasti = 1;
    CHECK(!py_protected_flow_loop(&s, &c, 1, 5, 2, 3, 0));
    entries[1].lasti = 0;
    CHECK(py_protected_flow_loop(&s, &c, 1, 5, 2, 3, 0));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 11);
    CHECK(!py_protected_flow_loop(&s, &c, 1, 5, 2, 3, 0));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 12);
    s.work = 0;
    CHECK(!py_protected_flow_loop(&s, &c, 1, 5, 2, 3, 0));
    printf("protected flow checks: %u\n", checks);
    return 0;
}
