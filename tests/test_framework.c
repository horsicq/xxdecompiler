/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_support.h"
#include <xxbyte/xxbyte_python.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned failures;
#define CHECK(x)                                                                                                                           \
    do                                                                                                                                     \
    {                                                                                                                                      \
        if (!(x))                                                                                                                          \
        {                                                                                                                                  \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                                                        \
            ++failures;                                                                                                                    \
        }                                                                                                                                  \
    } while (0)
#ifdef _WIN32
typedef struct thread_case
{
    const xxdecompiler_program *program;
    const char *source;
    size_t size;
    unsigned failed;
} thread_case;
static DWORD WINAPI concurrent_unit(LPVOID opaque)
{
    thread_case *t = (thread_case *)opaque;
    unsigned i;
    for (i = 0; i < 4; ++i)
    {
        xxdecompiler_unit_result r = {0};
        if (xxdecompiler_decompile_unit(t->program, 0, NULL, &r) != XXDECOMPILER_OK || r.source_size != t->size || !r.source ||
            memcmp(r.source, t->source, t->size))
            ++t->failed;
        xxdecompiler_unit_result_free(&r);
    }
    return 0;
}
#endif
static void support(void)
{
    xdc_arena a;
    void *p;
    xdc_writer w;
    xdc_graph g;
    xdc_arena_init(&a, 128);
    p = xdc_arena_alloc(&a, 16);
    CHECK(p != NULL);
    CHECK(a.used <= 128);
    CHECK(xdc_arena_alloc(&a, SIZE_MAX) == NULL);
    CHECK(a.status == XXDECOMPILER_LIMIT_REACHED);
    CHECK(xdc_arena_alloc(&a, 1) == NULL);
    xdc_arena_free(&a);
    xdc_arena_init(&a, 128);
    CHECK(!xdc_arena_alloc(&a, 0));
    CHECK(a.status == XXDECOMPILER_INVALID_ARGUMENT);
    xdc_arena_free(&a);
    xdc_writer_init(&w, 128);
    CHECK(xdc_writer_indent(&w, 1));
    CHECK(xdc_writer_write(&w, "a\nb\n"));
    CHECK(xdc_writer_comment(&w, "unsafe\n\r\x80"));
    CHECK(!strcmp(w.text.data, "    a\n    b\n    # unsafe\\x0a\\x0d\\x80\n"));
    CHECK(!xdc_writer_indent(&w, -2));
    xdc_writer_free(&w);
    xdc_writer_init(&w, 8);
    CHECK(!xdc_writer_write(&w, "123456789"));
    CHECK(w.text.status == XXDECOMPILER_LIMIT_REACHED);
    xdc_writer_free(&w);
    xdc_writer_init(&w, 8);
    CHECK(!xdc_writer_indent(&w, 65));
    xdc_writer_free(&w);
    CHECK(xdc_graph_init(&g, 4, 0) == XXDECOMPILER_OK);
    CHECK(xdc_graph_edge(&g, 0, 1));
    CHECK(xdc_graph_edge(&g, 0, 2));
    CHECK(xdc_graph_edge(&g, 1, 3));
    CHECK(xdc_graph_edge(&g, 2, 3));
    CHECK(xdc_graph_analyze(&g) == XXDECOMPILER_OK);
    CHECK(g.reducible);
    CHECK(g.dom[3 * 4 + 0]);
    CHECK(!g.dom[3 * 4 + 1]);
    CHECK(g.postdom[0 * 4 + 3]);
    CHECK(g.postdom[1 * 4 + 3]);
    CHECK(xdc_graph_analyze(&g) == XXDECOMPILER_OK);
    xdc_graph_free(&g);
    CHECK(xdc_graph_init(&g, 6, 0) == XXDECOMPILER_OK);
    xdc_graph_edge(&g, 0, 1);
    xdc_graph_edge(&g, 1, 2);
    xdc_graph_edge(&g, 2, 3);
    xdc_graph_edge(&g, 3, 2);
    xdc_graph_edge(&g, 3, 4);
    xdc_graph_edge(&g, 4, 1);
    xdc_graph_edge(&g, 1, 5);
    CHECK(xdc_graph_analyze(&g) == XXDECOMPILER_OK);
    CHECK(g.reducible);
    CHECK(g.loops[1 * 6 + 4]);
    CHECK(g.loops[2 * 6 + 3]);
    CHECK(g.loop_parent[2] == 1);
    CHECK(g.loop_parent[1] == SIZE_MAX);
    xdc_graph_free(&g);
    CHECK(xdc_graph_init(&g, 4, 0) == XXDECOMPILER_OK);
    xdc_graph_edge(&g, 0, 1);
    xdc_graph_edge(&g, 0, 2);
    xdc_graph_edge(&g, 1, 2);
    xdc_graph_edge(&g, 2, 1);
    xdc_graph_edge(&g, 2, 3);
    CHECK(xdc_graph_analyze(&g) == XXDECOMPILER_OK);
    CHECK(!g.reducible);
    xdc_graph_free(&g);
    CHECK(xdc_graph_init(&g, 3, 0) == XXDECOMPILER_OK);
    xdc_graph_edge(&g, 0, 0);
    CHECK(xdc_graph_analyze(&g) == XXDECOMPILER_OK);
    CHECK(g.reducible);
    CHECK(g.postdom[0]);
    CHECK(!g.postdom[1]);
    CHECK(!g.reachable[2]);
    xdc_graph_free(&g);
    CHECK(xdc_graph_init(&g, 513, 0) == XXDECOMPILER_LIMIT_REACHED);
    xdc_graph_free(&g);
    CHECK(xdc_graph_init(&g, 0, 0) == XXDECOMPILER_INVALID_ARGUMENT);
    xdc_graph_free(&g);
    CHECK(xdc_graph_init(&g, 2, 0) == XXDECOMPILER_OK);
    CHECK(!xdc_graph_edge(&g, 0, 2));
    CHECK(xdc_graph_analyze(&g) == XXDECOMPILER_INVALID_ARGUMENT);
    xdc_graph_free(&g);
}
static void api(const char *path)
{
    FILE *f = fopen(path, "rb");
    long size;
    uint8_t *bytes;
    xxdecompiler_program *p;
    xxdecompiler_status s;
    xxdecompiler_unit_info info;
    xxdecompiler_unit_result r = {0}, other = {0};
    xxdecompiler_unit_options o = {sizeof(o), 1, XXDECOMPILER_UNIT_SOURCE, 0, 0};
    xxdecompiler_open_options open = {sizeof(open), 1, false};
    char *copy;
    size_t output_size;
    CHECK(f != NULL);
    if (!f)
        return;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    rewind(f);
    bytes = (uint8_t *)malloc((size_t)size);
    CHECK(bytes != NULL);
    if (!bytes)
    {
        fclose(f);
        return;
    }
    CHECK(fread(bytes, 1, (size_t)size, f) == (size_t)size);
    fclose(f);
    {
        xxbyte_python_file *file = NULL;
        xxbyte_python_code_view v;
        size_t j;
        const uint8_t runtime[] = {0xec, 0x46, 0x97};
        const char *names[] = {"INSTRUMENTED_RESUME", "ENTER_EXECUTOR", "BINARY_OP_ADD_INT"};
        xxbyte_python_reader_limits limits = {6, 1, 1, 1, 1, 0, 0, 0, 0};
        CHECK(xxbyte_python_open_pyc_bounded(UINT32_MAX, bytes, (size_t)size, &limits, &file) == XXBYTE_STATUS_LIMIT_REACHED);
        CHECK(file == NULL);
        limits.max_depth = 0;
        CHECK(xxbyte_python_open_pyc_bounded(UINT32_MAX, bytes, (size_t)size, &limits, &file) == XXBYTE_STATUS_INVALID_ARGUMENT);
        CHECK(xxbyte_python_open_pyc(UINT32_MAX, bytes, (size_t)size, &file) == XXBYTE_STATUS_OK);
        {
            xxbyte_python_reader_limits exact = {400000, 16777216, 65536, 200000, 65, 200000, 65535, 16777216, 200000};
            uint32_t count = (uint32_t)xxbyte_python_object_count(file);
            xxbyte_python_file *bounded = NULL;
            exact.max_nodes = count;
            CHECK(xxbyte_python_open_pyc_bounded(UINT32_MAX, bytes, (size_t)size, &exact, &bounded) == XXBYTE_STATUS_OK);
            xxbyte_python_close(bounded);
            exact.max_nodes = count - 1;
            CHECK(xxbyte_python_open_pyc_bounded(UINT32_MAX, bytes, (size_t)size, &exact, &bounded) == XXBYTE_STATUS_LIMIT_REACHED);
            exact.max_nodes = 400000;
            exact.max_text_bytes = 1;
            CHECK(xxbyte_python_open_pyc_bounded(UINT32_MAX, bytes, (size_t)size, &exact, &bounded) == XXBYTE_STATUS_LIMIT_REACHED);
            exact.max_text_bytes = 65535;
            exact.max_container_items = 1;
            CHECK(xxbyte_python_open_pyc_bounded(UINT32_MAX, bytes, (size_t)size, &exact, &bounded) == XXBYTE_STATUS_LIMIT_REACHED);
            exact.max_container_items = 200000;
            exact.max_byte_string_bytes = 1;
            CHECK(xxbyte_python_open_pyc_bounded(UINT32_MAX, bytes, (size_t)size, &exact, &bounded) == XXBYTE_STATUS_LIMIT_REACHED);
        }
        CHECK(xxbyte_python_get_code_view(file, 0, &v) == XXBYTE_STATUS_OK);
        xxbyte_python_close(file);
        for (j = 0; j < sizeof(runtime); ++j)
        {
            uint8_t saved = bytes[v.metadata.code_offset];
            xxdecompiler_program *mutated;
            bytes[v.metadata.code_offset] = runtime[j];
            mutated = xxdecompiler_open_memory(bytes, (size_t)size, NULL, &s);
            CHECK(mutated != NULL);
            if (mutated)
            {
                CHECK(xxdecompiler_decompile_unit(mutated, 0, NULL, &r) == XXDECOMPILER_OK);
                CHECK(r.failed_count == 1);
                CHECK(r.code_objects[0].offset == 0);
                CHECK(!strcmp(r.code_objects[0].opcode, names[j]));
                CHECK(strstr(r.code_objects[0].reason, "validation"));
                xxdecompiler_unit_result_free(&r);
                xxdecompiler_close(mutated);
            }
            bytes[v.metadata.code_offset] = saved;
        }
    }
    p = xxdecompiler_open_memory(bytes, (size_t)size, &open, &s);
    CHECK(p && s == XXDECOMPILER_OK);
    memset(bytes, 0, (size_t)size);
    free(bytes);
    if (!p)
        return;
    CHECK(xxdecompiler_unit_count(p) == 1);
    CHECK(xxdecompiler_get_unit(p, 0, &info) == XXDECOMPILER_OK);
    CHECK(info.kind == XXDECOMPILER_UNIT_MODULE);
    CHECK(!strcmp(info.dialect, "cpython"));
    CHECK(info.release == 0x30d);
    CHECK(info.code_object_count == xxdecompiler_method_count(p));
    CHECK(xxdecompiler_get_unit(p, 1, &info) == XXDECOMPILER_INVALID_ARGUMENT);
    CHECK(xxdecompiler_get_unit(p, 0, NULL) == XXDECOMPILER_INVALID_ARGUMENT);
    CHECK(xxdecompiler_decompile_unit(p, 0, &o, &r) == XXDECOMPILER_OK);
    CHECK(r.struct_size == sizeof(r) && r.version == 1);
    CHECK(r.complete);
    CHECK(r.structured_count == r.code_object_count);
    CHECK(r.failed_count == 0 && r.fallback_count == 0);
    CHECK(strstr(r.source, "def function") && !strstr(r.source, "INCOMPLETE"));
#ifdef _WIN32
    {
        thread_case cases[2] = {{p, r.source, r.source_size, 0}, {p, r.source, r.source_size, 0}};
        HANDLE threads[2];
        size_t j;
        for (j = 0; j < 2; ++j)
        {
            threads[j] = CreateThread(NULL, 0, concurrent_unit, cases + j, 0, NULL);
            CHECK(threads[j] != NULL);
        }
        for (j = 0; j < 2; ++j)
            if (threads[j])
            {
                CHECK(WaitForSingleObject(threads[j], 30000) == WAIT_OBJECT_0);
                CloseHandle(threads[j]);
                CHECK(!cases[j].failed);
            }
    }
#endif
    CHECK(xxdecompiler_decompile_unit(p, 0, NULL, &other) == XXDECOMPILER_OK);
    CHECK(other.source_size == r.source_size && !memcmp(other.source, r.source, r.source_size));
    xxdecompiler_unit_result_free(&other);
    copy = r.source;
    r.source = NULL;
    output_size = r.source_size;
    xxdecompiler_unit_result_free(&r);
    CHECK(output_size > 0);
    free(copy);
    o.syntax = XXDECOMPILER_UNIT_DIS;
    CHECK(xxdecompiler_decompile_unit(p, 0, &o, &r) == XXDECOMPILER_OK);
    CHECK(strstr(r.source, "RESUME"));
    xxdecompiler_unit_result_free(&r);
    o.syntax = XXDECOMPILER_UNIT_RAW;
    CHECK(xxdecompiler_decompile_unit(p, 0, &o, &r) == XXDECOMPILER_OK);
    CHECK(r.source_size > 0);
    xxdecompiler_unit_result_free(&r);
    o.syntax = XXDECOMPILER_UNIT_SOURCE;
    o.max_output_bytes = 10;
    CHECK(xxdecompiler_decompile_unit(p, 0, &o, &r) == XXDECOMPILER_LIMIT_REACHED);
    CHECK(r.source == NULL);
    xxdecompiler_unit_result_free(&r);
    o.max_output_bytes = 0;
    o.max_instructions = 1;
    CHECK(xxdecompiler_decompile_unit(p, 0, &o, &r) == XXDECOMPILER_LIMIT_REACHED);
    xxdecompiler_unit_result_free(&r);
    o.max_instructions = 0;
    o.syntax = (xxdecompiler_unit_syntax)-1;
    CHECK(xxdecompiler_decompile_unit(p, 0, &o, &r) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&r);
    o.syntax = XXDECOMPILER_UNIT_SOURCE;
    o.version = 2;
    CHECK(xxdecompiler_decompile_unit(p, 0, &o, &r) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&r);
    o.version = 1;
    o.struct_size = 0;
    CHECK(xxdecompiler_decompile_unit(p, 0, &o, &r) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&r);
    CHECK(xxdecompiler_decompile_unit(p, 1, NULL, &r) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&r);
    CHECK(xxdecompiler_decompile_unit(p, 0, NULL, &r) == XXDECOMPILER_OK);
    xxdecompiler_close(p);
    CHECK(r.source && strstr(r.source, "def function"));
    xxdecompiler_unit_result_free(&r);
    xxdecompiler_unit_result_free(&r);
    CHECK(xxdecompiler_unit_count(NULL) == 0);
    CHECK(xxdecompiler_get_unit(NULL, 0, &info) == XXDECOMPILER_INVALID_ARGUMENT);
    CHECK(xxdecompiler_decompile_unit(NULL, 0, NULL, &r) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&r);
    CHECK(!xxdecompiler_open_memory(NULL, 0, NULL, &s) && s == XXDECOMPILER_INVALID_ARGUMENT);
    CHECK(!xxdecompiler_open_memory((const uint8_t *)"x", 1, NULL, &s) && s == XXDECOMPILER_INVALID_IMAGE);
    open.version = 2;
    CHECK(!xxdecompiler_open_memory((const uint8_t *)"xxxx", 4, &open, &s) && s == XXDECOMPILER_INVALID_ARGUMENT);
}
int main(int argc, char **argv)
{
    support();
    if (argc >= 2)
        api(argv[1]);
    else
        ++failures;
#if XXDECOMPILER_ENABLE_DOTNET
    if (argc == 3)
    {
        xxdecompiler_status status;
        xxdecompiler_unit_info info;
        xxdecompiler_unit_result result = {0};
        xxdecompiler_program *program = xxdecompiler_open_file(argv[2], &status);
        CHECK(program && status == XXDECOMPILER_OK);
        CHECK(xxdecompiler_unit_count(program) == 0);
        CHECK(xxdecompiler_get_unit(program, 0, &info) == XXDECOMPILER_INVALID_ARGUMENT);
        CHECK(xxdecompiler_decompile_unit(program, 0, NULL, &result) == XXDECOMPILER_INVALID_ARGUMENT);
        xxdecompiler_unit_result_free(&result);
        xxdecompiler_close(program);
    }
#endif
    printf("framework: %u failures\n", failures);
    return failures ? 1 : 0;
}
