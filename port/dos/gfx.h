/* The Mindset graphics calls the game uses, for a PC: they draw into pages in ordinary memory.
 * No floating point and no large tables.  The same file is compiled for DOS and, in port/dos/check.c, next to the
 * desktop player, which compares every byte they draw.
 * The includer supplies SRC(offset), DST(offset) and DST4(offset) (four bytes), far memory seen through windows set by set_src / set_dst(linear address). */
typedef struct{u16 ax,bx,cx,dx,si,di,es;}Regs;
static struct{int mode,bits,rop,trans,active,flip,border,stride,height,x0,x1,y0,y1;u32 page[2],dst;u16 pal[16],isr_o,isr_s;int pal_dirty;}G;
static u8 pen(u8 c){return G.bits==4?(c&15)*17:(c&3)*85;}
/* write the pixels of s chosen by mask m into a byte, with the current raster operation */
static u8 mix8(u8 d,u8 s,u8 m){
  if(G.trans){u8 t;if(G.bits==2){t=(s|s>>1)&0x55;t|=t<<1;}else{t=s|s>>1;t|=t>>2;t&=0x11;t*=15;}m&=t;}
  if(G.rop&4)s=~s;
  switch(G.rop&3){case 1:s&=d;break;case 2:s|=d;break;case 3:s^=d;}
  return (d&~m)|(s&m);}
static void dot(int x,int y,u8 c){if(x<G.x0||x>G.x1||y<G.y0||y>G.y1||x<0||y<0||y>=G.height)return;
  int sh=G.bits==2?2:1,at=x>>sh;if(at>=G.stride)return;u16 o=y*G.stride+at;u8 m=G.bits==2?0xC0>>(x&3)*2:0xF0>>(x&1)*4;DST(o)=mix8(DST(o),pen(c),m);}
/* clip a box to the clip rectangle and the buffer; 0 if nothing is left */
static int clip(int*x0,int*y0,int*x1,int*y1){int w=G.stride*8/G.bits;
  if(*x0<G.x0)*x0=G.x0;if(*y0<G.y0)*y0=G.y0;if(*x0<0)*x0=0;if(*y0<0)*y0=0;
  if(*x1>G.x1+1)*x1=G.x1+1;if(*y1>G.y1+1)*y1=G.y1+1;if(*x1>w)*x1=w;if(*y1>G.height)*y1=G.height;return *x1>*x0&&*y1>*y0;}
static void fill(int x,int y,int X,int Y,u8 even,u8 odd){if(!clip(&x,&y,&X,&Y))return;
  int lb=x*G.bits,rb=X*G.bits,a=lb>>3,b=(rb-1)>>3;u8 lm=0xFF>>(lb&7),rm=0xFF<<(7-((rb-1)&7));int plain=!G.trans&&!(G.rop&7);
  for(;y<Y;y++){u16 o=y*G.stride+a;int i=a;
    if(plain&&b-a>5){u32 four=(i&1)?even|odd<<8:odd|even<<8;four|=four<<16; /* whole bytes in the middle, four at a time */
      DST(o)=mix8(DST(o),i&1?odd:even,lm);i++;o++;for(;i+4<=b;i+=4,o+=4)DST4(o)=four;}
    for(;i<=b;i++,o++){u8 m=255,s=i&1?odd:even;if(i==a)m&=lm;if(i==b)m&=rm;DST(o)=plain&&m==255?s:mix8(DST(o),s,m);}}}
static void blit(u32 src,int stride,int sx,int sy,int dx,int dy,int w,int h,u16 mask,int upside){
  int x0=dx,y0=dy,x1=dx+w,y1=dy+h;if(w<=0||h<=0||!clip(&x0,&y0,&x1,&y1))return;
  int lb=x0*G.bits,rb=x1*G.bits,a=lb>>3,n=((rb-1)>>3)-a;u8 lm=0xFF>>(lb&7),rm=0xFF<<(7-((rb-1)&7));
  int bit=(sx+x0-dx)*G.bits-(lb&7);              /* source bit under the left edge of the first byte; may be -1..-7 */
  int sb=bit>>3,sh=bit&7,ph=((a*8-dx*G.bits)&15); /* where the 16-bit mask pattern stands there */
  u16 p=mask>>8|mask<<8;p=ph?(u16)(p<<ph|p>>(16-ph)):p;u8 pa=p>>8,pb=p;int plain=!G.trans&&!(G.rop&7);
  for(int y=y0;y<y1;y++){int r=upside?h-1-(y-dy):y-dy;set_src(src+(s32)(sy+r)*stride+sb);u16 o=y*G.stride+a;
    for(int i=0;i<=n;i++,o++){u8 m=i?255:lm;if(i==n)m&=rm;
      u8 s=sh?(u8)(SRC(i)<<sh|SRC(i+1)>>(8-sh)):SRC(i);s&=i&1?pb:pa;DST(o)=plain&&m==255?s:mix8(DST(o),s,m);}}}
