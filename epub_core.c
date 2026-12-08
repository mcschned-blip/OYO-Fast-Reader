/* Minimal ZIP/Deflate, EPUB container/OPF, and XHTML -> readable UTF-8 text.
 * Intent: embedded single-column DRM-free reflowable EPUB2/3 books.
 * Copyright 2026 - MIT license. No dynamic dependencies.
 * Limitations: no ZIP64, DRM, CSS, images, embedded fonts, scripting, or fixed layout.
 */
#include "epub_core.h"

static ep_u8 compbuf[EP_MAX_COMP];
static ep_u8 xmlbuf[EP_MAX_OUT+1];
static ep_u8 zip_tail[65557];
static ep_u16 u16le(const ep_u8*p){return (ep_u16)(p[0]|((ep_u16)p[1]<<8));}
static ep_u32 u32le(const ep_u8*p){return (ep_u32)p[0]|((ep_u32)p[1]<<8)|((ep_u32)p[2]<<16)|((ep_u32)p[3]<<24);}
static ep_u32 slen(const char*s){ep_u32 i=0;while(s[i])i++;return i;}
static void copy(char *d,const char*s,ep_u32 cap){ep_u32 i=0;if(!cap)return;while(i+1<cap&&s[i]){d[i]=s[i];i++;}d[i]=0;}
static void copy_n(char*d,const char*s,ep_u32 n,ep_u32 cap){ep_u32 i=0;if(!cap)return;while(i<n&&i+1<cap){d[i]=s[i];i++;}d[i]=0;}
static int same(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int lowercase(int x){return (x>='A'&&x<='Z')?x+32:x;}
static int starts(const char*p,const char*name){while(*name){if(lowercase(*p++)!=lowercase(*name++))return 0;}return 1;}
static void err(Epub*ep,const char*s){copy(ep->error,s,sizeof(ep->error));}
const char *epub_error(const Epub *ep){return ep->error;}

/* RFC 1951 raw DEFLATE decoder, canonical Huffman. */
typedef struct { const ep_u8*src; ep_u32 len,pos,acc; int nbits,bad; } Bs;
static ep_u32 bits(Bs*b,int n){while(b->nbits<n){if(b->pos>=b->len){b->bad=1;return 0;}
    b->acc|=((ep_u32)b->src[b->pos++])<<b->nbits;b->nbits+=8;}
  ep_u32 v=b->acc&((1u<<n)-1);b->acc>>=n;b->nbits-=n;return v;}
typedef struct {ep_u16 count[16];ep_u16 symbol[288];} Huff;
static int hbuild(Huff*h,const ep_u8*lengths,int n){ep_u16 offs[16];int left=1;
  for(int i=0;i<16;i++)h->count[i]=0;
  for(int i=0;i<n;i++){if(lengths[i]>15)return 0;h->count[lengths[i]]++;}
  for(int i=1;i<16;i++){left=(left<<1)-h->count[i];if(left<0)return 0;}
  offs[1]=0;for(int i=1;i<15;i++)offs[i+1]=offs[i]+h->count[i];
  for(int i=0;i<n;i++)if(lengths[i])h->symbol[offs[lengths[i]]++]=(ep_u16)i;
  return 1;
}
static int hdecode(Bs*b,const Huff*h){int code=0,first=0,index=0;
  for(int len=1;len<=15;len++){code=(code<<1)|(int)bits(b,1);
    if(b->bad)return -1;
    int count=h->count[len];if(code>=first&&code<first+count)return h->symbol[index+code-first];
    index+=count;first=(first+count)<<1;
  }b->bad=1;return -1;
}
static const ep_u16 len_base[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const ep_u8 len_extra[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const ep_u16 dist_base[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const ep_u8 dist_extra[30]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
static int inflate_raw(const ep_u8*src,ep_u32 insz,ep_u8*out,ep_u32 outcap,ep_u32*result){
  Bs b={src,insz,0,0,0,0};ep_u32 outlen=0;int final=0;
  Huff lit,dist,clen;ep_u8 lens[320];
  while(!final&&!b.bad){final=(int)bits(&b,1);int typ=(int)bits(&b,2);
    if(typ==0){int skip=b.nbits&7;if(skip)bits(&b,skip);
      int lo=(int)bits(&b,16),check=(int)bits(&b,16);
      if(b.bad||(lo^check)!=65535||outlen+(ep_u32)lo>outcap)return 0;
      for(int i=0;i<lo;i++)out[outlen++]=(ep_u8)bits(&b,8);
      if(b.bad)return 0;continue;
    }
    if(typ==3)return 0;
    if(typ==1){for(int i=0;i<=143;i++)lens[i]=8;
      for(int i=144;i<=255;i++)lens[i]=9;for(int i=256;i<=279;i++)lens[i]=7;
      for(int i=280;i<=287;i++)lens[i]=8;
      if(!hbuild(&lit,lens,288))return 0;
      for(int i=0;i<32;i++)lens[i]=5;
      if(!hbuild(&dist,lens,32))return 0;
    }else{
      int nl=(int)bits(&b,5)+257,nd=(int)bits(&b,5)+1,nc=(int)bits(&b,4)+4;
      if(nl>286||nd>32||b.bad)return 0;
      const ep_u8 order[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
      ep_u8 cl[19];for(int i=0;i<19;i++)cl[i]=0;
      for(int i=0;i<nc;i++)cl[order[i]]=(ep_u8)bits(&b,3);
      if(!hbuild(&clen,cl,19))return 0;
      int total=nl+nd,pos=0;for(int i=0;i<320;i++)lens[i]=0;
      while(pos<total&&!b.bad){int sym=hdecode(&b,&clen);if(sym<0)return 0;
        if(sym<16)lens[pos++]=(ep_u8)sym;
        else{int repeat=0,v=0;
          if(sym==16){if(!pos)return 0;repeat=(int)bits(&b,2)+3;v=lens[pos-1];}
          else if(sym==17)repeat=(int)bits(&b,3)+3;
          else if(sym==18)repeat=(int)bits(&b,7)+11;
          else return 0;
          if(pos+repeat>total)return 0;
          while(repeat--)lens[pos++]=(ep_u8)v;
        }
      }
      if(b.bad||lens[256]==0||!hbuild(&lit,lens,nl)||!hbuild(&dist,lens+nl,nd))return 0;
    }
    for(;;){int sym=hdecode(&b,&lit);if(sym<0)return 0;
      if(sym<256){if(outlen>=outcap)return 0;out[outlen++]=(ep_u8)sym;}
      else if(sym==256)break;
      else if(sym<=285){int idx=sym-257;
        ep_u32 n=len_base[idx]+bits(&b,len_extra[idx]);
        int ds=hdecode(&b,&dist);if(ds<0||ds>=30)return 0;
        ep_u32 offset=dist_base[ds]+bits(&b,dist_extra[ds]);
        if(b.bad||offset>outlen||outlen+n>outcap)return 0;
        while(n--){out[outlen]=out[outlen-offset];outlen++;}
      }else return 0;
    }
  }
  if(b.bad)return 0;*result=outlen;return 1;
}

/* ZIP central directory: skip arbitrary extra/comment fields and data descriptors. */
static int read_exact(Epub*ep,ep_u32 off,void*dest,ep_u32 n){
  if(off>ep->file_size||n>ep->file_size-off)return 0;
  return ep->read_at(ep->opaque,off,dest,n)==(long)n;
}
static ep_u32 crc32_table[256];
static int crc32_ready=0;
static ep_u32 crc32_bytes(const ep_u8 *buf, ep_u32 len){
  if(!crc32_ready){
    for(ep_u32 i=0;i<256;i++){
      ep_u32 value=i;
      for(int j=0;j<8;j++)value=(value>>1)^(0xedb88320u&(0u-(value&1u)));
      crc32_table[i]=value;
    }
    crc32_ready=1;
  }
  ep_u32 crc=0xffffffffu;
  for(ep_u32 i=0;i<len;i++)crc=crc32_table[(crc^buf[i])&255u]^(crc>>8);
  return ~crc;
}
static int zip_find(Epub*ep,const char*path,ep_u32*off,ep_u32*csz,ep_u32*usz,int*method,ep_u32*crc){
  ep_u32 pos=ep->central_off,limit=ep->central_off+ep->central_size;
  for(ep_u32 i=0;i<ep->entry_count&&pos<=limit&&limit-pos>=46;i++){
    ep_u8 h[46];if(!read_exact(ep,pos,h,46)||u32le(h)!=0x02014b50u)return 0;
    ep_u32 namelen=u16le(h+28),extra=u16le(h+30),comment=u16le(h+32);
    ep_u32 delta=46u+namelen+extra+comment;
    if(delta<46||delta>limit-pos)return 0;
    if(namelen==slen(path)&&namelen<EP_PATH){char name[EP_PATH];
      if(!read_exact(ep,pos+46,name,namelen))return 0;name[namelen]=0;
      if(same(name,path)){ep_u32 local=u32le(h+42);ep_u8 lh[30];
        if(!read_exact(ep,local,lh,30)||u32le(lh)!=0x04034b50u)return 0;
        ep_u32 pos_data=30u+(ep_u32)u16le(lh+26)+(ep_u32)u16le(lh+28);
        if(pos_data>ep->file_size||local>ep->file_size-pos_data)return 0;
        *off=local+pos_data;
        *csz=u32le(h+20);*usz=u32le(h+24);*method=u16le(h+10);*crc=u32le(h+16);
        if((u16le(h+8)&1)||(u16le(lh+6)&1))return 0; /* encrypted */
        if(u16le(lh+8)!=(ep_u16)*method)return 0;
        if(*csz>ep->file_size-*off)return 0;
        return 1;
      }
    }
    pos+=delta;
  }return 0;
}
static int zip_extract(Epub*ep,const char*path,ep_u8*out,ep_u32 cap,ep_u32*actual){
  ep_u32 off,csz,usz,crc;
  int method;
  if(!zip_find(ep,path,&off,&csz,&usz,&method,&crc)){err(ep,"EPUB file not found or encrypted");return 0;}
  if(usz>=cap||csz>EP_MAX_COMP){err(ep,"Chapter exceeds 4MB unpacked / 2MB compressed");return 0;}
  if(method==0){if(csz!=usz||!read_exact(ep,off,out,usz)){err(ep,"Truncated ZIP stored entry");return 0;}*actual=usz;}
  else if(method==8){if(!read_exact(ep,off,compbuf,csz)||!inflate_raw(compbuf,csz,out,cap-1,actual)){
      err(ep,"DEFLATE decode error");return 0;
    }if(*actual!=usz){err(ep,"DEFLATE size mismatch");return 0;}}
  else {err(ep,"Unsupported ZIP compression");return 0;}
  if(crc32_bytes(out,*actual)!=crc){err(ep,"ZIP CRC32 mismatch (damaged EPUB)");return 0;}
  out[*actual]=0;return 1;
}

/* Minimal XML token finder; quoted attributes, namespaces, comment skipping. */
static int white(char c){return c==' '||c=='\n'||c=='\r'||c=='\t';}
static int tag_name_equal(const char*name,ep_u32 n,const char*target){
  ep_u32 st=0;for(ep_u32 i=0;i<n;i++)if(name[i]==':')st=i+1;
  return n-st==slen(target)&&starts(name+st,target);
}
static int next_tag(const char *xml,ep_u32 size,ep_u32 *offset,const char*tag,ep_u32*start,ep_u32*end){
  for(ep_u32 p=*offset;p<size;p++){if(xml[p]!='<'||p+1>=size)continue;
    ep_u32 q=p+1;if(xml[q]=='/'||xml[q]=='!'||xml[q]=='?')continue;
    ep_u32 begin=q;while(q<size&&!white(xml[q])&&xml[q]!='/'&&xml[q]!='>')q++;
    if(!tag_name_equal(xml+begin,q-begin,tag))continue;
    char quote=0;while(q<size){char c=xml[q++];if(quote){if(c==quote)quote=0;}
      else if(c=='\''||c=='"')quote=c;else if(c=='>')break;}
    if(q>size||xml[q-1]!='>')return 0;
    *start=p;*end=q;*offset=q;return 1;
  }return 0;
}
static int xml_attr(const char*tag,ep_u32 n,const char*attr,char*out,ep_u32 cap){
  ep_u32 i=1;while(i<n&&!white(tag[i])&&tag[i]!='>')i++;
  while(i<n){while(i<n&&(white(tag[i])||tag[i]=='/'))i++;
    ep_u32 a=i;while(i<n&&!white(tag[i])&&tag[i]!='='&&tag[i]!='>'&&tag[i]!='/')i++;
    if(i==a)break;ep_u32 alen=i-a;
    while(i<n&&white(tag[i]))i++;if(i>=n||tag[i]!='=')continue;i++;
    while(i<n&&white(tag[i]))i++;if(i>=n)break;
    char quote=tag[i];ep_u32 st;
    if(quote=='\''||quote=='"'){i++;st=i;while(i<n&&tag[i]!=quote)i++;}
    else {st=i;while(i<n&&!white(tag[i])&&tag[i]!='>')i++;}
    if(alen==slen(attr)&&starts(tag+a,attr)){copy_n(out,tag+st,i-st,cap);return 1;}
    if(quote=='\''||quote=='"')i++;
  }return 0;
}
static void url_decode(char*dst,const char*src,ep_u32 cap){static const char*hex="0123456789ABCDEF";
  ep_u32 j=0;for(ep_u32 i=0;src[i]&&j+1<cap;i++){
    if(src[i]=='#'||src[i]=='?')break;
    if(src[i]=='%'&&src[i+1]&&src[i+2]){
      int v=0,ok=1;for(int k=1;k<=2;k++){int ch=lowercase(src[i+k]);int d=-1;
        if(ch>='0'&&ch<='9')d=ch-'0';else if(ch>='a'&&ch<='f')d=10+ch-'a';if(d<0)ok=0;v=(v<<4)|(d<0?0:d);
      }if(ok){dst[j++]=(char)v;i+=2;continue;}
    }dst[j++]=src[i];
  }dst[j]=0;(void)hex;
}
static void relative_path(char*out, const char*opf,const char*href){
  char clean[EP_PATH];url_decode(clean,href,sizeof(clean));
  if(clean[0]=='/'){copy(out,clean+1,EP_PATH);return;}
  char tmp[EP_PATH*2];ep_u32 n=0,base=slen(opf);
  for(ep_u32 i=0;i<base;i++)if(opf[i]=='/')n=i+1;
  if(n>=sizeof(tmp))n=0;for(ep_u32 i=0;i<n;i++)tmp[i]=opf[i];
  ep_u32 len=slen(clean);if(len+n>=sizeof(tmp))len=sizeof(tmp)-n-1;
  for(ep_u32 i=0;i<len;i++)tmp[n+i]=clean[i];tmp[n+len]=0;
  /* normalize ./ and ../ without ever escaping ZIP root */
  char parts[32][EP_PATH];int count=0;ep_u32 pos=0;
  while(tmp[pos]&&count<32){while(tmp[pos]=='/')pos++;if(!tmp[pos])break;
    ep_u32 j=0;while(tmp[pos]&&tmp[pos]!='/'&&j+1<EP_PATH)parts[count][j++]=tmp[pos++];
    parts[count][j]=0;if(same(parts[count],"..")){if(count>0)count--;}
    else if(!same(parts[count],"."))count++;
  }
  ep_u32 at=0;for(int i=0;i<count;i++){ep_u32 k=slen(parts[i]);if(at+k+2>=EP_PATH)break;
    if(at)out[at++]='/';for(ep_u32 j=0;j<k;j++)out[at++]=parts[i][j];
  }out[at]=0;
}
int epub_open(Epub*ep,ep_read_at_fn rd,void*opaque,ep_u32 file_size){
  ep->read_at=rd;ep->opaque=opaque;ep->file_size=file_size;ep->nmanifest=0;ep->chapters=0;ep->title[0]=0;ep->opf_path[0]=0;ep->error[0]=0;
  ep_u32 look=file_size<sizeof(zip_tail)?file_size:sizeof(zip_tail);
  if(look<22||!read_exact(ep,file_size-look,zip_tail,look)){err(ep,"EPUB ZIP file too small");return 0;}
  int found=0;ep_u32 loc=0;
  for(int i=(int)look-22;i>=0;i--)if(u32le(zip_tail+i)==0x06054b50u){
    if((ep_u32)i+22u+u16le(zip_tail+i+20)!=look)continue;
    loc=(ep_u32)i;found=1;break;
  }
  if(!found){err(ep,"Invalid EPUB ZIP end record");return 0;}
  const ep_u8*h=zip_tail+loc;
  if(u16le(h+4)||u16le(h+6)||u16le(h+8)!=u16le(h+10)){
    err(ep,"Unsupported multi-volume ZIP");return 0;}
  ep->entry_count=u16le(h+10);ep->central_size=u32le(h+12);ep->central_off=u32le(h+16);
  if(ep->entry_count==65535||ep->central_off==0xffffffffu||ep->central_size==0xffffffffu){
    err(ep,"ZIP64 EPUB not supported");return 0;}
  if(ep->central_off>file_size||ep->central_size>file_size-ep->central_off){err(ep,"Invalid ZIP directory");return 0;}
  ep_u32 length=0;
  if(!zip_extract(ep,"META-INF/container.xml",xmlbuf,sizeof(xmlbuf),&length))return 0;
  ep_u32 pos=0,st,en;
  if(!next_tag((char*)xmlbuf,length,&pos,"rootfile",&st,&en)||
      !xml_attr((char*)xmlbuf+st,en-st,"full-path",ep->opf_path,sizeof(ep->opf_path))){
    err(ep,"Missing EPUB package path");return 0;}
  if(!zip_extract(ep,ep->opf_path,xmlbuf,sizeof(xmlbuf),&length))return 0;
  pos=0;
  if(next_tag((char*)xmlbuf,length,&pos,"title",&st,&en)){
    ep_u32 e=en;while(e<length&&xmlbuf[e]!='<')e++;
    copy_n(ep->title,(char*)xmlbuf+en,e-en,sizeof(ep->title));
  }
  pos=0;char href[EP_PATH];
  while(next_tag((char*)xmlbuf,length,&pos,"item",&st,&en)){
    char id[64];if(xml_attr((char*)xmlbuf+st,en-st,"id",id,sizeof(id))&&
       xml_attr((char*)xmlbuf+st,en-st,"href",href,sizeof(href))){
      char clean_href[EP_PATH];url_decode(clean_href,href,sizeof(clean_href));ep_u32 l=slen(clean_href);
      if(((l>=5&&starts(clean_href+l-5,".html"))||(l>=6&&starts(clean_href+l-6,".xhtml"))||(l>=4&&starts(clean_href+l-4,".htm")))
         &&ep->nmanifest<EP_MAX_MANIFEST){
        struct ep_item*m=&ep->manifest[ep->nmanifest++];copy(m->id,id,sizeof(m->id));
        relative_path(m->href,ep->opf_path,href);
      }
    }
  }
  pos=0;
  while(ep->chapters<EP_MAX_CHAPTERS&&next_tag((char*)xmlbuf,length,&pos,"itemref",&st,&en)){
    char idref[64],linear[16];
    if(!xml_attr((char*)xmlbuf+st,en-st,"idref",idref,sizeof(idref)))continue;
    if(xml_attr((char*)xmlbuf+st,en-st,"linear",linear,sizeof(linear))&&same(linear,"no"))continue;
    for(int i=0;i<ep->nmanifest;i++)if(same(ep->manifest[i].id,idref)){
      const char *p=ep->manifest[i].href;ep_u32 plen=slen(p);
      if((plen>=5&&starts(p+plen-5,".html"))||(plen>=6&&starts(p+plen-6,".xhtml"))||(plen>=4&&starts(p+plen-4,".htm"))){
        copy(ep->chapter_path[ep->chapters++],p,EP_PATH);
      }break;
    }
  }
  if(!ep->chapters){err(ep,"No EPUB XHTML chapters found");return 0;}
  return 1;
}

static int html_overflow=0;
static void outc(ep_u8 *out,ep_u32 *n,ep_u32 cap,ep_u8 c){if(*n+1<cap)out[(*n)++]=c;else html_overflow=1;}
static void sep(ep_u8*out,ep_u32*n,ep_u32 cap){
  if(*n&&out[*n-1]!='\n')outc(out,n,cap,'\n');
}
static int name_equal(const char*p,int sz,const char*tag){return sz==(int)slen(tag)&&starts(p,tag);}
static ep_u32 entity(const char*s,ep_u32 size,ep_u32 *used){
  ep_u32 n=0;while(n<size&&n<18&&s[n]!=';'&&s[n]!=' '&&s[n]!='<'&&s[n]!='\n')n++;
  if(n==size||n>=18||s[n]!=';')return 0;
  *used=n+1;
  if(name_equal(s,n,"amp"))return '&';if(name_equal(s,n,"lt"))return '<';
  if(name_equal(s,n,"gt"))return '>';if(name_equal(s,n,"quot"))return '"';
  if(name_equal(s,n,"apos"))return '\'';if(name_equal(s,n,"nbsp"))return ' ';
  if(name_equal(s,n,"mdash"))return 0x2014;if(name_equal(s,n,"ndash"))return 0x2013;
  if(name_equal(s,n,"hellip"))return 0x2026;
  if(s[0]=='#'){int base=10;ep_u32 x=0;ep_u32 a=1;
    if(a<n&&(s[a]=='x'||s[a]=='X')){base=16;a++;}
    if(a==n)return 0;
    for(;a<n;a++){int c=lowercase(s[a]),v=-1;
      if(c>='0'&&c<='9')v=c-'0';else if(base==16&&c>='a'&&c<='f')v=c-'a'+10;
      if(v<0||v>=base)return 0;
      if((base==10&&x>111411u)||(base==16&&x>69631u))return 0;
      x=x*(ep_u32)base+(ep_u32)v;
    }return x;
  }return 0;
}
static void unicode_out(ep_u8*out,ep_u32*n,ep_u32 cap,ep_u32 cp){
  if(cp<0x80)outc(out,n,cap,(ep_u8)cp);
  else if(cp<0x800){outc(out,n,cap,(ep_u8)(0xc0|(cp>>6)));outc(out,n,cap,(ep_u8)(0x80|(cp&63)));}
  else if(cp<0x10000){outc(out,n,cap,(ep_u8)(0xe0|(cp>>12)));outc(out,n,cap,(ep_u8)(0x80|((cp>>6)&63)));outc(out,n,cap,(ep_u8)(0x80|(cp&63)));}
  else {outc(out,n,cap,'?');}
}
static ep_u32 html_to_text(const ep_u8*html,ep_u32 size,ep_u8*out,ep_u32 cap){
  ep_u32 at=0;int hidden=0,space=0,hasbody=0;html_overflow=0;
  for(ep_u32 i=0;i<size;){
    if(html[i]=='<'){
      ep_u32 st=++i;if(i<size&&html[i]=='!'){
        if(i+2<size&&html[i+1]=='-'&&html[i+2]=='-'){
          i+=3;while(i+2<size&&(html[i]!='-'||html[i+1]!='-'||html[i+2]!='>'))i++;i+=3;continue;
        }
      }
      int closing=0;if(i<size&&html[i]=='/'){closing=1;i++;}
      st=i;while(i<size&&html[i]!='>'&&!white((char)html[i])&&html[i]!='/')i++;
      int size_tag=(int)(i-st);if(size_tag>40)size_tag=40;
      const char*nm=(char*)html+st;
      /* Read to the actual end of tag BEFORE changing hidden-state.
       * A self-closing <svg/> or <style /> must not hide all following text. */
      char quote=0;ep_u32 last_nonwhite=i;int terminated=0;
      while(i<size){char c=(char)html[i++];
        if(quote){if(c==quote)quote=0;continue;}
        if(c=='"'||c=='\''){quote=c;continue;}
        if(c=='>'){terminated=1;break;}
        if(!white(c))last_nonwhite=i-1;
      }
      if(!terminated)break;
      int selfclosing=html[last_nonwhite]=='/';
      int hiding=name_equal(nm,size_tag,"head")||name_equal(nm,size_tag,"style")||
        name_equal(nm,size_tag,"script")||name_equal(nm,size_tag,"svg");
      if(hiding){if(closing){if(hidden>0)hidden--;}
        else if(!selfclosing)hidden++;}
      if(name_equal(nm,size_tag,"body"))hasbody=1;
      if(!hidden&&(name_equal(nm,size_tag,"p")||name_equal(nm,size_tag,"div")||name_equal(nm,size_tag,"br")||
         name_equal(nm,size_tag,"h1")||name_equal(nm,size_tag,"h2")||name_equal(nm,size_tag,"h3")||
         name_equal(nm,size_tag,"h4")||name_equal(nm,size_tag,"li")||name_equal(nm,size_tag,"blockquote")||
         name_equal(nm,size_tag,"section")||name_equal(nm,size_tag,"tr"))){sep(out,&at,cap);space=0;}
      continue;
    }
    if(hidden){i++;continue;}
    ep_u8 c=html[i++];if(c=='&'){
      ep_u32 used=0,code=entity((char*)html+i,size-i,&used);
      if(code){unicode_out(out,&at,cap,code);i+=used;space=0;continue;}
    }
    if(c=='\n'||c=='\r'||c=='\t'||c==' '){if(!space&&at&&out[at-1]!='\n'){
      outc(out,&at,cap,' ');space=1;}}
    else {outc(out,&at,cap,c);space=0;}
  }
  while(at&&(out[at-1]==' '||out[at-1]=='\n'))at--;
  out[at]=0;(void)hasbody;return at;
}
int epub_load_chapter(Epub*ep,int chapter,ep_u8*plain,ep_u32 capacity){
  if(chapter<0||chapter>=ep->chapters)return -1;
  ep_u32 n=0;if(!zip_extract(ep,ep->chapter_path[chapter],xmlbuf,sizeof(xmlbuf),&n))return -1;
  if(capacity<2)return -1;
  ep_u32 size=html_to_text(xmlbuf,n,plain,capacity);
  if(html_overflow){err(ep,"Chapter text exceeds reader buffer");return -1;}
  return (int)size;
}
