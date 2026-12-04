/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_values.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_allocation.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_skeleton.h"
#include "xxdecompiler_python_protected_flow.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "check %u failed at %d: %s\n", checks, __LINE__, #x); return 1; } } while (0)
int main(void)
{
    unsigned checks = 0;
    py_source s = {0}; py_code c = {0}; py_op ops[4] = {0};
    xxdecompiler_unit_code_result result = {0};
    c.norm.ops = ops; c.norm.count = 4; c.result = &result;
    c.view.mode = XXBYTE_PYTHON_MODE(3, 13);
    ops[1].id = OP(POP_JUMP_IF_NONE); ops[0].id = OP(TO_BOOL);
    CHECK(!py_proof_test(&c, 1));
    ops[0].id = OP(COMPARE_OP); ops[0].flags = PY_BOOL;
    CHECK(!py_proof_test(&c, 1));
    ops[1].id = OP(POP_JUMP_IF_NOT_NONE);
    CHECK(!py_proof_test(&c, 1));
    ops[0].flags = 0;
    CHECK(py_proof_test(&c, 1));
    ops[0].id = OP(IS_OP);
    CHECK(py_proof_test(&c, 1));
    ops[1].id = OP(POP_JUMP_IF_FALSE); ops[0].id = OP(TO_BOOL);
    CHECK(py_proof_test(&c, 1));
    CHECK(!py_proof_test(&c, 4));
    s.work = 100000; xdc_arena_init(&s.arena, 1024u * 1024u);
    py_stmt first = {0}, tail = {0};
    first.kind = PS_IF; first.flags = PY_VALUES_ENTRY; first.next = &tail;
    tail.kind = PS_RETURN; tail.flags = PY_ALLOCATION_RETURN;
    c.first = &first; c.last = &tail; c.values_disabled = true;
    CHECK(py_values_finish(&s, &c));
    CHECK(c.first == &first && c.last == &tail && first.next == &tail && !first.orelse);
    CHECK(first.flags == PY_VALUES_ENTRY && tail.flags == PY_ALLOCATION_RETURN);
    c.values_disabled = false;
    CHECK(py_values_finish(&s, &c));
    CHECK(c.first == &first && c.last == &first && first.orelse == &tail && !first.next);
    CHECK(first.flags == PY_VALUES_EXPLICIT_RETURN && tail.flags == PY_ALLOCATION_RETURN);
    first.kind = PS_RETURN; first.flags = PY_VALUES_ENTRY; first.orelse = NULL;
    CHECK(!py_values_finish(&s, &c));
    CHECK(strstr(result.reason, "continuation marker") != NULL);
    py_loop loop = {0}; py_expr value = {0}; uint32_t after = 0;
    loop.form = 1; value.kind = PE_COMPARE; value.text = "is";
    for (unsigned minor = 10; minor <= 11; minor++)
    {
        c.view.mode = XXBYTE_PYTHON_MODE(3, minor);
        CHECK(py_skeleton_positive(&s, &c, 0, 1, 4, &value, &loop, 0) == 0);
        CHECK(!py_protected_flow_loop(&s, &c, 1, 4, 2, PY_NO_INDEX, 0));
    }
    c.view.mode = XXBYTE_PYTHON_MODE(3, 12); ops[0].id = OP(LOAD_FAST);
    CHECK(py_skeleton_positive(&s, &c, 0, 1, 4, &value, &loop, 0) == 0);
    CHECK(after == 0);
    xdc_arena_free(&s.arena);
    printf("I4 review: %u checks\n", checks);
    return 0;
}
