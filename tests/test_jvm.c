/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#define _CRT_SECURE_NO_WARNINGS
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned failures;
#define CHECK(x) do { if(!(x)){fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x);++failures;} } while(0)
static const xxdecompiler_parameter ints[]={{{XXDECOMPILER_TYPE_I4,NULL},NULL},{{XXDECOMPILER_TYPE_I4,NULL},NULL},{{XXDECOMPILER_TYPE_I4,NULL},NULL}};
static const uint8_t bool_even[]={0x05,0xac},bool_odd[]={0x06,0xac};
static const uint8_t bool_field_even[]={0x05,0xb3,0,1,0xb1},bool_field_odd[]={0x06,0xb3,0,1,0xb1};
static bool bool_resolver(void *context,xxdecompiler_symbol_kind kind,uint32_t index,xxdecompiler_symbol *symbol){(void)context;memset(symbol,0,sizeof(*symbol));if(kind!=XXDECOMPILER_SYMBOL_FIELD||index!=1)return false;symbol->owner="JvmFixture";symbol->name="Flag";symbol->type.kind=XXDECOMPILER_TYPE_BOOL;symbol->flags=XXDECOMPILER_METHOD_STATIC|XXDECOMPILER_SYMBOL_DISPATCH_KNOWN;return true;}
static xxdecompiler_method raw(const uint8_t *code,size_t size,size_t parameters,size_t locals,uint16_t stack){xxdecompiler_method m;memset(&m,0,sizeof(m));m.language=XXDECOMPILER_JAVA;m.family=XXDECOMPILER_FAMILY_JAVA;m.owner="JvmFixture";m.name="Raw";m.return_type.kind=XXDECOMPILER_TYPE_I4;m.parameters=ints;m.parameter_count=parameters;m.flags=XXDECOMPILER_METHOD_STATIC;m.code=code;m.code_size=size;m.local_count=locals;m.max_stack=stack;return m;}
static void expect(xxdecompiler_method *m,xxdecompiler_status expected){xxdecompiler_result r={0};xxdecompiler_status status=xxdecompiler_decompile_method(m,NULL,&r);CHECK(status==expected);if(status!=expected)fprintf(stderr,"Got %s at %u: %s\n",xxdecompiler_status_string(status),r.byte_offset,r.diagnostic);CHECK((r.source!=NULL)==(expected==XXDECOMPILER_OK));xxdecompiler_result_free(&r);}
static void raw_tests(void){xxdecompiler_method m;xxdecompiler_result r={0};xxdecompiler_options limit={0};
    static const uint8_t add[]={0x1a,0x1b,0x60,0xac};
    static const uint8_t bad_target[]={0xa7,0,1};
    static const uint8_t uninitialized[]={0x1a,0xac};
    static const uint8_t wide_stack[]={0x09,0xad};
    static const uint8_t bad_dup[]={0x09,0x59,0xad};
    static const uint8_t wide_overlap[]={0x09,0x3f,0x03,0x3c,0x1e,0xad};
    static const uint8_t merge_types[]={0x1a,0x99,0,7,0x03,0xa7,0,4,0x01,0xac};
    static const uint8_t merge_heights[]={0x1a,0x99,0,7,0x03,0xa7,0,3,0xac};
    static const uint8_t unsupported[]={0xbb,0,1,0xb0};
    static const uint8_t extra_return[]={0x03,0x04,0xac};
    static const uint8_t extra_void[]={0x03,0xb1};
    static const uint8_t wide_reuse[]={0x1c,0x99,0,8,0x09,0x3f,0xa7,0,5,0x0e,0x47,0x04,0x3b,0x05,0x3c,0x1a,0x1b,0x60,0xac};
    m=raw(add,sizeof(add),2,2,2);expect(&m,XXDECOMPILER_OK);
    limit.max_output_bytes=8;CHECK(xxdecompiler_decompile_method(&m,&limit,&r)==XXDECOMPILER_LIMIT_REACHED);CHECK(!r.source);xxdecompiler_result_free(&r);
    limit.max_output_bytes=0;limit.max_instructions=1;CHECK(xxdecompiler_decompile_method(&m,&limit,&r)==XXDECOMPILER_LIMIT_REACHED);xxdecompiler_result_free(&r);
    m=raw(bad_target,sizeof(bad_target),0,0,0);expect(&m,XXDECOMPILER_INVALID_IMAGE);
    m=raw(uninitialized,sizeof(uninitialized),0,1,1);expect(&m,XXDECOMPILER_INVALID_IMAGE);
    m=raw(wide_stack,sizeof(wide_stack),0,0,1);m.return_type.kind=XXDECOMPILER_TYPE_I8;expect(&m,XXDECOMPILER_INVALID_IMAGE);
    m=raw(bad_dup,sizeof(bad_dup),0,0,4);m.return_type.kind=XXDECOMPILER_TYPE_I8;expect(&m,XXDECOMPILER_INVALID_IMAGE);
    m=raw(wide_overlap,sizeof(wide_overlap),0,2,2);m.return_type.kind=XXDECOMPILER_TYPE_I8;expect(&m,XXDECOMPILER_INVALID_IMAGE);
    m=raw(merge_types,sizeof(merge_types),1,1,1);expect(&m,XXDECOMPILER_INVALID_IMAGE);
    m=raw(merge_heights,sizeof(merge_heights),1,1,1);expect(&m,XXDECOMPILER_INVALID_IMAGE);
    m=raw(unsupported,sizeof(unsupported),0,0,1);m.return_type.kind=XXDECOMPILER_TYPE_OBJECT;expect(&m,XXDECOMPILER_UNSUPPORTED);
    m=raw(extra_return,sizeof(extra_return),0,0,2);expect(&m,XXDECOMPILER_OK);
    m=raw(extra_void,sizeof(extra_void),0,0,1);m.return_type.kind=XXDECOMPILER_TYPE_VOID;expect(&m,XXDECOMPILER_OK);
    m=raw(wide_reuse,sizeof(wide_reuse),3,3,2);expect(&m,XXDECOMPILER_OK);
    m=raw(bool_even,sizeof(bool_even),0,0,1);m.return_type.kind=XXDECOMPILER_TYPE_BOOL;expect(&m,XXDECOMPILER_OK);
    m=raw(bool_odd,sizeof(bool_odd),0,0,1);m.return_type.kind=XXDECOMPILER_TYPE_BOOL;expect(&m,XXDECOMPILER_OK);
    m=raw(bool_field_even,sizeof(bool_field_even),0,0,1);m.return_type.kind=XXDECOMPILER_TYPE_VOID;m.resolve=bool_resolver;expect(&m,XXDECOMPILER_OK);
}
static int file_tests(const char *path,const char *output_path){static const char *const names[]={"Add","Arithmetic","Branch","Sum","Table","Lookup","Wide","Divide","Floating","DoubleMath","Narrow","FromDouble","LongShift","Shift","Compare","Reference","Text","Call","Abs","Length","InterfaceSize","Next","Once","CounterValue","SetCounter","GetValue","SetValue"};
    xxdecompiler_status status;xxdecompiler_program *p=xxdecompiler_open_file(path,&status);size_t i;FILE *output=NULL;
    CHECK(p&&status==XXDECOMPILER_OK);if(!p)return 1;CHECK(xxdecompiler_method_count(p)>=sizeof(names)/sizeof(names[0]));
    if(output_path){output=fopen(output_path,"wb");if(!output){perror(output_path);xxdecompiler_close(p);return 1;}fputs("public class JvmFixture {\npublic static int Counter; public int value; public static boolean Flag;\n",output);}
    for(i=0;i<sizeof(names)/sizeof(names[0]);++i){size_t index=xxdecompiler_find_method(p,names[i]);const xxdecompiler_method *m;xxdecompiler_result result={0};
        CHECK(index!=SIZE_MAX);if(index==SIZE_MAX)continue;m=xxdecompiler_method_at(p,index);CHECK(m&&m->family==XXDECOMPILER_FAMILY_JAVA);
        status=xxdecompiler_decompile(p,index,NULL,&result);CHECK(status==XXDECOMPILER_OK);
        if(status!=XXDECOMPILER_OK)fprintf(stderr,"%s failed at %u: %s\n",names[i],result.byte_offset,result.diagnostic);
        if(output&&result.source)fwrite(result.source,1,result.source_size,output);xxdecompiler_result_free(&result);
    }
    {const char *unsupported_names[]={"<init>","Caught","Synchronized","Allocate","Concat"};for(i=0;i<sizeof(unsupported_names)/sizeof(unsupported_names[0]);++i){size_t index=xxdecompiler_find_method(p,unsupported_names[i]);xxdecompiler_result result={0};CHECK(index!=SIZE_MAX);if(index!=SIZE_MAX){CHECK(xxdecompiler_decompile(p,index,NULL,&result)==XXDECOMPILER_UNSUPPORTED);CHECK(!result.source);xxdecompiler_result_free(&result);}}}
    if(output){const uint8_t *fixtures[]={bool_even,bool_odd,bool_field_even,bool_field_odd};size_t sizes[]={sizeof(bool_even),sizeof(bool_odd),sizeof(bool_field_even),sizeof(bool_field_odd)};const char *method_names[]={"BooleanEven","BooleanOdd","SetBooleanEven","SetBooleanOdd"};
        for(i=0;i<4;++i){xxdecompiler_method m=raw(fixtures[i],sizes[i],0,0,1);xxdecompiler_result r={0};m.name=method_names[i];m.return_type.kind=i<2?XXDECOMPILER_TYPE_BOOL:XXDECOMPILER_TYPE_VOID;m.resolve=bool_resolver;status=xxdecompiler_decompile_method(&m,NULL,&r);CHECK(status==XXDECOMPILER_OK);if(r.source)fwrite(r.source,1,r.source_size,output);xxdecompiler_result_free(&r);}
        fputs("public static void main(String[] args) throws Throwable {\n"
        "if(Add(17,25)!=42||Add(Integer.MAX_VALUE,1)!=Integer.MIN_VALUE||Arithmetic(7)!=42)throw new AssertionError(\"arithmetic\");\n"
        "if(Branch(-7)!=-1||Branch(0)!=0||Branch(4)!=1||Sum(100)!=4950)throw new AssertionError(\"flow\");\n"
        "if(Table(0)!=10||Table(1)!=20||Table(2)!=30||Table(7)!=-1||Lookup(-100)!=1||Lookup(7)!=2||Lookup(1000)!=3||Lookup(0)!=-1)throw new AssertionError(\"switch\");\n"
        "if(Wide(10000000000L)!=30000000007L||Divide(Integer.MIN_VALUE,-1)!=Integer.MIN_VALUE||Divide(-8,3)!=-2)throw new AssertionError(\"wide\");\n"
        "try{Divide(1,0);throw new AssertionError(\"divide\");}catch(ArithmeticException expected){}\n"
        "if(Floating(2.25f)!=7.5f||DoubleMath(2.25)!=7.5||!Double.isNaN(DoubleMath(Double.NaN))||Narrow(255)!=-1)throw new AssertionError(\"numeric\");\n"
        "if(FromDouble(Double.NaN)!=0||FromDouble(Double.POSITIVE_INFINITY)!=Integer.MAX_VALUE||FromDouble(Double.NEGATIVE_INFINITY)!=Integer.MIN_VALUE)throw new AssertionError(\"conversion\");\n"
        "if(Shift(-1,33)!=Integer.MAX_VALUE||LongShift(-1L,65)!=Long.MAX_VALUE||Compare(Double.NaN,0)!=-1||Compare(2,1)!=1)throw new AssertionError(\"comparisons\");\n"
        "Object o=new Object();if(Reference(o,o)!=1||Reference(o,new Object())!=0||Text().length()!=6||Text().charAt(1)!=0||Call(7)!=12||Abs(-19)!=19||Length(\"abcd\")!=4||InterfaceSize(java.util.Arrays.asList(1,2,3))!=3)throw new AssertionError(\"references\");\n"
        "SetCounter(0);if(Once()!=2||CounterValue()!=1)throw new AssertionError(\"side effects\");\n"
        "JvmFixture instance=new JvmFixture();instance.SetValue(73);if(instance.GetValue()!=73)throw new AssertionError(\"instance fields\");\n"
        "if(BooleanEven()||!BooleanOdd())throw new AssertionError(\"boolean return narrowing\");\n"
        "SetBooleanEven();if(Flag)throw new AssertionError(\"boolean field even\");SetBooleanOdd();if(!Flag)throw new AssertionError(\"boolean field odd\");\n"
        "System.out.println(\"JVM class-file source round-trip passed\");}\n}\n",output);if(fclose(output))++failures;}
    xxdecompiler_close(p);return failures?1:0;}
int main(int argc,char **argv){if(argc==1){raw_tests();if(!failures)puts("JVM core passed");return failures?1:0;}if(argc==2)return file_tests(argv[1],NULL);if(argc==4&&!strcmp(argv[1],"--emit-jvm"))return file_tests(argv[2],argv[3]);return 2;}
