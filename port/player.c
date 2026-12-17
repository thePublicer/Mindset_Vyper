/* Vyper player: runs the player's own vyper.img in a window.  Contains no game code or data.
 *   Vyper [vyper.img]
 *   Vyper --test vyper.img seconds outdir ["second:cmd ..."]     no window; cmd = key=HHHH joy=UDLR12 joy=- shot=name
 *                                                              cheats=1|2|4 gate sector=1-9 poke=SEG:OFS=VAL
 *   Vyper --selftest vyper.img seconds out.bmp                  real window and sound, then report and quit */
#define _USE_MATH_DEFINES
#define _CRT_SECURE_NO_WARNINGS
#include "machine.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
/* ---- test mode ---- */
static int test(int n,char**v){size_t len;u8*d=SDL_LoadFile(v[2],&len);if(!d||len!=DISK_SIZE||n<5){fprintf(stderr,"bad arguments or disk\n");return 1;}
  boot(d);outdir=v[4];const char*sc=n>5?v[5]:"";int secs=atoi(v[3]);char p[600];snprintf(p,sizeof p,"%s/test.wav",outdir);
  FILE*o=fopen(p,"wb");u32 ns=0;u8 h[44]={0};fwrite(h,1,44,o);long f0=0;double pk=0,sum=0;
  for(long f=0;f<secs*60L;f++){
    for(const char*q=sc;*q;){char*e;double t=strtod(q,&e);char cmd[64]={0};int k=0;q=*e==':'?e+1:e;while(*q&&*q!=' '&&k<63)cmd[k++]=*q++;while(*q==' ')q++;
      if((long)(t*60+.5)!=f)continue;if(!strncmp(cmd,"key=",4))keys[nk++]=strtol(cmd+4,0,16);else if(!strncmp(cmd,"shot=",5))shot(cmd+5);
      else if(!strncmp(cmd,"joy=",4)){joy=0x3f;for(char*j=cmd+4;*j;j++){char*z=strchr("UDLR12",*j);if(z)joy&=~(1<<(z-"UDLR12"));}}
      else if(!strncmp(cmd,"cheats=",7))cheats=atoi(cmd+7);else if(!strcmp(cmd,"gate"))want_gate=1;else if(!strncmp(cmd,"sector=",7))go_to_sector(atoi(cmd+7)-1);
      else if(!strncmp(cmd,"poke=",5)){unsigned s,a,x;sscanf(cmd+5,"%x:%x=%x",&s,&a,&x);w16(s,a,x);}}
    run_field();
    for(int i=0;i<an;i++){s16 x=SDL_clamp(abuf[i],-1.f,1.f)*32000;fwrite(&x,2,1,o);sum+=abuf[i]*abuf[i];if(fabsf(abuf[i])>pk)pk=fabsf(abuf[i]);}ns+=an;an=0;
    if(f%300==299){printf("%3lds %-5s pictures/s %4.1f  sound rms %.3f peak %.3f  fuel %d score %d sector %d\n",(f+1)/60,in_game()?"game":"title",(flips-f0)/5.,sqrt(sum/(RATE*5)),pk,(s16)r16(0xa28,0x54fe),r16(0xa28,0x551e),(s16)r16(0xa28,0x556a));f0=flips;sum=pk=0;}}
  u32 w[11]={0x46464952,36+ns*2,0x45564157,0x20746d66,16,1|1<<16,RATE,RATE*2,2|16<<16,0x61746164,ns*2};rewind(o);fwrite(w,4,11,o);fclose(o);return 0;}

/* ---- finding the disk ---- */
static u8 disk[DISK_SIZE]; static int have_disk; static char prefs[1024],why[256];
static bool load(const char*path){size_t len;u8*d=SDL_LoadFile(path,&len);
  if(!d){SDL_snprintf(why,sizeof why,"That file could not be opened.");return false;}
  bool ok=disk_known(d,len);
  if(ok){memcpy(disk,d,len);have_disk=1;char*cwd=path[0]=='/'||path[0]=='\\'||strchr(path,':')?0:SDL_GetCurrentDirectory();char full[2048];SDL_snprintf(full,sizeof full,"%s%s",cwd?cwd:"",path);SDL_free(cwd);SDL_SaveFile(prefs,full,strlen(full));}
  else SDL_snprintf(why,sizeof why,"That is not the Vyper disk this player knows.\nIt needs the 166,400-byte vyper.img.");
  SDL_free(d);return ok;}
static SDL_AtomicInt picked; static char pick[1024];
static void SDLCALL chosen(void*u,const char*const*l,int f){(void)u;(void)f;if(l&&*l){SDL_strlcpy(pick,*l,sizeof pick);SDL_SetAtomicInt(&picked,1);}}

