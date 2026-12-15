/* Model of the Mindset sound processor, modes 1 (music) and 2 (effects), from its documented behaviour.
 * C version of the one in tools/assets.py.  Not a chip-exact emulation. */
#include <math.h>
#define RATE 48000
static struct{int mode,n,up[4],env[4],v[4];unsigned f[4];u8 r[26];double ph[4],lfo[8],t,nt,div;unsigned rnd,nz;double z[3][4];}C;
static float SINE[256]; static double LP[3][5];
static void csp_init(void){for(int i=0;i<256;i++)SINE[i]=sin(2*M_PI*i/256);
  double q[3]={.5176,.7071,1.9319},w=2*M_PI*3580/RATE,c=cos(w);
  for(int i=0;i<3;i++){double al=sin(w)/(2*q[i]),a0=1+al;LP[i][0]=LP[i][2]=(1-c)/2/a0;LP[i][1]=(1-c)/a0;LP[i][3]=-2*c/a0;LP[i][4]=(1-al)/a0;}
  memset(&C,0,sizeof C);C.mode=2;C.n=3;C.div=8.0282;C.rnd=0x1234;}
static void csp_mode(int m){memset(C.r,0,26);memset(C.f,0,sizeof C.f);memset(C.v,0,sizeof C.v);memset(C.env,0,sizeof C.env);
  C.mode=m;C.n=m==1?4:3;C.div=m==1?1620/243.1:8.0282;} /* mode 1: measured on real hardware, see Mindset_Rust docs/ACCURACY.md */
static void csp_write(u16 mask,const u8*g){static const s16 from[17]={0,1,2,4,6,8,10,11,12,13,14,16,18,20,21,24,26};
  for(int b=0;b<16;b++)if(mask>>b&1){memcpy(C.r+from[b],g+from[b],from[b+1]-from[b]);
    if(b>=2&&b<=5&&b-2<C.n)C.f[b-2]=g[2*b-2]|g[2*b-1]<<8;
    if(b>=6&&b<=9)C.v[b-6]=g[b+4];
    if(!b)for(int k=0;k<4;k++){C.env[k]=g[0]>>(2*k)&1;C.up[k]=1;}}}
static float csp_sample(void){u8*r=C.r;double mix=0;
  if((C.t+=1./RATE)>=.0032){C.t-=.0032;for(int k=0;k<C.n;k++){
    if(C.env[k]){int a=r[14+2*k],d=r[15+2*k];if(C.up[k]){if(C.v[k]+a>255)C.up[k]=0;else C.v[k]+=a;}else if(C.v[k]<d||!d)C.env[k]=0;else C.v[k]-=d;}
    if(k<2&&r[1]>>(6+k)&1)C.f[k]=(C.f[k]+(r[22+2*k]|r[23+2*k]<<8))&0xFFFF;}}
  if((C.nt+=1./RATE)>=1e-4){C.nt-=1e-4;C.rnd=(C.rnd>>1)^((C.rnd&1)?0xB400:0);C.nz=C.rnd&255;}
  for(int k=0;k<C.n;k++){unsigned f=C.f[k],m=255;double v=C.v[k];
    if(k<2&&r[1]>>(4+k)&1){C.lfo[k]=fmod(C.lfo[k]+r[22+2*k]/.8192/RATE,1);f=(f&0xFF00)|(int)(127.5+127.5*SINE[(int)(C.lfo[k]*256)&255]);}
    if(r[1]>>k&1){C.lfo[4+k]=fmod(C.lfo[4+k]+r[14+2*k]/.8192/RATE,1);v=63.5+63.5*SINE[(int)(C.lfo[4+k]*256)&255];}
    if(C.mode==2&&k<2){f^=(C.nz&r[8+k])<<8;m=r[20+k];}
    if(f>0x7FFF)f=0xFFFF-f; if(!f)continue;
    C.ph[k]=fmod(C.ph[k]+f/C.div/RATE,1);mix+=SINE[(int)(C.ph[k]*256)&m]*v/255;}
  double x=mix/C.n;for(int i=0;i<3;i++){double*c=LP[i],*z=C.z[i],y=c[0]*x+c[1]*z[0]+c[2]*z[1]-c[3]*z[2]-c[4]*z[3];z[1]=z[0];z[0]=x;z[3]=z[2];z[2]=y;x=y;}
  return x*.7;}
