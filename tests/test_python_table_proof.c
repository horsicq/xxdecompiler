/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_table_proof.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static int checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; fprintf(stderr, "check %d: %s\n", checks, #x); } } while (0)
static bool run(unsigned mode)
{
    uint8_t bytes[4] = {0x81, 2, 5, 3};
    uint32_t offsets[9];
    py_op ops[8];
    py_code code;
    py_source source;
    xxdecompiler_unit_code_result result;
    memset(&code, 0, sizeof(code)); memset(&source, 0, sizeof(source)); memset(&result, 0, sizeof(result));
    memset(ops, 0, sizeof(ops));
    for (unsigned i = 0; i < 9; i++) offsets[i] = i;
    for (unsigned i = 0; i < 8; i++)
    {
        ops[i].id = ops[i].raw.id = OP(NOP); ops[i].offset = i * 2; ops[i].target = PY_NO_INDEX;
    }
    ops[1].id = ops[1].raw.id = OP(PUSH_EXC_INFO);
    ops[2].id = ops[2].raw.id = OP(LOAD_FAST);
    ops[3].id = ops[3].raw.id = OP(POP_EXCEPT);
    ops[4].id = ops[4].raw.id = OP(RETURN_VALUE); ops[4].flags = PY_STOP;
    ops[5].id = ops[5].raw.id = OP(COPY); ops[5].arg = ops[5].raw_arg = 3;
    ops[6].id = ops[6].raw.id = OP(POP_EXCEPT);
    ops[7].id = ops[7].raw.id = OP(RERAISE); ops[7].arg = ops[7].raw_arg = 1; ops[7].flags = PY_STOP;
    source.work = 10000;
    code.result = &result;
    code.view.mode = XXBYTE_PYTHON_MODE(3, 11); code.view.metadata.stacksize = 4;
    code.view.exception_table = bytes; code.view.exception_table_size = sizeof(bytes);
    code.norm.ops = ops; code.norm.count = 8; code.norm.offsets = offsets; code.norm.units = 9;
    if (mode == 1) bytes[1] = 3; /* Covers POP_EXCEPT after the saved exception was restored. */
    if (mode == 2) bytes[3] = 2; /* The restoration entry loses lasti. */
    if (mode == 3) ops[5].arg = 2; /* The restoration COPY spelling changes. */
    if (mode == 4) { ops[2].flags = PY_JUMP; ops[2].target = 8; }
    if (mode == 5) source.work = 0;
    if (mode == 6) code.view.exception_table_size = 3;
    if (mode == 7) offsets[5] = PY_NO_INDEX;
    if (mode == 9) ops[5].raw_arg = 2; /* The original COPY operand cannot be hidden by a private view. */
    xdc_arena_init(&source.arena, mode == 8 ? 16 : 1024 * 1024);
    bool accepted = py_table_proof(&source, &code);
    if (mode) CHECK(result.reason[0] != 0);
    xdc_arena_free(&source.arena);
    return accepted;
}
int main(void)
{
    CHECK(run(0));
    for (unsigned i = 1; i <= 9; i++) CHECK(!run(i));
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
