/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern const char *wx_photo_key(const Weather *);
int main(void){
 const struct {int code;const char *day,*night;} cases[]={
  {51,"drizzle-day","drizzle-night"},{61,"rain-day","rain-night"},
  {80,"rain-day","rain-night"},{95,"storm-day","storm-night"},
  {45,"fog-day","fog-night"},{71,"snow-day","snow-night"},
  {85,"snow-day","snow-night"},{86,"snow-day","snow-night"},
  {2,"cloud-day","nightcloud"},{3,"overcast-day","nightovercast"}};
 for(unsigned i=0;i<sizeof cases/sizeof *cases;i++)for(int day=0;day<2;day++){
  Weather w={.code=cases[i].code,.day=day,.t=26};
  assert(!strcmp(wx_photo_key(&w),day?cases[i].day:cases[i].night));
 }
 assert(wx_photo_key(NULL)==NULL);puts("Weather condition and day/night partition: 21 cases passed");return 0;
}
