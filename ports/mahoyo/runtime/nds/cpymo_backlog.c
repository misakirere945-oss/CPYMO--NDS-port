#include "cpymo_prelude.h"
#include "cpymo_backlog.h"
#include "cpymo_engine.h"
#include "cpymo_list_ui.h"
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <assert.h>

#ifndef CPYMO_BACKLOG_MAX_RECORDS
#define CPYMO_BACKLOG_MAX_RECORDS 64
#endif

typedef struct cpymo_backlog_record {
	bool owning_name;
	cpymo_backend_text name, text_render;
	char vo_filename[32];
	char *text;
	float font_size;

#ifdef ENABLE_TEXT_EXTRACT
	char *name_str;
#endif
} cpymo_backlog_record;

error_t cpymo_backlog_init(cpymo_backlog *b)
{
	b->records = (cpymo_backlog_record *)malloc(CPYMO_BACKLOG_MAX_RECORDS * sizeof(b->records[0]));
	if (b->records == NULL) return CPYMO_ERR_OUT_OF_MEM;
	b->next_record_to_write = 0;
	b->pending_vo_filename[0] = '\0';
	b->owning_name = false;
	b->pending_name = NULL;

#ifdef ENABLE_TEXT_EXTRACT
	b->pending_name_str = NULL;
#endif

	for (size_t i = 0; i < CPYMO_BACKLOG_MAX_RECORDS; i++) {
		b->records[i].vo_filename[0] = '\0';
		b->records[i].owning_name = false;
		b->records[i].name = NULL;
		b->records[i].text = NULL;
		b->records[i].text_render = NULL;

#ifdef ENABLE_TEXT_EXTRACT
		b->records[i].name_str = NULL;
#endif
	}

	return CPYMO_ERR_SUCC;
}

static void cpymo_backlog_record_clean(cpymo_backlog_record *rec)
{
	if (rec->owning_name && rec->name) {
		cpymo_backend_text_free(rec->name);

#ifdef ENABLE_TEXT_EXTRACT
		if (rec->name_str) free(rec->name_str);
#endif
	}

	if (rec->text_render) cpymo_backend_text_free(rec->text_render);
	rec->text_render = NULL;

	if (rec->text) free(rec->text);
	rec->text = NULL;

	rec->owning_name = false;
	rec->name = NULL;
	rec->vo_filename[0] = '\0';

#ifdef ENABLE_TEXT_EXTRACT
	rec->name_str = NULL;
#endif
}

void cpymo_backlog_free(cpymo_backlog *b)
{
	if (b->owning_name && b->pending_name) {
		cpymo_backend_text_free(b->pending_name);

#ifdef ENABLE_TEXT_EXTRACT
		if (b->pending_name_str) free(b->pending_name_str);
#endif
	}

	for (size_t i = 0; i < CPYMO_BACKLOG_MAX_RECORDS; i++) {
		cpymo_backlog_record *rec = &b->records[i];
		cpymo_backlog_record_clean(rec);
	}

	free(b->records);
}

void cpymo_backlog_record_write_vo(cpymo_backlog *b, cpymo_str vo)
{
	cpymo_str_copy(
		b->pending_vo_filename, sizeof(b->pending_vo_filename), vo);
}

void cpymo_backlog_record_write_name(
	cpymo_backlog *b, cpymo_backend_text name, cpymo_str name_text)
{
	if (b->owning_name && b->pending_name) {
		cpymo_backend_text_free(b->pending_name);
#ifdef ENABLE_TEXT_EXTRACT
		if (b->pending_name_str) free(b->pending_name_str);
#endif
	}

	b->owning_name = name == NULL ? false : true;
	b->pending_name = name;

#ifdef ENABLE_TEXT_EXTRACT
	b->pending_name_str = 
		name == NULL ? NULL : cpymo_str_copy_malloc(name_text);
#endif
}

