/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
App S;Settings ST;
int main(int argc,char **argv){if(argc!=3)return 2;int status=http_download(argv[1],argv[2],2);printf("%d\n",status);return status==200?0:1;}