static const struct{SDL_Scancode sc;u16 code;}KEY[]={{SDL_SCANCODE_SPACE,0x3920},{SDL_SCANCODE_P,0x1970},{SDL_SCANCODE_RETURN,0x1c0d},{SDL_SCANCODE_ESCAPE,0x011b}};
static const struct{SDL_Scancode sc;int bit;}JOY[]={{SDL_SCANCODE_UP,0},{SDL_SCANCODE_DOWN,1},{SDL_SCANCODE_LEFT,2},{SDL_SCANCODE_RIGHT,3},{SDL_SCANCODE_W,0},{SDL_SCANCODE_S,1},
  {SDL_SCANCODE_A,2},{SDL_SCANCODE_D,3},{SDL_SCANCODE_Z,4},{SDL_SCANCODE_LCTRL,4},{SDL_SCANCODE_X,5},{SDL_SCANCODE_LSHIFT,5},{SDL_SCANCODE_RSHIFT,5}};
static char note[80]; static Uint64 note_until;
static void say(const char*f,...){va_list a;va_start(a,f);SDL_vsnprintf(note,sizeof note,f,a);va_end(a);note_until=SDL_GetTicks()+2000;}
static bool cheat_key(SDL_Scancode sc){static const char*N[]={"Endless fuel","Shield","Missiles always destroy targets"};
  if(sc>=SDL_SCANCODE_1&&sc<=SDL_SCANCODE_3){int b=sc-SDL_SCANCODE_1;cheats^=1<<b;say("%s: %s",N[b],cheats>>b&1?"on":"off");return true;}
  if(sc==SDL_SCANCODE_G){if(in_game()){want_gate=1;say("All targets destroyed");}return true;}
  if(sc==SDL_SCANCODE_N||sc==SDL_SCANCODE_B){int s=want_sector>=0?want_sector:sector_now();if(s<0)return true;s=(s+(sc==SDL_SCANCODE_N?1:8))%9;go_to_sector(s);say("Sector %d",s+1);return true;}
  return false;}
static void press(u16 k){if(nk<60)keys[nk++]=k;}

