// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The port on a PC: the engine, SDL's sources and components/sdlpop/port as on
// the badge, with a clock of its own, and a script of key presses in place of
// the badge. No window and no sound: "shot NAME" writes a picture. See build.sh.
// The script's words are in step().

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <unistd.h>
#include <dlfcn.h>
#include "bsp/input.h"
#include "badge_hid_host.h"
#include "esp_timer.h"
#include "tpk_audio.h"
#include "tpk_display.h"
#include "tpk_crashlog.h"
#include "pop_port.h"
void pop_events_push_quit(void);
badge_hid_state_t h_pad; int h_lock;
static int64_t now_us=1000000, audio_us=1000000, gap_from; static long maxgap;
long long h_ms(void){return now_us/1000;}
int64_t esp_timer_get_time(void){return now_us+=2;}
struct hq{int sz,n,head,cnt;char*b;};
QueueHandle_t xQueueCreate(int n,int sz){struct hq*q=calloc(1,sizeof*q);q->sz=sz;q->n=n;q->b=calloc(n,sz);return q;}
void vQueueDelete(QueueHandle_t q){free(q->b);free(q);}
int xQueueReceive(QueueHandle_t q,void*e,TickType_t t){if(!q->cnt)return 0;memcpy(e,q->b+q->head*q->sz,q->sz);q->head=(q->head+1)%q->n;q->cnt--;return 1;}
int xQueueSend(QueueHandle_t q,const void*e,TickType_t t){if(q->cnt==q->n){fprintf(stderr,"H queue full\n");return 0;}memcpy(q->b+(q->head+q->cnt)%q->n*q->sz,e,q->sz);q->cnt++;return 1;}
int uxQueueMessagesWaiting(QueueHandle_t q){return q->cnt;}
static QueueHandle_t bq;
esp_err_t bsp_input_get_queue(QueueHandle_t*q){if(!bq)bq=xQueueCreate(256,sizeof(bsp_input_event_t));*q=bq;return 0;}
// crashlog
void tpk_crashlog_progress(void){} void tpk_crashlog_pause(bool p){}
// audio
static tpk_audio_fill_cb_t fillcb; static int vol=60; static FILE*af; static long clip; static short ablk[1024];
esp_err_t tpk_audio_start(tpk_audio_fill_cb_t f){fillcb=f;audio_us=now_us;if(getenv("RAW"))af=fopen(getenv("RAW"),"wb");return getenv("NOSOUND")?-1:0;}
void tpk_audio_stop(void){fillcb=0;if(af)fclose(af);af=0;}
void tpk_audio_set_volume(int p){vol=p<0?0:p>100?100:p;fprintf(stderr,"H volume %d\n",vol);} int tpk_audio_get_volume(void){return vol;}
static void audio_run(void){while(fillcb&&audio_us<now_us){if(h_lock){fprintf(stderr,"H sleep with lock\n");return;}
  short*tmp=malloc(2048);memset(tmp,0xEE,2048);fillcb(tmp,512);if(af)fwrite(tmp,1,2048,af);free(tmp);audio_us+=512*1000000LL/44100;}}
