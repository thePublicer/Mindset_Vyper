/* Fights over one sector, from your own disk image, and writes what the Amiga version needs to repeat that battle.
 *   cc -O2 -o capture port/amiga/capture.c -lm && capture vyper.img sector outdir [pictures]
 * outdir/battle.bin holds game data: it stays on your computer.  outdir/ref.bin (the game's memory and picture at every
 * main_loop) is for run68.c, the test on this computer.
 * "title" in place of the sector: outdir/title.bin (colours, notes, credits page and picture) and outdir/title_ref.bin (both
 * pictures and half a minute of the music, for run68.c).
 * "journey" in place of the number of pictures: outdir/journey.bin, a game from that sector through its gate and tunnel to the next, a new
 * game and a crash, with every change of memory and of both pages, for run68.c.
 * The original draws as fast as it can while an interrupt turns the pages.  Here the interrupt runs exactly when the game waits for
 * it, so that a picture depends on nothing but the stick. */
#include "../machine.h"
#define MOST 400
#define LOW 0xa280
#define HIGH 0x1ed00
static FILE*o;
static void p16(int v){fputc(v>>8&255,o);fputc(v&255,o);}
static void p32(u32 v){p16(v>>16);p16(v);}
static u16 d(int a){return r16(DATA,a);}
static void rows(FILE*f,u32 page){for(int y=0;y<200;y++)for(int k=0;k<2;k++)for(int x=0;x<320;x+=8){int v=0;for(int i=0;i<8;i++)v=v<<1|(gp(page,80,x+i,y)>>k&1);fputc(v,f);}}
static u32 sum(u32 page){u32 s=0;for(int y=0;y<200;y++)for(int k=0;k<2;k++)for(int x=0;x<320;x+=32){u32 v=0;for(int i=0;i<32;i++)v=v<<1|(gp(page,80,x+i,y)>>k&1);s=(s<<1|s>>31)+v;}return s;}
static void swapped(FILE*f){for(u32 a=LOW;a<HIGH;a+=2){fputc(M[a+1],f);fputc(M[a],f);}}
static void isr(void){if(in_isr)die("interrupt in an interrupt");sIP=IP;sCS=S[CS];sSP=R[SP];push(0xF000);push(0xFFF0);IP=isr_o;S[CS]=isr_s;in_isr=1;
  while(!(S[CS]==0xF000&&IP==0xFFF0))step();IP=sIP;S[CS]=sCS;in_isr=0;if(R[SP]!=sSP)die("interrupt stack");}
/* the stick: look around, up and down, and shoot most of the time */
static int stick(int n){int j=0x3f,t=n%120;if(t<10)j&=~2;else if(t<30)j&=~4;else if(t<38)j&=~1;else if(t<70)j&=~8;else if(t<78)j&=~2;else if(t<100)j&=~4;else if(t<106)j&=~1;
  if(n%4<2)j&=~16;if(n%50>40)j&=~32;return j;}
/* TRACE=n LABELS=file: prints every label passed in picture n, with the registers; run68 prints the same for its side */
static char*label[0x10000];static int tracing=-1;
static void labels(void){if(!getenv("TRACE"))return;tracing=atoi(getenv("TRACE"));FILE*f=fopen(getenv("LABELS"),"r");unsigned a;char n[60];while(f&&fscanf(f,"%x %59s",&a,n)==2)label[a&0xffff]=strdup(n);}
static void show(int n){if(n==tracing&&S[CS]==GAME&&label[IP])printf("%s ax %04x cx %04x dx %04x bx %04x si %04x di %04x bp %04x\n",label[IP],R[AX],R[CX],R[DX],R[BX],R[SI],R[DI],R[BP]);
  if(n==tracing&&S[CS]==GAME&&r8(GAME,IP)==0xCD&&r8(GAME,IP+1)==0xEF&&(R[AX]>>8==8||R[AX]>>8==9))for(int k=0,q=R[AX]>>8==8?10:5;k<R[CX];k++){printf("  %d at %04x, mode %d %d:",R[AX]>>8,IP,trans,rop);for(int i=0;i<q;i++)printf(" %04x",r16(S[ES],R[BX]+2*(q*k+i)));printf("  %d %d %d\n",R[SI],R[DI],R[DX]);}}
