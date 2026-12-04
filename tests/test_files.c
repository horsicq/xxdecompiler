/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#define _CRT_SECURE_NO_WARNINGS
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); ++failures; } } while (0)

static xxdecompiler_program *open_program(const char *path, size_t expected)
{
    xxdecompiler_status status;
    xxdecompiler_program *program = xxdecompiler_open_file(path, &status);
    size_t i, bodies = 0;
    CHECK(program && status == XXDECOMPILER_OK);
    if (!program) { fprintf(stderr,"Failed input: %s (status %d)\n",path,(int)status); return NULL; }
    if (expected) CHECK(xxdecompiler_method_count(program) == expected);
    for (i = 0; i < xxdecompiler_method_count(program); ++i) {
        const xxdecompiler_method *method = xxdecompiler_method_at(program, i);
        size_t j;
        CHECK(method && method->owner && method->name && method->selector && method->return_type.name);
        if (!method) continue;
        for (j = 0; j < method->parameter_count; ++j) CHECK(method->parameters[j].name && method->parameters[j].type.name);
        for (j = 0; j < method->local_count; ++j) CHECK(method->locals[j].name);
        if (method->code) { CHECK(method->code_size > 0); ++bodies; }
        else CHECK(method->flags & XXDECOMPILER_METHOD_UNSUPPORTED);
    }
    CHECK(bodies > 0);
    CHECK(xxdecompiler_method_at(program, xxdecompiler_method_count(program)) == NULL);
    CHECK(xxdecompiler_find_method(program,"#0") == 0);
    CHECK(xxdecompiler_find_method(program,"#18446744073709551616") == SIZE_MAX);
    CHECK(xxdecompiler_find_method(program,"#-1") == SIZE_MAX);
    CHECK(xxdecompiler_find_method(program,"missing-selector") == SIZE_MAX);
    printf("Inspected %s: %zu methods, %zu IL/DEX bodies\n",path,xxdecompiler_method_count(program),bodies);
    return program;
}

static void check_unsupported(const xxdecompiler_program *program)
{
    size_t i;
    int found = 0, bodyless = 0;
    for (i = 0; i < xxdecompiler_method_count(program); ++i) {
        const xxdecompiler_method *method = xxdecompiler_method_at(program,i);
        if ((method->flags & XXDECOMPILER_METHOD_UNSUPPORTED) && (!found || (!bodyless && !method->code))) {
            xxdecompiler_result result = {0};
            CHECK(xxdecompiler_decompile(program,i,NULL,&result) == XXDECOMPILER_UNSUPPORTED);
            CHECK(result.source == NULL && result.source_size == 0);
            xxdecompiler_result_free(&result); found = 1;
            if (!method->code) bodyless = 1;
            if (bodyless) break;
        }
    }
    CHECK(found && bodyless);
}

static void check_small_method(const xxdecompiler_program *program, const char *selector)
{
    size_t i, candidates = 0;
    int success = 0;
    if (selector) {
        xxdecompiler_result result = {0};
        i = xxdecompiler_find_method(program,selector); CHECK(i != SIZE_MAX);
        if (i == SIZE_MAX) return;
        CHECK(xxdecompiler_decompile(program,i,NULL,&result) == XXDECOMPILER_OK);
        CHECK(result.source && result.source_size > 0 && strstr(result.source,"return") != NULL);
        xxdecompiler_result_free(&result); return;
    }
    for (i = 0; i < xxdecompiler_method_count(program) && candidates < 64; ++i) {
        const xxdecompiler_method *method = xxdecompiler_method_at(program,i);
        xxdecompiler_result result = {0};
        if (!method->code || method->code_size > 8 || (method->flags & XXDECOMPILER_METHOD_UNSUPPORTED)) continue;
        ++candidates;
        if (xxdecompiler_decompile(program,i,NULL,&result) == XXDECOMPILER_OK) {
            CHECK(result.source && result.source_size > 0); success = 1;
        } else CHECK(result.source == NULL && result.source_size == 0);
        xxdecompiler_result_free(&result); if (success) break;
    }
    CHECK(success);
}