error_t cpymo_backlog_record_write_text(
	cpymo_backlog *b,
	char *text,
	float fontsize)
{
	cpymo_backlog_record *rec = &b->records[b->next_record_to_write];

	cpymo_backlog_record_clean(rec);

	rec->name = b->pending_name;
	rec->owning_name = b->owning_name;

#ifdef ENABLE_TEXT_EXTRACT
	rec->name_str = b->pending_name_str;
#endif

	b->owning_name = false;
	rec->text = text;
	strcpy(rec->vo_filename, b->pending_vo_filename);
	b->pending_vo_filename[0] = '\0';
	rec->font_size = fontsize;

	b->next_record_to_write = (b->next_record_to_write + 1) % CPYMO_BACKLOG_MAX_RECORDS;
	return CPYMO_ERR_SUCC;
}


/* Variable-height, clipped native history view; AGPL-3.0-or-later.
 * Included by the NDS override after unchanged backlog record management. */
#include "cpymo_ui.h"
#include "cpymo_key_pulse.h"
#include "cpymo_localization.h"
#include "ui-layout-nds.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
extern int nds_font_choices_available(void);
extern int nds_font_choice_get(void);
extern void nds_mahoyo_menu_sound(cpymo_engine*,unsigned);
enum { BH_LEFT=10,BH_WIDTH=240,BH_TOP=28,BH_BOTTOM=170,BH_VIEW=142,BH_PITCH=20,BH_CACHE=12 };
typedef struct {const char* bytes;size_t length;int y,width;unsigned short record;unsigned char nominal,is_name;} BhLine;
typedef struct {unsigned line;cpymo_backend_text text;unsigned stamp;} BhCache;
typedef struct {
 BhLine* lines;unsigned count,capacity,records,selected;int total,scroll,nominal;
 unsigned order[CPYMO_BACKLOG_MAX_RECORDS];BhCache cache[BH_CACHE];unsigned stamp;
 cpymo_backend_text title,help,empty;cpymo_key_pluse up,down,left,right;
 bool pen,ignore_pen;float last_pen_y,movement;float origin[4];
} BhUi;
static BhUi* nds_backlog_ui;
/* magic, active, records, lines, scroll/max, nominal/pitch, selected+1,
   draws, bounds/overlap failures, minimum line gap, max width, total height,
   cached lines, entries/exits, voice plays, errors, line capacity */
