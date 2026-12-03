/* SPDX-License-Identifier: GPL-3.0-only
 * Low-rate measurements from the actual handheld, for verification after installing a test build. */
#include "app.h"
#include <stdio.h>
static double key_wait;void perf_key_wait(double ms){if(ms>key_wait)key_wait=ms;}
static unsigned frames,passes;static double ui_total,ui_max;
void perf_frame(void){frames++;}
void perf_ui(double ms){passes++;ui_total+=ms;if(ms>ui_max)ui_max=ms;}
void perf_tick(void){
#ifndef HOST
 static uint32_t last;static double cpu_last;uint32_t now=now_ms();struct timespec cpu={0};clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&cpu);double cpu_ms=cpu.tv_sec*1000.+cpu.tv_nsec/1e6;
 if(!last){last=now;cpu_last=cpu_ms;return;}if(now-last<15000)return;
 double seconds=(now-last)/1000.,temperature=-1;FILE *f=fopen("/sys/class/thermal/thermal_zone0/temp","r");if(f){if(fscanf(f,"%lf",&temperature)==1&&temperature>1000)temperature/=1000;fclose(f);}
 fprintf(stderr,"Desk perf: %s presents=%.1f/s ui_mean=%.2fms ui_max=%.2fms cpu=%.1f%% thermal_zone0=%.1fC key_wait_max=%.1fms screen=%d/%d sheet=%d\n",session_hidden()?"background":"foreground",frames/seconds,passes?ui_total/passes:0,ui_max,(cpu_ms-cpu_last)/(now-last)*100,temperature,key_wait,S.sec,S.tab[S.sec],S.sh.type);
 fflush(stderr);last=now;cpu_last=cpu_ms;frames=passes=0;ui_total=ui_max=key_wait=0;
#endif
}
