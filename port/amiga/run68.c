/* Runs the Amiga program on this computer beside the recording of the original, and stops at the first difference.
 *   cc -O2 -o run68 port/amiga/run68.c -lm && run68 program.bin symbols ref.bin [picture-to-trace]
 * SOUNDS=1: plays the game's 23 sounds one after another instead of comparing pictures.  WAV=dir: keeps what is heard, amiga.wav and model.wav.
 * TITLE=title_ref.bin: compares the title's two pictures and its music instead, then presses fire and flies.
 * PRESS=1 or 2 with it: only ends the title with fire or the mouse button, and says what comes next.
 * JOURNEY=journey.bin: compares a whole game (gate, tunnel, next sector, new game, crash) instead.  GO=n goes on past n differences, SAY=1 tells more.
 * PAD=1: tries every button of a CD32 pad, and then a stick, instead.
 * NTSC=1: with any of these, an NTSC Amiga.
 * FLY=n: afterwards flies freely for n fields.
 * symbols: output of m68k-elf-nm.  This knows the 68000 instructions and the blitter modes the program uses, not a whole Amiga. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int8_t s8;typedef int16_t s16;typedef int32_t s32;
#define C CHIP
#include "../csp.h"
#undef C
#define LOAD 0x20000
#define LOW 0xa280
#define HIGH 0x1ed00
static u8 M[0x80000];static u32 D[8],A[8],PC,opc;static int X,N,Z,V,C;static u16 K[0x100];static long count,blits,blit_words;
static struct{u32 a;char n[40];}sym[6000];static int nsym;static long hot[6000];static int trace;static u32 gm;
static struct{u32 a;char n[40];}var[4000];static int nvar;
static const char*name(u32 a){static char b[60];int k=-1;for(int i=0;i<nvar;i++)if(var[i].a<=a&&(k<0||var[i].a>=var[k].a))k=i;if(k<0)return "start+";snprintf(b,60,"%s+%x",var[k].n,a-var[k].a);return b;}
/* What the program keeps in its own way: lists of boxes, the scanner's picture, and words the game only uses for a moment. */
static int own(u32 a){static const char*w[]={"scope_bitmap","rect_list","layer_rects","ground_line_rects","sky_ground_rects","temp","save_cx","save_bx","loop_ofs","save_si","save_di",0};
  static u8 m[0x10000],ready;if(!ready){ready=1;for(u32 x=0;x<0x10000;x+=2){const char*n=name(x);for(int i=0;w[i];i++){int l=strlen(w[i]);if(!strncmp(n,w[i],l)&&n[l]=='+')m[x]=1;}}}return a<0x10000&&m[a];}
static const char*where(u32 a){static char b[80];int k=-1;for(int i=0;i<nsym;i++)if(sym[i].a<=a&&(k<0||sym[i].a>=sym[k].a))k=i;if(k<0)return "?";snprintf(b,80,"%s+%x",sym[k].n,a-sym[k].a);return b;}
static int symi(u32 a){static int*m;if(!m){m=calloc(0x80000,sizeof(int));int k=0;for(u32 x=0;x<0x80000;x++){for(int i=0;i<nsym;i++)if(sym[i].a==x)k=i;m[x]=k;}}return m[a&0x7ffff];}
static u32 S(const char*n){for(int i=0;i<nsym;i++)if(!strcmp(sym[i].n,n))return sym[i].a;printf("no symbol %s\n",n);exit(1);}
static void stop(const char*m){printf("%s at %06x (%s), opcode %04x\n",m,opc,where(opc),M[opc&0x7ffff]<<8|M[(opc+1)&0x7ffff]);for(int i=0;i<8;i++)printf("d%d %08x  a%d %08x\n",i,D[i],i,A[i]);exit(3);}
/* ---- the blitter: at once ---- */
static u16 mw(u32 a){a&=0x7fffe;return M[a]<<8|M[a+1];}
static void blit(u16 size){int h=size>>6?size>>6:1024,w=size&63?size&63:64;u16 c0=K[0x40/2],c1=K[0x42/2];
  u32 p[4];for(int i=0;i<4;i++)p[i]=K[(0x48+4*i)/2]<<16|K[(0x4a+4*i)/2];/* C B A D */
  s16 mod[4]={K[0x60/2],K[0x62/2],K[0x64/2],K[0x66/2]};if(c1&0xfff)stop("blitter mode");
  int sa=c0>>12,sb=c1>>12;blits++;blit_words+=(long)w*h;
  u16 pa=0,pb=0; /* what is shifted out goes on into the next line */
  for(int y=0;y<h;y++){for(int x=0;x<w;x++){u16 a=K[0x74/2],b,c=K[0x70/2];
      if(c0&0x800){a=mw(p[2]);p[2]+=2;}if(x==0)a&=K[0x44/2];if(x==w-1)a&=K[0x46/2];
      u16 as=((u32)(pa<<16|a)>>sa);pa=a;
      if(c0&0x400){b=mw(p[1]);p[1]+=2;u16 t=b;b=((u32)(pb<<16|b)>>sb);pb=t;}else{b=K[0x72/2];b=(b>>sb)|(sb?b<<(16-sb):0);}
      if(c0&0x200){c=mw(p[0]);p[0]+=2;}
      u16 r=0;for(int m=0;m<8;m++)if(c0>>m&1)r|=(m&4?as:~as)&(m&2?b:~b)&(m&1?c:~c);
      if(c0&0x100){u32 q=p[3]&0x7fffe;static u32 low;if(!low)low=S("bss");if(q<low)stop("blit over the program");M[q]=r>>8;M[q+1]=r;p[3]+=2;}}
    for(int i=0;i<4;i++)if(c0&(i==0?0x200:i==1?0x400:i==2?0x800:0x100))p[i]+=mod[i];}
  if(c0&0x800)K[0x74/2]=mw(p[2]-mod[2]-2);
  for(int i=0;i<4;i++){K[(0x48+4*i)/2]=p[i]>>16;K[(0x4a+4*i)/2]=p[i];}}
