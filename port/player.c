/* Vyper player: runs the player's own vyper.img in a window.  Contains no game code or data.
 *   Vyper [vyper.img] [movie.vtas]
 *   Vyper --help                                                what a player needs to know; --test and --selftest are only listed here
 *   Vyper --test vyper.img seconds outdir ["second:cmd ..."]     no window; cmd = key=HHHH joy=UDLR12 joy=- shot=name
 *                                                              cheats=1|2|4 gate sector=1-9 poke=SEG:OFS=VAL
 *                                                              also writes outdir/test.vtas, a movie of the run (not after poke)
 *   Vyper --replay vyper.img movie.vtas                         no window, full speed: is the movie exact, and what happens in it
 *   Vyper --video vyper.img movie.vtas out.mp4 [tv|composite|monitor]   make a video of the movie (needs ffmpeg)
 *   Vyper --selftest vyper.img seconds out.bmp ["second:key ..."]   real window and sound, then report and quit; keys by SDL name,
 *                                                              or a movie file to drop on the window, or an mp4 file to make */
#define _USE_MATH_DEFINES
#define _CRT_SECURE_NO_WARNINGS
#include "machine.h"
#include "tas.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "video.h"
/* ---- test mode ---- */
static int test(int n,char**v){size_t len;u8*d=SDL_LoadFile(v[2],&len);if(!d||len!=DISK_SIZE||n<5){fprintf(stderr,"bad arguments or disk\n");return 1;}
  tas_record(d);int poked=0;outdir=v[4];const char*sc=n>5?v[5]:"";int secs=atoi(v[3]);char p[600];snprintf(p,sizeof p,"%s/test.wav",outdir);
  FILE*o=fopen(p,"wb");u32 ns=0;u8 h[44]={0};fwrite(h,1,44,o);long f0=0;double pk=0,sum=0;
  for(long f=0;f<secs*60L;f++){
    for(const char*q=sc;*q;){char*e;double t=strtod(q,&e);char cmd[64]={0};int k=0;q=*e==':'?e+1:e;while(*q&&*q!=' '&&k<63)cmd[k++]=*q++;while(*q==' ')q++;
      if((long)(t*60+.5)!=f)continue;if(!strncmp(cmd,"key=",4))keys[nk++]=strtol(cmd+4,0,16);else if(!strncmp(cmd,"shot=",5))shot(cmd+5);
      else if(!strncmp(cmd,"joy=",4)){joy=0x3f;for(char*j=cmd+4;*j;j++){char*z=strchr("UDLR12",*j);if(z)joy&=~(1<<(z-"UDLR12"));}}
      else if(!strncmp(cmd,"cheats=",7))cheats=atoi(cmd+7);else if(!strcmp(cmd,"gate"))want_gate=1;else if(!strncmp(cmd,"sector=",7))go_to_sector(atoi(cmd+7)-1);
      else if(!strncmp(cmd,"poke=",5)){unsigned s,a,x;sscanf(cmd+5,"%x:%x=%x",&s,&a,&x);w16(s,a,x);poked=1;}}
    tas_field();
    for(int i=0;i<an;i++){s16 x=SDL_clamp(abuf[i],-1.f,1.f)*32000;fwrite(&x,2,1,o);sum+=abuf[i]*abuf[i];if(fabsf(abuf[i])>pk)pk=fabsf(abuf[i]);}ns+=an;an=0;
    if(f%300==299){printf("%3lds %-5s pictures/s %4.1f  sound rms %.3f peak %.3f  fuel %d score %d sector %d\n",(f+1)/60,in_game()?"game":"title",(flips-f0)/5.,sqrt(sum/(RATE*5)),pk,(s16)r16(0xa28,0x54fe),r16(0xa28,0x551e),(s16)r16(0xa28,0x556a));f0=flips;sum=pk=0;}}
  u32 w[11]={0x46464952,36+ns*2,0x45564157,0x20746d66,16,1|1<<16,RATE,RATE*2,2|16<<16,0x61746164,ns*2};rewind(o);fwrite(w,4,11,o);fclose(o);
  if(!poked){char*t=movie_text();snprintf(p,sizeof p,"%s/test.vtas",outdir);SDL_SaveFile(p,t,strlen(t));free(t);}return 0;}

