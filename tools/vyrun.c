/* vyrun - run vyper.img headless: a small 80186 interpreter plus high-level
 * stand-ins for the Mindset BIOS calls the game uses.  No ROMs are needed.
 *
 *   vyrun image outdir frames [script]
 * script: space separated  frame:cmd   cmd = key=HH | joy=UDLR12 | joy=- | shot=name | poke=SEG:OFS=VAL
 *   | go=OFS (jump there the next time the main loop starts)
 * Writes outdir/name.raw (64000 pixels + 16 palette words) and
 * outdir/sound.log ("frame mask r0..r25", one line per SET SOUND REGISTERS).
 * This is a checking tool, not an accurate emulator: timing is approximate.
 * port/player.c includes this file (with VYPER_PLAYER defined) to make the playable version. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../port/font.h"
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int16_t s16; typedef int32_t s32;
static u8 M[0x100010]; static u16 R[8], S[4], IP; enum {AX,CX,DX,BX,SP,BP,SI,DI}; enum {ES,CS,SS,DS};
static int CF,PF,AF,ZF,SF,TF,IF_,DF,OF;
static u8 *img; static long imglen; static FILE *slog; static const char *outdir;
static long frame; static int in_isr; static u16 isr_o, isr_s;
/* Estimated time in 6 MHz CPU clocks; only the player uses it to pace the game. */
static uint64_t clk, gcp_done; static unsigned clkq;
/* Book clock counts times n/4, for instruction fetch and memory refresh; BIOS set-up work is scaled by BIOS_SCALE. */
#ifndef CPU_QUARTERS
#define CPU_QUARTERS 5
#endif
#ifndef BIOS_SCALE
#define BIOS_SCALE 2.5 /* a real Mindset redraws Vyper about every 6 fields */
#endif
static int block_keys, gfx_on, scrpos=0x8b;
static void (*on_sound)(int mode,u16 mask,const u8*regs);
static int mode=1, rop, trans, active, flip_pending, border; static u16 pal[17];
static u32 dst; static int dstw=80, dsth=200, cx0,cx1=319,cy0,cy1=199;
static int joy=0x3f; static int keys[64], nk; static int unk[65536];
static u32 lin(u16 s,u16 o){return (((u32)s<<4)+o)&0xFFFFF;}
static u8 r8(u16 s,u16 o){return M[lin(s,o)];}
static void w8(u16 s,u16 o,u8 v){M[lin(s,o)]=v;}
static u16 r16(u16 s,u16 o){return r8(s,o)|r8(s,o+1)<<8;}
static void w16(u16 s,u16 o,u16 v){w8(s,o,v);w8(s,o+1,v>>8);}
static u8 gb(int r){return r<4?R[r]:R[r-4]>>8;}
static void sb(int r,u8 v){if(r<4)R[r]=(R[r]&0xff00)|v;else R[r-4]=(R[r-4]&0xff)|v<<8;}
static void push(u16 v){R[SP]-=2;w16(S[SS],R[SP],v);} static u16 pop(void){u16 v=r16(S[SS],R[SP]);R[SP]+=2;return v;}
static u16 fl(void){return CF|2|PF<<2|AF<<4|ZF<<6|SF<<7|TF<<8|IF_<<9|DF<<10|OF<<11;}
static void sfl(u16 f){CF=f&1;PF=f>>2&1;AF=f>>4&1;ZF=f>>6&1;SF=f>>7&1;TF=0;IF_=f>>9&1;DF=f>>10&1;OF=f>>11&1;}
static void die(const char*m){fprintf(stderr,"%s at %04x:%04x frame %ld\n",m,S[CS],IP,frame);if(slog)fclose(slog);exit(2);}

/* ---- graphics ---- */
static int bpp(void){return mode==2?4:mode==1?2:1;}
static int rot(void){return 0;}
static int gp(u32 b,int stride,int x,int y){int n=bpp(),p=8/n;u8 v=M[(b+y*stride+x/p)&0xFFFFF];return v>>(8-n-(x%p)*n)&((1<<n)-1);}
static void pp(int x,int y,int c){
  if(x<cx0||x>cx1||y<cy0||y>cy1)return; int n=bpp(),p=8/n,m=(1<<n)-1; if(x<0||y<0||y>=dsth||x/p>=dstw)return;
  if(trans&&!c)return; u8*q=&M[(dst+y*dstw+x/p)&0xFFFFF];int sh=8-n-(x%p)*n;int d=*q>>sh&m,s=(rop&4)?~c&m:c;
  switch(rop&3){case 0:d=s;break;case 1:d&=s;break;case 2:d|=s;break;case 3:d^=s;}
  *q=(*q&~(m<<sh))|d<<sh;}