volatile unsigned nds_backlog_state[20]={0x4e424831};
bool nds_backlog_is_active(void){return nds_backlog_ui!=NULL;}
static unsigned bh_record_pos(const BhUi* b,unsigned rec){for(unsigned i=0;i<b->records;i++)if(b->order[i]==rec)return i;return 0;}
static void bh_stats(BhUi* b){
 nds_backlog_state[1]=b!=NULL;if(!b)return;
 nds_backlog_state[2]=b->records;nds_backlog_state[3]=b->count;nds_backlog_state[4]=b->scroll;
 nds_backlog_state[5]=b->total>BH_VIEW?b->total-BH_VIEW:0;nds_backlog_state[6]=b->nominal;nds_backlog_state[7]=BH_PITCH;
 nds_backlog_state[8]=b->records?bh_record_pos(b,b->selected)+1:0;nds_backlog_state[13]=b->total;nds_backlog_state[19]=b->capacity;
 unsigned n=0;for(unsigned i=0;i<BH_CACHE;i++)n+=b->cache[i].text!=NULL;nds_backlog_state[14]=n;
}
static error_t bh_add(BhUi* b,const char* bytes,size_t length,int width,unsigned rec,unsigned nominal,bool name){
 if(b->count==b->capacity){
  unsigned cap=b->capacity?b->capacity*2:64;
  if(cap<b->capacity||cap>SIZE_MAX/sizeof(BhLine))return CPYMO_ERR_OUT_OF_MEM;
  BhLine* p=realloc(b->lines,cap*sizeof *p);if(!p)return CPYMO_ERR_OUT_OF_MEM;b->lines=p;b->capacity=cap;
 }
 if(b->total>INT_MAX-BH_PITCH)return CPYMO_ERR_OUT_OF_MEM;
 b->lines[b->count++]=(BhLine){bytes,length,b->total,width,(unsigned short)rec,(unsigned char)nominal,name};b->total+=BH_PITCH;
 if(width>BH_WIDTH)nds_backlog_state[10]++;
 if((unsigned)width>nds_backlog_state[12])nds_backlog_state[12]=width;
 return 0;
}
static error_t bh_wrap(BhUi* b,const char* s,unsigned rec,unsigned nominal,bool name){
 if(!s)return 0;
 cpymo_str tail=cpymo_str_pure(s);const char* start=s;int width=0;unsigned first=b->count;
 while(tail.len){
  const char* at=tail.begin;cpymo_str next=tail;unsigned cp=cpymo_str_utf8_try_head_to_utf32(&next);
  if(next.begin==tail.begin){next.begin++;next.len--;cp='?';}
  if(cp=='\n'||cp=='\r'){
   error_t err=bh_add(b,start,(size_t)(at-start),width,rec,nominal,name);if(err)return err;
   tail=next;if(cp=='\r'&&tail.len&&*tail.begin=='\n'){tail.begin++;tail.len--;}
   start=tail.begin;width=0;continue;
  }
  int advance=nds_ui_glyph_advance(cp,nominal);
  if(width+advance>BH_WIDTH&&at>start){error_t err=bh_add(b,start,(size_t)(at-start),width,rec,nominal,name);if(err)return err;start=at;width=0;}
  width+=advance;tail=next;
 }
 if(tail.begin>start||first==b->count)return bh_add(b,start,(size_t)(tail.begin-start),width,rec,nominal,name);
 return 0;
}
static error_t bh_create_text(cpymo_backend_text* out,cpymo_str text,unsigned nominal){
 float width;float size=nominal/nds_ui_scale();return nds_ui_text_create(out,&width,text,size,nds_font_choices_available()?nominal:0);
}
static cpymo_backend_text bh_cached(BhUi* b,unsigned index){
 BhCache* slot=&b->cache[0];
 for(unsigned i=0;i<BH_CACHE;i++){
  BhCache* c=&b->cache[i];if(c->text&&c->line==index){c->stamp=++b->stamp;return c->text;}
  if(!c->text||c->stamp<slot->stamp)slot=c;
 }
 if(slot->text){cpymo_backend_text_free(slot->text);slot->text=NULL;}
 BhLine* line=&b->lines[index];if(!line->length)return NULL;
 error_t err=bh_create_text(&slot->text,(cpymo_str){line->bytes,line->length},line->nominal);
 if(err){nds_backlog_state[18]++;return NULL;}
 int ink[4];nds_ui_text_ink(slot->text,ink);
 if(ink[3]-ink[1]>16||ink[2]-ink[0]>BH_WIDTH)nds_backlog_state[10]++;
 slot->line=index;slot->stamp=++b->stamp;return slot->text;
}
static void bh_rect(int x,int y,int w,int h,cpymo_color color){
 float r[4];nds_ui_native_rect(x,y,w,h,r);cpymo_backend_image_fill_rects(r,1,color,1,cpymo_backend_image_draw_type_ui_element_bg);
}
static void bh_text(cpymo_backend_text text,int x,int y,cpymo_color color){
 if(!text)return;
 float r[4];nds_ui_native_rect(x,y,1,1,r);nds_ui_text_at(text,r[0],r[1],color);
}
static void bh_draw(const cpymo_engine* e,const void* data){
 BhUi* b=(BhUi*)data;const cpymo_color bg={11,23,34},header={16,36,49},white={229,239,244},cyan={143,221,225},muted={151,175,187},rail={36,66,78};
 bh_rect(0,0,256,192,bg);bh_rect(0,0,256,23,header);bh_rect(8,23,240,1,rail);bh_rect(8,174,240,1,rail);
 bh_text(b->title,10,5,cyan);bh_text(b->help,9,178,muted);
 char counter[32];snprintf(counter,sizeof counter,"%u / %u",b->records?bh_record_pos(b,b->selected)+1:0,b->records);
 cpymo_backend_text count=NULL;if(!bh_create_text(&count,cpymo_str_pure(counter),nds_font_choices_available()?12:13)){bh_text(count,192,5,muted);cpymo_backend_text_free(count);}
 if(!b->count)bh_text(b->empty,64,88,muted);
 int last_bottom=BH_TOP-4;
 for(unsigned i=0;i<b->count;i++){
  BhLine* line=&b->lines[i];int y=BH_TOP+line->y-b->scroll;
  if(y<BH_TOP||y+16>BH_BOTTOM)continue; /* whole-line clipping, including glyph descenders */
  int gap=y-last_bottom;if(gap<0)nds_backlog_state[10]++;
  if((unsigned)gap<nds_backlog_state[11])nds_backlog_state[11]=gap;
  cpymo_backend_text text=bh_cached(b,i);bh_text(text,BH_LEFT,y,line->is_name?cyan:white);
  if(line->record==b->selected)bh_rect(5,y,2,16,rail);
  last_bottom=y+16;
 }
 if(b->total>BH_VIEW){int h=BH_VIEW*BH_VIEW/b->total;if(h<8)h=8;int pos=(BH_VIEW-h)*b->scroll/(b->total-BH_VIEW);bh_rect(251,BH_TOP,2,BH_VIEW,header);bh_rect(251,BH_TOP+pos,2,h,cyan);}
 nds_backlog_state[9]++;bh_stats(b);(void)e;
}
static void bh_free(cpymo_engine* e,void* data){
 BhUi* b=data;for(unsigned i=0;i<BH_CACHE;i++)if(b->cache[i].text)cpymo_backend_text_free(b->cache[i].text);
 if(b->title)cpymo_backend_text_free(b->title);
 if(b->help)cpymo_backend_text_free(b->help);
 if(b->empty)cpymo_backend_text_free(b->empty);
 free(b->lines);nds_backlog_ui=NULL;nds_backlog_state[1]=0;nds_backlog_state[14]=0;nds_backlog_state[16]++;(void)e;
}
/* Retain the existing text extraction path when the selected record changes. */
static void bh_extract(cpymo_engine* e,unsigned rec)
{
 #ifdef ENABLE_TEXT_EXTRACT
 const cpymo_backlog_record* r=&e->backlog.records[rec];
 if(r->name_str&&*r->name_str){
  cpymo_engine_extract_text_cstr(e,r->name_str);
  cpymo_engine_extract_text_cstr(e,"\n");
 }
 if(r->text){cpymo_engine_extract_text_cstr(e,r->text);cpymo_engine_extract_text_submit(e);}
 #else
 (void)e;(void)rec;
 #endif
}
static void bh_select(cpymo_engine* e,BhUi* b,unsigned rec)
{
 if(rec==b->selected)return;
 b->selected=rec;bh_extract(e,rec);cpymo_engine_request_redraw(e);
}
static void bh_scroll(cpymo_engine* e,BhUi* b,int delta){
 int max=b->total>BH_VIEW?b->total-BH_VIEW:0;int value=b->scroll+delta;if(value<0)value=0;if(value>max)value=max;
 if(value==b->scroll)return;
 b->scroll=value;
 int center=value+BH_VIEW/2;for(unsigned i=0;i<b->count;i++){if(b->lines[i].y+BH_PITCH>=center){bh_select(e,b,b->lines[i].record);break;}}
 bh_stats(b);cpymo_engine_request_redraw(e);
}
static error_t bh_play(cpymo_engine* e,BhUi* b){
 if(!b->records)return 0;
 const char* name=e->backlog.records[b->selected].vo_filename;if(!*name)return 0;
 error_t err=cpymo_audio_vo_play(e,cpymo_str_pure(name));if(!err)nds_backlog_state[17]++;else nds_backlog_state[18]++;return err;
}
static error_t bh_update(cpymo_engine* e,void* data,float dt){
 BhUi* b=data;if(CPYMO_INPUT_JUST_RELEASED(e,cancel)){nds_mahoyo_menu_sound(e,2);cpymo_ui_exit(e);return 0;}
 cpymo_key_pluse_update(&b->up,dt,e->input.up);cpymo_key_pluse_update(&b->down,dt,e->input.down);cpymo_key_pluse_update(&b->left,dt,e->input.left);cpymo_key_pluse_update(&b->right,dt,e->input.right);
 if(cpymo_key_pluse_output(&b->up))bh_scroll(e,b,-BH_PITCH);
 if(cpymo_key_pluse_output(&b->down))bh_scroll(e,b,BH_PITCH);
 if(cpymo_key_pluse_output(&b->left))bh_scroll(e,b,-(BH_VIEW-BH_PITCH));
 if(cpymo_key_pluse_output(&b->right))bh_scroll(e,b,BH_VIEW-BH_PITCH);
 if(e->input.mouse_wheel_delta)bh_scroll(e,b,(int)(-e->input.mouse_wheel_delta*BH_PITCH));
 if(CPYMO_INPUT_JUST_RELEASED(e,ok))return bh_play(e,b);
 if(b->ignore_pen&&!e->input.mouse_button)b->ignore_pen=false;
 float py=(e->input.mouse_y-b->origin[1])*nds_ui_scale();
 if(!b->ignore_pen&&CPYMO_INPUT_JUST_PRESSED(e,mouse_button)){
  b->pen=py>=BH_TOP&&py<BH_BOTTOM;b->last_pen_y=py;b->movement=0;
 }
 if(b->pen&&e->input.mouse_button&&e->prev_input.mouse_button){float delta=py-b->last_pen_y;b->last_pen_y=py;b->movement+=fabsf(delta);bh_scroll(e,b,(int)(-delta));}
 if(CPYMO_INPUT_JUST_RELEASED(e,mouse_button)&&b->pen){
  b->pen=false;if(b->movement<5){int y=(int)b->last_pen_y-BH_TOP+b->scroll;for(unsigned i=0;i<b->count;i++)if(y>=b->lines[i].y&&y<b->lines[i].y+BH_PITCH){bh_select(e,b,b->lines[i].record);return bh_play(e,b);}}
 }
 bh_stats(b);return 0;
}
error_t cpymo_backlog_ui_enter(cpymo_engine* e){
 if(nds_backlog_ui)return 0;
 BhUi* b=NULL;error_t err=cpymo_ui_enter((void**)&b,e,sizeof *b,bh_update,bh_draw,bh_free);if(err)return err;
 memset(b,0,sizeof *b);nds_backlog_ui=b;b->nominal=nds_font_choices_available()?(nds_font_choice_get()?16:12):13;b->ignore_pen=e->input.mouse_button;nds_ui_native_rect(0,0,256,192,b->origin);
 cpymo_key_pluse_init(&b->up,e->input.up);cpymo_key_pluse_init(&b->down,e->input.down);cpymo_key_pluse_init(&b->left,e->input.left);cpymo_key_pluse_init(&b->right,e->input.right);
 nds_backlog_state[10]=0;nds_backlog_state[11]=UINT_MAX;nds_backlog_state[12]=0;
 for(unsigned n=0;n<CPYMO_BACKLOG_MAX_RECORDS;n++){
  unsigned rec=(e->backlog.next_record_to_write+n)%CPYMO_BACKLOG_MAX_RECORDS;cpymo_backlog_record* r=&e->backlog.records[rec];if(!r->text)continue;
  if(b->records){if(b->total>INT_MAX-8){err=CPYMO_ERR_OUT_OF_MEM;goto fail;}b->total+=8;}
  b->order[b->records++]=rec;b->selected=rec;
 #ifdef ENABLE_TEXT_EXTRACT
  if(r->name_str&&*r->name_str){err=bh_wrap(b,r->name_str,rec,nds_font_choices_available()?12:13,true);if(err)goto fail;}
 #endif
  err=bh_wrap(b,r->text,rec,b->nominal,false);if(err)goto fail;
 }
 b->scroll=b->total>BH_VIEW?b->total-BH_VIEW:0;
 unsigned small=nds_font_choices_available()?12:13;
 err=bh_create_text(&b->title,cpymo_str_pure(cpymo_localization_get(e)->rmenu_backlog),small);if(err)goto fail;
 err=bh_create_text(&b->help,cpymo_str_pure("上下滚动  左右翻页  B返回"),small);if(err)goto fail;
 err=bh_create_text(&b->empty,cpymo_str_pure("暂无历史记录"),small);if(err)goto fail;
 if(b->records)bh_extract(e,b->selected);
 nds_backlog_state[15]++;bh_stats(b);cpymo_engine_request_redraw(e);return 0;
fail:nds_backlog_state[18]++;cpymo_ui_exit(e);return err;
}