// display
static const uint16_t*pic;static size_t pw,ph;static float asp;static unsigned npic;
esp_err_t tpk_display_init(size_t w,size_t h){return 0;} void tpk_display_set_pixel_aspect(float a){asp=a;}
uint16_t*tpk_display_alloc_buffer(size_t w,size_t h){return malloc(w*h*2);}
esp_err_t tpk_display_present_async_sized(const uint16_t*p,size_t w,size_t h,size_t s){pic=p;if(w!=pw||h!=ph)fprintf(stderr,"[%lld] H picture %zux%zu aspect %.2f\n",h_ms(),w,h,asp);pw=w;ph=h;npic++;now_us+=5000;return 0;}
bool tpk_display_picture_busy(const uint16_t*p){return 0;} void tpk_display_present_wait(void){} bool tpk_display_present_wait_ms(uint32_t m){return 1;}
static void shot(const char*n){char f[300];snprintf(f,300,"%s/%s.ppm",getenv("OUT")?getenv("OUT"):"/out",n);FILE*o=fopen(f,"wb");if(!o||!pic)return;fprintf(o,"P6 %zu %zu 255\n",pw,ph);for(size_t i=0;i<pw*ph;i++){int c=pic[i];unsigned char r[3]={(c>>11)<<3,((c>>5)&63)<<2,(c&31)<<3};fwrite(r,1,3,o);}fclose(o);}
void host_shot(const char*n){shot(n);}
void pop_tanmatsu_leave(void){pop_events_push_quit();}
void pop_tanmatsu_quit(void){tpk_audio_stop();fprintf(stderr,"H quit pics %u\n",npic);exit(0);}
// script
static struct{const char*n;int c;char ch;}K[]={{"Esc",1},{"F1",0x3b},{"F2",0x3c},{"F3",0x3d},{"F4",0x3e},{"F5",0x3f},{"F6",0x40},{"Up",BSP_INPUT_SCANCODE_ESCAPED_GREY_UP},{"Down",BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN},{"Left",BSP_INPUT_SCANCODE_ESCAPED_GREY_LEFT},{"Right",BSP_INPUT_SCANCODE_ESCAPED_GREY_RIGHT},{"Shift",0x2a},{"Ctrl",0x1d},{"Alt",0x38},{"Fn",BSP_INPUT_SCANCODE_FN},{"BS",0x0e},{"Tab",0x0f},{"Enter",0x1c},{"Space",0x39},{"`",0x29,'`'},{"-",0x0c,'-'},{"=",0x0d,'='},{"[",0x1a,'['},{"]",0x1b,']'}};
static const char*rows="1234567890\0qwertyuiop\0asdfghjkl\0zxcvbnm,./";
static int code(const char*n,char*ch){*ch=0;for(size_t i=0;i<sizeof K/sizeof*K;i++)if(!strcmp(K[i].n,n)){*ch=K[i].ch;return K[i].c;}
 if(!n[1]){static const int base[]={2,0x10,0x1e,0x2c};const char*r=rows;for(int j=0;j<4;j++){const char*p=strchr(r,n[0]);if(p){*ch=n[0];return base[j]+(p-r);}r+=strlen(r)+1;}}
 fprintf(stderr,"H no key %s\n",n);exit(3);}
static int shifted;
static void ev_key(const char*n,int down){char ch;int c=code(n,&ch);if(c==0x2a)shifted=down;bsp_input_event_t e;memset(&e,0,sizeof e);bsp_input_get_queue(&bq);
 e.type=INPUT_EVENT_TYPE_SCANCODE;e.args_scancode.scancode=c|(down?0:BSP_INPUT_SCANCODE_RELEASE_MODIFIER);xQueueSend(bq,&e,0);
 if(down&&ch){if(shifted){if(ch>='a'&&ch<='z')ch-=32;else if(ch=='=')ch='+';}memset(&e,0,sizeof e);e.type=INPUT_EVENT_TYPE_KEYBOARD;e.args_keyboard.ascii=ch;xQueueSend(bq,&e,0);}}