static int pat(u16 w,int x){int n=bpp();int b=(x*n)%16;u16 v=w>>8|w<<8;return v>>(16-n-b)&((1<<n)-1);}
static void line(int x,int y,int X,int Y,int c){int dx=abs(X-x),dy=-abs(Y-y),a=x<X?1:-1,b=y<Y?1:-1,e=dx+dy;long g=0;
  for(;g++<70000;){pp(x,y,c);if(x==X&&y==Y)break;int f=2*e;if(f>=dy){e+=dy;x+=a;}if(f<=dx){e+=dx;y+=b;}}}
/* The blitter runs beside the CPU: a new command waits for the previous one.  4 clocks per 16-bit bus access. */
static void gcp(int setup,long ops){clk+=(int)(setup*BIOS_SCALE);if(clk<gcp_done)clk=gcp_done;gcp_done=clk+ops*4;}
static long words(int w){return w<=0?0:(w*bpp()+15)/16+1;}
static u8 curx[8],cury[8];
static void text(void){int ah=R[AX]>>8,al=R[AX]&255,pg=R[BX]>>8&7;
  if(ah==2){curx[pg]=R[DX]&255;cury[pg]=R[DX]>>8;clk+=300;return;}
  if(ah!=0xE&&ah!=0xA)return;
  if(!gfx_on)return;
  int n=bpp(),col=R[BX]&((1<<n)-1),st=mode==2?160:80;u32 b=pg==3?0xBBE80:0xB8000;
  for(int k=ah==0xA?R[CX]:1,q=0;q<k;q++)for(int y=0;y<8;y++)for(int x=0;x<8;x++){int X=(curx[pg]+q)*8+x,Y=cury[pg]*8+y;if(X>319||Y>199)continue;
    int p=8/n,sh=8-n-(X%p)*n;u8*d=&M[(b+Y*st+X/p)&0xFFFFF];*d=(*d&~(((1<<n)-1)<<sh))|((FONT[al&127][y]>>(7-x)&1)?col:0)<<sh;}
  clk+=2500;if(ah==0xE)curx[pg]++;}
static void shot(const char*n){char f[512];snprintf(f,sizeof f,"%s/%s.raw",outdir,n);FILE*o=fopen(f,"wb");
  u32 b=active?0xBBE80:0xB8000;int st=mode==2?160:80;for(int y=0;y<200;y++)for(int x=0;x<320;x++)fputc(gp(b,st,x,y),o);
  for(int i=0;i<17;i++){fputc(pal[i],o);fputc(pal[i]>>8,o);}fclose(o);}
