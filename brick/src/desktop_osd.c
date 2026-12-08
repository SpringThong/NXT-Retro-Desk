/* SPDX-License-Identifier: GPL-3.0-only
 * A bounded, short-lived notification surface for cooperating SDL2 apps.
 * The background Desk never takes the game's framebuffer or input. */
#include "app.h"
#include "third_party/cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
const char *bgact_hint(const Notif *n); void bgact_arm(const Notif *n);
/* Ship one rectangle of canvas c to both in-game surfaces: the SDL overlay
   file for NXT apps and NX Redux's native toast plane. */
static void osd_send(Canvas *c,int x,int y,int w,int h,int ms){
    char dir[160]="/tmp/nxt-retro-desk-osd",file[200],tmp[200];mkdir(dir,0700);
    snprintf(file,sizeof file,"%s/notification.bin",dir);snprintf(tmp,sizeof tmp,"%s/notification.tmp",dir);
    struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);uint64_t expires=(uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000+ms;
    uint32_t header[4]={0x4e58544e,1,(uint32_t)w,(uint32_t)h};FILE *f=fopen(tmp,"wb");
    if(f){fwrite(header,1,sizeof header,f);fwrite(&expires,1,8,f);for(int j=0;j<h;j++)fwrite(c->p+(y+j)*W_+x,4,w,f);if(!ferror(f)){fclose(f);chmod(tmp,0600);rename(tmp,file);}else{fclose(f);unlink(tmp);}}
    /* NX Redux's own toast daemon owns its overlay plane; works for emulators,
       GL games and tools without wrapping their launchers or taking input. */
    const char *native=getenv("NXT_DESK_NATIVE_OSD");if(!native)native="/tmp/trimui_osd";
    if(access(native,W_OK)==0){
        static unsigned serial;char png[240],dest[400];snprintf(png,sizeof png,"%s/banner-%u.png",dir,(serial++)%3);
        Canvas *crop=cv_new(w,h);
        if(crop){for(int j=0;j<h;j++)for(int i=0;i<w;i++){uint32_t v=c->p[(y+j)*W_+x+i];unsigned a=A_(v);crop->p[j*w+i]=a?argb(a,((unsigned)R_(v)*255/a)>255?255:R_(v)*255/a,((unsigned)G_(v)*255/a)>255?255:G_(v)*255/a,((unsigned)B_(v)*255/a)>255?255:B_(v)*255/a):0;}
            if(img_save_png(crop,png)==0){
                cJSON *j=cJSON_CreateObject();cJSON_AddStringToObject(j,"type","ui");cJSON_AddStringToObject(j,"id","vn.nxtretro.desk.notification");
                cJSON_AddNumberToObject(j,"duration",ms);cJSON_AddNumberToObject(j,"size",0);
                cJSON_AddNumberToObject(j,"x",x);cJSON_AddNumberToObject(j,"y",y);cJSON_AddNumberToObject(j,"w",w);cJSON_AddNumberToObject(j,"h",h);
                cJSON_AddStringToObject(j,"message"," ");cJSON_AddStringToObject(j,"font","");cJSON_AddStringToObject(j,"bg",png);cJSON_AddStringToObject(j,"icon","");cJSON_AddNumberToObject(j,"fontsize",24);cJSON_AddStringToObject(j,"fontcolor","FFFFFFFF");
                char *json=cJSON_PrintUnformatted(j);snprintf(dest,sizeof dest,"%s/osd_toast_msg",native);
                FILE *out=fopen(dest,"w");bool ok=false;if(out){ok=json&&fputs(json,out)>=0;fclose(out);}fprintf(stderr,"Desk OSD: native toast %s\n",ok?"sent":"write failed");free(json);cJSON_Delete(j);
            }cv_free(crop);
        }
    }else fprintf(stderr,"Desk OSD: NX toast daemon directory unavailable; SDL fallback only\n");
    const char *snap=getenv("NXT_DESK_OSD_SNAPSHOT");   /* host tests: keep a PNG of what was sent */
    if(snap&&*snap){Canvas *crop=cv_new(w,h);if(crop){for(int j=0;j<h;j++)memcpy(crop->p+j*w,c->p+(y+j)*W_+x,4*(size_t)w);img_save_png(crop,snap);cv_free(crop);}}
}
static void osd_draw(const Notif *n) {
    if(!ST.overlay)return;
    const char *hint=bgact_hint(n);
    Canvas *old=S.cv,*c=cv_new(W_,H_);if(!c)return;S.cv=c;g_noclip();
    int w=(int)fminf(W_-U(6),U(110)),x=(W_-w)/2,y=(int)U(2),h=(int)U(hint?20.5f:17.5f);   /* 2.1.1: centred, capped on 16:9 */
    g_rrect(c,x,y,w,h,U(1.7f),0xf51a2028);g_rrect_stroke(c,x,y,w,h,U(1.7f),1,0xff6eb7ef);
    Canvas *logo=asset_notif_icon(n->app,n->icon_key);
    if(logo)g_image(c,logo,x+U(1.6f),y+U(2.4f),U(7.2f),U(7.2f),U(1.4f),1);
    else icon(n->kind==1?"call":n->kind==3?"clock":"bell",x+U(2.8f),y+U(3.6f),U(4.4f),n->kind==3?0xffffb340:0xff83bcff);
    char line[220];if(n->kind==3)snprintf(line, sizeof line, "%s", dv("Nhắc việc · ghi chú trên Brick"));else snprintf(line,sizeof line,"%s · %s",n->app,src_via_name(n->src,n->via));
    /* sender first, then app and device, as on the iPhone banner */
    txt(ui(2.4f,700),x+U(11),y+U(1.2f),w-U(14),0xffffffff,ST.priv==2&&n->kind!=3?"Thông báo mới":n->from);
    txt(ui(1.65f,400),x+U(11),y+U(5.0f),w-U(14),0xffb3c3d4,line);
    text_wrap(S.cv,ui(2.0f,400),x+U(11),y+U(7.3f),w-U(14),2,0xffe4edf6,ST.priv==0||n->kind==3?n->text:ST.priv==1?"Tin nhắn mới":"Mở Desk để xem");
    if(hint){
        /* 2.1: hold SELECT in game to act on the banner */
        int hy=y+h-(int)U(3.6f);g_fill(c,x+(int)U(11),hy-(int)U(.5f),w-(int)U(13),1,0x33ffffff);
        txt(ui(1.65f,600),x+U(11),hy,w-U(14),0xff8fd0ff,hint);
    }
    osd_send(c,x,y,w,h,n->kind?10000:5500);
    S.cv=old;cv_free(c);
    if(hint)bgact_arm(n);
}
/* 2.1: action panel drawn over the game while SELECT-actions are open.
   items==NULL draws a one-line result card. */
