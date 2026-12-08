#include "serif_font.h"
/*
 * OYO FastReader native - experimental EPUB/TXT reader for ARMv5TE.
 * Copyright 2026 - Prototype, MIT license.
 * It does NOT depend on QBookApp, Qt, glibc, vendor tools or writable NAND.
 * It intentionally uses a Linux framebuffer and Linux input events only.
 * WARNING: The OYO vendor framebuffer may require a proprietary refresh ioctl:
 * framebuffer writes can succeed without triggering an e-paper update.
 */
#include "epub_core.h"
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int s32;

static inline long sys3(long n,long a,long b,long c){
  register long r0 asm("r0")=a, r1 asm("r1")=b, r2 asm("r2")=c, r7 asm("r7")=n;
  asm volatile("svc #0" : "+r"(r0) : "r"(r1),"r"(r2),"r"(r7) : "memory","cc");
  return r0;
}
static inline long sys5(long n,long a,long b,long c,long d,long e){
  register long r0 asm("r0")=a, r1 asm("r1")=b, r2 asm("r2")=c, r3 asm("r3")=d, r4 asm("r4")=e, r7 asm("r7")=n;
  asm volatile("svc #0" : "+r"(r0) : "r"(r1),"r"(r2),"r"(r3),"r"(r4),"r"(r7) : "memory","cc");return r0;
}
#define NR_NEWSELECT 142
#define syscall0(n) sys3((n),0,0,0)
#define syscall1(n,a) sys3((n),(long)(a),0,0)
#define syscall2(n,a,b) sys3((n),(long)(a),(long)(b),0)
#define syscall3(n,a,b,c) sys3((n),(long)(a),(long)(b),(long)(c))
#define NR_EXIT 1
#define NR_READ 3
#define NR_WRITE 4
#define NR_OPEN 5
#define NR_CLOSE 6
#define NR_LSEEK 19
#define NR_IOCTL 54
#define NR_GETDENTS64 217
#define NR_RENAME 38
#define NR_FSYNC 118
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_CREAT 0100
#define O_TRUNC 01000
#define SEEK_END 2
#define FBIOGET_VSCREENINFO 0x4600
#define FBIOGET_FSCREENINFO 0x4602
#define FBIOPAN_DISPLAY 0x4606
#define KEY_PREVIOUS 427
#define KEY_NEXT 247
#define KEY_HOME 102
#define EV_SYN 0
#define SYN_REPORT 0
#define EV_KEY 1
#define EV_ABS 3
#define BTN_LEFT 272
#define ABS_PRESSURE 24
#define ABS_MT_TRACKING_ID 57
#define ABS_X 0
#define ABS_Y 1
#define BTN_TOUCH 330
#define ABS_MT_POSITION_X 53
#define ABS_MT_POSITION_Y 54
#define EVIOCGABS_OLD(a) (0x80144540u + (unsigned)(a))
#define MAX_PAGES 262144u
#define MAX_FB (800u*1200u*4u)
#define MAX_BOOK (4u*1024u*1024u)
static u8 frame[MAX_FB],book[MAX_BOOK],dent_buf[2][8192];
static unsigned booksize=0;
static char booklist[100][256];
static int nbooks=0,selection=0,view=0,page_index=0,page_count=0;
static unsigned pages[MAX_PAGES];
static char activebook[256];
static char last_error[96];
static Epub epub;
static int epub_fd=-1,book_is_epub=0,chapter=0,chapter_selection=0,dirty=0;
static char bookmark_file[96];
static unsigned bookmark_chapter=0,bookmark_byte=0;
static void cpy(char*,const char*,unsigned);
static void append(char*,const char*,unsigned);
static void write_log(const char*);
static long read_at(void *ctx,ep_u32 off,void *dst,ep_u32 amount){
  int fd=*(int*)ctx;if(syscall3(NR_LSEEK,fd,off,0)<0)return -1;
  unsigned done=0;while(done<amount){long n=syscall3(NR_READ,fd,(unsigned char*)dst+done,amount-done);
    if(n<=0)break;done+=n;}return done;
}
static char hexdigit(unsigned x){return "0123456789abcdef"[x&15];}
static void hex8(char *s,unsigned x){for(int i=7;i>=0;i--){s[i]=hexdigit(x);x>>=4;}s[8]=0;}
static unsigned parsehex(const unsigned char *s){unsigned n=0;for(int i=0;i<8;i++){
  unsigned c=s[i];if(c>='0'&&c<='9')c-='0';else if(c>='a'&&c<='f')c=10+c-'a';
  else if(c>='A'&&c<='F')c=10+c-'A';else break;n=n*16+c;}return n;}
