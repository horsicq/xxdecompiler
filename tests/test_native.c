/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <string.h>

static unsigned failures;
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); ++failures; } } while (0)

/* mov accumulator,1; add accumulator,2; ret */
static const uint8_t x86_16[] = {0xb8,1,0,0x83,0xc0,2,0xc3};
static const uint8_t x86_32[] = {0xb8,1,0,0,0,0x83,0xc0,2,0xc3};
static const uint8_t x86_64[] = {0x48,0xb8,1,0,0,0,0,0,0,0,0x48,0x83,0xc0,2,0xc3};
/* mov r0,#1; add r0,r0,#2; bx lr */
static const uint8_t arm_32[] = {1,0,0xa0,0xe3,2,0,0x80,0xe2,0x1e,0xff,0x2f,0xe1};
/* movs r0,#1; adds r0,#2; bx lr */
static const uint8_t thumb[] = {1,0x20,2,0x30,0x70,0x47};
/* mov x0,#1; add x0,x0,#2; ret */
static const uint8_t arm_64[] = {0x20,0,0x80,0xd2,0,8,0,0x91,0xc0,3,0x5f,0xd6};
static const uint8_t branch_x86[] = {0x74,1,0x90,0xc3}; /* jz ret; nop; ret */
static const uint8_t branch_arm[] = {0,0,0,0x0a,1,0,0xa0,0xe3,0x1e,0xff,0x2f,0xe1};

static xxdecompiler_method native_method(xxdecompiler_family family, uint32_t mode,
                                        const uint8_t *code, size_t size) {
    xxdecompiler_method m = {0};
    m.family = family; m.mode = mode; m.language = XXDECOMPILER_C;
    m.name = "NativeExample"; m.return_type.kind = XXDECOMPILER_TYPE_VOID;
    m.flags = XXDECOMPILER_METHOD_STATIC; m.code = code; m.code_size = size;
    return m;
}

static void check_result(const xxdecompiler_method *m, const xxdecompiler_options *options,
                         xxdecompiler_status expected, const char *state, const char *operation) {
    xxdecompiler_result r = {0};
    xxdecompiler_status status = xxdecompiler_decompile_method(m, options, &r);
    if (!xxdecompiler_family_enabled(m->family)) expected = XXDECOMPILER_UNSUPPORTED;
    if (status != expected)
        fprintf(stderr, "family %d mode %u: %s at %u: %s\n", (int)m->family,
                m->mode, xxdecompiler_status_string(status), r.byte_offset, r.diagnostic);
    CHECK(status == expected); CHECK(r.status == status);
    if (status == XXDECOMPILER_OK) {
        CHECK(r.source != NULL); CHECK(r.source_size != 0);
        if (r.source) {
            const char *body = strstr(r.source, "void NativeExample(");
            CHECK(strlen(r.source) == r.source_size);
            CHECK(body != NULL);
            CHECK(strstr(r.source, "return;") != NULL);
            if (state) CHECK(strstr(r.source, state) != NULL);
            if (body && operation) CHECK(strstr(body, operation) != NULL);
            if (body && operation && !strcmp(operation, "add"))
                CHECK(strstr(body, m->mode == 16 ? "ax" : m->mode == 32 ? "eax" : "rax") != NULL);
            if (body && operation && !strcmp(operation, "+"))
                CHECK(strstr(body, m->mode == 64 ? "cpu->x[0]" : "cpu->r[0]") != NULL);
        }
    } else {
        CHECK(r.source == NULL); CHECK(r.source_size == 0); CHECK(r.diagnostic[0] != '\0');
    }
    xxdecompiler_result_free(&r);
    CHECK(r.source == NULL); CHECK(r.source_size == 0);
}

