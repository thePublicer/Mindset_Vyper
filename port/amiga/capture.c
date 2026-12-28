/* Flies the game over one sector, from your own disk image, and writes what the Amiga prototype needs to repeat that flight.
 *   cc -O2 -o capture port/amiga/capture.c -lm && capture vyper.img sector outdir
 * outdir/flight.bin holds game data: it stays on your computer.
 * The flight has no enemies, target movement or crashes; those are skipped here, so that both sides draw the same thing. */
#include "../machine.h"
#define PICTURES 200
#define BOXES 198
static FILE*o;
static void p16(int v){fputc(v>>8&255,o);fputc(v&255,o);}
static void p32(u32 v){p16(v>>16);p16(v);}
static u16 d(int a){return r16(DATA,a);}
static s32 x32(int lo,int hi,int i){return (s32)((u32)d(hi+2*i)<<16|d(lo+2*i));}
static void planes(u16 w){int a=0,b=0;for(int x=0;x<16;x++){int c=pat(w,x);a=a<<1|(c&1);b=b<<1|(c>>1&1);}p16(a);p16(b);}
static void rows(FILE*f,u32 page,int y,int n){for(;n--;y++)for(int k=0;k<2;k++)for(int x=0;x<320;x+=8){int v=0;for(int i=0;i<8;i++)v=v<<1|(gp(page,80,x+i,y)>>k&1);fputc(v,f);}}
/* the sum the Amiga makes of the 150 lines of flight */
static u32 sum(u32 page){u32 s=0;for(int y=0;y<150;y++)for(int k=0;k<2;k++)for(int x=0;x<320;x+=32){u32 v=0;for(int i=0;i<32;i++)v=v<<1|(gp(page,80,x+i,y)>>k&1);s=(s<<1|s>>31)+v;}return s;}
int main(int c,char**v){static u8 disk[DISK_SIZE];char p[600];if(c<4){fprintf(stderr,"capture vyper.img sector outdir\n");return 1;}
  FILE*f=fopen(v[1],"rb");if(!f||fread(disk,1,DISK_SIZE,f)!=DISK_SIZE||!disk_known(disk,DISK_SIZE)){fprintf(stderr,"%s is not the Vyper disk\n",v[1]);return 1;}fclose(f);
  snprintf(p,sizeof p,"%s/flight.bin",v[3]);o=fopen(p,"wb");snprintf(p,sizeof p,"%s/ref.raw",v[3]);FILE*ref=fopen(p,"wb");if(!o||!ref)return 1;
  if(!fly_to(disk,atoi(v[2])))return 1;
  for(int i=0;i<4000&&(d(0x5570)||d(0x5556));i++)run_field(); /* the wipe at the start of a sector */
  static struct{s16 speed,dx,dy;}track[PICTURES];static u32 sums[PICTURES];static u8 start[0x20000];
  int n=-1,near0=0;s32 x=0;s16 y=0;u32 page=0;long rects=0;
  while(n<PICTURES){
    if(in_isr&&S[CS]==0xF000&&IP==0xFFF0){IP=sIP;S[CS]=sCS;in_isr=0;continue;}
    if(S[CS]==GAME&&!in_isr)switch(IP){
    case 0x0a:{ /* a new picture: move the stick */
      int t=(n+1)%100;joy=0x3f;if(t<12)joy&=~2;else if(t<34)joy&=~4;else if(t<40)joy&=~1;else if(t<74)joy&=~8;else if(t<80)joy&=~2;else if(t<92)joy&=~4;w16(DATA,0x54fe,2400);break;}
    case 0x1442:IP=0x1793;continue;          /* move_targets, check_gate: skipped */
    case 0x066f:IP=0x0660;break;            /* crash_into_wall: skipped */
    case 0x1793:if(n<0){near0=d(0x555a);memcpy(start,M+DATA*16,sizeof start);x=x32(0x19c4,0x1e68,0);y=d(0x2180);n=0;} /* project_walls */
      track[n].speed=d(0x5562);track[n].dx=x32(0x19c4,0x1e68,0)-x;track[n].dy=(s16)d(0x2180)-y;x+=track[n].dx;y+=track[n].dy;break;
    case 0x1b16:{page=dst;int h=90-(s16)d(0x2180)/1000; /* draw_scene: sky and ground as they belong to this very picture */
      for(int q=0;q<150;q++)for(int z=0;z<320;z++)pp(z,q,pat(d(q<h?0x19ba:0x19b0),z));break;}
    case 0x1cca:if(n>=0){sums[n]=sum(page);if(n%20==0)rows(ref,page,0,150);n++;}break; /* wipe_in: the flight is drawn */
    }
    if(S[CS]==GAME&&!in_isr&&IP>=0x1b16&&IP<0x1cca&&r8(GAME,IP)==0xCD&&r8(GAME,IP+1)==0xEF){int a=R[AX]>>8;if(a==8){IP+=2;continue;}if(a==9&&n>=0)rects+=R[CX];}
    if(clk>=next_field){cheat_field();next_field+=FIELD;fields++;render();an=0;if(flip_pending){active^=1;flip_pending=0;}
      if(!in_isr&&IF_){sIP=IP;sCS=S[CS];sSP=R[SP];push(0xF000);push(0xFFF0);IP=isr_o;S[CS]=isr_s;in_isr=1;}continue;}
    step();}
  /* everything big-endian; boxes.s describes the layout */
  u32 b=active?0xBBE80:0xB8000;u16 pals[4];for(int i=0;i<4;i++)pals[i]=pal[i];
  memcpy(M+DATA*16,start,sizeof start);
  p16(PICTURES);p16(near0/2);
  for(int i=0;i<4;i++){u32 k=colour(pals[i]);p16((k>>20&15)<<8|(k>>12&15)<<4|(k>>4&15));}
  planes(d(0x19b0));planes(d(0x19ba));planes(d(0x194c));
  for(int i=0;i<10;i++)p16(d(0x185c+2*i));
  for(int i=0;i<8;i++)p16(d(0xeae +2*i));
  for(int i=0;i<8;i++)p16(d(0xebe +2*i));
  for(int i=0;i<1002;i++)p16(d(0x0fe4+2*i));
  for(int i=0;i<BOXES;i++){p16(d(0x1b50+2*i));p16(d(0x1cdc+2*i)==0xe000);p32(x32(0x19c4,0x1e68,i));p32(x32(0x230c,0x1ff4,i));p16(d(0x2180+2*i));p16(d(0x2498+2*i));
    planes(d(0x2624+2*i));planes(d(0x27b0+2*i));p32(0);p32(0);}
  for(int i=0;i<PICTURES;i++){p16(i?track[i].speed:0);p16(track[i].dx);p16(track[i].dy);p16(0);}
  for(int i=0;i<PICTURES;i++)p32(sums[i]);
  for(int i=32;i<96;i++)for(int k=0;k<8;k++)fputc(FONT[i][k],o);
  rows(o,b,150,50);fclose(o);fclose(ref);
  int lo=0,hi=-9999;s32 X=0,mx=0,mn=0;s16 Y=(s16)d(0x2180);for(int i=0;i<PICTURES;i++){X+=track[i].dx;Y+=track[i].dy;if(X>mx)mx=X;if(X<mn)mn=X;if(Y<lo)lo=Y;if(Y>hi)hi=Y;}
  printf("sector %s: %d pictures, speed %d, sideways %d..%d, height %d..%d, %.0f rectangles a picture\n",v[2],PICTURES,track[1].speed,mn,mx,-hi,-lo,(double)rects/PICTURES);return 0;}
