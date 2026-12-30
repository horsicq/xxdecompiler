/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <xxdecompiler/xxdecompiler_python.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <errno.h>
#include <sys/stat.h>
#include <dirent.h>
#endif
#define WALK_PATH 4096u
#define WALK_ENTRIES 100000u
#define WALK_BYTES (16u*1024u*1024u)
typedef struct walk_file { char *path, *relative; } walk_file;
typedef struct walk_state { walk_file *files; size_t count, capacity, max, visited, bytes; } walk_state;
static bool walk_pyc(const char *s)
{
    size_t n=strlen(s);
    return n>=4 && s[n-4]=='.' && (s[n-3]=='p'||s[n-3]=='P') && (s[n-2]=='y'||s[n-2]=='Y') && (s[n-1]=='c'||s[n-1]=='C');
}
static xxdecompiler_status walk_add(walk_state *w,const char *path,const char *relative)
{
    size_t a=strlen(path)+1,b=strlen(relative)+1;
    char *copy;
    if(w->count==w->max || a+b>WALK_BYTES-w->bytes)return XXDECOMPILER_LIMIT_REACHED;
    if(w->count==w->capacity) {
        size_t next=w->capacity*2;
        if(next>w->max)next=w->max;
        walk_file *files=(walk_file *)realloc(w->files,next*sizeof(*files));
        if(!files)return XXDECOMPILER_OUT_OF_MEMORY;
        w->files=files;w->capacity=next;
    }
    copy=(char *)malloc(a+b);
    if(!copy)return XXDECOMPILER_OUT_OF_MEMORY;
    memcpy(copy,path,a);memcpy(copy+a,relative,b);
    w->files[w->count].path=copy;w->files[w->count++].relative=copy+a;w->bytes+=a+b;
    return XXDECOMPILER_OK;
}
/* All three paths are assembled only after their lengths are checked. */
static void walk_join(char *out,const char *prefix,const char *name,bool slash)
{
    size_t n=strlen(prefix);
    memcpy(out,prefix,n);
    if(slash)out[n++]='/';
    memcpy(out+n,name,strlen(name)+1);
}
static xxdecompiler_status walk_dir(walk_state *w,const char *root,const char *relative,unsigned depth)
{
    char folder[WALK_PATH],path[WALK_PATH],rel[WALK_PATH];
    xxdecompiler_status status=XXDECOMPILER_OK;
    if(depth>64 || strlen(root)+strlen(relative)+4>=WALK_PATH)return XXDECOMPILER_LIMIT_REACHED;
    walk_join(folder,root,relative,*relative!=0);
#ifdef _WIN32
    wchar_t wide[WALK_PATH];WIN32_FIND_DATAW data;HANDLE handle;DWORD error;
    walk_join(path,folder,"*",true);
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,WALK_PATH))return XXDECOMPILER_IO_ERROR;
    handle=FindFirstFileW(wide,&data);
    if(handle==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND?XXDECOMPILER_OK:XXDECOMPILER_IO_ERROR;
    do {
        char name[WALK_PATH];
        if(!wcscmp(data.cFileName,L".")||!wcscmp(data.cFileName,L".."))continue;
        if(++w->visited>WALK_ENTRIES){status=XXDECOMPILER_LIMIT_REACHED;break;}
        if(data.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)continue;
        if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,data.cFileName,-1,name,sizeof(name),NULL,NULL)){status=XXDECOMPILER_IO_ERROR;break;}
        if(strlen(folder)+strlen(name)+2>=sizeof(path)||strlen(relative)+strlen(name)+2>=sizeof(rel)){status=XXDECOMPILER_LIMIT_REACHED;break;}
        walk_join(path,folder,name,true);walk_join(rel,relative,name,*relative!=0);
        if(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)status=walk_dir(w,root,rel,depth+1);
        else if(walk_pyc(name))status=walk_add(w,path,rel);
        if(status!=XXDECOMPILER_OK)break;
    } while(FindNextFileW(handle,&data));
    error=GetLastError();FindClose(handle);
    if(status==XXDECOMPILER_OK && error!=ERROR_NO_MORE_FILES)status=XXDECOMPILER_IO_ERROR;
