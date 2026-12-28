/* Sound cards.  Sound Blaster: sound.h makes the samples, and the card fetches them by DMA and interrupts for more.
 * AdLib: its FM chip plays the three voices itself; sweeps and envelopes are followed 60 times a second, and the noise
 * effects are only similar.  */
static enum{QUIET,BLASTER,ADLIB}card; static u16 sb_port=0,sb_irq,sb_dma,sb_version; static u32 old_sb; static u8 old_mask;
static volatile u16 sb_count; static u8 sb_room[1024+2],*sb_buf; enum{HALF=256};
void int_sb(void);
static void io_wait(int n){while(n--)inb(0x80);}
static int dsp_out(u8 v){for(int i=0;i<20000;i++)if(!(inb(sb_port+0xC)&0x80)){outb(sb_port+0xC,v);return 1;}return 0;}
static int dsp_in(void){for(int i=0;i<20000;i++)if(inb(sb_port+0xE)&0x80)return inb(sb_port+0xA);return -1;}
static int dsp_reset(void){outb(sb_port+6,1);io_wait(20);outb(sb_port+6,0);return dsp_in()==0xAA;}
/* the settings every Sound Blaster owner has:  SET BLASTER=A220 I7 D1 */
static int find_blaster(void){u16 env=*(u16*)0x2C;set_fs(env);const FS u8*e=0;static const char want[]="BLASTER=";
  u32 o=0;for(;;){int i=0;while(want[i]&&e[o+i]==want[i])i++;if(!want[i]){o+=i;break;}while(e[o])o++;if(!e[++o])return 0;}
  sb_irq=sb_dma=99;while(e[o]){u8 c=e[o++]&0xDF;u16 v=0;if(c!='A'&&c!='I'&&c!='D'){while(e[o]>' ')o++;while(e[o]==' ')o++;continue;}
    while(e[o]>' '){u8 d=e[o++];v=c=='A'?v*16+(d&15):v*10+(d&15);}while(e[o]==' ')o++;
    if(c=='A')sb_port=v;else if(c=='I')sb_irq=v;else sb_dma=v;}
  return sb_port>=0x200&&sb_port<0x300&&sb_irq<16&&sb_irq>1&&sb_dma<4&&sb_dma!=2;}
static u16 pic(void){return sb_irq<8?0x21:0xA1;}
static void sb_stop(void){u8 bit=1<<(sb_irq&7);dsp_reset();outb(0x0A,4|sb_dma);ASM("cli");outb(pic(),(inb(pic())&~bit)|(old_mask&bit));ASM("sti");
  vector(sb_irq<8?8+sb_irq:0x68+sb_irq,old_sb);}
static void sb_play(void){if(sb_version>=0x200)dsp_out(0x1C);else{dsp_out(0x14);dsp_out((HALF-1)&255);dsp_out((HALF-1)>>8);}}
static int sb_start(void){if(!find_blaster()||!dsp_reset())return 0;dsp_out(0xE1);sb_version=dsp_in()<<8;sb_version|=dsp_in();
  u32 at=((u32)here()<<4)+(u32)sb_room;sb_buf=sb_room;if((at&0xFFFF)>0x10000-2*HALF){sb_buf+=2*HALF;at+=2*HALF;} /* DMA cannot cross a 64 KB line */
  for(int i=0;i<2*HALF;i++)sb_buf[i]=128;
  old_sb=vector(sb_irq<8?8+sb_irq:0x68+sb_irq,OURS(int_sb));
  ASM("cli");old_mask=inb(pic());outb(pic(),old_mask&~(1<<(sb_irq&7)));if(sb_irq>7)outb(0x21,inb(0x21)&~4);
  static const u8 PAGE[4]={0x87,0x83,0x81,0x82};outb(0x0A,4|sb_dma);outb(0x0C,0);outb(0x0B,0x58|sb_dma);
  outb(sb_dma*2,at);outb(sb_dma*2,at>>8);outb(PAGE[sb_dma],at>>16);outb(sb_dma*2+1,(2*HALF-1)&255);outb(sb_dma*2+1,(2*HALF-1)>>8);outb(0x0A,sb_dma);ASM("sti");
  dsp_out(0xD1);dsp_out(0x40);dsp_out(256-90);if(sb_version>=0x200){dsp_out(0x48);dsp_out((HALF-1)&255);dsp_out((HALF-1)>>8);}sb_play();
  for(int i=0;i<30000&&sb_count<3;i++)io_wait(10); /* does the card really interrupt? */
  if(sb_count>=3)return 1;sb_stop();return 0;}