static void test_dex(const char *path, int oxygen, int standalone)
{
    xxdecompiler_program *program = open_program(path, oxygen ? 16197 : 256);
    const xxdecompiler_method *method;
    xxdecompiler_symbol symbol;
    size_t index;
    if (!program) return;
    index = xxdecompiler_find_method(program, oxygen
        ? "Lcom/oxygen/crackmeeasy/MainActivity;->onCreate(Landroid/os/Bundle;)V"
        : "Lat/markushi/ui/action/Action;->describeContents()I");
    CHECK(index != SIZE_MAX); method = xxdecompiler_method_at(program,index);
    if (method) {
        CHECK(method->language == XXDECOMPILER_JAVA && method->code_size > 0);
        CHECK(strcmp(method->owner,oxygen ? "com.oxygen.crackmeeasy.MainActivity" : "at.markushi.ui.action.Action") == 0);
        CHECK(method->resolve(method->resolve_context,XXDECOMPILER_SYMBOL_STRING,0,&symbol));
        CHECK(symbol.text != NULL && symbol.text_size < 65536 && symbol.type.kind == XXDECOMPILER_TYPE_STRING);
        CHECK(!method->resolve(method->resolve_context,XXDECOMPILER_SYMBOL_METHOD,UINT32_MAX,&symbol));
        CHECK(symbol.name == NULL && symbol.parameter_count == 0);
        if (oxygen) {
            xxdecompiler_result result = {0};
            CHECK(method->flags & XXDECOMPILER_METHOD_EXCEPTION_HANDLERS);
            CHECK(xxdecompiler_decompile(program,index,NULL,&result) == XXDECOMPILER_UNSUPPORTED);
            CHECK(result.source == NULL && result.source_size == 0);
            xxdecompiler_result_free(&result);
        }
    }
    if (oxygen) {
        index = xxdecompiler_find_method(program,"[I->clone()Ljava/lang/Object;"); CHECK(index != SIZE_MAX);
        method = xxdecompiler_method_at(program,index);
        CHECK(method && strcmp(method->owner,"int[]") == 0 && !method->code);
        check_small_method(program,NULL);
    } else check_small_method(program,"Lat/markushi/ui/action/Action;->describeContents()I");
    check_unsupported(program);
    CHECK(xxdecompiler_find_method(program,"entry") == SIZE_MAX);
    (void)standalone; /* Same resolver/index contract for extracted DEX. */
    xxdecompiler_close(program);
}

static void test_managed(const char *path, int sample)
{
    xxdecompiler_program *program = open_program(path,sample ? 0 : 3095);
    size_t index, i;
    const xxdecompiler_method *method;
    xxdecompiler_symbol symbol;
    int eh = 0, unsupported_signature = 0;
    if (!program) return;
    CHECK(xxdecompiler_find_method(program,"entry") != SIZE_MAX);
    CHECK(xxdecompiler_find_method(program,"0x06000001") == 0);
    CHECK(xxdecompiler_find_method(program,"0x06000000") == SIZE_MAX);
    CHECK(xxdecompiler_find_method(program,"0xFFFFFFFF") == SIZE_MAX);
    method = xxdecompiler_method_at(program,0);
    CHECK(method && method->language == XXDECOMPILER_CSHARP);
    CHECK(method->resolve(method->resolve_context,XXDECOMPILER_SYMBOL_METHOD,0x06000001,&symbol));
    CHECK(symbol.flags & XXDECOMPILER_SYMBOL_DISPATCH_KNOWN);
    if (sample) {
        index = xxdecompiler_find_method(program,"Demo.Program::Add(System.Int32,System.Int32)System.Int32");
        method = xxdecompiler_method_at(program,index); CHECK(method != NULL);
        if (method) {
            CHECK(method->return_type.kind == XXDECOMPILER_TYPE_I4 && strcmp(method->return_type.name,"int") == 0);
            CHECK(method->parameter_count == 2 && strcmp(method->parameters[0].name,"arg0") == 0);
            CHECK(method->resolve(method->resolve_context,XXDECOMPILER_SYMBOL_METHOD,0x06000000u + (uint32_t)index + 1,&symbol));
            CHECK(symbol.parameter_count == 2 && (symbol.flags & XXDECOMPILER_METHOD_STATIC));
            CHECK(method->resolve(method->resolve_context,XXDECOMPILER_SYMBOL_FIELD,0x04000001,&symbol));
            CHECK(symbol.type.kind == XXDECOMPILER_TYPE_I4 && (symbol.flags & XXDECOMPILER_METHOD_STATIC));
            CHECK(method->resolve(method->resolve_context,XXDECOMPILER_SYMBOL_STRING,0x70000001,&symbol));
            CHECK(symbol.text && symbol.text_size == 14 && memcmp(symbol.text,"managed sample",14) == 0);
        }
        check_small_method(program,"Demo.Program::Add(System.Int32,System.Int32)System.Int32");
    } else {
        CHECK(xxdecompiler_find_method(program,"0x06000137") == xxdecompiler_find_method(program,"entry"));
        for (i = 0; i < xxdecompiler_method_count(program); ++i) {
            xxdecompiler_result result = {0};
            method = xxdecompiler_method_at(program,i);
            if (!eh && (method->flags & XXDECOMPILER_METHOD_EXCEPTION_HANDLERS)) {
                CHECK(method->flags & XXDECOMPILER_METHOD_UNSUPPORTED);
                CHECK(xxdecompiler_decompile(program,i,NULL,&result) == XXDECOMPILER_UNSUPPORTED);
                CHECK(result.source == NULL && result.source_size == 0); eh = 1;
            }
            if ((method->flags & XXDECOMPILER_METHOD_UNSUPPORTED) && method->code &&
                !(method->flags & XXDECOMPILER_METHOD_EXCEPTION_HANDLERS)) unsupported_signature = 1;
            xxdecompiler_result_free(&result);
        }
        CHECK(eh && unsupported_signature); check_small_method(program,NULL);
    }
    check_unsupported(program); xxdecompiler_close(program);
}

