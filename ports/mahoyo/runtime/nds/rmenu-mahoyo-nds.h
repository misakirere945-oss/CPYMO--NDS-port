/* Mahoyo original SYSTEM menu, native 256x192 touch layout.
 * AGPL-3.0-or-later. Menu art comes from the user-supplied original. */
#ifndef MAHOYO_RMENU_NDS_H
#define MAHOYO_RMENU_NDS_H
#include "cpymo_save_ui.h"
#include "cpymo_msgbox_ui.h"
#include "cpymo_backlog.h"
extern error_t cpymo_rmenu_restart_game(cpymo_engine*,void*,bool);
typedef struct {
 Image *bg,*items,*line,*cursor;u16* scene;
 unsigned selection,enabled_mask,last_minute;bool ready,touching,ignore_touch;
 int touch_x,touch_y;float clock_timer;
} MahoyoRmenu;
static MahoyoRmenu* mahoyo_rmenu;
static bool mahoyo_rmenu_enabled;
/* magic, open, front, selected index, enabled mask, enters, exits,
   last action, action count, error, scene captured, peak scene bytes,
   returns to title, library requests, canceled confirms, redraws */
volatile unsigned mahoyo_rmenu_state[16]={0x52474d31};
static bool nds_mahoyo_rmenu_is_open(void){return mahoyo_rmenu!=NULL;}
static bool nds_mahoyo_rmenu_is_active(void){return mahoyo_rmenu&&cpymo_ui_enabled(&engine)&&cpymo_ui_data_const(&engine)==mahoyo_rmenu;}
static void rm_stats(cpymo_engine* e){
 mahoyo_rmenu_state[1]=mahoyo_rmenu!=NULL;mahoyo_rmenu_state[2]=nds_mahoyo_rmenu_is_active();
 if(mahoyo_rmenu){mahoyo_rmenu_state[3]=mahoyo_rmenu->selection;mahoyo_rmenu_state[4]=mahoyo_rmenu->enabled_mask;mahoyo_rmenu_state[10]=mahoyo_rmenu->scene!=NULL;}
 (void)e;
}
static void nds_mahoyo_rmenu_load(cpymo_engine* e){
 mahoyo_rmenu_enabled=false;char path[512],marker[6]={0};snprintf(path,sizeof path,"%s/nds-cache/ui/rmenu323.txt",e->assetloader.gamedir);FILE* f=fopen(path,"rb");
 if(f){size_t n=fread(marker,1,6,f);fclose(f);mahoyo_rmenu_enabled=n==5&&!memcmp(marker,"RGM1\n",5);}
}
static Image* rm_image(cpymo_engine* e,const char* name){cpymo_backend_image im=NULL;int w,h;error_t err=cached_image(&im,&w,&h,cpymo_str_pure(name),&e->assetloader,"system1");if(err){mahoyo_rmenu_state[9]=(unsigned)err;return NULL;}return (Image*)im;}
static void rm_delete(cpymo_engine* e,void* data){
 MahoyoRmenu* m=data;
 if(m->bg)cpymo_backend_image_free(m->bg);
 if(m->items)cpymo_backend_image_free(m->items);
 if(m->line)cpymo_backend_image_free(m->line);
 if(m->cursor)cpymo_backend_image_free(m->cursor);
 free(m->scene);mahoyo_rmenu=NULL;mahoyo_rmenu_state[1]=mahoyo_rmenu_state[2]=0;mahoyo_rmenu_state[6]++;nds_aux_refresh();(void)e;
}
static void rm_upper(const cpymo_engine* e,const void* data){
 const MahoyoRmenu* m=data;if(!m->ready)return;
 /* Exact previously presented upper LCD, including CG, characters and effects. */
 if(m->scene)memcpy(framebuffer,m->scene,sizeof framebuffer);
 (void)e;rm_stats(&engine);
}
static void nds_mahoyo_rmenu_draw_lower(void){
 MahoyoRmenu* m=mahoyo_rmenu;if(!m||!m->ready)return;
 for(unsigned i=0;i<256*192;i++)framebuffer[i]=RGB15(1,3,4);
 mg_blit(m->bg,0,0,256,192,0,0,256,192);
 for(unsigned i=0;i<10;i++){
  int x=12+(i/5)*126,y=37+(i%5)*27;bool enabled=(m->enabled_mask>>i)&1u;unsigned state=!enabled?2:i==m->selection?1:0;
  mg_blit(m->items,state*104,i*24,104,24,x,y,104,24);
  if(i==m->selection){mg_blit(m->line,0,0,104,2,x,y+25,104,2);mg_blit(m->cursor,0,0,m->cursor->pw,m->cursor->ph,x-6,y+3,m->cursor->pw,m->cursor->ph);}
 }
 nds_clock_sample();const NdsClockLayout layout=nds_clock_layout();nds_clock_draw(framebuffer,&layout,13,17,RGB15(17,22,24));
 mahoyo_rmenu_state[15]++;nds_audio_update();
}
static error_t rm_title_confirm(cpymo_engine* e,void* data,bool confirmed){
 (void)data;if(!confirmed){mahoyo_rmenu_state[14]++;return 0;}
 /* Messagebox has exited; the retained SYSTEM parent is now safe to close. */
 if(nds_mahoyo_rmenu_is_active())cpymo_ui_exit(e);
 error_t err=cpymo_rmenu_restart_game(e,NULL,true);if(err)return err;
 /* Return to the installed title router, without replaying startup credits
    or using gameconfig.startscript as a new-game shortcut. */
 cpymo_interpreter_free(e->interpreter);
 err=cpymo_interpreter_init_script(e->interpreter,cpymo_str_pure("start"),&e->assetloader,NULL);
 mahoyo_rmenu_state[9]=(unsigned)err;if(!err)mahoyo_rmenu_state[12]++;return err;
}
static error_t rm_library_confirm(cpymo_engine* e,void* data,bool confirmed){
 (void)data;if(!confirmed){mahoyo_rmenu_state[14]++;return 0;}
 mahoyo_rmenu_state[13]++;nds_request_exit_to_library();(void)e;return 0;
}
static error_t rm_action(cpymo_engine* e,unsigned i){
 MahoyoRmenu* m=mahoyo_rmenu;if(i>=10||!(m->enabled_mask&(1u<<i)))return 0;
 mahoyo_rmenu_state[7]=i;mahoyo_rmenu_state[8]++;cfg_sound(e,i==9?2:1);
 switch(i){
 case 0:return cpymo_save_ui_enter(e,false);
 case 1:return cpymo_save_ui_enter(e,true);
 case 2:return cpymo_config_ui_enter(e);
 case 3:cpymo_ui_exit(e);e->say.auto_mode=true;e->say.auto_mode_timer=-1;break;
 case 4:cpymo_ui_exit(e);e->skipping=true;break;
 case 5:return cpymo_backlog_ui_enter(e);
 case 6:cpymo_ui_exit(e);cpymo_say_hidewindow_until_click(e);break;
 case 7:return cpymo_msgbox_ui_enter(e,cpymo_str_pure("返回标题？\n未保存的进度将丢失。"),rm_title_confirm,NULL);
 case 8:return cpymo_msgbox_ui_enter(e,cpymo_str_pure("退出魔法使之夜？\n未保存的进度将丢失。"),rm_library_confirm,NULL);
 case 9:cpymo_ui_exit(e);break;
 }return 0;
}
static void rm_focus(cpymo_engine* e,int dx,int dy){
 MahoyoRmenu* m=mahoyo_rmenu;unsigned old=m->selection;int col=old/5,row=old%5;
 if(dx)col^=1;
 if(dy)row=(row+dy+5)%5;
 unsigned next=col*5+row;
 for(unsigned n=0;n<5&&!(m->enabled_mask&(1u<<next));n++){row=(row+(dy<0?4:1))%5;next=col*5+row;}
 if(m->enabled_mask&(1u<<next))m->selection=next;
 if(m->selection!=old){cfg_sound(e,0);cpymo_engine_request_redraw(e);}rm_stats(e);
}
static error_t rm_update(cpymo_engine* e,void* data,float dt){
 MahoyoRmenu* m=data;unsigned down=keysDown();
 /* Release consumption prevents B reopening the story menu and A skipping
    a dialogue line when returning. */
 if(keysUp()&KEY_B){cfg_sound(e,2);cpymo_ui_exit(e);return 0;}
 if(down&KEY_UP)rm_focus(e,0,-1);else if(down&KEY_DOWN)rm_focus(e,0,1);
 if(down&KEY_LEFT)rm_focus(e,-1,0);else if(down&KEY_RIGHT)rm_focus(e,1,0);
 if(keysUp()&KEY_A)return rm_action(e,m->selection);
 if(nds_touch_blocked){m->touching=false;}
 if(m->ignore_touch&&!(keysHeld()&KEY_TOUCH))m->ignore_touch=false;
 if(!nds_touch_blocked&&!m->ignore_touch&&(keysHeld()&KEY_TOUCH)){
  touchPosition p;touchRead(&p);if(p.px>0&&p.py>0){m->touch_x=p.px;m->touch_y=p.py;m->touching=true;}
 }
 if((keysUp()&KEY_TOUCH)&&m->touching){
  m->touching=false;int x=m->touch_x,y=m->touch_y;
  if(y>=35&&y<170&&x>=10&&x<250){int col=x>=136?1:0;int left=10+126*col;if(x>=left&&x<left+114){unsigned i=col*5+(y-35)/27;if(m->enabled_mask&(1u<<i)){m->selection=i;cpymo_engine_request_redraw(e);return rm_action(e,i);}}}
 }
 m->clock_timer+=dt;if(m->clock_timer>=1){m->clock_timer=0;if(nds_clock_sample())cpymo_engine_request_redraw(e);}
 rm_stats(e);return 0;
}
error_t nds_mahoyo_rmenu_enter(cpymo_engine* e){
 if(!mahoyo_rmenu_enabled)return CPYMO_ERR_UNSUPPORTED;
 if(mahoyo_rmenu)return 0;
 MahoyoRmenu* m=NULL;error_t err=cpymo_ui_enter((void**)&m,e,sizeof *m,rm_update,rm_upper,rm_delete);if(err)return err;
 memset(m,0,sizeof *m);mahoyo_rmenu=m;m->ignore_touch=!!(keysHeld()&KEY_TOUCH);m->enabled_mask=1023;
 if(e->select_img.selections)m->enabled_mask&=~((1u<<3)|(1u<<4)|(1u<<6));
 m->scene=malloc(sizeof framebuffer);if(!m->scene){err=CPYMO_ERR_OUT_OF_MEM;goto fail;}
 memcpy(m->scene,vram,sizeof framebuffer);mahoyo_rmenu_state[11]=sizeof framebuffer;
 m->bg=rm_image(e,"rm323_bg");m->items=rm_image(e,"rm323_items");m->line=rm_image(e,"rm323_line");m->cursor=rm_image(e,"rm323_cursor");
 if(!m->bg||!m->items||!m->line||!m->cursor){err=CPYMO_ERR_CAN_NOT_OPEN_FILE;goto fail;}
 m->ready=true;mahoyo_rmenu_state[5]++;mahoyo_rmenu_state[9]=0;rm_stats(e);cfg_sound(e,1);cpymo_engine_request_redraw(e);return 0;
fail:mahoyo_rmenu_state[9]=(unsigned)err;cpymo_ui_exit(e);return err;
}
#endif
