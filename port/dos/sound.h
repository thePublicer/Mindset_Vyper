/* The Mindset sound processor for a PC without floating point: modes 1 (music) and 2 (effects).
 * A whole-number version of port/csp.h, checked against it by port/dos/soundcheck.c.
 * SND_RATE samples a second, unsigned 8-bit.  Envelopes and sweeps move once in 32 rounds
 * of the original's loop, 3.2 or 3.9 ms. */
#define SND_RATE 11111                    /* Sound Blaster time constant 166 */
static struct{int mode,n,cycles,since;u8 v[4],r[26],env,go,hiss;u32 f[4],ph[4],scale,rnd;int left,frac;s32 low;}C;
static volatile u8 snd_hush; /* paused: silence, and everything waits */
static volatile u16 snd_mask;static volatile u8 snd_mode;static u8 snd_regs[26]; /* what the game has asked for since the last block */
static const u8 GROUP[17]={0,1,2,4,6,8,10,11,12,13,14,16,18,20,22,24,26};
static signed char SIN[256];
static int snd_step(void);
static void snd_init(void){ /* quarter wave by the parabola x(1-x) with a correction: within 1 step of a sine */
  for(int i=0;i<64;i++){s32 x=i*512,p=(x*(65536-x))>>14;        /* 4x(1-x), 16 bits */
    s32 s=(s32)(((u32)p*50790u>>16)+(((u32)(p>>1)*(u32)(p>>1)>>14)*14746u>>16));int q=(s*127+32768)>>16;
    SIN[i]=q;SIN[i+128]=-q;SIN[128-i]=q;if(i)SIN[256-i]=-q;}
  SIN[64]=127;SIN[192]=-127;
  memset(&C,0,sizeof C);C.mode=2;C.n=3;C.r[20]=C.r[21]=255;C.rnd=0x12345678;snd_step();}
/* called from the game's sound calls; the generator picks the changes up at its next block */
static void snd_set_mode(int m){snd_mask=0;snd_mode=m;}
static void snd_write(u16 mask,const u8*g){for(int b=0;b<16;b++)if(mask>>b&1)for(int i=GROUP[b];i<GROUP[b+1];i++)snd_regs[i]=g[i];snd_mask|=mask;}
static void snd_take(void){ /* interrupts off */
  if(snd_mode){C.mode=snd_mode;C.n=C.mode==1?4:3;if(C.mode==2)C.r[20]=C.r[21]=255;snd_mode=0;C.left=0;}
  u16 m=snd_mask;snd_mask=0;if(!m)return;
  for(int b=0;b<16;b++)if(m>>b&1){for(int i=GROUP[b];i<GROUP[b+1];i++)C.r[i]=snd_regs[i];
    if(!b)C.go=C.r[0];
    if(b>=2&&b<=5&&b-2<C.n)C.f[b-2]=C.r[2*b-2]|C.r[2*b-1]<<8;
    if(b>=6&&b<=9)C.v[b-6]=C.r[b+4];}}
/* The slow jobs: sweeps, wobbles and envelopes, once in 32 rounds of the original's loop.  A job that has work to do makes that round longer.
 * Gives the length of the 32 rounds in the original's cycles (800,000 a second). */
static int snd_step(void){u8*r=C.r,mod=r[1];int c=C.mode==1?32*81+1:32*98+1;
  for(int k=3;k>=0;k--)if(C.go>>(2*k)&1){C.env=(C.env|1<<2*k)&~(2<<2*k);c+=11;}C.go&=0xAA;
  for(int k=1;k>=0;k--)if(mod>>(6+k)&1){C.f[k]=(C.f[k]+(r[22+2*k]|r[23+2*k]<<8))&0xFFFF;c+=11;}
  for(int k=1;k>=0;k--)if(mod>>(4+k)&1){r[23+2*k]+=r[22+2*k];C.f[k]=(C.f[k]&0xFF00)|(128+SIN[r[23+2*k]]);c+=9;}
  for(int k=3;k>=0;k--){if(mod>>k&1){r[15+2*k]+=r[14+2*k];C.v[k]=(128+SIN[r[15+2*k]])>>1;c+=10;}}
  for(int k=3;k>=0;k--){int e=C.env>>(2*k);
    if(e&2){int v=C.v[k]-r[15+2*k]-1;if(v<0){C.env&=~(2<<2*k);c+=13;}else{C.v[k]=v;c+=8;}}
    if(e&1){int v=C.v[k]+r[14+2*k];if(v>255){C.env^=3<<2*k;c+=12;}else{C.v[k]=v;c+=7;}}}
  C.scale=150995000u/(u32)c;return C.cycles=c;}
/* Loudness of a voice, 0-255 of full scale: its share of the loop.  For 3 cycles its wave still has the voice before's loudness. */
static int snd_loud(int k){static const u8 HOLD[2][4]={{15,25,14,15},{22,16,51,0}},BEFORE[2][4]={{1,3,0,2},{2,0,1,0}};int m=C.mode!=1;
  return (HOLD[m][k]*C.v[k]+3*C.v[BEFORE[m][k]])*(m?669:809)>>16;}
/* the original's noise has some bits set more often than others, and a new value 8163 times a second */
static u8 snd_hiss(void){u32 a=C.rnd=C.rnd*1664525u+1013904223u,b=a*69069u+1;
  return (a>>25<40)|(a>>18<<25>>25<33)<<1|((a>>11&127)<55)<<2|((a>>4&127)<35)<<3|(b>>25<60)<<4|((b>>18&127)<55)<<5|((b>>11&127)<67)<<6|((b>>4&127)<57)<<7;}
/* made half as loud again: the original is quiet for 8-bit samples */
static void snd_render(u8*out,int count){static s16 mix[40];
  if(snd_hush){while(count--)*out++=128;return;}
  while(count>0){
    if(C.left<=0){C.frac+=(u32)snd_step()*932055u>>10;C.left=C.frac>>16;C.frac&=0xFFFF;} /* 72.0007 cycles a sample */
    int n=C.left;if(n>count)n=count;if(n>40)n=40;
    for(int i=0;i<n;i++)mix[i]=0;
    u8 hiss=C.hiss;int since=C.since;
    for(int k=0;k<C.n;k++){int v=snd_loud(k);u32 f=C.f[k],ph=C.ph[k],scale=C.scale;u8 h=0,m=255;if(C.mode==2&&k<2){h=C.r[8+k];m=C.r[20+k];}
      if(!v)continue;
      /* noise jumps from round to round, as in the original; a tone is drawn smoothly.  Above 7FFFh the original's wave runs backwards. */
      if(h){hiss=C.hiss;since=C.since;s16 w=SIN[(ph>>24)&m]*v;for(int i=0;i<n;i++){since+=48150;if(since>65535){since-=65536;hiss=snd_hiss();ph+=(f^(hiss&h)<<8)<<16;w=SIN[(ph>>24)&m]*v;}mix[i]+=w;}}
      else{u32 d=(u32)((s32)(s16)f*(s32)scale);for(int i=0;i<n;i++){ph+=d;mix[i]+=SIN[(ph>>24)&m]*v;}}
      C.ph[k]=ph;}
    C.hiss=hiss;C.since=since;
    s32 a=C.low;
    for(int i=0;i<n;i++){a+=((s32)mix[i]+(mix[i]>>1)-a)*3>>2;int s=a>>8;*out++=s>127?255:s<-128?0:128+s;} /* the original's output filter, roughly */
    C.low=a;C.left-=n;count-=n;}}
