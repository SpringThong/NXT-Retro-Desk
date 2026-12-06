/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — background session (same model as NXT Retro Music on NX Redux):
 * the app keeps running after “Chạy nền”, releases the display and input, and launch.sh returns to the launcher.
 * Opening the pak again runs `--attach`, which asks the live session to take the screen back.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#ifdef HOST
#include <netinet/in.h>
#endif
#include <unistd.h>

static char run[256], sockp[300], statep[300], pidp[300];
static int lfd = -1; static _Atomic bool hidden;
bool session_hidden(void) { return hidden; }
static void state(const char *s) { char t[320]; snprintf(t, sizeof t, "%s.tmp", statep); FILE *f = fopen(t, "w"); if (f) { fprintf(f, "%s %d %s\n", s, (int)getpid(), DESK_SESSION_ID); fclose(f); rename(t, statep); } }
static void paths(void) {
	const char *r = getenv("NXT_DESK_RUN"); snprintf(run, sizeof run, "%s", r ? r : "/tmp/nxt-retro-desk");
	snprintf(sockp, sizeof sockp, "%s/session.sock", run); snprintf(statep, sizeof statep, "%s/state", run); snprintf(pidp, sizeof pidp, "%s/pid", run);
}
static int attach(void) {
	#ifdef HOST
 int fd=socket(AF_INET,SOCK_STREAM,0);struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(47802),.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
#else
 int fd = socket(AF_UNIX, SOCK_STREAM, 0);
 struct sockaddr_un a = {.sun_family = AF_UNIX}; snprintf(a.sun_path, sizeof a.sun_path, "%s", sockp);
#endif
 if(fd<0)return -1;
	struct timeval tv = {3, 0}; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0 || write(fd, "SHOW\n", 5) != 5) { close(fd); return -1; }
	char b[8] = {0}; ssize_t n = read(fd, b, sizeof b - 1); close(fd);
	return n >= 2 && !strncmp(b, "OK", 2) ? 0 : -1;
}
int session_start(int argc, char **argv) {
	paths();
	for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--attach")) return attach() == 0 ? 1 : -1;
	mkdir(run, 0755);
	if (attach() == 0) return 1;     /* a session is already alive and has taken the display */
	unlink(sockp);
	#ifdef HOST
 lfd=socket(AF_INET,SOCK_STREAM,0);struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(47802),.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};int reuse=1;setsockopt(lfd,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof reuse);
#else
 lfd = socket(AF_UNIX, SOCK_STREAM, 0);
 struct sockaddr_un a = {.sun_family = AF_UNIX}; snprintf(a.sun_path, sizeof a.sun_path, "%s", sockp);
#endif
	if (lfd < 0 || bind(lfd, (struct sockaddr *)&a, sizeof a) || listen(lfd, 2)) { if (lfd >= 0) close(lfd); lfd = -1; }
	else fcntl(lfd, F_SETFL, fcntl(lfd, F_GETFL) | O_NONBLOCK);
 if(lfd<0){fprintf(stderr,"Desk: cannot create session IPC: %s\n",strerror(errno));return -1;}
	FILE *f = fopen(pidp, "w"); if (f) { fprintf(f, "%d\n", (int)getpid()); fclose(f); }
	state("VISIBLE");
	return 0;
}
/* returns 1 when a SHOW request was accepted */
static int serve(int timeout_ms) {
	if (lfd < 0) { usleep(timeout_ms * 1000); return 0; }
	struct pollfd p = {lfd, POLLIN, 0}; if (poll(&p, 1, timeout_ms) <= 0) return 0;
	int fd = accept(lfd, NULL, NULL); if (fd < 0) return 0;
	struct timeval tv = {1, 0}; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	char b[16] = {0}; ssize_t n = read(fd, b, sizeof b - 1); int show = n >= 4 && !strncmp(b, "SHOW", 4);
	if (show && hidden) { app_lock();if (plat_reclaim() == 0) { extern void compose_hidden_restore(void);compose_hidden_restore(); hidden = false; compose_suspend(false); state("VISIBLE"); } else show = 0; app_unlock();}
	if (write(fd, show || !hidden ? "OK\n" : "NO\n", 3) < 0) {}
	close(fd); return show;
}
void session_poll(void) { if (!hidden) serve(0); }
extern volatile sig_atomic_t desk_stop;
/* called with the app lock held (from press()); the lock is released while hidden so network threads keep running */
bool session_background(void) {
	hidden = true; compose_suspend(true); plat_release(); compose_hidden_free();ui_hidden_free();data_hidden_free();asset_hidden_free();extern void font_trim(void);font_trim();
#ifdef __GLIBC__
 extern int malloc_trim(size_t);malloc_trim(0);
#endif
 state("HIDDEN");
	app_unlock();
	bool back = true;
	while (hidden) {
		extern int osd_wait_ms(void), bgact_wait_ms(void); int wait = osd_wait_ms(), bw = bgact_wait_ms(); if (bw >= 0 && bw < wait) wait = bw;
		if (serve(wait)) break;
		app_lock(); S.now_ms = now_ms(); data_tick(); link_tick(); app_unlock();
		if (desk_stop) { back = false; break; }
	}
	app_lock();
	return back;
}
void session_quit(void) { state("EXITED"); if (lfd >= 0) close(lfd); unlink(sockp); unlink(pidp); }
