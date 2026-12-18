extern void nds_story_gain_set(unsigned,unsigned);
/* Title BGM ownership and fixed ED cards. AGPL-3.0-or-later. */
static bool mahoyo_menu_armed;
volatile unsigned mahoyo_media_state[12]={0x4d443334};
bool nds_mahoyo_menu_music_owned(void){return mahoyo_menu_armed;}
error_t nds_mahoyo_titlemusic(cpymo_engine* e){
 if(!mahoyo_menu_armed||!cpymo_audio_channel_is_playing(0,&e->audio)){
  error_t err=cpymo_audio_bgm_play(e,cpymo_str_pure("m01s"),true);if(err)return err;
  cpymo_vars_set(&e->vars,cpymo_str_pure("NMS_BG_SEQ"),-1);cpymo_vars_set(&e->vars,cpymo_str_pure("NMS_BG_STOP"),0);nds_story_gain_set(0,256);mahoyo_media_state[2]++;
 }mahoyo_menu_armed=true;mahoyo_media_state[1]=1;return 0;
}
void nds_mahoyo_menustop(cpymo_engine* e){if(mahoyo_menu_armed)cpymo_audio_bgm_stop(e);mahoyo_menu_armed=false;mahoyo_media_state[1]=0;}
static void nds_mahoyo_music_policy(cpymo_engine* e){
 if(!mahoyo_menu_armed)return;if(cpymo_vars_get(&e->vars,cpymo_str_pure("NMS_UI_MODE"))!=1){mahoyo_menu_armed=false;mahoyo_media_state[1]=0;return;}
 if(!music_gallery&&!cpymo_audio_channel_is_playing(0,&e->audio)){error_t err=nds_mahoyo_titlemusic(e);if(err)mahoyo_media_state[3]=(unsigned)err;}
}
typedef struct {unsigned begin,end;char card[32];} Ed34Cue;
static struct {Ed34Cue cue[8];unsigned count;int active;Image* image;} ed34;
void nds_mahoyo_ed_close(void){if(ed34.image)cpymo_backend_image_free(ed34.image);memset(&ed34,0,sizeof ed34);ed34.active=-1;mahoyo_media_state[4]=0;}
void nds_mahoyo_ed_open(cpymo_engine* e,cpymo_str name){
 nds_mahoyo_ed_close();char path[512],line[128];nds_cache_path(path,sizeof path,e->assetloader.gamedir,"system1",name,".nec");FILE* f=fopen(path,"rb");if(!f)return;
 bool ok=fgets(line,sizeof line,f)&&!strcmp(line,"NEC1\n");while(ok&&fgets(line,sizeof line,f)){if(ed34.count==8){ok=false;break;}Ed34Cue* c=ed34.cue+ed34.count;if(sscanf(line,"%u %u %31s",&c->begin,&c->end,c->card)!=3||c->begin>=c->end||(ed34.count&&c->begin<ed34.cue[ed34.count-1].end)){ok=false;break;}for(unsigned i=0;c->card[i];i++)if(!((c->card[i]>='a'&&c->card[i]<='z')||(c->card[i]>='0'&&c->card[i]<='9')||c->card[i]=='_'))ok=false;ed34.count++;}fclose(f);if(!ok)nds_mahoyo_ed_close();mahoyo_media_state[4]=ed34.count;
}
void nds_mahoyo_ed_tick(cpymo_engine* e,unsigned ms){if(!ed34.count)return;int next=-1;for(unsigned i=0;i<ed34.count;i++)if(ms>=ed34.cue[i].begin&&ms<ed34.cue[i].end){next=i;break;}mahoyo_media_state[5]=ms;if(next==ed34.active)return;ed34.active=next;cg34_free(&ed34.image);if(next>=0)ed34.image=mg_image(e,ed34.cue[next].card);mahoyo_media_state[6]=next+1;cpymo_engine_request_redraw(e);}
static void nds_mahoyo_ed_present(cpymo_engine* e){if(!ed34.count||cpymo_ui_enabled(e)||!launcher_sub||cpymo_vars_get(&e->vars,cpymo_str_pure("NMS_UI_MODE"))!=0)return;
 if(ed34.image){DC_FlushRange(ed34.image->px,98304);dmaCopy(ed34.image->px,launcher_sub,98304);}else dmaFillHalfWords(RGB15(1,2,4)|BIT(15),launcher_sub,98304);
}
