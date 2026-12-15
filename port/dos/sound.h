/* The Mindset sound processor for a PC without floating point: modes 1 (music) and 2 (effects).
 * A whole-number version of port/csp.h, checked against it by port/dos/soundcheck.c.
 * SND_RATE samples a second, unsigned 8-bit.  Envelopes and sweeps move in steps of 3.2 ms, as in the original. */
#define SND_RATE 11111                    /* Sound Blaster time constant 166 */
static struct{int mode,n;u8 up[4],env[4];int v[4];u32 f[4],ph[4],lfo[4],alfo[4];u8 r[26];u32 scale;u32 rnd;int left,frac;s32 low;}C;
static volatile u8 snd_hush; /* paused: silence, and everything waits */
static volatile u16 snd_mask;static volatile u8 snd_mode;static u8 snd_regs[26]; /* what the game has asked for since the last block */
static const u8 GROUP[17]={0,1,2,4,6,8,10,11,12,13,14,16,18,20,21,24,26};
static signed char SIN[256];
static void snd_init(void){ /* quarter wave by the parabola x(1-x) with a correction: within 1 step of a sine */
  for(int i=0;i<64;i++){s32 x=i*512,p=(x*(65536-x))>>14;        /* 4x(1-x), 16 bits */
    s32 s=(s32)(((u32)p*50790u>>16)+(((u32)(p>>1)*(u32)(p>>1)>>14)*14746u>>16));int q=(s*127+32768)>>16;
    SIN[i]=q;SIN[i+128]=-q;SIN[128-i]=q;if(i)SIN[256-i]=-q;}
  SIN[64]=127;SIN[192]=-127;
  memset(&C,0,sizeof C);C.mode=2;C.n=3;C.scale=48150;C.rnd=0x1234;}
/* called from the game's sound calls; the generator picks the changes up at its next block */
static void snd_set_mode(int m){snd_mask=0;snd_mode=m;}
static void snd_write(u16 mask,const u8*g){for(int b=0;b<16;b++)if(mask>>b&1)for(int i=GROUP[b];i<GROUP[b+1];i++)snd_regs[i]=g[i];snd_mask|=mask;}
static void snd_take(void){ /* interrupts off */
  if(snd_mode){memset(C.r,0,26);memset(C.f,0,sizeof C.f);memset(C.v,0,sizeof C.v);memset(C.env,0,4);
    C.mode=snd_mode;C.n=C.mode==1?4:3;C.scale=C.mode==1?58005:48150;snd_mode=0;} /* 2^32 / (SND_RATE * 6.664 or 8.0282) */
  u16 m=snd_mask;snd_mask=0;if(!m)return;
  for(int b=0;b<16;b++)if(m>>b&1){for(int i=GROUP[b];i<GROUP[b+1];i++)C.r[i]=snd_regs[i];
    if(b>=2&&b<=5&&b-2<C.n)C.f[b-2]=C.r[2*b-2]|C.r[2*b-1]<<8;
    if(b>=6&&b<=9)C.v[b-6]=C.r[b+4];
    if(!b)for(int k=0;k<4;k++){C.env[k]=C.r[0]>>(2*k)&1;C.up[k]=1;}}}
static void snd_step(void){u8*r=C.r;for(int k=0;k<C.n;k++){
  if(C.env[k]){int a=r[14+2*k],d=r[15+2*k];if(C.up[k]){if(C.v[k]+a>255)C.up[k]=0;else C.v[k]+=a;}else if(C.v[k]<d||!d)C.env[k]=0;else C.v[k]-=d;}
  if(k<2&&r[1]>>(6+k)&1)C.f[k]=(C.f[k]+(r[22+2*k]|r[23+2*k]<<8))&0xFFFF;}}
/* pitch and loudness of a voice now; the two slow oscillators move on by n samples.  1/.8192/SND_RATE*2^32 = 471859 */
static u32 snd_pitch(int k,int n){u32 f=C.f[k];
  if(k<2&&C.r[1]>>(4+k)&1){C.lfo[k]+=C.r[22+2*k]*471859u*n;f=(f&0xFF00)|(128+SIN[C.lfo[k]>>24]);}return f;}
static int snd_loud(int k,int n){if(C.r[1]>>k&1){C.alfo[k]+=C.r[14+2*k]*471859u*n;return 64+(SIN[C.alfo[k]>>24]>>1);}return C.v[k];}
static void snd_render(u8*out,int count){static s16 mix[40];
  if(snd_hush){while(count--)*out++=128;return;}
  while(count>0){
    if(C.left<=0){snd_step();C.frac+=36408;C.left=35+(C.frac>>16);C.frac&=0xFFFF;} /* 3.2 ms = 35.5555 samples */
    int n=C.left;if(n>count)n=count;if((C.r[1]&0x3F)&&n>8)n=8;
    for(int i=0;i<n;i++)mix[i]=0;
    for(int k=0;k<C.n;k++){int v=snd_loud(k,n);u32 f=snd_pitch(k,n),ph=C.ph[k];
      u8 hiss=0,m=255;if(C.mode==2&&k<2){hiss=C.r[8+k];m=C.r[20+k];}
      if(!v)continue;
      if(hiss){u32 rnd=C.rnd;for(int i=0;i<n;i++){rnd=(rnd>>1)^((rnd&1)?0xB400:0);u32 g=f^(rnd&hiss)<<8;if(g>0x7FFF)g=0xFFFF-g;ph+=g*C.scale;mix[i]+=SIN[(ph>>24)&m]*v>>4;}C.rnd=rnd;}
      else{if(f>0x7FFF)f=0xFFFF-f;if(!f)continue;u32 d=f*C.scale;for(int i=0;i<n;i++){ph+=d;mix[i]+=SIN[(ph>>24)&m]*v>>4;}}
      C.ph[k]=ph;}
    s32 a=C.low;int q=C.n==4?64:85;
    for(int i=0;i<n;i++){a+=(mix[i]*q-a)*3>>2;*out++=128+(a>>12);} /* the original's output filter, roughly */
    C.low=a;C.left-=n;count-=n;}}