static u32 timer=0xffffff;static int intena,dmacon,joy,button,key;static long hum_at;
/* What is in port 2: a stick (0) or a CD32 pad (1).  held: bit 6 blue or second button, 5 red or fire, then yellow, green, right shoulder,
 * left shoulder, play.  Pin 5 low makes the pad's register shift: its first bit is out at once, the next at each rising edge of the fire line. */
static int pad,held,bits=0x1ff,potgo=0xff00,pra,ddr;
static int pin5(void){return !(potgo&0x2000)||potgo&0x1000;}
static void pad_load(void){if(pin5())bits=(~held&0x7f)<<2|2;}
static int fire_line(void){return ddr&128?pra>>7&1:!(held&32);}
static int pin9(void){pad_load();return pad?bits>>8&1:!(held&64);}
static void pad_wire(u32 a,u32 v){int was=fire_line();pad_load();if(a==0xbfe001)pra=v;else if(a==0xbfe201)ddr=v;else potgo=v;if(!pin5()&&!was&&fire_line())bits=bits<<1&0x1ff;}
/* NTSC=1: 60 fields a second instead of 50, and a slightly faster clock */
static long FIELD=13000;static double CLOCK=3546895;
static u32 rd(u32 a,int n){a&=0xffffff;if(n>1&&a&1)stop("odd address");if(a+n<=0x80000){u32 v=0;for(int i=0;i<n;i++)v=v<<8|M[a+i];return v;}
  if(a>=0xdff000&&a<0xdff200){a&=0x1ff;if(a==2)return 0;if(a==4&&n==4){int y=count%FIELD*(FIELD<13000?262:312)/FIELD;return (y&0x1ff)<<8;}if(a==0x16)return n==2?pin9()<<14:pin9()<<6;if(a==0xc)return joy;if(a==0x1e)return 0x20;if(a==0x1f)return 0x20;return 0;}
  if(a==0xbfe201)return ddr;if(a==0xbfe001&&(held||ddr&128))return 0x7f|fire_line()<<7;
  if(a>=0xbfd000&&a<0xbfe002){if(a==0xbfd600)return timer>>16&255;if(a==0xbfd500)return timer>>8&255;if(a==0xbfd400)return timer&255;return a==0xbfe001&&button?button==2?0xbf:0x7f:0xff;}
  if(a==0xbfed01)return key?8:0;if(a==0xbfec01){int k=key;key=0;return k;}if(a==0xbfee01)return 0;
  stop("read outside");return 0;}
static void wr(u32 a,u32 v,int n){a&=0xffffff;if(n>1&&a&1)stop("odd address");if(a+n<=0x80000){if(a<LOAD&&a>=0x100&&(a<0x1000||a+n>LOAD))stop("write below the program");
    if(trace>1&&a>=gm&&a<gm+HIGH-LOW)printf("w%d %05x %0*x  %s\n",n,(n==1?(a^1):a)-gm+LOW,2*n,v&(n==4?~0u:(1u<<8*n)-1),where(opc));
    for(int i=0;i<n;i++)M[a+i]=v>>8*(n-1-i);return;}
  if(a>=0xdff000&&a<0xdff200){a&=0x1fe;if(n==1)stop("byte to a chip");if(n==4){wr(0xdff000+a,v>>16,2);wr(0xdff002+a,v&0xffff,2);return;}
    K[a/2]=v;if(a==0x34)pad_wire(a,v);if(a==0x58)blit(v);if(a==0x96){int o=dmacon;dmacon=v&0x8000?dmacon|v:dmacon&~v;if(dmacon&~o&4)hum_at=0;}if(a==0x9a)intena=v&0x8000?intena|v:intena&~v;return;}
  if(a==0xbfe001||a==0xbfe201){pad_wire(a,v);return;}if(a>=0xbfd000&&a<0xbfe202||a==0xbfee01)return;stop("write outside");}
/* ---- interrupts: a field is about 13,000 instructions, and a sound buffer takes about as long ----
 * The same register settings go to the sound model of the other versions; both sounds are kept, side by side. */
static int level=7,asked;static long next3=13000,next4=6000,tick;static u32 aud;static FILE*wav[2];static long wn[2];static float*pcm[2];static long np[2];
static void put(int k,double v){if(np[k]<3000000)pcm[k][np[k]++]=v;int q=v*32767;q=q>32767?32767:q<-32768?-32768:q;fputc(q&255,wav[k]);fputc(q>>8&255,wav[k]);wn[k]+=2;}
static void head(FILE*f,int rate,long n){u32 h[11]={0x46464952,36+n,0x45564157,0x20746d66,16,0x10001,rate,2*rate,0x100002,0x61746164,n};fseek(f,0,0);fwrite(h,4,11,f);}
static void fft(double*a,double*b,int n){for(int i=1,j=0;i<n;i++){int k=n>>1;for(;j&k;k>>=1)j^=k;j^=k;if(i<j){double t=a[i];a[i]=a[j];a[j]=t;t=b[i];b[i]=b[j];b[j]=t;}}
  for(int l=2;l<=n;l*=2)for(int k=0;k<l/2;k++){double w=-2*M_PI*k/l,c=cos(w),s=sin(w);for(int i=k;i<n;i+=l){double x=a[i+l/2]*c-b[i+l/2]*s,y=a[i+l/2]*s+b[i+l/2]*c;a[i+l/2]=a[i]-x;b[i+l/2]=b[i]-y;a[i]+=x;b[i]+=y;}}}
