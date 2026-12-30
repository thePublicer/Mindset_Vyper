/* The machine around the interpreter in tools/vyrun.c: timing, sound, picture, cheats.
 * Shared by the desktop player (player.c) and the browser player (web/web.c).  Contains no game code or data. */
#define VYPER_PLAYER
#include "../tools/vyrun.c"
#include "csp.h"
#define CPU_HZ 6000000
#define FIELD (CPU_HZ/60)           /* clocks per display field */
#define DISK_SIZE 166400
/* The sector editor (port/editor) changes only the tables that describe the nine sectors and the scenery.  Those bytes are left out when a
 * disk is checked, so the player takes the known disk with any sectors, and nothing else. */
static int sector_byte(int i){i-=73*512; /* the game's first byte */
  int k;if(i>=0x3e62&&i<0x3f72){k=(i-0x3e62)%34;return k<20&&k%6<2;} /* how each sector's targets move */
  i-=0x9180;return (i>=0x0a94&&i<0x0aa6)||(i>=0x17cc&&i<0x185c)||(i>=0x1898&&i<0x18f2)||(i>=0x5d71&&i<0x6381) /* flash time, box colours, palettes, positions and shapes */
    ||(i>=0xe488&&i<0xe584) /* enemies, points and fuel; then the first game's own copies of sector 1's */
    ||(i>=0x54ca&&i<0x54cc)||(i>=0xe246&&i<0xe258)||(i>=0xe2ca&&i<0xe2ce)||(i>=0xe2dc&&i<0xe2e0)||(i>=0xe2e2&&i<0xe2ee)||(i>=0xe302&&i<0xe304)||(i>=0xe31a&&i<0xe31c)||(i>=0xe32c&&i<0xe32e)||(i>=0xe330&&i<0xe334)||
    (i>=0x19c4&&i<0x2694&&(i<0x1cdc||i>=0x2180)&&(k=i<0x1cdc?(i-0x19c4)%396:(i-0x2180)%396,k>=28&&k<112));} /* scenery: 42 of the 198 boxes */
#define DISK_CRC 0x55235e08u /* with those bytes as 0 */
static int disk_known(const uint8_t*d,size_t n){uint32_t c=~0u;if(n!=DISK_SIZE)return 0;
  for(int i=0;i<DISK_SIZE;i++){c^=sector_byte(i)?0:d[i];for(int k=0;k<8;k++)c=c>>1^(0xEDB88320u&-(c&1));}return ~c==DISK_CRC;}

/* ---- sound: samples are made up to the moment of each register write ---- */
static float abuf[RATE]; static int an; static uint64_t aclk;
#ifndef SKIP_SOUND
#define SKIP_SOUND 0
#endif
static void render(void){if(SKIP_SOUND){aclk=clk;return;}while(aclk+CPU_HZ/RATE<=clk){aclk+=CPU_HZ/RATE;float s=csp_sample();if(an<RATE)abuf[an++]=s;}}
static void sound_event(int m,u16 mask,const u8*g){render();if(m)csp_mode(m);else csp_write(mask,g);}

/* ---- cheats: all off at the start ----
 * They watch for a few places in the game's code and step past them, so the disk and the game in memory are unchanged.
 * Addresses are offsets in the game segment; names are the ones in tools/symbols.py. */
enum{CHEAT_FUEL=1,CHEAT_SHIELD=2,CHEAT_TARGETS=4};
static int cheats,want_gate,want_sector=-1,skip_tunnel,meddled,jumped;
#define GAME 0x110
#define DATA 0xa28
/* In normal play no enemy is left when a sector ends.  After a cheat one may be, and a shot still in the air would make
 * the game look for ever for a wall ahead of it in the next city.  So remove the shots. */
