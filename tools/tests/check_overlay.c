/* SPDX-License-Identifier: GPL-3.0-only */
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
 assert(SDL_Init(SDL_INIT_VIDEO)==0);SDL_Window *win=SDL_CreateWindow("OSD test",0,0,240,160,0);assert(win);SDL_Renderer *r=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);assert(r);
 SDL_SetRenderDrawColor(r,0,0,0,255);SDL_RenderClear(r);SDL_Rect viewport={3,4,220,140},clip={1,2,170,100};SDL_RenderSetViewport(r,&viewport);SDL_RenderSetScale(r,1.25f,.75f);SDL_RenderSetClipRect(r,&clip);SDL_SetRenderDrawColor(r,10,20,30,40);SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_ADD);SDL_RenderGetViewport(r,&viewport);SDL_RenderGetClipRect(r,&clip);
 SDL_RenderPresent(r);
 SDL_Rect actual;float sx,sy;SDL_RenderGetViewport(r,&actual);assert(!memcmp(&actual,&viewport,sizeof actual));SDL_RenderGetScale(r,&sx,&sy);assert(sx==1.25f&&sy==.75f);assert(SDL_RenderIsClipEnabled(r));SDL_RenderGetClipRect(r,&actual);assert(!memcmp(&actual,&clip,sizeof actual));Uint8 a,b,c,d;SDL_GetRenderDrawColor(r,&a,&b,&c,&d);assert(a==10&&b==20&&c==30&&d==40);SDL_BlendMode blend;SDL_GetRenderDrawBlendMode(r,&blend);assert(blend==SDL_BLENDMODE_ADD);
 SDL_RenderSetViewport(r,NULL);SDL_RenderSetScale(r,1,1);SDL_RenderSetClipRect(r,NULL);Uint32 pixels[240*160];assert(SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,pixels,240*4)==0);
 // Test notification is an opaque red strip. Its center must be present on the real SDL surface.
 Uint32 px=pixels[15*240+120];assert((px&0xffffff)==0xff0000);
 SDL_DestroyRenderer(r);SDL_DestroyWindow(win);SDL_Quit();puts("SDL overlay drawn; viewport, clip, scale, draw color and blend restored");return 0;
}