static const double EDGE[6]={40,250,700,1500,2500,3500};
static double hear(int k,double t,double*e){double F=k?48000:CLOCK/K[0xa6/2];int n=k?8192:1024;static double a[8192],b[8192];double w=n/F,best=0,at=0;long o=(t-w/2)*F;
  for(int i=0;i<n;i++){long q=o+i;a[i]=q>=0&&q<np[k]?pcm[k][q]*(1-cos(2*M_PI*i/n)):0;b[i]=0;}fft(a,b,n);
  for(int i=2;i<n/2;i++){double f=i*F/n,p=(a[i]*a[i]+b[i]*b[i])/n/n;for(int j=0;j<5;j++)if(f>=EDGE[j]&&f<EDGE[j+1])e[j]+=p;if(p>best&&f<3500)best=p,at=f;}return at;}
/* loudness in each band, model and Amiga, from one time to another; the model has the original's output filter, the Amiga's is in the machine */
static void compare(const char*name,double from,double to){double T[2][5]={{0}},s[2]={0},p[2]={0};int n=0,same=0;for(double t=from;t<to;t+=.05,n++){double q[2];for(int k=0;k<2;k++)q[k]=hear(k,t,T[k]);if(fabs(q[0]-q[1])<=.06*q[1]+16)same++;}
  for(int k=0;k<2;k++)for(int j=0;j<5;j++)s[k]+=T[k][j];
  printf("%-10s level %5.1f dB, Amiga %+5.1f; bands",name,10*log10(s[1]/n+1e-12),10*log10((s[0]+1e-9)/(s[1]+1e-9)));for(int j=0;j<5;j++)printf(" %+5.1f",10*log10((T[0][j]+1e-7)/(T[1][j]+1e-7)));printf("; same pitch %d of %d\n",same,n);}
/* ---- the 68000 ---- */
static u16 f16(void){u16 v=rd(PC,2);PC+=2;return v;}static u32 f32(void){u32 v=f16();return v<<16|f16();}
static u32 mask(int n){return n==4?~0u:n==2?0xffff:0xff;}static u32 msb(int n){return n==4?0x80000000u:n==2?0x8000:0x80;}
static u32 sx(u32 v,int n){return n==4?v:n==2?(u32)(s16)v:(u32)(s8)v;}
static int em,er;static u32 eaA;static int isreg;
static u32 idx(u32 base){u16 w=f16();u32 r=w&0x8000?A[w>>12&7]:D[w>>12&7];if(!(w&0x800))r=(s16)r;return base+r+(s8)w;}
static void ea(int m,int r,int n){em=m;er=r;isreg=0;switch(m){case 0:case 1:isreg=1;return;case 2:eaA=A[r];return;case 3:eaA=A[r];A[r]+=n==1&&r==7?2:n;return;
  case 4:A[r]-=n==1&&r==7?2:n;eaA=A[r];return;case 5:eaA=A[r]+(s16)f16();return;case 6:eaA=idx(A[r]);return;
  case 7:switch(r){case 0:eaA=(s16)f16();return;case 1:eaA=f32();return;case 2:eaA=PC;eaA+=(s16)f16();return;case 3:{u32 p=PC;eaA=idx(p);return;}case 4:eaA=PC;PC+=n==4?4:2;if(n==1)eaA++;return;}}stop("address mode");}
static u32 ge(int n){return isreg?(em?A[er]:D[er])&mask(n):rd(eaA,n);}
static void pe(u32 v,int n){if(isreg){if(em)A[er]=sx(v,n);else D[er]=(D[er]&~mask(n))|(v&mask(n));}else wr(eaA,v&mask(n),n);}
static void nz(u32 v,int n){v&=mask(n);Z=!v;N=!!(v&msb(n));V=C=0;}
static u32 add(u32 a,u32 b,int c,int n){unsigned long long r=(unsigned long long)(a&mask(n))+(b&mask(n))+c;u32 q=r&mask(n);C=X=r>mask(n);V=!!((a^q)&(b^q)&msb(n));N=!!(q&msb(n));Z=!q;return q;}
static u32 sub(u32 a,u32 b,int c,int n,int cmp){a&=mask(n);b&=mask(n);u32 q=(a-b-c)&mask(n);C=(unsigned long long)b+c>a;if(!cmp)X=C;V=!!((a^b)&(a^q)&msb(n));N=!!(q&msb(n));Z=!q;return q;}
static int cc(int c){int r;switch(c>>1){case 0:r=1;break;case 1:r=!C&&!Z;break;case 2:r=!C;break;case 3:r=!Z;break;case 4:r=!V;break;case 5:r=!N;break;case 6:r=N==V;break;default:r=!Z&&N==V;}return r^(c&1);}
static u32 shift(int t,int left,u32 v,int k,int n){u32 m=mask(n),h=msb(n);v&=m;V=0;if(t!=3)C=0;else C=0;if(t==2)C=X;
  while(k--){int c;u32 o=v;if(left){c=!!(v&h);v=v<<1&m;if(t==2)v|=X;if(t==3)v|=c;if(t==0&&(o^v)&h)V=1;}else{c=v&1;v>>=1;if(t==0&&o&h)v|=h;if(t==2&&X)v|=h;if(t==3&&c)v|=h;}
    C=c;if(t!=3)X=c;}
  N=!!(v&h);Z=!v;return v;}
