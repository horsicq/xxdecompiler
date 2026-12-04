/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <stdlib.h>
static void json(const char *text)
{
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)text; *p; p++)
        if (*p == '"' || *p == '\\') printf("\\%c", *p);
        else if (*p < 32) printf("\\u%04x", *p);
        else putchar(*p);
    putchar('"');
}
int main(int argc, char **argv)
{
    if (argc < 4 || argc > 6) return 1;
    xxdecompiler_status status;
    xxdecompiler_program *program = xxdecompiler_open_file(argv[1], &status);
    if (!program) return 1;
    xxdecompiler_unit_options options = {sizeof(options), 1, XXDECOMPILER_UNIT_SOURCE, 0, 0};
    if (argc >= 5) options.max_instructions = (size_t)strtoul(argv[4], NULL, 10);
    if (argc == 6) options.max_output_bytes = (size_t)strtoul(argv[5], NULL, 10);
    xxdecompiler_unit_result result = {0};
    size_t index = (size_t)strtoul(argv[3], NULL, 10);
    status = xxdecompiler_decompile_python_code(program, index, &options, &result);
    xxdecompiler_close(program);
    if (status != XXDECOMPILER_OK) { xxdecompiler_unit_result_free(&result); return 1; }
    FILE *out = fopen(argv[2], "wb");
    if (!out) { xxdecompiler_unit_result_free(&result); return 1; }
    bool ok = fwrite(result.source, 1, result.source_size, out) == result.source_size;
    if (fclose(out)) ok = false;
    if (!ok) { xxdecompiler_unit_result_free(&result); return 1; }
    printf("{\"complete\":%s,\"structured\":%zu,\"fallback\":%zu,\"failed\":%zu,\"code_objects\":[",
        result.complete ? "true" : "false", result.structured_count, result.fallback_count, result.failed_count);
    for (size_t i = 0; i < result.code_object_count; i++)
    {
        const xxdecompiler_unit_code_result *row = result.code_objects + i;
        if (i) putchar(',');
        printf("{\"qualified_name\":"); json(row->qualified_name ? row->qualified_name : "");
        printf(",\"outcome\":"); json(row->outcome == XXDECOMPILER_CODE_STRUCTURED ? "structured" : row->outcome == XXDECOMPILER_CODE_FAILED ? "failed" : "fallback");
        printf(",\"reason\":"); json(row->reason); putchar('}');
    }
    puts("]}");
    int rc = result.code_objects[index].outcome == XXDECOMPILER_CODE_STRUCTURED ? 0 : 2;
    xxdecompiler_unit_result_free(&result);
    return rc;
}
