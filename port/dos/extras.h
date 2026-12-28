/* Pause, joystick and cheats, and the short messages about them.
 * The cheats do what the ones in port/machine.h do, at the same places in the game.  The desktop player watches the
 * processor; here an INT instruction is put at each place, in memory only, the first time a cheat is used.  Its handler does the
 * cheat's work and that of the instruction it covers.  Until then the game's code is as it was loaded. */
#define DW(o) (*(FS u16*)(u32)(u16)(o))  /* word in the game's data, after set_fs(data_seg) */

/* ---- messages: white on black, drawn over the picture on the screen only ---- */
static char note[40]; static u32 note_until; static u8 note_new;
static void tell(const char*a,const char*b){int i=0;while(*a&&i<39)note[i++]=*a++;while(*b&&i<39)note[i++]=*b++;note[i]=0;note_until=ticks+120;note_new=1;}
static void draw_note(void){int n=0;while(note[n])n++;set_gs(0xA000);u32 at=320*4+160-4*n;
  for(int y=-1;y<9;y++)for(int c=0;c<n;c++){u8 f=y<0||y>7?0:FONT[note[c]&127][y];for(int x=0;x<8;x++,f<<=1)*(GS u8*)(at+(y+1)*320+c*8+x)=f&128?255:254;}}
static void note_colours(void){outb(0x3C8,254);for(int i=0;i<6;i++)outb(0x3C9,i<3?0:63);}

/* ---- joystick on the game port: up to 4 buttons ---- */
static u16 mid_x,mid_y; static u8 stick=0x3F,stick_on,stick_old;
#ifdef JOY_TEST /* tick, x and y in percent of the centre, buttons: for automatic tests */
static const u16 MOVED[][4]={JOY_TEST};
static void moved(u16*x,u16*y,u8*b){for(u32 i=0;i<sizeof MOVED/8;i++)if(ticks>=MOVED[i][0]){*x=mid_x*MOVED[i][1]/100;*y=mid_y*MOVED[i][2]/100;*b=MOVED[i][3];}}
#else
static void moved(u16*x,u16*y,u8*b){}
#endif
/* an axis is the time its bit stays up after a write; counted in loop turns, so only ratios matter */
static int stick_read(u16 most,u16*x,u16*y,u8*buttons){u16 n=0,a=0,b=0;outb(0x201,0);u8 v;
  do{v=inb(0x201);n++;if(v&1)a=n;if(v&2)b=n;}while((v&3)&&n<most);*x=a;*y=b;*buttons=~v>>4&15;return !(v&3);}
static void stick_start(void){u16 x,y;u8 b;u32 sx=0,sy=0;for(int i=0;i<4;i++){ASM("cli");int ok=stick_read(20000,&x,&y,&b);ASM("sti");if(!ok||x<4||y<4)return;sx+=x;sy+=y;io_wait(2000);}
  mid_x=sx/4;mid_y=sy/4;stick_on=1;}
static void bios_key(u16 code){u16 a=0x0500;ASM("int $0x16":"+a"(a):"c"(code):"cc","memory");}
static void stick_poll(void){if(!stick_on||ticks&1)return;u16 x,y;u8 b;u16 most=(mid_x>mid_y?mid_x:mid_y)*3;
  if(!stick_read(most,&x,&y,&b)){stick=0x3F;return;}moved(&x,&y,&b);u8 s=0x3F;
  if(y<mid_y-mid_y/3)s&=~1;if(y>mid_y+mid_y/3)s&=~2;if(x<mid_x-mid_x/3)s&=~4;if(x>mid_x+mid_x/3)s&=~8;if(b&1)s&=~16;if(b&2)s&=~32;stick=s;
  u8 now=b&~stick_old;stick_old=b;if(b&&now)pressed++;
  if(ready){if(now&4)bios_key(0x3920);if(now&8)bios_key(0x1C0D);}} /* third and fourth: change weapon, scanner */