static void trapz(void){u16 sr=0x2000|level<<8|X<<4|N<<3|Z<<2|V<<1|C;A[7]-=4;wr(A[7],PC,4);A[7]-=2;wr(A[7],sr,2);PC=rd(0x14,4);}
static void setsr(u16 v){level=v>>8&7;X=v>>4&1;N=v>>3&1;Z=v>>2&1;V=v>>1&1;C=v&1;}
static u16 sr(void){return 0x2000|level<<8|X<<4|N<<3|Z<<2|V<<1|C;}
static void step(void){opc=PC;u16 o=f16();int r=o&7,m=o>>3&7,R=o>>9&7,z=o>>6&3,n=1<<z;u32 a,b;count++;hot[symi(opc)]++;
  switch(o>>12){
  case 0:if(o&0x100||(o>>8)==8){int bit;if(o&0x100){if(m==1)stop("movep");bit=D[R];}else bit=f16();int l=m==0;ea(m,r,l?4:1);bit&=l?31:7;a=ge(l?4:1);Z=!(a>>bit&1);if(z==1)a^=1u<<bit;if(z==2)a&=~(1u<<bit);if(z==3)a|=1u<<bit;if(z)pe(a,l?4:1);return;}
    if(z==3)stop("unknown");b=n==4?f32():f16();if((o&0x3f)==0x3c){u16 s=sr();if(n!=1)stop("sr");s=R==1?s&(b|0xff00):R==0?s|b:s^b;setsr(s);return;}
    ea(m,r,n);a=ge(n);switch(R){case 0:a|=b;nz(a,n);pe(a,n);return;case 1:a&=b;nz(a,n);pe(a,n);return;case 2:pe(sub(a,b,0,n,0),n);return;case 3:pe(add(a,b,0,n),n);return;case 5:a^=b;nz(a,n);pe(a,n);return;case 6:sub(a,b,0,n,1);return;}stop("unknown");
  case 1:case 2:case 3:n=o>>12==1?1:o>>12==3?2:4;ea(m,r,n);a=ge(n);{int M2=o>>6&7;if(M2==1){A[R]=sx(a,n);return;}ea(M2,R,n);pe(a,n);nz(a,n);}return;
  case 4:if((o&0x1c0)==0x1c0){ea(m,r,4);A[R]=eaA;if(isreg)stop("lea");return;}
    switch(o){case 0x4e71:return;case 0x4e75:PC=rd(A[7],4);A[7]+=4;return;case 0x4e73:setsr(rd(A[7],2));PC=rd(A[7]+2,4);A[7]+=6;return;}
    if((o&0xfff8)==0x4840){D[r]=D[r]<<16|D[r]>>16;nz(D[r],4);return;}
    if((o&0xfff8)==0x4880){D[r]=(D[r]&0xffff0000)|((u16)(s8)D[r]);nz(D[r],2);return;}if((o&0xfff8)==0x48c0){D[r]=(s16)D[r];nz(D[r],4);return;}
    if((o&0xffc0)==0x4e80||(o&0xffc0)==0x4ec0){ea(m,r,4);if(!(o&0x40)){A[7]-=4;wr(A[7],PC,4);}PC=eaA;return;}
    if((o&0xffc0)==0x40c0){ea(m,r,2);pe(sr(),2);return;}if((o&0xffc0)==0x44c0){ea(m,r,2);setsr((ge(2)&255)|sr()&0xff00);return;}if((o&0xffc0)==0x46c0){ea(m,r,2);setsr(ge(2));return;}
    if((o&0xfb80)==0x4880){u16 l=f16();n=o&0x40?4:2;int load=o&0x400;if(m==4){u32 p=A[r];for(int i=0;i<16;i++)if(l>>i&1){p-=n;wr(p,i<8?A[7-i]:D[15-i],n);}A[r]=p;return;}
      u32 p;if(m==3)p=A[r];else{ea(m,r,n);p=eaA;}for(int i=0;i<16;i++)if(l>>i&1){u32*q=i<8?&D[i]:&A[i-8];if(load)*q=sx(rd(p,n),n);else wr(p,*q,n);p+=n;}if(m==3)A[r]=p;return;}
    if(z<3){ea(m,r,n);a=ge(n);switch(o>>8&15){case 0:{int zz=Z;a=sub(0,a,X,n,0);Z=Z&&zz;pe(a,n);return;}case 2:pe(0,n);nz(0,n);return;case 4:pe(sub(0,a,0,n,0),n);return;case 6:a=~a;nz(a,n);pe(a,n);return;case 10:nz(a,n);return;}}
    stop("unknown");
  case 5:if(z==3){if(m==1){int t=cc(o>>8&15);u32 p=PC;s16 k=f16();if(!t){u16 v=D[r]-1;D[r]=(D[r]&0xffff0000)|v;if(v!=0xffff)PC=p+k;}return;}ea(m,r,1);pe(cc(o>>8&15)?255:0,1);return;}
    b=R?R:8;if(m==1){A[r]+=o&0x100?-b:b;return;}ea(m,r,n);a=ge(n);pe(o&0x100?sub(a,b,0,n,0):add(a,b,0,n),n);return;
  case 6:{u32 p=PC;s32 k=(s8)o;if(!k)k=(s16)f16();int c=o>>8&15;if(c==1){A[7]-=4;wr(A[7],PC,4);PC=p+k;}else if(cc(c))PC=p+k;return;}
  case 7:D[R]=(s8)o;nz(D[R],4);return;
  case 8:case 12:if(z==3){ea(m,r,2);b=ge(2);if(o>>12==12){D[R]=o&0x100?(s32)(s16)D[R]*(s16)b:(D[R]&0xffff)*b;nz(D[R],4);return;}
      if(!b){trapz();return;}if(o&0x100){long long q=(long long)(s32)D[R]/(s16)b,e=(long long)(s32)D[R]%(s16)b;C=0;if(q<-32768||q>32767){V=1;return;}D[R]=(u32)(u16)e<<16|(u16)q;nz(q,2);}
      else{u32 q=D[R]/b,e=D[R]%b;C=0;if(q>65535){V=1;return;}D[R]=e<<16|q;nz(q,2);}return;}
    if(o>>12==12&&o&0x100&&m<2){int k=o>>3&31;u32 t;if(k==8){t=D[R];D[R]=D[r];D[r]=t;}else if(k==9){t=A[R];A[R]=A[r];A[r]=t;}else if(k==17){t=D[R];D[R]=A[r];A[r]=t;}else stop("bcd");return;}
    ea(m,r,n);a=ge(n);b=o>>12==12?a&D[R]:a|D[R];nz(b,n);if(o&0x100)pe(b,n);else D[R]=(D[R]&~mask(n))|(b&mask(n));return;
  case 9:case 13:{int plus=o>>12==13;if(z==3){n=o&0x100?4:2;ea(m,r,n);a=sx(ge(n),n);A[R]+=plus?a:-a;return;}
    if(o&0x100&&m<2){if(m)stop("addx memory");int zz=Z;a=plus?add(D[R],D[r],X,n):sub(D[R],D[r],X,n,0);Z=Z&&zz;D[R]=(D[R]&~mask(n))|a;return;}
    ea(m,r,n);a=ge(n);if(o&0x100)pe(plus?add(a,D[R],0,n):sub(a,D[R],0,n,0),n);else{b=plus?add(D[R],a,0,n):sub(D[R],a,0,n,0);D[R]=(D[R]&~mask(n))|b;}return;}
  case 11:if(z==3){n=o&0x100?4:2;ea(m,r,n);a=sx(ge(n),n);sub(A[R],a,0,4,1);return;}
    if(o&0x100){if(m==1){ea(3,r,n);a=ge(n);ea(3,R,n);sub(ge(n),a,0,n,1);return;}ea(m,r,n);a=ge(n)^D[R];nz(a,n);pe(a,n);return;}ea(m,r,n);sub(D[R],ge(n),0,n,1);return;
  case 14:if(z==3){ea(m,r,2);pe(shift(o>>9&3,o>>8&1,ge(2),1,2),2);return;}
    {int k=o&0x20?D[R]&63:R?R:8;a=shift(o>>3&3,o>>8&1,D[r],k,n);D[r]=(D[r]&~mask(n))|a;return;}
  }stop("unknown");}
