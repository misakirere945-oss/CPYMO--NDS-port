/* Mahoyo's original two-page Sound mode, adapted to two native LCDs.
 * AGPL-3.0-or-later. Assets/track mapping come from the supplied original. */
#ifndef MAHOYO_MUSIC_GALLERY_NDS_H
#define MAHOYO_MUSIC_GALLERY_NDS_H
extern void nds_mahoyo_menu_sound(cpymo_engine*,unsigned);
extern bool nds_mahoyo_menu_music_owned(void);
extern unsigned nds_bgm_cursor(cpymo_engine*);
extern bool nds_bgm_paused(cpymo_engine*);
extern void nds_bgm_pause(cpymo_engine*,bool);
extern void nds_bgm_loop(cpymo_engine*,bool);
extern bool nds_bgm_seek(cpymo_engine*,unsigned);
typedef struct {char file[32];unsigned samples;bool unlocked;} MgTrack;
typedef struct {
 MgTrack track[55];Image *bg,*buttons,*controls,*title;
 int cursor,page,playing,mode,title_index;bool ready,touching;int touch_x,touch_y;
 unsigned rng,random_seen[2],last_second,vol;float saved_volume,tick;
} MusicGallery;
static MusicGallery* music_gallery;
volatile unsigned mahoyo_music_state[16]={0x4d474d31};
static bool nds_music_gallery_is_active(void){return music_gallery!=NULL;}
static Image* mg_image(cpymo_engine* e,const char* name){
 cpymo_backend_image im=NULL;int w,h;error_t err=cached_image(&im,&w,&h,cpymo_str_pure(name),&e->assetloader,"system1");
 if(err){mahoyo_music_state[11]=(unsigned)err;return NULL;}return (Image*)im;
}
/* Native pixel drawing bypasses story geometry and never changes LCD routing. */
static void mg_blit(const Image* im,int sx,int sy,int sw,int sh,int x,int y,int w,int h){
 if(!im||w<=0||h<=0)return;
 int begin=x<0?-x:0,end=x+w>256?256-x:w;if(begin>=end)return;
 if(sw==w&&sh==h&&sx>=0&&sy>=0&&sx+w<=im->pw&&sy+h<=im->ph){
  for(int yy=0;yy<h;yy++){
   int dy=y+yy;if(dy<0||dy>=192)continue;
   unsigned at=(sy+yy)*im->pw+sx+begin;u16* dst=framebuffer+dy*256+x+begin;
   if(!im->mask)memcpy(dst,im->px+at,(end-begin)*2);
   else for(int xx=begin;xx<end;xx++,at++,dst++){
    unsigned a=im->mask[at];if(a)*dst=a==255?im->px[at]:nmc_mix(*dst,im->px[at],a,13);
   }
  }return;
 }
 /* Hoist integer division out of the pixel loop on ARM9. */
 int map[256];for(int xx=begin;xx<end;xx++)map[xx]=sx+xx*sw/w;
 for(int yy=0;yy<h;yy++){
  int dy=y+yy,ty=sy+yy*sh/h;if(dy<0||dy>=192||ty<0||ty>=im->ph)continue;
  for(int xx=begin;xx<end;xx++){
   int tx=map[xx];if(tx<0||tx>=im->pw)continue;
   unsigned at=ty*im->pw+tx,a=im->mask?im->mask[at]:255;
   if(a)framebuffer[dy*256+x+xx]=a==255?im->px[at]:nmc_mix(framebuffer[dy*256+x+xx],im->px[at],a,13);
  }
 }
}
static void mg_sprite(int row,bool on,int x,int y,int w,int h){
 mg_blit(music_gallery->controls,on?80:0,row*24,80,24,x,y,w,h);
}
static bool mg_flag(cpymo_engine* e,const char* s){const cpymo_val* p=cpymo_vars_access(&e->vars,cpymo_str_pure(s));return p&&*p>0;}
static void mg_refresh_title(cpymo_engine* e){
 MusicGallery* g=music_gallery;if(g->title_index==g->cursor)return;
 if(g->title){cpymo_backend_image_free(g->title);g->title=NULL;}
 g->title_index=g->cursor;if(g->cursor<0)return;
 char name[32];snprintf(name,sizeof name,"mg321_t%02d",g->cursor+1);g->title=mg_image(e,name);
}
static void mg_stats(cpymo_engine* e){
 MusicGallery* g=music_gallery;unsigned n=0;for(unsigned i=0;i<55;i++)n+=g->track[i].unlocked;
 mahoyo_music_state[1]=1;mahoyo_music_state[2]=g->cursor+1;mahoyo_music_state[3]=g->page+1;
 mahoyo_music_state[4]=g->playing+1;mahoyo_music_state[5]=nds_bgm_paused(e);mahoyo_music_state[6]=g->mode;
 mahoyo_music_state[7]=n;mahoyo_music_state[8]=nds_bgm_cursor(e);mahoyo_music_state[9]=g->playing>=0?g->track[g->playing].samples:0;mahoyo_music_state[10]=g->vol;
}
static int mg_first(int page){MusicGallery* g=music_gallery;for(int i=page*28;i<(page+1)*28&&i<55;i++)if(g->track[i].unlocked)return i;return -1;}
static void mg_page(cpymo_engine* e,int page){MusicGallery* g=music_gallery;g->page=page&1;g->cursor=mg_first(g->page);mg_refresh_title(e);nds_mahoyo_menu_sound(e,0);cpymo_engine_request_redraw(e);}
static int mg_next(int start,int delta){MusicGallery* g=music_gallery;for(int i=0;i<55;i++){start=(start+delta+55)%55;if(g->track[start].unlocked)return start;}return -1;}
static int mg_random(void){
 MusicGallery* g=music_gallery;int n=0,first=-1;for(int i=0;i<55;i++)if(g->track[i].unlocked){if(first<0)first=i;if(!(g->random_seen[i/32]&(1u<<(i%32))))n++;}
 if(!n){g->random_seen[0]=g->random_seen[1]=0;for(int i=0;i<55;i++)n+=g->track[i].unlocked;}
 if(!n)return -1;g->rng=g->rng*1664525u+1013904223u;unsigned r=g->rng%(unsigned)n;
 for(int i=0;i<55;i++)if(g->track[i].unlocked&&!(g->random_seen[i/32]&(1u<<(i%32)))){if(!r--){g->random_seen[i/32]|=1u<<(i%32);return i;}}
 return first;
}
static error_t mg_play(cpymo_engine* e,int i){
 MusicGallery* g=music_gallery;if(i<0||i>=55||!g->track[i].unlocked)return CPYMO_ERR_SUCC;
 error_t err=cpymo_audio_bgm_play(e,cpymo_str_pure(g->track[i].file),g->mode==0);if(err){mahoyo_music_state[11]=(unsigned)err;return err;}
 g->playing=g->cursor=i;g->page=i/28;g->random_seen[i/32]|=1u<<(i%32);mg_refresh_title(e);cpymo_engine_request_redraw(e);mahoyo_music_state[12]++;return CPYMO_ERR_SUCC;
}
static void mg_mode(cpymo_engine* e,int mode){MusicGallery* g=music_gallery;g->mode=mode%3;nds_bgm_loop(e,g->mode==0);cpymo_vars_set(&e->vars,cpymo_str_pure("S_MG321_MODE"),g->mode);nds_mahoyo_menu_sound(e,1);cpymo_engine_request_redraw(e);}
static void mg_volume(cpymo_engine* e,unsigned volume){MusicGallery* g=music_gallery;g->vol=volume>100?100:volume;cpymo_audio_set_channel_volume(0,&e->audio,g->vol/100.f);cpymo_engine_request_redraw(e);}
static error_t mg_action(cpymo_engine* e,int action){
 MusicGallery* g=music_gallery;error_t err=CPYMO_ERR_SUCC;
 if(action==0){if(g->playing>=0){nds_bgm_pause(e,!nds_bgm_paused(e));}else err=mg_play(e,g->cursor);}
 else if(action==1){cpymo_audio_bgm_stop(e);g->playing=-1;}
 else if(action==2||action==3){int from=g->playing>=0?g->playing:g->cursor;err=mg_play(e,mg_next(from,action==2?-1:1));}
 nds_mahoyo_menu_sound(e,1);cpymo_engine_request_redraw(e);return err;
}
static void mg_deleter(cpymo_engine* e,void* data){
 MusicGallery* g=data;if(g->playing>=0||!nds_mahoyo_menu_music_owned())cpymo_audio_bgm_stop(e);cpymo_audio_set_channel_volume(0,&e->audio,g->saved_volume);
 if(g->bg)cpymo_backend_image_free(g->bg);if(g->buttons)cpymo_backend_image_free(g->buttons);if(g->controls)cpymo_backend_image_free(g->controls);if(g->title)cpymo_backend_image_free(g->title);
 music_gallery=NULL;mahoyo_music_state[1]=0;nds_aux_refresh();
}
static void mg_upper(const cpymo_engine* e,const void* data){
 (void)e;const MusicGallery* g=data;if(!g->ready)return;
 mg_blit(g->bg,0,0,256,192,0,0,256,192);
 for(int n=0;n<28;n++){
  int i=g->page*28+n;if(i>=55||!g->track[i].unlocked)continue;
  int x=18+(n%4)*56,y=33+(n/4)*16;
  int st=i==g->cursor?1:i==g->playing?2:0;mg_blit(g->buttons,st*52,i*13,52,13,x,y,52,13);
  if(i==g->cursor){u16 color=RGB15(9,28,30);launcher_rect(x-1,y-1,54,1,color);launcher_rect(x-1,y+13,54,1,color);launcher_rect(x-1,y,1,13,color);launcher_rect(x+52,y,1,13,color);}
 }
 char s[64];unsigned count=0;for(int i=0;i<55;i++)count+=g->track[i].unlocked;
 snprintf(s,sizeof s,"%02u / 55  已解锁",count);launcher_text(s,17,153,RGB15(22,29,30),245);
 launcher_text("十字键选曲  A播放",17,174,RGB15(25,29,30),173);
 mg_sprite(7,g->page==0,179,171,32,16);mg_sprite(8,g->page==1,218,171,32,16);
 if(!count)launcher_text("随剧情播放解锁曲目",39,80,RGB15(21,27,29),246);
 nds_audio_update();
}
static void nds_music_gallery_draw_lower(void){
 MusicGallery* g=music_gallery;if(!g||!g->ready)return;
 memset(framebuffer,0,sizeof framebuffer);
 mg_blit(g->bg,0,0,256,192,0,0,256,192);
 char s[96];snprintf(s,sizeof s,"L/R翻页  B返回");launcher_text(s,132,5,RGB15(22,28,30),252);
 if(g->title)mg_blit(g->title,0,0,240,42,8,29,240,42);
 else launcher_text("阅读剧情后解锁音乐",20,40,RGB15(23,29,31),247);
 unsigned total=g->playing>=0?g->track[g->playing].samples:0,pos=nds_bgm_cursor(&engine);
 if(total&&pos>=total)pos%=total;unsigned sec=pos/22050,end=total/22050;
 snprintf(s,sizeof s,"%02u:%02u / %02u:%02u",sec/60,sec%60,end/60,end%60);launcher_text(s,10,85,RGB15(27,31,31),248);
 snprintf(s,sizeof s,"%s %02d",g->playing<0?"停止":nds_bgm_paused(&engine)?"暂停":"播放",g->playing+1);launcher_text(s,176,85,RGB15(18,29,30),250);
 launcher_rect(10,104,234,5,RGB15(4,9,12));if(total)launcher_rect(10,104,(unsigned long long)234*pos/total,5,RGB15(5,27,28));
 mg_sprite(g->playing>=0&&!nds_bgm_paused(&engine)?11:0,false,8,122,62,20);
 mg_sprite(1,g->playing<0,74,122,48,20);mg_sprite(2,false,128,122,50,20);mg_sprite(3,false,184,122,50,20);
 mg_sprite(4,g->mode==0,8,148,45,18);mg_sprite(5,g->mode==1,62,148,45,18);mg_sprite(6,g->mode==2,116,148,45,18);
 const char* modes[3]={"单曲循环","顺序循环","随机播放"};launcher_text(modes[g->mode],174,152,RGB15(22,30,31),253);
 launcher_text("VOL",8,176,RGB15(23,29,30),42);
 for(int i=0;i<10;i++)mg_sprite(9,g->vol>(unsigned)i*10,43+i*14,174,13,14);
 mg_sprite(10,false,207,173,42,18);
 nds_audio_update();
}
static error_t mg_update(cpymo_engine* e,void* data,float dt){
 MusicGallery* g=data;unsigned down=keysDown();
 if(down&KEY_B){nds_mahoyo_menu_sound(e,2);cpymo_ui_exit(e);return CPYMO_ERR_SUCC;}
 if(down&KEY_L)mg_page(e,g->page^1);else if(down&KEY_R)mg_page(e,g->page^1);
 int delta=down&KEY_LEFT?-1:down&KEY_RIGHT?1:down&KEY_UP?-4:down&KEY_DOWN?4:0;
 if(delta){int cur=g->cursor<0?g->page*28:g->cursor;int base=g->page*28;
  for(int n=0;n<28;n++){cur=base+(cur-base+delta+28)%28;if(cur<55&&g->track[cur].unlocked){g->cursor=cur;break;}}
  mg_refresh_title(e);nds_mahoyo_menu_sound(e,0);cpymo_engine_request_redraw(e);
 }
 error_t err=CPYMO_ERR_SUCC;
 if(down&KEY_A){if(g->cursor>=0)err=mg_play(e,g->cursor);nds_mahoyo_menu_sound(e,1);}
 else if(down&KEY_X)err=mg_action(e,0);
 else if(down&KEY_Y)err=mg_action(e,1);
 if(down&KEY_SELECT)mg_mode(e,(g->mode+1)%3);
 if(nds_touch_blocked)g->touching=false;
 if(!nds_touch_blocked&&(keysHeld()&KEY_TOUCH)){touchPosition p;touchRead(&p);if(p.px>0&&p.py>0){g->touch_x=p.px;g->touch_y=p.py;g->touching=true;}}
 if((keysUp()&KEY_TOUCH)&&g->touching){g->touching=false;int x=g->touch_x,y=g->touch_y;
  if(y>=99&&y<=114&&x>=10&&x<244&&g->playing>=0){unsigned target=(unsigned long long)(x-10)*g->track[g->playing].samples/234;bool ok=nds_bgm_seek(e,target);if(!ok)mahoyo_music_state[11]=0xffff0001;else mahoyo_music_state[13]++;cpymo_engine_request_redraw(e);}
  else if(y>=120&&y<144){if(x<72)err=mg_action(e,0);else if(x<125)err=mg_action(e,1);else if(x<181)err=mg_action(e,2);else err=mg_action(e,3);}
  else if(y>=146&&y<168&&x<165)mg_mode(e,x<57?0:x<111?1:2);
  else if(y>=171&&x<40){mg_volume(e,0);nds_mahoyo_menu_sound(e,0);}
  else if(y>=171&&x>=40&&x<190){mg_volume(e,((x-40)/14+1)*10);nds_mahoyo_menu_sound(e,0);}
  else if(y>=169&&x>=201){nds_mahoyo_menu_sound(e,2);cpymo_ui_exit(e);return CPYMO_ERR_SUCC;}
 }
 if(err)return err;
 if(g->playing>=0&&!cpymo_audio_channel_is_playing(0,&e->audio)){
  int next=g->mode==2?mg_random():mg_next(g->playing,1);mahoyo_music_state[14]++;err=mg_play(e,next);if(err)return err;
 }
 g->tick+=dt;if(g->tick>=.25f){g->tick=0;cpymo_engine_request_redraw(e);}
 mg_stats(e);return CPYMO_ERR_SUCC;
}
error_t nds_music_gallery_enter(cpymo_engine* e){
 if(music_gallery)return CPYMO_ERR_SUCC;MusicGallery* g=NULL;
 error_t err=cpymo_ui_enter((void**)&g,e,sizeof *g,mg_update,mg_upper,mg_deleter);if(err)return err;
 memset(g,0,sizeof *g);music_gallery=g;g->cursor=g->playing=g->title_index=-1;g->saved_volume=cpymo_audio_get_channel_volume(0,&e->audio);g->vol=(unsigned)(g->saved_volume*100+.5f);g->rng=(unsigned)tickGetCount();
 char path[512],line[2048],clear[96];snprintf(path,sizeof path,"%s/nds-cache/ui/music321.txt",e->assetloader.gamedir);FILE* f=fopen(path,"rb");
 if(!f){err=CPYMO_ERR_CAN_NOT_OPEN_FILE;goto failed;}
 if(!fgets(line,sizeof line,f)||strcmp(line,"MGM1\n")||!fgets(clear,sizeof clear,f)){fclose(f);err=CPYMO_ERR_BAD_FILE_FORMAT;goto failed;}clear[strcspn(clear,"\r\n")]=0;bool cleared=mg_flag(e,clear);
 for(int i=0;i<55;i++){
  if(!fgets(line,sizeof line,f)){fclose(f);err=CPYMO_ERR_BAD_FILE_FORMAT;goto failed;}
  char *file=line,*count=strchr(file,'\t');if(!count){fclose(f);err=CPYMO_ERR_BAD_FILE_FORMAT;goto failed;}*count++=0;char* flags=strchr(count,'\t');if(!flags||strlen(file)>=32){fclose(f);err=CPYMO_ERR_BAD_FILE_FORMAT;goto failed;}*flags++=0;flags[strcspn(flags,"\r\n")]=0;
  snprintf(g->track[i].file,32,"%s",file);g->track[i].samples=strtoul(count,NULL,10);if(!g->track[i].samples){fclose(f);err=CPYMO_ERR_BAD_FILE_FORMAT;goto failed;}
  char played[80];snprintf(played,sizeof played,"S_BGM_%s",file);bool unlocked=cleared||mg_flag(e,played);
  for(char* flag=strtok(flags,",");flag&&!unlocked;flag=strtok(NULL,","))if(mg_flag(e,flag))unlocked=true;
  g->track[i].unlocked=unlocked;if(unlocked)cpymo_vars_set(&e->vars,cpymo_str_pure(played),1);
 }
 fclose(f);g->mode=cpymo_vars_get(&e->vars,cpymo_str_pure("S_MG321_MODE"));if(g->mode<0||g->mode>2)g->mode=0;
 g->bg=mg_image(e,"mg321_bg");g->buttons=mg_image(e,"mg321_tracks");g->controls=mg_image(e,"mg321_controls");
 if(!g->bg||!g->buttons||!g->controls){err=CPYMO_ERR_CAN_NOT_OPEN_FILE;goto failed;}
 if(!nds_mahoyo_menu_music_owned())cpymo_audio_bgm_stop(e);cpymo_audio_vo_stop(e);g->cursor=mg_first(0);mg_refresh_title(e);g->ready=true;mg_stats(e);cpymo_engine_request_redraw(e);return CPYMO_ERR_SUCC;
failed:cpymo_ui_exit(e);return err;
}
#endif
