/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef NXT_UPDATE_INSTALL_H
#define NXT_UPDATE_INSTALL_H
int ota_sha256_file(const char *file,char out[65]);
int ota_install(const char *live,const char *archive,const char *sha,const char *rom);
#endif