static void bookmark_setup(const char *path){unsigned h=2166136261u;
  for(const unsigned char*p=(const unsigned char*)path;*p;p++)h=(h^*p)*16777619u;
  cpy(bookmark_file,"/rwdata/oyo_v6_",sizeof(bookmark_file));
  char id[9];hex8(id,h);append(bookmark_file,id,sizeof(bookmark_file));
  append(bookmark_file,".pos",sizeof(bookmark_file));
  bookmark_chapter=bookmark_byte=0;
  int fd=(int)syscall3(NR_OPEN,bookmark_file,O_RDONLY,0);
  if(fd>=0){unsigned char line[20];long n=syscall3(NR_READ,fd,line,sizeof(line));
    if(n>=17&&line[8]==' '){bookmark_chapter=parsehex(line);bookmark_byte=parsehex(line+9);}
    syscall1(NR_CLOSE,fd);}
}
static void bookmark_save(void){if(!activebook[0]||page_count<=0||page_index<0||page_index>=page_count)return;
  char value[20];hex8(value,(unsigned)chapter);value[8]=' ';hex8(value+9,pages[page_index]);value[17]='\n';
  char tmp[112];cpy(tmp,bookmark_file,sizeof(tmp));append(tmp,".tmp",sizeof(tmp));
  int fd=(int)syscall3(NR_OPEN,tmp,O_WRONLY|O_CREAT|O_TRUNC,0644);
  if(fd>=0){long n=syscall3(NR_WRITE,fd,value,18);
    if(n==18){syscall1(NR_FSYNC,fd);syscall1(NR_CLOSE,fd);
      if(syscall2(NR_RENAME,tmp,bookmark_file)<0)write_log("Cannot commit bookmark.\n");
      else dirty=0;
    }else{syscall1(NR_CLOSE,fd);write_log("Incomplete bookmark write.\n");}
  }
}

static int screenw=600,screenh=800,bpp=4,linebytes=300,fb_fd=-1,ev_fd=-1,key_fd=-1;
static unsigned redraws=0,touch_events=0;
static int touch_has_explicit_contact=0,touch_coords_changed=0;
static unsigned last_touch_sec=0,last_touch_usec=0;
static int touch_have_last=0;
static int touch_x=0,touch_y=0,touch_down=0,done=0;
struct touch_range {s32 value,minimum,maximum,fuzz,flat;};
static struct touch_range touch_h={0,0,599,0,0},touch_v={0,0,799,0,0};
static int touch_have_x=0,touch_have_y=0;
static int shelf_rows(void){int n=(screenh-165)/22;return n<1?1:n>26?26:n;}
static int toc_rows(void){int n=(screenh-125)/23;return n<1?1:n>24?24:n;}
static unsigned divide_positive(unsigned num,unsigned den){
  if(!den)return 0;
  unsigned quot=0,rem=0;
  for(int bit=31;bit>=0;bit--){
    rem=(rem<<1)|((num>>(unsigned)bit)&1u);
    if(rem>=den){rem-=den;quot|=1u<<(unsigned)bit;}
  }
  return quot;
}
/* Freestanding ARM build: prevent dependence on a target libc. */
void *memset(void *dest,int value,unsigned long count){
  volatile unsigned char *p=(volatile unsigned char*)dest;
  for(unsigned long i=0;i<count;i++)p[i]=(unsigned char)value;
  return dest;
}
static int norm_touch(int raw,struct touch_range a,int pixels){
  if(a.maximum<=a.minimum||a.minimum<(-65535)||a.maximum>65535)return -1;
  if(raw<a.minimum-32||raw>a.maximum+32)return -1;
  if(raw<a.minimum)raw=a.minimum;if(raw>a.maximum)raw=a.maximum;
  int range=a.maximum-a.minimum,step=raw-a.minimum;
  return (int)(divide_positive((unsigned)step*(unsigned)(pixels-1),(unsigned)range));
}

/* Standard fbdev headers represented without a dependency on target headers. */
struct fb_bitfield {u32 offset,length,msb_right;};
struct fb_var_screeninfo {u32 xres,yres,xres_virtual,yres_virtual,xoffset,yoffset,bits_per_pixel,grayscale;
  struct fb_bitfield red,green,blue,transp;
  u32 nonstd,activate,height,width,accel_flags,pixclock,left_margin,right_margin,upper_margin,lower_margin,
      hsync_len,vsync_len,sync,vmode,rotate,colorspace,reserved[4];};
struct fb_fix_screeninfo {char id[16];u32 smem_start,smem_len,type,type_aux,visual;u16 xpanstep,ypanstep,ywrapstep;u32 line_length,mmio_start,mmio_len,accel;u16 capabilities,reserved[2];};
static struct fb_var_screeninfo fbvar;
static struct fb_fix_screeninfo fbfix;
struct evraw {u32 sec,usec;u16 type,code;s32 value;};
struct linux_dirent64 {u32 ino_low,ino_high;u32 off_low,off_high;u16 reclen;u8 d_type;char d_name[];};
#include "font_bitmap.h"
static unsigned length(const char* s){unsigned i=0;while(s[i])i++;return i;}
static int endswith(const char*s,const char*t){unsigned n=length(s),m=length(t);if(m>n)return 0;
  s+=n-m;for(unsigned i=0;i<m;i++){char a=s[i],b=t[i];if(a>='A'&&a<='Z')a+=32;if(b>='A'&&b<='Z')b+=32;if(a!=b)return 0;}return 1;}
