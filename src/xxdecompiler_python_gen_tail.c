/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_gen_tail.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
/* A single filtered loop has one unambiguous multiline spelling. Additional
 * filters or nested loops need independent per-clause line provenance. */
bool py_gen_filter_lines(py_source *s, py_code *c, uint32_t branch)
{
    const py_op *ops = c->norm.ops;
    uint32_t header = PY_NO_INDEX;
    unsigned loops = 0, tests = 0;
    for (uint32_t i = 0; i < c->norm.count; i++) {
        if (!s->work) return false;
        --s->work;
        if (ops[i].id == OP(FOR_ITER)) { header = i; ++loops; }
        if (ops[i].flags & PY_COND && ops[i].id != OP(FOR_ITER)) ++tests;
        if (ops[i].flags & PY_ASYNC_FOR) return false;
    }
    if (loops != 1 || tests != 1 || ops[branch].target >= c->norm.count
        || ops[ops[branch].target].target != header) return false;
    c->gen_filter_lines = true;
    return true;
}
