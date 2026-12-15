#pragma once
__attribute__((import_module("env"),import_name("stop"),noreturn)) void exit(int);
static inline int abs(int a){return a<0?-a:a;}
