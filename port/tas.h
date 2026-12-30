/* Tool-assisted play: movies, save states and exact replay.  Shared by the desktop player and the tests; contains no game code or data.
 *
 * The machine in machine.h does the same every time it gets the same input at the same field (1/60 s).  So a movie is only the input of
 * every field since the disk was started.  tas_field() replaces run_field(): it notes what the player's own code has changed since
 * the field before (stick, new keys, cheats), or, when a movie plays, puts the movie's input there instead.
 *
 * A movie is a text file.  After the heading, each line is a number of fields and the stick held for them (U D L R, 1 fire, 2 throttle, or -),
 * with anything that happens at the first of them: key=HHHH cheats=N gate sector=1-9.  "check" lines are sums over the machine's memory,
 * to notice a replay that is out of step.  Take them out after changing a movie by hand. */
#define TAS_TIMING 1               /* raise this when a change to the machine makes old movies run differently */
#define TAS_MAX (60*60*60*100)     /* a hundred hours */
#define TAS_EVERY 600              /* fields between checks; a movie that lost some gets no later ones when you record on, only the one at the end */
enum{TAS_REC,TAS_PLAY};
enum{EV_KEY,EV_CHEATS,EV_GATE,EV_SECTOR};
typedef struct{int at,kind,val;}TasEvent;
typedef struct{int n,ne,nc;u8*stick;TasEvent*ev;u32*check;int cap,ecap,ccap;u32 end;int sealed;}Movie; /* check[i]: after (i+1)*TAS_EVERY fields */
static struct{int mode,pos,evpos,again,wrong,old_timing;u32 disk;int nk,cheats,gate,sector;}T; /* wrong: first field found out of step, or 0 */
static Movie mv;

/* ---- the whole machine, for save states ---- */
#define MACHINE(X) X(M)X(R)X(S)X(IP)X(CF)X(PF)X(AF)X(ZF)X(SF)X(TF)X(IF_)X(DF)X(OF)X(frame)X(in_isr)X(isr_o)X(isr_s)X(clk)X(gcp_done)X(clkq) \
  X(block_keys)X(gfx_on)X(scrpos)X(mode)X(rop)X(trans)X(active)X(flip_pending)X(border)X(pal)X(dst)X(dstw)X(dsth)X(cx0)X(cx1)X(cy0)X(cy1) \
  X(joy)X(keys)X(nk)X(curx)X(cury)X(segp)X(mod)X(reg)X(rm)X(es_)X(eo)X(aclk)X(C) \
  X(cheats)X(want_gate)X(want_sector)X(skip_tunnel)X(meddled)X(jumped)X(sIP)X(sCS)X(sSP)X(next_field)X(fields)X(flips)
#define X(v) +sizeof v
enum{MACHINE_SIZE=0 MACHINE(X)};
#undef X
static void machine_save(u8*p){
#define X(v) memcpy(p,&v,sizeof v);p+=sizeof v;
  MACHINE(X)
#undef X
}
static void machine_load(const u8*p){
#define X(v) memcpy(&v,p,sizeof v);p+=sizeof v;
  MACHINE(X)
#undef X
}
/* Everything the game can see, except the screen memory: rounding there may differ between processors. */
static u32 machine_sum(void){uint64_t h=0xcbf29ce484222325u,x;
#define MIX(v) h=(h^(v))*0x100000001b3u,h^=h>>29
  for(u32 a=0;a<0xB8000;a+=8){memcpy(&x,M+a,8);MIX(x);}
  for(int i=0;i<8;i++)MIX(R[i]);for(int i=0;i<4;i++)MIX(S[i]);MIX(IP);MIX(fl());MIX(clk);MIX(gcp_done);MIX((u32)nk);
#undef MIX
  return (u32)(h^h>>32);}

