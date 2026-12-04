/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
static unsigned checks;
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static bool norm(uint32_t mode, const uint8_t *bytes, size_t size, xdc_arena *a, py_norm *n,
                 xxdecompiler_unit_code_result *r)
{
    xxbyte_python_code_view v = {0};
    size_t work = 1000;
    memset(r, 0, sizeof(*r));
    v.mode = mode; v.code = bytes; v.metadata.code_size = (uint32_t)size;
    return py_normalize(&v, a, &work, n, r);
}
int main(void)
{
    struct frame_layout
    {
        py_op *ops; uint32_t *offsets; size_t count, units;
        bool generator; uint32_t *legacy_literal_peaks;
    };
    xdc_arena a;
    py_norm n;
    xxdecompiler_unit_code_result r;
    CHECK(sizeof(py_norm) == sizeof(struct frame_layout));
    xdc_arena_init(&a, 1024 * 1024);
    {
        uint8_t raw[] = {0x57, 1, 0x2c, 0, 0,0,0,0,0,0,0,0,0,0, 0x23,0};
        CHECK(norm(PY(14), raw, sizeof(raw), &a, &n, &r));
        CHECK(n.count == 4 && n.ops[0].id == OP(LOAD_FAST) && n.ops[1].id == OP(LOAD_FAST));
        CHECK(n.ops[0].arg == 0 && n.ops[1].arg == 1);
        CHECK(n.ops[0].raw.id == OP(LOAD_FAST_BORROW_LOAD_FAST_BORROW) && n.ops[1].raw.id == n.ops[0].raw.id);
        CHECK(n.ops[0].offset == 0 && n.ops[1].offset == 0 && n.offsets[1] == 2);
        CHECK(n.ops[0].raw_opcode == 0x57 && n.ops[0].raw_arg == 1 && (n.ops[0].flags & PY_RELEASE_SPLIT));
    }
    {
        uint8_t raw[] = {0x45,1,0x56,0,0x23,0};
        CHECK(norm(PY(14), raw, sizeof(raw), &a, &n, &r));
        CHECK(n.count == 2 && n.ops[0].arg == 256 && n.ops[0].raw_arg == 256 && n.ops[0].raw_opcode == 0x56);
        CHECK(n.ops[0].raw.size == 4 && n.offsets[1] == PY_NO_INDEX && n.offsets[2] == 1);
    }
    {
        uint8_t raw[] = {0x2c,26,0,0,0,0,0,0,0,0,0,0,0x23,0};
        CHECK(norm(PY(14), raw, sizeof(raw), &a, &n, &r));
        CHECK(n.ops[0].id == OP(BINARY_SUBSCR) && !(n.ops[0].flags & PY_INPLACE));
    }
    for (uint32_t minor = 6; minor <= 9; ++minor)
    {
        uint8_t raw[] = {23,0,83,0};
        CHECK(norm(PY(minor), raw, sizeof(raw), &a, &n, &r));
        CHECK(n.ops[0].id == OP(BINARY_OP) && n.ops[0].arg == 0 && n.ops[0].raw.id == OP(BINARY_ADD));
        raw[0] = 55;
        CHECK(norm(PY(minor), raw, sizeof(raw), &a, &n, &r));
        CHECK(n.ops[0].arg == 0 && (n.ops[0].flags & PY_INPLACE));
        raw[0] = 122;
        CHECK(norm(PY(minor), raw, sizeof(raw), &a, &n, &r));
        CHECK(n.ops[0].raw.id == OP(SETUP_FINALLY) && n.ops[0].target == 1);
        CHECK((n.ops[0].flags & PY_SETUP) && !(n.ops[0].flags & (PY_JUMP | PY_COND)));
        if (minor <= 8)
        {
            py_source source = {0};
            py_code code = {0};
            source.work = 1000;
            code.norm = n; code.view.mode = PY(minor); code.result = &r;
            CHECK(!py_legacy_cleanup_plan(&source, &code));
            CHECK(strstr(r.reason, "legacy shared cleanup") != NULL);
        }
        {
            uint8_t lines[] = {2,255,2,128};
            xxbyte_python_code_view v = {0};
            xxbyte_python_position p[3];
            size_t count = 0;
            v.mode = PY(minor); v.metadata.first_line = 200; v.metadata.code_size = 6;
            v.line_table = lines; v.line_table_size = sizeof(lines);
            CHECK(xxbyte_python_view_positions(&v, p, 3, &count) == XXBYTE_STATUS_OK);
            CHECK(count == 3 && p[0].line == 200 && p[1].line == 199 && p[2].line == 71);
        }
        {
            uint8_t jump[] = {93,0};
            xxbyte_instruction i;
            xxbyte_python_stack_info e;
            CHECK(xxbyte_decode(XXBYTE_FAMILY_PYTHON, PY(minor), jump, sizeof(jump), 0, &i) == XXBYTE_STATUS_OK);
            CHECK(xxbyte_python_stack_effect(PY(minor), &i, 0, &e) == XXBYTE_STATUS_OK && e.net == 1);
            CHECK(xxbyte_python_stack_effect(PY(minor), &i, 1, &e) == XXBYTE_STATUS_OK && e.net == -1);
        }
    }
    {
        uint8_t jump[] = {0x46,0,0,0};
        xxbyte_instruction i;
        xxbyte_python_stack_info e;
        CHECK(xxbyte_decode(XXBYTE_FAMILY_PYTHON, PY(14), jump, sizeof(jump), 0, &i) == XXBYTE_STATUS_OK);
        CHECK(xxbyte_python_stack_effect(PY(14), &i, 1, &e) == XXBYTE_STATUS_OK && e.net == 1);
        jump[0] = 0x1e;
        CHECK(xxbyte_decode(XXBYTE_FAMILY_PYTHON, PY(14), jump, 2, 0, &i) == XXBYTE_STATUS_OK);
        CHECK(xxbyte_python_stack_effect(PY(14), &i, 0, &e) == XXBYTE_STATUS_OK && e.net == -1);
    }
    {
        uint8_t header[16] = {0x03,0xf3,13,10}; /* CPython 2.7 is admitted; 2.6 remains unsupported. */
        CHECK(xxdecompiler_python_input_diagnostic(header, sizeof(header)) == NULL);
        header[0] = 0xd1; header[1] = 0xf2; /* CPython 2.6 */
        CHECK(xxdecompiler_python_input_diagnostic(header, sizeof(header)) != NULL);
        CHECK(strstr(xxdecompiler_python_input_diagnostic(header, sizeof(header)), "unsupported Python") != NULL);
        header[0] = 0x42; header[1] = 13; /* CPython 3.7 */
        CHECK(xxdecompiler_python_input_diagnostic(header, sizeof(header)) == NULL);
        CHECK(xxdecompiler_python_input_diagnostic(NULL, 0) == NULL);
        CHECK(xxdecompiler_python_input_diagnostic(header, 3) == NULL);
    }
    {
        uint8_t header[] = {2,0x99,0x99,0};
        CHECK(xxbyte_python_dialect_from_header(header, 4) == XXBYTE_PYTHON_DIALECT_PYTHON1);
        CHECK(strstr(xxdecompiler_python_input_diagnostic(header, 4), "1.x") != NULL);
        header[0] = 160; header[1] = 0; header[2] = 13; header[3] = 10;
        CHECK(xxbyte_python_dialect_from_header(header, 4) == XXBYTE_PYTHON_DIALECT_PYPY);
        CHECK(strstr(xxdecompiler_python_input_diagnostic(header, 4), "PyPy") != NULL);
        CHECK(xxbyte_python_dialect_from_header(NULL, 4) == XXBYTE_PYTHON_DIALECT_UNKNOWN);
        CHECK(xxbyte_python_dialect_from_header(header, 3) == XXBYTE_PYTHON_DIALECT_UNKNOWN);
    }
    for (uint32_t nesting = 64; nesting <= 65; ++nesting)
    {
        py_op ops[200] = {0};
        py_norm loops = {0};
        size_t budget = 100000;
        loops.ops = ops;
        loops.count = nesting * 3 + 2;
        for (uint32_t i = 0; i < nesting; ++i)
        {
            uint32_t pop = nesting + 2 * (nesting - i);
            ops[i].id = ops[i].raw.id = OP(SETUP_LOOP);
            ops[i].flags = PY_JUMP;
            ops[i].target = pop + 1;
            ops[pop - 1].id = OP(JUMP_ABSOLUTE);
            ops[pop - 1].flags = PY_JUMP;
            ops[pop - 1].target = i + 1;
            ops[pop].id = ops[pop].raw.id = OP(POP_BLOCK);
        }
        ops[nesting].id = OP(NOP);
        memset(&r, 0, sizeof(r));
        CHECK(py_legacy_loops(&loops, &a, &budget, &r) == (nesting == 64));
    }
    {
        py_op op = {0};
        py_norm loops = {0};
        size_t budget = 0;
        loops.ops = &op;
        loops.count = 1;
        memset(&r, 0, sizeof(r));
        CHECK(!py_legacy_loops(&loops, &a, &budget, &r));
        CHECK(strstr(r.reason, "limit") != NULL);
    }
    {
        xdc_arena tiny;
        py_op op = {0};
        py_norm loops = {0};
        size_t budget = 100;
        loops.ops = &op;
        loops.count = 1;
        xdc_arena_init(&tiny, 1);
        memset(&r, 0, sizeof(r));
        CHECK(!py_legacy_loops(&loops, &tiny, &budget, &r));
        CHECK(strstr(r.reason, "limit") != NULL);
        xdc_arena_free(&tiny);
    }
    xdc_arena_free(&a);
    printf("%u release checks passed; CPython 3.6-3.9/3.14 not checked against interpreters\n", checks);
    return 0;
}
