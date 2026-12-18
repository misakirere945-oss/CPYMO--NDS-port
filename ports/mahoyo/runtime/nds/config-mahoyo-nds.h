/* Mahoyo original-style settings, native dual LCD adaptation.
 * AGPL-3.0-or-later. Original art belongs to its respective rights holders. */
#ifndef MAHOYO_CONFIG_NDS_H
#define MAHOYO_CONFIG_NDS_H
#include "cpymo_save_global.h"
extern void nds_menu_volume_set(cpymo_engine*,bool,unsigned);
typedef struct {
 Image *bg,*title,*tabs,*footer;
 unsigned page,selection;bool ready,parent,language_changed,confirm,touching,dragging;
 int touch_x,touch_y;float preview_tick;unsigned preview_chars;int error;bool ignore_touch;
} MahoyoConfig;
static MahoyoConfig* mahoyo_config;
static bool mahoyo_config_enabled,mahoyo_config_parent_refresh;
static unsigned mahoyo_auto_ms=2000,mahoyo_menu_percent=100;
/* magic, active, page, row, speed, font, read-only skip, gray, transitions,
   language, bgm, se, voice, menu, auto ms, saves, errors, error, parent,
   current alpha/1000, ready, auto mode, reserved, reserved. */
volatile unsigned mahoyo_config_state[24]={0x43474d31};
static bool nds_mahoyo_config_is_active(void){return mahoyo_config!=NULL;}
float nds_mahoyo_auto_delay(void){return mahoyo_config_enabled?mahoyo_auto_ms/1000.f:2.f;}
static void cfg_stats(cpymo_engine* e){
 mahoyo_config_state[1]=mahoyo_config!=NULL;
 if(mahoyo_config){mahoyo_config_state[2]=mahoyo_config->page;mahoyo_config_state[3]=mahoyo_config->selection;mahoyo_config_state[18]=mahoyo_config->parent;mahoyo_config_state[20]=mahoyo_config->ready;}
 mahoyo_config_state[4]=e->gameconfig.textspeed;mahoyo_config_state[5]=nds_font_choice_get();mahoyo_config_state[6]=e->config_skip_already_read_only;
 mahoyo_config_state[7]=nds_read_gray_get();mahoyo_config_state[8]=nds_chara_effects_get();mahoyo_config_state[9]=nds_language_choice_get();
 for(unsigned i=0;i<3;i++)mahoyo_config_state[10+i]=(unsigned)(cpymo_audio_get_channel_volume(i,&e->audio)*100+.5f);
 mahoyo_config_state[13]=mahoyo_menu_percent;mahoyo_config_state[14]=mahoyo_auto_ms;mahoyo_config_state[19]=(unsigned)(e->say.textbox.alpha*1000+.5f);mahoyo_config_state[21]=e->say.auto_mode;
}
static void nds_mahoyo_config_load(cpymo_engine* e){
 mahoyo_config_enabled=false;mahoyo_config_parent_refresh=false;mahoyo_auto_ms=2000;mahoyo_menu_percent=100;
 char p[512],s[80]={0};snprintf(p,sizeof p,"%s/nds-cache/ui/config322.txt",e->assetloader.gamedir);FILE* f=fopen(p,"rb");if(f){size_t n=fread(s,1,sizeof s-1,f);fclose(f);mahoyo_config_enabled=n==5&&!memcmp(s,"CGM1\n",5);}
 if(mahoyo_config_enabled){snprintf(p,sizeof p,"%s/save/mahoyo-config.cfg",e->assetloader.gamedir);f=fopen(p,"rb");if(f){unsigned ms,menu;int end=0;if(fgets(s,sizeof s,f)&&sscanf(s,"MCF1 %u %u %n",&ms,&menu,&end)==2&&end>0&&!s[end]&&fgetc(f)==EOF&&ms>=500&&ms<=10000&&!(ms%500)&&menu<=100) {mahoyo_auto_ms=ms;mahoyo_menu_percent=menu;}fclose(f);}}
 nds_menu_volume_set(e,mahoyo_config_enabled,mahoyo_menu_percent);cfg_stats(e);
}
static void cfg_sound(cpymo_engine* e,unsigned event){
 int old=cpymo_vars_get(&e->vars,cpymo_str_pure("NMS_UI_MODE"));cpymo_vars_set(&e->vars,cpymo_str_pure("NMS_UI_MODE"),1);nds_mahoyo_menu_sound(e,event);cpymo_vars_set(&e->vars,cpymo_str_pure("NMS_UI_MODE"),old);
}
static bool cfg_save(cpymo_engine* e){
 error_t err=cpymo_save_config_save(e);char p[512];snprintf(p,sizeof p,"%s/save/mahoyo-config.cfg",e->assetloader.gamedir);
 FILE* f=nds_save_ensure_directory(e->assetloader.gamedir)?fopen(p,"wb"):NULL;bool ok=false;
 if(f){ok=fprintf(f,"MCF1 %u %u\n",mahoyo_auto_ms,mahoyo_menu_percent)>0;if(fclose(f))ok=false;}
 if(!ok&&!err)err=CPYMO_ERR_CAN_NOT_OPEN_FILE;
 if(mahoyo_config&&mahoyo_config->error&&!err)err=mahoyo_config->error;
 if(mahoyo_config)mahoyo_config->error=err;mahoyo_config_state[17]=(unsigned)err;
 if(err)mahoyo_config_state[16]++;else mahoyo_config_state[15]++;
 cfg_stats(e);cpymo_engine_request_redraw(e);return !err;
}
static unsigned cfg_rows(unsigned page){const unsigned n[4]={2,5,4,0};return n[page&3];}
static const char* cfg_label(unsigned p,unsigned row){
 static const char* labels[3][5]={{"界面语言","立绘过渡"},{"文字速度","自动翻页等待","正文字号","快进范围","已读文字"},{"背景音乐","剧情音效","系统音效","语音音量"}};
 return p<3&&row<cfg_rows(p)?labels[p][row]:"";
}
static int cfg_value(cpymo_engine* e,unsigned p,unsigned r){
 if(p==0)return r==0?nds_language_choice_get():nds_chara_effects_get();
 if(p==1){switch(r){case 0:return e->gameconfig.textspeed;case 1:return (int)mahoyo_auto_ms/500-1;case 2:return nds_font_choice_get();case 3:return e->config_skip_already_read_only;default:return nds_read_gray_get();}}
 if(p==2)return r==2?mahoyo_menu_percent/10:(int)(cpymo_audio_get_channel_volume(r==3?2:r,&e->audio)*10+.5f);
 return 0;
}
static int cfg_max(unsigned p,unsigned r){if(p==0)return r?1:4;if(p==1)return r==0?5:r==1?19:1;return 10;}
static void cfg_set(cpymo_engine* e,unsigned p,unsigned r,int v){
 if(p>=3||r>=cfg_rows(p))return;if(v<0)v=0;if(v>cfg_max(p,r))v=cfg_max(p,r);mahoyo_config->error=0;
 if(p==0){if(!r){mahoyo_config->error=nds_language_choice_set(v)?0:CPYMO_ERR_CAN_NOT_OPEN_FILE;}else{unsigned failures=chara_effect_state[4];nds_chara_effects_set(v);if(chara_effect_state[4]!=failures)mahoyo_config->error=CPYMO_ERR_CAN_NOT_OPEN_FILE;}}
 else if(p==1){switch(r){case 0:e->gameconfig.textspeed=v;mahoyo_config->preview_tick=0;mahoyo_config->preview_chars=0;break;case 1:mahoyo_auto_ms=(v+1)*500;e->say.auto_mode_timer=-1;break;case 2:nds_font_choice_set(v);if(font_state[4])mahoyo_config->error=CPYMO_ERR_CAN_NOT_OPEN_FILE;break;case 3:e->config_skip_already_read_only=v;break;case 4:{unsigned failures=ui_preferences_state[6];nds_read_gray_set(v);if(failures!=ui_preferences_state[6])mahoyo_config->error=CPYMO_ERR_CAN_NOT_OPEN_FILE;break;}}}
 else if(r==2){mahoyo_menu_percent=v*10;nds_menu_volume_set(e,true,mahoyo_menu_percent);}else cpymo_audio_set_channel_volume(r==3?2:r,&e->audio,v/10.f);
 cfg_stats(e);cpymo_engine_request_redraw(e);
}
static void cfg_value_text(cpymo_engine* e,unsigned p,unsigned r,char s[64]){
 int v=cfg_value(e,p,r);
 if(p==0)snprintf(s,64,"%s",r?(v?"开启":"关闭"):nds_language_choice_name(v));
 else if(p==1){if(!r)snprintf(s,64,v==5?"立即显示":"%d / 5",v);else if(r==1)snprintf(s,64,"%u.%u 秒",mahoyo_auto_ms/1000,(mahoyo_auto_ms%1000)/100);else if(r==2)snprintf(s,64,"%d px",v?16:12);else if(r==3)snprintf(s,64,"%s",v?"仅限已读":"全部文本");else snprintf(s,64,"%s",v?"灰色显示":"正常显示");}
 else snprintf(s,64,"%d%%",v*10);
}
static void cfg_border(int x,int y,int w,int h,bool selected){
 u16 c=selected?RGB15(16,28,29):RGB15(10,15,18);launcher_rect(x,y,w,1,c);launcher_rect(x,y+h-1,w,1,c);launcher_rect(x,y,1,h,c);launcher_rect(x+w-1,y,1,h,c);
}
static void cfg_base(void){MahoyoConfig* c=mahoyo_config;for(unsigned i=0;i<256*192;i++)framebuffer[i]=RGB15(2,5,7);mg_blit(c->bg,0,0,256,192,0,0,256,192);}
static const char* cfg_help(unsigned p,unsigned r,unsigned line){
 static const char* help[3][5][3]={
 {{"改变引擎菜单的显示语言。","不改变游戏正文的语言。","此设置对本体内其他游戏生效。"},{"控制立绘淡入、移动等过渡。","关闭可减轻部分演出负担。","预合成动画与OP仍正常播放。"}},
 {{"调整正文逐字显示的速度。","5档立即显示整页文字。","上方文字可预览显示速度。"},{"自动阅读完成文字后等待。","范围：0.5至10秒。","语音播放时仍会等待语音。"},{"切换12px或16px点阵字体。","应用于后续正文与重启后。","上方预览使用相同点阵字库。"},{"R键快进的阅读限制。","仅限已读：未读处停止快进。","全部文本：未读也允许快进。"},{"已经读过的正文使用灰色。","可随时切换回正常颜色。","重读正文时也会继续生效。"}},
 {{"实时调整背景音乐音量。","0%为静音，100%为原音量。","不会更改正在播放的曲目。"},{"调整剧情中的环境音和音效。","所有剧情音效通道一起调节。","菜单选择音不受此项影响。"},{"独立调整菜单移动、确认音。","左右调整时可直接试听。","0%关闭菜单音，保留剧情音。"},{"调整语音通道的播放音量。","有对应语音素材时生效。","不会添加原包没有的语音。"}}};
 return p<3&&r<cfg_rows(p)&&line<3?help[p][r][line]:"";
}
static void cfg_upper(const cpymo_engine* e,const void* data){
 MahoyoConfig* c=(MahoyoConfig*)data;if(!c->ready)return;cfg_base();mg_blit(c->title,0,0,c->title->pw,c->title->ph,8,4,c->title->pw,c->title->ph);
 launcher_text("游戏的各种设定",119,12,RGB15(24,29,30),251);
 for(int i=0;i<4;i++)mg_blit(c->tabs,i*64,i==(int)c->page?24:0,64,24,i*64,36,64,24);
 const char* heads[4]={"系统设定","文本设定","声音 / 演出设定","NDS 快捷键"};launcher_text(heads[c->page],12,67,RGB15(26,31,31),248);launcher_rect(10,83,236,1,RGB15(10,17,19));
 if(c->page==1){cfg_border(8,91,240,63,false);unsigned mode=nds_font_choice_get()+1;int h=mode==2?20:17;const char* sample[]={"魔法使之夜","从这里开始，继续阅读。"};
  for(int i=0;i<2;i++){char s[128];snprintf(s,sizeof s,"%s",sample[i]);unsigned keep=c->preview_chars>i*6?c->preview_chars-i*6:0;char* q=s;for(unsigned j=0;*q&&j<keep;j++){q++;while((*q&0xc0)==0x80)q++;}*q=0;launcher_text_mode(s,17,99+i*h,RGB15(28,31,31),241,mode);}
  unsigned r=c->selection<5?c->selection:0;launcher_text(cfg_help(1,r,0),9,164,RGB15(22,28,29),251);
 }else if(c->page==3){const char* lines[]={"A / 下 / 轻触：继续正文","上：历史对话    X：菜单","B：按住隐藏文字  R：快进","START：快速保存到存档1","SELECT：快速读取存档1"};for(int i=0;i<5;i++)launcher_text(lines[i],13,92+i*18,RGB15(24,29,30),248);
 }else{unsigned r=c->selection<cfg_rows(c->page)?c->selection:0;for(int i=0;i<3;i++)launcher_text(cfg_help(c->page,r,i),13,96+i*20,RGB15(24,29,30),248);launcher_text("上屏画面 / 下屏正文固定显示",13,165,RGB15(17,24,25),249);}
 nds_audio_update();
}
static void nds_mahoyo_config_draw_lower(void){
 overlay_diag[6]++;
 MahoyoConfig* c=mahoyo_config;if(!c||!c->ready)return;cfg_base();
 for(int i=0;i<4;i++)mg_blit(c->tabs,i*64,i==(int)c->page?24:0,64,24,i*64,0,64,24);
 unsigned n=cfg_rows(c->page);int pitch=c->page==2?33:25;char s[64];
 for(unsigned i=0;i<n;i++){int y=30+i*pitch;bool sel=c->selection==i;cfg_border(5,y,246,pitch-2,sel);if(sel)launcher_rect(6,y+1,2,pitch-4,RGB15(15,28,29));
  launcher_text(cfg_label(c->page,i),12,y+3,sel?RGB15(27,31,31):RGB15(21,27,28),129);cfg_value_text(&engine,c->page,i,s);launcher_text(s,134,y+3,RGB15(23,30,30),246);
  if(c->page==2){launcher_rect(24,y+22,207,2,RGB15(8,13,16));for(int j=0;j<=10;j++)launcher_rect(24+j*20,y+20,1,5,RGB15(13,19,20));int v=cfg_value(&engine,2,i);launcher_rect(23+v*20,y+18,5,8,sel?RGB15(24,31,31):RGB15(17,24,25));}
 }
 if(c->page==0){launcher_text("已锁定双屏阅读模式",14,89,RGB15(22,28,29),246);launcher_text("字号、速度请到文本页调节",14,109,RGB15(20,27,28),247);launcher_text("设置修改后会自动保存",14,139,RGB15(20,27,28),246);}
 if(c->page==3){const char* lines[]={"L / R：切换设置分页","上 / 下：选择选项或按钮","左 / 右：调节选项数值","A：切换或确认选项","轻触：分页、选项、音量条","B：保存设置并返回"};for(int i=0;i<6;i++)launcher_text(lines[i],14,32+i*20,RGB15(24,29,30),247);}
 mg_blit(c->footer,0,0,256,26,0,166,256,26);if(c->selection==n)cfg_border(3,166,70,24,true);if(c->selection==n+1)cfg_border(147,166,106,24,true);
 launcher_text(c->error?"保存失败":"已保存",83,172,c->error?RGB15(31,12,10):RGB15(17,26,26),147);
 if(c->confirm){launcher_rect(12,58,232,89,RGB15(2,7,10));cfg_border(12,58,232,89,true);launcher_text("恢复所有设置的默认值？",24,72,RGB15(28,31,31),241);launcher_text("A：确认    B：取消",32,105,RGB15(24,30,30),240);}
 nds_audio_update();
}
static void cfg_deleter(cpymo_engine* e,void* data){
 MahoyoConfig* c=data;if(c->bg)cpymo_backend_image_free(c->bg);if(c->title)cpymo_backend_image_free(c->title);if(c->tabs)cpymo_backend_image_free(c->tabs);if(c->footer)cpymo_backend_image_free(c->footer);
 if(c->parent&&c->language_changed)mahoyo_config_parent_refresh=true;mahoyo_config=NULL;mahoyo_config_state[1]=0;nds_aux_refresh();
}
static void cfg_defaults(cpymo_engine* e){
 int failure=0;int values[3][5]={{0,1},{3,3,1,1,1},{10,10,10,10}};
 for(unsigned p=0;p<3;p++)for(unsigned r=0;r<cfg_rows(p);r++){cfg_set(e,p,r,values[p][r]);if(mahoyo_config->error)failure=mahoyo_config->error;}
 mahoyo_config->error=failure;cfg_save(e);
}
static bool cfg_exit(cpymo_engine* e){
 if(mahoyo_config->error){
  int failure=0;unsigned seq[][2]={{0,0},{0,1},{1,2},{1,4}};
  for(unsigned i=0;i<4;i++){unsigned p=seq[i][0],r=seq[i][1];cfg_set(e,p,r,cfg_value(e,p,r));if(mahoyo_config->error)failure=mahoyo_config->error;}
  mahoyo_config->error=failure;
 }
 if(!cfg_save(e))return false;cfg_sound(e,2);cpymo_ui_exit(e);return true;
}
static void cfg_activate(cpymo_engine* e){MahoyoConfig* c=mahoyo_config;unsigned n=cfg_rows(c->page);if(c->selection==n){cfg_exit(e);return;}if(c->selection==n+1){c->confirm=true;cpymo_engine_request_redraw(e);return;}int v=cfg_value(e,c->page,c->selection);cfg_set(e,c->page,c->selection,(v+1)%(cfg_max(c->page,c->selection)+1));cfg_sound(e,1);cfg_save(e);}
static error_t cfg_update(cpymo_engine* e,void* data,float dt){
 MahoyoConfig* c=data;unsigned down=keysDown();
 /* Exit on release: the core must snapshot a released cancel/OK before
    returning to narrative input, otherwise B can reopen X-menu or A can
    advance one extra line under the just-closed settings. */
 if(c->confirm){if(keysUp()&KEY_B){c->confirm=false;cfg_sound(e,2);cpymo_engine_request_redraw(e);}else if(keysUp()&KEY_A){c->confirm=false;cfg_defaults(e);cfg_sound(e,1);cpymo_engine_request_redraw(e);}return 0;}
 if(keysUp()&KEY_B){cfg_exit(e);return 0;}
 if(down&(KEY_L|KEY_R)){c->page=(c->page+(down&KEY_L?3:1))%4;c->selection=0;cfg_sound(e,0);cpymo_engine_request_redraw(e);}
 unsigned n=cfg_rows(c->page);if(down&(KEY_UP|KEY_DOWN)){c->selection=(c->selection+(down&KEY_UP?n+1:1))%(n+2);cfg_sound(e,0);cpymo_engine_request_redraw(e);}
 if((down&(KEY_LEFT|KEY_RIGHT))&&c->selection<n){cfg_set(e,c->page,c->selection,cfg_value(e,c->page,c->selection)+(down&KEY_LEFT?-1:1));cfg_sound(e,0);cfg_save(e);}
 if(keysUp()&KEY_A){cfg_activate(e);if(!mahoyo_config)return 0;}
 if(nds_touch_blocked){c->touching=false;c->dragging=false;}
 if(c->ignore_touch&&!(keysHeld()&KEY_TOUCH))c->ignore_touch=false;
 if(!nds_touch_blocked&&!c->ignore_touch&&(keysHeld()&KEY_TOUCH)){touchPosition p;touchRead(&p);if(p.px>0&&p.py>0){c->touch_x=p.px;c->touch_y=p.py;c->touching=true;
  if(c->page==2&&p.py>=30&&p.py<160){unsigned row=(p.py-30)/33;int local=(p.py-30)%33;if(row<4&&local>=15){c->selection=row;c->dragging=true;int v=(p.px-24+10)/20;if(v!=cfg_value(e,2,row))cfg_set(e,2,row,v);}}
 }}
 if((keysUp()&KEY_TOUCH)&&c->touching){c->touching=false;int x=c->touch_x,y=c->touch_y;
  if(c->dragging){c->dragging=false;cfg_save(e);cfg_sound(e,0);}
  else if(y<24){c->page=(unsigned)x/64;c->selection=0;cfg_sound(e,0);cpymo_engine_request_redraw(e);}
  else if(y>=166){if(x<75){cfg_exit(e);return 0;}if(x>=147){c->confirm=true;cpymo_engine_request_redraw(e);}}
  else if(c->page<3&&y>=30){unsigned row=(y-30)/(c->page==2?33:25);if(row<n){c->selection=row;int v=cfg_value(e,c->page,row);if(c->page!=2&&cfg_max(c->page,row)==1)v^=1;else v+=x<128?-1:1;cfg_set(e,c->page,row,v);cfg_sound(e,0);cfg_save(e);}}
 }
 c->preview_tick+=dt;if(c->preview_tick>=.06f){float speed[6]={10,13.33333f,20,40,80,100000};unsigned old=c->preview_chars;c->preview_chars=(unsigned)(c->preview_tick*speed[e->gameconfig.textspeed<6?e->gameconfig.textspeed:5]);if(c->preview_tick>6){c->preview_tick=0;c->preview_chars=0;}if(c->page==1&&(old<24||!c->preview_chars))cpymo_engine_request_redraw(e);}
 cfg_stats(e);return 0;
}
error_t nds_mahoyo_config_enter(cpymo_engine* e){
 if(!mahoyo_config_enabled)return CPYMO_ERR_UNSUPPORTED;if(mahoyo_config)return 0;
 bool parent=cpymo_ui_enabled(e);MahoyoConfig* c=NULL;error_t err=cpymo_ui_enter((void**)&c,e,sizeof *c,cfg_update,cfg_upper,cfg_deleter);if(err)return err;
 memset(c,0,sizeof *c);c->parent=parent;c->ignore_touch=!!(keysHeld()&KEY_TOUCH);mahoyo_config=c;c->bg=mg_image(e,"cfg322_bg");c->title=mg_image(e,"cfg322_title");c->tabs=mg_image(e,"cfg322_tabs");c->footer=mg_image(e,"cfg322_footer");
 if(!c->bg||!c->title||!c->tabs||!c->footer){cpymo_ui_exit(e);return CPYMO_ERR_CAN_NOT_OPEN_FILE;}
 c->ready=true;cfg_save(e);cfg_stats(e);cpymo_engine_request_redraw(e);return 0;
}
#endif