/* From start.S, interrupts off, on a stack of its own.  The card's line is shut while we work, so the clock may interrupt but this may not nest. */
void on_blaster(void){u8 bit=1<<(sb_irq&7);inb(sb_port+0xE);sb_count++;
  outb(pic(),inb(pic())|bit);if(sb_irq>7)outb(0xA0,0x20);outb(0x20,0x20);
  if(sb_version<0x200)sb_play();
  outb(0x0C,0);u16 left=inb(sb_dma*2+1);left|=inb(sb_dma*2+1)<<8; /* which half is playing? fill the other */
  snd_take();ASM("sti");snd_render(sb_buf+(left>=HALF&&left!=0xFFFF?HALF:0),HALF);ASM("cli");
  outb(pic(),inb(pic())&~bit);}

static void fm(u8 r,u8 v){static u8 now[256];static u8 known[256];if(known[r]&&now[r]==v)return;known[r]=1;now[r]=v;
  outb(0x388,r);for(int i=0;i<6;i++)inb(0x388);outb(0x389,v);for(int i=0;i<35;i++)inb(0x388);}
static void fm_off(void){for(int k=0;k<9;k++)fm(0xB0+k,0);for(int k=0;k<3;k++)fm(0x43+k,63);}
static int fm_start(void){fm(4,0x60);fm(4,0x80);u8 a=inb(0x388)&0xE0;fm(2,255);fm(4,0x21);io_wait(200);u8 b=inb(0x388)&0xE0;fm(4,0x60);fm(4,0x80);
  if(a||b!=0xC0)return 0;fm(1,0x20);fm(0xBD,0);fm(8,0);fm_off();
  for(int k=0;k<3;k++){fm(0x20+k,0x21);fm(0x23+k,0x21);fm(0x40+k,63);fm(0x60+k,0xF0);fm(0x63+k,0xF0);fm(0x80+k,0x0F);fm(0x83+k,0x0F);fm(0xE0+k,0);fm(0xE3+k,0);}return 1;}
/* 0.75 dB steps below full loudness */
static int fm_level(int v){if(v<=0)return 63;int down=0;while(v<128){v<<=1;down+=8;}down+=(255-v)*8/128;return down>63?63:down;}
static void fm_tick(void){static int frac;snd_take();for(frac+=21333;frac>0;frac-=4096)snd_step(); /* 5.208 steps a tick */
  for(int k=0;k<3;k++){int hiss=C.mode==2&&k<2&&C.r[8+k];u32 f=snd_pitch(k,SND_RATE/60);int v=snd_loud(k,SND_RATE/60);
    if(hiss)f=(f&~(C.r[8+k]<<8))+(C.r[8+k]<<7); /* the original flips these bits at random, far faster than the pitch: mostly the average is heard */
    if(f>0x7FFF)f=0xFFFF-f;
    u32 g=f*(C.mode==1?12964:10761)>>12;int b=0;while(g>1023){g>>=1;b++;}
    fm(0x20+k,0x21);fm(0x40+k,hiss?0x28:63);fm(0xC0+k,hiss?0x0E:0);
    fm(0x43+k,g?fm_level(v):63);fm(0xA0+k,g);fm(0xB0+k,0x20|b<<2|g>>8);}}
static void card_start(int wish){snd_init();if(wish!=QUIET&&wish!=ADLIB&&sb_start())card=BLASTER;else if(wish!=QUIET&&fm_start())card=ADLIB;}
static void card_stop(void){if(card==BLASTER)sb_stop();if(card==ADLIB)fm_off();card=QUIET;}
