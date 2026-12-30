/* Just enough of a C library for web.c; the functions are in ../libc.h.  Files are never used in the browser, so those do nothing. */
#pragma once
#include <stddef.h>
typedef struct FILE FILE;
#define stderr ((FILE*)0)
static inline int fprintf(FILE*f,const char*s,...){(void)f;(void)s;return 0;}
static inline FILE*fopen(const char*a,const char*b){(void)a;(void)b;return 0;}
static inline int fclose(FILE*f){(void)f;return 0;}
static inline int fputc(int c,FILE*f){(void)f;return c;}
int snprintf(char*,size_t,const char*,...); /* %d %s %x, and %0Nx */
int sscanf(const char*,const char*,...);     /* %d %x */
