/* Model of the Mindset sound processor, modes 1 (music) and 2 (effects).  The real one is a small microcontroller that goes round one
 * loop for ever: it sets the converter to each voice in turn, then does one of 32 slow jobs (envelopes, sweeps, wobbles).  So a
 * voice's loudness is its share of the loop, and everything slow happens once in 32 rounds.  The shares, the order of the jobs and the time
 * each takes were measured on, and are checked against, the real chip program run in github.com/thePublicer/Mindset_Rust.
 * No part of that program is in here; the noise is our own, shaped like the original's. */
#include <math.h>
#define RATE 48000
static struct{int mode,job,vol,wave;u8 r[26],v[4],env,go,hiss;u16 f[4],ph[4];u32 rnd;
  double acc,lp[3],bp[3],dc;int ticks;float out[64];int have,at,part;}C;
static u8 SINE[256];
static const u8 GROUP[17]={0,1,2,4,6,8,10,11,12,13,14,16,18,20,22,24,26}; /* the registers behind each mask bit */
static void csp_init(void){for(int i=0;i<256;i++)SINE[i]=(u8)(128+127.4*sin(2*M_PI*i/256));
  memset(&C,0,sizeof C);C.mode=2;C.r[20]=C.r[21]=255;C.rnd=0x12345678;}
static void csp_mode(int m){C.mode=m;if(m==2)C.r[20]=C.r[21]=255;} /* everything else stays as it was */
static void csp_write(u16 mask,const u8*g){
  for(int b=0;b<16;b++)if(mask>>b&1){memcpy(C.r+GROUP[b],g+GROUP[b],GROUP[b+1]-GROUP[b]);
    if(b==0)C.go=g[0];
    if(b>=2&&b<=5&&(b<5||C.mode==1))C.f[b-2]=g[2*b-2]|g[2*b-1]<<8;
    if(b>=6&&b<=9)C.v[b-6]=g[b+4];}}
/* the converter holds its value for n chip cycles of 15 ticks; averages of 64 ticks go through the output filter (3 stages, 3.6 kHz) */
static void hold(int n){int p=(C.wave-128)*C.vol;n*=15;
  while(n){int k=64-C.ticks;if(k>n)k=n;C.acc+=p*k;C.ticks+=k;n-=k;if(C.ticks<64)return;
    double*l=C.lp,*b=C.bp,x=C.acc/64,a=l[0],c=l[1],o=l[2];C.acc=0;C.ticks=0;
    b[0]+=(x-l[0]-b[0]*1.9375)/8;l[0]+=b[0]/8;b[1]+=(a-l[1]-b[1]*1.4375)/8;l[1]+=b[1]/8;b[2]+=(c-l[2]-b[2]*.5625)/8;l[2]+=b[2]/8;
    if(C.have<64)C.out[C.have++]=(float)(o-C.dc);C.dc+=(o-C.dc)/2048;}}
static void voice(int k,int wave,int n){C.wave=SINE[wave&255];hold(3);C.vol=C.v[k];hold(n);}
/* one slow job; returns its length in cycles */
static int job(int j){u8*r=C.r;int k,v;
  if(j>21)return 6;if(j==21)return 7;if(j==0)return 6;
  if(j<9){k=(j-1)>>1;int on=C.env>>(2*k);
    if(j&1){if(!(on&1))return 6;v=C.v[k]+r[14+2*k];if(v>255){C.env^=3<<(2*k);return 18;}C.v[k]=v;return 13;}
    if(!(on&2))return 6;v=C.v[k]-r[15+2*k]-1;if(v<0){C.env&=~(2<<(2*k));return 19;}C.v[k]=v;return 14;}
  if(j<13){k=j-9;if(!(r[1]>>k&1))return 6;r[15+2*k]+=r[14+2*k];C.v[k]=SINE[r[15+2*k]]>>1;return 16;}
  if(j<15){k=j-13;if(!(r[1]>>(4+k)&1))return 6;r[23+2*k]+=r[22+2*k];C.f[k]=(C.f[k]&0xFF00)|SINE[r[23+2*k]];return 15;}
  if(j<17){k=j-15;if(!(r[1]>>(6+k)&1))return 6;C.f[k]+=r[22+2*k]|r[23+2*k]<<8;return 17;}
  k=j-17;if(!(C.go>>(2*k)&1))return 6;C.go&=~(1<<(2*k));C.env=(C.env|1<<(2*k))&~(2<<(2*k));return 17;}
/* the original's noise bytes have some bits set more often than others */
static u8 hiss(void){static const u8 often[8]={79,67,110,69,121,111,134,114};u8 n=0;
  for(int i=0;i<8;i++){C.rnd=C.rnd*1664525u+1013904223u;if((C.rnd>>24)<often[i])n|=1<<i;}return n;}
static void csp_round(void){int j=C.job=(C.job-1)&31;u16*p=C.ph,*f=C.f;
  if(C.mode==1){p[0]+=f[0];p[2]+=f[2];p[3]+=f[3];p[1]+=f[1];
    voice(0,p[0]>>8,15);voice(2,p[2]>>8,14);voice(3,p[3]>>8,15);voice(1,p[1]>>8,15);hold(job(j)+4);}
  else{for(int k=0;k<2;k++){int lo=(p[k]&255)+(f[k]&255);p[k]=(((p[k]>>8)+((f[k]>>8)^(C.hiss&C.r[8+k]))+(lo>>8))&255)<<8|(lo&255);}p[2]+=f[2];
    voice(0,p[0]>>8&C.r[20],22);voice(1,p[1]>>8&C.r[21],16);voice(2,p[2]>>8,41);C.hiss=hiss();hold(job(j)+4);}}
static float csp_sample(void){float s=0;int n=0;
  while(C.part<187500){while(C.at==C.have){C.at=C.have=0;csp_round();}s+=C.out[C.at++];n++;C.part+=RATE;}C.part-=187500;
  return s/n/32768;}
