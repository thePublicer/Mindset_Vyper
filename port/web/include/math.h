#pragma once
#define M_PI 3.14159265358979323846
__attribute__((import_module("env"),import_name("sin"))) double sin(double);
__attribute__((import_module("env"),import_name("cos"))) double cos(double);
static inline double fmod(double a,double b){return a-b*__builtin_trunc(a/b);}
