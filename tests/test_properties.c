/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <xxfclib/formats/executable/dotnet/xx_dotnet_inspect.h>
#include <xxfclib/formats/executable/dotnet/xx_dotnet_reader.h>
#include <xxfclib/io/xx_io.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static void check_property(const xxdecompiler_program *program, const char *token, const char *declaration, const char *statement)
{
    xxdecompiler_result result = {0};
    size_t index = xxdecompiler_find_method(program, token);
    CHECK(index != SIZE_MAX);
    CHECK(xxdecompiler_decompile(program, index, NULL, &result) == XXDECOMPILER_OK);
    if (result.source) {
        CHECK(strstr(result.source, declaration) != NULL);
        CHECK(strstr(result.source, statement) != NULL);
        CHECK(strstr(result.source, "goto ") == NULL);
        CHECK(strstr(result.source, "__xdc_t") == NULL);
    } else CHECK(result.source != NULL);
    xxdecompiler_result_free(&result);
}

static void test_properties(const char *path)
{
    xxdecompiler_status status;
    xxdecompiler_program *program = xxdecompiler_open_file(path, &status);
    xxdecompiler_result result = {0};
    const xxdecompiler_method *method;
    size_t index;
    xxdecompiler_options small = {0};
    CHECK(program != NULL && status == XXDECOMPILER_OK);
    if (!program) return;
    CHECK(xxdecompiler_method_count(program) == 7); /* Six definitions and the DefaultMemberAttribute constructor reference. */
    check_property(program, "0x06000001", "public static string VersionHelpNamespace\n", "return \"ms-help://MS.SQLCC.v10\";");
    check_property(program, "0x06000002", "public static int Count\n", "return 42;");
    check_property(program, "0x06000003", "public static int Count\n", "private set\n");
    check_property(program, "0x06000004", "public int this[int arg0]\n", "return arg0;");
    check_property(program, "0x06000006", "public static int OtherValue\n", "return 99;");
    index = xxdecompiler_find_method(program, "0x06000003");
    CHECK(xxdecompiler_decompile(program, index, NULL, &result) == XXDECOMPILER_OK);
    CHECK(result.source && strstr(result.source, "int arg0 = value;") != NULL);
    CHECK(result.source && strstr(result.source, "return;") != NULL);
    xxdecompiler_result_free(&result);
    {
        xxdecompiler_options ilspy = {0};
        ilspy.syntax = XXDECOMPILER_SYNTAX_ILSPY;
        CHECK(xxdecompiler_decompile(program, index, &ilspy, &result) == XXDECOMPILER_OK);
        CHECK(result.source && strstr(result.source, "int arg0 = value;") == NULL);
        CHECK(result.source && strstr(result.source, "return;") == NULL);
        xxdecompiler_result_free(&result);
        index = xxdecompiler_find_method(program, "0x06000004");
        CHECK(xxdecompiler_decompile(program, index, &ilspy, &result) == XXDECOMPILER_OK);
        CHECK(result.source && strstr(result.source, "public int this[int index]\n") != NULL);
        CHECK(result.source && strstr(result.source, "return index;") != NULL);
    }
    xxdecompiler_result_free(&result);
    index = xxdecompiler_find_method(program, "0x06000005");
    CHECK(xxdecompiler_decompile(program, index, NULL, &result) == XXDECOMPILER_OK);
    CHECK(result.source && strstr(result.source, "get_Ordinary()") != NULL);
    xxdecompiler_result_free(&result);
    /* Raw bytecode callers do not acquire file-only property semantics. */
    index = xxdecompiler_find_method(program, "0x06000001");
    method = xxdecompiler_method_at(program, index);
    CHECK(xxdecompiler_decompile_method(method, NULL, &result) == XXDECOMPILER_OK);
    CHECK(result.source && strstr(result.source, "get_VersionHelpNamespace()") != NULL);
    xxdecompiler_result_free(&result);
    small.max_output_bytes = 40;
    CHECK(xxdecompiler_decompile(program, index, &small, &result) == XXDECOMPILER_LIMIT_REACHED);
    CHECK(result.source == NULL && result.source_size == 0);
    xxdecompiler_result_free(&result);
    xxdecompiler_close(program);
}

static void set_u16(uint8_t *where, unsigned value)
{
    where[0] = (uint8_t)value; where[1] = (uint8_t)(value >> 8);
}

/* All corruptions keep heap/table extents valid. Association validation must
 * reject these rather than produce a plausible but incorrect property. */