extern unsigned short current_level,drawn_room,hitp_curr,text_time_remaining;extern short rem_min;extern unsigned char Kid[16];extern unsigned char Guard[16];
static FILE*sf;static int64_t due;static char rel[4][16];static int nrel;static int64_t fuzz_until;static unsigned rs=12345;static int fz_held[16];
static unsigned rnd(void){return rs=rs*1103515245u+12345u,(rs>>16)&0x7fff;}
static const char*FZ[]={"Up","Down","Left","Right","Shift","Up","Left","Right","Shift","Space"};
static void step(void){static int in;if(in)return;in=1;
 if(!sf){const char*s=getenv("SCRIPT");sf=s?fopen(s,"r"):0;if(!sf){in=0;return;}}
 while(now_us>=due){
  while(nrel){ev_key(rel[--nrel],0);}
  if(now_us<fuzz_until){int i=rnd()%10;const char*k=FZ[i];fz_held[i]^=1;ev_key(k,fz_held[i]);due=now_us+30000+rnd()%250*1000;break;}
  else if(fuzz_until){fuzz_until=0;for(int i=0;i<10;i++)if(fz_held[i]){ev_key(FZ[i],0);fz_held[i]=0;}}
  char l[200],a[8][40]={0};if(!fgets(l,200,sf)){fprintf(stderr,"[%lld] H end of script\n",h_ms());tpk_audio_stop();fflush(0);_exit(0);}
  if(l[0]=='#'||l[0]=='\n')continue;int n=sscanf(l,"%39s %39s %39s %39s",a[0],a[1],a[2],a[3]);if(n<1)continue;l[strcspn(l,"\n")]=0;fprintf(stderr,"[%lld] H %s (level %d room %d kid r%d c%d,%d x%d y%d f%d a%d hp%d)\n",h_ms(),l,(short)current_level,drawn_room,Kid[9],(signed char)Kid[4],(signed char)Kid[5],Kid[1],Kid[2],Kid[0],(signed char)Kid[13],hitp_curr);
  if(!strcmp(a[0],"wait"))due=now_us+atoi(a[1])*1000LL;
  else if(!strcmp(a[0],"key")){for(int i=1;i<n;i++){ev_key(a[i],1);strcpy(rel[nrel++],a[i]);}due=now_us+60000;}
  else if(!strcmp(a[0],"tap")){ev_key(a[1],1);ev_key(a[1],0);due=now_us+100000;}
  else if(!strcmp(a[0],"down"))ev_key(a[1],1);else if(!strcmp(a[0],"up"))ev_key(a[1],0);
  else if(!strcmp(a[0],"shot"))shot(a[1]);else if(!strcmp(a[0],"fuzz")){fuzz_until=now_us+atoi(a[1])*1000LL;if(n>2)rs=atoi(a[2]);}
  else if(!strcmp(a[0],"heap")){struct mallinfo m=mallinfo();size_t(*g)(void)=dlsym(RTLD_DEFAULT,"__sanitizer_get_current_allocated_bytes");fprintf(stderr,"H heap %u\n",g?(unsigned)g():(unsigned)m.uordblks);}
  else if(!strcmp(a[0],"quit"))pop_tanmatsu_leave();
  else if(!strcmp(a[0],"abort")){_exit(0);}
  else if(!strcmp(a[0],"pad")){h_pad.device_connected=h_pad.gamepad_seen=1;gamepad_report_t*g=&h_pad.gamepad;memset(g,0,sizeof*g);g->valid=1;g->lx=g->ly=128;for(int i=1;i<n;i++){if(!strcmp(a[i],"left"))g->lx=0;if(!strcmp(a[i],"right"))g->lx=255;if(!strcmp(a[i],"up"))g->dpad_up=1;if(!strcmp(a[i],"down"))g->dpad_down=1;if(!strcmp(a[i],"x"))g->buttons.x=1;if(!strcmp(a[i],"a"))g->buttons.a=1;if(!strcmp(a[i],"y"))g->buttons.y=1;if(!strcmp(a[i],"start"))g->buttons.start=1;if(!strcmp(a[i],"lt"))g->lt=255;if(!strcmp(a[i],"gone"))h_pad.device_connected=h_pad.gamepad_seen=0;}}
  else {fprintf(stderr,"H bad line %s\n",l);exit(3);}
 }in=0;}
void vTaskDelay(TickType_t t){now_us+=t*1000LL;audio_run();step();}
extern int sdlpop_main(int,char**);extern uint32_t exe_crc,random_seed;extern uint16_t seed_was_init;
#undef main
int main(int c,char**v){setvbuf(stderr,0,_IOLBF,1<<16);static char*argv[12]={POP_GAME_DIR "/prince"};int n=1;for(int i=1;i<c&&n<11;i++)argv[n++]=v[i];
 setenv("SDLPOP_SAVE_PATH",POP_GAME_DIR,1);if(getenv("AUTORUN"))setenv("SDLPOP_SAVE_PATH",POP_GAME_DIR "/test-save",1);setenv("HOME",POP_GAME_DIR,1);exe_crc=0x504F5031;random_seed=getenv("SEED")?atoi(getenv("SEED")):1;seed_was_init=1;
 extern bool pop_autorun_load(void);extern int pop_autorun_args(const char**,int);if(getenv("AUTORUN")){pop_autorun_load();n+=pop_autorun_args((const char**)argv+1,8);fprintf(stderr,"H argc %d\n",n);}
 pop_music_prepare(44100);int r=sdlpop_main(n,argv);fprintf(stderr,"H main returned %d\n",r);return r;}
#include <stdarg.h>
int tpk_sdlog_printf(const char*f,...){va_list a;va_start(a,f);int n=vfprintf(stderr,f,a);va_end(a);return n;}
