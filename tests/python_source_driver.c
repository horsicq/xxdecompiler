/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xxdecompiler/xxdecompiler.h>
static void json(const char *s)
{
    putchar('"');
    for (; *s; s++)
    {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\')
            printf("\\%c", c);
        else if (c < 32)
            printf("\\u%04x", c);
        else
            putchar(c);
    }
    putchar('"');
}
int main(int argc, char **argv)
{
    xxdecompiler_status status;
    xxdecompiler_open_options open = { 0 };
    xxdecompiler_unit_options options = { 0 };
    xxdecompiler_unit_result result = { 0 };
    xxdecompiler_program *program;
    FILE *out;
    uint8_t *bytes;
    long size;
    if (argc < 3 || argc > 4)
        return 1;
    open.struct_size = sizeof(open);
    open.version = XXDECOMPILER_UNIT_VERSION;
    open.python_unit_input = true;
    out = fopen(argv[1], "rb");
    if (!out)
        return 1;
    if (fseek(out, 0, SEEK_END) || (size = ftell(out)) < 0 || size > 64 * 1024 * 1024 || fseek(out, 0, SEEK_SET))
    {
        fclose(out);
        return 1;
    }
    bytes = (uint8_t *)malloc(size ? (size_t)size : 1);
    if (!bytes)
    {
        fclose(out);
        return 1;
    }
    if (fread(bytes, 1, (size_t)size, out) != (size_t)size)
    {
        free(bytes);
        fclose(out);
        return 1;
    }
    fclose(out);
    program = xxdecompiler_open_memory(bytes, (size_t)size, &open, &status);
    const char *input_diagnostic = program ? NULL : xxdecompiler_python_input_diagnostic(bytes, (size_t)size);
    free(bytes);
    if (!program)
    {
        fprintf(stderr, "open: %s\n", input_diagnostic ? input_diagnostic : xxdecompiler_status_string(status));
        return 1;
    }
    options.struct_size = sizeof(options);
    options.version = XXDECOMPILER_UNIT_VERSION;
    if (argc == 4)
        options.max_instructions = (size_t)strtoul(argv[3], NULL, 10);
    result.struct_size = sizeof(result);
    result.version = XXDECOMPILER_UNIT_VERSION;
    status = xxdecompiler_decompile_unit(program, 0, &options, &result);
    xxdecompiler_close(program);
    if (status != XXDECOMPILER_OK)
    {
        fprintf(stderr, "unit: %s: %s\n", xxdecompiler_status_string(status), result.diagnostic);
        xxdecompiler_unit_result_free(&result);
        return 1;
    }
    out = fopen(argv[2], "wb");
    if (!out)
    {
        xxdecompiler_unit_result_free(&result);
        return 1;
    }
    if (fwrite(result.source, 1, result.source_size, out) != result.source_size)
    {
        fclose(out);
        xxdecompiler_unit_result_free(&result);
        return 1;
    }
    if (fclose(out))
    {
        xxdecompiler_unit_result_free(&result);
        return 1;
    }
    printf("{\"complete\":%s,\"structured\":%zu,\"fallback\":%zu,\"failed\":%zu,\"code_objects\":[", result.complete ? "true" : "false",
        result.structured_count, result.fallback_count, result.failed_count);
    for (size_t i = 0; i < result.code_object_count; i++)
    {
        const xxdecompiler_unit_code_result *r = result.code_objects + i;
        if (i)
            putchar(',');
        printf("{\"qualified_name\":");
        json(r->qualified_name ? r->qualified_name : "");
        printf(",\"reason\":");
        json(r->reason);
        printf(",\"outcome\":");
        json(r->outcome == XXDECOMPILER_CODE_STRUCTURED ? "structured" : r->outcome == XXDECOMPILER_CODE_FAILED ? "failed" : "fallback");
        printf(",\"opcode\":");
        json(r->opcode);
        printf(",\"offset\":%u}", r->offset);
    }
    puts("]}");
    int rc = result.complete ? 0 : 2;
    xxdecompiler_unit_result_free(&result);
    return rc;
}
