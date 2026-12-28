/* VYPER.COM: runs the player's own vyper.img on a DOS PC with a 386 and VGA.  Prototype.
 * The game's own code runs directly on the processor.  This program reads it from the disk image, moves it to free memory
 * and answers the Mindset BIOS calls it makes.  It contains no game code or data.
 *   VYPER [file] [/A] [/Q] [/N] [/J] [/T seconds]
 * /A: use the AdLib chip even if there is a Sound Blaster   /Q: no sound   /N: skip the title   /J: ignore the joystick
 * /T: stop by itself and write STATE.BIN, for testing */
typedef unsigned char u8;typedef unsigned short u16;typedef unsigned int u32;typedef short s16;typedef int s32;typedef unsigned long long u64;
#include "../font.h"
#define FS __attribute__((address_space(257)))
#define GS __attribute__((address_space(256)))
#define ASM __asm__ __volatile__
static inline void set_fs(u16 s){ASM("movw %0,%%fs"::"r"(s));}
static inline void set_gs(u16 s){ASM("movw %0,%%gs"::"r"(s));}
static u32 src_low,dst_low;
#define SRC(o) (*(const FS u8*)(src_low+(u32)(o)))
#define DST(o) (*(GS u8*)(dst_low+(u32)(u16)(o)))
#define DST4(o) (*(GS u32*)(dst_low+(u32)(u16)(o)))
static void set_src(u32 a){set_fs(a>>4);src_low=a&15;}
static void set_dst(u32 a){set_gs(a>>4);dst_low=a&15;}
void*memset(void*d,int c,u32 n){u8*p=d;while(n--){*p++=c;ASM("");}return d;}
void*memcpy(void*d,const void*s,u32 n){u8*p=d;const u8*q=s;while(n--){*p++=*q++;ASM("");}return d;}
#ifndef SHAKE_TEST
#define SHAKE_TEST regs.ax /* a fixed place instead, for tests */
#endif
#include "gfx.h"
#include "sound.h"