/* ---- the title ---- */
#define NOTES 0x14c /* in the title program: 26 sound registers before this, the tune from here to 9999 */
static uint64_t beat_at[2];static long beats;static int music;
static void title_sound(int m,u16 mask,const u8*g){sound_event(m,mask,g);if(m==1){music=1;an=0;}else if(music&&mask!=0xffff){beat_at[beats>0]=clk;beats++;}}
static void dots16(FILE*f){for(int y=0;y<200;y++)for(int x=0;x<320;x++)fputc(gp(active?0xBBE80:0xB8000,160,x,y),f);}
static void plane(int k){for(int y=0;y<200;y++)for(int x=0;x<320;x+=8){int v=0;for(int i=0;i<8;i++)v=v<<1|(gp(active?0xBBE80:0xB8000,160,x+i,y)>>k&1);fputc(v,o);}}
static int title(const u8*disk,const char*dir){char p[600];snprintf(p,sizeof p,"%s/title.bin",dir);o=fopen(p,"wb");snprintf(p,sizeof p,"%s/title_ref.bin",dir);FILE*ref=fopen(p,"wb");if(!o||!ref)return 1;
  boot(disk);on_sound=title_sound;u32 here;
  for(long g=0;here=S[CS]<<4,S[CS]!=0x54||r16(S[CS],IP)!=0x13CD;g++){if(g>40000000)die("no title");step();}
  for(int i=0;i<16;i++)p16(pal[i]);
  long at=ftell(o);p16(0);for(int i=0;i<26;i++)fputc(M[here+NOTES-0x34+i],o);
  for(int i=0;;i++){int w=r16(0x54,NOTES+2*i);p16(w);if(w==9999)break;if(i>900)die("no end to the tune");}
  while(ftell(o)<2048)fputc(0,o);
  if(border)die("a border that is not colour 0");
  for(int k=0;k<4;k++)for(int y=0;y<200;y++)for(int x=0;x<320;x++)if(k!=2&&gp(active?0xBBE80:0xB8000,160,x,y)>>k&1)die("credits in more than one colour");
  plane(2);dots16(ref);
  while(!music)run_field();
  for(int k=0;k<4;k++)plane(k);dots16(ref);for(int i=0;i<16;i++)fputc(pal[i]&255,ref),fputc(pal[i]>>8,ref);
  for(int i=0;i<60*32;i++){run_field();for(int k=0;k<an;k++){int q=abuf[k]*32767;fputc(q&255,ref);fputc(q>>8&255,ref);}an=0;}
  double beat=(double)(beat_at[1]-beat_at[0])/(beats-1)/CPU_HZ;int blocks=beat*3546895/359/32*256+.5; /* the Amiga counts it in 32 samples of its music */
  fseek(o,at,SEEK_SET);p16(blocks);fclose(o);fclose(ref);printf("title: %ld beats of %.4f s\n",beats,beat);return 0;}
/* ---- the journey: through the gate and the tunnel into the next sector (from the last one, to the ending), then a new game, a death
 * and the screen after it, and one more new game.  It is written as events: here the original was at main_loop (1) or waited for the
 * display (2).  Each holds the stick from then on, a key, what is changed in memory, the page on show, the colours, and what is new in
 * the memory and the two pages since the last event. */
