/* Plays the same stretch of the game through the desktop sound model and through sound.h, writes both as WAV files and
 * compares loudness and pitch content.
 *   clang -O2 -w -o build/soundcheck port/dos/soundcheck.c $(pkg-config --cflags --libs sdl3) -lm; build/soundcheck vyper.img outdir */
#define main app_main
#include "../player.c"
#undef main
#define C D
#define GROUP GROUP2
#include "sound.h"
#undef GROUP
#undef C
static FILE*w[2];static float*pcm[2];
static void head(FILE*f,int rate,long n){u8 h[44]="RIFF    WAVEfmt ";u32*q=(u32*)(h+16);*(u32*)(h+4)=36+2*n;q[0]=16;*(u16*)(h+20)=1;*(u16*)(h+22)=1;*(u32*)(h+24)=rate;*(u32*)(h+28)=rate*2;*(u16*)(h+32)=2;*(u16*)(h+34)=16;memcpy(h+36,"data",4);*(u32*)(h+40)=2*n;fseek(f,0,0);fwrite(h,44,1,f);}
static long n0;
static void fft(double*a,double*b,int n){for(int i=1,j=0;i<n;i++){int k=n>>1;for(;j&k;k>>=1)j^=k;j^=k;if(i<j){double t=a[i];a[i]=a[j];a[j]=t;t=b[i];b[i]=b[j];b[j]=t;}}
  for(int l=2;l<=n;l*=2)for(int i=0;i<n;i+=l)for(int k=0;k<l/2;k++){double w=-2*M_PI*k/l,c=cos(w),s=sin(w),x=a[i+k+l/2]*c-b[i+k+l/2]*s,y=a[i+k+l/2]*s+b[i+k+l/2]*c;a[i+k+l/2]=a[i+k]-x;b[i+k+l/2]=b[i+k]-y;a[i+k]+=x;b[i+k]+=y;}}
static const double EDGE[8]={40,200,500,1000,2000,3000,4000,5500};
/* 0.17 s starting at time t: power in each band, and the strongest frequency */
static double hear(int k,double t,double*e){static const int N[2]={8192,2048};static const double F[2]={RATE,SND_RATE};static double a[8192],b[8192];int n=N[k];long o=t*F[k];double best=0,at=0;
  for(int i=0;i<n;i++){double h=.5-.5*cos(2*M_PI*i/n);a[i]=pcm[k][o+i]*h;b[i]=0;}fft(a,b,n);for(int i=0;i<7;i++)e[i]=0;
  for(int i=1;i<n/2;i++){double f=i*F[k]/n,q=(a[i]*a[i]+b[i]*b[i])/n/n;for(int j=0;j<7;j++)if(f>=EDGE[j]&&f<EDGE[j+1])e[j]+=q;if(q>best)best=q,at=f;}return at;}
static void compare(int from,int to,const char*name){double T[2][7]={0};int n=0,same=0,loud=0;double worst=0;
  for(double t=from;t<to-1;t+=.17,n++){double e[2][7],p[2],s[2]={0};for(int k=0;k<2;k++){p[k]=hear(k,t,e[k]);for(int j=0;j<7;j++)T[k][j]+=e[k][j],s[k]+=e[k][j];}
    if(s[0]>1e-6){loud++;if(fabs(p[0]-p[1])<=.03*p[0]+6)same++;double d=fabs(10*log10(s[0]/(s[1]+1e-12)));if(d>worst)worst=d;}}
  printf("%s: strongest pitch agrees in %d of %d windows; band level against the Mac player, dB:",name,same,loud);for(int j=0;j<7;j++)printf(" %+.1f",10*log10((T[1][j]+1e-12)/(T[0][j]+1e-12)));puts("");}
static void both(int m,u16 mask,const u8*g){sound_event(m,mask,g);if(m)snd_set_mode(m);else snd_write(mask,g);}
int main(int c,char**v){size_t l;u8*d=SDL_LoadFile(v[1],&l);char p[300];boot(d);snd_init();on_sound=both;double due=0;long n1=0;
  for(int k=0;k<2;k++){snprintf(p,300,"%s/%s.wav",v[2],k?"dos":"mac");w[k]=fopen(p,"wb");fseek(w[k],44,0);}
  int fields=c>3?atoi(v[3]):7200;pcm[0]=calloc(fields/60+2,4*RATE);pcm[1]=calloc(fields/60+2,4*SND_RATE);
  for(int i=0;i<fields;i++){if(i==2400)press(0x3920);if(i>3000)joy=0x3f&~(i/90%3==0?16:i/90%3==1?24:20);if(i==4000||i==5500)press(0x3920);
    run_field();for(int j=0;j<an;j++){s16 s=abuf[j]*32767;fwrite(&s,2,1,w[0]);pcm[0][n0++]=abuf[j];}an=0;
    due+=SND_RATE/60.;int n=due;due-=n;u8 b[400];snd_take();snd_render(b,n);for(int j=0;j<n;j++){s16 s=(b[j]-128)*170;fwrite(&s,2,1,w[1]);pcm[1][n1++]=(b[j]-128)/192.;}}
  head(w[0],RATE,n0);head(w[1],SND_RATE,n1);fclose(w[0]);fclose(w[1]);
  compare(3,39,"music");compare(48,fields/60,"play");}
