/* Runs the Amiga program on this computer beside the recording of the original, and stops at the first difference.
 *   cc -O2 -o run68 port/amiga/run68.c && run68 program.bin symbols ref.bin [picture-to-trace]
 * symbols: output of m68k-elf-nm.  This knows the 68000 instructions and the blitter modes the program uses, not a whole Amiga. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int8_t s8;typedef int16_t s16;typedef int32_t s32;
#define LOAD 0x20000
#define LOW 0xa280
#define HIGH 0x1e400
static u8 M[0x80000];static u32 D[8],A[8],PC,opc;static int X,N,Z,V,C;static u16 K[0x100];static long count,blits,blit_words;
static struct{u32 a;char n[40];}sym[6000];static int nsym;static long hot[6000];static int trace;static u32 gm;
static struct{u32 a;char n[40];}var[4000];static int nvar;
static const char*name(u32 a){static char b[60];int k=-1;for(int i=0;i<nvar;i++)if(var[i].a<=a&&(k<0||var[i].a>=var[k].a))k=i;if(k<0)return "start+";snprintf(b,60,"%s+%x",var[k].n,a-var[k].a);return b;}
/* What the program keeps in its own way: lists of boxes, the scanner's picture, and words the game only uses for a moment. */
static int own(u32 a){static const char*w[]={"scope_bitmap","rect_list","layer_rects","ground_line_rects","sky_ground_rects","temp","save_cx","save_bx","loop_ofs","save_si","save_di",0};
  static u8 m[0x10000],ready;if(!ready){ready=1;for(u32 x=0;x<0x10000;x+=2){const char*n=name(x);for(int i=0;w[i];i++){int l=strlen(w[i]);if(!strncmp(n,w[i],l)&&n[l]=='+')m[x]=1;}}}return a<0x10000&&m[a];}
static const char*where(u32 a){static char b[80];int k=-1;for(int i=0;i<nsym;i++)if(sym[i].a<=a&&(k<0||sym[i].a>=sym[k].a))k=i;if(k<0)return "?";snprintf(b,80,"%s+%x",sym[k].n,a-sym[k].a);return b;}
static int symi(u32 a){static int*m;if(!m){m=calloc(0x80000,sizeof(int));int k=0;for(u32 x=0;x<0x80000;x++){for(int i=0;i<nsym;i++)if(sym[i].a==x)k=i;m[x]=k;}}return m[a&0x7ffff];}
static u32 S(const char*n){for(int i=0;i<nsym;i++)if(!strcmp(sym[i].n,n))return sym[i].a;printf("no symbol %s\n",n);exit(1);}
static void stop(const char*m){printf("%s at %06x (%s), opcode %04x\n",m,opc,where(opc),M[opc&0x7ffff]<<8|M[(opc+1)&0x7ffff]);for(int i=0;i<8;i++)printf("d%d %08x  a%d %08x\n",i,D[i],i,A[i]);exit(3);}
/* ---- the blitter: at once ---- */
static u16 mw(u32 a){a&=0x7fffe;return M[a]<<8|M[a+1];}
static void blit(u16 size){int h=size>>6?size>>6:1024,w=size&63?size&63:64;u16 c0=K[0x40/2],c1=K[0x42/2];
  u32 p[4];for(int i=0;i<4;i++)p[i]=K[(0x48+4*i)/2]<<16|K[(0x4a+4*i)/2];/* C B A D */
  s16 mod[4]={K[0x60/2],K[0x62/2],K[0x64/2],K[0x66/2]};if(c1&0xfff)stop("blitter mode");
  int sa=c0>>12,sb=c1>>12;blits++;blit_words+=(long)w*h;
  u16 pa=0,pb=0; /* what is shifted out goes on into the next line */
  for(int y=0;y<h;y++){for(int x=0;x<w;x++){u16 a=K[0x74/2],b,c=K[0x70/2];
      if(c0&0x800){a=mw(p[2]);p[2]+=2;}if(x==0)a&=K[0x44/2];if(x==w-1)a&=K[0x46/2];
      u16 as=((u32)(pa<<16|a)>>sa);pa=a;
      if(c0&0x400){b=mw(p[1]);p[1]+=2;u16 t=b;b=((u32)(pb<<16|b)>>sb);pb=t;}else{b=K[0x72/2];b=(b>>sb)|(sb?b<<(16-sb):0);}
      if(c0&0x200){c=mw(p[0]);p[0]+=2;}
      u16 r=0;for(int m=0;m<8;m++)if(c0>>m&1)r|=(m&4?as:~as)&(m&2?b:~b)&(m&1?c:~c);
      if(c0&0x100){u32 q=p[3]&0x7fffe;static u32 low;if(!low)low=S("bss");if(q<low)stop("blit over the program");M[q]=r>>8;M[q+1]=r;p[3]+=2;}}
    for(int i=0;i<4;i++)if(c0&(i==0?0x200:i==1?0x400:i==2?0x800:0x100))p[i]+=mod[i];}
  if(c0&0x800)K[0x74/2]=mw(p[2]-mod[2]-2);
  for(int i=0;i<4;i++){K[(0x48+4*i)/2]=p[i]>>16;K[(0x4a+4*i)/2]=p[i];}}