static void cpy(char*dst,const char*s,unsigned cap){unsigned i=0;while(i+1<cap&&s[i]){dst[i]=s[i];i++;}dst[i]=0;}
static void append(char*dst,const char*s,unsigned cap){unsigned n=length(dst),i=0;while(n+i+1<cap&&s[i]){dst[n+i]=s[i];i++;}dst[n+i]=0;}
static void write_log(const char *s){syscall3(NR_WRITE,2,s,length(s));}
static void log_number(unsigned value){char buf[20];int n=0;do{buf[n++]=(char)('0'+value%10);value/=10;}while(value&&n<16);
    for(int i=0;i<n/2;i++){char t=buf[i];buf[i]=buf[n-1-i];buf[n-1-i]=t;}buf[n]=0;write_log(buf);}
static void log_fb(int w,int h,int depth,int stride){write_log("Framebuffer: ");log_number((unsigned)w);
    write_log("x");log_number((unsigned)h);write_log(" depth=");log_number((unsigned)depth);
    write_log(" stride=");log_number((unsigned)stride);write_log("\n");}
static void add_file(const char *path){if(nbooks>=100||length(path)>250)return;for(int i=0;i<nbooks;i++){
  const char*a=booklist[i],*b=path;while(*a==*b&&*a){a++;b++;}if(!*a&&!*b)return;
  }cpy(booklist[nbooks++],path,256);}