extern Regs regs;extern u32 old_08,old_09,game_isr;extern volatile u32 ticks;extern volatile u16 ready;extern u16 under;extern volatile u8 in_tick;extern u32 four_table[256];
void enter_game(u32 seg,u32 stack);void show_four(u32 seg);void show_part(u32 seg,u32 from,u32 to,u32 bytes);void int_ef(void);void int_ee(void);void int_10(void);void int_08(void);void int_09(void);void int_f1(void);void int_00(void);extern u32 game_00,overflows;
static inline void outb(u16 p,u8 v){ASM("outb %0,%1"::"a"(v),"Nd"(p));}
static inline u8 inb(u16 p){u8 v;ASM("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static u16 here(void){u16 s;ASM("movw %%cs,%0":"=r"(s));return s;}

/* ---- DOS ---- */
static int dos(u16 ax,u16 bx,u16 cx,u16 dx,u16 ds,u16*out){u8 cf;u16 a=ax;ASM("pushw %%ds; movw %w5,%%ds; int $0x21; popw %%ds; setc %1":"+a"(a),"=qm"(cf),"+b"(bx),"+c"(cx),"+d"(dx):"r"((u16)ds):"cc","memory");if(out)*out=a;return cf;}
static void say(const char*s){while(*s)dos(0x0200,0,0,(u8)*s++,here(),0);}
static u16 get_memory(u32 bytes){u16 s;return dos(0x4800,(bytes+15)>>4,0,0,here(),&s)?0:s;}
static u32 vector(int v,u32 to){u32 old;set_fs(0);ASM("cli");old=*(FS u32*)(v*4);*(FS u32*)(v*4)=to;ASM("sti");return old;}
#define OURS(f) ((u32)here()<<16|(u16)(u32)(f))

#include "card.h"
static volatile u32 pressed; /* keys pressed so far */
static u16 game,data_seg,stack_seg,page_seg[2]; static u32 old_ef,old_ee,old_10,old_f1,old_00; static volatile u8 joy=0x3F,quit; static u8 hold; static u32 last_flip,stop_at,shown;
#define PICTURE_TICKS 6 /* a real Mindset shows about 10 pictures a second; faster PCs are held to that */

static void video(u16 ax){ASM("int $0x10":"+a"(ax)::"cc","memory");}
static void set_palette(void){G.pal_dirty=0;outb(0x3C8,0);
  for(int i=0;i<16;i++){u16 w=G.pal[i];for(int k=0;k<3;k++,w>>=3){u8 c=w&7;outb(0x3C9,c<<3|c);}}
  inb(0x3DA);outb(0x3C0,0x31);outb(0x3C0,G.border);}
/* ---- the picture's place on the screen ----
 * INT EE/03: low half of AL across, 0-15, high half down.  A step is 3.7 pixels or 2.7 lines, and the game rests at 8B.  A Mindset has room for
 * this around the picture.  VGA has none, so what moves off the edge is lost and the gap gets the border colour.  Moves of 4
 * pixels are close enough, and quick.  A new place counts from the next picture, so shaking costs no extra copying. */
static u8 place=0x8B,placed=0x8B; static u16 shakes;
static void show_page(void){u32 seg=page_seg[G.active];placed=place;
  if(placed==0x8B||placed==0x8A){show_four(seg);return;} /* 8A: where the tunnels rest, one step left; not worth losing an edge for */
  int cols=(((placed&15)-11)*59+32)>>6,rows=(((placed>>4)-8)*171+32)>>6,from=cols<0?-cols:0,to=cols>0?cols:0,n=80-from-to;
  u32 edge=G.border*0x01010101u;shakes++;
  for(int y=0;y<200;y++){int r=y-rows,in=r>=0&&r<200;u32 at=y*320;
    if(in)show_part(seg,r*80+from,at+to*4,n);
    set_gs(0xA000);for(int c=0;c<80;c++){if(in&&c==to)c+=n;if(c<80)*(GS u32*)(at+c*4)=edge;}}}
#include "extras.h"
static void write_state(void){ /* picture as shown by VGA, palette, then some of the game's numbers */
  u16 h;static u8 b[64];if(dos(0x3C00,0,0,(u16)(u32)"STATE.BIN",here(),&h))return;
  dos(0x4000,h,64000,0,0xA000,0);outb(0x3C7,0);for(int i=0;i<48;i++)b[i]=inb(0x3C9);
  set_fs(data_seg);static const u16 A[]={0x54fe,0x551e,0x556a,0x54d0};for(int i=0;i<4;i++){u16 v=*(FS u16*)(u32)A[i];b[48+2*i]=v;b[49+2*i]=v>>8;}
  *(u32*)(b+56)=ticks;*(u32*)(b+60)=shown;dos(0x4000,h,64,(u16)(u32)b,here(),0);
  u16 more[4+HOOKS];more[3+HOOKS]=overflows;more[2+HOOKS]=ticks-last_flip;more[0]=*(FS u16*)0x5502;more[1]=cheats;for(int i=0;i<HOOKS;i++)more[2+i]=hook_hits[i];dos(0x4000,h,sizeof more,(u16)(u32)more,here(),0);
  u16 at[3]={placed,shakes,G.border};dos(0x4000,h,6,(u16)(u32)at,here(),0);dos(0x4000,h,16000,0,page_seg[G.active],0);dos(0x3E00,h,0,0,here(),0);}
static void leave(void){ready=0;card_stop();ASM("cli");outb(0x43,0x36);outb(0x40,0);outb(0x40,0);
  vector(8,old_08);vector(9,old_09);vector(0x10,old_10);vector(0xEF,old_ef);vector(0xEE,old_ee);vector(HOOK_INT,old_f1);vector(0,old_00);ASM("sti");
  if(stop_at)write_state();video(3);dos(0x4C00,0,0,0,here(),0);}

/* ---- called from start.S ---- */
void on_graphics(void){gfx_call(&regs);if(G.isr_s){game_isr=(u32)G.isr_s<<16|G.isr_o;ready=1;}}
void on_text(void){text_call(&regs);}
void on_system(void){if(regs.ax>>8==0x1F){regs.ax=0x3F00|(joy&stick);regs.bx=regs.cx=regs.dx=regs.si=0;}
  else if(regs.ax>>8==3)place=SHAKE_TEST;
  else if(regs.ax>>8==0x24)snd_set_mode(regs.bx&255);
  else if(regs.ax>>8==0x25){u8 g[26];set_src(((u32)regs.es<<4)+regs.si);for(int i=0;i<26;i++)g[i]=SRC(i);snd_write(regs.bx,g);}}
#ifdef KEY_TEST /* pairs of tick, scan code: typed through the keyboard controller, for automatic tests */
static const u16 TYPED[][2]={KEY_TEST};static u32 typed;
static void type(void){if(typed<sizeof TYPED/4&&ticks>=TYPED[typed][0]&&!(inb(0x64)&3)){outb(0x64,0xD2);while(inb(0x64)&2)ASM("");outb(0x60,TYPED[typed++][1]);}}
#else
static void type(void){}
#endif
#define SYNC (*(FS u16*)0x5532) /* frame_sync: 1 = picture ready */
/* is another hardware interrupt half done? */
static int irq_busy(void){outb(0x20,0x0B);return inb(0x20);}
void before_tick(void){set_fs(0);u32 v=*(FS u32*)0;if(v>>16==game){game_00=v;*(FS u32*)0=OURS(int_00);} /* the game has just set its own */
  set_fs(data_seg);hold=SYNC<2&&ticks-last_flip<PICTURE_TICKS;if(hold){hold=1+SYNC;SYNC=99;}}
static void hold_still(void){snd_hush=1;if(card==ADLIB)for(int k=0;k<3;k++)fm(0x43+k,63);
  tell("PAUSED - PRESS ANY KEY","");draw_note();u32 last=ticks;ASM("sti");
  while(paused&&!quit&&!(stop_at&&ticks>=stop_at)){ASM("hlt":::"memory");if(ticks==last)continue;last=ticks;ASM("cli");type();u32 p=pressed;stick_poll();if(pressed!=p)paused=0;ASM("sti");}
  ASM("cli");paused=0;snd_hush=0;note_until=ticks;if(!stop_at||ticks<stop_at)show_page();set_fs(data_seg);}
void after_tick(void){set_fs(data_seg);if(hold)SYNC=hold-1;
  if(G.flip){G.flip=0;G.active^=1;last_flip=ticks;shown++;ASM("sti");show_page();ASM("cli");note_new=1;}
  /* The victory screen draws straight into the page being shown, without a flip: keep showing it. */
  else if(ticks-last_flip>=30&&!(ticks&3)){ASM("sti");show_page();ASM("cli");note_new=1;}
  if(note[0]&&(s32)(note_until-ticks)<=0){note[0]=0;show_page();}
  if(note_new){note_new=0;if(note[0])draw_note();}
  if(G.pal_dirty)set_palette();
  type();stick_poll();cheat_tick();if(card==ADLIB)fm_tick();
  if(paused&&!quit)hold_still();
  if((quit||(stop_at&&ticks>=stop_at))&&under!=here()&&!irq_busy())leave();} /* the game, or the BIOS waiting for a key for it */
static const u8 STEER[][2]={{0x48,1},{0x11,1},{0x50,2},{0x1F,2},{0x4B,4},{0x1E,4},{0x4D,8},{0x20,8},{0x2C,16},{0x1D,16},{0x2D,32},{0x2A,32},{0x36,32}};
static u8 down[128];
u32 on_key(u32 c){if(c==0xE0)return 1;int again=c<128&&down[c];down[c&127]=c<128;if((c&127)==0x44){quit=1;return 1;}/* F10 leaves */
  if(c<128&&!again){if(paused){paused=0;return 1;}pressed++;
    if(ready&&c==0x0F){paused=1;return 1;} /* Tab */
    if(ready&&cheat_key(c))return 1;}
  else if(ready&&(c&127)<0x32&&((c&127)==0x0F||((c&127)>=2&&(c&127)<=4)||(c&127)==0x22||(c&127)==0x30||(c&127)==0x31))return 1; /* repeats and releases of those */
  for(u32 i=0;i<sizeof STEER/2;i++)if(STEER[i][0]==(c&127)){if(c&128)joy|=STEER[i][1];else joy&=~STEER[i][1];return 1;}
  return 0;}

/* ---- loading ---- */
static u32 linear(u32 off){return ((u32)game<<4)+off;}
static u16 peek(u32 off){set_src(linear(off));return SRC(0)|SRC(1)<<8;}
static void poke(u32 off,u16 v){set_dst(linear(off));DST(0)=v;DST(1)=v>>8;}
#define GAME_SIZE 124416u
static u16 file;
static const char*load(void){u16 h=file,n;static u16 key[256];
  dos(0x4200,h,0,9*512,here(),0);dos(0x3F00,h,512,(u16)(u32)key,here(),&n);
  dos(0x4200,h,0,73*512u,here(),0);
  for(u32 at=0;at<GAME_SIZE;at+=31104){if(dos(0x3F00,h,31104,0,game+(at>>4),&n)||n!=31104)return "The disk image is too short.\r\n";}
  for(int p=0;p<20;p++)for(int i=0;i<128;i++){u32 o=0x31F0+p*256+i*2;poke(o,peek(o)^key[0]^key[i]);}
  /* The game was written for fixed addresses.  Move each one: segment numbers in instructions, and in tables of pictures. */
  u16 by=game-0x110;int code=0,data=0;
  for(u32 i=4;i<GAME_SIZE-18;i++){if(i==4||!(i&0x3FFF))set_src(linear(i&~0x3FFFu));
    u8 lo=SRC(i&0x3FFF);if(lo!=0x28&&lo!=0xF3)continue;
    u16 w=peek(i);if(w!=0x0A28&&w!=0x18F3){set_src(linear(i&~0x3FFFu));continue;}
    if(i<0x9180){u8 op=peek(i-1);if(op<0xB8||op>0xBF)goto next;code++;}
    else{u16 m=peek(i+16),s=peek(i+2);if(i!=0x1779A&&!(s<=0x60&&(m==0xFFFF||m==0xAAAA||m==0x5555)))goto next;data++;}
    poke(i,w+by);
    next:set_src(linear(i&~0x3FFFu));}
  if(code!=46||data!=133)return "That is not the Vyper disk this player knows.\r\n";
  return 0;}
/* ---- title screen: the second stage of the disk, whose text, colours, picture and notes are read from the image ---- */
static u8 title[4096];
static u16 tword(int o){return title[o]|title[o+1]<<8;}
static void show_title(void){set_fs(page_seg[0]);set_gs(0xA000);src_low=dst_low=0;for(u32 i=0;i<32000;i++){u8 b=SRC(i);DST(2*i)=b>>4;DST(2*i+1)=b&15;}}
static void credits(void){Regs r={0x0002};gfx_call(&r);r=(Regs){0x0A10,0x852,17,0};r.es=here();r.bx+=(u16)(u32)title;gfx_call(&r);
  for(int o=0x874;o<0x900&&title[o+1]!=0xFF;){r=(Regs){0x0200,0x0202,0,title[o]|title[o+1]<<8};text_call(&r);
    for(o+=2;title[o]!=0xC7&&o<0x900;o++){r=(Regs){0x0E00|title[o],0x0204};text_call(&r);}o++;}
  show_title();set_palette();}
static void picture(void){static u8 b[512];u32 at=0;dos(0x4200,file,0,10*512+0x80,here(),0); /* pairs of value, count */
  for(int part=0;part<55;part++){if(dos(0x3F00,file,512,(u16)(u32)b,here(),0))break;set_dst((u32)page_seg[0]<<4);
    for(int i=0;i<512;i+=2){if(at+b[i+1]>=32000){part=99;break;}for(int k=b[i+1];k>0;k--)DST(at++)=b[i];}}
  show_title();}
/* Three voices; a pattern is 96 bytes: 3 voices of 8 notes {pitch, beats}; 9999 ends the tune */
static void beat(void){static int pattern,at[3],left[3];u8*g=title+0x118;u16 mask=0;
  if(!left[0]&&at[0]>=32){at[0]=at[1]=at[2]=0;pattern+=96;}
  if(!left[0]&&tword(0x14C+pattern+at[0])==9999)pattern=at[0]=at[1]=at[2]=0;
  for(int k=0;k<3;k++){if(left[k]){left[k]--;continue;}u8*n=title+0x14C+pattern+32*k+at[k];
    g[2+2*k]=n[0];g[3+2*k]=n[1];mask|=1|4<<k;int b=(n[2]|n[3]<<8)-1;if(b<0)b=0;left[k]=b;at[k]+=4*b+4;}
  snd_write(mask,g);}
#define BEAT_TICKS (9+!(++beats&3)) /* 9, 9, 9, 10: 0.154 s, the tempo of the original's delay loop */
static void play_title(void){static u8 beats;u32 last=ticks,next=ticks,keys=pressed;ASM("cli");snd_set_mode(1);snd_write(0xFFFF,title+0x118);ASM("sti");
  while(pressed==keys){if(ticks==last)continue;last=ticks;ASM("cli");if(card==ADLIB)fm_tick();stick_poll();ASM("sti");type();
    if((s32)(last-next)>=0){next+=BEAT_TICKS;ASM("cli");beat();ASM("sti");}
    if(quit||(stop_at&&ticks>=stop_at))leave();}
  ASM("cli");snd_write(0xFFFF,title+0x132);ASM("sti");
  for(;;){u8 none;u16 a=0x0100;ASM("int $0x16; setz %1":"+a"(a),"=qm"(none)::"cc","memory");if(none)break;a=0;ASM("int $0x16":"+a"(a)::"cc","memory");}}

void dos_main(void){static char name[80]="VYPER.IMG";const u8*t=(const u8*)0x81;int k=0;
  while(*t==' ')t++;while(*t>' '&&*t!='/'&&k<79)name[k++]=*t++;if(k)name[k]=0;while(*t==' ')t++;
  int wish=BLASTER,skip=0,nostick=0;
  while(*t=='/'){u8 o=t[1]|32;t+=2;if(o=='a')wish=ADLIB;if(o=='q')wish=QUIET;if(o=='n')skip=1;if(o=='j')nostick=1;while(*t==' ')t++;
    if(o=='t'){stop_at=0;while(*t>='0'&&*t<='9')stop_at=stop_at*10+*t++-'0';stop_at*=60;while(*t==' ')t++;}}
  game=get_memory(GAME_SIZE);page_seg[0]=get_memory(32000);page_seg[1]=get_memory(16384); /* the victory screen writes a row too many */stack_seg=get_memory(2048);
  if(!game||!page_seg[0]||!page_seg[1]||!stack_seg){say("Not enough memory: about 250 KB of ordinary memory must be free.\r\n");return;}
  data_seg=game+0x918;u16 n;
  if(dos(0x3D00,0,0,(u16)(u32)name,here(),&file)){say("Cannot open the disk image. Put your own VYPER.IMG in this folder.\r\n");return;}
  dos(0x4200,file,0,512,here(),0);dos(0x3F00,file,4096,(u16)(u32)title,here(),&n);
  G.page[0]=(u32)page_seg[0]<<4;G.page[1]=(u32)page_seg[1]<<4;
  for(int i=0;i<256;i++)four_table[i]=(i>>6)|(i>>4&3)<<8|(i>>2&3)<<16|(u32)(i&3)<<24;
  video(0x13);if(!skip)credits();
  const char*e=load();if(!e&&!hooks_fit())e="That is not the Vyper disk this player knows.\r\n";if(e){video(3);say(e);return;}
  if(!skip)picture();dos(0x3E00,file,0,0,here(),0);card_start(wish);if(!nostick)stick_start();note_colours();
  old_ef=vector(0xEF,OURS(int_ef));old_ee=vector(0xEE,OURS(int_ee));old_10=vector(0x10,OURS(int_10));old_f1=vector(HOOK_INT,OURS(int_f1));set_fs(0);old_00=*(FS u32*)0;
  old_09=vector(9,OURS(int_09));old_08=vector(8,OURS(int_08));
  ASM("cli");outb(0x43,0x36);outb(0x40,19886&255);outb(0x40,19886>>8);ASM("sti");
  if(!skip)play_title();
  Regs r={0x0001};gfx_call(&r);joy=0x3F;
  enter_game(game,stack_seg);}