static u32 timer=0xffffff;
static u32 rd(u32 a,int n){a&=0xffffff;if(n>1&&a&1)stop("odd address");if(a+n<=0x80000){u32 v=0;for(int i=0;i<n;i++)v=v<<8|M[a+i];return v;}
  if(a>=0xdff000&&a<0xdff200){a&=0x1ff;if(a==2)return 0;if(a==0x1e)return 0x20;if(a==0x1f)return 0x20;return 0;}
  if(a>=0xbfd000&&a<0xbfe002){if(a==0xbfd600)return timer>>16&255;if(a==0xbfd500)return timer>>8&255;if(a==0xbfd400)return timer&255;return 0xff;}
  stop("read outside");return 0;}
static void wr(u32 a,u32 v,int n){a&=0xffffff;if(n>1&&a&1)stop("odd address");if(a+n<=0x80000){if(a<S("_start")+0&&a>=0x100)stop("write below the program");
    if(trace>1&&a>=gm&&a<gm+HIGH-LOW)printf("w%d %05x %0*x  %s\n",n,(n==1?(a^1):a)-gm+LOW,2*n,v&(n==4?~0u:(1u<<8*n)-1),where(opc));
    for(int i=0;i<n;i++)M[a+i]=v>>8*(n-1-i);return;}
  if(a>=0xdff000&&a<0xdff200){a&=0x1fe;if(n==1)stop("byte to a chip");if(n==4){wr(0xdff000+a,v>>16,2);wr(0xdff002+a,v&0xffff,2);return;}
    K[a/2]=v;if(a==0x58)blit(v);return;}
  if(a>=0xbfd000&&a<0xbfe202)return;stop("write outside");}
/* ---- the 68000 ---- */
static u16 f16(void){u16 v=rd(PC,2);PC+=2;return v;}static u32 f32(void){u32 v=f16();return v<<16|f16();}
static u32 mask(int n){return n==4?~0u:n==2?0xffff:0xff;}static u32 msb(int n){return n==4?0x80000000u:n==2?0x8000:0x80;}
static u32 sx(u32 v,int n){return n==4?v:n==2?(u32)(s16)v:(u32)(s8)v;}
static int em,er;static u32 eaA;static int isreg;
static u32 idx(u32 base){u16 w=f16();u32 r=w&0x8000?A[w>>12&7]:D[w>>12&7];if(!(w&0x800))r=(s16)r;return base+r+(s8)w;}
static void ea(int m,int r,int n){em=m;er=r;isreg=0;switch(m){case 0:case 1:isreg=1;return;case 2:eaA=A[r];return;case 3:eaA=A[r];A[r]+=n==1&&r==7?2:n;return;
  case 4:A[r]-=n==1&&r==7?2:n;eaA=A[r];return;case 5:eaA=A[r]+(s16)f16();return;case 6:eaA=idx(A[r]);return;
  case 7:switch(r){case 0:eaA=(s16)f16();return;case 1:eaA=f32();return;case 2:eaA=PC;eaA+=(s16)f16();return;case 3:{u32 p=PC;eaA=idx(p);return;}case 4:eaA=PC;PC+=n==4?4:2;if(n==1)eaA++;return;}}stop("address mode");}
