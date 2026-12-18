/* Original gallery catalogue: event/background groups and read differences.
 * Native RGB555 images only; bounded 16-thumbnail cache. AGPL-3.0-or-later. */
#ifndef MAHOYO_CG34_H
#define MAHOYO_CG34_H
#define CG34_MAX 1400
typedef struct {char name[16];unsigned short group;unsigned char cat,chapter;bool unlocked;} Cg34Item;
typedef struct {Cg34Item items[CG34_MAX];unsigned count;int groups[401],total,cat,chapter,page,cursor,variation;bool view,ready,touching;int tx,ty;Image *bg,*preview,*thumb[16];} Cg34;
static Cg34* mahoyo_cg;
volatile unsigned mahoyo_cg_state[12]={0x43473334};
static void cg34_flag(char* out,unsigned i){snprintf(out,32,"S_CG34_%u",i);}
void nds_mahoyo_cg_seen(cpymo_engine* e,cpymo_str stream){
 if(stream.len>=32)return;char target[32],path[512];cpymo_str_copy(target,sizeof target,stream);
 snprintf(path,sizeof path,"%s/nds-cache/ui/cg34-bind.bin",e->assetloader.gamedir);FILE* f=fopen(path,"rb");if(!f)return;
 unsigned char h[8];if(fread(h,1,8,f)!=8||memcmp(h,"CGB1",4)){fclose(f);return;}unsigned lo=0,hi=nms_u32(h+4);if(hi>20000){fclose(f);return;}
 while(lo<hi){unsigned mid=lo+(hi-lo)/2;unsigned char row[96];if(fseek(f,8+mid*96,SEEK_SET)||fread(row,1,96,f)!=96||row[31])break;int c=strcmp(target,(char*)row);if(c<0)hi=mid;else if(c>0)lo=mid+1;else{for(unsigned j=0;j<32;j++){unsigned id=row[32+j*2]|row[33+j*2]<<8;if(id==65535)break;if(id<CG34_MAX){char flag[32];cg34_flag(flag,id);cpymo_vars_set(&e->vars,cpymo_str_pure(flag),1);}}break;}}
 fclose(f);
}
static void cg34_free(Image** im){if(*im)cpymo_backend_image_free(*im);*im=NULL;}
static int cg34_variant(Cg34* g,int delta){int base=g->groups[g->cursor],cur=g->variation;
 for(unsigned n=0;n<g->count;n++){cur=(cur+delta+(int)g->count)%g->count;if(g->items[cur].group==g->items[base].group&&g->items[cur].cat==g->cat&&g->items[cur].unlocked)return cur;}return base;
}
static void cg34_preview(cpymo_engine* e){Cg34* g=mahoyo_cg;cg34_free(&g->preview);if(g->total&&g->items[g->variation].unlocked)g->preview=mg_image(e,g->items[g->variation].name);}
static void cg34_page(cpymo_engine* e){Cg34* g=mahoyo_cg;for(int i=0;i<16;i++){cg34_free(g->thumb+i);int k=g->page*16+i;if(k<g->total){int item=g->groups[k];if(g->items[item].unlocked){char tn[16];snprintf(tn,sizeof tn,"ct34_%04u",(unsigned)item);g->thumb[i]=mg_image(e,tn);}}}g->cursor=g->page*16;g->variation=g->total?g->groups[g->cursor]:0;cg34_preview(e);}
static void cg34_filter(cpymo_engine* e){Cg34* g=mahoyo_cg;g->total=0;int last=-1;
 for(unsigned i=0;i<g->count;i++){Cg34Item* a=g->items+i;if(a->cat!=g->cat||(!g->cat&&a->chapter!=g->chapter)||a->group==last)continue;last=a->group;int candidate=i;for(unsigned k=i;k<g->count&&g->items[k].cat==g->cat&&g->items[k].group==last;k++)if(g->items[k].unlocked){candidate=k;break;}if(g->total<401)g->groups[g->total++]=candidate;}
 g->page=0;cg34_page(e);
}
static void cg34_stats(void){Cg34* g=mahoyo_cg;mahoyo_cg_state[1]=1;mahoyo_cg_state[2]=g->cat;mahoyo_cg_state[3]=g->chapter;mahoyo_cg_state[4]=g->page;mahoyo_cg_state[5]=g->cursor;mahoyo_cg_state[6]=g->view;mahoyo_cg_state[7]=g->count;unsigned n=0;for(unsigned i=0;i<g->count;i++)n+=g->items[i].unlocked;mahoyo_cg_state[8]=n;mahoyo_cg_state[9]=g->variation;}
static void cg34_upper(const cpymo_engine* e,const void* data){(void)e;const Cg34* g=data;memset(framebuffer,0,sizeof framebuffer);if(g->preview)mg_blit(g->preview,0,0,256,192,0,0,256,192);else launcher_text("未解锁 / LOCKED",61,88,RGB15(17,22,25),247);}
static void nds_mahoyo_cg_draw_lower(void){Cg34* g=mahoyo_cg;if(!g||!g->ready)return;memset(framebuffer,0,sizeof framebuffer);mg_blit(g->bg,0,0,256,192,0,0,256,192);char s[100];
 if(g->view){launcher_text("CG VIEW / 图像鉴赏",12,8,RGB15(27,30,31),250);if(g->preview)mg_blit(g->preview,0,24,256,144,24,40,208,117);launcher_text("左右切换已读差分  B返回",12,174,RGB15(21,28,30),252);return;}
 launcher_rect(0,0,256,24,RGB15(2,5,8));if(g->cat)snprintf(s,sizeof s,"BACKGROUND / 背景图");else snprintf(s,sizeof s,"EVENT  CH.%02d",g->chapter);launcher_text(s,8,4,RGB15(25,29,30),250);
 for(int n=0;n<16;n++){int k=g->page*16+n;if(k>=g->total)break;int x=7+(n%4)*63,y=31+(n/4)*33;launcher_rect(x,y,57,30,RGB15(3,6,9));if(g->thumb[n])mg_blit(g->thumb[n],0,0,55,28,x+1,y+1,55,28);else launcher_text("?",x+24,y+6,RGB15(12,16,20),x+53);if(k==g->cursor){u16 c=RGB15(8,28,30);launcher_rect(x-1,y-1,59,1,c);launcher_rect(x-1,y+30,59,1,c);launcher_rect(x-1,y,1,30,c);launcher_rect(x+57,y,1,30,c);}}
 snprintf(s,sizeof s,g->cat?"L/R翻页 X分类 Y翻页 %d/%d":"L/R章节 X分类 Y翻页 %d/%d",g->page+1,(g->total+15)/16);launcher_text(s,6,165,RGB15(18,25,27),253);launcher_text("十字键选择 A查看 B返回",6,179,RGB15(22,29,30),253);
}
static void cg34_select(cpymo_engine* e,int k){Cg34* g=mahoyo_cg;if(k<0||k>=g->total)return;g->cursor=k;g->variation=g->groups[k];cg34_preview(e);}
static void cg34_open(cpymo_engine* e){Cg34* g=mahoyo_cg;if(g->total&&g->items[g->variation].unlocked){g->view=true;nds_mahoyo_menu_sound(e,1);}else nds_mahoyo_menu_sound(e,2);}
static error_t cg34_update(cpymo_engine* e,void* data,float dt){(void)dt;Cg34* g=data;unsigned d=keysDown();
 if(d&KEY_B){nds_mahoyo_menu_sound(e,2);if(g->view)g->view=false;else{cpymo_ui_exit(e);return 0;}}
 else if(g->view){if(d&(KEY_LEFT|KEY_RIGHT|KEY_A)){g->variation=cg34_variant(g,d&KEY_LEFT?-1:1);cg34_preview(e);nds_mahoyo_menu_sound(e,0);}}
 else if(d&(KEY_L|KEY_R)){if(g->cat){int pages=(g->total+15)/16;if(!pages)pages=1;g->page=(g->page+(d&KEY_L?-1:1)+pages)%pages;cg34_page(e);}else{g->chapter=(g->chapter+(d&KEY_L?12:14))%14+1;cg34_filter(e);}nds_mahoyo_menu_sound(e,0);}
 else if(d&KEY_X){g->cat^=1;cg34_filter(e);nds_mahoyo_menu_sound(e,0);}
 else if(d&KEY_Y){g->page=(g->page+1)%((g->total+15)/16? (g->total+15)/16:1);cg34_page(e);nds_mahoyo_menu_sound(e,0);}
 else if(d&KEY_A)cg34_open(e);
 else if(d&(KEY_LEFT|KEY_RIGHT|KEY_UP|KEY_DOWN)){int delta=d&KEY_LEFT?-1:d&KEY_RIGHT?1:d&KEY_UP?-4:4;int k=g->cursor+delta;if(g->total)k=(k+g->total)%g->total;if(k/16!=g->page){g->page=k/16;cg34_page(e);}cg34_select(e,k);nds_mahoyo_menu_sound(e,0);}
 if(nds_touch_blocked)g->touching=false;if(!nds_touch_blocked&&(keysHeld()&KEY_TOUCH)){touchPosition p;touchRead(&p);g->tx=p.px;g->ty=p.py;g->touching=true;}
 if((keysUp()&KEY_TOUCH)&&g->touching){g->touching=false;int x=g->tx,y=g->ty;if(g->view){if(y>=168)g->view=false;else{g->variation=cg34_variant(g,x<128?-1:1);cg34_preview(e);}}else if(y>=31&&y<163){int k=g->page*16+(y-31)/33*4+(x-7)/63;if(x>=7&&k<g->total){if(k==g->cursor)cg34_open(e);else cg34_select(e,k);}}else if(y<24){g->cat^=1;cg34_filter(e);}else if(y>=177){cpymo_ui_exit(e);return 0;}else if(y>=163){g->page=(g->page+1)%((g->total+15)/16?(g->total+15)/16:1);cg34_page(e);}}
 if(d||keysUp()&KEY_TOUCH){cg34_stats();cpymo_engine_request_redraw(e);}return 0;
}
static void cg34_delete(cpymo_engine* e,void* data){(void)e;Cg34* g=data;cg34_free(&g->bg);cg34_free(&g->preview);for(int i=0;i<16;i++)cg34_free(g->thumb+i);mahoyo_cg=NULL;mahoyo_cg_state[1]=0;nds_aux_refresh();}
error_t nds_mahoyo_cg_enter(cpymo_engine* e){if(mahoyo_cg)return 0;Cg34* g=NULL;error_t err=cpymo_ui_enter((void**)&g,e,sizeof *g,cg34_update,cg34_upper,cg34_delete);if(err)return err;memset(g,0,sizeof *g);mahoyo_cg=g;g->chapter=1;char path[512],line[4096];snprintf(path,sizeof path,"%s/nds-cache/ui/cg34.txt",e->assetloader.gamedir);FILE* f=fopen(path,"rb");if(!f){err=CPYMO_ERR_CAN_NOT_OPEN_FILE;goto failed;}
 if(!fgets(line,sizeof line,f)||strcmp(line,"MCG1\n")){fclose(f);err=CPYMO_ERR_BAD_FILE_FORMAT;goto failed;}
 while(fgets(line,sizeof line,f)){if(g->count>=CG34_MAX){err=CPYMO_ERR_BAD_FILE_FORMAT;break;}char* name=strtok(line,"\t");char* cat=strtok(NULL,"\t");char* group=strtok(NULL,"\t");char* chapter=strtok(NULL,"\t");char* flags=strtok(NULL,"\t\r\n");if(!name||!cat||!group||!chapter||strlen(name)>=16){err=CPYMO_ERR_BAD_FILE_FORMAT;break;}Cg34Item* a=g->items+g->count;strcpy(a->name,name);a->cat=atoi(cat);a->group=atoi(group);a->chapter=atoi(chapter);char flag[32];cg34_flag(flag,g->count);a->unlocked=mg_flag(e,flag);for(char* tok=flags?strtok(flags,","):NULL;tok;tok=strtok(NULL,",")){snprintf(flag,sizeof flag,"S_N%u",(unsigned)atoi(tok));if(mg_flag(e,flag))a->unlocked=true;}g->count++;}
 fclose(f);if(err)goto failed;g->bg=mg_image(e,"cg34_bg");if(!g->bg){err=CPYMO_ERR_CAN_NOT_OPEN_FILE;goto failed;}cg34_filter(e);g->ready=true;cg34_stats();cpymo_engine_request_redraw(e);return 0;
failed:cpymo_ui_exit(e);return err;}
#endif
