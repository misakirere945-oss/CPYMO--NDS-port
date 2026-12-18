/* NMC1 sampled layer plans. AGPL-3.0-or-later. Source canvas is composed
 * into one RGB555 frame at its authored 12 Hz. Textures are loaded lazily;
 * unused textures are released before loading the next frame's set. */
#ifndef MAHOYO_NMC_READER_H
#define MAHOYO_NMC_READER_H
typedef struct {void* handle;const uint16_t* pixels;const unsigned char* alpha;unsigned width,height;} NmcTexture;
typedef struct {unsigned count;char (*names)[32];NmcTexture* textures;void* loader;bool extended;} NmcContext;
static bool nmc_load(void*,const char*,NmcTexture*);
static void nmc_release(NmcTexture*);
static void nmc_close(NmcContext* c){if(c){if(c->textures)for(unsigned i=0;i<c->count;i++)nmc_release(c->textures+i);free(c->textures);free(c->names);free(c);}}
static NmcContext* nmc_open(FILE* f,unsigned count,void* loader,bool extended){
 if(!count||count>4096)return NULL;NmcContext* c=calloc(1,sizeof *c);if(!c)return NULL;
 c->count=count;c->loader=loader;c->extended=extended;c->names=calloc(count,32);c->textures=calloc(count,sizeof(NmcTexture));
 if(!c->names||!c->textures||fread(c->names,32,count,f)!=count){nmc_close(c);return NULL;}
 for(unsigned i=0;i<count;i++){
  if(memcmp(c->names[i],"mt_",3)||c->names[i][31]){nmc_close(c);return NULL;}
  for(unsigned j=0;j<31&&c->names[i][j];j++)if(!((c->names[i][j]>='a'&&c->names[i][j]<='z')||(c->names[i][j]>='0'&&c->names[i][j]<='9')||c->names[i][j]=='_')){nmc_close(c);return NULL;}
 }return c;
}
static unsigned nmc_u16(const unsigned char* p){return p[0]|(p[1]<<8);}
static int nmc_i16(const unsigned char* p){return (int16_t)nmc_u16(p);}
static int32_t nmc_i32(const unsigned char* p){return (int32_t)((uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24));}
static unsigned nmc_component(unsigned a,unsigned b,unsigned mode){
 switch(mode){
 case 14:return a+b>31?31:a+b;case 15:return a+b>31?a+b-31:0;case 16:return (a*b+15)/31;
 case 17:return 31-((31-a)*(31-b)+15)/31;
 case 18:return a<16?(2*a*b+15)/31:31-(2*(31-a)*(31-b)+15)/31;
 case 19:return b<16?(2*a*b+15)/31:31-(2*(31-a)*(31-b)+15)/31;
 case 20:{int v=(2*(int)a*(int)b+((int)a*(int)a*(31-2*(int)b))/31+15)/31;return v<0?0:v>31?31:(unsigned)v;}
 case 21:case 22:return b==31?31:((a*31)/(31-b)>31?31:(a*31)/(31-b));
 case 23:return !b?0:(31-((31-a)*31/b)>31?0:31-(31-a)*31/b);
 case 24:return a>b?a:b;case 25:return a<b?a:b;case 26:case 27:return a>b?a-b:b-a;
 case 28:return a+b-(2*a*b+15)/31;default:return b;
 }}