static void interrupt(int l,u32 vector){u16 s=sr();A[7]-=4;wr(A[7],PC,4);A[7]-=2;wr(A[7],s,2);level=l;PC=rd(vector,4);}
static void interrupts(void){tick++;if(!(intena&0x4000))return;
  if(tick>=next4&&level<4&&intena&0x80){next4=tick+13000; /* the buffer set last begins to play */
    aud=K[0xa0/2]<<16|K[0xa2/2];int n=K[0xa4/2]*2;static u32 hv;if(!hv)hv=S("hum_volume");u32 loop=K[0xc0/2]<<16|K[0xc2/2];
    for(int i=0;i<n;i++){double v=(s8)M[aud+i]/128.*K[0xa8/2]/64;if(dmacon&4){v+=(s8)M[loop+hum_at]/128.*mw(hv)/64;if(++hum_at>=K[0xc4/2]*2)hum_at=0;}put(0,v);}
    static double due;due+=n*48000./(CLOCK/K[0xa6/2]);for(;due>=1;due--)put(1,csp_sample());interrupt(4,0x70);}
  else if(tick>=next3&&level<3&&intena&0x20){next3=tick+FIELD;interrupt(3,0x6c);}}
static void sound_write(void){u8 g[26];for(int i=0;i<26;i++)g[i]=M[(A[0]+i)^1];csp_write(D[3],g);}
static int cmp(const void*a,const void*b){long x=hot[*(int*)a],y=hot[*(int*)b];return x<y?1:x>y?-1:0;}
/* what the copper list at a shows, 320 x 200 */
static void shown(u32 a,u8*d,u16*col){u32 p[8]={0};int depth=0;for(;mw(a)!=0xffff;a+=4){int r=mw(a),v=mw(a+2);if(r==0x100)depth=v>>12&7;if(r>=0x180&&r<0x1c0)col[(r-0x180)/2]=v;
    if(r>=0xe0&&r<0x100){u32*q=p+(r-0xe0)/4;*q=r&2?*q&~0xffff|v:*q&0xffff|v<<16;}}
  for(int y=0;y<200;y++)for(int x=0;x<320;x++){int v=0;for(int k=0;k<depth;k++)v|=(M[p[k]+y*40+x/8]>>(7-x%8)&1)<<k;d[y*320+x]=v;}}