#else
    DIR *dir=opendir(folder);struct dirent *entry;
    if(!dir)return XXDECOMPILER_IO_ERROR;
    for(;;) {
        errno=0;entry=readdir(dir);
        if(!entry) { if(errno)status=XXDECOMPILER_IO_ERROR; break; }
        struct stat st;const char *name=entry->d_name;
        if(!strcmp(name,".")||!strcmp(name,".."))continue;
        if(++w->visited>WALK_ENTRIES){status=XXDECOMPILER_LIMIT_REACHED;break;}
        if(strlen(folder)+strlen(name)+2>=sizeof(path)||strlen(relative)+strlen(name)+2>=sizeof(rel)){status=XXDECOMPILER_LIMIT_REACHED;break;}
        walk_join(path,folder,name,true);walk_join(rel,relative,name,*relative!=0);
        if(lstat(path,&st)){status=XXDECOMPILER_IO_ERROR;break;}
        if(S_ISLNK(st.st_mode))continue;
        if(S_ISDIR(st.st_mode))status=walk_dir(w,root,rel,depth+1);
        else if(S_ISREG(st.st_mode)&&walk_pyc(name))status=walk_add(w,path,rel);
        if(status!=XXDECOMPILER_OK)break;
    }
    if(closedir(dir) && status==XXDECOMPILER_OK)status=XXDECOMPILER_IO_ERROR;
#endif
    return status;
}
static int walk_compare(const void *a,const void *b)
{
    return strcmp(((const walk_file *)a)->relative,((const walk_file *)b)->relative);
}
xxdecompiler_status xxdecompiler_python_walk_directory(const char *root,size_t maximum,
    xxdecompiler_python_directory_callback callback,void *context)
{
    return xxdecompiler_python_walk_directory_prefix(root,maximum,callback,context,NULL);
}
xxdecompiler_status xxdecompiler_python_walk_directory_prefix(const char *root,size_t maximum,
    xxdecompiler_python_directory_callback callback,void *context,size_t *omitted)
{
    walk_state w={0};xxdecompiler_status status;
    if(omitted)*omitted=0;
    if(!root||!callback||!maximum||maximum>4096)return XXDECOMPILER_INVALID_ARGUMENT;
#ifdef _WIN32
    wchar_t wide[WALK_PATH];DWORD attributes;
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,root,-1,wide,WALK_PATH))return XXDECOMPILER_INVALID_ARGUMENT;
    attributes=GetFileAttributesW(wide);
    if(attributes==INVALID_FILE_ATTRIBUTES || !(attributes&FILE_ATTRIBUTE_DIRECTORY) || attributes&FILE_ATTRIBUTE_REPARSE_POINT)return XXDECOMPILER_IO_ERROR;
#else
    struct stat st;
    if(lstat(root,&st)||!S_ISDIR(st.st_mode)||S_ISLNK(st.st_mode))return XXDECOMPILER_IO_ERROR;
#endif
    /* The prefix depends on the sorted names, never on filesystem order. */
    w.max=omitted?WALK_ENTRIES:maximum;w.capacity=maximum;
    w.files=(walk_file *)calloc(w.capacity,sizeof(*w.files));
    if(!w.files)return XXDECOMPILER_OUT_OF_MEMORY;
    status=walk_dir(&w,root,"",0);
    if(status==XXDECOMPILER_OK) {
        size_t count=w.count<maximum?w.count:maximum;
        qsort(w.files,w.count,sizeof(*w.files),walk_compare);
        if(omitted)*omitted=w.count-count;
        for(size_t i=0;i<count;++i)callback(w.files[i].path,w.files[i].relative,context);
    }
    for(size_t i=0;i<w.count;++i)free(w.files[i].path);
    free(w.files);return status;
}
