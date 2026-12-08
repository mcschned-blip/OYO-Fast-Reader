/* OYO EPUB Lite core v6 - MIT; see LICENSE.txt. */
#ifndef OYO_EPUB_CORE_H
#define OYO_EPUB_CORE_H
typedef unsigned char ep_u8;
typedef unsigned short ep_u16;
typedef unsigned int ep_u32;
typedef long (*ep_read_at_fn)(void *opaque, ep_u32 offset, void *buf, ep_u32 len);
#define EP_MAX_CHAPTERS 160
#define EP_MAX_MANIFEST 220
#define EP_PATH 224
#define EP_MAX_OUT (4u*1024u*1024u)
#define EP_MAX_COMP (2u*1024u*1024u)
struct ep_item { char id[64]; char href[EP_PATH]; };
typedef struct epub_state {
  ep_read_at_fn read_at; void *opaque;
  ep_u32 central_off, central_size, entry_count, file_size;
  char title[128], opf_path[EP_PATH];
  struct ep_item manifest[EP_MAX_MANIFEST];
  int nmanifest;
  char chapter_path[EP_MAX_CHAPTERS][EP_PATH];
  int chapters;
  char error[120];
} Epub;
int epub_open(Epub *ep, ep_read_at_fn rd, void *opaque, ep_u32 file_size);
int epub_load_chapter(Epub *ep, int chapter, ep_u8 *plain, ep_u32 capacity);
const char *epub_error(const Epub *ep);
#endif
