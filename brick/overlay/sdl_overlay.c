/* SPDX-License-Identifier: GPL-3.0-only
 * Opt-in SDL2 notification hook. Only draws before SDL_RenderPresent.
 * No framebuffer writes, key interception, process attachment or renderer takeover. */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
static void (*present_real)(SDL_Renderer*);
static void (*destroy_real)(SDL_Renderer*);
static __thread int inside;
static uint64_t checked,expires;static struct timespec changed;static unsigned char *pixels;static int width,height,serial;
static struct{SDL_Renderer *renderer;SDL_Texture *texture;int serial;} views[4];
static uint64_t millis(void){struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);return (uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;}
static void poll_message(uint64_t now){
 if(now-checked<120)return;checked=now;struct stat st;
 if(stat("/tmp/nxt-retro-desk-osd/notification.bin",&st)||st.st_size<24||st.st_size>4*1024*1024)return;
 if(st.st_mtim.tv_sec==changed.tv_sec&&st.st_mtim.tv_nsec==changed.tv_nsec)return;
 FILE *f=fopen("/tmp/nxt-retro-desk-osd/notification.bin","rb");if(!f)return;uint32_t h[4];uint64_t until;
 if(fread(h,1,16,f)!=16||fread(&until,1,8,f)!=8||h[0]!=0x4e58544e||h[1]!=1||h[2]<1||h[3]<1||h[2]>2048||h[3]>512||until<now||until>now+15000||(uint64_t)h[2]*h[3]*4+24!=(uint64_t)st.st_size){fclose(f);return;}
 size_t bytes=(size_t)h[2]*h[3]*4;unsigned char *p=malloc(bytes);if(!p){fclose(f);return;}if(fread(p,1,bytes,f)!=bytes){free(p);fclose(f);return;}fclose(f);
 // Convert premultiplied Desk pixels once, rather than changing the game's blend mode.
 for(size_t i=0;i<bytes;i+=4){unsigned a=p[i+3];if(a&&a<255)for(int c=0;c<3;c++){unsigned v=(p[i+c]*255+a/2)/a;p[i+c]=v>255?255:v;}}
 free(pixels);pixels=p;width=h[2];height=h[3];expires=until;changed=st.st_mtim;serial++;
}
void SDL_RenderPresent(SDL_Renderer *renderer){
 if(!present_real)present_real=dlsym(RTLD_NEXT,"SDL_RenderPresent");if(!present_real)return;if(inside){present_real(renderer);return;}inside=1;
 uint64_t now=millis();poll_message(now);
 if(pixels&&now<expires){int slot=0;for(int i=0;i<4;i++){if(views[i].renderer==renderer){slot=i;break;}if(!views[i].renderer)slot=i;}
  if(views[slot].renderer!=renderer){if(views[slot].texture)SDL_DestroyTexture(views[slot].texture);memset(&views[slot],0,sizeof views[slot]);views[slot].renderer=renderer;}
  if(views[slot].serial!=serial){if(views[slot].texture)SDL_DestroyTexture(views[slot].texture);views[slot].texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,width,height);
   if(views[slot].texture){SDL_UpdateTexture(views[slot].texture,NULL,pixels,width*4);SDL_SetTextureBlendMode(views[slot].texture,SDL_BLENDMODE_BLEND);views[slot].serial=serial;}}
  if(views[slot].texture){SDL_Texture *target=SDL_GetRenderTarget(renderer);SDL_Rect vp,clip;SDL_RenderGetViewport(renderer,&vp);SDL_bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_RenderGetClipRect(renderer,&clip);float sx,sy;SDL_RenderGetScale(renderer,&sx,&sy);
   SDL_SetRenderTarget(renderer,NULL);SDL_RenderSetViewport(renderer,NULL);SDL_RenderSetScale(renderer,1,1);SDL_RenderSetClipRect(renderer,NULL);int rw,rh;SDL_GetRendererOutputSize(renderer,&rw,&rh);SDL_Rect dst={rw*3/100,rh*2/100,rw*94/100,0};dst.h=dst.w*height/width;SDL_RenderCopy(renderer,views[slot].texture,NULL,&dst);
   SDL_SetRenderTarget(renderer,target);SDL_RenderSetScale(renderer,sx,sy);SDL_RenderSetViewport(renderer,&vp);SDL_RenderSetClipRect(renderer,clipped?&clip:NULL);
  }
 }
 present_real(renderer);inside=0;
}
void SDL_DestroyRenderer(SDL_Renderer *renderer){
 if(!destroy_real)destroy_real=dlsym(RTLD_NEXT,"SDL_DestroyRenderer");for(int i=0;i<4;i++)if(views[i].renderer==renderer){if(views[i].texture)SDL_DestroyTexture(views[i].texture);memset(&views[i],0,sizeof views[i]);}if(destroy_real)destroy_real(renderer);
}
