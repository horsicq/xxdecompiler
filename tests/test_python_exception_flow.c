/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_norm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks, legacy, modern;
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static int inspect(const char *path)
{
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    CHECK(!fseek(f, 0, SEEK_END));
    long size = ftell(f);
    CHECK(size > 16 && size < 16 * 1024 * 1024);
    CHECK(!fseek(f, 0, SEEK_SET));
    uint8_t *bytes = (uint8_t *)malloc((size_t)size);
    CHECK(bytes != NULL);
    CHECK(fread(bytes, 1, (size_t)size, f) == (size_t)size);
    CHECK(!fclose(f));
    xxbyte_python_file *file = NULL;
    uint16_t magic = (uint16_t)(bytes[0] | (uint16_t)bytes[1] << 8);
    CHECK(xxbyte_python_open_pyc(xxbyte_python_mode_from_magic(magic), bytes, (size_t)size, &file) == XXBYTE_STATUS_OK);
    for (size_t i = 0; i < xxbyte_python_parsed_code_count(file); i++)
    {
        xxbyte_python_object object;
        xxbyte_python_code_view view;
        xdc_arena arena;
        py_norm norm;
        py_cfg graph;
        xxdecompiler_unit_code_result result = {0};
        size_t work = 8388608;
        CHECK(xxbyte_python_parsed_code(file, i, &object) == XXBYTE_STATUS_OK);
        CHECK(xxbyte_python_object_code_view(file, object, &view) == XXBYTE_STATUS_OK);
        xdc_arena_init(&arena, 64u * 1024u * 1024u);
        CHECK(py_normalize(&view, &arena, &work, &norm, &result));
        CHECK(py_graphs(&view, &norm, &arena, &graph, &result));
        bool ok = py_dataflow(&view, &norm, &graph, &arena, &result);
        if (!ok) fprintf(stderr, "%s: %s at %u\n", path, result.reason, result.offset);
        CHECK(ok);
        for (size_t j = 0; j < graph.exception_count; j++)
        {
            const py_exception *e = graph.exceptions + j;
            CHECK(e->first < e->end && e->end <= norm.count && e->target < norm.count);
            CHECK(e->depth + e->lasti + e->handler_items <= (uint32_t)view.metadata.stacksize);
            CHECK(graph.flow_reachable[graph.block_at[e->target]]);
            if (view.mode == XXBYTE_PYTHON_MODE(3, 10))
            {
                CHECK(e->handler_items == 6 && !e->lasti);
                ++legacy;
            }
            else
            {
                CHECK(e->handler_items == 1);
                ++modern;
            }
        }
        for (size_t j = 0; j < norm.count; j++)
            if (norm.ops[j].flags & PY_SETUP)
            {
                CHECK(!(norm.ops[j].flags & PY_JUMP));
                CHECK(!graph.normal.edges[(size_t)graph.block_at[j] * graph.normal.count + graph.block_at[norm.ops[j].target]]);
            }
        xdc_graph_free(&graph.normal);
        if (view.mode >= XXBYTE_PYTHON_MODE(3, 11) && graph.exception_count)
        {
            uint8_t truncated[] = {128};
            view.exception_table = truncated;
            view.exception_table_size = sizeof(truncated);
            memset(&result, 0, sizeof(result));
            CHECK(!py_graphs(&view, &norm, &arena, &graph, &result));
            CHECK(strstr(result.reason, "invalid ordered entry") != NULL);
            xdc_graph_free(&graph.normal);
        }
        xdc_arena_free(&arena);
    }
    xxbyte_python_close(file);
    free(bytes);
    return 0;
}
int main(int argc, char **argv)
{
    CHECK(argc == 5);
    for (int i = 1; i < argc; i++) CHECK(inspect(argv[i]) == 0);
    CHECK(legacy && modern);
    {
        xdc_arena arena;
        py_cfg graph = {0};
        py_op op = {0};
        py_norm norm = {0};
        xxbyte_python_code_view view = {0};
        xxdecompiler_unit_code_result result = {0};
        op.id = op.raw.id = XXBYTE_PYTHON_ID_POP_BLOCK;
        op.raw.mnemonic = "POP_BLOCK";
        norm.ops = &op;
        norm.count = 1;
        view.mode = XXBYTE_PYTHON_MODE(3, 10);
        view.metadata.stacksize = 8;
        xdc_arena_init(&arena, 4096);
        CHECK(!py_legacy_exceptions(&view, &norm, &arena, &graph, &result));
        CHECK(strstr(result.reason, "POP_BLOCK") != NULL);
        xdc_arena_free(&arena);
    }
    printf("%u checks; %u legacy and %u modern exception entries\n", checks, legacy, modern);
    return 0;
}
