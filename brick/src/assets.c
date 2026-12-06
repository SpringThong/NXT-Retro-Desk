/* SPDX-License-Identifier: GPL-3.0-only
 * Authenticated, bounded media assets. Decode and disk IO never run on the UI/input thread. */
#include "app.h"
#include <ctype.h>
#include <openssl/evp.h>
#include <openssl/sha.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define ASSET_MAX 65536
#define CACHE_N 40
static struct { char key[72]; Canvas *im; uint32_t used; } cache[CACHE_N];
static struct { Src src; char app[64], key[72]; } apps[64];
static int appn;
/* Colourful App Store artwork for common apps (see licenses/app-artwork.txt).
 * Used for every source, so Android, PC and iPhone notifications look alike. */
static const struct { const char *key, *names; } logos[] = {
    {"ios-579523206", "zalo|zalo pc|com.zing.zalo|vn.com.vng.zingalo"},
    {"ios-454638411", "messenger|facebook messenger|com.facebook.orca|com.facebook.messenger"},
    {"ios-284882215", "facebook|com.facebook.katana|com.facebook.facebook"},
    {"ios-310633997", "whatsapp|com.whatsapp|net.whatsapp.whatsapp"},
    {"ios-686449807", "telegram|telegram desktop|org.telegram.messenger|ph.telegra.telegraph"},
    {"ios-422689480", "gmail|com.google.android.gm|com.google.gmail"},
    {"ios-951937596", "outlook|microsoft outlook|outlook (new)|com.microsoft.office.outlook"},
    {"ios-389801252", "instagram|com.instagram.android|com.burbn.instagram"},
    {"ios-544007664", "youtube|com.google.android.youtube|com.google.ios.youtube"},
    {"ios-324684580", "spotify|com.spotify.music|com.spotify.client"},
    {"ios-1146560473", "tin nhắn|messages|sms|google messages|com.google.android.apps.messaging|com.samsung.android.messaging|com.apple.mobilesms"},
    {"ios-1110145091", "facetime|com.apple.facetime"},
    {"ios-1108187098", "mail|thư|Thư|com.apple.mobilemail"},
    {"ios-1146562108", "điện thoại|Điện thoại|phone|cuộc gọi|com.android.dialer|com.google.android.dialer|com.samsung.android.dialer|com.apple.mobilephone"},
};
#define LOGO_N (sizeof logos / sizeof logos[0])
static Canvas *logo_im[LOGO_N];
static void lower_ascii(char *s) { for (; *s; s++) if (*s >= 'A' && *s <= 'Z') *s += 32; }
const char *asset_bundled_icon(const char *app) {
    if (!app || !*app) return NULL;
    char want[96]; snprintf(want, sizeof want, "%s", app); lower_ascii(want);
    for (size_t i = 0; i < LOGO_N; i++) {
        const char *p = logos[i].names;
        while (*p) { const char *e = strchr(p, '|'); size_t n = e ? (size_t)(e - p) : strlen(p);
            if (strlen(want) == n && !strncmp(want, p, n)) return logos[i].key;
            if (!e) break; p = e + 1; }
    }
    return NULL;
}
/* App logo for a notification: bundled artwork first, then the device's icon. */
Canvas *asset_notif_icon(const char *app, const char *icon_key) {
    const char *k = asset_bundled_icon(app);
    Canvas *im = k ? asset_image(k) : NULL;
    return im ? im : asset_image(icon_key);
}
typedef struct Job { char key[72], kind[12]; char *data; struct Job *next; } Job;
static Job *head, *tail; static int qn;
static pthread_mutex_t queue_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake=PTHREAD_COND_INITIALIZER;
static bool valid_id(const char *id) { if(!id || strlen(id)!=64) return false; for(int i=0;i<64;i++) if(!isxdigit((unsigned char)id[i])) return false; return true; }
void asset_key(Src src,const char *id,char *out,size_t n) { if(!valid_id(id)) {if(n)out[0]=0;return;} snprintf(out,n,"%d_%s",src,id); }
static void asset_request(const char *key);
Canvas *asset_image(const char *key) {
    if(!key || !*key) return NULL;
    if(!strncmp(key,"ios-",4)){
        for(size_t i=0;i<LOGO_N;i++)if(!strcmp(logos[i].key,key))return logo_im[i];
        return NULL;
    }
    for(int i=0;i<CACHE_N;i++) if(cache[i].im && !strcmp(cache[i].key,key)) {cache[i].used=now_ms(); return cache[i].im;}
    asset_request(key);return NULL;
}
void asset_map_app(Src src,Src origin,const char *app,const char *id) {
    char key[72]; asset_key(origin,id,key,sizeof key); if(!key[0])return;
    int i;for(i=0;i<appn;i++) if(apps[i].src==src && !strcmp(apps[i].app,app))break;
    if(i==appn){if(appn<64)appn++;else i=0;}
    apps[i].src=src;snprintf(apps[i].app,sizeof apps[i].app,"%s",app);snprintf(apps[i].key,sizeof apps[i].key,"%s",key);
}
const char *asset_app_icon(Src src,const char *app) {
    const char *bundled=asset_bundled_icon(app); if(bundled)return bundled;
    for(int i=0;i<appn;i++)if(apps[i].src==src&&!strcmp(apps[i].app,app))return apps[i].key;return ""; }
