/* Original Mahoyo save/load art, 8 slots x 15 pages. NDS adaptation.
 * AGPL-3.0-or-later. CSAV payload/serialization remains unchanged. */
#ifndef MAHOYO_SAVE_NDS_H
#define MAHOYO_SAVE_NDS_H
#include "cpymo_save.h"
#include <unistd.h>
#include "save-summary-nds.h"
#define MS_COUNT 120
#define MS_W 96
#define MS_H 72
typedef struct {bool valid,thumb,locked;char title[128],body[768],date[24];u16 pixels[32*24];} MahoyoSaveItem;
typedef struct {Image *bg,*heading,*slot,*focus;u16 *scene;u16 detail[MS_W*MS_H];bool scene_owned;MahoyoSaveItem items[8];unsigned page,select;bool load,ready,touching,ignore_touch;int tx,ty,error;unsigned notice_ticks;} MahoyoSave;
static MahoyoSave *mahoyo_save;
static bool mahoyo_save_enabled;
static unsigned mahoyo_save_page,mahoyo_save_locks[4];
/* magic, open, load, page(1..15), row(0..7), slot, writes, loads,
   cancel, locked attempts, deletes, error, thumbnails, selected valid */
volatile unsigned mahoyo_save_state[16]={0x53564d31};
static bool ms_active(void){return mahoyo_save&&cpymo_ui_enabled(&engine)&&cpymo_ui_data_const(&engine)==mahoyo_save;}
static unsigned ms_id(void){return mahoyo_save->page*8+mahoyo_save->select+1;}
static bool ms_locked(unsigned id){return id>0&&id<=MS_COUNT&&(mahoyo_save_locks[(id-1)/32]&(1u<<((id-1)%32)));}
static void ms_stats(void){mahoyo_save_state[1]=mahoyo_save!=NULL;if(mahoyo_save){mahoyo_save_state[2]=mahoyo_save->load;mahoyo_save_state[3]=mahoyo_save->page+1;mahoyo_save_state[4]=mahoyo_save->select;mahoyo_save_state[5]=ms_id();mahoyo_save_state[11]=(unsigned)mahoyo_save->error;mahoyo_save_state[13]=mahoyo_save->items[mahoyo_save->select].valid;}}
static void ms_load_settings(cpymo_engine* e){
 mahoyo_save_enabled=false;mahoyo_save_page=0;memset(mahoyo_save_locks,0,sizeof mahoyo_save_locks);
 char p[512],m[8]={0};snprintf(p,sizeof p,"%s/nds-cache/ui/save328.txt",e->assetloader.gamedir);FILE *f=fopen(p,"rb");if(f){size_t n=fread(m,1,8,f);fclose(f);mahoyo_save_enabled=n==5&&!memcmp(m,"SVM1\n",5);}
 f=savefile(e->assetloader.gamedir,"mahoyo-save-ui.bin","rb");if(f){unsigned d[6];if(fread(d,sizeof d,1,f)==1&&d[0]==0x3156534d&&d[1]<15){mahoyo_save_page=d[1];memcpy(mahoyo_save_locks,d+2,sizeof mahoyo_save_locks);}fclose(f);}
}
static bool ms_settings(cpymo_engine* e){unsigned d[6]={0x3156534d,mahoyo_save_page};memcpy(d+2,mahoyo_save_locks,sizeof mahoyo_save_locks);FILE*f=savefile(e->assetloader.gamedir,"mahoyo-save-ui.bin","wb");if(!f)return false;bool ok=fwrite(d,sizeof d,1,f)==1;if(fclose(f))ok=false;return ok;}
static void ms_thumb_name(char name[32],unsigned id){snprintf(name,32,"save-%02u.mthumb",id);}
extern error_t __real_cpymo_save_write(cpymo_engine*,unsigned short);
error_t __wrap_cpymo_save_write(cpymo_engine* e,unsigned short id){
 if(mahoyo_save_enabled&&ms_locked(id)){mahoyo_save_state[9]++;return CPYMO_ERR_UNSUPPORTED;}
 error_t err=__real_cpymo_save_write(e,id);if(err||!mahoyo_save_enabled)return err;
 /* Capture the retained game canvas, never the Save/Load UI itself. */
 const u16 *src=mahoyo_save?mahoyo_save->scene:mahoyo_rmenu?mahoyo_rmenu->scene:(const u16*)vram;
 u16 *small=malloc(MS_W*MS_H*2);char name[32];ms_thumb_name(name,id);
 if(!small||!src){free(small);return 0;}
 for(unsigned y=0;y<MS_H;y++)for(unsigned x=0;x<MS_W;x++)small[y*MS_W+x]=src[(y*192/MS_H)*256+x*256/MS_W];
 FILE*f=savefile(e->assetloader.gamedir,name,"wb");bool ok=false;if(f){unsigned head[3]={0x3154484d,MS_W,MS_H};ok=fwrite(head,sizeof head,1,f)==1&&fwrite(small,MS_W*MS_H*2,1,f)==1;if(fclose(f))ok=false;}
 free(small);if(ok)mahoyo_save_state[12]++;else {char p[512];snprintf(p,sizeof p,"%s/save/%s",e->assetloader.gamedir,name);remove(p);}return 0;
}
static void ms_detail(cpymo_engine*e){MahoyoSave*m=mahoyo_save;MahoyoSaveItem*i=&m->items[m->select];if(!i->thumb)return;char name[32];ms_thumb_name(name,ms_id());FILE*f=savefile(e->assetloader.gamedir,name,"rb");if(f){unsigned h[3];i->thumb=fread(h,sizeof h,1,f)==1&&h[0]==0x3154484d&&h[1]==MS_W&&h[2]==MS_H&&fread(m->detail,sizeof m->detail,1,f)==1;fclose(f);}else i->thumb=false;}
static void ms_refresh(cpymo_engine* e){
 MahoyoSave*m=mahoyo_save;memset(m->items,0,sizeof m->items);
 for(unsigned n=0;n<8;n++){
  unsigned id=m->page*8+n+1;MahoyoSaveItem*i=&m->items[n];i->locked=ms_locked(id);FILE*f=cpymo_save_open_read(e,id);cpymo_save_title t={0};
  if(f){error_t err=cpymo_save_load_title(&t,f);fclose(f);if(!err){i->valid=true;snprintf(i->title,sizeof i->title,"%s",t.title?t.title:"");snprintf(i->body,sizeof i->body,"%s%s%s",t.say_name?t.say_name:"",t.say_name&&*t.say_name?"：":"",t.say_text?t.say_text:"");cpymo_save_slot_date(e,id,i->date);}free(t.title);free(t.say_name);free(t.say_text);}
  ms_summary_unescape(i->body);
  char name[32];ms_thumb_name(name,id);f=savefile(e->assetloader.gamedir,name,"rb");if(f){unsigned h[3];i->thumb=fread(h,sizeof h,1,f)==1&&h[0]==0x3154484d&&h[1]==MS_W&&h[2]==MS_H&&fread(m->detail,sizeof m->detail,1,f)==1;fclose(f);if(i->thumb)for(unsigned y=0;y<24;y++)for(unsigned x=0;x<32;x++)i->pixels[y*32+x]=m->detail[y*3*MS_W+x*3];}if(!i->valid)i->thumb=false;nds_audio_update();
 }
 ms_detail(e);ms_stats();cpymo_engine_request_redraw(e);
}
static void ms_delete_ui(cpymo_engine*e,void*data){MahoyoSave*m=data;if(m->bg)cpymo_backend_image_free(m->bg);if(m->heading)cpymo_backend_image_free(m->heading);if(m->slot)cpymo_backend_image_free(m->slot);if(m->focus)cpymo_backend_image_free(m->focus);if(m->scene_owned)free(m->scene);mahoyo_save=NULL;mahoyo_save_state[1]=0;nds_aux_refresh();(void)e;}
static void ms_base(void){for(unsigned i=0;i<256*192;i++)framebuffer[i]=RGB15(2,5,7);mg_blit(mahoyo_save->bg,0,0,256,192,0,0,256,192);}
static void ms_pixels(const u16*p,int sw,int sh,int x,int y,int w,int h){for(int yy=0;yy<h;yy++)for(int xx=0;xx<w;xx++)framebuffer[(y+yy)*256+x+xx]=p[(yy*sh/h)*sw+xx*sw/w];}
static void ms_upper(const cpymo_engine*e,const void*data){
 const MahoyoSave*m=data;if(!m->ready)return;ms_base();mg_blit(m->heading,0,0,m->heading->pw,m->heading->ph,8,4,m->heading->pw,m->heading->ph);
 launcher_text(m->load?"读取进度":"保存进度",105,15,RGB15(25,29,30),252);
 const MahoyoSaveItem*i=&m->items[m->select];char s[64];snprintf(s,sizeof s,"No.%03u%s",ms_id(),i->locked?"  锁定":"");launcher_text(s,145,44,RGB15(27,31,31),254);
 launcher_rect(8,43,130,98,RGB15(5,9,11));if(i->thumb)ms_pixels(m->detail,MS_W,MS_H,9,44,128,96);else launcher_text(i->valid?"旧存档无缩略图":"空存档",17,83,RGB15(17,23,25),137);
 mh_wrap(i->valid?i->title:"NO DATA",145,65,107,131,RGB15(25,29,30));
 launcher_text(i->date[0]?i->date:"",9,145,RGB15(19,25,27),253);
 mh_wrap(i->valid?i->body:"选择下屏槽位。",9,162,238,192,RGB15(25,29,30));ms_stats();(void)e;
}
static void nds_mahoyo_save_draw_lower(void){
 MahoyoSave*m=mahoyo_save;if(!m||!m->ready)return;ms_base();char s[64];snprintf(s,sizeof s,"%s  %02u / 15",m->load?"LOAD":"SAVE",m->page+1);launcher_text(s,8,5,RGB15(26,31,31),253);
 for(unsigned n=0;n<8;n++){
  int x=6+(n/4)*125,y=25+(n%4)*34;MahoyoSaveItem*i=&m->items[n];Image*im=m->select==n?m->focus:m->slot;mg_blit(im,0,0,119,31,x,y,119,31);
  if(i->thumb)ms_pixels(i->pixels,32,24,x+2,y+2,38,27);else {launcher_rect(x+2,y+2,38,27,RGB15(3,6,8));launcher_rom_box(i->valid?"旧":"空",x+4,y+10,34,y+28,false,RGB15(15,21,23));}
  snprintf(s,sizeof s,"%03u%s",m->page*8+n+1,i->locked?" L":"");mh_wrap(s,x+44,y+2,73,y+16,RGB15(28,31,31));
  const char*date=i->date[0]?i->date+5:i->valid?"已保存":"未使用";mh_wrap(date,x+44,y+17,73,y+30,RGB15(21,27,28));
 }
 launcher_text("L/R翻页   A确认   B返回",7,162,RGB15(24,29,30),253);
 const char*msg=m->error?"操作失败：请检查SD卡或锁定状态":m->notice_ticks?"已保存": "Y锁定  X删除   <    >  返回";
 if(m->error||m->notice_ticks)launcher_text(msg,7,177,m->error?RGB15(31,18,15):RGB15(17,25,27),253);
 else {launcher_text("Y锁",7,177,RGB15(17,25,27),44);launcher_text("X删",53,177,RGB15(17,25,27),88);launcher_text("<",106,177,RGB15(25,30,30),126);launcher_text(">",148,177,RGB15(25,30,30),170);launcher_text("返回",207,177,RGB15(25,30,30),252);}
 nds_audio_update();
}
static error_t ms_confirm(cpymo_engine*e,void*data,bool yes){
 unsigned action=(unsigned)(uintptr_t)data;if(!yes){mahoyo_save_state[8]++;return 0;}MahoyoSave*m=mahoyo_save;if(!m)return 0;unsigned id=ms_id();m->error=0;
 if(action==1){FILE*f=cpymo_save_open_read(e,id);if(!f)m->error=CPYMO_ERR_CAN_NOT_OPEN_FILE;else {error_t err=cpymo_save_load_savedata(e,f);fclose(f);mahoyo_save_state[7]+=!err;/* Successful load destroys every old UI, including m. */if(!err)return 0;m=mahoyo_save;if(!m)return err;m->error=err;}}
 else if(ms_locked(id)){mahoyo_save_state[9]++;m->error=CPYMO_ERR_UNSUPPORTED;}
 else if(action==2){char p[512],name[32];snprintf(p,sizeof p,"%s/save/save-%02u.csav",e->assetloader.gamedir,id);if(remove(p))m->error=CPYMO_ERR_CAN_NOT_OPEN_FILE;else{ms_thumb_name(name,id);snprintf(p,sizeof p,"%s/save/%s",e->assetloader.gamedir,name);remove(p);mahoyo_save_state[10]++;}}
 else {m->error=cpymo_save_write(e,id);if(!m->error){mahoyo_save_state[6]++;m->notice_ticks=90;}}
 ms_refresh(e);return 0;
}
static error_t ms_do(cpymo_engine*e,unsigned action){
 MahoyoSave*m=mahoyo_save;MahoyoSaveItem*i=&m->items[m->select];if(action==1&&!i->valid)return 0;
 if(action!=1&&i->locked){mahoyo_save_state[9]++;m->error=CPYMO_ERR_UNSUPPORTED;cpymo_engine_request_redraw(e);return 0;}
 cfg_sound(e,1);if(action==0&&!i->valid)return ms_confirm(e,(void*)0,true);
 return cpymo_msgbox_ui_enter(e,cpymo_str_pure(action==1?"读取此存档？\n未保存的进度会丢失。":action==2?"删除此存档？\n此操作无法撤销。":"覆盖此存档？"),ms_confirm,(void*)(uintptr_t)action);
}
static void ms_page(cpymo_engine*e,int delta){MahoyoSave*m=mahoyo_save;m->page=(m->page+15+delta)%15;mahoyo_save_page=m->page;m->error=0;ms_settings(e);ms_refresh(e);cfg_sound(e,0);}
static void ms_lock(cpymo_engine*e){MahoyoSave*m=mahoyo_save;if(!m->items[m->select].valid)return;unsigned id=ms_id();mahoyo_save_locks[(id-1)/32]^=1u<<((id-1)%32);if(!ms_settings(e)){mahoyo_save_locks[(id-1)/32]^=1u<<((id-1)%32);m->error=CPYMO_ERR_CAN_NOT_OPEN_FILE;}else m->error=0;ms_refresh(e);cfg_sound(e,1);}
static error_t ms_update(cpymo_engine*e,void*data,float dt){
 MahoyoSave*m=data;unsigned down=keysDown();if(keysUp()&KEY_B){cfg_sound(e,2);cpymo_ui_exit(e);return 0;}
 if(m->load&&(keysUp()&KEY_SELECT))return cpymo_save_ui_load_savedata_yesnobox(e,0);
 unsigned old=m->select;if(down&KEY_UP)m->select=(m->select+7)%8;if(down&KEY_DOWN)m->select=(m->select+1)%8;if(down&(KEY_LEFT|KEY_RIGHT))m->select^=4;
 if(old!=m->select){ms_detail(e);m->error=0;cfg_sound(e,0);cpymo_engine_request_redraw(e);}if(down&KEY_L)ms_page(e,-1);if(down&KEY_R)ms_page(e,1);
 if(down&KEY_Y)ms_lock(e);
 if((keysUp()&KEY_X)&&m->items[m->select].valid)return ms_do(e,2);
 if(keysUp()&KEY_A)return ms_do(e,m->load?1:0);
 if(nds_touch_blocked){m->touching=false;}
 if(m->ignore_touch&&!(keysHeld()&KEY_TOUCH))m->ignore_touch=false;
 if(!nds_touch_blocked&&!m->ignore_touch&&(keysHeld()&KEY_TOUCH)){touchPosition p;touchRead(&p);m->tx=p.px;m->ty=p.py;m->touching=true;}
 if((keysUp()&KEY_TOUCH)&&m->touching){m->touching=false;int x=m->tx,y=m->ty;if(y>=25&&y<161&&x>=6&&x<250){unsigned n=(x>=131?4:0)+(y-25)/34;bool same=n==m->select;m->select=n;ms_detail(e);cfg_sound(e,0);cpymo_engine_request_redraw(e);if(same)return ms_do(e,m->load?1:0);}else if(y>=178){if(x>=196){cpymo_ui_exit(e);return 0;}if(x>=130&&x<180)ms_page(e,1);else if(x>=90&&x<130)ms_page(e,-1);else if(x>=44&&x<90&&m->items[m->select].valid)return ms_do(e,2);else if(x<44)ms_lock(e);}}
 if(m->notice_ticks){unsigned n=dt*60+1;if(m->notice_ticks<=n){m->notice_ticks=0;cpymo_engine_request_redraw(e);}else m->notice_ticks-=n;}ms_stats();return 0;
}
extern error_t __real_cpymo_save_ui_enter(cpymo_engine*,bool);
error_t __wrap_cpymo_save_ui_enter(cpymo_engine*e,bool load){
 if(!mahoyo_save_enabled)return __real_cpymo_save_ui_enter(e,load);if(mahoyo_save)return 0;
 MahoyoSave*m=NULL;error_t err=cpymo_ui_enter((void**)&m,e,sizeof*m,ms_update,ms_upper,ms_delete_ui);if(err)return err;memset(m,0,sizeof*m);mahoyo_save=m;m->load=load;m->page=mahoyo_save_page;m->ignore_touch=!!(keysHeld()&KEY_TOUCH);
 if(mahoyo_rmenu){m->scene=mahoyo_rmenu->scene;m->scene_owned=false;}else{m->scene=malloc(sizeof framebuffer);m->scene_owned=true;if(!m->scene){err=CPYMO_ERR_OUT_OF_MEM;goto fail;}memcpy(m->scene,(const void*)vram,sizeof framebuffer);}
 m->bg=rm_image(e,"sv328_bg");m->heading=rm_image(e,load?"sv328_load":"sv328_save");m->slot=rm_image(e,"sv328_slot");m->focus=rm_image(e,"sv328_slot_on");if(!m->bg||!m->heading||!m->slot||!m->focus){err=CPYMO_ERR_CAN_NOT_OPEN_FILE;goto fail;}
 m->ready=true;ms_refresh(e);cfg_sound(e,1);return 0;
fail:cpymo_ui_exit(e);return err;
}
#endif
