/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
/* Host test builds leave the donate address out of the binary. */
#ifdef HOST
#define DESK_PAYPAL "PayPal: (bản chạy thử)"
#else
#define DESK_PAYPAL "PayPal: thongkhung2@gmail.com"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Package flavour, set by each launcher: stock, nextui or nxredux (default). */
const char *desk_rom(void){const char *r=getenv("NXT_DESK_ROM");return r&&!strcmp(r,"stock")?"stock":r&&!strcmp(r,"nextui")?"nextui":"nxredux";}
const char *desk_rom_label(void){const char *r=desk_rom();return !strcmp(r,"stock")?"Stock":!strcmp(r,"nextui")?"NextUI":"NX Redux";}
void about_sheet_draw(float x,float y,float w,bool draw,float *height){
 float top=y;*height=S.sh.i?U(61):U(49);if(!draw)return;const Theme *t=T();char b[200],p[600];
 static Canvas *logo,*qr;
 if(!logo){snprintf(p,sizeof p,"%s/branding/icon.png",S.res);logo=img_load(p,256);}
 if(!qr){snprintf(p,sizeof p,"%s/branding/donate.png",S.res);qr=img_load(p,600);}
 if(S.sh.i){txt(ui(2.8f,700),x,y,w,t->ink,"Donate · QR ngân hàng");if(qr){float h=U(50),ww=h*qr->w/qr->h;g_image(S.cv,qr,x+(w-ww)/2,y+U(5),ww,h,0,1);}txt(ui(1.8f,400),x,y+U(58),w,t->mut,"A: Thu nhỏ · B: Cài đặt · Cảm ơn bạn đã ủng hộ!");return;}
 if(logo)g_image(S.cv,logo,x,y,U(7),U(7),U(1),1);
 txt(ui(3,700),x+U(9),y,w-U(9),t->ink,"NXT Retro Desk · " DESK_VERSION);
 snprintf(b,sizeof b,"%s · %s",desk_rom_label(),strcmp(dev_model(),"smartpros")?"Brick / Brick Pro":"Smart Pro S");
 txt(ui(1.8f,400),x+U(9),y+U(4.4f),w-U(9),t->mut,b);y+=U(10);
 float left=w*.59f;
 y+=text_wrap(S.cv,ui(2.2f,600),x,y,left,2,t->ink,"Nguyễn Xuân Thông (Spring Thông)")+U(1.8f);
 txt(ui(1.9f,400),x,y,left,t->mut,"Tác giả · Hệ sinh thái NXT Retro");y+=U(4);
 txt(ui(2,600),x,y,left,t->ink,"Ủng hộ phát triển ứng dụng");y+=U(3.5f);
 txt(ui(1.9f,400),x,y,left,t->mut,DESK_PAYPAL);y+=U(3.5f);
 y+=text_wrap(S.cv,ui(1.85f,400),x,y,left,3,t->mut,"Quét QR ngân hàng bên phải để donate. Cảm ơn bạn đã ủng hộ NXT Retro!")+U(1);
 txt(ui(1.8f,400),x,y,left,t->mut,"GitHub: SpringThong / NXT-Retro-Desk");y+=U(3.6f);
 text_wrap(S.cv,ui(1.75f,400),x,y,left,3,t->mut,"Cài đặt → Cập nhật OTA để nhận bản mới. Hướng dẫn đầy đủ có trong gói cài và trên GitHub.");
 if(qr){float qw=w*.35f,qh=qw*qr->h/qr->w;float max=U(28);if(qh>max){qw*=max/qh;qh=max;}g_image(S.cv,qr,x+w-qw,top+U(12),qw,qh,0,1);}
 txt(ui(1.8f,400),x,top+U(45),w,t->mut,"A: Phóng to QR · B: Cài đặt · PC / Android");
}
