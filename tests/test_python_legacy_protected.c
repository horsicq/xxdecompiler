/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_protected.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_compose.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
int main(void)
{
    py_code c;
    py_op ops[12];
    py_exception entries[2];
    memset(&c, 0, sizeof(c));
    memset(ops, 0, sizeof(ops));
    memset(entries, 0, sizeof(entries));
    for (unsigned i = 0; i < 12; ++i) ops[i].raw.size = 2;
    c.view.mode = XXBYTE_PYTHON_MODE(3, 7);
    c.norm.ops = ops;
    c.norm.count = 12;
    c.exceptions = entries;
    c.exception_count = 1;
    entries[0] = (py_exception){1, 10, 10, 0, 0, 6};
    assert(py_legacy_protected_uniform(&c, 2, 8));
    ops[4].raw.size = 4;
    assert(!py_legacy_protected_uniform(&c, 2, 8));
    ops[4].raw.size = 2;
    assert(!py_legacy_protected_uniform(&c, 0, 8));
    assert(!py_legacy_protected_uniform(&c, 2, 10));
    assert(!py_legacy_protected_uniform(&c, 8, 2));
    assert(!py_legacy_protected_uniform(&c, 2, PY_NO_INDEX));
    c.exception_count = 2;
    entries[0].end = 5;
    entries[1] = (py_exception){5, 10, 10, 0, 0, 6};
    assert(!py_legacy_protected_uniform(&c, 2, 8));
    entries[1].depth = 1;
    assert(!py_legacy_protected_uniform(&c, 2, 8));
    c.exception_count = 0;
    assert(py_legacy_protected_uniform(&c, 2, 8));
    const uint32_t ids[] = {OP(POP_BLOCK), OP(POP_EXCEPT), OP(RERAISE)};
    for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
    {
        ops[4].id = ids[i];
        assert(!py_legacy_protected_uniform(&c, 2, 8));
    }
    memset(ops, 0, sizeof(ops));
    uint32_t scope[12];
    for (unsigned i = 0; i < 12; ++i) scope[i] = 0;
    ops[5].raw.id = ops[8].raw.id = OP(JUMP_ABSOLUTE);
    ops[5].flags = ops[8].flags = PY_JUMP;
    ops[5].target = ops[8].target = 2;
    size_t work = 100;
    assert(py_legacy_protected_latches(&c.norm, scope, 0, 10, &work));
    ops[8].target = 3;
    assert(!py_legacy_protected_latches(&c.norm, scope, 0, 10, &work));
    ops[8].target = 2;
    ops[8].flags |= PY_COND;
    assert(!py_legacy_protected_latches(&c.norm, scope, 0, 10, &work));
    ops[8].flags = PY_JUMP;
    ops[8].id = ops[8].raw.id = OP(POP_JUMP_IF_FALSE);
    ops[8].flags = PY_JUMP | PY_COND | PY_POP;
    assert(py_legacy_protected_latches(&c.norm, scope, 0, 10, &work));
    ops[8].id = ops[8].raw.id = OP(JUMP_IF_FALSE_OR_POP);
    assert(!py_legacy_protected_latches(&c.norm, scope, 0, 10, &work));
    work = 0;
    assert(!py_legacy_protected_latches(&c.norm, scope, 0, 10, &work));
    memset(ops, 0, sizeof(ops));
    py_loop loop = {2, 11, 11, 9, PY_NO_INDEX, PY_NO_INDEX, 1, 1, NULL};
    ops[4].raw.id = ops[9].raw.id = OP(JUMP_ABSOLUTE);
    ops[4].flags = PY_JUMP;
    ops[9].flags = PY_JUMP | PY_LEGACY_DEAD;
    ops[4].target = ops[9].target = 2;
    ops[8].id = OP(RERAISE);
    ops[8].raw.id = OP(END_FINALLY);
    ops[8].restore_target = 5;
    assert(py_legacy_protected_loop_tail(&c, &loop, 5, 9));
    ops[4].target = 3;
    assert(!py_legacy_protected_loop_tail(&c, &loop, 5, 9));
    ops[4].target = 2;
    ops[8].restore_target = 6;
    assert(!py_legacy_protected_loop_tail(&c, &loop, 5, 9));
    ops[8].restore_target = 5;
    ops[9].flags &= ~PY_LEGACY_DEAD;
    assert(!py_legacy_protected_loop_tail(&c, &loop, 5, 9));
    ops[9].flags |= PY_LEGACY_DEAD;
    loop.latch = 10;
    assert(!py_legacy_protected_loop_tail(&c, &loop, 5, 9));
    loop.latch = 9;
    c.view.mode = XXBYTE_PYTHON_MODE(3, 11);
    assert(!py_legacy_protected_loop_tail(&c, &loop, 5, 9));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 7);
    c.exception_count = 1;
    py_source source;
    xxdecompiler_unit_code_result result;
    py_stmt protected_suite, inner_loop, continued;
    memset(&source, 0, sizeof(source));
    memset(&result, 0, sizeof(result));
    memset(&protected_suite, 0, sizeof(protected_suite));
    memset(&inner_loop, 0, sizeof(inner_loop));
    memset(&continued, 0, sizeof(continued));
    source.work = 100;
    c.result = &result;
    c.first = &protected_suite;
    protected_suite.kind = PS_TRY;
    continued.kind = PS_CONTINUE;
    protected_suite.body = &continued;
    assert(!py_legacy_protected_statements(&source, &c));
    result.reason[0] = 0;
    protected_suite.body = &inner_loop;
    inner_loop.kind = PS_FOR;
    inner_loop.body = &continued;
    assert(py_legacy_protected_statements(&source, &c));
    inner_loop.orelse = &continued;
    assert(!py_legacy_protected_statements(&source, &c));
    return 0;
}