static void test_invalid(const char *path, int pointers)
{
    FILE *file = fopen(path, "rb");
    long length;
    uint8_t *original, *bytes;
    xx_io_device *device;
    xx_dotnet_inspection inspection;
    int64_t semantics, map, property, pointer = 0;
    int64_t getter, setter;
    uint32_t width;
    unsigned test;
    CHECK(file != NULL);
    if (!file) return;
    CHECK(fseek(file, 0, SEEK_END) == 0); length = ftell(file);
    CHECK(length > 0 && fseek(file, 0, SEEK_SET) == 0);
    if (length <= 0) { fclose(file); return; }
    original = (uint8_t *)malloc((size_t)length); bytes = (uint8_t *)malloc((size_t)length);
    CHECK(original && bytes);
    if (!original || !bytes) { free(original); free(bytes); fclose(file); return; }
    CHECK(fread(original, 1, (size_t)length, file) == (size_t)length); fclose(file);
    memset(&inspection, 0, sizeof(inspection));
    device = xx_io_mem_open_ro(original, (size_t)length);
    CHECK(device && xx_dotnet_inspect_analyze_from_device(&inspection, device, 0, NULL));
    CHECK(xx_dotnet_inspect_table_row(&inspection, 24, 1, &semantics, &width));
    CHECK(xx_dotnet_inspect_table_row(&inspection, 21, 1, &map, &width));
    CHECK(xx_dotnet_inspect_table_row(&inspection, 23, pointers ? 4 : 1, &property, &width));
    CHECK(xx_dotnet_inspect_table_row(&inspection, 6, 2, &getter, &width));
    CHECK(xx_dotnet_inspect_table_row(&inspection, 6, 3, &setter, &width));
    if (pointers) CHECK(xx_dotnet_inspect_table_row(&inspection, 22, 1, &pointer, &width));
    for (test = 0; test < (pointers ? 8u : 7u); ++test) {
        char output[80];
        xxdecompiler_status status;
        xxdecompiler_program *program;
        memcpy(bytes, original, (size_t)length);
        switch (test) {
            case 0: set_u16(bytes + semantics + 2, 6); break; /* Wrong declaring type. */
            case 1: set_u16(bytes + semantics, 3); break; /* Getter/setter combined. */
            case 2: memcpy(bytes + semantics + 6, bytes + semantics, 6); break; /* Duplicate getter. */
            case 3: set_u16(bytes + semantics + 6 + 4, ((pointers ? 4u : 1u) << 1) | 1u); break; /* int getter/string property. */
            case 4: set_u16(bytes + map + 2, 2); break; /* Unowned first property. */
            case 5: set_u16(bytes + map + 4, 2); break; /* Repeated PropertyMap owner. */
            case 6: set_u16(bytes + property + 4, 1); break; /* Method signature instead of property signature. */
            case 7: set_u16(bytes + pointer + 2, 4); break; /* Duplicate PropertyPtr target. */
        }
        (void)snprintf(output, sizeof(output), "xxdecompiler-property-invalid-%d-%u.bin", pointers, test);
        file = fopen(output, "wb"); CHECK(file != NULL);
        if (!file) continue;
        CHECK(fwrite(bytes, 1, (size_t)length, file) == (size_t)length); CHECK(fclose(file) == 0);
        program = xxdecompiler_open_file(output, &status);
        CHECK(program == NULL && status == XXDECOMPILER_INVALID_IMAGE);
        xxdecompiler_close(program); CHECK(remove(output) == 0);
    }
    for (test = 0; test < 3; ++test) {
        char output[80];
        xxdecompiler_status status;
        xxdecompiler_program *program;
        xxdecompiler_result result = {0};
        memcpy(bytes, original, (size_t)length);
        if (test == 0) memset(bytes + setter, 0, 4); /* A bodyless sibling must not silently disappear. */
        else if (test == 1) {
            set_u16(bytes + getter + 6, 0x894); /* protected getter and internal setter are incomparable. */
            set_u16(bytes + setter + 6, 0x893);
        } else set_u16(bytes + property + 2, 1); /* Qualified name needs unsupported explicit-interface recovery. */
        (void)snprintf(output, sizeof(output), "xxdecompiler-property-unsupported-%d-%u.bin", pointers, test);
        file = fopen(output, "wb"); CHECK(file != NULL);
        if (!file) continue;
        CHECK(fwrite(bytes, 1, (size_t)length, file) == (size_t)length); CHECK(fclose(file) == 0);
        program = xxdecompiler_open_file(output, &status);
        CHECK(program != NULL && status == XXDECOMPILER_OK);
        if (program) {
            size_t index = xxdecompiler_find_method(program, test == 2 ? "0x06000001" : "0x06000002");
            CHECK(xxdecompiler_decompile(program, index, NULL, &result) == XXDECOMPILER_UNSUPPORTED);
            CHECK(result.source == NULL && result.source_size == 0 && strstr(result.diagnostic, "property") != NULL);
            xxdecompiler_result_free(&result);
        }
        xxdecompiler_close(program); CHECK(remove(output) == 0);
    }
    xx_dotnet_inspect_free(&inspection); if (device) xx_io_close(device);
    free(original); free(bytes);
}