static u32 ge(int n){return isreg?(em?A[er]:D[er])&mask(n):rd(eaA,n);}
static void pe(u32 v,int n){if(isreg){if(em)A[er]=sx(v,n);else D[er]=(D[er]&~mask(n))|(v&mask(n));}else wr(eaA,v&mask(n),n);}
static void nz(u32 v,int n){v&=mask(n);Z=!v;N=!!(v&msb(n));V=C=0;}
static u32 add(u32 a,u32 b,int c,int n){unsigned long long r=(unsigned long long)(a&mask(n))+(b&mask(n))+c;u32 q=r&mask(n);C=X=r>mask(n);V=!!((a^q)&(b^q)&msb(n));N=!!(q&msb(n));Z=!q;return q;}
static u32 sub(u32 a,u32 b,int c,int n,int cmp){a&=mask(n);b&=mask(n);u32 q=(a-b-c)&mask(n);C=(unsigned long long)b+c>a;if(!cmp)X=C;V=!!((a^b)&(a^q)&msb(n));N=!!(q&msb(n));Z=!q;return q;}
static int cc(int c){int r;switch(c>>1){case 0:r=1;break;case 1:r=!C&&!Z;break;case 2:r=!C;break;case 3:r=!Z;break;case 4:r=!V;break;case 5:r=!N;break;case 6:r=N==V;break;default:r=!Z&&N==V;}return r^(c&1);}
static u32 shift(int t,int left,u32 v,int k,int n){u32 m=mask(n),h=msb(n);v&=m;V=0;if(t!=3)C=0;else C=0;if(t==2)C=X;
  while(k--){int c;u32 o=v;if(left){c=!!(v&h);v=v<<1&m;if(t==2)v|=X;if(t==3)v|=c;if(t==0&&(o^v)&h)V=1;}else{c=v&1;v>>=1;if(t==0&&o&h)v|=h;if(t==2&&X)v|=h;if(t==3&&c)v|=h;}
    C=c;if(t!=3)X=c;}
  N=!!(v&h);Z=!v;return v;}