static void clear_shots(void){for(int i=0;i<8;i++)w16(DATA,0xd89a+2*i,0);}
/* A jump leaves out the flight through the gate, which is what brings you 176 into the next city. */
static void move_on(void){for(int i=0;i<198;i++){int z=(s16)r16(DATA,0x1b50+2*i)-176;w16(DATA,0x1b50+2*i,z<=1?z+1000:z);}}
static void cheat_step(void){
  switch(IP){
  case 0x000A: /* main_loop */
    if(r16(DATA,0x54d0))return; /* only in normal flight */
    if(want_gate){want_gate=0;meddled=1;w16(DATA,0x5502,0xffff);}
    if(want_sector>=0){int s=want_sector;want_sector=-1;
      if(s==0)w16(DATA,0x54c0,1); /* restart_request */
      else{w16(DATA,0x556a,s-1);w16(DATA,0x5504,0);w16(DATA,0x5556,0);skip_tunnel=1;clear_shots();IP=0x2608;}}
    return;
  case 0x8c1f:if(meddled){meddled=0;clear_shots();}return; /* rewind_world, at the end of every tunnel */
  case 0x7503:if(skip_tunnel){skip_tunnel=0;jumped=1;clear_shots();IP=0x8c1f;}return;
  case 0x8c74:if(jumped){jumped=0;move_on();}return; /* next_sector */ /* tunnel: go straight to its end, as a new game does */
  case 0x7528: /* tunnel_loop */
    if(want_sector>0&&!r16(DATA,0x54d0)){w16(DATA,0x556a,want_sector-1);want_sector=-1;jumped=1;clear_shots();IP=0x8c1f;}return;
  case 0x47c4:if(cheats&CHEAT_SHIELD)IP=0x4829;return; /* an enemy shot has reached you */
  case 0x66f:if(cheats&CHEAT_SHIELD)IP=0x0660;return;  /* crash_into_wall */
  case 0x781c:if(cheats&CHEAT_SHIELD)IP=0x7834;return; /* tunnel_scrape */
  case 0x0cec: /* a missile hit target CX/2: count it as flashing */
    if(cheats&CHEAT_TARGETS&&!(r16(DATA,0x5502)>>(R[CX]>>1&15)&1))w16(S[DS],R[BX],1);return;}}
static void cheat_field(void){if(cheats&CHEAT_FUEL&&isr_s==GAME&&!r16(DATA,0x54d0)&&(s16)r16(DATA,0x54fe)<2400)w16(DATA,0x54fe,2400);}
/* 0-8; takes effect at the next moment of normal flight */
static void go_to_sector(int s){want_sector=s<0?0:s>8?8:s;}
static int sector_now(void){return isr_s==GAME?(s16)r16(DATA,0x556a):-1;}

/* ---- machine ---- */
static u16 sIP,sCS,sSP; static uint64_t next_field; static long fields,flips;
static void boot(const u8*disk){memset(M,0,sizeof M);memset(R,0,sizeof R);memset(S,0,sizeof S);memset(pal,0,sizeof pal);
  img=(u8*)disk;imglen=DISK_SIZE;memcpy(M+0x7C00,img,512);S[CS]=0x7c0;IP=0;R[SP]=0x500;IF_=1;DF=0;
  mode=1;active=flip_pending=in_isr=nk=gfx_on=border=0;isr_o=isr_s=0;joy=0x3f;scrpos=0x8b;block_keys=1;outdir=".";
  clkq=rop=trans=dst=cx0=cy0=0;dstw=80;dsth=200;cy1=199;cx1=319;CF=PF=AF=ZF=SF=TF=OF=0;memset(curx,0,sizeof curx);memset(cury,0,sizeof cury); /* the same start every time */
  want_gate=skip_tunnel=meddled=jumped=0;want_sector=-1;clk=aclk=gcp_done=0;next_field=FIELD;fields=flips=0;csp_init();on_sound=sound_event;}
/* Run to the end of the current field, then start the game's display interrupt (line 199). */
static void run_field(void){
  while(clk<next_field){
    if(in_isr&&S[CS]==0xF000&&IP==0xFFF0){IP=sIP;S[CS]=sCS;in_isr=0;if(R[SP]!=sSP)die("interrupt stack");continue;}
    if(S[CS]==GAME)cheat_step();
    step();}
  cheat_field();next_field+=FIELD;fields++;frame=fields;render();
  if(flip_pending){active^=1;flip_pending=0;flips++;}
  if(isr_s&&!in_isr){for(int g=0;g<100000&&!IF_;g++)step();
    sIP=IP;sCS=S[CS];sSP=R[SP];push(0xF000);push(0xFFF0);IP=isr_o;S[CS]=isr_s;in_isr=1;}}
static int in_game(void){return isr_s==GAME;}

