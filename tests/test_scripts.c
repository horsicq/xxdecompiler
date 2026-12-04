/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <xxdecompiler/xxdecompiler.h>
#include <xxbyte/xxbyte.h>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const xxdecompiler_parameter args2[] = {{{XXDECOMPILER_TYPE_I4,NULL},NULL},{{XXDECOMPILER_TYPE_I4,NULL},NULL}};
static const xxdecompiler_type one_parameter[] = {{XXDECOMPILER_TYPE_OBJECT,NULL}};
static const xxdecompiler_parameter object_args2[] = {{{XXDECOMPILER_TYPE_OBJECT,NULL},NULL},{{XXDECOMPILER_TYPE_OBJECT,NULL},NULL}};
static bool resolve(void *context,xxdecompiler_symbol_kind kind,uint32_t index,xxdecompiler_symbol *s)
{
    (void)context;memset(s,0,sizeof(*s));
    if(kind==XXDECOMPILER_SYMBOL_CONSTANT&&index<5){static const uint64_t values[]={7,5,0,1,UINT32_MAX};s->type.kind=XXDECOMPILER_TYPE_I4;s->value_bits=values[index];return 1;}
    if(kind==XXDECOMPILER_SYMBOL_STRING&&index<3){s->type.kind=XXDECOMPILER_TYPE_STRING;s->text=index==0?"7":index==1?"5":"";s->text_size=strlen(s->text);return 1;}
    if(kind==XXDECOMPILER_SYMBOL_FUNCTION){s->name="+";s->parameters=one_parameter;s->parameter_count=1;return 1;}
    return 0;
}
static void u32(uint8_t *p,uint32_t n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);p[2]=(uint8_t)(n>>16);p[3]=(uint8_t)(n>>24);}
static uint32_t luaop(uint32_t mode,const char *name)
{
    uint32_t i;for(i=0;i<128;++i){const char *n=xxbyte_lua_opname(mode,i);if(n&&strcmp(n,name)==0)return i;}abort();
}
static uint32_t yop(uint32_t mode,const char *name)
{
    uint32_t i;for(i=0;i<500;++i){const char *n=xxbyte_yarv_insn_name(mode,i);if(n&&strcmp(n,name)==0)return i;}abort();
}
static size_t small(uint8_t *p,uint64_t n)
{
    if(n<128){p[0]=(uint8_t)((n<<1)|1);return 1;}
    abort();
}
static xxdecompiler_method method(xxdecompiler_family family,const uint8_t *code,size_t size)
{
    xxdecompiler_method m;memset(&m,0,sizeof(m));m.family=family;m.language=xxdecompiler_family_language(family);m.name="Add";m.code=code;m.code_size=size;m.flags=XXDECOMPILER_METHOD_STATIC;m.return_type.kind=XXDECOMPILER_TYPE_I4;m.resolve=resolve;m.max_stack=16;return m;
}
static void check(xxdecompiler_method *m,xxdecompiler_status expected,const char *contains)
{
    xxdecompiler_result r={0};xxdecompiler_status status=xxdecompiler_decompile_method(m,NULL,&r);
    if(status!=expected){fprintf(stderr,"%s: got %s, expected %s; %s\n",xxdecompiler_family_name(m->family),xxdecompiler_status_string(status),xxdecompiler_status_string(expected),r.diagnostic);abort();}
    if(expected==XXDECOMPILER_OK){assert(r.source&&r.source_size==strlen(r.source));if(contains!=NULL&&strstr(r.source,contains)==NULL){fprintf(stderr,"%s: expected source substring: %s\n%s\n",xxdecompiler_family_name(m->family),contains,r.source);abort();}}
    else{assert(r.source==NULL);assert(r.diagnostic[0]);}
    xxdecompiler_result_free(&r);
}
static void emit(FILE *out,xxdecompiler_method *m)
{
    xxdecompiler_result r={0};xxdecompiler_status status=xxdecompiler_decompile_method(m,NULL,&r);if(status!=XXDECOMPILER_OK){fprintf(stderr,"emit failed: %s\n",r.diagnostic);abort();}if(fwrite(r.source,1,r.source_size,out)!=r.source_size)abort();xxdecompiler_result_free(&r);
}
static xxdecompiler_method lua_args(uint8_t *code)
{
    uint32_t mode=XXBYTE_LUA_MODE(5,3);xxdecompiler_method m;
    u32(code,luaop(mode,"ADD")|(2u<<6)|(1u<<14));
    u32(code+4,luaop(mode,"RETURN")|(2u<<6)|(2u<<23));
    m=method(XXDECOMPILER_FAMILY_LUA,code,8);m.mode=mode;m.parameters=args2;m.parameter_count=2;return m;
}
static xxdecompiler_method ruby_args(uint8_t *code)
{
    uint32_t mode=XXBYTE_YARV_MODE(3,2);size_t p=0;xxdecompiler_method m;
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,4);
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,3);
    p+=small(code+p,yop(mode,"opt_plus"));p+=small(code+p,yop(mode,"leave"));
    m=method(XXDECOMPILER_FAMILY_YARV,code,p);m.mode=mode;m.parameters=args2;m.parameter_count=2;return m;
}
static xxdecompiler_method lua54_args(uint8_t *code)
{
    uint32_t mode=XXBYTE_LUA_MODE(5,4);xxdecompiler_method m;
    u32(code,luaop(mode,"ADD")|(2u<<7)|(1u<<24));
    u32(code+4,luaop(mode,"MMBIN")|(1u<<16)|(6u<<24));
    u32(code+8,luaop(mode,"RETURN1")|(2u<<7));
    m=method(XXDECOMPILER_FAMILY_LUA,code,12);m.name="Add54";m.mode=mode;m.parameters=args2;m.parameter_count=2;return m;
}
static xxdecompiler_method lua_sum(uint8_t *code)
{
    uint32_t mode=XXBYTE_LUA_MODE(5,3);xxdecompiler_method m;
    u32(code,luaop(mode,"LOADK")|(1u<<6)|(2u<<14));
    u32(code+4,luaop(mode,"LOADK")|(2u<<6)|(3u<<14));
    u32(code+8,luaop(mode,"LOADK")|(3u<<6)|(2u<<14));
    u32(code+12,luaop(mode,"LE")|(3u<<14));
    u32(code+16,luaop(mode,"JMP")|((131071u+1u)<<14));
    u32(code+20,luaop(mode,"RETURN")|(1u<<6)|(2u<<23));
    u32(code+24,luaop(mode,"ADD")|(1u<<6)|(1u<<23));
    u32(code+28,luaop(mode,"SUB")|(2u<<14));
    u32(code+32,luaop(mode,"JMP")|((131071u-6u)<<14));
    m=method(XXDECOMPILER_FAMILY_LUA,code,36);m.name="Sum";m.mode=mode;m.parameters=args2;m.parameter_count=1;return m;
}
static xxdecompiler_method ruby_branch(uint8_t *code)
{
    uint32_t mode=XXBYTE_YARV_MODE(3,2);size_t p=0;xxdecompiler_method m;
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,3);
    p+=small(code+p,yop(mode,"branchunless"));p+=small(code+p,3);
    p+=small(code+p,yop(mode,"putobject"));p+=small(code+p,0);
    p+=small(code+p,yop(mode,"leave"));
    p+=small(code+p,yop(mode,"putobject"));p+=small(code+p,1);
    p+=small(code+p,yop(mode,"leave"));
    m=method(XXDECOMPILER_FAMILY_YARV,code,p);m.name="Branch";m.mode=mode;m.parameters=args2;m.parameter_count=1;return m;
}
/* These are VM instruction streams, with branch displacements measured in
 * YARV VALUE slots (not the compact IBF byte offsets). Runtime checks below use
 * independent Ruby expressions and exercise values across dispatch iterations. */
