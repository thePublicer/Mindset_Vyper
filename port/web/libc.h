/* The few C library functions the browser version needs. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void*memcpy(void*d,const void*s,size_t n){char*a=d;const char*b=s;while(n--){*a++=*b++;__asm__("");}return d;}
void*memmove(void*d,const void*s,size_t n){char*a=d;const char*b=s;if(a<b)while(n--){*a++=*b++;__asm__("");}else while(n--){a[n]=b[n];__asm__("");}return d;}
void*memset(void*d,int c,size_t n){char*a=d;while(n--){*a++=c;__asm__("");}return d;}
int memcmp(const void*x,const void*y,size_t n){const unsigned char*a=x,*b=y;for(;n--;a++,b++)if(*a!=*b)return *a-*b;return 0;}
size_t strlen(const char*s){size_t n=0;while(s[n]){n++;__asm__("");}return n;}
int strncmp(const char*a,const char*b,size_t n){for(;n--;a++,b++)if(*a!=*b||!*a)return (unsigned char)*a-(unsigned char)*b;return 0;}
int strcmp(const char*a,const char*b){return strncmp(a,b,(size_t)-1);}
char*strchr(const char*s,int c){for(;*s;s++)if(*s==(char)c)return (char*)s;return c?0:(char*)s;}

/* Memory in blocks of 2^k bytes; a freed block waits in a list for the next request of its size. */
extern char __heap_base; static size_t heap; static void*spare[32];
typedef struct{size_t k,pad;}Head; /* 8 bytes, so what follows is aligned */
void*malloc(size_t n){size_t k=5;if(n>1u<<30)return 0;while(((size_t)1<<k)<n+sizeof(Head))k++;Head*h=spare[k];
  if(h)spare[k]=*(void**)(h+1);
  else{if(!heap)heap=((size_t)&__heap_base+15)&~(size_t)15;size_t end=heap+((size_t)1<<k),have=__builtin_wasm_memory_size(0)<<16;
    if(end<heap||(end>have&&__builtin_wasm_memory_grow(0,(end-have+65535)>>16)==(size_t)-1))return 0;h=(Head*)heap;heap=end;h->k=k;}
  return h+1;}
void free(void*p){if(!p)return;Head*h=(Head*)p-1;*(void**)p=spare[h->k];spare[h->k]=h;}
void*realloc(void*p,size_t n){if(!p)return malloc(n);size_t have=((size_t)1<<((Head*)p-1)->k)-sizeof(Head);if(n<=have)return p;void*q=malloc(n);if(q){memcpy(q,p,have);free(p);}return q;}

/* a number that does not fit becomes the largest there is */
static unsigned number(const char*s,char**e,unsigned base,unsigned most){unsigned v=0;int any=0;for(;;s++){unsigned c=*s,x=c-'0'<10?c-'0':(c|32)-'a'<6?(c|32)-'a'+10:99;
    if(x>=base)break;any=1;v=v>(most-x)/base?most:v*base+x;}if(e&&any)*e=(char*)s;return v;}
long strtol(const char*s,char**e,int base){if(e)*e=(char*)s;while(*s==' '||*s=='\t')s++;int m=*s=='-';if(m||*s=='+')s++;unsigned v=number(s,e,base,0x7fffffff);return m?-(long)v:(long)v;}
int sscanf(const char*s,const char*f,...){va_list a;va_start(a,f);int n=0;
  while(*f){if(*f=='%'){char*e;f++;if(*f=='d'){int v=strtol(s,&e,10);if(e==s)break;*va_arg(a,int*)=v;}
      else{while(*s==' ')s++;e=(char*)s;unsigned v=number(s,&e,16,0xffffffffu);if(e==s)break;*va_arg(a,unsigned*)=v;}n++;s=e;f++;}
    else if(*f==' '){while(*s==' '||*s=='\t')s++;f++;}else if(*f++!=*s++)break;}
  va_end(a);return n;}
int snprintf(char*d,size_t size,const char*f,...){va_list a;va_start(a,f);size_t n=0;
#define OUT(c) do{if(n+1<size)d[n]=(c);n++;}while(0)
  while(*f){if(*f!='%'){OUT(*f);f++;continue;}f++;int w=0;while(*f>='0'&&*f<='9')w=w*10+*f++-'0';
    if(*f=='s'){const char*s=va_arg(a,const char*);while(*s){OUT(*s);s++;}}
    else{unsigned v=va_arg(a,unsigned),base=*f=='x'?16:10;char t[12];int k=0;if(*f=='d'&&(int)v<0){OUT('-');v=0u-v;}do t[k++]="0123456789abcdef"[v%base];while(v/=base);while(w-->k)OUT('0');while(k)OUT(t[--k]);}
    f++;}
#undef OUT
  if(size)d[n<size?n:size-1]=0;va_end(a);return n;}
