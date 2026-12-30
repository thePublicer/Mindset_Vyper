/* A bot that finishes Vyper without cheats and writes the run as a movie.  Mac and Linux only (it uses fork).
 *   bot vyper.img out.vtas [seed] [workers]        10 to 15 minutes with 4 workers; the same seed gives the same movie
 *
 * About every six pictures it makes up 96 short plans, flies each from a copy of the machine, scores where that led, and really
 * flies the first pictures of the best one.  A plan is a thing to go for (an enemy, a flashing target, the gate), a weapon, a
 * speed and an offset, sometimes with a swerve first; steps() turns it into stick positions.  All the bot does to the game is
 * press keys and move the stick; it reads the game's memory to see. */
static int fast; /* a trial: leave out what is only seen or heard */
#define SKIP_DRAW (fast&&dst>=0xB8000)
#define SKIP_SOUND fast
#include "machine.h"
#include "tas.h"
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#define D(a) ((s16)r16(DATA,a))
#define U(a) r16(DATA,a)
static u8 dsk[DISK_SIZE];
static u32 rs=1;static u32 rnd(u32 n){rs=rs*1664525u+1013904223u;return (rs>>8)%n;}
static int wide(int lo,int hi,int i){return (int)((u32)U(lo+2*i)|(u32)U(hi+2*i)<<16);}
static int ox(int i){return wide(0xe1b2,0xe20a,i);}static int oy(int i){return D(0xe1de +2*i);}static int oz(int i){return D(0xe186+2*i);}
static int alive(int i){return U(0x55a4)>>i&1;}static int flash(int k){return U(0x0a74+2*k)==1;}
static int nflash(void){int n=0;for(int k=0;k<16;k++)n+=flash(k);return n;}
static int ndone(void){return __builtin_popcount(U(0x5502));}
static int nalive(void){return __builtin_popcount(U(0x55a4)&255);}
static int real; /* the main run records; trials do not */
static int field1(void){if(real){int r=tas_field();an=0;return r;}run_field();an=0;return 1;}
/* one picture with this stick (bits set = pressed: U1 D2 L4 R8 fire16 throttle32) */
static int F; static void pic(int j){long f=flips;int g=0;joy=63&~j;do{field1();F++;}while(flips==f&&++g<40);}

typedef struct{int type,idx,weapon,sp,ox,oy,tol,evj,evn,box;}Plan;
enum{ENEMY,TARGET,GATE,AUTO};
static int px[8],py[8],pv,vx[8],vy[8]; /* natural motion of the enemies */
static void track(void){int V=U(0x5564),dx=D(0x5544),C=U(0x5566),dy=D(0x5542);
  for(int i=0;i<8;i++){int x=ox(i),y=oy(i);if(pv){vx[i]=x-px[i]+(dx>0?V:dx<0?-V:0);vy[i]=y-py[i]+(dy>0?C:dy<0?-C:0);if(abs(vx[i])>4000)vx[i]=0;if(abs(vy[i])>3000)vy[i]=0;}px[i]=x;py[i]=y;}pv=1;}
static int boxz(int b){return D(0x1b50+2*b);}
static int coast(int amount,int V){return amount>=V*95/100?V*16/10:amount>=V*75/100?V*8/10:amount>=V*55/100?V*2/10:0;}
/* steer so that a thing at x,y comes to 0,0 */
static int aim(int x,int y,int tol){int s=U(0x555c),V=100*s,W=50*s,j=0;int dx=D(0x5544),dy=D(0x5542);
  int p=x-(dx>0?1:dx<0?-1:0)*coast(U(0x5564),V),q=y-(dy>0?1:dy<0?-1:0)*coast(U(0x5566),W);
  if(p>tol)j|=8;else if(p<-tol)j|=4;if(q>tol/2)j|=2;else if(q<-tol/2)j|=1;return j;}