static void trapz(void){u16 sr=0x2000|X<<4|N<<3|Z<<2|V<<1|C;A[7]-=4;wr(A[7],PC,4);A[7]-=2;wr(A[7],sr,2);PC=rd(0x14,4);}
static void setsr(u16 v){X=v>>4&1;N=v>>3&1;Z=v>>2&1;V=v>>1&1;C=v&1;}
static u16 sr(void){return 0x2700|X<<4|N<<3|Z<<2|V<<1|C;}
static void step(void){opc=PC;u16 o=f16();int r=o&7,m=o>>3&7,R=o>>9&7,z=o>>6&3,n=1<<z;u32 a,b;count++;hot[symi(opc)]++;
  switch(o>>12){
  case 0:if(o&0x100||(o>>8)==8){int bit;if(o&0x100){if(m==1)stop("movep");bit=D[R];}else bit=f16();int l=m==0;ea(m,r,l?4:1);bit&=l?31:7;a=ge(l?4:1);Z=!(a>>bit&1);if(z==1)a^=1u<<bit;if(z==2)a&=~(1u<<bit);if(z==3)a|=1u<<bit;if(z)pe(a,l?4:1);return;}
    if(z==3)stop("unknown");b=n==4?f32():f16();if((o&0x3f)==0x3c){u16 s=sr();if(n!=1)stop("sr");s=R==1?s&(b|0xff00):R==0?s|b:s^b;setsr(s);return;}
    ea(m,r,n);a=ge(n);switch(R){case 0:a|=b;nz(a,n);pe(a,n);return;case 1:a&=b;nz(a,n);pe(a,n);return;case 2:pe(sub(a,b,0,n,0),n);return;case 3:pe(add(a,b,0,n),n);return;case 5:a^=b;nz(a,n);pe(a,n);return;case 6:sub(a,b,0,n,1);return;}stop("unknown");
  case 1:case 2:case 3:n=o>>12==1?1:o>>12==3?2:4;ea(m,r,n);a=ge(n);{int M2=o>>6&7;if(M2==1){A[R]=sx(a,n);return;}ea(M2,R,n);pe(a,n);nz(a,n);}return;
  case 4:if((o&0x1c0)==0x1c0){ea(m,r,4);A[R]=eaA;if(isreg)stop("lea");return;}
    switch(o){case 0x4e71:return;case 0x4e75:PC=rd(A[7],4);A[7]+=4;return;case 0x4e73:setsr(rd(A[7],2));PC=rd(A[7]+2,4);A[7]+=6;return;}
    if((o&0xfff8)==0x4840){D[r]=D[r]<<16|D[r]>>16;nz(D[r],4);return;}
    if((o&0xfff8)==0x4880){D[r]=(D[r]&0xffff0000)|((u16)(s8)D[r]);nz(D[r],2);return;}if((o&0xfff8)==0x48c0){D[r]=(s16)D[r];nz(D[r],4);return;}
    if((o&0xffc0)==0x4e80||(o&0xffc0)==0x4ec0){ea(m,r,4);if(!(o&0x40)){A[7]-=4;wr(A[7],PC,4);}PC=eaA;return;}
    if((o&0xffc0)==0x40c0){ea(m,r,2);pe(sr(),2);return;}if((o&0xffc0)==0x44c0){ea(m,r,2);setsr(ge(2));return;}
    if((o&0xfb80)==0x4880){u16 l=f16();n=o&0x40?4:2;int load=o&0x400;if(m==4){u32 p=A[r];for(int i=0;i<16;i++)if(l>>i&1){p-=n;wr(p,i<8?A[7-i]:D[15-i],n);}A[r]=p;return;}
      u32 p;if(m==3)p=A[r];else{ea(m,r,n);p=eaA;}for(int i=0;i<16;i++)if(l>>i&1){u32*q=i<8?&D[i]:&A[i-8];if(load)*q=sx(rd(p,n),n);else wr(p,*q,n);p+=n;}if(m==3)A[r]=p;return;}
    if(z<3){ea(m,r,n);a=ge(n);switch(o>>8&15){case 0:{int zz=Z;a=sub(0,a,X,n,0);Z=Z&&zz;pe(a,n);return;}case 2:pe(0,n);nz(0,n);return;case 4:pe(sub(0,a,0,n,0),n);return;case 6:a=~a;nz(a,n);pe(a,n);return;case 10:nz(a,n);return;}}
    stop("unknown");
  case 5:if(z==3){if(m==1){int t=cc(o>>8&15);u32 p=PC;s16 k=f16();if(!t){u16 v=D[r]-1;D[r]=(D[r]&0xffff0000)|v;if(v!=0xffff)PC=p+k;}return;}ea(m,r,1);pe(cc(o>>8&15)?255:0,1);return;}
    b=R?R:8;if(m==1){A[r]+=o&0x100?-b:b;return;}ea(m,r,n);a=ge(n);pe(o&0x100?sub(a,b,0,n,0):add(a,b,0,n),n);return;
  case 6:{u32 p=PC;s32 k=(s8)o;if(!k)k=(s16)f16();int c=o>>8&15;if(c==1){A[7]-=4;wr(A[7],PC,4);PC=p+k;}else if(cc(c))PC=p+k;return;}
  case 7:D[R]=(s8)o;nz(D[R],4);return;
  case 8:case 12:if(z==3){ea(m,r,2);b=ge(2);if(o>>12==12){D[R]=o&0x100?(s32)(s16)D[R]*(s16)b:(D[R]&0xffff)*b;nz(D[R],4);return;}
      if(!b){trapz();return;}if(o&0x100){long long q=(long long)(s32)D[R]/(s16)b,e=(long long)(s32)D[R]%(s16)b;C=0;if(q<-32768||q>32767){V=1;return;}D[R]=(u32)(u16)e<<16|(u16)q;nz(q,2);}
      else{u32 q=D[R]/b,e=D[R]%b;C=0;if(q>65535){V=1;return;}D[R]=e<<16|q;nz(q,2);}return;}
    if(o>>12==12&&o&0x100&&m<2){int k=o>>3&31;u32 t;if(k==8){t=D[R];D[R]=D[r];D[r]=t;}else if(k==9){t=A[R];A[R]=A[r];A[r]=t;}else if(k==17){t=D[R];D[R]=A[r];A[r]=t;}else stop("bcd");return;}
    ea(m,r,n);a=ge(n);b=o>>12==12?a&D[R]:a|D[R];nz(b,n);if(o&0x100)pe(b,n);else D[R]=(D[R]&~mask(n))|(b&mask(n));return;
  case 9:case 13:{int plus=o>>12==13;if(z==3){n=o&0x100?4:2;ea(m,r,n);a=sx(ge(n),n);A[R]+=plus?a:-a;return;}
    if(o&0x100&&m<2){if(m)stop("addx memory");int zz=Z;a=plus?add(D[R],D[r],X,n):sub(D[R],D[r],X,n,0);Z=Z&&zz;D[R]=(D[R]&~mask(n))|a;return;}
    ea(m,r,n);a=ge(n);if(o&0x100)pe(plus?add(a,D[R],0,n):sub(a,D[R],0,n,0),n);else{b=plus?add(D[R],a,0,n):sub(D[R],a,0,n,0);D[R]=(D[R]&~mask(n))|b;}return;}
  case 11:if(z==3){n=o&0x100?4:2;ea(m,r,n);a=sx(ge(n),n);sub(A[R],a,0,4,1);return;}
    if(o&0x100){if(m==1){ea(3,r,n);a=ge(n);ea(3,R,n);sub(ge(n),a,0,n,1);return;}ea(m,r,n);a=ge(n)^D[R];nz(a,n);pe(a,n);return;}ea(m,r,n);sub(D[R],ge(n),0,n,1);return;
  case 14:if(z==3){ea(m,r,2);pe(shift(o>>9&3,o>>8&1,ge(2),1,2),2);return;}
    {int k=o&0x20?D[R]&63:R?R:8;a=shift(o>>3&3,o>>8&1,D[r],k,n);D[r]=(D[r]&~mask(n))|a;return;}
  }stop("unknown");}
