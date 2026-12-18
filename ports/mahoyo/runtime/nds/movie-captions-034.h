/* Mahoyo bilingual OP cards, synchronized by video frame. AGPL-3.0-or-later.
 * Never draw subtitles into framebuffer: it is the NVL XOR predecessor. */
typedef struct {unsigned begin,end;char name[32];} MovieCaptionCue;
typedef struct {MovieCaptionCue cues[32];unsigned count;int current;} MovieCaptions;
volatile unsigned movie_caption_state[8]={0x4d435334};
static void movie_caption_clear(void){
 if(launcher_sub)dmaFillHalfWords(RGB15(1,2,4)|BIT(15),launcher_sub,256*192*2);
}
static void movie_captions_load(MovieCaptions* out,cpymo_engine* e,cpymo_str movie,unsigned frames){
 memset(out,0,sizeof *out);out->current=-2;
 for(unsigned i=1;i<8;i++)movie_caption_state[i]=0;
 char path[512];nds_cache_path(path,sizeof path,e->assetloader.gamedir,"video",movie,".nsc");FILE* f=fopen(path,"rb");if(!f)return;
 char line[128];bool valid=fgets(line,sizeof line,f)&&!strcmp(line,"NSC1\n");
 while(valid&&fgets(line,sizeof line,f)){
  if(out->count>=32){valid=false;break;}MovieCaptionCue* c=out->cues+out->count;int n=0;
  if(sscanf(line,"%u %u %31s %n",&c->begin,&c->end,c->name,&n)!=3||!n||line[n]||c->begin>=c->end||c->end>frames||(out->count&&c->begin<out->cues[out->count-1].end)){valid=false;break;}
  for(unsigned i=0;c->name[i];i++)if(!((c->name[i]>='a'&&c->name[i]<='z')||(c->name[i]>='0'&&c->name[i]<='9')||c->name[i]=='_'))valid=false;
  out->count++;
 }
 fclose(f);if(!valid){out->count=0;movie_caption_state[4]++;}movie_caption_state[1]=out->count;
}
static void movie_captions_update(MovieCaptions* captions,cpymo_engine* e,unsigned frame){
 int next=-1;for(unsigned i=0;i<captions->count;i++)if(frame>=captions->cues[i].begin&&frame<captions->cues[i].end){next=(int)i;break;}
 movie_caption_state[6]=frame;if(next==captions->current)return;
 captions->current=next;movie_caption_state[2]=next+1;movie_caption_state[3]++;
 if(next<0){movie_caption_clear();return;}
 cpymo_backend_image image=NULL;int w,h;
 error_t error=cached_image(&image,&w,&h,cpymo_str_pure(captions->cues[next].name),&e->assetloader,"system1");
 Image* im=image;
 if(error||!im||im->stream||im->mask||im->pw!=256||im->ph!=192){movie_caption_state[4]++;movie_caption_clear();}
 else if(launcher_sub){DC_FlushRange(im->px,256*192*2);dmaCopy(im->px,launcher_sub,256*192*2);movie_caption_state[5]=captions->cues[next].begin;}
 if(image)cpymo_backend_image_free(image);
}