/* ---- tool-assisted play ---- */
static const char*clock_text(int f){static char b[4][24];static int i;i=(i+1)&3;snprintf(b[i],sizeof b[i],"%d:%05.2f",f/3600,f%3600/60.);return b[i];}
/* what the game says about itself; the same words on the screen and in a report */
static int targets_left(void){int n=0;for(u16 t=r16(DATA,0x5502);t;t&=t-1)n++;return 16-n;}
static const char*game_text(void){static char b[100];if(!in_game())return "title";
  snprintf(b,sizeof b,"sector %d  targets left %d  fuel %d  score %d",sector_now()+1,targets_left(),(s16)r16(DATA,0x54fe),r16(DATA,0x551e));return b;}
static int replay(int n,char**v){size_t l,m;u8*d=n>3?SDL_LoadFile(v[2],&l):0;char*t=n>3?SDL_LoadFile(v[3],&m):0;
  if(!d||l!=DISK_SIZE||!t){fprintf(stderr,"bad arguments, disk or movie\n");return 1;}
  const char*e=is_movie(t,m)?movie_open(t,d):"That is not a movie.";if(e){printf("%s\n",e);return 1;}
  if(T.old_timing)printf("note: made with other timing (%d; this player: %d)\n",T.old_timing,TAS_TIMING);
  int s=-1;while(tas_field()){an=0;if(sector_now()!=s){s=sector_now();printf("%9s  %s\n",clock_text(T.pos),game_text());}}
  printf("%9s  end: %s\n%d fields, %d re-records, cheats: %s\n",clock_text(T.pos),game_text(),mv.n,T.again,movie_cheats(&mv)?"yes":"no");
  if(T.wrong){printf("OUT OF STEP by %s\n",clock_text(T.wrong));return 1;}
  if(!mv.nc&&!mv.sealed)printf("The movie has no checks, so this cannot say whether it is exact.\n");else printf("exact: %08x\n",machine_sum());return 0;}

static const char HELP[]=
  "Vyper Player: plays Vyper (Synapse Software, 1984) from your own disk image. The game is not included.\n\n"
  "  %s [vyper.img] [movie.vtas]\n"
  "      Open the player. Without a disk it uses the one of last time. A movie is played.\n\n"
  "  %s --replay vyper.img movie.vtas\n"
  "      Check a movie without a window: is it exact, when was each sector reached, the final score.\n\n"
  "  %s --video vyper.img movie.vtas out.mp4 [tv|composite|monitor]\n"
  "      Make an MP4 of a movie. Needs the free program ffmpeg (ffmpeg.org).\n\n"
  "  %s --help\n"
  "      Show this.\n\n"
  "Keys\n"
  "  Arrows or WASD  steer (up dives)      Z or Ctrl   fire\n"
  "  X or Shift      hold for throttle     Space       laser or missile\n"
  "  Return          scanner view          P           crosshair\n"
  "  Tab             pause                 Escape      restart\n"
  "  C  colours   M  mute   F  full screen   O  open a disk or movie   - and =  speed\n"
  "  T  tool-assisted play (record, save states, make a video); its keys, the cheats and more:\n"
  "     https://github.com/thePublicer/Mindset_Vyper\n";
static int help(const char*q){
#ifdef _WIN32
  if(_fileno(stdout)<0){char t[4000];SDL_snprintf(t,sizeof t,HELP,q,q,q,q);SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"Vyper Player",t,0);return 0;} /* a window program has no console to write to */
#endif
  printf(HELP,q,q,q,q);return 0;}