/* Check semantic projections within the method, excluding helper declarations. */
static void check_projections(const xxdecompiler_method *m, const char *const *present,
                              const char *const *absent) {
    xxdecompiler_result r = {0};
    xxdecompiler_status status = xxdecompiler_decompile_method(m,NULL,&r);
    const char *body = r.source ? strstr(r.source,"void NativeExample(") : NULL;
    size_t i;
    if (!xxdecompiler_family_enabled(m->family)) {
        CHECK(status == XXDECOMPILER_UNSUPPORTED);
    } else {
        if (status != XXDECOMPILER_OK)
            fprintf(stderr,"projection mode %u: %s at %u: %s\n",m->mode,
                    xxdecompiler_status_string(status),r.byte_offset,r.diagnostic);
        CHECK(status == XXDECOMPILER_OK); CHECK(body != NULL);
        for (i = 0; body && present && present[i]; ++i) CHECK(strstr(body,present[i]) != NULL);
        for (i = 0; body && absent && absent[i]; ++i) CHECK(strstr(body,absent[i]) == NULL);
    }
    xxdecompiler_result_free(&r);
}

static void semantic_cases(void) {
    /* Width-sign-extended imm8, implicit shift count, and aliased register writes. */
    static const uint8_t negative_add[] = {0x83,0xc0,0xff,0xc3};
    static const char *const negative_text[] = {"0xffffffffffffffff","x86_read_eax(cpu)","x86_write_eax(cpu",NULL};
    static const uint8_t shift_one[] = {0xd1,0xe0,0xc3};
    static const char *const shift_text[] = {"shl","UINT64_C(0x1)","x86_write_eax(cpu",NULL};
    /* mov eax,[ebx+4]; mov [ebx+8],eax; cmp eax,0; test eax,eax; jz ret; nop; ret */
    static const uint8_t memory_x86[] = {0x8b,0x43,4,0x89,0x43,8,0x83,0xf8,0,0x85,0xc0,0x74,1,0x90,0xc3};
    static const char *const memory_x86_text[] = {"load_u32","store_u32","x86_read_ebx(cpu)","0x4","0x8","sub_flags","and_flags","cpu->zf","goto ",NULL};
    static const uint8_t compare_x86[] = {0x83,0xf8,0,0x85,0xc0,0xc3};
    static const char *const compare_text[] = {"sub_flags","and_flags",NULL};
    static const char *const no_accumulator_write[] = {"x86_write_eax",NULL};
    /* ldr r0,[r1,#4]; str r0,[r1,#8]; bx lr */
    static const uint8_t memory_arm[] = {4,0,0x91,0xe5,8,0,0x81,0xe5,0x1e,0xff,0x2f,0xe1};
    static const char *const memory_arm_text[] = {"arm_load32_le(cpu","arm_store32_le(cpu","cpu->r[1]","0x4","0x8","cpu->r[0]",NULL};
    /* push {r0,lr}; pop {r0,pc} */
    static const uint8_t stack_thumb[] = {1,0xb5,1,0xbd};
    static const char *const stack_text[] = {"cpu->r[13] -= 8","cpu->r[13] += 8","cpu->r[14]","arm_store32_le(cpu","arm_load32_le(cpu","arm_return(cpu",NULL};
    /* movne r0,#7; adds r0,r0,#1; mov r0,r1,lsl #2; bx lr */
    static const uint8_t conditional_arm[] = {7,0,0xa0,0x13,1,0,0x90,0xe2,1,1,0xa0,0xe1,0x1e,0xff,0x2f,0xe1};
    static const char *const conditional_text[] = {"if (arm_condition(cpu, 1))","arm_flags_add(cpu","arm_shift_extend(cpu->r[1]","cpu->r[0]",NULL};
    xxdecompiler_method m;
#define PROJECTION(family,mode,bytes,text,absent) do { m = native_method(family,mode,bytes,sizeof(bytes)); check_projections(&m,text,absent); } while (0)
    PROJECTION(XXDECOMPILER_FAMILY_X86,32,negative_add,negative_text,NULL);
    PROJECTION(XXDECOMPILER_FAMILY_X86,32,shift_one,shift_text,NULL);
    PROJECTION(XXDECOMPILER_FAMILY_X86,32,memory_x86,memory_x86_text,NULL);
    PROJECTION(XXDECOMPILER_FAMILY_X86,32,compare_x86,compare_text,no_accumulator_write);
    PROJECTION(XXDECOMPILER_FAMILY_ARM,32,memory_arm,memory_arm_text,NULL);
    PROJECTION(XXDECOMPILER_FAMILY_ARM,16,stack_thumb,stack_text,NULL);
    PROJECTION(XXDECOMPILER_FAMILY_ARM,32,conditional_arm,conditional_text,NULL);
#undef PROJECTION
}

