/* Copyright (c) 2026 horsicq@gmail.com
 * SPDX-License-Identifier: MIT */
/* Shared console adapter; the library itself has no console dependency. */
#ifndef XXDECOMPILER_CONSOLE_H
#define XXDECOMPILER_CONSOLE_H
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
static int xxdecompiler_console(const char *path, const char *selector, const char *output_path)
{
    xxdecompiler_status status;
    xxdecompiler_program *program = xxdecompiler_open_file(path, &status);
    xxdecompiler_result result = {0};
    size_t index;
    FILE *output = stdout;
    int failed;
    if (!program) {
        fprintf(stderr, "Decompiler cannot load %s: %s\n", path, xxdecompiler_status_string(status));
        return 1;
    }
    index = xxdecompiler_find_method(program, selector);
    if (index == SIZE_MAX) {
        fprintf(stderr, "Decompiler method not found: %s\n", selector);
        xxdecompiler_close(program); return 1;
    }
    status = xxdecompiler_decompile(program, index, NULL, &result);
    if (status != XXDECOMPILER_OK) {
        fprintf(stderr, "Decompilation failed at byte +0x%x: %s: %s\n",
            (unsigned)result.byte_offset, xxdecompiler_status_string(status), result.diagnostic);
        xxdecompiler_result_free(&result); xxdecompiler_close(program); return 1;
    }
    if (output_path) {
#ifdef _MSC_VER
        if (fopen_s(&output, output_path, "wb")) output = NULL;
#else
        output = fopen(output_path, "wb");
#endif
        if (!output) {
            fprintf(stderr, "Cannot write source file: %s\n", output_path);
            xxdecompiler_result_free(&result); xxdecompiler_close(program); return 1;
        }
    }
    failed = fwrite(result.source, 1, result.source_size, output) != result.source_size;
    if (output_path) { if (fclose(output)) failed = 1; }
    else if (fflush(output)) failed = 1;
    if (failed) fputs("Cannot write decompiled source\n", stderr);
    xxdecompiler_result_free(&result); xxdecompiler_close(program);
    return failed ? 1 : 0;
}
#endif