/* For the sector editor: start the disk and run, unseen, until you are flying over sector s (0-8).  0 if it does not get there. */
static int fly_to(const u8*disk,int s){boot(disk);int c=cheats,asked=0;cheats=0;
  while(fields<9000){int flying=in_game()&&!r16(DATA,0x54d0)&&r16(DATA,0x1b50+112); /* targets are built */
    if(flying&&sector_now()==s&&want_sector<0){cheats=c;an=0;return 1;}
    if(flying&&!asked){asked=1;go_to_sector(s);}
    if(!flying&&fields%30==0&&nk<3)keys[nk++]=0x3920;
    run_field();an=0;}
  cheats=c;return 0;}

/* ---- picture: 640 x 200, so each of the game's dots is two wide ---- */
enum{SHARP,COMPOSITE,MONITOR,LOOKS}; /* a TV's colours dot by dot; the same through the composite plug; an RGB monitor */
static int look;
static u32 colour(u16 w){int r,g,b;if(look==MONITOR){int i=w>>15&1;r=170*(w>>14&1)+85*i;g=170*(w>>13&1)+85*i;b=170*(w>>12&1)+85*i;}
  else{r=w&7;g=w>>3&7;b=w>>6&7;r=r<<5|r<<2|r>>1;g=g<<5|g<<2|g>>1;b=b<<5|b<<2|b>>1;}return 0xFF000000u|r<<16|g<<8|b;}
static u8 dots[200*320]; static u32 pix[200*640];
/* What a plain NTSC TV makes of one line.  Four of our 640 positions are one cycle of the colour signal, so a stripe one dot
 * wide is exactly one cycle: the TV takes it for colour and shows a solid one.  Brightness is averaged over one cycle and colour
 * over two, as in composite.rs of github.com/thePublicer/Mindset_Rust.  The game asks for "fixed phase" on a TV, so
 * every line starts alike and the colours stand still.  C and Q are the cosine and sine of 248 degrees, where in the cycle the
 * picture's left edge is, and of the three quarters after it.  That fits a video of a real Mindset's composite output, where
 * the colours also stay the same while the picture shakes: so count from the picture's edge, wherever the picture is. */
#define PAD 8
static void ntsc(u32*p,u32 edge){enum{N=640+2*PAD};
  static const float C[4]={-.374607f,.927184f,.374607f,-.927184f},Q[4]={-.927184f,-.374607f,.927184f,.374607f};
  static float sig[N],ci[N],cq[N];
#define RGB(c) float r=(c>>16&255)/255.f,g=(c>>8&255)/255.f,b=(c&255)/255.f;
  for(int h=0;h<N;h++){u32 c=h<PAD||h>=640+PAD?edge:p[h-PAD];RGB(c)int k=h&3; /* PAD is whole cycles */
    sig[h]=.299f*r+.587f*g+.114f*b+(.596f*r-.274f*g-.322f*b)*C[k]+(.211f*r-.523f*g+.312f*b)*Q[k];}
#define Y(h) ((sig[(h)-2]+sig[(h)-1]+sig[h]+sig[(h)+1])*.25f)
  for(int h=2;h<N-1;h++){float c=2*(sig[h]-Y(h));int k=h&3;ci[h]=c*C[k];cq[h]=c*Q[k];}
  for(int x=0;x<640;x++){int h=x+PAD;float y=Y(h),i=0,q=0;for(int t=h-4;t<h+4;t++){i+=ci[t];q+=cq[t];}i/=8;q/=8;
    float v[3]={y+.956f*i+.621f*q,y-.272f*i-.647f*q,y-1.106f*i+1.703f*q};u32 o=255;
    for(int k=0;k<3;k++)o=o<<8|(u32)((v[k]<0?0:v[k]>1?1:v[k])*255+.5f);p[x]=o;}}
static void paint(int rows,const u32*c,u32 edge){for(int y=0;y<rows;y++){u32*p=pix+y*640;const u8*d=dots+y*320;
  for(int x=0;x<320;x++)p[2*x]=p[2*x+1]=c[d[x]&15];if(look==COMPOSITE)ntsc(p,edge);}}
static void picture(void){u32 b=active?0xBBE80:0xB8000,c[16];int st=mode==2?160:80;for(int i=0;i<16;i++)c[i]=colour(pal[i]);
  for(int y=0;y<200;y++)for(int x=0;x<320;x++)dots[y*320+x]=gp(b,st,x,y);paint(200,c,colour(pal[border]));}
