/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — HTTP(S) client, the Brick ⇄ PC/phone link (TCP JSON lines + UDP discovery), pairing and Wake-on-LAN.
 * Protocol: docs/PROTOCOL.md. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "third_party/cJSON.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <math.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

#define LINK_PORT 47800
#define BEACON_PORT 47801

/* ======================= HTTP(S) ======================= */
static SSL_CTX *ctx; static pthread_mutex_t ssl_lock = PTHREAD_MUTEX_INITIALIZER;
static SSL_CTX *ssl_ctx(void) {
	pthread_mutex_lock(&ssl_lock);
	if (!ctx) {
#if OPENSSL_VERSION_NUMBER >= 0x10100000L
		OPENSSL_init_ssl(OPENSSL_INIT_LOAD_SSL_STRINGS, NULL);
#else
		SSL_library_init(); SSL_load_error_strings();
#endif
		ctx = SSL_CTX_new(TLS_client_method());
		if (ctx) {
			SSL_CTX_set_options(ctx, SSL_OP_NO_SSLv2 | SSL_OP_NO_SSLv3 | SSL_OP_NO_TLSv1 | SSL_OP_NO_TLSv1_1);
			char ca[520]; snprintf(ca, sizeof ca, "%s/cacert.pem", S.res);
			if (SSL_CTX_load_verify_locations(ctx, ca, NULL) != 1) SSL_CTX_set_default_verify_paths(ctx);
			SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);
		}
	}
	pthread_mutex_unlock(&ssl_lock); return ctx;
}
static int tcp_connect(const char *host, int port, int timeout_s) {
	struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM}, *res, *a; char ps[8]; snprintf(ps, sizeof ps, "%d", port);
	if (getaddrinfo(host, ps, &hints, &res)) return -1;
	int fd = -1;
	for (a = res; a; a = a->ai_next) {
		fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol); if (fd < 0) continue;
		int fl = fcntl(fd, F_GETFL); fcntl(fd, F_SETFL, fl | O_NONBLOCK);
		int r = connect(fd, a->ai_addr, a->ai_addrlen);
		if (r < 0 && errno == EINPROGRESS) { struct pollfd p = {fd, POLLOUT, 0}; int e = 0; socklen_t l = sizeof e; if (poll(&p, 1, timeout_s * 1000) == 1 && !getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &l) && !e) r = 0; }
		if (r == 0) { fcntl(fd, F_SETFL, fl); struct timeval tv = {timeout_s, 0}; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv); break; }
		close(fd); fd = -1;
	}
	freeaddrinfo(res); return fd;
}
typedef struct { int fd; SSL *ssl; } Conn;
static int c_write(Conn *c,const void *buf,int n){int sent=0;while(sent<n){int k=c->ssl?SSL_write(c->ssl,(const char*)buf+sent,n-sent):(int)send(c->fd,(const char*)buf+sent,n-sent,MSG_NOSIGNAL);if(k<=0)return -1;sent+=k;}return sent;}
static int c_read(Conn *c, void *b, int n) { return c->ssl ? SSL_read(c->ssl, b, n) : (int)recv(c->fd, b, n, 0); }
static void c_close(Conn *c) { if (c->ssl) { SSL_shutdown(c->ssl); SSL_free(c->ssl); } if (c->fd >= 0) close(c->fd); }
typedef struct{Conn *c;const unsigned char *prefix;size_t left,offset;unsigned char data[32768];size_t pos,used;} HttpReader;
static int hr_read(HttpReader *r,void *out,int want){
    if(r->left){int n=r->left<(size_t)want?(int)r->left:want;memcpy(out,r->prefix+r->offset,n);r->offset+=n;r->left-=n;return n;}
    if(r->pos==r->used){int n=c_read(r->c,r->data,sizeof r->data);if(n<=0)return n;r->pos=0;r->used=n;}
    int n=(r->used-r->pos)<(size_t)want?(int)(r->used-r->pos):want;memcpy(out,r->data+r->pos,n);r->pos+=n;return n;
}
static int hr_exact(HttpReader *r,void *out,int n){int got=0;while(got<n){int k=hr_read(r,(char*)out+got,n-got);if(k<=0)return -1;got+=k;}return got;}
static int hr_line(HttpReader *r,char *out,int max){int n=0;while(n<max-1){char c;if(hr_exact(r,&c,1)<0)return -1;if(c=='\n'){if(n&&out[n-1]=='\r')n--;out[n]=0;return n;}out[n++]=c;}return -1;}
typedef struct{char *data;size_t len,cap;FILE *file;} HttpBody;
static int body_append(HttpBody *b,const void *data,size_t n){if(b->len+n>(b->file?(64u<<20):(20u<<20)))return -1;if(b->file){if(fwrite(data,1,n,b->file)!=n)return -1;}else{if(b->len+n+1>b->cap){size_t cap=b->cap?b->cap:65536;while(cap<b->len+n+1)cap*=2;char *p=realloc(b->data,cap);if(!p)return -1;b->data=p;b->cap=cap;}memcpy(b->data+b->len,data,n);}b->len+=n;return 0;}
/* fetch url into memory or a file; follows up to 4 redirects; handles chunked bodies */
/* "Date: Mon, 07 Dec 2026 10:00:00 GMT" → handed to the main thread through two atomics */
volatile long long http_date_utc; volatile uint32_t http_date_ms;
static void http_date_seen(const char *v) {
	static const char *MON[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	char mon[4] = ""; int d, y, h, mi, se;
	if (sscanf(v, " %*[A-Za-z], %d %3s %d %d:%d:%d", &d, mon, &y, &h, &mi, &se) != 6) return;
	int m = -1; for (int i = 0; i < 12; i++) if (!strcmp(mon, MON[i])) m = i;
	if (m < 0 || y < 2024 || y > 2100) return;
	/* days from civil (UTC), no timegm needed */
	int yy = y - (m < 2), era = yy / 400, yoe = yy - era * 400, mp = (m + 10) % 12, doy = (153 * mp + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	long long days = (long long)era * 146097 + doe - 719468;
	http_date_ms = now_ms(); __atomic_store_n(&http_date_utc, days * 86400 + h * 3600 + mi * 60 + se, __ATOMIC_RELEASE);
}
static int http_fetch(const char *url, char **body, size_t *len, FILE *out, int timeout_s, int depth) {
	#ifdef HOST
    if(getenv("NXT_DESK_OFFLINE") && strncmp(url,"http://127.0.0.1:",17)) return -1;
#endif
    if (depth > 4) return -1;
	char host[256], pathq[8192]; int port, tls;
	if (!strncmp(url, "https://", 8)) { tls = 1; port = 443; url += 8; } else if (!strncmp(url, "http://", 7)) { tls = 0; port = 80; url += 7; } else return -1;
	const char *sl = strchr(url, '/'); size_t hl = sl ? (size_t)(sl - url) : strlen(url); if (hl >= sizeof host) return -1;
	memcpy(host, url, hl); host[hl] = 0; snprintf(pathq, sizeof pathq, "%s", sl ? sl : "/");
	char *colon = strchr(host, ':'); if (colon) { *colon = 0; port = atoi(colon + 1); }
	Conn c = {tcp_connect(host, port, timeout_s), NULL}; if (c.fd < 0) return -1;
	if (tls) {
		SSL_CTX *x = ssl_ctx(); if (!x) { close(c.fd); return -1; }
		c.ssl = SSL_new(x); SSL_set_fd(c.ssl, c.fd); SSL_set_tlsext_host_name(c.ssl, host);
		X509_VERIFY_PARAM *vp = SSL_get0_param(c.ssl); X509_VERIFY_PARAM_set1_host(vp, host, 0);
		if (SSL_connect(c.ssl) != 1) { c_close(&c); return -2; }
	}
	char req[9000]; int rl = snprintf(req, sizeof req, "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: NXT-Retro-Desk/" DESK_VERSION " (TrimUI Brick)\r\nAccept: */*\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n", pathq, host);
	if (c_write(&c, req, rl) != rl) { c_close(&c); return -1; }
	/* read headers */
	char hb[8192]; int hn = 0, he = -1;
	while (hn < (int)sizeof hb - 1) { int k = c_read(&c, hb + hn, sizeof hb - 1 - hn); if (k <= 0) break; hn += k; hb[hn] = 0; char *e = strstr(hb, "\r\n\r\n"); if (e) { he = (int)(e - hb) + 4; break; } }
	if (he < 0) { c_close(&c); return -1; }
	int status = 0; sscanf(hb, "HTTP/%*s %d", &status);
	bool chunked = false; long clen = -1; char loc[8192] = "";
	for (char *l = strstr(hb, "\r\n"); l && l < hb + he; l = strstr(l + 2, "\r\n")) {
		char *v = l + 2;
		if (!strncasecmp(v, "Transfer-Encoding:", 18) && strstr(v, "chunked") && strstr(v, "chunked") < strstr(v, "\r\n")) chunked = true;
		if (!strncasecmp(v, "Content-Length:", 15)) clen = atol(v + 15);
		if (tls && !strncasecmp(v, "Date:", 5)) http_date_seen(v + 5);   /* 2.1: internet time from a verified HTTPS reply */
		if (!strncasecmp(v, "Location:", 9)) { char *s = v + 9; while (*s == ' ') s++; size_t n = strcspn(s, "\r\n"); if (n < sizeof loc) { memcpy(loc, s, n); loc[n] = 0; } }
	}
	if (status >= 300 && status < 400 && loc[0]) {
		c_close(&c); char next[8500];
		if (loc[0] == '/') snprintf(next, sizeof next, "%s://%s%s", tls ? "https" : "http", host, loc); else snprintf(next, sizeof next, "%s", loc);
		return http_fetch(next, body, len, out, timeout_s, depth + 1);
	}
    if(status!=200){c_close(&c);return status;}
    HttpReader reader={.c=&c,.prefix=(unsigned char*)hb+he,.left=(size_t)(hn-he)};HttpBody result={.file=out};unsigned char block[32768];bool ok=true;
    if(clen>(out?(64u<<20):(20u<<20)))ok=false;
    if(ok&&chunked){for(;;){char line[128],*end;int ll=hr_line(&reader,line,sizeof line);if(ll<0){ok=false;break;}unsigned long chunk=strtoul(line,&end,16);if(end==line||(*end&&*end!=';')||chunk>(out?(64u<<20):(20u<<20))){ok=false;break;}if(!chunk)break;
        while(chunk){int want=chunk>sizeof block?sizeof block:(int)chunk;if(hr_exact(&reader,block,want)<0||body_append(&result,block,want)<0){ok=false;break;}chunk-=want;}if(!ok)break;char crlf[2];if(hr_exact(&reader,crlf,2)<0||memcmp(crlf,"\r\n",2)){ok=false;break;}
    }}else if(ok&&clen>=0){size_t left=(size_t)clen;while(left){int want=left>sizeof block?sizeof block:(int)left;if(hr_exact(&reader,block,want)<0||body_append(&result,block,want)<0){ok=false;break;}left-=want;}}
    else if(ok){for(;;){int n=hr_read(&reader,block,sizeof block);if(n<0){ok=false;break;}if(!n)break;if(body_append(&result,block,n)<0){ok=false;break;}}}
    c_close(&c);if(!ok){free(result.data);return -1;}
    if(!out){if(!result.data)result.data=calloc(1,1);if(!result.data)return -1;result.data[result.len]=0;*body=result.data;if(len)*len=result.len;}
    return status;
}

int http_get(const char *url, char **body, size_t *len, int timeout_s) { *body = NULL; int s = http_fetch(url, body, len, NULL, timeout_s, 0); if (s != 200) { free(*body); *body = NULL; } return s; }
int http_download(const char *url, const char *dst, int timeout_s) {
	char tmp[700]; snprintf(tmp, sizeof tmp, "%s.part", dst); FILE *f = fopen(tmp, "wb"); if (!f) return -1;
	int s = http_fetch(url, NULL, NULL, f, timeout_s, 0); fclose(f);
	if (s == 200 && rename(tmp, dst)) s=-1; if(s!=200)unlink(tmp); return s;
}

/* ======================= link ======================= */
typedef struct { int fd; Src role; bool authed; char name[48], token[40]; pthread_mutex_t wl; bool alive; uint64_t media_seq,spectrum_seq; uint32_t last; } Client;
#define CL_MAX 6
static Client CL[CL_MAX]; static pthread_mutex_t cl_lock = PTHREAD_MUTEX_INITIALIZER;
static char brick_ip[40], brick_name[48] = "NXT Brick";
static struct { char token[40], name[48], mac[20]; int role; } PAIR[8]; static int pairN;
static int fails; static uint32_t fail_t;
const char *link_ip(void) { return brick_ip; }

static void pairs_save(void) {
	cJSON *a = cJSON_CreateArray();
	for (int i = 0; i < pairN; i++) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "token", PAIR[i].token); cJSON_AddStringToObject(o, "name", PAIR[i].name); cJSON_AddStringToObject(o, "mac", PAIR[i].mac); cJSON_AddNumberToObject(o, "role", PAIR[i].role); cJSON_AddItemToArray(a, o); }
	char *s = cJSON_PrintUnformatted(a), p[520]; snprintf(p, sizeof p, "%s/paired.json", S.data);
	FILE *f = fopen(p, "w"); if (f && s) { fputs(s, f); } if (f) fclose(f); free(s); cJSON_Delete(a);
}
static void pairs_load(void) {
	char p[520]; snprintf(p, sizeof p, "%s/paired.json", S.data); FILE *f = fopen(p, "r"); if (!f) return;
	char buf[8192]; size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
	cJSON *a = cJSON_Parse(buf), *o; pairN = 0;
	cJSON_ArrayForEach(o, a) {
		if (pairN >= 8) break; cJSON *t = cJSON_GetObjectItem(o, "token"), *nm = cJSON_GetObjectItem(o, "name"), *m = cJSON_GetObjectItem(o, "mac"), *r = cJSON_GetObjectItem(o, "role");
		if (!cJSON_IsString(t)) continue;
		snprintf(PAIR[pairN].token, 40, "%s", t->valuestring); snprintf(PAIR[pairN].name, 48, "%s", cJSON_IsString(nm) ? nm->valuestring : ""); snprintf(PAIR[pairN].mac, 20, "%s", cJSON_IsString(m) ? m->valuestring : ""); PAIR[pairN].role = cJSON_IsNumber(r) ? r->valueint : 0;
		if (PAIR[pairN].role == SRC_PC) { snprintf(S.pc.mac, sizeof S.pc.mac, "%s", PAIR[pairN].mac); snprintf(S.pc.name, sizeof S.pc.name, "%s", PAIR[pairN].name); }
		else if (PAIR[pairN].role == SRC_AND) snprintf(S.ph[0].name, sizeof S.ph[0].name, "%s", PAIR[pairN].name);
		pairN++;
	}
	cJSON_Delete(a);
}
static void rnd_bytes(unsigned char *b, int n) { FILE *f = fopen("/dev/urandom", "rb"); if (!f || fread(b, 1, n, f) != (size_t)n) for (int i = 0; i < n; i++) b[i] = rand(); if (f) fclose(f); }
void link_new_code(void) { unsigned char r[4]; rnd_bytes(r, 4); snprintf(S.pair_code, sizeof S.pair_code, "%06u", ((unsigned)r[0] << 24 | r[1] << 16 | r[2] << 8 | r[3]) % 1000000u); }

