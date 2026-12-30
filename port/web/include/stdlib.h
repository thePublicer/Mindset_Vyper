#pragma once
#include <stddef.h>
__attribute__((import_module("env"),import_name("stop"),noreturn)) void exit(int);
static inline _Noreturn void abort(void){exit(3);}
static inline int abs(int a){return a<0?-a:a;}
void*malloc(size_t);void*realloc(void*,size_t);void free(void*);
long strtol(const char*,char**,int); /* base 10 or 16 */