static void scan_dir(const char *dir,int depth){if(depth>1)return;int fd=(int)syscall3(NR_OPEN,dir,O_RDONLY,0);if(fd<0)return;
  long count;while((count=syscall3(NR_GETDENTS64,fd,dent_buf[depth],sizeof(dent_buf[depth])))>0){int pos=0;
    while(pos<count){struct linux_dirent64*d=(void*)(dent_buf[depth]+pos);if(d->reclen<19||pos+d->reclen>count)break;
      const char*n=d->d_name;if(n[0]!='.'&&length(n)<160){char path[256];cpy(path,dir,sizeof(path));append(path,"/",sizeof(path));append(path,n,sizeof(path));
        if(endswith(n,".txt")||endswith(n,".epub"))add_file(path);
        else if(d->d_type==4&&depth==0)scan_dir(path,1);
      }pos+=d->reclen;
    }
  }syscall1(NR_CLOSE,fd);
}
static void close_epub(void){if(epub_fd>=0){syscall1(NR_CLOSE,epub_fd);epub_fd=-1;}}
static int load_chapter(int number){
  if(number<0||number>=epub.chapters)return 0;
  int n=epub_load_chapter(&epub,number,book,MAX_BOOK);
  if(n<0){write_log("EPUB chapter error: ");write_log(epub_error(&epub));write_log("\n");
    cpy(last_error,"EPUB: ",sizeof(last_error));append(last_error,epub_error(&epub),sizeof(last_error));return 0;}
  last_error[0]=0;chapter=number;booksize=(unsigned)n;return 1;
}
static int load_book(const char *p){
  last_error[0]=0;close_epub();book_is_epub=endswith(p,".epub");cpy(activebook,p,256);
  bookmark_setup(p);chapter=0;dirty=0;
  if(book_is_epub){
    epub_fd=(int)syscall3(NR_OPEN,p,O_RDONLY,0);
    if(epub_fd<0){cpy(last_error,"EPUB nicht gefunden",sizeof(last_error));return 0;}
    long file_size=syscall3(NR_LSEEK,epub_fd,0,SEEK_END);
    if(file_size<0||file_size>0x7fffffffL||!epub_open(&epub,read_at,&epub_fd,(unsigned)file_size)){
      write_log("Cannot read EPUB: ");write_log(epub_error(&epub));write_log("\n");
      cpy(last_error,"EPUB: ",sizeof(last_error));append(last_error,epub_error(&epub),sizeof(last_error));close_epub();return 0;
    }
    if(bookmark_chapter>=(unsigned)epub.chapters){bookmark_chapter=0;bookmark_byte=0;}
    if(!load_chapter((int)bookmark_chapter)){cpy(last_error,"Kapitel defekt",sizeof(last_error));close_epub();return 0;}
  }else{
    int fd=(int)syscall3(NR_OPEN,p,O_RDONLY,0);if(fd<0){write_log("Cannot open TXT book\n");cpy(last_error,"TXT nicht lesbar",sizeof(last_error));return 0;}
    unsigned sum=0;long n;while(sum<MAX_BOOK&&(n=syscall3(NR_READ,fd,book+sum,MAX_BOOK-sum))>0)sum+=(unsigned)n;
    syscall1(NR_CLOSE,fd);booksize=sum;
  }
  if(!book_is_epub&&booksize==MAX_BOOK)write_log("TXT exceeds 4MB: truncated.\n");
  return book_is_epub?1:(booksize>0);
}
static void rect(int x,int y,int w,int h,int shade){
  if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>screenw)w=screenw-x;if(y+h>screenh)h=screenh-y;
  if(w<=0||h<=0)return;
  for(int yy=y;yy<y+h;yy++)for(int xx=x;xx<x+w;xx++){
    u8 *p=frame+(unsigned)yy*linebytes;
    switch(bpp){case 1:{u8 mask=1u<<(7-(xx&7));if(shade>7)p[xx>>3]|=mask;else p[xx>>3]&=~mask;break;}
      case 2:{int shift=6-2*(xx&3);p[xx>>2]=(p[xx>>2]&~(3<<shift))|(((shade>>2)&3)<<shift);break;}
      case 4:{int shift=(xx&1)?0:4;p[xx>>1]=(p[xx>>1]&~(15<<shift))|((shade&15)<<shift);break;}
      case 8:p[xx]=(u8)(shade*17);break;
      case 16:{u16 *q=(u16*)p;q[xx]=(shade>7)?0xffff:0;break;}
      case 32:{u32 *q=(u32*)p;q[xx]=(shade>7)?0xffffffff:0;break;}
      default:break;
    }
  }
}
static void glyph(int x,int y,u32 cp,int scale){int id=cp>=32&&cp<=126?(int)(cp-32):cp>=160&&cp<=255?(int)(cp-160+95):(int)('?' - 32);
  for(int yy=0;yy<16;yy++){u8 row=font8x16[id][yy];for(int xx=0;xx<8;xx++)if(row&(1u<<xx))
      rect(x+xx*scale,y+yy*scale,scale,scale,0);
  }
}
static u32 utf8_next(unsigned*pos){
  if(*pos>=booksize)return 0;
  u8 c=book[(*pos)++];if(c<0x80)return c;
  unsigned need=0,cp=0,min=0;
  if(c>=0xc2&&c<=0xdf){need=1;cp=c&31;min=0x80;}
  else if(c>=0xe0&&c<=0xef){need=2;cp=c&15;min=0x800;}
  else if(c>=0xf0&&c<=0xf4){need=3;cp=c&7;min=0x10000;}
  else return '?';
  if(booksize-*pos<need)return '?';
  unsigned begin=*pos;
  for(unsigned i=0;i<need;i++){
    u8 b=book[*pos];if((b&0xc0)!=0x80){*pos=begin;return '?';}
    cp=(cp<<6)|(b&63);(*pos)++;
  }
  if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return '?';
  return cp;
}
static void text(int x,int y,const char*str,int maxchars,int scale){int i=0;while(str[i]&&i<maxchars){glyph(x+i*8*scale,y,(u8)str[i],scale);i++;}}
static void number(int x,int y,unsigned n){char buf[12];int p=0;do{buf[p++]=(char)('0'+n%10);n/=10;}while(n&&p<10);for(int i=0;i<p/2;i++){char t=buf[i];buf[i]=buf[p-1-i];buf[p-1-i]=t;}buf[p]=0;text(x,y,buf,10,1);}
static void clear_screen(void){unsigned size=(unsigned)screenh*linebytes;if(size>MAX_FB)size=MAX_FB;
  for(unsigned i=0;i<size;i++)frame[i]=0xff;
}
/* Portrait only, full-width reading surface; no decorative header or margins. */
static int font_step=3; /* 0=40%, 1=60%, 2=80%, 3=100%, 4=125%, 5=150% */
static const int font_pct[6]={40,60,80,100,125,150};
static int scaled(int n){return (n*font_pct[font_step]+50)/100;}
static int reading_lineheight(void){return scaled(27);} /* extra line spacing reduced by half */
static int rows_per_page(void){return (screenh-32)/30;}
static int cols_per_page(void){return screenw/8;}
static int is_space(unsigned c){return c==' '||c=='\t'||c=='\r'||c=='\n';}
static int serif_index(u32 cp){if(cp>=32&&cp<=255)return (int)cp-32;return (int)'?'-32;}
static int serif_advance(u32 cp){return scaled(serif_width[serif_index(cp)]);}
static void serif_glyph(int x,int y,u32 cp){int id=serif_index(cp);
  int outw=scaled(serif_inkwidth[id]), outh=scaled(serif_height[id]);
  if(outw<1||outh<1)return;
  for(int yy=0;yy<outh;yy++){int sy=(int)divide_positive((unsigned)(yy*100),(unsigned)font_pct[font_step]);
    if(sy>=serif_height[id])sy=serif_height[id]-1;
    unsigned int bits=serif_bits[id][sy];
    for(int xx=0;xx<outw;xx++){int sx=(int)divide_positive((unsigned)(xx*100),(unsigned)font_pct[font_step]);
      if(sx<serif_inkwidth[id]&&(bits&(1u<<sx)))rect(x+xx,y+yy,1,1,0);
    }
  }
}
static unsigned layout_page(unsigned start,int draw){
  int x=5,y=0;const int lineh=reading_lineheight(),limit=screenh-32, right=screenw-5;
  if(screenw<150||screenh<200)return start;
  unsigned pos=start;
  while(pos<booksize&&y+lineh<=limit){
    unsigned ahead=pos;u32 cp=utf8_next(&ahead);
    if(cp=='\r'){pos=ahead;continue;}
    if(cp=='\n'){pos=ahead;y+=lineh;x=5;continue;}
    if(cp=='\t')cp=' ';
    if(cp==' '){pos=ahead;if(x>5)x+=serif_advance(' ');continue;}
    if(pos==start||(pos>0&&is_space(book[pos-1]))){
      unsigned look=pos;int word=0;
      while(look<booksize&&word<=screenw-10){unsigned next=look;u32 c=utf8_next(&next);
        if(is_space(c))break;word+=serif_advance(c);look=next;}
      if(x>5&&word<=screenw-10&&word>right-x){y+=lineh;x=5;}
    }
    int width=serif_advance(cp);
    if(x+width>right&&x>5){y+=lineh;x=5;}
    if(y+lineh>limit)break;
    if(cp==0x2013||cp==0x2014)cp='-';
    if(cp==0x2018||cp==0x2019)cp='\'';
    if(cp==0x201c||cp==0x201d)cp='"';
    if(cp==0x2026)cp='.';
    if(draw&&cp>31)serif_glyph(x,y,cp);
    x+=width;pos=ahead;
  }
  if(pos<=start&&start<booksize)pos=start+1;
  return pos;
}
static void repaginate(unsigned wanted){
  page_count=0;page_index=0;unsigned pos=0;
  while(pos<booksize&&(unsigned)page_count<MAX_PAGES){pages[page_count++]=pos;
    unsigned end=layout_page(pos,0);if(end<=pos)break;pos=end;
  }
  if(!page_count){page_count=1;pages[0]=0;}
  for(int i=0;i<page_count;i++)if(pages[i]<=wanted)page_index=i;else break;
  if(pos<booksize)write_log("Page-index limit reached; remaining content unavailable.\n");
}
static void render_shelf(void){clear_screen();text(20,15,"OYO FASTREADER v7.6",24,2);rect(18,58,screenw-36,2,0);
  text(20,75,"EPUB + TXT",30,1);
  if(!nbooks)text(20,120,"Keine Buecher gefunden.",35,1);
  if(last_error[0])text(20,screenh-55,last_error,(screenw-45)/8,1);
  int rows=shelf_rows();for(int i=0;i<rows;i++){
    int idx=i+(int)(divide_positive((unsigned)selection,(unsigned)rows)*(unsigned)rows); if(idx>=nbooks)break;
    int y=120+i*22;if(idx==selection)rect(9,y-2,screenw-18,21,12);
    const char*name=booklist[idx];for(const char*p=booklist[idx];*p;p++)if(*p=='/')name=p+1;
    text(20,y,name,(screenw-50)/8,1);
  }
  text(16,screenh-26,"Touch: Buch waehlen | HOME: Ende",54,1);
}
static void render_toc(void){clear_screen();text(20,15,"KAPITELUEBERSICHT",25,2);rect(18,58,screenw-36,2,0);
  int rows=toc_rows();for(int i=0;i<rows;i++){int idx=i+(int)(divide_positive((unsigned)chapter_selection,(unsigned)rows)*(unsigned)rows);if(idx>=epub.chapters)break;
    int y=75+i*23;if(idx==chapter_selection)rect(9,y-2,screenw-18,21,12);
    number(20,y,(unsigned)idx+1);const char*nm=epub.chapter_path[idx];
    for(const char*p=nm;*p;p++)if(*p=='/')nm=p+1;
    text(60,y,nm,(screenw-85)/8,1);
  }
  text(16,screenh-26,"Waehlen: Kapitel | HOME: Lesen",50,1);
}
static void render_text(void){clear_screen();
  layout_page(pages[page_index],1);
  rect(0,screenh-29,screenw,1,0);
  text(4,screenh-23,"Seite",7,1);number(52,screenh-23,(unsigned)page_index+1);
  text(108,screenh-23,"/",1,1);number(124,screenh-23,(unsigned)page_count);
  if(book_is_epub){text(screenw-92,screenh-23,"Kap.",5,1);number(screenw-44,screenh-23,(unsigned)chapter+1);}
}
static void refresh(void){
  if(fb_fd<0)return;
  unsigned bytes=(unsigned)screenh*(unsigned)linebytes;if(bytes>MAX_FB)bytes=MAX_FB;
  syscall3(NR_LSEEK,fb_fd,0,0);
  unsigned wrote=0;while(wrote<bytes){long n=syscall3(NR_WRITE,fb_fd,frame+wrote,bytes-wrote);if(n<=0)break;wrote+=(unsigned)n;}
  if(wrote<bytes)write_log("Framebuffer write incomplete; display may not refresh.\n");
  else write_log("Framebuffer bytes written (physical e-paper refresh UNVERIFIED).\n");
  /* FBIOPAN_DISPLAY is a *standard* framebuffer request, not a guessed
   * OYO vendor ioctl. It may be ignored by the stock E-Paper driver. */
  if(wrote==bytes){
    long r=syscall3(NR_FSYNC,fb_fd,0,0);
    write_log("fbdev fsync status: ");log_number((unsigned)(r<0?-r:r));
    write_log(r<0?" (negative errno)\n":" (ok)\n");
    if(fbfix.xpanstep||fbfix.ypanstep||fbfix.ywrapstep){
      r=syscall3(NR_IOCTL,fb_fd,FBIOPAN_DISPLAY,&fbvar);
      write_log("FBIOPAN_DISPLAY status: ");log_number((unsigned)(r<0?-r:r));
      write_log(r<0?" (negative errno)\n":" (ok; physical EPD update unverified)\n");
    }else{
      write_log("FBIOPAN_DISPLAY skipped: framebuffer advertises no panning.\n");
    }
  }
  /* Reverse-engineered from the ORIGINAL QBookApp in the supplied firmware:
   * QBookScreen::updatePanel() issues ioctl(fd, 0xFF02, &update).
   * The argument is exactly five 32-bit integers: mode, x, y, width, height.
   * ARM disassembly at 0x2a88ac..0x2a88cc supplies this layout.
   * We use the mode 0 present in the manufacturer's update path, and only
   * for the verified OYO1 600x800/16bpp framebuffer. This is not a generic
   * Linux fbdev command and does NOT prove successful physical refresh.
   */
  if(wrote==bytes&&screenw==600&&screenh==800&&bpp==16&&linebytes==1200){
    struct {s32 mode,x,y,width,height;} update={0,0,0,600,800};
    long r=syscall3(NR_IOCTL,fb_fd,0xFF02,(long)&update);
    if(r==0)write_log("OYO vendor ioctl 0xFF02: accepted (physical refresh unverified).\n");
    else{write_log("OYO vendor ioctl 0xFF02: error code ");
         if(r<0){write_log("-");log_number((unsigned)-r);}else log_number((unsigned)r);
         write_log("\n");}
  }else write_log("OYO vendor refresh skipped: unsupported screen or framebuffer write failure.\n");
  redraws++;
}
static void redraw(void){if(view==1)render_text();else if(view==2)render_toc();else render_shelf();refresh();}
static void next(void){
  if(view==0){if(selection+1<nbooks)selection++;}
  else if(view==2){if(chapter_selection+1<epub.chapters)chapter_selection++;}
  else if(page_index+1<page_count)page_index++;
  else if(book_is_epub&&chapter+1<epub.chapters){if(load_chapter(chapter+1)){repaginate(0);bookmark_save();}}
  dirty++;if(dirty>=12&&view==1)bookmark_save();redraw();
}
static void prev(void){
  if(view==0){if(selection>0)selection--;}
  else if(view==2){if(chapter_selection>0)chapter_selection--;}
  else if(page_index>0)page_index--;
  else if(book_is_epub&&chapter>0){if(load_chapter(chapter-1)){repaginate(booksize?booksize-1:0);bookmark_save();}}
  dirty++;if(dirty>=12&&view==1)bookmark_save();redraw();
}
static void leave_book(void){bookmark_save();close_epub();activebook[0]=0;view=0;}
static void enter(void){
  if(view==0){if(nbooks>0&&load_book(booklist[selection])){
      repaginate(bookmark_byte);view=1;}}
  else if(view==2){if(chapter_selection>=0&&chapter_selection<epub.chapters&&load_chapter(chapter_selection)){
      repaginate(0);view=1;bookmark_save();}}
  else if(view==1&&book_is_epub){chapter_selection=chapter;view=2;}
  redraw();
}
static void change_font(int delta){
  if(view!=1)return;
  int target=font_step+delta;
  if(target<0||target>5)return;
  unsigned current=(page_count>0&&page_index>=0&&page_index<page_count)?pages[page_index]:0;
  font_step=target;
  repaginate(current);
  bookmark_save();
  redraw();
}
static void handle_key(int code,int value){if(value!=1)return;
  write_log("Key pressed: ");log_number((unsigned)code);write_log("\n");
  if(view==1&&(code==115||code==78)){change_font(1);return;}
  if(view==1&&(code==114||code==74)){change_font(-1);return;}
  /* 248 and 243 were observed on this OYO in the v7.4 log.
   * Their directional assignment is provisional pending a labeled test. */
  if(code==248){next();return;}
  if(code==243){prev();return;}
  if(code==KEY_HOME){if(view==2){view=1;redraw();}else if(view==1){leave_book();redraw();}else done=1;}
  else if(code==KEY_NEXT||code==108||code==106)next();
  else if(code==KEY_PREVIOUS||code==103||code==105)prev();
  else if(code==28||code==KEY_HOME+1)enter();
}
/* Touch events are documented for QBookApp via a custom `qbook` plugin.
 * Do not assume a single BTN_TOUCH protocol in the native reader. Handle
 * releases from BTN_TOUCH, BTN_LEFT, pressure and multitouch tracking IDs.
 * For coordinate-only drivers support SYN_REPORT with a short debounce.
 */