static int cmp(const void*a,const void*b){long x=hot[*(int*)a],y=hot[*(int*)b];return x<y?1:x>y?-1:0;}
int main(int c,char**v){if(c<4)return 1;FILE*f=fopen(v[1],"rb");fread(M+LOAD,1,sizeof M-LOAD,f);fclose(f);f=fopen(v[2],"r");char t;while(nsym<6000&&fscanf(f,"%x %c %39s",&sym[nsym].a,&t,sym[nsym].n)==3)if(t!='a')nsym++;else if(!strncmp(sym[nsym].n,"G_",2)){var[nvar].a=sym[nsym].a;strcpy(var[nvar++].n,sym[nsym].n+2);}fclose(f);
  f=fopen(v[3],"rb");int from=c>4?atoi(v[4]):-1;static u8 ref[HIGH-LOW],page[16000];u32 chk=S("checked"),halt=S("halted"),res=S("results");gm=S("game_memory");u32 num=S("number"),pg=S("page");
  int pictures=rd(S("count"),2);long at=0,most=0;PC=LOAD;A[7]=0x7fffc;if(from==1)trace=c>5?2:1;
  for(;;){if(PC==chk){int n=rd(num,2);if(trace)exit(0);long now=count-at;at=count;if(now>most)most=now;fread(ref,1,sizeof ref,f);fread(page,1,sizeof page,f);int bad=0;
        for(u32 i=0;i<sizeof ref;i+=2)if(memcmp(ref+i,M+gm+i,2)){if(own(i))continue;if(bad++<40)printf("picture %d: DS:%04x %s is %04x, should be %04x\n",n,i,name(i),mw(gm+i),ref[i]<<8|ref[i+1]);}
        u32 p=rd(pg,4)+2;int pb=0;for(int y=0;y<400;y++)for(int x=0;x<40;x++)if(M[p+y*44+x]!=page[y*40+x]&&pb++<6)printf("picture %d: page line %d plane %d byte %d is %02x, should be %02x\n",n,y/2,y&1,x,M[p+y*44+x],page[y*40+x]);
        if(bad||pb){printf("%d words, %d bytes of picture wrong\n",bad,pb);return 2;}if(n+1==from)trace=c>5?2:1;}
    if(trace){static char*lab[0x80000];static int r;if(!r){r=1;for(int i=0;i<nsym;i++)lab[sym[i].a&0x7ffff]=sym[i].n;}if(lab[PC])printf("%s ax %04x cx %04x dx %04x bx %04x si %04x di %04x bp %04x\n",lab[PC],D[0]&0xffff,D[1]&0xffff,D[2]&0xffff,D[3]&0xffff,D[4]&0xffff,D[5]&0xffff,D[6]&0xffff);}
    if(PC==halt)stop("the program gave up");
    if(PC==res){printf("%d pictures all right; %ld instructions a picture, most %ld; %ld blits, %ld words; cache started over %d times; wrong sums %d\n",pictures,count/pictures,most,blits/pictures,blit_words/pictures,rd(S("cache_turns"),2),rd(S("wrong"),2));
      if(getenv("HOT")){static int k[6000];for(int i=0;i<nsym;i++)k[i]=i;qsort(k,nsym,sizeof*k,cmp);for(int i=0;i<atoi(getenv("HOT"));i++)printf("%7ld %s\n",hot[k[i]]/pictures,sym[k[i]].n);}return 0;}
    step();}}