static int make_video(int n,char**v){size_t l,m;u8*d=n>4?SDL_LoadFile(v[2],&l):0;char*t=n>4?SDL_LoadFile(v[3],&m):0;static const char*L[]={"tv","composite","monitor"};SDL_PathInfo f;
  if(!d||l!=DISK_SIZE||!t){fprintf(stderr,"bad arguments, disk or movie\n");return 1;}
  if(n>5){look=-1;for(int i=0;i<LOOKS;i++)if(!strcmp(v[5],L[i]))look=i;if(look<0){fprintf(stderr,"the picture is tv, composite or monitor\n");return 1;}}
  if(SDL_GetPathInfo(v[4],&f)){fprintf(stderr,"%s is there already\n",v[4]);return 1;}
  const char*e=is_movie(t,m)?movie_open(t,d):"That is not a movie.";if(e){fprintf(stderr,"%s\n",e);return 1;}
  if(!video_start(v[4],d)){fprintf(stderr,"%s\n",video_why);return 1;}
  int r,p=0;while(!(r=video_step()))if(video_percent()>=p+10){p=video_percent();printf("%d%%\n",p);fflush(stdout);}
  if(r<0){fprintf(stderr,"%s\n",video_why);return 1;}
  printf("%s: %s, %d pictures\n",v[4],clock_text(mv.n),mv.n);if(V.was_wrong)printf("note: the movie went OUT OF STEP by %s\n",clock_text(V.was_wrong));return 0;}

/* ---- finding the disk ---- */
static u8 disk[DISK_SIZE]; static int have_disk; static char prefs[1024],why[256],folder[900];
static char note[120]; static Uint64 note_until;
static void say(const char*f,...){va_list a;va_start(a,f);SDL_vsnprintf(note,sizeof note,f,a);va_end(a);note_until=SDL_GetTicks()+2000;}
static int tas,tas_used,dirty; /* the TAS keys are on; were on during this movie; it has input that is in no file */
/* A recording made with the TAS keys on is never lost: what was not saved goes into the player's own folder. */
static void keep_movie(void){if(tas_used&&dirty&&have_disk&&mv.n){SDL_Time t=0;SDL_DateTime d={0};SDL_GetCurrentTime(&t);SDL_TimeToDateTime(t,&d,true);
    char p[1024];SDL_snprintf(p,sizeof p,"%sunsaved-%04d%02d%02d-%02d%02d%02d.vtas",folder,d.year,d.month,d.day,d.hour,d.minute,d.second);char*x=movie_text();SDL_SaveFile(p,x,strlen(x));free(x);}
  tas_used=tas;dirty=0;}
static bool load(const char*path){size_t len;u8*d=SDL_LoadFile(path,&len);
  if(!d){SDL_snprintf(why,sizeof why,"That file could not be opened.");return false;}
  if(is_movie(d,len)){keep_movie();const char*e=have_disk?movie_open((char*)d,disk):"Open your vyper.img first, then the movie.";SDL_free(d);
    if(e){if(have_disk)say("%s",e);else SDL_snprintf(why,sizeof why,"%s",e);}else{tas=1;say("Movie: %s%s",clock_text(mv.n),T.old_timing?", made with other timing":"");}return false;}
  bool ok=disk_known(d,len);
  if(ok){keep_movie();slots_clear();memcpy(disk,d,len);have_disk=1;char*cwd=path[0]=='/'||path[0]=='\\'||strchr(path,':')?0:SDL_GetCurrentDirectory();char full[2048];SDL_snprintf(full,sizeof full,"%s%s",cwd?cwd:"",path);SDL_free(cwd);SDL_SaveFile(prefs,full,strlen(full));}
  else SDL_snprintf(why,sizeof why,"That is not the Vyper disk this player knows.\nIt needs the 166,400-byte vyper.img.");
  SDL_free(d);return ok;}
static SDL_AtomicInt picked; static char pick[1024];
static void SDLCALL chosen(void*u,const char*const*l,int f){(void)u;(void)f;if(l&&*l){SDL_strlcpy(pick,*l,sizeof pick);SDL_SetAtomicInt(&picked,1);}}

static const struct{SDL_Scancode sc;u16 code;}KEY[]={{SDL_SCANCODE_SPACE,0x3920},{SDL_SCANCODE_P,0x1970},{SDL_SCANCODE_RETURN,0x1c0d},{SDL_SCANCODE_ESCAPE,0x011b}};
static const struct{SDL_Scancode sc;int bit;}JOY[]={{SDL_SCANCODE_UP,0},{SDL_SCANCODE_DOWN,1},{SDL_SCANCODE_LEFT,2},{SDL_SCANCODE_RIGHT,3},{SDL_SCANCODE_W,0},{SDL_SCANCODE_S,1},
  {SDL_SCANCODE_A,2},{SDL_SCANCODE_D,3},{SDL_SCANCODE_Z,4},{SDL_SCANCODE_LCTRL,4},{SDL_SCANCODE_X,5},{SDL_SCANCODE_LSHIFT,5},{SDL_SCANCODE_RSHIFT,5}};
