/* SPDX-License-Identifier: GPL-3.0-only
 * A bounded, short-lived notification surface for cooperating SDL2 apps.
 * The background Desk never takes the game's framebuffer or input. */
#include "app.h"
#include "third_party/cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
static void osd_draw(const Notif *n) {
    if(!ST.overlay)return;
    char dir[160]="/tmp/nxt-retro-desk-osd",file[200],tmp[200];mkdir(dir,0700);
    snprintf(file,sizeof file,"%s/notification.bin",dir);snprintf(tmp,sizeof tmp,"%s/notification.tmp",dir);
    Canvas *old=S.cv,*c=cv_new(W_,H_);if(!c)return;S.cv=c;g_noclip();
    int x=(int)U(3),y=(int)U(2),w=(int)U(94),h=(int)U(17.5f);
    g_rrect(c,x,y,w,h,U(1.7f),0xf51a2028);g_rrect_stroke(c,x,y,w,h,U(1.7f),1,0xff6eb7ef);
    Canvas *logo=asset_notif_icon(n->app,n->icon_key);
    if(logo)g_image(c,logo,x+U(1.6f),y+U(2.4f),U(7.2f),U(7.2f),U(1.4f),1);
    else icon(n->kind?"call":"bell",x+U(2.8f),y+U(3.6f),U(4.4f),0xff83bcff);
    char line[220];snprintf(line,sizeof line,"%s · %s",n->app,src_via_name(n->src,n->via));
    /* sender first, then app and device, as on the iPhone banner */
    txt(ui(2.4f,700),x+U(11),y+U(1.2f),w-U(14),0xffffffff,ST.priv==2?"Thông báo mới":n->from);
    txt(ui(1.65f,400),x+U(11),y+U(5.0f),w-U(14),0xffb3c3d4,line);
    text_wrap(S.cv,ui(2.0f,400),x+U(11),y+U(7.3f),w-U(14),2,0xffe4edf6,ST.priv==0?n->text:ST.priv==1?"Tin nhắn mới":"Mở Desk để xem");
    struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);uint64_t expires=(uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000+(n->kind?10000:5500);
    uint32_t header[4]={0x4e58544e,1,(uint32_t)w,(uint32_t)h};FILE *f=fopen(tmp,"wb");
    if(f){fwrite(header,1,sizeof header,f);fwrite(&expires,1,8,f);for(int j=0;j<h;j++)fwrite(c->p+(y+j)*W_+x,4,w,f);if(!ferror(f)){fclose(f);chmod(tmp,0600);rename(tmp,file);}else{fclose(f);unlink(tmp);}}
    /* NX Redux's own toast daemon owns its overlay plane; works for emulators,
       GL games and tools without wrapping their launchers or taking input. */
    const char *native=getenv("NXT_DESK_NATIVE_OSD");if(!native)native="/tmp/trimui_osd";
    if(access(native,W_OK)==0){
        static unsigned serial;char png[240],dest[400];snprintf(png,sizeof png,"%s/banner-%u.png",dir,(serial++)%2);
        Canvas *crop=cv_new(w,h);
        if(crop){for(int j=0;j<h;j++)for(int i=0;i<w;i++){uint32_t v=c->p[(y+j)*W_+x+i];unsigned a=A_(v);crop->p[j*w+i]=a?argb(a,((unsigned)R_(v)*255/a)>255?255:R_(v)*255/a,((unsigned)G_(v)*255/a)>255?255:G_(v)*255/a,((unsigned)B_(v)*255/a)>255?255:B_(v)*255/a):0;}
            if(img_save_png(crop,png)==0){
                cJSON *j=cJSON_CreateObject();cJSON_AddStringToObject(j,"type","ui");cJSON_AddStringToObject(j,"id","vn.nxtretro.desk.notification");
                cJSON_AddNumberToObject(j,"duration",n->kind?10000:5500);cJSON_AddNumberToObject(j,"size",0);
                cJSON_AddNumberToObject(j,"x",x);cJSON_AddNumberToObject(j,"y",y);cJSON_AddNumberToObject(j,"w",w);cJSON_AddNumberToObject(j,"h",h);
                cJSON_AddStringToObject(j,"message"," ");cJSON_AddStringToObject(j,"font","");cJSON_AddStringToObject(j,"bg",png);cJSON_AddStringToObject(j,"icon","");cJSON_AddNumberToObject(j,"fontsize",24);cJSON_AddStringToObject(j,"fontcolor","FFFFFFFF");
                char *json=cJSON_PrintUnformatted(j);snprintf(dest,sizeof dest,"%s/osd_toast_msg",native);
                FILE *out=fopen(dest,"w");bool ok=false;if(out){ok=json&&fputs(json,out)>=0;fclose(out);}fprintf(stderr,"Desk OSD: native toast %s\n",ok?"sent":"write failed");free(json);cJSON_Delete(j);
            }cv_free(crop);
        }
    }else fprintf(stderr,"Desk OSD: NX toast daemon directory unavailable; SDL fallback only\n");
    S.cv=old;cv_free(c);
}
static Notif osd_pending;static bool osd_waiting;static uint32_t osd_due;
void osd_publish(const Notif *n){if(!ST.overlay)return;osd_pending=*n;osd_due=now_ms()+350;osd_waiting=true;if(!n->icon_key[0]||asset_image(n->icon_key)){osd_waiting=false;osd_draw(n);}}
void osd_tick(void){if(osd_waiting&&(asset_image(osd_pending.icon_key)||(int32_t)(now_ms()-osd_due)>=0)){osd_waiting=false;osd_draw(&osd_pending);}}
int osd_wait_ms(void){return osd_waiting?100:1000;}
void osd_asset_ready(const char *key){if(osd_waiting&&!strcmp(key,osd_pending.icon_key))osd_tick();}
bool osd_install(bool enable) {
    char script[600];snprintf(script,sizeof script,"%s/../overlay-setup.sh",S.res);
    pid_t pid=fork();if(pid==0){execl("/bin/sh","sh",script,enable&&access("/tmp/trimui_osd",W_OK)!=0?"enable":"disable",(char*)NULL);_exit(127);}if(pid<0)return false;
    int st;return waitpid(pid,&st,0)>0&&WIFEXITED(st)&&WEXITSTATUS(st)==0;
}

void osd_test(void){if(!ST.overlay){toast("Bật thông báo nổi trước khi bấm Y kiểm tra");return;}Notif n={.src=SRC_PC};snprintf(n.app,sizeof n.app,"NXT Desk");snprintf(n.from,sizeof n.from,"Kiểm tra banner NXT Desk");snprintf(n.text,sizeof n.text,"NXT Desk · cuộc gọi và tin nhắn · không chiếm nút bấm");osd_publish(&n);}
