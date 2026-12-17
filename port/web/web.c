/* Browser version of the player: the shared machine compiled to WebAssembly.  page.html is the rest of it.
 * Contains no game code or data; the player supplies vyper.img. */
#include "../machine.h"
#define API(n) __attribute__((export_name(#n))) n
void*memcpy(void*d,const void*s,size_t n){u8*a=d;const u8*b=s;while(n--){*a++=*b++;__asm__("");}return d;}
void*memmove(void*d,const void*s,size_t n){u8*a=d;const u8*b=s;if(a<b)while(n--){*a++=*b++;__asm__("");}else while(n--){a[n]=b[n];__asm__("");}return d;}
void*memset(void*d,int c,size_t n){u8*a=d;while(n--){*a++=c;__asm__("");}return d;}
static u8 disk[DISK_SIZE];
u8*API(disk_buffer)(void){return disk;}
int API(disk_size)(void){return DISK_SIZE;}
int API(disk_ok)(void){return disk_known(disk,DISK_SIZE);}
void API(start)(void){boot(disk);}
int API(fly)(int s){return fly_to(disk,s);}
void API(field)(void){run_field();}
static u32*rgba(int rows){for(int i=0;i<rows*640;i++){u32 c=pix[i];pix[i]=(c&0xFF00FF00u)|(c>>16&255)|(c&255)<<16;}return pix;} /* as bytes */
u32*API(draw)(void){picture();return rgba(200);}
/* for the sector editor's own views: dots are numbers 0-3, w0-w3 the colours as on the disk */
u8*API(dots_buffer)(void){return dots;}
u32*API(draw_dots)(int rows,int w0,int w1,int w2,int w3){u32 c[16]={colour(w0),colour(w1),colour(w2),colour(w3)};paint(rows,c,c[0],0x8b);return rgba(rows);}
u32 API(border_colour)(void){return colour(pal[border])&0xFFFFFF;}
int API(screen_position)(void){return scrpos;}
float*API(sound)(void){return abuf;}
int API(sound_count)(void){int n=an;an=0;return n;}
void API(set_joystick)(int j){joy=j;}
void API(press)(int k){if(nk<60)keys[nk++]=k;}
void API(set_look)(int l){look=l;}
void API(set_cheats)(int c){cheats=c;}
void API(open_gate)(void){if(in_game())want_gate=1;}
void API(jump)(int s){if(in_game())go_to_sector(s);}
int API(sector)(void){return want_sector>=0?want_sector:sector_now();}
int API(playing)(void){return in_game();}
int API(fuel)(void){return (s16)r16(DATA,0x54fe);}