static bool cheat_key(SDL_Scancode sc){static const char*N[]={"Endless fuel","Shield","Missiles always destroy targets"};
  if(sc>=SDL_SCANCODE_1&&sc<=SDL_SCANCODE_3){int b=sc-SDL_SCANCODE_1;cheats^=1<<b;say("%s: %s",N[b],cheats>>b&1?"on":"off");return true;}
  if(sc==SDL_SCANCODE_G){if(in_game()){want_gate=1;say("All targets destroyed");}return true;}
  if(sc==SDL_SCANCODE_N||sc==SDL_SCANCODE_B){int s=want_sector>=0?want_sector:sector_now();if(s<0)return true;s=(s+(sc==SDL_SCANCODE_N?1:8))%9;go_to_sector(s);say("Sector %d",s+1);return true;}
  return false;}
static void press(u16 k){if(nk<60)keys[nk++]=k;}

/* ---- the TAS keys ---- */
static int cur_slot=1,steps,step_picture,save_len; static SDL_AtomicInt save_result;
static void SDLCALL save_to(void*u,const char*const*l,int f){(void)f;char*t=u;if(l&&*l){char p[1100];SDL_snprintf(p,sizeof p,"%s%s",*l,strlen(*l)>5&&!strcmp(*l+strlen(*l)-5,".vtas")?"":".vtas");
    SDL_SetAtomicInt(&save_result,SDL_SaveFile(p,t,strlen(t))?1:2);}free(t);}
static SDL_AtomicInt video_picked; static char video_out[1100];
static void SDLCALL video_to(void*u,const char*const*l,int f){(void)u;(void)f;if(l&&*l){size_t k=strlen(*l);SDL_snprintf(video_out,sizeof video_out,"%s%s",*l,k>4&&!strcmp(*l+k-4,".mp4")?"":".mp4");SDL_SetAtomicInt(&video_picked,1);}}
/* 0: not one of them; 1: done; 2: done, now wait; 3: done, now run */
static int tas_key(SDL_Scancode sc,SDL_Window*win){
  if(sc>=SDL_SCANCODE_1&&sc<=SDL_SCANCODE_0){cur_slot=(sc-SDL_SCANCODE_1+1)%10;say("State %d%s",cur_slot,slot[cur_slot].m?"":" (empty)");return 1;}
  switch(sc){
  case SDL_SCANCODE_PERIOD:steps++;step_picture=0;return 2;
  case SDL_SCANCODE_SLASH:steps++;step_picture=1;return 2;
  case SDL_SCANCODE_V:slot_save(cur_slot);say("Saved state %d at %s",cur_slot,clock_text(T.pos));return 1;
  case SDL_SCANCODE_L:{int r=slot_load(cur_slot);if(r>0){dirty|=T.mode==TAS_REC;say("State %d, %s",cur_slot,clock_text(T.pos));return 2;}say(r?"State %d is not from this movie":"State %d is empty",cur_slot);return 1;}
  case SDL_SCANCODE_R:keep_movie();tas_record(disk);say("New recording");return 3;
  case SDL_SCANCODE_U:tas_watch(disk);say("Movie from the start");return 3;
  case SDL_SCANCODE_J:if(T.mode==TAS_REC){say("Already recording");return 1;}tas_take_over();tas_used=dirty=1;say("Recording on from %s",clock_text(T.pos));return 2;
  case SDL_SCANCODE_K:{if(!mv.n)return 1;static const SDL_DialogFileFilter F[]={{"Vyper movie","vtas"}};save_len=mv.n;SDL_ShowSaveFileDialog(save_to,movie_text(),win,F,1,"vyper.vtas");return 2;}
  case SDL_SCANCODE_E:{if(!mv.n)return 1;static const SDL_DialogFileFilter F[]={{"MP4 video","mp4"}};SDL_ShowSaveFileDialog(video_to,0,win,F,1,"vyper.mp4");return 2;}
  default:break;}
  if(T.mode==TAS_PLAY){bool in=sc==SDL_SCANCODE_G||sc==SDL_SCANCODE_N||sc==SDL_SCANCODE_B;for(size_t i=0;i<SDL_arraysize(KEY);i++)in|=KEY[i].sc==sc;if(in){say("A movie is playing; J takes over");return 1;}}
  return 0;}
