/* SPDX-License-Identifier: GPL-3.0-only — Android calendar / Tasks snapshots. */
#include "app.h"
#include "third_party/cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
static CalEvent events[CAL_MAX];static CalNote notes[CAL_NOTE_MAX];
static int event_count,note_count;static time_t events_at,notes_at;
static char source[64],calendar_status[200],tasks_status[200];
static const char *str(cJSON *o,const char *key,const char *fallback){cJSON *v=cJSON_GetObjectItem(o,key);return cJSON_IsString(v)?v->valuestring:fallback;}
static double jnumber(cJSON *o,const char *key,double fallback){cJSON *v=cJSON_GetObjectItem(o,key);return cJSON_IsNumber(v)&&isfinite(v->valuedouble)?v->valuedouble:fallback;}
static void copy(char *to,size_t cap,const char *from){snprintf(to,cap,"%s",from);size_t n=strlen(to);if(n==cap-1){size_t i=n;while(i && ((unsigned char)to[i-1]&0xc0)==0x80)i--;if(i){unsigned char lead=to[i-1];unsigned bytes=lead>=0xf0?4:lead>=0xe0?3:lead>=0xc0?2:1;if(n-(i-1)<bytes)to[i-1]=0;}}}
static cJSON *snapshot(void) {
 cJSON *j=cJSON_CreateObject(),*ea=cJSON_AddArrayToObject(j,"events"),*na=cJSON_AddArrayToObject(j,"notes");
 cJSON_AddNumberToObject(j,"v",2);cJSON_AddStringToObject(j,"from",source);
 cJSON_AddNumberToObject(j,"events_at",events_at);cJSON_AddNumberToObject(j,"notes_at",notes_at);
 cJSON_AddStringToObject(j,"calendar_status",calendar_status);cJSON_AddStringToObject(j,"tasks_status",tasks_status);
 for(int i=0;i<event_count;i++){CalEvent *e=&events[i];cJSON *o=cJSON_CreateObject();cJSON_AddNumberToObject(o,"t",e->t);cJSON_AddNumberToObject(o,"end",e->end);cJSON_AddBoolToObject(o,"all_day",e->all_day);cJSON_AddStringToObject(o,"n",e->n);cJSON_AddStringToObject(o,"w",e->w);cJSON_AddStringToObject(o,"cal",e->cal);cJSON_AddStringToObject(o,"id",e->id);cJSON_AddItemToArray(ea,o);}
 for(int i=0;i<note_count;i++){CalNote *n=&notes[i];cJSON *o=cJSON_CreateObject();cJSON_AddStringToObject(o,"n",n->n);cJSON_AddStringToObject(o,"body",n->body);cJSON_AddStringToObject(o,"due",n->due);cJSON_AddStringToObject(o,"app",n->app);cJSON_AddStringToObject(o,"id",n->id);cJSON_AddBoolToObject(o,"done",n->done);cJSON_AddItemToArray(na,o);}
 return j;
}
static void save(void) {
 cJSON *j=snapshot();char *text=cJSON_PrintUnformatted(j);cJSON_Delete(j);if(!text)return;
 char path[700],tmp[710];snprintf(path,sizeof path,"%s/agenda-v2.json",S.data);snprintf(tmp,sizeof tmp,"%s.tmp",path);
 FILE *f=fopen(tmp,"wb");if(f){bool ok=fputs(text,f)>=0;if(fclose(f))ok=false;if(ok)rename(tmp,path);else unlink(tmp);}free(text);
}
static bool ingest_events(cJSON *a) {
 if(!cJSON_IsArray(a))return false;
 CalEvent next[CAL_MAX]={0};int n=0;cJSON *o;
 cJSON_ArrayForEach(o,a){if(n>=CAL_MAX)break;double at=jnumber(o,"t",0);if(!cJSON_IsObject(o)||at<=0||at>32503680000.)return false;
  CalEvent *e=&next[n++];e->t=(time_t)at;e->end=(time_t)jnumber(o,"end",at+3600);e->all_day=cJSON_IsTrue(cJSON_GetObjectItem(o,"all_day"));
  copy(e->n,sizeof e->n,str(o,"n","Không có tiêu đề"));copy(e->w,sizeof e->w,str(o,"w",""));copy(e->cal,sizeof e->cal,str(o,"cal","Google Calendar"));copy(e->id,sizeof e->id,str(o,"id",""));
 }
 memcpy(events,next,sizeof next);event_count=n;return true;
}
static bool ingest_notes(cJSON *a) {
 if(!cJSON_IsArray(a))return false;
 CalNote *next=calloc(CAL_NOTE_MAX,sizeof *next);if(!next)return false;int n=0;cJSON *o;
 cJSON_ArrayForEach(o,a){if(n>=CAL_NOTE_MAX)break;if(!cJSON_IsObject(o)){free(next);return false;}CalNote *v=&next[n++];
  copy(v->n,sizeof v->n,str(o,"n","Công việc"));copy(v->body,sizeof v->body,str(o,"body",""));copy(v->due,sizeof v->due,str(o,"due",""));copy(v->app,sizeof v->app,str(o,"app","Google Tasks"));copy(v->id,sizeof v->id,str(o,"id",""));v->done=cJSON_IsTrue(cJSON_GetObjectItem(o,"done"));
 }
 memcpy(notes,next,CAL_NOTE_MAX*sizeof *next);free(next);note_count=n;return true;
}
static void ingest(cJSON *j,const char *from,bool persist) {
 bool changed=false;
 if(ingest_events(cJSON_GetObjectItem(j,"events"))){events_at=(time_t)jnumber(j,"events_at",time(NULL));changed=true;}
 if(ingest_notes(cJSON_GetObjectItem(j,"notes"))){notes_at=(time_t)jnumber(j,"notes_at",time(NULL));changed=true;}
 if(cJSON_IsString(cJSON_GetObjectItem(j,"calendar_status"))){copy(calendar_status,sizeof calendar_status,str(j,"calendar_status",""));changed=true;}
 if(cJSON_IsString(cJSON_GetObjectItem(j,"tasks_status"))){copy(tasks_status,sizeof tasks_status,str(j,"tasks_status",""));changed=true;}
 if(changed){copy(source,sizeof source,from?from:"");if(persist){save();dirty();}}
}
void cal_ingest(cJSON *j,const char *from){ingest(j,from,true);}
void cal_store(const CalEvent *e,int n,const CalNote *no,int nn,const char *from) {
 event_count=n<0?0:n>CAL_MAX?CAL_MAX:n;note_count=nn<0?0:nn>CAL_NOTE_MAX?CAL_NOTE_MAX:nn;
 if(e)memcpy(events,e,event_count*sizeof *events);if(no)memcpy(notes,no,note_count*sizeof *notes);
 events_at=notes_at=time(NULL);copy(source,sizeof source,from?from:"");save();
}
void cal_load(void) {
 char path[700];snprintf(path,sizeof path,"%s/agenda-v2.json",S.data);FILE *f=fopen(path,"rb");
 if(f){fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);if(size>0&&size<350000){char *text=malloc(size+1);if(text){if(fread(text,1,size,f)==(size_t)size){text[size]=0;cJSON *j=cJSON_Parse(text);if(j){ingest(j,str(j,"from","Android"),false);cJSON_Delete(j);}}free(text);}}fclose(f);return;}
 /* Legacy cache is read with its original layout, never with the larger v2 structs. */
 typedef struct{time_t t;char n[96],w[96],cal[48];int src;}OldEvent;
 typedef struct{char n[96],due[32],app[32];int src,done;}OldNote;
 snprintf(path,sizeof path,"%s/agenda.bin",S.data);f=fopen(path,"rb");if(!f)return;
 int n=0,nn=0;OldEvent old[32];OldNote no[16];time_t at=0;char from[65]={0};
 bool ok=fread(&n,4,1,f)==1&&n>=0&&n<=32&&fread(old,sizeof *old,n,f)==(size_t)n&&fread(&nn,4,1,f)==1&&nn>=0&&nn<=16&&fread(no,sizeof *no,nn,f)==(size_t)nn&&fread(&at,sizeof at,1,f)==1&&fread(from,1,64,f)==64;fclose(f);if(!ok)return;
 for(int i=0;i<n;i++){old[i].n[95]=old[i].w[95]=old[i].cal[47]=0;events[i]=(CalEvent){.t=old[i].t,.end=old[i].t+3600};copy(events[i].n,sizeof events[i].n,old[i].n);copy(events[i].w,sizeof events[i].w,old[i].w);copy(events[i].cal,sizeof events[i].cal,old[i].cal);}
 for(int i=0;i<nn;i++){no[i].n[95]=no[i].due[31]=no[i].app[31]=0;notes[i]=(CalNote){.done=no[i].done};copy(notes[i].n,sizeof notes[i].n,no[i].n);copy(notes[i].due,sizeof notes[i].due,no[i].due);copy(notes[i].app,sizeof notes[i].app,no[i].app);}
 event_count=n;note_count=nn;events_at=notes_at=at;copy(source,sizeof source,from);save();
}
bool cal_has_sync(void){return events_at||notes_at;}
int cal_events(CalEvent *out,int max){int n=0;time_t now=time(NULL);for(int i=0;i<event_count&&n<max;i++)if(events[i].end>now || (!events[i].end&&events[i].t>now-3600))out[n++]=events[i];for(int i=1;i<n;i++){CalEvent v=out[i];int k=i-1;while(k>=0&&out[k].t>v.t){out[k+1]=out[k];k--;}out[k+1]=v;}return n;}
int cal_notes(CalNote *out,int max){int n=note_count<max?note_count:max;memcpy(out,notes,n*sizeof *notes);return n;}
const char *cal_sync_line(char *b,size_t n){char h[8];time_t at=events_at>notes_at?events_at:notes_at;if(!at)snprintf(b,n,"Cấp quyền Lịch trong app Android");else snprintf(b,n,"%s · bản lưu %s · %s",source[0]?source:"Android",hm(at,h),S.ph[0].on?"đang nối":"ngoại tuyến");return b;}
const char *next_event(char *b,size_t n){CalEvent e[CAL_MAX];int count=cal_events(e,CAL_MAX);char day[32],h[8];if(count){dshort(e[0].t,day);snprintf(b,n,"%s %s · %s",day,e[0].all_day?"Cả ngày":hm(e[0].t,h),e[0].n);}else snprintf(b,n,"Không có lịch hẹn");return b;}

const char *cal_source_status(int kind){return kind?(tasks_status[0]?tasks_status:"Kết nối Google Tasks trong app Android"):(calendar_status[0]?calendar_status:"Cấp quyền đọc lịch Google trong app Android");}
