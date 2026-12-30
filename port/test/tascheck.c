/* tascheck disk.img [minutes] [seed] [movie to write]: play wildly, with save states and restarts, then replay the movie and compare everything.
 *   cc -O2 -w -o build/tascheck port/test/tascheck.c -lm && build/tascheck vyper.img 3 */
#include "../machine.h"
#include "../tas.h"
static u32 rs=1;static u32 rnd(u32 n){rs=rs*1664525u+1013904223u;return (rs>>8)%n;}
int main(int n,char**v){static u8 d[DISK_SIZE],a[MACHINE_SIZE],b[MACHINE_SIZE];FILE*f=n>1?fopen(v[1],"rb"):0;if(!f||fread(d,1,DISK_SIZE,f)!=DISK_SIZE)return 1;
  int N=(n>2?atof(v[2]):3)*3600,bad=0;rs=n>3?atoi(v[3]):1;
#define NEED(w,ok) do{int o=(ok);printf("%s %s\n",o?"ok   ":"WRONG",w);bad+=!o;}while(0)
  cheats=2;tas_record(d);long loads=0;static float snd[RATE*4];int hits[9]={0};
  while(mv.n<N){if(!rnd(20))joy=rnd(64);static const u16 K[]={0x3920,0x1970,0x1c0d,0x3920,0x3920,0x3920};
    if(!rnd(in_game()?90:120)&&nk<10)keys[nk++]=in_game()&&!rnd(40)?0x011b:K[rnd(6)];
    if(in_game()){if(!rnd(1500))cheats=rnd(8)|2;if(!rnd(2500))want_gate=1;if(!rnd(2500))go_to_sector(rnd(9));}
    if(!rnd(400))slot_save(rnd(SLOTS));if(!rnd(1100)){if(slot_load(rnd(SLOTS))>0)loads++;}
    tas_field();an=0;int s=sector_now();if(s>=0&&s<9)hits[s]++;}
  machine_save(a);char*t=movie_text();printf("%d fields, %d events, %ld states loaded, %d bytes; sectors",mv.n,mv.ne,loads,(int)strlen(t));for(int i=0;i<9;i++)printf(" %d",hits[i]);puts("");
  if(n>4){FILE*o=fopen(v[4],"w");fputs(t,o);fclose(o);}
  slots_clear();const char*e=movie_open(t,d);NEED("movie reads back",!e);if(e){puts(e);return 1;}
  char*t2=movie_text();NEED("and writes the same text",!strcmp(t,t2));
  while(tas_field())an=0;machine_save(b);NEED("replay ends in exactly the same machine",!memcmp(a,b,MACHINE_SIZE)&&!T.wrong);
  /* a state in the middle of a replay, and the sound after it */
  tas_watch(d);while(T.pos<N/2)tas_field(),an=0;slot_save(0);int k=0;for(int i=0;i<200;i++){tas_field();memcpy(snd+k,abuf,an*4);k+=an;an=0;}
  NEED("state loads while playing",slot_load(0)==1&&T.pos==N/2);int same=1,q=0;for(int i=0;i<200;i++){tas_field();same&=!memcmp(snd+q,abuf,an*4);q+=an;an=0;}NEED("the same sound after it",same&&q==k);
  while(tas_field())an=0;machine_save(b);NEED("and the same end",!memcmp(a,b,MACHINE_SIZE)&&!T.wrong);
  /* a changed movie must be noticed */
  u32 end=machine_sum();tas_watch(d);mv.stick[N/2]^=63;for(int i=N/2;i<N/2+30&&i<N;i++)mv.stick[i]=mv.stick[N/2];while(tas_field())an=0;
  /* the stick does nothing at some moments; then the end is the same.  Memory alone does not tell: the clock or a register may differ */
  int differs=machine_sum()!=end;printf("      (the change %s)\n",differs?"made a difference":"left the end as it was");NEED("a changed movie is noticed",!differs||T.wrong>N/2);
  /* a movie without its checks, or without the later ones, recorded on in the middle: only its end can be checked, and that must be right */
  for(int keep=0;keep<2;keep++){char*c=strdup(t),*p=strstr(c,"\ncheck ");if(p&&keep)p=strstr(p+1,"\ncheck ");if(p)p[1]=0;e=movie_open(c,d);free(c);NEED(keep?"a movie with only its first check opens":"a movie without checks opens",!e);if(e)continue;
    while(T.pos<N/2)tas_field(),an=0;tas_take_over();for(int i=0;i<2*TAS_EVERY+50;i++){joy=rnd(64);tas_field();an=0;}machine_save(a);c=movie_text();
    e=movie_open(c,d);while(!e&&tas_field())an=0;machine_save(b);NEED("recorded on, it replays exactly",!e&&mv.sealed&&!T.wrong&&!memcmp(a,b,MACHINE_SIZE));free(c);}
  /* damaged files */
  int refused=0,tries=300;for(int i=0;i<tries;i++){char*c=strdup(t);int l=strlen(c);for(int j=0;j<3;j++)c[rnd(l)]=rnd(255)+1;if(rnd(2))c[rnd(l)]=0;if(movie_open(c,d))refused++;free(c);}printf("ok    %d of %d damaged files refused, no crash\n",refused,tries);
  d[DISK_SIZE-1]^=1;NEED("another disk is refused",movie_open(t,d)!=0);
  return bad!=0;}