/* ---- movies ---- */
static void*room(void*p,int*cap,int need,size_t size){if(need<=*cap)return p;int c=*cap?*cap:4096;while(c<need)c*=2;p=realloc(p,c*size);if(!p)abort();*cap=c;return p;}
static void movie_event(Movie*m,int at,int kind,int val){m->ev=room(m->ev,&m->ecap,m->ne+1,sizeof*m->ev);TasEvent e={at,kind,val};m->ev[m->ne++]=e;}
static void movie_stick(Movie*m,int s){m->stick=room(m->stick,&m->cap,m->n+1,1);m->stick[m->n++]=s;}
static void movie_check(Movie*m,u32 c){m->check=room(m->check,&m->ccap,m->nc+1,sizeof*m->check);m->check[m->nc++]=c;}
static void movie_free(Movie*m){free(m->stick);free(m->ev);free(m->check);memset(m,0,sizeof*m);}
static void movie_cut(Movie*m,int n){m->n=n;while(m->ne&&m->ev[m->ne-1].at>=n)m->ne--;if(m->nc>n/TAS_EVERY)m->nc=n/TAS_EVERY;m->sealed=0;}
/* d becomes the first n fields of s */
static void movie_copy(Movie*d,const Movie*s,int n){movie_free(d);for(int i=0;i<n;i++)movie_stick(d,s->stick[i]);
  for(int i=0;i<s->ne&&s->ev[i].at<n;i++)movie_event(d,s->ev[i].at,s->ev[i].kind,s->ev[i].val);for(int i=0;i<s->nc&&i<n/TAS_EVERY;i++)movie_check(d,s->check[i]);}
/* do both start with the same n fields? */
static int movie_same(const Movie*a,const Movie*b,int n){if(a->n<n||b->n<n||(n&&memcmp(a->stick,b->stick,n)))return 0;
  for(int i=0;;i++){int x=i<a->ne&&a->ev[i].at<n,y=i<b->ne&&b->ev[i].at<n;if(!x||!y)return x==y;if(a->ev[i].at!=b->ev[i].at||a->ev[i].kind!=b->ev[i].kind||a->ev[i].val!=b->ev[i].val)return 0;}}
static int movie_cheats(const Movie*m){for(int i=0;i<m->ne;i++)if(m->ev[i].kind!=EV_KEY&&(m->ev[i].kind!=EV_CHEATS||m->ev[i].val))return 1;return 0;}

/* ---- running ---- */
static void tas_remember(void){T.nk=nk;T.cheats=cheats;T.gate=want_gate;T.sector=want_sector;}
static u32 tas_crc(const u8*d,int n){u32 c=~0u;for(int i=0;i<n;i++){c^=d[i];for(int k=0;k<8;k++)c=c>>1^(0xEDB88320u&-(c&1));}return ~c;}
/* Start the disk and record.  Cheats already chosen stay on, and go into the movie. */
static void tas_record(const u8*d){int c=cheats;boot(d);cheats=0;movie_free(&mv);T.mode=TAS_REC;T.pos=T.evpos=T.wrong=T.again=T.old_timing=0;T.disk=tas_crc(d,DISK_SIZE);tas_remember();cheats=c;}
/* The recording ends here: note the sum at its end, unless the end is already known. */
static void tas_seal(void){if(T.mode==TAS_REC&&!mv.sealed){int k=nk;nk=T.nk;mv.end=machine_sum();nk=k;mv.sealed=1;}} /* without keys that wait for the next field */
static void tas_watch(const u8*d){tas_seal();boot(d);cheats=0;T.mode=TAS_PLAY;T.pos=T.evpos=T.wrong=0;tas_remember();}
/* Leave the movie here and record on; what came after is dropped. */
static void tas_take_over(void){if(T.mode==TAS_REC)return;if(T.pos<mv.n){movie_cut(&mv,T.pos);T.again++;}T.mode=TAS_REC;tas_remember();}
static int tas_over(void){return T.mode==TAS_PLAY?T.pos>=mv.n:T.pos>=TAS_MAX;}
/* One field.  0 if the movie is over (then nothing runs). */
static int tas_field(void){
  if(tas_over())return 0;
  if(T.mode==TAS_REC){mv.sealed=0;
    for(int i=T.nk;i<nk;i++)movie_event(&mv,T.pos,EV_KEY,keys[i]);
    if(cheats!=T.cheats)movie_event(&mv,T.pos,EV_CHEATS,cheats);
    if(want_gate&&!T.gate)movie_event(&mv,T.pos,EV_GATE,1);
    if(want_sector!=T.sector&&want_sector>=0)movie_event(&mv,T.pos,EV_SECTOR,want_sector);
    movie_stick(&mv,joy&63);joy&=63;
  }else{nk=T.nk;cheats=T.cheats;want_gate=T.gate;want_sector=T.sector;joy=mv.stick[T.pos];
    for(;T.evpos<mv.ne&&mv.ev[T.evpos].at<=T.pos;T.evpos++){int x=mv.ev[T.evpos].val;switch(mv.ev[T.evpos].kind){
      case EV_KEY:if(nk<60)keys[nk++]=x;break;case EV_CHEATS:cheats=x;break;case EV_GATE:want_gate=1;break;case EV_SECTOR:want_sector=x;}}}
  run_field();T.pos++;
  if(T.pos%TAS_EVERY==0){int i=T.pos/TAS_EVERY-1;if(T.mode==TAS_REC){if(mv.nc==i)movie_check(&mv,machine_sum());}else if(i<mv.nc&&!T.wrong&&mv.check[i]!=machine_sum())T.wrong=T.pos;}
  if(T.mode==TAS_PLAY&&T.pos==mv.n&&mv.sealed&&!T.wrong&&mv.end!=machine_sum())T.wrong=T.pos;
  tas_remember();return 1;}

