from pathlib import Path
s=Path(__file__).parents[1].joinpath('fastreader.c').read_text()
a=s.index('static inline long sys3(');b=s.index('#define NR_NEWSELECT',a)
s=s[:a]+'''#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <string.h>
static long sys3(long n,long a,long b,long c){
  if(n==5)return open((const char*)(uintptr_t)a,(int)b,(int)c);
  if(n==3)return read((int)a,(void*)(uintptr_t)b,(size_t)c);
  if(n==4)return write((int)a,(void*)(uintptr_t)b,(size_t)c);
  if(n==6)return close((int)a);
  if(n==19)return lseek((int)a,(long)b,(int)c);
  if(n==54)return ioctl((int)a,(unsigned long)b,(void*)(uintptr_t)c);
  if(n==118)return fsync((int)a);
  if(n==38)return rename((const char*)(uintptr_t)a,(const char*)(uintptr_t)b);
  return -1;
}
static long sys5(long n,long a,long b,long c,long d,long e){(void)n;(void)a;(void)b;(void)c;(void)d;(void)e;return -1;}
''' + s[b:]
s=s.replace('#include <string.h>','#include <string.h>\n#define OYO_TEST_HOST 1')
s=s.replace('void *memset(void *dest,int value,unsigned long count){', '#ifndef OYO_TEST_HOST\nvoid *memset(void *dest,int value,unsigned long count){')
s=s.replace('  return dest;\n}\nstatic int norm_touch', '  return dest;\n}\n#endif\nstatic int norm_touch')
s=s[:s.index('int _entry(')] + r'''
int main(int argc,char**argv){
  if(argc<2)return 9;
  screenw=600;screenh=800;bpp=4;linebytes=300;fb_fd=-1;
  if(!load_book(argv[1])){fprintf(stderr,"load_book failed: %s\n",epub_error(&epub));return 10;}
  repaginate(bookmark_byte);
  int initial=page_count;
  for(int i=0;i<initial;i++){
    if(pages[i]>=booksize&&booksize>0){fprintf(stderr,"Invalid page position\n");return 11;}
    if(i&&pages[i]<=pages[i-1]){fprintf(stderr,"Nonmonotonic pages\n");return 12;}
    unsigned p2=layout_page(pages[i],0);
    if(p2<=pages[i]&&pages[i]<booksize){fprintf(stderr,"No progress\n");return 13;}
  }
  view=1;render_text();
  if(argc>3){
    if(!book_is_epub||epub.chapters!=2){fprintf(stderr,"chapter fixture wrong\n");return 18;}
    cpy(bookmark_file,"/tmp/oyo_v62_bookmark_test.pos",sizeof(bookmark_file));
    next();
    if(chapter!=1||page_index!=0){fprintf(stderr,"next chapter failed\n");return 19;}
    FILE *fp=fopen(bookmark_file,"r");
    if(!fp){fprintf(stderr,"bookmark not saved\n");return 20;}
    char buf[30]={0};fread(buf,1,18,fp);fclose(fp);
    if(strncmp(buf,"00000001 00000000",17)){fprintf(stderr,"bookmark wrong: %s\n",buf);return 21;}
    prev();
    if(chapter!=0){fprintf(stderr,"previous chapter failed\n");return 22;}
    fprintf(stderr,"PASS bookmark and chapters\n");return 0;
  }
  for(int i=0;i<3;i++)next();
  for(int i=0;i<3;i++)prev();
  if(page_index!=0){fprintf(stderr,"Cannot return to first page\n");return 14;}
  struct evraw e={0};e.type=EV_ABS;e.code=ABS_X;e.value=50;handle_touch(e);
  e.code=ABS_Y;e.value=100;handle_touch(e);
  e.type=EV_KEY;e.code=BTN_TOUCH;e.value=1;handle_touch(e);
  e.value=0;handle_touch(e);
  handle_key(KEY_HOME,1);
  if(argc>2 && initial<=4095){fprintf(stderr,"Expected >4095 pages\n");return 15;}
  if(argc>2 && pages[4095]>=booksize){fprintf(stderr,"Bad page 4095\n");return 16;}
  fprintf(stderr,"PASS booksize=%u pages=%d\n",booksize,initial);
  return 0;
}
'''
Path(__file__).parent.joinpath('fastreader_host_v62.c').write_text(s)