static void success_cases(void) {
    xxdecompiler_method m;
    m = native_method(XXDECOMPILER_FAMILY_X86,16,x86_16,sizeof(x86_16));
    check_result(&m,NULL,XXDECOMPILER_OK,"x86_state", "add");
    m = native_method(XXDECOMPILER_FAMILY_X86,32,x86_32,sizeof(x86_32));
    check_result(&m,NULL,XXDECOMPILER_OK,"x86_state", "add");
    m = native_method(XXDECOMPILER_FAMILY_X86,64,x86_64,sizeof(x86_64));
    check_result(&m,NULL,XXDECOMPILER_OK,"x86_state", "add");
    m.mode = 0; /* Native defaults: x86-64 and A32. */
    check_result(&m,NULL,XXDECOMPILER_OK,"x86_state", "add");
    m = native_method(XXDECOMPILER_FAMILY_ARM,32,arm_32,sizeof(arm_32));
    check_result(&m,NULL,XXDECOMPILER_OK,"arm_state", "+");
    m.mode = 0;
    check_result(&m,NULL,XXDECOMPILER_OK,"arm_state", "+");
    m = native_method(XXDECOMPILER_FAMILY_ARM,16,thumb,sizeof(thumb));
    check_result(&m,NULL,XXDECOMPILER_OK,"arm_state", "+");
    m = native_method(XXDECOMPILER_FAMILY_ARM,64,arm_64,sizeof(arm_64));
    check_result(&m,NULL,XXDECOMPILER_OK,"arm_state", "+");
    m = native_method(XXDECOMPILER_FAMILY_X86,32,branch_x86,sizeof(branch_x86));
    check_result(&m,NULL,XXDECOMPILER_OK,"x86_state", "goto ");
    m = native_method(XXDECOMPILER_FAMILY_ARM,32,branch_arm,sizeof(branch_arm));
    check_result(&m,NULL,XXDECOMPILER_OK,"arm_state", "goto ");
}

static void rejection_cases(void) {
    static const uint8_t truncated_x86[] = {0xb8,1};
    static const uint8_t truncated_arm[] = {1,0,0xa0};
    static const uint8_t unsupported_x86[] = {0x0f,0xa2,0xc3}; /* CPUID */
    static const uint8_t unsupported_arm[] = {0,0,0,0xef}; /* SVC */
    static const uint8_t interior_target[] = {0xeb,0xff,0xc3};
    /* b into the second half of movw r0,#1, which starts at offset 2. */
    static const uint8_t interior_thumb[] = {0,0xe0,0x40,0xf2,1,0,0x70,0x47};
    xxdecompiler_method m;
    m = native_method(XXDECOMPILER_FAMILY_X86,32,truncated_x86,sizeof(truncated_x86));
    check_result(&m,NULL,XXDECOMPILER_INVALID_IMAGE,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_ARM,32,truncated_arm,sizeof(truncated_arm));
    check_result(&m,NULL,XXDECOMPILER_INVALID_IMAGE,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_X86,32,unsupported_x86,sizeof(unsupported_x86));
    check_result(&m,NULL,XXDECOMPILER_UNSUPPORTED,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_ARM,32,unsupported_arm,sizeof(unsupported_arm));
    check_result(&m,NULL,XXDECOMPILER_UNSUPPORTED,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_X86,32,interior_target,sizeof(interior_target));
    check_result(&m,NULL,XXDECOMPILER_INVALID_IMAGE,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_ARM,16,interior_thumb,sizeof(interior_thumb));
    check_result(&m,NULL,XXDECOMPILER_INVALID_IMAGE,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_X86,7,x86_32,sizeof(x86_32));
    check_result(&m,NULL,XXDECOMPILER_UNSUPPORTED,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_ARM,7,arm_32,sizeof(arm_32));
    check_result(&m,NULL,XXDECOMPILER_UNSUPPORTED,NULL,NULL);
}

