/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "check failed at line %d\n", __LINE__); return 1; } } while (0)
int main(int argc, char **argv)
{
    xxdecompiler_status status;
    xxdecompiler_unit_options options = {sizeof(options), 1, XXDECOMPILER_UNIT_SOURCE, 0, 0};
    xxdecompiler_unit_result result = {0};
    xxdecompiler_unit_result module = {0}, whole = {0};
    xxdecompiler_unit_info info;
    xxdecompiler_program *program;
    size_t index, structured = 0, fallback = 0, failed = 0;
    CHECK(argc == 3);
    index = (size_t)strtoul(argv[2], NULL, 10);
    CHECK(xxdecompiler_decompile_python_code(NULL, index, &options, &result) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&result);
    program = xxdecompiler_open_file(argv[1], &status);
    CHECK(program && status == XXDECOMPILER_OK);
    CHECK(xxdecompiler_get_unit(program, 0, &info) == XXDECOMPILER_OK && index < info.code_object_count);
    CHECK(xxdecompiler_decompile_python_code(program, info.code_object_count, &options, &result) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&result);
    options.version = 99;
    CHECK(xxdecompiler_decompile_python_code(program, index, &options, &result) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&result);
    options.version = 1;
    options.syntax = XXDECOMPILER_UNIT_RAW;
    CHECK(xxdecompiler_decompile_python_code(program, index, &options, &result) == XXDECOMPILER_INVALID_ARGUMENT);
    xxdecompiler_unit_result_free(&result);
    options.syntax = XXDECOMPILER_UNIT_SOURCE;
    options.max_output_bytes = 256u * 1024u * 1024u + 1u;
    CHECK(xxdecompiler_decompile_python_code(program, index, &options, &result) == XXDECOMPILER_LIMIT_REACHED);
    xxdecompiler_unit_result_free(&result);
    options.max_output_bytes = 10;
    CHECK(xxdecompiler_decompile_python_code(program, index, &options, &result) != XXDECOMPILER_OK && !result.source);
    xxdecompiler_unit_result_free(&result);
    options.max_output_bytes = 0;
    CHECK(xxdecompiler_decompile_python_code(program, 0, &options, &module) == XXDECOMPILER_OK);
    CHECK(xxdecompiler_decompile_unit(program, 0, &options, &whole) == XXDECOMPILER_OK);
    CHECK(module.source_size == whole.source_size && !memcmp(module.source, whole.source, module.source_size)
        && module.structured_count == whole.structured_count && module.fallback_count == whole.fallback_count);
    xxdecompiler_unit_result_free(&module);
    xxdecompiler_unit_result_free(&whole);
    CHECK(xxdecompiler_decompile_python_code(program, index, &options, &result) == XXDECOMPILER_OK);
    xxdecompiler_close(program);
    CHECK(result.source && result.source_size && !result.complete && result.code_object_count == info.code_object_count);
    CHECK(result.code_objects[index].outcome == XXDECOMPILER_CODE_STRUCTURED);
    for (size_t i = 0; i < result.code_object_count; i++)
    {
        CHECK(result.code_objects[i].qualified_name);
        if (result.code_objects[i].outcome == XXDECOMPILER_CODE_STRUCTURED) ++structured;
        else if (result.code_objects[i].outcome == XXDECOMPILER_CODE_FALLBACK) ++fallback;
        else ++failed;
    }
    CHECK(structured == result.structured_count && fallback == result.fallback_count && failed == result.failed_count);
    CHECK(structured == 1 && !failed && result.code_objects[0].outcome == XXDECOMPILER_CODE_FALLBACK);
    xxdecompiler_unit_result_free(&result);
    xxdecompiler_unit_result_free(&result);
    puts("13 detached API boundary/lifetime/accounting groups passed");
    return 0;
}