static uint16_t nmc_mix(uint16_t old,uint16_t col,unsigned alpha,unsigned mode){
 if(alpha>=255&&mode==13)return col;
 /* Photoshop 5 dodge fades source BEFORE dodge, without a second lerp. */
 if(mode==22){unsigned out=0x8000;
  for(unsigned shift=0;shift<=10;shift+=5){
   unsigned d=((old>>shift)&31)*255/31,s=((col>>shift)&31)*255/31;
   s=s*alpha>>8;unsigned v=(255-s)<=d?255:d*255/(255-s);
   out|=(v>>3)<<shift;
  }return (uint16_t)out;
 }
 unsigned a=(alpha*32+127)/255;
 if(mode!=13){unsigned r=nmc_component(old&31,col&31,mode),g=nmc_component((old>>5)&31,(col>>5)&31,mode),b=nmc_component((old>>10)&31,(col>>10)&31,mode);col=0x8000|r|(g<<5)|(b<<10);}
 unsigned rb=(((old&0x7c1f)*(32-a)+(col&0x7c1f)*a+0x4010U)>>5)&0x7c1f;
 unsigned g=(((old&0x03e0)*(32-a)+(col&0x03e0)*a+0x0200U)>>5)&0x03e0;
 return rb|g|0x8000;
}
static bool nmc_render(NmcContext* c,const unsigned char* data,unsigned bytes,uint16_t* pixels,unsigned width,unsigned height){
 if(bytes<4)return false;unsigned count=nmc_u16(data),stride=c->extended?48:40;if(count>128||bytes!=4+count*stride||nmc_u16(data+2))return false;
 unsigned char needed[4096]={0};
 for(unsigned i=0;i<count;i++){
  const unsigned char* p=data+4+stride*i;unsigned id=nmc_u16(p),mode=nmc_u16(p+2),opacity=nmc_u16(p+4),flags=nmc_u16(p+6);
  int x0=nmc_i16(p+32),y0=nmc_i16(p+34),x1=nmc_i16(p+36),y1=nmc_i16(p+38);
  if(id>=c->count||mode<13||mode>28||opacity>255||(!c->extended&&flags)||(flags&0xc000)||x0<0||y0<0||x1>(int)width||y1>(int)height||x1<x0||y1<y0)return false;
  if(flags&&(nmc_i16(p+44)<=nmc_i16(p+40)||nmc_i16(p+46)<=nmc_i16(p+42)))return false;
  if(opacity&&x0<x1&&y0<y1)needed[id]=1;
 }
 if(!pixels)return true; /* Host validator checks every sampled plan without rasterizing it. */
 for(unsigned i=0;i<c->count;i++)if(!needed[i]&&c->textures[i].handle)nmc_release(c->textures+i);
 for(unsigned i=0;i<c->count;i++)if(needed[i]&&!c->textures[i].handle){if(!nmc_load(c->loader,c->names[i],c->textures+i))return false;NMS_PUMP();}
 for(unsigned i=0;i<width*height;i++)pixels[i]=0x8000;
 for(unsigned i=0;i<count;i++){
  const unsigned char* p=data+4+stride*i;unsigned id=nmc_u16(p),mode=nmc_u16(p+2),opacity=nmc_u16(p+4),flags=nmc_u16(p+6);if(!needed[id])continue;
  NmcTexture* t=c->textures+id;int32_t a=nmc_i32(p+8),b=nmc_i32(p+12),cc=nmc_i32(p+16),d=nmc_i32(p+20),e=nmc_i32(p+24),f=nmc_i32(p+28);
  int x0=nmc_i16(p+32),y0=nmc_i16(p+34),x1=nmc_i16(p+36),y1=nmc_i16(p+38);
  if(mode==13&&opacity==255&&!flags&&!t->alpha&&a==65536&&!b&&!d&&e==65536){
   int sx=x0+(cc>>16),sy=y0+(f>>16);
   if(sx>=0&&sy>=0&&sx+x1-x0<=(int)t->width&&sy+y1-y0<=(int)t->height){
    for(int y=y0;y<y1;y++){if(!(y&15))NMS_PUMP();memcpy(pixels+y*width+x0,t->pixels+(sy+y-y0)*t->width+sx,(x1-x0)*2);}continue;
   }
  }
  unsigned char edge_x[256],edge_y[192];
  if(flags){
   int l=nmc_i16(p+40),top=nmc_i16(p+42),r=nmc_i16(p+44),bottom=nmc_i16(p+46);
   unsigned bx=flags&127,by=(flags>>7)&127;
   for(int x=x0;x<x1;x++){int distance=x-l;if(r-1-x<distance)distance=r-1-x;int value=bx?distance*255/(int)bx:255;edge_x[x]=value<0?0:value>255?255:value;}
   for(int y=y0;y<y1;y++){int distance=y-top;if(bottom-1-y<distance)distance=bottom-1-y;int value=by?distance*255/(int)by:255;edge_y[y]=value<0?0:value>255?255:value;}
  }
  for(int y=y0;y<y1;y++){
   if(!(y&15))NMS_PUMP();int64_t tx=(int64_t)a*x0+(int64_t)b*y+cc,ty=(int64_t)d*x0+(int64_t)e*y+f;
   for(int x=x0;x<x1;x++,tx+=a,ty+=d){int sx=tx>>16,sy=ty>>16;if(sx<0||sy<0||sx>=(int)t->width||sy>=(int)t->height)continue;
    unsigned at=(unsigned)sy*t->width+sx,alpha=t->alpha?(opacity*t->alpha[at]+127)/255:opacity;
    if(flags){alpha=alpha*edge_x[x]/255;alpha=alpha*edge_y[y]/255;}
    if(alpha)pixels[y*width+x]=mode==13&&alpha==255?t->pixels[at]:nmc_mix(pixels[y*width+x],t->pixels[at],alpha,mode);
   }
  }
 }return true;
}
#endif
