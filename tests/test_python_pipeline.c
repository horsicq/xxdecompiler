/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_norm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks, returns, methods, inplace, jumps, handlers;
#define CHECK(x)                                                                                                                           \
    do                                                                                                                                     \
    {                                                                                                                                      \
        ++checks;                                                                                                                          \
        if (!(x))                                                                                                                          \
        {                                                                                                                                  \
            fprintf(stderr, "line %d: %s\n", __LINE__, #x);                                                                                \
            return 1;                                                                                                                      \
        }                                                                                                                                  \
    } while (0)
static int inspect(const char *path)
{
    FILE *f = fopen(path, "rb");
    long size;
    uint8_t *bytes;
    xxbyte_python_file *file = NULL;
    CHECK(f != NULL);
    CHECK(!fseek(f, 0, SEEK_END));
    size = ftell(f);
    CHECK(size > 0 && size < 64 * 1024 * 1024);
    CHECK(!fseek(f, 0, SEEK_SET));
    bytes = (uint8_t *)malloc((size_t)size);
    CHECK(bytes != NULL);
    CHECK(fread(bytes, 1, (size_t)size, f) == (size_t)size);
    CHECK(!fclose(f));
    CHECK(xxbyte_python_open_pyc(XXBYTE_PYTHON_MODE(3, 12), bytes, (size_t)size, &file) == XXBYTE_STATUS_OK);
    for (size_t i = 0; i < xxbyte_python_parsed_code_count(file); i++)
    {
        xxbyte_python_object object;
        xxbyte_python_code_view view;
        xdc_arena arena, scratch;
        py_norm norm;
        py_cfg graph;
        xxdecompiler_unit_code_result result = { 0 };
        size_t work = 8388608;
        CHECK(xxbyte_python_parsed_code(file, i, &object) == XXBYTE_STATUS_OK);
        CHECK(xxbyte_python_object_code_view(file, object, &view) == XXBYTE_STATUS_OK);
        xdc_arena_init(&arena, 128u * 1024u * 1024u);
        xdc_arena_init(&scratch, 64u * 1024u * 1024u);
        CHECK(py_normalize(&view, &arena, &work, &norm, &result));
        CHECK(norm.count > 0 && norm.offsets[view.metadata.code_size / 2] == norm.count);
        for (size_t j = 0; j < norm.count; j++)
        {
            py_op *p = norm.ops + j;
            CHECK(p->offset < view.metadata.code_size);
            CHECK(xxbyte_python_opname(view.mode, p->raw_opcode) != NULL);
            if (p->raw.id == XXBYTE_PYTHON_ID_RETURN_CONST && p->id == XXBYTE_PYTHON_ID_LOAD_CONST)
            {
                CHECK(j + 1 < norm.count && norm.ops[j + 1].id == XXBYTE_PYTHON_ID_RETURN_VALUE);
                CHECK(norm.ops[j + 1].offset == p->offset && norm.ops[j + 1].raw_arg == p->raw_arg);
                ++returns;
            }
            if (p->flags & PY_METHOD)
            {
                CHECK(p->raw_arg & 1);
                ++methods;
            }
            if (p->flags & PY_INPLACE)
            {
                CHECK(p->raw_arg >= 13 && p->arg == p->raw_arg - 13);
                ++inplace;
            }
            if (p->flags & PY_JUMP)
            {
                CHECK(p->target < norm.count);
                ++jumps;
            }
        }
        CHECK(py_graphs(&view, &norm, &scratch, &graph, &result));
        CHECK(graph.normal.analyzed);
        if (!graph.exception_count)
        {
            bool ok = py_dataflow(&view, &norm, &graph, &scratch, &result);
            if (!ok)
                fprintf(stderr, "%s code %zu: %s at %u %s\n", path, i, result.reason, result.offset, result.opcode);
            CHECK(ok);
        }
        for (size_t j = 0; j < graph.exception_count; j++)
        {
            const py_exception *e = graph.exceptions + j;
            CHECK(e->first < e->end && e->end <= norm.count && e->target < norm.count);
            CHECK(e->depth + e->lasti + 1 <= (uint32_t)view.metadata.stacksize);
            ++handlers;
        }
        xdc_graph_free(&graph.normal);
        xdc_arena_free(&scratch);
        xdc_arena_free(&arena);
        xdc_arena_init(&arena, 1024);
        memset(&result, 0, sizeof(result));
        work = 0;
        CHECK(!py_normalize(&view, &arena, &work, &norm, &result));
        CHECK(strstr(result.reason, "limit") != NULL);
        xdc_arena_free(&arena);
        view.mode = XXBYTE_PYTHON_MODE(3, 15);
        memset(&result, 0, sizeof(result));
        work = 8388608;
        xdc_arena_init(&arena, 1024);
        CHECK(!py_normalize(&view, &arena, &work, &norm, &result));
        CHECK(strstr(result.reason, "table missing") != NULL);
        xdc_arena_free(&arena);
    }
    xxbyte_python_close(file);
    free(bytes);
    return 0;
}
int main(int argc, char **argv)
{
    CHECK(argc == 5);
    for (int i = 1; i < argc; i++)
        CHECK(inspect(argv[i]) == 0);
    CHECK(returns && methods && inplace && jumps && handlers);
    printf("%u checks; return expansions %u, methods %u, in-place %u, jumps %u, handlers %u\n", checks, returns, methods, inplace, jumps,
        handlers);
    return 0;
}
