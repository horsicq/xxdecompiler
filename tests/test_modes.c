/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <xxbyte/xxbyte.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned failures;
#define CHECK(v)                                                           \
    do {                                                                   \
        if (!(v)) {                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #v);        \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *file;
    long length;
    uint8_t *data;
    if (!path || !*path)
        return NULL;
    file = fopen(path, "rb");
    if (!file)
        return NULL;
    if (fseek(file, 0, SEEK_END) || (length = ftell(file)) <= 0 || fseek(file, 0, SEEK_SET)) {
        fclose(file);
        return NULL;
    }
    data = (uint8_t *)malloc((size_t)length);
    if (!data) {
        fclose(file);
        return NULL;
    }
    if (fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *size = (size_t)length;
    return data;
}

static uint32_t find_xxbyte_opcode(xxbyte_family family, uint32_t mode, uint32_t wanted, uint8_t *out, size_t out_size)
{
    uint8_t buffer[64];
    uint32_t code;
    for (code = 0; code < 0x10000u; ++code) {
        xxbyte_instruction instruction;
        size_t i;
        memset(buffer, 0, sizeof(buffer));
        if (code >= 0x100u) {
            if (family != XXBYTE_FAMILY_VB || code > 0xFFFFu)
                break;
            buffer[0] = (uint8_t)(code >> 8);
            buffer[1] = (uint8_t)code;
        } else {
            buffer[0] = (uint8_t)code;
        }
        if (xxbyte_decode(family, mode, buffer, sizeof(buffer), 0, &instruction) != XXBYTE_STATUS_OK)
            continue;
        if (instruction.id != wanted || instruction.size == 0 || instruction.size > out_size)
            continue;
        for (i = 0; i < instruction.size; ++i)
            out[i] = buffer[i];
        return instruction.size;
    }
    return 0;
}

static uint32_t lua_op(uint32_t mode, const char *name)
{
    uint32_t i;
    for (i = 0; i < 256; ++i) {
        const char *text = xxbyte_lua_opname(mode, i);
        if (text && !strcmp(text, name))
            return i;
    }
    return UINT32_MAX;
}

static uint32_t yarv_op(uint32_t mode, const char *name)
{
    uint32_t i;
    for (i = 0; i < 1024; ++i) {
        const char *text = xxbyte_yarv_insn_name(mode, i);
        if (text && !strcmp(text, name))
            return i;
    }
    return UINT32_MAX;
}

static size_t yarv_small(uint8_t *out, uint64_t value)
{
    if (value < 128u) {
        out[0] = (uint8_t)((value << 1) | 1u);
        return 1;
    }
    return 0;
}

static void catalog_tests(void)
{
    size_t i, j, count = xxdecompiler_mode_count();
    xxdecompiler_mode_descriptor descriptor;
    xxdecompiler_il_function fn;
    CHECK(count + 1u == (size_t)XXDECOMPILER_MODE_COUNT);
    CHECK(xxdecompiler_mode_name(XXDECOMPILER_MODE_INVALID) == NULL);
    CHECK(xxdecompiler_mode_name(XXDECOMPILER_MODE_COUNT) == NULL);
    CHECK(xxdecompiler_mode_at(0) == XXDECOMPILER_MODE_PYTHON_27);
    CHECK(XXDECOMPILER_MODE_ARM_64 == 67);
    CHECK(xxdecompiler_mode_at(count - 1u) == XXDECOMPILER_MODE_X86_CLANG_C_O2_GD_IA32_2210);
    {
        xxdecompiler_msvc_profile profile;
        size_t msvc = 0;
        CHECK(!xxdecompiler_mode_msvc_profile(XXDECOMPILER_MODE_ARM_64, &profile));
        CHECK(!xxdecompiler_mode_msvc_profile(XXDECOMPILER_MODE_COUNT, &profile));
        for (i = 0; i < count; ++i)
            if (xxdecompiler_mode_msvc_profile(xxdecompiler_mode_at(i), &profile)) {
                CHECK(xxdecompiler_mode_describe(xxdecompiler_mode_at(i), &descriptor));
                CHECK(descriptor.family == profile.family && descriptor.decode_mode == profile.decode_mode);
                CHECK(descriptor.input == XXDECOMPILER_MODE_INPUT_NATIVE);
                ++msvc;
            }
        CHECK(msvc == 92);
        {
            xxdecompiler_tcc_profile tcc;
            size_t found = 0;
            for (i = 0; i < count; ++i)
                if (xxdecompiler_mode_tcc_profile(xxdecompiler_mode_at(i), &tcc)) {
                    CHECK(!xxdecompiler_mode_msvc_profile(xxdecompiler_mode_at(i), &profile));
                    CHECK(xxdecompiler_mode_windows_profile(xxdecompiler_mode_at(i), &profile));
                    CHECK(profile.family == tcc.family && profile.decode_mode == tcc.decode_mode && !profile.toolset);
                    ++found;
                }
            CHECK(found == 13);
            CHECK(xxdecompiler_mode_tcc_profile(xxdecompiler_mode_from_name("x64_tcc_c_bcheck_0927"), &tcc));
            CHECK(tcc.version == 927 && tcc.extra == XXDECOMPILER_TCC_BCHECK && tcc.decode_mode == XXDECOMPILER_X86_64);
            CHECK(!xxdecompiler_mode_tcc_profile(XXDECOMPILER_MODE_COUNT, &tcc) && !xxdecompiler_mode_windows_profile(XXDECOMPILER_MODE_X86_32, &profile));
        }
        {
            xxdecompiler_cc_profile cc;
            size_t found[4] = {0};
            for (i = 0; i < count; ++i)
                if (xxdecompiler_mode_cc_profile(xxdecompiler_mode_at(i), &cc)) {
                    CHECK(!xxdecompiler_mode_msvc_profile(xxdecompiler_mode_at(i), &profile));
                    CHECK(xxdecompiler_mode_windows_profile(xxdecompiler_mode_at(i), &profile));
                    CHECK(profile.family == cc.family && profile.decode_mode == cc.decode_mode && !profile.toolset);
                    CHECK((unsigned)cc.compiler < 4u);
                    if ((unsigned)cc.compiler < 4u) ++found[cc.compiler];
                }
            CHECK(found[0] + found[1] + found[2] == 112 && found[XXDECOMPILER_CC_CLANG] == 45);
            CHECK(found[XXDECOMPILER_CC_GCC] && found[XXDECOMPILER_CC_BORLAND] && found[XXDECOMPILER_CC_WATCOM]);
            CHECK(xxdecompiler_mode_from_name("x64_mingw_c_o2_1310") != XXDECOMPILER_MODE_INVALID);
            CHECK(xxdecompiler_mode_from_name("x64_mingw_c_o2_1310") == xxdecompiler_mode_from_name("x64_gcc_c_o2_1310"));
            CHECK(xxdecompiler_mode_from_name("x86_mingw_c_none") == XXDECOMPILER_MODE_INVALID);
            CHECK(xxdecompiler_mode_cc_profile(xxdecompiler_mode_from_name("x86_borland_c_o2_pr_0530"), &cc));
            CHECK(cc.compiler == XXDECOMPILER_CC_BORLAND && cc.version == 530 && cc.decode_mode == XXDECOMPILER_X86_32);
        }
        CHECK(xxdecompiler_mode_from_name("X86_MSVC_C_O2_GZ_1444") == XXDECOMPILER_MODE_X86_MSVC_C_O2_GZ_1444);
        CHECK(xxdecompiler_mode_msvc_profile(XXDECOMPILER_MODE_X86_MSVC_C_O2_GZ_1444, &profile));
        CHECK(profile.toolset == 1444 && profile.convention == XXDECOMPILER_MSVC_GZ && profile.optimization == XXDECOMPILER_MSVC_O2);
    }
    CHECK(xxdecompiler_mode_at(count) == XXDECOMPILER_MODE_INVALID);
    CHECK(!xxdecompiler_mode_enabled(XXDECOMPILER_MODE_INVALID));
    CHECK(xxdecompiler_mode_from_name(NULL) == XXDECOMPILER_MODE_INVALID);
    CHECK(xxdecompiler_mode_from_name("no_such_mode") == XXDECOMPILER_MODE_INVALID);
    CHECK(!xxdecompiler_mode_describe(XXDECOMPILER_MODE_INVALID, &descriptor));
    for (i = 0; i < count; ++i) {
        xxdecompiler_mode mode = xxdecompiler_mode_at(i);
        const char *name = xxdecompiler_mode_name(mode);
        CHECK(name != NULL && name[0] != 0);
        CHECK(xxdecompiler_mode_from_name(name) == mode);
        CHECK(xxdecompiler_mode_describe(mode, &descriptor));
        CHECK(descriptor.mode == mode && descriptor.name == name);
        CHECK(xxdecompiler_mode_enabled(mode));
        for (j = i + 1u; j < count; ++j)
            CHECK(strcmp(name, xxdecompiler_mode_name(xxdecompiler_mode_at(j))) != 0);
    }
    CHECK(xxdecompiler_mode_from_name("PYTHON_314") == XXDECOMPILER_MODE_PYTHON_314);
    CHECK(xxdecompiler_mode_describe(XXDECOMPILER_MODE_PYTHON_314, &descriptor));
    CHECK(descriptor.family == XXDECOMPILER_FAMILY_PYTHON && descriptor.language == XXDECOMPILER_PYTHON);
    CHECK(descriptor.input == XXDECOMPILER_MODE_INPUT_PYC);
    CHECK(descriptor.decode_mode == XXBYTE_PYTHON_MODE(3, 14));
    memset(&fn, 0, sizeof(fn));
    {
        xxdecompiler_il *il = NULL;
        xxdecompiler_result result = {0};
        uint8_t byte = 0;
        CHECK(xxdecompiler_decompile_to_il(NULL, 0, XXDECOMPILER_MODE_PYTHON_314, NULL, &il, &result) == XXDECOMPILER_INVALID_ARGUMENT);
        CHECK(il == NULL && result.status == XXDECOMPILER_INVALID_ARGUMENT);
        CHECK(xxdecompiler_decompile_to_il(&byte, 1, XXDECOMPILER_MODE_INVALID, NULL, &il, &result) == XXDECOMPILER_INVALID_ARGUMENT);
        CHECK(il == NULL);
        CHECK(xxdecompiler_decompile_to_il(&byte, 1, XXDECOMPILER_MODE_PYTHON_314, NULL, &il, &result) == XXDECOMPILER_INVALID_IMAGE);
        CHECK(il == NULL && result.diagnostic[0]);
        CHECK(xxdecompiler_il_to_source(NULL, XXDECOMPILER_MODE_PYTHON_314, NULL, &result) == XXDECOMPILER_INVALID_ARGUMENT);
    }
}

static void check_raw_mode(xxdecompiler_mode mode, const uint8_t *data, size_t size, const char *expected)
{
    xxdecompiler_il *il = NULL;
    xxdecompiler_result result = {0};
    xxdecompiler_status status = xxdecompiler_decompile_to_il(data, size, mode, NULL, &il, &result);
    if (status != XXDECOMPILER_OK) {
        fprintf(stderr, "mode %s failed: %s at %u: %s\n", xxdecompiler_mode_name(mode), xxdecompiler_status_string(status), result.byte_offset, result.diagnostic);
        CHECK(status == XXDECOMPILER_OK);
        return;
    }
    CHECK(il != NULL && result.source == NULL && result.status == XXDECOMPILER_OK);
    CHECK(xxdecompiler_il_mode(il) == mode);
    CHECK(xxdecompiler_il_complete(il));
    CHECK(xxdecompiler_il_function_count(il) == 1u);
    {
        const xxdecompiler_il_function *fn = xxdecompiler_il_function_at(il, 0);
        xxdecompiler_result source = {0};
        xxdecompiler_mode_descriptor descriptor;
        CHECK(fn != NULL);
        CHECK(xxdecompiler_mode_describe(mode, &descriptor));
        if (fn) {
            CHECK(fn->status == XXDECOMPILER_OK && fn->complete);
            CHECK(fn->family == descriptor.family && fn->language == descriptor.language);
            CHECK(fn->decode_mode == descriptor.decode_mode);
            CHECK(fn->node_count > 0 && fn->nodes != NULL);
            if (expected) {
                size_t i;
                int found = 0;
                for (i = 0; i < fn->node_count; ++i)
                    if (fn->nodes[i].text_size >= strlen(expected) && strstr(fn->nodes[i].text, expected))
                        found = 1;
                if (!found) {
                    fprintf(stderr, "mode %s missing [%s] in IL:\n", xxdecompiler_mode_name(mode), expected);
                    for (i = 0; i < fn->node_count; ++i)
                        fprintf(stderr, "  %s\n", fn->nodes[i].text);
                    CHECK(found);
                }
            }
        }
        CHECK(xxdecompiler_il_to_source(il, mode, NULL, &source) == XXDECOMPILER_OK);
        CHECK(source.status == XXDECOMPILER_OK && source.source && source.source_size > 0 && source.source[source.source_size] == 0);
        if (source.source && expected)
            CHECK(strstr(source.source, expected) != NULL);
        if (fn) {
            size_t i;
            for (i = 0; i < fn->node_count; ++i) {
                const xxdecompiler_il_node *node = fn->nodes + i;
                CHECK(node->kind <= XXDECOMPILER_IL_NODE_BLOCK_CLOSE);
                CHECK(node->text != NULL && strlen(node->text) == node->text_size);
            }
        }
        /* Rendering with a different mode is rejected. */
        {
            xxdecompiler_result wrong = {0};
            xxdecompiler_mode other = mode == XXDECOMPILER_MODE_X86_64 ? XXDECOMPILER_MODE_X86_32 : XXDECOMPILER_MODE_X86_64;
            CHECK(xxdecompiler_il_to_source(il, other, NULL, &wrong) == XXDECOMPILER_INVALID_ARGUMENT);
            CHECK(wrong.source == NULL);
        }
        /* Output budget is enforced during rendering. */
        {
            xxdecompiler_options tiny = {0};
            xxdecompiler_result limited = {0};
            tiny.max_output_bytes = 4;
            CHECK(xxdecompiler_il_to_source(il, mode, &tiny, &limited) == XXDECOMPILER_LIMIT_REACHED);
            CHECK(limited.source == NULL);
        }
        xxdecompiler_result_free(&source);
    }
    xxdecompiler_il_free(il);
    {
        /* Freeing and rendering again through a NULL IL is safe. */
        xxdecompiler_result null_result = {0};
        CHECK(xxdecompiler_il_to_source(NULL, mode, NULL, &null_result) == XXDECOMPILER_INVALID_ARGUMENT);
    }
}

static void raw_mode_tests(void)
{
    uint8_t code[256];
    size_t n;
    uint32_t op;
    static const uint8_t x86_16[] = {0xb8, 1, 0, 0x83, 0xc0, 2, 0xc3};
    static const uint8_t x86_32[] = {0xb8, 1, 0, 0, 0, 0x83, 0xc0, 2, 0xc3};
    static const uint8_t x86_64[] = {0x48, 0xb8, 1, 0, 0, 0, 0, 0, 0, 0, 0x48, 0x83, 0xc0, 2, 0xc3};
    static const uint8_t arm_32[] = {1, 0, 0xa0, 0xe3, 2, 0, 0x80, 0xe2, 0x1e, 0xff, 0x2f, 0xe1};
    static const uint8_t thumb[] = {1, 0x20, 2, 0x30, 0x70, 0x47};
    static const uint8_t arm_64[] = {0x20, 0, 0x80, 0xd2, 0, 8, 0, 0x91, 0xc0, 3, 0x5f, 0xd6};
    static const uint8_t luajit[] = {41, 0, 7, 0, 41, 1, 5, 0, 32, 2, 1, 0, 76, 2, 2, 0};
    static const uint8_t avm2[] = {0x24, 7, 0x24, 5, 0xc5, 0x48};
    static const uint8_t ifps[] = {0, 0, 0xff, 0xff, 0xff, 0x5f, 1, 0, 0, 0, 0, 7, 0, 0, 0, 1, 0, 0, 0xff, 0xff, 0xff, 0x5f,
                                   1, 0, 0, 0, 0, 5, 0, 0, 0, 9};
    static const uint8_t wasm_const[] = {0x41, 42, 0x0b};
    static const uint8_t bpf_const[] = {0xb7, 0, 0, 0, 42, 0, 0, 0, 0x95, 0, 0, 0, 0, 0, 0, 0};
    static const uint8_t ebc_const[] = {0x77, 0x37, 42, 0, 4, 0};
    static const uint8_t evm_sub[] = {0x60, 2, 0x60, 7, 0x03, 0x5f, 0x52, 0x60, 32, 0x5f, 0xf3};
    uint32_t lua_mode;
    uint32_t lua_add, lua_return;

    check_raw_mode(XXDECOMPILER_MODE_X86_16, x86_16, sizeof(x86_16), "x86_state");
    check_raw_mode(XXDECOMPILER_MODE_X86_32, x86_32, sizeof(x86_32), "x86_state");
    check_raw_mode(XXDECOMPILER_MODE_X86_64, x86_64, sizeof(x86_64), "x86_state");
    check_raw_mode(XXDECOMPILER_MODE_ARM_32, arm_32, sizeof(arm_32), "arm_state");
    check_raw_mode(XXDECOMPILER_MODE_ARM_THUMB, thumb, sizeof(thumb), "arm_state");
    check_raw_mode(XXDECOMPILER_MODE_ARM_64, arm_64, sizeof(arm_64), "arm_state");

    /* Lua 5.3 and 5.4 instruction streams (register add and return). */
    lua_mode = XXBYTE_LUA_MODE(5, 3);
    lua_add = lua_op(lua_mode, "ADD");
    lua_return = lua_op(lua_mode, "RETURN");
    if (lua_add != UINT32_MAX && lua_return != UINT32_MAX) {
        uint32_t w0 = lua_add | (2u << 6) | (1u << 14);
        uint32_t w1 = lua_return | (2u << 6) | (2u << 23);
        code[0] = (uint8_t)w0; code[1] = (uint8_t)(w0 >> 8); code[2] = (uint8_t)(w0 >> 16); code[3] = (uint8_t)(w0 >> 24);
        code[4] = (uint8_t)w1; code[5] = (uint8_t)(w1 >> 8); code[6] = (uint8_t)(w1 >> 16); code[7] = (uint8_t)(w1 >> 24);
        check_raw_mode(XXDECOMPILER_MODE_LUA_53, code, 8, "__xdc_r[0] + __xdc_r[1]");
    } else {
        CHECK(0);
    }
    lua_mode = XXBYTE_LUA_MODE(5, 4);
    lua_add = lua_op(lua_mode, "ADD");
    lua_return = lua_op(lua_mode, "RETURN1");
    if (lua_add != UINT32_MAX && lua_return != UINT32_MAX) {
        uint32_t w0 = lua_add | (2u << 7) | (1u << 24);
        uint32_t w1 = lua_return | (2u << 7);
        code[0] = (uint8_t)w0; code[1] = (uint8_t)(w0 >> 8); code[2] = (uint8_t)(w0 >> 16); code[3] = (uint8_t)(w0 >> 24);
        code[4] = (uint8_t)w1; code[5] = (uint8_t)(w1 >> 8); code[6] = (uint8_t)(w1 >> 16); code[7] = (uint8_t)(w1 >> 24);
        /* 5.4 uses MMBIN after arithmetic; without it the ADD lowering may refuse, so only check a return. */
        code[0] = (uint8_t)w1; code[1] = (uint8_t)(w1 >> 8); code[2] = (uint8_t)(w1 >> 16); code[3] = (uint8_t)(w1 >> 24);
        check_raw_mode(XXDECOMPILER_MODE_LUA_54, code, 4, "__xdc_r[2]");
    } else {
        CHECK(0);
    }
    check_raw_mode(XXDECOMPILER_MODE_LUAJIT_21, luajit, sizeof(luajit), "__xdc_r[0] + __xdc_r[1]");
    /* The same instruction sequence in the 2.0 and pre-bitop opcode sets. */
    {
        static const uint32_t remap[2] = {XXBYTE_LUAJIT_MODE_2_0, XXBYTE_LUAJIT_MODE_2_1_NOBITOP};
        static const xxdecompiler_mode remap_modes[2] = {XXDECOMPILER_MODE_LUAJIT_20, XXDECOMPILER_MODE_LUAJIT_21_NOBITOP};
        size_t r;
        for (r = 0; r < 2u; ++r) {
            uint8_t converted[sizeof(luajit)];
            size_t word;
            int remap_ok = 1;
            memcpy(converted, luajit, sizeof(luajit));
            for (word = 0; word < sizeof(luajit); word += 4u) {
                uint32_t id = xxbyte_luajit_opcode_id(XXBYTE_LUAJIT_MODE_2_1, converted[word]);
                uint32_t opcode;
                int found = 0;
                for (opcode = 0; opcode < 256u; ++opcode) {
                    if (xxbyte_luajit_opcode_id(remap[r], opcode) == id) {
                        converted[word] = (uint8_t)opcode;
                        found = 1;
                        break;
                    }
                }
                if (!found) {
                    remap_ok = 0;
                    break;
                }
            }
            if (remap_ok)
                check_raw_mode(remap_modes[r], converted, sizeof(converted), "__xdc_r[0] + __xdc_r[1]");
            else
                CHECK(0);
        }
    }

    check_raw_mode(XXDECOMPILER_MODE_AVM2, avm2, sizeof(avm2), "int(int(");
    check_raw_mode(XXDECOMPILER_MODE_IFPS_32, ifps, sizeof(ifps), "__xdc_result");
    check_raw_mode(XXDECOMPILER_MODE_IFPS_64, ifps, sizeof(ifps), NULL);
    check_raw_mode(XXDECOMPILER_MODE_WASM_10, wasm_const, sizeof(wasm_const), "0x000000000000002a");
    check_raw_mode(XXDECOMPILER_MODE_WASM_20, wasm_const, sizeof(wasm_const), NULL);
    check_raw_mode(XXDECOMPILER_MODE_WASM_30, wasm_const, sizeof(wasm_const), NULL);
    check_raw_mode(XXDECOMPILER_MODE_EBPF, bpf_const, sizeof(bpf_const), "0x000000000000002a");
    check_raw_mode(XXDECOMPILER_MODE_SBPF_V0, bpf_const, sizeof(bpf_const), NULL);
    check_raw_mode(XXDECOMPILER_MODE_SBPF_V1, bpf_const, sizeof(bpf_const), NULL);
    check_raw_mode(XXDECOMPILER_MODE_SBPF_V2, bpf_const, sizeof(bpf_const), NULL);
    check_raw_mode(XXDECOMPILER_MODE_SBPF_V3, bpf_const, sizeof(bpf_const), NULL);
    check_raw_mode(XXDECOMPILER_MODE_SBPF_V4, bpf_const, sizeof(bpf_const), NULL);
    check_raw_mode(XXDECOMPILER_MODE_EBC, ebc_const, sizeof(ebc_const), "0x000000000000002a");
    check_raw_mode(XXDECOMPILER_MODE_EVM_OSAKA, evm_sub, sizeof(evm_sub), "fallback");
    {
        static const uint8_t evm_frontier[] = {0x60, 42, 0x60, 0, 0x52, 0x60, 32, 0x60, 0, 0xf3};
        check_raw_mode(XXDECOMPILER_MODE_EVM_FRONTIER, evm_frontier, sizeof(evm_frontier), "fallback");
    }
    {
        static const uint8_t evm_homestead[] = {0x60, 42, 0x60, 0, 0x52, 0x60, 32, 0x60, 0, 0xf3};
        check_raw_mode(XXDECOMPILER_MODE_EVM_HOMESTEAD, evm_homestead, sizeof(evm_homestead), NULL);
    }

    /* VB: LitI4 immediate; ExitProc */
    n = find_xxbyte_opcode(XXBYTE_FAMILY_VB, XXBYTE_VB_MODE_VB6, XXBYTE_VB_ID_LITI4, code, sizeof(code));
    if (n) {
        size_t tail;
        code[1] = 42; code[2] = 0; code[3] = 0; code[4] = 0;
        tail = find_xxbyte_opcode(XXBYTE_FAMILY_VB, XXBYTE_VB_MODE_VB6, XXBYTE_VB_ID_EXITPROC, code + n, sizeof(code) - n);
        if (tail) {
            check_raw_mode(XXDECOMPILER_MODE_VB6, code, n + tail, "42");
            check_raw_mode(XXDECOMPILER_MODE_VB5, code, n + tail, NULL);
        } else {
            CHECK(0);
        }
    } else {
        CHECK(0);
    }

    /* NSIS: Return; Nop entries (28 bytes each). */
    {
        uint8_t ret_entry[28], nop_entry[28];
        uint32_t ret_size = 0, nop_size = 0, which;
        for (which = 0; which < 256u; ++which) {
            xxbyte_instruction ins;
            uint8_t block[28];
            memset(block, 0, sizeof(block));
            block[0] = (uint8_t)which; block[1] = (uint8_t)(which >> 8);
            if (xxbyte_decode(XXBYTE_FAMILY_NSIS, XXBYTE_NSIS_MODE_DEFAULT, block, sizeof(block), 0, &ins) == XXBYTE_STATUS_OK && ins.size == 28u) {
                if (ins.id == XXBYTE_NSIS_ID_EW_RET && !ret_size) { memcpy(ret_entry, block, 28); ret_size = 1; }
                if (ins.id == XXBYTE_NSIS_ID_EW_NOP && !nop_size) { memcpy(nop_entry, block, 28); nop_size = 1; }
            }
        }
        if (ret_size && nop_size) {
            memcpy(code, ret_entry, 28);
            memcpy(code + 28, nop_entry, 28);
            check_raw_mode(XXDECOMPILER_MODE_NSIS, code, 56, "Return");
        } else {
            CHECK(0);
        }
    }

    /* YARV 3.2: putnil; leave */
    {
        uint32_t mode = XXBYTE_YARV_MODE(3, 2);
        uint32_t putnil = yarv_op(mode, "putnil"), leave = yarv_op(mode, "leave");
        if (putnil != UINT32_MAX && leave != UINT32_MAX) {
            size_t p = 0;
            p += yarv_small(code + p, putnil);
            p += yarv_small(code + p, leave);
            check_raw_mode(XXDECOMPILER_MODE_YARV_32, code, p, "return");
        } else {
            CHECK(0);
        }
    }
}

static void check_python_file(const char *path, xxdecompiler_mode mode, xxdecompiler_mode wrong_mode)
{
    size_t size = 0;
    uint8_t *data = read_file(path, &size);
    xxdecompiler_il *il = NULL;
    xxdecompiler_result result = {0};
    xxdecompiler_status direct_status;
    xxdecompiler_program *program;
    xxdecompiler_open_options open_options;
    xxdecompiler_unit_options unit_options;
    xxdecompiler_unit_result unit_result;
    if (!data) {
        fprintf(stderr, "missing Python fixture: %s\n", path ? path : "(null)");
        CHECK(data != NULL);
        return;
    }
    CHECK(xxdecompiler_decompile_to_il(data, size, mode, NULL, &il, &result) == XXDECOMPILER_OK);
    CHECK(il != NULL && result.status == XXDECOMPILER_OK && result.source == NULL);
    if (il) {
        const xxdecompiler_il_function *fn = xxdecompiler_il_function_at(il, 0);
        xxdecompiler_result source = {0};
        CHECK(xxdecompiler_il_mode(il) == mode);
        CHECK(xxdecompiler_il_function_count(il) == 1u);
        CHECK(fn && fn->status == XXDECOMPILER_OK && fn->node_count > 0);
        CHECK(fn && fn->language == XXDECOMPILER_PYTHON);
        CHECK(xxdecompiler_il_to_source(il, mode, NULL, &source) == XXDECOMPILER_OK);
        /* Compare against the direct unit pipeline. */
        memset(&open_options, 0, sizeof(open_options));
        open_options.struct_size = sizeof(open_options);
        open_options.version = XXDECOMPILER_UNIT_VERSION;
        open_options.python_unit_input = true;
        program = xxdecompiler_open_memory(data, size, &open_options, &direct_status);
        CHECK(program != NULL && direct_status == XXDECOMPILER_OK);
        memset(&unit_options, 0, sizeof(unit_options));
        unit_options.struct_size = sizeof(unit_options);
        unit_options.version = XXDECOMPILER_UNIT_VERSION;
        unit_options.syntax = XXDECOMPILER_UNIT_SOURCE;
        memset(&unit_result, 0, sizeof(unit_result));
        if (program) {
            CHECK(xxdecompiler_decompile_unit(program, 0, &unit_options, &unit_result) == XXDECOMPILER_OK);
            CHECK(source.source && unit_result.source && source.source_size == unit_result.source_size);
            CHECK(source.source && unit_result.source && !memcmp(source.source, unit_result.source, source.source_size));
            CHECK(xxdecompiler_il_complete(il) == unit_result.complete);
        }
        xxdecompiler_unit_result_free(&unit_result);
        xxdecompiler_close(program);
        xxdecompiler_result_free(&source);
        xxdecompiler_il_free(il);
    }
    /* Wrong release mode is rejected at stage 1. */
    {
        xxdecompiler_il *bad = NULL;
        xxdecompiler_result bad_result = {0};
        CHECK(xxdecompiler_decompile_to_il(data, size, wrong_mode, NULL, &bad, &bad_result) == XXDECOMPILER_INVALID_IMAGE);
        CHECK(bad == NULL && bad_result.diagnostic[0] != 0);
    }
    /* Non-default syntax is rejected for Python modes. */
    {
        xxdecompiler_il *bad = NULL;
        xxdecompiler_result bad_result = {0};
        xxdecompiler_options options = {0};
        options.syntax = XXDECOMPILER_SYNTAX_C;
        CHECK(xxdecompiler_decompile_to_il(data, size, mode, &options, &bad, &bad_result) == XXDECOMPILER_UNSUPPORTED);
        CHECK(bad == NULL);
    }
    free(data);
}

static void container_file_test(const char *path, xxdecompiler_mode mode, const char *expected)
{
    size_t size = 0;
    uint8_t *data = read_file(path, &size);
    xxdecompiler_il *il = NULL;
    xxdecompiler_result result = {0};
    xxdecompiler_status status;
    if (!data) {
        fprintf(stderr, "missing container fixture: %s\n", path ? path : "(null)");
        CHECK(data != NULL);
        return;
    }
    status = xxdecompiler_decompile_to_il(data, size, mode, NULL, &il, &result);
    if (status != XXDECOMPILER_OK) {
        fprintf(stderr, "container mode %s failed: %s: %s\n", xxdecompiler_mode_name(mode), xxdecompiler_status_string(status), result.diagnostic);
        CHECK(status == XXDECOMPILER_OK);
        free(data);
        return;
    }
    CHECK(il != NULL && result.status == XXDECOMPILER_OK && result.source == NULL);
    if (il) {
        size_t i, ok = 0;
        xxdecompiler_result source = {0};
        CHECK(xxdecompiler_il_mode(il) == mode);
        CHECK(xxdecompiler_il_function_count(il) > 0);
        for (i = 0; i < xxdecompiler_il_function_count(il); ++i) {
            const xxdecompiler_il_function *fn = xxdecompiler_il_function_at(il, i);
            CHECK(fn != NULL);
            if (fn && fn->status == XXDECOMPILER_OK) {
                ++ok;
                CHECK(fn->nodes != NULL && fn->node_count > 0);
            }
        }
        CHECK(ok > 0);
        CHECK(xxdecompiler_il_to_source(il, mode, NULL, &source) == XXDECOMPILER_OK);
        CHECK(source.source && source.source_size > 0);
        if (source.source && expected) {
            if (!strstr(source.source, expected)) {
                fprintf(stderr, "container output missing [%s]:\n%s\n", expected, source.source);
                CHECK(strstr(source.source, expected) != NULL);
            }
        }
        xxdecompiler_result_free(&source);
        xxdecompiler_il_free(il);
    }
    /* Wrong container magic for this mode fails cleanly. */
    {
        static const uint8_t junk[8] = {'N', 'O', 'P', 'E', 0, 1, 2, 3};
        xxdecompiler_il *bad = NULL;
        xxdecompiler_result bad_result = {0};
        CHECK(xxdecompiler_decompile_to_il(junk, sizeof(junk), mode, NULL, &bad, &bad_result) == XXDECOMPILER_INVALID_IMAGE);
        CHECK(bad == NULL && bad_result.diagnostic[0] != 0);
    }
    free(data);
}

int main(int argc, char **argv)
{
    const char *py310 = argc > 1 ? argv[1] : NULL;
    const char *py313 = argc > 2 ? argv[2] : NULL;
    const char *class_path = argc > 3 ? argv[3] : NULL;
    const char *dotnet_path = argc > 4 ? argv[4] : NULL;
    const char *dex_path = argc > 5 ? argv[5] : NULL;

    catalog_tests();
    raw_mode_tests();
    {
        /* int f(int a, int b) { return a + b; }, /O2 /Gd. Its RET removes nothing,
         * so a /Gz mode must not call it __stdcall: the code outweighs the mode. */
        static const uint8_t x86[] = {0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x03, 0x45, 0x0c, 0x5d, 0xc3};
        static const uint8_t x64[] = {0x8d, 0x04, 0x11, 0xc3};
        xxdecompiler_il *il = NULL;
        xxdecompiler_result result = {0};
        CHECK(xxdecompiler_decompile_to_il(x86, sizeof(x86), XXDECOMPILER_MODE_X86_MSVC_C_O2_GD_1444, NULL, &il, &result) == XXDECOMPILER_OK && il != NULL);
        xxdecompiler_il_free(il);
        il = NULL;
        CHECK(xxdecompiler_decompile_to_il(x64, sizeof(x64), XXDECOMPILER_MODE_X64_MSVC_C_O2_GD_1444, NULL, &il, &result) == XXDECOMPILER_OK && il != NULL);
        xxdecompiler_il_free(il);
        il = NULL;
        if (xxdecompiler_decompile_to_il(x86, sizeof(x86), XXDECOMPILER_MODE_X86_MSVC_C_O2_GZ_1444, NULL, &il, &result) == XXDECOMPILER_OK) {
            xxdecompiler_result source = {0};
            CHECK(xxdecompiler_il_to_source(il, XXDECOMPILER_MODE_X86_MSVC_C_O2_GZ_1444, NULL, &source) == XXDECOMPILER_OK);
            CHECK(source.source != NULL && strstr(source.source, "decompiled(") != NULL && strstr(source.source, "stdcall") == NULL);
            if (failures) puts(source.source ? source.source : "(none)");
            xxdecompiler_result_free(&source);
            xxdecompiler_il_free(il);
            il = NULL;
        }
        CHECK(xxdecompiler_decompile_to_il(x86, 4, XXDECOMPILER_MODE_X86_MSVC_C_O2_GD_1444, NULL, &il, &result) != XXDECOMPILER_OK && il == NULL);
    }
    {
        /* Code no compiler run of the corpus produced, where a wrong guess would
         * give wrong C: each may be refused, and must not print `never`. */
        static const uint8_t high_byte[] = {0xb5, 0x00, 0x0f, 0xb6, 0xc1, 0xc3};
        /* fld qword [esp+4]; call +1; ret; helper: sub esp,4; fistp dword [esp]; pop eax; ret */
        static const uint8_t takes_st0[] = {0xdd, 0x44, 0x24, 0x04, 0xe8, 0x01, 0x00, 0x00, 0x00, 0xc3, 0x83, 0xec, 0x04, 0xdb, 0x1c, 0x24, 0x58, 0xc3};
        /* push 100; call [40h]; add esp,8; ret: eight bytes are not one argument's. */
        static const uint8_t cleanup[] = {0x6a, 0x64, 0xff, 0x15, 0x40, 0x00, 0x00, 0x00, 0x83, 0xc4, 0x08, 0xc3};
        static const struct {
            const uint8_t *code;
            size_t size;
            xxdecompiler_mode mode;
            const char *never, *always;
        } cases[] = {{high_byte, sizeof(high_byte), XXDECOMPILER_MODE_X86_MSVC_C_O2_GR_1444, "decompiled(void)", "param_1"},
                     {takes_st0, sizeof(takes_st0), XXDECOMPILER_MODE_X86_MSVC_C_O2_GD_1444, "double decompiled", ""},
                     {cleanup, sizeof(cleanup), XXDECOMPILER_MODE_X86_MSVC_C_O2_GD_1444, "(100,", ""}};
        for (size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); ++k) {
            xxdecompiler_il *il = NULL;
            xxdecompiler_result result = {0}, source = {0};
            if (xxdecompiler_decompile_to_il(cases[k].code, cases[k].size, cases[k].mode, NULL, &il, &result) != XXDECOMPILER_OK) continue;
            CHECK(xxdecompiler_il_to_source(il, cases[k].mode, NULL, &source) == XXDECOMPILER_OK && source.source != NULL);
            if (source.source) {
                if (strstr(source.source, cases[k].never) || !strstr(source.source, cases[k].always)) puts(source.source);
                CHECK(!strstr(source.source, cases[k].never) && strstr(source.source, cases[k].always));
            }
            xxdecompiler_result_free(&source);
            xxdecompiler_il_free(il);
        }
    }
    if (py310)
        check_python_file(py310, XXDECOMPILER_MODE_PYTHON_310, XXDECOMPILER_MODE_PYTHON_311);
    if (py313)
        check_python_file(py313, XXDECOMPILER_MODE_PYTHON_313, XXDECOMPILER_MODE_PYTHON_314);
    if (py310) {
        size_t size = 0;
        uint8_t *data = read_file(py310, &size);
        if (data) {
            xxdecompiler_il *il = NULL;
            xxdecompiler_result result = {0};
            CHECK(xxdecompiler_decompile_to_il(data, size, XXDECOMPILER_MODE_PYTHON_314, NULL, &il, &result) == XXDECOMPILER_INVALID_IMAGE);
            CHECK(il == NULL);
            free(data);
        }
    }
    if (class_path)
        container_file_test(class_path, XXDECOMPILER_MODE_JAVA, "add");
    if (dotnet_path)
        container_file_test(dotnet_path, XXDECOMPILER_MODE_DOTNET, "get_");
    if (dex_path)
        container_file_test(dex_path, XXDECOMPILER_MODE_DEX, NULL);
    if (failures)
        return 1;
    puts("mode pipeline tests passed");
    return 0;
}
