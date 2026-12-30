/* Browser version of the player: the shared machine compiled to WebAssembly.  page.html is the rest of it.
 * Contains no game code or data; the player supplies vyper.img. */
#include "libc.h"
#include "../machine.h"
#include "../tas.h"
#define API(n) __attribute__((export_name(#n))) n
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
u32*API(draw_dots)(int rows,int w0,int w1,int w2,int w3){u32 c[16]={colour(w0),colour(w1),colour(w2),colour(w3)};paint(rows,c,c[0]);return rgba(rows);}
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
int API(cheats_on)(void){return cheats;}

/* ---- tool-assisted play: ../tas.h, as in the desktop player.  The player's page uses these; the editor uses start, fly and field. ---- */
void API(record)(void){tas_record(disk);}
void API(new_disk)(void){slots_clear();tas_record(disk);}
int API(run)(void){return tas_field();}
/* on to the next picture */
int API(run_picture)(void){long f=flips;for(int i=0;i<60&&flips==f;i++)if(!tas_field())return 0;return 1;}
void API(watch)(void){tas_watch(disk);}
void API(take_over)(void){tas_take_over();}
int API(watching)(void){return T.mode==TAS_PLAY;}
int API(position)(void){return T.pos;}
int API(movie_length)(void){return mv.n;}
int API(out_of_step)(void){return T.wrong;}
int API(old_timing)(void){return T.old_timing;}
int API(re_records)(void){return T.again;}
int API(cheated)(void){return movie_cheats(&mv);}
int API(stick)(void){return joy;}
int API(targets_left)(void){return __builtin_popcount(0xffff&~r16(DATA,0x5502));}
int API(score)(void){return r16(DATA,0x551e);}
void API(save_state)(int i){if(i>=0&&i<SLOTS)slot_save(i);}
int API(load_state)(int i){return i>=0&&i<SLOTS?slot_load(i):0;} /* 1 done, 0 empty, -1 not from the movie that plays */
int API(has_state)(int i){return i>=0&&i<SLOTS&&slot[i].m!=0;}
/* the movie as text, ending with a 0; give it back with release() */
char*API(movie_write)(void){return movie_text();}
void*API(reserve)(int n){return malloc(n);}
void API(release)(void*p){free(p);}
/* s: from reserve(), ending with a 0.  0, or what is wrong. */
const char*API(movie_read)(char*s){return is_movie(s,strlen(s))?movie_open(s,disk):"That is not a movie of this player.";}