static void cl_send(Client *c,const char *line){
 if(c->fd<0)return;pthread_mutex_lock(&c->wl);size_t n=strlen(line),sent=0;
 while(sent<n){ssize_t wrote=send(c->fd,line+sent,n-sent,MSG_NOSIGNAL);if(wrote<=0){c->alive=false;break;}sent+=wrote;}
 if(c->alive&&send(c->fd,"\n",1,MSG_NOSIGNAL)!=1)c->alive=false;pthread_mutex_unlock(&c->wl);
}
static void link_send_sync(Src to, const char *json) {
	pthread_mutex_lock(&cl_lock);
	for (int i = 0; i < CL_MAX; i++) if (CL[i].fd >= 0 && CL[i].authed && CL[i].role == (to == SRC_IOS ? SRC_PC : to)) {
		if (to == SRC_IOS) { char b[900]; snprintf(b, sizeof b, "{\"t\":\"relay\",\"to\":\"ios\",\"m\":%s}", json); cl_send(&CL[i], b); } else cl_send(&CL[i], json);
	}
	pthread_mutex_unlock(&cl_lock);
}

typedef struct Out {Src to;char *line;struct Out *next;} Out;
static Out *out_head,*out_tail;static unsigned out_n;static pthread_mutex_t out_lock=PTHREAD_MUTEX_INITIALIZER;static pthread_cond_t out_wake=PTHREAD_COND_INITIALIZER;
static void *out_worker(void *unused){(void)unused;for(;;){pthread_mutex_lock(&out_lock);while(!out_head)pthread_cond_wait(&out_wake,&out_lock);Out *o=out_head;out_head=o->next;if(!out_head)out_tail=NULL;out_n--;pthread_mutex_unlock(&out_lock);link_send_sync(o->to,o->line);free(o->line);free(o);}return NULL;}
void link_send(Src to,const char *json){if(to==SRC_IOS)return;static bool started;if(!started){pthread_t th;if(pthread_create(&th,NULL,out_worker,NULL))return;pthread_detach(th);started=true;}
 pthread_mutex_lock(&out_lock);if(out_n<64){Out *o=calloc(1,sizeof *o);if(o){o->line=strdup(json);o->to=to;if(o->line){if(out_tail)out_tail->next=o;else out_head=o;out_tail=o;out_n++;pthread_cond_signal(&out_wake);}else free(o);}}pthread_mutex_unlock(&out_lock);
}
void link_notif_action(Src src,const char *op,const char *id,const char *text,int sms){cJSON *j=cJSON_CreateObject();cJSON_AddStringToObject(j,"t",op);cJSON_AddStringToObject(j,"id",id);if(text)cJSON_AddStringToObject(j,"text",text);if(sms)cJSON_AddNumberToObject(j,"sms",sms);char *line=cJSON_PrintUnformatted(j);if(line)link_send(src,line);free(line);cJSON_Delete(j);}
void link_call_action(Src src,const char *op,const char *id,const char *app){cJSON *j=cJSON_CreateObject();cJSON_AddStringToObject(j,"t","call");cJSON_AddStringToObject(j,"op",op);cJSON_AddStringToObject(j,"id",id);cJSON_AddStringToObject(j,"app",app);if(!strcmp(op,"reject")){const char *m=call_sms_take();if(!id[0]&&m[0])cJSON_AddStringToObject(j,"sms",m);}char *line=cJSON_PrintUnformatted(j);if(line)link_send(src,line);free(line);cJSON_Delete(j);}
void link_pc_cmd(const char *cmd, int value) {char j[180];int step=!strcmp(cmd,"vol")?value-S.pc.vol:0;snprintf(j,sizeof j,"{\"t\":\"cmd\",\"c\":\"%s\",\"v\":%d,\"step\":%d}",cmd,value,step);link_send(SRC_PC,j);if(!strcmp(cmd,"vol"))S.pc.vol=value<0?0:value>100?100:value;}

