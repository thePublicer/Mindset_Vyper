/* Runs the game in the desktop player's machine and repeats every graphics call with the DOS code on a copy of memory.
 *   cc -O2 -o build/doscheck port/dos/check.c -lm && build/doscheck vyper.img [sectors]
 * Reports any call after which the two memories differ. */
#include "../machine.h"
#define line dos_line
#define DISKS 1
typedef uint64_t u64;
static u8 N[0x110000]; static u32 src_at,dst_at;
#define SRC(o) N[(src_at+(o))&0xFFFFF]
#define DST(o) N[(dst_at+(u16)(o))&0xFFFFF]
#define DST4(o) (*(u32*)&DST(o))
static void set_src(u32 a){src_at=a;} static void set_dst(u32 a){dst_at=a;}
#include "gfx.h"
static long calls[256],bad[256],total;
static void both(int vec){int ah=R[AX]>>8;Regs r={R[AX],R[BX],R[CX],R[DX],R[SI],R[DI],S[ES]};memcpy(N,M,0x100000);
  u16 was[4]={R[AX],R[BX],R[CX],R[DX]};
  if(vec==0xEF)gfx_call(&r);else text_call(&r);
  step();total++;int k=vec==0xEF?ah:128+ah;calls[k]++;
  int d=memcmp(N+0x600,M+0x600,0xC0000-0x600)!=0;
  if(vec==0xEF&&(ah==1||ah==0xE||ah==0x15))d|=ah==0xE?(r.cx!=R[CX]):(r.bx!=R[BX]||r.cx!=R[CX]||r.dx!=R[DX]||r.si!=R[SI]||r.di!=R[DI]);
  if(d&&bad[k]++<2){u32 i=0x600;long q=0;while(N[i]==M[i])i++;for(u32 j=i;j<0xC0000;j++)q+=N[j]!=M[j];
    printf("call %02x differs: first at %05x (%02x, should be %02x), %ld bytes; ax %04x bx %04x cx %04x dx %04x; rop %d trans %d stride %d\n",k,i,N[i],M[i],q,was[0],was[1],was[2],was[3],G.rop,G.trans,G.stride);
    u32 a=lin(r.es,was[1]);printf("   data:");for(int z=0;z<10;z++)printf(" %d",(s16)(M[a+2*z]|M[a+2*z+1]<<8));puts("");}}
static void field(void){while(clk<next_field){if(S[CS]==0x110&&!(in_isr&&0)){cheat_step();u8 a=r8(S[CS],IP),b=r8(S[CS],IP+1);if(a==0xCD&&(b==0xEF||b==0x10)){both(b);continue;}}
    if(in_isr&&S[CS]==0xF000&&IP==0xFFF0){IP=sIP;S[CS]=sCS;in_isr=0;continue;}step();}run_field();an=0;}
int main(int c,char**v){static u8 disk[DISK_SIZE];FILE*f=fopen(v[1],"rb");if(!f||fread(disk,1,DISK_SIZE,f)!=DISK_SIZE)return 1;
  boot(disk);G.page[0]=0xB8000;G.page[1]=0xBBE80;for(int i=0;i<360;i++)run_field();keys[nk++]=0x3920;while(!(S[CS]==0x110&&IP==0))step();
  G.mode=2;G.bits=4;G.dst=dst;G.stride=dstw;G.height=dsth;G.x0=cx0;G.x1=cx1;G.y0=cy0;G.y1=cy1;G.rop=rop;G.trans=trans;
  int last=c>2?atoi(v[2]):9;for(int i=0;i<900;i++)field();cheats=3;
  for(int s=0;s<last;s++){if(s){go_to_sector(s);}if(s==4)cheats=7;for(int i=0;i<900;i++){joy=0x3f&~(i/60%4==0?16:i/60%4==1?24:i/60%4==2?20:i/60%8==3?17:18);if(i==300)keys[nk++]=0x1970;if(i%200==0)keys[nk++]=0x3920;if(i==500)keys[nk++]=0x1c0d;field();}}
  for(long z=0;z<5000000&&!(IP==0x0a&&!in_isr);z++){if(in_isr&&S[CS]==0xF000){IP=sIP;S[CS]=sCS;in_isr=0;}if(clk>=next_field)field();else step();}
  if(last>8){go_to_sector(6);for(int i=0;i<300;i++)field();go_to_sector(8);for(int i=0;i<300;i++)field();want_gate=1;for(int i=0;i<1500;i++)field();keys[nk++]=0x1c0d;for(int i=0;i<300;i++)field();cheats=0;for(int i=0;i<4000;i++)field();}
  long b=0;for(int i=0;i<256;i++)if(calls[i]){printf("%s %02x: %ld calls, %ld wrong\n",i<128?"graphics":"text",i&127,calls[i],bad[i]);b+=bad[i];}
  printf("%ld calls, %ld wrong\n",total,b);return b!=0;}
