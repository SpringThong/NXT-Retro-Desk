#include "spectrum.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){int16_t pcm[1024]={0};float bins[28];pcm_bands(pcm,48000,bins);for(int i=0;i<28;i++)assert(bins[i]==0);
 int peaks[2];const int hz[]={375,6000};
 for(int t=0;t<2;t++){for(int i=0;i<1024;i++)pcm[i]=(int16_t)(16000*sin(6.28318530718*hz[t]*i/48000));pcm_bands(pcm,48000,bins);int p=0;for(int i=1;i<28;i++)if(bins[i]>bins[p])p=i;peaks[t]=p;assert(bins[p]>.7f);}
 assert(peaks[1]>peaks[0]+8);puts("PCM FFT: silence zero; low/high sine peaks match frequency bands: passed");}