#ifndef SKIP_DRAW /* port/bot.c leaves out drawing in its trial flights; the clock counts all the same */
#define SKIP_DRAW 0
#endif
static void gfx(void){
  int ah=R[AX]>>8,al=R[AX]&255,n=R[CX];s16 ox=R[SI],oy=R[DI];u16 e=S[ES],b=R[BX];
  switch(ah){
  case 0:gfx_on=1;mode=al;gcp(800,16000);memset(M+0xB8000,0,0x8000);active=0;flip_pending=0;dst=0xB8000;dstw=mode==2?160:80;dsth=200;cx0=cy0=0;cx1=319;cy1=199;rop=trans=0;break;
  case 1:sb(0,mode);R[BX]=0x4008|(active<<10);R[CX]=bpp();break;
  case 2:trans=R[BX]>>8;rop=R[BX]&7;break;
  case 4:clk+=250;dst=lin(e,b);dstw=R[CX];dsth=R[DX];cx0=cy0=0;cx1=dstw*8/bpp()-1;cy1=dsth-1;break;
  case 8:for(int k=0;k<n;k++,b+=20){s16 w[10];for(int i=0;i<10;i++)w[i]=r16(e,b+2*i);u32 s=lin(w[1],w[0]);gcp(500,3*words(w[7])*(w[8]>0?w[8]:0));
     if(!SKIP_DRAW)for(int y=0;y<w[8];y++)for(int x=0;x<w[7];x++){int sy=(R[DX]&1)?w[8]-1-y:y;
       int c=gp(s,w[2],w[3]+x,w[4]+sy)&pat(w[9],x);pp(ox+w[5]+x,oy+w[6]+y,c);}}break;
  case 9:for(int k=0;k<n;k++,b+=10){s16 w[5];for(int i=0;i<5;i++)w[i]=r16(e,b+2*i);
     int x0=ox+w[1],y0=oy+w[2],x1=x0+w[3],y1=y0+w[4];if(x0<cx0)x0=cx0;if(y0<cy0)y0=cy0;if(x1>cx1+1)x1=cx1+1;if(y1>cy1+1)y1=cy1+1;gcp(400,y1>y0?3*words(x1-x0)*(y1-y0):0);
     if(!SKIP_DRAW)for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)pp(x,y,pat(w[0],x));}break;
  case 0xA:border=al&15;for(int i=0;i<n&&R[DX]+i<17;i++)pal[R[DX]+i]=r16(e,b+2*i);break;
  case 0xD:{int c=R[DX]&255,m=R[DX]>>8,st=(m&1)?2:1;for(int k=0;k+1<n;k+=st){gcp(900,600);if(!SKIP_DRAW)
     line(ox+(s16)r16(e,b+4*k),oy+(s16)r16(e,b+4*k+2),ox+(s16)r16(e,b+4*k+4),oy+(s16)r16(e,b+4*k+6),c);}}break;
  case 0xE:R[BX]=0xB800;R[DX]=0xBBE8;R[CX]=16000;break;
  case 0xF:isr_o=b;isr_s=e;break;
  case 0x11:flip_pending=1;break;
  case 0x14: /* as the game uses it: x = SI..DI, y = CX..DX */ cx0=(s16)R[SI];cx1=(s16)R[DI];cy0=(s16)R[CX];cy1=(s16)R[DX];break;
  case 0x15:R[SI]=cx0;R[DI]=cx1;R[CX]=cy0;R[DX]=cy1;break;
  case 0x16:break;
  case 0x19:if(!SKIP_DRAW){double px[64],py[64];for(int i=0;i<n;i++){px[i]=ox+(s16)r16(e,b+4*i);py[i]=oy+(s16)r16(e,b+4*i+2);}
     for(int y=cy0;y<=cy1;y++){double xs[64];int q=0;for(int i=0;i<n;i++){int j=(i+1)%n;double a=py[i],c=py[j];if((a<=y&&c>y)||(c<=y&&a>y))xs[q++]=px[i]+(y-a)*(px[j]-px[i])/(c-a);}
       for(int i=0;i<q;i++)for(int j=i+1;j<q;j++)if(xs[j]<xs[i]){double t=xs[i];xs[i]=xs[j];xs[j]=t;}
       for(int i=0;i+1<q;i+=2)for(int x=(int)xs[i];x<=(int)xs[i+1]&&x<=cx1;x++)if(x>=cx0)pp(x,y,((x+y)&1)?R[DX]>>8:R[DX]&255);}}break;
  case 0x1A:if(!SKIP_DRAW)for(int k=0;k<n;k++,b+=16){s16 w[8];for(int i=0;i<8;i++)w[i]=r16(e,b+2*i);double rx=w[2],ry=w[3];
     for(int y=-w[3];y<=w[3];y++)for(int x=-w[2];x<=w[2];x++){double u=rx?x/(rx+.5):0,v=ry?y/(ry+.5):0;if(u*u+v*v<=1){int X=ox+w[0]+x,Y=oy+w[1]+y;pp(X,Y,((X+Y)&1)?R[DX]>>8:R[DX]&255);}}}
     break;
  case 0x1E:gcp(400,dstw*dsth);for(int i=0;i<dstw*dsth;i+=2){M[dst+i]=b;M[dst+i+1]=b>>8;}break;
  default:unk[0xEF00|ah]++;}
}
/* Set so that the title music's delay loop gives the 0.154 s beat of two recordings of a real Mindset. */
#ifndef INT16_CLOCKS
#define INT16_CLOCKS 148
#endif
static void trap(int v){clk+=47;int ah=R[AX]>>8,al=R[AX]&255;
  switch(v){
  case 0xEF:gfx();return;
  case 0xEE:if(ah==0x1F){clk+=600;R[AX]=joy|0x3f00;R[BX]=R[CX]=R[DX]=R[SI]=0;}
    else if(ah==0x25&&on_sound){u8 g[26];for(int i=0;i<26;i++)g[i]=r8(S[ES],R[SI]+i);clk+=900;on_sound(0,R[BX],g);}
    else if(ah==0x24&&on_sound)on_sound(R[BX]&255,0,0);
    else if(ah==3)scrpos=al;
    else if(ah==0x25){if(slog)fprintf(slog,"%ld %04x",frame,R[BX]);for(int i=0;slog&&i<26;i++)fprintf(slog," %02x",r8(S[ES],R[SI]+i));if(slog)fputc('\n',slog);}
    else if(ah!=2&&ah!=6&&ah!=7&&ah!=0x24)unk[0xEE00|ah]++;
    return;
  case 0x13:if(ah==2){int t=R[CX]>>8,s=R[CX]&63;u32 o=R[BX];long l=t==0?(s==12?9:s-1):t*9+s;
      if(t==0&&s==10)die("bad sector");for(int i=0;i<al*512;i++)w8(S[ES],o+i,l*512+i<imglen?img[l*512+i]:0);}clk+=al*(u32)132000;CF=0;R[AX]&=255;return; /* 22 ms a sector */
  case 0x10:text();return;
  case 0x16:if(ah==0&&!nk&&block_keys){IP-=2;clk+=600;return;}
    clk+=INT16_CLOCKS;if(ah==1){ZF=nk==0;if(nk)R[AX]=keys[0];}else{if(nk){R[AX]=keys[0];memmove(keys,keys+1,--nk*sizeof*keys);}else R[AX]=0;}return;
  default:if(v<8&&(r16(0,v*4)|r16(0,v*4+2))){push(fl());push(S[CS]);push(IP);IF_=0;IP=r16(0,v*4);S[CS]=r16(0,v*4+2);return;}
    unk[0x2100|v]++;}}