static u8 image[HIGH-LOW+32000];static long events;
static void event(FILE*f,int type,int key,int*poke,int pokes){static u8 now[sizeof image];static u16 list[sizeof image];int n=0;
  p16(type);p16(joy|0x3f00);p16(key);p16(active);for(int i=0;i<4;i++)p16(pal[i]);p16(scrpos);p16(pokes);for(int i=0;i<2*pokes;i++)p16(poke[i]);
  for(u32 a=LOW;a<HIGH;a+=2)now[a-LOW]=M[a+1],now[a-LOW+1]=M[a];
  for(int g=0,at=HIGH-LOW;g<2;g++)for(int y=0;y<200;y++)for(int k=0;k<2;k++)for(int x=0;x<320;x+=8){const u8*q=M+(g?0xBBE80:0xB8000)+y*80+x/4;int v=0;for(int i=0;i<4;i++)v|=(q[0]>>(6-2*i)+k&1)<<(7-i)|(q[1]>>(6-2*i)+k&1)<<(3-i);now[at++]=v;}
  for(u32 i=0;i<sizeof image;i+=2)if(now[i]!=image[i]||now[i+1]!=image[i+1])list[n++]=i/2;
  p16(n);for(int i=0;i<n;i++){int a=2*list[i];p16(list[i]);p16(now[a]<<8|now[a+1]);}memcpy(image,now,sizeof image);events++;}
static int towards(int x,int want,int room,int less,int more){return x<want-room?less:x>want+room?more:0;}
static int journey(int sector){labels();int phase=0,since=0,asked=0,waits=0,tunnels=0;
  for(;;){int at=d(0x54bc)?(s16)d(0xe390):0; /* here at main_loop, or at a wait */
    int type=IP==0x0a?1:2,state=d(0x54d0),poke[8],pokes=0,key=0;since++;
#define POKE(a,b) (poke[2*pokes]=a,poke[2*pokes+1]=(b)&0xffff,pokes++)
    int x=(s16)d(0xe62c+at),y=(s16)d(0xe968+at),z=(s16)d(0xe7d8),n=events;
    joy=0x3f;joy&=~towards(x,!at&&z>700?-14050:-1500,at?500:300,4,8);if(at||z<900)joy&=~towards(y,-650,at?200:100,1,2);if(n%4<2)joy&=~16;
    if(phase==0){if(type==1&&!state&&(s16)d(0x54fe)<1500)POKE(0x54fe,2400);
      if(type==1&&!asked){asked=1;POKE(0x5502,0xffff);}
      if(sector==8&&d(0x54c8)&&!nk)key=0x3920;
      if(type==2&&at>100&&sector%3==1&&(s16)d(0x54fe)>200)POKE(0x54fe,150); /* run dry in the tunnel */
      if(type==1&&(s16)d(0x556a)!=sector&&!d(0x5570)){phase=1;since=0;}}
    else if(phase==1){joy=stick(n);if(type==1&&since==25){POKE(0x54c0,1);phase=2;since=0;}}
    else if(phase==2){joy=stick(n);if(type==1&&!d(0x5570)&&!state&&since>90){POKE(0x54fe,40);phase=3;since=0;}}
    else if(phase==3){if(state<0x270f)since=0;else{joy=0x3f;if(type==2&&since==20){if(sector&1)joy=0x2f;else key=0x3920;phase=4;since=0;}}}
    else{joy=stick(n);if(type==1&&since>60)break;}
    if(phase==0&&state>=0x270f){joy=0x3f;if(++waits==20)key=0x3920;}
    if(getenv("SAY")){static int was=-1;int k=type*100000+phase*10000+(state>9?9:state)*10+(at>0);if(k!=was||events%50==0)printf("event %ld type %d phase %d sector %d state %d x %d y %d z %d at %d fuel %d\n",events,type,phase,(s16)d(0x556a),state,x,y,z,at,(s16)d(0x54fe));was=k;}
    if(events>1500)die("the journey does not end");
    event(o,type,key&255,poke,pokes);
    for(int i=0;i<pokes;i++)w16(DATA,poke[2*i],poke[2*i+1]);if(key)keys[nk++]=key;
    int released=type==2; /* the display interrupt runs exactly here; the sound engine once for each wait */
    for(long k=0;;k++){if(k>90000000)die("the game went somewhere else");
      if(S[CS]==GAME&&r8(GAME,IP)==0x83&&r16(GAME,IP+2)==0x5532&&r8(GAME,IP+4)==99&&d(0x5532)!=99){if(IP!=0x1ac8&&!released)break;released=0;
        while(d(0x5532)!=99){w16(DATA,0x54be,d(0x5532)==2||d(0x54b8)==1?6:0);isr();if(flip_pending){active^=1;flip_pending=0;}}}
      show(events-1);step();if(flip_pending){active^=1;flip_pending=0;}if(S[CS]==GAME&&IP==0x0a)break;}}
  p16(0);printf("journey from sector %d: %ld events\n",sector,events);return 0;}