static int tv(int c){int o=0;for(int k=0;k<3;k++)o=o<<4|(c>>3*k&7)<<1|(c>>3*k+2&1);return o;}
/* the title, against what the original showed and played */
static void title(const char*file){static u8 want[2][64000],d[64000];u16 col[32],pal[16];FILE*f=fopen(file,"rb");if(!f)stop("no title_ref.bin");fread(want,1,sizeof want,f);fread(pal,2,16,f);
  int press=getenv("PRESS")?atoi(getenv("PRESS")):0;u32 on=S("music_on"),main_=S("main_loop"),sw=S("sound_write"),halt=S("halted"),cop=S("title_copper");int bad=0;
  while(tick<FIELD*120){interrupts();step();}shown(cop,d,col);for(int i=0;i<64000;i++)bad+=d[i]*4!=want[0][i];bad+=col[0]!=tv(pal[0])||col[1]!=tv(pal[4]);
  while(PC!=on){interrupts();step();}long secs=tick/FIELD;shown(cop,d,col);int bad2=0;for(int i=0;i<64000;i++)bad2+=d[i]!=want[1][i];for(int i=0;i<16;i++)bad2+=col[i]!=tv(pal[i]);
  printf("title: credits %d dots wrong, picture after %ld fields %d dots or colours wrong\n",bad,secs,bad2);
  if(press){for(int i=0;i<3;i++){button=i==1?press:0;for(long t=tick+40000;tick<t&&PC!=main_;){interrupts();step();}}while(PC!=main_){interrupts();step();}
    printf("title: %s: %s\n",press==2?"mouse button":"fire",mw(S("flying"))?"flight":"battle test");exit(0);}
  long from=np[0];while(np[0]-from<31*9880){interrupts();step();}np[0]-=from;memmove(pcm[0],pcm[0]+from,4*np[0]);
  shown(cop,d,col);int bad3=0;for(int i=0;i<64000;i++)bad3+=d[i]!=want[1][i];if(bad3){printf("the music changed %d dots of the picture\n",bad3);bad2+=bad3;}
  s16 q;np[1]=0;while(fread(&q,2,1,f)==1&&np[1]<3000000)pcm[1][np[1]++]=q/32767.;fclose(f);
  if(getenv("WAV"))for(int k=0;k<2;k++){fseek(wav[k],44,0);wn[k]=0;long n=np[k];np[k]=3000000;for(long i=0;i<n;i++)put(k,pcm[k][i]);np[k]=n;head(wav[k],k?48000:9880,wn[k]);fclose(wav[k]);wav[k]=fopen("/dev/null","wb");}
  compare("music",.3,15);compare("again",15,30.5);
  /* the code of a key going up must do nothing; the space bar going down (bits upside down, that one last) ends the title */
  key=0x7e;for(long t=tick+40000;tick<t;){interrupts();step();}if(key||!M[S("music")+1])stop("a key going up");
  np[0]=np[1]=0;key=0x7f;while(PC!=main_){interrupts();step();}csp_init();
  for(long t=tick+FIELD*400;tick<t;){button=tick/FIELD%7<3;interrupts();if(PC==sw)sound_write();step();if(PC==halt)stop("the program gave up");}
  compare("flight",1,np[1]/48000.-.2);exit(bad||bad2);}
/* JOURNEY=journey.bin: from the battle's sector through the gate and the tunnel into the next one, a new game, a death, and so on, beside the
 * original's record of the same journey (capture.c says what is in it).  Everything is compared wherever the original waited for the display. */