static void tas_draw(SDL_Renderer*ren,int W,bool paused,double speed){char l[3][120],s[8]="------";for(int i=0;i<6;i++)if(!(joy>>i&1))s[i]="UDLR12"[i];
  if(T.mode==TAS_PLAY)SDL_snprintf(l[0],120,"MOVIE %s of %s  field %d%s%s",clock_text(T.pos),clock_text(mv.n),T.pos,T.wrong?"  OUT OF STEP since ":"",T.wrong?clock_text(T.wrong):"");
  else SDL_snprintf(l[0],120,"REC %s  field %d",clock_text(T.pos),T.pos);
  SDL_snprintf(l[1],120,"%s  state %d%s  re-records %d  %d%%%s%s",s,cur_slot,slot[cur_slot].m?"":" (empty)",T.again,(int)(speed*100+.5),paused?"  waiting":"",movie_cheats(&mv)?"  CHEATS":"");
  SDL_snprintf(l[2],120,"%s",game_text());
  float z=SDL_max(1,(int)(W/640));size_t w=0;for(int i=0;i<3;i++)w=SDL_max(w,strlen(l[i]));SDL_SetRenderScale(ren,z,z);SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);SDL_SetRenderDrawColor(ren,0,0,0,170);
  SDL_FRect q={4,4,w*8+12,40};SDL_RenderFillRect(ren,&q);SDL_SetRenderDrawColor(ren,255,T.wrong?120:255,T.wrong?120:255,255);for(int i=0;i<3;i++)SDL_RenderDebugText(ren,10,9+i*11,l[i]);SDL_SetRenderScale(ren,1,1);}