/* ---- cheats ---- */
enum{CHEAT_FUEL=1,CHEAT_SHIELD=2,CHEAT_TARGETS=4};
static u8 cheats,want_gate,skip_tunnel,meddled,jumped,hooked; static int want_sector=-1;
#define HOOK_INT 0xF1
enum{H_MAIN,H_REWIND,H_TUNNEL,H_TUNNEL_LOOP,H_SHOT,H_WALL,H_SCRAPE,H_MISSILE,H_NEXT,HOOKS};
/* where, the length of the instruction there, and its first two bytes */
static const struct{u16 at;u8 len,b0,b1;}HOOK[HOOKS]={{0x000A,5,0x83,0x3E},{0x8C1F,4,0x8D,0x1E},{0x7503,5,0x83,0x3E},{0x7528,5,0x83,0x3E},{0x47C4,3,0x83,0xFA},{0x066F,5,0x83,0x3E},{0x781C,5,0x83,0x3E},{0x0CEC,2,0x8B,0x07},{0x8C74,4,0x8D,0x1E}};
static void hook(void){if(hooked)return;hooked=1;set_fs(game);for(int i=0;i<HOOKS;i++)*(FS u16*)(u32)HOOK[i].at=0xCD|HOOK_INT<<8;}
static int hooks_fit(void){set_fs(game);for(int i=0;i<HOOKS;i++)if(*(FS u16*)(u32)HOOK[i].at!=(HOOK[i].b0|HOOK[i].b1<<8))return 0;return 1;}
/* A shot still in the air after a jump would make the game look for ever for a wall ahead of it: remove the shots. */
static void clear_shots(void){for(int i=0;i<8;i++)DW(0xD89A+2*i)=0;}
/* A jump leaves out the flight through the gate, which is what brings you 176 into the next city. */
static void move_on(void){for(int i=0;i<198;i++){int z=(s16)DW(0x1B50+2*i)-176;DW(0x1B50+2*i)=z<=1?z+1000:z;}}
static u16 compare(u16 a,u16 b){u16 f;ASM("cmpw %w2,%w1; pushfw; popw %w0":"=r"(f):"r"(a),"r"(b):"cc");return f;}
extern u16 save_ds;extern struct{u32 sp;u16 ss;}save_esp;
static u16 hook_hits[HOOKS]; /* for tests: how often each place was reached */
void on_hook(void){set_fs(save_esp.ss);u16 sp=save_esp.sp,ip=*(FS u16*)(u32)sp-2,to=0,flags=*(FS u16*)(u32)(u16)(sp+4);int k=0;
  while(k<HOOKS&&HOOK[k].at!=ip)k++;if(k==HOOKS)return;hook_hits[k]++;
  set_fs(data_seg);u16 state=DW(0x54D0);
  switch(k){
  case H_MAIN:if(!state){ /* only in normal flight */
      if(want_gate){want_gate=0;meddled=1;DW(0x5502)=0xFFFF;}
      if(want_sector>=0){int s=want_sector;want_sector=-1;
        if(!s)DW(0x54C0)=1; /* ask for a new game */
        else{DW(0x556A)=s-1;DW(0x5504)=0;DW(0x5556)=0;skip_tunnel=1;clear_shots();to=0x2608;}}}
    set_fs(save_ds);flags=compare(DW(0x54C0),1);break;
  case H_REWIND:if(meddled){meddled=0;clear_shots();}regs.bx=0x1B50;break;
  case H_TUNNEL:if(skip_tunnel){skip_tunnel=0;jumped=1;clear_shots();to=0x8C1F;}set_fs(save_ds);flags=compare(DW(0x54D0),5);break;
  case H_TUNNEL_LOOP:if(want_sector>0&&!state){DW(0x556A)=want_sector-1;want_sector=-1;jumped=1;clear_shots();to=0x8C1F;}set_fs(save_ds);flags=compare(DW(0xE32E),0x27);break;
  case H_NEXT:if(jumped){jumped=0;move_on();}regs.bx=0x19C4;break;
  case H_SHOT:if(cheats&CHEAT_SHIELD)to=0x4829;flags=compare(regs.dx,0);break;
  case H_WALL:if(cheats&CHEAT_SHIELD)to=0x0660;set_fs(save_ds);flags=compare(DW(0x5556),1);break;
  case H_SCRAPE:if(cheats&CHEAT_SHIELD)to=0x7834;set_fs(save_ds);flags=compare(DW(0xE36E),1);break;
  case H_MISSILE:{int hit=!(DW(0x5502)>>(regs.cx>>1&15)&1);set_fs(save_ds);if(cheats&CHEAT_TARGETS&&hit)DW(regs.bx)=1;regs.ax=DW(regs.bx);break;}}
  set_fs(save_esp.ss);FS u16*f=(FS u16*)(u32)(u16)(sp+4);
  if(!to){to=ip+HOOK[k].len;*f=(*f&~0x8D5)|(flags&0x8D5);} /* carry, parity, adjust, zero, sign, overflow */
  *(FS u16*)(u32)sp=to;}
static void cheat_tick(void){set_fs(data_seg);if(cheats&CHEAT_FUEL&&!DW(0x54D0)&&(s16)DW(0x54FE)<2400)DW(0x54FE)=2400;}
/* 1 if the key was one of ours */
static int cheat_key(u8 c){static const char*const N[]={"ENDLESS FUEL ","SHIELD ","SURE MISSILES "};
  if(c>=2&&c<=4){int b=1<<(c-2);cheats^=b;hook();tell(N[c-2],cheats&b?"ON":"OFF");return 1;}
  if(c==0x22){want_gate=1;hook();tell("ALL TARGETS DESTROYED","");return 1;}
  if(c==0x31||c==0x30){set_fs(data_seg);int s=want_sector>=0?want_sector:(s16)DW(0x556A);s+=c==0x31?1:8;while(s>8)s-=9;if(s<0)s=0;
    want_sector=s;hook();char d[2]={'1'+s,0};tell("SECTOR ",d);return 1;}
  return 0;}

/* ---- pause: the game is held inside the clock interrupt, so nothing in it moves ---- */
static volatile u8 paused;