static int tkey; /* space waits */
static void want_weapon(int laser){if(U(0x6390)!=laser&&!nk&&!tkey){keys[nk++]=0x3920;tkey=2;}else if(tkey)tkey--;}
static int bestbox(int k,int which){int b=56+8*k,best=b,a=-1;for(int i=0;i<8;i++){int w=wide(0x230c,0x1ff4,b+i)-wide(0x19c4,0x1e68,b+i),h=D(0x2498+2*(b+i));if(h<=0||w<=0)continue;int v=(w>>4)*(h>>4);if(which>=0&&i==which)return b+i;if(v>a)a=v,best=b+i;}return best;}
static int gone(void);static int gx(void);
static int cap=18000,linger; /* fuel above 32767 counts as none, so circle over the open gate, which burns it, down to this */
static int steps(Plan*p){ /* the stick for this picture */
  int s=U(0x555c),type=p->type,i=p->idx,j=0,laser=U(0x6390);
  if(gone())return 0;
  if(type==ENEMY&&!alive(i))type=AUTO;if(type==TARGET&&!flash(i))type=AUTO;
  if(ndone()==16)type=GATE;
  if(type==AUTO){int best=1<<30;for(int k=0;k<16;k++)if(flash(k)){int b=56+8*k,z=boxz(b);if(z<40)z+=1000;int c=z/s;if(c<best)best=c,type=TARGET,i=k;}
    for(int e=0;e<8;e++)if(alive(e)){int z=oz(e),c;int away=D(0xe236+2*e)==1;if(z<30)z+=1000;c=away?(z>600?(1000-z)/3+40:z/4):z/(s+4);c+=abs(ox(e))/(100*s);if(c<best)best=c,type=ENEMY,i=e;}}
  if(type==AUTO)return p->sp>s?33:0;
  int x,y,fire=0;
  if(type==GATE){x=gx()+p->ox*8+(linger?6000:0);y=D(0xe968)+650+p->oy*4+(linger?16000:0);if(p->evn-->0)return p->evj;j=aim(x,y,p->tol);if(s!=p->sp&&!(j&3))j|=32|(s<p->sp?1:2);return j;}
  if(type==TARGET){int b=bestbox(i,p->box),l=wide(0x19c4,0x1e68,b),r=wide(0x230c,0x1ff4,b),z=boxz(b);x=(l+r)/2+p->ox*(r-l)/200;int h=D(0x2498+2*b);y=D(0x2180+2*b)+h/2+p->oy*h/200+700;
    want_weapon(0);fire=!laser&&z>10&&z<290&&l<-100&&r>100&&abs(y)<h/2+100;
  }else{int z=oz(i),away=D(0xe236+2*i)==1,c=(p->weapon?16:7)+(away?s-16:s+4);if(c<1)c=1;int t=z>600?0:z/c;if(t>30)t=30;x=ox(i)+vx[i]*t+p->ox*8;y=oy(i)+vy[i]*t+(p->weapon?0:650)+p->oy*4;
    want_weapon(p->weapon);if(laser==p->weapon&&z<(p->weapon?170:290)&&z>10)fire=abs(x)<1500&&abs(y)<(p->weapon?900:700);}
  if(x>32000*4)x=32000*4;if(x<-32000*4)x=-32000*4;
  j=aim(x,y,p->tol);if(p->evn>0){p->evn--;j=p->evj;}
  if(s!=p->sp&&(!(j&3)||p->evn==0&&D(0x5542)==0&&abs(y)<4000)){j=(j&~3)|32|(s<p->sp?1:2);}
  if(fire)j|=16;return j;}
