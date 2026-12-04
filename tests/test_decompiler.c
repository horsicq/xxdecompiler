/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#define _CRT_SECURE_NO_WARNINGS
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned failures;
#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); ++failures; } } while (0)
static const xxdecompiler_type i4 = { XXDECOMPILER_TYPE_I4, NULL };
static const xxdecompiler_parameter int_parameters[] = {
    {{XXDECOMPILER_TYPE_I4, NULL}, "ignored0"}, {{XXDECOMPILER_TYPE_I4, NULL}, "ignored1"}
};
static const uint16_t dex_add[] = {0x0090,0x0201,0x000f};
static const uint16_t dex_branch[] = {0x003a,0x0004,0x1012,0x000f,0xf012,0x000f};
static const uint16_t dex_sum[] = {0x0012,0x0112,0x2135,0x0007,0x0090,0x0100,0x01d8,0x0101,0xfa28,0x000f};
static const uint16_t dex_switch[] = {0x012b,0x000c,0,0x0013,9,0x000f,0x0013,10,0x000f,0x0013,20,0x000f,
    0x0100,2,0,0,6,0,9,0};
static const uint16_t dex_bad_target[] = {0x0029,1,0x000e};
static const uint16_t dex_uninitialized[] = {0x000f};
static const uint16_t dex_string[] = {0x001a,0,0x0011};
static const uint16_t dex_array_length[] = {0x1021,0x000f};
static const uint16_t dex_array_get[] = {0x0044,0x0201,0x000f};
static const uint16_t dex_abs[] = {0x1071,0,0,0x000a,0x000f};
static const uint16_t dex_div[] = {0x0093,0x0201,0x000f};
static const uint16_t dex_shift[] = {0x009a,0x0201,0x000f};
static const uint16_t dex_narrow[] = {0x108d,0x000f};
static const uint16_t dex_field[] = {0x0060,0,0x000f};
static const uint16_t dex_once[] = {0x0071,1,0,0x000a,0x00b0,0x000f};

static const uint8_t cil_add[] = {0x02,0x03,0x58,0x2a};
static const uint8_t cil_branch[] = {0x02,0x16,0x31,0x02,0x17,0x2a,0x15,0x2a};
/* sum=0; i=0; while(i<arg0){sum+=i; i++;} return sum; */
static const uint8_t cil_sum[] = {0x16,0x0a,0x16,0x0b,0x2b,0x08,0x06,0x07,0x58,0x0a,0x07,0x17,0x58,0x0b,0x07,0x02,0x32,0xf4,0x06,0x2a};
static const uint8_t cil_switch[] = {0x02,0x45,2,0,0,0,2,0,0,0,5,0,0,0,0x15,0x2a,0x1f,10,0x2a,0x1f,20,0x2a};
static const uint8_t cil_bad_target[] = {0x2b,0xff,0x2a};
static const uint8_t cil_conv_u8[] = {0x02,0x6e,0x2a};
static const uint8_t cil_checked_add[] = {0x02,0x03,0xd7,0x2a};
static const uint8_t cil_neg[] = {0x02,0x65,0x2a};
static const uint8_t cil_div[] = {0x02,0x03,0x5b,0x2a};
static const uint8_t cil_unordered[] = {0x02,0x03,0xfe,0x03,0x2a};
static const uint8_t cil_stack_join[] = {0x02,0x03,0x25,0x2d,0x04,0x26,0x26,0x17,0x2a,0x58,0x2a};
static const uint8_t cil_stack_loop[] = {0x17,0x18,0x2b,0,0x02,0x2c,0x0b,0x0a,0x0b,0x06,0x07,0x02,0x17,0x59,0x10,0,0x2b,0xf2,0x0a,0x26,0x06,0x2a};
static const uint8_t cil_dup_call[] = {0x28,1,0,0,0x0a,0x25,0x58,0x2a};
static const uint8_t cil_field[] = {0x7e,1,0,0,4,0x2a};
static const uint8_t cil_boollocal[] = {0x20,0x02,0x01,0,0,0x0a,0x06,0x2a};
static const uint8_t cil_booltrue[] = {0x17,0x2a};
static const uint8_t cil_boolunproven[] = {0x18,0x2a};
static const uint8_t cil_text[] = {0x72,0,0,0,0,0x2a};
static const uint8_t cil_identity[] = {0x02,0x2a};
static const uint8_t cil_null[] = {0x14,0x2a};
static const uint8_t cil_constant[] = {0x1f,42,0x2a};
static const uint8_t cil_local_snapshot[] = {0x02,0x0a,0x06,0x17,0x0a,0x2a};
static const uint8_t cil_discard_div[] = {0x02,0x03,0x5b,0x26,0x16,0x2a};
static const uint8_t cil_unsigned_shift[] = {0x02,0x03,0x64,0x2a};
static const uint8_t cil_default_local[] = {0x06,0x2a};
static const uint8_t cil_discard_reference_store[] = {0x02,0x0a,0x16,0x2a};
static const uint8_t cil_forever[] = {0x2b,0xfe};
static const uint8_t cil_property_get[] = {0x28,2,0,0,6,0x2a};
static const uint8_t cil_property_set[] = {0x02,0x28,3,0,0,6,0x2a};