/* ---- cpu ---- */
static int even(u32 v){v&=255;v^=v>>4;v^=v>>2;v^=v>>1;return !(v&1);}
static void szp(u32 v,int w){v&=w?0xffff:0xff;ZF=!v;SF=v>>(w?15:7)&1;PF=even(v);}
static u32 alu(int op,u32 a,u32 b,int w){u32 m=w?0xffff:0xff,h=w?0x8000:0x80,r=0;int c=0;switch(op){
  case 2:c=CF;case 0:r=a+b+c;CF=r>m;OF=((a^r)&(b^r)&h)!=0;AF=((a^b^r)>>4)&1;break;
  case 3:c=CF;case 5:case 7:r=a-b-c;CF=(b+c)>a;OF=((a^b)&(a^r)&h)!=0;AF=((a^b^r)>>4)&1;break;
  case 1:r=a|b;CF=OF=0;break;case 4:r=a&b;CF=OF=0;break;case 6:r=a^b;CF=OF=0;}
  r&=m;szp(r,w);return r;}
static int segp,mod,reg,rm;static u16 es_,eo;
static u8 f8(void){return r8(S[CS],IP++);} static u16 f16(void){u16 v=f8();return v|f8()<<8;}
static void ea(void){u8 m=f8();mod=m>>6;reg=m>>3&7;rm=m&7;if(mod==3)return;int s=DS;u16 o=0;switch(rm){
  case 0:o=R[BX]+R[SI];break;case 1:o=R[BX]+R[DI];break;case 2:o=R[BP]+R[SI];s=SS;break;case 3:o=R[BP]+R[DI];s=SS;break;
  case 4:o=R[SI];break;case 5:o=R[DI];break;case 6:if(mod==0)o=f16();else{o=R[BP];s=SS;}break;case 7:o=R[BX];}
  if(mod==1)o+=(int8_t)f8();else if(mod==2)o+=f16();eo=o;es_=S[segp>=0?segp:s];}
