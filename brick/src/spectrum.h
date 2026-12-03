/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include <math.h>
/* FFT over actual output PCM. Hann window and logarithmic frequency bands. */
static void pcm_bands(const int16_t *pcm,int rate,float out[28]){
 enum{N=1024};float re[N],im[N];
 for(int i=0;i<N;i++){re[i]=pcm[i]/32768.f*(.5f-.5f*cosf(6.28318530718f*i/(N-1)));im[i]=0;}
 for(int i=1,j=0;i<N;i++){int bit=N>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j){float x=re[i];re[i]=re[j];re[j]=x;}}
 for(int len=2;len<=N;len<<=1){float ar=cosf(-6.28318530718f/len),ai=sinf(-6.28318530718f/len);for(int a=0;a<N;a+=len){float wr=1,wi=0;for(int j=0;j<len/2;j++){int p=a+j,q=p+len/2;float tr=wr*re[q]-wi*im[q],ti=wr*im[q]+wi*re[q];re[q]=re[p]-tr;im[q]=im[p]-ti;re[p]+=tr;im[p]+=ti;float w=wr;wr=wr*ar-wi*ai;wi=w*ai+wi*ar;}}}
 if(rate<8000)rate=44100;float ratio=fminf(16000,rate/2.f)/45;
 for(int b=0;b<28;b++){int lo=(int)(45*powf(ratio,b/28.f)*N/rate),hi=(int)(45*powf(ratio,(b+1)/28.f)*N/rate);if(lo<1)lo=1;if(hi<=lo)hi=lo+1;float peak=0;for(int k=lo;k<hi&&k<N/2;k++)peak=fmaxf(peak,sqrtf(re[k]*re[k]+im[k]*im[k])*4/N);out[b]=peak<=.001f?0:fmaxf(0,fminf(1,(20*log10f(peak)+60)/60));}
}
