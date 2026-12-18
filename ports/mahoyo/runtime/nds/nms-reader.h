/* Mahoyo streamed image atlas, NMS1. AGPL-3.0-or-later.
 * Independent LZ4/raw RGB555 frames, absolute microsecond timestamps.
 * Decoder function npl_decode/npl_crc is supplied by the upstream backend.
 * Memory is one pixel frame, one encoded frame and a bounded index.
 */
#ifndef MAHOYO_NMS_READER_H
#define MAHOYO_NMS_READER_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef NMS_PUMP
#define NMS_PUMP() ((void)0)
#endif
#ifndef NMS_BUFFER_ALLOC
#define NMS_BUFFER_ALLOC malloc
#define NMS_BUFFER_FREE free
#endif
#include "nmc-reader.h"
typedef struct {uint32_t offset,bytes,checksum,time_us;} NmsEntry;
typedef struct {
 FILE* file;unsigned width,height,fps,count,script_count,duration_us,loop_start_us,transition_us;
 NmsEntry* entries;unsigned char* encoded;unsigned raw_bytes;
 int current_frame;bool failed,was_presented;unsigned frames_read,elapsed_us;unsigned char* blend_from;uint64_t last_tick;NmcContext* composition;long position;unsigned presentation_fps;
} NmsContext;
static uint32_t nms_u32(const unsigned char* p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static bool nms_read(FILE* f,void* out,unsigned size){
 unsigned n=0;while(n<size){unsigned take=size-n;if(take>8192)take=8192;
  if(fread((unsigned char*)out+n,1,take,f)!=take)return false;n+=take;NMS_PUMP();
 }return true;
}
static void nms_close(NmsContext* s){if(s){if(s->file)fclose(s->file);nmc_close(s->composition);free(s->entries);NMS_BUFFER_FREE(s->encoded);NMS_BUFFER_FREE(s->blend_from);free(s);}}
/* Sparse static images still need presentation ticks while blending from the
 * preceding scene. Reuse their verified payload descriptors at twelve Hz;
 * do not duplicate compressed pixels on disk or increase the video rate. */
static bool nms_expand_fade_ticks(NmsContext* s){
 if(s->composition||s->fps!=12||!s->transition_us)return true;
 unsigned last=(unsigned)(((uint64_t)s->transition_us*12+999999)/1000000);
 if(last>=18000||s->count>18000-last-1)return true;
 unsigned capacity=s->count+last+1;
 NmsEntry* out=malloc(capacity*sizeof *out);if(!out)return false;
 unsigned used=0,old=0;
 for(unsigned k=0;k<=last;k++){
  unsigned time=(unsigned)(((uint64_t)k*1000000+6)/12);
  if(time>=s->duration_us)break;
  while(old<s->count&&s->entries[old].time_us<=time)out[used++]=s->entries[old++];
  if(used&&out[used-1].time_us==time)continue;
  out[used]=out[used-1];out[used++].time_us=time;
 }
 while(old<s->count)out[used++]=s->entries[old++];
 if(used==s->count){free(out);return true;}
 free(s->entries);s->entries=out;s->count=used;return true;
}
/* Owns file on both success and failure. error: 1=format, 2=allocation. */
static NmsContext* nms_open(FILE* file,unsigned* error,void* loader){
 unsigned char h[36];*error=1;
 if(!nms_read(file,h,sizeof h)){fclose(file);return NULL;}bool extended=!memcmp(h,"NMC2",4),composed=extended||!memcmp(h,"NMC1",4);
 if(!composed&&memcmp(h,"NMS1",4)){fclose(file);return NULL;}
 unsigned w=h[4]|(h[5]<<8),height=h[6]|(h[7]<<8),fps=nms_u32(h+8),count=nms_u32(h+12);
 unsigned duration=nms_u32(h+16),loop=nms_u32(h+20),transition=nms_u32(h+24),flags=nms_u32(h+28),crc=nms_u32(h+32);
 if(!w||w>256||!height||height>192||!fps||fps>30||!count||count>18000||
    !duration||loop>duration||transition>duration||(composed?(!flags||flags>4096):flags!=0)||height*count>0x7fffffffU){fclose(file);return NULL;}
 long saved=ftell(file);if(saved<0||fseek(file,0,SEEK_END)){fclose(file);return NULL;}
 long total=ftell(file);if(total<saved+(long)count*16||total>512*1024*1024||fseek(file,saved,SEEK_SET)){fclose(file);return NULL;}
 NmsContext* s=calloc(1,sizeof *s);if(!s){*error=2;fclose(file);return NULL;}
 s->file=file;s->width=w;s->height=height;s->fps=fps;s->count=count;s->script_count=count;s->duration_us=duration;
 s->loop_start_us=loop;s->transition_us=transition;s->raw_bytes=w*height*2;s->current_frame=-1;
 s->entries=malloc(count*sizeof(NmsEntry));
 if(!s->entries){*error=2;nms_close(s);return NULL;}
 if(!nms_read(file,s->entries,count*16)||npl_crc((const unsigned char*)s->entries,count*16)!=crc){nms_close(s);return NULL;}
 if(composed){s->composition=nmc_open(file,flags,loader,extended);if(!s->composition){nms_close(s);return NULL;}}
 s->presentation_fps=fps<12?fps:12;
 unsigned encoded_bytes=0;
 for(unsigned i=0;i<count;i++){
  NmsEntry* p=&s->entries[i];
  if(p->offset<36+count*16+(composed?flags*32:0)||!p->bytes||p->bytes>s->raw_bytes||
     p->offset>(unsigned)total||p->bytes>(unsigned)total-p->offset||
     p->time_us>=duration||(!i&&p->time_us)||(i&&p->time_us<=s->entries[i-1].time_us)){
   nms_close(s);return NULL;
  }
  if(p->bytes>encoded_bytes)encoded_bytes=p->bytes;
 }
 /* Expand only after checking the original index CRC, bounds and ordering. */
 if(!nms_expand_fade_ticks(s)){*error=2;nms_close(s);return NULL;}
 /* NMC packets contain small layer plans, not full RGB555 frames. */
 s->encoded=NMS_BUFFER_ALLOC(encoded_bytes);
 if(!s->encoded){*error=2;nms_close(s);return NULL;}
 s->position=ftell(file);*error=0;return s;
}
static bool nms_frame(NmsContext* s,unsigned frame,void* pixels){
 if(s->failed||frame>=s->count)return false;
 if(s->current_frame==(int)frame)return true;
 const NmsEntry* e=s->entries+frame;
 if(!s->blend_from&&s->current_frame>=0){
  const NmsEntry* previous=s->entries+s->current_frame;
  if(e->offset==previous->offset&&e->bytes==previous->bytes&&e->checksum==previous->checksum){s->current_frame=(int)frame;return true;}
 }
 bool ok=true;
 if(s->position!=(long)e->offset)ok=!fseek(s->file,(long)e->offset,SEEK_SET);
 if(ok)ok=nms_read(s->file,s->encoded,e->bytes);
 s->position=ok?(long)e->offset+e->bytes:-1;
 if(ok&&s->composition){ok=npl_crc(s->encoded,e->bytes)==e->checksum&&nmc_render(s->composition,s->encoded,e->bytes,pixels,s->width,s->height);}
 else if(ok){if(e->bytes==s->raw_bytes)memcpy(pixels,s->encoded,s->raw_bytes);
  else ok=npl_decode(s->encoded,e->bytes,pixels,s->raw_bytes);}
 NMS_PUMP();
 if(ok&&!s->composition)ok=npl_crc(pixels,s->raw_bytes)==e->checksum;
 if(!ok){s->failed=true;return false;}
 if(s->blend_from){
  unsigned time=s->elapsed_us;
  if(time>=s->transition_us){NMS_BUFFER_FREE(s->blend_from);s->blend_from=NULL;}
  else{
   unsigned a=((uint64_t)time*32+s->transition_us/2)/s->transition_us;
   uint16_t* out=pixels;const uint16_t* previous=(const uint16_t*)s->blend_from;
   for(unsigned i=0;i<s->raw_bytes/2;i++){
    unsigned old=previous[i],col=out[i];
    unsigned rb=(((old&0x7c1f)*(32-a)+(col&0x7c1f)*a+0x4010U)>>5)&0x7c1f;
    unsigned g=(((old&0x03e0)*(32-a)+(col&0x03e0)*a+0x0200U)>>5)&0x03e0;
    out[i]=rb|g|0x8000;
   }
  }
 }
 s->current_frame=(int)frame;s->frames_read++;return true;
}
static unsigned nms_frame_at(const NmsContext* s,unsigned time_us){
 unsigned lo=0,hi=s->count;
 while(lo+1<hi){unsigned mid=lo+(hi-lo)/2;if(s->entries[mid].time_us<=time_us)lo=mid;else hi=mid;}
 /* Experimental profile: at most twelve Hz for every stream.
    Quantization is phase-local so a
    short final hold cannot accidentally select a pre-transition frame. */
 unsigned cap=s->presentation_fps;
 if(s->fps>cap){
  unsigned origin=s->loop_start_us<s->duration_us&&time_us>=s->loop_start_us?s->loop_start_us:0;
  unsigned sampled=origin+(unsigned)(((uint64_t)(time_us-origin)*cap/1000000)*1000000/cap);
  lo=0;hi=s->count;while(lo+1<hi){unsigned mid=lo+(hi-lo)/2;if(s->entries[mid].time_us<=sampled)lo=mid;else hi=mid;}
 }
 return lo;
}
#endif