static int gone(void){return U(0x5504)||U(0x54bc);}
static int gx(void){return (wide(0x19c4,0x1e68,10)+wide(0x230c,0x1ff4,10))/2;}
static int phi(void){return 1000*ndone()+600*nflash();}
static int dead(void){return U(0x54d0)!=0&&U(0x54d0)!=5||D(0x54fe)<200;}
/* fly a plan for H pictures and score it: targets and kills soon, little fuel lost, something near to go for next */
static double value(Plan p,int H){int f0=F,ph=phi(),fu=D(0x54fe),sec=D(0x556a);double v=0;
  for(int n=0;n<H;n++){pic(steps(&p));track();double w=__builtin_exp(-(F-f0)/500.);int q=phi();
    if(D(0x54c8))return v+30000*w;
    if(gone()||D(0x556a)!=sec)return linger?v-20000:v+20000*w+2000;
    if(q!=ph){v+=(q-ph)*w;ph=q;}
    int g=D(0x54fe);if(g<fu-20)v-=(fu-g)*(g<900?3.:.6)*w;fu=g;if(dead())return v-50000;}
  /* what the end of the trial promises */
  if(linger)return v;
  if(ndone()==16&&sec<8){int z=boxz(10);if(z>900)z-=1000;if(z<0)z+=1000;return v-z*.5-(abs(gx())/(100.*U(0x555c))+abs(D(0xe968)+650)/(50.*U(0x555c)))*10;}
  double b=1e9;int s=U(0x555c);for(int e=0;e<8;e++)if(alive(e)){int z=oz(e),away=D(0xe236+2*e)==1;double c=away?(z>600?(s<14?(1000-z)/(16.-s)+10:200):s>16?z/(s-9.):150):z/(s+11.);c+=abs(ox(e))/(100.*s)*.5+abs(oy(e))/(50.*s)*.5;if(c<b)b=c;}
  if(b<1e8)v-=b*1.0;return v;}
#define NC 4096
static double*res;
static Plan random_plan(void){Plan p;int L[24],n=0;for(int i=0;i<8;i++)if(alive(i))L[n++]=i;for(int k=0;k<16;k++)if(flash(k)){L[n++]=100+k;L[n++]=100+k;}
  int g=n?L[rnd(n)]:-1;p.type=g<0?AUTO:g>=100?TARGET:ENEMY;p.idx=g>=100?g-100:g;if(ndone()==16)p.type=GATE;if(!rnd(12))p.type=AUTO,p.idx=0;
  p.weapon=p.type==ENEMY?rnd(2):0;static const int S[]={19,19,19,19,18,15,11,7};p.sp=S[rnd(8)];p.ox=rnd(3)?(int)rnd(121)-60:0;p.oy=rnd(3)?(int)rnd(121)-60:0;p.tol=300+rnd(1200);p.box=rnd(2)?-1:(int)rnd(8);
  p.evn=rnd(3)?0:2+rnd(14);static const int J[]={4,8,1,2,5,9,6,10,0};p.evj=J[rnd(9)];if(p.type==GATE&&!p.evn)p.tol=100+rnd(800);return p;}
static int workers=4,cands=96;
static Plan best;static int have;
/* choose the best of many trial flights */
static void decide(int H){static Plan C_[NC];int n=cands;for(int i=0;i<n;i++)C_[i]=random_plan();if(have)C_[0]=best;
  fflush(stdout);for(int w=0;w<workers;w++)if(!fork()){real=0;fast=1;static u8 m[MACHINE_SIZE];machine_save(m);int s1=pv,k1=tkey,A[4][8];memcpy(A[0],px,32);memcpy(A[1],py,32);memcpy(A[2],vx,32);memcpy(A[3],vy,32);
    for(int i=w;i<n;i+=workers){if(i>=workers){machine_load(m);pv=s1;tkey=k1;memcpy(px,A[0],32);memcpy(py,A[1],32);memcpy(vx,A[2],32);memcpy(vy,A[3],32);}res[i]=value(C_[i],H);}_exit(0);}
  for(int w=0;w<workers;w++){int st;wait(&st);if(st){fprintf(stderr,"a trial crashed\n");exit(1);}}
  int b=0;for(int i=1;i<n;i++)if(res[i]>res[b])b=i;best=C_[b];have=1;}