static void test_malformed_file(void)
{
    /* CTest runs in its build directory. Never replace an existing file. */
    static const char path[] = "xxdecompiler-truncated-regression.bin";
    unsigned char truncated[64] = {'M','Z'};
    FILE *file = fopen(path,"rb");
    xxdecompiler_program *program;
    xxdecompiler_status status;
    if (file) { fclose(file); return; }
    file = fopen(path,"wb"); CHECK(file != NULL); if (!file) return;
    CHECK(fwrite(truncated,1,sizeof(truncated),file) == sizeof(truncated)); CHECK(fclose(file) == 0);
    program = xxdecompiler_open_file(path,&status);
    CHECK(program == NULL && status == XXDECOMPILER_INVALID_IMAGE); xxdecompiler_close(program);
    CHECK(remove(path) == 0);
}

static void test_pe_crlf(const char *input, const char *output)
{
    FILE *file;
    long size;
    unsigned char *bytes;
    xxdecompiler_program *original, *modified;
    size_t original_entry, modified_entry;
    size_t bytes_read;
    int close_status;
    const xxdecompiler_method *left, *right;
    /* A test output is disposable; never replace an existing user file. */
    file = fopen(output,"rb");
    if (file) { fclose(file); fprintf(stderr,"PE regression output already exists: %s\n",output); CHECK(0); return; }
    file = fopen(input,"rb"); CHECK(file != NULL); if (!file) return;
    if (fseek(file,0,SEEK_END) || (size = ftell(file)) < 64 || size > 256L * 1024L * 1024L || fseek(file,0,SEEK_SET)) {
        fclose(file); CHECK(0); return;
    }
    bytes = (unsigned char *)malloc((size_t)size); CHECK(bytes != NULL);
    if (!bytes) { fclose(file); return; }
    bytes_read = fread(bytes,1,(size_t)size,file);
    close_status = fclose(file);
    if (bytes_read != (size_t)size || close_status) { free(bytes); CHECK(0); return; }
    CHECK(bytes[0] == 'M' && bytes[1] == 'Z'); bytes[2] = '\r'; bytes[3] = '\n';
    file = fopen(output,"wb"); CHECK(file != NULL);
    if (!file) { free(bytes); return; }
    CHECK(fwrite(bytes,1,(size_t)size,file) == (size_t)size); CHECK(fclose(file) == 0); free(bytes);
    original = open_program(input,0); modified = open_program(output,0);
    if (original && modified) {
        CHECK(xxdecompiler_method_count(original) == xxdecompiler_method_count(modified));
        original_entry = xxdecompiler_find_method(original,"entry"); modified_entry = xxdecompiler_find_method(modified,"entry");
        CHECK(original_entry != SIZE_MAX && modified_entry == original_entry);
        left = xxdecompiler_method_at(original,original_entry); right = xxdecompiler_method_at(modified,modified_entry);
        CHECK(left && right && left->language == XXDECOMPILER_CSHARP && right->language == XXDECOMPILER_CSHARP);
        if (left && right) CHECK(!strcmp(left->selector,right->selector) && left->code_size == right->code_size);
    }
    xxdecompiler_close(original); xxdecompiler_close(modified); CHECK(remove(output) == 0);
}

int main(int argc,char **argv)
{
    xxdecompiler_status status;
    if (argc != 1 && argc != 3 && argc != 4 && argc != 6) {
        fprintf(stderr,"usage: test_files [--example|--oxygen|--dex|--managed|--msbuild PATH]\n"); return 2;
    }
    CHECK(xxdecompiler_open_file(NULL,&status) == NULL && status == XXDECOMPILER_INVALID_ARGUMENT);
    CHECK(xxdecompiler_method_count(NULL) == 0 && xxdecompiler_method_at(NULL,0) == NULL);
    CHECK(xxdecompiler_find_method(NULL,"entry") == SIZE_MAX); xxdecompiler_close(NULL);
    if (argc == 4) {
        if (strcmp(argv[1],"--pe-crlf")) return 2;
        test_pe_crlf(argv[2],argv[3]);
    } else if (argc == 3) {
        if (!strcmp(argv[1],"--example")) test_dex(argv[2],0,0);
        else if (!strcmp(argv[1],"--oxygen")) test_dex(argv[2],1,0);
        else if (!strcmp(argv[1],"--dex")) test_dex(argv[2],1,1);
        else if (!strcmp(argv[1],"--managed")) test_managed(argv[2],1);
        else if (!strcmp(argv[1],"--msbuild")) test_managed(argv[2],0);
        else { fprintf(stderr,"unknown fixture option: %s\n",argv[1]); return 2; }
    } else if (argc == 6) {
        test_dex(argv[1],0,0); test_dex(argv[2],1,0); test_dex(argv[3],1,1);
        test_managed(argv[4],1); test_managed(argv[5],0);
    }
    test_malformed_file();
    if (failures) { fprintf(stderr,"%u input adapter checks failed\n",failures); return EXIT_FAILURE; }
    puts("File input and resolver checks passed"); return EXIT_SUCCESS;
}