void osd_panel(const char *title,const char *sub,const char *app,const char *icon_key,const char *const *items,int n,int sel,const char *hint,int ms){
    if(!ST.overlay)return;
    Canvas *old=S.cv,*c=cv_new(W_,H_);if(!c)return;S.cv=c;g_noclip();
    int w=(int)fminf(W_-U(6),U(110)),x=(W_-w)/2,y=(int)U(2),row=(int)U(5.2f);
    int h=items?(int)U(11.5f)+n*row+(int)U(5.5f):(int)U(11);
    g_rrect(c,x,y,w,h,U(1.7f),0xf71a2028);g_rrect_stroke(c,x,y,w,h,U(1.7f),1,0xff6eb7ef);
    Canvas *logo=asset_notif_icon(app,icon_key);
    if(logo)g_image(c,logo,x+U(1.6f),y+U(1.6f),U(6.4f),U(6.4f),U(1.2f),1);
    else icon(items?"call":"bell",x+U(2.6f),y+U(2.6f),U(4.2f),0xff83bcff);
    txt(ui(2.3f,700),x+U(10),y+U(1.2f),w-U(13),0xffffffff,ST.priv==2&&items?"Thông báo mới":title);
    txt(ui(1.65f,400),x+U(10),y+U(4.9f),w-U(13),0xffb3c3d4,sub);
    if(items){
        int ry=y+(int)U(10);
        for(int i=0;i<n;i++,ry+=row){
            bool on=i==sel;
            if(on)g_rrect(c,x+(int)U(2),ry,w-(int)U(4),row-(int)U(.6f),U(1.1f),0xff2f6fb0);
            txt(ui(2.0f,on?700:400),x+U(4),ry+U(1.05f),w-U(8),on?0xffffffff:0xffd6e2ee,items[i]);
        }
        if(hint)txt(ui(1.55f,500),x+U(4),ry+U(1.3f),w-U(8),0xff8fa6bd,hint);
    }
    osd_send(c,x,y,w,h,ms);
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