/* ---- save states: in memory only, because they hold the game ---- */
#define SLOTS 10
static struct{u8*m;Movie mv;int pos;}slot[SLOTS];
static void slot_save(int i){if(!slot[i].m&&!(slot[i].m=malloc(MACHINE_SIZE)))abort();
  /* input that waits for the next field is not part of the state */
  int a=nk,b=cheats,c=want_gate,d=want_sector;nk=T.nk;cheats=T.cheats;want_gate=T.gate;want_sector=T.sector;machine_save(slot[i].m);nk=a;cheats=b;want_gate=c;want_sector=d;
  slot[i].pos=T.pos;movie_copy(&slot[i].mv,&mv,T.pos);}
/* Recording: go on from there, with the input that led there.  Playing: move there, if it is in this movie; -1 if it is not. */
static int slot_load(int i){if(!slot[i].m)return 0;int p=slot[i].pos;
  if(T.mode==TAS_PLAY){if(!movie_same(&mv,&slot[i].mv,p))return -1;}else{movie_copy(&mv,&slot[i].mv,p);T.again++;}
  machine_load(slot[i].m);T.pos=p;T.evpos=0;while(T.evpos<mv.ne&&mv.ev[T.evpos].at<p)T.evpos++;if(T.wrong>p)T.wrong=0;an=0;tas_remember();return 1;}
static void slots_clear(void){for(int i=0;i<SLOTS;i++){free(slot[i].m);slot[i].m=0;movie_free(&slot[i].mv);}}

/* ---- movie files ---- */
static void put(char**b,int*n,int*cap,const char*s){int l=(int)strlen(s);*b=room(*b,cap,*n+l+1,1);memcpy(*b+*n,s,l+1);*n+=l;}
/* The movie as text, to be freed by the caller. */
static char*movie_text(void){char*b=0,l[160];int n=0,cap=0,e=0;tas_seal();
#define PUT(...) (snprintf(l,sizeof l,__VA_ARGS__),put(&b,&n,&cap,l))
  PUT("VYPER-TAS 1\ntiming %d\ndisk %08x\nfields %d\nagain %d\ncheated %s\n",T.mode==TAS_PLAY&&T.old_timing?T.old_timing:TAS_TIMING,T.disk,mv.n,T.again,movie_cheats(&mv)?"yes":"no");
  for(int i=0;i<mv.n;){int s=mv.stick[i],j=i+1,k=e;while(k<mv.ne&&mv.ev[k].at<=i)k++;
    while(j<mv.n&&mv.stick[j]==s&&!(k<mv.ne&&mv.ev[k].at==j))j++;
    char w[8];int c=0;for(int k=0;k<6;k++)if(!(s>>k&1))w[c++]="UDLR12"[k];if(!c)w[c++]='-';w[c]=0;PUT("%d %s",j-i,w);
    for(;e<mv.ne&&mv.ev[e].at<=i;e++){int x=mv.ev[e].val;switch(mv.ev[e].kind){case EV_KEY:PUT(" key=%04x",x);break;case EV_CHEATS:PUT(" cheats=%d",x);break;case EV_GATE:PUT(" gate");break;default:PUT(" sector=%d",x+1);}}
    PUT("\n");i=j;}
  for(int i=0;i<mv.nc;i++)PUT("check %d %08x\n",(i+1)*TAS_EVERY,mv.check[i]);
  if(mv.sealed)PUT("check end %08x\n",mv.end);
#undef PUT
  return b;}