static u32 ge(int w){return mod==3?(w?R[rm]:gb(rm)):w?r16(es_,eo):r8(es_,eo);}
static void se(int w,u32 v){if(mod==3){if(w)R[rm]=v;else sb(rm,v);}else if(w)w16(es_,eo,v);else w8(es_,eo,v);}
static u32 gr(int w,int r){return w?R[r]:gb(r);} static void sr(int w,int r,u32 v){if(w)R[r]=v;else sb(r,v);}
static u32 shf(int op,u32 v,int n,int w){u32 m=w?0xffff:0xff,h=w?0x8000:0x80;n&=31;int n0=n;u32 o=v;while(n--){int c;switch(op){
  case 0:c=(v&h)!=0;v=(v<<1|c)&m;CF=c;break;case 1:c=v&1;v=v>>1|(c?h:0);CF=c;break;
  case 2:c=(v&h)!=0;v=(v<<1|CF)&m;CF=c;break;case 3:c=v&1;v=v>>1|(CF?h:0);CF=c;break;
  case 4:case 6:CF=(v&h)!=0;v=v<<1&m;break;case 5:CF=v&1;v>>=1;break;case 7:CF=v&1;v=v>>1|(v&h);}}
  if(n0){OF=((o^v)&h)!=0;if(op>=4)szp(v,w);}return v;}
static int cond(int c){int r;switch(c>>1){case 0:r=OF;break;case 1:r=CF;break;case 2:r=ZF;break;case 3:r=CF|ZF;break;case 4:r=SF;break;case 5:r=PF;break;case 6:r=SF!=OF;break;default:r=ZF||SF!=OF;}return r^(c&1);}
static void str1(int c){clk+=10;int w=c&1,d=(DF?-1:1)*(w?2:1);u16 s=S[segp>=0?segp:DS];u32 a,b;switch(c&0xfe){
  case 0xA4:if(w)w16(S[ES],R[DI],r16(s,R[SI]));else w8(S[ES],R[DI],r8(s,R[SI]));R[SI]+=d;R[DI]+=d;break;
  case 0xA6:a=w?r16(s,R[SI]):r8(s,R[SI]);b=w?r16(S[ES],R[DI]):r8(S[ES],R[DI]);alu(7,a,b,w);R[SI]+=d;R[DI]+=d;break;
  case 0xAA:if(w)w16(S[ES],R[DI],R[AX]);else w8(S[ES],R[DI],R[AX]);R[DI]+=d;break;
  case 0xAC:if(w)R[AX]=r16(s,R[SI]);else sb(0,r8(s,R[SI]));R[SI]+=d;break;
  case 0xAE:a=w?R[AX]:R[AX]&255;b=w?r16(S[ES],R[DI]):r8(S[ES],R[DI]);alu(7,a,b,w);R[DI]+=d;}}
/* rough 80186 clock counts */
static int cost(u8 c){u8 m=r8(S[CS],IP);int mem=(m>>6)!=3,r=m>>3&7,w=c&1;
  if(c<0x40&&(c&7)<6)return (c&7)>3?4:mem?10:3;
  if(c<0x20)return 10; if(c>=0x40&&c<0x50)return 3; if(c>=0x50&&c<0x60)return 10; if(c>=0x70&&c<0x80)return 4;
  if(c>=0xb0&&c<0xc0)return 4; if(c>=0x91&&c<0x98)return 3;
  switch(c){case 0x80:case 0x81:case 0x83:return mem?16:4;case 0x84:case 0x85:return mem?10:3;case 0x86:case 0x87:return mem?17:4;
  case 0x88:case 0x89:case 0x8c:return mem?12:2;case 0x8a:case 0x8b:case 0x8e:return mem?9:2;case 0x8d:return 6;
  case 0xa0:case 0xa1:case 0xa2:case 0xa3:return 9;case 0xc0:case 0xc1:return 5+(r8(S[CS],IP+1)&31)+(mem?12:0);
  case 0xd0:case 0xd1:return mem?15:2;case 0xd2:case 0xd3:return 5+(R[CX]&31)+(mem?12:0);
  case 0xc3:return 16;case 0xcb:return 22;case 0xc6:case 0xc7:return 12;case 0xe2:return 15;case 0xe3:return 10;
  case 0xe8:return 15;case 0xe9:case 0xeb:case 0xea:return 14;
  case 0xf6:case 0xf7:return r<4?(mem?10:4):r<6?(w?36:27)+(mem?5:0):(w?50:35)+(mem?5:0);case 0xfe:case 0xff:return mem?15:3;}
  return 4;}
