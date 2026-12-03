/* SPDX-License-Identifier: GPL-3.0-only — iOS transport paused in 1.5 Test. */
#include "app.h"
void bt_ancs_start(void){} void bt_ancs_stop(void){} void bt_ancs_poll(void){}
void bt_ancs_pair_watch(void){} bool bt_ancs_cancel_pair(void){return false;}
bool bt_ancs_connected(void){return false;}
const char *bt_ancs_status(void){return "";}
bool bt_ancs_command(const char *json){(void)json;return false;}
void iphone_state_refresh(void){S.ph[SRC_IOS].on=false;}
void iphone_relay_update(bool on,const char *name,int bat){(void)on;(void)name;(void)bat;}