static void test_nondefault_item(const char *path)
{
    const char *output = "xxdecompiler-nondefault-item.bin";
    FILE *file = fopen(path, "rb");
    long length;
    uint8_t *bytes;
    xx_io_device *device;
    xx_dotnet_inspection inspection;
    int64_t offset, blob_offset;
    uint32_t width, blob_size, blob_index;
    xxdecompiler_status status;
    xxdecompiler_program *program;
    xxdecompiler_result result = {0};
    size_t index;
    CHECK(file != NULL); if (!file) return;
    CHECK(fseek(file, 0, SEEK_END) == 0); length = ftell(file);
    CHECK(length > 0 && fseek(file, 0, SEEK_SET) == 0);
    if (length <= 0) { fclose(file); return; }
    bytes = (uint8_t *)malloc((size_t)length); CHECK(bytes != NULL);
    if (!bytes) { fclose(file); return; }
    CHECK(fread(bytes, 1, (size_t)length, file) == (size_t)length); fclose(file);
    memset(&inspection, 0, sizeof(inspection));
    device = xx_io_mem_open_ro(bytes, (size_t)length);
    CHECK(device && xx_dotnet_inspect_analyze_from_device(&inspection, device, 0, NULL));
    CHECK(xx_dotnet_inspect_table_row(&inspection, 12, 1, &offset, &width));
    /* Last column is the blob heap index; fixtures keep it two bytes wide. */
    CHECK(inspection.cli.nBlobIndexSize == 2 && width >= 2);
    blob_index = (uint32_t)bytes[offset + width - 2] | ((uint32_t)bytes[offset + width - 1] << 8);
    CHECK(xx_dotnet_inspect_blob(&inspection, blob_index, &blob_offset, &blob_size));
    CHECK(blob_size == 9 && memcmp(bytes + blob_offset + 3, "Item", 4) == 0);
    memcpy(bytes + blob_offset + 3, "Else", 4); /* Item is no longer the declared default member. */
    xx_dotnet_inspect_free(&inspection); if (device) xx_io_close(device);
    file = fopen(output, "wb"); CHECK(file != NULL);
    if (file) { CHECK(fwrite(bytes, 1, (size_t)length, file) == (size_t)length); CHECK(fclose(file) == 0); }
    free(bytes);
    program = xxdecompiler_open_file(output, &status);
    CHECK(program && status == XXDECOMPILER_OK);
    if (program) {
        index = xxdecompiler_find_method(program, "0x06000004");
        CHECK(index != SIZE_MAX);
        xxdecompiler_options ilspy = {0};
        CHECK(xxdecompiler_decompile(program, index, NULL, &result) == XXDECOMPILER_UNSUPPORTED);
        CHECK(result.source == NULL);
        xxdecompiler_result_free(&result);
        ilspy.syntax = XXDECOMPILER_SYNTAX_ILSPY;
        CHECK(xxdecompiler_decompile(program, index, &ilspy, &result) == XXDECOMPILER_OK);
        CHECK(result.source && strstr(result.source, "get_Item(int index)") != NULL);
        CHECK(result.source && strstr(result.source, "this[") == NULL);
        xxdecompiler_result_free(&result);
    }
    xxdecompiler_close(program); CHECK(remove(output) == 0);
}

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "usage: test_properties Properties.dll PropertyPointers.dll\n"); return 2; }
    test_properties(argv[1]); test_properties(argv[2]);
    test_invalid(argv[1], 0); test_invalid(argv[2], 1);
    test_nondefault_item(argv[1]); test_nondefault_item(argv[2]);
    return failures ? 1 : 0;
}
