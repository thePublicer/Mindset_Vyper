/* The machine around the interpreter in tools/vyrun.c: timing, sound, picture, cheats.
 * Shared by the desktop player (player.c) and the browser player (web/web.c).  Contains no game code or data. */
#define VYPER_PLAYER
#include "../tools/vyrun.c"
#include "csp.h"
#define CPU_HZ 6000000
#define FIELD (CPU_HZ/60)           /* clocks per display field */
#define DISK_SIZE 166400
/* The sector editor (port/editor) changes only the tables that describe the nine sectors.  Those bytes are left out when a
 * disk is checked, so the player takes the known disk with any sectors, and nothing else. */
static int sector_byte(int i){i-=73*512; /* the game's first byte */
  if(i>=0x3e62&&i<0x3f72){int k=(i-0x3e62)%34;return k<20&&k%6<2;} /* how each sector's targets move */
  i-=0x9180;return (i>=0x0a94&&i<0x0aa6)||(i>=0x17cc&&i<0x185c)||(i>=0x1898&&i<0x18f2)||(i>=0x5d71&&i<0x6381);} /* flash time, box colours, palettes, positions and shapes */
#define DISK_CRC 0x0b11d878u /* with those bytes as 0 */
static int disk_known(const uint8_t*d,size_t n){uint32_t c=~0u;if(n!=DISK_SIZE)return 0;
  for(int i=0;i<DISK_SIZE;i++){c^=sector_byte(i)?0:d[i];for(int k=0;k<8;k++)c=c>>1^(0xEDB88320u&-(c&1));}return ~c==DISK_CRC;}

/* ---- sound: samples are made up to the moment of each register write ---- */
static float abuf[RATE]; static int an; static uint64_t aclk;
static void render(void){while(aclk+CPU_HZ/RATE<=clk){aclk+=CPU_HZ/RATE;float s=csp_sample();if(an<RATE)abuf[an++]=s;}}
static void sound_event(int m,u16 mask,const u8*g){render();if(m)csp_mode(m);else csp_write(mask,g);}

/* ---- cheats: all off at the start ----
 * They watch for a few places in the game's code and step past them, so the disk and the game in memory are unchanged.
 * Addresses are offsets in the game segment; names are the ones in tools/symbols.py. */
enum{CHEAT_FUEL=1,CHEAT_SHIELD=2,CHEAT_TARGETS=4};
static int cheats,want_gate,want_sector=-1,skip_tunnel,meddled;
#define GAME 0x110
#define DATA 0xa28
/* In normal play no enemy is left when a sector ends.  After a cheat one may be, and a shot still in the air would make
 * the game look for ever for a wall ahead of it in the next city.  So remove the shots. */
static void clear_shots(void){for(int i=0;i<8;i++)w16(DATA,0xd89a+2*i,0);}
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
  case 0x7503:if(skip_tunnel){skip_tunnel=0;clear_shots();IP=0x8c1f;}return; /* tunnel: go straight to its end, as a new game does */
  case 0x7528: /* tunnel_loop */
    if(want_sector>0&&!r16(DATA,0x54d0)){w16(DATA,0x556a,want_sector-1);want_sector=-1;clear_shots();IP=0x8c1f;}return;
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
  want_gate=skip_tunnel=meddled=0;want_sector=-1;clk=aclk=gcp_done=0;next_field=FIELD;fields=flips=0;csp_init();on_sound=sound_event;}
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

/* ---- picture ---- */
static int monitor_colours;
static u32 colour(u16 w){int r,g,b;if(monitor_colours){int i=w>>15&1;r=170*(w>>14&1)+85*i;g=170*(w>>13&1)+85*i;b=170*(w>>12&1)+85*i;}
  else{r=w&7;g=w>>3&7;b=w>>6&7;r=r<<5|r<<2|r>>1;g=g<<5|g<<2|g>>1;b=b<<5|b<<2|b>>1;}return 0xFF000000u|r<<16|g<<8|b;}
static u32 pix[200*320];
static void picture(void){u32 b=active?0xBBE80:0xB8000,c[16];int st=mode==2?160:80;for(int i=0;i<16;i++)c[i]=colour(pal[i]);
  for(int y=0;y<200;y++)for(int x=0;x<320;x++)pix[y*320+x]=c[gp(b,st,x,y)];}
