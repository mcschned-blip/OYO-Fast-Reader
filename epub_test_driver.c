#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "epub_core.h"
static FILE *f;
static long read_at(void*ctx,ep_u32 off,void*buf,ep_u32 len){(void)ctx;if(fseek(f,off,SEEK_SET))return -1;return fread(buf,1,len,f);}
static Epub ep;
static ep_u8 plain[EP_MAX_OUT];
int main(int argc,char**argv){if(argc<2)return 3;f=fopen(argv[1],"rb");if(!f)return 4;fseek(f,0,SEEK_END);long n=ftell(f);if(n<0||n>0xffffffffu)return 6;if(!epub_open(&ep,read_at,NULL,(unsigned)n)){fprintf(stderr,"FAIL: %s\n",epub_error(&ep));return 2;}
 for(int i=0;i<ep.chapters;i++){int k=epub_load_chapter(&ep,i,plain,sizeof(plain));if(k<0){fprintf(stderr,"FAIL CHAPTER %d %s\n",i,epub_error(&ep));return 5;}if(fwrite(plain,1,k,stdout)!=(size_t)k)return 7;fwrite("\x1e",1,1,stdout);}
 return 0;}