#define SETS(dst, val) do { const char *v_ = (val); if (v_ != (dst)) snprintf((dst), sizeof(dst), "%s", v_); } while (0)
static float jf(cJSON *o, const char *k, float d) { cJSON *v = o ? cJSON_GetObjectItem(o, k) : NULL; return cJSON_IsNumber(v) ? (float)v->valuedouble : d; }
static const char *js(cJSON *o, const char *k, const char *d) { cJSON *v = o ? cJSON_GetObjectItem(o, k) : NULL; return cJSON_IsString(v) ? v->valuestring : d; }
static void push_hist(float *h, int *n, float v) { if (*n < 120) h[(*n)++] = v; else { memmove(h, h + 1, sizeof(float) * 119); h[119] = v; } }
static uint32_t alert_t[2];

static Sec ps_sec; static int ps_tab; static bool auto_opened;
void prev_set(void) { ps_sec = S.sec; ps_tab = S.tab[S.sec]; }
Sec prev_sec_get(void) { return ps_sec; }
int prev_tab_get(void) { return ps_sec == SEC_HOME ? -1 : ps_tab; }

static void on_pc(cJSON *m) {
	PcState *p = &S.pc;snprintf(p->fps_status,sizeof p->fps_status,"%s",js(m,"fps_status","Mở game · chờ PresentMon đọc FPS")); cJSON *c = cJSON_GetObjectItem(m, "cpu"), *g = cJSON_GetObjectItem(m, "gpu"), *ss = cJSON_GetObjectItem(m, "ssd"), *nt = cJSON_GetObjectItem(m, "net"), *gm = cJSON_GetObjectItem(m, "game");
	SETS(p->cpu_name, js(c, "name", p->cpu_name)); SETS(p->cpu_desc, js(c, "desc", p->cpu_desc));
	p->cpu_load = jf(c, "load", 0); p->cpu_temp = jf(c, "temp", -1); p->cpu_clk = jf(c, "clk", 0); p->cpu_pw = jf(c, "pw", 0);
	cJSON *th = c ? cJSON_GetObjectItem(c, "th") : NULL; p->thN = 0; cJSON *x; cJSON_ArrayForEach(x, th) if (p->thN < 32) p->th[p->thN++] = (float)x->valuedouble;
	SETS(p->gpu_name, js(g, "name", p->gpu_name)); SETS(p->gpu_desc, js(g, "desc", p->gpu_desc));
	p->gpu_load = jf(g, "load", 0); p->gpu_temp = jf(g, "temp", 0); p->gpu_hot = jf(g, "hot", p->gpu_temp); p->gpu_clk = jf(g, "clk", 0); p->gpu_pw = jf(g, "pw", 0); p->gpu_fan = jf(g, "fan", 0); p->gpu_rpm = jf(g, "rpm", 0); p->vram = jf(g, "vram", 0); p->vram_t = jf(g, "vram_t", 8);
	p->ram = jf(m, "ram", 0); p->ram_t = jf(m, "ram_t", 32);
	p->ssd_rd = jf(ss, "rd", 0); p->ssd_wr = jf(ss, "wr", 0); p->ssd_used = jf(ss, "used", 0); p->ssd_total = jf(ss, "total", 0); p->ssd_temp = jf(ss, "temp", 0);
	p->ping = jf(nt, "ping", 0); p->jit = jf(nt, "jit", 0); p->loss = jf(nt, "loss", 0); p->dn = jf(nt, "dn", 0); p->up = jf(nt, "up", 0);
	p->vol = (int)jf(m, "vol", p->vol); p->mute = cJSON_IsTrue(cJSON_GetObjectItem(m, "mute")); p->playing = cJSON_IsTrue(cJSON_GetObjectItem(m, "playing"));
	push_hist(p->cpuH, &p->cpuN, p->cpu_load); push_hist(p->gpuH, &p->gpuN, p->gpu_load); push_hist(p->pingH, &p->pingN, p->ping);
	bool was = p->gaming; p->gaming = cJSON_IsObject(gm);
	if (p->gaming) {
		snprintf(p->game, sizeof p->game, "%s", js(gm, "name", "Game")); p->fps = jf(gm, "fps", 0); p->fps_target = jf(gm, "target", 0);
		p->frame_ms=jf(gm,"frame_ms",p->fps>0?1000/p->fps:0);SETS(p->fps_source,js(gm,"source","PresentMon"));push_hist(p->frameH,&p->frameN,p->frame_ms);
		push_hist(p->fpsH, &p->fpsN, p->fps);
		if (!was) {   /* session start */
			p->sess = true; p->sess_t0 = now_ms(); p->fps_sum = 0; p->fps_cnt = 0; p->fps_min = 9999; p->max_c = p->max_g = p->max_r = p->max_v = 0; p->drops = 0; p->fpsN = 0;
			if (!session_hidden() && ST.auto_pc && S.sec != SEC_PC && !S.sh.type) { prev_set(); auto_opened = true; go(SEC_PC, 0); }
			ban_push(p->name[0] ? p->name : "PC", p->game, "Đã bắt đầu phiên chơi · mở thông số PC", 0xff2b7bd6, SRC_PC, 0);
		}
		p->fps_sum += p->fps; p->fps_cnt++; if (p->fps < p->fps_min) p->fps_min = p->fps;
		p->max_c = fmaxf(p->max_c, p->cpu_temp); p->max_g = fmaxf(p->max_g, p->gpu_temp); p->max_r = fmaxf(p->max_r, p->ram); p->max_v = fmaxf(p->max_v, p->vram);
		uint32_t n = now_ms();
		if (ST.alerts && p->gpu_temp >= 85 && n - alert_t[0] > 60000) { alert_t[0] = n; char b[120]; snprintf(b, sizeof b, "GPU %.0f°C · kiểm tra quạt hoặc giảm thiết lập đồ họa", p->gpu_temp); ban_push("Cảnh báo nhiệt độ", p->game, b, 0xffc77700, SRC_PC, 1); }
		if (p->fps_target > 0 && p->fps < p->fps_target * .6f) { p->drops++; if (ST.alerts && n - alert_t[1] > 60000) { alert_t[1] = n; char b[120]; snprintf(b, sizeof b, "Còn %.0f FPS (mục tiêu %.0f)", p->fps, p->fps_target); ban_push("Tụt FPS", p->game, b, 0xffc77700, SRC_PC, 1); } }
	} else if (was) {   /* session end → summary */
		p->sess = false; snprintf(p->last_game, sizeof p->last_game, "%s", p->game); p->last_dur = (int)((now_ms() - p->sess_t0) / 60000); p->last_avg = p->fps_cnt ? (float)(p->fps_sum / p->fps_cnt) : 0;
		if (p->fpsN) { float so[120]; int k = p->fpsN; memcpy(so, p->fpsH, k * sizeof(float)); for (int i = 1; i < k; i++) { float v = so[i]; int j = i - 1; while (j >= 0 && so[j] > v) { so[j + 1] = so[j]; j--; } so[j + 1] = v; } p->fps_min = so[k / 100]; }
		if (auto_opened && S.sec == SEC_PC) sheet_open(SH_SUM); else { char b[120]; snprintf(b, sizeof b, "%d phút · TB %.0f FPS", p->last_dur, p->last_avg); ban_push(p->name[0] ? p->name : "PC", p->last_game, b, 0xff2b7bd6, SRC_PC, 0); }
		auto_opened = false;
	}
	p->last_ms = now_ms(); p->link = 2; p->sample_age=jf(m,"age_ms",0);
	if(!session_hidden() && (S.sec==SEC_PC || S.sec==SEC_HOME))dirty();
}
static void on_message(Client *c, cJSON *m) {
	const char *t = js(m, "t", "");
	Src src = c->role; const char *sv = js(m, "src", NULL); if (sv && !strcmp(sv, "ios")) src = SRC_IOS;
 if(src==SRC_IOS)return; /* native mode has its own ANCS transport */
	if (!strcmp(t, "pc")) on_pc(m);
	else if (!strcmp(t,"asset")) {asset_receive(c->role,js(m,"id",""),js(m,"kind",""),js(m,"data",""));}
    else if(!strcmp(t,"media_ack")){if(!cJSON_IsTrue(cJSON_GetObjectItem(m,"ok")))toast("%s",js(m,"error","Không điều khiển được trình phát"));}
    else if (!strcmp(t, "notif")) { asset_map_app(src,c->role,js(m,"app","Thông báo"),js(m,"icon",""));notif_push(src, js(m, "app", "Thông báo"), js(m, "from", js(m, "app", "")), js(m, "text", ""), js(m, "id", ""), cJSON_IsTrue(cJSON_GetObjectItem(m, "reply"))); }
    else if(!strcmp(t,"reply_ack")){ bool ok=cJSON_IsTrue(cJSON_GetObjectItem(m,"ok"));for(int i=0;i<S.nN;i++)if(S.notifs[i].src==src&&!strcmp(S.notifs[i].id,js(m,"id",""))){S.notifs[i].reply_pending=false;if(!ok)S.notifs[i].replied[0]=0;notifs_save();break;}toast(ok?"Ứng dụng đã nhận câu trả lời":"Không gửi được · ứng dụng không còn nút trả lời");dirty(); }
	else if (!strcmp(t, "call")) {
		const char *op = js(m, "op", "ring");
		if (!strcmp(op, "ring")){asset_map_app(src,c->role,js(m,"app","Cuộc gọi"),js(m,"icon",""));call_incoming(src, js(m, "app", "Cuộc gọi"), js(m, "from", "Không rõ"), js(m, "num", ""));if(S.call.src==src&&!strcmp(S.call.app,js(m,"app","Cuộc gọi")))snprintf(S.call.id,sizeof S.call.id,"%s",js(m,"id",""));}
		else if (S.call.active && S.call.src == src && (!S.call.id[0] || !strcmp(S.call.id,js(m,"id",""))) && (!strcmp(js(m,"app",S.call.app),S.call.app))) call_end((int)jf(m, "how", 0));
	}
	else if (!strcmp(t, "bat")) { if (src != SRC_PC) { int chg = (int)jf(m, "chg", -1); if (S.ph[src].bat != (int)jf(m,"v",0) || S.ph[src].chg != chg) { S.ph[src].bat = (int)jf(m, "v", 0); S.ph[src].chg = chg; chrome_kick(); } } }
	else if (!strcmp(t, "missed")) { if (src == SRC_AND) { Phone *p = &S.ph[src]; p->missed = (int)jf(m, "n", 0); snprintf(p->missed_from, sizeof p->missed_from, "%s", js(m, "from", "")); p->missed_at = (time_t)(jf(m, "at", 0) / 1000); dirty(); } }
	else if (!strcmp(t, "time")) { double ms = jf(m, "now", 0); if (ms > 1.7e12) time_sync_apply((time_t)(ms / 1000), 1); }
	else if (!strcmp(t, "alarm")) { if (src != SRC_PC) { S.ph[src].alarm = (time_t)(jf(m, "at", 0) / 1000); dirty(); } }
	else if(!strcmp(t,"ios"))return;
    else if(!strcmp(t,"spectrum")){cJSON *a=cJSON_GetObjectItem(m,"bands"),*sq=cJSON_GetObjectItem(m,"seq");uint64_t seq=cJSON_IsNumber(sq)?(uint64_t)sq->valuedouble:0;if(cJSON_GetArraySize(a)==28&&(!seq||seq>c->spectrum_seq)){float bins[28];bool valid=true;for(int i=0;i<28;i++){cJSON *v=cJSON_GetArrayItem(a,i);if(!cJSON_IsNumber(v)||!isfinite(v->valuedouble)){valid=false;break;}bins[i]=v->valuedouble;}if(valid){c->spectrum_seq=seq;extern void music_spectrum(Src,const float*,int);music_spectrum(c->role,bins,28);}}}
	else if (!strcmp(t, "media")) {cJSON *seq=cJSON_GetObjectItem(m,"media_seq");if(cJSON_IsNumber(seq)&&seq->valuedouble>0){uint64_t v=(uint64_t)seq->valuedouble;if(v<=c->media_seq)return;c->media_seq=v;} extern void music_remote(Src, const char *, const char *, const char *, int, int, int, int); music_remote(c->role, js(m, "title", ""), js(m, "artist", ""), js(m, "album", ""), (int)jf(m, "state", 0), (int)jf(m, "pos", 0), (int)jf(m, "dur", 0), (int)jf(m, "vol", -1)); if(cJSON_GetObjectItem(m,"art"))music_remote_art(c->role,js(m,"art",""));music_remote_seek(c->role,cJSON_IsTrue(cJSON_GetObjectItem(m,"seek"))); if (c->role == SRC_PC) S.pc.playing = jf(m, "state", 0) == 1; }
    else if (!strcmp(t,"cal") && c->role==SRC_AND)cal_ingest(m,c->name);
	else if (!strcmp(t, "loc")) loc_update(jf(m, "lat", 0), jf(m, "lon", 0), js(m, "name", ""), 2,jf(m,"accuracy",-1),(time_t)(cJSON_IsNumber(cJSON_GetObjectItem(m,"at"))?cJSON_GetObjectItem(m,"at")->valuedouble:0));
	else if (!strcmp(t, "ping")) cl_send(c, "{\"t\":\"pong\"}");
}
static void set_online(Client *c, bool on) {
    if(!on)music_offline(c->role);
	if (c->role == SRC_PC) { if (on) { S.pc.link = 2; snprintf(S.pc.name, sizeof S.pc.name, "%s", c->name); } else { S.pc.link=1;iphone_relay_update(false,NULL,-1); } }
	else { S.ph[0].on = on; if (on) snprintf(S.ph[0].name, sizeof S.ph[0].name, "%s", c->name); }
	if (on) toast("Đã kết nối %s", c->name); else toast("Mất kết nối %s", c->name);
	dirty();chrome_kick();
}
static void handle_hello(Client *c, cJSON *m) {
	const char *role = js(m, "role", ""), *tok = js(m, "token", ""), *code = js(m, "code", ""); char out[300];
	c->role = !strcmp(role, "pc") ? SRC_PC : SRC_AND; snprintf(c->name, sizeof c->name, "%s", js(m, "name", c->role == SRC_PC ? "PC" : "Android"));
	int idx = -1; for (int i = 0; i < pairN; i++) if (*tok && !strcmp(PAIR[i].token, tok)) idx = i;
	if (idx < 0 && *code) {
		if (fails >= 5 && now_ms() - fail_t < 60000) { cl_send(c, "{\"t\":\"denied\",\"why\":\"rate\"}"); c->alive = false; return; }
		if (strcmp(code, S.pair_code)) { fails++; fail_t = now_ms(); cl_send(c, "{\"t\":\"denied\",\"why\":\"code\"}"); c->alive = false; return; }
		fails = 0; unsigned char r[16]; rnd_bytes(r, 16); char tk[40]; for (int i = 0; i < 16; i++) sprintf(tk + i * 2, "%02x", r[i]);
		/* one pairing per role and name: replace an older entry */
		for (int i = 0; i < pairN; i++) if (PAIR[i].role == (int)c->role && !strcmp(PAIR[i].name, c->name)) { PAIR[i] = PAIR[--pairN]; break; }
		if (pairN >= 8) { memmove(&PAIR[0], &PAIR[1], sizeof PAIR[0] * 7); pairN = 7; }
		idx = pairN++; snprintf(PAIR[idx].token, 40, "%s", tk); PAIR[idx].role = c->role;
		link_new_code();
	}
	if (idx < 0) { cl_send(c, "{\"t\":\"denied\",\"why\":\"token\"}"); c->alive = false; return; }
	snprintf(PAIR[idx].name, 48, "%s", c->name); SETS(PAIR[idx].mac, js(m, "mac", PAIR[idx].mac));
	if (c->role == SRC_PC && PAIR[idx].mac[0]) snprintf(S.pc.mac, sizeof S.pc.mac, "%s", PAIR[idx].mac);
	pairs_save();
	c->authed = true; snprintf(c->token, sizeof c->token, "%s", PAIR[idx].token);
	snprintf(out, sizeof out, "{\"t\":\"welcome\",\"token\":\"%s\",\"name\":\"%s\",\"ver\":\"%s\"}", c->token, brick_name, DESK_VERSION); cl_send(c, out);
	if (S.sh.type == SH_PAIR || S.sh.type == SH_WIFI) sheet_close();
	set_online(c, true);
}
static void *client_thread(void *arg) {
	Client *c = arg; char buf[262144]; size_t n = 0;
	struct timeval tv = {1, 0}; setsockopt(c->fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);setsockopt(c->fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);
	int one = 1; setsockopt(c->fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); setsockopt(c->fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof one);
	c->last = now_ms();
	while (c->alive) {
		ssize_t k = recv(c->fd, buf + n, sizeof buf - 1 - n, 0);
		if (k == 0) break;
		if (k < 0) { if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) { if (now_ms() - c->last > 15000) break; continue; } break; }
		n += k; buf[n] = 0; c->last = now_ms(); char *s = buf, *e;
		while ((e = memchr(s, '\n', buf + n - s))) {
			*e = 0; cJSON *m = cJSON_Parse(s);
			if (m && c->authed && !strcmp(js(m,"t",""),"ping")) { char pong[120];snprintf(pong,sizeof pong,"{\"t\":\"pong\",\"seq\":%.0f}",cJSON_IsNumber(cJSON_GetObjectItem(m,"seq"))?cJSON_GetObjectItem(m,"seq")->valuedouble:0.0); cl_send(c,pong);cJSON_Delete(m);m=NULL; }
            if (m) { app_lock(); if (!c->authed) { if (!strcmp(js(m, "t", ""), "hello")) handle_hello(c, m); else c->alive = false; } else on_message(c, m); app_unlock(); cJSON_Delete(m); }
			s = e + 1;
		}
		n = buf + n - s; memmove(buf, s, n); if (n >= sizeof buf - 1) n = 0;
	}
	app_lock(); if (c->authed) set_online(c, false); app_unlock();
	pthread_mutex_lock(&cl_lock); close(c->fd); c->fd = -1; c->authed = false; pthread_mutex_unlock(&cl_lock);
	return NULL;
}
static void *server_thread(void *arg) {
	(void)arg; int s = socket(AF_INET, SOCK_STREAM, 0), one = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(LINK_PORT), .sin_addr.s_addr = INADDR_ANY};
	if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 4)) { fprintf(stderr, "Desk: cannot listen on %d\n", LINK_PORT); close(s); return NULL; }
	for (;;) {
		int fd = accept(s, NULL, NULL); if (fd < 0) { usleep(100000); continue; }
		pthread_mutex_lock(&cl_lock); Client *c = NULL; for (int i = 0; i < CL_MAX; i++) if (CL[i].fd < 0) { c = &CL[i]; break; }
		if (!c) { pthread_mutex_unlock(&cl_lock); close(fd); continue; }
		c->fd = fd; c->authed = false; c->alive = true; c->name[0] = 0; c->media_seq=c->spectrum_seq=0; pthread_mutex_unlock(&cl_lock);
		pthread_t th; if (pthread_create(&th, NULL, client_thread, c)) { close(fd); c->fd = -1; } else pthread_detach(th);
	}
	return NULL;
}
static void update_ip(void) {
	struct ifaddrs *ifa, *i; if (getifaddrs(&ifa)) return; brick_ip[0] = 0;
	for (i = ifa; i; i = i->ifa_next) if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !(i->ifa_flags & IFF_LOOPBACK) && (i->ifa_flags & IFF_UP)) { inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, brick_ip, sizeof brick_ip); if (!strncmp(i->ifa_name, "wlan", 4)) break; }
	freeifaddrs(ifa);
}
static void *beacon_thread(void *arg) {
	(void)arg; int s = socket(AF_INET, SOCK_DGRAM, 0), one = 1; setsockopt(s, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
	struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(BEACON_PORT), .sin_addr.s_addr = htonl(INADDR_BROADCAST)};
	for (;;) {
		update_ip(); char b[200]; int n = snprintf(b, sizeof b, "{\"t\":\"nxtdesk\",\"name\":\"%s\",\"port\":%d,\"ver\":\"%s\",\"ip\":\"%s\"}", brick_name, LINK_PORT, DESK_VERSION, brick_ip);
		if (brick_ip[0]) sendto(s, b, n, 0, (struct sockaddr *)&a, sizeof a);
		sleep(2);
	}
	return NULL;
}
void link_start(void) {
	for (int i = 0; i < CL_MAX; i++) { CL[i].fd = -1; pthread_mutex_init(&CL[i].wl, NULL); }
	pairs_load(); link_new_code(); update_ip();
	const char *hn = getenv("NXT_DESK_NAME"); if (hn) snprintf(brick_name, sizeof brick_name, "%s", hn);
	pthread_t a, b;
	if (!pthread_create(&a, NULL, server_thread, NULL)) pthread_detach(a);
	if (!pthread_create(&b, NULL, beacon_thread, NULL)) pthread_detach(b);
}
void link_tick(void) {
    static int subscription=-1,last_spectrum=-1;static uint32_t subscription_at;
    extern int music_src;int active=!session_hidden()&&S.sec==SEC_DESK&&S.tab[SEC_DESK]==2&&S.mu.state==1?music_src:0;
    int wanted=session_hidden()?3000:S.sec==SEC_PC?(ST.perf==1?250:500):1000;
    if(wanted!=subscription||active!=last_spectrum||now_ms()-subscription_at>3000){subscription=wanted;last_spectrum=active;subscription_at=now_ms();char msg[200];for(int peer=0;peer<2;peer++){snprintf(msg,sizeof msg,"{\"t\":\"subscription\",\"metrics_ms\":%d,\"hidden\":%s,\"spectrum\":%s}",wanted,session_hidden()?"true":"false",active==(peer?2:1)?"true":"false");if(!peer&&S.pc.link==2)link_send(SRC_PC,msg);if(peer&&S.ph[0].on)link_send(SRC_AND,msg);}}
	/* PC considered lost after 6 s without metrics; forgotten after 10 minutes */
	if (S.pc.link == 2 && (int32_t)(now_ms() - S.pc.last_ms) > 6000) { bool conn = false; pthread_mutex_lock(&cl_lock); for (int i = 0; i < CL_MAX; i++) conn |= CL[i].fd >= 0 && CL[i].authed && CL[i].role == SRC_PC; pthread_mutex_unlock(&cl_lock); if (!conn || (int32_t)(now_ms() - S.pc.last_ms) > 12000) { S.pc.link = 1; S.pc.gaming = false; dirty(); } }
	if (S.pc.link == 1 && S.pc.last_ms && (int32_t)(now_ms() - S.pc.last_ms) > 600000) { S.pc.link = 0; dirty(); }
	if (S.pc.link == 1 && !S.pc.last_ms) S.pc.link = 0;
}
void wol_send(const char *mac) {
	unsigned m[6]; if (sscanf(mac, "%x%*c%x%*c%x%*c%x%*c%x%*c%x", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) != 6) return;
	unsigned char pkt[102]; memset(pkt, 0xff, 6); for (int i = 0; i < 16; i++) for (int k = 0; k < 6; k++) pkt[6 + i * 6 + k] = (unsigned char)m[k];
	int s = socket(AF_INET, SOCK_DGRAM, 0), one = 1; setsockopt(s, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
	struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_BROADCAST)};
	for (int port = 7; port <= 9; port += 2) { a.sin_port = htons(port); sendto(s, pkt, sizeof pkt, 0, (struct sockaddr *)&a, sizeof a); }
	close(s);
}
