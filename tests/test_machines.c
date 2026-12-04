/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned failures;
#define CHECK(v) do{if(!(v)){fprintf(stderr,"line %d: %s\n",__LINE__,#v);++failures;}}while(0)
static const xxdecompiler_parameter ints[]={{{XXDECOMPILER_TYPE_I4,NULL},NULL},{{XXDECOMPILER_TYPE_I4,NULL},NULL}};
static const xxdecompiler_parameter longs[]={{{XXDECOMPILER_TYPE_U8,NULL},NULL},{{XXDECOMPILER_TYPE_U8,NULL},NULL}};
static const uint8_t wasm_add[]={0x20,0,0x20,1,0x6a,0xb};
static const uint8_t wasm_div[]={0x20,0,0x20,1,0x6d,0xb};
static const uint8_t wasm_rem[]={0x20,0,0x20,1,0x6f,0xb};
static const uint8_t wasm_shr[]={0x20,0,0x20,1,0x75,0xb};
static const uint8_t wasm_lt[]={0x20,0,0x20,1,0x48,0xb};
static const uint8_t wasm_select[]={0x41,7,0x41,9,0x20,0,0x1b,0xb};
static const uint8_t wasm_type_bad[]={0x42,0,0x41,0,0x6a,0xb};
static const uint8_t wasm_control[]={0x02,0x40,0xb,0xb};
/* r0=r1; r0+=r2; exit */
static const uint8_t bpf_add[]={0xbf,0x10,0,0,0,0,0,0,0x0f,0x20,0,0,0,0,0,0,0x95,0,0,0,0,0,0,0};
static const uint8_t bpf_mod[]={0xbf,0x10,0,0,0,0,0,0,0x9f,0x20,0,0,0,0,0,0,0x95,0,0,0,0,0,0,0};
static const uint8_t bpf_branch[]={0xb7,0,0,0,1,0,0,0,0x15,1,1,0,0,0,0,0,0xb7,0,0,0,2,0,0,0,0x95,0,0,0,0,0,0,0};
static const uint8_t bpf_bad_target[]={0x05,0,0xff,0x7f,0,0,0,0,0x95,0,0,0,0,0,0,0};
static const uint8_t bpf_uninit[]={0x95,0,0,0,0,0,0,0};
static const uint8_t bpf_signed[]={0xbf,0x10,0,0,0,0,0,0,0x3f,0x20,1,0,0,0,0,0,0x95,0,0,0,0,0,0,0};
static const uint8_t bpf_gotox[]={0x0d,0,0,0,0,0,0,0};
/* MOVIqw R7,42; RET */
static const uint8_t ebc_const[]={0x77,0x37,42,0,4,0};
/* MOVIqw R1,17; MOVIqw R7,25; ADD64 R7,R1; RET */
static const uint8_t ebc_add[]={0x77,0x31,17,0,0x77,0x37,25,0,0x4c,0x17,4,0};
static const uint8_t evm_return[]={0x60,42,0x5f,0x52,0x60,32,0x5f,0xf3};
static const uint8_t evm_sub[]={0x60,2,0x60,7,0x03,0x5f,0x52,0x60,32,0x5f,0xf3};
static const uint8_t evm_bad[]={0x01,0};
static const uint8_t evm_jump[]={0x60,3,0x56,0x5b,0};
static xxdecompiler_method method(xxdecompiler_family family,const char *name,const uint8_t *code,size_t size) {
    xxdecompiler_method m={0};m.family=family;m.name=name;m.code=code;m.code_size=size;m.return_type.kind=XXDECOMPILER_TYPE_I4;
    m.flags=XXDECOMPILER_METHOD_STATIC;m.max_stack=64;return m;
}
static void check(xxdecompiler_method *m,xxdecompiler_status expected,FILE *out) {
    xxdecompiler_result r={0};xxdecompiler_status s=xxdecompiler_decompile_method(m,NULL,&r);
    if(s!=expected)fprintf(stderr,"%s: %s at %u: %s\n",m->name,xxdecompiler_status_string(s),r.byte_offset,r.diagnostic);
    CHECK(s==expected);CHECK(s==XXDECOMPILER_OK?r.source&&r.source_size:!r.source&&!r.source_size);
    if(s==XXDECOMPILER_OK&&out)CHECK(fwrite(r.source,1,r.source_size,out)==r.source_size);
    xxdecompiler_result_free(&r);
}
static void c_cases(FILE *out) {
    xxdecompiler_method m;
#define WASM(name,code,n) do{m=method(XXDECOMPILER_FAMILY_WASM,name,code,sizeof(code));m.parameters=ints;m.parameter_count=n;check(&m,XXDECOMPILER_OK,out);}while(0)
    WASM("WAdd",wasm_add,2);WASM("WDiv",wasm_div,2);WASM("WRem",wasm_rem,2);WASM("WShr",wasm_shr,2);WASM("WLt",wasm_lt,2);WASM("WSelect",wasm_select,1);
#undef WASM
    m=method(XXDECOMPILER_FAMILY_EBPF,"BAdd",bpf_add,sizeof(bpf_add));m.parameters=longs;m.parameter_count=2;m.return_type.kind=XXDECOMPILER_TYPE_U8;check(&m,XXDECOMPILER_OK,out);
    m.name="BMod";m.code=bpf_mod;check(&m,XXDECOMPILER_OK,out);
    m.name="BBranch";m.code=bpf_branch;m.code_size=sizeof(bpf_branch);m.parameter_count=1;check(&m,XXDECOMPILER_OK,out);
    m=method(XXDECOMPILER_FAMILY_EBC,"EConst",ebc_const,sizeof(ebc_const));m.return_type.kind=XXDECOMPILER_TYPE_U8;check(&m,XXDECOMPILER_OK,out);
    m.name="EAdd";m.code=ebc_add;m.code_size=sizeof(ebc_add);check(&m,XXDECOMPILER_OK,out);
}
int main(int argc,char **argv) {
    xxdecompiler_method m;FILE *out=NULL;unsigned i;
    if(argc==3&&!strcmp(argv[1],"--emit-c")) {
        out=fopen(argv[2],"wb");if(!out)return 1;c_cases(out);
        fputs("int main(void) {\n"
            "if(WAdd(17,25)!=42||WAdd(INT32_MAX,1)!=INT32_MIN||WDiv(-8,3)!=-2||WRem(INT32_MIN,-1)!=0) return 1;\n"
            "if(WShr(-8,1)!=-4||WShr(-8,33)!=-4||WLt(-1,0)!=1||WLt(2,1)!=0||WSelect(0)!=9||WSelect(1)!=7) return 2;\n"
            "if(BAdd(UINT64_MAX,1)!=0||BAdd(17,25)!=42||BMod(9,0)!=9||BMod(9,4)!=1||BBranch(0)!=1||BBranch(9)!=2) return 3;\n"
            "if(EConst()!=42||EAdd()!=42) return 4; return 0; }\n",out);
        CHECK(fclose(out)==0);return failures?1:0;
    }
    if(argc==3&&!strcmp(argv[1],"--emit-solidity")) {
        out=fopen(argv[2],"wb");if(!out)return 1;fputs("// SPDX-License-Identifier: MIT\npragma solidity ^0.8.20;\ncontract Generated {\n",out);
        m=method(XXDECOMPILER_FAMILY_EVM,"fallback",evm_sub,sizeof(evm_sub));m.return_type.kind=XXDECOMPILER_TYPE_VOID;check(&m,XXDECOMPILER_OK,out);fputs("}\n",out);CHECK(fclose(out)==0);return failures?1:0;
    }
    if(argc!=1)return 2;c_cases(NULL);
    for(i=1;i<=15;++i){CHECK(xxdecompiler_family_name((xxdecompiler_family)i)!=NULL);CHECK(xxdecompiler_family_language((xxdecompiler_family)i)!=XXDECOMPILER_LANGUAGE_DEFAULT);}
    m=method(XXDECOMPILER_FAMILY_WASM,"BadType",wasm_type_bad,sizeof(wasm_type_bad));check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);
    m.code=wasm_control;m.code_size=sizeof(wasm_control);check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    m=method(XXDECOMPILER_FAMILY_EBPF,"BadTarget",bpf_bad_target,sizeof(bpf_bad_target));check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);
    m.code=bpf_uninit;m.code_size=sizeof(bpf_uninit);check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);
    m.code=bpf_signed;m.code_size=sizeof(bpf_signed);m.parameters=longs;m.parameter_count=2;check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    m.code=bpf_gotox;m.code_size=sizeof(bpf_gotox);check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    m=method(XXDECOMPILER_FAMILY_EVM,"Return",evm_return,sizeof(evm_return));m.return_type.kind=XXDECOMPILER_TYPE_VOID;check(&m,XXDECOMPILER_OK,NULL);
    m.code=evm_bad;m.code_size=sizeof(evm_bad);check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);
    m.code=evm_jump;m.code_size=sizeof(evm_jump);check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    if(failures)return 1;puts("machine backends passed");return 0;
}