static int next16(FILE*f){int a=fgetc(f);return a<<8|fgetc(f);}
static void journey(const char*file){static u8 im[HIGH-LOW+32000];FILE*f=fopen(file,"rb");if(!f)stop("no journey.bin");
  u32 at[3]={0,S("arrived"),S("waiting")},halt=S("halted"),pg[2]={S("page_a"),S("page_b")},st=S("stick"),key=S("key_char"),front=S("front"),cop=S("cop_colours"),ml=S("main_loop");int say=getenv("SAY")?atoi(getenv("SAY")):0;
  while(PC!=ml){interrupts();step();}wr(S("flying"),0xffff,2);long n=0,bads=0,tunnel=0,tunnels=0,slow=0,last=count;
  for(int type;(type=next16(f));n++){if(type<0||feof(f))stop("the record breaks off");int stick=next16(f),k=next16(f),active=next16(f),col[4],poke[16];for(int i=0;i<4;i++)col[i]=next16(f);int place=next16(f),pokes=next16(f);for(int i=0;i<2*pokes;i++)poke[i]=next16(f);
    for(int m=next16(f);m--;){int i=next16(f);im[2*i]=fgetc(f);im[2*i+1]=fgetc(f);}
    while(PC!=at[1]&&PC!=at[2]){interrupts();step();if(count-last>40000000)stop("nothing happens");if(PC==halt)stop("the program gave up");}
    int bad=0;if(PC==at[type]&&rd(S("place"),1)!=place)bad++,printf("event %ld: the picture is at %02x, should be at %02x\n",n,rd(S("place"),1),place);if(PC!=at[type]){printf("event %ld: a %s, should be a %s\n",n,type==1?"wait":"picture",type==1?"picture":"wait");exit(2);}
    long took=count-last;last=count;if(type==2&&mw(gm+0x54bc)){tunnel+=took;tunnels++;if(took>slow)slow=took;}
    if(say)printf("event %ld type %d sector %d state %d: %ld instructions\n",n,type,(s16)mw(gm+0x556a),mw(gm+0x54d0),took);
    for(u32 i=0;i<HIGH-LOW;i+=2)if(memcmp(im+i,M+gm+i,2)&&!own(i)&&bad++<20)printf("event %ld: DS:%04x %s is %04x, should be %04x\n",n,i,name(i),mw(gm+i),im[i]<<8|im[i+1]);
    for(int g=0;g<2;g++)for(int y=0;y<400;y++)for(int x=0;x<40;x++){int w=im[HIGH-LOW+g*16000+y*40+x],h=M[pg[g]+y*44+2+x];if(w!=h&&bad++<20)printf("event %ld: page %d (%s) line %d plane %d byte %d is %02x, should be %02x\n",n,g,g==active?"shown":"hidden",y/2,y&1,x,h,w);}
    if(rd(front,4)!=pg[active]&&n&&++bad)printf("event %ld: the other page is shown\n",n);
    for(int i=0;i<4;i++)if(mw(cop+2+4*i)!=tv(col[i])&&++bad)printf("event %ld: colour %d is %03x, should be %03x\n",n,i,mw(cop+2+4*i),tv(col[i]));
    if(bad){bads++;if(bads>=(getenv("GO")?atoi(getenv("GO")):1)){printf("journey: %d words or bytes wrong at event %ld\n",bad,n);exit(2);}}
    wr(st,stick,2);if(k)wr(key,k,2);for(int i=0;i<pokes;i++)wr(gm+poke[2*i],poke[2*i+1],2);step();}
  printf("journey: %ld events, %ld wrong; %ld pictures of the tunnel, %ld instructions each, most %ld\n",n,bads,tunnels,tunnel/(tunnels?tunnels:1),slow);exit(bads!=0);}
/* PAD=1: plays with a CD32 pad and then with a stick, and says whether each button does what it should */
static int wrongs;static void says(const char*what,int right){printf("%s: %s\n",what,right?"right":"WRONG");wrongs+=!right;}
static int run_until(u32 a,int n,int want,int fields){for(long t=tick+FIELD*fields;tick<t;){if((int)rd(a,n)==want)return 1;interrupts();step();}return 0;}
static void run_fields(int n){run_until(LOAD,1,-1,n);}
static void pads(void){u32 key=S("key_char"),st=S("stick"),paused=S("paused"),seen=S("pad_seen"),fly=S("flying"),halt=S("halted");
  struct{int bit,code;const char*name;}K3[]={{8,0x20,"green: laser or missile"},{16,0x0d,"yellow: scanner"},{2,0x70,"left shoulder: crosshair"}};
  pad=1;run_until(S("music"),2,1,900);run_fields(30);held=8;says("green ends the title",run_until(fly,2,1,60));held=0;
  for(int i=0;i<4000&&(mw(gm+0x5570)||mw(gm+0x54d0)||i<200);i++)run_fields(1);
  says("the pad is seen",rd(seen,2)==1);says("nothing pressed",rd(st,2)==0x3f3f&&!rd(key,2));
  for(int i=0;i<3;i++){held=K3[i].bit;int a=run_until(key,2,K3[i].code,3);wr(key,0,2);run_fields(20);int once=!rd(key,2);held=0;run_fields(5);says(K3[i].name,a&&once);}
  held=32;run_fields(15);says("red: fire",rd(st,2)==0x3f2f);held=64;run_fields(15);says("blue: throttle",rd(st,2)==0x3f1f);held=4;run_fields(15);says("right shoulder: throttle",rd(st,2)==0x3f1f);held=0;run_fields(15);says("all let go",rd(st,2)==0x3f3f);
  held=1;run_fields(3);held=0;run_fields(30);int a=rd(paused,2);run_fields(60);says("play: pause",a==1&&rd(paused,2)==1);held=1;run_fields(3);held=0;says("play: go on",rd(paused,2)==0);run_fields(30);
  held=6;run_fields(10);wr(key,0,2);held=7;says("play with both shoulders: start again",run_until(key,2,0x1b,3)&&!rd(paused,2)&&run_until(gm+0x54d0,2,0x23,60));held=0;run_fields(100);
  pad=0;run_fields(5);says("the pad is gone",rd(seen,2)==0);
  int quiet=1;for(int i=0;i<4;i++){held=i*32;for(int k=0;k<140;k++){run_fields(1);if(rd(seen,2)||rd(paused,2)||rd(key,2))quiet=0;}if((rd(st,2)&0x30)!=(~held>>1&0x10|~held>>1&0x20))quiet=0;}
  says("a stick, both buttons, is no pad",quiet);if(PC==halt)stop("the program gave up");exit(wrongs!=0);}