static void *asset_worker(void *unused) {
    (void)unused;
    for(;;) {
        pthread_mutex_lock(&queue_lock); while(!head)pthread_cond_wait(&wake,&queue_lock);
        Job *j=head;head=j->next;if(!head)tail=NULL;qn--;pthread_mutex_unlock(&queue_lock);
        size_t n=j->data?strlen(j->data):0;unsigned char *bytes=n?malloc(n*3/4+4):NULL;int got=bytes?EVP_DecodeBlock(bytes,(unsigned char*)j->data,(int)n):-1;
        if(got>0 && n && j->data[n-1]=='=')got--;if(got>0 && n>1 && j->data[n-2]=='=')got--;
        Canvas *im=NULL;
        if(!j->data){char file[600];snprintf(file,sizeof file,"%s/media_assets/%s.img",S.data,j->key);im=img_load(file,!strcmp(j->kind,"cover")?384:96);}
        if(got>0){unsigned char digest[SHA256_DIGEST_LENGTH];char hex[65];SHA256(bytes,got,digest);for(int i=0;i<32;i++)sprintf(hex+i*2,"%02x",digest[i]);if(strcmp(hex,j->key+2))got=-1;}
        if(got>0 && got<=ASSET_MAX) {
            bool png=got>24&&!memcmp(bytes,"\x89PNG\r\n\x1a\n",8), jpg=got>3&&bytes[0]==255&&bytes[1]==216;
            if(png){unsigned w=((unsigned)bytes[16]<<24)|((unsigned)bytes[17]<<16)|((unsigned)bytes[18]<<8)|bytes[19],h=((unsigned)bytes[20]<<24)|((unsigned)bytes[21]<<16)|((unsigned)bytes[22]<<8)|bytes[23];if(w>1024||h>1024)png=false;}
            if(png||jpg) {
                char file[600],tmp[620];snprintf(file,sizeof file,"%s/media_assets/%s.img",S.data,j->key);snprintf(tmp,sizeof tmp,"%s.part",file);
                FILE *f=fopen(tmp,"wb");if(f){bool ok=fwrite(bytes,1,got,f)==(size_t)got;fclose(f);if(ok&&rename(tmp,file)==0)im=session_hidden()&&strcmp(j->kind,"icon")?NULL:img_load(file,!strcmp(j->kind,"icon")?96:384);else unlink(tmp);}
            }
        }
        free(bytes);
        if(im && session_hidden() && strcmp(j->kind,"icon")){cv_free(im);im=NULL;}
        if(im) {
            int size=!strcmp(j->kind,"icon")?72:384;
            Canvas *small=img_fit_hq(im,size,size,1);cv_free(im);im=small;
            if(im){app_lock();int slot=0;for(int i=0;i<CACHE_N;i++){if(!strcmp(cache[i].key,j->key)){slot=i;break;}if(!cache[i].im||cache[i].used<cache[slot].used)slot=i;}
                cv_free(cache[slot].im);cache[slot].im=im;cache[slot].used=now_ms();snprintf(cache[slot].key,72,"%s",j->key);
                music_asset_ready(j->key);extern void osd_asset_ready(const char *);osd_asset_ready(j->key);if(!session_hidden()&&(S.sec==SEC_NOTIF||S.sec==SEC_DESK||S.banN)){dirty();ov_kick();}app_unlock();}
        }
        free(j->data);free(j);
    }
    return NULL;
}
void asset_receive(Src src,const char *id,const char *kind,const char *data) {
    char key[72];asset_key(src,id,key,sizeof key);size_t n=data?strlen(data):0;
    if(!key[0]||n<4||n>((ASSET_MAX+2)/3)*4||n%4||(!kind)|| (strcmp(kind,"icon")&&strcmp(kind,"cover")))return;
    if(asset_image(key))return;
    for(size_t i=0;i<n;i++)if(!isalnum((unsigned char)data[i])&&data[i]!='+'&&data[i]!='/'&&data[i]!='=')return;
    pthread_mutex_lock(&queue_lock);for(Job *p=head;p;p=p->next)if(!strcmp(p->key,key)){pthread_mutex_unlock(&queue_lock);return;}
    if(qn>=24){pthread_mutex_unlock(&queue_lock);return;}
    Job *j=calloc(1,sizeof *j);if(j){j->data=strdup(data);if(j->data){snprintf(j->key,72,"%s",key);snprintf(j->kind,12,"%s",kind);if(tail)tail->next=j;else head=j;tail=j;qn++;pthread_cond_signal(&wake);}else free(j);}
    pthread_mutex_unlock(&queue_lock);
}
void asset_start(void) {char p[600];
    for(size_t i=0;i<LOGO_N;i++){snprintf(p,sizeof p,"%s/ios-apps/%s.png",S.res,logos[i].key+4);logo_im[i]=img_load(p,96);}
    snprintf(p,sizeof p,"%s/media_assets",S.data);mkdir(p,0700);
    for(int i=0;i<S.nN&&qn<24;i++){const char *key=S.notifs[i].icon_key;if(strlen(key)!=66)continue;bool duplicate=false;for(Job *j=head;j;j=j->next)if(!strcmp(j->key,key))duplicate=true;if(duplicate)continue;Job *j=calloc(1,sizeof *j);if(!j)break;snprintf(j->key,72,"%s",key);snprintf(j->kind,12,"icon");if(tail)tail->next=j;else head=j;tail=j;qn++;}
    pthread_t th;if(!pthread_create(&th,NULL,asset_worker,NULL))pthread_detach(th);}

void asset_hidden_free(void){for(int i=0;i<CACHE_N;i++){cv_free(cache[i].im);cache[i].im=NULL;}}

static void asset_request(const char *key){if(strlen(key)!=66||!valid_id(key+2))return;char file[600];snprintf(file,sizeof file,"%s/media_assets/%s.img",S.data,key);if(access(file,R_OK))return;pthread_mutex_lock(&queue_lock);for(Job *j=head;j;j=j->next)if(!strcmp(j->key,key)){pthread_mutex_unlock(&queue_lock);return;}if(qn<8){Job *j=calloc(1,sizeof *j);if(j){snprintf(j->key,72,"%s",key);extern bool music_asset_is_cover(const char *);snprintf(j->kind,12,"%s",music_asset_is_cover(key)?"cover":"icon");if(tail)tail->next=j;else head=j;tail=j;qn++;pthread_cond_signal(&wake);}}pthread_mutex_unlock(&queue_lock);}