static int is_movie(const void*d,size_t n){return n>=12&&!memcmp(d,"VYPER-TAS 1",11)&&(((const char*)d)[11]=='\n'||((const char*)d)[11]=='\r');}
/* Read a movie and start playing it.  0, or what is wrong with it (then the movie in hand is unchanged).  s ends with a 0. */
static const char*movie_open(const char*s,const u8*d){static char bad[100];Movie m={0};int again=0,timing=TAS_TIMING,line=0,fields_said=-1;u32 dk=0;int have=0;
#define BAD(...) do{snprintf(bad,sizeof bad,__VA_ARGS__);movie_free(&m);return bad;}while(0)
  while(*s){char l[2048],w[64];int n=0,at;while(*s&&*s!='\n'){if(n==sizeof l-1)BAD("Line %d of the movie is too long.",line+1);l[n++]=*s++;}if(*s)s++;while(n&&(l[n-1]=='\r'||l[n-1]==' '))n--;l[n]=0;line++;
    if(line==1||!n||*l=='#')continue;
    int v;unsigned x;char*e;
    if(sscanf(l,"timing %d",&v)==1){timing=v;continue;}if(sscanf(l,"disk %x",&x)==1){dk=x;have=1;continue;}if(sscanf(l,"fields %d",&v)==1){fields_said=v;continue;}
    if(sscanf(l,"again %d",&v)==1){again=v<0?0:v;continue;}if(!strncmp(l,"cheated ",8))continue;
    if(sscanf(l,"check end %x",&x)==1){m.end=x;m.sealed=1;continue;}
    if(sscanf(l,"check %d %x",&v,&x)==2){if(v!=(m.nc+1)*TAS_EVERY)BAD("Line %d of the movie: checks are out of order.",line);movie_check(&m,x);continue;}
    long c=strtol(l,&e,10);if(e==l||*e!=' '||c<1||c>TAS_MAX-m.n)BAD("Line %d of the movie is not understood.",line);
    at=m.n;int stick=63,first=1;
    while(*e){while(*e==' ')e++;if(!*e)break;int k=0;while(*e&&*e!=' '){if(k<63)w[k++]=*e;e++;}w[k]=0;
      if(first){first=0;for(char*q=w;*q;q++){static const char U[]="UDLR12";const char*z=strchr(U,*q);if(z)stick&=~(1<<(z-U));else if(strcmp(w,"-"))BAD("Line %d of the movie is not understood.",line);}}
      else if(sscanf(w,"key=%x",&x)==1&&x<65536)movie_event(&m,at,EV_KEY,x);
      else if(sscanf(w,"cheats=%d",&v)==1&&v>=0&&v<8)movie_event(&m,at,EV_CHEATS,v);
      else if(!strcmp(w,"gate"))movie_event(&m,at,EV_GATE,1);
      else if(sscanf(w,"sector=%d",&v)==1&&v>=1&&v<=9)movie_event(&m,at,EV_SECTOR,v-1);
      else BAD("Line %d of the movie is not understood.",line);}
    if(first)BAD("Line %d of the movie is not understood.",line);
    while(c--)movie_stick(&m,stick);}
  if(!m.n)BAD("The movie is empty.");
  if(m.nc>m.n/TAS_EVERY)BAD("The movie has checks after its end.");
  if(m.sealed&&fields_said!=m.n)BAD("Part of the movie is missing.");
  if(!have||dk!=tas_crc(d,DISK_SIZE))BAD("The movie was made with a different disk.");
#undef BAD
  movie_free(&mv);mv=m;T.mode=TAS_PLAY;T.disk=dk;T.again=again;T.old_timing=timing==TAS_TIMING?0:timing;tas_watch(d);return 0;}
