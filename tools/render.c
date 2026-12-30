/* render - pictures and sounds exactly as the players make them: this is their own code (port/machine.h).  For tools/assets.py.
 *   render picture shot.raw border tv|composite|monitor     RGB, 640 x 200, to standard output (border: number of the border's colour)
 *   render sound     reads lines "mode N", "write MASK r0..r25" (hex) and "run SECONDS"; 16-bit samples, 48000 a second, to standard output
 *   render theme vyper.img     samples of the title music, once through, as the players play it from the disk */
#include "../port/machine.h"
static void samples(int keep){for(int i=0;i<an&&keep;i++){float a=abuf[i];s16 x=(a<-1?-1:a>1?1:a)*32000;fwrite(&x,2,1,stdout);}an=0;}
/* the music sets up the chip, then writes once for each of its 12 x 8 ticks, and starts again */
static int beat;
static void note(int m,u16 mask,const u8*g){if(!m&&C.mode==1){render();samples(beat>1&&beat<98);beat++;}sound_event(m,mask,g);}
int main(int n,char**v){
  if(n==5&&!strcmp(v[1],"picture")){FILE*f=fopen(v[2],"rb");u8 p[34];if(!f||fread(dots,1,sizeof dots,f)!=sizeof dots||fread(p,1,34,f)!=34)return 1;
    look=!strcmp(v[4],"composite")?COMPOSITE:!strcmp(v[4],"monitor")?MONITOR:SHARP;
    u32 c[17];for(int i=0;i<17;i++)c[i]=colour(p[2*i]|p[2*i+1]<<8);paint(200,c,c[atoi(v[3])&15]);
    for(int i=0;i<200*640;i++){putchar(pix[i]>>16);putchar(pix[i]>>8);putchar(pix[i]);}return 0;}
  if(n==2&&!strcmp(v[1],"sound")){char w[16];double due=0;csp_init();
    while(scanf("%15s",w)==1){
      if(!strcmp(w,"mode")){int m;if(scanf("%d",&m)!=1)return 1;csp_mode(m);}
      else if(!strcmp(w,"write")){unsigned m,x;u8 g[26];if(scanf("%x",&m)!=1)return 1;for(int i=0;i<26;i++){if(scanf("%x",&x)!=1)return 1;g[i]=x;}csp_write(m,g);}
      else{double s;if(scanf("%lf",&s)!=1)return 1;for(due+=s*RATE;due>=1;due--){abuf[0]=csp_sample();an=1;samples(1);}}}
    return 0;}
  if(n==3&&!strcmp(v[1],"theme")){static u8 d[DISK_SIZE];FILE*f=fopen(v[2],"rb");if(!f||fread(d,1,DISK_SIZE,f)!=DISK_SIZE)return 1;
    boot(d);on_sound=note;while(fields<60*40&&beat<98){run_field();samples(beat>1&&beat<98);}return beat<98;}
  fprintf(stderr,"see the top of tools/render.c\n");return 1;}