static void line(int x,int y,int X,int Y,u8 c){int dx=X>x?X-x:x-X,dy=Y>y?y-Y:Y-y,a=x<X?1:-1,b=y<Y?1:-1,e=dx+dy;
  for(;;){dot(x,y,c);if(x==X&&y==Y)return;int f=2*e;if(f>=dy){e+=dy;x+=a;}if(f<=dx){e+=dx;y+=b;}}}
static void ellipse(int cx,int cy,int rx,int ry,u8 even,u8 odd){if(rx<0||ry<0)return;
  u32 a=2*rx+1,b=2*ry+1;u64 lim=(u64)(a*a)*(b*b);int x=0;
  /* widest row first, so x only ever shrinks on the way out */
  x=rx;for(int y=0;y<=ry;y++){while(x>0&&(u64)(4u*x*x)*(b*b)+(u64)(4u*y*y)*(a*a)>lim)x--;
    for(int k=0;k<(y?2:1);k++){int Y=cy+(k?-y:y);for(int X=cx-x;X<=cx+x;X++)dot(X,Y,(X+Y)&1?odd:even);}}}
static u16 word_at(u32 p){set_src(p);return SRC(0)|SRC(1)<<8;}
#define AT(k) ((s16)word_at(at+2*(k)))
static void gfx_call(Regs*r){
  int ah=r->ax>>8,al=r->ax&255,n=r->cx;s16 ox=r->si,oy=r->di;u32 at=((u32)r->es<<4)+r->bx;
  set_dst(G.dst);
  switch(ah){
  case 0:G.mode=al;G.bits=al==2?4:2;G.active=G.flip=0;G.rop=G.trans=0;
    for(int p=0;p<(al==2?1:2);p++){set_dst(G.page[p]);for(u16 i=0;i<(al==2?32000:16000);i++)DST(i)=0;}
    G.dst=G.page[0];G.stride=al==2?160:80;G.height=200;G.x0=G.y0=0;G.x1=319;G.y1=199;break;
  case 1:r->ax=(r->ax&0xFF00)|G.mode;r->bx=0x4008|G.active<<10;r->cx=G.bits;break;
  case 2:G.trans=r->bx>>8;G.rop=r->bx&7;break;
  case 4:G.dst=at;G.stride=r->cx;G.height=r->dx;G.x0=G.y0=0;G.x1=G.stride*8/G.bits-1;G.y1=G.height-1;break;
  case 8:for(;n-->0;at+=20)blit(((u32)(u16)AT(1)<<4)+(u16)AT(0),AT(2),AT(3),AT(4),ox+AT(5),oy+AT(6),AT(7),AT(8),AT(9),r->dx&1);break;
  case 9:for(;n-->0;at+=10){u16 c=AT(0);int x=ox+AT(1),y=oy+AT(2),w=AT(3),h=AT(4);fill(x,y,x+w,y+h,c,c>>8);}break;
  case 0xA:G.border=al&15;for(int i=0;i<n&&r->dx+i<16;i++)G.pal[r->dx+i]=AT(i);G.pal_dirty=1;break;
  case 0xD:for(int st=r->dx&0x100?2:1;n>1;n-=st,at+=4*st)line(ox+AT(0),oy+AT(1),ox+AT(2),oy+AT(3),r->dx);break;
  case 0xE:r->bx=G.page[0]>>4;r->dx=G.page[1]>>4;r->cx=16000;break;
  case 0xF:G.isr_o=r->bx;G.isr_s=r->es;break;
  case 0x11:G.flip=1;break;
  case 0x14:G.x0=(s16)r->si;G.x1=(s16)r->di;G.y0=(s16)r->cx;G.y1=(s16)r->dx;break;
  case 0x15:r->si=G.x0;r->di=G.x1;r->cx=G.y0;r->dx=G.y1;break;
  case 0x1A:for(;n-->0;at+=16)ellipse(ox+AT(0),oy+AT(1),AT(2),AT(3),r->dx,r->dx>>8);break;
  case 0x1E:for(u16 i=0;i<(u16)(G.stride*G.height);i+=4)DST4(i)=r->bx|(u32)r->bx<<16;break;
  }}
static u8 cur_x[8],cur_y[8];
static void text_call(Regs*r){int ah=r->ax>>8,pg=r->bx>>8&7,k=1;u8 c=pen(r->bx);
  if(ah==2){cur_x[pg]=r->dx;cur_y[pg]=r->dx>>8;return;}if(ah!=0xE&&ah!=0xA)return;if(ah==0xA)k=r->cx;
  set_dst(G.page[pg==3]);int st=G.mode==2?160:80,nb=G.bits;
  for(int q=0;q<k&&cur_x[pg]+q<40;q++)for(int y=0;y<8;y++){int Y=cur_y[pg]*8+y;if(Y>199)break;u8 f=FONT[r->ax&127][y];
    for(int x=0;x<8;x++){int X=(cur_x[pg]+q)*8+x;u8 m=nb==2?0xC0>>(X&3)*2:0xF0>>(X&1)*4;u16 o=Y*st+(nb==2?X>>2:X>>1);DST(o)=(DST(o)&~m)|(f<<x&0x80?c&m:0);}}
  if(ah==0xE)cur_x[pg]++;}