static void step(void){segp=-1;int rep=0;u8 c;for(;;){c=f8();if(c==0x26||c==0x2e||c==0x36||c==0x3e)segp=c>>3&3;else if(c==0xf2||c==0xf3)rep=c;else if(c!=0xf0)break;}
  clkq+=cost(c)*CPU_QUARTERS;clk+=clkq>>2;clkq&=3;
  int w=c&1;u32 a,b,r;
  if(c<0x40&&(c&7)<6){int op=c>>3;if((c&7)<4){ea();if(c&2){r=alu(op,gr(w,reg),ge(w),w);if(op!=7)sr(w,reg,r);}else{r=alu(op,ge(w),gr(w,reg),w);if(op!=7)se(w,r);}}
    else{b=w?f16():f8();r=alu(op,gr(w,0),b,w);if(op!=7)sr(w,0,r);}return;}
  if(c<0x20&&(c&7)>5){if(c&1)S[c>>3]=pop();else push(S[c>>3]);return;}
  if(c>=0x40&&c<0x50){int o=CF;R[c&7]=alu(c<0x48?0:5,R[c&7],1,1);CF=o;return;}
  if(c>=0x50&&c<0x58){push(R[c&7]);return;} if(c>=0x58&&c<0x60){R[c&7]=pop();return;}
  if(c>=0x70&&c<0x80){int8_t d=f8();if(cond(c&15)){IP+=d;clk+=9;}return;}
  if(c>=0xb0&&c<0xb8){sb(c&7,f8());return;} if(c>=0xb8&&c<0xc0){R[c&7]=f16();return;}
  if(c>=0x91&&c<0x98){a=R[AX];R[AX]=R[c&7];R[c&7]=a;return;}
  if((c>=0xA4&&c<=0xA7)||(c>=0xAA&&c<=0xAF)){if(!rep)str1(c);else while(R[CX]){R[CX]--;str1(c);if(((c&0xfe)==0xA6||(c&0xfe)==0xAE)&&ZF!=(rep==0xf3))break;}return;}
  switch(c){
  case 0x80:case 0x81:case 0x83:ea();b=c==0x81?f16():c==0x83?(u16)(int8_t)f8():f8();r=alu(reg,ge(w),b,w);if(reg!=7)se(w,r);return;
  case 0x84:case 0x85:ea();alu(4,ge(w),gr(w,reg),w);return;
  case 0x86:case 0x87:ea();a=ge(w);se(w,gr(w,reg));sr(w,reg,a);return;
  case 0x88:case 0x89:ea();se(w,gr(w,reg));return; case 0x8a:case 0x8b:ea();sr(w,reg,ge(w));return;
  case 0x8c:ea();se(1,S[reg&3]);return; case 0x8e:ea();S[reg&3]=ge(1);return; case 0x8d:ea();R[reg]=eo;return;
  case 0x90:return; case 0x98:R[AX]=(int8_t)R[AX];return; case 0x99:R[DX]=R[AX]&0x8000?0xffff:0;return;
  case 0x9c:push(fl());return; case 0x9d:sfl(pop());return;
  case 0xa0:case 0xa1:a=f16();sr(w,0,w?r16(S[segp>=0?segp:DS],a):r8(S[segp>=0?segp:DS],a));return;
  case 0xa2:case 0xa3:a=f16();if(w)w16(S[segp>=0?segp:DS],a,R[AX]);else w8(S[segp>=0?segp:DS],a,R[AX]);return;
  case 0xa8:alu(4,R[AX]&255,f8(),0);return; case 0xa9:alu(4,R[AX],f16(),1);return;
  case 0xc0:case 0xc1:case 0xd0:case 0xd1:case 0xd2:case 0xd3:ea();a=ge(w);b=c<0xd0?f8():c<0xd2?1:(R[CX]&255);se(w,shf(reg,a,b,w));return;
  case 0xc3:IP=pop();return; case 0xcb:IP=pop();S[CS]=pop();return; case 0xcf:IP=pop();S[CS]=pop();sfl(pop());return;
  case 0xc6:case 0xc7:ea();se(w,w?f16():f8());return; case 0xcd:trap(f8());return;
  case 0xe0:case 0xe1:case 0xe2:case 0xe3:{int8_t d=f8();int t;if(c==0xe3)t=!R[CX];else{R[CX]--;t=R[CX]&&(c==0xe2||ZF==(c&1));}if(t)IP+=d;return;}
  case 0xe8:a=f16();push(IP);IP+=a;return; case 0xe9:a=f16();IP+=a;return; case 0xeb:{int8_t d=f8();IP+=d;return;}
  case 0xea:a=f16();S[CS]=f16();IP=a;return;
  case 0xf8:CF=0;return; case 0xf9:CF=1;return; case 0xfa:IF_=0;return; case 0xfb:IF_=1;return; case 0xfc:DF=0;return; case 0xfd:DF=1;return;
  case 0xf6:case 0xf7:ea();a=ge(w);switch(reg){case 0:alu(4,a,w?f16():f8(),w);return;case 2:se(w,~a);return;case 3:r=alu(5,0,a,w);se(w,r);return;
    case 4:if(w){r=R[AX]*a;R[AX]=r;R[DX]=r>>16;CF=OF=R[DX]!=0;}else{R[AX]=(R[AX]&255)*a;CF=OF=R[AX]>255;}return;
    case 5:if(w){s32 q=(s16)R[AX]*(s16)a;R[AX]=q;R[DX]=q>>16;CF=OF=q!=(s16)q;}else{R[AX]=(int8_t)R[AX]*(int8_t)a;CF=OF=(s16)R[AX]!=(int8_t)R[AX];}return;
    case 6:if(w){u32 n=(u32)R[DX]<<16|R[AX];if(!a||n/a>0xffff){trap(0);return;}R[AX]=n/a;R[DX]=n%a;}else{u16 n=R[AX];if(!a||n/a>255){trap(0);return;}R[AX]=(n%a)<<8|n/a;}return;
    case 7:if(w){s32 n=(s32)((u32)R[DX]<<16|R[AX]);s32 d=(s16)a;if(!d||(d==-1&&n==INT32_MIN)||n/d>32767||n/d<-32768){trap(0);return;}R[AX]=n/d;R[DX]=n%d;}
      else{s16 n=R[AX];int d=(int8_t)a;if(!d||n/d>127||n/d<-128){trap(0);return;}R[AX]=(u8)(n%d)<<8|(u8)(n/d);}return;}break;
  case 0xfe:case 0xff:ea();if(reg<2){int o=CF;r=alu(reg?5:0,ge(w),1,w);se(w,r);CF=o;return;}
    if(reg==2){a=ge(1);push(IP);IP=a;return;}if(reg==4){IP=ge(1);return;}if(reg==6){push(ge(1));return;}break;}
  IP--;die("bad opcode");}

