/* SPDX-License-Identifier: GPL-3.0-only — user-triggered stable OTA, no polling. */
#include "app.h"
#include "update_install.h"
#include "third_party/cJSON.h"
#include <sys/stat.h>
#include <unistd.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern void exit_now(int);
enum{IDLE,CHECKING,CURRENT,AVAILABLE,DOWNLOADING,READY,ERROR};
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static int state;static char status[220]="Bấm A để kiểm tra phiên bản mới",version[40],url[1200],sha[65],file[650];static long expected_size;static int latest_build;
static void set(int next,const char*text){fprintf(stderr,"OTA [%d]: %s\n",next,text);pthread_mutex_lock(&lock);state=next;snprintf(status,sizeof status,"%s",text);pthread_mutex_unlock(&lock);app_lock();dirty();app_unlock();}
static const char*str(cJSON*j,const char*k){cJSON*v=cJSON_GetObjectItemCaseSensitive(j,k);return cJSON_IsString(v)?v->valuestring:"";}
static void*worker(void*arg){
 int download=(int)(intptr_t)arg;
 if(!download){char*body=NULL;size_t n=0;const char*endpoint="https://raw.githubusercontent.com/SpringThong/NXT-Retro-Desk/main/ota/manifest.json";
#ifdef HOST
  if(getenv("NXT_DESK_OTA_URL"))endpoint=getenv("NXT_DESK_OTA_URL");
#endif
  if(http_get(endpoint,&body,&n,20)!=200||n>65536){free(body);set(ERROR,"Chưa tải được thông tin · kiểm tra Wi-Fi và giờ máy");return NULL;}
  cJSON*j=cJSON_Parse(body);free(body);cJSON*schema=cJSON_GetObjectItem(j,"schema"),*build=cJSON_GetObjectItem(j,"build"),*packages=cJSON_GetObjectItem(j,"packages"),*asset=cJSON_GetObjectItem(packages,desk_rom()),*size=cJSON_GetObjectItem(asset,"size");
  const char*v=str(j,"version"),*u=str(asset,"url"),*s=str(asset,"sha256");int valid=j&&cJSON_IsNumber(schema)&&schema->valueint==1&&cJSON_IsNumber(build)&&build->valuedouble>=0&&build->valuedouble<1000000000&&*v&&strlen(v)<sizeof version&&strlen(u)<sizeof url&&strlen(s)==64&&cJSON_IsNumber(size)&&size->valuedouble>0&&size->valuedouble<=(64u<<20);
  const char*prefix="https://github.com/SpringThong/NXT-Retro-Desk/releases/download/";valid=valid&&!strncmp(u,prefix,strlen(prefix));
#ifdef HOST
  if(getenv("NXT_DESK_OTA_URL")&&j&&strlen(s)==64&&cJSON_IsNumber(size)&&!strncmp(u,"http://127.0.0.1:",17))valid=1;
#endif
  for(int i=0;i<64&&valid;i++)if(!isxdigit((unsigned char)s[i])||isupper((unsigned char)s[i]))valid=0;
  if(!valid){cJSON_Delete(j);set(ERROR,"Thông tin cập nhật không hợp lệ · chưa thay đổi ứng dụng");return NULL;}
  pthread_mutex_lock(&lock);snprintf(version,sizeof version,"%s",v);snprintf(url,sizeof url,"%s",u);snprintf(sha,sizeof sha,"%s",s);expected_size=(long)size->valuedouble;latest_build=build->valueint;pthread_mutex_unlock(&lock);cJSON_Delete(j);
  set(latest_build>DESK_BUILD?AVAILABLE:CURRENT,latest_build>DESK_BUILD?"Đã có bản mới · A tải gói đúng ROM":"Bạn đang dùng phiên bản mới nhất");
 }else{
  char dir[600],digest[65];snprintf(dir,sizeof dir,"%s/updates",S.data);if(mkdir(dir,0755)&&access(dir,W_OK)){set(ERROR,"Không tạo được thư mục tải cập nhật");return NULL;}
  snprintf(file,sizeof file,"%s/package.zip",dir);
  if(http_download(url,file,60)!=200){set(ERROR,"Tải thất bại · giữ nguyên app · A kiểm tra lại");return NULL;}
  struct stat st;if(stat(file,&st)||st.st_size!=expected_size||ota_sha256_file(file,digest)||strcmp(digest,sha)){unlink(file);set(ERROR,"Gói tải không khớp SHA-256 · đã hủy cài đặt");return NULL;}
  set(READY,"Gói đã xác thực · A cài đặt và mở lại Desk");
 }
 return NULL;
}
static void start(int downloading){pthread_t th;pthread_mutex_lock(&lock);if(state==CHECKING||state==DOWNLOADING){pthread_mutex_unlock(&lock);return;}state=downloading?DOWNLOADING:CHECKING;snprintf(status,sizeof status,"%s",downloading?"Đang tải · giữ Wi-Fi và nguồn điện ổn định":"Đang kiểm tra bản phát hành ổn định…");pthread_mutex_unlock(&lock);if(!pthread_create(&th,NULL,worker,(void*)(intptr_t)downloading))pthread_detach(th);else{pthread_mutex_lock(&lock);state=ERROR;snprintf(status,sizeof status,"Không khởi chạy được cập nhật");pthread_mutex_unlock(&lock);}dirty();}
static void apply(void){
 const char*root=getenv("NXT_DESK_ROOT");if(!root||!*root){toast("Cần mở Desk từ menu ứng dụng để cài OTA");return;}
 char path[650],tmp[660];snprintf(path,sizeof path,"%s/.ota-ready",root);snprintf(tmp,sizeof tmp,"%s.tmp",path);FILE*f=fopen(tmp,"w");if(!f){toast("Không ghi được yêu cầu cập nhật");return;}
 int ok=fprintf(f,"%s\n%s\n%s\n",file,sha,desk_rom())>0;if(fclose(f))ok=0;if(!ok||rename(tmp,path)){unlink(tmp);toast("Chưa cài OTA · không ghi được thẻ nhớ");return;}exit_now(0);
}
void ota_sheet_key(Key k){if(k==K_A){pthread_mutex_lock(&lock);int s=state;pthread_mutex_unlock(&lock);if(s==READY)sheet_confirm("Cài cập nhật OTA?","Desk sẽ tắt, kiểm tra và cài gói mới rồi mở lại. Cấu hình và ghép đôi được giữ lại.","Cài và mở lại",0,apply);else if(s==AVAILABLE)start(1);else if(s!=CHECKING&&s!=DOWNLOADING)start(0);}if(k==K_Y)start(0);}
void ota_sheet_draw(float x,float y,float w,bool draw,float*height){
 *height=U(37);if(!draw)return;const Theme*t=T();char line[240],latest[40],text[220];pthread_mutex_lock(&lock);snprintf(text,sizeof text,"%s",status);snprintf(latest,sizeof latest,"%s",version);int s=state;pthread_mutex_unlock(&lock);
 txt(ui(3,700),x,y,w,t->ink,"Cập nhật OTA · NXT Desk");y+=U(6);
 snprintf(line,sizeof line,"Đang dùng: %s Public · %s",DESK_VERSION,!strcmp(desk_rom(),"stock")?"Stock":"NX Redux");txt(ui(2.1f,600),x,y,w,t->ink,line);y+=U(4.5f);
 if(latest[0]){snprintf(line,sizeof line,"Bản trên GitHub: %s",latest);txt(ui(2,400),x,y,w,t->mut,line);y+=U(4);}
 y+=text_wrap(S.cv,ui(2.2f,600),x,y,w,3,s==ERROR?t->warn:t->ac,text)+U(3);
 y+=text_wrap(S.cv,ui(1.85f,400),x,y,w,3,t->mut,"Tải đúng gói NX Redux hoặc Stock, xác thực SHA-256 rồi cài. Bản trước được sao lưu; dữ liệu người dùng giữ riêng.")+U(2);
 text_wrap(S.cv,ui(1.8f,400),x,y,w,2,t->mut,"Nếu bản mới yêu cầu EXE/APK mới, tải bộ nhận tương ứng trong GitHub Releases.");y+=U(7);
 txt(ui(1.85f,400),x,y,w,t->mut,"A: Kiểm tra / Tải / Cài · Y: Kiểm tra lại · B: Cài đặt");
}