static xxdecompiler_method ruby_stack(uint8_t *code)
{
    uint32_t mode=XXBYTE_YARV_MODE(3,2);size_t p=0;xxdecompiler_method m;
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,4);
    p+=small(code+p,yop(mode,"dup"));
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,3);
    p+=small(code+p,yop(mode,"swap"));
    p+=small(code+p,yop(mode,"opt_plus"));
    p+=small(code+p,yop(mode,"opt_plus"));
    p+=small(code+p,yop(mode,"leave"));
    m=method(XXDECOMPILER_FAMILY_YARV,code,p);m.name="Stack";m.mode=mode;m.parameters=object_args2;m.parameter_count=2;m.return_type.kind=XXDECOMPILER_TYPE_OBJECT;return m;
}
static xxdecompiler_method ruby_carry(uint8_t *code)
{
    uint32_t mode=XXBYTE_YARV_MODE(3,2);size_t p=0;xxdecompiler_method m;
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,4); /* payload */
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,3); /* condition */
    p+=small(code+p,yop(mode,"branchunless"));p+=small(code+p,3); /* slot 9 */
    p+=small(code+p,yop(mode,"nop"));
    p+=small(code+p,yop(mode,"jump"));p+=small(code+p,1); /* slot 10 */
    p+=small(code+p,yop(mode,"nop"));
    p+=small(code+p,yop(mode,"leave"));
    m=method(XXDECOMPILER_FAMILY_YARV,code,p);m.name="Carry";m.mode=mode;m.parameters=object_args2;m.parameter_count=2;m.return_type.kind=XXDECOMPILER_TYPE_OBJECT;return m;
}
static xxdecompiler_method ruby_choice(uint8_t *code)
{
    static const xxdecompiler_parameter args3[]={{{XXDECOMPILER_TYPE_OBJECT,NULL},NULL},{{XXDECOMPILER_TYPE_OBJECT,NULL},NULL},{{XXDECOMPILER_TYPE_OBJECT,NULL},NULL}};
    uint32_t mode=XXBYTE_YARV_MODE(3,2);size_t p=0;xxdecompiler_method m;
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,5); /* condition */
    p+=small(code+p,yop(mode,"branchunless"));p+=small(code+p,4); /* slot 8 */
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,4); /* true value */
    p+=small(code+p,yop(mode,"jump"));p+=small(code+p,2); /* slot 10 */
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,3); /* false value */
    p+=small(code+p,yop(mode,"nop")); /* values merge with stack height one */
    p+=small(code+p,yop(mode,"leave"));
    m=method(XXDECOMPILER_FAMILY_YARV,code,p);m.name="Choice";m.mode=mode;m.parameters=args3;m.parameter_count=3;m.return_type.kind=XXDECOMPILER_TYPE_OBJECT;return m;
}
static bool ruby_sum_resolve(void *context,xxdecompiler_symbol_kind kind,uint32_t index,xxdecompiler_symbol *s)
{
    if(kind==XXDECOMPILER_SYMBOL_FUNCTION){
        static const char *const names[]={">","+","+"};
        if(index>=sizeof(names)/sizeof(names[0]))return false;
        memset(s,0,sizeof(*s));s->name=names[index];s->parameters=one_parameter;s->parameter_count=1;return true;
    }
    return resolve(context,kind,index,s);
}
static xxdecompiler_method ruby_sum(uint8_t *code)
{
    uint32_t mode=XXBYTE_YARV_MODE(3,2);size_t p=0,i;xxdecompiler_method m;
    /* Accumulator remains on the evaluation stack across the loop backedge:
     * sum = 0; while n > 0; sum += n; n += -1; end; sum. */
    p+=small(code+p,yop(mode,"putobject"));p+=small(code+p,2);
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,3); /* slot 2 */
    p+=small(code+p,yop(mode,"putobject"));p+=small(code+p,2);
    p+=small(code+p,yop(mode,"opt_gt"));
    p+=small(code+p,yop(mode,"branchunless"));p+=small(code+p,14); /* slot 24 */
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,3);
    p+=small(code+p,yop(mode,"opt_plus"));
    p+=small(code+p,yop(mode,"getlocal_WC_0"));p+=small(code+p,3);
    p+=small(code+p,yop(mode,"putobject"));p+=small(code+p,4);
    p+=small(code+p,yop(mode,"opt_plus"));
    p+=small(code+p,yop(mode,"setlocal_WC_0"));p+=small(code+p,3);
    p+=small(code+p,yop(mode,"jump"));
    /* A negative SIGNED_VALUE uses the nine-byte IBF small-value form. */
    code[p++]=0;for(i=0;i<8;++i)code[p++]=(uint8_t)((uint64_t)(int64_t)-22 >> ((7-i)*8));
    p+=small(code+p,yop(mode,"leave"));
    m=method(XXDECOMPILER_FAMILY_YARV,code,p);m.name="Sum";m.mode=mode;m.parameters=args2;m.parameter_count=1;m.resolve=ruby_sum_resolve;return m;
}
static void test_all(void)
{
    uint8_t code[256]={0};xxdecompiler_method m;xxbyte_ifps_type type={0};xxbyte_ifps_context context;
    static const uint8_t vb[]={0xf3,7,0,0xf3,5,0,0xa9,0x15};
    static const uint8_t jit[]={41,0,7,0,41,1,5,0,32,2,1,0,76,2,2,0};
    static const uint8_t avm[]={0x24,7,0x24,5,0xc5,0x48};
    static const uint8_t ifps[]={0,0,0xff,0xff,0xff,0x5f,1,0,0,0,0,7,0,0,0,1,0,0,0xff,0xff,0xff,0x5f,1,0,0,0,0,5,0,0,0,9};
    m=method(XXDECOMPILER_FAMILY_VB,vb,sizeof(vb));m.return_type.kind=XXDECOMPILER_TYPE_I2;check(&m,XXDECOMPILER_OK,"CShort(__xdc_s0 + __xdc_s1)");
    m=lua_args(code);check(&m,XXDECOMPILER_OK,"__xdc_r[0] + __xdc_r[1]");
    m=lua54_args(code);check(&m,XXDECOMPILER_OK,"__xdc_r[0] + __xdc_r[1]");
    m=lua_sum(code);check(&m,XXDECOMPILER_OK,"__xdc_pc = 5");
    m=ruby_branch(code);check(&m,XXDECOMPILER_OK,"__xdc_s0 ? 2 : 4");
    m=ruby_stack(code);check(&m,XXDECOMPILER_OK,"__xdc_s2");
    m=ruby_carry(code);check(&m,XXDECOMPILER_OK,"return __xdc_s0");
    m=ruby_choice(code);check(&m,XXDECOMPILER_OK,"return __xdc_s0");
    m=ruby_sum(code);check(&m,XXDECOMPILER_OK,"__xdc_pc = 1");
    m=method(XXDECOMPILER_FAMILY_LUAJIT,jit,sizeof(jit));check(&m,XXDECOMPILER_OK,"__xdc_r[0] + __xdc_r[1]");
    memset(code,0,sizeof(code));u32(code,29);u32(code+4,0);u32(code+8,0);u32(code+12,1);u32(code+16,0);u32(code+28,1);
    m=method(XXDECOMPILER_FAMILY_NSIS,code,56);m.return_type.kind=XXDECOMPILER_TYPE_VOID;check(&m,XXDECOMPILER_OK,"IntOp $0 \"7\" + \"5\"");
    u32(code+16,4);check(&m,XXDECOMPILER_OK," | ");
    memset(&context,0,sizeof(context));type.base_type=XXBYTE_IFPS_BT_S32;context.types=&type;context.type_count=1;
    m=method(XXDECOMPILER_FAMILY_IFPS,ifps,sizeof(ifps));m.decode_context=&context;check(&m,XXDECOMPILER_OK,"__xdc_result := __xdc_result + 5");
    m=ruby_args(code);check(&m,XXDECOMPILER_OK,"__xdc_s0 + __xdc_s1");m.resolve=NULL;check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    m=method(XXDECOMPILER_FAMILY_AVM2,avm,sizeof(avm));check(&m,XXDECOMPILER_OK,"int(int(__xdc_s0) + int(__xdc_s1))");
    {
        static const uint8_t avmargs[]={0xd1,0xd2,0xc5,0x48};m=method(XXDECOMPILER_FAMILY_AVM2,avmargs,sizeof(avmargs));m.parameters=args2;m.parameter_count=2;check(&m,XXDECOMPILER_OK,"__xdc_r1:* = arg0");
    }
    /* Typed AVM2 opcodes and return boundaries require a real type proof. */
    {static const uint8_t b[]={0x26,0x24,5,0xc5,0x48};m=method(XXDECOMPILER_FAMILY_AVM2,b,sizeof(b));check(&m,XXDECOMPILER_UNSUPPORTED,NULL);}
    {static const uint8_t b[]={0x26,0x48};m=method(XXDECOMPILER_FAMILY_AVM2,b,sizeof(b));check(&m,XXDECOMPILER_UNSUPPORTED,NULL);}
    {static const uint8_t b[]={0x26,0x73,0x48};m=method(XXDECOMPILER_FAMILY_AVM2,b,sizeof(b));check(&m,XXDECOMPILER_OK,"int(__xdc_s0)");}
    {static const uint8_t b[]={0xd1,0x11,6,0,0,0x24,7,0x10,2,0,0,0x26,0x02,0x48};m=method(XXDECOMPILER_FAMILY_AVM2,b,sizeof(b));m.parameters=args2;m.parameter_count=1;check(&m,XXDECOMPILER_UNSUPPORTED,NULL);m.return_type.kind=XXDECOMPILER_TYPE_OBJECT;check(&m,XXDECOMPILER_OK,"__xdc_pc = (");}
    /* Decoder-valid instructions with unsupported VM semantics. */
    {static const uint8_t b[]={0x45};m=method(XXDECOMPILER_FAMILY_VB,b,sizeof(b));check(&m,XXDECOMPILER_UNSUPPORTED,NULL);}
    u32(code,luaop(XXBYTE_LUA_MODE(5,3),"GETUPVAL"));m=method(XXDECOMPILER_FAMILY_LUA,code,4);m.mode=XXBYTE_LUA_MODE(5,3);check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    {static const uint8_t b[]={45,0,0,0};m=method(XXDECOMPILER_FAMILY_LUAJIT,b,sizeof(b));check(&m,XXDECOMPILER_UNSUPPORTED,NULL);}
    memset(code,0,28);u32(code,7);m=method(XXDECOMPILER_FAMILY_NSIS,code,28);m.return_type.kind=XXDECOMPILER_TYPE_VOID;check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    {static const uint8_t b[]={5,0,0,0,0};m=method(XXDECOMPILER_FAMILY_IFPS,b,sizeof(b));check(&m,XXDECOMPILER_UNSUPPORTED,NULL);}
    code[0]=(uint8_t)((yop(XXBYTE_YARV_MODE(3,2),"putself")<<1)|1);m=method(XXDECOMPILER_FAMILY_YARV,code,1);m.mode=XXBYTE_YARV_MODE(3,2);check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    {static const uint8_t b[]={0x30};m=method(XXDECOMPILER_FAMILY_AVM2,b,sizeof(b));check(&m,XXDECOMPILER_UNSUPPORTED,NULL);}
    /* Invalid targets are rejected before unsupported-opcode decisions. */
    {static const uint8_t b[]={0x1e,1,0};m=method(XXDECOMPILER_FAMILY_VB,b,sizeof(b));check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);}
    u32(code,luaop(XXBYTE_LUA_MODE(5,3),"JMP")|((131071u+1u)<<14));m=method(XXDECOMPILER_FAMILY_LUA,code,4);m.mode=XXBYTE_LUA_MODE(5,3);check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);
    {static const uint8_t b[]={88,0,1,0x80};m=method(XXDECOMPILER_FAMILY_LUAJIT,b,sizeof(b));check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);}
    memset(code,0,28);u32(code,2);u32(code+4,2);m=method(XXDECOMPILER_FAMILY_NSIS,code,28);m.return_type.kind=XXDECOMPILER_TYPE_VOID;check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);
    {static const uint8_t b[]={6,1,0,0,0};m=method(XXDECOMPILER_FAMILY_IFPS,b,sizeof(b));check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);}
    code[0]=(uint8_t)((yop(XXBYTE_YARV_MODE(3,2),"jump")<<1)|1);code[1]=3;m=method(XXDECOMPILER_FAMILY_YARV,code,2);m.mode=XXBYTE_YARV_MODE(3,2);check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);
    {static const uint8_t b[]={0x10,1,0,0};m=method(XXDECOMPILER_FAMILY_AVM2,b,sizeof(b));check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);}
    {static const uint8_t b[]={0xc5,0x48};m=method(XXDECOMPILER_FAMILY_AVM2,b,sizeof(b));check(&m,XXDECOMPILER_INVALID_IMAGE,NULL);}
    m=lua_args(code);m.flags|=XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;check(&m,XXDECOMPILER_UNSUPPORTED,NULL);
    m.flags&=~XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
    {xxdecompiler_options o={1,0,0};xxdecompiler_result r={0};assert(xxdecompiler_decompile_method(&m,&o,&r)==XXDECOMPILER_LIMIT_REACHED);assert(!r.source);xxdecompiler_result_free(&r);}
    {xxdecompiler_options o={0,0,24};xxdecompiler_result r={0};assert(xxdecompiler_decompile_method(&m,&o,&r)==XXDECOMPILER_LIMIT_REACHED);assert(!r.source);xxdecompiler_result_free(&r);}
}
int main(int argc,char **argv)
{
    test_all();
    if(argc==3){uint8_t code[256];FILE *out=fopen(argv[2],"wb");xxdecompiler_method m;assert(out);
        if(strcmp(argv[1],"--emit-lua")==0){m=lua_args(code);emit(out,&m);m=lua54_args(code);emit(out,&m);m=lua_sum(code);emit(out,&m);fputs("assert(xdc_416464(7, 5) == 12)\nassert(xdc_416464(-9, 4) == -5)\nassert(xdc_4164643534(7, 5) == 12)\nassert(xdc_53756d(10) == 55)\nassert(xdc_53756d(0) == 0)\nassert(xdc_53756d(-1) == 0)\n",out);}
        else if(strcmp(argv[1],"--emit-ruby")==0){
            m=ruby_args(code);emit(out,&m);m=ruby_branch(code);emit(out,&m);
            m=ruby_stack(code);emit(out,&m);m=ruby_carry(code);emit(out,&m);
            m=ruby_choice(code);emit(out,&m);m=ruby_sum(code);emit(out,&m);
            fputs("raise 'sum' unless xdc_416464(7, 5) == 12\nraise 'sum negative' unless xdc_416464(-9, 4) == -5\nraise 'branch true' unless xdc_4272616e6368(true) == 7\nraise 'branch false' unless xdc_4272616e6368(false) == 5\nraise 'branch nil' unless xdc_4272616e6368(nil) == 5\nraise 'branch zero' unless xdc_4272616e6368(0) == 7\n",out);
            fputs("3.times do\n"
                  "  [['a', 'b'], ['prefix', 'suffix'], ['', 'x']].each do |a, b|\n"
                  "    raise 'dup/swap stack' unless xdc_537461636b(a, b) == a + b + a\n"
                  "  end\n"
                  "  [nil, false, 0, true, '', 17].each do |condition|\n"
                  "    [nil, false, 0, true, 'payload'].each do |payload|\n"
                  "      raise 'carry stack' unless xdc_4361727279(payload, condition).equal?(payload)\n"
                  "      [nil, false, 0, 'other'].each do |other|\n"
                  "        expected = condition ? payload : other\n"
                  "        raise 'branch merge' unless xdc_43686f696365(condition, payload, other).equal?(expected)\n"
                  "      end\n"
                  "    end\n"
                  "  end\n"
                  "  [-2, 0, 1, 2, 10, 100].each do |n|\n"
                  "    expected = n > 0 ? n * (n + 1) / 2 : 0\n"
                  "    raise 'loop stack' unless xdc_53756d(n) == expected\n"
                  "  end\n"
                  "end\n",out);
        }
        else if(strcmp(argv[1],"--emit-luajit")==0){
            static const uint8_t add[]={32,2,1,0,76,2,2,0};
            static const uint8_t nv[]={41,0,5,0,28,1,0,0,76,1,2,0};
            m=method(XXDECOMPILER_FAMILY_LUAJIT,add,sizeof(add));m.parameters=args2;m.parameter_count=2;emit(out,&m);
            m=method(XXDECOMPILER_FAMILY_LUAJIT,nv,sizeof(nv));m.name="NV";emit(out,&m);
            {static const uint8_t ge[]={1,0,1,0,88,2,2,0x80,41,2,7,0,76,2,2,0,41,2,5,0,76,2,2,0};
             uint8_t gt[sizeof(ge)];memcpy(gt,ge,sizeof(gt));gt[0]=3;
             m=method(XXDECOMPILER_FAMILY_LUAJIT,ge,sizeof(ge));m.name="GE";m.parameters=args2;m.parameter_count=2;emit(out,&m);
             m.code=gt;m.name="GT";emit(out,&m);}
            fputs("assert(xdc_416464(7, 5) == 12)\nassert(xdc_416464(-9, 4) == -5)\nassert(xdc_4e56() == 2)\nassert(xdc_4745(0/0, 1) == 5)\nassert(xdc_4754(0/0, 1) == 5)\nlocal v = setmetatable({}, {__lt=function() return true end, __le=function() return true end})\nassert(xdc_4745(v,v) == 7)\nassert(xdc_4754(v,v) == 7)\n",out);
        }
        else if(strcmp(argv[1],"--emit-vb")==0){
            static const uint8_t add[]={0xf3,7,0,0xf3,5,0,0xa9,0x15};
            static const uint8_t overflow[]={0xf3,0xff,0x7f,0xf3,1,0,0xa9,0x15};
            fputs("Option Strict On\nModule Generated\n",out);m=method(XXDECOMPILER_FAMILY_VB,add,sizeof(add));m.return_type.kind=XXDECOMPILER_TYPE_I2;emit(out,&m);
            m.code=overflow;m.code_size=sizeof(overflow);m.name="Overflow";emit(out,&m);
            fputs("Sub Main()\n If xdc_416464() <> 12 Then Throw New System.Exception(\"sum\")\n Dim caught As Boolean = False\n Try\n  xdc_4f766572666c6f77()\n Catch ex As System.OverflowException\n  caught = True\n End Try\n If Not caught Then Throw New System.Exception(\"overflow\")\nEnd Sub\nEnd Module\n",out);
        }
        else abort();assert(fclose(out)==0);
    }else assert(argc==1);
    puts("Scripting decompiler tests passed");return 0;
}

