/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#define _CRT_SECURE_NO_WARNINGS
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); ++failures; } } while (0)
static bool resolve(void *context, xxdecompiler_symbol_kind kind, uint32_t index, xxdecompiler_symbol *symbol)
{
    (void)context; memset(symbol,0,sizeof(*symbol));
    if (kind == XXDECOMPILER_SYMBOL_CONSTANT && index == 0) { symbol->type.kind = XXDECOMPILER_TYPE_I8; symbol->value_bits = 42; return true; }
    return false;
}
static xxdecompiler_method raw_method(const uint8_t *code,size_t size,uint32_t mode)
{
    xxdecompiler_method method = {0};
    method.language = XXDECOMPILER_PYTHON; method.family = XXDECOMPILER_FAMILY_PYTHON; method.mode = mode;
    method.name = "raw_latest"; method.return_type.kind = XXDECOMPILER_TYPE_OBJECT;
    method.code = code; method.code_size = size; method.flags = XXDECOMPILER_METHOD_STATIC; method.max_stack = 4; method.resolve = resolve;
    return method;
}
static void expect_status(xxdecompiler_method method,xxdecompiler_status expected,const xxdecompiler_options *options)
{
    xxdecompiler_result result = {0}; xxdecompiler_status status = xxdecompiler_decompile_method(&method,options,&result);
    if (status != expected) fprintf(stderr,"Python status %d expected %d: %s at %u\n",(int)status,(int)expected,result.diagnostic,result.byte_offset);
    CHECK(status == expected);
    if (status == XXDECOMPILER_OK) CHECK(result.source && result.source_size && strstr(result.source,"def raw_latest(") != NULL);
    else CHECK(result.source == NULL && result.source_size == 0);
    xxdecompiler_result_free(&result);
}
static void test_raw(FILE *output)
{
    static const uint8_t latest[] = {0x5e,7,0x5e,8,0x2c,0,0,0,0,0,0,0,0,0,0,0,0x23,0};
    static const uint8_t stable[] = {100,0,83,0};
    static const uint8_t underflow[] = {23,0,83,0};
    static const uint8_t invalid_target[] = {144,0,100,0,113,1};
    static const uint8_t unsupported[] = {86,0};
    static const uint8_t no_call_marker[] = {0x5e,1,0x5e,2,0x34,0,0,0,0,0,0,0,0x23,0};
    xxdecompiler_options limits = {1,0,0};
    xxdecompiler_method method = raw_method(latest,sizeof(latest),0);
    xxdecompiler_result result = {0};
    expect_status(method,XXDECOMPILER_OK,NULL);
    if (output) {
        CHECK(xxdecompiler_decompile_method(&method,NULL,&result) == XXDECOMPILER_OK);
        if (result.source) CHECK(fwrite(result.source,1,result.source_size,output) == result.source_size);
        xxdecompiler_result_free(&result);
    }
    expect_status(raw_method(stable,sizeof(stable),0x30a),XXDECOMPILER_OK,NULL);
    expect_status(raw_method(stable,1,0x30a),XXDECOMPILER_INVALID_IMAGE,NULL);
    expect_status(raw_method(underflow,sizeof(underflow),0x30a),XXDECOMPILER_INVALID_IMAGE,NULL);
    expect_status(raw_method(invalid_target,sizeof(invalid_target),0x30a),XXDECOMPILER_INVALID_IMAGE,NULL);
    expect_status(raw_method(unsupported,sizeof(unsupported),0x30a),XXDECOMPILER_UNSUPPORTED,NULL);
    expect_status(raw_method(no_call_marker,sizeof(no_call_marker),0x30e),XXDECOMPILER_INVALID_IMAGE,NULL);
    expect_status(method,XXDECOMPILER_LIMIT_REACHED,&limits);
    limits.max_instructions = 0; limits.max_output_bytes = 128;
    expect_status(method,XXDECOMPILER_LIMIT_REACHED,&limits);
    expect_status(raw_method(stable,sizeof(stable),0x30a),XXDECOMPILER_LIMIT_REACHED,&limits);
    method.flags |= XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
    expect_status(method,XXDECOMPILER_UNSUPPORTED,NULL);
}
static void test_pyc(const char *path,FILE *output)
{
    static const char *const names[] = {"add","branch","total","for_total","call_abs","mutate","first","get_attr","unicode_value","float_value","method_call","shortcircuit","compare","boolconv"};
    xxdecompiler_status status; xxdecompiler_program *program = xxdecompiler_open_file(path,&status); size_t i,index;
    CHECK(program && status == XXDECOMPILER_OK); if (!program) { fprintf(stderr,"pyc open %d\n",status); return; }
    CHECK(xxdecompiler_method_count(program) >= sizeof(names)/sizeof(names[0]) + 2);
    CHECK(xxdecompiler_find_method(program,"#0") == 0);
    CHECK(xxdecompiler_find_method(program,"#99999999999999999999999") == SIZE_MAX);
    for (i = 0; i < sizeof(names)/sizeof(names[0]); ++i) {
        xxdecompiler_result result = {0}; const xxdecompiler_method *method;
        index = xxdecompiler_find_method(program,names[i]); CHECK(index != SIZE_MAX);
        method = xxdecompiler_method_at(program,index); CHECK(method && method->family == XXDECOMPILER_FAMILY_PYTHON && method->language == XXDECOMPILER_PYTHON);
        if (!method) continue;
        status = xxdecompiler_decompile(program,index,NULL,&result);
        if (status != XXDECOMPILER_OK) fprintf(stderr,"%s: status %d %s at %u\n",names[i],status,result.diagnostic,result.byte_offset);
        CHECK(status == XXDECOMPILER_OK && result.source && result.source_size);
        if (result.source && output) { CHECK(fwrite(result.source,1,result.source_size,output) == result.source_size); fputc('\n',output); }
        xxdecompiler_result_free(&result);
    }
    index = xxdecompiler_find_method(program,"unsafe"); CHECK(index != SIZE_MAX);
    if (index != SIZE_MAX) { xxdecompiler_result result = {0}; CHECK(xxdecompiler_decompile(program,index,NULL,&result) == XXDECOMPILER_UNSUPPORTED); CHECK(result.source == NULL && result.source_size == 0); xxdecompiler_result_free(&result); }
    xxdecompiler_close(program);
}
static void test_latest_inventory(const char *path)
{
    xxdecompiler_status status; xxdecompiler_program *program = xxdecompiler_open_file(path,&status);
    const xxdecompiler_method *method; xxdecompiler_result result = {0};
    CHECK(program && status == XXDECOMPILER_OK); if (!program) return;
    CHECK(xxdecompiler_method_count(program) == 1);
    method = xxdecompiler_method_at(program,0);
    CHECK(method && method->family == XXDECOMPILER_FAMILY_PYTHON && method->mode == 0x30e && !strcmp(method->name,"latest_file"));
    CHECK(xxdecompiler_decompile(program,0,NULL,&result) == XXDECOMPILER_OK);
    CHECK(result.source && strstr(result.source,"def latest_file(") != NULL);
    xxdecompiler_result_free(&result); xxdecompiler_close(program);
}
int main(int argc,char **argv)
{
    FILE *output = NULL;
    if (argc != 1 && argc != 3) { fprintf(stderr,"usage: test_python [fixture.pyc generated.py]\n"); return 2; }
    if (argc == 3 && strcmp(argv[1],"--latest")) { output = fopen(argv[2],"wb"); CHECK(output != NULL); }
    test_raw(output);
    if (argc == 3) { if (!strcmp(argv[1],"--latest")) test_latest_inventory(argv[2]); else test_pyc(argv[1],output); }
    if (output) CHECK(fclose(output) == 0);
    if (failures) { fprintf(stderr,"%u Python decompiler checks failed\n",failures); return EXIT_FAILURE; }
    puts("Python decompiler checks passed"); return EXIT_SUCCESS;
}