/* sfx=N: run the game's own sound engine on each of the sounds 1-23 alone and log what it
 * sends to the sound chip, one engine tick (6 display interrupts) per line: "sound tick mask r0..r25" */
static void sfx(void){char p[512];snprintf(p,sizeof p,"%s/sfx.log",outdir);FILE*o=fopen(p,"w"),*old=slog;u16 d=0xa28;
  static u8 sv[sizeof M];u16 sr_[8],ss_[4],sip=IP;long fr0=frame;memcpy(sv,M,sizeof M);memcpy(sr_,R,sizeof sr_);memcpy(ss_,S,sizeof ss_);slog=o;
  for(int k=1;k<24;k++){memcpy(M,sv,sizeof M);nk=0;
    w16(d,0x55b2,100);w16(d,0x55b4,90);for(int a=0x55bc;a<=0x55c0;a+=2)w16(d,a,0);w16(d,0x55d8,0);
    for(int a=0;a<26;a++)w8(0x18f3,0x288e + a,0);
    w16(d,0x5570,1);w16(d,0x55ac,0);w16(d,0x55a8,0);w16(d,0x5532,99);w16(d,0x55ca,0);w16(d,0x55cc,0);
    w16(d,0x55d4,0xc0);w16(d,0x55d6,0x40c0); /* typical values for the two distance-controlled hums */
    for(int t=0;t<200;t++){w16(d,0x54be,6);
      if(!t){w16(d,k<17?0x55ca:0x55cc,1<<((k-1)&15));}
      fprintf(o,"%d ",k);frame=t;push(0xF000);push(0xFFF0);S[CS]=0x110;IP=0x294d;
      long g=0;while(!(S[CS]==0xF000&&IP==0xFFF0)){step();if(++g>5000000)die("sfx stuck");}
      if(!r16(d,0x55bc)&&!r16(d,0x55be)&&!r16(d,0x55c0)&&t)break;}}
  fclose(o);slog=old;frame=fr0;memcpy(M,sv,sizeof M);memcpy(R,sr_,sizeof sr_);memcpy(S,ss_,sizeof ss_);IP=sip;}

