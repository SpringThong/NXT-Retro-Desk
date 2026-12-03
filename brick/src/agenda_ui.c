/* SPDX-License-Identifier: GPL-3.0-only — paged agenda and task details. */
#include "app.h"
#include <stdio.h>
#include <string.h>
static int selected_kind,selected_row;
static CalEvent detail_event;static CalNote detail_task;
static CalEvent ev[CAL_MAX];static CalNote task[CAL_NOTE_MAX];
static char lines[100][512],last_text[6000];static int line_count;static float last_width;
static const char *next_char(const char *p){unsigned char c=*p;if(!c)return p;unsigned n=c<0x80?1:c<0xe0?2:c<0xf0?3:4;while(n--&&*p)p++;return p;}
static void wrap(const char *text,float width){
 if(!strcmp(text,last_text)&&width==last_width)return;
 snprintf(last_text,sizeof last_text,"%s",text);last_width=width;line_count=0;const char *p=text;
 while(*p && line_count<100){
  const char *start=p,*end=p,*space=NULL;char buf[512];
  while(*end && *end!='\n'){
   const char *q=next_char(end);size_t n=q-start;if(n>=sizeof buf)break;
   memcpy(buf,start,n);buf[n]=0;
   if(text_w(ui(2.1f,400),buf)>width && end>start)break;
   if(*end==' ')space=end;end=q;
  }
  if(*end && *end!='\n' && space && space>start)end=space;
  size_t n=end-start;if(n>=512)n=511;memcpy(lines[line_count],start,n);lines[line_count++][n]=0;
  p=end;if(*p=='\n')p++;else while(*p==' ')p++;
  if(p==start && *p)p=next_char(p);
 }
 if(!line_count){strcpy(lines[0],"Không có mô tả thêm");line_count=1;}
}
static void hint(float x,float y,float w,const char *text){txt(ui(1.75f,400),x,y,w,T()->mut,text);}
void agenda_sheet_draw(float x,float y,float w,bool draw,float *height){
 float top=y;const Theme *t=T();*height=U(49);if(!draw)return;
 int ne=cal_events(ev,CAL_MAX),nt=0;Sheet *sh=&S.sh;sh->ni=0;
 if(sh->type==SH_AGENDA){
  const char *name=sh->ni?"Google Tasks":"Google Calendar";int n=sh->ni?nt:ne;
  char title[180];snprintf(title,sizeof title,"%s · %d mục",name,n);txt(ui(3,700),x,y,w,t->ink,title);y+=U(5.3f);
  char sync[200];cal_sync_line(sync,sizeof sync);hint(x,y,w,sync);y+=U(3.2f);hint(x,y,w,cal_source_status(sh->ni));y+=U(3.2f);
  if(sh->i>=n)sh->i=n?n-1:0;
  if(!n){text_wrap(S.cv,ui(2.2f,400),x,y+U(2),w,3,t->mut,sh->ni?"Chưa có công việc. Kết nối Google Tasks trong app Android, rồi bấm Y để tải lại.":"Chưa có lịch hẹn. Cấp quyền Lịch và bật đồng bộ tài khoản Google trên Android.");}
  int first=sh->i/4*4;
  for(int i=first;i<n && i<first+4;i++){
   float h=U(7.1f);if(i==sh->i)focus(x,y,w,h,U(1));
   const char *label=sh->ni?task[i].n:ev[i].n;
   txt(ui(2.15f,600),x+U(1.4f),y+U(.7f),w-U(2.8f),t->ink,label);
   char meta[250],day[32],hm_[8];
   if(sh->ni)snprintf(meta,sizeof meta,"%s · %s%s%s",task[i].done?"Đã hoàn thành":"Chưa hoàn thành",task[i].due[0]?task[i].due:"Không hạn",task[i].app[0]?" · ":"",task[i].app);
   else snprintf(meta,sizeof meta,"%s · %s · %s",dshort(ev[i].t,day),ev[i].all_day?"Cả ngày":hm(ev[i].t,hm_),ev[i].w[0]?ev[i].w:ev[i].cal);
   txt(ui(1.7f,400),x+U(1.4f),y+U(3.8f),w-U(2.8f),t->mut,meta);y+=h+U(.7f);
  }
  y+=U(32)-(n-first<4?(n-first)*U(7.8f):4*U(7.8f));
  hint(x,y+U(1),w,"↑↓ Chọn · A Chi tiết · Y Đồng bộ · B Đóng");
 }else{
  
  char body[6000],meta[600],date[64];
  if(sh->ni){CalNote *no=&detail_task;snprintf(meta,sizeof meta,"%s · %s · %s",no->done?"Đã hoàn thành":"Chưa hoàn thành",no->due[0]?no->due:"Không hạn",no->app);snprintf(body,sizeof body,"%s\n\n%s",meta,no->body);}
  else{CalEvent *e=&detail_event;struct tm tm_;localtime_r(&e->t,&tm_);strftime(date,sizeof date,"%d/%m/%Y %H:%M",&tm_);snprintf(body,sizeof body,"%s%s\n\n%s\n\n%s",date,e->all_day?" · Cả ngày":"",e->w[0]?e->w:"Chưa có địa điểm",e->cal);}
  txt(ui(2.5f,700),x,y,w,t->ink,sh->ni?detail_task.n:detail_event.n);y+=U(5);
  wrap(body,w);
  int pages=(line_count+8)/9;if(sh->danger>=pages)sh->danger=pages-1;
  for(int i=sh->danger*9;i<line_count && i<(sh->danger+1)*9;i++){txt(ui(2.1f,400),x,y,w,t->ink,lines[i]);y+=U(3.3f);}
  char footer[120];snprintf(footer,sizeof footer,"↑↓ Trang %d/%d · B Danh sách · sửa trong app Google",sh->danger+1,pages);
  hint(x,top+U(43),w,footer);
 }
}
bool agenda_sheet_key(Key k){
 Sheet *sh=&S.sh;if(sh->type!=SH_AGENDA&&sh->type!=SH_ENTRY)return false;
 if(k==K_B){if(sh->type==SH_ENTRY){sheet_open(SH_AGENDA);S.sh.ni=selected_kind;S.sh.i=selected_row;}else sheet_close();return true;}
 if(sh->type==SH_ENTRY){int pages=(line_count+8)/9;if(k==K_UP && sh->danger>0)sh->danger--;if(k==K_DOWN && sh->danger+1<pages)sh->danger++;dirty();return true;}
 sh->ni=0;
 int n=sh->ni?cal_notes(task,CAL_NOTE_MAX):cal_events(ev,CAL_MAX);
 if(n && k==K_DOWN)sh->i=(sh->i+1)%n;if(n && k==K_UP)sh->i=(sh->i+n-1)%n;
 if(k==K_A && n){selected_kind=sh->ni;selected_row=sh->i;if(sh->ni)detail_task=task[sh->i];else detail_event=ev[sh->i];sheet_open(SH_ENTRY);S.sh.ni=selected_kind;S.sh.i=selected_row;last_text[0]=0;}
 if(k==K_Y){if(S.ph[0].on){link_send(SRC_AND,"{\"t\":\"cal_request\"}");toast("Đang yêu cầu Android đồng bộ lịch");}else toast("Android chưa kết nối · đang xem bản lưu");}
 dirty();return true;
}