int main(int c,char**v){static u8 disk[DISK_SIZE];char p[600];if(c<4){fprintf(stderr,"capture vyper.img sector outdir [pictures]\n");return 1;}
  int pictures=c>4&&strcmp(v[4],"journey")?atoi(v[4]):300;if(pictures<1||pictures>MOST)return 1;
  FILE*f=fopen(v[1],"rb");if(!f||fread(disk,1,DISK_SIZE,f)!=DISK_SIZE||!disk_known(disk,DISK_SIZE)){fprintf(stderr,"%s is not the Vyper disk\n",v[1]);return 1;}fclose(f);
  if(!strcmp(v[2],"title"))return title(disk,v[3]);
  snprintf(p,sizeof p,"%s/battle.bin",v[3]);o=fopen(p,"wb");snprintf(p,sizeof p,"%s/ref.bin",v[3]);FILE*ref=fopen(p,"wb");if(!o||!ref)return 1;
  if(!fly_to(disk,atoi(v[2])))return 1;
  for(int i=0;i<4000&&(d(0x5570)||d(0x5556));i++)run_field(); /* the wipe at the start of a sector */
  for(long g=0;in_isr||S[CS]!=GAME||IP!=0x0a;g++){
    if(g>40000000)die("never at main_loop");
    if(in_isr&&S[CS]==0xF000&&IP==0xFFF0){IP=sIP;S[CS]=sCS;in_isr=0;continue;}
    if(clk>=next_field&&!in_isr&&IF_){next_field+=FIELD;fields++;render();an=0;if(flip_pending){active^=1;flip_pending=0;}
      sIP=IP;sCS=S[CS];sSP=R[SP];push(0xF000);push(0xFFF0);IP=isr_o;S[CS]=isr_s;in_isr=1;continue;}
    step();}
  if(c>4&&!strcmp(v[4],"journey")){fclose(o);snprintf(p,sizeof p,"%s/journey.bin",v[3]);o=fopen(p,"wb");return journey(atoi(v[2]));}
  labels();static u8 track[MOST];static u32 sums[MOST];u32 page=0;int shots=0;
  p16(pictures);for(int i=0;i<4;i++)p16(pal[i]);
  long at=ftell(o);for(int i=0;i<MOST;i++)fputc(0,o);for(int i=0;i<MOST;i++)p32(0);
  for(int i=32;i<128;i++)for(int k=0;k<8;k++)fputc(FONT[i][k],o);
  rows(o,0xB8000);rows(o,0xBBE80);swapped(o);
  for(int n=0;;n++){ /* here at main_loop */
    if(n){sums[n-1]=sum(page);swapped(ref);rows(ref,page);}
    if(n==pictures)break;
    track[n]=joy=stick(n);nk=0;w16(DATA,0x54fe,2400);
    for(int k=0;k==0||S[CS]!=GAME||IP!=0x0a;k++){
      if(k>4000000)die("the game went somewhere else");
      if(S[CS]==GAME&&r8(GAME,IP)==0x83&&r16(GAME,IP+2)==0x5532&&r8(GAME,IP+4)==99&&d(0x5532)!=99){ /* wait_flip */
        w16(DATA,0x54be,0);isr();if(flip_pending){active^=1;flip_pending=0;}w16(DATA,0x54be,6);isr();page=(u32)d(0x5574)<<4;}
      if(S[CS]==GAME&&IP==0x8c74)die("sector over");
      show(n);step();}
    for(int i=0;i<8;i++)shots+=d(0xd89a+2*i)==1;}
  fseek(o,at,SEEK_SET);fwrite(track,1,MOST,o);for(int i=0;i<MOST;i++)p32(sums[i]);
  fclose(o);fclose(ref);printf("sector %s: %d pictures, %.1f shots in the air\n",v[2],pictures,(double)shots/pictures);return 0;}