static bool resolve(void *context, xxdecompiler_symbol_kind kind, uint32_t token, xxdecompiler_symbol *symbol) {
    static const xxdecompiler_type abs_parameters[] = {{XXDECOMPILER_TYPE_I4,NULL}};
    static const char text[] = {'a',(char)0xc0,(char)0x80,'b','\n','"','\\'}; /* DEX MUTF-8 encoded NUL. */
    (void)context; memset(symbol, 0, sizeof(*symbol));
    if (kind == XXDECOMPILER_SYMBOL_STRING && token == 0) {
        symbol->text = text; symbol->text_size = sizeof(text); return true;
    }
    if (kind == XXDECOMPILER_SYMBOL_METHOD && token == 0) {
        symbol->owner = "java.lang.Math"; symbol->name = "abs"; symbol->type = i4;
        symbol->parameters = abs_parameters; symbol->parameter_count = 1; symbol->flags = XXDECOMPILER_METHOD_STATIC; return true;
    }
    if (kind == XXDECOMPILER_SYMBOL_METHOD && (token == 1 || token == UINT32_C(0x0a000001))) {
        symbol->owner="Generated";symbol->name="Next";symbol->type=i4;
        symbol->flags=XXDECOMPILER_METHOD_STATIC|XXDECOMPILER_SYMBOL_DISPATCH_KNOWN;return true;
    }
    if (kind == XXDECOMPILER_SYMBOL_METHOD && (token == UINT32_C(0x06000002) || token == UINT32_C(0x06000003))) {
        symbol->owner="Generated"; symbol->property_name="Count";
        symbol->flags=XXDECOMPILER_METHOD_STATIC|XXDECOMPILER_SYMBOL_DISPATCH_KNOWN;
        if (token == UINT32_C(0x06000002)) {
            symbol->name="get_Count"; symbol->type=i4; symbol->flags|=XXDECOMPILER_SYMBOL_PROPERTY_GET;
        } else {
            symbol->name="set_Count"; symbol->type.kind=XXDECOMPILER_TYPE_VOID;
            symbol->parameters=abs_parameters; symbol->parameter_count=1; symbol->flags|=XXDECOMPILER_SYMBOL_PROPERTY_SET;
        }
        return true;
    }
    if (kind == XXDECOMPILER_SYMBOL_FIELD && (token == 0 || token == UINT32_C(0x04000001))) {
        symbol->owner="Generated";symbol->name="Counter";symbol->type=i4;symbol->flags=XXDECOMPILER_METHOD_STATIC;return true;
    }
    return false;
}
static xxdecompiler_method method_base(xxdecompiler_language language, const char *name,
    const void *code, size_t size, size_t parameters) {
    xxdecompiler_method method; memset(&method, 0, sizeof(method));
    method.language = language; method.owner = "Generated"; method.name = name;
    method.return_type = i4; method.parameters = int_parameters; method.parameter_count = parameters;
    method.code = (const uint8_t *)code; method.code_size = size;
    method.flags = XXDECOMPILER_METHOD_STATIC | XXDECOMPILER_METHOD_INIT_LOCALS;
    method.max_stack = 8; method.resolve = resolve; return method;
}
static xxdecompiler_method dex_method(const char *name, const uint16_t *words, size_t size,
    unsigned registers, size_t parameters, uint8_t *storage) {
    xxdecompiler_method method; size_t i;
    for (i = 0; i < size / 2; ++i) { storage[i * 2] = (uint8_t)words[i]; storage[i * 2 + 1] = (uint8_t)(words[i] >> 8); }
    method = method_base(XXDECOMPILER_JAVA, name, storage, size, parameters);
    method.registers_size = (uint16_t)registers; method.ins_size = (uint16_t)parameters; return method;
}
static int decompile_expected(xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_status expected, FILE *output) {
    xxdecompiler_result result; xxdecompiler_status status; int okay;
    memset(&result, 0, sizeof(result)); status = xxdecompiler_decompile_method(method, options, &result);
    okay = status == expected;
    if (!okay) fprintf(stderr, "%s: wanted %s, got %s at %u: %s\n", method->name, xxdecompiler_status_string(expected), xxdecompiler_status_string(status), result.byte_offset, result.diagnostic);
    CHECK(okay); CHECK(status == XXDECOMPILER_OK ? result.source && result.source_size : !result.source && !result.source_size);
    if (status == XXDECOMPILER_OK) {
        CHECK(method->language != XXDECOMPILER_JAVA || strstr(result.source, "goto") == NULL);
        CHECK(strstr(result.source, "arg") != NULL || !method->parameter_count);
        if (output && fwrite(result.source, 1, result.source_size, output) != result.source_size) okay = 0;
    } else CHECK(result.diagnostic[0] != 0);
    xxdecompiler_result_free(&result); return okay;
}
static void source_contains_options(xxdecompiler_method *method, const xxdecompiler_options *options, const char *present, const char *absent) {
    xxdecompiler_result result;
    memset(&result,0,sizeof(result));
    CHECK(xxdecompiler_decompile_method(method,options,&result)==XXDECOMPILER_OK);
    if(result.source) {
        if((present&&!strstr(result.source,present))||(absent&&strstr(result.source,absent)))
            fprintf(stderr,"%s: expected [%s], absent [%s]\n%s\n",method->name,present?present:"",absent?absent:"",result.source);
        CHECK(!present||strstr(result.source,present)!=NULL);
        CHECK(!absent||strstr(result.source,absent)==NULL);
    }
    xxdecompiler_result_free(&result);
}
static void source_contains(xxdecompiler_method *method, const char *present, const char *absent) {
    source_contains_options(method,NULL,present,absent);
}
static void ilspy_source_contains(xxdecompiler_method *method, const char *present, const char *absent) {
    xxdecompiler_options options={0}; options.syntax=XXDECOMPILER_SYNTAX_ILSPY;
    source_contains_options(method,&options,present,absent);
}
static void cil_simplification_tests(void) {
    xxdecompiler_method method;
    static const xxdecompiler_type local[]={{XXDECOMPILER_TYPE_I4,NULL}};
    static const xxdecompiler_parameter named_parameter[]={{{XXDECOMPILER_TYPE_I4,NULL},"actual"}};
    static const xxdecompiler_parameter_metadata optional_parameter[]={{0x1010,"0"}};
    method=method_base(XXDECOMPILER_CSHARP,"Named",cil_identity,sizeof(cil_identity),1);
    method.parameters=named_parameter; method.flags|=XXDECOMPILER_METHOD_NAMED_PARAMETERS;
    source_contains(&method,"Named(int arg0)","actual");
    ilspy_source_contains(&method,"Named(int actual)","arg0"); ilspy_source_contains(&method,"return actual;",NULL);
    method.parameter_metadata=optional_parameter;
    source_contains(&method,"Named(int arg0)","Optional");
    ilspy_source_contains(&method,"[System.Runtime.InteropServices.Optional] [System.Runtime.InteropServices.DefaultParameterValue(0)] int actual",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"ReadCount",cil_property_get,sizeof(cil_property_get),0);
    source_contains(&method,"Generated.get_Count(",NULL);
    ilspy_source_contains(&method,"Generated.Count", "get_Count(");
    method=method_base(XXDECOMPILER_CSHARP,"WriteCount",cil_property_set,sizeof(cil_property_set),1); method.return_type.kind=XXDECOMPILER_TYPE_VOID;
    source_contains(&method,"Generated.set_Count(","Generated.Count = ");
    source_contains(&method,"return;",NULL);
    ilspy_source_contains(&method,"Generated.Count = ", "set_Count(");
    static const xxdecompiler_parameter unsigned_parameter[]={{{XXDECOMPILER_TYPE_U4,NULL},NULL}};
    static const xxdecompiler_parameter boolean_parameter[]={{{XXDECOMPILER_TYPE_BOOL,NULL},NULL}};
    static const xxdecompiler_parameter ushort_parameter[]={{{XXDECOMPILER_TYPE_U2,NULL},NULL}};
    static const xxdecompiler_parameter object_parameter[]={{{XXDECOMPILER_TYPE_OBJECT,NULL},NULL}};
    static const xxdecompiler_parameter single_parameter[]={{{XXDECOMPILER_TYPE_F4,NULL},NULL}};
    static const xxdecompiler_type character_local[]={{XXDECOMPILER_TYPE_U2,"char"}};
    static const xxdecompiler_type string_local[]={{XXDECOMPILER_TYPE_STRING,NULL}};
    method=method_base(XXDECOMPILER_CSHARP,"Text",cil_text,sizeof(cil_text),0);method.return_type.kind=XXDECOMPILER_TYPE_STRING;method.return_type.name="System.String";
    source_contains(&method,"return \"a\\u0000b\\n\\\"\\\\\";","__xdc_");
    method=method_base(XXDECOMPILER_CSHARP,"Constant",cil_constant,sizeof(cil_constant),0);method.return_type.name="System.Int32";
    source_contains(&method,"return 42;","unchecked");
    method=method_base(XXDECOMPILER_CSHARP,"Identity",cil_identity,sizeof(cil_identity),1);
    source_contains(&method,"return arg0;","__xdc_");
    method=method_base(XXDECOMPILER_CSHARP,"Add",cil_add,sizeof(cil_add),2);
    source_contains(&method,"return unchecked(arg0 + arg1);","__xdc_");
    method=method_base(XXDECOMPILER_CSHARP,"Snapshot",cil_local_snapshot,sizeof(cil_local_snapshot),1);method.locals=local;method.local_count=1;
    source_contains(&method,"return arg0;","__xdc_");
    method=method_base(XXDECOMPILER_CSHARP,"UnsignedBits",cil_identity,sizeof(cil_identity),1);method.parameters=unsigned_parameter;
    source_contains(&method,"return unchecked((int)(arg0));",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"Boolean",cil_identity,sizeof(cil_identity),1);method.parameters=boolean_parameter;method.return_type.kind=XXDECOMPILER_TYPE_BOOL;
    source_contains(&method,"return arg0;","unchecked");
    method=method_base(XXDECOMPILER_CSHARP,"Character",cil_identity,sizeof(cil_identity),1);method.parameters=ushort_parameter;method.return_type.kind=XXDECOMPILER_TYPE_U2;method.return_type.name="char";
    source_contains(&method,"return unchecked((char)(arg0));",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"DefaultCharacter",cil_default_local,sizeof(cil_default_local),0);method.locals=character_local;method.local_count=1;method.return_type=character_local[0];
    source_contains(&method,"return '\\0';",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"Null",cil_null,sizeof(cil_null),0);method.return_type.kind=XXDECOMPILER_TYPE_STRING;
    source_contains(&method,"return null;","unchecked");
    method=method_base(XXDECOMPILER_CSHARP,"ReferenceCast",cil_identity,sizeof(cil_identity),1);method.parameters=object_parameter;method.return_type.kind=XXDECOMPILER_TYPE_STRING;
    source_contains(&method,"return (string)(arg0);",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"DiscardCast",cil_discard_reference_store,sizeof(cil_discard_reference_store),1);method.parameters=object_parameter;method.locals=string_local;method.local_count=1;
    source_contains(&method,"unchecked((string)",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"FloatStorage",cil_identity,sizeof(cil_identity),1);method.parameters=single_parameter;method.return_type.kind=XXDECOMPILER_TYPE_F4;
    source_contains(&method,"unchecked((double)(arg0))","goto");
    method=method_base(XXDECOMPILER_CSHARP,"Checked",cil_checked_add,sizeof(cil_checked_add),2);
    source_contains(&method,"checked(","goto");
    method=method_base(XXDECOMPILER_CSHARP,"DiscardDivision",cil_discard_div,sizeof(cil_discard_div),2);
    source_contains(&method," / ",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"Branch",cil_branch,sizeof(cil_branch),1);
    source_contains(&method,"goto __xdc_IL_",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"Forever",cil_forever,sizeof(cil_forever),0);
    source_contains(&method,"__xdc_IL_0000:\n",NULL);
    method=method_base(XXDECOMPILER_CSHARP,"Once",cil_dup_call,sizeof(cil_dup_call),0);
    {
        xxdecompiler_result result;const char *call;
        memset(&result,0,sizeof(result));CHECK(xxdecompiler_decompile_method(&method,NULL,&result)==XXDECOMPILER_OK);
        call=result.source?strstr(result.source,"Generated.Next()"):NULL;
        CHECK(call!=NULL);CHECK(!call||strstr(call+1,"Generated.Next()")==NULL);
        xxdecompiler_result_free(&result);
    }
}
static void dex_tests(FILE *output) {
    uint8_t code[256]; xxdecompiler_method method; xxdecompiler_options limit;
    static const xxdecompiler_parameter arrays[] = {{{XXDECOMPILER_TYPE_ARRAY,"int[]"},NULL},{{XXDECOMPILER_TYPE_I4,NULL},NULL}};
#define DEX_CASE(name,fixture,regs,params) do { method=dex_method(name,fixture,sizeof(fixture),regs,params,code); decompile_expected(&method,NULL,XXDECOMPILER_OK,output); } while(0)
    DEX_CASE("Add",dex_add,3,2); DEX_CASE("Branch",dex_branch,1,1); DEX_CASE("Sum",dex_sum,3,1);
    DEX_CASE("Dispatch",dex_switch,2,1); DEX_CASE("Divide",dex_div,3,2); DEX_CASE("Shift",dex_shift,3,2); DEX_CASE("Narrow",dex_narrow,2,1);
    DEX_CASE("Abs",dex_abs,1,1);
    DEX_CASE("CounterValue",dex_field,1,0);DEX_CASE("Once",dex_once,1,0);
    method=dex_method("Text",dex_string,sizeof(dex_string),1,0,code); method.return_type.kind=XXDECOMPILER_TYPE_STRING;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    method=dex_method("Length",dex_array_length,sizeof(dex_array_length),2,1,code); method.parameters=arrays;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    method=dex_method("At",dex_array_get,sizeof(dex_array_get),3,2,code); method.parameters=arrays;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    if (output) return;
    method=dex_method("BadMode",dex_add,sizeof(dex_add),3,2,code);method.mode=UINT32_MAX;
    decompile_expected(&method,NULL,XXDECOMPILER_UNSUPPORTED,NULL);
    method=dex_method("BadTarget",dex_bad_target,sizeof(dex_bad_target),0,0,code); method.return_type.kind=XXDECOMPILER_TYPE_VOID;
    decompile_expected(&method,NULL,XXDECOMPILER_INVALID_IMAGE,NULL);
    method=dex_method("Uninitialized",dex_uninitialized,sizeof(dex_uninitialized),1,0,code);
    decompile_expected(&method,NULL,XXDECOMPILER_INVALID_IMAGE,NULL);
    method=dex_method("Add",dex_add,sizeof(dex_add),3,2,code); method.flags|=XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
    decompile_expected(&method,NULL,XXDECOMPILER_UNSUPPORTED,NULL); method.flags&=~XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
    memset(&limit,0,sizeof(limit));limit.max_instructions=1;decompile_expected(&method,&limit,XXDECOMPILER_LIMIT_REACHED,NULL);
    memset(&limit,0,sizeof(limit));limit.max_output_bytes=16;decompile_expected(&method,&limit,XXDECOMPILER_LIMIT_REACHED,NULL);
    method=dex_method("Branch",dex_branch,sizeof(dex_branch),1,1,code);
    memset(&limit,0,sizeof(limit));limit.max_blocks=1;decompile_expected(&method,&limit,XXDECOMPILER_LIMIT_REACHED,NULL);
#undef DEX_CASE
}
static bool resolve_cil_exception(void *context, xxdecompiler_symbol_kind kind, uint32_t token, xxdecompiler_symbol *symbol) {
    (void)context;
    memset(symbol,0,sizeof(*symbol));
    if(kind==XXDECOMPILER_SYMBOL_TYPE&&token==UINT32_C(0x01000001)) {
        symbol->type.kind=XXDECOMPILER_TYPE_OBJECT;symbol->type.name="System.Exception";return true;
    }
    if(kind==XXDECOMPILER_SYMBOL_FIELD&&(token==UINT32_C(0x04000002)||token==UINT32_C(0x04000003))) {
        symbol->owner=token==UINT32_C(0x04000002)?"Base":"Generated";symbol->name="x";symbol->type=i4;return true;
    }
    if(kind==XXDECOMPILER_SYMBOL_STRING&&token==UINT32_C(0x70000001)) {
        symbol->text="oops";symbol->text_size=4;return true;
    }
    if(kind==XXDECOMPILER_SYMBOL_METHOD&&token==UINT32_C(0x0a000002)) {
        symbol->owner="System.Exception";symbol->name=".ctor";symbol->type.kind=XXDECOMPILER_TYPE_VOID;
        symbol->flags=XXDECOMPILER_METHOD_CONSTRUCTOR;return true;
    }
    return false;
}
static void cil_exception_tests(void) {
    static const uint8_t caught[]={0x14,0x7a,0x26,0xde,0,0x2a};
    static const uint8_t finalized[]={0xde,1,0xdc,0x2a};
    static const uint8_t filtered[]={0x14,0x7a,0x26,0x17,0xfe,0x11,0x26,0xde,0,0x2a};
    static const uint8_t rethrown[]={0x14,0x7a,0x26,0xfe,0x1a};
    static const uint8_t escaping_branch[]={0x2b,3,0x26,0xde,0,0x2a};
    static const uint8_t entering_branch[]={0x2b,0,0xde,1,0xdc,0x2a};
    static const uint8_t finally_leave[]={0xde,2,0xde,0,0x2a};
    static const uint8_t return_in_try[]={0x2a,0,0x26,0xde,0,0x2a};
    static const uint8_t filter_bad_stack[]={0x14,0x7a,0x26,0x14,0xfe,0x11,0x26,0xde,0,0x2a};
    static const uint8_t filter_escape[]={0x14,0x7a,0x26,0x2b,1,0,0x26,0xde,0,0x2a};
    static const uint8_t try_entry_stack[]={0x17,0,0xde,1,0xdc,0x2a};
    static const uint8_t nested_finally_escape[]={0xde,3,0xdc,0xdc,0xdc,0x2a};
    static const uint8_t inherited_field[]={0x02,0x7b,2,0,0,4,0x2a};
    static const uint8_t own_field[]={0x02,0x7b,3,0,0,4,0x2a};
    static const uint8_t throw_string[]={0x72,1,0,0,0x70,0x7a};
    static const uint8_t throw_parameter[]={0x02,0x7a};
    static const uint8_t throw_new_exception[]={0x73,2,0,0,0x0a,0x7a};
    static const xxdecompiler_parameter object_parameter[]={{{XXDECOMPILER_TYPE_OBJECT,"object"},NULL}};
    static const xxdecompiler_parameter exception_parameter[]={{{XXDECOMPILER_TYPE_OBJECT,"System.Exception"},NULL}};
    static const uint8_t endfinally[]={0xdc};
    static const uint8_t endfilter[]={0xfe,0x11};
    static const uint8_t rethrow[]={0xfe,0x1a};
    xxdecompiler_options ilspy={0};
    xxdecompiler_method method;
    xxdecompiler_exception_handler clause;
    ilspy.syntax=XXDECOMPILER_SYNTAX_ILSPY;
#define EH_METHOD(code,clause_kind,try_start,try_size,handler_start,handler_size,extra) do { \
    method=method_base(XXDECOMPILER_CSHARP,"ExceptionCase",code,sizeof(code),0); \
    method.return_type.kind=XXDECOMPILER_TYPE_VOID;method.resolve=resolve_cil_exception; \
    clause.flags=clause_kind;clause.try_offset=try_start;clause.try_length=try_size; \
    clause.handler_offset=handler_start;clause.handler_length=handler_size;clause.class_token_or_filter_offset=extra; \
    method.flags|=XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;method.exception_handlers=&clause;method.exception_handler_count=1; \
} while(0)
    EH_METHOD(caught,0,0,2,2,3,UINT32_C(0x01000001));
    decompile_expected(&method,NULL,XXDECOMPILER_UNSUPPORTED,NULL);
    ilspy_source_contains(&method,"catch (System.Exception __xdc_ex0)",NULL);
    ilspy_source_contains(&method,"throw (System.Exception)",NULL);
    method.flags&=~XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_ARGUMENT,NULL);
    EH_METHOD(finalized,2,0,2,2,1,0);
    ilspy_source_contains(&method,"finally\n",NULL);
    EH_METHOD(filtered,1,0,2,6,3,2);
    ilspy_source_contains(&method,"when (__xdc_filter0(__xdc_ex0))",NULL);
    ilspy_source_contains(&method,"bool __xdc_filter0(object __xdc_exception)",NULL);
    EH_METHOD(rethrown,0,0,2,2,3,UINT32_C(0x01000001));
    ilspy_source_contains(&method,"    throw;",NULL);
    EH_METHOD(caught,0,0,2,2,3,UINT32_C(0x01000001));clause.handler_offset=4;
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(caught,0,0,2,1,3,UINT32_C(0x01000001));
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(caught,0,0,2,2,3,UINT32_C(0x01000001));clause.try_length=UINT32_MAX;
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(caught,0,0,2,2,3,UINT32_C(0x01000001));method.max_stack=0;
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(escaping_branch,0,0,2,2,3,UINT32_C(0x01000001));
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(entering_branch,2,2,2,4,1,0);
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(finally_leave,2,0,2,2,2,0);
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(return_in_try,0,0,2,2,3,UINT32_C(0x01000001));
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(filter_bad_stack,1,0,2,6,3,2);
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(filter_escape,1,0,2,6,3,2);
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    EH_METHOD(try_entry_stack,2,2,2,4,1,0);
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    {
        xxdecompiler_exception_handler nested[2]={{2,0,2,2,3,0},{2,2,1,3,1,0}};
        EH_METHOD(nested_finally_escape,2,0,2,2,3,0);
        method.exception_handlers=nested;method.exception_handler_count=2;
        decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL);
    }
    EH_METHOD(finalized,4,0,2,2,1,0);
    decompile_expected(&method,&ilspy,XXDECOMPILER_UNSUPPORTED,NULL);
