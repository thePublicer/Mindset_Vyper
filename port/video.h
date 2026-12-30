/* Make an MP4 from the movie in hand, for the desktop player.  The program "ffmpeg" does the encoding; it must be installed.
 *
 * The movie is replayed twice from the start: first for the sound, which goes to a file next to the video, then for the pictures, which
 * go straight to ffmpeg, one for every field.  So the video keeps exact time however slow the computer is.  The machine is put back as it
 * was afterwards, so a recording can go on.  video_start(), then video_step() until it returns something other than 0. */
#include <signal.h>
/* the picture with a border: 640 x 200 in 680 x 210.  ffmpeg makes it 1360 x 1008, where the picture is 1280 x 960, or 4:3 */
enum{VW=680,VH=210};
static struct{int on,sound_done,was_wrong;SDL_Process*proc;SDL_IOStream*in,*snd;char out[1100],part[1120],sound[1120];u8*machine,t[sizeof T];const u8*disk;}V;
static char video_why[200]; static u32 frame_px[VW*VH];

static SDL_Process*try_ffmpeg(const char*program){char size[20];SDL_snprintf(size,sizeof size,"%dx%d",VW,VH);
  const char*a[]={program,"-hide_banner","-loglevel","error","-y",
    "-f","rawvideo","-pixel_format","bgra","-video_size",size,"-framerate","60","-i","pipe:0", /* our ARGB words, low byte first */
    "-f","s16le","-ar","48000","-ac","1","-i",V.sound,"-map","0:v","-map","1:a",
    "-vf","scale=1360:1008:flags=neighbor:out_color_matrix=bt709:out_range=tv,format=yuv420p,setsar=1",
    "-c:v","libx264","-preset","veryfast","-crf","18","-colorspace","bt709","-color_primaries","bt709","-color_trc","bt709","-color_range","tv",
    "-c:a","aac","-b:a","160k","-movflags","+faststart","-f","mp4",V.part,0};
  SDL_PropertiesID p=SDL_CreateProperties();SDL_SetPointerProperty(p,SDL_PROP_PROCESS_CREATE_ARGS_POINTER,(void*)a);
  SDL_SetNumberProperty(p,SDL_PROP_PROCESS_CREATE_STDIN_NUMBER,SDL_PROCESS_STDIO_APP);SDL_SetNumberProperty(p,SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,SDL_PROCESS_STDIO_NULL);
  SDL_Process*r=SDL_CreateProcessWithProperties(p);SDL_DestroyProperties(p);return r;}
/* Programs started from the Finder do not get the shell's search path, so look in the usual places too. */
static SDL_Process*start_ffmpeg(void){const char*own=SDL_getenv("VYPER_FFMPEG"),*base=SDL_GetBasePath();if(own&&*own)return try_ffmpeg(own);
  char beside[1100];SDL_snprintf(beside,sizeof beside,"%sffmpeg%s",base?base:"",
#ifdef _WIN32
    ".exe");
#else
    "");
#endif
  const char*W[]={beside,"ffmpeg","/opt/homebrew/bin/ffmpeg","/usr/local/bin/ffmpeg"};
  for(size_t i=0;i<SDL_arraysize(W);i++){SDL_PathInfo f;if(strpbrk(W[i],"/\\")&&!SDL_GetPathInfo(W[i],&f))continue;SDL_Process*r=try_ffmpeg(W[i]);if(r)return r;}
  return 0;}

/* put everything back; ok: keep the video */
static int video_end(int ok){
  if(V.snd)SDL_CloseIO(V.snd);
  if(V.in)SDL_CloseIO(V.in);
  if(V.proc){int code=-1;if(!ok)SDL_KillProcess(V.proc,true);SDL_WaitProcess(V.proc,true,&code);SDL_DestroyProcess(V.proc);
    if(ok&&code){ok=0;SDL_snprintf(video_why,sizeof video_why,"ffmpeg could not make the video.");}}
  if(ok&&!SDL_RenamePath(V.part,V.out)){ok=0;SDL_snprintf(video_why,sizeof video_why,"The video could not be written there.");}
  SDL_RemovePath(V.sound);if(!ok)SDL_RemovePath(V.part);
  V.was_wrong=T.wrong;machine_load(V.machine);free(V.machine);memcpy(&T,V.t,sizeof T);an=0;V.on=0;V.snd=V.in=0;V.proc=0;V.machine=0;return ok?1:-1;}