int main(int n,char**v){
  for(int i=1;i<n;i++)if(!strcmp(v[i],"--help")||!strcmp(v[i],"-h"))return help(v[0]);
  if(n>1&&!strcmp(v[1],"--test"))return test(n,v);
  if(n>1&&!strcmp(v[1],"--replay"))return replay(n,v);
  if(n>1&&!strcmp(v[1],"--video"))return make_video(n,v);
  int self=n>4&&!strcmp(v[1],"--selftest");if(n>1&&!self&&!strncmp(v[1],"--",2)){fprintf(stderr,"%s: no such option, or something is missing after it. Try --help.\n",v[1]);return 1;}
  double self_end=self?atof(v[3]):0;const char*self_out=self?v[4]:0,*self_keys=n>5?v[5]:"";bool n_keys=*self_keys;long starved=0,queued=0,loops=0;if(self){v[1]=v[2];n=2;}
  SDL_SetAppMetadata("Vyper Player","1.0","io.github.thepublicer.vyperplayer");
  if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD)){fprintf(stderr,"%s\n",SDL_GetError());return 1;}
  SDL_Window*win;SDL_Renderer*ren;
  if(!SDL_CreateWindowAndRenderer("Vyper",1024,768,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY,&win,&ren)){fprintf(stderr,"%s\n",SDL_GetError());return 1;}
  SDL_SetRenderVSync(ren,1);
  SDL_Texture*tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,640,200);SDL_SetTextureScaleMode(tex,SDL_SCALEMODE_NEAREST);
  SDL_AudioSpec as={SDL_AUDIO_F32,1,RATE};SDL_AudioStream*au=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&as,0,0);if(au)SDL_ResumeAudioStreamDevice(au);
  char*pp=SDL_GetPrefPath("thePublicer","VyperPlayer");SDL_snprintf(folder,sizeof folder,"%s",pp?pp:"");SDL_snprintf(prefs,sizeof prefs,"%sdisk.txt",folder);SDL_free(pp);
  if(self){size_t l;u8*d=SDL_LoadFile(v[1],&l);if(!d||l!=DISK_SIZE)return 1;memcpy(disk,d,l);have_disk=1;SDL_free(d);}
  else for(int i=1;i<n;i++)load(v[i]);
  if(!have_disk){size_t l;char*s=SDL_LoadFile(prefs,&l);if(s){load(s);SDL_free(s);if(have_disk)for(int i=1;i<n;i++)load(v[i]);}} /* a movie, with the disk of last time */
  if(!have_disk&&n<2)why[0]=0;
  if(have_disk&&T.mode==TAS_REC)tas_record(disk);
  if(au){static float quiet[RATE/25];SDL_PutAudioStreamData(au,quiet,sizeof quiet);}
  SDL_Gamepad*pad=0;bool run=true,paused=false,mute=false,stopped=false;double debt=0,speed=1;Uint64 last=SDL_GetTicksNS(),title_at=1;
  while(run){SDL_Event e;
    if(SDL_GetAtomicInt(&video_picked)){SDL_SetAtomicInt(&video_picked,0);paused=true;if(au)SDL_ClearAudioStream(au);if(!video_start(video_out,disk))say("%s",video_why);}
    while(SDL_PollEvent(&e))if(V.on&&e.type!=SDL_EVENT_QUIT){if(e.type==SDL_EVENT_KEY_DOWN&&e.key.scancode==SDL_SCANCODE_ESCAPE){video_end(0);say("No video made");}}else switch(e.type){
      case SDL_EVENT_QUIT:run=false;break;
      case SDL_EVENT_DROP_FILE:if(load(e.drop.data))tas_record(disk);else if(tas)paused=false;title_at=1;break;
      case SDL_EVENT_GAMEPAD_ADDED:if(!pad)pad=SDL_OpenGamepad(e.gdevice.which);break;
      case SDL_EVENT_GAMEPAD_REMOVED:if(pad&&SDL_GetGamepadID(pad)==e.gdevice.which){SDL_CloseGamepad(pad);pad=0;}break;
      case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if(e.gbutton.button==SDL_GAMEPAD_BUTTON_START){paused=!paused;title_at=1;}
        else if(have_disk&&!in_game())press(0x3920);
        else if(e.gbutton.button==SDL_GAMEPAD_BUTTON_BACK)press(0x011b);
        else if(e.gbutton.button==SDL_GAMEPAD_BUTTON_WEST)press(0x3920);
        else if(e.gbutton.button==SDL_GAMEPAD_BUTTON_NORTH)press(0x1c0d);
        else if(e.gbutton.button==SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)press(0x1970);
        break;
      case SDL_EVENT_WINDOW_FOCUS_LOST:if(in_game()&&!self)paused=true;title_at=1;break;
      case SDL_EVENT_KEY_DOWN:{SDL_Scancode sc=e.key.scancode;if(e.key.repeat&&!(tas&&(sc==SDL_SCANCODE_PERIOD||sc==SDL_SCANCODE_SLASH)))break;
        if(e.key.mod&SDL_KMOD_GUI){if(sc==SDL_SCANCODE_F)SDL_SetWindowFullscreen(win,!(SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN));
          if(sc==SDL_SCANCODE_O)SDL_ShowOpenFileDialog(chosen,0,win,0,0,0,false);break;}
        title_at=1;
        if(!have_disk){if(sc==SDL_SCANCODE_RETURN||sc==SDL_SCANCODE_SPACE)SDL_ShowOpenFileDialog(chosen,0,win,0,0,0,false);break;}
        if(sc==SDL_SCANCODE_TAB){paused=!paused;break;}
        if(sc==SDL_SCANCODE_T){tas=!tas;tas_used|=tas;if(!tas&&speed<.5)speed=1;break;}
        if(tas||T.mode==TAS_PLAY){int w=tas_key(sc,win);if(w==2)paused=true;else if(w==3)paused=false;if(w){if(au&&w>1)SDL_ClearAudioStream(au);break;}
          if(sc==SDL_SCANCODE_MINUS){speed=speed>1.01?speed-.25:speed>.11?speed-.1:.1;break;}
          if(sc==SDL_SCANCODE_EQUALS){speed=speed<.99?speed+.1:SDL_min(4,speed+.25);break;}
          if(sc>=SDL_SCANCODE_1&&sc<=SDL_SCANCODE_3)break;}
        else if(paused){paused=false;break;}
        if(sc==SDL_SCANCODE_M){mute=!mute;break;}
        if(sc==SDL_SCANCODE_C){static const char*N[]={"TV colours","TV, composite: stripes blend","Monitor colours"};look=(look+1)%LOOKS;say("%s",N[look]);break;}
        if(sc==SDL_SCANCODE_MINUS){speed=SDL_max(.5,speed-.05);break;}
        if(sc==SDL_SCANCODE_EQUALS){speed=SDL_min(2,speed+.05);break;}
        if(sc==SDL_SCANCODE_F||sc==SDL_SCANCODE_F11){SDL_SetWindowFullscreen(win,!(SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN));break;}
        if(sc==SDL_SCANCODE_O){SDL_ShowOpenFileDialog(chosen,0,win,0,0,0,false);break;}
        if(cheat_key(sc))break;
        int hit=0;for(int i=0;i<4;i++)if(KEY[i].sc==sc){press(KEY[i].code);hit=1;}
        if(!hit&&!in_game())press(0x3920);
        break;}}
    {int r=SDL_GetAtomicInt(&save_result);if(r){SDL_SetAtomicInt(&save_result,0);if(r==1&&save_len==mv.n)dirty=0;say(r==1?"Movie saved":"The movie could not be saved");}}
    if(SDL_GetAtomicInt(&picked)){SDL_SetAtomicInt(&picked,0);if(load(pick))tas_record(disk);else if(tas)paused=false;last=SDL_GetTicksNS();title_at=1;}
    if(V.on){int r=0;Uint64 t=SDL_GetTicks();while(!r&&SDL_GetTicks()-t<30)r=video_step();
      if(!r)say("Making the video: %d%%  (Esc stops)",video_percent());else if(r<0)say("%s",video_why);else say(V.was_wrong?"Video ready, but the movie was out of step":"Video ready");if(r)note_until+=3000;}
    const bool*k=SDL_GetKeyboardState(0);if(!V.on)joy=0x3f;
    if(!V.on&&!(SDL_GetModState()&SDL_KMOD_GUI))for(size_t i=0;i<SDL_arraysize(JOY);i++)if(k[JOY[i].sc])joy&=~(1<<JOY[i].bit);
    if(pad&&!V.on){int x=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTX),y=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTY);
