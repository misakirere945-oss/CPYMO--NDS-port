/* Blue stylus feedback on the physical lower LCD, independent of VN redraws.
 * AGPL-3.0-or-later. No assets, heap, file I/O or input mutations.
 * Restore prior marks BEFORE any UI capture/game drawing, then paint AFTER
 * publishing both LCDs. Each touched pixel is recorded once per frame. */
#ifndef MAHOYO_TOUCH_RIPPLE_NDS_H
#define MAHOYO_TOUCH_RIPPLE_NDS_H
#include <stdint.h>
#include <stdbool.h>
#define MAHOYO_RIPPLE_MS 360u
#define MAHOYO_RIPPLE_PIXELS 1024u
typedef struct {
 volatile uint16_t *target;
 uint16_t index[MAHOYO_RIPPLE_PIXELS],under[MAHOYO_RIPPLE_PIXELS];
 unsigned count,began;int x,y;bool active;
} MahoyoTouchRipple;
static MahoyoTouchRipple touch_ripple;
/* magic, active, tap starts, painted frames, restored frames, current pixels,
   peak pixels, age ms, x, y, expired, overflow, last/max draw us, canceled */
volatile unsigned mahoyo_ripple_state[16]={0x52504c31};
static void mh_ripple_restore(void){
 if(touch_ripple.target&&touch_ripple.count){
  for(unsigned i=0;i<touch_ripple.count;i++)touch_ripple.target[touch_ripple.index[i]]=touch_ripple.under[i];
  mahoyo_ripple_state[4]++;
 }
 touch_ripple.target=NULL;touch_ripple.count=0;mahoyo_ripple_state[5]=0;
}
static void mh_ripple_cancel(void){
 mh_ripple_restore();if(touch_ripple.active)mahoyo_ripple_state[14]++;
 touch_ripple.active=false;mahoyo_ripple_state[1]=0;
}
static void mh_ripple_start(int x,int y,unsigned now){
 if(x<0||x>=256||y<0||y>=192)return;
 mh_ripple_restore();touch_ripple.x=x;touch_ripple.y=y;touch_ripple.began=now;touch_ripple.active=true;
 mahoyo_ripple_state[1]=1;mahoyo_ripple_state[2]++;mahoyo_ripple_state[7]=0;mahoyo_ripple_state[8]=x;mahoyo_ripple_state[9]=y;
}
static uint16_t mh_ripple_mix(uint16_t dst,unsigned r,unsigned g,unsigned b,unsigned a){
 unsigned rr=((dst&31u)*(32-a)+r*a+16)>>5;
 unsigned gg=(((dst>>5)&31u)*(32-a)+g*a+16)>>5;
 unsigned bb=(((dst>>10)&31u)*(32-a)+b*a+16)>>5;
 return (uint16_t)(0x8000u|rr|(gg<<5)|(bb<<10));
}
static void mh_ripple_draw(volatile uint16_t* dst,unsigned now){
 /* Also safe if called twice without a new game frame in between. */
 mh_ripple_restore();if(!touch_ripple.active||!dst)return;
 unsigned age=now-touch_ripple.began;mahoyo_ripple_state[7]=age;
 if(age>=MAHOYO_RIPPLE_MS){touch_ripple.active=false;mahoyo_ripple_state[1]=0;mahoyo_ripple_state[10]++;return;}
 int radius=3+(int)(age*20/MAHOYO_RIPPLE_MS),inside=radius*3/5;
 int edge=radius+2;unsigned alpha=22u*(MAHOYO_RIPPLE_MS-age)/MAHOYO_RIPPLE_MS;
 int left=touch_ripple.x-edge,right=touch_ripple.x+edge,top=touch_ripple.y-edge,bottom=touch_ripple.y+edge;
 if(left<0)left=0;if(right>255)right=255;if(top<0)top=0;if(bottom>191)bottom=191;
 touch_ripple.target=dst;
 for(int y=top;y<=bottom;y++)for(int x=left;x<=right;x++){
  int dx=x-touch_ripple.x,dy=y-touch_ripple.y,d=dx*dx+dy*dy;unsigned a=0;
  if(d>=(radius-1)*(radius-1)&&d<=(radius+1)*(radius+1))a=alpha;
  else if(d>=(radius-2)*(radius-2)&&d<=(radius+2)*(radius+2))a=alpha/3;
  else if(inside>=2&&d>=(inside-1)*(inside-1)&&d<=inside*inside)a=alpha/2;
  if(!a)continue;
  unsigned n=touch_ripple.count;
  if(n>=MAHOYO_RIPPLE_PIXELS){mahoyo_ripple_state[11]++;continue;}
  unsigned index=(unsigned)y*256+(unsigned)x;uint16_t old=dst[index];
  touch_ripple.index[n]=(uint16_t)index;touch_ripple.under[n]=old;touch_ripple.count=n+1;
  dst[index]=mh_ripple_mix(old,3,20,31,a);
 }
 mahoyo_ripple_state[3]++;mahoyo_ripple_state[5]=touch_ripple.count;
 if(touch_ripple.count>mahoyo_ripple_state[6])mahoyo_ripple_state[6]=touch_ripple.count;
}
#endif
