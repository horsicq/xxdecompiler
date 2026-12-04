/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_releases.h"
#include <stdio.h>
#include <string.h>
static unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; fprintf(stderr, "line %d: %s\n", __LINE__, #x); } } while (0)
int main(void)
{
    py_code code = {0};
    py_source source = {0};
    py_expr expression = {0};
    py_op op = {0};
    xxdecompiler_unit_code_result reason = {0};
    xxbyte_python_code_view view = {0};
    source.codes = &code;
    source.count = 1;
    expression.code = 0;
    expression.kind = PE_TEMPLATE;
    /* The release fence precedes any traversal of 3.14-only children. */
    for (unsigned minor = 6; minor < 14; ++minor)
    {
        xdc_writer writer;
        code.view.mode = XXBYTE_PYTHON_MODE(3, minor);
        xdc_writer_init(&writer, 1024);
        CHECK(!py_release_print_template(&source, &writer, &expression, 0));
        CHECK(writer.text.size == 0);
        xdc_writer_free(&writer);
    }
    view.mode = XXBYTE_PYTHON_MODE(3, 13);
    op.id = XXBYTE_PYTHON_ID_LOAD_FAST_BORROW;
    CHECK(py314_map(&view, &op, &reason) == 0);
    CHECK(op.id == XXBYTE_PYTHON_ID_LOAD_FAST_BORROW);
    view.mode = XXBYTE_PYTHON_MODE(3, 14);
    op.id = XXBYTE_PYTHON_ID_LOAD_SMALL_INT;
    op.raw_arg = 256;
    CHECK(py314_map(&view, &op, &reason) < 0 && reason.reason[0]);
    op.id = XXBYTE_PYTHON_ID_BUILD_INTERPOLATION;
    op.raw_arg = 2;
    code.view = view;
    code.norm.ops = &op;
    code.norm.count = 1;
    py_expr *stack[1] = {NULL};
    size_t top = 0;
    CHECK(py314_expr(&source, &code, &op, stack, &top) < 0 && top == 0);
    printf("%u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