static int touch_debounce(struct evraw e){
  if(!touch_have_last){touch_have_last=1;last_touch_sec=e.sec;last_touch_usec=e.usec;return 0;}
  if(e.sec==last_touch_sec){
    if(e.usec>=last_touch_usec&&e.usec-last_touch_usec<400000u)return 1;
  }else if(e.sec==last_touch_sec+1u){
    if(e.usec<last_touch_usec&&1000000u-last_touch_usec+e.usec<400000u)return 1;
  }
  last_touch_sec=e.sec;last_touch_usec=e.usec;
  return 0;
}
static void touch_activate(struct evraw e){
  if(!touch_have_x||!touch_have_y){
    write_log("Touch ignored: incomplete coordinates\n");return;
  }
  if(touch_debounce(e))return;
  write_log("Touch accepted x=");log_number((unsigned)touch_x);
  write_log(" y=");log_number((unsigned)touch_y);write_log("\n");
  if(view==1){
    if(touch_y>=screenh-50&&touch_x<screenw/2)change_font(-1);
    else if(touch_y>=screenh-50)change_font(1);
    else if(touch_y<75&&book_is_epub)enter();
    else if(touch_x<screenw/3)prev();else next();
  }else if(view==0){
    int idx=(touch_y-120)/22+(int)(divide_positive((unsigned)selection,(unsigned)shelf_rows())*(unsigned)shelf_rows());
    if(touch_y>=120&&touch_y<120+22*shelf_rows()&&idx>=0&&idx<nbooks){selection=idx;enter();}
  }else if(view==2){
    int idx=(touch_y-75)/23+(int)(divide_positive((unsigned)chapter_selection,(unsigned)toc_rows())*(unsigned)toc_rows());
    if(touch_y>=75&&touch_y<75+23*toc_rows()&&idx>=0&&idx<epub.chapters){chapter_selection=idx;enter();}
  }
}
static void handle_touch(struct evraw e){
  if(touch_events<160u){
    /* Capture *all* raw input events; the OYO vendor contact protocol is unknown. */
    write_log("INPUT type=");log_number(e.type);
    write_log(" code=");log_number(e.code);
    write_log(" value=");
    if(e.value<0){write_log("-");log_number((unsigned)(-(long)e.value));}
    else log_number((unsigned)e.value);
    write_log("\n");touch_events++;
  }
  if(e.type==EV_ABS){
    if(e.code==ABS_X||e.code==ABS_MT_POSITION_X){
      touch_x=norm_touch(e.value,touch_h,screenw);touch_have_x=(touch_x>=0);touch_coords_changed=1;
    }else if(e.code==ABS_Y||e.code==ABS_MT_POSITION_Y){
      touch_y=norm_touch(e.value,touch_v,screenh);touch_have_y=(touch_y>=0);touch_coords_changed=1;
    }else if(e.code==ABS_PRESSURE){
      touch_has_explicit_contact=1;
      if(e.value>0){touch_down=1;}
      else if(touch_down){touch_down=0;touch_activate(e);touch_coords_changed=0;}
    }else if(e.code==ABS_MT_TRACKING_ID){
      touch_has_explicit_contact=1;
      if(e.value>=0){touch_down=1;}
      else if(touch_down){touch_down=0;touch_activate(e);touch_coords_changed=0;}
    }
  }else if(e.type==EV_KEY&&(e.code==BTN_TOUCH||e.code==BTN_LEFT)){
    touch_has_explicit_contact=1;
    if(e.value==1){touch_down=1;}
    else if(e.value==0&&touch_down){touch_down=0;touch_activate(e);touch_coords_changed=0;}
  }else if(e.type==EV_SYN&&e.code==SYN_REPORT){
    /* Some older drivers provide coordinates and a SYN_REPORT only. */
    if(!touch_has_explicit_contact&&touch_coords_changed){
      touch_activate(e);touch_coords_changed=0;
    }
  }
}
static int run(int argc,char**argv){
  fb_fd=(int)syscall3(NR_OPEN,"/dev/fb0",O_RDWR,0);
  if(fb_fd<0)fb_fd=(int)syscall3(NR_OPEN,"/dev/fb/0",O_RDWR,0);
  if(fb_fd<0){write_log("OYO: cannot open framebuffer.\n");return 2;}
  struct fb_var_screeninfo v;struct fb_fix_screeninfo f;
  if(syscall3(NR_IOCTL,fb_fd,FBIOGET_VSCREENINFO,&v)<0||
     syscall3(NR_IOCTL,fb_fd,FBIOGET_FSCREENINFO,&f)<0){write_log("OYO: cannot query fbdev.\n");return 3;}
  for(unsigned i=0;i<sizeof(v);i++)((u8*)&fbvar)[i]=((u8*)&v)[i];
  for(unsigned i=0;i<sizeof(f);i++)((u8*)&fbfix)[i]=((u8*)&f)[i];
  screenw=(int)v.xres;screenh=(int)v.yres;bpp=(int)v.bits_per_pixel;
  linebytes=(int)f.line_length;
  log_fb(screenw,screenh,bpp,linebytes);
  write_log("fbdev id=");for(int k=0;k<16&&f.id[k];k++){char tmp[2]={f.id[k],0};write_log(tmp);}write_log("\n");
  write_log("fbdev panning steps: x=");log_number(f.xpanstep);
  write_log(" y=");log_number(f.ypanstep);write_log(" wrap=");log_number(f.ywrapstep);write_log("\n");
  if(screenw>=screenh){write_log("Portrait mode required; refusing landscape framebuffer.\n");return 6;}
  if(screenw<=0||screenh<=0||screenw>1600||screenh>1800||
     (bpp!=1&&bpp!=2&&bpp!=4&&bpp!=8&&bpp!=16&&bpp!=32)||
     (unsigned)screenh*(unsigned)linebytes>MAX_FB||linebytes<((screenw*bpp+7)/8)){
    write_log("OYO: unsupported framebuffer layout.\n");return 4;
  }
  if(argc>1&&argv[1][0]=='/')add_file(argv[1]);
  else {scan_dir("/mnt/mmc0p2",0);scan_dir("/mnt/mmc0p4/DownloadBooks",0);scan_dir("/home/books",0);scan_dir("/mnt/mmc1p1",0);}
  ev_fd=(int)syscall3(NR_OPEN,"/dev/input/event1",O_RDONLY,0);
  key_fd=(int)syscall3(NR_OPEN,"/dev/input/event0",O_RDONLY,0);
  if(ev_fd>=0){
    struct touch_range h,touch_v_tmp;
    if(syscall3(NR_IOCTL,ev_fd,EVIOCGABS_OLD(ABS_X),&h)>=0&&
       syscall3(NR_IOCTL,ev_fd,EVIOCGABS_OLD(ABS_Y),&touch_v_tmp)>=0){touch_h=h;touch_v=touch_v_tmp;}
    else if(syscall3(NR_IOCTL,ev_fd,EVIOCGABS_OLD(ABS_MT_POSITION_X),&h)>=0&&
            syscall3(NR_IOCTL,ev_fd,EVIOCGABS_OLD(ABS_MT_POSITION_Y),&touch_v_tmp)>=0){touch_h=h;touch_v=touch_v_tmp;}
    else write_log("Touch range ioctl not available: using screen coordinates as fallback.\n");
    write_log("Touch X range: ");log_number((unsigned)touch_h.minimum);write_log("..");log_number((unsigned)touch_h.maximum);
    write_log("; Y range: ");log_number((unsigned)touch_v.minimum);write_log("..");log_number((unsigned)touch_v.maximum);write_log("\n");
  }else write_log("OYO: no event1; touchscreen not available.\n");
  if(ev_fd<0&&key_fd<0){write_log("No usable input devices; exiting to QBookApp.\n");return 5;}
  write_log("v7.6: touch event protocol tracing active; physical e-paper refresh NOT solved.\n");
  redraw();
  if(ev_fd>=0||key_fd>=0){struct evraw e;while(!done){
    u32 fds[8]={0};
    if(ev_fd>=256||key_fd>=256){write_log("Too many file descriptors for select.\n");break;}
    if(ev_fd>=0)fds[(unsigned)ev_fd/32]|=1u<<((unsigned)ev_fd%32);
    if(key_fd>=0)fds[(unsigned)key_fd/32]|=1u<<((unsigned)key_fd%32);
    int maxfd=(ev_fd>key_fd?ev_fd:key_fd)+1;
    long status=sys5(NR_NEWSELECT,maxfd,(long)fds,0,0,0);
    if(status==-4)continue; /* EINTR */
    if(status<0){write_log("Input select failed.\n");break;}
    if(ev_fd>=0&&(fds[(unsigned)ev_fd/32]&(1u<<((unsigned)ev_fd%32)))){long n=syscall3(NR_READ,ev_fd,&e,sizeof(e));if(n==sizeof(e))handle_touch(e);}
    if(key_fd>=0&&(fds[(unsigned)key_fd/32]&(1u<<((unsigned)key_fd%32)))){long n=syscall3(NR_READ,key_fd,&e,sizeof(e));if(n==sizeof(e)&&e.type==EV_KEY)handle_key(e.code,e.value);}
  }}
  if(view==1||view==2)bookmark_save();close_epub();
  syscall1(NR_CLOSE,fb_fd);if(ev_fd>=0)syscall1(NR_CLOSE,ev_fd);if(key_fd>=0)syscall1(NR_CLOSE,key_fd);
  return 0;
}
int _entry(unsigned *sp){int argc=(int)sp[0];char **argv=(char**)&sp[1];return run(argc,argv);}
__attribute__((naked,used)) void _start(void){asm volatile("mov r0,sp\nbl _entry\nmov r7,#1\nsvc #0\n");}