int main(int n,char**v){
  if(n>1&&!strcmp(v[1],"--test"))return test(n,v);
  int self=n>4&&!strcmp(v[1],"--selftest");double self_end=self?atof(v[3]):0;const char*self_out=self?v[4]:0;long starved=0,queued=0,loops=0;if(self){v[1]=v[2];n=2;}
  SDL_SetAppMetadata("Vyper Player","1.0","io.github.thepublicer.vyperplayer");
  if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD)){fprintf(stderr,"%s\n",SDL_GetError());return 1;}
  SDL_Window*win;SDL_Renderer*ren;
  if(!SDL_CreateWindowAndRenderer("Vyper",1024,768,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY,&win,&ren)){fprintf(stderr,"%s\n",SDL_GetError());return 1;}
  SDL_SetRenderVSync(ren,1);
  SDL_Texture*tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,640,200);SDL_SetTextureScaleMode(tex,SDL_SCALEMODE_NEAREST);
  SDL_AudioSpec as={SDL_AUDIO_F32,1,RATE};SDL_AudioStream*au=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&as,0,0);if(au)SDL_ResumeAudioStreamDevice(au);
  char*pp=SDL_GetPrefPath("thePublicer","VyperPlayer");SDL_snprintf(prefs,sizeof prefs,"%sdisk.txt",pp?pp:"");SDL_free(pp);
  if(self){size_t l;u8*d=SDL_LoadFile(v[1],&l);if(!d||l!=DISK_SIZE)return 1;memcpy(disk,d,l);have_disk=1;SDL_free(d);}
  else if(n>1)load(v[1]);
  if(!have_disk){size_t l;char*s=SDL_LoadFile(prefs,&l);if(s){load(s);SDL_free(s);}}
  if(!have_disk&&n<2)why[0]=0;
  if(have_disk)boot(disk);
  if(au){static float quiet[RATE/25];SDL_PutAudioStreamData(au,quiet,sizeof quiet);}
  SDL_Gamepad*pad=0;bool run=true,paused=false,mute=false,stopped=false;double debt=0,speed=1;Uint64 last=SDL_GetTicksNS(),title_at=1;
  while(run){SDL_Event e;
    while(SDL_PollEvent(&e))switch(e.type){
      case SDL_EVENT_QUIT:run=false;break;
      case SDL_EVENT_DROP_FILE:if(load(e.drop.data))boot(disk);title_at=1;break;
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
      case SDL_EVENT_KEY_DOWN:{if(e.key.repeat)break;SDL_Scancode sc=e.key.scancode;
        if(e.key.mod&SDL_KMOD_GUI){if(sc==SDL_SCANCODE_F)SDL_SetWindowFullscreen(win,!(SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN));
          if(sc==SDL_SCANCODE_O)SDL_ShowOpenFileDialog(chosen,0,win,0,0,0,false);break;}
        title_at=1;
        if(!have_disk){if(sc==SDL_SCANCODE_RETURN||sc==SDL_SCANCODE_SPACE)SDL_ShowOpenFileDialog(chosen,0,win,0,0,0,false);break;}
        if(sc==SDL_SCANCODE_TAB){paused=!paused;break;}
        if(paused){paused=false;break;}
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
    if(SDL_GetAtomicInt(&picked)){SDL_SetAtomicInt(&picked,0);if(load(pick))boot(disk);last=SDL_GetTicksNS();title_at=1;}
    const bool*k=SDL_GetKeyboardState(0);joy=0x3f;
    if(!(SDL_GetModState()&SDL_KMOD_GUI))for(size_t i=0;i<SDL_arraysize(JOY);i++)if(k[JOY[i].sc])joy&=~(1<<JOY[i].bit);
    if(pad){int x=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTX),y=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTY);
#define B(b) SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_##b)
      if(y<-12000||B(DPAD_UP))joy&=~1;if(y>12000||B(DPAD_DOWN))joy&=~2;if(x<-12000||B(DPAD_LEFT))joy&=~4;if(x>12000||B(DPAD_RIGHT))joy&=~8;
      if(B(SOUTH))joy&=~16;if(B(EAST)||B(RIGHT_SHOULDER)||SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>12000)joy&=~32;}
    Uint64 now=SDL_GetTicksNS();double dt=(now-last)/1e9;last=now;
    if(have_disk&&!paused&&!stopped){debt+=SDL_min(dt,.1)*60*speed;
      while(debt>=1){run_field();debt-=1;}
      /* keep sound close behind the picture: drop samples if the queue grows past a tenth of a second */
      if(au&&an){if(mute)memset(abuf,0,an*sizeof*abuf);if(SDL_GetAudioStreamQueued(au)<(int)(RATE/10*sizeof(float)))SDL_PutAudioStreamData(au,abuf,an*sizeof*abuf);}an=0;
      if(self&&au&&fields>30){int q=SDL_GetAudioStreamQueued(au);starved+=q==0;queued+=q;loops++;}}
    if(self){static int s1;if(!s1&&fields>60*6){s1=1;press(0x1c0d);}if(fields>=self_end*60){SDL_Surface*f=SDL_RenderReadPixels(ren,0);SDL_SaveBMP(f,self_out);
      printf("fields %ld in %.2f s, pictures %ld, in game %d, audio %s: queue average %.0f ms, empty %ld of %ld\n",fields,SDL_GetTicks()/1000.,flips,in_game(),au?SDL_GetCurrentAudioDriver():"none",loops?queued*1000./loops/4/RATE:0,starved,loops);run=false;}}
    if(title_at){title_at=0;char t[160];SDL_snprintf(t,sizeof t,"Vyper%s%s",paused?" - paused (press any key)":"",mute?" - muted":"");
      if(speed<.99||speed>1.01)SDL_snprintf(t+strlen(t),sizeof t-strlen(t)," - speed %d%%",(int)(speed*100+.5));SDL_SetWindowTitle(win,t);}
    u32 bc=have_disk?colour(pal[border]):0xFF101020;SDL_SetRenderDrawColor(ren,bc>>16,bc>>8,bc,255);SDL_RenderClear(ren);
    int W,H;SDL_GetRenderOutputSize(ren,&W,&H);
    if(have_disk){picture();SDL_UpdateTexture(tex,0,pix,640*4);
      /* INT EEh/03h: a step is 7.4 of the Mindset's 640 dots across and 5.33 of its 400 lines down; 8Bh is the middle */
      float h=SDL_min(H/1.06f,W/1.06f*3/4),w=h*4/3;SDL_FRect r={(W-w)/2+((scrpos&15)-11)*w*37/3200,(H-h)/2+((scrpos>>4)-8)*h/75,w,h};SDL_RenderTexture(ren,tex,0,&r);
      if(paused){SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);SDL_SetRenderDrawColor(ren,0,0,0,120);SDL_RenderFillRect(ren,0);}
      if(SDL_GetTicks()<note_until){float z=SDL_max(1,(int)(W/480)),tw=strlen(note)*8+12;SDL_SetRenderScale(ren,z,z);SDL_FRect q={8,8,tw,20};
        SDL_SetRenderDrawColor(ren,0,0,0,255);SDL_RenderFillRect(ren,&q);SDL_SetRenderDrawColor(ren,255,255,255,255);SDL_RenderDebugText(ren,14,14,note);SDL_SetRenderScale(ren,1,1);}
    }else{float z=SDL_max(1,W/480);SDL_SetRenderScale(ren,z,z);SDL_SetRenderDrawColor(ren,255,255,255,255);
      SDL_RenderDebugText(ren,40,60,"VYPER PLAYER");SDL_RenderDebugText(ren,40,84,"Drop your vyper.img on this window,");SDL_RenderDebugText(ren,40,98,"or press Return to choose it.");
      char t[256];SDL_strlcpy(t,why,sizeof t);char*s=t;for(int y=126;s&&*s;y+=14){char*q=strchr(s,'\n');if(q)*q++=0;SDL_RenderDebugText(ren,40,y,s);s=q;}SDL_SetRenderScale(ren,1,1);}
    SDL_RenderPresent(ren);
  }
  SDL_Quit();return 0;}