int main(int c,char**v){if(getenv("NTSC"))FIELD=10930,CLOCK=3579545;if(c<4)return 1;FILE*f=fopen(v[1],"rb");fread(M+LOAD,1,sizeof M-LOAD,f);fclose(f);f=fopen(v[2],"r");char t;while(nsym<6000&&fscanf(f,"%x %c %39s",&sym[nsym].a,&t,sym[nsym].n)==3)if(t!='a')nsym++;else if(!strncmp(sym[nsym].n,"G_",2)){var[nvar].a=sym[nsym].a;strcpy(var[nvar++].n,sym[nsym].n+2);}fclose(f);
  f=fopen(v[3],"rb");int from=c>4?atoi(v[4]):-1;static u8 ref[HIGH-LOW],page[16000];u32 chk=S("checked"),halt=S("halted"),res=S("results");gm=S("game_memory");u32 rq=0,rq2=0;for(int i=0;i<nvar;i++){if(!strcmp(var[i].n,"sound_request"))rq=var[i].a;if(!strcmp(var[i].n,"sound_request_hi"))rq2=var[i].a;}u32 num=S("number"),pg=S("page");
  u32 sw=S("sound_write"),st=S("sound_tick");int sounds=!!getenv("SOUNDS");for(int k=0;k<2;k++)pcm[k]=calloc(3000000,4);static double begin[30];
csp_init();if(getenv("WAV"))for(int k=0;k<2;k++){char p[400];snprintf(p,400,"%s/%s.wav",getenv("WAV"),k?"model":"amiga");wav[k]=fopen(p,"wb");}else wav[0]=wav[1]=fopen("/dev/null","wb");for(int k=0;k<2;k++)fseek(wav[k],44,0);
  int pictures=rd(S("count"),2);long at=0,most=0;PC=LOAD;A[7]=0x7fffc;if(from==1)trace=c>5?2:1;
  const char*tr=getenv("TITLE");if(tr)title(tr);else wr(S("skip_title"),1,2);if(getenv("PAD")){wr(S("skip_title"),0,2);pads();}if(getenv("JOURNEY"))journey(getenv("JOURNEY"));
  for(;;){interrupts();if(PC==sw)sound_write();
    if(sounds&&PC==st){int n=rd(num,2);if(n%13==0&&n<299){u32 q=1u<<n/13;wr(gm+rq,q&0xffff,2);wr(gm+rq2,q>>16,2);begin[n/13]=np[1]/48000.;begin[n/13+1]=0;}}
    if(PC==chk){int n=rd(num,2);if(trace)exit(0);long now=count-at;at=count;if(now>most)most=now;fread(ref,1,sizeof ref,f);fread(page,1,sizeof page,f);int bad=0;
        if(!sounds)for(u32 i=0;i<sizeof ref;i+=2)if(memcmp(ref+i,M+gm+i,2)){if(own(i))continue;if(bad++<40)printf("picture %d: DS:%04x %s is %04x, should be %04x\n",n,i,name(i),mw(gm+i),ref[i]<<8|ref[i+1]);}
        u32 p=rd(pg,4)+2;int pb=0;if(!sounds)for(int y=0;y<400;y++)for(int x=0;x<40;x++)if(M[p+y*44+x]!=page[y*40+x]&&pb++<6)printf("picture %d: page line %d plane %d byte %d is %02x, should be %02x\n",n,y/2,y&1,x,M[p+y*44+x],page[y*40+x]);
        if(bad||pb){printf("%d words, %d bytes of picture wrong\n",bad,pb);return 2;}if(n+1==from)trace=c>5?2:1;}
    if(trace){static char*lab[0x80000];static int r;if(!r){r=1;for(int i=0;i<nsym;i++)lab[sym[i].a&0x7ffff]=sym[i].n;}if(lab[PC])printf("%s ax %04x cx %04x dx %04x bx %04x si %04x di %04x bp %04x\n",lab[PC],D[0]&0xffff,D[1]&0xffff,D[2]&0xffff,D[3]&0xffff,D[4]&0xffff,D[5]&0xffff,D[6]&0xffff);}
    if(PC==halt)stop("the program gave up");
    /* FLY=n: then press fire and fly freely for n fields, turning and shooting; the sound engine now runs at every fifth field */
    static long fly,flown;static double from;if(PC==res&&!fly&&getenv("FLY")){fly=tick+FIELD*atoi(getenv("FLY"));from=np[1]/48000.;}
    if(fly){long f=(fly-tick)/FIELD;button=tick<flown||f%7<3;if(!flown)flown=tick+40000;joy=f/60%4==1?0x0003:f/60%4==3?0x0300:0;
      if(tick>=fly){compare("flight",from+.5,np[1]/48000.-.2);printf("flown to the end; sounds asked for %d times\n",asked);return 0;}step();if(PC==sw)asked++;if(PC==halt)stop("the program gave up");continue;}
    if(PC==res){head(wav[0],(long)CLOCK/K[0xa6/2],wn[0]);head(wav[1],48000,wn[1]);compare("sound",.2,np[1]/48000.-.2);if(sounds)for(int i=0;i<23;i++){char q[20];snprintf(q,20,"sound %d",i+1);compare(q,begin[i],begin[i+1]?begin[i+1]:np[1]/48000.);}
      fclose(wav[0]);if(wav[1]!=wav[0])fclose(wav[1]);
      printf("%d pictures all right; %ld instructions a picture, most %ld; %ld blits, %ld words; cache started over %d times; wrong sums %d\n",pictures,count/pictures,most,blits/pictures,blit_words/pictures,rd(S("cache_turns"),2),rd(S("wrong"),2));
      if(getenv("HOT")){static int k[6000];for(int i=0;i<nsym;i++)k[i]=i;qsort(k,nsym,sizeof*k,cmp);for(int i=0;i<atoi(getenv("HOT"));i++)printf("%7ld %s\n",hot[k[i]]/pictures,sym[k[i]].n);}return 0;}
    step();}}