#ifndef VYPER_PLAYER
int main(int n,char**v){if(n<4){fprintf(stderr,"vyrun image outdir frames [script]\n");return 1;}
  FILE*f=fopen(v[1],"rb");if(!f)return 1;fseek(f,0,2);imglen=ftell(f);rewind(f);img=malloc(imglen);fread(img,1,imglen,f);fclose(f);
  outdir=v[2];char p[512];snprintf(p,sizeof p,"%s/sound.log",outdir);slog=fopen(p,"w");long N=atol(v[3]);char*sc=n>4?v[4]:"";
  long ipf=getenv("IPF")?atol(getenv("IPF")):9000;
  memcpy(M+0x7C00,img,512);S[CS]=0x7c0;IP=0;S[SS]=0;R[SP]=0x500;IF_=1;M[0xFFFF0]=0x90;
  for(frame=0;frame<N;frame++){
    for(char*q=sc;*q;){long fr=strtol(q,&q,10);char cmd[64]={0};if(*q==':')q++;int k=0;while(*q&&*q!=' '&&k<63)cmd[k++]=*q++;while(*q==' ')q++;
      if(fr!=frame)continue;if(!strncmp(cmd,"key=",4))keys[nk++]=strtol(cmd+4,0,16);else if(!strncmp(cmd,"shot=",5))shot(cmd+5);
      else if(!strncmp(cmd,"sfx",3))sfx();
      else if(!strncmp(cmd,"joy=",4)){joy=0x3f;for(char*j=cmd+4;*j;j++){char*z=strchr("UDLR12",*j);if(z)joy&=~(1<<(z-"UDLR12"));}}
      else if(!strncmp(cmd,"poke=",5)){unsigned s,o,x;sscanf(cmd+5,"%x:%x=%x",&s,&o,&x);w16(s,o,x);}
      else if(!strncmp(cmd,"go=",3)){long g=0;while(!(S[CS]==0x110&&IP==0x0a)&&g++<400000000){step();if(S[CS]==0x110&&M[lin(0xa28,0x5532)]==1)w16(0xa28,0x5532,99);}IP=strtol(cmd+3,0,16);}}
    for(long i=0;i<ipf;i++)step();
    for(int g=0;g<200000&&!IF_;g++)step();
    if(flip_pending){active^=1;flip_pending=0;}
    if(isr_o|isr_s){u16 sip=IP,scs=S[CS],ssp=R[SP];push(0xF000);push(0xFFF0);IP=isr_o;S[CS]=isr_s;long g=0;
      while(!(S[CS]==0xF000&&IP==0xFFF0)){step();if(++g>5000000)die("isr stuck");}IP=sip;S[CS]=scs;if(R[SP]!=ssp)die("isr stack");}
  }
  for(int i=0;i<65536;i++)if(unk[i])fprintf(stderr,"note: int %02x ah=%02x x%d\n",i>>8,i&255,unk[i]);
  u16 d=0xa28;printf("cs:ip %04x:%04x state %d sector %d score %d fuel %d targets %04x\n",S[CS],IP,r16(d,0x54d0),(s16)r16(d,0x556a),r16(d,0x551e),(s16)r16(d,0x54fe),r16(d,0x5502));
  fclose(slog);return 0;}
#endif
