/* Original Archive scene list and caller-preserving close. AGPL-3.0-or-later. */
#ifndef MAHOYO_ARCHIVE_NDS_H
#define MAHOYO_ARCHIVE_NDS_H
static void mh_wrap(const char*text,int left,int top,int width,int bottom,u16 color){
 int x=left,y=top;const char*p=text;while(p&&*p&&y+12<=bottom){const char*b=p;unsigned cp=decode(&p);if(cp=='\r')continue;if(cp=='\n'){x=left;y+=14;continue;}int g=text_glyph(1,cp),f=g<0?ui_fallback_glyph(cp):-1;unsigned advance=g>=0?text_advance(1,g):f>=0?ui_fallback_advances[f]:6;if(x+(int)advance>left+width){x=left;y+=14;if(y+12>bottom)break;}char ch[8]={0};size_t n=p-b;if(n<sizeof ch){memcpy(ch,b,n);launcher_text_mode(ch,x,y,color,left+width,1);}x+=advance;}
}
typedef struct{unsigned id;char title[128],subtitle[192],image[48];} MaScene;
typedef struct{Image*panel,*preview;u16*scene;MaScene row[32];unsigned count,selection,book;bool ready,touching,ignore_touch;int tx,ty;} MahoyoArchive;
static MahoyoArchive*mahoyo_archive;
static unsigned mahoyo_archive_last[230];
volatile unsigned mahoyo_archive_state[12]={0x41564d31};
static bool av_active(void){return mahoyo_archive&&cpymo_ui_enabled(&engine)&&cpymo_ui_data_const(&engine)==mahoyo_archive;}
static void av_stats(void){mahoyo_archive_state[1]=mahoyo_archive!=NULL;if(mahoyo_archive){mahoyo_archive_state[2]=mahoyo_archive->book;mahoyo_archive_state[3]=mahoyo_archive->count;mahoyo_archive_state[4]=mahoyo_archive->selection;mahoyo_archive_state[5]=mahoyo_archive->count?mahoyo_archive->row[mahoyo_archive->selection].id:0;}}
static void av_preview(cpymo_engine*e){MahoyoArchive*m=mahoyo_archive;if(m->preview){cpymo_backend_image_free(m->preview);m->preview=NULL;}if(m->count)m->preview=rm_image(e,m->row[m->selection].image);av_stats();cpymo_engine_request_redraw(e);}
static void av_delete(cpymo_engine*e,void*data){MahoyoArchive*m=data;if(m->panel)cpymo_backend_image_free(m->panel);if(m->preview)cpymo_backend_image_free(m->preview);free(m->scene);mahoyo_archive=NULL;mahoyo_archive_state[1]=0;nds_aux_refresh();(void)e;}
static void av_upper(const cpymo_engine*e,const void*data){
 const MahoyoArchive*m=data;if(!m->ready)return;memcpy(framebuffer,m->scene,sizeof framebuffer);for(unsigned i=0;i<256*192;i++)framebuffer[i]=nmc_mix(framebuffer[i],RGB15(0,0,0),96,13);launcher_rect(0,174,256,18,RGB15(5,3,2));mg_blit(m->panel,0,0,240,115,8,43,240,115);
 if(m->count){const MaScene*r=&m->row[m->selection];mh_wrap(r->title,20,62,120,112,RGB15(10,6,3));if(m->preview)mg_blit(m->preview,0,0,m->preview->pw,m->preview->ph,148,63,87,49);mh_wrap(r->subtitle,20,119,213,150,RGB15(12,8,4));}
 (void)e;av_stats();
}
static void nds_mahoyo_archive_draw_lower(void){
 MahoyoArchive*m=mahoyo_archive;if(!m||!m->ready)return;for(unsigned i=0;i<256*192;i++)framebuffer[i]=RGB15(5,3,2);
 mg_blit(m->panel,0,0,240,115,8,15,240,161);launcher_rect(17,19,222,151,RGB15(26,22,16));unsigned start=m->selection/5*5;char s[64];snprintf(s,sizeof s,"场景选择  %u / %u",m->selection+1,m->count);launcher_text(s,20,20,RGB15(13,8,4),237);
 for(unsigned n=0;n<5&&start+n<m->count;n++){unsigned i=start+n;int y=39+n*23;if(i==m->selection)launcher_rect(17,y,222,22,RGB15(24,18,11));mh_wrap(m->row[i].title,22,y+4,210,y+20,RGB15(7,4,2));}
 
 launcher_text("B取消          A阅读",25,176,RGB15(27,30,29),244);av_stats();nds_audio_update();
}
static error_t av_close(cpymo_engine*e,bool read){MahoyoArchive*m=mahoyo_archive;int value=read&&m->count?(int)m->row[m->selection].id:-1;if(m->book<230&&m->count)mahoyo_archive_last[m->book]=m->row[m->selection].id;cpymo_vars_set(&e->vars,cpymo_str_pure("FSEL"),value);cfg_sound(e,read?1:2);mahoyo_archive_state[read?6:7]++;cpymo_ui_exit(e);return 0;}
static error_t av_update(cpymo_engine*e,void*data,float dt){
 MahoyoArchive*m=data;unsigned d=keysDown();if(keysUp()&KEY_B)return av_close(e,false);if(keysUp()&KEY_A)return av_close(e,true);
 unsigned old=m->selection;if(m->count){if(d&KEY_UP)m->selection=(m->selection+m->count-1)%m->count;if(d&KEY_DOWN)m->selection=(m->selection+1)%m->count;if(d&KEY_LEFT)m->selection=m->selection>=5?m->selection-5:0;if(d&KEY_RIGHT)m->selection=m->selection+5<m->count?m->selection+5:m->count-1;}
 if(old!=m->selection){cfg_sound(e,0);av_preview(e);}if(nds_touch_blocked){m->touching=false;}
 if(m->ignore_touch&&!(keysHeld()&KEY_TOUCH))m->ignore_touch=false;
 if(!nds_touch_blocked&&!m->ignore_touch&&(keysHeld()&KEY_TOUCH)){touchPosition p;touchRead(&p);m->tx=p.px;m->ty=p.py;m->touching=true;}
 if((keysUp()&KEY_TOUCH)&&m->touching){m->touching=false;int y=m->ty,x=m->tx;if(y>=172)return av_close(e,x>=128);if(y>=39&&y<154&&x>=17&&x<239){unsigned i=m->selection/5*5+(y-39)/23;if(i<m->count){m->selection=i;cfg_sound(e,0);av_preview(e);}}}
 (void)dt;return 0;
}
error_t nds_mahoyo_archive_enter(cpymo_engine*e,unsigned book){
 if(mahoyo_archive)return 0;MahoyoArchive*m=NULL;error_t err=cpymo_ui_enter((void**)&m,e,sizeof*m,av_update,av_upper,av_delete);if(err)return err;memset(m,0,sizeof*m);mahoyo_archive=m;m->book=book;m->ignore_touch=!!(keysHeld()&KEY_TOUCH);
 m->scene=malloc(sizeof framebuffer);if(!m->scene){err=CPYMO_ERR_OUT_OF_MEM;goto fail;}memcpy(m->scene,(const void*)vram,sizeof framebuffer);m->panel=rm_image(e,"av328_window");if(!m->panel){err=CPYMO_ERR_CAN_NOT_OPEN_FILE;goto fail;}
 char path[512],line[1024];snprintf(path,sizeof path,"%s/nds-cache/ui/archive328.tsv",e->assetloader.gamedir);FILE*f=fopen(path,"rb");if(!f){err=CPYMO_ERR_CAN_NOT_OPEN_FILE;goto fail;}
 while(fgets(line,sizeof line,f)){
  char*col[6],*p=line;for(unsigned i=0;i<6;i++){col[i]=p;char*q=strchr(p,i==5?'\n':'\t');if(!q){p=NULL;break;}*q=0;p=q+1;}if(!p||strtoul(col[0],NULL,10)!=book||!mg_flag(e,col[2]))continue;
  if(m->count>=32){fclose(f);err=CPYMO_ERR_BAD_FILE_FORMAT;goto fail;}MaScene*r=&m->row[m->count++];r->id=strtoul(col[1],NULL,10);snprintf(r->title,sizeof r->title,"%s",col[3]);snprintf(r->subtitle,sizeof r->subtitle,"%s",col[4]);snprintf(r->image,sizeof r->image,"%s",col[5]);if(book<230&&mahoyo_archive_last[book]==r->id)m->selection=m->count-1;
 }fclose(f);m->ready=true;av_preview(e);cfg_sound(e,1);return 0;
fail:mahoyo_archive_state[8]=(unsigned)err;cpymo_ui_exit(e);return err;
}
#endif