static void limit_cases(void) {
    xxdecompiler_options options = {0};
    xxdecompiler_method m = native_method(XXDECOMPILER_FAMILY_X86,32,x86_32,sizeof(x86_32));
    options.max_instructions = 2;
    check_result(&m,&options,XXDECOMPILER_LIMIT_REACHED,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_ARM,32,arm_32,sizeof(arm_32));
    check_result(&m,&options,XXDECOMPILER_LIMIT_REACHED,NULL,NULL);
    options.max_instructions = 0; options.max_blocks = 1;
    m = native_method(XXDECOMPILER_FAMILY_X86,32,branch_x86,sizeof(branch_x86));
    check_result(&m,&options,XXDECOMPILER_LIMIT_REACHED,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_ARM,32,branch_arm,sizeof(branch_arm));
    check_result(&m,&options,XXDECOMPILER_LIMIT_REACHED,NULL,NULL);
    options.max_blocks = 0; options.max_output_bytes = 8;
    m = native_method(XXDECOMPILER_FAMILY_X86,32,x86_32,sizeof(x86_32));
    check_result(&m,&options,XXDECOMPILER_LIMIT_REACHED,NULL,NULL);
    m = native_method(XXDECOMPILER_FAMILY_ARM,32,arm_32,sizeof(arm_32));
    check_result(&m,&options,XXDECOMPILER_LIMIT_REACHED,NULL,NULL);
}

/* Sparse listings exercise recovered function bodies at original addresses. */
static void check_listing(xxdecompiler_family family, uint32_t mode,
    const xxdecompiler_native_instruction *ins, size_t count, const xxdecompiler_options *options,
    xxdecompiler_status expected, const char *const *present, const char *const *absent, bool opaque)
{
    xxdecompiler_result r = {0};
    xxdecompiler_status status;
    size_t i;
    if (!xxdecompiler_family_enabled(family)) return;
    status = xxdecompiler_decompile_native_function(family, mode, "ListingExample", ins, count, options, &r);
    if (status != expected) fprintf(stderr, "listing family %d first byte %02x: %s at index %u: %s\n", (int)family, ins[0].code[0], xxdecompiler_status_string(status), r.byte_offset, r.diagnostic);
    CHECK(status == expected); CHECK(r.status == status);
    if (status == XXDECOMPILER_OK) {
        CHECK(r.source != NULL); CHECK(r.source_size != 0);
        CHECK((r.diagnostic[0] != 0) == opaque);
        if (r.source) {
            CHECK(strlen(r.source) == r.source_size);
            CHECK(strstr(r.source, "void ListingExample(") != NULL);
            for (i = 0; present && present[i]; ++i) CHECK(strstr(r.source, present[i]) != NULL);
            for (i = 0; absent && absent[i]; ++i) CHECK(strstr(r.source, absent[i]) == NULL);
        }
    } else { CHECK(r.source == NULL); CHECK(r.source_size == 0); CHECK(r.diagnostic[0] != 0); }
    xxdecompiler_result_free(&r);
    CHECK(r.source == NULL); CHECK(r.source_size == 0);
}