static void save(const char*f){char*t=movie_text();FILE*o=fopen(f,"w");fputs(t,o);fclose(o);free(t);}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static double t0;
static void tell(const char*w){printf("%5.0fs  %d:%05.2f %-8s sector %d targets left %2d flashing %d enemies %d fuel %d speed %d score %d\n",now()-t0,mv.n/3600,mv.n%3600/60.,w,D(0x556a)+1,16-ndone(),nflash(),nalive(),D(0x54fe),U(0x555c),U(0x551e));fflush(stdout);}
static int flying(void){return in_game()&&U(0x54d0)==0&&!U(0x54bc)&&!U(0x5570)&&r16(DATA,0x1b50+112);}
/* go through title, opening and tunnel to the next moment of normal flight */
static int look=4,slack=150;
static int tunnel(int sec){int g=0;while(!(flying()&&(sec<0||D(0x556a)==sec))){if(++g>60*150){tell("stuck");return 0;}
    if(!in_game()||U(0x54d0)){if(sec<0){if(nk<1&&g%8==0)keys[nk++]=0x3920;joy=63;field1();F++;continue;}if(dead())return 0;}
    /* in the tunnel: keep to the middle, looking a little ahead */
    int o=U(0xe390),a=o+look;if(a>0x18c)a=0x18c;int x=D(0xe62c+a)+1500,y=D(0xe968+a)+650,j=0;if(x>slack)j|=8;if(x<-slack)j|=4;if(y>slack*6/10)j|=2;if(y<-slack*6/10)j|=1;pic(U(0x5570)?0:j);}
  pv=0;have=0;tkey=0;return 1;}
/* fly the tunnel with several settings, keep the one that saves most fuel */
static void best_tunnel(int sec){static const int L[]={2,4,6,8,10,14},S[]={110,150,220,320};fflush(stdout);
  for(int w=0;w<workers;w++)if(!fork()){real=0;fast=1;static u8 m[MACHINE_SIZE];machine_save(m);for(int i=w;i<24;i+=workers){machine_load(m);look=L[i/4];slack=S[i%4];res[i]=-1;if(tunnel(sec))res[i]=D(0x54fe);}_exit(0);}
  for(int w=0;w<workers;w++)wait(0);int b=0;for(int i=1;i<24;i++)if(res[i]>res[b])b=i;look=L[b/4];slack=S[b%4];}
int main(int n,char**v){FILE*f=n>2?fopen(v[1],"rb"):0;if(!f||fread(dsk,1,DISK_SIZE,f)!=DISK_SIZE){fprintf(stderr,"bot vyper.img out.vtas [seed] [workers]\n");return 1;}fclose(f);
  const char*out=v[2];rs=n>3?atoi(v[3]):1;if(n>4)workers=atoi(v[4]);if(workers<1)workers=1;
  res=mmap(0,NC*8,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANON,-1,0);real=1;t0=now();tas_record(dsk);
  if(!tunnel(-1))return 1;tell("start");int d=-1,fl=-1;
  while(mv.n<60*60*60){int sec=D(0x556a);
    if(D(0x54c8)){joy=63;for(int i=0;i<1500;i++)field1();tell("won");save(out);return 0;}
    if(dead()){tell("lost");save(out);return 2;}
    if(gone()){tell("gate");pic(0);best_tunnel(sec+1);if(!tunnel(sec+1)){tell("lost");save(out);return 2;}tell("sector");save(out);d=-1;continue;}
    int l=ndone()==16&&sec<8&&D(0x54fe)>cap;if(l!=linger){linger=l;have=0;tell(l?"burn":"go on");}
    if(linger)best=(Plan){GATE,0,0,14,0,0,900,0,0,-1};else decide(ndone()==16?70:nflash()?34:44);
    for(int i=0,ph=phi();i<6&&!gone()&&!D(0x54c8)&&phi()==ph;i++){pic(steps(&best));track();}
    if(ndone()!=d||nflash()!=fl){d=ndone();fl=nflash();tell("");}}
  tell("too long");save(out);return 2;}
