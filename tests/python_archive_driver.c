/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler_python.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv)
{
    xxdecompiler_python_archive_limits limits={0};
    xxdecompiler_python_archive *archive;
    xxdecompiler_unit_options options={sizeof(options),1,XXDECOMPILER_UNIT_SOURCE,0,0};
    xxdecompiler_python_presentation presentation={sizeof(presentation),1,0,false};
    xxdecompiler_unit_result result={0};
    xxdecompiler_status status;FILE *f;long size;uint8_t *data;size_t count,index=0;
    if (argc == 2 && !strcmp(argv[1], "--contract")) {
        xxdecompiler_python_member member;
        xxdecompiler_status st;
        uint8_t tiny[16] = {0};
        if (xxdecompiler_python_archive_count(NULL) != 0 ||
            xxdecompiler_python_archive_member(NULL,0,&member) != XXDECOMPILER_INVALID_ARGUMENT ||
            xxdecompiler_python_archive_decompile(NULL,0,NULL,NULL,&result) != XXDECOMPILER_INVALID_ARGUMENT ||
            xxdecompiler_decompile_python_unit(NULL,0,NULL,&presentation,&result) != XXDECOMPILER_INVALID_ARGUMENT ||
            xxdecompiler_open_python_marshal(tiny,sizeof(tiny),65536,&st) || st != XXDECOMPILER_INVALID_ARGUMENT ||
            xxdecompiler_python_walk_directory(".",0,NULL,NULL) != XXDECOMPILER_INVALID_ARGUMENT) return 1;
        limits.struct_size = sizeof(limits); limits.version = 2;
        if (xxdecompiler_python_archive_open_memory(tiny,sizeof(tiny),&limits,&st) || st != XXDECOMPILER_INVALID_ARGUMENT) return 1;
        xxdecompiler_python_archive_close(NULL);
        xxdecompiler_unit_result_free(&result);
        puts("{\"contracts\":7}"); return 0;
    }
    if(argc<3)return 1;
    limits.struct_size=sizeof(limits);limits.version=1;
    if(argc>3)limits.max_members=(size_t)strtoul(argv[3],NULL,10);
    if(argc>4)limits.max_member_bytes=(size_t)strtoul(argv[4],NULL,10);
    if(argc>5)limits.max_total_bytes=(size_t)strtoul(argv[5],NULL,10);
    if(argc>6)index=(size_t)strtoul(argv[6],NULL,10);
    if(argc>7)limits.magic=(uint32_t)strtoul(argv[7],NULL,10);
    if(argc>8)limits.max_milliseconds=(uint32_t)strtoul(argv[8],NULL,10);
    f=fopen(argv[1],"rb");if(!f)return 1;
    if(fseek(f,0,SEEK_END)||(size=ftell(f))<0||size>256*1024*1024||fseek(f,0,SEEK_SET)){fclose(f);return 1;}
    data=(uint8_t *)malloc(size?(size_t)size:1);if(!data){fclose(f);return 1;}
    if(fread(data,1,(size_t)size,f)!=(size_t)size){free(data);fclose(f);return 1;}fclose(f);
    archive=xxdecompiler_python_archive_open_memory(data,(size_t)size,&limits,&status);
    memset(data,0,(size_t)size);free(data); /* opener must own its copy */
    if(!archive){printf("{\"open\":false,\"status\":%u}\n",(unsigned)status);return 1;}
    count=xxdecompiler_python_archive_count(archive);
    if(!strcmp(argv[2],"--index")) {
        printf("{\"open\":true,\"count\":%zu}\n",count);xxdecompiler_python_archive_close(archive);return 0;
    }
    status=xxdecompiler_python_archive_decompile(archive,index,&options,&presentation,&result);
    xxdecompiler_python_archive_close(archive); /* result must survive close */
    printf("{\"open\":true,\"count\":%zu,\"status\":%u,\"complete\":%s,\"structured\":%zu,\"fallback\":%zu,\"failed\":%zu}\n",count,(unsigned)status,result.complete?"true":"false",result.structured_count,result.fallback_count,result.failed_count);
    if(status!=XXDECOMPILER_OK){xxdecompiler_unit_result_free(&result);return 1;}
    f=fopen(argv[2],"wb");if(!f){xxdecompiler_unit_result_free(&result);return 1;}
    bool good=fwrite(result.source,1,result.source_size,f)==result.source_size;
    if(fclose(f))good=false;
    int rc=!good?1:result.complete?0:2;
    xxdecompiler_unit_result_free(&result);return rc;
}
