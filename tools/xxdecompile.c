/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct cli_symbol {uint32_t index;xxdecompiler_symbol_kind kind;xxdecompiler_symbol value;char *storage;} cli_symbol;
typedef struct cli_pool {cli_symbol symbols[512];size_t count;} cli_pool;
static const char *language_name(xxdecompiler_language language) {
    static const char *const names[]={"default","Java","C#","Python","VB.NET","C","Lua","NSIS","Pascal","Solidity","Ruby","ActionScript"};
    return (unsigned)language<sizeof(names)/sizeof(names[0])?names[language]:"unknown";
}
static void usage(void) {
    puts("xxdecompile - pure C bytecode source decompiler\n"
         "  xxdecompile --families\n"
         "  xxdecompile file.apk|file.dex|assembly.exe|file.class|file.pyc --list\n"
         "  xxdecompile FILE --decompile SELECTOR [--output SOURCE]\n"
         "  xxdecompile RAW --family FAMILY [options]\n"
         "  --syntax default|ilspy (ilspy requires the DOTNET family)\n"
         "           cpu|c|ghidra|pseudo|raw (native families)\n"
         "Raw options: --mode N --name NAME --owner TYPE --return TYPE\n"
         "  --param TYPE (repeat), --local TYPE (repeat), --locals N\n"
         "  --registers N --inputs N --stack N --instance\n"
         "  --constant INDEX:TYPE:VALUE (repeat), --name-ref INDEX:NAME (repeat)\n"
         "  --max-instructions N --max-blocks N --max-output N --output SOURCE\n"
         "Types: void,bool,i1,u1,i2,u2,i4,u4,i8,u8,f4,f8,string,object\n"
         "Constants also accept none; bytecode decoder modes follow xxbyte.\n"
         "Native: --family x86 --mode 16|32|64; --family arm --mode 16|32|64.\n"
         "ARM modes are Thumb, A32, A64 (little endian). Native output uses CPU state.\n"
         "No input code is executed. Unsupported constructs return exit code 1.");
}
static int number(const char *text,uint64_t *out) {
    char *end;unsigned long long value;if(!text||!*text||*text=='-'||*text=='+')return 0;
    errno=0;value=strtoull(text,&end,0);if(errno||*end)return 0;*out=(uint64_t)value;return 1;
}
static int type_parse(const char *text,xxdecompiler_type *type) {
    static const char *const names[]={"void","bool","i1","u1","i2","u2","i4","u4","i8","u8","f4","f8","string","object","array"};size_t i;
    for(i=0;i<sizeof(names)/sizeof(names[0]);++i)if(!strcmp(text,names[i])){type->kind=(xxdecompiler_type_kind)i;type->name=NULL;return 1;}
    return 0;
}
static int syntax_parse(const char *text,xxdecompiler_output_syntax *syntax) {
    static const char *const names[]={"default","cpu","c","ghidra","pseudo","raw","ilspy"};size_t i;
    for(i=0;i<sizeof(names)/sizeof(names[0]);++i)if(!strcmp(text,names[i])){*syntax=(xxdecompiler_output_syntax)i;return 1;}
    if(!strcmp(text,"cpu-state")){*syntax=XXDECOMPILER_SYNTAX_CPU_STATE;return 1;}
    if(!strcmp(text,"pseudo-c")){*syntax=XXDECOMPILER_SYNTAX_PSEUDO_C;return 1;}
    if(!strcmp(text,"raw-pcode")){*syntax=XXDECOMPILER_SYNTAX_RAW_PCODE;return 1;}
    return 0;
}
static bool resolve(void *context,xxdecompiler_symbol_kind kind,uint32_t index,xxdecompiler_symbol *symbol) {
    cli_pool *pool=(cli_pool*)context;size_t i;memset(symbol,0,sizeof(*symbol));
    for(i=0;i<pool->count;++i)if(pool->symbols[i].kind==kind&&pool->symbols[i].index==index){*symbol=pool->symbols[i].value;return true;}
    return false;
}
static int add_symbol(cli_pool *pool,const char *argument,int is_name) {
    cli_symbol *entry;size_t size=strlen(argument);char *first,*second,*end;uint64_t index;
    if(pool->count==512||size>65536)return 0;
    entry=pool->symbols+pool->count;memset(entry,0,sizeof(*entry));
    entry->storage=(char*)malloc(size+1);if(!entry->storage)return 0;memcpy(entry->storage,argument,size+1);
    first=strchr(entry->storage,':');if(!first)goto bad;*first++=0;
    if(!number(entry->storage,&index)||index>UINT32_MAX)goto bad;entry->index=(uint32_t)index;
    if(is_name){entry->kind=XXDECOMPILER_SYMBOL_NAME;entry->value.name=first;entry->value.text=first;entry->value.text_size=strlen(first);}
    else {
        entry->kind=XXDECOMPILER_SYMBOL_CONSTANT;second=strchr(first,':');if(!second)goto bad;*second++=0;
        if(!strcmp(first,"none")){entry->value.type.kind=XXDECOMPILER_TYPE_OBJECT;}
        else if(!type_parse(first,&entry->value.type))goto bad;
        else if(entry->value.type.kind==XXDECOMPILER_TYPE_STRING){entry->value.text=second;entry->value.text_size=strlen(second);}
        else if(entry->value.type.kind==XXDECOMPILER_TYPE_F4||entry->value.type.kind==XXDECOMPILER_TYPE_F8) {
            double v;errno=0;v=strtod(second,&end);if(errno||!*second||*end)goto bad;
            if(entry->value.type.kind==XXDECOMPILER_TYPE_F4){float f=(float)v;uint32_t bits;memcpy(&bits,&f,4);entry->value.value_bits=bits;}
            else memcpy(&entry->value.value_bits,&v,8);
        } else {errno=0;entry->value.value_bits=(uint64_t)strtoull(second,&end,0);if(errno||!*second||*end)goto bad;}
    }
    ++pool->count;return 1;
bad:free(entry->storage);entry->storage=NULL;return 0;
}
static uint8_t *read_raw(const char *path,size_t *size) {
    FILE *file=fopen(path,"rb");long length;uint8_t *bytes;if(!file)return NULL;
    if(fseek(file,0,SEEK_END)||(length=ftell(file))<=0||length>16*1024*1024||fseek(file,0,SEEK_SET)){fclose(file);return NULL;}
    bytes=(uint8_t*)malloc((size_t)length);if(!bytes){fclose(file);return NULL;}
    if(fread(bytes,1,(size_t)length,file)!=(size_t)length){free(bytes);fclose(file);return NULL;}
    fclose(file);*size=(size_t)length;return bytes;
}
int main(int argc,char **argv) {
    const char *path=NULL,*selector="#0",*output_path=NULL;xxdecompiler_method method={0};
    xxdecompiler_options options={0};xxdecompiler_result result={0};xxdecompiler_status status;
    xxdecompiler_parameter parameters[1024];xxdecompiler_type *locals;cli_pool pool={0};
    xxdecompiler_program *program=NULL;uint8_t *bytes=NULL;size_t i,index;int list=0,exit_code=2;
    locals=(xxdecompiler_type*)calloc(65536,sizeof(*locals));if(!locals){fputs("Out of memory\n",stderr);return 1;}
    method.name="decompiled";method.owner="Decompiled";method.max_stack=1024;
    method.flags=XXDECOMPILER_METHOD_STATIC|XXDECOMPILER_METHOD_INIT_LOCALS;
    for(i=1;i<(size_t)argc;++i) {
        const char *arg=argv[i],*value;uint64_t n;
        if(!strcmp(arg,"--help")||!strcmp(arg,"-h")){usage();exit_code=0;goto done;}
        if(!strcmp(arg,"--version")){puts(xxdecompiler_version());exit_code=0;goto done;}
        if(!strcmp(arg,"--families")) {
            for(index=1;index<=XXDECOMPILER_FAMILY_MCS51;++index) {
                const xxdecompiler_family family=(xxdecompiler_family)index;
                const xxdecompiler_language language=xxdecompiler_family_language(family);
                /* Gaps in the family IDs may still have names in xxbyte. */
                if(language==XXDECOMPILER_LANGUAGE_DEFAULT)continue;
                printf("%s -> %s%s\n",xxdecompiler_family_name(family),language_name(language),xxdecompiler_family_enabled(family)?"":" (disabled)");
            }
            exit_code=0;goto done;
        }
        if(!strcmp(arg,"--list")){list=1;continue;}
        if(!strcmp(arg,"--instance")){method.flags&=~XXDECOMPILER_METHOD_STATIC;continue;}
        if(*arg!='-'){if(path){fputs("Extra input path\n",stderr);goto done;}path=arg;continue;}
        if(++i==(size_t)argc){fprintf(stderr,"Missing value: %s\n",arg);goto done;}value=argv[i];
        if(!strcmp(arg,"--family")){method.family=xxdecompiler_family_from_name(value);if(!method.family){fputs("Unknown bytecode family\n",stderr);exit_code=1;goto done;}}
        else if(!strcmp(arg,"--decompile"))selector=value;
        else if(!strcmp(arg,"--syntax")){if(!syntax_parse(value,&options.syntax))goto bad_value;}
        else if(!strcmp(arg,"--output"))output_path=value;
        else if(!strcmp(arg,"--name"))method.name=value;
        else if(!strcmp(arg,"--owner"))method.owner=value;
        else if(!strcmp(arg,"--return")){if(!type_parse(value,&method.return_type))goto bad_value;}
        else if(!strcmp(arg,"--param")){if(method.parameter_count==1024||!type_parse(value,&parameters[method.parameter_count].type))goto bad_value;parameters[method.parameter_count++].name=NULL;}
        else if(!strcmp(arg,"--local")){if(method.local_count==65536||!type_parse(value,locals+method.local_count))goto bad_value;++method.local_count;}
        else if(!strcmp(arg,"--constant")){if(!add_symbol(&pool,value,0))goto bad_value;}
        else if(!strcmp(arg,"--name-ref")){if(!add_symbol(&pool,value,1))goto bad_value;}
        else {
            if(!number(value,&n)||n>SIZE_MAX)goto bad_value;
            if(!strcmp(arg,"--mode")){if(n>UINT32_MAX)goto bad_value;method.mode=(uint32_t)n;}
            else if(!strcmp(arg,"--registers")){if(n>UINT16_MAX)goto bad_value;method.registers_size=(uint16_t)n;}
            else if(!strcmp(arg,"--inputs")){if(n>UINT16_MAX)goto bad_value;method.ins_size=(uint16_t)n;}
            else if(!strcmp(arg,"--stack")){if(n>UINT16_MAX)goto bad_value;method.max_stack=(uint16_t)n;}
            else if(!strcmp(arg,"--locals")){if(n>65536)goto bad_value;while(method.local_count<(size_t)n){locals[method.local_count].kind=XXDECOMPILER_TYPE_OBJECT;locals[method.local_count++].name=NULL;}}
            else if(!strcmp(arg,"--max-instructions"))options.max_instructions=(size_t)n;
            else if(!strcmp(arg,"--max-blocks"))options.max_blocks=(size_t)n;
            else if(!strcmp(arg,"--max-output"))options.max_output_bytes=(size_t)n;
            else {fprintf(stderr,"Unknown option: %s\n",arg);goto done;}
        }
        continue;
bad_value:fprintf(stderr,"Invalid value for %s\n",arg);goto done;
    }
    if(!path){usage();goto done;}
    exit_code=1;
    if(method.family) {
        if(list){fputs("Raw input has no file-level method inventory\n",stderr);goto done;}
        bytes=read_raw(path,&method.code_size);if(!bytes){fputs("Cannot read bounded raw input\n",stderr);goto done;}
        method.code=bytes;method.parameters=parameters;method.locals=locals;method.resolve=resolve;method.resolve_context=&pool;
        status=xxdecompiler_decompile_method(&method,&options,&result);
    } else {
        program=xxdecompiler_open_file(path,&status);if(!program){fprintf(stderr,"Load failed: %s\n",xxdecompiler_status_string(status));goto done;}
        if(list){for(index=0;index<xxdecompiler_method_count(program);++index){const xxdecompiler_method *m=xxdecompiler_method_at(program,index);printf("#%zu %s [%zu bytes%s]\n",index,m->selector?m->selector:m->name,m->code_size,m->flags&XXDECOMPILER_METHOD_UNSUPPORTED?", unsupported metadata":"");}exit_code=0;goto done;}
        index=xxdecompiler_find_method(program,selector);if(index==SIZE_MAX){fprintf(stderr,"Method not found: %s\n",selector);goto done;}
        status=xxdecompiler_decompile(program,index,&options,&result);
    }
    if(status!=XXDECOMPILER_OK){fprintf(stderr,"%s at byte +0x%x: %s\n",xxdecompiler_status_string(status),(unsigned)result.byte_offset,result.diagnostic);goto done;}
    {
        FILE *out=output_path?fopen(output_path,"wb"):stdout;int failed;
        if(!out){fputs("Cannot open source output\n",stderr);goto done;}
        failed=fwrite(result.source,1,result.source_size,out)!=result.source_size;
        if(output_path){if(fclose(out))failed=1;}else if(fflush(out))failed=1;
        if(failed){fputs("Cannot write source output\n",stderr);goto done;}
    }
    exit_code=0;
done:
    for(i=0;i<pool.count;++i)free(pool.symbols[i].storage);
    free(locals);free(bytes);xxdecompiler_close(program);xxdecompiler_result_free(&result);return exit_code;
}