/* 0 if it cannot start; video_why says why */
static int video_start(const char*out,const u8*d){
  if(!mv.n){SDL_snprintf(video_why,sizeof video_why,"The movie is empty.");return 0;}
  SDL_strlcpy(V.out,out,sizeof V.out);SDL_snprintf(V.part,sizeof V.part,"%s.part",out);SDL_snprintf(V.sound,sizeof V.sound,"%s.sound",out);
  if(!(V.snd=SDL_IOFromFile(V.sound,"wb"))){SDL_snprintf(video_why,sizeof video_why,"The video could not be written there.");return 0;}
#ifdef SIGPIPE
  signal(SIGPIPE,SIG_IGN); /* if ffmpeg stops early, writing to it must fail and not end the player */
#endif
  if(!(V.machine=malloc(MACHINE_SIZE)))abort();
  machine_save(V.machine);memcpy(V.t,&T,sizeof T);V.on=1;V.sound_done=0;V.disk=d;tas_watch(d);an=0;return 1;}
static int video_write(const void*b,size_t n){const u8*p=b;while(n){size_t k=SDL_WriteIO(V.in,p,n);p+=k;n-=k;
    if(!k){if(SDL_GetIOStatus(V.in)!=SDL_IO_STATUS_NOT_READY||SDL_WaitProcess(V.proc,false,0))return 0;SDL_DelayNS(200000);}}return 1;}
static void video_frame(void){picture();u32 bc=colour(pal[border]);for(int i=0;i<VW*VH;i++)frame_px[i]=bc;
  /* the place of the picture shakes; steps as in the window (player.c), to the nearest dot and line */
  int x0=(VW-640)/2+(int)SDL_lroundf(((scrpos&15)-11)*7.4f),y0=(VH-200)/2+(int)SDL_lroundf(((scrpos>>4)-8)*200/75.f);
  for(int y=0;y<200;y++)if(y+y0>=0&&y+y0<VH)for(int x=0;x<640;x++)if(x+x0>=0&&x+x0<VW)frame_px[(y+y0)*VW+x+x0]=pix[y*640+x];}
/* 0..100 */
static int video_percent(void){return (int)((V.sound_done?10:0)+(V.sound_done?90.:10.)*T.pos/mv.n);}
/* One field.  0: go on; 1: the video is ready; -1: it failed, see video_why. */
static int video_step(void){
  if(!V.sound_done){static Sint16 s[RATE];
    if(tas_field()){for(int i=0;i<an;i++)s[i]=(Sint16)(SDL_clamp(abuf[i],-1.f,1.f)*32000);size_t n=an*sizeof*s;an=0;
      if(SDL_WriteIO(V.snd,s,n)!=n){SDL_snprintf(video_why,sizeof video_why,"The disk is full.");return video_end(0);}return 0;}
    int ok=SDL_CloseIO(V.snd);V.snd=0;V.sound_done=1;if(!ok){SDL_snprintf(video_why,sizeof video_why,"The disk is full.");return video_end(0);}
    V.proc=start_ffmpeg();if(!V.proc){SDL_snprintf(video_why,sizeof video_why,"This needs the free program ffmpeg. Install it and try again.");return video_end(0);}
    V.in=SDL_GetProcessInput(V.proc);tas_watch(V.disk);return 0;}
  if(!tas_field())return video_end(1);
  an=0;video_frame();if(!video_write(frame_px,sizeof frame_px)){SDL_snprintf(video_why,sizeof video_why,"ffmpeg stopped before the video was ready.");return video_end(0);}
  return 0;}