#define B(b) SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_##b)
      if(y<-12000||B(DPAD_UP))joy&=~1;if(y>12000||B(DPAD_DOWN))joy&=~2;if(x<-12000||B(DPAD_LEFT))joy&=~4;if(x>12000||B(DPAD_RIGHT))joy&=~8;
      if(B(SOUTH))joy&=~16;if(B(EAST)||B(RIGHT_SHOULDER)||SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>12000)joy&=~32;}
    Uint64 now=SDL_GetTicksNS();double dt=(now-last)/1e9;last=now;
    if(have_disk&&!paused&&!stopped){debt+=SDL_min(dt,.1)*60*speed;
      while(debt>=1){debt-=1;dirty|=T.mode==TAS_REC;if(!tas_field()){debt=0;paused=true;tas=1;title_at=1;say(T.wrong?"The movie is over, but it was out of step":"The movie is over");break;}}
      /* keep sound close behind the picture: drop samples if the queue grows past a tenth of a second */
      if(au&&an){if(mute)memset(abuf,0,an*sizeof*abuf);if(SDL_GetAudioStreamQueued(au)<(int)(RATE/10*sizeof(float)))SDL_PutAudioStreamData(au,abuf,an*sizeof*abuf);}an=0;
      if(self&&au&&fields>30){int q=SDL_GetAudioStreamQueued(au);starved+=q==0;queued+=q;loops++;}}
    /* one field, or as many as it takes to the next picture */
    if(have_disk&&tas&&paused&&!V.on)for(;steps>0;steps--){long f=flips;int g=0;do{dirty|=T.mode==TAS_REC;if(!tas_field()){steps=0;break;}}while(step_picture&&flips==f&&++g<60);}
    steps=0;if(paused)an=0;
    if(self)while(*self_keys){static char w[300];char*r;int i=0;double t=strtod(self_keys,&r);if(*r!=':'||SDL_GetTicks()<t*1000)break;r++;while(*r&&*r!=' '){if(i<299)w[i++]=*r;r++;}w[i]=0;while(*r==' ')r++;self_keys=r;
      SDL_Event x={0};if(strstr(w,".vtas")){x.type=SDL_EVENT_DROP_FILE;x.drop.data=w;SDL_PushEvent(&x);break;}if(strstr(w,".mp4")){SDL_strlcpy(video_out,w,sizeof video_out);SDL_SetAtomicInt(&video_picked,1);break;}
      for(char*q=w;*q;q++)if(*q=='_')*q=' ';x.type=SDL_EVENT_KEY_DOWN;x.key.scancode=SDL_GetScancodeFromName(w);x.key.down=true;SDL_PushEvent(&x);}
    if(self){static int s1;if(!s1&&!n_keys&&fields>60*6){s1=1;press(0x1c0d);}if(n_keys?SDL_GetTicks()>=self_end*1000:fields>=self_end*60){SDL_Surface*f=SDL_RenderReadPixels(ren,0);SDL_SaveBMP(f,self_out);
      printf("fields %ld in %.2f s, pictures %ld, in game %d, audio %s: queue average %.0f ms, empty %ld of %ld\n",fields,SDL_GetTicks()/1000.,flips,in_game(),au?SDL_GetCurrentAudioDriver():"none",loops?queued*1000./loops/4/RATE:0,starved,loops);run=false;}}
    if(title_at){title_at=0;char t[160];SDL_snprintf(t,sizeof t,"Vyper%s%s",paused?tas?" - paused (Tab)":" - paused (press any key)":"",mute?" - muted":"");
      if(speed<.99||speed>1.01)SDL_snprintf(t+strlen(t),sizeof t-strlen(t)," - speed %d%%",(int)(speed*100+.5));SDL_SetWindowTitle(win,t);}
    u32 bc=have_disk?colour(pal[border]):0xFF101020;SDL_SetRenderDrawColor(ren,bc>>16,bc>>8,bc,255);SDL_RenderClear(ren);
    int W,H;SDL_GetRenderOutputSize(ren,&W,&H);
    if(have_disk){picture();SDL_UpdateTexture(tex,0,pix,640*4);
      /* INT EEh/03h: a step is 7.4 of the Mindset's 640 dots across and 5.33 of its 400 lines down; 8Bh is the middle */
      float h=SDL_min(H/1.06f,W/1.06f*3/4),w=h*4/3;SDL_FRect r={(W-w)/2+((scrpos&15)-11)*w*37/3200,(H-h)/2+((scrpos>>4)-8)*h/75,w,h};SDL_RenderTexture(ren,tex,0,&r);
      if(paused&&!tas){SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);SDL_SetRenderDrawColor(ren,0,0,0,120);SDL_RenderFillRect(ren,0);}
      if(SDL_GetTicks()<note_until){float z=SDL_max(1,(int)(W/480)),tw=strlen(note)*8+12,ny=tas?H/z-28:8;SDL_SetRenderScale(ren,z,z);SDL_FRect q={8,ny,tw,20};
        SDL_SetRenderDrawColor(ren,0,0,0,255);SDL_RenderFillRect(ren,&q);SDL_SetRenderDrawColor(ren,255,255,255,255);SDL_RenderDebugText(ren,14,ny+6,note);SDL_SetRenderScale(ren,1,1);}
      if(tas&&!V.on)tas_draw(ren,W,paused,speed);
    }else{float z=SDL_max(1,W/480);SDL_SetRenderScale(ren,z,z);SDL_SetRenderDrawColor(ren,255,255,255,255);
      SDL_RenderDebugText(ren,40,60,"VYPER PLAYER");SDL_RenderDebugText(ren,40,84,"Drop your vyper.img on this window,");SDL_RenderDebugText(ren,40,98,"or press Return to choose it.");
      char t[256];SDL_strlcpy(t,why,sizeof t);char*s=t;for(int y=126;s&&*s;y+=14){char*q=strchr(s,'\n');if(q)*q++=0;SDL_RenderDebugText(ren,40,y,s);s=q;}SDL_SetRenderScale(ren,1,1);}
    SDL_RenderPresent(ren);
  }
  if(V.on)video_end(0);
  keep_movie();SDL_Quit();return 0;}