static void listing_cases(void)
{
    static const uint8_t rip_load[] = {0x48,0x8b,0x05,0x10,0,0,0};
    static const uint8_t jz[] = {0x74,0x17}, ret[] = {0xc3}, multiply[] = {0x48,0x0f,0xaf,0xc1}, cpuid[] = {0x0f,0xa2};
    static const uint8_t truncated[] = {0xb8,1}, interior[] = {0xeb,0xff};
    static const uint8_t arm_branch[] = {0,0,0,0xea}, arm_ret[] = {0x1e,0xff,0x2f,0xe1};
    static const uint8_t svc[] = {0,0,0,0xef}, short_arm[] = {1,0,0xa0};
    static const uint8_t thumb_branch[] = {0,0xe0}, thumb_movw[] = {0x40,0xf2,1,0};
    static const char *const x86_text[] = {"x86_load_u64", "UINT64_C(0x140001007)", "UINT64_C(0x10)",
        "goto L_140001020;", "L_140001020:;", "x86_fallthrough(cpu, UINT64_C(0x140001009)", NULL};
    static const char *const x86_absent[] = {"goto L_0020;", "x86_unsupported(cpu", NULL};
    static const char *const opaque_x86[] = {"x86_unsupported(cpu, UINT64_C(0x140001000), \"480fafc1\", 4, 64)", "x86_return(cpu", NULL};
    static const char *const arm_text[] = {"goto L_00002008;", "L_00002008:;", "UINT64_C(0x2004)", "arm_return(cpu", NULL};
    static const char *const arm_opaque[] = {"arm_unsupported(cpu, UINT64_C(0x2000), \"000000ef\", 4, 32)", NULL};
    xxdecompiler_native_instruction x86[] = {{UINT64_C(0x140001000),rip_load,sizeof(rip_load)},
        {UINT64_C(0x140001007),jz,sizeof(jz)}, {UINT64_C(0x140001020),ret,sizeof(ret)}};
    xxdecompiler_native_instruction a[] = {{0x2000,arm_branch,sizeof(arm_branch)},{0x2008,arm_ret,sizeof(arm_ret)}};
    xxdecompiler_native_instruction bad[2];
    xxdecompiler_options limits = {0};
    xxdecompiler_result result = {0};
    check_listing(XXDECOMPILER_FAMILY_X86,64,x86,3,NULL,XXDECOMPILER_OK,x86_text,x86_absent,false);
    bad[0] = (xxdecompiler_native_instruction){UINT64_C(0x140001000),multiply,sizeof(multiply)};
    bad[1] = (xxdecompiler_native_instruction){UINT64_C(0x140001004),ret,sizeof(ret)};
    check_listing(XXDECOMPILER_FAMILY_X86,64,bad,2,NULL,XXDECOMPILER_OK,opaque_x86,NULL,true);
    bad[0] = (xxdecompiler_native_instruction){UINT64_C(0x140001000),cpuid,sizeof(cpuid)};
    bad[1] = (xxdecompiler_native_instruction){UINT64_C(0x140001002),ret,sizeof(ret)};
    check_listing(XXDECOMPILER_FAMILY_X86,64,bad,2,NULL,XXDECOMPILER_OK,NULL,NULL,true);
    bad[0] = (xxdecompiler_native_instruction){0x1000,truncated,sizeof(truncated)};
    check_listing(XXDECOMPILER_FAMILY_X86,64,bad,1,NULL,XXDECOMPILER_INVALID_IMAGE,NULL,NULL,false);
    bad[0] = (xxdecompiler_native_instruction){0x1000,interior,sizeof(interior)};
    check_listing(XXDECOMPILER_FAMILY_X86,64,bad,1,NULL,XXDECOMPILER_INVALID_IMAGE,NULL,NULL,false);
    bad[0] = x86[0]; bad[1] = x86[0];
    check_listing(XXDECOMPILER_FAMILY_X86,64,bad,2,NULL,XXDECOMPILER_INVALID_ARGUMENT,NULL,NULL,false);
    bad[0] = x86[2]; bad[1] = x86[0];
    check_listing(XXDECOMPILER_FAMILY_X86,64,bad,2,NULL,XXDECOMPILER_INVALID_ARGUMENT,NULL,NULL,false);
    check_listing(XXDECOMPILER_FAMILY_ARM,32,a,2,NULL,XXDECOMPILER_OK,arm_text,NULL,false);
    bad[0] = (xxdecompiler_native_instruction){0x2000,svc,sizeof(svc)};
    bad[1] = (xxdecompiler_native_instruction){0x2004,arm_ret,sizeof(arm_ret)};
    check_listing(XXDECOMPILER_FAMILY_ARM,32,bad,2,NULL,XXDECOMPILER_OK,arm_opaque,NULL,true);
    bad[0] = (xxdecompiler_native_instruction){0x2000,short_arm,sizeof(short_arm)};
    check_listing(XXDECOMPILER_FAMILY_ARM,32,bad,1,NULL,XXDECOMPILER_INVALID_IMAGE,NULL,NULL,false);
    bad[0] = (xxdecompiler_native_instruction){0x2000,thumb_branch,sizeof(thumb_branch)};
    bad[1] = (xxdecompiler_native_instruction){0x2002,thumb_movw,sizeof(thumb_movw)};
    check_listing(XXDECOMPILER_FAMILY_ARM,16,bad,2,NULL,XXDECOMPILER_INVALID_IMAGE,NULL,NULL,false);
    /* Listing diagnostics identify instruction indices even at nonzero VAs. */
    if (xxdecompiler_family_enabled(XXDECOMPILER_FAMILY_ARM)) {
        bad[0] = a[0]; bad[1] = (xxdecompiler_native_instruction){0x2008,short_arm,sizeof(short_arm)};
        CHECK(xxdecompiler_decompile_native_function(XXDECOMPILER_FAMILY_ARM,32,"BadListing",bad,2,NULL,&result) == XXDECOMPILER_INVALID_IMAGE);
        CHECK(result.byte_offset == 1); xxdecompiler_result_free(&result);
    }
    if (xxdecompiler_family_enabled(XXDECOMPILER_FAMILY_X86)) {
        bad[0] = x86[0]; bad[1] = (xxdecompiler_native_instruction){UINT64_C(0x140001007),truncated,sizeof(truncated)};
        CHECK(xxdecompiler_decompile_native_function(XXDECOMPILER_FAMILY_X86,64,"BadListing",bad,2,NULL,&result) == XXDECOMPILER_INVALID_IMAGE);
        CHECK(result.byte_offset == 1); xxdecompiler_result_free(&result);
    }
    limits.max_instructions = 1;
    check_listing(XXDECOMPILER_FAMILY_X86,64,x86,3,&limits,XXDECOMPILER_LIMIT_REACHED,NULL,NULL,false);
    check_listing(XXDECOMPILER_FAMILY_ARM,32,a,2,&limits,XXDECOMPILER_LIMIT_REACHED,NULL,NULL,false);
    limits.max_instructions = 0; limits.max_blocks = 1;
    check_listing(XXDECOMPILER_FAMILY_X86,64,x86,3,&limits,XXDECOMPILER_LIMIT_REACHED,NULL,NULL,false);
    check_listing(XXDECOMPILER_FAMILY_ARM,32,a,2,&limits,XXDECOMPILER_LIMIT_REACHED,NULL,NULL,false);
    limits.max_blocks = 0; limits.max_output_bytes = 8;
    check_listing(XXDECOMPILER_FAMILY_X86,64,x86,3,&limits,XXDECOMPILER_LIMIT_REACHED,NULL,NULL,false);
    check_listing(XXDECOMPILER_FAMILY_ARM,32,a,2,&limits,XXDECOMPILER_LIMIT_REACHED,NULL,NULL,false);
}

int main(void) {
    CHECK(!strcmp(xxdecompiler_family_name(XXDECOMPILER_FAMILY_X86),"x86"));
    CHECK(!strcmp(xxdecompiler_family_name(XXDECOMPILER_FAMILY_ARM),"arm"));
    CHECK(xxdecompiler_family_from_name("x86") == XXDECOMPILER_FAMILY_X86);
    CHECK(xxdecompiler_family_from_name("arm") == XXDECOMPILER_FAMILY_ARM);
    CHECK(xxdecompiler_family_language(XXDECOMPILER_FAMILY_X86) == XXDECOMPILER_C);
    CHECK(xxdecompiler_family_language(XXDECOMPILER_FAMILY_ARM) == XXDECOMPILER_C);
    CHECK(xxdecompiler_family_enabled(XXDECOMPILER_FAMILY_X86) == (XXDECOMPILER_ENABLE_X86 != 0));
    CHECK(xxdecompiler_family_enabled(XXDECOMPILER_FAMILY_ARM) == (XXDECOMPILER_ENABLE_ARM != 0));
    success_cases(); semantic_cases(); rejection_cases(); limit_cases(); listing_cases();
    if (failures) return 1;
    puts("native backends passed");
    return 0;
}