#undef EH_METHOD
#define BAD_EH_TERMINATOR(code) do { \
    method=method_base(XXDECOMPILER_CSHARP,"BadExceptionTerminator",code,sizeof(code),0);method.return_type.kind=XXDECOMPILER_TYPE_VOID; \
    decompile_expected(&method,&ilspy,XXDECOMPILER_INVALID_IMAGE,NULL); \
} while(0)
    BAD_EH_TERMINATOR(endfinally);BAD_EH_TERMINATOR(endfilter);BAD_EH_TERMINATOR(rethrow);
#undef BAD_EH_TERMINATOR
    method=method_base(XXDECOMPILER_CSHARP,"InheritedField",inherited_field,sizeof(inherited_field),0);
    method.flags&=~XXDECOMPILER_METHOD_STATIC;method.resolve=resolve_cil_exception;
    ilspy_source_contains(&method,"((Base)","this.x");
    method.code=own_field;method.code_size=sizeof(own_field);
    ilspy_source_contains(&method,"this.x","((Generated)__xdc_t0).x");
    method=method_base(XXDECOMPILER_CSHARP,"ThrowString",throw_string,sizeof(throw_string),0);
    method.return_type.kind=XXDECOMPILER_TYPE_VOID;method.resolve=resolve_cil_exception;
    decompile_expected(&method,&ilspy,XXDECOMPILER_UNSUPPORTED,NULL);
    method.code=throw_parameter;method.code_size=sizeof(throw_parameter);method.parameter_count=1;method.parameters=object_parameter;
    decompile_expected(&method,&ilspy,XXDECOMPILER_UNSUPPORTED,NULL);
    method.parameters=exception_parameter;
    ilspy_source_contains(&method,"throw (System.Exception)",NULL);
    method.code=throw_new_exception;method.code_size=sizeof(throw_new_exception);method.parameter_count=0;
    ilspy_source_contains(&method,"new System.Exception()",NULL);
}
static void cil_tests(FILE *output) {
    xxdecompiler_method method; xxdecompiler_options limit;
    static const xxdecompiler_type locals[]={{XXDECOMPILER_TYPE_I4,NULL},{XXDECOMPILER_TYPE_I4,NULL}};
    static const xxdecompiler_type bool_local[]={{XXDECOMPILER_TYPE_BOOL,NULL}};
    static const xxdecompiler_parameter floating[] = {{{XXDECOMPILER_TYPE_F8,NULL},NULL},{{XXDECOMPILER_TYPE_F8,NULL},NULL}};
#define CIL_CASE(name,fixture,params) do { method=method_base(XXDECOMPILER_CSHARP,name,fixture,sizeof(fixture),params); decompile_expected(&method,NULL,XXDECOMPILER_OK,output); } while(0)
    CIL_CASE("Add",cil_add,2); CIL_CASE("Branch",cil_branch,1); CIL_CASE("Dispatch",cil_switch,1);
    CIL_CASE("CheckedAdd",cil_checked_add,2); CIL_CASE("Negate",cil_neg,1); CIL_CASE("Divide",cil_div,2); CIL_CASE("Join",cil_stack_join,2);
    CIL_CASE("CounterValue",cil_field,0);CIL_CASE("Once",cil_dup_call,0);
    method=method_base(XXDECOMPILER_CSHARP,"Sum",cil_sum,sizeof(cil_sum),1);method.locals=locals;method.local_count=2;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    method=method_base(XXDECOMPILER_CSHARP,"StackLoop",cil_stack_loop,sizeof(cil_stack_loop),1);method.locals=locals;method.local_count=2;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    method=method_base(XXDECOMPILER_CSHARP,"WidenUnsigned",cil_conv_u8,sizeof(cil_conv_u8),1);method.return_type.kind=XXDECOMPILER_TYPE_I8;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    method=method_base(XXDECOMPILER_CSHARP,"Unordered",cil_unordered,sizeof(cil_unordered),2);method.parameters=floating;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    method=method_base(XXDECOMPILER_CSHARP,"BoolLocal",cil_boollocal,sizeof(cil_boollocal),0);method.locals=bool_local;method.local_count=1;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    method=method_base(XXDECOMPILER_CSHARP,"BoolTrue",cil_booltrue,sizeof(cil_booltrue),0);method.return_type.kind=XXDECOMPILER_TYPE_BOOL;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    CIL_CASE("Constant",cil_constant,0); CIL_CASE("UnsignedShift",cil_unsigned_shift,2); CIL_CASE("DiscardDivision",cil_discard_div,2);
    method=method_base(XXDECOMPILER_CSHARP,"Snapshot",cil_local_snapshot,sizeof(cil_local_snapshot),1);method.locals=locals;method.local_count=1;
    decompile_expected(&method,NULL,XXDECOMPILER_OK,output);
    if (output) return;
    cil_simplification_tests();
    cil_exception_tests();
    method=method_base(XXDECOMPILER_CSHARP,"BadMode",cil_add,sizeof(cil_add),2);method.mode=1;
    decompile_expected(&method,NULL,XXDECOMPILER_UNSUPPORTED,NULL);
    method=method_base(XXDECOMPILER_CSHARP,"BoolUnproven",cil_boolunproven,sizeof(cil_boolunproven),0);method.return_type.kind=XXDECOMPILER_TYPE_BOOL;
    decompile_expected(&method,NULL,XXDECOMPILER_UNSUPPORTED,NULL);
    method=method_base(XXDECOMPILER_CSHARP,"BadTarget",cil_bad_target,sizeof(cil_bad_target),0);method.return_type.kind=XXDECOMPILER_TYPE_VOID;
    decompile_expected(&method,NULL,XXDECOMPILER_INVALID_IMAGE,NULL);
    method=method_base(XXDECOMPILER_CSHARP,"Add",cil_add,sizeof(cil_add),2);method.flags|=XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
    decompile_expected(&method,NULL,XXDECOMPILER_UNSUPPORTED,NULL);method.flags&=~XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
    memset(&limit,0,sizeof(limit));limit.max_instructions=1;decompile_expected(&method,&limit,XXDECOMPILER_LIMIT_REACHED,NULL);
    memset(&limit,0,sizeof(limit));limit.max_output_bytes=16;decompile_expected(&method,&limit,XXDECOMPILER_LIMIT_REACHED,NULL);
    method=method_base(XXDECOMPILER_CSHARP,"Branch",cil_branch,sizeof(cil_branch),1);
    memset(&limit,0,sizeof(limit));limit.max_blocks=1;decompile_expected(&method,&limit,XXDECOMPILER_LIMIT_REACHED,NULL);
#undef CIL_CASE
}
static int emit(const char *path, int java) {
    FILE *output=fopen(path,"wb"); if(!output){perror(path);return 1;}
    fputs(java ? "public class Generated {\npublic static int Counter; public static int Next(){return ++Counter;}\n" :
        "using System; public class Generated {\npublic static int Counter; public static int Next(){return unchecked(++Counter);}\n",output);
    if(java) dex_tests(output); else cil_tests(output);
    if(java) fputs("public static void main(String[] args) throws Throwable {\n"
        "if(Add(17,25)!=42||Add(Integer.MAX_VALUE,1)!=Integer.MIN_VALUE)throw new AssertionError(\"add\");\n"
        "if(Branch(-2)!=-1||Branch(0)!=1||Branch(2)!=1||Sum(10)!=45||Sum(-1)!=0)throw new AssertionError(\"flow\");\n"
        "if(Dispatch(0)!=10||Dispatch(1)!=20||Dispatch(7)!=9)throw new AssertionError(\"switch\");\n"
        "if(Divide(Integer.MIN_VALUE,-1)!=Integer.MIN_VALUE||Shift(-1,33)!=Integer.MAX_VALUE||Narrow(255)!=-1||Abs(-19)!=19)throw new AssertionError(\"numeric\");\n"
        "try{Divide(1,0);throw new AssertionError(\"zero\");}catch(ArithmeticException expected){}\n"
        "if(Text().length()!=6||Text().charAt(1)!=0||Length(new int[]{7,9})!=2||At(new int[]{7,9},1)!=9)throw new AssertionError(\"refs\");\n"
        "try{At(new int[]{1},1);throw new AssertionError(\"bounds\");}catch(ArrayIndexOutOfBoundsException expected){}\n"
        "Counter=0;if(Once()!=2||CounterValue()!=1)throw new AssertionError(\"call materialization\");\n"
        "System.out.println(\"generated Java passed\");}\n}\n",output);
    else fputs("public static void Main(){\n"
        "if(Add(17,25)!=42||Add(int.MaxValue,1)!=int.MinValue)throw new Exception(\"add\");\n"
        "if(Branch(-2)!=-1||Branch(0)!=-1||Branch(2)!=1||Sum(10)!=45||Sum(-1)!=0)throw new Exception(\"flow\");\n"
        "if(Dispatch(0)!=10||Dispatch(1)!=20||Dispatch(7)!=-1)throw new Exception(\"switch\");\n"
        "if(WidenUnsigned(-1)!=4294967295L||Negate(int.MinValue)!=int.MinValue||Join(7,3)!=10||Join(7,0)!=1)throw new Exception(\"typed\");\n"
        "if(Unordered(double.NaN,0)!=1||Unordered(1,2)!=0||Unordered(2,1)!=1)throw new Exception(\"float\");\n"
        "if(StackLoop(0)!=2||StackLoop(1)!=1||StackLoop(2)!=2||StackLoop(9)!=1)throw new Exception(\"stack backedge\");\n"
        "Counter=0;if(Once()!=2||CounterValue()!=1)throw new Exception(\"call materialization\");\n"
        "if(BoolLocal()!=2||!BoolTrue())throw new Exception(\"boolean storage\");\n"
        "if(Constant()!=42||Snapshot(37)!=37||UnsignedShift(-1,33)!=int.MaxValue)throw new Exception(\"pure expressions\");\n"
        "try{DiscardDivision(1,0);throw new Exception(\"discarded division\");}catch(DivideByZeroException){}\n"
        "try{CheckedAdd(-1,1);throw new Exception(\"checked\");}catch(OverflowException){}\n"
        "try{Divide(int.MinValue,-1);throw new Exception(\"division\");}catch(OverflowException){}\n"
        "Console.WriteLine(\"generated CSharp passed\");}\n}\n",output);
    if(fclose(output))return 1; return failures?1:0;
}
int main(int argc,char **argv) {
    if(argc==3&&!strcmp(argv[1],"--emit-java"))return emit(argv[2],1);
    if(argc==3&&!strcmp(argv[1],"--emit-csharp"))return emit(argv[2],0);
    if(argc!=1)return 2;
#if XXDECOMPILER_ENABLE_DEX
    dex_tests(NULL);
#endif
#if XXDECOMPILER_ENABLE_DOTNET
    cil_tests(NULL);
#endif
    if(failures)return 1; puts("xxdecompiler core passed"); return 0;
}
